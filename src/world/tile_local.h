// Private to src/world: the level map, the cached terrain tiles and the lights on them.
#pragma once
#include "simulation/extern.h"
#include "world_local.h"

// Terrain tile record of the map resource (0x1e bytes).
typedef struct TileRec {
    u16 anim;               // +0x00 tile code (index into WorldMap.codes), 0xffff none
    u8  flags;              // +0x02 8 all water, 0x10 partly water; 1 and 2: L3d_MarkTiles*
    s8  minH;               // +0x03
    s8  maxH;               // +0x04
    s8  h[25];              // +0x05 5x5 height samples, row = z
} TileRec;
_Static_assert(sizeof(TileRec) == 0x1e, "TileRec");

// Light on the terrain (and the sun): colour, position or direction, radius.
typedef struct TileLightRec {
    f32     color[3];       // +0x00 0..255 scale
    u8      unk_0c[2];
    u8      area;           // +0x0e 1: lights a square of side 2 * radius from above, ignoring height
    u8      unk_0f;
    HalVec3 pos;            // +0x10 (sun: direction)
    f32     radius;         // +0x1c
} TileLightRec;

// Map description at 0x703fa0; Water_Update passes its own 2x2 map (0x652e70).
typedef struct WorldMap {
    u16*          tiles;        // +0x00 per cell: tile record (& 0x1fff), 0x8000/0x4000 area marks
    TileRec*      recs;         // +0x04
    u16*          cells;        // +0x08 per cell: first map node, | 0x8000 = it is a cached tile
    u16*          codes;        // +0x0c pairs {?, material}; 0x8000 in the first redirects
    f32           heightScale;  // +0x10 world height of 256 sample steps
    f32           boxSizeX;     // +0x14 [I] World_Draw centres the map with these
    f32           heightBase;   // +0x18
    f32           boxSizeZ;     // +0x1c [I]
    f32           boxMinX, boxMaxX;     // +0x20
    f32           unk_28;
    f32           boxMinZ, boxMaxZ;     // +0x2c
    f32           unk_34;
    u16           width, height;        // +0x38 in cells
    f32           ambient[3];   // +0x3c
    TileLightRec* sun;          // +0x48
} WorldMap;
_Static_assert(__builtin_offsetof(WorldMap, sun) == 0x48, "WorldMap");

enum {  // CachedTile.flags
    TILEF_NORMALS = 0x003,      // 3 no normals yet, 2 corners, 1 also edge middles, 0 all 25
    TILEF_AREA8   = 0x004,      // map mark 0x8000
    TILEF_AREA4   = 0x008,      // map mark 0x4000
    TILEF_COPY    = 0x020,      // stands for a cell outside the map; owner is the edge tile
    TILEF_WATER   = 0x040,      // all water (record flag 8)
    TILEF_SHORE   = 0x080       // partly water (record flag 0x10)
};

// Cached tile (0xb8 bytes), linked by index. Entries 0..2 head the lists of tiles last used 0, 1
// and 2 frames ago; entry 3 heads the reusable list and entry 4 is its tail sentinel.
typedef struct CachedTile {
    u16 prev;               // +0x00 0xffff none
    u16 next;               // +0x02
    u16 prevCopy;           // +0x04 copies: previous in the owner's chain (first: the owner)
    u16 nextCopy;           // +0x06 next copy; owners: first copy
    u16 owner;              // +0x08 copies only, else 0xffff
    u16 norm[5];            // +0x0a blocks of 5 normals (index into g_CnormPool), 0 none
    u16 flags;              // +0x14 TILEF_*
    u16 index;              // +0x16 own index
    s16 x, z;               // +0x18 map cell
    u16 anim;               // +0x1c TileRec.anim
    u16 mapNode;            // +0x1e 0xffff = free
    u8  patch[0x10];        // +0x20 HalHeightPatch from here (World_BuildPatch) [I]
    u8  lod;                // +0x30 0 = all vertices, 1 every second, 2 corners only
    u8  edgeLod[4];         // +0x31 [I]
    u8  unk_35;
    u16 unk_36[5];          // +0x36
    u16 unk_40;
    u16 unk_42;
    s8* heights;            // +0x44 25 samples
    u8* colors;             // +0x48 25 rgba vertex colours to draw with
    u16 material;           // +0x4c
    u16 unk_4e;
    f32 midHeight;          // +0x50
    u8  baked[25][4];       // +0x54 sun and static lights; [0][3] = 1: changed
} CachedTile;
_Static_assert(sizeof(CachedTile) == 0xb8, "CachedTile");
_Static_assert(__builtin_offsetof(CachedTile, baked) == 0x54, "CachedTile.baked");

#define g_WorldMap       RE_GLOBAL(0x00703FA0, WorldMap)
#define g_TilePool       RE_GLOBAL(0x00704034, CachedTile*) // cached_tiles_pool
#define g_TilePoolCount  RE_GLOBAL(0x0064C734, s32)
#define g_CnormPool      RE_GLOBAL(0x00704024, HalVec3*)    // cnorm_pool: blocks of 5 from index 1
#define g_CnormFree      RE_GLOBAL(0x0070400C, u16*)        // cnorm_free: stack of free blocks
#define g_CnormFreeCount RE_GLOBAL(0x0070402C, u16)
#define g_CnormCount     RE_GLOBAL(0x00704020, s32)
#define g_DynColorMax    RE_GLOBAL(0x00704010, s32)         // 25-vertex blocks per frame
#define g_DynColorBufs   RE_ARRAY(0x00704018, u8*)          // tile_dcol_bufs[2], alternate frames
#define g_DynColorFree   RE_GLOBAL(0x00704028, s32)         // blocks left this frame
#define g_DynColorBuf    RE_GLOBAL(0x00704030, u8*)         // this frame's buffer

enum { MAPNODE_TILE = 0, MAPNODE_LIGHT = 1, MAPNODE_STATIC_LIGHT = 2 };   // MapNode.kind

// tile_cache.c
CachedTile* __cdecl TileCache_Get(s32 x, s32 z, s32 useExisting);
CachedTile* __cdecl TileCache_GetOutside(s32 x, s32 z);
void __cdecl TileCache_Touch(CachedTile* t, f32 use);

// tile_light.c
u32 __cdecl TileNorm_Reclaim(void);
void __cdecl TileNorm_Corners(CachedTile* t, WorldMap* map);
void __cdecl TileNorm_Middles(CachedTile* t, WorldMap* map);
void __cdecl TileNorm_Rest(CachedTile* t, WorldMap* map);
void __cdecl TileLight_Bake(CachedTile* t);
s32 __cdecl TileLight_AddToMap(TileLightRec* light, s32 add);
void __cdecl TileLight_UpdateCopy(CachedTile* t);
void __cdecl TileLight_UpdateTile(CachedTile* t);

// world_water.c
u32* __cdecl Water_TileLevel(void* tile);
