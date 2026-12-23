// RE_EDITOR: the level's terrain as the editor changes it. Not original code.
//
// The map "<level>/hmp" (world/tile_local.h, MapFile) gives each 2-unit cell a tile record of 5x5 height samples 0.5
// units apart, shared by every cell that looks the same (some 3,500 records for up to 10,000 cells; at most 8,192 can be
// named). The editor keeps one grid of all the samples, (width * 4 + 1) x (height * 4 + 1), where neighbouring cells
// share their edges, and the tile code (texture) of each cell. An edit makes the records of the cells it touches anew
// from the grid, reusing an equal record where there is one; the game's map is pointed at the editor's copy of the
// records and the cached tiles of those cells are made again (heights, normals, light), so the change is seen at once.
// Saved, the file is the original with its records appended to: unchanged cells keep their records byte for byte.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "world/tile_local.h"
#include "editor/editor.h"
#include "editor/editor_terrain.h"

u8* ed_ReadResource(const char* path, u32* size);   // editor.c

enum { REC_SIZE = 0x1e, MAX_RECS = 0x2000, HASH_SIZE = 0x4000 };

static struct {
    int level;              // -1: none loaded
    u8* orig;               // the file as read (never changed)
    u32 origSize;
    u32 origRecs;           // records in the file
    int w, h, gw, gh;       // cells; samples
    float minX, minZ, base, step;   // world: corner, height 0, height of one sample step
    float* grid;            // gw * gh sample heights, in steps (fractions while brushing)
    u16* code;              // per cell: tile code (texture), 0xffff none
    u16* fileRec;           // per cell: its record in the file
    u8* edited;             // per cell: made anew from the grid
    u8* recs;               // the live records (the game's map points here): the file's, then new ones
    u32 numRecs;
    u16 hash[HASH_SIZE];    // record index + 1 by its bytes, 0 empty
    int changed;            // anything edited since the load or the last save
} T = {.level = -1};
static unsigned s_version = 1;   // counts the changes of the samples and codes (ter_Version)

unsigned ter_Version(void) { return s_version; }

static u32 RecHash(const u8* r)
{
    u32 h = 2166136261u;
    for (int i = 0; i < REC_SIZE; i++)
        h = (h ^ r[i]) * 16777619u;
    return h;
}

static void HashAdd(u32 index)
{
    u32 i = RecHash(T.recs + index * REC_SIZE) & (HASH_SIZE - 1);
    while (T.hash[i])
        i = (i + 1) & (HASH_SIZE - 1);
    T.hash[i] = (u16)(index + 1);
}

static void RefreshTile(CachedTile* t);

// The records no cell uses any more go (every pass of a brush leaves some): the file's stay where they are, the
// edited cells' are packed after them. The cached tiles point into the records: all are made again.
static void Compact(void)
{
    WorldMap* map = &world_hmap;
    u8* fresh = malloc((size_t)MAX_RECS * REC_SIZE);
    u16* remap = malloc((size_t)MAX_RECS * sizeof *remap);
    if (!fresh || !remap)
        return free(fresh), free(remap), (void)0;
    memcpy(fresh, T.recs, (size_t)T.origRecs * REC_SIZE);
    for (u32 i = 0; i < MAX_RECS; i++)
        remap[i] = 0xffff;
    for (u32 i = 0; i < T.origRecs; i++)
        remap[i] = (u16)i;
    u32 n = T.origRecs;
    for (int cell = 0; cell < T.w * T.h; cell++) {
        const u16 k = map->tiles[cell] & 0x1fff;
        if (remap[k] == 0xffff) {
            memcpy(fresh + n * REC_SIZE, T.recs + k * REC_SIZE, REC_SIZE);
            remap[k] = (u16)n++;
        }
        map->tiles[cell] = (u16)((map->tiles[cell] & 0xe000) | remap[k]);
    }
    memcpy(T.recs, fresh, (size_t)n * REC_SIZE);
    T.numRecs = n;
    memset(T.hash, 0, sizeof T.hash);
    for (u32 i = 0; i < n; i++)
        HashAdd(i);
    for (s32 i = 5; i < g_TilePoolCount; i++)
        if (cached_tiles_pool[i].mapNode != 0xffff)
            RefreshTile(&cached_tiles_pool[i]);
    free(fresh);
    free(remap);
}

