// INSANE memory service and small shared helpers (Libs/insane/source/?memory/?memory.c, name guessed).
//
// Publishes MEMORY=insane (the CRT's malloc/free/realloc) and MEMORY=insane_debug (tracked blocks
// with a guard word). The game routes MEMORY to MEMORY=rogue instead, so the debug allocator is
// normally idle. The same address range also holds the LecList helpers, rectangle helpers, the
// LecShare error ring used by main, a random number generator, memcpy/memset helpers and the RLE
// decoder (the funcmap splits these between ?memory.c and resource/Polyglot.c).
//
// See decomp/docs/insane_core.md section 2.

#include <stdarg.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"

// ---- original globals -------------------------------------------------------------------------
RE_VAR(0x006CE648, LecList, g_memTrackList);
RE_VAR_DEF(0x006CE648, 0x10, LecList, g_memTrackList);
RE_VAR(0x006CE658, LecShareHost *, g_memHost);
RE_VAR_DEF(0x006CE658, 0x4, LecShareHost *, g_memHost);
RE_VAR(0x006CE65C, void *, g_memHostParam);
RE_VAR_DEF(0x006CE65C, 0x4, void *, g_memHostParam);
#define g_memCurUsage       RE_GLOBAL(0x006CE660, s32)
#define g_memMaxUsage       RE_GLOBAL(0x006CE664, s32)
#define g_memEmptyA         RE_ARRAY(0x006CE668, char)   // "" (guard ok, freed)
#define g_memEmptyB         RE_ARRAY(0x006CE66C, char)   // "" (guard ok, freed)
typedef char ErrorLine[200];
#define g_errorRing         RE_ARRAY(0x006CE670, ErrorLine) // [20]
#define g_errorHead         RE_GLOBAL(0x006CF610, s32)
#define g_errorCount        RE_GLOBAL(0x006CF614, s32)
#define g_randomUnseeded    RE_GLOBAL(0x006392A0, s32)
#define g_randomState       RE_GLOBAL(0x006CF618, u32)
#define g_rleCount          RE_GLOBAL(0x006CF61C, s32)
#define g_rleState          RE_GLOBAL(0x006CF620, s32)
#define g_rleRunByte        RE_GLOBAL(0x006CF624, u8)
RE_VAR(0x006CF628, const u8 *, g_rleSrc);
RE_VAR_DEF(0x006CF628, 0x4, const u8 *, g_rleSrc);

// Interface tables in the EXE: {Memory_Register, Memory_Unregister, 0, 0}, {malloc, free, realloc},
// {MemDebug_Alloc, MemDebug_Free, MemDebug_Realloc}.
RE_VAR(0x00639038, void *[4], g_memModuleTable);
RE_VAR(0x00639048, void *[4], g_memInsaneTable);
RE_VAR(0x00639058, void *[3], g_memDebugTable);
#define kNameModule         RE_ARRAY(0x00639064, char)   // "LECMODULE=insane_memory"
#define kNameInsane         RE_ARRAY(0x0063907C, char)   // "MEMORY=insane"
#define kNameDebug          RE_ARRAY(0x0063908C, char)   // "MEMORY=insane_debug"

// Tracked blocks: the size before the user's block, the guard (a pointer) behind it. The original's header has 4 bytes; with
// 8-byte pointers it has 16, so that the user's block stays aligned.
enum { kTrackHead = sizeof(void *) == 4 ? 4 : 16, kTrackExtra = kTrackHead + sizeof(void *) };

enum { kErrorRingSize = 20, kErrorLen = 200 };

// The game's CRT (blocks cross the EXE/DLL boundary).
RE_FUNC(0x0059F720, void *, __cdecl, game_malloc, (u32 size));
RE_FUNC(0x005A00F0, void, __cdecl, game_free, (void *p));
RE_FUNC(0x0059FB70, void *, __cdecl, game_realloc, (void *p, u32 size));
RE_FUNC(0x005A2560, int, __cdecl, game_printf, (const char *fmt, ...));
RE_FUNC(0x005A2DD0, int, __cdecl, game_vsprintf, (char *buf, const char *fmt, va_list args));

