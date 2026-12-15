// lib/musyx/sal: "sal" software mixer, ENGINE 1 (the live one), 0059ab6c-0059cdd5.
// (Engine 0, the x87 assembly mixer at 00598cd9-00599d44, is dead code.)
//
// Model: 64 voices, each reads raw PCM16 at a 16.16 pitch step, runs a linear ADSR envelope and a
// per-bus gain ramp, and is summed into four buses (right, left, surround, aux). One call to
// salMix renders `numSamples` stereo frames. Surround is folded into R/L one tick late (two
// buffers toggled each call); the aux bus is written into a ring and never read. A "declick" DC
// term (what a voice was outputting when it was stopped) is added to the buses and decays 3%/tick.
//
// Two numeric paths, chosen once by g_salUseFloat (set in salInit):
//   MMX (g_salUseFloat == 0, quality 0 on a CPU with MMX): s16 buses, Q15 4-tap interpolation.
//   float (everything else): f32 buses; kernels Q0..Q3 = {4-tap, 4-tap R/L only, nearest, nearest R/L only}.
// The per-voice kernels (salMixVoiceMMX / Q0..Q3) and the MMX bus init/output stay
// original code; this file holds the control functions, the envelope, and the per-tick driver.
//
// Convention: __fastcall (voice index in ECX, 2nd arg EDX, rest on the stack); the kernels are cdecl
// with one stack argument (SalMixParams*).
#include "re/hook.h"

#include <stdint.h>
#include <string.h>
#include <math.h>

// Declick accumulators hold floats or (MMX mode) s32; access them through an aliasing-safe type.
typedef int32_t __attribute__((may_alias)) AliasS32;
typedef int16_t __attribute__((may_alias)) AliasS16;
typedef float   __attribute__((may_alias)) AliasF32;


typedef struct SalVoice SalVoice;
struct SalVoice {               // 0x70 bytes, g_salVoices @ 007bfa20 (64 voices)
    uint8_t  active;
    uint8_t  envState;          // 0 attack, 1 decay, 2 sustain, 3 release
    uint8_t  keyOn;
    uint8_t  snapGains;         // set by salStart: first tick uses the target gains without ramping
    int16_t* base;              // PCM16 data
    uint32_t posInt;            // sample index
    uint32_t posFrac;           // 32-bit fraction
    uint32_t loopStart;
    uint32_t end;
    uint32_t loopLength;        // 0 = one shot
    uint32_t pitch;             // 16.16 step, at most 0x40000
    int16_t  gain[4];           // Q15: right, left, surround, aux
    int32_t  curGain[4];        // gain * envLevel at the end of the last tick (ramp start)
    uint16_t attackMs;
    uint16_t decayMs;
    uint32_t sustain;           // 16.16
    uint16_t releaseMs;
    uint8_t  pad42[2];
    uint32_t envLevel;          // 16.16
    uint32_t releaseFrom;
    uint32_t envTime;           // ms in 16.16 within the current phase
    uint32_t lastOut[8];        // float path: last sample*gain per bus (f32[4]); MMX: s16 data
};
_Static_assert(sizeof(SalVoice) == 0x70, "SalVoice");

typedef struct HwSampleInfo HwSampleInfo;
struct HwSampleInfo {           // sndStream / hw sample descriptor (HW_SAMPLEINFO)
    uint32_t info;
    int16_t* base;
    uint32_t start;
    uint32_t end;
    uint32_t loopStart;
    uint32_t loopLength;
};

// Per-voice kernel parameter block, built on salMix's stack (0xd0 bytes: the MMX kernel writes
// 32 bytes of lastOut).
typedef struct SalMixParams SalMixParams;
struct SalMixParams {
    union {
        struct { float gain[4]; float step[4]; } f;          // float: gain, per-4-sample step
        struct { int32_t gain[16]; int32_t step[16]; } i;    // MMX: staggered per-sample gains
    };
    int16_t* sample;
    void*    busRight;
    void*    busLeft;
    void*    busSurround;
    void*    busAux;
    uint32_t wrapAt;            // loopStart+loopLength, or end+8 when not looping
    uint32_t wrapTo;            // loopStart, or end
    uint32_t stepInt;
    uint32_t stepFrac;
    uint32_t posInt;
    uint32_t posFrac;
    uint32_t numSamples;        // multiple of 4
    uint32_t lastOut[8];
};
_Static_assert(sizeof(SalMixParams) == 0xD0, "SalMixParams");


