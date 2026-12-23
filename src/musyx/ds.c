// lib/musyx/ds: DirectSound output driver (00597280-0059824f). A streaming secondary buffer is filled from
// a mirror buffer. Every ~40 ms a notification thread (or a multimedia timer, when the driver has no
// position notifications) calls ds_MixTick, which runs the MusyX per-chunk handlers and the mixer for
// the bytes the play cursor has consumed.
#include <windows.h>
#include <string.h>
#include "musyx/lib.h"
#include "pc/option_pages.h"

#define g_sndActive          RE_GLOBAL(0x006E1940, u8)
RE_VAR(0x006E1948, void *, g_dsLockPtr1);
RE_VAR_DEF(0x006E1948, 0x4, void *, g_dsLockPtr1);
RE_VAR(0x006E194C, void *, g_dsLockPtr2);
RE_VAR_DEF(0x006E194C, 0x4, void *, g_dsLockPtr2);
#define g_dsLockBytes1       RE_GLOBAL(0x006E1950, u32)
#define g_dsLockBytes2       RE_GLOBAL(0x006E1954, u32)
#define g_dsIsNT             RE_GLOBAL(0x006E1958, u8)
RE_VAR(0x006E195C, HANDLE, g_dsMixSemaphore);
RE_VAR_DEF(0x006E195C, 0x4, HANDLE, g_dsMixSemaphore);
#define g_dsFpuControlWord   RE_GLOBAL(0x006E1960, u32)
#define g_dsPaused           RE_GLOBAL(0x006E1964, u8)
#define g_dsFrameBytes       RE_GLOBAL(0x006E1968, u32)
#define g_dsWriteCursor      RE_GLOBAL(0x006E196C, u32)
RE_VAR(0x006E1970, void *, g_dsMixBuffer);
RE_VAR_DEF(0x006E1970, 0x4, void *, g_dsMixBuffer);
#define g_hwFramesMixed      RE_GLOBAL(0x006E1974, u32)
#define g_dsTimerId          RE_GLOBAL(0x006E1978, u32)
#define g_dsTimerPeriodMs    RE_GLOBAL(0x006E197C, u32)
#define g_dsTimerNeedsFpuInit RE_GLOBAL(0x006E1980, u8)
#define g_dsUseNotify        RE_GLOBAL(0x006E1981, u8)
RE_VAR(0x006E1984, HANDLE, g_dsReentryGuard);
RE_VAR_DEF(0x006E1984, 0x4, HANDLE, g_dsReentryGuard);
RE_VAR(0x006E1988, HANDLE, g_dsNotifyThread);
RE_VAR_DEF(0x006E1988, 0x4, HANDLE, g_dsNotifyThread);
RE_VAR(0x006E198C, DWORD, g_dsNotifyThreadId);
RE_VAR_DEF(0x006E198C, 0x4, DWORD, g_dsNotifyThreadId);
#define g_dsNumNotify        RE_GLOBAL(0x006E1990, u32)
RE_VAR(0x006E1994, DS_POSITIONNOTIFY *, g_dsNotifyPositions);
RE_VAR_DEF(0x006E1994, 0x4, DS_POSITIONNOTIFY *, g_dsNotifyPositions);
RE_VAR(0x006E1998, HANDLE *, g_dsNotifyEvents);
RE_VAR_DEF(0x006E1998, 0x4, HANDLE *, g_dsNotifyEvents);
#define g_dsWriteAheadBytes  RE_GLOBAL(0x006E199C, u32)
#define g_hwMixReady         RE_GLOBAL(0x006E19A0, u8)
#define g_dsLockFailCount    RE_GLOBAL(0x006E19A4, u32)
#define g_dsRestoreFailCount RE_GLOBAL(0x006E19A8, u32)
#define g_dsLastTickQpc      RE_GLOBAL(0x006E19AC, u32)
#define g_dsMaxFramesPerTick RE_GLOBAL(0x007C1D60, u32)
#define g_dsProfTime_5953e5  RE_GLOBAL(0x007C1D64, u32)
#define g_dsDevices          ((DS_DEVICE_ENTRY*)RE_ADDR(0x007C1D80))
#define g_dsWaveFormat       RE_GLOBAL(0x007C2620, DS_WAVEFORMATEX)
#define g_dsProfTime_591484  RE_GLOBAL(0x007C2634, u32)
#define g_dsFramesThisTick   RE_GLOBAL(0x007C2638, u32)
#define g_dsProfTime_599df6  RE_GLOBAL(0x007C263C, u32)
RE_VAR(0x007C2640, SAL_FPU_VOICE[64], g_salFpuCtx);
RE_VAR(0x007C3B40, DS_IDirectSoundNotify *, g_dsNotify);
RE_VAR_DEF(0x007C3B40, 0x4, DS_IDirectSoundNotify *, g_dsNotify);
RE_VAR(0x007C3B44, DS_IDirectSoundBuffer *, g_dsPrimary);
RE_VAR_DEF(0x007C3B44, 0x4, DS_IDirectSoundBuffer *, g_dsPrimary);
RE_VAR(0x007C3B48, DS_IDirectSound *, g_dsDevice);
RE_VAR_DEF(0x007C3B48, 0x4, DS_IDirectSound *, g_dsDevice);
#define g_dsDeviceCount      RE_GLOBAL(0x007C3B4C, u16)
RE_VAR(0x007C3B50, DS_IDirectSoundBuffer *, g_dsSecondary);
RE_VAR_DEF(0x007C3B50, 0x4, DS_IDirectSoundBuffer *, g_dsSecondary);
#define g_dsSecondaryCaps    RE_GLOBAL(0x007C3B60, DS_BUFFERCAPS)
#define g_dsTickIntervalQpc  RE_GLOBAL(0x007C3B74, u32)
#define g_dsProfTime_58b1a1  RE_GLOBAL(0x007C3B78, u32)
#define g_dsSelectedDevice   RE_GLOBAL(0x007C3B7C, u16)
#define g_hwChunkFrames      RE_GLOBAL(0x007CCBCC, u32)

