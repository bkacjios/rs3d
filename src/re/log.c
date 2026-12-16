// re_Log: our own log, rogue_re.log in the game's folder and OutputDebugString.
#include "re/hook.h"

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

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
