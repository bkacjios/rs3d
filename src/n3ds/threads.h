// The console's threads under the names that linux/kernel.c uses. libctru's locks and condition variables: they wait for a length of
// time, and its threads have priorities. A thread only gives way to one of higher priority or when it waits.
#pragma once
#pragma push_macro("ERROR_SUCCESS")           // windows.h has it too
#undef ERROR_SUCCESS
#include <3ds.h>
#pragma pop_macro("ERROR_SUCCESS")
#include <stdlib.h>
#include <time.h>

typedef struct { LightLock lock; } n3ds_Mutex;
typedef struct { CondVar var; } n3ds_Cond;
typedef struct { void (*fn)(void*); void* arg; void* next; } n3ds_Cleanup;
typedef struct { size_t stack; } n3ds_Attr;
static __thread n3ds_Cleanup* n3ds_cleanup;

#define pthread_t               Thread
#define pthread_mutex_t         n3ds_Mutex
#define pthread_cond_t          n3ds_Cond
#define pthread_attr_t          n3ds_Attr
#define pthread_self            threadGetCurrent
#define pthread_equal(a, b)     ((a) == (b))
#define pthread_mutex_lock(m)   LightLock_Lock(&(m)->lock)
#define pthread_mutex_unlock(m) LightLock_Unlock(&(m)->lock)
#define pthread_mutex_destroy(m) ((void)(m))
#define pthread_cond_signal(c)  CondVar_Broadcast(&(c)->var)
#define pthread_cond_wait(c, m) CondVar_Wait(&(c)->var, &(m)->lock)
#define pthread_cond_destroy(c) ((void)(c))
#define pthread_cleanup_push(f, a) { n3ds_Cleanup cleanup_ = {f, a, n3ds_cleanup}; n3ds_cleanup = &cleanup_;
#define pthread_cleanup_pop(run)   n3ds_cleanup = cleanup_.next; if (run) cleanup_.fn(cleanup_.arg); }

static inline void pthread_exit(void* unused)
{
    (void)unused;
    while (n3ds_cleanup) {
        n3ds_Cleanup* c = n3ds_cleanup;
        n3ds_cleanup = c->next;
        c->fn(c->arg);
    }
    threadExit(0);
}

static inline int n3ds_WaitFor(n3ds_Cond* c, n3ds_Mutex* m, int64_t ns)   // 1: the time is over
{
    return ns <= 0 || CondVar_WaitTimeout(&c->var, &m->lock, ns) != 0;
}
