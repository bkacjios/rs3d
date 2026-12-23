// gsys/boot.c: main window class, logging, system detection, app thread / timer start-up
// and stop, mode change. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/gsys.h"
#include "../dx_glue/windowed.h"   // WINDOWED: optional windowed mode (env RE_WINDOWED)

#include <stdarg.h>
#include <string.h>
#include <windows.h>

RE_VAR(0x00796620, HINSTANCE, g_hInstance);
RE_VAR_DEF(0x00796620, 0x4, HINSTANCE, g_hInstance);
RE_VAR(0x00796628, void *, g_hMainWnd);
RE_VAR(0x007ACEA0, WNDCLASSA, g_MainWndClass);
RE_VAR_DEF(0x007ACEA0, 0x28, WNDCLASSA, g_MainWndClass);
#define g_LogFileName     RE_ARRAY(0x006DFA8C, char)
#define g_LogFileEnabled  RE_GLOBAL(0x00796652, u8)
#define g_LogWindowEnabled RE_GLOBAL(0x00796651, u8)
#define g_LogWindowId     RE_GLOBAL(0x0079662C, u16)
#define g_LogPrintfBuf    RE_ARRAY(0x006DF40C, char)
#define g_ErrorPrintfBuf  RE_ARRAY(0x006DFBD0, char)
#define g_ErrorToLog      RE_GLOBAL(0x006E03D0, u32)
#define g_CalibrateTsc    RE_ARRAY(0x006DFB8C, u32)
#define g_CpuCycleAccum   RE_GLOBAL(0x006DF518, f32)
RE_VAR(0x006DF624, HANDLE, g_hCalibrateEvent);
RE_VAR_DEF(0x006DF624, 0x4, HANDLE, g_hCalibrateEvent);
#define g_OsType          RE_GLOBAL(0x0079664C, u8)
#define g_OsMinorVersion  RE_GLOBAL(0x00796630, u32)
#define g_OsBuild         RE_GLOBAL(0x00796638, u32)
#define g_OsMajorVersion  RE_GLOBAL(0x00796634, u32)
#define g_AllocGranularity RE_GLOBAL(0x00796640, u32)
#define g_PageSize        RE_GLOBAL(0x0079663C, u32)
#define g_ProcessorMask   RE_GLOBAL(0x00796648, u32)
#define g_NumProcessors   RE_GLOBAL(0x00796644, u32)
#define g_CpuType         RE_GLOBAL(0x0079664D, u8)
#define g_CpuMHz          RE_GLOBAL(0x0079664E, u16)
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
VideoDeviceList g_VideoDevices;   // longer than the original's
#else
RE_VAR(0x006DF628, VideoDeviceList, g_VideoDevices);
RE_VAR_DEF(0x006DF628, 0x460, VideoDeviceList, g_VideoDevices);
#endif
RE_VAR(0x007905C8, AppDescriptor *, g_AppDesc);
#define g_AppActive       RE_GLOBAL(0x00796650, u8)
RE_VAR(0x006DFA88, HANDLE, g_hAppTimerDoneEvent);
RE_VAR_DEF(0x006DFA88, 0x4, HANDLE, g_hAppTimerDoneEvent);
RE_VAR(0x006DF514, HANDLE, g_hAppTimerSem);
RE_VAR_DEF(0x006DF514, 0x4, HANDLE, g_hAppTimerSem);
#define g_AppTimerId      RE_GLOBAL(0x006DF404, u32)
RE_VAR(0x006DF408, HANDLE, g_hAppQuitEvent);
RE_VAR_DEF(0x006DF408, 0x4, HANDLE, g_hAppQuitEvent);
RE_VAR(0x006DF400, HANDLE, g_hAppDoneEvent);
RE_VAR_DEF(0x006DF400, 0x4, HANDLE, g_hAppDoneEvent);
#define g_AppThreadId     RE_GLOBAL(0x006DF51C, u32)
#define g_SoundInitialized RE_GLOBAL(0x006DF510, u8)
#define g_halDriverType   RE_GLOBAL(0x00790830, u8)

#define STR(addr) ((const char*)(addr))