// The DLL does not link winmm: use the game's import slots.
typedef u32 (__stdcall *TimeFn1)(u32);
typedef u32 (__stdcall *TimeSetEventFn)(u32, u32, void*, uintptr_t, u32);
#define game_timeBeginPeriod RE_IMPORT(0x005BF2A4, TimeFn1, timeBeginPeriod, 4)
#define game_timeEndPeriod   RE_IMPORT(0x005BF2A0, TimeFn1, timeEndPeriod, 4)
#define game_timeKillEvent   RE_IMPORT(0x005BF294, TimeFn1, timeKillEvent, 4)
#define game_timeSetEvent    RE_IMPORT(0x005BF298, TimeSetEventFn, timeSetEvent, 20)

RE_FUNC(0x0059F720, void*, __cdecl, game_malloc, (u32 size));
RE_FUNC(0x005A00F0, void, __cdecl, game_free, (void* p));
RE_FUNC(0x005BB08A, s32, __stdcall, game_DirectSoundCreate, (void* guid, void* ppDS, void* outer));
RE_FUNC(0x005BB090, s32, __stdcall, game_DirectSoundEnumerateA, (void* cb, void* ctx));

#define IID_IDirectSoundNotify_addr RE_ADDR(0x005E5CF8)

void __cdecl s3dHandle(void);
void __cdecl seqHandle(void);
void __cdecl synthHandle(void);
void __cdecl streamHandle(void);
void __cdecl streamFixGuards(void);
void __fastcall hwdMix(void* fpuVoices, u32 numSamples, s16* out);

// COM call through a vtable slot, typed per use.
#define COM(obj, slot, sig, ...) (((sig)((obj)->vtbl->slot))((obj), ##__VA_ARGS__))
typedef s32 (__stdcall *COM_a0)(void*);
typedef s32 (__stdcall *COM_a1)(void*, void*);
typedef s32 (__stdcall *COM_a2)(void*, void*, void*);
typedef s32 (__stdcall *COM_a3p)(void*, void*, void*, void*);   // CreateSoundBuffer(desc, out, pUnkOuter)
typedef s32 (__stdcall *COM_a3)(void*, u32, u32, u32);
typedef s32 (__stdcall *COM_a1i)(void*, s32);
typedef s32 (__stdcall *COM_lock)(void*, u32, u32, void*, void*, void*, void*, u32);
typedef s32 (__stdcall *COM_unlock)(void*, void*, u32, void*, u32);
typedef s32 (__stdcall *COM_setnotify)(void*, u32, void*);


