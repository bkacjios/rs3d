// world.c, third part (0x004d72e8..0x004d8947): loading the level map.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "tile_local.h"
#if defined(RE_MODERN_RENDERER) && defined(RE_ENHANCEMENTS)
#include "bgfx_glue/modern.h"
#endif
#ifdef RE_EDITOR
#include "editor/editor.h"
#endif

RE_FUNC(0x0059E470, int, __cdecl, wl_sprintf, (char* out, const char* fmt, ...));
RE_FUNC(0x0059E410, void*, __cdecl, wl_memset, (void* dst, int c, u32 n));
RE_FUNC(0x005873F0, u32, __stdcall, wl_GetResourceLength, (int group, const char* name));
RE_FUNC(0x00586E60, int, __stdcall, wl_LoadResource, (u32 thread, u16* asyncStatus, int group, const char* name, u16 flags));
RE_FUNC(0x00587500, u8, __stdcall, wl_GetData, (u32 thread, u16* asyncStatus, int slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x005872D0, u8, __stdcall, wl_UnloadResource, (u32 thread, int slot));
RE_FUNC(0x0046CB62, u32, __cdecl, wl_LevelConst2000, (void));
RE_FUNC(0x0046CA04, void, __cdecl, wl_LevelGetFogColor, (u8* rgb));
RE_FUNC(0x0056EA70, u8, __fastcall, wl_SetBorderColor, (u8 r, u8 g, u8 b));
RE_FUNC(0x0056EA60, u8, __fastcall, wl_EnableFog, (u8 on));
RE_FUNC(0x00414850, u16, __cdecl, wl_GlowLoadTexture, (char* name));
RE_FUNC(0x004CAB56, void, __cdecl, wl_L3dLoad, (const char* level));
RE_FUNC(0x004D99BC, void, __cdecl, wl_InitTexAnims, (u32 start));      // World_InitTexAnims

#define WORLD_C "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c"

#define g_LevelResGroup  RE_GLOBAL(0x007051F0, s32)
#define g_GameThreadId   RE_GLOBAL(0x00704FF0, u32)
#define g_WorldName      RE_ARRAY(0x00703F60, char)         // "level/lv_0" ...
#define g_WorldVar703dc4 RE_GLOBAL(0x00703DC4, f32)         // 5.0 [I]
#define g_WorldDistNear  RE_GLOBAL(0x00650744, f32)         // World_UpdateLod (world_pc.c)
#define g_WorldDistFar   RE_GLOBAL(0x00650748, f32)
#define g_WorldLodHighY  RE_GLOBAL(0x006507F0, f32)
#define g_WorldLodLowY   RE_GLOBAL(0x0065074C, f32)
#define g_WorldDetailDefault ((const f32*)RE_ADDR(0x006026F8))
#define g_WorldLightObj  RE_ARRAY(0x00704000, f32)          // [3] rgb 0..1 [I]

// HalLight with the colour written here; the array is viewport 0's light list.
typedef struct WorldLight {
    struct WorldLight*next;    // +0x00
    struct WorldLight*prev;    // +0x04
    u8      type;           // +0x08 1 directional, 0 ambient [I]
    u8      unk_09[0x0f];
    HalVec3 dir;            // +0x18
    f32     color[3];       // +0x24
    u8      unk_30[0x28];
} WorldLight;
_Static_assert(sizeof(void*) != 4 || (sizeof(WorldLight) == 0x58), "WorldLight");
RE_VAR(0x00703DE0, WorldLight[4], g_WorldLights);  // [4]
RE_VAR_DEF(0x00703DE0, 0x160, WorldLight[4], g_WorldLights);

static void* World_LoadResource(const char* name, u32* size)
{
    *size = wl_GetResourceLength(g_LevelResGroup, name);
    return gsys_malloc(*size, 0);
}

static void World_ReadResource(const char* name, u32 size, void* dest)
{
    int slot = wl_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, name, 0);
    wl_GetData(g_GameThreadId, NULL, slot, 0, size, dest);
    wl_UnloadResource(g_GameThreadId, slot);
}

static void World_LinkLight(s32 i)
{
    g_WorldLights[i].next = NULL;
    if (i == 0) {
        g_WorldLights[i].prev = NULL;
    } else {
        g_WorldLights[i].prev = &g_WorldLights[i - 1];
        g_WorldLights[i - 1].next = &g_WorldLights[i];
    }
}

static void Light_Negate(TileLightRec* l)
{
    l->color[0] = -l->color[0];
    l->color[1] = -l->color[1];
    l->color[2] = -l->color[2];
}

static inline s32 iabs(s32 v) { return v < 0 ? -v : v; }