// Game CRT (the DLL must not pass its own FILE* to these).
RE_FUNC(0x0059EBF0, void*, __cdecl, CRT_fopen, (const char* name, const char* mode));
RE_FUNC(0x005A34D0, int,   __cdecl, CRT_fprintf, (void* f, const char* fmt, ...));
RE_FUNC(0x0059E9A0, int,   __cdecl, CRT_fclose, (void* f));
RE_FUNC(0x005A2DD0, int,   __cdecl, CRT_vsprintf, (char* dst, const char* fmt, va_list ap));
RE_FUNC(0x005A2560, int,   __cdecl, CRT_printf, (const char* fmt, ...));
RE_FUNC(0x0059DCF0, void,  __cdecl, CRT_assertfail, (const char* expr, const char* file, int line));
RE_FUNC(0x00589E50, void,  __fastcall, LogWin_Print, (u32 window, const char* text));
RE_FUNC(0x00587660, void,  __cdecl, gsys_Nop, ());
RE_FUNC(0x00587A90, void,  __cdecl, gsys_SetFpuControl, ());
RE_FUNC(0x00588FB0, void,  __stdcall, gsys_SetErrorToLog, (u32 toLog));
RE_FUNC(0x0056F650, void,  __fastcall, hal_DebugFontInit, (u32 threadId));
RE_FUNC(0x00573D22, u32,   __cdecl, hal_TimerLap, (u32* tsc));
RE_FUNC(0x00573D10, void,  __cdecl, hal_TimerStart, (u32* tsc));
RE_FUNC(0x00576850, u8,    __cdecl, glide_IsDllPresent, ());
RE_FUNC(0x00576880, void,  __fastcall, glide_EnumerateDevices, (VideoDeviceList* list));
RE_FUNC(0x0057B8C0, void,  __fastcall, d3d_EnumerateDevices, (VideoDeviceList* list));
RE_FUNC(0x005887D0, u32,   __stdcall, gsys_CreateThread, (u16 slots, u32 stack, u8 priority, void* proc));
RE_FUNC(0x005889E0, u8,    __stdcall, gsys_StartThread, (u32 id));
RE_FUNC(0x00593D7B, void,  __cdecl, sndQuitEx, ());
RE_FUNC(0x0056EED0, void,  __cdecl, hal_FreeAll, ());
RE_FUNC(0x005846C0, u8,    __cdecl, gsys_FreeTempMemory, ());
// ecx width, edx height, 7 stack args (ret 0x1c): bpp, borderTop, borderBottom, unused, unused, driver (6th), vsync (7th)
RE_FUNC(0x0056EDD0, u8,    __fastcall, hal_SetMode, (u32 width, u32 height, u32 bpp, u32 borderTop, u32 borderBottom,
                                                      u32 unused1, u32 unused2, u32 driverType, u32 vsync));
RE_FUNC(0x00593CC1, s32,   __fastcall, sndInitEx, (u32 sampleRate, u32 enabled, u32 voices, u32 channels,
                                                    u32 numStudios, u32 quality));

// winmm through the EXE's import table
typedef UINT (__stdcall *TimeBeginPeriodFn)(UINT);
typedef UINT (__stdcall *TimeSetEventFn)(UINT, UINT, void*, DWORD_PTR, UINT);
typedef UINT (__stdcall *TimeKillEventFn)(UINT);
#define IAT_timeBeginPeriod RE_IMPORT(0x005BF2A4, TimeBeginPeriodFn, timeBeginPeriod, 4)
#define IAT_timeEndPeriod   RE_IMPORT(0x005BF2A0, TimeBeginPeriodFn, timeEndPeriod, 4)
#define IAT_timeSetEvent    RE_IMPORT(0x005BF298, TimeSetEventFn, timeSetEvent, 20)
#define IAT_timeKillEvent   RE_IMPORT(0x005BF294, TimeKillEventFn, timeKillEvent, 4)

// 00587880: register "HALClass" and create the full-screen popup window.
u8 __fastcall gsys_CreateMainWindow(const char* title)
{
    WNDCLASSA* wc = &g_MainWndClass;
    wc->style = 0;
    wc->lpfnWndProc = ((WNDPROC)(RE_CODE(0x00587670)));
    wc->cbClsExtra = 0;
    wc->cbWndExtra = 0;
    wc->hInstance = g_hInstance;
#ifdef RE_ENHANCEMENTS
    wc->hIcon = LoadIconA(g_hInstance, MAKEINTRESOURCEA(101));   // the EXE's own
#else
    wc->hIcon = LoadIconA(NULL, MAKEINTRESOURCEA(0x7f00));
#endif
    wc->hCursor = LoadCursorA(NULL, MAKEINTRESOURCEA(0x7f00));
    wc->hbrBackground = ((HBRUSH)(GetStockObject(4)));
    wc->lpszMenuName = NULL;
    wc->lpszClassName = STR(RE_ADDR(0x0063E300));
    if (RegisterClassA(wc) == 0)
        return 0;
    int h = GetSystemMetrics(1);
    int w = GetSystemMetrics(0);
    DWORD style = 0x80000000;   // WS_POPUP covering the screen
    int x = 0, y = 0;
    if (windowed_Enabled()) {   // WINDOWED: a normal 640x480 window from the start (a screen-sized popup is
                                // treated as full screen/maximized by the window manager even after resizing)
        RECT r = {0, 0, 640, 480};
        style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        AdjustWindowRectEx(&r, style, FALSE, 0x40000);
        x = y = (int)CW_USEDEFAULT;
        w = r.right - r.left;
        h = r.bottom - r.top;
    }
    g_hMainWnd = CreateWindowExA(0x40000, STR(RE_ADDR(0x0063E300)), title, style, x, y, w, h, NULL, NULL,
                                 g_hInstance, NULL);
    if (g_hMainWnd == NULL)
        return 0;
    gsys_Nop();
    return 1;
}
RE_HOOK(0x00587880, gsys_CreateMainWindow);

