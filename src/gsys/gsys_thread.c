// gsys/gsys_thread.c: cooperative thread records with message queues. Each thread owns an
// access semaphore ("SA%08x", 1/1) guarding its queue and a message semaphore ("SM%08x") counting
// queued messages. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/gsys.h"

#include <windows.h>

#define g_MsgSerial   RE_GLOBAL(0x006DFBA0, u16)
#define g_LastThreadId RE_GLOBAL(0x006DFBA4, u32)
RE_VAR(0x006DFBA8, GsysThread*, g_ThreadList);
RE_VAR_DEF(0x006DFBA8, 0x4, GsysThread*, g_ThreadList);
RE_VAR(0x006DFBB0, CRITICAL_SECTION, g_ThreadCS);
RE_VAR_DEF(0x006DFBB0, 0x18, CRITICAL_SECTION, g_ThreadCS);

RE_FUNC(0x00588F60, int,   __cdecl,   gsys_ErrorPrintf, (const char* fmt, ...));
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void,  __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x0059E470, int,   __cdecl,   CRT_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x005889A0, int,   __cdecl,   gsys_MapPriority, (u8 priority));
RE_FUNC(0x00588CE0, s32,   __cdecl,   gsys_QueuePut, (GsysMsgQueue* q, GsysMsg* msg, u32 flags, u8 atHead));

#define STR(addr) ((const char*)(addr))

static GsysThread* FindThread(u32 id)
{
    GsysThread* t = g_ThreadList;
    while (t != NULL && t->id != id)
        t = t->next;
    return t;
}

// 005887d0: create a suspended thread with a message queue of `msgSlots` entries. Returns the id, 0 on error.
// (Quirk kept: when SetThreadPriority fails the record is freed but stays linked in the list.)
u32 __stdcall gsys_CreateThread(u16 msgSlots, u32 stackSize, u8 priority, void* proc)
{
    if (msgSlots == 0) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063E7DC)));
        return 0;
    }
    EnterCriticalSection(&g_ThreadCS);
    GsysThread* t = ((GsysThread*)(gsys_malloc((u32)msgSlots * (u32)sizeof(GsysMsg*) + (u32)__builtin_offsetof(GsysThread, msgSlots), 0x81)));
    if (t == NULL) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063E7A4)));
        LeaveCriticalSection(&g_ThreadCS);
        return 0;
    }
    g_LastThreadId++;
    t->id = g_LastThreadId;
    t->queue.capacity = msgSlots;
    t->proc = proc;
    u32 id = t->id;
    t->priority = priority;
    t->stackSize = stackSize;
    t->state = 1;
    t->next = NULL;
    t->queue.ownerId = id;
    t->queue.count = 0;
    t->queue.head = 0;
    t->queue.slots = t->msgSlots;
    CRT_sprintf(t->accessSemName, STR(RE_ADDR(0x0063E79C)), id);
    t->hAccessSem = CreateSemaphoreA(NULL, 1, 1, t->accessSemName);
    if (t->hAccessSem == NULL) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063E754)));
    } else {
        CRT_sprintf(t->msgSemName, STR(RE_ADDR(0x0063E74C)), t->id);
        t->hMsgSem = CreateSemaphoreA(NULL, 0, (LONG)t->queue.capacity, t->msgSemName);
        if (t->hMsgSem != NULL) {
            if (g_ThreadList == NULL) {
                g_ThreadList = t;
            } else {
                GsysThread* last = g_ThreadList;
                while (last->next != NULL)
                    last = last->next;
                last->next = t;
            }
            t->hThread = CreateThread(NULL, t->stackSize, ((LPTHREAD_START_ROUTINE)(t->proc)), t,
                                      CREATE_SUSPENDED, ((LPDWORD)(&t->threadId)));
            id = t->id;
            int prio = gsys_MapPriority(t->priority);
            if (!SetThreadPriority(t->hThread, prio)) {
                gsys_ErrorPrintf(STR(RE_ADDR(0x0063E714)));
                TerminateThread(t->hThread, 0);
                gsys_free(t);
                id = 0;
            }
            LeaveCriticalSection(&g_ThreadCS);
            return id;
        }
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063E754)));
        CloseHandle(t->hAccessSem);
    }
    gsys_free(t);
    LeaveCriticalSection(&g_ThreadCS);
    return 0;
}
RE_HOOK(0x005887D0, gsys_CreateThread);

// 005889e0: resume a created thread.
u8 __stdcall gsys_StartThread(u32 id)
{
    EnterCriticalSection(&g_ThreadCS);
    GsysThread* t = FindThread(id);
    const char* fmt;
    if (t == NULL) {
        fmt = STR(RE_ADDR(0x0063E8A4));
    } else if (t->state == 1) {
        if (ResumeThread(t->hThread) != 0xffffffff) {
            t->state = 2;
            LeaveCriticalSection(&g_ThreadCS);
            return 1;
        }
        fmt = STR(RE_ADDR(0x0063E820));
    } else {
        fmt = STR(RE_ADDR(0x0063E854));
    }
    gsys_ErrorPrintf(fmt, id);
    LeaveCriticalSection(&g_ThreadCS);
    return 0;
}
RE_HOOK(0x005889E0, gsys_StartThread);

