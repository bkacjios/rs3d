// Native Linux build: kernel objects and waiting, critical sections, threads, multimedia timers, time, memory.
#include "linux.h"

#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#endif
#include <stdlib.h>
#ifdef __3DS__
#include "n3ds/n3ds_sys.h"
#include "n3ds/threads.h"
#else
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#endif
#ifdef __3DS__
#elif defined __APPLE__
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <sys/sysctl.h>
#define SIGNAL_SUSPEND SIGUSR2
#else
#include <semaphore.h>
#include <sys/sysinfo.h>
#include <sys/uio.h>
#define SIGNAL_SUSPEND (SIGRTMIN + 3)
#endif
#include <time.h>
#include <unistd.h>
#include <errno.h>

// ---- handles ----
// As on Windows a handle is a small number, so that closing one twice or waiting for a closed one, which the game does, is
// an error and no damage. Everything here is guarded by s_lock; each waiting thread has its own condition variable.

typedef enum { EVENT = 1, SEMAPHORE, MUTEX, THREAD, FILE_ } ObjectType;

typedef struct Object {
    ObjectType type;
    int refs;                // handles, waiting threads, and the thread itself
    int manual;              // event: stays set
    LONG count, max;         // event: set or not. semaphore. mutex: times taken. thread: 1 when it has ended
    pthread_t owner;         // mutex
    int fd;                  // file
    // thread
    pthread_t thread;
    LPTHREAD_START_ROUTINE fn;
    void* param;
    DWORD id;
    volatile int suspended;
    volatile int terminated; // Android
    int started;             // runs the game's function, so a signal has to stop it
    pthread_cond_t resume;
} Object;

typedef struct Waiter {
    struct Waiter* next;
    Object** objects;
    DWORD count;
    pthread_cond_t wake;
} Waiter;

enum { MAX_HANDLES = 4096, MAX_WAIT = 256 };
static Object* s_handles[MAX_HANDLES];
static Waiter* s_waiters;
#ifdef __3DS__
#undef PTHREAD_MUTEX_INITIALIZER
#define PTHREAD_MUTEX_INITIALIZER {1}   // as LightLock_Init leaves it
#endif
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static __thread Object* t_self;
static __thread DWORD t_lastError;

#if defined __ANDROID__ || defined __3DS__   // no pthread_cancel: TerminateThread leaves a mark that the thread finds when it waits
#define END_IF_TERMINATED() ((void)(t_self && t_self->terminated ? (pthread_exit(NULL), 0) : 0))
#else
#define END_IF_TERMINATED() ((void)0)
#endif

DWORD WINAPI GetLastError(void) { return t_lastError; }
void WINAPI SetLastError(DWORD error) { t_lastError = error; }

#ifdef __3DS__
static void InitCond(pthread_cond_t* c) { CondVar_Init(&c->var); }
static int WaitUntil(pthread_cond_t* c, pthread_mutex_t* m, const struct timespec* until)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    const int64_t ns = ((int64_t)until->tv_sec - now.tv_sec) * 1000000000 + until->tv_nsec - now.tv_nsec;
    return n3ds_WaitFor(c, m, ns) ? ETIMEDOUT : 0;
}
#elif defined __APPLE__
// Its condition variables wait by the time of day or for a length of time, not by the monotonic clock.
static void InitCond(pthread_cond_t* c) { pthread_cond_init(c, NULL); }
static int WaitUntil(pthread_cond_t* c, pthread_mutex_t* m, const struct timespec* until)
{
    struct timespec now, left = {0, 0};
    clock_gettime(CLOCK_MONOTONIC, &now);
    const int64_t ns = ((int64_t)until->tv_sec - now.tv_sec) * 1000000000 + until->tv_nsec - now.tv_nsec;
    if (ns > 0) {
        left.tv_sec = (time_t)(ns / 1000000000);
        left.tv_nsec = (long)(ns % 1000000000);
    }
    return pthread_cond_timedwait_relative_np(c, m, &left);
}
#else
#define WaitUntil pthread_cond_timedwait
static void InitCond(pthread_cond_t* c)
{
    pthread_condattr_t a;
    pthread_condattr_init(&a);
    pthread_condattr_setclock(&a, CLOCK_MONOTONIC);
    pthread_cond_init(c, &a);
    pthread_condattr_destroy(&a);
}
#endif

static Object* Find(HANDLE h)   // s_lock held
{
    const u32 i = (u32)(uintptr_t)h / 4 - 1;
    Object* o = (u32)(uintptr_t)h % 4 == 0 && i < MAX_HANDLES ? s_handles[i] : NULL;
    if (!o)
        t_lastError = ERROR_INVALID_HANDLE;
    return o;
}

static void Unref(Object* o)
{
    if (--o->refs == 0) {
        if (o->type == FILE_)
            close(o->fd);
        free(o);
    }
}

