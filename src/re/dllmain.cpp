// rogue_re.dll entry: verify the host EXE, then install hooks.
#include "re/hook.h"
#include "re/replay.h"

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace re {

// PE TimeDateStamp of ROGUE SQUADRON.EXE v1.0 CD (1999-06-28).
// sha256 90c94640a27fa2e062f5f9914cdaadb4dd43b6ec64727766957f8717cad04805
static const DWORD kGameTimestamp = 0x3777F753;

static FILE* g_logFile = nullptr;

void Log(const char* fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf - 2, fmt, ap);
    va_end(ap);
    strcat(buf, "\n");

    OutputDebugStringA(buf);
    if (!g_logFile)
        g_logFile = fopen("rogue_re.log", "a");
    if (g_logFile) {
        fputs(buf, g_logFile);
        fflush(g_logFile);
    }
}

static bool IsExpectedGame()
{
    auto base = (const BYTE*)GetModuleHandleA(nullptr);
    auto dos = (const IMAGE_DOS_HEADER*)base;
    auto nt = (const IMAGE_NT_HEADERS32*)(base + dos->e_lfanew);
    return base == (const BYTE*)0x400000 && nt->FileHeader.TimeDateStamp == kGameTimestamp;
}

} // namespace re

// Exported so the patched EXE has something to import (tools/patch_exe.py).
// Never called: the work happens in DllMain.
extern "C" __declspec(dllexport) int RE_Attach(void)
{
    return 0;
}

extern "C" BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID)
{
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(inst);

    re::Log("rogue_re: attach (pid %lu)", GetCurrentProcessId());
    if (!re::IsExpectedGame()) {
        re::Log("rogue_re: host is not ROGUE SQUADRON.EXE v1.0 at 0x400000: no hooks");
        return TRUE;
    }
    re::ApplyVariantPatches();
    int n = re::InstallHooks();
    re::Log("rogue_re: %d hook(s) installed", n);
#ifndef RE_NO_REPLAY
    re::ReplayStart();
#endif
    return TRUE;
}
