// lib/musyx/hw + hwd: hardware abstraction (0059850b-0059878c, 00598314-00598499, 0059a230-0059aae9).
// "hw" is the MusyX hardware API; on PC every call goes through "hwd", which dispatches on
// g_hwEngine to either the x87 engine (0, sal_fpu.c) or the live sal engine (1). hwdInit always sets
// engine 1 first, so the engine-0 branches are never taken; they are kept anyway.
// Convention: __fastcall (ECX, EDX, rest on the stack, callee pops).
#include <windows.h>
#include <string.h>
#include <math.h>
#include "re/hook.h"
#include "musyx/types.h"
#include "musyx/sal.h"
#include "musyx/sal_fpu.h"

#define g_dsMixSemaphore RE_GLOBAL(0x006E195C, HANDLE)
#define g_dsPaused       RE_GLOBAL(0x006E1964, u8)
#define g_dsFrameBytes   RE_GLOBAL(0x006E1968, u32)
#define g_hwFramesMixed  RE_GLOBAL(0x006E1974, u32)
#define g_hwMixReady     RE_GLOBAL(0x006E19A0, u8)
#define g_hwIrqLockCount RE_GLOBAL(0x006E19B0, s32)
#define g_salFpuBusMem   RE_GLOBAL(0x006E1B94, void*)
#define g_hwEngine       RE_GLOBAL(0x006E1B98, u8)
#define g_salFpuReverbOn RE_GLOBAL(0x006E1B91, u8)
#define g_hwChunkFrames  RE_GLOBAL(0x007CCBCC, u32)
#define g_hwInfo         RE_GLOBAL(0x007DE700, HW_OUTPUT_INFO)
#define g_salFpuCtx      RE_ADDR(0x007C2640)
#define g_salVolTab      RE_ARRAY(0x0064135C, f32)
#define g_salPanTab      RE_ARRAY(0x0064155C, f32)
#define g_salGainScale   RE_GLOBAL(0x00641568, f32)

u8 __fastcall ds_InitDirectSound(void* hwnd, u32* rate, u8* stereo, u8* bits, u32* outBufferFrames, char* outDeviceName);
u8 __fastcall ds_CreateBuffers(u32* rate, u8* stereo, u8* bits, u32* outBufferFrames, char* outDeviceName);
u8 __cdecl ds_Shutdown(void);
u8 __cdecl ds_ReleaseBuffers(void);
u8 __fastcall salInit(u32 numVoices, u32 rate, u32 bufSamples, u32 auxEnable, u32 quality);
void __cdecl salExit(void);
RE_FUNC(0x005A00F0, void, __cdecl, game_free, (void* p));
RE_FUNC(0x0059F720, void*, __cdecl, game_malloc, (u32 size));

// ---------------------------------------------------------------- hwd (dispatcher)

// engine-0 voice record of voice v (SAL_FPU_VOICE, 0x54 bytes each; offsets as in sal_fpu.c)
#define FPU_VOICE(v) ((void*)(g_salFpuCtx + (u32)(v) * 0x54))
#define FPU_FIELD(v, ofs, type) RE_AT(g_salFpuCtx + (u32)(v) * 0x54 + (ofs), type)

// 0059a230
void __fastcall hwdMix(void* fpuVoices, u32 numSamples, s16* out)
{
    switch (g_hwEngine) {
    case 0: salFpu_Mix(fpuVoices, numSamples, out); break;
    case 1: salMix(numSamples, out); break;
    }
}
RE_HOOK(0x0059A230, hwdMix);

// 0059a279 (unset result for an engine other than 0 / 1, as in the original)
u8 __fastcall hwdIsActive(u8 v)
{
    u8 active;
    switch (g_hwEngine) {
    case 0: active = FPU_FIELD(v, 0x16, u8) != 0; break;
    case 1: active = salIsActive(v); break;
    }
    return active;
}
RE_HOOK(0x0059A279, hwdIsActive);

