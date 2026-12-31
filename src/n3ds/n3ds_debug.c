// RE_3DS_DEBUG: a port in the game for its developer, who has no debugger on the console. Off in builds for others (CMakeLists.txt):
// whoever is in the same network could change the game's files. One command per connection on port 5555, tools/3ds/debug.py asks:
//
//   get PATH          a file of the game's folder        shot              the screen, 400 x 240 BGR, the lowest row first
//   put PATH SIZE     writes one                         files             the files that the game opened, with the times
//   mem               free memory                        install PATH      installs this program's CIA from there and starts it anew
#include "linux/linux.h"

#include "n3ds/threads.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <malloc.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "n3ds/n3ds.h"
#include "n3ds/n3ds_sys.h"

enum { PORT = 5555, SOC_MEMORY = 0x100000, PIECE = 0x8000, NOTES = 0x20000 };

static char s_notes[NOTES];
static u32 s_noted;                        // bytes so far; the newest NOTES are kept
static LightLock s_noteLock = 1;
static u8 s_piece[PIECE];
static volatile int s_end, s_running;

void n3ds_Note(const char* fmt, ...)
{
    char line[400];
    va_list ap;
    int n = snprintf(line, sizeof line, "%llu ", (unsigned long long)osGetTime() % 100000000);
    va_start(ap, fmt);
    n += vsnprintf(line + n, sizeof line - (size_t)n - 1, fmt, ap);
    va_end(ap);
    if (n > (int)sizeof line - 2)
        n = (int)sizeof line - 2;
    line[n++] = '\n';
    LightLock_Lock(&s_noteLock);
    for (int i = 0; i < n; i++)
        s_notes[s_noted++ % NOTES] = line[i];
    LightLock_Unlock(&s_noteLock);
}

// Reading that takes long, for `files`: linked in place of fread (cmake/3ds.cmake).
size_t __real_fread(void* to, size_t size, size_t count, FILE* f);
size_t __wrap_fread(void* to, size_t size, size_t count, FILE* f)
{
    static u32 calls, bytes, ms;
    const u64 before = osGetTime();
    const size_t n = __real_fread(to, size, count, f);
    const u32 took = (u32)(osGetTime() - before);
    calls++, bytes += (u32)(n * size), ms += took;
    if (took >= 10 || calls % 256 == 0)
        n3ds_Note("read %u in %u ms; so far %u calls, %u KB, %u ms", (unsigned)(n * size), (unsigned)took, (unsigned)calls,
                  (unsigned)(bytes / 1024), (unsigned)ms);
    return n;
}

static int SendAll(int to, const void* data, size_t size)
{
    for (const u8* p = data; size;) {
        const ssize_t n = send(to, p, size < 0x4000 ? size : 0x4000, 0);
        if (n <= 0)
            return 0;
        p += n;
        size -= (size_t)n;
    }
    return 1;
}

static void Say(int to, const char* fmt, ...)
{
    char text[300];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    SendAll(to, text, (size_t)n);
}

static void Get(int to, const char* path)
{
    const int fd = open(path, O_RDONLY);
    if (fd < 0) {
        Say(to, "error: no such file\n");
        return;
    }
    for (ssize_t n; (n = read(fd, s_piece, PIECE)) > 0 && SendAll(to, s_piece, (size_t)n);) {}
    close(fd);
}

static void Put(int from, const char* path, u32 size)
{
    const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    u32 done = 0;
    while (fd >= 0 && done < size) {
        const ssize_t n = recv(from, s_piece, size - done < PIECE ? size - done : PIECE, 0);
        if (n <= 0 || write(fd, s_piece, (size_t)n) != n)
            break;
        done += (u32)n;
    }
    if (fd >= 0)
        close(fd);
    Say(from, done == size && fd >= 0 ? "ok %lu\n" : "error: %lu bytes written\n", (unsigned long)done);
}

static void Shot(int to)
{
    u8* bgr = malloc(N3DS_WIDTH * N3DS_HEIGHT * 3);
    if (bgr && n3ds_ReadScreen(bgr))
        SendAll(to, bgr, N3DS_WIDTH * N3DS_HEIGHT * 3);
    free(bgr);
}

