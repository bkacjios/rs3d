// Terrain queries (0x004c8ba0..). The funcmap puts these in src/weapons/wpn_missile.c (medium
// confidence); they live here as src/world until the original file name is known.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "craft/craft.h"
#include "main/extern.h"
#include "world_local.h"
#include "world/world_map.h"
RE_VAR_DEF(0x00703FA0, 0x58, WorldMap, g_WorldMap);

// Level heightmap (set up by the level loader):
#define g_TileMap        g_WorldMap.tiles   // tile index per map cell (& 0x1fff)
#define g_TileRecords    ((u8*)g_WorldMap.recs)    // 0x1e-byte tile records
#define g_HeightScale    g_WorldMap.heightScale    // height units per 256 sample steps
#define g_HeightBase     g_WorldMap.origin.y
#define g_LevelBoxMinX   g_WorldMap.boxMinX
#define g_LevelBoxMaxX   g_WorldMap.boxMaxX
#define g_LevelBoxMinZ   g_WorldMap.boxMinZ
#define g_LevelBoxMaxZ   g_WorldMap.boxMaxZ
#define g_MapWidth       g_WorldMap.width    // map cells along x
#define g_MapHeight      g_WorldMap.height    // map cells along z

// Tile record: 5x5 signed height samples at +5 (row = z, 5 bytes per row); a map cell is 4x4
// quads of 0.5 units, so a tile spans 2 units.
static inline s32 Tile_Sample(const u8* rec, s32 sx, s32 sz)
{
    return (s8)rec[5 + sz * 5 + sx];
}

// The original stores every intermediate value of the functions below as a 32-bit float. GCC would keep x87 registers at
// higher precision, so the values are volatile. It matters most in World_LineOfSight: a step to the next tile edge must land
// exactly on the edge, or the walk reads the wrong part of the tile. Checked by tests/simulation/t_los.c.
typedef volatile f32 StoredF32;