// 0x004d7dd9: loads the level's map "<level>/hmp" and tile codes "<name>_TEX", creates the terrain
// materials ("<name>_TEXT") and sets up the sun (only the first one), the static lights and, with
// tilesOnly == 0, viewport 0's lights. Tiles that are nearly flat are marked (record flag 1) and
// so are their map cells (0x8000). Returns 1.
s32 __cdecl World_Load(s32 tilesOnly, const char* level, const char* name)
{
    char path[0x24];
    u32 size;
    wl_sprintf(path, "%s/hmp", level);
    g_MapFile = World_LoadResource(path, &size);
    if (g_MapFile == NULL)
        Assert_Fail("world_map != NULL", WORLD_C, 0x634);
    World_ReadResource(path, size, g_MapFile);
    MapFile* file = g_MapFile;
    if (RECORD_POINTERS) {
        file->recsOfs += (s32)(intptr_t)file;
        file->lightsOfs += (s32)(intptr_t)file;
    }

    WorldMap* map = &g_WorldMap;
    map->tiles = file->tiles;
    map->recs = MapFile_Recs(file);
    s32 numRecs = file->numRecs;
    for (s32 i = 0; i < numRecs; i++) {
        TileRec* r = &map->recs[i];
        s32 rough = 0;
        for (s32 z = 1; z < 4; z++) {
            for (s32 x = 1; x < 4; x++) {
                const s8* h = &r->h[z * 5 + x];
                rough += iabs(h[0] - h[-1]) + iabs(h[0] - h[1]) + iabs(h[0] - h[-5]) + iabs(h[0] - h[5]);
            }
        }
        if (rough < 20)
            r->flags |= TILERECF_SMOOTH;
    }

    map->boxMinX = file->minX;
    map->boxMaxX = (f32)((long double)file->width * 2.0f + map->boxMinX);
    map->boxMinZ = file->minZ;
    map->boxMaxZ = (f32)((long double)file->height * 2.0f + map->boxMinZ);
    map->boxSizeX = (f32)file->width * 2.0f;
    map->boxSizeZ = (f32)file->height * 2.0f;
    map->width = file->width;
    map->height = file->height;
    map->heightScale = file->heightScale * 256.0f;
    map->origin.x = map->boxMinX;
    map->origin.y = file->heightBase;
    map->origin.z = map->boxMinZ;
    map->cells = gsys_malloc((map->width * map->height) << 1, 0);
    if (map->cells == NULL)
        Assert_Fail("world_hmap.omap != NULL", WORLD_C, 0x6e0);
    s32 numCells = map->width * map->height;
    for (s32 i = 0; i < numCells; i++)
        map->cells[i] = 0xffff;
    for (s32 i = 0; i < numCells; i++) {
        if (map->recs[map->tiles[i] & 0x1fff].flags & TILERECF_SMOOTH)
            map->tiles[i] |= 0x8000;
    }

    wl_sprintf(path, "%s_TEX", name);
    map->codes = World_LoadResource(path, &size);
    if (map->codes == NULL)
        Assert_Fail("world_hmap.tcache != NULL", WORLD_C, 0x6f4);
    World_ReadResource(path, size, map->codes);
    for (s32 i = 0; i < file->numCodes; i++)
        map->codes[i * 2 + 1] = 0xffff;
    wl_InitTexAnims(file->numCodes);
    wl_sprintf(path, "%s_TEXT", name);
    WorldPc_LoadTextures(map, file->numCodes, path);

    // Pass 0: the sun, and counts the map nodes of the static lights; pass 1 adds them.
    MapLights* lights = MapFile_Lights(file);
    s32 numSuns = 0;
    s32 numNodes = 0;
    for (s32 pass = 0; pass < 2; pass++) {
        for (s32 i = 0; i < lights->count; i++) {
            TileLightRec* l = &lights->recs[i];
            if (l->type == 0) {
                if (l->unk_0f != 0 && 0)
                    continue;       // constant false in the original
                if (numSuns >= 1 || pass != 0)
                    continue;
                hal_VecNormalize(&l->pos);
                if (l->negative)
                    Light_Negate(l);
                if (tilesOnly == 0) {
                    WorldLight* w = &g_WorldLights[numSuns];
                    World_LinkLight(numSuns);
                    w->type = 1;
                    w->dir = l->pos;
                    HalVec3 c;      // quirk: the colour is normalised as a vector
                    c.x = l->color[0] / 255.0f;
                    c.y = l->color[1] / 255.0f;
                    c.z = l->color[2] / 255.0f;
                    hal_VecNormalize(&c);
                    w->color[0] = c.x;
                    w->color[1] = c.y;
                    w->color[2] = c.z;
                }
                map->sun[numSuns] = l;
                numSuns++;
            } else if (l->type == 1) {
                if (l->negative && pass == 1)
                    Light_Negate(l);
                if (pass == 0)
                    numNodes += TileLight_AddToMap(l, 0);
                else
                    TileLight_AddToMap(l, 1);
            }
        }
        if (pass == 0) {
            World_InitMapNodes(numNodes + g_WorldMaxTiles + wl_LevelConst2000());
#if defined(RE_MODERN_RENDERER) && defined(RE_ENHANCEMENTS)
            if (numNodes + g_WorldMaxTiles + wl_LevelConst2000() > 0x7fff)   // node numbers have 15 bits
                re_Log("far view: %d map nodes, more than there are numbers for\n",
                       (int)(numNodes + g_WorldMaxTiles + wl_LevelConst2000()));
#endif
            if (numNodes == 0)
                break;
        }
    }
    if (numSuns < 4)
        map->sun[numSuns] = NULL;

    for (s32 k = 0; k < 3; k++) {
        map->ambient[k] = (f32)lights->ambient[k];
        g_WorldLightObj[k] = (f32)lights->ambientObj[k] / 255.0f;
    }
    if (tilesOnly == 0) {
        if (numSuns < 4) {
            WorldLight* w = &g_WorldLights[numSuns];
            World_LinkLight(numSuns);
            w->type = 0;
            w->color[0] = 0.5f;
            w->color[1] = 0.5f;
            w->color[2] = 0.5f;
            numSuns++;
        }
        if (numSuns > 0)
            g_Viewports[0].view.hal.lights = (HalLight*)g_WorldLights;
    }
    return 1;
}
RE_HOOK(0x004D7DD9, World_Load);

