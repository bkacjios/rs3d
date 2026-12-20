// Player record getters at the end of the funcmap's world_water.c (0x004d9d30..0x004d9d92).
// g_Players (0x00704d40, 0x2a0 bytes each) holds the player's CraftVars at +4 (Player_Craft in
// craft_fn.h).
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
// Other files reach these through RE_FUNC bindings by address (craft_fn.h, weapons.h, ...), so
// this file includes only the record types: a TU must not see a binding and the definition.
#include "re/hook.h"
#include "craft/craft.h"
#include "tile_local.h"

#define g_PlayerBase(p) ((u8*)RE_ADDR(0x00704D40) + (p) * 0x2A0)
#define PlayerCraft(p)  ((CraftVars*)(g_PlayerBase(p) + 4))
_Static_assert(__builtin_offsetof(CraftVars, zones) == 0x34, "CraftVars.zones");
_Static_assert(__builtin_offsetof(CraftVars, craftSel) == 0x290, "CraftVars.craftSel");

// 0x004d9d30: the craft's position and orientation (CraftVars.body.frame).
ObjFrame* __cdecl Player_GetFrame(s32 player)
{
    return &PlayerCraft(player)->body.frame;
}
RE_HOOK(0x004D9D30, Player_GetFrame);

// 0x004d9d43: the same as Player_GetFrame.
ObjFrame* __cdecl Player_GetFrame2(s32 player)
{
    return &PlayerCraft(player)->body.frame;
}
RE_HOOK(0x004D9D43, Player_GetFrame2);

// 0x004d9d56: the player's craft type 0..8 (CraftVars.craftSel).
u32 __cdecl Player_GetCraftType(s32 player)
{
    return PlayerCraft(player)->craftSel;
}
RE_HOOK(0x004D9D56, Player_GetCraftType);

// 0x004d9d6a: the trigger zones the craft is in (CraftVars.zones, 0xffff-terminated).
u16* __cdecl Player_GetZoneList(s32 player)
{
    return PlayerCraft(player)->zones;
}
RE_HOOK(0x004D9D6A, Player_GetZoneList);

// 0x004d9d7d: the craft's object id (PlayerState +2, just before the CraftVars).
u16 __cdecl Player_GetObjId(s32 player)
{
    return *(u16*)(g_PlayerBase(player) + 2);
}
RE_HOOK(0x004D9D7D, Player_GetObjId);

// ---------------------------------------------------------------------------------------------
// Animated terrain textures (0x004d99bc..0x004d9ceb). An animation record in the tile code table
// (u16 pairs at map +0xc, g_WorldCodes) is three pairs of header, u16 [0] = the animated tile
// code, [2] = frame count n, [4] = rate (frames per second, 0 = 2, at most 8), then n frame pairs
// (texture number, material id). The animated code's pair gets 0x8000 | index of the current
// frame's pair; bit 14 of it (set elsewhere) asks for an update.

#define g_WorldCodes     (g_WorldMap.codes)
#define g_TexAnimCount   RE_GLOBAL(0x00652EC8, s32)
#define g_TexAnimOrder   RE_ARRAY(0x00652E60, u8)       // [16] update order (indices into g_TexAnims)

typedef struct TexAnim {
    u16* rec;               // +0x00 header in g_WorldCodes
    u16  first;             // +0x04 pair index of frame 0
    u16  count;             // +0x06 frames
    u16  code;              // +0x08 the animated tile code
    u16  pad_0a;
    f32  phase;             // +0x0c frames elapsed
    f32  rate;              // +0x10 frames per second
} TexAnim;
_Static_assert(sizeof(TexAnim) == 0x14, "TexAnim");
#define g_TexAnims       RE_ARRAY(0x00652908, TexAnim)  // [16]