#define g_salVoices     RE_ARRAY(0x007BFA20, SalVoice)
#define g_salNumVoices  RE_GLOBAL(0x007C1620, uint32_t)
#define g_salBusRight   RE_GLOBAL(0x007C1624, void*)
#define g_salBusLeft    RE_GLOBAL(0x007C1628, void*)
#define g_salBusSurround RE_ARRAY(0x007C162C, void*)     // [2], double buffered
#define g_salBusAux     RE_ARRAY(0x007C1634, void*)      // [64] ring
#define g_salSurroundToggle RE_GLOBAL(0x007C1738, uint8_t)
#define g_salAuxRingIdx RE_GLOBAL(0x007C1739, uint8_t)
#define g_salAuxRingCount RE_GLOBAL(0x007C173A, uint8_t)
#define g_salUseFloat   RE_GLOBAL(0x007C173B, uint8_t)   // 0 = MMX path
#define g_salQuality    RE_GLOBAL(0x007C173C, uint8_t)
#define g_salTickMs     RE_GLOBAL(0x007C1740, uint32_t)  // ms per tick, 16.16
#define g_salDeclick    RE_ARRAY(0x007C1750, float)      // [4]; s32 in MMX mode
#define g_hwOutputRate  RE_GLOBAL(0x006E1B74, uint32_t)
#define g_salDeclickDecayF RE_GLOBAL(0x0064197C, float)  // 0.97

// Kernels and MMX helpers that stay original.
RE_FUNC(0x0059BCA4, void, __cdecl, salBusInitMMX, (uint32_t n));
RE_FUNC(0x0059B9C9, void, __cdecl, salMixVoiceMMX, (SalMixParams* p));
RE_FUNC(0x0059C530, void, __cdecl, salMixVoiceQ0, (SalMixParams* p));
RE_FUNC(0x0059CDD5, void, __cdecl, salMixVoiceQ1, (SalMixParams* p));
RE_FUNC(0x0059C8FD, void, __cdecl, salMixVoiceQ2, (SalMixParams* p));
RE_FUNC(0x0059CBE6, void, __cdecl, salMixVoiceQ3, (SalMixParams* p));
RE_FUNC(0x0059AE19, void, __fastcall, salOutMMX, (int16_t* out, uint32_t n));
RE_FUNC(0x0059AE89, void, __cdecl, salOutFloat, (int16_t* out, uint32_t n));

// ---------------------------------------------------------------- envelope

// 0059af20
void __fastcall salEnvReset(SalVoice* v)
{
    v->envState = 0;
    v->envTime = 0;
    v->envLevel = 0;
}
RE_HOOK(0x0059AF20, salEnvReset);

// 0059b12e: a + ((b - a) * t) >> 16, with a 64-bit product. t is a 16.16 fraction.
int32_t __cdecl salLerp16(int32_t t16, int32_t a, int32_t b)
{
    int64_t prod = (int64_t)(int32_t)((uint32_t)b - (uint32_t)a) * t16;
    return (int32_t)((uint32_t)(prod >> 16) + (uint32_t)a);
}
RE_HOOK(0x0059B12E, salLerp16);

