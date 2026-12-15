// Terrain queries (0x004c8ba0..). The funcmap puts these in src/weapons/wpn_missile.c (medium
// confidence); they live here as src/world until the original file name is known.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "simulation/craft.h"
#include "simulation/extern.h"

// Level heightmap (set up by the level loader):
#define g_TileMap        RE_GLOBAL(0x00703FA0, u16*)   // tile index per map cell (& 0x1fff)
#define g_TileRecords    RE_GLOBAL(0x00703FA4, u8*)    // 0x1e-byte tile records
#define g_HeightScale    RE_GLOBAL(0x00703FB0, f32)    // height units per 256 sample steps
#define g_HeightBase     RE_GLOBAL(0x00703FB8, f32)
#define g_LevelBoxMinX   RE_GLOBAL(0x00703FC0, f32)
#define g_LevelBoxMaxX   RE_GLOBAL(0x00703FC4, f32)
#define g_LevelBoxMinZ   RE_GLOBAL(0x00703FCC, f32)
#define g_LevelBoxMaxZ   RE_GLOBAL(0x00703FD0, f32)
#define g_MapWidth       RE_GLOBAL(0x00703FD8, u16)    // map cells along x
#define g_MapHeight      RE_GLOBAL(0x00703FDA, u16)    // map cells along z
RE_FUNC(0x0059E274, double, __cdecl, crt_sqrt, (double x));

// Tile record: 5x5 signed height samples at +5 (row = z, 5 bytes per row); a map cell is 4x4
// quads of 0.5 units, so a tile spans 2 units.
static inline s32 Tile_Sample(const u8* rec, s32 sx, s32 sz)
{
    return (s8)rec[5 + sz * 5 + sx];
}

// Wraps a coordinate relative to the level box into the 2-unit tile period when it lies outside
// the box (as the original does: the upper test compares the relative value with the absolute
// box maximum), then splits it into map cell, quad (0..3) and the fraction inside the quad.
static inline void World_SplitCoord(f32 rel, f32 boxMax, s32* cell, s32* quad, f32* frac)
{
    if (rel < 0.0f || rel != rel) {
        rel = (rel - (f32)(s32)(rel / 2.0f) * 2.0f) + 2.0f;
    } else if (!(rel < boxMax)) {
        rel = rel - (f32)(s32)(rel / 2.0f) * 2.0f;
    }
    rel = rel / 0.5f;
    s32 n = (s32)rel;
    *frac = rel - (f32)n;
    *quad = n % 4;
    *cell = n / 4;
}

// 0x004c8ba0: ground height at (x, z) from the two triangles of the heightmap quad (split along
// the diagonal fx == fz). With `out`, also the contact point and the unit normal. Outside the
// map: height 0, normal (0, 1, 0). `cache` is not used.
f32 __cdecl World_GetHeight(f32 x, f32 z, void* cache, WorldHit* out)
{
    (void)cache;
    s32 cx, qx, cz, qz;
    f32 fx, fz;
    World_SplitCoord(x - g_LevelBoxMinX, g_LevelBoxMaxX, &cx, &qx, &fx);
    World_SplitCoord(z - g_LevelBoxMinZ, g_LevelBoxMaxZ, &cz, &qz, &fz);
    if (cx < 0 || cx >= (s32)g_MapWidth || cz < 0 || cz >= (s32)g_MapHeight) {
        if (out) {
            out->pos.x = x;
            out->pos.y = 0.0f;
            out->pos.z = z;
            out->normal.x = 0.0f;
            out->normal.y = 1.0f;
            out->normal.z = 0.0f;
        }
        return 0.0f;
    }
    const u8* rec = g_TileRecords + (g_TileMap[cx + cz * g_MapWidth] & 0x1fff) * 0x1e;
    f32 scale = g_HeightScale / 256.0f;
    f32 h;
    if (!(fx - fz < 0.0f || fx - fz != fx - fz)) {
        // Lower-right triangle: corners (1,0), (0,0), (1,1) of the quad.
        s32 base = Tile_Sample(rec, qx + 1, qz);
        s32 dx = Tile_Sample(rec, qx, qz) - base;          // toward x = 0
        s32 dz = Tile_Sample(rec, qx + 1, qz + 1) - base;  // toward z = 1
        h = (1.0f - fx) * (f32)dx;
        h = (f32)dz * fz + h;
        h = (f32)base + h;
        if (out) {
            out->normal.x = (f32)dx * scale;
            out->normal.y = 1.0f;
            out->normal.z = (f32)(-dz) * scale;
        }
    } else {
        // Upper-left triangle: corners (0,1), (1,1), (0,0).
        s32 base = Tile_Sample(rec, qx, qz + 1);
        s32 dx = Tile_Sample(rec, qx + 1, qz + 1) - base;  // toward x = 1
        s32 dz = Tile_Sample(rec, qx, qz) - base;          // toward z = 0
        h = (f32)dx * fx;
        h = (1.0f - fz) * (f32)dz + h;
        h = (f32)base + h;
        if (out) {
            out->normal.x = (f32)(-dx) * scale;
            out->normal.y = 1.0f;
            out->normal.z = (f32)dz * scale;
        }
    }
    h = h * scale;
    h = h + g_HeightBase;
    if (out) {
        f32 len = (f32)crt_sqrt((double)(out->normal.x * out->normal.x + 1.0f + out->normal.z * out->normal.z));
        out->normal.x = out->normal.x / len;
        out->normal.y = out->normal.y / len;
        out->normal.z = out->normal.z / len;
        out->pos.x = x;
        out->pos.y = h;
        out->pos.z = z;
    }
    return h;
}
RE_HOOK(0x004C8BA0, World_GetHeight);
