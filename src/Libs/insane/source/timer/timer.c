// INSANE timer service "TIMER=insane" (Libs/insane/source/?timer/?timer.c, name guessed; the funcmap puts
// Timer_Remove..Timer_RunDeferred in TEXT/Text.c, but they belong here).
//
// One high-priority thread ticks every 16 ms of timeGetTime and runs the registered callbacks. Time is
// counted in PIT ticks (1193180 Hz), 0x4dae per 16 ms tick. See decomp/docs/insane_core.md section 3.

#include <setjmp.h>
#include <windows.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"

enum { kTimerSlots = 20, kTickMs = 16, kTickIncrement = 0x4DAE /* 1193180 / 60 */ };

// ---- original globals -------------------------------------------------------------------------
RE_VAR(0x006CF678, MemoryVtbl *, g_timerMemory);
RE_VAR_DEF(0x006CF678, 0x4, MemoryVtbl *, g_timerMemory);
#define g_timerRate             RE_GLOBAL(0x006CF67C, s32)        // Hz, default 300
RE_VAR(0x006CF680, HANDLE, g_timerWakeEvent);
RE_VAR_DEF(0x006CF680, 0x4, HANDLE, g_timerWakeEvent);
#define g_timerJmpBuf           RE_GLOBAL(0x006CF688, struct MsvcJmpBuf)
#define g_timerJmpBuf2          RE_GLOBAL(0x006CF6C8, struct MsvcJmpBuf)
#define g_timerTime             RE_GLOBAL(0x006CF708, s32)
#define g_timerUnk710           RE_GLOBAL(0x006CF710, s32)
#define g_timerUnk714           RE_GLOBAL(0x006CF714, s32)
RE_VAR(0x006CF70C, LecShareHost *, g_timerHost);
RE_VAR_DEF(0x006CF70C, 0x4, LecShareHost *, g_timerHost);
RE_VAR(0x006CF718, TimerSlot[20], g_timerSlots);  // [20], slot 0 unused
RE_VAR_DEF(0x006CF718, 0x280, TimerSlot[20], g_timerSlots);
RE_VAR(0x006CF998, HANDLE, g_timerThread);
RE_VAR_DEF(0x006CF998, 0x4, HANDLE, g_timerThread);
RE_VAR(0x006CF99C, void *, g_timerHostParam);
RE_VAR_DEF(0x006CF99C, 0x4, void *, g_timerHostParam);
RE_VAR(0x006CF9A0, HANDLE, g_timerMutex);
RE_VAR_DEF(0x006CF9A0, 0x4, HANDLE, g_timerMutex);
#define g_timerTickIncrement    RE_GLOBAL(0x006CF9A4, s32)
RE_VAR(0x006CF9A8, DWORD, g_timerLastMs);
RE_VAR_DEF(0x006CF9A8, 0x4, DWORD, g_timerLastMs);
#define g_timerPending          RE_GLOBAL(0x006CF9AC, s32)
#define g_timerInTick           RE_GLOBAL(0x006CF9B0, s32)
#define g_timerSavedPending     RE_GLOBAL(0x006CF9B4, s32)
#define g_timerStartCount       RE_GLOBAL(0x006CF9B8, s32)
#define g_timerSuspendCount     RE_GLOBAL(0x006CF9BC, s32)
#define g_timerDeferredOff      RE_GLOBAL(0x006CF9C0, s32)        // never set
#define g_timerDeferredBusy     RE_GLOBAL(0x006CF9C4, s32)
#define g_timerResumeFlag       RE_GLOBAL(0x006CF9C8, s32)        // never set
#define g_timerInDeferred       RE_GLOBAL(0x006CF9CC, s32)
#define g_timerDeferredSkip     RE_GLOBAL(0x006CF9D0, s32)        // never set
#define g_timerUnk639b24        RE_GLOBAL(0x00639B24, s32)

RE_VAR(0x00639AF0, void *[4], g_timerModuleTable);  // LECMODULE=insane_timer
RE_VAR(0x00639B00, void *[9], g_timerTable);  // TIMER=insane (TimerVtbl)
#define kNameModule             RE_ARRAY(0x00639B28, char)        // "LECMODULE=insane_timer"
#define kNameTimer              RE_ARRAY(0x00639B40, char)        // "TIMER=insane"

struct MsvcJmpBuf { int regs[16]; }; // MSVC jmp_buf (64 bytes)

// WINMM timeGetTime through the game's import table (the DLL does not link winmm).
typedef DWORD(__stdcall *TimeGetTimeFn)(void);
#define game_timeGetTime RE_IMPORT(0x005BF29C, TimeGetTimeFn, timeGetTime, 0)

