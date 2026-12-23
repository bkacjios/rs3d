// gsys/boot.c: WinMain, the "HALClass" window procedure and the message pump.
// Decompiled from ROGUE SQUADRON.EXE v1.0. Platform layer of the Factor 5 HAL/GSYS.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/gsys.h"
#if defined(RE_STANDALONE) && defined(RE_ENHANCEMENTS)
#include "re/mods.h"
#endif

#include <windows.h>

RE_VAR(0x00796620, HINSTANCE, g_hInstance);
RE_VAR(0x00796624, char *, g_CmdLine);
RE_VAR_DEF(0x00796624, 0x4, char *, g_CmdLine);
RE_VAR(0x00796628, void *, g_hMainWnd);
#define g_LogWindowId        RE_GLOBAL(0x0079662C, u16)
#define g_OsMinorVersion     RE_GLOBAL(0x00796630, u32)
#define g_OsMajorVersion     RE_GLOBAL(0x00796634, u32)
#define g_OsBuild            RE_GLOBAL(0x00796638, u32)
#define g_NumProcessors      RE_GLOBAL(0x00796644, u32)
#define g_OsType             RE_GLOBAL(0x0079664C, u8)   // 0 Win95, 1 Win98, 2 NT
#define g_CpuType            RE_GLOBAL(0x0079664D, u8)   // 0 386, 1 486, 2 Pentium
#define g_CpuMHz             RE_GLOBAL(0x0079664E, u16)
#define g_AppActive          RE_GLOBAL(0x00796650, u8)
#define g_LogWindowEnabled   RE_GLOBAL(0x00796651, u8)
#define g_LogFileEnabled     RE_GLOBAL(0x00796652, u8)
RE_VAR(0x007905C8, AppDescriptor *, g_AppDesc);
RE_VAR_DEF(0x007905C8, 0x4, AppDescriptor *, g_AppDesc);
#define g_halDriverType      RE_GLOBAL(0x00790830, u8)   // 0 Glide, 1/2 D3D, 0xff none yet
#define g_SoundInitialized   RE_GLOBAL(0x006DF510, u8)
#define g_MessageLoopRunning RE_GLOBAL(0x006DF520, u8)
#define g_AppWasDeactivated  RE_GLOBAL(0x006DFB98, u8)
#ifdef RE_MODERN_RENDERER
extern VideoDeviceList g_VideoDevices;   // gsys_boot.c
#else
RE_VAR(0x006DF628, VideoDeviceList, g_VideoDevices);
#endif

