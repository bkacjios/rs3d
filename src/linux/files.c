// Native Linux build: files. The game uses Windows paths; linux_FilePath translates them:
//
//   C:\Rogue, and C:\ itself   the game's folder, which is the current directory (src/linux/main.c)
//   D:\                        the CD: the folder RE_CD_DIR, else the game's folder too
//
// The game asks for the CD's files as D:\Rogue\Data\..., so a "Rogue" folder at the start of a path is left out where
// there is none. Upper and lower case do not matter: the real names are looked up.
#include "linux.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#define st_mtim st_mtimespec
#define st_atim st_atimespec
#endif

#ifdef __3DS__
#include "n3ds/n3ds_sys.h"
#endif

const char* linux_cdDir;
static int s_drive = 3;   // current drive: A is 1

// Appends the component `name` (n characters) to out as it is written on disk. Returns whether it exists.
static int Append(char* out, const char* name, size_t n)
{
    const size_t len = strlen(out);
    if (len + n + 2 > LINUX_PATH)
        return 0;
    sprintf(out + len, "%s%.*s", len && out[len - 1] != '/' ? "/" : "", (int)n, name);
#ifdef __3DS__           // the SD card does not mind upper and lower case, and each look at it takes time
    if (n != 5 || strncasecmp(name, "Rogue", 5) != 0)
        return 1;
#endif
    if (access(out, F_OK) == 0)
        return 1;
    char* base = strrchr(out, '/');
    base = base ? base + 1 : out;
    char dir[LINUX_PATH];
    sprintf(dir, "%.*s", (int)(base - out), out);
    DIR* d = opendir(dir[0] ? dir : ".");
    int found = 0;
    for (struct dirent* e; d && !found && (e = readdir(d));)
        if (strcasecmp(e->d_name, base) == 0) {
            strcpy(base, e->d_name);
            found = 1;
        }
    if (d)
        closedir(d);
    return found;
}

void linux_FilePath(char* out, const char* path)
{
    int drive = s_drive, root = 0;
    if (path[0] == '/' && path[1]) {   // already one of ours, from an environment variable
        snprintf(out, LINUX_PATH, "%s", path);
        return;
    }
    if (path[0] && path[1] == ':') {
        drive = (path[0] | 0x20) - 'a' + 1;
        path += 2;
        root = 1;
    }
    if (*path == '\\' || *path == '/')
        root = 1;
    strcpy(out, ".");
    if (drive == 4 && linux_cdDir)
        snprintf(out, LINUX_PATH, "%s", linux_cdDir);
    else if (drive != 3 && drive != 4)
        strcpy(out, "./no such drive");
    int exists = 1;           // below a folder that is not there, nothing is
    while (*path) {
        const size_t n = strcspn(path, "\\/");
        if (n && !(n == 1 && *path == '.')) {
            const size_t len = strlen(out);
            if (!exists)
                snprintf(out + len, LINUX_PATH - len, "/%.*s", (int)n, path);
            else if (!Append(out, path, n)) {
                if (root && n == 5 && strncasecmp(path, "Rogue", 5) == 0)
                    out[len] = 0;
                else
                    exists = 0;
            }
            root = 0;
        }
        path += n;
        if (*path)
            path++;
    }
}

static DWORD ErrorFrom(int e)
{
    return e == ENOENT || e == ENOTDIR ? ERROR_FILE_NOT_FOUND : e == EMFILE ? 4 : ERROR_ACCESS_DENIED;
}

// ---- Windows files ----