void __cdecl Timer_Tick(void);
void __cdecl Timer_DispatchDeferred(void);
void __cdecl Timer_RunDeferred(void);
void __cdecl Timer_Stop(void);
s32 __cdecl Timer_Start(s32 pitDivisor, s32 unused);
s32 __cdecl Timer_GetTime(void);

// Calls a due callback until its accumulator is below the period. One-shot timers stop after one call.
static void RunDue(s32 id)
{
    TimerSlot *t = &g_timerSlots[id];
    while (t->period <= t->accum) {
        t->accum -= t->period;
        if (t->flags & TIMER_ONESHOT) {
            t->period = 0;
            t->fn(id, t->user);
            break;
        }
        t->fn(id, t->user);
    }
}

// @ 0x005528d0  Timer_Register
s32 __cdecl Timer_Register(LecShareHost *host, void *param)
{
    g_timerHost = host;
    g_timerHostParam = param;
    host->Publish(kNameModule, g_timerModuleTable);
    g_timerHost->Publish(kNameTimer, g_timerTable);
    g_timerRate = 300;
    return 0;
}
RE_HOOK(0x005528D0, Timer_Register);

// @ 0x0055291b  Timer_Config
// Tag list, 0-terminated: 1 = rate in Hz. -1 on an unknown tag.
s32 __cdecl Timer_Config(s32 tag, ...)
{
    va_list args;
    va_start(args, tag);
    while (tag != 0) {
        if (tag != 1) {
            va_end(args);
            return -1;
        }
        g_timerRate = va_arg(args, s32);
        tag = va_arg(args, s32);
    }
    va_end(args);
    return 0;
}
RE_HOOK(0x0055291B, Timer_Config);

// @ 0x00552978  Timer_Unregister
void __cdecl Timer_Unregister(void)
{
    g_timerHost->Unpublish("TIMER=insane");
    g_timerHost->Unpublish("LECMODULE=insane_timer");
}
RE_HOOK(0x00552978, Timer_Unregister);

// @ 0x0055299e  Timer_Startup
s32 __cdecl Timer_Startup(void)
{
    g_timerMemory = (MemoryVtbl *)g_timerHost->Acquire("MEMORY.workspace", (const char *)g_timerHostParam);
    if (!g_timerMemory) {
        g_timerHost->Error("Timer Module: Cannot allocate memory services.");
        return -1;
    }
    return Timer_Start(0x1234DC / g_timerRate, 0x10000);
}
RE_HOOK(0x0055299E, Timer_Startup);

// @ 0x005529f8  Timer_Shutdown
void __cdecl Timer_Shutdown(void)
{
    g_timerHost->Release(g_timerMemory);
    Timer_Stop();
}
RE_HOOK(0x005529F8, Timer_Shutdown);

// @ 0x00552abb  Timer_ThreadProc
DWORD __stdcall Timer_ThreadProc(void *)
{
    g_timerWakeEvent = CreateEventA(0, TRUE, FALSE, 0);
    g_timerLastMs = game_timeGetTime();
    while (g_timerStartCount != 0) {
        DWORD now = game_timeGetTime();
        DWORD wait;
        if ((s32)(now - g_timerLastMs) <= kTickMs) {
            wait = kTickMs - (now - g_timerLastMs);
        } else {
            g_timerLastMs += kTickMs;
            WaitForSingleObject(g_timerMutex, INFINITE);
            Timer_Tick();
            ReleaseMutex(g_timerMutex);
            wait = 10;
        }
        if (wait == 0)
            wait = 1;
        if ((s32)wait > 10)
            wait = 10;
        WaitForSingleObject(g_timerWakeEvent, wait); // never signalled: a sleep
    }
    return 0;
}

// @ 0x00552a14  Timer_Start
// Quirk: the first argument is overwritten with 0x4dae, so the configured rate has no effect.
s32 __cdecl Timer_Start(s32 pitDivisor, s32 unused)
{
    (void)unused;
    pitDivisor = kTickIncrement;
    if (g_timerStartCount++ == 0) {
        for (s32 i = 1; i < kTimerSlots; i++)
            g_timerSlots[i].fn = 0;
        g_timerTickIncrement = pitDivisor;
        g_timerMutex = CreateMutexA(0, FALSE, 0);
        DWORD tid;
        g_timerThread = CreateThread(0, 0, Timer_ThreadProc, 0, 0, &tid);
        SetThreadPriority(g_timerThread, THREAD_PRIORITY_HIGHEST);
        g_timerUnk639b24 = -1;
    }
    return 0;
}
RE_HOOK(0x00552A14, Timer_Start);
RE_HOOK(0x00552ABB, Timer_ThreadProc);

