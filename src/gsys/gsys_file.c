// gsys/gsys_file.c: the Factor 5 file layer (8 handles, data dir prefix, Win32 files).
// Decompiled from ROGUE SQUADRON.EXE v1.0 (0x005891a0..0x00589980).
// Every entry point locks the global critical section g_FileCS, resets g_FileError and
// validates the handle by searching g_Files (so a bad pointer gives error 10, not a crash).
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/gsys.h"

#include <windows.h>
#include <string.h>

#define g_FileError          RE_GLOBAL(0x006E03E8, u32)
RE_VAR(0x006E03F0, CRITICAL_SECTION, g_FileLock);
RE_VAR_DEF(0x006E03F0, 0x18, CRITICAL_SECTION, g_FileLock);
#define g_FileCS             (&g_FileLock)
#define g_DataDir            RE_ARRAY(0x006E0408, char)      // 264 bytes
RE_VAR(0x006E0510, GsysFile[8], g_Files);  // [8]
RE_VAR_DEF(0x006E0510, 0x880, GsysFile[8], g_Files);
#define g_FileSysInitialized RE_GLOBAL(0x006E0D90, u8)

static const int kNumFiles = 8;

// Game CRT: case-insensitive compare and sprintf (the DLL's own would work as well, but the
// original's locale handling is kept).
RE_FUNC(0x0059EFB0, int, __cdecl, game_stricmp, (const char* a, const char* b));
RE_FUNC(0x0059E470, int, __cdecl, game_sprintf, (char* dst, const char* fmt, ...));

// 005891a0: stores the data dir (without trailing backslash) and clears the handle table.
u32 __stdcall gsys_InitFileSystem(const char* dataDir)
{
    InitializeCriticalSection(g_FileCS);
    memset(g_Files, 0, sizeof(GsysFile) * kNumFiles);
    strcpy(g_DataDir, dataDir);
    if (g_DataDir[0] != '\0') {
        size_t len = strlen(g_DataDir);
        if (g_DataDir[len - 1] == '\\')
            g_DataDir[len - 1] = '\0';
    }
    g_FileSysInitialized = 1;
    return 1;
}
RE_HOOK(0x005891A0, gsys_InitFileSystem);

// 00589220: closes every open handle and deletes the lock.
u32 __cdecl gsys_ShutdownFileSystem()
{
    EnterCriticalSection(g_FileCS);
    for (int i = 0; i < kNumFiles; i++)
        if (g_Files[i].used == 1 && g_Files[i].open == 1)
            CloseHandle((HANDLE)g_Files[i].hFile);
    g_FileSysInitialized = 0;
    LeaveCriticalSection(g_FileCS);
    DeleteCriticalSection(g_FileCS);
    return 1;
}
RE_HOOK(0x00589220, gsys_ShutdownFileSystem);

// 005895b0: the used slot holding `name` (case-insensitive), or NULL.
GsysFile* __cdecl gsys_FindOpenFile(const char* name)
{
    for (int i = 0; i < kNumFiles; i++)
        if (g_Files[i].used == 1 && game_stricmp(g_Files[i].name, name) == 0)
            return &g_Files[i];
    return 0;
}
RE_HOOK(0x005895B0, gsys_FindOpenFile);

// 00589610: claims the first free slot and stores the name (no length check, as in the original).
GsysFile* __cdecl gsys_AllocFile(const char* name)
{
    for (int i = 0; i < kNumFiles; i++) {
        if (g_Files[i].used == 0) {
            g_Files[i].used = 1;
            strcpy(g_Files[i].name, name);
            return &g_Files[i];
        }
    }
    return 0;
}
RE_HOOK(0x00589610, gsys_AllocFile);

// 00589670: zeroes a slot.
void __cdecl gsys_ClearFile(GsysFile* f)
{
    memset(f, 0, sizeof(GsysFile));
}
RE_HOOK(0x00589670, gsys_ClearFile);

// Maps a Win32 error of CreateFile to GsysFileError.
static u32 MapOpenError(DWORD e)
{
    switch (e) {
    case 2: case 3: case 0xf: return GSYS_FERR_NOTFOUND;   // not found, path, drive
    case 4: case 0x12: return GSYS_FERR_NOHANDLE;          // too many open files, no more files
    case 0x1b: case 0x1e: case 0x3ee: case 0x570: return GSYS_FERR_EOF_OR_IO;
    case 0x1d: return GSYS_FERR_NOTREADY;
    default: return GSYS_FERR_OTHER;
    }
}

