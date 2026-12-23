// tile_cache.c (funcmap 0x004cf5e0..0x004d0920): cached terrain tiles.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "tile_local.h"
RE_VAR_DEF(0x00704018, 0x8, u8*[2], tile_dcol_bufs);
RE_VAR_DEF(0x00704034, 0x4, CachedTile *, cached_tiles_pool);
RE_VAR_DEF(0x00704024, 0x4, HalVec3 *, cnorm_pool);
RE_VAR_DEF(0x0070400C, 0x4, u16 *, cnorm_free);

static const char kTileCacheFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\tile_cache.c";

// 0x004cf5e0: allocates `count` cached tiles, two blocks of 5 normals per tile, and the two
// per-frame buffers for dynamically lit vertex colours (count / 10 tiles each).
void __cdecl TileCache_Init(s32 count)
{
    cached_tiles_pool = (CachedTile*)gsys_malloc(count * sizeof(CachedTile), 0);
    if (cached_tiles_pool == NULL)
        Assert_Fail("cached_tiles_pool != NULL", kTileCacheFile, 0x52);
    g_TilePoolCount = count;
    for (s32 i = 0; i < count; i++)
        cached_tiles_pool[i].index = (u16)i;
    for (s32 i = 5; i < count; i++) {
        CachedTile* t = &cached_tiles_pool[i];
        t->prev = (u16)(i - 1);
        t->next = (u16)(i + 1);
        t->mapNode = 0xffff;
        t->prevCopy = 0xffff;
        t->nextCopy = 0xffff;
        t->owner = 0xffff;
        t->patch.colors = &t->baked[0][0];
        t->patch.unk_15 = 0;
        t->patch.unk_2e = 0;
        t->patch.unk_20 = 5;
        t->patch.unk_22 = 0x80;
        for (s32 v = 0; v < 25; v++)
            t->baked[v][3] = 0xff;
        for (s32 k = 4; k >= 0; k--)
            t->norm[k] = 0;
    }
    cached_tiles_pool[5].prev = 3;
    cached_tiles_pool[count - 1].next = 4;
    for (s32 i = 0; i < 5; i++) {
        CachedTile* t = &cached_tiles_pool[i];
        t->next = i == 3 ? 5 : 0xffff;
        t->prev = i == 4 ? (u16)(count - 1) : 0xffff;
        t->prevCopy = 0xffff;
        t->nextCopy = 0xffff;
        t->owner = 0xffff;
    }

    g_CnormCount = count * 2;
#ifdef RE_ENHANCEMENTS
    // Full detail (video page, world_draw.c) needs all 5 blocks of every tile, not about 2 as the game's coarse far
    // tiles did: short of them the normals of the tile's middle came from block 0, unset, and far hills showed dark
    // squares. As many as the u16 block numbers allow (the editor's Far view has more tiles).
    g_CnormCount = count * 5 < 0xfffe / 5 ? count * 5 : 0xfffe / 5;
#endif
    cnorm_pool = (HalVec3*)gsys_malloc((g_CnormCount * 5 + 1) * sizeof(HalVec3), 0);
    if (cnorm_pool == NULL)
        Assert_Fail("cnorm_pool != NULL", kTileCacheFile, 0x8e);
    cnorm_free = (u16*)gsys_malloc(g_CnormCount * 2, 0);
    if (cnorm_free == NULL)
        Assert_Fail("cnorm_free != NULL", kTileCacheFile, 0x90);
    for (s32 i = 0; i < g_CnormCount; i++)
        cnorm_free[i] = (u16)(i * 5 + 1);
    g_CnormFreeCount = (u16)g_CnormCount;

    g_DynColorMax = count / 10;
    tile_dcol_bufs[0] = (u8*)gsys_malloc(g_DynColorMax * 25 * 4 * 2, 0);
    if (tile_dcol_bufs[0] == NULL)
        Assert_Fail("tile_dcol_bufs[0] != NULL", kTileCacheFile, 0x99);
    tile_dcol_bufs[1] = tile_dcol_bufs[0] + g_DynColorMax * 25 * 4;
}
RE_HOOK(0x004CF5E0, TileCache_Init);

// 0x004cf964
void __cdecl TileCache_Free(void)
{
    gsys_free(cached_tiles_pool);
    gsys_free(cnorm_pool);
    gsys_free(cnorm_free);
    gsys_free(tile_dcol_bufs[0]);
}
RE_HOOK(0x004CF964, TileCache_Free);

// 0x004cf997, 0x004cf99c, 0x004cf9a1: empty.
void __cdecl TileCache_Nop1(void) {}
RE_HOOK(0x004CF997, TileCache_Nop1);
void __cdecl TileCache_Nop2(void) {}
RE_HOOK(0x004CF99C, TileCache_Nop2);
void __cdecl TileCache_Nop3(void) {}
RE_HOOK(0x004CF9A1, TileCache_Nop3);