// 0059a2c9: adsr = {attackMs, decayMs, sustain 4.12, releaseMs}
void __fastcall hwdSetADSR(u8 v, u16* adsr)
{
    switch (g_hwEngine) {
    case 0:
        FPU_FIELD(v, 0x3c, u16) = adsr[0];
        FPU_FIELD(v, 0x3e, u16) = adsr[1];
        FPU_FIELD(v, 0x40, f32) = (f32)((double)adsr[2] / 4096.0);
        FPU_FIELD(v, 0x44, u16) = adsr[3];
        break;
    case 1: salSetADSR(v, adsr); break;
    }
}
RE_HOOK(0x0059A2C9, hwdSetADSR);

// 0059a372
void __fastcall hwdSetRelease(u8 v, u16 releaseMs)
{
    switch (g_hwEngine) {
    case 0: FPU_FIELD(v, 0x44, u16) = releaseMs; break;
    case 1: salSetRelease(v, releaseMs); break;
    }
}
RE_HOOK(0x0059A372, hwdSetRelease);

// 0059a3bc: info = {.., +4 s16 data, +8 start, +0xc length, +0x10 loop start, +0x14 loop length} in samples
void __fastcall hwdSetupSample(u8 v, void* info, u8 resetADSR)
{
    switch (g_hwEngine) {
    case 0: {
        const u32* in = info;
        if (resetADSR) {
            FPU_FIELD(v, 0x3c, u16) = 0;
            FPU_FIELD(v, 0x3e, u16) = 0;
            FPU_FIELD(v, 0x40, f32) = 1.0f;
            FPU_FIELD(v, 0x44, u16) = 0x28;
        }
        FPU_FIELD(v, 0x00, u32) = in[1] + in[2] * 2;
        FPU_FIELD(v, 0x08, u32) = in[1] + in[4] * 2;
        FPU_FIELD(v, 0x04, u32) = in[3] - in[2];
        FPU_FIELD(v, 0x0c, u32) = in[5];
        break;
    }
    case 1: salSetupSample(v, info, resetADSR); break;
    }
}
RE_HOOK(0x0059A3BC, hwdSetupSample);

// 0059a4d4: 4.12; the engine 0 stops at 2.0
void __fastcall hwdSetPitch(u8 v, u16 pitch)
{
    switch (g_hwEngine) {
    case 0:
        if (pitch > 0x2000)
            FPU_FIELD(v, 0x14, u16) = 0x2000;
        else
            FPU_FIELD(v, 0x14, u16) = pitch;
        break;
    case 1: salSetPitch(v, pitch); break;
    }
}
RE_HOOK(0x0059A4D4, hwdSetPitch);

// 0059a545 (flags only matter to the engine 0)
void __fastcall hwdStart(u8 v, u8 flags)
{
    switch (g_hwEngine) {
    case 0: salFpu_VoiceStart(FPU_VOICE(v), flags); break;
    case 1: salStart(v); break;
    }
}
RE_HOOK(0x0059A545, hwdStart);

// 0059a594: stop with declick
void __fastcall hwdStop(u8 v)
{
    switch (g_hwEngine) {
    case 0: salFpu_VoiceStop(FPU_VOICE(v)); break;
    case 1: salStop(v); break;
    }
}
RE_HOOK(0x0059A594, hwdStop);

// 0059a5dc: release envelope
void __fastcall hwdKeyOff(u8 v)
{
    switch (g_hwEngine) {
    case 0: salFpu_VoiceKeyOff(FPU_VOICE(v)); break;
    case 1: salKeyOff(v); break;
    }
}
RE_HOOK(0x0059A5DC, hwdKeyOff);

// 0059a624: force release now
void __fastcall hwdBreak(u8 v)
{
    switch (g_hwEngine) {
    case 0: salFpu_VoiceBreak(FPU_VOICE(v)); break;
    case 1: salVoiceBreak(v); break;
    }
}
RE_HOOK(0x0059A624, hwdBreak);