HANDLE WINAPI CreateFileA(const char* path, DWORD access, DWORD share, void* security, DWORD disposition, DWORD flags, HANDLE t)
{
    (void)share, (void)security, (void)flags, (void)t;
    char p[LINUX_PATH];
    linux_FilePath(p, path);
#ifdef __3DS__
    n3ds_Note("CreateFile %s", p);
#endif
    static const int how[] = {0, O_CREAT | O_EXCL, O_CREAT | O_TRUNC, 0, O_CREAT, O_TRUNC};
    const int mode = !(access & GENERIC_WRITE) ? O_RDONLY : access & GENERIC_READ ? O_RDWR : O_WRONLY;
    const int fd = open(p, mode | how[disposition] | O_CLOEXEC, 0666);
    struct stat st;
    if (fd < 0 || (fstat(fd, &st) == 0 && S_ISDIR(st.st_mode))) {
        SetLastError(fd < 0 ? ErrorFrom(errno) : ERROR_ACCESS_DENIED);
        if (fd >= 0)
            close(fd);
        return INVALID_HANDLE_VALUE;
    }
    return linux_NewFile(fd);
}

BOOL WINAPI ReadFile(HANDLE h, void* buf, DWORD size, DWORD* got, void* overlapped)
{
    (void)overlapped;
    const int fd = linux_Fd(h);
    DWORD done = 0;
    ssize_t n = fd < 0 ? -1 : 0;
    while (fd >= 0 && done < size && ((n = read(fd, (char*)buf + done, size - done)) > 0 || (n < 0 && errno == EINTR)))
        done += n > 0 ? (DWORD)n : 0;
    if (got)
        *got = done;
    return n >= 0;
}

BOOL WINAPI WriteFile(HANDLE h, const void* buf, DWORD size, DWORD* put, void* overlapped)
{
    (void)overlapped;
    const int fd = linux_Fd(h);
    DWORD done = 0;
    ssize_t n = fd < 0 ? -1 : 0;
    while (fd >= 0 && done < size && ((n = write(fd, (const char*)buf + done, size - done)) > 0 || (n < 0 && errno == EINTR)))
        done += n > 0 ? (DWORD)n : 0;
    if (put)
        *put = done;
    return n >= 0 && done == size;
}

DWORD WINAPI SetFilePointer(HANDLE h, LONG distance, LONG* high, DWORD whence)
{
    (void)high;
    const off_t pos = lseek(linux_Fd(h), distance, whence == 0 ? SEEK_SET : whence == 1 ? SEEK_CUR : SEEK_END);
    return pos < 0 ? 0xffffffffu : (DWORD)pos;
}

static FILETIME FileTime(const struct timespec* t)
{
    const uint64_t v = ((uint64_t)t->tv_sec + 11644473600u) * 10000000 + (uint64_t)t->tv_nsec / 100;
    return (FILETIME){(DWORD)v, (DWORD)(v >> 32)};
}

DWORD WINAPI GetFileSize(HANDLE h, DWORD* high)
{
    struct stat st;
    if (fstat(linux_Fd(h), &st) != 0)
        return 0xffffffffu;
    if (high)
        *high = (DWORD)((uint64_t)st.st_size >> 32);
    return (DWORD)st.st_size;
}

BOOL WINAPI GetFileTime(HANDLE h, FILETIME* created, FILETIME* accessed, FILETIME* written)
{
    struct stat st;
    if (fstat(linux_Fd(h), &st) != 0)
        return FALSE;
    *created = *written = FileTime(&st.st_mtim);
    *accessed = FileTime(&st.st_atim);
    return TRUE;
}

BOOL WINAPI FileTimeToDosDateTime(const FILETIME* t, WORD* date, WORD* time)
{
    const time_t s = (time_t)(((uint64_t)t->dwHighDateTime << 32 | t->dwLowDateTime) / 10000000 - 11644473600u);
    struct tm u;
    gmtime_r(&s, &u);
    *date = (WORD)((u.tm_year - 80) << 9 | (u.tm_mon + 1) << 5 | u.tm_mday);
    *time = (WORD)(u.tm_hour << 11 | u.tm_min << 5 | u.tm_sec / 2);
    return TRUE;
}

// ---- finding files ----

typedef struct Find { DIR* dir; char path[LINUX_PATH], pattern[256]; } Find;