// 0x004cf9a6 (was TileCache_Build): the cached tile of map cell (x, z), NULL when the pool is
// exhausted. With useExisting it returns the tile already cached for the cell, if any; otherwise
// it takes the first reusable tile (list 3) that has no copies and detaches it from its old
// cell. The caller puts it in the map with TileCache_Touch. Cells outside the map go to
// TileCache_GetOutside.
// The original also tests the cell's tile number against 0xffff after masking it with 0x1fff,
// which is never true.
CachedTile* __cdecl TileCache_Get(s32 x, s32 z, s32 useExisting)
{
    WorldMap* map = &world_hmap;
    if (x < 0 || x >= (s32)map->width || z < 0 || z >= (s32)map->height)
        return TileCache_GetOutside(x, z);
    s32 cell = x + z * map->width;
    u16 n = map->omap[cell];
    if (n != 0xffff && (n & MAPCELL_CACHED) && useExisting != 0)
        return (CachedTile*)map_nodes_pool[n & MAPCELL_NODE].data;

    CachedTile* t = &cached_tiles_pool[cached_tiles_pool[3].next];
    while (t->nextCopy != 0xffff && t->owner == 0xffff)
        t = &cached_tiles_pool[t->next];
    if (t->index == 4 || g_MapNodeFree == 0xffff)
        return NULL;

    if (t->mapNode != 0xffff) {
        if (t->flags & TILEF_COPY) {
            if (t->prevCopy != 0xffff)
                cached_tiles_pool[t->prevCopy].nextCopy = t->nextCopy;
            if (t->nextCopy != 0xffff)
                cached_tiles_pool[t->nextCopy].prevCopy = t->prevCopy;
            for (s32 k = 0; k < 5; k++)
                t->norm[k] = 0;
        } else {
            // Unlink the map node (the tile's node is always the first of its cell).
            n = t->mapNode;
            MapNode* node = &map_nodes_pool[n];
            if (node->prev != 0xffff)
                map_nodes_pool[node->prev].next = node->next;
            else
                map->omap[t->x + t->z * map->width] = node->next;
            if (node->next != 0xffff)
                map_nodes_pool[node->next].prev = node->prev;
            map_nodes_pool[g_MapNodeFree].prev = n;
            node->next = g_MapNodeFree;
            g_MapNodeFree = n;
            if (t->flags & TILEF_WATER) {       // the blocks belong to the water template
                for (s32 k = 0; k < 5; k++)
                    t->norm[k] = 0;
            } else {
                for (s32 k = 0; k < 5 && t->norm[k] != 0; k++) {
                    cnorm_free[g_CnormFreeCount] = t->norm[k];
                    g_CnormFreeCount++;
                    t->norm[k] = 0;
                }
            }
        }
        t->mapNode = 0xffff;
    }

    t->x = (s16)x;
    t->z = (s16)z;
    const TileRec* rec = &map->recs[map->tiles[cell] & TILECELL_REC];
    s32 minH = rec->minH;
    s32 range = rec->maxH - rec->minH;
    t->midHeight = ((f32)minH + (f32)range / 2.0f) * map->heightScale / 256.0f / 2.0f;
    t->flags = TILEF_NORMALS;
    return t;
}
RE_HOOK(0x004CF9A6, TileCache_Get);

static s32 Clamp_Cell(s32 v, u16 size)
{
    return v < 0 ? 0 : v < (s32)size ? v : size - 1;
}

// 0x004cfe84 (was TileCache_Recurse): tile for a cell outside the map: a copy of the nearest
// edge tile (its owner), linked into the owner's chain of copies. The owner is created and
// marked as used if needed.
CachedTile* __cdecl TileCache_GetOutside(s32 x, s32 z)
{
    s32 cx = Clamp_Cell(x, world_hmap.width);
    s32 cz = Clamp_Cell(z, world_hmap.height);
    u16 n = world_hmap.omap[cx + cz * world_hmap.width];
    if (n == 0xffff || (n & MAPCELL_CACHED) == 0) {
        CachedTile* edge = TileCache_Get(cx, cz, 1);
        if (edge == NULL)
            return NULL;
        TileCache_Touch(edge, 1.0f);
        return TileCache_GetOutside(x, z);
    }
    CachedTile* owner = (CachedTile*)map_nodes_pool[n & MAPCELL_NODE].data;
    CachedTile* t;
    for (u16 i = owner->nextCopy; i != 0xffff; i = t->nextCopy) {
        t = &cached_tiles_pool[i];
        if (t->x == x && t->z == z)
            return t;
    }
    TileCache_Touch(owner, 1.0f);
    t = TileCache_Get(cx, cz, 0);
    if (t == NULL)
        return NULL;
    t->x = (s16)x;
    t->z = (s16)z;
    t->flags |= TILEF_COPY;
    t->nextCopy = owner->nextCopy;
    if (t->nextCopy != 0xffff)
        cached_tiles_pool[owner->nextCopy].prevCopy = t->index;
    t->owner = owner->index;
    t->prevCopy = t->owner;
    owner->nextCopy = t->index;
    return t;
}
RE_HOOK(0x004CFE84, TileCache_GetOutside);