// Original helpers.
RE_FUNC(0x0059E470, int,  __cdecl,    CRT_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x005A3C30, char*, __cdecl,   CRT_getenv, (const char* name));
RE_FUNC(0x00588170, char*, __cdecl,   gsys_GetAppName, ());
RE_FUNC(0x00587880, u8,   __fastcall, gsys_CreateMainWindow, (char* title));
RE_FUNC(0x00587970, void, __fastcall, gsys_OpenLogFile, (char* fileName));
RE_FUNC(0x00587A10, void, __fastcall, gsys_LogLine, (const char* text));
RE_FUNC(0x00587A50, void, __cdecl,    gsys_LogPrintf, (const char* fmt, ...));
RE_FUNC(0x00587C20, u8,   __cdecl,    gsys_DetectSystem, ());
RE_FUNC(0x0046BD9F, AppDescriptor*, __stdcall, ParseCommandLine_GetAppDescriptor, (char* cmdLine));
RE_FUNC(0x00587D60, void, __cdecl,    gsys_EnumerateVideoDevices, ());
RE_FUNC(0x005845B0, u8,   __stdcall,  gsys_InitMemory, (u32 budget));
RE_FUNC(0x005845F0, u8,   __cdecl,    gsys_ShutdownMemory, ());
RE_FUNC(0x00588760, u8,   __cdecl,    gsys_InitThreads, ());
RE_FUNC(0x005887A0, u8,   __cdecl,    gsys_ShutdownThreads, ());
RE_FUNC(0x005891A0, u8,   __stdcall,  gsys_InitFileSystem, (char* dataDir));
RE_FUNC(0x00589220, u8,   __cdecl,    gsys_ShutdownFileSystem, ());
RE_FUNC(0x00586A00, u8,   __stdcall,  gsys_SetupPCResourceManager, (u32 cacheSize, u32 unused, char* headerFile, char* dataFile));
RE_FUNC(0x00586B50, u8,   __cdecl,    gsys_ShutdownResourceManager, ());
RE_FUNC(0x00586050, u8,   __cdecl,    gsys_InitInput, ());
RE_FUNC(0x005860C0, void, __cdecl,    gsys_ShutdownInput, ());
RE_FUNC(0x00587640, void, __fastcall, gsys_FatalError, (const char* msg));
RE_FUNC(0x00587950, void, __cdecl,    gsys_ShowMainWindow, ());
RE_FUNC(0x00587660, void, __cdecl,    gsys_Nop, ());
RE_FUNC(0x00587DB0, void, __cdecl,    gsys_StartAppThreads, ());
RE_FUNC(0x00587F40, void, __cdecl,    gsys_StopAppThreads, ());
RE_FUNC(0x00588710, u8,   __cdecl,    hal_SelectDriverType, ());
RE_FUNC(0x005812C0, u8,   __fastcall, ddraw_Init, (u8 driver, u8 fullscreen, u32 device));
RE_FUNC(0x005814E0, void, __cdecl,    ddraw_Shutdown, ());
RE_FUNC(0x0056EB10, u8,   __fastcall, hal_Init, (u16 width, u16 height, u16 bpp, u16 p4, u16 p5, u32 zero, u8 p7, u8 driver, u32 p9, u32 device));
RE_FUNC(0x0056EE50, void, __cdecl,    hal_Shutdown, ());
RE_FUNC(0x00593C34, s32,  __fastcall, sndInit, (u32 rate, u8 enabled, u8 voices, u8 channels, u8 one, u16 p6, u32 quality, HWND hwnd));
RE_FUNC(0x00593D46, void, __cdecl,    sndQuit, ());
RE_FUNC(0x00593DBA, void, __fastcall, snd_SetHwFlag, (u8 value));
RE_FUNC(0x0058A540, u8,   __cdecl,    LogWin_RegisterClass, ());
RE_FUNC(0x0058A3E0, u16,  __fastcall, LogWin_Create, (const char* title, s16 x, s16 y, s16 w, s16 h, u16 cols, u16 rows, u8 autoScroll));
RE_FUNC(0x0058A5F0, void, __cdecl,    LogWin_DestroyAll, ());
RE_FUNC(0x0056E930, void, __cdecl,    hal_RenderLock, ());
RE_FUNC(0x0056E940, void, __cdecl,    hal_RenderUnlock, ());
RE_FUNC(0x0056EF00, void, __cdecl,    hal_Suspend, ());
RE_FUNC(0x0056EF20, void, __cdecl,    hal_Resume, ());
RE_FUNC(0x00570FD0, void, __cdecl,    glide_TexMemReset, ());

void __fastcall gsys_QueueKeyChar(u32 ch, u16 scan, u8 released);   // gsys/gsys_input.c

// 00587670: window procedure of the main window ("HALClass").
// Everything except key messages, (de)activation and a few system commands goes
// to DefWindowProc. Messages are ignored until WinMain's message loop is running.
LRESULT __stdcall gsys_MainWndProc(HWND hwnd, u32 msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE:
        return 0;

    case WM_DESTROY:
        if (!g_MessageLoopRunning)
            return 0;
        gsys_Nop();
        hal_RenderLock();
        g_AppWasDeactivated = 1;
        g_AppActive = 0;
        hal_RenderUnlock();
        PostQuitMessage(0);
        return 0;

    case WM_ACTIVATEAPP:
        if (g_MessageLoopRunning && !g_AppWasDeactivated) {
            if (wParam == 0) {
                // Deactivated: stop sound, minimize in Glide mode, suspend the HAL.
                snd_SetHwFlag(1);
                hal_RenderLock();
                g_AppActive = 0;
                if (g_halDriverType == 0)
                    ShowWindow(g_hMainWnd, SW_MINIMIZE);
                hal_Suspend();
                hal_RenderUnlock();
                return 1;
            }
            hal_RenderLock();
            g_AppActive = 1;
            gsys_ShowMainWindow();
            hal_Resume();
            if (g_halDriverType == 0)
                glide_TexMemReset();
            hal_RenderUnlock();
            snd_SetHwFlag(0);
            return 1;
        }
        break;

    case WM_SETCURSOR:
        if (g_MessageLoopRunning)
            SetCursor(NULL);
        return 1;

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (g_MessageLoopRunning) {
            // The original passes 1 for key down, 0 for key up (the parameter
            // is named `released` in gsys_QueueKeyChar but holds the down state).
            gsys_QueueKeyChar((u32)wParam, (u16)(((u32)lParam >> 16) & 0x1ff), 1);
            return 0;
        }
        break;

    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (g_MessageLoopRunning) {
            gsys_QueueKeyChar((u32)wParam, (u16)(((u32)lParam >> 16) & 0x1ff), 0);
            return 0;
        }
        break;

    case WM_SYSCOMMAND:
        // Swallow screensaver, monitor power, menu activation (ALT) and the
        // scroll commands that would stall the game.
        if (wParam == 0xf050 || wParam == 0xf020 || wParam == 0xf040 || wParam == 0xf130)
            return 0;
        break;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}