// ---------------------------------------------------------------------------------------------

// a + (b - a) * num / den, truncated like the original's integer division.
static inline s8 Lerp(s32 a, s32 b, s32 num, s32 den)
{
    return (s8)(a + (b - a) * num / den);
}

// The points between h[from] and h[from + 4 * step] on the straight line.
static void Tile_StraightenEdge(s8* h, s32 from, s32 step)
{
    s32 a = h[from];
    s32 b = h[from + 4 * step];
    for (s32 i = 1; i < 4; i++)
        h[from + i * step] = Lerp(a, b, i, 4);
}

// The same with the middle point kept.
static void Tile_StraightenHalves(s8* h, s32 from, s32 step)
{
    h[from + step] = Lerp(h[from], h[from + 2 * step], 1, 2);
    h[from + 3 * step] = Lerp(h[from + 2 * step], h[from + 4 * step], 1, 2);
}

// 0x004d72e8 (was World_LoadCodes; "codes" = one byte per record): moves the samples of the tiles
// that are always drawn with less detail (record flag 1: corners only, 2: every second sample)
// onto the coarse surface, so that World_GetHeight agrees with what is drawn. The inner samples
// always; an edge only if every cell using the record has a neighbour there that is as coarse.
// Quirk: the last test (below, flag 1) clears bit 0x80 instead of 8, so the bottom edge of a
// corners-only tile is always straightened.
void __cdecl World_FlattenTiles(void)
{
    WorldMap* map = &g_WorldMap;
    u8* codes = gsys_malloc(g_MapFile->numRecs, 0);
    if (codes == NULL)
        Assert_Fail("codes != NULL", WORLD_C, 0x844);
    wl_memset(codes, 0xff, g_MapFile->numRecs);
    // Bits 1, 2, 4, 8: left, right, upper, lower neighbour has 0x8000; 0x10..0x80: 0x8000 or 0x4000.
    const u16* cell = map->tiles;
    s32 width = map->width;
    s32 height = map->height;
    for (s32 z = 0; z < height; z++) {
        for (s32 x = 0; x < width; x++, cell++) {
            u8 c = codes[*cell & 0x1fff];
            if (x > 0) {
                if ((cell[-1] & 0xc000) == 0)
                    c &= (u8)~0x10;
                if ((cell[-1] & 0x8000) == 0)
                    c &= (u8)~0x01;
            }
            if (x < width - 1) {
                if ((cell[1] & 0xc000) == 0)
                    c &= (u8)~0x20;
                if ((cell[1] & 0x8000) == 0)
                    c &= (u8)~0x02;
            }
            if (z > 0) {
                if ((cell[-width] & 0xc000) == 0)
                    c &= (u8)~0x40;
                if ((cell[-width] & 0x8000) == 0)
                    c &= (u8)~0x04;
            }
            if (z < height - 1) {
                if ((cell[width] & 0xc000) == 0)
                    c &= (u8)~0x80;
                if ((cell[width] & 0x8000) == 0)
                    c &= (u8)~0x80;
            }
            codes[*cell & 0x1fff] = c;
        }
    }

    s32 numRecs = g_MapFile->numRecs;
    for (s32 i = 0; i < numRecs; i++) {
        u8 flags = map->recs[i].flags;
        s8* h = map->recs[i].h;
        u8 c = codes[i];
        if (flags & (TILERECF_WATER | TILERECF_SHORE))
            continue;
        if (flags & 2) {
            if (c & 0x40)
                Tile_StraightenHalves(h, 0, 1);
            if (c & 0x10)
                Tile_StraightenHalves(h, 0, 5);
            if (c & 0x20)
                Tile_StraightenHalves(h, 4, 5);
            if (c & 0x80)
                Tile_StraightenHalves(h, 20, 1);
            h[6] = Lerp(h[0], h[12], 1, 2);
            h[7] = Lerp(h[2], h[12], 1, 2);
            h[8] = Lerp(h[2], h[14], 1, 2);
            h[11] = Lerp(h[10], h[12], 1, 2);
            h[13] = Lerp(h[12], h[14], 1, 2);
            h[16] = Lerp(h[10], h[22], 1, 2);
            h[17] = Lerp(h[12], h[22], 1, 2);
            h[18] = Lerp(h[12], h[24], 1, 2);
        } else if (flags & TILERECF_SMOOTH) {
            if (c & 0x04)
                Tile_StraightenEdge(h, 0, 1);
            if (c & 0x02)
                Tile_StraightenEdge(h, 4, 5);
            if (c & 0x01)
                Tile_StraightenEdge(h, 0, 5);
            if (c & 0x08)
                Tile_StraightenEdge(h, 20, 1);
            Tile_StraightenEdge(h, 0, 6);       // the diagonal
            // Rows between the diagonal and the straight right and left edges.
            s32 right = h[4] + (h[24] - h[4]) / 4;
            h[7] = Lerp(h[6], right, 1, 3);
            h[8] = Lerp(h[6], right, 2, 3);
            right = h[4] + (h[24] - h[4]) / 2;
            h[13] = Lerp(h[12], right, 1, 2);
            s32 left = h[0] + (h[20] - h[0]) * 3 / 4;
            h[16] = Lerp(left, h[18], 1, 3);
            h[17] = Lerp(left, h[18], 2, 3);
            left = h[0] + (h[20] - h[0]) / 2;
            h[11] = Lerp(left, h[12], 1, 2);
        }
    }
    gsys_free(codes);
}
RE_HOOK(0x004D72E8, World_FlattenTiles);