// Moves the tile to the front of list 0 (used this frame).
static void Tile_MoveToFront(CachedTile* t)
{
    cached_tiles_pool[t->prev].next = t->next;
    t->next = cached_tiles_pool[0].next;
    if (t->next != 0xffff)
        cached_tiles_pool[t->next].prev = t->index;
    t->prev = 0;
    cached_tiles_pool[0].next = t->index;
}

// 0x004d01ca (was TileCache_Subdivide): marks the tile as used this frame and, the first time,
// enters it in the map. All callers pass use = 1; below 0.8 nothing happens unless the tile is
// in use already and use >= 0.5.
void __cdecl TileCache_Touch(CachedTile* t, f32 use)
{
    WorldMap* map = &world_hmap;
    if (!(use >= 0.8f) && (t->prev == 3 || !(use >= 0.5f)))
        return;
    if (t->mapNode != 0xffff) {
        if (t->next != 0xffff)
            cached_tiles_pool[t->next].prev = t->prev;
        Tile_MoveToFront(t);
        if (t->flags & TILEF_COPY)
            TileCache_Touch(&cached_tiles_pool[t->owner], 1.0f);
    } else {
        s32 cell = t->x + t->z * map->width;
        u16 n = g_MapNodeFree;
        cached_tiles_pool[t->next].prev = t->prev; // a free tile always has a successor
        Tile_MoveToFront(t);
        if (t->flags & TILEF_COPY) {
            CachedTile* owner = &cached_tiles_pool[t->owner];
            cell = owner->x + owner->z * map->width;
            t->mapNode = owner->mapNode;
            TileCache_Touch(owner, 1.0f);
        } else {
            t->owner = 0xffff;
            t->nextCopy = 0xffff;
            t->prevCopy = 0xffff;
            MapNode* node = &map_nodes_pool[n];
            if (node->next != 0xffff)
                map_nodes_pool[node->next].prev = node->prev;
            if (node->prev != 0xffff)
                map_nodes_pool[node->prev].next = node->next;
            else
                g_MapNodeFree = node->next;
            node->next = map->omap[cell];
            if (node->next != 0xffff)
                map_nodes_pool[map->omap[cell]].prev = n;
            node->prev = 0xffff;
            node->kind = MAPNODE_TILE;
            node->cell = (u16)cell;
            map->omap[cell] = n | MAPCELL_CACHED;
            node->data = t;
            t->mapNode = n;
        }
        TileRec* rec = &map->recs[map->tiles[cell] & TILECELL_REC];
        if (map->tiles[cell] & TILECELL_AREA8)
            t->flags |= TILEF_AREA8;
        if (map->tiles[cell] & TILECELL_AREA4)
            t->flags |= TILEF_AREA4;
        if (rec->flags & TILERECF_WATER)
            t->flags |= TILEF_WATER;
        if (rec->flags & TILERECF_SHORE)
            t->flags |= TILEF_SHORE;
        for (s32 k = 3; k >= 0; k--)
            t->patch.edgeLod[k] = 0;
        t->patch.lod = 0;
        for (s32 k = 4; k >= 0; k--)
            t->patch.morph[k] = 0;
        t->patch.heights = rec->h;
        t->baked[0][3] = 1;
        t->patch.material = 0;
        t->anim = rec->anim;
    }
    if (t->anim != 0xffff) {
        u16 i = (u16)(t->anim << 1);
        if (map->tcache[i] & TILECODE_REDIRECT)
            i = (u16)((map->tcache[i] & TILECODE_INDEX) << 1);
        t->patch.material = map->tcache[i | 1];
    }
}
RE_HOOK(0x004D01CA, TileCache_Touch);

// 0x004d079b: once per frame (World_AgeTiles): the tiles not used for two frames (list 2) are
// appended to the reusable list before sentinel 4, then lists 1 and 0 move down one age and list
// 0 starts empty. Ghidra gave it two arguments, but it reads none. The original leaves the pool
// pointer in eax; nobody uses it.
void* __cdecl TileCache_Age(void)
{
    CachedTile* t = cached_tiles_pool;
    u16 i = t[2].next;
    if (i != 0xffff) {
        t[i].prev = t[4].prev;
        t[t[4].prev].next = i;
        while (t[i].next != 0xffff)
            i = t[i].next;
        t[i].next = 4;
        t[4].prev = i;
    }
    for (s32 k = 2; k > 0; k--) {
        t[k].next = t[k - 1].next;
        if (t[k].next != 0xffff)
            t[t[k].next].prev = (u16)k;
    }
    t[0].next = 0xffff;
    return cached_tiles_pool;
}
RE_HOOK(0x004D079B, TileCache_Age);