// 0059a748: volume/pan/surround/aux (16.16, 0..0x7f0000) -> four linear gains.
// Volume through the 129-entry table, pan/surround through a 3-point law {0, 0.7079, 1}.
static f32 PanLaw(u32 p)
{
    f32 frac = (f32)(p & 0x3fffff) * 2.384185791015625e-07f;   // 1 / 0x400000
    return frac * g_salPanTab[((s32)p >> 22) + 1] + (1.0f - frac) * g_salPanTab[(s32)p >> 22];
}
static f32 VolLaw(u32 v)
{
    f32 frac = (f32)(v & 0xffff) * 1.52587890625e-05f;         // 1 / 0x10000
    return frac * g_salVolTab[((s32)v >> 16) + 1] + (1.0f - frac) * g_salVolTab[(s32)v >> 16];
}
void __fastcall salCalcVolume(f32* left, f32* right, f32* surround, f32* aux, u32 vol, u32 pan, u32 span,
                              u32 auxVol)
{
    if ((s32)vol > 0x7f0000) vol = 0x7f0000;
    f32 v = VolLaw(vol);
    *surround = v * PanLaw(span) * 0.7079f;
    f32 front = v * PanLaw(0x7f0000 - span);
    if (pan == 0x800000) {
        *left = front * 0.7079f;
        *right = front * -0.7079f;
    } else {
        *right = front * PanLaw(pan);
        *left = front * PanLaw(0x7f0000 - pan);
    }
    if ((s32)auxVol > 0x7f0000) auxVol = 0x7f0000;
    *aux = VolLaw(auxVol) * 0.7079f;
}
RE_HOOK(0x0059A748, salCalcVolume);

// 0059a66c
void __fastcall hwdSetVolume(u8 v, u32 vol, u32 pan, u32 span, u32 auxVol)
{
    switch (g_hwEngine) {
    case 0:
        // engine 0 has two gains only: the voice record's gainL (+0x28) and gainR (+0x2c)
        salFpu_CalcVolPan((f32*)((u8*)FPU_VOICE(v) + 0x28), (f32*)((u8*)FPU_VOICE(v) + 0x2c), vol, pan);
        break;
    case 1: {
        f32 left, right, surround, aux;
        salCalcVolume(&left, &right, &surround, &aux, vol, pan, span, auxVol);
        salSetGains(v, (s16)lrintf(right * g_salGainScale), (s16)lrintf(left * g_salGainScale),
                    (s16)lrintf(surround * g_salGainScale), (s16)lrintf(aux * g_salGainScale));
        break;
    }
    }
}
RE_HOOK(0x0059A66C, hwdSetVolume);

// 0059a999: hard stop, no declick
void __fastcall hwdOff(u8 v)
{
    switch (g_hwEngine) {
    case 0: FPU_FIELD(v, 0x16, u8) = 0; break;
    case 1: salOff(v); break;
    }
}
RE_HOOK(0x0059A999, hwdOff);

// 0059a9d9: samples played
u32 __fastcall hwdGetPos(u8 v)
{
    switch (g_hwEngine) {
    case 0: return (FPU_FIELD(v, 0x18, u32) - FPU_FIELD(v, 0x00, u32)) >> 1;
    case 1: return salGetPos(v);
    }
    return 0;
}
RE_HOOK(0x0059A9D9, hwdGetPos);

// 0059aa30: always selects engine 1 (the original writes the selector and then switches on it; the engine-0
// case, which allocates the two float buses and calls salFpu_Init, is kept). The result is 3 (engine other than
// 0 / 1), 0 (engine 0 initialised), or salInit's.
u8 __fastcall hwdInit(void* fpuVoices, u16 numVoices, u32 rate, u32 format, u8 flags, u32 bufSamples,
                      u32 auxEnable, u32 quality)
{
    u8 result = 3;
    g_hwEngine = 1;
    switch (g_hwEngine) {
    case 0: {
        u32 size = bufSamples << 3;                 // two buses of bufSamples stereo float frames
        g_salFpuBusMem = game_malloc(size);
        if (g_salFpuBusMem) {
            salFpu_Init(fpuVoices, numVoices, rate, format, flags, g_salFpuBusMem, (u8*)g_salFpuBusMem + (size >> 1));
            result = 0;
        }
        break;
    }
    case 1:
        g_salFpuBusMem = NULL;
        result = salInit(numVoices, rate, bufSamples, auxEnable, quality);
        break;
    }
    return result;
}
RE_HOOK(0x0059AA30, hwdInit);

