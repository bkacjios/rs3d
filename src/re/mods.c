// RE_ENHANCEMENTS (standalone): data files replaced and added by mods (see mods.h).
#if defined(RE_STANDALONE) && defined(RE_ENHANCEMENTS)
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "re/hook.h"
#include "re/mods.h"
#include "pc/option_pages.h"

typedef struct ModFile {
    GsysResEntry* entry;        // in the group's directory, which lives as long as the group is registered; added: our own
    s32 group;
    int added;                  // the game has no such file
    char name[MAX_PATH];        // in the group, '/' separated
    char path[MAX_PATH];        // the file on disk
} ModFile;

static ModFile* s_files;
static int s_numFiles, s_maxFiles;
static CRITICAL_SECTION s_lock;          // the resource thread reads s_files, the game thread changes it
static int s_lockReady;
static char s_roots[MODS_MAX][MAX_PATH];
static int s_numRoots;
static int s_named;                      // -mod chose them
static int s_none;                       // -nomods

enum { PROBLEMS = 8, PROBLEM_SIZE = 200 };
typedef struct ModProblems { int count; char text[PROBLEMS][PROBLEM_SIZE]; } ModProblems;
static ModProblems s_problems[MODS_MAX];     // of the roots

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

static int CompareNames(const void* a, const void* b) { return _stricmp(a, b); }

// ---- switched off ----
// "ModsOff" of the settings: the folders' names with | between them. One that is away for a while stays off.
enum { OFF_SIZE = 8192 };
static char s_off[OFF_SIZE];

static void ReadOff(void)
{
    static int done;
    if (done)
        return;
    done = 1;
    if (!option_Load("ModsOff", REG_SZ, s_off, sizeof s_off - 1))
        s_off[0] = 0;
    s_off[sizeof s_off - 1] = 0;
}

// Where the name is in the list, NULL: it is not.
static char* FindOff(const char* name)
{
    ReadOff();
    const size_t n = strlen(name);
    for (char* at = s_off; *at;) {
        const size_t len = strcspn(at, "|");
        if (len == n && _strnicmp(at, name, n) == 0)
            return at;
        at += len + (at[len] == '|');
    }
    return NULL;
}

int mods_IsOff(const char* name) { return FindOff(name) != NULL; }

void mods_SetOff(const char* name, int off)
{
    char* at = FindOff(name);
    if ((at != NULL) == (off != 0))
        return;
    const size_t n = strlen(name), all = strlen(s_off);
    if (!off) {
        const char* after = at + n + (at[n] == '|');
        memmove(at, after, strlen(after) + 1);
        const size_t left = strlen(s_off);
        if (left && s_off[left - 1] == '|')
            s_off[left - 1] = 0;
    } else if (all + n + 2 < sizeof s_off) {
        snprintf(s_off + all, sizeof s_off - all, "%s%s", all ? "|" : "", name);
    } else {
        re_Log("mods: no room to remember that %s is off\n", name);
        return;
    }
    if (s_off[0])
        option_Save("ModsOff", REG_SZ, s_off, (unsigned)strlen(s_off) + 1);
    else
        option_Forget("ModsOff");
}

// ---- the folders ----
static char s_found[MODS_MAX][MAX_PATH];
static int s_numFound;