static HANDLE NewHandle(Object* o)
{
    pthread_mutex_lock(&s_lock);
    static u32 next;         // a closed handle is not used again at once
    HANDLE h = NULL;
    for (u32 n = 0; n < MAX_HANDLES && !h; n++, next = (next + 1) % MAX_HANDLES)
        if (!s_handles[next]) {
            s_handles[next] = o;
            o->refs++;
            h = (HANDLE)((uintptr_t)(next + 1) * 4);
        }
    pthread_mutex_unlock(&s_lock);
    return h;
}

static Object* NewObject(ObjectType type, LONG count, LONG max)
{
    Object* o = calloc(1, sizeof *o);
    o->type = type;
    o->count = count;
    o->max = max;
    return o;
}

BOOL WINAPI CloseHandle(HANDLE h)
{
    pthread_mutex_lock(&s_lock);
    Object* o = Find(h);
    if (o) {
        s_handles[(u32)(uintptr_t)h / 4 - 1] = NULL;
        Unref(o);
    }
    pthread_mutex_unlock(&s_lock);
    return o != NULL;
}

HANDLE linux_NewFile(int fd)
{
    Object* o = NewObject(FILE_, 0, 0);
    o->fd = fd;
    return NewHandle(o);
}

int linux_Fd(HANDLE h)
{
    pthread_mutex_lock(&s_lock);
    Object* o = Find(h);
    const int fd = o && o->type == FILE_ ? o->fd : -1;
    pthread_mutex_unlock(&s_lock);
    return fd;
}

// ---- events, semaphores, mutexes ----
// The names that the game gives some of them are not needed: nothing opens one by name.

static void Wake(Object* o)
{
    for (Waiter* w = s_waiters; w; w = w->next)
        for (DWORD i = 0; i < w->count; i++)
            if (w->objects[i] == o) {
                pthread_cond_signal(&w->wake);
                break;
            }
}

HANDLE WINAPI CreateEventA(void* security, BOOL manualReset, BOOL initial, const char* name)
{
    (void)security, (void)name;
    Object* o = NewObject(EVENT, initial != 0, 1);
    o->manual = manualReset;
    return NewHandle(o);
}

HANDLE WINAPI CreateSemaphoreA(void* security, LONG initial, LONG maximum, const char* name)
{
    (void)security, (void)name;
    return NewHandle(NewObject(SEMAPHORE, initial, maximum));
}

HANDLE WINAPI CreateMutexA(void* security, BOOL owned, const char* name)
{
    (void)security, (void)name;
    Object* o = NewObject(MUTEX, owned != 0, 0);
    o->owner = pthread_self();
    return NewHandle(o);
}

static BOOL SetState(HANDLE h, int set)
{
    pthread_mutex_lock(&s_lock);
    Object* o = Find(h);
    const BOOL ok = o && o->type == EVENT;
    if (ok) {
        o->count = set;
        if (set)
            Wake(o);
    }
    pthread_mutex_unlock(&s_lock);
    return ok;
}

BOOL WINAPI SetEvent(HANDLE h) { return SetState(h, 1); }
BOOL WINAPI ResetEvent(HANDLE h) { return SetState(h, 0); }

BOOL WINAPI ReleaseSemaphore(HANDLE h, LONG count, LONG* previous)
{
    pthread_mutex_lock(&s_lock);
    Object* o = Find(h);
    const BOOL ok = o && o->type == SEMAPHORE && count > 0 && o->count + count <= o->max;
    if (ok) {
        if (previous)
            *previous = o->count;
        o->count += count;
        Wake(o);
    }
    pthread_mutex_unlock(&s_lock);
    return ok;
}

BOOL WINAPI ReleaseMutex(HANDLE h)
{
    pthread_mutex_lock(&s_lock);
    Object* o = Find(h);
    const BOOL ok = o && o->type == MUTEX && o->count > 0 && pthread_equal(o->owner, pthread_self());
    if (ok && --o->count == 0)
        Wake(o);
    pthread_mutex_unlock(&s_lock);
    return ok;
}

// ---- waiting ----

static int Ready(const Object* o)
{
    if (o->type == MUTEX)
        return o->count == 0 || pthread_equal(o->owner, pthread_self());
    return o->count > 0;
}

static void Take(Object* o)
{
    if (o->type == MUTEX) {
        o->owner = pthread_self();
        o->count++;
    } else if (o->type == SEMAPHORE || (o->type == EVENT && !o->manual)) {
        o->count--;
    }
}

static void EndWait(void* arg)   // s_lock held; also when the thread is terminated while it waits
{
    Waiter* w = arg;
    for (Waiter** p = &s_waiters; *p; p = &(*p)->next)
        if (*p == w) {
            *p = w->next;
            break;
        }
    for (DWORD i = 0; i < w->count; i++)
        Unref(w->objects[i]);
    pthread_cond_destroy(&w->wake);
    pthread_mutex_unlock(&s_lock);
}

// ---- the clock (linux.h) ----

