// Private to src/world: map node pool shared by world.c (pool setup), l3d.c
// (trigger grid) and tile_light.c (lights); float helpers.
#pragma once
#include "re/hook.h"

// Map node (12 bytes): doubly linked by index, in the free list or in one cell of the trigger grid.
typedef struct MapNode {
    u16  prev;              // +0 0xffff none
    u16  next;              // +2
    u16  kind;              // +4 3 = spawn trigger (L3d_UpdateTriggersAt)
    u16  unk_06;            // light nodes: their cell
    void* data;             // +8 actor record (first u16 = actor type); lights: TileLightRec
} MapNode;
_Static_assert(sizeof(MapNode) == 0xc, "MapNode");

#define g_MapNodes       RE_GLOBAL(0x00703F8C, MapNode*) // map_nodes_pool
#define g_MapNodeFree    RE_GLOBAL(0x00703DCC, u16)      // first free node
#define g_MapNodeUsed    RE_GLOBAL(0x00703DCE, u16)      // first used node, 0xffff none [I]

// A value the original stores in memory as a float before using it: forces the rounding that the
// x87 registers would skip.
static inline f32 AsF32(f32 v)
{
    volatile f32 t = v;
    return t;
}

// __ftol: truncation through 64 bits, so a huge value gives its low 32 bits (0 for infinity).
static inline s32 Ftol(long double v)
{
    return (s32)(long long)v;
}