// 005970f6: disabled MusyX API entry, never called
u8 __fastcall ds_StubReturnFalse(u32 a, u16 b, u32 c, u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}
RE_HOOK(0x005970F6, ds_StubReturnFalse);

// 00597280: restore a lost buffer, start/stop it for the pause flag, and work out how many bytes the
// mixer must produce to stay write-ahead bytes in front of the play cursor
u8 __fastcall ds_GetWritableBytes(void** outMixBuf, u32* outBytes)
{
    u32 status;
    COM(g_dsSecondary, GetStatus, COM_a1, &status);
    if ((status & 2) && COM(g_dsSecondary, Restore, COM_a0) != 0) {
        g_dsRestoreFailCount++;
        return 0;
    }
    COM(g_dsSecondary, GetStatus, COM_a1, &status);
    if (!(status & 1)) {
        if (g_dsPaused) return 0;
        ((s32(__stdcall*)(void*, u32, u32, u32))g_dsSecondary->vtbl->Play)(g_dsSecondary, 0, 0, 1);
        g_dsWriteCursor = 0;
    } else if (g_dsPaused) {
        COM(g_dsSecondary, Stop, COM_a0);
        return 0;
    }
    u32 play, write;
    if (COM(g_dsSecondary, GetCurrentPosition, COM_a2, &play, &write) == 0) {
#ifdef RE_ENHANCEMENTS
        // Fallen behind the play cursor (a long stall): go on at the write cursor. The original takes that for a nearly
        // full buffer and repeats old sound until the play cursor has gone all the way round.
        u32 size = g_dsSecondaryCaps.dwBufferBytes;
        if ((g_dsWriteCursor + size - play) % size > g_dsWriteAheadBytes * 2)
            g_dsWriteCursor = write - write % g_dsWaveFormat.nBlockAlign;
#endif
        u32 wc = g_dsWriteCursor;
        if (wc < play) wc += g_dsSecondaryCaps.dwBufferBytes;
        s32 n = (s32)(play + g_dsWriteAheadBytes - wc);
        if (n > 0) {
            s32 block = g_dsWaveFormat.nBlockAlign;
            *outMixBuf = g_dsMixBuffer;
            *outBytes = (u32)(((n / block + 0xf) & 0xfffffff0) * block);
            return 1;
        }
    }
    return 0;
}
RE_HOOK(0x00597280, ds_GetWritableBytes);

// 00597549: dword copy, runs at least once
void __cdecl ds_CopyDwords(u32* dst, u32* src, u32 bytes)
{
    u32 n = bytes >> 2;
    do {
        *dst++ = *src++;
        n--;
    } while (n != 0);
}
RE_HOOK(0x00597549, ds_CopyDwords);

// 005973ef: copy bytes from the mirror buffer into the secondary buffer at the write cursor
u8 __fastcall ds_CommitMix(u32 bytes)
{
    if (bytes != 0) {
        if (((COM_lock)g_dsSecondary->vtbl->Lock)(g_dsSecondary, g_dsWriteCursor, bytes, &g_dsLockPtr1, &g_dsLockBytes1,
                                                  &g_dsLockPtr2, &g_dsLockBytes2, 0) == 0) {
            g_dsWriteCursor = (g_dsWriteCursor + bytes) % g_dsSecondaryCaps.dwBufferBytes;
            u32 rest = bytes;
            if (g_dsLockBytes1 != 0) {
                if (bytes < g_dsLockBytes1) {
                    ds_CopyDwords(g_dsLockPtr1, g_dsMixBuffer, bytes);
                    rest = 0;
                } else {
                    ds_CopyDwords(g_dsLockPtr1, g_dsMixBuffer, g_dsLockBytes1);
                    rest = bytes - g_dsLockBytes1;
                }
            }
            if (rest != 0) {
                u32* src = (u32*)((u8*)g_dsMixBuffer + g_dsLockBytes1);
                if (rest < g_dsLockBytes2) ds_CopyDwords(g_dsLockPtr2, src, rest);
                else ds_CopyDwords(g_dsLockPtr2, src, g_dsLockBytes2);
            }
            if (((COM_unlock)g_dsSecondary->vtbl->Unlock)(g_dsSecondary, g_dsLockPtr1, g_dsLockBytes1, g_dsLockPtr2,
                                                          g_dsLockBytes2) == 0)
                return 1;
        }
        g_dsLockFailCount++;
    }
    return 0;
}
RE_HOOK(0x005973EF, ds_CommitMix);