// The index of a record equal to r, added when there is none; -1: no room.
static int RecFind(const u8* r)
{
    u32 i = RecHash(r) & (HASH_SIZE - 1);
    while (T.hash[i]) {
        const u32 k = T.hash[i] - 1u;
        if (memcmp(T.recs + k * REC_SIZE, r, REC_SIZE) == 0)
            return (int)k;
        i = (i + 1) & (HASH_SIZE - 1);
    }
    if (T.numRecs >= MAX_RECS - 1) {
        Compact();
        if (T.numRecs >= MAX_RECS - 1)
            return -1;
        return RecFind(r);
    }
    memcpy(T.recs + T.numRecs * REC_SIZE, r, REC_SIZE);
    HashAdd(T.numRecs);
    return (int)T.numRecs++;
}

void ter_Free(void)
{
    if (T.level >= 0 && world_map && world_hmap.recs == (TileRec*)T.recs)   // the game's map: its own records again
        world_hmap.recs = MapFile_Recs(world_map);
    free(T.orig);
    free(T.grid);
    free(T.code);
    free(T.fileRec);
    free(T.edited);
    free(T.recs);
    memset(&T, 0, sizeof T);
    T.level = -1;
}

int ter_Loaded(void) { return T.level >= 0; }
int ter_Changed(void) { return T.level >= 0 && T.changed; }

int ter_AnyEdited(void)
{
    if (T.level < 0)
        return 0;
    for (int i = 0; i < T.w * T.h; i++)
        if (T.edited[i])
            return 1;
    return 0;
}
int ter_Width(void) { return T.w; }
int ter_Height(void) { return T.h; }
int ter_RecordsUsed(void) { return (int)T.numRecs; }
int ter_RecordsMax(void) { return MAX_RECS - 1; }
int ter_NumCodes(void) { return T.orig ? ((const MapFile*)T.orig)->numCodes : 0; }

int ter_Load(int level)
{
    ter_Free();
    WorldMap* map = &world_hmap;
    char path[32];
    snprintf(path, sizeof path, "level/lv_%c/hmp", level < 10 ? '0' + level : 'a' + level - 10);
    u32 size;
    u8* file = ed_ReadResource(path, &size);
    if (!file || size < sizeof(MapFile) || !map->tiles || !map->recs)
        return free(file), 0;
    const MapFile* f = (const MapFile*)file;
    if (f->width != map->width || f->height != map->height || f->recsOfs + (u32)f->numRecs * REC_SIZE > size)
        return free(file), 0;
    T.orig = file;
    T.origSize = size;
    T.origRecs = f->numRecs;
    T.w = f->width;
    T.h = f->height;
    T.gw = T.w * 4 + 1;
    T.gh = T.h * 4 + 1;
    T.minX = f->minX;
    T.minZ = f->minZ;
    T.base = f->heightBase;
    T.step = f->heightScale;
    T.grid = calloc((size_t)T.gw * T.gh, sizeof *T.grid);
    T.code = malloc((size_t)T.w * T.h * sizeof *T.code);
    T.fileRec = malloc((size_t)T.w * T.h * sizeof *T.fileRec);
    T.edited = calloc((size_t)T.w * T.h, 1);
    T.recs = malloc((size_t)MAX_RECS * REC_SIZE);
    if (!T.grid || !T.code || !T.fileRec || !T.edited || !T.recs)
        return ter_Free(), 0;
    const u8* fileRecs = file + f->recsOfs;
    for (int cz = 0; cz < T.h; cz++)
        for (int cx = 0; cx < T.w; cx++) {
            const int cell = cx + cz * T.w;
            const u16 n = f->tiles[cell] & 0x1fff;
            T.fileRec[cell] = n;
            const TileRec* r = (const TileRec*)(fileRecs + n * REC_SIZE);
            T.code[cell] = r->anim;
            for (int j = 0; j < 5; j++)
                for (int i = 0; i < 5; i++)
                    T.grid[(cz * 4 + j) * T.gw + cx * 4 + i] = r->h[j * 5 + i];
        }
    // The live records start as the game's (World_Load has marked the flat ones, flag 1), at the same indices.
    memcpy(T.recs, map->recs, (size_t)T.origRecs * REC_SIZE);
    T.numRecs = T.origRecs;
    for (u32 i = 0; i < T.numRecs; i++)
        HashAdd(i);
    map->recs = (TileRec*)T.recs;
    T.level = level;
    return 1;
}