BOOL WINAPI FindNextFileA(HANDLE h, WIN32_FIND_DATAA* fd)
{
    Find* f = h;
    for (struct dirent* e; (e = readdir(f->dir));) {
        // *.* is every name, also one without a dot
        if (strlen(e->d_name) >= MAX_PATH ||
            (strcmp(f->pattern, "*.*") != 0 && fnmatch(f->pattern, e->d_name, FNM_CASEFOLD | FNM_NOESCAPE) != 0))
            continue;
        char p[LINUX_PATH + 256];
        sprintf(p, "%s/%s", f->path, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0)
            continue;
        memset(fd, 0, sizeof *fd);
        fd->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
        fd->ftCreationTime = fd->ftLastWriteTime = FileTime(&st.st_mtim);
        fd->ftLastAccessTime = FileTime(&st.st_atim);
        fd->nFileSizeLow = (DWORD)st.st_size;
        strcpy(fd->cFileName, e->d_name);
        return TRUE;
    }
    SetLastError(ERROR_NO_MORE_FILES);
    return FALSE;
}

BOOL WINAPI FindClose(HANDLE h)
{
    Find* f = h;
    closedir(f->dir);
    free(f);
    return TRUE;
}

HANDLE WINAPI FindFirstFileA(const char* pattern, WIN32_FIND_DATAA* fd)
{
    const char* name = pattern;
    for (const char* p = pattern; *p; p++)
        if (*p == '\\' || *p == '/' || *p == ':')
            name = p + 1;
    Find* f = calloc(1, sizeof *f);
    char dir[LINUX_PATH];
    snprintf(dir, sizeof dir, "%.*s", (int)(name - pattern), pattern);
    linux_FilePath(f->path, dir);
    snprintf(f->pattern, sizeof f->pattern, "%s", name);
    f->dir = opendir(f->path);
    if (f->dir && FindNextFileA(f, fd))
        return f;
    if (f->dir)
        closedir(f->dir);
    free(f);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return INVALID_HANDLE_VALUE;
}

// ---- drives ----

UINT WINAPI GetDriveTypeA(const char* root)
{
    const char c = root[0] | 0x20;
    return c == 'c' ? DRIVE_FIXED : c == 'd' ? DRIVE_CDROM : DRIVE_NO_ROOT_DIR;
}

BOOL WINAPI GetVolumeInformationA(const char* root, char* label, DWORD labelSize, DWORD* serial, DWORD* maxName, DWORD* flags,
                                  char* fs, DWORD fsSize)
{
    (void)root, (void)serial, (void)maxName, (void)flags, (void)fs, (void)fsSize;
    snprintf(label, labelSize, "ROGUE_1_000");
    return TRUE;
}

DWORD WINAPI GetFileAttributesA(const char* path)
{
    char p[LINUX_PATH];
    linux_FilePath(p, path);
    struct stat st;
    if (stat(p, &st) != 0)
        return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}

int _mkdir(const char* path);

BOOL WINAPI CreateDirectoryA(const char* path, void* security)
{
    (void)security;
    return _mkdir(path) == 0;
}

// A Windows path still (linux_FilePath takes it): one relative to the current directory gets its drive.
DWORD WINAPI GetFullPathNameA(const char* path, DWORD size, char* buf, char** part)
{
    const char* prefix = path[0] && path[1] == ':' ? "" : path[0] == '\\' || path[0] == '/' ? (s_drive == 4 ? "D:" : "C:")
                                                      : (s_drive == 4 ? "D:\\" : "C:\\");
    const int n = snprintf(buf, size, "%s%s", prefix, path);
    if (part) {
        char* slash = strrchr(buf, '\\');
        *part = slash ? slash + 1 : buf;
    }
    return n < 0 || (DWORD)n >= size ? (DWORD)(n < 0 ? 0 : n + 1) : (DWORD)n;
}

