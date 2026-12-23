// RE_ENHANCEMENTS (standalone): data files replaced by mods (see mods.h).
#if defined(RE_STANDALONE) && defined(RE_ENHANCEMENTS)
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "re/hook.h"
#include "re/mods.h"

GsysResEntry* __cdecl __gsys_FindResource(s32 group, const char* name, u8 quiet);   // gsys_resource.c

typedef struct Replaced {
    GsysResEntry* entry;        // in the group's directory, which lives as long as the group is registered
    s32 group;
    char path[MAX_PATH];        // the file that replaces it
} Replaced;

enum { MAX_REPLACED = 2048 };
static Replaced s_replaced[MAX_REPLACED];
static int s_numReplaced;
static CRITICAL_SECTION s_lock;          // the resource thread reads s_replaced, the game thread changes it
static int s_lockReady;
static char s_roots[MODS_MAX][MAX_PATH];
static int s_numRoots;

static void Lock(void)
{
    if (!s_lockReady) {
        InitializeCriticalSection(&s_lock);
        s_lockReady = 1;
    }
    EnterCriticalSection(&s_lock);
}

static void Unlock(void) { LeaveCriticalSection(&s_lock); }

void mods_SetRoots(const char* const* names, int count)
{
    s_numRoots = 0;
    for (int i = 0; i < count && s_numRoots < MODS_MAX; i++) {
        if (names[i] == NULL || names[i][0] == 0)
            continue;
        snprintf(s_roots[s_numRoots++], MAX_PATH, "mods\\%s", names[i]);
    }
}

int mods_RootCount(void) { return s_numRoots; }
const char* mods_Root(int i) { return i >= 0 && i < s_numRoots ? s_roots[i] : NULL; }

void mods_FromCommandLine(const char* cmd)
{
    const char* p = cmd ? strstr(cmd, "-mod ") : NULL;
    if (p == NULL)
        return;
    p += 5;
    while (*p == ' ')
        p++;
    char name[MAX_PATH];
    int n = 0;
    while (*p && *p != ' ' && n < MAX_PATH - 1)
        name[n++] = *p++;
    name[n] = 0;
    const char* names[1] = {name};
    mods_SetRoots(names, 1);
    re_Log("mods: %s\n", name);
}

// Every file below dir (relative path rel, '/' separated as gsys wants it).
static void Walk(s32 group, const char* dir, const char* rel)
{
    char pattern[MAX_PATH];
    snprintf(pattern, sizeof pattern, "%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
            continue;
        char path[MAX_PATH], name[MAX_PATH];
        snprintf(path, sizeof path, "%s\\%s", dir, fd.cFileName);
        snprintf(name, sizeof name, rel[0] ? "%s/%s" : "%s%s", rel, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            Walk(group, path, name);
            continue;
        }
        GsysResEntry* e = __gsys_FindResource(group, name, 1);
        if (e == NULL || (e->flags & GSYS_RES_DIR) || mods_IsReplaced(e) || s_numReplaced >= MAX_REPLACED) {
            if (e == NULL)
                re_Log("mods: %s is not a file of the game, left out\n", path);
            continue;
        }
        Replaced* r = &s_replaced[s_numReplaced++];
        r->entry = e;
        r->group = group;
        snprintf(r->path, sizeof r->path, "%s", path);
        // read in full from the file: not compressed, not "stored" (which would take the length from packedSize)
        e->size = fd.nFileSizeLow;
        e->packedSize = -1;
        e->flags &= (u8)~GSYS_RES_STORED;
        re_Log("mods: %s replaces %s (%u bytes)\n", path, name, (unsigned)fd.nFileSizeLow);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

void mods_GroupRegistered(s32 group, const char* name)
{
    if (group < 0 || s_numRoots == 0)
        return;
    Lock();
    for (int i = 0; i < s_numRoots; i++) {
        char dir[MAX_PATH];
        snprintf(dir, sizeof dir, "%s\\%s", s_roots[i], name);
        Walk(group, dir, "");
    }
    Unlock();
}

void mods_GroupUnregistered(s32 group)
{
    Lock();
    int n = 0;
    for (int i = 0; i < s_numReplaced; i++)
        if (group != -1 && s_replaced[i].group != group)
            s_replaced[n++] = s_replaced[i];
    s_numReplaced = n;
    Unlock();
}

static const Replaced* Find(const GsysResEntry* e)
{
    for (int i = 0; i < s_numReplaced; i++)
        if (s_replaced[i].entry == e)
            return &s_replaced[i];
    return NULL;
}

int mods_IsReplaced(const GsysResEntry* e) { return s_numReplaced != 0 && Find(e) != NULL; }

int mods_Read(const GsysResEntry* e, u32 offset, void* dst, u32 len)
{
    Lock();
    const Replaced* r = Find(e);
    char path[MAX_PATH];
    path[0] = 0;
    if (r)
        snprintf(path, sizeof path, "%s", r->path);
    Unlock();
    if (path[0] == 0)
        return 0;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    DWORD got = 0;
    if (SetFilePointer(h, (LONG)offset, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER)
        ReadFile(h, dst, len, &got, NULL);
    CloseHandle(h);
    return (int)got;
}

void mods_ArchiveFiles(const char** header, const char** data)
{
    static char hdr[MAX_PATH], dat[MAX_PATH];
    for (int i = 0; i < s_numRoots; i++) {
        char h[MAX_PATH], d[MAX_PATH];
        snprintf(h, sizeof h, "%s\\DATA.HDR", s_roots[i]);
        snprintf(d, sizeof d, "%s\\DATA.DAT", s_roots[i]);
        if (GetFileAttributesA(h) == INVALID_FILE_ATTRIBUTES || GetFileAttributesA(d) == INVALID_FILE_ATTRIBUTES)
            continue;
        // gsys_fopen takes an absolute path as it is (gsys_file.c)
        GetFullPathNameA(h, MAX_PATH, hdr, NULL);
        GetFullPathNameA(d, MAX_PATH, dat, NULL);
        *header = hdr;
        *data = dat;
        re_Log("mods: archive %s\n", dat);
        return;
    }
}
#endif
