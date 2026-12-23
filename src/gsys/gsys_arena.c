// gsys arena allocator (gsys/gsys_thread.c per funcmap, provisional) and
// small boot.c / gsys_file.c / gsys_thread.c state getters.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/gsys.h"

#include <windows.h>

#define g_ArenaSize          RE_GLOBAL(0x006E03D4, u32)
#define g_ArenaFree          RE_GLOBAL(0x006E03D8, u32)
RE_VAR(0x006E03DC, GsysArenaBlock *, g_ArenaEnd);
RE_VAR_DEF(0x006E03DC, 0x4, GsysArenaBlock *, g_ArenaEnd);
RE_VAR(0x006E03E0, GsysArenaBlock *, g_ArenaHead);
RE_VAR_DEF(0x006E03E0, 0x4, GsysArenaBlock *, g_ArenaHead);
#define g_ThreadsInitialized RE_GLOBAL(0x006DFBC8, u8)
#define g_ErrorToLog         RE_GLOBAL(0x006E03D0, u32)
#define g_FileSysInitialized RE_GLOBAL(0x006E0D90, u8)
RE_VAR(0x006DF408, HANDLE, g_hAppQuitEvent);
RE_VAR(0x006DF400, HANDLE, g_hAppDoneEvent);
RE_VAR(0x00796628, void *, g_hMainWnd);

// Assertion reporter (file, line, message...) of the Factor 5 library.
RE_FUNC(0x0059DCF0, void, __cdecl, gsys_AssertFail, (const char* msg, const char* file, int line));

// The arena is one block of memory cut into blocks with a header each (GsysArenaBlock); the list
// ends in a zero-size sentinel (next == NULL). owner is the address of the
// caller's pointer variable, cleared when the block is freed.

// 00588ff0
void __cdecl gsys_ArenaReset(GsysArenaBlock* mem, u32 size)
{
    g_ArenaSize = size;
    g_ArenaHead = mem;
    g_ArenaEnd = ((GsysArenaBlock*)(((u8*)(mem)) + size));
    g_ArenaFree = size - 2 * (u32)sizeof(GsysArenaBlock);
    mem->next = g_ArenaEnd;
    g_ArenaHead->prev = NULL;
    g_ArenaHead->size = g_ArenaSize;
    g_ArenaHead->owner = NULL;
    g_ArenaEnd->next = NULL;
    g_ArenaEnd->prev = g_ArenaHead;
    g_ArenaEnd->size = 0;
    g_ArenaEnd->owner = NULL;
}
RE_HOOK(0x00588FF0, gsys_ArenaReset);

// 00588fc0: NULL memory disables the arena.
u8 __cdecl gsys_InitArena(void* mem, u32 size)
{
    if (mem == NULL) {
        g_ArenaHead = NULL;
        return 0;
    }
    gsys_ArenaReset(((GsysArenaBlock*)(mem)), size - (u32)sizeof(GsysArenaBlock));
    return 1;
}
RE_HOOK(0x00588FC0, gsys_InitArena);

// 00589090: first fit. Block size = payload rounded up to 16 plus the header.
// Quirk kept: after splitting, the old successor's `prev` is not repointed to
// the new free block.
void* __cdecl gsys_ArenaAllocBlock(u32 size, void* owner)
{
    u32 payload = (size + 0xf) & 0xfffffff0;
    u32 total = payload + (u32)sizeof(GsysArenaBlock);
    GsysArenaBlock* blk = g_ArenaHead;
    if (blk->next == NULL)
        return NULL;
    while (blk->size < total || blk->owner != NULL) {
        blk = blk->next;
        if (blk->next == NULL)
            return NULL;
    }
    GsysArenaBlock* rest = ((GsysArenaBlock*)(((u8*)(blk)) + total));
    rest->size = blk->size - total;
    rest->prev = blk;
    GsysArenaBlock* oldNext = blk->next;
    rest->owner = NULL;
    rest->next = oldNext;
    blk->next->prev = blk;
    blk->size = total;
    blk->owner = owner;
    blk->next = rest;
    g_ArenaFree -= total;
    return blk + 1;
}
RE_HOOK(0x00589090, gsys_ArenaAllocBlock);

// 00589070
void* __cdecl gsys_ArenaAlloc(u32 size, void* owner)
{
    if (g_ArenaHead == NULL)
        return NULL;
    return gsys_ArenaAllocBlock(size, owner);
}
RE_HOOK(0x00589070, gsys_ArenaAlloc);

// 00589130: frees a block, clears the owner's pointer variable and merges
// with a free successor and a free predecessor.
void __cdecl gsys_ArenaFreeBlock(void* ptr)
{
    if (ptr == NULL)
        return;
    GsysArenaBlock* blk = ((GsysArenaBlock*)(ptr)) - 1;
    g_ArenaFree += blk->size;
    *((void**)(blk->owner)) = NULL;
    GsysArenaBlock* next = blk->next;
    blk->owner = NULL;
    if (next->owner == NULL) {
        blk->size += next->size;
        if (next->next == NULL)
            next->prev = blk;       // next is the end sentinel
        else
            blk->next = next->next;
    }
    GsysArenaBlock* prev = blk->prev;
    if (prev != NULL && prev->owner == NULL) {
        prev->size += blk->size;
        prev->next = blk->next;
    }
}
RE_HOOK(0x00589130, gsys_ArenaFreeBlock);

// 00589110
void __cdecl gsys_ArenaFree(void* ptr)
{
    if (ptr != NULL)
        gsys_ArenaFreeBlock(ptr);
}
RE_HOOK(0x00589110, gsys_ArenaFree);