// 0x004d99bc (was WorldPc_ResetTextures): the PC build jumps straight to the end after clearing
// the count (0x4d99d3), so no terrain texture animates: World_GetTexAnim finds nothing and
// World_UpdateTexAnims does nothing. The original is one function: the body behind the jump
// is kept here as it is, after the goto (the compiler drops it; the hook only replaces the first
// bytes anyway). It reads up to 16 animation records starting at pair index `start` (map header
// +0x1a, after the tile codes) until a code of 0xffff. Phases start 1/15 frame apart.
void __cdecl World_InitTexAnims(u32 start)
{
    g_TexAnimCount = 0;
    goto done;

    {
        f32 phase = 0.0f;
        s32 i;
        for (i = 0; i < 0x10; i++)
            g_TexAnimOrder[i] = (u8)i;
        u32 frame = start + 3;
        u16* rec = g_WorldCodes + start * 2;
        for (i = 0; i < 0x10 && rec[0] != 0xffff; i++) {
            TexAnim* a = &g_TexAnims[i];
            a->rec = rec;
            a->phase = phase;
            f32 rate = rec[4] > 0 ? (f32)rec[4] : 2.0f;
            a->rate = rate;
            if (rate > 8.0f)
                a->rate = 8.0f;
            a->first = (u16)frame;
            a->count = rec[2];
            a->code = rec[0];
            g_WorldCodes[rec[0] * 2] = (u16)(frame | 0x8000);
            s32 n;
            for (n = 0; n < rec[2]; n++)
                rec[6 + n * 2 + 1] = 0xffff;
            frame = frame + n + 3;
            rec = rec + 6 + n * 2;
            phase = phase + 0.06666667f;
        }
        g_TexAnimCount = i;
    }
done:;
}
RE_HOOK(0x004D99BC, World_InitTexAnims);

// 0x004d9b71 (was Water_Animate): per frame after drawing. Advances every animation; at most 4
// whose code asks for an update (bit 14) and shows another frame are switched to the new frame
// (which clears bit 14) and move to the end of the update order. As in the original, a later
// move uses the order position recorded before the earlier moves shifted it.
void __cdecl World_UpdateTexAnims(f32 dt)
{
    u8 changed[4];
    s32 nChanged = 0;
    for (s32 i = 0; i < g_TexAnimCount; i++) {
        TexAnim* a = &g_TexAnims[g_TexAnimOrder[i]];
        a->phase = a->rate * dt + a->phase;
        u16 frame = (u16)(((s32)a->phase % (s32)a->count + a->first) | 0x8000);
        u16* code = &g_WorldCodes[a->code * 2];
        if (nChanged < 4 && (*code & 0x4000) && (*code & 0xbfff) != frame) {
            changed[nChanged++] = (u8)i;
            *code = frame;
        }
    }
    for (s32 k = 0; k < nChanged; k++) {
        u8 moved = g_TexAnimOrder[changed[k]];
        s32 j;
        for (j = changed[k]; j < g_TexAnimCount - 1; j++)
            g_TexAnimOrder[j] = g_TexAnimOrder[j + 1];
        g_TexAnimOrder[j] = moved;
    }
}
RE_HOOK(0x004D9B71, World_UpdateTexAnims);

// 0x004d9ceb (was WorldPc_GetTexture): frame count of animation i (0 past the last) and its
// frame pairs in *frames. Returns a zero-extended u16 in eax (WorldPc_LoadTextures tests eax).
u32 __cdecl World_GetTexAnim(s32 i, u16** frames)
{
    if (i < 0 || i >= g_TexAnimCount)
        return 0;
    *frames = g_TexAnims[i].rec + 6;
    return g_TexAnims[i].count;
}
RE_HOOK(0x004D9CEB, World_GetTexAnim);

// ---------------------------------------------------------------------------------------------
// Water tiles (0x004d9713..0x004d99bb). A tile whose code has flag 0x40 is all water and takes
// everything from one of four template tiles chosen by the parity of its map cell; otherwise only
// the samples at or above g_WaterSampleLevel are replaced by the animated water surface.

