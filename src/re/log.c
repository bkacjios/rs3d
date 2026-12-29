// re_Log: our own log, rogue_re.log in the game's folder and OutputDebugString.
#include "re/hook.h"

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#ifdef RE_EDITOR
#include "editor/console.h"
#endif

static FILE* g_logFile = NULL;

static void Write(int level, const char* fmt, va_list ap)
{
    char buf[1024];
    vsnprintf(buf, sizeof buf - 2, fmt, ap);
    // Some callers end the message with a newline themselves: drop it, so that each message ends with exactly one.
    size_t len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
        buf[--len] = '\0';
    strcat(buf, "\n");

    OutputDebugStringA(buf);
    if (!g_logFile)
        g_logFile = fopen("rogue_re.log", "a");
    if (g_logFile) {
        fputs(buf, g_logFile);
        fflush(g_logFile);
    }
#ifdef RE_EDITOR
    console_Add(level, buf);
#else
    (void)level;
#endif
}

void re_Log(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    Write(RE_LOG_INFO, fmt, ap);
    va_end(ap);
}

void re_LogAt(int level, const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    Write(level, fmt, ap);
    va_end(ap);
}
