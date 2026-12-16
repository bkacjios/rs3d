// Private to src/world: map node pool shared by world.c (pool setup) and l3d.c (trigger grid).
#pragma once
#include "re/hook.h"

// Map node (12 bytes): doubly linked by index, in the free list or in one cell of the trigger grid.
typedef struct MapNode {
    u16  prev;              // +0 0xffff none
    u16  next;              // +2
    u16  kind;              // +4 3 = spawn trigger (L3d_UpdateTriggersAt)
    u16  unk_06;
    void* data;             // +8 actor record (first u16 = actor type)
} MapNode;
_Static_assert(sizeof(MapNode) == 0xc, "MapNode");

#define g_MapNodes       RE_GLOBAL(0x00703F8C, MapNode*) // map_nodes_pool
#define g_MapNodeFree    RE_GLOBAL(0x00703DCC, u16)      // first free node
#define g_MapNodeUsed    RE_GLOBAL(0x00703DCE, u16)      // first used node, 0xffff none [I]