// 0059af46: advance one voice's envelope by one tick. Returns 0 once the release has finished
// (the voice can be freed), 1 otherwise. Linear attack/decay/release, times in ms (16.16).
uint8_t __fastcall salEnvUpdate(uint8_t voice)
{
    SalVoice* v = &g_salVoices[voice];
    bool release = false;       // start the release (from states 0-2)
    bool decay = false;

    switch (v->envState) {
    case 0:
        v->envTime += g_salTickMs;
        if (v->keyOn) {
            if ((v->envTime >> 16) < v->attackMs) {
                v->envLevel = v->envTime / v->attackMs;
                return 1;
            }
            v->envState = 1;
            v->envTime -= (uint32_t)v->attackMs << 16;
            decay = true;
        } else {
            release = true;
        }
        break;
    case 1:
        v->envTime += g_salTickMs;
        if (v->keyOn) decay = true; else release = true;
        break;
    case 2:
        if (v->keyOn) return 1;
        release = true;
        break;
    case 3:
        v->envTime += g_salTickMs;       // release continues below
        break;
    default:
        return 1;
    }

    if (decay) {
        if ((v->envTime >> 16) < v->decayMs) {
            v->envLevel = (uint32_t)salLerp16((int32_t)(v->envTime / v->decayMs), 0x10000, (int32_t)v->sustain);
            return 1;
        }
        v->envState = 2;
        v->envLevel = v->sustain;
        if (v->keyOn) return 1;      // sustain
        release = true;
    }
    if (release) {
        v->envState = 3;
        v->envTime = 0;
        v->releaseFrom = v->envLevel;
    }
    if ((v->envTime >> 16) < v->releaseMs) {
        v->envLevel = (uint32_t)salLerp16((int32_t)(v->envTime / v->releaseMs), (int32_t)v->releaseFrom, 0);
        return 1;
    }
    v->envLevel = 0;
    return 0;
}
RE_HOOK(0x0059AF46, salEnvUpdate);

// 0059b156: force the release phase from the current level.
void __fastcall salVoiceBreak(uint8_t voice)
{
    SalVoice* v = &g_salVoices[voice];
    v->envTime = 0;
    v->envState = 3;
    v->releaseFrom = v->envLevel;
}
RE_HOOK(0x0059B156, salVoiceBreak);

// ---------------------------------------------------------------- voice control

// 0059c03d
uint8_t __fastcall salIsActive(uint8_t voice) { return g_salVoices[voice].active; }
RE_HOOK(0x0059C03D, salIsActive);

// 0059c059: ECX = voice, EDX = sample info, stack = resetADSR. Default envelope: instant attack
// and decay, full sustain, 40 ms release.
void __fastcall salSetupSample(uint8_t voice, HwSampleInfo* info, uint8_t resetADSR)
{
    SalVoice* v = &g_salVoices[voice];
    if (resetADSR) {
        v->attackMs = 0;
        v->decayMs = 0;
        v->sustain = 0x10000;
        v->releaseMs = 0x28;
    }
    v->base = info->base;
    v->posInt = info->start;
    v->posFrac = 0;
    v->loopStart = info->loopStart;
    v->end = info->end;
    v->loopLength = info->loopLength;
}
RE_HOOK(0x0059C059, salSetupSample);

// 0059c156: pitch in 4.12 fixed point (4096 = original rate); stored 16.16, capped at 4x.
void __fastcall salSetPitch(uint8_t voice, uint16_t pitch4_12)
{
    g_salVoices[voice].pitch = pitch4_12 <= 0x4000 ? (uint32_t)pitch4_12 << 4 : 0x40000;
}
RE_HOOK(0x0059C156, salSetPitch);

// 0059c1aa
void __fastcall salStart(uint8_t voice)
{
    SalVoice* v = &g_salVoices[voice];
    v->keyOn = 1;
    salEnvReset(v);
    v->snapGains = 1;
    v->active = 1;
    memset(v->lastOut, 0, 0x20);
}
RE_HOOK(0x0059C1AA, salStart);

// 0059c333: acc += v with saturation to the s32 range (MMX-mode declick accumulator).
void __fastcall salSatAdd32(AliasS32* acc, int16_t v)
{
    int64_t sum = (int64_t)*acc + v;
    *acc = sum > 0x7FFFFFFF ? 0x7FFFFFFF : sum < -0x7FFFFFFFLL - 1 ? (int32_t)0x80000000 : (int32_t)sum;
}
RE_HOOK(0x0059C333, salSatAdd32);