// @ 0x00552b7b  Timer_Stop
void __cdecl Timer_Stop(void)
{
    if (--g_timerStartCount == 0) {
        CloseHandle(g_timerMutex);
        CloseHandle(g_timerThread);
        CloseHandle(g_timerWakeEvent);
    }
}
RE_HOOK(0x00552B7B, Timer_Stop);

// @ 0x00552bbe  Timer_Suspend
void __cdecl Timer_Suspend(void)
{
    if (g_timerSuspendCount == 0)
        SuspendThread(g_timerThread);
    g_timerSuspendCount++;
}
RE_HOOK(0x00552BBE, Timer_Suspend);

// @ 0x00552be7  Timer_Resume
void __cdecl Timer_Resume(void)
{
    if (g_timerSuspendCount != 0 && --g_timerSuspendCount == 0)
        ResumeThread(g_timerThread);
}
RE_HOOK(0x00552BE7, Timer_Resume);

// @ 0x00552c18  Timer_Add
s32 __cdecl Timer_Add(TimerCallback fn, s32 period, u32 flags, void *user)
{
    s32 id;
    for (id = 1; id < kTimerSlots; id++)
        if (g_timerSlots[id].fn == 0)
            break;
    if (id >= kTimerSlots)
        return 0;
    TimerSlot *t = &g_timerSlots[id];
    t->busy = 0;
    t->accum = 0;
    t->user = user;
    t->flags = flags;
    t->period = period;
    t->fn = fn;
    t->inDeferred = 0;
    t->sinceResync = 0;
    return id;
}
RE_HOOK(0x00552C18, Timer_Add);

// @ 0x00552cd7  Timer_Remove
void __cdecl Timer_Remove(s32 id)
{
    if (id > 0 && id < kTimerSlots)
        g_timerSlots[id].fn = 0;
}
RE_HOOK(0x00552CD7, Timer_Remove);

// @ 0x00552cf8  Timer_SetPeriod
void __cdecl Timer_SetPeriod(s32 id, s32 period)
{
    if (id > 0 && id < kTimerSlots) {
        g_timerSlots[id].period = period;
        g_timerSlots[id].accum = 0;
    }
}
RE_HOOK(0x00552CF8, Timer_SetPeriod);

// @ 0x00552d28  Timer_Wait
// Busy-waits (the volatile read stands in for the original's call to Timer_GetTime).
void __cdecl Timer_Wait(s32 ticks)
{
    s32 start = g_timerTime;
    for (;;) {
        s32 now = *(volatile s32 *)&g_timerTime;
        if (!(start <= now && now < start + ticks))
            break;
        Timer_GetTime();
    }
}
RE_HOOK(0x00552D28, Timer_Wait);

// @ 0x00552d58  Timer_GetTime
s32 __cdecl Timer_GetTime(void) { return g_timerTime; }
RE_HOOK(0x00552D58, Timer_GetTime);

// @ 0x00552d62  Timer_GetTickIncrement
s32 __cdecl Timer_GetTickIncrement(void) { return g_timerTickIncrement; }
RE_HOOK(0x00552D62, Timer_GetTickIncrement);

// @ 0x00552d6c  Timer_Resync
void __cdecl Timer_Resync(s32 elapsed)
{
    for (s32 i = 1; i < kTimerSlots; i++) {
        TimerSlot *t = &g_timerSlots[i];
        if (t->fn && (t->flags & TIMER_RESYNC)) {
            if (elapsed > 0)
                t->accum += elapsed - t->sinceResync;
            t->sinceResync = 0;
        }
    }
}
RE_HOOK(0x00552D6C, Timer_Resync);