// 0059aae9
void __cdecl hwdExit(void)
{
    switch (g_hwEngine) {
    case 0: salFpu_Exit(); break;
    case 1: salExit(); break;
    }
    if (g_salFpuBusMem) game_free(g_salFpuBusMem);
}
RE_HOOK(0x0059AAE9, hwdExit);

// ---------------------------------------------------------------- hw

// 00598530: recursive lock on the mixer semaphore (the count is not per-thread).
void __cdecl hwDisableIrq(void)
{
    if (g_hwIrqLockCount == 0) WaitForSingleObject(g_dsMixSemaphore, INFINITE);
    g_hwIrqLockCount++;
}
RE_HOOK(0x00598530, hwDisableIrq);

// 0059855b
void __cdecl hwEnableIrq(void)
{
    g_hwIrqLockCount--;
    if (g_hwIrqLockCount == 0) ReleaseSemaphore(g_dsMixSemaphore, 1, NULL);
}
RE_HOOK(0x0059855B, hwEnableIrq);

// 0059838a: chunk = rate/50 rounded down to 16 frames; starts the mixer; fills g_hwInfo.
u8 __fastcall hw_InitMixer(u32 rate, u8 stereo, u8 bits, u32 bufferFrames, u16 voices, u8 flag, u16 numStudios,
                           u32 outputMode)
{
    g_hwChunkFrames = rate / 50 & 0xfffffff0u;
    u8 r = hwdInit((void*)g_salFpuCtx, voices, rate, bits == 16 ? 0x11 : 8, flag, bufferFrames, numStudios,
                   outputMode);
    if (r == 0) {
        g_hwInfo.rate = rate;
        g_hwInfo.stereo = stereo;
        g_hwInfo.bits = bits;
        strcpy(g_hwInfo.driverVersion, "DirectSound, V2.0 (Nov 10 1998)");
        g_dsFrameBytes = stereo ? (u32)bits >> 2 : (u32)bits >> 3;
        g_hwFramesMixed = 0;
        g_hwMixReady = 1;
    }
    return r;
}
RE_HOOK(0x0059838A, hw_InitMixer);

// 00598314: requests 16-bit stereo; returns 0 on success.
u8 __fastcall hwInit(void* hwnd, u32* rate, u16 voices, u8 flag, u16 numStudios, u32 outputMode)
{
    u8 bits = 16, stereo = 1;
    u32 bufferFrames;
    u8 r = ds_InitDirectSound(hwnd, rate, &stereo, &bits, &bufferFrames, g_hwInfo.deviceName);
    if (r == 0) r = hw_InitMixer(*rate, stereo, bits, bufferFrames, voices, flag, numStudios, outputMode);
    return r;
}
RE_HOOK(0x00598314, hwInit);

// 00598499: re-creates the buffers on the existing device (after hwSuspend).
u8 __fastcall hwReinit(u32* rate, u16 voices, u16 numStudios, u32 outputMode)
{
    u8 bits = 16, stereo = 1;
    u32 bufferFrames;
    u8 r = ds_CreateBuffers(rate, &stereo, &bits, &bufferFrames, g_hwInfo.deviceName);
    if (r == 0) r = hw_InitMixer(*rate, stereo, bits, bufferFrames, voices, 1, numStudios, outputMode);
    return r;
}
RE_HOOK(0x00598499, hwReinit);

// 0059850b
void __cdecl hwExit(void)
{
    g_hwMixReady = 0;
    ds_Shutdown();
    hwdExit();
}
RE_HOOK(0x0059850B, hwExit);

// 00598521: drop the buffers but keep the DirectSound device
void __cdecl hwSuspend(void)
{
    ds_ReleaseBuffers();
    hwdExit();
}
RE_HOOK(0x00598521, hwSuspend);

// 00598587
u8 __fastcall hwIsActive(u8 v) { return hwdIsActive(v); }
RE_HOOK(0x00598587, hwIsActive);

// 0059859a: always 0 on PC
u8 __cdecl hwVoiceInStartup(void) { return 0; }
RE_HOOK(0x0059859A, hwVoiceInStartup);

// 005985a1
void __fastcall hwInitSamplePlayback(u8 v, void* sampleInfo, u8 resetAdsr) { hwdSetupSample(v, sampleInfo, resetAdsr); }
RE_HOOK(0x005985A1, hwInitSamplePlayback);