static struct { pthread_mutex_t lock; uint64_t real, game, start, frame; double rate; double seconds; } s_clock =
    {PTHREAD_MUTEX_INITIALIZER, .rate = 5};

static uint64_t RealNs(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000 + (uint64_t)t.tv_nsec;
}

int linux_Fast(void)
{
    static int fast = -1;
    if (fast < 0) {
        const char* v = getenv("RE_FAST");
        s_clock.seconds = v ? atof(v) : 0;
        s_clock.real = s_clock.game = s_clock.start = RealNs();
        fast = s_clock.seconds > 0;
    }
    return fast;
}
__attribute__((constructor)) static void StartClock(void) { linux_Fast(); }

uint64_t linux_Ns(void)
{
    const uint64_t real = RealNs();
    if (!linux_Fast())
        return real;
    pthread_mutex_lock(&s_clock.lock);
    const uint64_t t = s_clock.game + (uint64_t)(real > s_clock.real ? (double)(real - s_clock.real) * s_clock.rate : 0);
    pthread_mutex_unlock(&s_clock.lock);
    return t;
}

// The next frame probably takes as long as the last ones: the rate makes that 1/60 s.
void linux_FastFrame(void)
{
    if (!linux_Fast())
        return;
    const uint64_t game = linux_Ns(), real = RealNs();
    pthread_mutex_lock(&s_clock.lock);
    if (s_clock.frame) {
        double rate = 1e9 / 60 / (double)(real - s_clock.frame + 1);
        rate = rate < 1 ? 1 : rate > 50 ? 50 : rate;
        s_clock.game = game;
        s_clock.real = real;
        s_clock.rate += (rate - s_clock.rate) * 0.1;
    }
    s_clock.frame = real;
    const double seconds = (double)(game - s_clock.start) / 1e9;
    static double said;
    static unsigned frames;
    frames++;
    if (seconds >= said) {
        said = seconds + 5;
        re_Log("fast: %.0f s, %u frames, %.1f times as fast", seconds, frames, s_clock.rate);
    }
    pthread_mutex_unlock(&s_clock.lock);
    if (seconds >= s_clock.seconds) {
        re_Log("fast: the end");
        _exit(0);
    }
}

static struct timespec Deadline(DWORD ms)         // in real time
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    if (linux_Fast() && ms) {
        const uint64_t ns = (uint64_t)(ms * 1e6 / s_clock.rate);
        t.tv_sec += (time_t)(ns / 1000000000);
        t.tv_nsec += (long)(ns % 1000000000);
        ms = 0;
    }
    t.tv_sec += ms / 1000;
    t.tv_nsec += (long)(ms % 1000) * 1000000;
    if (t.tv_nsec >= 1000000000) {
        t.tv_nsec -= 1000000000;
        t.tv_sec++;
    }
    return t;
}

DWORD WINAPI WaitForMultipleObjects(DWORD count, const HANDLE* handles, BOOL all, DWORD ms)
{
    if (count == 0 || count > 64)   // the limit of Windows
        return WAIT_FAILED;
    Object* objects[64];
    Waiter w = {.objects = objects};
    volatile DWORD result = WAIT_FAILED;
    pthread_mutex_lock(&s_lock);
    for (DWORD i = 0; i < count; i++)
        if (!(objects[i] = Find(handles[i]))) {
            pthread_mutex_unlock(&s_lock);
            return WAIT_FAILED;
        }
    for (DWORD i = 0; i < count; i++)
        objects[i]->refs++;
    w.count = count;
    InitCond(&w.wake);
    const struct timespec until = Deadline(ms == INFINITE ? 0 : ms);
    int timeout = ms == 0;
    pthread_cleanup_push(EndWait, &w);
    w.next = s_waiters;
    s_waiters = &w;
    for (;;) {
        DWORD ready = 0, first = count;
        for (DWORD i = 0; i < count; i++)
            if (Ready(objects[i])) {
                ready++;
                if (first == count)
                    first = i;
            }
        if (all ? ready == count : ready > 0) {
            for (DWORD i = first; i < count; i++) {
                Take(objects[i]);
                if (!all)
                    break;
            }
            result = WAIT_OBJECT_0 + (all ? 0 : first);
            break;
        }
        if (timeout) {
            result = WAIT_TIMEOUT;
            break;
        }
        END_IF_TERMINATED();
        if (ms == INFINITE)
            pthread_cond_wait(&w.wake, &s_lock);
        else
            timeout = WaitUntil(&w.wake, &s_lock, &until) == ETIMEDOUT;
    }
    pthread_cleanup_pop(1);
    return result;
}

DWORD WINAPI WaitForSingleObject(HANDLE h, DWORD ms) { return WaitForMultipleObjects(1, &h, FALSE, ms); }

// ---- critical sections ----

#ifdef __3DS__
// Threads of the same priority do not share the processor: one that does not wait keeps the others from running. The game's own
// loop is such a one in the menus. It gets NORMAL (gsys_CreateThread), those that only wait for work come before it, and the
// window thread, 0x30 from the start, before them: it answers the HOME button. A greater number is a lower priority.
enum { N3DS_NORMAL = 0x34 };