static u32 qpc_low(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.LowPart;
}

// 0059756e: one pump wake. Per mixer chunk: stream guards, sequencer, synth, mix, stream callbacks.
void __cdecl ds_MixTick(void)
{
    g_dsProfTime_599df6 = 0;
    g_dsProfTime_591484 = 0;
    g_dsProfTime_5953e5 = 0;
    u32 now = qpc_low();
    if (g_dsLastTickQpc == 0) g_dsTickIntervalQpc = 0;
    else g_dsTickIntervalQpc = now - g_dsLastTickQpc;
    g_dsLastTickQpc = now;
    if (!g_hwMixReady || !g_sndActive) return;

    u32 t0 = qpc_low();
    s3dHandle();
    u32 t1 = qpc_low();
    g_dsProfTime_58b1a1 = t1 - t0;

    void* mixBuf;
    u32 bytes;
    if (!ds_GetWritableBytes(&mixBuf, &bytes)) return;
    u32 left = bytes / g_dsFrameBytes - 1 + g_hwChunkFrames;
    g_dsFramesThisTick = left - left % g_hwChunkFrames;
    if (g_dsMaxFramesPerTick < g_dsFramesThisTick) g_dsMaxFramesPerTick = g_dsFramesThisTick;
    s32 done = 0;
    while (left >= g_hwChunkFrames) {
        streamFixGuards();
        u32 a = qpc_low();
        seqHandle();
        u32 b = qpc_low();
        synthHandle();
        u32 c = qpc_low();
        g_dsProfTime_5953e5 += b - a;
        g_dsProfTime_591484 += c - b;
        hwdMix(g_salFpuCtx, g_hwChunkFrames, (s16*)((u8*)mixBuf + done * g_dsFrameBytes));
        done += g_hwChunkFrames;
        g_hwFramesMixed += g_hwChunkFrames;
        left -= g_hwChunkFrames;
        u32 d = qpc_low();
        streamHandle();
        u32 e = qpc_low();
        g_dsProfTime_599df6 += e - d;
    }
#ifdef RE_ENHANCEMENTS   // the master volume of the audio page. Squared: half of the slider is heard as about half.
    const s32 volume = option_MasterVolume();
    if (volume < 127 && g_dsWaveFormat.wBitsPerSample == 16) {
        s16* p = (s16*)mixBuf;
        for (u32 i = 0; i < (u32)done * g_dsFrameBytes / 2; i++)
            p[i] = (s16)(p[i] * (volume * volume) / (127 * 127));
    }
#endif
    ds_CommitMix((u32)done * g_dsFrameBytes);
}
RE_HOOK(0x0059756E, ds_MixTick);

// 005977cc: single precision FPU for the mixing thread
void __cdecl ds_InitThreadFPU(void)
{
#ifdef __i386__
    __asm__ volatile("fninit");
    u16 cw;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    g_dsFpuControlWord = (g_dsFpuControlWord & 0xffff0000u) | cw;
    g_dsFpuControlWord &= 0xfffffcff;
    __asm__ volatile("fldcw %0" : : "m"(*(u16*)&g_dsFpuControlWord));
#endif
}
RE_HOOK(0x005977CC, ds_InitThreadFPU);