#define g_TileMap          RE_GLOBAL(0x00703FA0, u16*)
#define g_TileRecords      RE_GLOBAL(0x00703FA4, u8*)    // 0x1e-byte records, 25 s8 samples at +5
#define g_MapWidth         RE_GLOBAL(0x00703FD8, u16)
#define g_WaterSampleLevel RE_GLOBAL(0x00703DC0, s32)
#define g_WaterTiles       RE_ARRAY(0x00652A50, u8)      // 4 template CachedTiles (0xb8 bytes)
#define g_WaterFrame       RE_GLOBAL(0x00652D3C, u8)     // current water animation frame
#define g_WaterHeights     RE_ARRAY(0x00652D4D, s8)      // [frame][parity][0x1e] samples
#define g_WaterBufs        RE_ARRAY(0x00652E58, s8*)     // [frame] per-frame sample buffers
#define g_WaterBufUsed     RE_GLOBAL(0x00652D38, s32)    // 25-byte blocks used this frame
#define g_WaterBufMax      RE_GLOBAL(0x00652ECC, s32)    // most blocks ever used
#ifdef RE_FIXES
static s32 s_waterBufBlocks;                              // blocks in each of g_WaterBufs (Water_Init)
#endif

// Fields of a CachedTile (tile_cache.c) used here.
#define TILE_HEIGHTS(t)    (*(u16*)((u8*)(t) + 0x0a))   // five u16 at +0x0a..+0x13
#define TILE_FLAGS(t)      (*(u16*)((u8*)(t) + 0x14))   // 0x40 all water
#define TILE_X(t)          (*(s16*)((u8*)(t) + 0x18))
#define TILE_Z(t)          (*(s16*)((u8*)(t) + 0x1a))
#define TILE_SAMPLES(t)    (*(s8**)((u8*)(t) + 0x44))   // 25 height samples
#define TILE_VERTS(t)      ((u32*)((u8*)(t) + 0x54))     // 25 vertex dwords

static inline s32 Water_Parity(void* tile) { return (TILE_X(tile) & 1) + (TILE_Z(tile) & 1) * 2; }
static inline const s8* Water_TileSamples(void* tile)
{
    return (const s8*)g_TileRecords + (g_TileMap[TILE_X(tile) + TILE_Z(tile) * g_MapWidth] & 0x1fff) * 0x1e + 5;
}

// 0x004d9713: points the tile's samples at this frame's water heights.
void __cdecl Water_DrawTile(void* tile)
{
    if (TILE_FLAGS(tile) & 0x40) {
        s32 par = Water_Parity(tile);
        TILE_SAMPLES(tile) = &g_WaterHeights[g_WaterFrame * 0x78 + par * 0x1e];
        const u8* tmpl = &g_WaterTiles[par * 0xb8];
        u16* dst = &TILE_HEIGHTS(tile);
        for (s32 i = 0; i < 5; i++)
            dst[i] = ((const u16*)(tmpl + 0x0a))[i];
        return;
    }
#ifdef RE_FIXES
    // The buffers hold one block per shore cell of the map, but the off-map copies of edge tiles and a second view take
    // blocks too, and nothing checked the end. Past it the tile gets a spare block (shared: its waves may be off).
    static s8 s_spare[2][5 * 5];
    s8* out = g_WaterBufUsed < s_waterBufBlocks ? g_WaterBufs[g_WaterFrame] + g_WaterBufUsed * 5 * 5
                                                : s_spare[g_WaterFrame & 1];
#else
    s8* out = g_WaterBufs[g_WaterFrame] + g_WaterBufUsed * 5 * 5;
#endif
    const s8* ground = Water_TileSamples(tile);
    const s8* water = &g_WaterHeights[g_WaterFrame * 0x78 + Water_Parity(tile) * 0x1e];
    for (s32 i = 0; i < 0x19; i++)
        out[i] = ground[i] >= g_WaterSampleLevel ? water[i] : ground[i];
    TILE_SAMPLES(tile) = out;
    g_WaterBufUsed++;
    if (g_WaterBufUsed > g_WaterBufMax)
        g_WaterBufMax = g_WaterBufUsed;
}
RE_HOOK(0x004D9713, Water_DrawTile);

