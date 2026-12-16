// tile_cache.c (funcmap 0x004cf5e0..0x004d0920): cached terrain tiles.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "re/hook.h"
#include "simulation/extern.h"

#define g_TileCachePool  RE_GLOBAL(0x00704034, void*)   // cached_tiles_pool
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