// 00588a70: kill a thread and release its record.
u8 __stdcall gsys_DeleteThread(u32 id)
{
    EnterCriticalSection(&g_ThreadCS);
    GsysThread* prev = g_ThreadList;
    GsysThread* t = g_ThreadList;
    if (g_ThreadList != NULL) {
        while (t->id != id) {
            prev = t;
            t = t->next;
            if (t == NULL)
                break;
        }
        if (t != NULL) {
            t->state = 0;
            BOOL killed = TerminateThread(t->hThread, 0);
            BOOL a = CloseHandle(t->hAccessSem);
            BOOL m = CloseHandle(t->hMsgSem);
            if (t == g_ThreadList)
                g_ThreadList = t->next;
            else
                prev->next = t->next;
            gsys_free(t);
            LeaveCriticalSection(&g_ThreadCS);
            if (!killed) {
                gsys_ErrorPrintf(STR(RE_ADDR(0x0063E914)), id);
                return 0;
            }
            if (!a || !m) {
                gsys_ErrorPrintf(STR(RE_ADDR(0x0063E8D4)), id);
                return 0;
            }
            return 1;
        }
    }
    gsys_ErrorPrintf(STR(RE_ADDR(0x0063E974)), id);
    LeaveCriticalSection(&g_ThreadCS);
    return 0;
}
RE_HOOK(0x00588A70, gsys_DeleteThread);

// Append `msg` to the target's queue under its access semaphore. Returns the QueuePut result
// (never -1 with this queue implementation, so the retry loops below are dead in practice).
// On a semaphore failure *failed is set.
static s32 PutLocked(GsysThread* to, GsysMsg* msg, u32 flags, bool* failed)
{
    LONG prev;
    WaitForSingleObject(to->hAccessSem, 0xffffffff);
    s32 r = gsys_QueuePut(&to->queue, msg, flags, 0);
    *failed = !ReleaseSemaphore(to->hAccessSem, 1, &prev);
    return r;
}

// 00588b90: flags bit0 = keep trying while the queue reports full.
u8 __stdcall gsys_SendMsg(u32 from, u32 to, GsysMsg* msg, u32 flags)
{
    GsysThread* dst = FindThread(to);
    GsysThread* src = FindThread(from);
    if (dst == NULL) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063EA64)), to);
        return 0;
    }
    if (src == NULL) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063EA20)), from);
        return 0;
    }
    msg->flag = 0;
    msg->serial = g_MsgSerial;
    g_MsgSerial++;
    msg->senderQueue = &src->queue;
    bool failed;
    s32 r = PutLocked(dst, msg, flags, &failed);
    for (;;) {
        if (failed) {
            gsys_ErrorPrintf(STR(RE_ADDR(0x0063E9F4)));
            return 0;
        }
        if (r != -1)
            break;
        if ((flags & 1) == 0)
            return 0;
        r = PutLocked(dst, msg, flags, &failed);
    }
    LONG prev;
    if (!ReleaseSemaphore(dst->hMsgSem, 1, &prev)) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063E9B8)));
        return 0;
    }
    return 1;
}
RE_HOOK(0x00588B90, gsys_SendMsg);

// 00588d30: non-blocking, NULL if empty.
GsysMsg* __stdcall gsys_GetMsg(u32 id)
{
    GsysThread* t = FindThread(id);
    if (t == NULL) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063EAAC)), id);
        return NULL;
    }
    WaitForSingleObject(t->hAccessSem, 0xffffffff);
    LONG prev;
    if (t->queue.count == 0) {
        if (!ReleaseSemaphore(t->hAccessSem, 1, &prev)) {
            gsys_ErrorPrintf(STR(RE_ADDR(0x0063E9F4)));
            return NULL;
        }
        return NULL;
    }
    u32 head = t->queue.head;
    GsysMsg* m = t->queue.slots[head];
    t->queue.head = (u32)((s32)(head + 1) % (s32)t->queue.capacity);
    t->queue.count--;
    if (!ReleaseSemaphore(t->hAccessSem, 1, &prev)) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063E9F4)));
        return NULL;
    }
    return m;
}
RE_HOOK(0x00588D30, gsys_GetMsg);

// 00588df0: block until a message arrives.
GsysMsg* __stdcall gsys_WaitMsg(u32 id)
{
    GsysThread* t = FindThread(id);
    if (t == NULL) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063EAF4)), id);
        return NULL;
    }
    WaitForSingleObject(t->hMsgSem, 0xffffffff);
    u32 head = t->queue.head;
    GsysMsg* m = t->queue.slots[head];
    t->queue.count--;
    t->queue.head = (u32)((s32)(head + 1) % (s32)t->queue.capacity);
    return m;
}
RE_HOOK(0x00588DF0, gsys_WaitMsg);

// 00588e50: re-queue a message the caller did not want yet (appended at the tail).
u8 __stdcall gsys_PutbackMsg(u32 id, GsysMsg* msg)
{
    GsysThread* t = FindThread(id);
    if (t == NULL) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063EBAC)), id);
        return 0;
    }
    bool failed;
    s32 r = PutLocked(t, msg, 1, &failed);
    for (;;) {
        if (failed) {
            gsys_ErrorPrintf(STR(RE_ADDR(0x0063EB7C)));
            return 0;
        }
        if (r != -1)
            break;
        r = PutLocked(t, msg, 1, &failed);
    }
    LONG prev;
    if (!ReleaseSemaphore(t->hMsgSem, 1, &prev)) {
        gsys_ErrorPrintf(STR(RE_ADDR(0x0063EB3C)));
        return 0;
    }
    return 1;
}
RE_HOOK(0x00588E50, gsys_PutbackMsg);