// 0x004d98ed: the tile's vertex dwords with the water ones replaced (all water: the template's
// own). Quirk kept: afterwards the top byte of vertex 0 is set to 1.
u32* __cdecl Water_TileLevel(void* tile)
{
    u32* tmpl = TILE_VERTS(&g_WaterTiles[Water_Parity(tile) * 0xb8]);
    if (TILE_FLAGS(tile) & 0x40)
        return tmpl;
    const s8* ground = Water_TileSamples(tile);
    for (s32 i = 0; i < 0x19; i++) {
        if (ground[i] >= g_WaterSampleLevel)
            TILE_VERTS(tile)[i] = tmpl[i];
    }
    *((u8*)tile + 0x57) = 1;
    return TILE_VERTS(tile);
}
RE_HOOK(0x004D98ED, Water_TileLevel);

#define g_WaterOn      RE_GLOBAL(0x00652D34, u8)           // the map has water
#define g_WaterAmp     RE_GLOBAL(0x00652A48, f32)          // wave height in sample steps
#define g_WaterAmpY    RE_GLOBAL(0x00703DC8, f32)          // the same in world units [I]
#define g_WaterPhaseX  RE_GLOBAL(0x00652D30, f32)
#define g_WaterPhaseZ  RE_GLOBAL(0x00652A4C, f32)
#define g_WaterRateX   RE_GLOBAL(0x00652D40, f32)          // in half turns per second
#define g_WaterRateZ   RE_GLOBAL(0x00652D44, f32)
#define g_WaterRecs    RE_ARRAY(0x00652D48, TileRec)       // [2 frames][4 parities]
#define g_WaterSines   RE_ARRAY(0x00652E38, f32)           // [8]
#define g_WaterMap     RE_GLOBAL(0x00652E70, WorldMap)     // 4x4 cells around the template tiles
#define g_WaterMapTiles RE_ARRAY(0x006528E8, u16)          // [16]
#define g_WaterTemplates RE_ARRAY(0x00652A50, CachedTile)  // [4], the same as g_WaterTiles

RE_FUNC(0x004CBA48, s32*, __cdecl, ww_ActorFind, (const char* name));
RE_FUNC(0x0059E334, double, __cdecl, ww_sin, (double x));

// 0x004d8e50 (was World_LoadHeightmap): water from the player start actor: +0x60 depth of the
// water line below sample 127 (0 no water), +0x64 wave height, +0x68/+0x6c wave speeds. Marks the
// records at (8) or partly at (0x10) the water line and their map cells (0x2000, area marks
// cleared), and sets up the 4 template tiles and the map they are lit with.
void __cdecl Water_Init(WorldMap* map, s32 numRecs)
{
    g_WaterOn = 0;
    s32* start = ww_ActorFind("player_StartPosition");
    if (start == NULL || start[0x60 / 4] == 0)
        return;
    s32 level = 127 - start[0x60 / 4];
    g_WaterSampleLevel = level;
    g_WaterAmp = (f32)start[0x64 / 4];
    g_WaterAmpY = g_WaterAmp * map->heightScale / 256.0f;
    g_WaterRateX = *(f32*)&start[0x68 / 4];
    g_WaterRateZ = *(f32*)&start[0x6c / 4];
    for (s32 i = 0; i < numRecs; i++) {
        TileRec* r = &map->recs[i];
        if (r->minH >= level) {
            r->flags |= 8;
            r->minH = (s8)(s32)((f32)level - g_WaterAmp);
            r->maxH = (s8)(s32)((f32)level + g_WaterAmp);
            g_WaterOn = 1;
        } else if (r->maxH >= level) {
            r->flags |= 0x10;
            r->maxH = (s8)(s32)((f32)level + g_WaterAmp);
            g_WaterOn = 1;
        }
    }

    s32 shore = 0;
    for (s32 i = 0; i < map->width * map->height; i++) {
        u8 flags = map->recs[map->tiles[i] & 0x1fff].flags;
        if (flags & 0x18) {
            map->tiles[i] = (map->tiles[i] | 0x2000) & 0x3fff;
            // The tile number is unchanged: 0x2000 is above it.
            if (flags & 0x10)
                shore++;
        }
    }
#ifdef RE_FIXES
    s_waterBufBlocks = shore;
#endif
    if (shore > 0) {
        g_WaterBufs[0] = gsys_malloc(shore * 25, 0);
        if (g_WaterBufs[0] == NULL)
            Assert_Fail("hmap_buffer_t[0] != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world_water.c", 0x9f);
        g_WaterBufs[1] = gsys_malloc(shore * 25, 0);
        if (g_WaterBufs[1] == NULL)
            Assert_Fail("hmap_buffer_t[1] != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world_water.c", 0xa1);
    }

    g_WaterMap = *map;
    g_WaterMap.tiles = g_WaterMapTiles;
    g_WaterMap.width = 4;
    g_WaterMap.height = 4;
    g_WaterMap.recs = g_WaterRecs;
    g_WaterMap.cells = NULL;
    for (s32 i = 0; i < 4; i++) {
        CachedTile* t = &g_WaterTemplates[i];
        t->x = (s16)(i % 2 + 1);
        t->z = (s16)(i / 2 + 1);
        t->patch.lod = 0;
        for (s32 k = 0; k < 5; k++)
            t->norm[k] = 0;
        t->flags = 0;
        t->mapNode = 0xffff;
    }
    for (s32 z = 0; z < 4; z++) {
        for (s32 x = 0; x < 4; x++)
            g_WaterMapTiles[z * 4 + x] = (u16)((x + 1) % 2 + (z + 1) % 2 * 2);
    }
    g_WaterPhaseZ = 0.0f;
    g_WaterPhaseX = 0.0f;
    g_WaterFrame = 0;
    g_WaterBufUsed = 0;
}
RE_HOOK(0x004D8E50, Water_Init);

