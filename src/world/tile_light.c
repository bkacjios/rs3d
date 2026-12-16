// tile_light.c (funcmap 0x004d0920..0x004d4fc5): terrain vertex normals, terrain lighting and the
// tile area flags.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
//
// Every cached tile has 25 vertices (5x5, row = z). Their normals are made as the detail needs
// them and kept in blocks of 5 (CachedTile.norm); the colours from the sun and the static
// lights are stored in the tile (TileLight_Bake), and dynamic lights are added each frame into a
// per-frame buffer (TileLight_UpdateTile).
#include "tile_local.h"

// Vertices by normal block, in storage order: the corners, then what the next finer detail adds.
// Vertex 23 found no room in the last block and uses the fifth place of the corner block.
static const u8 kNormVerts[5][5] = {
    { 0, 4, 20, 24, 23 },       // norm[0]
    { 2, 10, 12, 14, 22 },      // norm[1]
    { 5, 6, 7, 8, 9 },          // norm[2]
    { 15, 16, 17, 18, 19 },     // norm[3]
    { 1, 3, 11, 13, 21 },       // norm[4]
};

static inline u16 Cnorm_Take(void)
{
    g_CnormFreeCount--;
    return g_CnormFree[g_CnormFreeCount];
}

// Height samples of a tile and of its four neighbours (itself at the map edge).
typedef struct TileHeights {
    const s8 *h, *left, *right, *up, *down;
    f32 dy;                     // y of every normal before it is normalised
} TileHeights;

static void Tile_GetHeights(TileHeights* n, const CachedTile* t, const WorldMap* map)
{
    s32 w = map->width;
    const u16* cell = &map->tiles[t->x + t->z * w];
    n->h = map->recs[cell[0] & 0x1fff].h;
    n->left = map->recs[cell[t->x > 0 ? -1 : 0] & 0x1fff].h;
    n->right = map->recs[cell[t->x < w - 1 ? 1 : 0] & 0x1fff].h;
    n->up = map->recs[cell[t->z > 0 ? -w : 0] & 0x1fff].h;
    n->down = map->recs[cell[t->z < map->height - 1 ? w : 0] & 0x1fff].h;
    n->dy = 256.0f / map->heightScale;
}

// Normals of count vertices of block k: central differences of the samples around each vertex.
static void Tile_MakeNormals(const CachedTile* t, const TileHeights* n, s32 k, s32 first, s32 count)
{
    HalVec3* out = &g_CnormPool[t->norm[k]];
    for (s32 i = first; i < first + count; i++) {
        s32 v = kNormVerts[k][i];
        s32 col = v % 5, row = v / 5;
        f32 dx = (f32)((col > 0 ? n->h[v - 1] : n->left[v + 3]) - (col < 4 ? n->h[v + 1] : n->right[v - 3]));
        f32 dz = (f32)((row > 0 ? n->h[v - 5] : n->up[v + 15]) - (row < 4 ? n->h[v + 5] : n->down[v - 15]));
        f32 len = (f32)crt_sqrt((double)(dx * dx + n->dy * n->dy + dz * dz));
        out[i].x = dx / len;
        out[i].y = n->dy / len;
        out[i].z = dz / len;
    }
}

// 0x004d0920 (was TileLight_Point): the 4 corner normals; the tile state goes from 3 to 2.
// Gives up (leaving the state) when no normal block can be had.
void __cdecl TileNorm_Corners(CachedTile* t, WorldMap* map)
{
    if (t->norm[0] == 0) {
        if (g_CnormFreeCount == 0 && TileNorm_Reclaim() == 0)
            return;
        t->norm[0] = Cnorm_Take();
    }
    TileHeights n;
    Tile_GetHeights(&n, t, map);
    Tile_MakeNormals(t, &n, 0, 0, 4);
    t->flags = (t->flags & ~TILEF_NORMALS) | 2;
}
RE_HOOK(0x004D0920, TileNorm_Corners);

// 0x004d0d89 (was TileLight_Shade): takes the normal blocks of reusable tiles (list 3, longest
// unused first; not water, no copies) until 10 are free. 0 when the list ends before that.
u32 __cdecl TileNorm_Reclaim(void)
{
    CachedTile* t = &g_TilePool[g_TilePool[3].next];
    while (g_CnormFreeCount < 10) {
        if (t->index == 4)
            return 0;
        if ((t->nextCopy == 0xffff || t->owner != 0xffff) && (t->flags & TILEF_WATER) == 0
                && t->norm[0] != 0) {
            for (s32 k = 0; k < 5 && t->norm[k] != 0; k++) {
                g_CnormFree[g_CnormFreeCount] = t->norm[k];
                g_CnormFreeCount++;
                t->norm[k] = 0;
            }
            t->flags |= TILEF_NORMALS;
        }
        t = &g_TilePool[t->next];
    }
    return 1;
}
RE_HOOK(0x004D0D89, TileNorm_Reclaim);