typedef struct Section { RecursiveLock lock; u32 ready; } Section;   // some are used without InitializeCriticalSection
_Static_assert(sizeof(Section) <= sizeof(CRITICAL_SECTION), "it must fit in place of the critical section");

void WINAPI InitializeCriticalSection(CRITICAL_SECTION* cs)
{
    Section* s = (Section*)cs;
    RecursiveLock_Init(&s->lock);
    __atomic_store_n(&s->ready, 1, __ATOMIC_RELEASE);
}

void WINAPI EnterCriticalSection(CRITICAL_SECTION* cs)
{
    Section* s = (Section*)cs;
    if (!__atomic_load_n(&s->ready, __ATOMIC_ACQUIRE)) {
        pthread_mutex_lock(&s_lock);
        if (!s->ready)
            InitializeCriticalSection(cs);
        pthread_mutex_unlock(&s_lock);
    }
    RecursiveLock_Lock(&s->lock);
}

void WINAPI LeaveCriticalSection(CRITICAL_SECTION* cs) { RecursiveLock_Unlock(&((Section*)cs)->lock); }
void WINAPI DeleteCriticalSection(CRITICAL_SECTION* cs) { memset(cs, 0, sizeof *cs); }
#elif defined RE_64
// A mutex is larger than the game's critical section, which holds its address instead: from the first use, since some are
// used without InitializeCriticalSection.
typedef struct Section { pthread_mutex_t* mutex; } Section;

// Some of them lie at addresses that 8 does not divide, where ARM has no atomic access: the first place inside that it does.
static Section* SectionOf(CRITICAL_SECTION* cs)
{
    _Static_assert(sizeof(CRITICAL_SECTION) >= sizeof(Section) + 7, "room for it");
    return (Section*)(((uintptr_t)cs + 7) & ~(uintptr_t)7);
}

