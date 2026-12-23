// Private to src/world: the level map, the cached terrain tiles and the lights on them.
#pragma once
#include "main/extern.h"
#include "main/camera.h"
#include "world_local.h"
#include "world_map.h"
#include "world/level_actors.h"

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
    HeightPatch patch;      // +0x20
    f32 midHeight;          // +0x50
    u8  baked[25][4];       // +0x54 sun and static lights; [0][3] = 1: changed
} CachedTile;
RE_CHECK_LAYOUT(sizeof(void*) != 4 || sizeof(CachedTile) == 0xb8, "CachedTile");
RE_CHECK_LAYOUT(sizeof(void*) != 4 || __builtin_offsetof(CachedTile, baked) == 0x54, "CachedTile.baked");

RE_VAR(0x00704034, CachedTile *, g_TilePool);  // cached_tiles_pool
#define g_TilePoolCount  RE_GLOBAL(0x0064C734, s32)
RE_VAR(0x00704024, HalVec3 *, g_CnormPool);  // cnorm_pool: blocks of 5 from index 1
RE_VAR(0x0070400C, u16 *, g_CnormFree);  // cnorm_free: stack of free blocks
#define g_CnormFreeCount RE_GLOBAL(0x0070402C, u16)
#define g_CnormCount     RE_GLOBAL(0x00704020, s32)
#define g_DynColorMax    RE_GLOBAL(0x00704010, s32)         // 25-vertex blocks per frame
RE_VAR(0x00704018, u8*[2], g_DynColorBufs);  // tile_dcol_bufs[2], alternate frames
#define g_DynColorFree   RE_GLOBAL(0x00704028, s32)         // blocks left this frame
RE_VAR(0x00704030, u8 *, g_DynColorBuf);  // this frame's buffer

enum { MAPNODE_TILE = 0, MAPNODE_LIGHT = 1, MAPNODE_STATIC_LIGHT = 2 };   // MapNode.kind

#define g_CurrentLevel   RE_GLOBAL(0x00704264, s32)         // 10 has no terrain
#ifdef RE_ENHANCEMENTS
#define GRID_PITCH 256      // the view pyramid of a wide screen covers more cells, and Far view more again (world_pc.c)
extern s16 g_SpanLeftWide[GRID_PITCH + 8], g_SpanRightWide[GRID_PITCH + 8];   // world_draw.c
#define g_SpanLeft  g_SpanLeftWide
#define g_SpanRight g_SpanRightWide
#else
#define GRID_PITCH 64
#define g_SpanLeft  RE_ARRAY(0x00650750, s16)               // World_ScanLeftEdge / RightEdge
#define g_SpanRight RE_ARRAY(0x006507F8, s16)
#endif
#define g_ViewScale      RE_GLOBAL(0x006507F4, f32)         // view distance factor (World_SetVar6507f4)
#define g_WorldMaxTiles  RE_GLOBAL(0x00650740, u16)         // visible tiles at most (World_Init)
enum { VISIBLE_TILE_SIZE = (3 * 4 + 4 * sizeof(void*) - 1) / sizeof(void*) * sizeof(void*) };     // sizeof(struct VisibleTile): world_draw.c
RE_VAR(0x00703F90, struct VisibleTile *, g_SortedPool);  // sorted_pool: g_WorldMaxTiles entries
RE_VAR(0x006508DC, const f32 *, g_WorldDetailTab);  // squared distances of the LOD ranges
#define g_WorldViewDist  RE_GLOBAL(0x00602710, f32)         // view distance in tiles
#define g_WorldFogColor  RE_ARRAY(0x00703F88, u8)           // rgb
#define g_WorldFogBase   RE_GLOBAL(0x00703F44, f32)         // fog start as a fraction of the far plane
#define g_InFrontend     RE_GLOBAL(0x007041CF, u8)          // set in the frontend (g_audioDataStatic)
#define g_HudFlags       RE_GLOBAL(0x0070512C, u32)
#define g_GameFlags704fe8 RE_GLOBAL(0x00704FE8, u32)
#define g_ViewCamera     (g_Viewports[0].camera)

// Level map resource "<level>/hmp"; the two offsets are references as in the actor file.
typedef struct MapFile {
    f32      minX;          // +0x00
    f32      heightBase;    // +0x04
    f32      minZ;          // +0x08
    u32      unk_0c;
    f32      heightScale;   // +0x10 per sample step
    u32      unk_14;
    u16      numRecs;       // +0x18
    u16      numCodes;      // +0x1a
    RecordRef recsOfs;      // +0x1c TileRec (MapFile_Recs)
    RecordRef lightsOfs;    // +0x20 MapLights (MapFile_Lights)
    u16      width, height; // +0x24
    u16      tiles[];       // +0x28 per cell: record number
} MapFile;
RE_VAR(0x00703F40, MapFile *, g_MapFile);  // the level map resource (world_load.c)
RE_CHECK_LAYOUT(__builtin_offsetof(MapFile, tiles) == 0x28, "MapFile");

typedef struct MapLights {
    s32      count;         // +0x00
    u8       ambient[4];    // +0x04 terrain
    u8       ambientObj[4]; // +0x08 [I]
    TileLightRec recs[];    // +0x0c
} MapLights;
static inline TileRec* MapFile_Recs(const MapFile* file) { return Record_At(file, file->recsOfs); }
static inline MapLights* MapFile_Lights(const MapFile* file) { return Record_At(file, file->lightsOfs); }

// tile_cache.c
void __cdecl TileCache_Init(s32 n);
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
void __cdecl Water_Init(WorldMap* map, s32 numRecs);
void __cdecl Water_DrawTile(void* tile);

// world.c, world_draw.c
void* __cdecl World_AgeTiles(void);
void __cdecl World_InitMapNodes(s32 n);
s32 __cdecl World_ScanLeftEdge(HalVec3* a, HalVec3* b, s32 idx);
s32 __cdecl World_ScanRightEdge(HalVec3* a, HalVec3* b, s32 idx);
HeightPatch* __cdecl World_Draw(HalVec3* centre, HeightPatch** nearList, f32 fovDeg);

// world_pc.c
void __cdecl World_UpdateLod(void* view);
void __cdecl WorldPc_LoadTextures(const WorldMap* map, u32 count, const char* name);