// 00587970: remember the log file name and start it ("Log starts here").
void __fastcall gsys_OpenLogFile(const char* fileName)
{
    strcpy(g_LogFileName, fileName);
    void* f = CRT_fopen(g_LogFileName, STR(RE_ADDR(0x0063E330)));            // "w"
    if (f != NULL) {
        CRT_fprintf(f, STR(RE_ADDR(0x0063E30C)));
        CRT_fclose(f);
    }
}
RE_HOOK(0x00587970, gsys_OpenLogFile);

// 005879d0: append to the log file when enabled.
void __fastcall gsys_LogFileWrite(const char* text)
{
    if (g_LogFileEnabled == 0)
        return;
    void* f = CRT_fopen(g_LogFileName, STR(RE_ADDR(0x0063E338)));            // "a"
    if (f != NULL) {
        CRT_fprintf(f, STR(RE_ADDR(0x0063E334)), text);                      // "%s"
        CRT_fclose(f);
    }
}
RE_HOOK(0x005879D0, gsys_LogFileWrite);

// 00587a10: text + newline to the log window and file.
void __fastcall gsys_LogLine(const char* text)
{
    if (g_LogWindowEnabled != 0) {
        LogWin_Print(g_LogWindowId, text);
        LogWin_Print(g_LogWindowId, STR(RE_ADDR(0x0063E33C)));
    }
    gsys_LogFileWrite(text);
    gsys_LogFileWrite(STR(RE_ADDR(0x0063E33C)));
}
RE_HOOK(0x00587A10, gsys_LogLine);

// 00587a50
void __cdecl gsys_LogPrintf(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    CRT_vsprintf(g_LogPrintfBuf, fmt, ap);
    va_end(ap);
    if (g_LogWindowEnabled != 0)
        LogWin_Print(g_LogWindowId, g_LogPrintfBuf);
    gsys_LogFileWrite(g_LogPrintfBuf);
}
RE_HOOK(0x00587A50, gsys_LogPrintf);

// 00588f60: format into the error buffer; goes to the log when enabled, else to printf.
int __cdecl gsys_ErrorPrintf(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = CRT_vsprintf(g_ErrorPrintfBuf, fmt, ap);
    va_end(ap);
    if (g_ErrorToLog == 0)
        CRT_printf(STR(RE_ADDR(0x0063E334)), g_ErrorPrintfBuf);
    else
        gsys_LogPrintf(STR(RE_ADDR(0x0063E334)), g_ErrorPrintfBuf);
    return n;
}
RE_HOOK(0x00588F60, gsys_ErrorPrintf);

// 00587ac0: multimedia timer callback of the CPU speed measurement.
void __stdcall gsys_CalibrateTimerCb(u32 id, u32 msg, u32 user, u32 dw1, u32 dw2)
{
    (void)id; (void)msg; (void)user; (void)dw1; (void)dw2;
    u32 lap = hal_TimerLap(g_CalibrateTsc);
    g_CpuCycleAccum = (f32)lap * 0.02f + g_CpuCycleAccum;
    SetEvent(g_hCalibrateEvent);
}
RE_HOOK(0x00587AC0, gsys_CalibrateTimerCb);