static pthread_mutex_t* Mutex(CRITICAL_SECTION* cs)
{
    pthread_mutex_t* m = SectionOf(cs)->mutex;
    if (m)
        return m;
    m = malloc(sizeof *m);
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(m, &a);
    pthread_mutexattr_destroy(&a);
    pthread_mutex_t* other = NULL;
    if (__atomic_compare_exchange_n(&SectionOf(cs)->mutex, &other, m, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
        return m;
    free(m);                 // another thread was faster
    return SectionOf(cs)->mutex;
}

void WINAPI InitializeCriticalSection(CRITICAL_SECTION* cs) { memset(cs, 0, sizeof *cs); }
void WINAPI EnterCriticalSection(CRITICAL_SECTION* cs) { pthread_mutex_lock(Mutex(cs)); }
void WINAPI LeaveCriticalSection(CRITICAL_SECTION* cs) { pthread_mutex_unlock(Mutex(cs)); }

void WINAPI DeleteCriticalSection(CRITICAL_SECTION* cs)
{
    pthread_mutex_t* m = SectionOf(cs)->mutex;
    if (m)
        pthread_mutex_destroy(m);
    free(m);
    memset(cs, 0, sizeof *cs);
}
#else
_Static_assert(sizeof(pthread_mutex_t) == sizeof(CRITICAL_SECTION), "a mutex must fit in place of the critical section");

void WINAPI InitializeCriticalSection(CRITICAL_SECTION* cs)
{
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init((pthread_mutex_t*)cs, &a);
    pthread_mutexattr_destroy(&a);
}

void WINAPI EnterCriticalSection(CRITICAL_SECTION* cs) { pthread_mutex_lock((pthread_mutex_t*)cs); }
void WINAPI LeaveCriticalSection(CRITICAL_SECTION* cs) { pthread_mutex_unlock((pthread_mutex_t*)cs); }
void WINAPI DeleteCriticalSection(CRITICAL_SECTION* cs) { pthread_mutex_destroy((pthread_mutex_t*)cs); }
#endif

// ---- threads ----

void linux_SetFpu(void)
{
#ifdef __i386__
    const uint16_t cw = 0x27f;
    __asm__ volatile("fldcw %0" : : "m"(cw));
#endif
}

static void ThreadEnded(void* arg)
{
    Object* o = arg;
    pthread_mutex_lock(&s_lock);
    o->count = 1;
    Wake(o);
    Unref(o);
    pthread_mutex_unlock(&s_lock);
}

static void Unlock(void* unused)
{
    (void)unused;
    pthread_mutex_unlock(&s_lock);
}

#ifdef __3DS__
static void ThreadMain(void* arg)
#else
static void* ThreadMain(void* arg)
#endif
{
    Object* o = arg;
    t_self = o;
#ifdef __3DS__
    n3ds_CatchCrashes();
#endif
    linux_SetFpu();
    pthread_cleanup_push(ThreadEnded, o);
    pthread_mutex_lock(&s_lock);
    pthread_cleanup_push(Unlock, NULL);
    while (o->suspended)
        pthread_cond_wait(&o->resume, &s_lock);
    o->started = 1;
    pthread_cleanup_pop(1);
    o->fn(o->param);
    pthread_cleanup_pop(1);
#ifndef __3DS__
    return NULL;
#endif
}

// SuspendThread: the thread stops inside a signal handler. The signal is sent with s_lock held, so it never stops while it
// holds that itself.
#ifndef __3DS__          // there only a thread that has not started is suspended
#ifdef __APPLE__         // no unnamed semaphores; a signal handler may write to a pipe
static int s_stopped[2];
static void InitStopped(void) { if (pipe(s_stopped) != 0) abort(); }
static void PostStopped(void) { while (write(s_stopped[1], "", 1) < 0 && errno == EINTR) {} }
static void ForgetStopped(void) {}   // every signal sent is waited for
static void WaitStopped(void) { char c; while (read(s_stopped[0], &c, 1) < 0 && errno == EINTR) {} }
#else
static sem_t s_stopped;
static void InitStopped(void) { sem_init(&s_stopped, 0, 0); }
static void PostStopped(void) { sem_post(&s_stopped); }
static void ForgetStopped(void) { while (sem_trywait(&s_stopped) == 0) {} }
static void WaitStopped(void) { while (sem_wait(&s_stopped) != 0) {} }
#endif

static void OnSuspend(int sig)
{
    const int e = errno;
    sigset_t wait;
    sigfillset(&wait);
    sigdelset(&wait, sig);   // ResumeThread sends it again
    if (t_self->suspended)
        PostStopped();
    while (t_self->suspended)
        sigsuspend(&wait);
    errno = e;
}

__attribute__((constructor)) static void InitSuspend(void)
{
    InitStopped();
    struct sigaction a = {.sa_handler = OnSuspend, .sa_flags = SA_RESTART};
    sigfillset(&a.sa_mask);
    sigaction(SIGNAL_SUSPEND, &a, NULL);
}
#endif

HANDLE WINAPI CreateThread(void* security, size_t stack, LPTHREAD_START_ROUTINE fn, void* param, DWORD flags, DWORD* id)
{
    (void)security;
    static LONG lastId = 0x100;
    Object* o = NewObject(THREAD, 0, 1);
    o->refs = 1;             // the thread's own
    o->fn = fn;
    o->param = param;
    o->id = (DWORD)InterlockedIncrement(&lastId);
    o->suspended = (flags & CREATE_SUSPENDED) != 0;
    InitCond(&o->resume);
    if (id)
        *id = o->id;
    HANDLE h = NewHandle(o);
#ifdef __3DS__
    o->thread = threadCreate(ThreadMain, o, stack > 0x40000 ? stack : 0x40000, N3DS_NORMAL - 1, -2, true);
    const int failed = !o->thread;
#else
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&a, stack > 0x400000 ? stack : 0x400000);   // 1 MB on Windows; the libraries here need more
    const int failed = pthread_create(&o->thread, &a, ThreadMain, o);
    pthread_attr_destroy(&a);
#endif
    if (failed) {
        CloseHandle(h);
        free(o);
        return NULL;
    }
    return h;
}

DWORD WINAPI SuspendThread(HANDLE h)
{
    DWORD before = WAIT_FAILED;
    pthread_mutex_lock(&s_lock);
    Object* o = Find(h);
    if (o && o->type == THREAD && o->count == 0 && o != t_self) {
        before = (DWORD)o->suspended++;
        if (before == 0 && o->started) {
#ifndef __3DS__
            ForgetStopped();
            pthread_kill(o->thread, SIGNAL_SUSPEND);
            WaitStopped();
#endif
        }
    }
    pthread_mutex_unlock(&s_lock);
    return before;
}

DWORD WINAPI ResumeThread(HANDLE h)
{
    DWORD before = WAIT_FAILED;
    pthread_mutex_lock(&s_lock);
    Object* o = Find(h);
    if (o && o->type == THREAD) {
        before = (DWORD)o->suspended;
        if (before && --o->suspended == 0 && o->count == 0) {
#ifndef __3DS__
            if (o->started)
                pthread_kill(o->thread, SIGNAL_SUSPEND);
            else
#endif
                pthread_cond_signal(&o->resume);
        }
    }
    pthread_mutex_unlock(&s_lock);
    return before;
}

// The thread ends at its next wait, not at once.
BOOL WINAPI TerminateThread(HANDLE h, DWORD code)
{
    (void)code;
    pthread_mutex_lock(&s_lock);
    Object* o = Find(h);
    const BOOL ok = o && o->type == THREAD;
    if (ok && o->count == 0)
#if defined __ANDROID__ || defined __3DS__
    {
        o->terminated = 1;
        for (Waiter* w = s_waiters; w; w = w->next)     // each looks whether it is meant
            pthread_cond_signal(&w->wake);
    }
#else
        pthread_cancel(o->thread);
#endif
    pthread_mutex_unlock(&s_lock);
    return ok;
}

#ifdef __3DS__
BOOL WINAPI SetThreadPriority(HANDLE h, int priority)
{
    const s32 to = priority >= 15 ? 0x1a : priority <= -15 ? 0x3e : N3DS_NORMAL - priority;
    if (h == (HANDLE)-2)
        return R_SUCCEEDED(svcSetThreadPriority(CUR_THREAD_HANDLE, to));
    pthread_mutex_lock(&s_lock);
    Object* o = Find(h);
    const BOOL ok = o && o->type == THREAD && o->count == 0 && R_SUCCEEDED(svcSetThreadPriority(threadGetHandle(o->thread), to));
    pthread_mutex_unlock(&s_lock);
    return ok;
}
#else
// Real-time priorities need privileges on Linux, and the scheduler does well without them.
BOOL WINAPI SetThreadPriority(HANDLE h, int priority) { (void)h, (void)priority; return TRUE; }
#endif
HANDLE WINAPI GetCurrentThread(void) { return (HANDLE)-2; }
DWORD WINAPI GetCurrentThreadId(void) { return t_self ? t_self->id : 1; }

void WINAPI Sleep(DWORD ms)
{
    END_IF_TERMINATED();
#ifdef __3DS__   // also for 0: the threads of the same priority do not run beside each other
    svcSleepThread(ms == 0 ? 50000 : ms == INFINITE ? INT64_MAX : (s64)ms * 1000000);
#else
    if (ms == INFINITE)
        for (;;)
            pause();
    if (ms == 0) {
        sched_yield();
        return;
    }
    const struct timespec until = Deadline(ms);
#ifdef __APPLE__
    (void)until;
    struct timespec left = {(time_t)(ms / 1000), (long)(ms % 1000) * 1000000};
    while (nanosleep(&left, &left) != 0 && errno == EINTR) {}
#else
    while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &until, NULL) == EINTR) {}