// 0059c21f: stop a voice and keep its last output as a decaying DC offset (anti-click).
// MMX mode: the last s16 of each bus (lastOut +6, +0xe, +0x16, +0x1e) into the s32 accumulators;
// float mode: the f32 last outputs.
void __fastcall salStop(uint8_t voice)
{
    SalVoice* v = &g_salVoices[voice];
    if (!g_salUseFloat) {
        const uint8_t* lo = (const uint8_t*)v->lastOut;
        for (int i = 0; i < 4; ++i)
            salSatAdd32((AliasS32*)&g_salDeclick[i], *(const AliasS16*)(lo + 6 + 8 * i));
    } else {
        const AliasF32* lo = (const AliasF32*)v->lastOut;
        for (int i = 0; i < 4; ++i) g_salDeclick[i] += lo[i];
    }
    v->active = 0;
}
RE_HOOK(0x0059C21F, salStop);

// 0059c3c4: stop without declick.
void __fastcall salOff(uint8_t voice) { g_salVoices[voice].active = 0; }
RE_HOOK(0x0059C3C4, salOff);

// 0059c3e1: ECX = voice, EDX = right, stack = left, surround, aux (Q15).
void __fastcall salSetGains(uint8_t voice, int16_t right, int16_t left, int16_t surround, int16_t aux)
{
    SalVoice* v = &g_salVoices[voice];
    v->gain[0] = right;
    v->gain[1] = left;
    v->gain[2] = surround;
    v->gain[3] = aux;
}
RE_HOOK(0x0059C3E1, salSetGains);

// 0059c44e: adsr = {attackMs, decayMs, sustain (12-bit), releaseMs}.
void __fastcall salSetADSR(uint8_t voice, const uint16_t* adsr)
{
    SalVoice* v = &g_salVoices[voice];
    v->attackMs = adsr[0];
    v->decayMs = adsr[1];
    v->sustain = (uint32_t)adsr[2] << 4;
    v->releaseMs = adsr[3];
}
RE_HOOK(0x0059C44E, salSetADSR);

// 0059c4c6
void __fastcall salSetRelease(uint8_t voice, uint16_t releaseMs) { g_salVoices[voice].releaseMs = releaseMs; }
RE_HOOK(0x0059C4C6, salSetRelease);

// 0059c4ed
void __fastcall salKeyOff(uint8_t voice) { g_salVoices[voice].keyOn = 0; }
RE_HOOK(0x0059C4ED, salKeyOff);

// 0059c50a: playback position in samples.
uint32_t __fastcall salGetPos(uint8_t voice) { return g_salVoices[voice].posInt; }
RE_HOOK(0x0059C50A, salGetPos);

// ---------------------------------------------------------------- float-path bus helpers

// 0059beac: R = dc0 - surroundPrev, L = dc1 + surroundPrev, surroundCur = dc2, aux = dc3.
void __cdecl salBusInitFloat(uint32_t n)
{
    float dc0 = g_salDeclick[0], dc1 = g_salDeclick[1], dc2 = g_salDeclick[2], dc3 = g_salDeclick[3];
    float* r = (float*)g_salBusRight;
    float* l = (float*)g_salBusLeft;
    float* aux = (float*)g_salBusAux[g_salAuxRingIdx];
    float* surCur = (float*)g_salBusSurround[g_salSurroundToggle];
    const float* surPrev = (const float*)g_salBusSurround[g_salSurroundToggle ^ 1];
    for (uint32_t i = 0; i < n; ++i) {
        float s = surPrev[i];
        r[i] = dc0 - s;
        l[i] = dc1 + s;
        surCur[i] = dc2;
        aux[i] = dc3;
    }
}
RE_HOOK(0x0059BEAC, salBusInitFloat);

// 0059bfec: dc = rint(dc * 0.97) (fistp rounding, kept as a float).
void __cdecl salDeclickDecayFloat()
{
    for (int i = 3; i >= 0; --i) g_salDeclick[i] = (float)lrintf(g_salDeclick[i] * g_salDeclickDecayF);
}
RE_HOOK(0x0059BFEC, salDeclickDecayFloat);

// 0059bf99: MMX mode: the accumulators are s32; dc = (dc * 0xF850) >> 16 (0.97), arithmetic shift.
void __cdecl salDeclickDecayMMX()
{
    AliasS32* dc = (AliasS32*)g_salDeclick;
    for (int i = 0; i < 4; ++i) dc[i] = (int32_t)(((int64_t)dc[i] * 0xF850) >> 16);
}
RE_HOOK(0x0059BF99, salDeclickDecayMMX);

// ---------------------------------------------------------------- per-tick driver