// 0x004d0eba (was TileLight_Spot): the middles of the edges and of the tile; state 1.
void __cdecl TileNorm_Middles(CachedTile* t, WorldMap* map)
{
    if (t->norm[1] == 0) {
        if (g_CnormFreeCount == 0 && TileNorm_Reclaim() == 0)
            return;
        t->norm[1] = Cnorm_Take();
    }
    TileHeights n;
    Tile_GetHeights(&n, t, map);
    Tile_MakeNormals(t, &n, 1, 0, 5);
    t->flags = (t->flags & ~TILEF_NORMALS) | 1;
}
RE_HOOK(0x004D0EBA, TileNorm_Middles);

// 0x004d139e (was TileLight_Directional): the other 16 vertices; state 0.
void __cdecl TileNorm_Rest(CachedTile* t, WorldMap* map)
{
    if (t->norm[2] == 0) {
        if (g_CnormFreeCount < 3 && TileNorm_Reclaim() == 0)
            return;
        t->norm[2] = Cnorm_Take();
        t->norm[3] = Cnorm_Take();
        t->norm[4] = Cnorm_Take();
    }
    TileHeights n;
    Tile_GetHeights(&n, t, map);
    Tile_MakeNormals(t, &n, 2, 0, 5);
    Tile_MakeNormals(t, &n, 3, 0, 5);
    Tile_MakeNormals(t, &n, 4, 0, 5);
    Tile_MakeNormals(t, &n, 0, 4, 1);
    t->flags = t->flags & ~TILEF_NORMALS;
}
RE_HOOK(0x004D139E, TileNorm_Rest);

// Makes the normals the tile's detail level needs and does not have. Quirk kept: if the corner
// step found no block, the later steps still run and use block 0 of the pool.
static void Tile_UpdateNormals(CachedTile* t)
{
    if (t->patch.lod <= 2 && (t->flags & TILEF_NORMALS) == 3)
        TileNorm_Corners(t, &g_WorldMap);
    if (t->patch.lod <= 1 && (t->flags & TILEF_NORMALS) == 2)
        TileNorm_Middles(t, &g_WorldMap);
    if (t->patch.lod == 0)
        TileNorm_Rest(t, &g_WorldMap);
}

static u8 Light_Clamp(f32 c)
{
    f32 v = !(c < 256.0f) && c == c ? 255.0f : !(c >= 0.0f) ? 0.0f : c;
    return (u8)(s32)v;
}

// volatile: the original rounds every intermediate value to f32 here.

// Adds a light with distance falloff to rgb: colour * (n . d) * (1 / |d| - 1 / radius) with d
// from the light to the vertex (normals point down like +y). Lights behind the surface or out of
// range add nothing; within 0.01 units the full colour is added.
static void Light_AddPoint(volatile f32* rgb, const TileLightRec* l, const HalVec3* n, f32 x, f32 y, f32 z)
{
    volatile f32 d = x - l->pos.x;
    volatile f32 dot = n->x * d;
    volatile f32 d2 = d * d;
    d = y - l->pos.y;
    dot = n->y * d + dot;
    d2 = d * d + d2;
    d = z - l->pos.z;
    dot = n->z * d + dot;
    d2 = d * d + d2;
    if (!(dot > 0.01f) || !(l->radius * l->radius > d2))
        return;
    if (!(d2 >= 0.0001f)) {
        for (s32 c = 0; c < 3; c++)
            rgb[c] = rgb[c] + l->color[c];
    } else {
        volatile f32 k = (f32)((1.0 / crt_sqrt((double)d2) - 1.0f / l->radius) * (double)dot);
        for (s32 c = 0; c < 3; c++)
            rgb[c] = l->color[c] * k + rgb[c];
    }
}