#endif
#endif
}

// ---- multimedia timers: winmm ----
// All callbacks run on one thread, one after another, as winmm does it.

typedef void(__stdcall* TimerFn)(UINT id, UINT msg, DWORD_PTR user, DWORD_PTR a, DWORD_PTR b);
typedef struct Timer { UINT id, period; TimerFn fn; DWORD_PTR user; uint64_t due; } Timer;
static Timer s_timers[16];
static pthread_mutex_t s_timerLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_timerWake;

uint64_t linux_Ms(void)
{
    return linux_Ns() / 1000000;
}

__attribute__((noreturn)) static DWORD WINAPI TimerThread(LPVOID unused)
{
    (void)unused;
    pthread_mutex_lock(&s_timerLock);
    for (;;) {
        Timer* next = NULL;
        for (int i = 0; i < 16; i++)
            if (s_timers[i].fn && (!next || s_timers[i].due < next->due))
                next = &s_timers[i];
        const uint64_t now = linux_Ms();
        if (next && next->due <= now) {
            const Timer t = *next;
            if (t.period)
                next->due += t.period * ((now - next->due) / t.period + 1);
            else
                next->fn = NULL;
            pthread_mutex_unlock(&s_timerLock);
            t.fn(t.id, 0, t.user, 0, 0);
            pthread_mutex_lock(&s_timerLock);
        } else if (next) {
            const struct timespec until = linux_Fast() ? Deadline((DWORD)(next->due - now)) :
                (struct timespec){(time_t)(next->due / 1000), (long)(next->due % 1000) * 1000000};
            WaitUntil(&s_timerWake, &s_timerLock, &until);
        } else {
            pthread_cond_wait(&s_timerWake, &s_timerLock);
        }
    }
}

UINT WINAPI timeSetEvent(UINT delay, UINT resolution, void* fn, DWORD_PTR user, UINT flags)
{
    (void)resolution;
    static int running;
    static UINT lastId;
    UINT id = 0;
    pthread_mutex_lock(&s_timerLock);
    if (!running) {
        running = 1;
        InitCond(&s_timerWake);
        CloseHandle(CreateThread(NULL, 0, TimerThread, NULL, 0, NULL));
    }
    for (int i = 0; i < 16 && !id; i++)
        if (!s_timers[i].fn) {
            id = ++lastId;
            s_timers[i] = (Timer){id, flags & 1 ? (delay ? delay : 1) : 0, (TimerFn)fn, user, linux_Ms() + delay};
            pthread_cond_signal(&s_timerWake);
        }
    pthread_mutex_unlock(&s_timerLock);
    return id;
}

UINT WINAPI timeKillEvent(UINT id)
{
    UINT error = 97;   // MMSYSERR_INVALPARAM of timers
    pthread_mutex_lock(&s_timerLock);
    for (int i = 0; i < 16; i++)
        if (s_timers[i].fn && s_timers[i].id == id) {
            s_timers[i].fn = NULL;
            error = 0;
        }
    pthread_mutex_unlock(&s_timerLock);
    return error;
}