// 0059b193: render `numSamples` stereo frames into `out` (s16 interleaved). ECX = numSamples
// (a multiple of 4), EDX = out. Returns 1 when the aux ring wrapped this tick, else 0.
uint32_t __fastcall salMix(uint32_t numSamples, int16_t* out)
{
    g_salTickMs = ((numSamples << 16) / g_hwOutputRate) * 1000;
    if (!g_salUseFloat) salBusInitMMX(numSamples);
    else salBusInitFloat(numSamples);

    for (uint32_t vi = 0; vi < g_salNumVoices; ++vi) {
        SalVoice* v = &g_salVoices[vi];
        if (!v->active) continue;

        SalMixParams p;
        p.busRight = g_salBusRight;
        p.busLeft = g_salBusLeft;
        p.busSurround = g_salBusSurround[g_salSurroundToggle];
        p.busAux = g_salBusAux[g_salAuxRingIdx];
        p.numSamples = numSamples;

        uint8_t alive = salEnvUpdate((uint8_t)vi);

        // Target gains for the end of this tick: Q15 gain * 16.16 envelope level (unity = 2^31).
        int32_t target[4];
        for (int b = 0; b < 4; ++b) target[b] = (int32_t)((uint32_t)(int32_t)v->gain[b] * v->envLevel);
        if (v->snapGains)
            for (int b = 0; b < 4; ++b) v->curGain[b] = target[b];

        if (!g_salUseFloat) {
            // Integer ramp: per-sample step, staggered over lanes 0..3 so the kernel can do 4 at a time.
            int32_t cur[4], step[4];
            for (int b = 0; b < 4; ++b) {
                cur[b] = v->curGain[b];
                step[b] = (int32_t)((uint32_t)target[b] - (uint32_t)cur[b]) / (int32_t)numSamples;
            }
            for (int k = 0; k < 4; ++k)
                for (int b = 0; b < 4; ++b) {
                    p.i.gain[b * 4 + k] = cur[b];
                    p.i.step[b * 4 + k] = step[b] << 2;
                    cur[b] = (int32_t)((uint32_t)cur[b] + (uint32_t)step[b]);
                }
        } else {
            float scale = 4.0f / ((float)numSamples * 2147483648.0f);   // per-4-sample step / 2^31
            for (int b = 0; b < 4; ++b) {
                p.f.step[b] = (float)(int32_t)((uint32_t)target[b] - (uint32_t)v->curGain[b]) * scale;
                p.f.gain[b] = (float)v->curGain[b] * 4.656612873077393e-10f;   // 2^-31
            }
        }
        for (int b = 0; b < 4; ++b) v->curGain[b] = target[b];

        // Looping: wrap at loop end while the key is held (or the loop lies inside the sample).
        if (v->loopLength == 0 || (v->keyOn == 0 && v->loopStart + v->loopLength < v->end)) {
            p.wrapAt = v->end + 8;
            p.wrapTo = v->end;
            if (v->end <= v->posInt + numSamples) alive = 0;      // runs off the end this tick
        } else {
            p.wrapAt = v->loopStart + v->loopLength;
            p.wrapTo = v->loopStart;
        }
        p.sample = v->base;
        p.stepInt = v->pitch >> 16;
        p.stepFrac = v->pitch << 16;
        p.posInt = v->posInt;
        p.posFrac = v->posFrac;

        if (!g_salUseFloat) {
            salMixVoiceMMX(&p);
            // The original copies 8 dwords (32 bytes of s16 last outputs).
            memcpy(v->lastOut, p.lastOut, sizeof v->lastOut);
        } else {
            switch (g_salQuality) {
            case 0: salMixVoiceQ0(&p); break;
            case 1: salMixVoiceQ1(&p); p.lastOut[3] = 0; p.lastOut[2] = 0; break;
            case 2: salMixVoiceQ2(&p); break;
            case 3: salMixVoiceQ3(&p); p.lastOut[3] = 0; p.lastOut[2] = 0; break;
            }
            for (int b = 0; b < 4; ++b) v->lastOut[b] = p.lastOut[b];
        }
        v->posInt = p.posInt;
        v->posFrac = p.posFrac;
        v->snapGains = 0;
        v->active = alive;
    }

    if (!g_salUseFloat) {
        salDeclickDecayMMX();
        salOutMMX(out, numSamples);
    } else {
        salDeclickDecayFloat();
        salOutFloat(out, numSamples);
    }
    g_salSurroundToggle ^= 1;
    uint32_t next = (uint32_t)g_salAuxRingIdx + 1;
    g_salAuxRingIdx = (uint8_t)(next % g_salAuxRingCount);
    return next / g_salAuxRingCount;
}
RE_HOOK(0x0059B193, salMix);