void __cdecl LecList_Init(LecList *list);
void __cdecl LecList_Insert(LecNode *node, LecNode *ref, s32 before);
void __cdecl LecList_Remove(LecNode *node);
s32 __cdecl MemDebug_Track(void *block, u32 size, const char *file, s32 line, const char *what);
s32 __cdecl MemDebug_Untrack(void *block, u32 size, const char *file, s32 line, const char *what);
void __cdecl Mem_CopyAsm(void *dst, const void *src, u32 n);
void __cdecl Mem_SetAsm(void *dst, u8 value, u32 n);
void __cdecl Rle_Begin(const u8 *src);
void __cdecl Rle_End(void);
u8 __cdecl Rle_GetByte(void);

static LecNode *TrackEnd() { return (LecNode *)&g_memTrackList.last; } // tail sentinel

// @ 0x005501c0  Memory_Register
s32 __cdecl Memory_Register(LecShareHost *host, void *param)
{
    g_memHost = host;
    g_memHostParam = param;
    host->Publish(kNameModule, g_memModuleTable);
    g_memHost->Publish(kNameInsane, g_memInsaneTable);
    g_memHost->Publish(kNameDebug, g_memDebugTable);
    g_memCurUsage = 0;
    LecList_Init(&g_memTrackList);
    return 0;
}
RE_HOOK(0x005501C0, Memory_Register);

// @ 0x0055022d  Memory_Unregister
// Prints a usage summary when the debug allocator was used and frees the tracking records.
void __cdecl Memory_Unregister(void)
{
    g_memHost->Unpublish("MEMORY=insane_debug");
    g_memHost->Unpublish("MEMORY=insane");
    g_memHost->Unpublish("LECMODULE=insane_memory");
    if (g_memTrackList.first == TrackEnd())
        return;
    game_printf("\nMaximum Usage = %ld\n", g_memMaxUsage);
    game_printf("\nRequest Summary\n\n");
    while (g_memTrackList.first != TrackEnd()) {
        MemTrackNode *t = (MemTrackNode *)g_memTrackList.first;
        const char *state = t->allocCount > 0 ? "Unfreed" : t->allocCount == 0 ? "Freed" : "Freed Twice";
        game_printf("%-16s,\tline %4d:\t%8ld bytes, [%08lx]\tstatus = %s\n", t->file, t->line, t->size, t->block, state);
        LecList_Remove(&t->node);
        game_free(t);
    }
}
RE_HOOK(0x0055022D, Memory_Unregister);

// @ 0x0055032d  MemDebug_Alloc
// Block layout: [u32 size][size bytes][guard = block address].
void *__cdecl MemDebug_Alloc(u32 size, const char *file, s32 line)
{
    u32 *block = (u32 *)game_malloc(size + kTrackExtra);
    if (!block)
        return 0;
    MemDebug_Track(block, size, file, line, "Alloc");
    block[0] = size;
    g_memCurUsage += 4 + size;
    return (u8 *)block + kTrackHead;
}
RE_HOOK(0x0055032D, MemDebug_Alloc);

// @ 0x0055038e  MemDebug_Track
s32 __cdecl MemDebug_Track(void *block, u32 size, const char *file, s32 line, const char *what)
{
    *(void **)((u8 *)block + size + kTrackHead) = block; // guard
    if (g_memMaxUsage < g_memCurUsage)
        g_memMaxUsage = g_memCurUsage;
    game_printf("%-16s,\tline %4d:\t%s %8ld [%08lx] (usage = %ld)\n", file, line, what, size, block, g_memCurUsage);

    for (LecNode *n = g_memTrackList.first; n != TrackEnd(); n = n->succ) {
        MemTrackNode *t = (MemTrackNode *)n;
        if (t->block == block) {
            t->allocCount++;
            return 0;
        }
    }
    MemTrackNode *t = (MemTrackNode *)game_malloc(sizeof(MemTrackNode));
    if (t) {
        t->block = block;
        t->size = size;
        t->line = line;
        t->file = file;
        t->allocCount = 1;
        LecList_Insert(&t->node, (LecNode *)&g_memTrackList, 0);
    }
    return 0;
}
RE_HOOK(0x0055038E, MemDebug_Track);