UINT WINAPI timeBeginPeriod(UINT ms) { (void)ms; return 0; }
UINT WINAPI timeEndPeriod(UINT ms) { (void)ms; return 0; }
DWORD WINAPI timeGetTime(void) { return (DWORD)linux_Ms(); }
DWORD WINAPI GetTickCount(void) { return (DWORD)linux_Ms(); }

// ---- time ----

BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER* f)
{
    f->QuadPart = 10000000;   // as Windows 10
    return TRUE;
}

BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER* c)
{
    c->QuadPart = (LONGLONG)(linux_Ns() / 100);
    return TRUE;
}

static FILETIME FileTime(struct timespec t)   // 100 ns since 1601
{
    const uint64_t v = ((uint64_t)t.tv_sec + 11644473600u) * 10000000 + (uint64_t)t.tv_nsec / 100;
    return (FILETIME){(DWORD)v, (DWORD)(v >> 32)};
}

static struct timespec s_startTime;
__attribute__((constructor)) static void NoteStart(void) { clock_gettime(CLOCK_REALTIME, &s_startTime); }

void WINAPI GetSystemTimeAsFileTime(FILETIME* out)
{
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    *out = FileTime(t);
}

BOOL WINAPI GetProcessTimes(HANDLE process, FILETIME* created, FILETIME* exited, FILETIME* kernel, FILETIME* user)
{
    (void)process;
    *created = FileTime(s_startTime);
    *exited = *kernel = *user = (FILETIME){0, 0};
    return TRUE;
}

void WINAPI GetLocalTime(SYSTEMTIME* out)
{
    struct timespec t;
    struct tm l;
    clock_gettime(CLOCK_REALTIME, &t);
    localtime_r(&t.tv_sec, &l);
    *out = (SYSTEMTIME){(WORD)(l.tm_year + 1900), (WORD)(l.tm_mon + 1), (WORD)l.tm_wday, (WORD)l.tm_mday,
                        (WORD)l.tm_hour, (WORD)l.tm_min, (WORD)l.tm_sec, (WORD)(t.tv_nsec / 1000000)};
}

// The forms of an English (US) Windows.
int WINAPI GetTimeFormatA(DWORD locale, DWORD flags, const SYSTEMTIME* t, const char* format, char* out, int size)
{
    (void)locale, (void)flags, (void)format;
    return snprintf(out, (size_t)size, "%d:%02d:%02d %s", t->wHour % 12 ? t->wHour % 12 : 12, t->wMinute, t->wSecond,
                    t->wHour < 12 ? "AM" : "PM") + 1;
}

int WINAPI GetDateFormatA(DWORD locale, DWORD flags, const SYSTEMTIME* t, const char* format, char* out, int size)
{
    (void)locale, (void)flags, (void)format;
    return snprintf(out, (size_t)size, "%d/%d/%d", t->wMonth, t->wDay, t->wYear) + 1;
}

// ---- memory, system ----

HGLOBAL WINAPI GlobalAlloc(UINT flags, size_t size) { return flags & GMEM_ZEROINIT ? calloc(1, size) : malloc(size); }
void* WINAPI GlobalLock(HGLOBAL h) { return h; }
BOOL WINAPI GlobalUnlock(HGLOBAL h) { (void)h; return TRUE; }
HGLOBAL WINAPI GlobalFree(HGLOBAL h)
{
    free(h);
    return NULL;
}

void WINAPI GlobalMemoryStatus(MEMORYSTATUS* ms)
{
    const uint64_t cap = 0x7fffffff;
#ifdef __APPLE__
    uint64_t total = 0, avail = 0;
    size_t size = sizeof total;
    sysctlbyname("hw.memsize", &total, &size, NULL, 0);
    vm_statistics64_data_t vm;
    mach_msg_type_number_t n = HOST_VM_INFO64_COUNT;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vm, &n) == KERN_SUCCESS)
        avail = ((uint64_t)vm.free_count + vm.inactive_count) * vm_kernel_page_size;
#elif defined __3DS__
    const uint64_t total = osGetMemRegionSize(MEMREGION_APPLICATION), avail = osGetMemRegionFree(MEMREGION_APPLICATION);
#else
    struct sysinfo si;
    sysinfo(&si);
    const uint64_t total = (uint64_t)si.totalram * si.mem_unit, avail = (uint64_t)si.freeram * si.mem_unit;
#endif
    ms->dwMemoryLoad = total ? (DWORD)(100 - avail * 100 / total) : 0;
    ms->dwTotalPhys = ms->dwTotalPageFile = ms->dwTotalVirtual = (size_t)(total < cap ? total : cap);
    ms->dwAvailPhys = ms->dwAvailPageFile = ms->dwAvailVirtual = (size_t)(avail < cap ? avail : cap);
}