RE_HOOK(0x00587670, gsys_MainWndProc);

// 00588200: entry point called by the CRT startup. Brings up GSYS (memory, threads,
// file system, resource manager, input), sound, DirectDraw and the HAL, starts the
// application threads, then pumps messages until WM_QUIT and tears everything down
// in reverse order. Failure paths unwind only what was initialised (quirk: a
// DirectDraw failure does not call sndQuit).
s32 __stdcall App_WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char* cmdLine, s32 nShowCmd)
{
    MSG msg;
    char appName[512];
    char buf[640];
    msg.wParam = 0;

    g_hInstance = hInstance;
    g_CmdLine = cmdLine;
    strcpy(appName, gsys_GetAppName());

    g_halDriverType = 0xff;
    g_MessageLoopRunning = 0;
    g_LogWindowEnabled = 0;
    CRT_sprintf(buf, "%s_ENABLE_LOG", appName);
    if (CRT_getenv(buf) != NULL && LogWin_RegisterClass())
        g_LogWindowEnabled = 1;

    if (!gsys_CreateMainWindow(appName))
        return 0;

    CRT_sprintf(buf, "%s_ENABLE_LOGFILE", appName);
    if (CRT_getenv(buf) == NULL && !g_LogWindowEnabled) {
        g_LogFileEnabled = 0;
    } else {
        g_LogFileEnabled = 1;
        CRT_sprintf(buf, "%s.LOG", appName);
        gsys_OpenLogFile(buf);
        if (g_LogWindowEnabled)
            g_LogWindowId = LogWin_Create("Main log", 0, 0, 0x50, 0x1e, 0x78, 200, 1);
    }

    gsys_LogLine("HAL/GSYS - Windows95/98 0.342 - Fri Nov 13 12:19:41 1998\n");
    gsys_DetectSystem();

    const char* cpu;
    if (g_CpuType == 0)
        cpu = "386";
    else if (g_CpuType == 1)
        cpu = "486";
    else
        cpu = (g_CpuType == 2) ? "Pentium" : "unknown";
    const char* os;
    if (g_OsType == 0)
        os = "95";
    else
        os = (g_OsType == 1) ? "98" : "NT";
    gsys_LogPrintf("System information:\nWindows %s Version %d.%d Build %d\n%d processor(s) (%s,%dMhz)\n\n",
                   os, g_OsMajorVersion, g_OsMinorVersion, g_OsBuild, g_NumProcessors, cpu, (u32)g_CpuMHz);

    g_AppDesc = ParseCommandLine_GetAppDescriptor(g_CmdLine);
    if (g_AppDesc->preInit != NULL) {
        gsys_EnumerateVideoDevices();
        g_AppDesc->preInit(&g_VideoDevices);
    }

    if (!gsys_InitMemory(0x4000000)) {
        gsys_FatalError("Could not initialize GSYS memory manager.");
    } else {
        gsys_LogLine("Memory manager initialized.");
        if (!gsys_InitThreads()) {
            gsys_FatalError("Could not initialize GSYS thread manager.");
            gsys_ShutdownMemory();
        } else {
            gsys_LogLine("Thread manager initialized.");
            if (!gsys_InitFileSystem(g_AppDesc->dataDir)) {
                gsys_FatalError("Could not initialize GSYS file system.");
                gsys_ShutdownThreads();
                gsys_ShutdownMemory();
            } else {
                gsys_LogLine("Filesystem initialized.");
                const char* resHeader = g_AppDesc->resHeaderFile;
                const char* resData = g_AppDesc->resDataFile;
#if defined(RE_STANDALONE) && defined(RE_ENHANCEMENTS)
                mods_ArchiveFiles(&resHeader, &resData);   // a mod's DATA.HDR / DATA.DAT (re/mods.c)
#endif
                if (!gsys_SetupPCResourceManager(g_AppDesc->resCacheSize, 0, resHeader, resData)) {
                    gsys_FatalError("Could not initialize GSYS resource manager.");
                    gsys_ShutdownFileSystem();
                    gsys_ShutdownThreads();
                    gsys_ShutdownMemory();
                } else {
                    gsys_LogLine("Resource manager initialized.");
                    if (!gsys_InitInput()) {
                        gsys_FatalError("Could not initialize GSYS input manager.");
                        gsys_ShutdownResourceManager();
                        gsys_ShutdownFileSystem();
                        gsys_ShutdownThreads();
                        gsys_ShutdownMemory();
                    } else {
                        gsys_LogLine("GSYS input system initialized.");
                        bool ok = true;
                        if (g_AppDesc->sound.enabled == 0) {
                            g_SoundInitialized = 0;
                        } else {
                            g_SoundInitialized = 1;
                            if (sndInit(g_AppDesc->sound.sampleRate, g_AppDesc->sound.enabled,
                                        g_AppDesc->sound.voices, g_AppDesc->sound.channels, 1,
                                        g_AppDesc->sound.numStudios, g_AppDesc->sound.qualityFlags,
                                        g_hMainWnd) != 0) {
                                gsys_FatalError("Could not initialize SAL/MOSysFX.");
                                gsys_ShutdownInput();
                                gsys_ShutdownResourceManager();
                                gsys_ShutdownFileSystem();
                                gsys_ShutdownThreads();
                                gsys_ShutdownMemory();
                                ok = false;
                            } else {
                                gsys_LogLine("SAL/MOSysFX initialized.");
                            }
                        }
                        if (ok) {
                            gsys_ShowMainWindow();
                            u8 driver = hal_SelectDriverType();
                            u8 devIdx = g_AppDesc->hal.videoDevice;
                            u32 ddevice = (devIdx == 0xff) ? 0 : g_VideoDevices.ddrawDevice[devIdx];
                            if (!ddraw_Init(driver, (u8)((g_AppDesc->hal.flags >> 31) & 1), ddevice)) {
                                gsys_FatalError("Could not initialize DirectDraw.");
                                gsys_ShutdownInput();
                                gsys_ShutdownResourceManager();
                                gsys_ShutdownFileSystem();
                                gsys_ShutdownThreads();
                                gsys_ShutdownMemory();
                            } else {
                                gsys_LogLine("DirectDraw initialized.");
                                devIdx = g_AppDesc->hal.videoDevice;
                                ddevice = (devIdx == 0xff) ? 0 : g_VideoDevices.ddrawDevice[devIdx];
                                if (!hal_Init(g_AppDesc->video.width, g_AppDesc->video.height,
                                              g_AppDesc->video.bpp, g_AppDesc->hal.borderTop,
                                              g_AppDesc->hal.borderBottom, 0, g_AppDesc->video.unk_09,
                                              driver, g_AppDesc->hal.vsync, ddevice)) {
                                    ddraw_Shutdown();
                                    gsys_FatalError("Could not initialize HAL.");
                                    sndQuit();
                                    gsys_ShutdownInput();
                                    gsys_ShutdownResourceManager();
                                    gsys_ShutdownFileSystem();
                                    gsys_ShutdownThreads();
                                    gsys_ShutdownMemory();
                                } else {
                                    gsys_LogLine("HAL initialized.");
                                    gsys_StartAppThreads();
                                    g_MessageLoopRunning = 1;
                                    while (GetMessageA(&msg, NULL, 0, 0)) {
                                        TranslateMessage(&msg);
                                        DispatchMessageA(&msg);
                                    }
                                    gsys_StopAppThreads();
                                    hal_Shutdown();
                                    ddraw_Shutdown();
                                    sndQuit();
                                    gsys_ShutdownInput();
                                    gsys_ShutdownResourceManager();
                                    gsys_ShutdownFileSystem();
                                    gsys_ShutdownThreads();
                                    gsys_ShutdownMemory();
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (g_LogWindowEnabled)
        LogWin_DestroyAll();
    return (s32)msg.wParam;
}
RE_HOOK(0x00588200, App_WinMain);