// 00587b10: 20 x 50 ms RDTSC samples -> MHz (rounded by 5).
u32 __cdecl gsys_MeasureCpuMHz()
{
    if (IAT_timeBeginPeriod(1) != 0)
        CRT_assertfail(STR(RE_ADDR(0x0063E360)), STR(RE_ADDR(0x0063E384)), 0x148);
    g_hCalibrateEvent = CreateEventA(NULL, 0, 0, NULL);
    if (g_hCalibrateEvent == NULL)
        CRT_assertfail(STR(RE_ADDR(0x0063E350)), STR(RE_ADDR(0x0063E384)), 0x14b);
    for (int i = 20; i != 0; i--) {
        hal_TimerStart(g_CalibrateTsc);
        UINT id = IAT_timeSetEvent(0x32, 0, ((void*)(RE_CODE(0x00587AC0))), 0, 0);
        if (id == 0)
            CRT_assertfail(STR(RE_ADDR(0x0063E340)), STR(RE_ADDR(0x0063E384)), 0x152);
        WaitForSingleObject(g_hCalibrateEvent, 0xffffffff);
        IAT_timeKillEvent(id);
        ResetEvent(g_hCalibrateEvent);
    }
    CloseHandle(g_hCalibrateEvent);
    IAT_timeEndPeriod(1);
    g_CpuCycleAccum = g_CpuCycleAccum * 4.9999999e-05f;
    return (u32)((s32)(g_CpuCycleAccum * 0.2f) * 5);
}
RE_HOOK(0x00587B10, gsys_MeasureCpuMHz);

// 00587c20: OS version and CPU type. Returns 0 on a platform id 0 (Win32s).
u8 __cdecl gsys_DetectSystem()
{
    OSVERSIONINFOA os;
    memset(&os, 0, sizeof(os));
    os.dwOSVersionInfoSize = 0x94;
    GetVersionExA(&os);
    if (os.dwPlatformId == 0)
        return 0;
    if (os.dwPlatformId == 1 || os.dwPlatformId == 2) {
        g_OsType = os.dwPlatformId == 2 ? 2 : (os.dwMinorVersion == 10 ? 1 : 0);
        g_OsMinorVersion = os.dwMinorVersion;
        g_OsBuild = os.dwBuildNumber & 0xffff;
        g_OsMajorVersion = os.dwMajorVersion;
    }
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    g_AllocGranularity = si.dwAllocationGranularity;
    g_PageSize = si.dwPageSize;
    g_ProcessorMask = (u32)si.dwActiveProcessorMask;
    g_NumProcessors = si.dwNumberOfProcessors;
    if (si.dwProcessorType == 0x182) {
        g_CpuType = 0;
        g_CpuMHz = 0;
    } else if (si.dwProcessorType == 0x1e6) {
        g_CpuType = 1;
        g_CpuMHz = 0;
    } else if (si.dwProcessorType == 0x24a) {
        g_CpuType = 2;
        g_CpuMHz = (u16)gsys_MeasureCpuMHz();
    } else {
        g_CpuType = 0xff;
        g_CpuMHz = (u16)gsys_MeasureCpuMHz();
    }
    return 1;
}
RE_HOOK(0x00587C20, gsys_DetectSystem);

// 00587d60: Glide then D3D device enumeration into g_VideoDevices.
void __cdecl gsys_EnumerateVideoDevices()
{
    g_VideoDevices.count = 0;
    glide_EnumerateDevices(&g_VideoDevices);
    d3d_EnumerateDevices(&g_VideoDevices);
#ifdef RE_MODERN_RENDERER
    modern_EnumerateDevices(&g_VideoDevices);
#endif
}
RE_HOOK(0x00587D60, gsys_EnumerateVideoDevices);

// 00587d80: thread body of the game thread: set up FPU/debug font then run the app's main.
u32 __stdcall gsys_AppThreadProc(GsysThread* self)
{
    gsys_SetFpuControl();
    hal_DebugFontInit(self->id);
    gsys_SetErrorToLog(1);
    typedef u32 (__stdcall *AppMainRet)(GsysThread*);
    return ((AppMainRet)(g_AppDesc->appMain))(self);   // returns the app's result
}
RE_HOOK(0x00587D80, gsys_AppThreadProc);

// 00587ec0: periodic app timer (unused in this game: timerFn is NULL).
void __stdcall gsys_AppTimerCb(u32 id, u32 msg, u32 user, u32 dw1, u32 dw2)
{
    (void)id; (void)msg; (void)user; (void)dw1; (void)dw2;
    if (WaitForSingleObject(g_hAppQuitEvent, 0) == 0) {
        CloseHandle(g_hAppTimerSem);
        IAT_timeKillEvent(g_AppTimerId);
        IAT_timeEndPeriod(g_AppDesc->timerPeriodMs);
        SetEvent(g_hAppTimerDoneEvent);
        return;
    }
    WaitForSingleObject(g_hAppTimerSem, 0xffffffff);
    g_AppDesc->timerFn();
    ReleaseSemaphore(g_hAppTimerSem, 1, NULL);
}
RE_HOOK(0x00587EC0, gsys_AppTimerCb);