// 00597766: timeSetEvent fallback callback
void __stdcall ds_TimerProc(u32 uTimerID, u32 uMsg, u32 dwUser, u32 dw1, u32 dw2)
{
    (void)uTimerID; (void)uMsg; (void)dwUser; (void)dw1; (void)dw2;
    if (WaitForSingleObject(g_dsReentryGuard, 0) == 0) {
        WaitForSingleObject(g_dsMixSemaphore, INFINITE);
        if (g_dsTimerNeedsFpuInit) {
            ds_InitThreadFPU();
            g_dsTimerNeedsFpuInit = 0;
        }
        ds_MixTick();
        ReleaseSemaphore(g_dsMixSemaphore, 1, NULL);
        ReleaseSemaphore(g_dsReentryGuard, 1, NULL);
    }
}
RE_HOOK(0x00597766, ds_TimerProc);

// 005977f9: notification thread; ends when the stop event (last one) fires
DWORD __stdcall ds_NotifyThreadProc(void* param)
{
    (void)param;
    ds_InitThreadFPU();
    ((s32(__stdcall*)(void*, u32, u32, u32))g_dsSecondary->vtbl->Play)(g_dsSecondary, 0, 0, 1);
#ifdef RE_ENHANCEMENTS
    // Every 10 ms. The original waits for 200 events on NT, more than the 64 Windows allows: the wait fails at once and the
    // thread never sleeps.
    HANDLE stop = g_dsNotifyEvents[g_dsNumNotify];
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    while (WaitForSingleObject(stop, 10) == WAIT_TIMEOUT) {
        if (WaitForSingleObject(g_dsReentryGuard, 0) == 0) {
            WaitForSingleObject(g_dsMixSemaphore, INFINITE);
            int stopped = WaitForSingleObject(stop, 0) != WAIT_TIMEOUT;   // while waiting: the buffer is gone
            if (!stopped)
                ds_MixTick();
            ReleaseSemaphore(g_dsMixSemaphore, 1, NULL);
            if (stopped)
                return 0;
            ReleaseSemaphore(g_dsReentryGuard, 1, NULL);
        }
    }
    return 0;
#endif
    while (WaitForMultipleObjects(g_dsNumNotify + 1, g_dsNotifyEvents, FALSE, INFINITE) != g_dsNumNotify) {
        if (WaitForSingleObject(g_dsReentryGuard, 0) == 0) {
            WaitForSingleObject(g_dsMixSemaphore, INFINITE);
            ds_MixTick();
            ReleaseSemaphore(g_dsMixSemaphore, 1, NULL);
            ReleaseSemaphore(g_dsReentryGuard, 1, NULL);
        }
    }
    return 0;
}
RE_HOOK(0x005977F9, ds_NotifyThreadProc);

// 0059789b: set up position notifications every periodMs (positions are in frames, not bytes: original
// behaviour); fall back to a periodic multimedia timer when anything fails
void __fastcall ds_StartNotifyThread(u32 periodMs, u32 bufferFrames, u32 rate)
{
    g_dsPaused = 0;
    g_dsReentryGuard = CreateSemaphoreA(NULL, 1, 1, NULL);
    if (COM(g_dsSecondary, QueryInterface, COM_a2, (void*)IID_IDirectSoundNotify_addr, &g_dsNotify) == 0) {
        g_dsUseNotify = 1;
        f32 step = (f32)((long double)rate / 1000.0f * (s32)periodMs);
        g_dsNumNotify = (u32)(s32)((long double)bufferFrames / step);
        g_dsNotifyPositions = (DS_POSITIONNOTIFY*)game_malloc((g_dsNumNotify + 1) * sizeof(DS_POSITIONNOTIFY));
        if (g_dsNotifyPositions) {
            g_dsNotifyEvents = (HANDLE*)game_malloc((g_dsNumNotify + 1) * sizeof(HANDLE));
            if (!g_dsNotifyEvents) {
                game_free(g_dsNotifyPositions);
            } else {
                u32 i;
                for (i = 0; i < g_dsNumNotify; i++) {
                    g_dsNotifyEvents[i] = CreateEventA(NULL, FALSE, FALSE, NULL);
                    g_dsNotifyPositions[i].dwOffset = (u32)(s32)((long double)(s32)i * step);
                    g_dsNotifyPositions[i].hEventNotify = g_dsNotifyEvents[i];
                }
                g_dsNotifyEvents[i] = CreateEventA(NULL, FALSE, FALSE, NULL);
                g_dsNotifyPositions[i].dwOffset = 0xffffffff;
                g_dsNotifyPositions[i].hEventNotify = g_dsNotifyEvents[i];
                if (((COM_setnotify)g_dsNotify->vtbl->SetNotificationPositions)(g_dsNotify, g_dsNumNotify + 1,
                                                                                g_dsNotifyPositions) == 0) {
                    g_dsNotifyThread = CreateThread(NULL, 0, ds_NotifyThreadProc, NULL, 0, &g_dsNotifyThreadId);
                    return;
                }
                for (i = 0; i < g_dsNumNotify; i++) CloseHandle(g_dsNotifyEvents[i]);
                game_free(g_dsNotifyPositions);
                game_free(g_dsNotifyEvents);
                COM(g_dsNotify, Release, COM_a0);
            }
        }
    }
    g_dsNotify = NULL;
    g_dsUseNotify = 0;
    g_dsTimerNeedsFpuInit = 1;
    g_dsTimerPeriodMs = periodMs;
    game_timeBeginPeriod(g_dsTimerPeriodMs);
    g_dsTimerId = game_timeSetEvent(g_dsTimerPeriodMs, 0, (void*)ds_TimerProc, 0, 1);
}
RE_HOOK(0x0059789B, ds_StartNotifyThread);

