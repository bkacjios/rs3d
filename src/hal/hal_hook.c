// HAL timer hooks (hal/hal_hook.c, 0x0057c700..0x0057c8d0).
//
// The HAL runs a 10 ms multimedia timer. Up to 8 hook functions (g_halHooks) are called from the
// timer thread on every tick (used for the frame-buffer/blit helpers and sound mixing glue).
// The timer callback itself (0057c810) is a bare label in the EXE, not a function Ghidra knows;
// hal_HookInit is replaced here, so it registers our HookTimerProc instead of the original one.
//
// Thread protocol (all kernel objects are in original globals):
//   g_halHookSemaphore  (count 1)  guards the hook table against the timer thread
//   g_halHookQuitEvent  manual reset, set by hal_HookShutdown
//   g_halHookDoneEvent  manual reset, set by the callback once it tore the timer down
#include <windows.h>
#include "re/hook.h"
#include "gsys/base.h"

RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));

RE_VAR(0x007907F4, void*[8], g_halHooks);  // void (*)(void)[8]
RE_VAR_DEF(0x007907F4, 0x20, void*[8], g_halHooks);
RE_VAR(0x006D26EC, HANDLE, g_halHookSemaphore);
RE_VAR_DEF(0x006D26EC, 0x4, HANDLE, g_halHookSemaphore);
RE_VAR(0x006D26F0, HANDLE, g_halHookQuitEvent);
RE_VAR_DEF(0x006D26F0, 0x4, HANDLE, g_halHookQuitEvent);
#define g_halHookTimerId   RE_GLOBAL(0x006d26f4, u32)
RE_VAR(0x006D26F8, HANDLE, g_halHookDoneEvent);
RE_VAR_DEF(0x006D26F8, 0x4, HANDLE, g_halHookDoneEvent);

enum { HAL_MAX_HOOKS = 8 };

// winmm is already loaded by the game; resolve at run time so the DLL needs no extra import.
typedef UINT(WINAPI* TimeBeginPeriodFn)(UINT);
typedef UINT(WINAPI* TimeKillEventFn)(UINT);
typedef UINT(WINAPI* TimeSetEventFn)(UINT, UINT, void*, DWORD_PTR, UINT);

static HMODULE Winmm()
{
    HMODULE h = GetModuleHandleA("winmm.dll");
    return h ? h : LoadLibraryA("winmm.dll");
}

// 0057c700: store fn in the first free slot. Returns 1 on success, 0 if the table is full.
u32 __fastcall hal_AddHook(void* fn)
{
    for (int i = 0; i < HAL_MAX_HOOKS; i++) {
        if (g_halHooks[i] == NULL) {
            g_halHooks[i] = fn;
            return 1;
        }
    }
    return 0;
}
RE_HOOK(0x0057C700, hal_AddHook);

// 0057c730: remove fn (first match).
void __fastcall hal_RemoveHook(void* fn)
{
    for (int i = 0; i < HAL_MAX_HOOKS; i++) {
        if (g_halHooks[i] == fn) {
            g_halHooks[i] = NULL;
            return;
        }
    }
}
RE_HOOK(0x0057C730, hal_RemoveHook);

// 0057c760
void hal_ClearHooks(void)
{
    for (int i = 0; i < HAL_MAX_HOOKS; i++)
        g_halHooks[i] = NULL;
}
RE_HOOK(0x0057C760, hal_ClearHooks);

// Replacement for the label at 0057c810 (MSVC __stdcall TIMECALLBACK, 5 args).
static void CALLBACK HookTimerProc(UINT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR)
{
    if (WaitForSingleObject(g_halHookQuitEvent, 0) == WAIT_OBJECT_0) {
        // shutdown requested: close the semaphore, stop the periodic timer, signal "done"
        CloseHandle(g_halHookSemaphore);
        ((TimeKillEventFn)GetProcAddress(Winmm(), "timeKillEvent"))(g_halHookTimerId);
        ((TimeBeginPeriodFn)GetProcAddress(Winmm(), "timeEndPeriod"))(10);
        SetEvent(g_halHookDoneEvent);
        return;
    }
    WaitForSingleObject(g_halHookSemaphore, INFINITE);
    for (int i = 0; i < HAL_MAX_HOOKS; i++) {
        if (g_halHooks[i])
            ((void (*)(void))g_halHooks[i])();
    }
    ReleaseSemaphore(g_halHookSemaphore, 1, NULL);
}

// 0057c780: create the events/semaphore and start the 10 ms periodic timer.
void hal_HookInit(void)
{
    g_halHookQuitEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (g_halHookQuitEvent == NULL)
        hal_AssertFail("hal_hookquit_event!=NULL", "hal_hook.c", 0x6c);
    g_halHookDoneEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (g_halHookDoneEvent == NULL)
        hal_AssertFail("hal_hookdone_event!=NULL", "hal_hook.c", 0x6f);
    g_halHookSemaphore = CreateSemaphoreA(NULL, 1, 1, NULL);
    HMODULE mm = Winmm();
    ((TimeBeginPeriodFn)GetProcAddress(mm, "timeBeginPeriod"))(10);
    // TIME_PERIODIC (1), 10 ms, resolution 0
    g_halHookTimerId = ((TimeSetEventFn)GetProcAddress(mm, "timeSetEvent"))(10, 0, (void*)&HookTimerProc, 0, 1);
}
RE_HOOK(0x0057C780, hal_HookInit);

// 0057c890: ask the timer callback to shut down and wait until it has.
void hal_HookShutdown(void)
{
    if (!SetEvent(g_halHookQuitEvent))
        hal_AssertFail("SetEvent(hal_hookquit_event)", "hal_hook.c", 0x7a);
    WaitForSingleObject(g_halHookDoneEvent, INFINITE);
}
RE_HOOK(0x0057C890, hal_HookShutdown);