// World_Load's test: a record whose inner samples hardly differ from their neighbours is flat (flag 1).
static int Flat(const TileRec* r)
{
    int rough = 0;
    for (int z = 1; z < 4; z++)
        for (int x = 1; x < 4; x++) {
            const s8* h = &r->h[z * 5 + x];
            rough += abs(h[0] - h[-1]) + abs(h[0] - h[1]) + abs(h[0] - h[-5]) + abs(h[0] - h[5]);
        }
    return rough < 20;
}

// The record of a cell as the grid and its code have it; file: as saved (no flag 1, World_Load sets it).
static void MakeRec(int cx, int cz, TileRec* r, int file)
{
    const int cell = cx + cz * T.w;
    const TileRec* orig = (const TileRec*)(T.orig + ((const MapFile*)T.orig)->recsOfs + T.fileRec[cell] * REC_SIZE);
    memset(r, 0, sizeof *r);
    r->anim = T.code[cell];
    r->flags = orig->flags & ~1;   // water (8, 0x10) and the rest as they were
    int lo = 127, hi = -128;
    for (int j = 0; j < 5; j++)
        for (int i = 0; i < 5; i++) {
            float v = floorf(T.grid[(cz * 4 + j) * T.gw + cx * 4 + i] + 0.5f);
            const int s = v < -128 ? -128 : v > 127 ? 127 : (int)v;
            r->h[j * 5 + i] = (s8)s;
            lo = s < lo ? s : lo;
            hi = s > hi ? s : hi;
        }
    r->minH = (s8)lo;
    r->maxH = (s8)hi;
    if (!file && Flat(r))
        r->flags |= 1;
}

// A cached tile made again for its cell's record (as TileCache_Get and TileCache_Touch make one).
static void RefreshTile(CachedTile* t)
{
    WorldMap* map = &world_hmap;
    const int cx = t->x < 0 ? 0 : t->x >= T.w ? T.w - 1 : t->x;
    const int cz = t->z < 0 ? 0 : t->z >= T.h ? T.h - 1 : t->z;
    const int cell = cx + cz * T.w;
    const TileRec* rec = &map->recs[map->tiles[cell] & 0x1fff];
    if (!(t->flags & (TILEF_COPY | TILEF_WATER))) {   // its normals back to the pool (copies and water own none)
        for (int k = 0; k < 5 && t->norm[k] != 0; k++)
            cnorm_free[g_CnormFreeCount++] = t->norm[k];
    }
    for (int k = 0; k < 5; k++)
        t->norm[k] = 0;
    t->flags = (u16)(TILEF_NORMALS | (t->flags & TILEF_COPY));
    if (map->tiles[cell] & 0x8000)
        t->flags |= TILEF_AREA8;
    if (map->tiles[cell] & 0x4000)
        t->flags |= TILEF_AREA4;
    if (rec->flags & 8)
        t->flags |= TILEF_WATER;
    if (rec->flags & 0x10)
        t->flags |= TILEF_SHORE;
    t->midHeight = ((f32)rec->minH + (f32)(rec->maxH - rec->minH) / 2.0f) * map->heightScale / 256.0f / 2.0f;
    for (int k = 0; k < 4; k++)
        t->patch.edgeLod[k] = 0;
    t->patch.lod = 0;
    for (int k = 0; k < 5; k++)
        t->patch.morph[k] = 0;
    t->patch.heights = rec->h;
    t->baked[0][3] = 1;
    t->anim = rec->anim;
    t->patch.material = 0;
    if (t->anim != 0xffff) {
        u16 i = (u16)(t->anim << 1);
        if (map->tcache[i] & 0x8000)
            i = (u16)((map->tcache[i] & 0x7fff) << 1);
        t->patch.material = map->tcache[i | 1];
    }
}