// 00589280: mode letters r w + b v; 'b' is required. Path is "<dataDir>\<name>".
GsysFile* __stdcall gsys_fopen(const char* name, const char* mode)
{
    EnterCriticalSection(g_FileCS);
    g_FileError = 0;
    if (gsys_FindOpenFile(name)) {
        g_FileError = GSYS_FERR_ALREADYOPEN;
        LeaveCriticalSection(g_FileCS);
        return 0;
    }
    GsysFile* f = gsys_AllocFile(name);
    if (!f) {
        g_FileError = GSYS_FERR_NOHANDLE;
        LeaveCriticalSection(g_FileCS);
        return 0;
    }
    f->modeV = f->modeBinary = f->modeWrite = f->modeRead = 0;
    bool bad = false;
    for (int i = 0; i < (int)strlen(mode); i++) {
        switch (mode[i]) {
        case '+': f->modeWrite = 1; f->modeRead = 1; break;
        case 'b': f->modeBinary = 1; break;
        case 'r': f->modeRead = 1; break;
        case 'v': f->modeV = 1; break;
        case 'w': f->modeWrite = 1; break;
        default: bad = true; break;
        }
        if (bad) break;
    }
    if (bad || f->modeBinary == 0) {
        g_FileError = GSYS_FERR_BADMODE;
        gsys_ClearFile(f);
        LeaveCriticalSection(g_FileCS);
        return 0;
    }

    char path[260];
#if defined(RE_STANDALONE) && defined(RE_ENHANCEMENTS)
    if (name[0] != 0 && name[1] == ':')     // absolute: a mod's archive (re/mods.c)
        game_sprintf(path, "%s", name);
    else
#endif
    game_sprintf(path, "%s\\%s", g_DataDir, name);
    DWORD disposition;
    if (f->modeWrite == 1 && f->modeRead == 0) disposition = CREATE_ALWAYS;
    else if (f->modeWrite != 0) disposition = OPEN_ALWAYS;
    else if (f->modeRead == 1) disposition = OPEN_EXISTING;
    else disposition = OPEN_ALWAYS;
    DWORD access;
    if (f->modeRead == 0 || f->modeWrite == 0)
        access = f->modeWrite ? GENERIC_WRITE : GENERIC_READ;   // original arithmetic wraps to 0x40000000
    else
        access = GENERIC_READ | GENERIC_WRITE;
    HANDLE h = CreateFileA(path, access, FILE_SHARE_READ, 0, disposition,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, 0);
    f->hFile = h;
    if (h != INVALID_HANDLE_VALUE) {
        f->open = 1;
        LeaveCriticalSection(g_FileCS);
        return f;
    }
    g_FileError = MapOpenError(GetLastError());
    gsys_ClearFile(f);
    LeaveCriticalSection(g_FileCS);
    return 0;
}
RE_HOOK(0x00589280, gsys_fopen);

// Validates a handle: must be one of the 8 slots and open. Sets g_FileError otherwise.
// Called with the lock held.
static GsysFile* LookupOpen(GsysFile* f)
{
    GsysFile* found = 0;
    for (int i = 0; i < kNumFiles; i++)
        if (f == &g_Files[i]) { found = &g_Files[i]; break; }
    if (!found) {
        g_FileError = GSYS_FERR_BADHANDLE;
        return 0;
    }
    if (found->open == 0) {
        g_FileError = GSYS_FERR_NOTOPEN;
        return 0;
    }
    return found;
}

// 00589680
u32 __stdcall gsys_fclose(GsysFile* f)
{
    EnterCriticalSection(g_FileCS);
    g_FileError = 0;
    GsysFile* h = LookupOpen(f);
    if (!h) {
        LeaveCriticalSection(g_FileCS);
        return 0;
    }
    CloseHandle((HANDLE)h->hFile);
    gsys_ClearFile(h);
    LeaveCriticalSection(g_FileCS);
    return 1;
}
RE_HOOK(0x00589680, gsys_fclose);

// 00589740: whence 0 begin, 1 current, 2 end (anything else is a bad handle error, as in the original).
u32 __stdcall gsys_fseek(GsysFile* f, s32 offset, int whence)
{
    EnterCriticalSection(g_FileCS);
    g_FileError = 0;
    GsysFile* h = 0;
    for (int i = 0; i < kNumFiles; i++)
        if (f == &g_Files[i]) { h = &g_Files[i]; break; }
    if (!h) {
        g_FileError = GSYS_FERR_BADHANDLE;
        LeaveCriticalSection(g_FileCS);
        return 0;
    }
    if (h->open == 0) {
        g_FileError = GSYS_FERR_NOTOPEN;
        LeaveCriticalSection(g_FileCS);
        return 0;
    }
    if (whence != 0 && whence != 1 && whence != 2) {
        g_FileError = GSYS_FERR_BADHANDLE;
        LeaveCriticalSection(g_FileCS);
        return 0;
    }
    DWORD pos = SetFilePointer((HANDLE)h->hFile, offset, 0, (DWORD)whence);
    h->pos = pos;
    if (pos == 0xffffffff) {
        g_FileError = GSYS_FERR_SEEK;
        LeaveCriticalSection(g_FileCS);
        return 0;
    }
    LeaveCriticalSection(g_FileCS);
    return 1;
}
RE_HOOK(0x00589740, gsys_fseek);

// 00589840: returns the number of whole items read (bytes read / size).
u32 __stdcall gsys_fread(void* buf, u32 size, u32 count, GsysFile* f)
{
    EnterCriticalSection(g_FileCS);
    g_FileError = 0;
    GsysFile* h = LookupOpen(f);
    if (!h) {
        LeaveCriticalSection(g_FileCS);
        return 0;
    }
    DWORD got = 0;
    BOOL ok = ReadFile((HANDLE)h->hFile, buf, count * size, &got, 0);
    if (!ok) {
        if (got == 0) {
            g_FileError = GSYS_FERR_READ;
            LeaveCriticalSection(g_FileCS);
            return 0;
        }
        // ERROR_HANDLE_EOF (0x26) keeps error 8, any other failure becomes 9
        g_FileError = (GetLastError() != 0x26) + 8;
    } else if (got != count * size) {
        g_FileError = GSYS_FERR_READ;
    }
    h->pos += got;
    LeaveCriticalSection(g_FileCS);
    return got / size;
}
RE_HOOK(0x00589840, gsys_fread);

// 00589980
u32 __stdcall gsys_filelength(GsysFile* f)
{
    EnterCriticalSection(g_FileCS);
    g_FileError = 0;
    GsysFile* h = LookupOpen(f);
    if (!h) {
        LeaveCriticalSection(g_FileCS);
        return 0;
    }
    DWORD len = GetFileSize((HANDLE)h->hFile, 0);
    LeaveCriticalSection(g_FileCS);
    return len;
}
RE_HOOK(0x00589980, gsys_filelength);