// 0x004d27e1 (was TileLight_ShadowSpan): colour of a vertex from the ambient light, the sun and
// the NULL-terminated list of static lights. Area lights fall off with the larger of |dx| and
// |dz|. The alpha byte is not written.
void __cdecl TileLight_BakeVertex(u8* out, const HalVec3* n, TileLightRec** lights, f32 x, f32 y, f32 z)
{
    const TileLightRec* sun = g_WorldMap.sun[0];
    volatile f32 rgb[3];
    volatile f32 dot = n->x * sun->pos.x + n->y * sun->pos.y + n->z * sun->pos.z;
    for (s32 c = 0; c < 3; c++)
        rgb[c] = dot > 0.0f ? sun->color[c] * dot + g_WorldMap.ambient[c] : g_WorldMap.ambient[c];

    for (; *lights != NULL; lights++) {
        const TileLightRec* l = *lights;
        if (l->area == 0) {
            Light_AddPoint(rgb, l, n, x, y, z);
            continue;
        }
        volatile f32 dx = x - l->pos.x;
        if (!(dx >= 0.0f))
            dx = -dx;
        volatile f32 dz = z - l->pos.z;
        if (!(dz >= 0.0f))
            dz = -dz;
        if (dx >= l->radius || dz >= l->radius)
            continue;
        volatile f32 k = (f32)crt_sqrt((double)(1.0f - (dx > dz ? dx : dz) / l->radius));
        for (s32 c = 0; c < 3; c++)
            rgb[c] = l->color[c] * k + rgb[c];
    }
    for (s32 c = 0; c < 3; c++)
        out[c] = Light_Clamp(rgb[c]);
}
RE_HOOK(0x004D27E1, TileLight_BakeVertex);

// 0x004d3e73 (was TileLight_Fade): out = base + the NULL-terminated list of dynamic lights.
void __cdecl TileLight_AddLights(u8* out, const HalVec3* n, TileLightRec** lights, const u8* base,
                                 f32 x, f32 y, f32 z)
{
    volatile f32 rgb[3];
    for (s32 c = 0; c < 3; c++)
        rgb[c] = (f32)base[c];
    for (; *lights != NULL; lights++)
        Light_AddPoint(rgb, *lights, n, x, y, z);
    for (s32 c = 0; c < 3; c++)
        out[c] = Light_Clamp(rgb[c]);
}
RE_HOOK(0x004D3E73, TileLight_AddLights);

// Lights the vertices the tile's detail level uses: into the tile from the static lights (base
// NULL), else into out from base plus the dynamic lights.
static void Tile_LightVertices(CachedTile* t, TileLightRec** lights, u8* out, const u8* base)
{
    f32 tx = (f32)t->x;
    f32 tz = (f32)t->z;
    f32 scale = g_WorldMap.heightScale / 256.0f / 2.0f;
    s32 total = t->patch.lod >= 2 ? 4 : t->patch.lod != 0 ? 9 : 25;
    for (s32 i = 0; i < total; i++) {
        // i-th vertex: the corners, then blocks 1..4, then the corner block's fifth.
        s32 k = i < 4 ? 0 : i < 24 ? (i + 1) / 5 : 0;
        s32 slot = i < 4 ? i : i < 24 ? (i + 1) % 5 : 4;
        s32 v = kNormVerts[k][slot];
        const HalVec3* n = &g_CnormPool[t->norm[k] + slot];
        f32 x = tx + (f32)(v % 5) * 0.25f;
        f32 y = (f32)t->patch.heights[v] * scale;
        f32 z = tz + (f32)(v / 5) * 0.25f;
        if (base == NULL)
            TileLight_BakeVertex(out + v * 4, n, lights, x, y, z);
        else
            TileLight_AddLights(out + v * 4, n, lights, base + v * 4, x, y, z);
    }
}

// 0x004d1d3b (was TileLight_Shadow): bakes the sun and up to 9 static lights of the tile's cell
// into its vertex colours.
void __cdecl TileLight_Bake(CachedTile* t)
{
    TileLightRec* lights[10];
    s32 count = 0;
    if (g_WorldMap.cells != NULL) {
        u32 n = g_WorldMap.cells[t->x + t->z * g_WorldMap.width];
        if (n != 0xffff) {
            // Skips the first node: it is the tile itself.
            for (n = g_MapNodes[n & 0x7fff].next; n != 0xffff; n = g_MapNodes[n].next) {
                if (g_MapNodes[n].kind == MAPNODE_STATIC_LIGHT) {
                    lights[count] = (TileLightRec*)g_MapNodes[n].data;
                    count++;
                }
                if (count > 8)
                    break;
            }
        }
    }
    lights[count] = NULL;
    Tile_LightVertices(t, lights, &t->baked[0][0], NULL);
}
RE_HOOK(0x004D1D3B, TileLight_Bake);