void WINAPI GetSystemInfo(SYSTEM_INFO* si)
{
    memset(si, 0, sizeof *si);
    si->dwPageSize = 4096;
    si->dwAllocationGranularity = 0x10000;
    si->dwNumberOfProcessors = (DWORD)sysconf(_SC_NPROCESSORS_ONLN);
    si->dwActiveProcessorMask = si->dwNumberOfProcessors >= 32 ? 0xffffffffu : (1u << si->dwNumberOfProcessors) - 1;
    si->dwProcessorType = 0x24a;   // Pentium
}

BOOL WINAPI GetVersionExA(OSVERSIONINFOA* vi)
{
    vi->dwMajorVersion = 5;        // Windows XP: the game then takes what it does on NT
    vi->dwMinorVersion = 1;
    vi->dwBuildNumber = 2600;
    vi->dwPlatformId = 2;
    vi->szCSDVersion[0] = 0;
    return TRUE;
}

HANDLE WINAPI GetCurrentProcess(void) { return (HANDLE)-1; }
DWORD WINAPI GetCurrentProcessId(void) { return (DWORD)getpid(); }

static const char* s_commandLine = "";
void linux_SetCommandLine(const char* line) { s_commandLine = line; }
const char* WINAPI GetCommandLineA(void) { return s_commandLine; }

DWORD WINAPI GetEnvironmentVariableA(const char* name, char* buf, DWORD size)
{
    const char* v = getenv(name);
    const size_t n = v ? strlen(v) : 0;
    if (n >= size)
        return n ? (DWORD)n + 1 : 0;
    strcpy(buf, v ? v : "");
    return (DWORD)n;
}

BOOL WINAPI IsBadReadPtr(const void* p, uintptr_t size)
{
    for (uintptr_t a = (uintptr_t)p, end = a + size; a < end; a = (a | 4095) + 1) {
        char c;
#ifdef __APPLE__
        mach_vm_size_t n = 0;
        if (mach_vm_read_overwrite(mach_task_self(), a, 1, (mach_vm_address_t)&c, &n) != KERN_SUCCESS || n != 1)
            return TRUE;
#else
#ifdef __3DS__
        MemInfo about;
        PageInfo page;
        (void)c;
        if (R_FAILED(svcQueryMemory(&about, &page, a)) || !(about.perm & MEMPERM_READ))
            return TRUE;
#else
        struct iovec to = {&c, 1}, from = {(void*)a, 1};
        if (process_vm_readv(getpid(), &to, 1, &from, 1, 0) != 1)
            return TRUE;
#endif
#endif
    }
    return FALSE;
}

void WINAPI OutputDebugStringA(const char* text) { (void)text; }

void WINAPI ExitProcess(UINT code)
{
    fflush(NULL);
#ifdef __3DS__
    extern void n3ds_Exit(void);
    (void)code;
    n3ds_Exit();
#endif
    _exit((int)code);   // without the libraries' clean-up: other threads are still using them
}

USHORT WINAPI RtlCaptureStackBackTrace(ULONG skip, ULONG count, void** frames, ULONG* hash)
{
    (void)hash;
    void* all[64];
#if defined(__GLIBC__) || defined(__APPLE__)
    const int n = backtrace(all, 64);
#else
    const int n = 0;   // musl has no backtrace()
#endif
    USHORT out = 0;
    for (int i = (int)skip + 1; i < n && out < count; i++)
        frames[out++] = all[i];
    return out;
}

// The only libraries that the source asks for by name: winmm.dll, which is here, and glide2x.dll, which is not.
static char s_winmm;

HMODULE WINAPI GetModuleHandleA(const char* name) { return strcasecmp(name, "winmm.dll") == 0 ? &s_winmm : NULL; }
HMODULE WINAPI LoadLibraryA(const char* name) { return GetModuleHandleA(name); }
BOOL WINAPI FreeLibrary(HMODULE module) { (void)module; return TRUE; }

FARPROC WINAPI GetProcAddress(HMODULE module, const char* name)
{
    static const struct { const char* name; void* fn; } table[] = {
        {"timeBeginPeriod", (void*)timeBeginPeriod}, {"timeEndPeriod", (void*)timeEndPeriod},
        {"timeSetEvent", (void*)timeSetEvent}, {"timeKillEvent", (void*)timeKillEvent},
        {"timeGetTime", (void*)timeGetTime},
    };
    for (size_t i = 0; module == &s_winmm && i < sizeof table / sizeof *table; i++)
        if (strcmp(name, table[i].name) == 0)
            return (FARPROC)table[i].fn;
    return NULL;
}

int wsprintfA(char* out, const char* format, ...)
{
    va_list a;
    va_start(a, format);
    const int n = vsprintf(out, format, a);
    va_end(a);
    return n;
}

int WINAPI lstrcmpiA(const char* a, const char* b) { return strcasecmp(a, b); }
int WINAPI MulDiv(int a, int b, int c)
{
    const int64_t p = (int64_t)a * b;
    return c ? (int)((p + (p >= 0) * (c / 2) - (p < 0) * (c / 2)) / c) : -1;
}