// 0x004d7be6: the level's terrain: tile cache and lists for maxTiles tiles, map, actors, water,
// the canopy reflection map, fog and view distances.
void __cdecl World_Init(s32 maxTiles)
{
#if defined(RE_MODERN_RENDERER) && defined(RE_ENHANCEMENTS) && defined(RE_EDITOR)
    if (maxTiles < FAR_VIEW_TILES && editor_Enabled())
        maxTiles = FAR_VIEW_TILES;          // the editor's Far view (world_pc.c); as many as the cache's u16 numbers allow
#endif
    g_WorldMaxTiles = (u16)maxTiles;
    s32 levelChar = g_CurrentLevel < 10 ? g_CurrentLevel + '0' : g_CurrentLevel + ('a' - 10);
    wl_sprintf(g_WorldName, "level/lv_%c", levelChar);
    g_MapFile = NULL;
    if (g_CurrentLevel != 10) {
        TileCache_Init(maxTiles);
        g_SortedPool = gsys_malloc(maxTiles * VISIBLE_TILE_SIZE, 0);
        if (g_SortedPool == NULL)
            Assert_Fail("sorted_pool != NULL", WORLD_C, 0x8ea);
    }
    World_Load(0, g_WorldName, g_WorldName);
    wl_L3dLoad(g_WorldName);
    char name[0x28];
    wl_sprintf(name, "%s/ref_TM", g_WorldName);
    wl_GlowLoadTexture(name);
    Water_Init(&g_WorldMap, g_MapFile->numRecs);
    g_WorldFogBase = 0.9f;
    if (g_CurrentLevel == 2)
        g_WorldFogBase = 0.3f;
    g_WorldVar703dc4 = 5.0f;
    wl_LevelGetFogColor(g_WorldFogColor);
    wl_SetBorderColor(g_WorldFogColor[0], g_WorldFogColor[1], g_WorldFogColor[2]);
    wl_EnableFog(1);
    g_WorldDistNear = 16.0f;
    g_WorldDistFar = 24.0f;
    g_WorldViewDist = g_WorldDistNear;
    g_WorldLodHighY = g_CurrentLevel == 12 ? -2.0f : 2.0f;
    g_WorldLodLowY = g_CurrentLevel == 12 ? -20.0f : -8.0f;
    g_ViewScale = 1.0f;
    g_WorldDetailTab = g_WorldDetailDefault;
    if (g_InFrontend == 0 && g_CurrentLevel != 17)
        World_FlattenTiles();
    g_GameFlags704fe8 = 0;
    g_HudFlags = 0;
}
RE_HOOK(0x004D7BE6, World_Init);
