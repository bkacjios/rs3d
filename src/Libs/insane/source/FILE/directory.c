// INSANE "DIRECTORY=insane_directory": directory listing, drives, path helpers (Win32 + game CRT).
// File assignment provisional ("?directory.c"; no asserts). Owned here: 00520b50..005211c6.
// 00520df7..005210a1 are the table's slots 1..4 (the funcmap called them zlib). 00521148, 0052117f and
// 0052118e (Dos_*, Win32 stand-ins for DOS file calls) follow without padding, so they belong to this file
// too; nothing calls them. 005211d0 is NOT here (padding before it, no padding after): see gzio_file.c.

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "re/hook.h"
#include "Libs/insane/source/FILE/file.h"

RE_VAR(0x006B90CC, LecShareHost *, g_directoryHost);
RE_VAR_DEF(0x006B90CC, 0x4, LecShareHost *, g_directoryHost);
RE_VAR(0x006B90D0, void *, g_directoryHostParam);
RE_VAR_DEF(0x006B90D0, 0x4, void *, g_directoryHostParam);
RE_VAR(0x006B90C8, StdFileVtbl *, g_directoryFile);
RE_VAR_DEF(0x006B90C8, 0x4, StdFileVtbl *, g_directoryFile);
RE_VAR(0x00635040, LecModule, g_directoryModule);
RE_VAR(0x00635050, DirectoryVtbl, g_directoryVtbl);

RE_FUNC(0x005A32C0, int, __cdecl, crt_chdrive, (int drive));
RE_FUNC(0x005A3260, int, __cdecl, crt_getdrive, (void));
RE_FUNC(0x005A3350, int, __cdecl, crt_rename, (const char *from, const char *to));
RE_FUNC(0x005A1DA0, int, __cdecl, crt_remove, (const char *path));
RE_FUNC(0x005A4600, char *, __cdecl, crt_getcwd, (char *buf, int max));

// @ 0x00520b50  Directory_Register
s32 __cdecl Directory_Register(LecShareHost *host, void *param)
{
    g_directoryHost = host;
    g_directoryHostParam = param;
    host->Publish((char *)"LECMODULE=insane_directory", &g_directoryModule);
    g_directoryHost->Publish((char *)"DIRECTORY=insane_directory", &g_directoryVtbl);
    return 0;
}
RE_HOOK(0x00520B50, Directory_Register);

// @ 0x00520b91  Directory_Unregister
void __cdecl Directory_Unregister(void)
{
    g_directoryHost->Unpublish("DIRECTORY=insane_directory");
    g_directoryHost->Unpublish("LECMODULE=insane_directory");
}
RE_HOOK(0x00520B91, Directory_Unregister);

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
RE_HOOK(0x00520BB7, Directory_Startup);

// @ 0x00520bf9  Directory_Shutdown
void __cdecl Directory_Shutdown(void)
{
    g_directoryHost->Release(g_directoryFile);
}
RE_HOOK(0x00520BF9, Directory_Shutdown);

// @ 0x00520c10  Directory_SetDrive
void __cdecl Directory_SetDrive(s32 drive, s32 *ok)
{
    crt_chdrive(drive);
    *ok = 1;
}
RE_HOOK(0x00520C10, Directory_SetDrive);

// @ 0x00520c2a  Directory_GetDrive
void __cdecl Directory_GetDrive(s32 *drive)
{
    *drive = crt_getdrive();
}
RE_HOOK(0x00520C2A, Directory_GetDrive);

// @ 0x00520c39  Directory_Exists
// Quirk: the find handle is never closed.
s32 __cdecl Directory_Exists(const char *path)
{
    WIN32_FIND_DATAA fd;
    return FindFirstFileA(path, &fd) != INVALID_HANDLE_VALUE;
}
RE_HOOK(0x00520C39, Directory_Exists);

// @ 0x00520c61  Directory_Rename
s32 __cdecl Directory_Rename(const char *from, const char *to) { return crt_rename(from, to); }
RE_HOOK(0x00520C61, Directory_Rename);

// @ 0x00520c76  Directory_Remove
s32 __cdecl Directory_Remove(const char *path) { return crt_remove(path); }
RE_HOOK(0x00520C76, Directory_Remove);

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
RE_HOOK(0x00520C87, Directory_List);

// @ 0x00520df7  Directory_GetCwd  (slot +0x04)
// Current directory of the current drive into out; adds a trailing '\\' unless the path ends in ':', '\\'
// or '/' (or is empty, or does not fit: len >= max). Returns 0 on success, 1 when _getcwd fails.
s32 __cdecl Directory_GetCwd(char *out, s32 max)
{
    s32 failed = crt_getcwd(out, max) == 0;
    if (!failed) {
        s32 len = (s32)strlen(out);
        if (len != 0 && len < max && out[len - 1] != ':' && out[len - 1] != '\\' && out[len - 1] != '/')
            strcat(out, "\\");
    }
    return failed;
}
RE_HOOK(0x00520DF7, Directory_GetCwd);