// 0x004d2ba7 (was TileLight_Precalc): the number of map cells the light reaches; with add set
// also links it into each of them as a static light, in front of the other static lights but
// behind the rest. The light is converted to cell units (world / 2) for this: with add it stays
// so, otherwise it is scaled back. Stops early when the map nodes run out.
s32 __cdecl TileLight_AddToMap(TileLightRec* light, s32 add)
{
    WorldMap* map = &g_WorldMap;
    s32 count = 0;
    light->pos.x = light->pos.x / 2.0f;
    light->pos.y = light->pos.y / 2.0f;
    light->pos.z = light->pos.z / 2.0f;
    light->radius = light->radius / 2.0f;
    f32 r2 = light->radius * light->radius;
    f32 scale = map->heightScale / 256.0f / 2.0f;
    s32 z0 = (s32)(light->pos.z - light->radius);
    if (z0 < 0)
        z0 = 0;
    s32 z1 = (s32)(light->pos.z + light->radius);
    if (z1 >= (s32)map->height)
        z1 = map->height - 1;
    s32 x1 = (s32)(light->pos.x + light->radius);
    if (x1 >= (s32)map->width)
        x1 = map->width - 1;

    for (s32 z = z0; z <= z1; z++) {
        s32 x = (s32)(light->pos.x - light->radius);
        if (x < 0)
            x = 0;
        s32 cell = x + z * map->width;
        for (; x <= x1; x++) {
            // Distance to the nearest point of the cell. Quirk kept: in the row or column of the
            // light itself it is measured to the cell's far edge instead of being 0.
            const TileRec* rec = &map->recs[map->tiles[cell] & 0x1fff];
            f32 dz = light->pos.z - (f32)z;
            if (dz > 0.0f)
                dz = dz - 1.0f;
            f32 dx = light->pos.x - (f32)x;
            if (dx > 0.0f)
                dx = dx - 1.0f;
            f32 dy = (f32)rec->minH * scale - light->pos.y;
            if (!(dy >= 0.0f)) {
                dy = light->pos.y - (f32)rec->maxH * scale;
                if (!(dy >= 0.0f))
                    dy = 0.0f;
            }
            f32 d2 = dx * dx + dy * dy + dz * dz;
            if (light->area == 0 && d2 >= r2) {
                cell++;
                continue;
            }
            count++;
            // Quirk kept: when only counting, a hit does not advance to the next cell, so the
            // rest of the row is tested with the wrong heights.
            if (add == 0)
                continue;

            u16 n = g_MapNodeFree;
            if (n == 0xffff)
                return count;
            MapNode* nodes = g_MapNodes;
            MapNode* node = &nodes[n];
            if (node->next != 0xffff)
                nodes[node->next].prev = node->prev;
            if (node->prev != 0xffff)
                nodes[node->prev].next = node->next;
            else
                g_MapNodeFree = node->next;

            u32 at = map->cells[cell];
            if (at == 0xffff) {
                node->prev = 0xffff;
                node->next = 0xffff;
                map->cells[cell] = n;
            } else {
                at &= 0x7fff;
                while (nodes[at].kind != MAPNODE_STATIC_LIGHT && nodes[at].next != 0xffff)
                    at = nodes[at].next;
                if (nodes[at].kind != MAPNODE_STATIC_LIGHT) {
                    nodes[at].next = n;
                    node->prev = (u16)at;
                    node->next = 0xffff;
                } else {
                    node->prev = nodes[at].prev;
                    if (node->prev != 0xffff)
                        nodes[nodes[at].prev].next = n;
                    else
                        map->cells[cell] = n;
                    node->next = (u16)at;
                    nodes[at].prev = n;
                }
            }
            node->kind = MAPNODE_STATIC_LIGHT;
            node->unk_06 = (u16)cell;
            node->data = light;
            cell++;
        }
    }
    if (add == 0) {
        light->pos.x = light->pos.x * 2.0f;
        light->pos.y = light->pos.y * 2.0f;
        light->pos.z = light->pos.z * 2.0f;
        light->radius = light->radius * 2.0f;
    }
    return count;
}
RE_HOOK(0x004D2BA7, TileLight_AddToMap);

// 0x004d3101 (was TileLight_ApplyTile): colours of a copy outside the map: those of its owner,
// without dynamic lights; all-water tiles use the water template's.
void __cdecl TileLight_UpdateCopy(CachedTile* t)
{
    if (t->flags & TILEF_WATER) {
        t->patch.colors = (u8*)Water_TileLevel(t);
        return;
    }
    CachedTile* owner = &g_TilePool[t->owner];
    if ((owner->flags & TILEF_WATER) == 0 && (owner->flags & TILEF_NORMALS) > 0) {
        Tile_UpdateNormals(owner);
        TileLight_Bake(owner);
    }
    t->patch.colors = &owner->baked[0][0];
}
RE_HOOK(0x004D3101, TileLight_UpdateCopy);

