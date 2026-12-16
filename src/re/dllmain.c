// rogue_re.dll entry: verify the host EXE, then install hooks.
#include "re/hook.h"
#include "re/replay.h"

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
// PE TimeDateStamp of ROGUE SQUADRON.EXE v1.0 CD (1999-06-28).
// sha256 90c94640a27fa2e062f5f9914cdaadb4dd43b6ec64727766957f8717cad04805
static const DWORD kGameTimestamp = 0x3777F753;

static FILE* g_logFile = NULL;

void re_Log(const char* fmt, ...)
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

static bool re_IsExpectedGame()
{
    const BYTE* base = (const BYTE*)GetModuleHandleA(NULL);
    const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)base;
    const IMAGE_NT_HEADERS32* nt = (const IMAGE_NT_HEADERS32*)(base + dos->e_lfanew);
    return base == (const BYTE*)0x400000 && nt->FileHeader.TimeDateStamp == kGameTimestamp;
}
// Exported so the patched EXE has something to import (tools/patch_exe.py).
// Never called: the work happens in DllMain.
__declspec(dllexport) int RE_Attach(void)
{
    return 0;
}
// First bytes of .text (0x401000) of the decrypted EXE. The Steam EXE is wrapped by SteamStub:
// its .text is encrypted on disk and decrypted by the stub (.bind section) after the DLLs are
// loaded, so hooks written in DllMain would be overwritten. Then the hooks wait for decryption.
static const BYTE kTextStart[16] = {0x55, 0x8b, 0xec, 0x51, 0x8b, 0x45, 0x10, 0x89,
                                    0x45, 0xfc, 0x8b, 0x4d, 0x08, 0x33, 0xd2, 0x8a};

static bool re_TextDecrypted()
{
    return memcmp((const void*)0x00401000, kTextStart, sizeof kTextStart) == 0;
}

static void re_Install()
{
    ApplyVariantPatches();
#ifdef RE_DIRECT
    re_Log("rogue_re: direct calls, %d pointer(s) in the EXE redirected", RedirectPointers());
#endif
    int n = InstallHooks();
    re_Log("rogue_re: %d hook(s) installed", n);
#ifndef RE_NO_REPLAY
    ReplayStart();
#endif
}

static DWORD WINAPI re_WaitForDecryption(LPVOID)
{
    for (DWORD start = GetTickCount(); GetTickCount() - start < 30000;) {
        if (re_TextDecrypted()) {
            re_Log("rogue_re: .text decrypted after %lu ms", GetTickCount() - start);
            re_Install();
            return 0;
        }
        Sleep(0);
    }
    re_Log("rogue_re: .text never matched the expected code: no hooks");
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID)
{
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(inst);

    re_Log("rogue_re: attach (pid %lu)", GetCurrentProcessId());
    if (!re_IsExpectedGame()) {
        re_Log("rogue_re: host is not ROGUE SQUADRON.EXE v1.0 at 0x400000: no hooks");
        return TRUE;
    }
    if (re_TextDecrypted()) {
        re_Install();
    } else {
        re_Log("rogue_re: .text encrypted (SteamStub): installing hooks after decryption");
        CreateThread(NULL, 0, re_WaitForDecryption, NULL, 0, NULL);
    }
    return TRUE;
}
