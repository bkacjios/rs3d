// Test aid, not game code: the EXE links the MSVC debug CRT, whose failed asserts (_ASSERTE in
// dbgheap.c etc.) open a modal "Debug Assertion Failed!" box that blocks the game thread and that
// nothing automated can see. This replaces the box with a log line plus the caller chain, and
// carries on as if Ignore had been pressed.
//
// RE_ASSERT=exit ends the process (exit code 3) after logging instead, for scripted runs that
// should stop at the first assert.
#include "re/hook.h"

#include <windows.h>
#include <stdlib.h>

// 005a8de0: _CrtMessageWindow(reportType, file, lineText, module, message). Called by
// _CrtDbgReport with the formatted message; returns 0 ignore, 1 retry (break into debugger).
int __cdecl re_CrtMessageWindow(int reportType, const char* file, const char* line, const char* module,
                                const char* message)
{
    static const char* const kType[] = {"WARN", "ERROR", "ASSERT"};
    re_Log("CRT %s: %s%s%s%s %s", (unsigned)reportType < 3 ? kType[reportType] : "?", file ? file : "",
        line ? "(" : "", line ? line : "", line ? ")" : "", message ? message : "");
    (void)module;
    void* frames[24];
    USHORT n = RtlCaptureStackBackTrace(1, 24, frames, NULL);
    char buf[24 * 11 + 1];
    int len = 0;
    for (USHORT i = 0; i < n; i++)
        len += wsprintfA(buf + len, " %08lx", (unsigned long)(uintptr_t)frames[i]);
    buf[len] = 0;
    re_Log("CRT callers:%s", buf);
    const char* mode = getenv("RE_ASSERT");
    if (mode && !_stricmp(mode, "exit")) {
        re_Log("CRT: RE_ASSERT=exit, ending the process");
        ExitProcess(3);
    }
    return 0;
}
RE_HOOK(0x005A8DE0, re_CrtMessageWindow);