// @ 0x00550477  MemDebug_Free
void __cdecl MemDebug_Free(void *p, const char *file, s32 line)
{
    u32 *block = (u32 *)((u8 *)p - kTrackHead);
    g_memCurUsage -= block[0] + 4;
    if (MemDebug_Untrack(block, block[0], file, line, "Free") == 0)
        game_free(block);
}
RE_HOOK(0x00550477, MemDebug_Free);

// @ 0x005504d3  MemDebug_Untrack
// 0 ok, -1 freed more often than allocated (block not freed again), -2 unknown block.
s32 __cdecl MemDebug_Untrack(void *block, u32 size, const char *file, s32 line, const char *what)
{
    bool guardOk = *(void **)((u8 *)block + size + kTrackHead) == block;
    for (LecNode *n = g_memTrackList.first; n != TrackEnd(); n = n->succ) {
        MemTrackNode *t = (MemTrackNode *)n;
        if (t->block != block)
            continue;
        t->allocCount--;
        if (t->allocCount < 0) {
            game_printf("%-16s,\tline %4d:\t%s  %8ld [%08lx] (usage = %ld)  %s FREE TWICE!!\n", file, line, what, size,
                        block, g_memCurUsage, guardOk ? g_memEmptyA : "OVERWRITTEN!!");
            return -1;
        }
        game_printf("%-16s,\tline %4d:\t%s  %8ld [%08lx] (usage = %ld)  %s \n", file, line, what, size, block, g_memCurUsage,
                    guardOk ? g_memEmptyB : "OVERWRITTEN!!");
        return 0;
    }
    game_printf("%-16s,\tline %4d:\t%s  %8ld [%08lx] (usage = %ld)  FREEING INVALID CHUNK!\n", file, line, what, size, block,
                g_memCurUsage);
    return -2;
}
RE_HOOK(0x005504D3, MemDebug_Untrack);

// @ 0x005505f7  MemDebug_Realloc
void *__cdecl MemDebug_Realloc(void *p, u32 size, const char *file, s32 line)
{
    u32 *block = (u32 *)p;
    s32 usageWithout = 0; // uninitialized in the original when p == 0 (then it crashes on block[0] anyway)
    if (p) {
        block = (u32 *)((u8 *)p - kTrackHead);
        usageWithout = g_memCurUsage - (block[0] + 4);
    }
    if (MemDebug_Untrack(block, block[0], file, line, "Re-Free") != 0)
        return 0;
    u32 *nb = (u32 *)game_realloc(block, size + kTrackExtra);
    if (!nb) {
        MemDebug_Track(block, block[0], file, line, "Re-UnAlloc");
        return 0;
    }
    MemDebug_Track(nb, size, file, line, "Re-Alloc");
    nb[0] = size;
    g_memCurUsage = usageWithout + 4 + size;
    return (u8 *)nb + kTrackHead;
}
RE_HOOK(0x005505F7, MemDebug_Realloc);

// @ 0x005506d0  Mem_Copy
void __cdecl Mem_Copy(void *dst, const void *src, u32 n) { Mem_CopyAsm(dst, src, n); }
RE_HOOK(0x005506D0, Mem_Copy);

