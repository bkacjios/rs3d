// GSYS memory manager (Factor 5 GSYS library). File name provisional: the function map
// lists these functions as gsys/?gsys_memory.c. Decompiled from ROGUE SQUADRON.EXE v1.0.
//
// Every block is a separate GlobalAlloc. A block starts with a 16-byte header
// (page, record, two 0xCDCDCDCD guards); the user area is rounded up to 16 bytes and
// the slack plus 8 more bytes are filled with 0xCD so gsys_free can check both guards.
// Bookkeeping records live in 256-entry pages chained into two lists: the temporary
// list (freed in one go by gsys_FreeTempMemory) and the permanent list (flags 0x20/0x80).
#include "re/hook.h"
#include "platform/gsys.h"

#include <windows.h>
#include <string.h>

#define g_GsysMem RE_GLOBAL(0x006DE578, GsysMemState)
#define g_GsysCS  (reinterpret_cast<CRITICAL_SECTION*>(&g_GsysMem.cs))

// Processor count / CPU type / MHz detected at boot (boot.cpp).
#define g_CpuType  RE_GLOBAL(0x00796644, u8)
#define g_CpuCount RE_GLOBAL(0x0079664D, u8)
#define g_CpuMHz   RE_GLOBAL(0x0079664E, u16)

RE_FUNC(0x00588F60, int, __cdecl, gsys_ErrorPrintf, (const char* fmt, ...));

static const u32 kGuard = 0xCDCDCDCD;

// 00584570 is 3 bytes long ("mov al,3; ret") and cannot carry a hook; kept for reference.
u8 __cdecl gsys_GetMemoryModel()
{
    return 3;
}

// out[0] = 0, out+4 = MHz, out+6 = CPU type, out+7 = processor count. The return value
// is whatever the original leaves in AX: the MHz with the low byte cleared.
u16 __fastcall gsys_GetCpuInfo(u32* out)
{
    u8* bytes = reinterpret_cast<u8*>(out);
    bytes[7] = g_CpuType;
    bytes[6] = g_CpuCount;
    *reinterpret_cast<u16*>(bytes + 4) = g_CpuMHz;
    out[0] = 0;
    return g_CpuMHz & 0xFF00;
}
RE_HOOK(0x00584580, gsys_GetCpuInfo);

// Returns 1 (AL is loaded with 1 to set the initialized flag).
u8 __stdcall gsys_InitMemory(u32 budget)
{
    g_GsysMem.freeBytes = budget;
    g_GsysMem.availBytes = budget;
    g_GsysMem.totalBytes = budget;
    g_GsysMem.tempList = nullptr;
    g_GsysMem.permList = nullptr;
    InitializeCriticalSection(g_GsysCS);
    g_GsysMem.initialized = 1;
    return 1;
}
RE_HOOK(0x005845B0, gsys_InitMemory);

// Frees every block still recorded in the page list, then the pages.
void __cdecl gsys_FreePageList(GsysMemPage** list)
{
    GsysMemPage* page = *list;
    while (page != nullptr) {
        for (int i = 0; i < 256; i++) {
            GsysMemRecord* rec = &page->rec[i];
            if (rec->size != 0) {
                g_GsysMem.availBytes += rec->size;
                g_GsysMem.freeBytes += rec->size;
                if ((rec->flags & GSYS_MEM_FIXED) == 0)
                    GlobalUnlock(rec->hMem);
                GlobalFree(rec->hMem);
            }
        }
        GsysMemPage* next = page->next;
        GlobalFree(page);
        page = next;
    }
    *list = nullptr;
}
RE_HOOK(0x00584640, gsys_FreePageList);

u8 __cdecl gsys_ShutdownMemory()
{
    EnterCriticalSection(g_GsysCS);
    gsys_FreePageList(&g_GsysMem.tempList);
    gsys_FreePageList(&g_GsysMem.permList);
    g_GsysMem.initialized = 0;
    LeaveCriticalSection(g_GsysCS);
    DeleteCriticalSection(g_GsysCS);
    return 1;
}
RE_HOOK(0x005845F0, gsys_ShutdownMemory);