static inline s8 Water_Height(s32 i, f32 wave)
{
    return (s8)(s32)((long double)g_WaterSines[i] * wave + g_WaterSampleLevel);
}

// Two rows of water tiles make one wave length (8 steps) along z, two columns one along x: fills
// the left and right tile from 5 phases starting at `phase`, which it returns advanced.
static f32 Water_FillPair(s8* left, s8* right, f32 start)
{
    volatile f32 phase = start;
    for (s32 row = 0; row < 5; row++) {
        volatile f32 wave = ww_sin((double)phase) * (long double)g_WaterAmp;
        for (s32 i = 0; i < 4; i++) {
            left[i] = Water_Height(i, wave);
            right[i] = Water_Height(4 + i, wave);
        }
        right[4] = left[0];
        left[4] = right[0];
        left += 5;
        right += 5;
        phase = phase + 0.7853982f;
    }
    return phase;
}

// 0x004d92a3: moves the waves into the other frame's sample buffers and lights the 4 template
// tiles again.
void __cdecl Water_Update(f32 dt)
{
    if (g_WaterOn == 0)
        return;
    g_WaterBufUsed = 0;
    g_WaterFrame = g_WaterFrame == 0;
    volatile f32 phase = 3.1415927f * (long double)g_WaterRateX * dt + g_WaterPhaseX;
    g_WaterPhaseX = phase;
    volatile f32 phaseZ = 3.1415927f * (long double)g_WaterRateZ * dt + g_WaterPhaseZ;
    g_WaterPhaseZ = phaseZ;
    for (s32 i = 0; i < 8; i++) {
        g_WaterSines[i] = (f32)ww_sin((double)phase);
        phase = phase + 0.7853982f;
    }
    TileRec* recs = &g_WaterRecs[g_WaterFrame * 4];
    f32 next = Water_FillPair(recs[0].h, recs[1].h, phaseZ);
    Water_FillPair(recs[2].h, recs[3].h, next - 0.7853982f);    // the edge row is shared

    g_WaterMap.recs = recs;
    for (s32 i = 0; i < 4; i++) {
        CachedTile* t = &g_WaterTemplates[i];
        t->patch.heights = recs[i].h;
        TileNorm_Corners(t, &g_WaterMap);
        TileNorm_Middles(t, &g_WaterMap);
        TileNorm_Rest(t, &g_WaterMap);
        TileLight_Bake(t);
        t->baked[0][3] = 1;
    }
}
RE_HOOK(0x004D92A3, Water_Update);
