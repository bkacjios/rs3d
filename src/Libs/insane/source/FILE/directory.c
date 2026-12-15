// INSANE "DIRECTORY=insane_directory": directory listing, drives, path helpers (Win32 + game CRT).
// File assignment provisional ("?directory.c"; no asserts). Owned here: 00520b50..00520c87.
// The table also holds 00520df7, 00520e7d, 00520f09, 005210a1 (funcmap says zlib; they belong to
// this file but are not decompiled here) and probably 00521148..005211d0 (Win32 file open/time).

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "re/hook.h"
#include "insane/file.h"

#define g_directoryHost      RE_GLOBAL(0x006b90cc, LecShareHost *)
#define g_directoryHostParam RE_GLOBAL(0x006b90d0, void *)
#define g_directoryFile      RE_GLOBAL(0x006b90c8, StdFileVtbl *)
#define g_directoryModule    RE_GLOBAL(0x00635040, LecModule)
#define g_directoryVtbl      RE_GLOBAL(0x00635050, DirectoryVtbl)

RE_FUNC(0x005a32c0, int, __cdecl, crt_chdrive, (int drive));
RE_FUNC(0x005a3260, int, __cdecl, crt_getdrive, (void));
RE_FUNC(0x005a3350, int, __cdecl, crt_rename, (const char *from, const char *to));
RE_FUNC(0x005a1da0, int, __cdecl, crt_remove, (const char *path));

// @ 0x00520b50  Directory_Register
s32 __cdecl Directory_Register(LecShareHost *host, void *param)
{
    g_directoryHost = host;
    g_directoryHostParam = param;
    host->Publish((char *)"LECMODULE=insane_directory", &g_directoryModule);
    g_directoryHost->Publish((char *)"DIRECTORY=insane_directory", &g_directoryVtbl);
    return 0;
}
RE_HOOK(0x00520b50, Directory_Register);

// @ 0x00520b91  Directory_Unregister
void __cdecl Directory_Unregister(void)
{
    g_directoryHost->Unpublish("DIRECTORY=insane_directory");
    g_directoryHost->Unpublish("LECMODULE=insane_directory");
}
RE_HOOK(0x00520b91, Directory_Unregister);

// @ 0x00520bb7  Directory_Startup
// The game's param is "FILIO=insane_bundle", which names no FILE class, so FILE.io resolves to
// the first published FILE (insane_stdfile). Nothing here uses it.
s32 __cdecl Directory_Startup(void)
{
    g_directoryFile = (StdFileVtbl *)g_directoryHost->Acquire("FILE.io", (const char *)g_directoryHostParam);
    if (g_directoryFile == 0) {
        g_directoryHost->Error("Directory Module: Cannot allocate file services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x00520bb7, Directory_Startup);

// @ 0x00520bf9  Directory_Shutdown
void __cdecl Directory_Shutdown(void)
{
    g_directoryHost->Release(g_directoryFile);
}
RE_HOOK(0x00520bf9, Directory_Shutdown);

// @ 0x00520c10  Directory_SetDrive
void __cdecl Directory_SetDrive(s32 drive, s32 *ok)
{
    crt_chdrive(drive);
    *ok = 1;
}
RE_HOOK(0x00520c10, Directory_SetDrive);

// @ 0x00520c2a  Directory_GetDrive
void __cdecl Directory_GetDrive(s32 *drive)
{
    *drive = crt_getdrive();
}
RE_HOOK(0x00520c2a, Directory_GetDrive);

// @ 0x00520c39  Directory_Exists
// Quirk: the find handle is never closed.
s32 __cdecl Directory_Exists(const char *path)
{
    WIN32_FIND_DATAA fd;
    return FindFirstFileA(path, &fd) != INVALID_HANDLE_VALUE;
}
RE_HOOK(0x00520c39, Directory_Exists);

// @ 0x00520c61  Directory_Rename
s32 __cdecl Directory_Rename(const char *from, const char *to) { return crt_rename(from, to); }
RE_HOOK(0x00520c61, Directory_Rename);

// @ 0x00520c76  Directory_Remove
s32 __cdecl Directory_Remove(const char *path) { return crt_remove(path); }
RE_HOOK(0x00520c76, Directory_Remove);

// @ 0x00520c87  Directory_List
// Lists dir+pattern into 64-char records: subdirectories first (names starting with '.' skipped;
// flags & 1 skips this pass), then files (flags & 2 skips). Returns the count.
// Quirks: find handles are not closed; a name is copied with strncpy(.., 64) (no NUL if longer).
s32 __cdecl Directory_List(const char *dir, char (*out)[64], s32 max, const char *pattern, u32 flags)
{
    char spec[268];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    s32 n = 0;

    sprintf(spec, "%s%s", dir, pattern);
    if ((flags & 1) == 0) {
        h = FindFirstFileA(spec, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.')
                    strncpy(out[n++], fd.cFileName, 64);
            } while (FindNextFileA(h, &fd) && n < max);
        }
    }
    if ((flags & 2) == 0 && n < max) {
        h = FindFirstFileA(spec, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
                    strncpy(out[n++], fd.cFileName, 64);
            } while (FindNextFileA(h, &fd) && n < max);
        }
    }
    return n;
}
RE_HOOK(0x00520c87, Directory_List);