static void Install(int to, const char* path)
{
    u64 own = 0;
    AM_TitleEntry about;
    Handle cia = 0, file = 0;
    char whole[300];
    snprintf(whole, sizeof whole, "/3ds/rogue_squadron/%s", path);
    Result r = amInit();
    if (R_SUCCEEDED(r))
        r = APT_GetProgramID(&own);
    if (R_SUCCEEDED(r))
        r = FSUSER_OpenFileDirectly(&file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, whole), FS_OPEN_READ, 0);
    if (R_SUCCEEDED(r))
        r = AM_GetCiaFileInfo(MEDIATYPE_SD, &about, file);
    if (R_SUCCEEDED(r) && about.titleID != own) {
        Say(to, "error: another program's\n");
        FSFILE_Close(file);
        return;
    }
    const char* step = "open";
    if (R_SUCCEEDED(r)) {
        AM_DeletePendingTitle(MEDIATYPE_SD, own);   // what an install that was broken off has left; mostly there is none
        step = "start";
        r = AM_StartCiaInstall(MEDIATYPE_SD, &cia);
    }
    if (R_SUCCEEDED(r))
        step = "write";
    u64 at = 0;
    for (u32 n = 1, put; R_SUCCEEDED(r) && n; at += n) {
        r = FSFILE_Read(file, &n, at, s_piece, PIECE);
        if (R_SUCCEEDED(r) && n)
            r = FSFILE_Write(cia, &put, at, s_piece, n, FS_WRITE_FLUSH);
    }
    if (file)
        FSFILE_Close(file);
    if (R_SUCCEEDED(r)) {
        step = "finish";
        r = AM_FinishCiaInstall(cia);
    } else if (cia)
        AM_CancelCIAInstall(cia);
    if (R_SUCCEEDED(r))
        Say(to, "ok, starting it\n");
    else
        Say(to, "error %08lx (%s)\n", (unsigned long)r, step);
    if (R_SUCCEEDED(r)) {
        shutdown(to, SHUT_RDWR);
        close(to);
        svcSleepThread(300000000);
        s_running = 0;                     // Exit does not wait for this thread
        aptSetChainloader(own, MEDIATYPE_SD);
        n3ds_Exit();
    }
}

static void Answer(int c)
{
    char line[300], word[16] = "", path[256] = "";
    unsigned long size = 0;
    size_t n = 0;
    while (n < sizeof line - 1 && recv(c, line + n, 1, 0) == 1 && line[n] != '\n')
        n++;
    line[n] = 0;
    sscanf(line, "%15s %255s %lu", word, path, &size);
    if (strstr(path, "..") || strchr(path, ':') || path[0] == '/')
        Say(c, "error: only in the game's folder\n");
    else if (strcmp(word, "get") == 0)
        Get(c, path);
    else if (strcmp(word, "put") == 0)
        Put(c, path, (u32)size);
    else if (strcmp(word, "shot") == 0)
        Shot(c);
    else if (strcmp(word, "install") == 0)
        Install(c, path);
    else if (strcmp(word, "mem") == 0)
        Say(c, "heap %d used of %lu, linear %lu free, core time limit no\n", mallinfo().uordblks,
            (unsigned long)envGetHeapSize(), (unsigned long)linearSpaceFree());
    else if (strcmp(word, "files") == 0) {
        const u32 end = s_noted, first = end > NOTES ? end - NOTES : 0;
        if (first % NOTES + (end - first) > NOTES) {
            SendAll(c, s_notes + first % NOTES, NOTES - first % NOTES);
            SendAll(c, s_notes, end % NOTES);
        } else {
            SendAll(c, s_notes + first % NOTES, end - first);
        }
    } else
        Say(c, "error: get, put, shot, files, mem or install\n");
}

static DWORD WINAPI Serve(LPVOID unused)
{
    (void)unused;
    u32* memory = memalign(0x1000, SOC_MEMORY);
    if (!memory || R_FAILED(socInit(memory, SOC_MEMORY))) {
        re_Log("debug: no network");
        s_running = 0;
        return 0;
    }
    int s = -1;
    while (!s_end) {
        if (s < 0) {
            struct sockaddr_in at = {.sin_family = AF_INET, .sin_port = htons(PORT), .sin_addr.s_addr = (in_addr_t)gethostid()};
            s = socket(AF_INET, SOCK_STREAM, 0);
            if (s >= 0 && (bind(s, (struct sockaddr*)&at, sizeof at) != 0 || listen(s, 2) != 0)) {
                close(s);
                s = -1;
            }
            if (s < 0) {
                svcSleepThread(1000000000);
                continue;
            }
        }
        struct pollfd p = {.fd = s, .events = POLLIN};
        const int ready = poll(&p, 1, 100);
        if (ready < 0 || (p.revents & (POLLERR | POLLHUP | POLLNVAL))) {   // the console slept
            close(s);
            s = -1;
        } else if (ready > 0) {
            struct sockaddr_in who;
            socklen_t size = sizeof who;
            const int c = accept(s, (struct sockaddr*)&who, &size);
            if (c < 0)
                continue;
            if (((who.sin_addr.s_addr ^ (u32)gethostid()) & 0x00ffffff) == 0)   // of the same small network
                Answer(c);
            shutdown(c, SHUT_RDWR);
            close(c);
        }
    }
    if (s >= 0)
        close(s);
    socExit();
    s_running = 0;
    return 0;
}

void n3ds_DebugStart(void)
{
    s_running = 1;
    HANDLE h = CreateThread(NULL, 0x10000, Serve, NULL, 0, NULL);
    SetThreadPriority(h, 5);
    CloseHandle(h);
}

void n3ds_DebugEnd(void)
{
    s_end = 1;
    for (int i = 0; i < 100 && s_running; i++)
        svcSleepThread(10000000);
}