// 00587db0: start the app timer and the game thread.
void __cdecl gsys_StartAppThreads()
{
    g_AppActive = 1;
    if (g_AppDesc->timerFn != NULL) {
        g_hAppTimerDoneEvent = CreateEventA(NULL, 1, 0, NULL);
        if (g_hAppTimerDoneEvent == NULL)
            CRT_assertfail(STR(RE_ADDR(0x0063E3BC)), STR(RE_ADDR(0x0063E384)), 0x1fe);
        g_hAppTimerSem = CreateSemaphoreA(NULL, 1, 1, NULL);
        IAT_timeBeginPeriod(g_AppDesc->timerPeriodMs);
        g_AppTimerId = IAT_timeSetEvent(g_AppDesc->timerPeriodMs, 0, ((void*)(RE_CODE(0x00587EC0))), 0, 1);
    }
    if (g_AppDesc->appMain != NULL) {
        g_hAppQuitEvent = CreateEventA(NULL, 1, 0, NULL);
        if (g_hAppQuitEvent == NULL)
            CRT_assertfail(STR(RE_ADDR(0x0063E3A4)), STR(RE_ADDR(0x0063E384)), 0x209);
        g_hAppDoneEvent = CreateEventA(NULL, 1, 0, NULL);
        if (g_hAppDoneEvent == NULL)
            CRT_assertfail(STR(RE_ADDR(0x0063E38C)), STR(RE_ADDR(0x0063E384)), 0x20b);
        g_AppThreadId = gsys_CreateThread(8, 0x2000, 0xa, ((void*)(RE_CODE(0x00587D80))));
        gsys_StartThread(g_AppThreadId);
    }
}
RE_HOOK(0x00587DB0, gsys_StartAppThreads);

// 00587f40: signal quit and wait for the game thread (and timer) to finish.
void __cdecl gsys_StopAppThreads()
{
    if (g_AppDesc->appMain == NULL)
        return;
    HANDLE handles[2];
    u32 count = 1;
    handles[0] = g_hAppDoneEvent;
    if (g_AppDesc->timerFn != NULL) {
        count = 2;
        handles[1] = g_hAppTimerDoneEvent;
    }
    if (!SetEvent(g_hAppQuitEvent))
        CRT_assertfail(STR(RE_ADDR(0x0063E3D8)), STR(RE_ADDR(0x0063E384)), 0x221);
    WaitForMultipleObjects(count & 0xffff, handles, TRUE, 0xffffffff);
    CloseHandle(g_hAppDoneEvent);
    CloseHandle(g_hAppQuitEvent);
    if (g_AppDesc->timerFn != NULL)
        CloseHandle(g_hAppTimerDoneEvent);
}
RE_HOOK(0x00587F40, gsys_StopAppThreads);

// 00588710: 0 Glide, 1 D3D (3 and above fall through unchanged).
u8 __cdecl hal_SelectDriverType()
{
    u8 pref;
    u8 dev = g_AppDesc->hal.videoDevice;
    if (dev == 0xff)
        pref = g_AppDesc->video.driverPref;
    else
        pref = g_VideoDevices.driverType[dev];
    if (pref == 0)
        return glide_IsDllPresent() == 0;
    if (pref == 1)
        return 0;
    if (pref == 2)
        return 1;
#ifdef RE_MODERN_RENDERER
    if (pref == VIDEO_DRIVER_MODERN)
        return HAL_DRIVER_MODERN;
#endif
    return pref;
}
RE_HOOK(0x00588710, hal_SelectDriverType);

// 00588070: re-init the HAL and sound with new settings and remember them in the descriptor.
u8 __fastcall gsys_ChangeMode(AppVideoMode* video, AppHalConfig* hal, AppSoundConfig* sound)
{
    sndQuitEx();
    hal_FreeAll();
    if (gsys_FreeTempMemory() == 0)
        return 0;
    if (hal_SetMode(video->width, video->height, video->bpp, hal->borderTop, hal->borderBottom, 0, video->unk_09,
                    g_halDriverType, hal->vsync) == 0)
        return 0;
    hal_DebugFontInit(g_AppThreadId);
    if (g_SoundInitialized == 0)
        return 1;
    if (sound->enabled != 0) {
        if (sndInitEx(sound->sampleRate, sound->enabled, sound->voices, sound->channels, sound->numStudios,
                      sound->qualityFlags) != 0)
            return 0;
        memcpy(&g_AppDesc->video, video, 10);
        memcpy(&g_AppDesc->hal, hal, 16);
        memcpy(&g_AppDesc->sound, sound, 16);
    }
    return 1;
}
RE_HOOK(0x00588070, gsys_ChangeMode);