// @ 0x005506f0  Rect_Union
void __cdecl Rect_Union(InsaneRect *out, const InsaneRect *a, const InsaneRect *b)
{
    s32 right = a->x + a->w > b->x + b->w ? a->x + a->w : b->x + b->w;
    s32 left = a->x < b->x ? a->x : b->x;
    out->w = right - left;
    s32 bottom = a->y + a->h > b->y + b->h ? a->y + a->h : b->y + b->h;
    s32 top = a->y < b->y ? a->y : b->y;
    out->h = bottom - top;
    out->x = left;
    out->y = top;
}
RE_HOOK(0x005506F0, Rect_Union);

// @ 0x005507e3  Rect_Intersect
s32 __cdecl Rect_Intersect(InsaneRect *out, const InsaneRect *a, const InsaneRect *b)
{
    s32 right = a->x + a->w < b->x + b->w ? a->x + a->w : b->x + b->w;
    s32 left = a->x > b->x ? a->x : b->x;
    out->w = right - left;
    s32 bottom = a->y + a->h < b->y + b->h ? a->y + a->h : b->y + b->h;
    s32 top = a->y > b->y ? a->y : b->y;
    out->h = bottom - top;
    out->x = left;
    out->y = top;
    return (out->w < 1 || out->h < 1) ? -1 : 0;
}
RE_HOOK(0x005507E3, Rect_Intersect);

// @ 0x005508fb  Rect_Contains
s32 __cdecl Rect_Contains(const InsaneRect *r, s32 x, s32 y)
{
    return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h;
}
RE_HOOK(0x005508FB, Rect_Contains);

// @ 0x00550950  Insane_ErrorPrintf
// The game's LecShare error hook: keeps the last 19 messages in a ring of 20.
void __cdecl Insane_ErrorPrintf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    game_vsprintf(g_errorRing[g_errorHead], fmt, args);
    va_end(args);
    g_errorHead = g_errorHead == kErrorRingSize - 1 ? 0 : g_errorHead + 1;
    if (g_errorCount < kErrorRingSize - 1)
        g_errorCount++;
}
RE_HOOK(0x00550950, Insane_ErrorPrintf);

// @ 0x005509c2  Insane_PopError
char *__cdecl Insane_PopError(s32 all)
{
    if (g_errorCount == 0)
        return 0;
    s32 i = g_errorHead - g_errorCount;
    while (i < 0)
        i += kErrorRingSize;
    if (all == 0)
        g_errorCount--;
    else
        g_errorCount = 0;
    return g_errorRing[i];
}
RE_HOOK(0x005509C2, Insane_PopError);

// @ 0x00550a30  Insane_Random
// Not hooked: the original seeds itself from its own address plus an uninitialized stack word,
// which cannot be reproduced. Behavior otherwise:
//   if (g_randomUnseeded) { g_randomUnseeded = 0; g_randomState = 0x00550a30 + <stack garbage>; }
//   g_randomState = g_randomState * 0x1502f8a3 + 0x335570f;
//   return ((g_randomState >> 3) & 0xffff) * range >> 16;
u32 __cdecl Insane_Random(s32 range)
{
    if (g_randomUnseeded) {
        g_randomUnseeded = 0;
        g_randomState = 0x00550A30;   // the seed is the address of this function in the original: a number, not RE_CODE
    }
    g_randomState = g_randomState * 0x1502F8A3u + 0x335570Fu;
    return ((g_randomState >> 3) & 0xFFFF) * (u32)range >> 16;
}
RE_HOOK(0x00550A30, Insane_Random);

// @ 0x00550a90  LecList_Init
void __cdecl LecList_Init(LecList *list)
{
    list->nullPred = 0;
    list->first = (LecNode *)&list->last; // tail sentinel
    list->last = (LecNode *)list;         // head sentinel
    list->nullSucc = 0;
}
RE_HOOK(0x00550A90, LecList_Init);