// ---------------------------------------------------------------- init / exit

#define g_hwChunkFramesInit RE_GLOBAL(0x007CCBCC, uint32_t)
#define g_salBusMem         RE_GLOBAL(0x007C1734, void*)
#define g_salQualityMap     RE_ARRAY(0x00641974, uint8_t)
#define g_salInterpTabQ15   RE_ARRAY(0x00641574, int16_t)
#define g_salInterpTabF     RE_ARRAY(0x007BF220, float)
RE_FUNC(0x0059F720, void*, __cdecl, sal_malloc, (uint32_t size));
RE_FUNC(0x005A00F0, void, __cdecl, sal_free, (void* p));

// 00599da2: cpuid(1).EDX bit 23
uint8_t __cdecl hwCpuHasMMX(void)
{
    unsigned a, b, c, d;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1));
    return (d & 0x800000) != 0;
}
RE_HOOK(0x00599DA2, hwCpuHasMMX);

// 0059ab6c: pick the numeric path, allocate the buses, clear the aux ring. Returns 0, or 3 when out of memory.
// auxEnable gives 64 aux ring slots, otherwise 1. quality&3 indexes {0,1,2,3}; quality 0 with MMX is the
// integer path, anything else is float.
uint8_t __fastcall salInit(uint32_t numVoices, uint32_t rate, uint32_t bufSamplesIgnored, uint32_t auxEnable,
                           uint32_t quality)
{
    (void)bufSamplesIgnored;
    uint32_t chunk = g_hwChunkFramesInit;
    g_salAuxRingCount = auxEnable ? 0x40 : 1;
    g_salQuality = g_salQualityMap[quality & 3];
    if (g_salQuality == 0) g_salUseFloat = hwCpuHasMMX() ? 0 : 1;
    else g_salUseFloat = 1;
    uint32_t w = g_salUseFloat ? 4 : 2;     // bytes per bus sample
    uint32_t busBytes = w * chunk;
    g_salBusMem = sal_malloc(busBytes * (g_salAuxRingCount + 4));
    if (!g_salBusMem) return 3;
    g_salBusLeft = (uint8_t*)g_salBusMem + busBytes;
    g_salBusSurround[0] = (uint8_t*)g_salBusMem + busBytes * 2;
    g_salBusSurround[1] = (uint8_t*)g_salBusMem + busBytes * 3;
    g_hwOutputRate = rate;
    g_salBusRight = g_salBusMem;
    for (uint32_t i = 0; i < g_salAuxRingCount; i++) {
        g_salBusAux[i] = (uint8_t*)g_salBusMem + (i + 4) * busBytes;
        memset(g_salBusAux[i], 0, busBytes);
    }
    g_salAuxRingIdx = 0;
    g_salSurroundToggle = 0;
    g_salNumVoices = numVoices;
    memset(g_salBusSurround[0], 0, busBytes);
    memset(g_salBusSurround[1], 0, busBytes);
    for (uint32_t i = 0; i < g_salNumVoices; i++) g_salVoices[i].active = 0;
    g_salDeclick[0] = 0;
    g_salDeclick[1] = 0;
    g_salDeclick[2] = 0;
    g_salDeclick[3] = 0;
    if (g_salUseFloat)
        for (uint32_t i = 0; i < 0x200; i++) g_salInterpTabF[i] = (float)(int)g_salInterpTabQ15[i] * (1.0f / 32768.0f);
    return 0;
}
RE_HOOK(0x0059AB6C, salInit);

// 0059ae06
void __cdecl salExit(void) { sal_free(g_salBusMem); }
RE_HOOK(0x0059AE06, salExit);
