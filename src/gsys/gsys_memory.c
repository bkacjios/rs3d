// GSYS memory manager (Factor 5 GSYS library). File name provisional: the function map
// lists these functions as gsys/?gsys_memory.c. Decompiled from ROGUE SQUADRON.EXE v1.0.
//
// Every block is a separate GlobalAlloc. A block starts with a 16-byte header (32 in a 64-bit build)
// (page, record, two 0xCDCDCDCD guards); the user area is rounded up to 16 bytes and
// the slack plus 8 more bytes are filled with 0xCD so gsys_free can check both guards.
// Bookkeeping records live in 256-entry pages chained into two lists: the temporary
// list (freed in one go by gsys_FreeTempMemory) and the permanent list (flags 0x20/0x80).
#include "re/hook.h"
#include "gsys/gsys.h"

#include <windows.h>
#include <string.h>

RE_VAR(0x006DE578, GsysMemState, g_GsysMem);
RE_VAR_DEF(0x006DE578, 0x34, GsysMemState, g_GsysMem);
_Static_assert(sizeof(g_GsysMem.cs) >= sizeof(CRITICAL_SECTION), "lock");
#define g_GsysCS  (((CRITICAL_SECTION*)(&g_GsysMem.cs)))

// Processor count / CPU type / MHz detected at boot (boot.c).
#define g_CpuType  RE_GLOBAL(0x00796644, u8)
#define g_CpuCount RE_GLOBAL(0x0079664D, u8)
#define g_CpuMHz   RE_GLOBAL(0x0079664E, u16)

RE_FUNC(0x00588F60, int, __cdecl, gsys_ErrorPrintf, (const char* fmt, ...));

static const u32 kGuard = 0xCDCDCDCD;

// 00584570: "mov al,3; ret". Only 3 bytes, but padding follows, so the 5-byte jump fits.
u8 __cdecl gsys_GetMemoryModel()
{
    return 3;
}
RE_HOOK(0x00584570, gsys_GetMemoryModel);

// 00587660: a single "ret" (callers ignore EAX), followed by padding.
void __cdecl gsys_Nop(void)
{
}
RE_HOOK(0x00587660, gsys_Nop);

// out[0] = 0, out+4 = MHz, out+6 = CPU type, out+7 = processor count. The return value
// is whatever the original leaves in AX: the MHz with the low byte cleared.
u16 __fastcall gsys_GetCpuInfo(u32* out)
{
    u8* bytes = ((u8*)(out));
    bytes[7] = g_CpuType;
    bytes[6] = g_CpuCount;
    *((u16*)(bytes + 4)) = g_CpuMHz;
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
    g_GsysMem.tempList = NULL;
    g_GsysMem.permList = NULL;
    InitializeCriticalSection(g_GsysCS);
    g_GsysMem.initialized = 1;
    return 1;
}
RE_HOOK(0x005845B0, gsys_InitMemory);

// Frees every block still recorded in the page list, then the pages.
void __cdecl gsys_FreePageList(GsysMemPage** list)
{
    GsysMemPage* page = *list;
    while (page != NULL) {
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
    *list = NULL;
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
    GsysMemPage* page = ((GsysMemPage*)(GlobalAlloc(GPTR | GMEM_NODISCARD | GMEM_NOCOMPACT,
                                                              sizeof(GsysMemPage))));
    if (page != NULL) {
        for (int i = 0; i < 256; i++) {
            page->rec[i].index = ((u16)(i));
            page->rec[i].nextFree = ((u16)(i + 1));
            page->rec[i].prevFree = ((u16)(i - 1));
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
    u32 bytes = ((size + 15) & ~15u) + (u32)sizeof(GsysMemBlockHeader) + 8;

    GsysMemPage* page = *list;
    while (page != NULL && page->freeCount == 0)
        page = page->next;
    if (page == NULL) {
        page = gsys_AllocMemPage();
        if (page == NULL)
            return NULL;
        page->next = *list;
        if (*list != NULL)
            (*list)->prev = page;
        *list = page;
    }

    HGLOBAL hMem;
    GsysMemBlockHeader* block;
    if ((flags & GSYS_MEM_FIXED) == 0) {
        hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        // Quirk: on failure the original keeps the flags value as the "block" pointer; it
        // is never used because of the check below.
        block = hMem ? ((GsysMemBlockHeader*)(GlobalLock(hMem)))
                     : ((GsysMemBlockHeader*)(uintptr_t)(flags));
    } else {
        hMem = GlobalAlloc(GMEM_NODISCARD | GMEM_NOCOMPACT, bytes);
        block = ((GsysMemBlockHeader*)(hMem));
    }
    if (hMem == NULL)
        return NULL;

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
    rec->flags = ((u16)(flags));
    rec->size = size;
    rec->block = block;

    block->record = rec;
    block->page = page;
    block->guard0 = kGuard;
    block->guard1 = kGuard;
    memset(((u8*)(block)) + sizeof(*block) + size, 0xCD, bytes - size - (u32)sizeof(*block));

    g_GsysMem.freeBytes -= size;
    g_GsysMem.availBytes -= size;
    return block + 1;
}
RE_HOOK(0x00584790, gsys_AllocBlock);

// Allocates size bytes from the 64 MB budget. Flags: see GsysMemFlag. The caller's
// return address is stored in the record for leak reports.
void* __stdcall gsys_malloc(u32 size, u32 flags)
{
    if (size == 0)
        return NULL;
    if (g_GsysMem.availBytes < size)
        return NULL;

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
        u32* p = ((u32*)(((u8*)(rec->block)) + sizeof(GsysMemBlockHeader)));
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
        if (page->prev != NULL)
            page->prev->next = page->next;
        if (page->next != NULL)
            page->next->prev = page->prev;
        if (*list == page)
            *list = page->next;
        GlobalFree(page);
    }
}
RE_HOOK(0x005849E0, gsys_FreeBlock);

void __stdcall gsys_free(void* ptr)
{
    if (ptr == NULL)
        return;
    GsysMemBlockHeader* block = ((GsysMemBlockHeader*)(ptr)) - 1;
    if (block->guard0 != kGuard || block->guard1 != kGuard) {
        gsys_ErrorPrintf("gsys_free(): Memory prologue has been damaged at address 0x%08x!\n", ptr);
        return;
    }
    const u32* tail = ((const u32*)(((u8*)(ptr)) +
                                                   ((block->record->size + 15) & ~15u)));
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