// @ 0x00552def  Timer_Tick
// Runs in the timer thread under g_timerMutex.
void __cdecl Timer_Tick(void)
{
    g_timerTime += g_timerTickIncrement;
    if (g_timerSuspendCount != 0)
        return;

    g_timerInTick = 1;
    g_timerSavedPending = g_timerPending;
    g_timerPending = 0;

    // Pass 1: asynchronous timers (flags & 5 == ASYNC).
    for (s32 i = 1; i < kTimerSlots; i++) {
        TimerSlot *t = &g_timerSlots[i];
        if (!t->fn)
            continue;
        t->accum += g_timerTickIncrement;
        t->sinceResync += g_timerTickIncrement;
        if ((t->flags & (TIMER_ASYNC | TIMER_DEFERRED)) == TIMER_ASYNC && t->period != 0)
            RunDue(i);
    }
    // Pass 2: synchronous timers, not re-entered while a callback of the same slot runs.
    for (s32 i = 1; i < kTimerSlots; i++) {
        TimerSlot *t = &g_timerSlots[i];
        if (t->fn && (t->flags & (TIMER_ASYNC | TIMER_DEFERRED)) == 0 && t->period != 0 && t->busy == 0) {
            t->busy = 1;
            RunDue(i);
            t->busy = 0;
        }
    }

    g_timerPending = g_timerSavedPending;
    g_timerInTick = 0;
    if (g_timerDeferredBusy == 0 && g_timerDeferredOff == 0) {
        g_timerDeferredBusy = 1;
        Timer_DispatchDeferred();
        g_timerDeferredBusy = 0;
    }
}
RE_HOOK(0x00552DEF, Timer_Tick);

// @ 0x00553101  Timer_DispatchDeferred
// Vestige of a setjmp/longjmp task switcher, kept as the original has it: setjmp on g_timerJmpBuf (the MSVC runtime's
// _setjmp3 with count 0, which is what mingw's setjmp macro calls too), and a longjmp back to it from the same
// frame after the deferred timers ran. g_timerResumeFlag and g_timerDeferredSkip are written nowhere else in the
// EXE (only zeroed), so the longjmp into g_timerJmpBuf2 (never saved anywhere) is not reached in practice; it is
// still written as the original does. The buffers are the original's own (006cf688, 006cf6c8).
#ifdef RE_FIXES
// RE_FIXES: no setjmp/longjmp; the longjmp lands in this frame, and the never-saved g_timerJmpBuf2 is not used.
void __cdecl Timer_DispatchDeferred(void)
{
    if (g_timerDeferredSkip != 0 && --g_timerDeferredSkip != 0)
        return;
    if (g_timerResumeFlag != 0) {
        g_timerResumeFlag = 0;
        g_timerInDeferred = 1;
        return;   // the original longjmps into g_timerJmpBuf2 here (would crash)
    }
    g_timerResumeFlag = 0;
    g_timerInDeferred = 1;
    Timer_RunDeferred();
    g_timerInDeferred = 0;
    g_timerUnk710 = g_timerUnk714;
    g_timerPending = 0;
}
#else
void __cdecl Timer_DispatchDeferred(void)
{
    if (g_timerDeferredSkip != 0) {
        g_timerDeferredSkip = g_timerDeferredSkip - 1;
        if (g_timerDeferredSkip != 0)
            return;
    }
    if (setjmp((int *)&g_timerJmpBuf) == 0) {
        if (g_timerResumeFlag != 0) {
            g_timerResumeFlag = 0;
            g_timerInDeferred = 1;
            longjmp((int *)&g_timerJmpBuf2, 1);
        }
        g_timerResumeFlag = 0;
        g_timerInDeferred = 1;
        Timer_RunDeferred();
        g_timerInDeferred = 0;
        g_timerUnk710 = g_timerUnk714;
        longjmp((int *)&g_timerJmpBuf, 2);
    }
    g_timerPending = 0;
}
#endif
RE_HOOK(0x00553101, Timer_DispatchDeferred);

// @ 0x005531b1  Timer_RunDeferred
void __cdecl Timer_RunDeferred(void)
{
    for (s32 i = 1; i < kTimerSlots; i++) {
        TimerSlot *t = &g_timerSlots[i];
        t->inDeferred = 1;
        if (t->fn && (t->flags & (TIMER_ASYNC | TIMER_DEFERRED)) == TIMER_DEFERRED && t->period != 0)
            RunDue(i);
        t->inDeferred = 0;
    }
}
RE_HOOK(0x005531B1, Timer_RunDeferred);

RE_VAR_DATA(0x00639AF0, 0x10, void *[4], g_timerModuleTable,
{
    (void*)Timer_Register, (void*)Timer_Unregister, (void*)Timer_Startup, (void*)Timer_Shutdown,
});

RE_VAR_DATA(0x00639B00, 0x24, void *[9], g_timerTable,
{
    (void*)Timer_Add, (void*)Timer_Remove, (void*)Timer_Suspend, (void*)Timer_Resume, (void*)Timer_SetPeriod,
    (void*)Timer_Wait, (void*)Timer_GetTime, (void*)Timer_GetTickIncrement, (void*)Timer_Resync,
});