// 00588f50
u8 __cdecl gsys_AreThreadsInitialized() { return g_ThreadsInitialized; }
RE_HOOK(0x00588F50, gsys_AreThreadsInitialized);

// 00588fb0
void __stdcall gsys_SetErrorToLog(u32 enable) { g_ErrorToLog = enable; }
RE_HOOK(0x00588FB0, gsys_SetErrorToLog);

// 00589a30
u8 __cdecl gsys_IsFileSystemInitialized() { return g_FileSysInitialized; }
RE_HOOK(0x00589A30, gsys_IsFileSystemInitialized);

// 00587ff0: true when the quit event is signalled.
u8 __cdecl gsys_IsQuitRequested()
{
    return 1 - (WaitForSingleObject(g_hAppQuitEvent, 0) != 0);
}
RE_HOOK(0x00587FF0, gsys_IsQuitRequested);

// 00587640: "Fatal Error" message box owned by the main window.
void __fastcall gsys_FatalError(const char* msg)
{
    MessageBoxA(g_hMainWnd, msg, "Fatal Error", 0x1010 /* MB_ICONHAND | MB_SYSTEMMODAL */);
}
RE_HOOK(0x00587640, gsys_FatalError);

// 00588010: signals "done" (asserts on failure) and parks the calling thread forever.
void __cdecl gsys_AppThreadDone()
{
    if (!SetEvent(g_hAppDoneEvent))
        gsys_AssertFail(((const char*)(RE_ADDR(0x0063E3F4))),   // "SetEvent hal done event"
                        ((const char*)(RE_ADDR(0x0063E384))),   // "boot.c"
                        0x238);
    Sleep(INFINITE);
}
RE_HOOK(0x00588010, gsys_AppThreadDone);

// 00588040: destroys the main window (WM_DESTROY) and waits for quit.
void __cdecl gsys_QuitApp()
{
    SendMessageA(g_hMainWnd, WM_DESTROY, 0, 0);
    WaitForSingleObject(g_hAppQuitEvent, INFINITE);
    gsys_AppThreadDone();
}
RE_HOOK(0x00588040, gsys_QuitApp);

// ---- gsys_thread.c leaves -------------------------------------------------

RE_VAR(0x006DFBB0, CRITICAL_SECTION, g_ThreadCS);
#define g_MsgSerial     RE_GLOBAL(0x006DFBA0, u16)
#define g_LastThreadId  RE_GLOBAL(0x006DFBA4, u32)
RE_VAR(0x006DFBA8, GsysThread*, g_ThreadList);
#define g_FpuControlWord RE_GLOBAL(0x006DF50C, u16)

// 00588b80: always succeeds.
u8 __stdcall gsys_Stub_88b80(u32 unused) { (void)unused; return 1; }
RE_HOOK(0x00588B80, gsys_Stub_88b80);

// 00588f40: reply value stored in a message.
u32 __stdcall gsys_GetMsgResult(GsysMsg* msg) { return msg->result; }
RE_HOOK(0x00588F40, gsys_GetMsgResult);

// 00588760: one critical section guards the thread list.
u8 __cdecl gsys_InitThreads()
{
    InitializeCriticalSection(&g_ThreadCS);
    g_LastThreadId = 0;
    g_MsgSerial = 0;
    g_ThreadList = NULL;
    g_ThreadsInitialized = 1;
    return 1;
}
RE_HOOK(0x00588760, gsys_InitThreads);

// 005887a0
u8 __cdecl gsys_ShutdownThreads()
{
    DeleteCriticalSection(&g_ThreadCS);
    g_ThreadsInitialized = 0;
    return 1;
}
RE_HOOK(0x005887A0, gsys_ShutdownThreads);

// 005889a0: game priority 0..255 -> Win32 thread priority (-15 idle .. 15 time critical).
int __cdecl gsys_MapPriority(u8 priority)
{
    if (priority == 0)   return -15;
    if (priority < 5)    return -2;
    if (priority < 10)   return -1;
    if (priority < 15)   return 0;
    if (priority < 20)   return 1;
    return priority != 0xff ? 2 : 15;
}
RE_HOOK(0x005889A0, gsys_MapPriority);

// 00588ce0: appends (or, with atHead, stores at the read position) a message.
// Quirk kept: atHead does not move head, so it overwrites the oldest slot.
// ABI: callers compare EAX with -1 afterwards. The original leaves the new element
// count in EAX on the append path and the queue pointer on the atHead path.
// `flags` is unused. (The original also stores head into its own 4th argument slot,
// which is dead.)
s32 __cdecl gsys_QueuePut(GsysMsgQueue* q, GsysMsg* msg, u32 flags, u8 atHead)
{
    (void)flags;
    if (atHead == 0) {
        q->slots[(q->head + q->count) % q->capacity] = msg;
        q->count++;
        return (s32)q->count;
    }
    q->slots[q->head] = msg;
    q->count++;
    return (s32)(intptr_t)q;
}
RE_HOOK(0x00588CE0, gsys_QueuePut);

// 00587a90: x87 control word value the game keeps (0x37f with bits 2,3 and 8,9 cleared).
void __cdecl gsys_SetFpuControl()
{
    g_FpuControlWord = 0x37f & 0xfcf3;
}
RE_HOOK(0x00587A90, gsys_SetFpuControl);

// 00587950
void __cdecl gsys_ShowMainWindow()
{
    ShowWindow(g_hMainWnd, SW_SHOWNORMAL);
    UpdateWindow(g_hMainWnd);
}
RE_HOOK(0x00587950, gsys_ShowMainWindow);