void modern_RtHeightsChanged(void);   // bgfx_glue/modern_exec.c

int ter_ApplyCells(int x0, int z0, int x1, int z1)
{
    if (T.level < 0)
        return 0;
    WorldMap* map = &world_hmap;
    x0 = x0 < 0 ? 0 : x0;
    z0 = z0 < 0 ? 0 : z0;
    x1 = x1 >= T.w ? T.w - 1 : x1;
    z1 = z1 >= T.h ? T.h - 1 : z1;
    int full = 0;
    for (int cz = z0; cz <= z1; cz++)
        for (int cx = x0; cx <= x1; cx++) {
            TileRec r;
            MakeRec(cx, cz, &r, 0);
            const int cell = cx + cz * T.w;
            const int n = RecFind((const u8*)&r);
            if (n < 0) {
                full = 1;
                continue;
            }
            TileRec fileForm;   // edited: other than the file has it (an undo back to it is not)
            MakeRec(cx, cz, &fileForm, 1);
            const MapFile* f = (const MapFile*)T.orig;
            T.edited[cell] = memcmp(&fileForm, T.orig + f->recsOfs + T.fileRec[cell] * REC_SIZE, REC_SIZE) != 0;
            map->tiles[cell] = (u16)((map->tiles[cell] & 0x4000) | n | ((r.flags & 1) ? 0x8000 : 0));
        }
    // the tiles of these cells and their neighbours (whose normals reach across), and the copies outside the map
    for (s32 i = 5; i < g_TilePoolCount; i++) {
        CachedTile* t = &cached_tiles_pool[i];
        if (t->mapNode == 0xffff)
            continue;
        const int cx = t->x < 0 ? 0 : t->x >= T.w ? T.w - 1 : t->x;
        const int cz = t->z < 0 ? 0 : t->z >= T.h ? T.h - 1 : t->z;
        if (cx >= x0 - 1 && cx <= x1 + 1 && cz >= z0 - 1 && cz <= z1 + 1)
            RefreshTile(t);
    }
    modern_RtHeightsChanged();
    T.changed = 1;
    s_version++;
    return !full;
}

// ---- samples ----

void ter_WorldToSample(float x, float z, float* si, float* sj)
{
    *si = (x - T.minX) / 0.5f;
    *sj = (z - T.minZ) / 0.5f;
}

float ter_SampleWorldY(float steps) { return T.base + steps * T.step; }
float ter_Step(void) { return T.step; }

float ter_Sample(int i, int j)
{
    i = i < 0 ? 0 : i >= T.gw ? T.gw - 1 : i;
    j = j < 0 ? 0 : j >= T.gh ? T.gh - 1 : j;
    return T.grid[j * T.gw + i];
}