// 005985c2: release time 17 ms, optionally key-off now
void __fastcall hwFastRelease(u8 v, u8 keyOff)
{
    hwdSetRelease(v, 0x11);
    if (keyOff) hwdBreak(v);
}
RE_HOOK(0x005985C2, hwFastRelease);

// 005985f3
void __fastcall hwBreak(u8 v) { hwdStop(v); }
RE_HOOK(0x005985F3, hwBreak);

// 00598606
void __fastcall hwSetADSR(u8 v, u16* adsr) { hwdSetADSR(v, adsr); }
RE_HOOK(0x00598606, hwSetADSR);

// 00598621 (studio argument unused)
void __fastcall hwStart(u8 v, u8 studio) { (void)studio; hwdStart(v, 1); }
RE_HOOK(0x00598621, hwStart);

// 00598636
void __fastcall hw_ClearAdsrState(u8 v) { hwdKeyOff(v); }
RE_HOOK(0x00598636, hw_ClearAdsrState);

// 00598649: empty on PC
void __cdecl hwSetPriority(void) {}
RE_HOOK(0x00598649, hwSetPriority);

// 00598654
void __fastcall hwSetPitch(u8 v, u16 pitch) { hwdSetPitch(v, pitch); }
RE_HOOK(0x00598654, hwSetPitch);

// 0059866f
void __fastcall hwSetVolume(u8 v, u32 a, u32 b, u32 c, u32 d) { hwdSetVolume(v, a, b, c, d); }
RE_HOOK(0x0059866F, hwSetVolume);

// 00598698
void __fastcall hwKeyOffFast(u8 v)
{
    if (hwdIsActive(v)) {
        hwdSetRelease(v, 0x11);
        hwdBreak(v);
    }
}
RE_HOOK(0x00598698, hwKeyOffFast);

// 005986c9
void __fastcall hwOff(u8 v) { hwdOff(v); }
RE_HOOK(0x005986C9, hwOff);

// 005986dc
void __fastcall hw_SetMixFlag(u8 flag) { g_salFpuReverbOn = flag; }
RE_HOOK(0x005986DC, hw_SetMixFlag);

// 005986ef, 005986fa, 00598712: empty on PC
void __fastcall hw_NopParam(u32 a) { (void)a; }
RE_HOOK(0x005986EF, hw_NopParam);
void __cdecl hw_Nop(void) {}
RE_HOOK(0x005986FA, hw_Nop);
void __fastcall hwFlushStream(void* buf, u32 n) { (void)buf; (void)n; }   // no-op on PC; takes a range
RE_HOOK(0x00598712, hwFlushStream);

// 005986ff
u32 __fastcall hwGetPos(u8 v) { return hwdGetPos(v); }
RE_HOOK(0x005986FF, hwGetPos);

// 00598722: copies buf[0..3] to buf[n..n+3] (interpolation guard past the loop end)
void __fastcall hw_CopyLoopGuard(s16* buf, s32 n)
{
    buf[n] = buf[0];
    buf[n + 1] = buf[1];
    buf[n + 2] = buf[2];
    buf[n + 3] = buf[3];
}
RE_HOOK(0x00598722, hw_CopyLoopGuard);

// 0059877e: no ARAM on PC
void* __fastcall hwTransAddr(void* addr) { return addr; }
RE_HOOK(0x0059877E, hwTransAddr);

// 0059878c
void __fastcall hw_SetOutputPaused(u8 paused) { g_dsPaused = paused; }
RE_HOOK(0x0059878C, hw_SetOutputPaused);

// 0059ab30
void __fastcall salMemSet(u8* dst, u8 val, u32 n)
{
    for (; n != 0; n--) *dst++ = val;
}
RE_HOOK(0x0059AB30, salMemSet);

// 0058b990 / 0058b9a7: wrappers of the game's CRT malloc/free
void* __fastcall salMalloc(u32 size) { return game_malloc(size); }
RE_HOOK(0x0058B990, salMalloc);
void __fastcall salFree(void* p) { game_free(p); }
RE_HOOK(0x0058B9A7, salFree);
