// tile_cache.c (funcmap 0x004cf5e0..0x004d0920): cached terrain tiles.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "re/hook.h"
#include "simulation/extern.h"

// Cached tile (0xb8 bytes), linked by index. Entries 0..2 head the lists of tiles last used 0, 1
// and 2 frames ago; entry 4 is the tail sentinel of the reusable list.
typedef struct CachedTile {
    u16 prev;               // +0 0xffff none
    u16 next;               // +2 0xffff none
    u8  unk_04[0xb4];
} CachedTile;
_Static_assert(sizeof(CachedTile) == 0xb8, "CachedTile");

#define g_TileCachePool  RE_GLOBAL(0x00704034, CachedTile*) // cached_tiles_pool
#define g_TileCacheNorm  RE_GLOBAL(0x00704024, void*)   // cnorm_pool
#define g_TileCacheBufA  RE_GLOBAL(0x0070400C, void*)
#define g_TileCacheBufB  RE_GLOBAL(0x00704018, void*)

// 0x004cf964
void __cdecl TileCache_Free(void)
{
    gsys_free(g_TileCachePool);
    gsys_free(g_TileCacheNorm);
    gsys_free(g_TileCacheBufA);
    gsys_free(g_TileCacheBufB);
}
RE_HOOK(0x004CF964, TileCache_Free);

// 0x004cf997, 0x004cf99c, 0x004cf9a1: empty.
void __cdecl TileCache_Nop1(void) {}
RE_HOOK(0x004CF997, TileCache_Nop1);
void __cdecl TileCache_Nop2(void) {}
RE_HOOK(0x004CF99C, TileCache_Nop2);
void __cdecl TileCache_Nop3(void) {}
RE_HOOK(0x004CF9A1, TileCache_Nop3);

// 0x004d079b: once per frame (World_AgeTiles): the tiles not used for two frames (list 2) are
// appended to the reusable list before sentinel 4, then lists 1 and 0 move down one age and list
// 0 starts empty. Ghidra gave it two arguments, but it reads none. The original leaves the pool
// pointer in eax; nobody uses it.
void* __cdecl TileCache_Age(void)
{
    CachedTile* t = g_TileCachePool;
    u16 i = t[2].next;
    if (i != 0xffff) {
        t[i].prev = t[4].prev;
        t[t[4].prev].next = i;
        while (t[i].next != 0xffff)
            i = t[i].next;
        t[i].next = 4;
        t[4].prev = i;
    }
    for (s32 k = 2; k > 0; k--) {
        t[k].next = t[k - 1].next;
        if (t[k].next != 0xffff)
            t[t[k].next].prev = (u16)k;
    }
    t[0].next = 0xffff;
    return g_TileCachePool;
}
RE_HOOK(0x004D079B, TileCache_Age);