// The brush (editor_terrain.h, TerBrush) on the samples within its radius; dt the seconds it was held. The cells it
// touched are made anew. Returns 0 if the map ran out of records (some cells kept their old ones).
int ter_Brush(const TerBrush* b, float dt)
{
    if (T.level < 0)
        return 1;
    float ci, cj;
    ter_WorldToSample(b->x, b->z, &ci, &cj);
    const float r = b->radius / 0.5f;
    const int i0 = (int)floorf(ci - r), i1 = (int)ceilf(ci + r), j0 = (int)floorf(cj - r), j1 = (int)ceilf(cj + r);
    // raise: toward the sky, which is -y; a sample step is T.step of y
    const float up = T.step > 0 ? -1.0f : 1.0f;
    const float rate = b->strength * dt;   // world units a second at the centre
    float* before = NULL;
    if (b->mode == TER_SMOOTH) {   // reads the samples as they were, not as this pass leaves them
        before = malloc((size_t)(i1 - i0 + 3) * (j1 - j0 + 3) * sizeof *before);
        if (!before)
            return 1;
        for (int j = j0 - 1; j <= j1 + 1; j++)
            for (int i = i0 - 1; i <= i1 + 1; i++)
                before[(j - j0 + 1) * (i1 - i0 + 3) + (i - i0 + 1)] = ter_Sample(i, j);
    }
    int any = 0;
    for (int j = j0 < 0 ? 0 : j0; j <= j1 && j < T.gh; j++)
        for (int i = i0 < 0 ? 0 : i0; i <= i1 && i < T.gw; i++) {
            const float d = sqrtf((i - ci) * (i - ci) + (j - cj) * (j - cj)) / r;
            if (d >= 1.0f)
                continue;
            const float k = 0.5f + 0.5f * cosf(d * 3.14159265f);   // 1 at the centre, 0 at the rim
            float* s = &T.grid[j * T.gw + i];
            const float stepAbs = fabsf(T.step) > 1e-6f ? fabsf(T.step) : 1e-6f;
            switch (b->mode) {
            case TER_RAISE:
                *s += up * (b->lower ? -1.0f : 1.0f) * rate * k / stepAbs;
                break;
            case TER_SMOOTH: {
                const int w = i1 - i0 + 3;
                const float* p = &before[(j - j0 + 1) * w + (i - i0 + 1)];
                const float mean = (p[-1] + p[1] + p[-w] + p[w] + p[0] * 4.0f) / 8.0f;
                const float a = fminf(1.0f, b->strength * dt * k);
                *s += (mean - *s) * a;
                break;
            }
            case TER_FLATTEN: {
                const float target = (b->target - T.base) / T.step;
                const float a = fminf(1.0f, b->strength * dt * k * 2.0f);
                *s += (target - *s) * a;
                break;
            }
            }
            *s = *s < -128 ? -128 : *s > 127 ? 127 : *s;
            any = 1;
        }
    free(before);
    if (!any)
        return 1;
    // the cells whose samples moved (a sample on an edge is in two cells)
    return ter_ApplyCells((i0 - 1) / 4, (j0 - 1) / 4, (i1 + 1) / 4, (j1 + 1) / 4);
}

// ---- tile codes ----

int ter_CellAt(float x, float z, int* cx, int* cz)
{
    if (T.level < 0)
        return 0;
    *cx = (int)floorf((x - T.minX) / 2.0f);
    *cz = (int)floorf((z - T.minZ) / 2.0f);
    return *cx >= 0 && *cx < T.w && *cz >= 0 && *cz < T.h;
}

int ter_Code(int cx, int cz) { return T.level >= 0 ? T.code[cx + cz * T.w] : -1; }