DWORD WINAPI SearchPathA(const char* path, const char* file, const char* ext, DWORD size, char* buf, char** part)
{
    (void)path, (void)file, (void)ext, (void)size, (void)buf, (void)part;
    return 0;   // only asked for glide2x.dll
}

// ---- C library (src/re/libs.c) ----

// A text file: without the carriage returns.
static FILE* OpenText(const char* path)
{
    FILE* in = fopen(path, "rb");
    if (!in)
        return NULL;
#ifdef __3DS__           // no temporary files: in memory
    struct stat st;
    FILE* out = fmemopen(NULL, fstat(fileno(in), &st) == 0 ? (size_t)st.st_size + 1 : 0x10000, "w+");
#else
    FILE* out = tmpfile();
#endif
    for (int c; out && (c = getc(in)) != EOF && c != 0x1a;)
        if (c != '\r')
            putc(c, out);
    fclose(in);
    if (out)
        rewind(out);
    return out;
}

#ifdef __3DS__
// The menus look for each picture as a file before they take it from a BUNDLE, in folders that a player does not have. To hear
// that from the SD card takes 17 ms each time.
static int InMissingFolder(const char* p)
{
    static struct { char name[32]; int missing; } seen[8];
    const char* const name = p[0] == '.' && p[1] == '/' ? p + 2 : p;
    const size_t n = strcspn(name, "/");
    if (!name[n] || n >= sizeof seen->name)
        return 0;
    for (int i = 0; i < 8; i++) {
        if (!seen[i].name[0]) {
            char folder[LINUX_PATH];
            snprintf(folder, sizeof folder, "%.*s", (int)(name - p + (ptrdiff_t)n), p);
            seen[i].missing = access(folder, F_OK) != 0 && errno == ENOENT;
            memcpy(seen[i].name, name, n);
        }
        if (strncasecmp(seen[i].name, name, n) == 0 && !seen[i].name[n])
            return seen[i].missing;
    }
    return 0;
}
#endif

FILE* re_fopen(const char* path, const char* mode)
{
    char p[LINUX_PATH], m[4] = {mode[0], strchr(mode, '+') ? '+' : 0};
    linux_FilePath(p, path);
#ifdef __3DS__
    if (m[0] == 'r' && InMissingFolder(p))
        return NULL;
#endif
    if (m[0] == 'r' && !m[1] && !strchr(mode, 'b'))
        return OpenText(p);
    struct stat st;
    if (stat(p, &st) == 0 && S_ISDIR(st.st_mode))
        return NULL;
    FILE* f = fopen(p, m);
#ifdef __3DS__           // the C library reads 1 KB at a time
    if (f)
        setvbuf(f, NULL, _IOFBF, 0x8000);
    n3ds_Note("%s %s %s", f ? "open" : "none", m, p);
#endif
    return f;
}

int re_remove(const char* path)
{
    char p[LINUX_PATH];
    linux_FilePath(p, path);
    return unlink(p);
}

int re_rename(const char* from, const char* to)
{
    char a[LINUX_PATH], b[LINUX_PATH];
    linux_FilePath(a, from);
    linux_FilePath(b, to);
    if (access(b, F_OK) == 0) {   // Windows does not replace a file
        errno = EEXIST;
        return -1;
    }
    return rename(a, b);
}

int _mkdir(const char* path)
{
    char p[LINUX_PATH];
    linux_FilePath(p, path);
    return mkdir(p, 0777);
}

long _filelength(int fd)
{
    struct stat st;
    return fstat(fd, &st) == 0 ? (long)st.st_size : -1;
}

int _fileno(void* f) { return fileno(f); }
int _getdrive(void) { return s_drive; }

int _chdrive(int drive)
{
    if (drive != 3 && drive != 4)
        return -1;
    s_drive = drive;
    return 0;
}

char* _getcwd(char* buf, int size)
{
    snprintf(buf, (size_t)size, "%s", s_drive == 4 ? "D:\\" : "C:\\Rogue");
    return buf;
}
