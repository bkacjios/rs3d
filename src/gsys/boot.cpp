// GSYS/HAL boot (Factor 5 library, gsys/boot.c per analysis/notes/funcmap.tsv).
// Decompiled from ROGUE SQUADRON.EXE v1.0. Neighbouring functions assert
// with "boot.c".
#include "re/hook.h"

#include <windows.h>
#include <string.h>

// Scratch copy of the command line; GetAppName returns a pointer into it.
// Size not yet known (next referenced global is at 0x006DF620).
#define g_appNameBuf RE_ARRAY(0x006DF524, char)

// "HAL": name used when there is no command line.
#define kDefaultAppName RE_ARRAY(0x0063E410, char)

// Returns the program's short name in upper case, derived from the first
// command-line token: strip the directory, the extension, and everything from
// the first space. "C:\Rogue\Rogue Squadron.exe" -> "ROGUE".
// The game uses it to build "<NAME>_ENABLE_LOG", "<NAME>_ENABLE_LOGFILE"
// (environment variables) and "<NAME>.LOG" (debug log file).
//
// Original quirks kept: unbounded copy; the '.' search runs over the whole
// buffer (a dot in a directory name cuts the path there); the ' ' search
// starts at the buffer start, not at the file name.
char* __cdecl HAL_GetAppName()
{
    const char* cmdLine = GetCommandLineA();
    if (cmdLine == nullptr)
        return kDefaultAppName;

    char* buf = g_appNameBuf;
    strcpy(buf, cmdLine);

    char* name = strrchr(buf, '\\');
    name = name ? name + 1 : buf;

    char* dot = strrchr(buf, '.');
    if (dot)
        *dot = '\0';

    char* space = strchr(buf, ' ');
    if (space)
        *space = '\0';

    for (char* p = name; *p; p++) {
        if (*p >= 'a' && *p <= 'z')
            *p -= 'a' - 'A';
    }

    re::Log("HAL_GetAppName -> \"%s\"", name);
    return name;
}
RE_HOOK(0x00588170, HAL_GetAppName);