// Wraps a coordinate relative to the level box into the 2-unit tile period when it lies outside
// the box (as the original does: the upper test compares the relative value with the absolute
// box maximum), then splits it into map cell, quad (0..3) and the fraction inside the quad.
static inline void World_SplitCoord(f32 rel0, f32 boxMax, s32* cell, s32* quad, StoredF32* frac)
{
    StoredF32 rel = rel0;   // not a volatile parameter: GCC does not round those when inlining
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
    StoredF32 fx, fz;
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
    StoredF32 scale = g_HeightScale / 256.0f;
    StoredF32 h;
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
        StoredF32 len = (f32)crt_sqrt((double)(out->normal.x * out->normal.x + 1.0f + out->normal.z * out->normal.z));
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

static inline const u8* World_TileAt(s32 cx, s32 cz)
{
    return g_TileRecords + (g_TileMap[cx + cz * g_MapWidth] & 0x1fff) * 0x1e;
}

// Unit vertex normal from the height differences across a vertex: (dx, 256 / heightScale, dz)
// normalised (sqrt in double, the components divided as floats).
static inline void World_VertexNormal(volatile HalVec3* n, s32 dx, s32 dz, f32 up)
{
    StoredF32 a = (f32)dx;
    StoredF32 b = (f32)dz;
    StoredF32 len = (f32)crt_sqrt((double)(a * a + up * up + b * b));
    n->x = a / len;
    n->y = up / len;
    n->z = b / len;
}

// 0x004c8fb1: World_GetHeight with a smooth normal: the height is the same triangle
// interpolation, the normal interpolates the three vertex normals of the triangle (each from
// the samples on both sides of the vertex, taken from the neighbouring tiles at the tile
// edges). Quirk: on the low x / low z side the neighbour tile's sample comes from column / row
// 2 instead of 3. `cache` is not used.
f32 __cdecl World_GetHeightEx(f32 x, f32 z, void* cache, WorldHit* out)
{
    (void)cache;
    StoredF32 up = 256.0f / g_HeightScale;
    s32 cx, qx, cz, qz;
    StoredF32 fx, fz;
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
    const u8* rec = World_TileAt(cx, cz);
    StoredF32 scale = g_HeightScale / 256.0f;
    // Quad corners.
    s32 s00 = Tile_Sample(rec, qx, qz);
    s32 s10 = Tile_Sample(rec, qx + 1, qz);
    s32 s01 = Tile_Sample(rec, qx, qz + 1);
    s32 s11 = Tile_Sample(rec, qx + 1, qz + 1);
    // Samples one step outside the quad: x - 1, x + 2 (rows qz, qz + 1), z - 1, z + 2.
    s32 xm0, xm1, xp0, xp1, zm0, zm1, zp0, zp1;
    if (qx == 0) {
        const u8* t = cx > 0 ? World_TileAt(cx - 1, cz) : rec;
        xm0 = Tile_Sample(t, 2, qz);
        xm1 = Tile_Sample(t, 2, qz + 1);
    } else {
        xm0 = Tile_Sample(rec, qx - 1, qz);
        xm1 = Tile_Sample(rec, qx - 1, qz + 1);
    }
    if (qx == 3) {
        const u8* t = cx < (s32)g_MapWidth - 1 ? World_TileAt(cx + 1, cz) : rec;
        xp0 = Tile_Sample(t, 1, qz);
        xp1 = Tile_Sample(t, 1, qz + 1);
    } else {
        xp0 = Tile_Sample(rec, qx + 2, qz);
        xp1 = Tile_Sample(rec, qx + 2, qz + 1);
    }
    if (qz == 0) {
        const u8* t = cz > 0 ? World_TileAt(cx, cz - 1) : rec;
        zm0 = Tile_Sample(t, qx, 2);
        zm1 = Tile_Sample(t, qx + 1, 2);
    } else {
        zm0 = Tile_Sample(rec, qx, qz - 1);
        zm1 = Tile_Sample(rec, qx + 1, qz - 1);
    }
    if (qz == 3) {
        const u8* t = cz < (s32)g_MapHeight - 1 ? World_TileAt(cx, cz + 1) : rec;
        zp0 = Tile_Sample(t, qx, 1);
        zp1 = Tile_Sample(t, qx + 1, 1);
    } else {
        zp0 = Tile_Sample(rec, qx, qz + 2);
        zp1 = Tile_Sample(rec, qx + 1, qz + 2);
    }
    volatile HalVec3 n00, n11, nc;   // vertex normals at (qx, qz), (qx+1, qz+1) and the third corner
    World_VertexNormal(&n00, xm0 - s10, zm0 - s01, up);
    World_VertexNormal(&n11, s01 - xp1, s10 - zp1, up);
    StoredF32 h;
    if (!(fx - fz < 0.0f || fx - fz != fx - fz)) {
        // Lower-right triangle, third corner (qx+1, qz).
        h = (1.0f - fx) * (f32)(s00 - s10);
        h = (f32)(s11 - s10) * fz + h;
        h = (f32)s10 + h;
        if (out) {
            World_VertexNormal(&nc, s00 - xp0, zm1 - s11, up);
            out->normal.x = (n00.x - nc.x) * (1.0f - fx) + nc.x + (n11.x - nc.x) * fz;
            out->normal.y = (n00.y - nc.y) * (1.0f - fx) + nc.y + (n11.y - nc.y) * fz;
            out->normal.z = (n00.z - nc.z) * (1.0f - fx) + nc.z + (n11.z - nc.z) * fz;
        }
    } else {
        // Upper-left triangle, third corner (qx, qz+1).
        h = (f32)(s11 - s01) * fx;
        h = (1.0f - fz) * (f32)(s00 - s01) + h;
        h = (f32)s01 + h;
        if (out) {
            World_VertexNormal(&nc, xm1 - s11, s00 - zp0, up);
            out->normal.x = (n11.x - nc.x) * fx + nc.x + (n00.x - nc.x) * (1.0f - fz);
            out->normal.y = (n11.y - nc.y) * fx + nc.y + (n00.y - nc.y) * (1.0f - fz);
            out->normal.z = (n11.z - nc.z) * fx + nc.z + (n00.z - nc.z) * (1.0f - fz);
        }
    }
    if (out) {
        StoredF32 inv = (f32)(1.0 / crt_sqrt((double)(out->normal.x * out->normal.x + out->normal.y * out->normal.y +
                                                 out->normal.z * out->normal.z)));
        out->normal.x = out->normal.x * inv;
        out->normal.y = out->normal.y * inv;
        out->normal.z = out->normal.z * inv;
    }
    h = h * scale;
    h = h + g_HeightBase;
    if (out) {
        out->pos.x = x;
        out->pos.y = h;
        out->pos.z = z;
    }
    return h;
}
RE_HOOK(0x004C8FB1, World_GetHeightEx);

// ---------------------------------------------------------------------------------------------
// Line of sight over the heightmap: 0x004c9973 World_LineOfSight, 0x004ca507 World_LosStep.

// 0x004ca507: first crossing of the ray (a, b, c) + s * (d, e, f), s in [0, 1), with the 32
// triangles of one tile (coordinates in quad units, heights in sample units); 1.0 = none. A
// crossing only counts when it lies inside the quad being tested. A start a hair below 0 in x
// or z is moved into the next tile period (+4).
f32 __cdecl World_LosStep(f32 a0, f32 b0, f32 c0, f32 d0, f32 e0, f32 f0, const u8* rec)
{
    StoredF32 a = a0, b = b0, c = c0, d = d0, e = e0, f = f0;
    if (!(a + d >= -0.001f))
        a = a + 4.0f;
    if (!(c + f >= -0.001f))
        c = c + 4.0f;
    StoredF32 best = 1.0f;
    for (s32 j = 0; j < 4; j++) {
        for (s32 i = 0; i < 4; i++) {
            // Triangle at corner (i+1, j+1).
            StoredF32 gx = (f32)(Tile_Sample(rec, i, j + 1) - Tile_Sample(rec, i + 1, j + 1)) * 1.0f;
            StoredF32 gz = (f32)(Tile_Sample(rec, i + 1, j) - Tile_Sample(rec, i + 1, j + 1)) * 1.0f;
            StoredF32 num = ((f32)i + 1.0f - a) * gx + ((f32)Tile_Sample(rec, i + 1, j + 1) - b) +
                      ((f32)j + 1.0f - c) * gz;
            StoredF32 den = gx * d + e + gz * f;
            if (num >= 0.0f && !(num >= den)) {
                StoredF32 s = num / den;
                if (!(s >= best) && (s32)(d * s + a) == i && (s32)(f * s + c) == j)
                    best = s;
            }
            // Triangle at corner (i, j).
            gx = (f32)(Tile_Sample(rec, i, j) - Tile_Sample(rec, i + 1, j)) * 1.0f;
            gz = (f32)(Tile_Sample(rec, i, j) - Tile_Sample(rec, i, j + 1)) * 1.0f;
            num = ((f32)i - a) * gx + ((f32)Tile_Sample(rec, i, j) - b) + ((f32)j - c) * gz;
            den = gx * d + e + gz * f;
            if (num >= 0.0f && !(num >= den)) {
                StoredF32 s = num / den;
                if (!(s >= best) && (s32)(d * s + a) == i && (s32)(f * s + c) == j)
                    best = s;
            }
        }
    }
    return best;
}
RE_HOOK(0x004CA507, World_LosStep);

static inline const u8* World_LosRecord(const u16* tile)
{
    return g_TileRecords + (*tile & 0x1fff) * 0x1e;
}

// Fraction of a tile coordinate inside its tile (negative coordinates: 1 + p - trunc(p)).
static inline f32 World_LosFrac(f32 p)
{
    StoredF32 frac = p >= 0.0f ? p - (f32)(s32)p : (1.0f + p) - (f32)(s32)p;
    return frac;
}

// 0x004c9973: walks the tiles along from..from+delta. Each tile whose maximum height (record
// +3) is above the segment's lower end gets the exact triangle test (World_LosStep). Returns 1
// on a ground hit; out (may be NULL) then gets World_GetHeight at the hit point, dist = |delta| * t
// and frac = t. `cache` is only passed on to World_GetHeight.
s32 __cdecl World_LineOfSight(HalVec3* from, HalVec3* delta, void* cache, WorldHit* out)
{
    StoredF32 t = 0.0f;
    // Position and direction in tile units (x, z) and sample units (y).
    StoredF32 px = (from->x - g_LevelBoxMinX) / 2.0f;
    if (px == 0.0f || px != px)
        px = 0.1f;
    StoredF32 pz = (from->z - g_LevelBoxMinZ) / 2.0f;
    if (pz == 0.0f || pz != pz)
        pz = 0.1f;
    StoredF32 py = (from->y - g_HeightBase) / g_HeightScale * 256.0f;
    StoredF32 dx = delta->x / 2.0f;
    StoredF32 dz = delta->z / 2.0f;
    StoredF32 dy = delta->y / g_HeightScale * 256.0f;
    s32 w = g_MapWidth;
    s32 hgt = g_MapHeight;
    s32 outside = 0;
    u16* tile;
    if (!(px >= 0.0f)) {
        tile = g_TileMap;
        outside = 1;
    } else if (!((f32)w > px)) {
        tile = g_TileMap + w - 1;
        outside = 1;
    } else if (!(dx >= 0.0f) && !(px - (f32)(s32)px != 0.0f && px == px)) {
        tile = g_TileMap + (s32)px - 1;   // on a tile edge moving down: the tile below
    } else {
        tile = g_TileMap + (s32)px;
    }
    if (!((f32)hgt > pz)) {
        tile += w * (hgt - 1);
        outside = 1;
    } else if (!(pz >= 0.0f)) {
        outside = 1;
    } else if (!(dz >= 0.0f) && !(pz - (f32)(s32)pz != 0.0f && pz == pz)) {
        tile += w * ((s32)pz - 1);
    } else {
        tile += w * (s32)pz;
    }
    if (!((f32)w > px + dx) || !(px + dx >= 0.0f))
        outside = 1;
    if (!((f32)hgt > pz + dz) || !(pz + dz >= 0.0f))
        outside = 1;

    for (;;) {
        // Distance to the next tile edge along x and z.
        StoredF32 stepX, stepZ;
        if (px >= 0.0f) {
            stepX = dx >= 0.0f ? (f32)((s32)px + 1) - px : (f32)(s32)px - px;
            if (stepX == 0.0f || stepX != stepX)
                stepX = -1.0f;
        } else {
            stepX = dx >= 0.0f ? (1.0f - (f32)(s32)px) - px : -1.0f - (px - (f32)(s32)px);
        }
        if (pz >= 0.0f) {
            stepZ = dz >= 0.0f ? (f32)((s32)pz + 1) - pz : (f32)(s32)pz - pz;
            if (stepZ == 0.0f || stepZ != stepZ)
                stepZ = -1.0f;
        } else {
            stepZ = dz >= 0.0f ? (1.0f - (f32)(s32)pz) - pz : -1.0f - (pz - (f32)(s32)pz);
        }
        StoredF32 fracX = (dx == 0.0f || dx != dx) ? 1.0f : stepX / dx;
        StoredF32 fracZ = (dz == 0.0f || dz != dz) ? 1.0f : stepZ / dz;

        if (fracX >= 1.0f && fracZ >= 1.0f) {
            // The rest of the segment stays in this tile.
            if ((dx == 0.0f || dx != dx) && (dz == 0.0f || dz != dz))
                break;
            const u8* rec = World_LosRecord(tile);
            f32 top = (f32)(s8)rec[3];
            if (!(top >= py) || !(top >= py + dy)) {
                StoredF32 r = World_LosStep(World_LosFrac(px) * 4.0f, py, World_LosFrac(pz) * 4.0f, dx * 4.0f, dy,
                                      dz * 4.0f, rec);
                if (!(r >= 1.0f))
                    t = (r - r * t) + t;
                else
                    t = 1.0f;
            } else {
                t = 1.0f;
            }
            break;
        }

        const u8* rec = World_LosRecord(tile);
        f32 top = (f32)(s8)rec[3];
        if (!(fracX >= fracZ)) {
            // The next edge crossed is an x edge.
            if (!(top >= py) || !(top >= dy * fracX + py)) {
                StoredF32 r = World_LosStep(World_LosFrac(px) * 4.0f, py, World_LosFrac(pz) * 4.0f, stepX * 4.0f,
                                      dy * fracX, dz * fracX * 4.0f, rec);
                if (!(r >= 1.0f)) {
                    t = fracX * r * (1.0f - t) + t;
                    break;
                }
            }
            t = (1.0f - t) * fracX + t;
            pz = dz * fracX + pz;
            dz = dz - dz * fracX;
            py = dy * fracX + py;
            dy = dy - dy * fracX;
            px = px + stepX;
            dx = dx - stepX;
            if (!outside || ((s32)px > 0 && (s32)px < (s32)g_MapWidth))
                tile += dx >= 0.0f ? 1 : -1;
        } else {
            // The next edge crossed is a z edge.
            if (!(top >= py) || !(top >= dy * fracZ + py)) {
                StoredF32 r = World_LosStep(World_LosFrac(px) * 4.0f, py, World_LosFrac(pz) * 4.0f,
                                      dx * fracZ * 4.0f, dy * fracZ, stepZ * 4.0f, rec);
                if (!(r >= 1.0f)) {
                    t = fracZ * r * (1.0f - t) + t;
                    break;
                }
            }
            t = (1.0f - t) * fracZ + t;
            px = dx * fracZ + px;
            dx = dx - dx * fracZ;
            py = dy * fracZ + py;
            dy = dy - dy * fracZ;
            pz = pz + stepZ;
            dz = dz - stepZ;
            if (!outside || ((s32)pz > 0 && (s32)pz < (s32)g_MapHeight))
                tile += dz >= 0.0f ? (s32)g_MapWidth : -(s32)g_MapWidth;
        }
    }

    if (t >= 1.0f)
        return 0;
    if (out) {
        World_GetHeight(delta->x * t + from->x, delta->z * t + from->z, cache, out);
        out->dist = (f32)(crt_sqrt((double)(delta->x * delta->x + delta->y * delta->y + delta->z * delta->z)) * t);
        out->frac = t;
    }
    return 1;
}
RE_HOOK(0x004C9973, World_LineOfSight);

#define g_WaterSampleLevel RE_GLOBAL(0x00703DC0, s32)   // tile flag 0x10: water at samples >= this [I]

// 0x004ca7e6: 1 when (x, z) is water: tile flag 8 (all water), or flag 0x10 and the quad's
// corner sample (qx, qz) at or above g_WaterSampleLevel. Quirk: no map bounds check. `cache` is
// not used.
s32 __cdecl World_GetSurfaceType(f32 x, f32 z, void* cache)
{
    (void)cache;
    s32 cx, qx, cz, qz;
    f32 fx, fz;
    World_SplitCoord(x - g_LevelBoxMinX, g_LevelBoxMaxX, &cx, &qx, &fx);
    World_SplitCoord(z - g_LevelBoxMinZ, g_LevelBoxMaxZ, &cz, &qz, &fz);
    const u8* rec = World_TileAt(cx, cz);
    if (rec[2] & 8)
        return 1;
    if ((rec[2] & 0x10) && Tile_Sample(rec, qx, qz) >= g_WaterSampleLevel)
        return 1;
    return 0;
}
RE_HOOK(0x004CA7E6, World_GetSurfaceType);

// ---------------------------------------------------------------------------------------------
// src/world/world.c proper (0x004d4fc6..): level setup and teardown helpers.

void* __cdecl TileCache_Age(void);

// 0x004d57d2: called by World_Draw before it builds the visible tiles. It calls TileCache_Age
// without pushing anything (Ghidra's "TileCache_Get(x, z)" would read the saved ebp and return
// address as x and z, but TileCache_Age takes no arguments). World_Draw ignores the result.
void* __cdecl World_AgeTiles(void)
{
    return TileCache_Age();
}
RE_HOOK(0x004D57D2, World_AgeTiles);

typedef struct MapFile MapFile;
RE_VAR(0x00703F40, MapFile *, g_MapFile);
RE_VAR_DEF(0x00703F40, 0x4, MapFile *, g_MapFile);
#define g_WorldBufA8     g_WorldMap.cells
#define g_WorldBufAC     g_WorldMap.codes
typedef struct VisibleTile VisibleTile;
RE_VAR(0x00703F90, struct VisibleTile *, g_SortedPool);
RE_VAR_DEF(0x00703F90, 0x4, struct VisibleTile *, g_SortedPool);
#define g_WorldLevel     RE_GLOBAL(0x00704264, u32)      // g_CurrentLevel; 10 has no terrain
#define g_WorldVar6507f4 RE_GLOBAL(0x006507F4, s32)
#define g_WorldDetailA   RE_GLOBAL(0x00650744, s32)
#define g_WorldDetailB   RE_GLOBAL(0x00650748, s32)
RE_VAR(0x006508DC, const f32 *, g_WorldDetailTab);
RE_VAR_DEF(0x006508DC, 0x4, const f32 *, g_WorldDetailTab);

void __cdecl TileCache_Nop3(void);
void __cdecl TileCache_Free(void);

// 0x004d8948: n map nodes chained into one free list.
void __cdecl World_InitMapNodes(s32 n)
{
    g_MapNodes = gsys_malloc(n * sizeof(MapNode), 0);
    if (g_MapNodes == NULL)
        Assert_Fail("map_nodes_pool != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c", 0xbd);
    for (s32 i = 0; i < n; i++) {
        g_MapNodes[i].prev = (u16)(i - 1);
        g_MapNodes[i].next = (u16)(i + 1);
        g_MapNodes[i].data = NULL;
    }
    g_MapNodes[n - 1].next = 0xffff;
    g_MapNodes[0].prev = 0xffff;
    g_MapNodeUsed = 0xffff;
    g_MapNodeFree = 0;
}
RE_HOOK(0x004D8948, World_InitMapNodes);

// 0x004d8a6f
void __cdecl World_FreeNodes(void)
{
    gsys_free(g_MapNodes);
}
RE_HOOK(0x004D8A6F, World_FreeNodes);

// 0x004d8a11: frees the level's terrain buffers (level 10 has none of the tile data).
void __cdecl World_Shutdown(void)
{
    if (g_MapFile != NULL) {
        gsys_free(g_WorldBufA8);
        gsys_free(g_WorldBufAC);
        gsys_free(g_MapFile);
        g_MapFile = NULL;
    }
    if (g_WorldLevel != 10) {
        TileCache_Nop3();
        TileCache_Free();
        World_FreeNodes();
        gsys_free(g_SortedPool);
    }
}
RE_HOOK(0x004D8A11, World_Shutdown);

// 0x004d8a7f
void __cdecl World_SetVar6507f4(s32 v)
{
    g_WorldVar6507f4 = v;
}
RE_HOOK(0x004D8A7F, World_SetVar6507f4);

// 0x004d8a8c
void __cdecl World_SetDetail(s32 a, s32 b)
{
    g_WorldDetailA = a;
    g_WorldDetailB = b;
}
RE_HOOK(0x004D8A8C, World_SetDetail);

// 0x004d8aa2: detail table (Debug_SetDetail, radar.c).
void __cdecl World_SetDetailTable(const void* table)
{
    g_WorldDetailTab = table;
}
RE_HOOK(0x004D8AA2, World_SetDetailTable);

// ---------------------------------------------------------------------------------------------
// Visible-area span tables (0x004d616a, 0x004d62b4; were World_EdgeX/EdgeZ). World_ClipSpan scan
// converts the view polygon in map cells: for each cell row z (from the first vertex row) the
// left and right x limits. Edges run from a to b with increasing z; x = a.x + (z - a.z) * slope
// truncated to s16 (ftol). The row of the upper vertex keeps the outer of its two candidates.
// Both return the next free row index.


#ifdef RE_ENHANCEMENTS
extern s16 g_SpanLeftWide[], g_SpanRightWide[];     // world_draw.c, tile_local.h: longer, for wide screens
#define g_SpanLeft   g_SpanLeftWide
#define g_SpanRight  g_SpanRightWide
#else
#define g_SpanLeft   RE_ARRAY(0x00650750, s16)
#define g_SpanRight  RE_ARRAY(0x006507F8, s16)
#endif

// Shared helpers. The original computes in x87 registers with the slope rounded to f32.
static inline s16 Span_X(const HalVec3* a, s32 z, f32 slope)
{
    return (s16)(s32)(((double)z - a->z) * slope + a->x);
}

// 0x004d616a: left edge. Going left (slope < 0, or NaN) it fills the rows after a.z up to b.z,
// ending with b.x; otherwise it starts at a.x (if smaller than what the row has, or row 0) and
// fills the rows after.
s32 __cdecl World_ScanLeftEdge(HalVec3* a, HalVec3* b, s32 idx)
{
    if (!(b->z > a->z))
        return idx;
    s32 z = (s32)a->z;
    s32 zEnd = (s32)b->z;
    f32 slope = (b->x - a->x) / (b->z - a->z);
    if (!(slope >= 0.0f)) {
        for (; z < zEnd; z++)
            g_SpanLeft[idx++] = Span_X(a, z + 1, slope);
        g_SpanLeft[idx] = (s16)(s32)b->x;
    } else {
        if (idx == 0 || (f32)g_SpanLeft[idx] > a->x)
            g_SpanLeft[idx] = (s16)(s32)a->x;
        for (z++; z <= zEnd; z++)
            g_SpanLeft[++idx] = Span_X(a, z, slope);
    }
    return idx;
}
RE_HOOK(0x004D616A, World_ScanLeftEdge);

// 0x004d62b4: right edge, the mirror image (start at a.x when it is larger, or NaN).
s32 __cdecl World_ScanRightEdge(HalVec3* a, HalVec3* b, s32 idx)
{
    if (!(b->z > a->z))
        return idx;
    s32 z = (s32)a->z;
    s32 zEnd = (s32)b->z;
    f32 slope = (b->x - a->x) / (b->z - a->z);
    if (!(slope >= 0.0f)) {
        if (idx == 0 || !((f32)g_SpanRight[idx] >= a->x))
            g_SpanRight[idx] = (s16)(s32)a->x;
        for (z++; z <= zEnd; z++)
            g_SpanRight[++idx] = Span_X(a, z, slope);
    } else {
        for (; z < zEnd; z++)
            g_SpanRight[idx++] = Span_X(a, z + 1, slope);
        g_SpanRight[idx] = (s16)(s32)b->x;
    }
    return idx;
}
RE_HOOK(0x004D62B4, World_ScanRightEdge);