// 00597b39: the event-handle array and the thread handle leak (original behaviour)
void __cdecl ds_StopNotifyThread(void)
{
    if (g_dsUseNotify == 0) {
        game_timeKillEvent(g_dsTimerId);
        game_timeEndPeriod(g_dsTimerPeriodMs);
    } else if (g_dsUseNotify == 1) {
#ifdef RE_ENHANCEMENTS
        SetEvent(g_dsNotifyEvents[g_dsNumNotify]);   // the original lets the thread run on
#endif
        for (u32 i = 0; i < g_dsNumNotify; i++) CloseHandle(g_dsNotifyEvents[i]);
        COM(g_dsNotify, Release, COM_a0);
        game_free(g_dsNotifyPositions);
    }
    CloseHandle(g_dsReentryGuard);
}
RE_HOOK(0x00597B39, ds_StopNotifyThread);

// 00597ece: debug print, empty in release
void __fastcall ds_ReportError(const char* msg, s32 hr)
{
    (void)msg; (void)hr;
}
RE_HOOK(0x00597ECE, ds_ReportError);

// 00597bd2: primary SetFormat, secondary buffer (2 s, x4 on NT), mirror buffer, write-ahead, mixer
// semaphore, pump. Returns 0 ok, 1 DirectSound error, 3 out of memory.
u8 __fastcall ds_CreateBuffers(u32* rate, u8* stereo, u8* bits, u32* outBufferFrames, char* outDeviceName)
{
    u8 result = 1;
    g_dsWaveFormat.wFormatTag = 1;
    g_dsWaveFormat.nChannels = (*stereo != 0) + 1;
    g_dsWaveFormat.nSamplesPerSec = *rate;
    g_dsWaveFormat.nBlockAlign = (u16)(g_dsWaveFormat.nChannels * (*bits >> 3));
    g_dsWaveFormat.nAvgBytesPerSec = *rate * g_dsWaveFormat.nBlockAlign;
    g_dsWaveFormat.wBitsPerSample = *bits;
    g_dsWaveFormat.cbSize = 0;
    s32 hr = COM(g_dsPrimary, SetFormat, COM_a1, &g_dsWaveFormat);
    if (hr != 0) {
        ds_ReportError("Could not set format of primary buffer", hr);
        return result;
    }
    DS_BUFFERDESC desc;
    memset(&desc, 0, sizeof desc);
    desc.dwSize = sizeof desc;
#ifdef RE_ENHANCEMENTS
    desc.dwFlags = 0x18000;   // GETCURRENTPOSITION2 | GLOBALFOCUS: heard without the focus too
#else
    desc.dwFlags = 0x14000;   // GETCURRENTPOSITION2 | STICKYFOCUS
#endif
    desc.dwBufferBytes = (*rate * 2 * g_dsWaveFormat.nBlockAlign + 0xf) & 0xfffffff0;
    desc.lpwfxFormat = &g_dsWaveFormat;
    if (g_dsIsNT) desc.dwBufferBytes <<= 2;
    hr = COM(g_dsDevice, CreateSoundBuffer, COM_a3p, &desc, &g_dsSecondary, NULL);
    if (hr != 0) {
        ds_ReportError("Could not create secondary buffer", hr);
        return result;
    }
    memset(&g_dsSecondaryCaps, 0, 0x14);
    g_dsSecondaryCaps.dwSize = 0x14;
    hr = COM(g_dsSecondary, GetCaps, COM_a1, &g_dsSecondaryCaps);
    if (hr != 0) {
        ds_ReportError("Could not get caps of secondary buffer", hr);
        return result;
    }
    g_dsMixBuffer = game_malloc(g_dsSecondaryCaps.dwBufferBytes);
    if (!g_dsMixBuffer) {
        g_dsMixBuffer = NULL;
        return 3;
    }
    memset(g_dsMixBuffer, 0, g_dsSecondaryCaps.dwBufferBytes);
    g_dsWriteCursor = 0;
    u32 block = g_dsWaveFormat.nBlockAlign;
    s32 ahead = (s32)((long double)*rate / 1000.0f * 8.5f * 40);
    g_dsWriteAheadBytes = block * (u32)ahead;
    if (g_dsIsNT) g_dsWriteAheadBytes *= 2;
#ifdef RE_ENHANCEMENTS
    // Every sound is heard this much late: 100 ms in place of 340, or 680 on NT.
    g_dsWriteAheadBytes = block * (*rate / 10);
#endif
    g_dsWriteAheadBytes = (g_dsWriteAheadBytes + 0xf) & 0xfffffff0;
    if (g_dsSecondaryCaps.dwBufferBytes < g_dsWriteAheadBytes) g_dsWriteAheadBytes = g_dsSecondaryCaps.dwBufferBytes;
    COM(g_dsSecondary, SetVolume, COM_a1i, 0);
    COM(g_dsPrimary, SetVolume, COM_a1i, 0);
    g_dsMixSemaphore = CreateSemaphoreA(NULL, 1, 1, NULL);
    *outBufferFrames = g_dsSecondaryCaps.dwBufferBytes / g_dsWaveFormat.nBlockAlign;
    ds_StartNotifyThread(0x28, *outBufferFrames, *rate);
    strcpy(outDeviceName, g_dsDevices[g_dsSelectedDevice].description);
    return 0;
}
RE_HOOK(0x00597BD2, ds_CreateBuffers);