// 0x004d3205: brings the vertex colours of a visible tile up to date: bakes it again when its
// detail level needs vertices that have no normals yet, then adds up to 8 dynamic lights (map
// nodes of kind 1 right behind the tile's own) in a per-frame buffer while there is room. Quirk kept: without room the
// tile's own baked colours are used even for an all-water tile.
void __cdecl TileLight_UpdateTile(CachedTile* t)
{
    if (t->flags & TILEF_COPY) {
        TileLight_UpdateCopy(t);
        return;
    }
    if ((t->flags & TILEF_WATER) == 0 && t->patch.lod < (t->flags & TILEF_NORMALS)) {
        Tile_UpdateNormals(t);
        TileLight_Bake(t);
        t->baked[0][3] = 1;
    }
    u8* base = &t->baked[0][0];
    if (t->flags & (TILEF_WATER | TILEF_SHORE))
        base = (u8*)Water_TileLevel(t);

    u32 n = g_MapNodes[t->mapNode].next;
    if (n == 0xffff || g_MapNodes[n].kind != MAPNODE_LIGHT) {
        t->patch.colors = base;
        return;
    }
    if (g_DynColorFree <= 0) {
        t->patch.colors = &t->baked[0][0];
        return;
    }
    g_DynColorFree--;
    u8* out = g_DynColorBuf + g_DynColorFree * 25 * 4;
    t->patch.colors = out;

    TileLightRec* lights[10];
    s32 count = 0;
    do {
        lights[count] = (TileLightRec*)g_MapNodes[n].data;
        count++;
        n = g_MapNodes[n].next;
    } while (n != 0xffff && g_MapNodes[n].kind == MAPNODE_LIGHT && count < 8);
    lights[count] = NULL;
    Tile_LightVertices(t, lights, out, base);
}
RE_HOOK(0x004D3205, TileLight_UpdateTile);

// ---------------------------------------------------------------------------------------------
// Tile area flags set by L3d_Load from level records (0x004d4c90, 0x004d4e2b; were
// L3d_ReadRecordA/B). The world rectangle x0..x1, z0..z1 is converted to map cells (2 units
// each, clamped to the map) and every cell gets a map bit and a bit in its tile record's flag
// byte (+2). Note the record flag is shared by every cell using that tile.

#define l3d_TileMap      RE_GLOBAL(0x00703FA0, u16*)
#define l3d_TileRecords  RE_GLOBAL(0x00703FA4, u8*)
#define l3d_BoxMinX      RE_GLOBAL(0x00703FC0, f32)
#define l3d_BoxMinZ      RE_GLOBAL(0x00703FCC, f32)
#define l3d_MapWidth     RE_GLOBAL(0x00703FD8, u16)
#define l3d_MapHeight    RE_GLOBAL(0x00703FDA, u16)

static void L3d_MarkTiles(f32 x0, f32 x1, f32 z0, f32 z1, u16 mapBit, u8 recBit)
{
    s32 cx0 = (s32)((x0 - l3d_BoxMinX) / 2.0f);
    if (cx0 < 0)
        cx0 = 0;
    s32 cx1 = (s32)((x1 - l3d_BoxMinX) / 2.0f);
    if (cx1 >= (s32)l3d_MapWidth)
        cx1 = l3d_MapWidth - 1;
    s32 cz0 = (s32)((z0 - l3d_BoxMinZ) / 2.0f);
    if (cz0 < 0)
        cz0 = 0;
    s32 cz1 = (s32)((z1 - l3d_BoxMinZ) / 2.0f);
    if (cz1 >= (s32)l3d_MapHeight)
        cz1 = l3d_MapHeight - 1;
    for (s32 z = cz0; z <= cz1; z++) {
        for (s32 x = cx0; x <= cx1; x++) {
            u16* cell = &l3d_TileMap[x + z * l3d_MapWidth];
            *cell |= mapBit;
            l3d_TileRecords[(*cell & 0x1fff) * 0x1e + 2] |= recBit;
        }
    }
}

// 0x004d4c90: map bit 0x8000, record flag 1.
void __cdecl L3d_MarkTiles8000(f32 x0, f32 x1, f32 z0, f32 z1)
{
    L3d_MarkTiles(x0, x1, z0, z1, 0x8000, 1);
}
RE_HOOK(0x004D4C90, L3d_MarkTiles8000);

// 0x004d4e2b: map bit 0x4000, record flag 2.
void __cdecl L3d_MarkTiles4000(f32 x0, f32 x1, f32 z0, f32 z1)
{
    L3d_MarkTiles(x0, x1, z0, z1, 0x4000, 2);
}
RE_HOOK(0x004D4E2B, L3d_MarkTiles4000);
