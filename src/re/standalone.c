// Entry point of the standalone EXE (RE_STANDALONE). The compiler's start-up code calls WinMain; the game's own is
// App_WinMain (src/gsys/gsys_window.c). The original data sections are in this EXE at their old addresses
// (tools/make_exe.py), so nothing has to be loaded or patched here.
#ifdef RE_STANDALONE

#include "re/hook.h"
#include "re/replay.h"

#include <windows.h>

RE_FUNC(0x00588200, int, __stdcall, App_WinMain, (HINSTANCE inst, HINSTANCE prev, LPSTR cmdLine, int show));

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdLine, int show)
{
    // The MSVC start-up sets the x87 to 53-bit precision (_setdefaultprecision), the MinGW one to 64-bit. Windows
    // starts new threads with 53 bits, as the original relies on.
    const unsigned short cw = 0x27f;
    __asm__ volatile("fldcw %0" : : "m"(cw));
    re_Log("rogue: standalone EXE (pid %lu)", GetCurrentProcessId());
    ReplayStart();
    return App_WinMain(inst, prev, cmdLine, show);
}

#endif