// 0059813e: LPDSENUMCALLBACKA
s32 __stdcall ds_EnumCallback(void* guid, const char* desc, const char* module, void* ctx)
{
    (void)module; (void)ctx;
    DS_DEVICE_ENTRY* e = &g_dsDevices[g_dsDeviceCount];
    if (guid) {
        const u32* g = (const u32*)guid;
        e->guid[0] = g[0];
        e->guid[1] = g[1];
        e->guid[2] = g[2];
        e->guid[3] = g[3];
        e->isDefault = 0;
    } else {
        e->isDefault = 1;
    }
    strcpy(e->description, desc);
    g_dsDeviceCount++;
    return g_dsDeviceCount < 8;
}
RE_HOOK(0x0059813E, ds_EnumCallback);

#ifdef RE_ENHANCEMENTS
// The audio page's list (option_pages.c): what DirectSound enumerated, and the one in use (-1: none).
int ds_DeviceCount(void) { return g_dsDeviceCount; }
const char* ds_DeviceName(int i) { return g_dsDevices[i].description; }
int ds_DeviceInUse(void) { return g_dsDevice ? g_dsSelectedDevice : -1; }
#endif

// 00597ede: try every enumerated device until one fully initialises. Returns 0 on success.
u8 __fastcall ds_InitDirectSound(void* hwnd, u32* rate, u8* stereo, u8* bits, u32* outBufferFrames,
                                 char* outDeviceName)
{
    OSVERSIONINFOA vi;
    u8 result = 1;
    *outDeviceName = 0;
    vi.dwOSVersionInfoSize = 0x94;
    GetVersionExA(&vi);
    g_dsIsNT = vi.dwPlatformId != 1;
    g_dsMixBuffer = NULL;
    g_dsDeviceCount = 0;
    if (game_DirectSoundEnumerateA((void*)ds_EnumCallback, NULL) == 0) {
        for (s32 n = 0; n < (s32)g_dsDeviceCount; n++) {
#ifdef RE_ENHANCEMENTS
            const s32 i = option_AudioDeviceOrder(n);   // the one picked on the audio page first, then the rest as they come
#else
            const s32 i = n;
#endif
            void* guid = g_dsDevices[i].isDefault ? NULL : &g_dsDevices[i];
            if (game_DirectSoundCreate(guid, &g_dsDevice, NULL) != 0) continue;
            s32 hr = ((s32(__stdcall*)(void*, void*, u32))g_dsDevice->vtbl->SetCooperativeLevel)(g_dsDevice, hwnd, 3);
            if (hr == 0) {
                u32 caps[0x18];
                memset(caps, 0, sizeof caps);
                caps[0] = 0x60;
                hr = COM(g_dsDevice, GetCaps, COM_a1, caps);
                if (hr == 0) {
                    *stereo = (caps[1] & 2) != 0;
                    *bits = (u8)((-((caps[1] & 8) != 0) & 8u) + 8);
                    DS_BUFFERDESC pd;
                    memset(&pd, 0, sizeof pd);
                    pd.dwSize = sizeof pd;
                    pd.dwFlags = 1;
                    hr = COM(g_dsDevice, CreateSoundBuffer, COM_a3p, &pd, &g_dsPrimary, NULL);
                    if (hr == 0) {
                        g_dsSelectedDevice = (u16)i;
                        result = ds_CreateBuffers(rate, stereo, bits, outBufferFrames, outDeviceName);
                        if (result == 0) return 0;
                    } else {
                        ds_ReportError("Could not create primary sound buffer", hr);
                    }
                } else {
                    ds_ReportError("Could not get DirectSound capabilities", hr);
                }
            } else {
                ds_ReportError("Could not set cooperative level", hr);
            }
            COM(g_dsDevice, Release, COM_a0);
        }
    }
    g_dsDevice = NULL;
    return result;
}
RE_HOOK(0x00597EDE, ds_InitDirectSound);