// Every folder in mods, in the order of their names (a folder lists them in any order), but those that begin with _ or a dot.
int mods_Scan(void)
{
    int n = 0;
    s_numFound = 0;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("mods\\*", &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.' || fd.cFileName[0] == '_')
            continue;
        if (n == MODS_MAX) {
            re_Log("mods: more than %d folders, %s and others left out\n", MODS_MAX, fd.cFileName);
            break;
        }
        snprintf(s_found[n++], MAX_PATH, "%s", fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    qsort(s_found, (size_t)n, sizeof s_found[0], CompareNames);
    s_numFound = n;
    return n;
}

const char* mods_Name(int i) { return i >= 0 && i < s_numFound ? s_found[i] : ""; }

// Those that are not switched off.
static void AllFolders(void)
{
    const char* list[MODS_MAX];
    int n = 0;
    mods_Scan();
    for (int i = 0; i < s_numFound; i++) {
        const int off = mods_IsOff(s_found[i]);
        if (!off)
            list[n++] = s_found[i];
        re_Log("mods: %s%s\n", s_found[i], off ? " is switched off" : "");
    }
    mods_SetRoots(list, n);
}

static int RootOf(const char* path)     // the root that a path is or is in, -1 none
{
    for (int i = 0; i < s_numRoots; i++) {
        const size_t n = strlen(s_roots[i]);
        if (_strnicmp(s_roots[i], path, n) == 0 && (path[n] == 0 || path[n] == '\\'))
            return i;
    }
    return -1;
}

static int RootNamed(const char* name)
{
    for (int i = 0; i < s_numRoots; i++)
        if (_stricmp(s_roots[i] + 5, name) == 0)    // after "mods\"
            return i;
    return -1;
}

int mods_IsLoaded(const char* name) { return RootNamed(name) >= 0; }
int mods_ChosenAtStart(void) { return s_named || s_none; }

int mods_FileCount(const char* name)
{
    const int root = RootNamed(name);
    int n = 0;
    Lock();
    for (int i = 0; root >= 0 && i < s_numFiles; i++)
        n += RootOf(s_files[i].path) == root;
    Unlock();
    return n;
}

void mods_Problem(const char* folder, const char* text)
{
    const int root = RootOf(folder);
    if (root < 0) {
        re_LogAt(RE_LOG_WARNING, "mods: %s: %s\n", folder, text);
        return;
    }
    ModProblems* p = &s_problems[root];
    char cut[PROBLEM_SIZE];
    snprintf(cut, sizeof cut, "%s", text);
    const int kept = p->count < PROBLEMS ? p->count : PROBLEMS;
    for (int i = 0; i < kept; i++)
        if (strcmp(p->text[i], cut) == 0)
            return;
    const bool off = strncmp(text, "left out: ", 10) == 0 || strstr(text, "script is off") != NULL;
    re_LogAt(off ? RE_LOG_ERROR : RE_LOG_WARNING, "mods: %s: %s\n", s_roots[root], text);
    if (p->count < PROBLEMS)
        strcpy(p->text[p->count], cut);
    else if (strncmp(cut, "left out: ", 10) == 0)
        strcpy(p->text[PROBLEMS - 1], cut);
    p->count++;
}

const char* mods_ProblemOf(const char* name, int* count)
{
    const int root = RootNamed(name);
    *count = root < 0 ? 0 : s_problems[root].count;
    if (*count == 0)
        return NULL;
    const ModProblems* p = &s_problems[root];
    for (int i = (*count < PROBLEMS ? *count : PROBLEMS) - 1; i >= 0; i--)
        if (strncmp(p->text[i], "left out: ", 10) == 0)
            return p->text[i];
    return p->text[0];
}

void mods_FromCommandLine(const char* cmd)
{
    if (cmd && strstr(cmd, "-nomods")) {
        s_none = 1;
        return;
    }
    const char* p = cmd ? strstr(cmd, "-mod ") : NULL;
    if (p == NULL) {
        AllFolders();
        return;
    }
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
    s_named = 1;
    re_Log("mods: only %s\n", name);
}

// The game's file of this name, whatever the case of its letters: the game's own look-up (__gsys_FindResource) is exact, and has room
// for 19 letters between two '/' only.
static GsysResEntry* FindInDirectory(GsysResEntry* dir, u32 count, const char* name)
{
    GsysResEntry* e = dir;
    GsysResEntry* end = dir + count;
    while (e < end) {
        const char* slash = strchr(name, '/');
        const size_t n = slash ? (size_t)(slash - name) : strlen(name);
        const u32 span = e->childBytes >> 5;       // a directory's: itself and all below it
        char own[17];
        memcpy(own, e->name, 16);
        own[16] = 0;
        const int same = strlen(own) == n && _strnicmp(own, name, n) == 0;
        if (!(e->flags & GSYS_RES_DIR)) {
            if (same && slash == NULL)
                return e;
            e++;
        } else if (same && slash != NULL) {
            if (span < (u32)(end - e))
                end = e + span;
            name = slash + 1;
            e++;
        } else {
            e += span ? span : 1;
        }
    }
    return NULL;
}

static ModFile* FindName(s32 group, const char* name)
{
    for (int i = 0; i < s_numFiles; i++)
        if (s_files[i].group == group && _stricmp(s_files[i].name, name) == 0)
            return &s_files[i];
    return NULL;
}

static void TakeFile(s32 group, GsysResEntry* dir, u32 count, const char* path, const char* name, u32 size)
{
    const ModFile* other = FindName(group, name);
    if (other != NULL) {
        // the paths without "mods\\" and, for this one, its mod's name
        const char* own = strchr(path + 5, '\\');
        char text[2 * MAX_PATH + 64];
        snprintf(text, sizeof text, "%s is not used, the mod %.*s has it too and comes first", own ? own + 1 : path,
                 (int)strcspn(other->path + 5, "\\"), other->path + 5);
        mods_Problem(path, text);
        return;
    }
    if (size == 0) {
        const char* own = strchr(path + 5, '\\');
        char text[MAX_PATH + 32];
        snprintf(text, sizeof text, "%s is empty", own ? own + 1 : path);
        mods_Problem(path, text);
        return;
    }
    if (s_numFiles == s_maxFiles) {
        const int max = s_maxFiles ? s_maxFiles * 2 : 64;
        ModFile* more = realloc(s_files, (size_t)max * sizeof *more);
        if (more == NULL)
            return;
        s_files = more;
        s_maxFiles = max;
    }
    GsysResEntry* e = FindInDirectory(dir, count, name);
    const int added = e == NULL;
    if (added) {
        e = calloc(1, sizeof *e);
        if (e == NULL)
            return;
    }
    ModFile* f = &s_files[s_numFiles++];
    f->entry = e;
    f->group = group;
    f->added = added;
    snprintf(f->name, sizeof f->name, "%s", name);
    snprintf(f->path, sizeof f->path, "%s", path);
    // read in full from the file: not compressed, not "stored" (which would take the length from packedSize)
    e->size = size;
    e->packedSize = -1;
    e->flags &= (u8)~GSYS_RES_STORED;
    re_Log("mods: %s %s %s (%u bytes)\n", path, added ? "adds" : "replaces", name, (unsigned)size);
}

// Every file below path (relative name rel, '/' separated as gsys wants it).
static void Walk(s32 group, GsysResEntry* dir, u32 count, const char* path, const char* rel)
{
    char pattern[MAX_PATH];
    if (snprintf(pattern, sizeof pattern, "%s\\*", path) >= (int)sizeof pattern)
        return;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
            continue;
        char file[MAX_PATH], name[MAX_PATH];
        if (snprintf(file, sizeof file, "%s\\%s", path, fd.cFileName) >= (int)sizeof file
            || snprintf(name, sizeof name, "%s%s%s", rel, rel[0] ? "/" : "", fd.cFileName) >= (int)sizeof name) {
            re_Log("mods: the path of %s is too long, left out\n", fd.cFileName);
            continue;
        }
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            Walk(group, dir, count, file, name);
        else
            TakeFile(group, dir, count, file, name, fd.nFileSizeLow);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

void mods_GroupRegistered(s32 group, const char* name, GsysResEntry* dir, u32 count)
{
    if (group < 0 || s_numRoots == 0)
        return;
    Lock();
    for (int i = 0; i < s_numRoots; i++) {
        char path[MAX_PATH];
        if (snprintf(path, sizeof path, "%s\\%s", s_roots[i], name) < (int)sizeof path)
            Walk(group, dir, count, path, "");
    }
    Unlock();
}

void mods_GroupUnregistered(s32 group)
{
    Lock();
    int n = 0;
    for (int i = 0; i < s_numFiles; i++) {
        if (group != -1 && s_files[i].group != group)
            s_files[n++] = s_files[i];
        else if (s_files[i].added)
            free(s_files[i].entry);
    }
    s_numFiles = n;
    Unlock();
}

GsysResEntry* mods_FindAdded(s32 group, const char* name)
{
    if (s_numFiles == 0)
        return NULL;
    Lock();
    const ModFile* f = FindName(group, name);
    GsysResEntry* e = f && f->added ? f->entry : NULL;
    Unlock();
    return e;
}

int mods_NameFits(const char* name)
{
    size_t n = 0;
    if (strlen(name) >= 0xe0)
        return 0;
    for (; *name; name++) {
        n = *name == '/' ? 0 : n + 1;
        if (n >= 0x14)
            return 0;
    }
    return 1;
}

static const ModFile* Find(const GsysResEntry* e)
{
    for (int i = 0; i < s_numFiles; i++)
        if (s_files[i].entry == e)
            return &s_files[i];
    return NULL;
}

int mods_HasFile(const GsysResEntry* e)
{
    if (s_numFiles == 0)
        return 0;
    Lock();
    const int has = Find(e) != NULL;
    Unlock();
    return has;
}

int mods_Read(const GsysResEntry* e, u32 offset, void* dst, u32 len)
{
    Lock();
    const ModFile* f = Find(e);
    char path[MAX_PATH];
    path[0] = 0;
    if (f)
        snprintf(path, sizeof path, "%s", f->path);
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
    if (!s_named)               // it stands for all of the game's data: only the one that was asked for
        return;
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