int ter_Paint(float x, float z, float radius, int code)
{
    if (T.level < 0)
        return 1;
    const int x0 = (int)floorf((x - radius - T.minX) / 2.0f), x1 = (int)floorf((x + radius - T.minX) / 2.0f);
    const int z0 = (int)floorf((z - radius - T.minZ) / 2.0f), z1 = (int)floorf((z + radius - T.minZ) / 2.0f);
    int any = 0;
    for (int cz = z0 < 0 ? 0 : z0; cz <= z1 && cz < T.h; cz++)
        for (int cx = x0 < 0 ? 0 : x0; cx <= x1 && cx < T.w; cx++) {
            const float mx = T.minX + cx * 2.0f + 1.0f, mz = T.minZ + cz * 2.0f + 1.0f;   // the cell's middle
            if ((mx - x) * (mx - x) + (mz - z) * (mz - z) > radius * radius + 2.0f)
                continue;
            if (T.code[cx + cz * T.w] != (u16)code) {
                T.code[cx + cz * T.w] = (u16)code;
                any = 1;
            }
        }
    return any ? ter_ApplyCells(x0, z0, x1, z1) : 1;
}

// ---- undo ----

size_t ter_StateSize(void) { return T.level < 0 ? 0 : (size_t)T.gw * T.gh * sizeof(float) + (size_t)T.w * T.h * 2; }

void ter_SaveState(void* out)
{
    memcpy(out, T.grid, (size_t)T.gw * T.gh * sizeof(float));
    memcpy((u8*)out + (size_t)T.gw * T.gh * sizeof(float), T.code, (size_t)T.w * T.h * 2);
}

void ter_LoadState(const void* in)
{
    memcpy(T.grid, in, (size_t)T.gw * T.gh * sizeof(float));
    memcpy(T.code, (const u8*)in + (size_t)T.gw * T.gh * sizeof(float), (size_t)T.w * T.h * 2);
    ter_ApplyCells(0, 0, T.w - 1, T.h - 1);
}

// ---- the file ----

// The map as a file: the original with the cells' records, the new ones after the file's. malloc'ed.
u8* ter_Write(u32* size)
{
    if (T.level < 0)
        return NULL;
    const MapFile* f = (const MapFile*)T.orig;
    // records of the file: the original ones as they are, then those of the edited cells (without flag 1)
    u8* recs = malloc((size_t)MAX_RECS * REC_SIZE);
    u16* tiles = malloc((size_t)T.w * T.h * 2);
    if (!recs || !tiles)
        return free(recs), free(tiles), NULL;
    memcpy(recs, T.orig + f->recsOfs, (size_t)T.origRecs * REC_SIZE);
    u32 n = T.origRecs;
    for (int cell = 0; cell < T.w * T.h; cell++) {
        if (!T.edited[cell]) {
            tiles[cell] = T.fileRec[cell];
            continue;
        }
        TileRec r;
        MakeRec(cell % T.w, cell / T.w, &r, 1);
        u32 k;
        for (k = 0; k < n; k++)   // the file has few records: a plain search does
            if (memcmp(recs + k * REC_SIZE, &r, REC_SIZE) == 0)
                break;
        if (k == n) {
            if (n >= MAX_RECS - 1)
                return free(recs), free(tiles), NULL;
            memcpy(recs + n * REC_SIZE, &r, REC_SIZE);
            n++;
        }
        tiles[cell] = (u16)k;
    }
    // the records go where they were, now longer; what followed them after them
    const u32 recsEnd = f->recsOfs + T.origRecs * REC_SIZE;
    const u32 tail = T.origSize - recsEnd;
    *size = f->recsOfs + n * REC_SIZE + tail;
    u8* out = malloc(*size);
    if (!out)
        return free(recs), free(tiles), NULL;
    memcpy(out, T.orig, f->recsOfs);
    memcpy(out + f->recsOfs, recs, (size_t)n * REC_SIZE);
    memcpy(out + f->recsOfs + n * REC_SIZE, T.orig + recsEnd, tail);
    MapFile* o = (MapFile*)out;
    memcpy(o->tiles, tiles, (size_t)T.w * T.h * 2);
    o->numRecs = (u16)n;
    if (o->lightsOfs > f->recsOfs)   // the lights after the records: moved with them
        o->lightsOfs += (n - T.origRecs) * REC_SIZE;
    free(recs);
    free(tiles);
    return out;
}

void ter_Saved(void) { T.changed = 0; }