// @ 0x00550abd  LecList_Insert
// before == 0: insert after ref (ref = the list itself = head sentinel -> new first node).
// before != 0: insert before ref (ref = (LecNode *)&list->last = tail sentinel -> new last node).
void __cdecl LecList_Insert(LecNode *node, LecNode *ref, s32 before)
{
    if (before == 0) {
        node->pred = ref;
        node->succ = ref->succ;
        if (ref->succ)
            ref->succ->pred = node;
        ref->succ = node;
    } else {
        node->succ = ref;
        node->pred = ref->pred;
        if (ref->pred)
            ref->pred->succ = node;
        ref->pred = node;
    }
}
RE_HOOK(0x00550ABD, LecList_Insert);

// @ 0x00550b29  LecList_Remove
void __cdecl LecList_Remove(LecNode *node)
{
    if (node->pred)
        node->pred->succ = node->succ;
    if (node->succ)
        node->succ->pred = node->pred;
}
RE_HOOK(0x00550B29, LecList_Remove);

// @ 0x00550b60  Mem_Set
void __cdecl Mem_Set(void *dst, u8 value, u32 n) { Mem_SetAsm(dst, value, n); }
RE_HOOK(0x00550B60, Mem_Set);

// @ 0x00550b80  Rle_Decode
// Control byte c: count = (c >> 1) + 1; c & 1: the next byte repeated count times, else count literals.
void __cdecl Rle_Decode(u8 *dst, const u8 *src, s32 n)
{
    Rle_Begin(src);
    while (n != 0) {
        *dst++ = Rle_GetByte();
        n--;
    }
    Rle_End();
}
RE_HOOK(0x00550B80, Rle_Decode);

// @ 0x00550bbb  Rle_Begin
void __cdecl Rle_Begin(const u8 *src)
{
    g_rleSrc = src;
    g_rleState = 2;
}
RE_HOOK(0x00550BBB, Rle_Begin);

// @ 0x00550bd2  Rle_End
void __cdecl Rle_End(void) {}
RE_HOOK(0x00550BD2, Rle_End);

// @ 0x00550bd7  Rle_GetByte
u8 __cdecl Rle_GetByte(void)
{
    u8 b = 0; // uninitialized in the original for states other than 0/1 (cannot happen)
    if (g_rleState == 2) {
        g_rleCount = (*g_rleSrc >> 1) + 1;
        if ((*g_rleSrc & 1) == 0) {
            g_rleState = 0;
            g_rleSrc += 1;
        } else {
            g_rleState = 1;
            g_rleRunByte = g_rleSrc[1];
            g_rleSrc += 2;
        }
    }
    if (g_rleState == 0)
        b = *g_rleSrc++;
    else if (g_rleState == 1)
        b = g_rleRunByte;
    if (--g_rleCount == 0)
        g_rleState = 2;
    return b;
}
RE_HOOK(0x00550BD7, Rle_GetByte);

// @ 0x00550cb0  Mem_CopyAsm
// Hand-written asm in the original (rep movsb for n & 3, then rep movsd); returns nothing useful.
void __cdecl Mem_CopyAsm(void *dst, const void *src, u32 n)
{
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    for (u32 i = n & 3; i != 0; i--)
        *d++ = *s++;
    memcpy(d, s, (n >> 2) * 4);
}
RE_HOOK(0x00550CB0, Mem_CopyAsm);

// @ 0x00550ce0  Mem_SetAsm
// Hand-written asm in the original: 20000-byte rep stosd blocks while n > 20000, then the rest.
void __cdecl Mem_SetAsm(void *dst, u8 value, u32 n)
{
    memset(dst, value, n);
}
RE_HOOK(0x00550CE0, Mem_SetAsm);

RE_VAR_DATA(0x00639038, 0x10, void *[4], g_memModuleTable,
{
    (void*)Memory_Register, (void*)Memory_Unregister,
});

RE_VAR_DATA(0x00639048, 0x10, void *[4], g_memInsaneTable,
{
    (void*)game_malloc, (void*)game_free, (void*)game_realloc,
});

RE_VAR_DATA(0x00639058, 0xc, void *[3], g_memDebugTable,
{
    (void*)MemDebug_Alloc, (void*)MemDebug_Free, (void*)MemDebug_Realloc,
});