u8 __cdecl gsys_FreeTempMemory()
{
    EnterCriticalSection(g_GsysCS);
    gsys_FreePageList(&g_GsysMem.tempList);
    LeaveCriticalSection(g_GsysCS);
    return 1;
}
RE_HOOK(0x005846C0, gsys_FreeTempMemory);

// A fresh page: all 256 records on a doubly linked free list (index, next, prev).
GsysMemPage* __cdecl gsys_AllocMemPage()
{
    GsysMemPage* page = static_cast<GsysMemPage*>(GlobalAlloc(GPTR | GMEM_NODISCARD | GMEM_NOCOMPACT,
                                                              sizeof(GsysMemPage)));
    if (page != nullptr) {
        for (int i = 0; i < 256; i++) {
            page->rec[i].index = static_cast<u16>(i);
            page->rec[i].nextFree = static_cast<u16>(i + 1);
            page->rec[i].prevFree = static_cast<u16>(i - 1);
        }
        page->freeCount = 256;
        page->rec[255].nextFree = 0xFFFF;
        page->rec[0].prevFree = 0xFFFF;
    }
    return page;
}
RE_HOOK(0x00584910, gsys_AllocMemPage);

void* __cdecl gsys_AllocBlock(GsysMemPage** list, u32 size, u32 flags, void* caller)
{
    u32 bytes = ((size + 15) & ~15u) + 0x18;

    GsysMemPage* page = *list;
    while (page != nullptr && page->freeCount == 0)
        page = page->next;
    if (page == nullptr) {
        page = gsys_AllocMemPage();
        if (page == nullptr)
            return nullptr;
        page->next = *list;
        if (*list != nullptr)
            (*list)->prev = page;
        *list = page;
    }

    HGLOBAL hMem;
    GsysMemBlockHeader* block;
    if ((flags & GSYS_MEM_FIXED) == 0) {
        hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        // Quirk: on failure the original keeps the flags value as the "block" pointer; it
        // is never used because of the check below.
        block = hMem ? static_cast<GsysMemBlockHeader*>(GlobalLock(hMem))
                     : reinterpret_cast<GsysMemBlockHeader*>(flags);
    } else {
        hMem = GlobalAlloc(GMEM_NODISCARD | GMEM_NOCOMPACT, bytes);
        block = static_cast<GsysMemBlockHeader*>(hMem);
    }
    if (hMem == nullptr)
        return nullptr;

    // Take the head of the free list.
    GsysMemRecord* rec = &page->rec[page->freeHead];
    if (rec->prevFree != 0xFFFF)
        page->rec[rec->prevFree].nextFree = rec->nextFree;
    if (rec->nextFree != 0xFFFF)
        page->rec[rec->nextFree].prevFree = rec->prevFree;
    page->freeHead = rec->nextFree;
    rec->prevFree = 0xFFFF;
    rec->nextFree = 0xFFFF;
    page->freeCount--;

    rec->caller = caller;
    rec->hMem = hMem;
    rec->flags = static_cast<u16>(flags);
    rec->size = size;
    rec->block = block;

    block->record = rec;
    block->page = page;
    block->guard0 = kGuard;
    block->guard1 = kGuard;
    memset(reinterpret_cast<u8*>(block) + 0x10 + size, 0xCD, bytes - size - 0x10);

    g_GsysMem.freeBytes -= size;
    g_GsysMem.availBytes -= size;
    return reinterpret_cast<u8*>(block) + 0x10;
}
RE_HOOK(0x00584790, gsys_AllocBlock);