// 005981ed: stop and release the secondary buffer only (hwReinit keeps the device and primary buffer)
u8 __cdecl ds_ReleaseBuffers(void)
{
    u8 ok = 0;
    if (COM(g_dsSecondary, Stop, COM_a0) == 0) {
        WaitForSingleObject(g_dsMixSemaphore, INFINITE);
        ds_StopNotifyThread();
        ok = COM(g_dsSecondary, Release, COM_a0) == 0;
        ReleaseSemaphore(g_dsMixSemaphore, 1, NULL);
    }
    return ok;
}
RE_HOOK(0x005981ED, ds_ReleaseBuffers);

// 0059824f: release everything
u8 __cdecl ds_Shutdown(void)
{
    u8 ok = 0;
    if (g_dsDevice == NULL) {
        ok = 1;
    } else if (COM(g_dsSecondary, Stop, COM_a0) == 0) {
        WaitForSingleObject(g_dsMixSemaphore, INFINITE);
        ds_StopNotifyThread();
        if (COM(g_dsSecondary, Release, COM_a0) == 0 && COM(g_dsPrimary, Release, COM_a0) == 0 &&
            COM(g_dsDevice, Release, COM_a0) != 0)
            ok = 1;
        ReleaseSemaphore(g_dsMixSemaphore, 1, NULL);
    }
    CloseHandle(g_dsMixSemaphore);
    if (g_dsMixBuffer) game_free(g_dsMixBuffer);
    return ok;
}
RE_HOOK(0x0059824F, ds_Shutdown);
