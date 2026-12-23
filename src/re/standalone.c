// Entry point of the standalone EXE (RE_STANDALONE). The compiler's start-up code calls WinMain (on Linux src/linux/main.c
// does); the game's own is App_WinMain (src/gsys/gsys_window.c). The original data is linked in as the object re_image
// (tools/make_image.py), so nothing has to be loaded or patched here; only a program without it reads it now (sdl/find_game.c).
#ifdef RE_STANDALONE

#include "re/hook.h"
#include "re/replay.h"
#ifdef RE_ENHANCEMENTS
#include "re/mods.h"
#endif
#ifdef RE_EDITOR
#include "editor/editor.h"
#endif

#include <windows.h>

RE_FUNC(0x00588200, int, __stdcall, App_WinMain, (HINSTANCE inst, HINSTANCE prev, LPSTR cmdLine, int show));
#if defined(RE_NO_ORIGINAL) && defined(_WIN32)
#include "sdl/find_game.h"
#endif
#ifdef RE_EMBED_DATA
int re_EmbedUnpack(void);   // src/re/embedded.c
#endif

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdLine, int show)
{
    // The MSVC start-up sets the x87 to 53-bit precision (_setdefaultprecision), the MinGW one to 64-bit. Windows
    // starts new threads with 53 bits, as the original relies on.
#ifdef __i386__
    const unsigned short cw = 0x27f;
    __asm__ volatile("fldcw %0" : : "m"(cw));
#endif
#if defined(RE_NO_ORIGINAL) && defined(_WIN32)   // on Linux main.c has done it
    if (!re_FindGame())
        return 1;
#endif
    re_Log("rogue: standalone EXE (pid %lu)", GetCurrentProcessId());
#ifdef RE_ENHANCEMENTS
    // Windows' display scaling: real pixels, so that the resolutions and the full screen are the monitor's own.
    BOOL(WINAPI* setDpiAware)(void) = (void*)GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDPIAware");
    if (setDpiAware)
        setDpiAware();
#endif
#ifdef RE_EMBED_DATA
    if (!re_EmbedUnpack()) {
        MessageBoxA(NULL, "The game's data could not be unpacked to %LOCALAPPDATA%\\Rogue Squadron RE (see rogue_re.log).",
                    "Rogue Squadron RE", MB_ICONERROR);
        return 1;
    }
#endif
    ReplayStart();
#ifdef RE_ENHANCEMENTS
    mods_FromCommandLine(cmdLine);          // -mod <name>: mods\<name> (re/mods.c)
#endif
#ifdef RE_EDITOR
    editor_ParseCommandLine(cmdLine);       // -editor [level]
#endif
    return App_WinMain(inst, prev, cmdLine, show);
}

#endif