// Allocates size bytes from the 64 MB budget. Flags: see GsysMemFlag. The caller's
// return address is stored in the record for leak reports.
void* __stdcall gsys_malloc(u32 size, u32 flags)
{
    if (size == 0)
        return nullptr;
    if (g_GsysMem.availBytes < size)
        return nullptr;

    EnterCriticalSection(g_GsysCS);
    if ((flags & 3) == 0)
        flags |= GSYS_MEM_FIXED;
    GsysMemPage** list = (flags & (GSYS_MEM_ALT_LIST | GSYS_MEM_PERM)) ? &g_GsysMem.permList
                                                                       : &g_GsysMem.tempList;
    void* p = gsys_AllocBlock(list, size, flags, __builtin_return_address(0));
    // Quirk: the fill runs even when the allocation failed (would fault on NULL).
    if (flags & GSYS_MEM_FILL_FF)
        memset(p, 0xFF, size);
    LeaveCriticalSection(g_GsysCS);
    return p;
}
RE_HOOK(0x005846F0, gsys_malloc);

void __cdecl gsys_FreeBlock(GsysMemBlockHeader* block)
{
    GsysMemRecord* rec = block->record;
    GsysMemPage* page = block->page;
    GsysMemPage** list = (rec->flags & GSYS_MEM_PERM) ? &g_GsysMem.permList : &g_GsysMem.tempList;

    if (g_GsysMem.debugFill) {
        u32* p = reinterpret_cast<u32*>(static_cast<u8*>(rec->block) + 0x10);
        for (u32 n = ((rec->size + 15) & ~15u) >> 2; n != 0; n--)
            *p++ = kGuard;
    }
    // Quirk: unlocks only when the whole flag word is 0, although gsys_malloc never
    // stores 0 (it forces GSYS_MEM_FIXED when bits 0-1 are clear).
    if (rec->flags == 0)
        GlobalUnlock(rec->hMem);
    GlobalFree(rec->hMem);
    g_GsysMem.availBytes += rec->size;
    g_GsysMem.freeBytes += rec->size;

    // Push the record back on the free list.
    u16 head = page->freeHead;
    if (head != 0xFFFF) {
        page->rec[head].prevFree = rec->index;
        page->rec[rec->index].nextFree = head;
    }
    page->freeHead = rec->index;
    page->rec[rec->index].size = 0;
    page->freeCount++;

    if (page->freeCount == 256) {
        if (page->prev != nullptr)
            page->prev->next = page->next;
        if (page->next != nullptr)
            page->next->prev = page->prev;
        if (*list == page)
            *list = page->next;
        GlobalFree(page);
    }
}
RE_HOOK(0x005849E0, gsys_FreeBlock);

void __stdcall gsys_free(void* ptr)
{
    if (ptr == nullptr)
        return;
    GsysMemBlockHeader* block = reinterpret_cast<GsysMemBlockHeader*>(static_cast<u8*>(ptr) - 0x10);
    if (block->guard0 != kGuard || block->guard1 != kGuard) {
        gsys_ErrorPrintf("gsys_free(): Memory prologue has been damaged at address 0x%08x!\n", ptr);
        return;
    }
    const u32* tail = reinterpret_cast<const u32*>(static_cast<u8*>(ptr) +
                                                   ((block->record->size + 15) & ~15u));
    if (tail[0] != kGuard || tail[1] != kGuard) {
        gsys_ErrorPrintf("gsys_free(): Memory epilogue has been damaged at address 0x%08x!\n", ptr);
        return;
    }
    EnterCriticalSection(g_GsysCS);
    gsys_FreeBlock(block);
    LeaveCriticalSection(g_GsysCS);
}
RE_HOOK(0x00584960, gsys_free);

u32 __cdecl gsys_GetFreeMemory()
{
    return g_GsysMem.availBytes;
}
RE_HOOK(0x00584B00, gsys_GetFreeMemory);

u8 __cdecl gsys_IsMemoryInitialized()
{
    return g_GsysMem.initialized;
}
RE_HOOK(0x00584B10, gsys_IsMemoryInitialized);