// @ 0x00520e7d  Directory_ParentDir  (slot +0x08)
// Only for a path of at least 3 characters that ends in '\\' and has no ':' second from last (so "C:\\" stays):
// out = path up to and including the previous '\\' (or ':'); returns 0. Anything else returns -1 and leaves out alone.
// Quirk: a path that does not end in '\\' (as "C:\\DIR") is refused.
s32 __cdecl Directory_ParentDir(char *out, const char *path)
{
    s32 len = (s32)strlen(path);
    if (len >= 3 && path[len - 2] != ':' && path[len - 1] == '\\') {
        do {
            len--;
        } while (len != 0 && path[len - 1] != '\\' && path[len - 1] != ':');
        strncpy(out, path, len);
        out[len] = 0;
        return 0;
    }
    return -1;
}
RE_HOOK(0x00520E7D, Directory_ParentDir);

// @ 0x00520f09  Directory_MakePath  (slot +0x0c)
// out = base (or, with a "X:" prefix on rel, the current directory of drive X, read by switching drives and
// back) with rel appended one component at a time: ".." goes up (ParentDir, failure ignored), "." and empty
// components are skipped, others are appended with a '\\'. A leading single '\\' in rel restarts at the
// root, but writes the root slash at out[2] (the drive letter case; for a base without drive the text
// before is garbled: kept). The size argument is only passed on to GetCwd. Always returns 0.
s32 __cdecl Directory_MakePath(char *out, const char *base, const char *rel, s32 size)
{
    if (strlen(rel) >= 2 && rel[1] == ':') {
        s32 saved, ok;
        s32 letter;
        Directory_GetDrive(&saved);
        letter = rel[0];
        if (rel[0] >= 'a' && rel[0] <= 'z')
            letter = rel[0] - 0x20;
        Directory_SetDrive(letter - 0x40, &ok);
        Directory_GetCwd(out, size);
        Directory_SetDrive(saved, &ok);
        rel += 2;
    } else if (out != base) {
        strcpy(out, base);
    }
    if (rel[0] == '\\' && rel[1] != '\\') {
        out[2] = '\\';
        out[3] = 0;
        rel++;
    }
    while (*rel != 0) {
        const char *end = rel;
        while (*end != 0 && *end != '\\')
            end++;
        if (rel[0] == '.' && rel[1] == '.') {
            Directory_ParentDir(out, out);
        } else if (rel[0] != '.') {
            strncat(out, rel, end - rel);
            strcat(out, "\\");
        }
        if (*end == 0)
            break;
        rel = end + 1;
    }
    return 0;
}
RE_HOOK(0x00520F09, Directory_MakePath);

// @ 0x005210a1  Directory_ListDrives  (slot +0x10)
// "X:" records (30 bytes each) for A..Z whose root is removable, fixed, remote or CD-ROM; at most max.
s32 __cdecl Directory_ListDrives(char (*out)[30], s32 max)
{
    char root[4];
    s32 n = 0;
    for (s32 c = 'A'; c <= 'Z'; c++) {
        sprintf(root, "%c:\\", c);
        UINT type = GetDriveTypeA(root);
        if ((type == DRIVE_FIXED || type == DRIVE_REMOTE || type == DRIVE_CDROM || type == DRIVE_REMOVABLE) && n < max) {
            out[n][0] = (char)c;
            out[n][1] = ':';
            out[n][2] = 0;
            n++;
        }
    }
    return n;
}
RE_HOOK(0x005210A1, Directory_ListDrives);

// @ 0x00521148  Dos_Open: a CreateFileA stand-in for DOS "open for reading". mode is ignored. The handle goes
// to *handle; returns 0 when it is non-zero, 1 when 0. INVALID_HANDLE_VALUE (-1) therefore counts as success.
s32 __cdecl Dos_Open(const char *path, u32 mode, void **handle)
{
    (void)mode;
    *handle = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    return *handle == 0 ? 1 : 0;
}
RE_HOOK(0x00521148, Dos_Open);

// @ 0x0052117f  Dos_Close
void __cdecl Dos_Close(void *handle) { CloseHandle(handle); }
RE_HOOK(0x0052117F, Dos_Close);

// @ 0x0052118e  Dos_GetFileTime: DOS date and time of the last write time. Returns GetFileTime's BOOL (nonzero
// = ok; a DOS _dos_getftime returns 0 for ok), whatever FileTimeToDosDateTime does is ignored.
s32 __cdecl Dos_GetFileTime(void *handle, u16 *date, u16 *time)
{
    FILETIME creation, access, write;
    BOOL ok = GetFileTime(handle, &creation, &access, &write);
    FileTimeToDosDateTime(&write, date, time);
    return ok;
}
RE_HOOK(0x0052118E, Dos_GetFileTime);

RE_VAR_DATA(0x00635040, 0x10, LecModule, g_directoryModule,
{
    (void*)Directory_Register, (void*)Directory_Unregister, (void*)Directory_Startup, (void*)Directory_Shutdown,
});

RE_VAR_DATA(0x00635050, 0x20, DirectoryVtbl, g_directoryVtbl,
{
    (void*)Directory_List, (void*)Directory_GetCwd, (void*)Directory_ParentDir, (void*)Directory_MakePath,
    (void*)Directory_ListDrives, (void*)Directory_Exists, (void*)Directory_Rename, (void*)Directory_Remove,
});
