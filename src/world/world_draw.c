// world.c, second part (0x004d4fc6, 0x004d5543..0x004d72d7): the terrain object, the visible map
// cells, their level of detail and the patch list for the HAL.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
// Everything here that the original stores as f32 is `volatile f32`, so that it is rounded there;
// the rest stays in extended precision as in the original.
#include "tile_local.h"
#include "main/game_flags.h"
#include "main/viewport.h"
RE_VAR_DEF(0x00704030, 0x4, u8 *, g_DynColorBuf);
#ifdef RE_ENHANCEMENTS
#include "pc/option_pages.h"
#endif

RE_FUNC(0x0059E334, double, __cdecl, wd_sin, (double x));
RE_FUNC(0x0059E094, double, __cdecl, wd_cos, (double x));
RE_FUNC(0x0056E960, u8, __fastcall, wd_ClearObjectViewFlags, (HalObject* obj));
RE_FUNC(0x0046DB96, u16, __cdecl, wd_ObjCreate, (void* handler, void* params, s32 flags, s32 priority));
RE_FUNC(0x0046D80A, s32, __cdecl, wd_SendToList, (u16 list, s16 msg, void* data));
RE_FUNC(0x005685F0, void, __thiscall, wd_MtxPreScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568670, void, __thiscall, wd_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568580, void, __thiscall, wd_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x0056E9E0, u32, __fastcall, wd_SetFog, (u32 r, u32 g, u32 b, f32 start, f32 end));
RE_FUNC(0x0056EA60, u8, __fastcall, wd_EnableFog, (u8 on));
RE_FUNC(0x00573D40, u8, __cdecl, wd_IsRenderReady, (void));
RE_FUNC(0x0041E33C, u8, __cdecl, wd_TowCableIsIdle, (void));
RE_FUNC(0x0046C925, u32, __cdecl, wd_LevelFarTerrainFlags, (void));
RE_FUNC(0x0046C971, u32, __cdecl, wd_LevelNearTerrainFlags, (void));

// Map cell in view, linked by distance (sorted_pool entry).
typedef struct VisibleTile {
    struct VisibleTile* next;   // +0x00 farther
    struct VisibleTile* prev;   // +0x04 nearer
    f32 dist2;                  // +0x08 squared distance of the cell centre, in cells
    s32 col, row;               // +0x0c in the view grid
    CachedTile* tile;           // +0x14
} VisibleTile;
RE_LAYOUT32(VisibleTile, 0x18);
_Static_assert(sizeof(VisibleTile) == VISIBLE_TILE_SIZE, "VISIBLE_TILE_SIZE");

// The view grid: the map cells around the view pyramid, in rows of GRID_PITCH (64 in the original).
#define g_GridX       RE_GLOBAL(0x00650738, s32)            // map cell of grid column 0
#define g_GridZ       RE_GLOBAL(0x0065073C, s32)
#define g_GridCols    RE_GLOBAL(0x006508D4, s32)
#define g_GridRows    RE_GLOBAL(0x006508D8, s32)
#ifdef RE_ENHANCEMENTS
static s8 g_GridTop[GRID_PITCH * GRID_PITCH], g_GridBottom[GRID_PITCH * GRID_PITCH];
static VisibleTile* g_GridTiles[GRID_PITCH * GRID_PITCH];
s16 g_SpanLeftWide[GRID_PITCH + 8], g_SpanRightWide[GRID_PITCH + 8];
#else
#define g_GridTop     RE_ARRAY(0x006508E0, s8)              // height range of the pyramid over the cell,
#define g_GridBottom  RE_ARRAY(0x006518E0, s8)              // in sample steps; GRID_NONE outside
RE_VAR(0x0064C738, VisibleTile*[4096], g_GridTiles);
RE_VAR_DEF(0x0064C738, 0x4000, VisibleTile*[4096], g_GridTiles);
#endif
#define GRID_NONE  (-0x80)

#define g_ViewPyramid RE_ARRAY(0x00650898, HalVec3)         // [5] eye and far corners, in cells
#define g_ViewReach   RE_GLOBAL(0x00602714, f32)            // length of the pyramid's edges
#define g_WorldFogDist2 RE_GLOBAL(0x006528E4, f32)
#define g_FrameCount  RE_GLOBAL(0x00704FE4, u32)            // g_RenderFrameCount
#define g_DebugFlags  RE_GLOBAL(0x0070423C, u32)            // 0x10000000: show the area marks [I]

// Scan converts the edges of a face whose lowest vertex is a; `far` ends last. Returns the last
// row (from a's) of the left side, *right that of the right side.
static s32 Clip_ScanEdges(HalVec3* a, HalVec3* near, HalVec3* far, s32* right)
{
    long double dzFar = (long double)far->z - a->z;
    long double dzNear = (long double)near->z - a->z;
    if (dzFar != 0.0f && dzNear != 0.0f &&
        ((long double)far->x - a->x) / dzFar - ((long double)near->x - a->x) / dzNear >= 0.0f) {
        s32 left = World_ScanLeftEdge(a, near, 0);
        left = World_ScanLeftEdge(near, far, left);
        *right = World_ScanRightEdge(a, far, 0);
        return left;
    }
    s32 left = World_ScanLeftEdge(a, far, 0);
    *right = World_ScanRightEdge(a, near, 0);
    *right = World_ScanRightEdge(near, far, *right);
    return left;
}

// 0x004d5b20: enters one triangle of the view pyramid (grid coordinates) into g_GridBottom
// (normal up) or g_GridTop: per cell the plane's height at the corner where it is lowest (bottom)
// or highest (top), times `scale`, clamped to s8. Nearly vertical faces of small area are left out.
void __cdecl World_ClipSpan(HalVec3* a, HalVec3* b, HalVec3* c, f32 scale)
{
    while (a->z > b->z || a->z > c->z) {
        HalVec3* t = a;
        a = b;
        b = c;
        c = t;
    }
    HalVec3 ab, ac, n;
    ab.x = b->x - a->x;
    ab.y = b->y - a->y;
    ab.z = b->z - a->z;
    ac.x = c->x - a->x;
    ac.y = c->y - a->y;
    ac.z = c->z - a->z;
    hal_VecCross(&n, &ab, &ac);
    hal_VecNormalize(&n);
    if (!(n.y >= 0.2) && n.y > -0.2) {
        long double area = (long double)ab.z * ac.x - (long double)ab.x * ac.z;
        volatile f32 size = !(area >= 0.0f) ? -(f32)area : (f32)area;
        if (!(size >= 10.0f) && size > -10.0f)
            return;
    }
    volatile f32 d = (-(long double)a->x * n.x + -(long double)a->y * n.y) + -(long double)a->z * n.z;

    s32 right;
    s32 left = b->z > c->z ? Clip_ScanEdges(a, c, b, &right) : Clip_ScanEdges(a, b, c, &right);
    if (left != right)
        Assert_Fail("xa == xb", "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c", 0x1a6);

    s8* grid = n.y > 0.0f ? g_GridBottom : g_GridTop;
    s32 zEnd = Ftol(a->z) + left;
    s32 row = 0;
    for (s32 z = Ftol(a->z); z <= zEnd; z++, row++) {
        s32 xEnd = g_SpanRight[row];
        for (s32 x = g_SpanLeft[row]; x <= xEnd; x++) {
            volatile f32 h = -(long double)d / n.y;
            h = h - (long double)(n.x > 0.0f ? x + 1 : x) * n.x / n.y;
            h = h - (long double)(n.z > 0.0f ? z + 1 : z) * n.z / n.y;
            s32 step = Ftol((long double)h * scale);
            grid[z * GRID_PITCH + x] = (s8)(step > 127 ? 127 : step < -128 ? -128 : step);
        }
    }
}
RE_HOOK(0x004D5B20, World_ClipSpan);

// 0x004d57dc (was World_DrawPatches): sets up the view grid around the pyramid (eye, then the
// four far corners in order) and enters its six triangles. Quirk: no check against the grid's 64
// columns and rows.
void __cdecl World_CullCells(HalVec3* pts)
{
#ifdef RE_FIXES
    // A very wide screen or field of view makes the pyramid wider than the grid, which was written past its end.
    // Corners more than half a grid from the eye (pts[0]) are pulled in: only the farthest edge cells are lost.
    HalVec3 inside[5];
    const f32 reach = (GRID_PITCH - 2) / 2;
    for (s32 i = 0; i < 5; i++) {
        inside[i] = pts[i];
        if (inside[i].x > pts[0].x + reach)
            inside[i].x = pts[0].x + reach;
        else if (inside[i].x < pts[0].x - reach)
            inside[i].x = pts[0].x - reach;
        if (inside[i].z > pts[0].z + reach)
            inside[i].z = pts[0].z + reach;
        else if (inside[i].z < pts[0].z - reach)
            inside[i].z = pts[0].z - reach;
    }
    pts = inside;
#endif
    volatile f32 scale = 512.0f / g_WorldMap.heightScale;
    f32 minX = pts[0].x, maxX = minX;
    f32 minZ = pts[0].z, maxZ = minZ;
    for (s32 i = 1; i < 5; i++) {
        if (!(pts[i].x >= minX))
            minX = pts[i].x;
        else if (pts[i].x > maxX)
            maxX = pts[i].x;
        if (!(pts[i].z >= minZ))
            minZ = pts[i].z;
        else if (pts[i].z > maxZ)
            maxZ = pts[i].z;
    }
    g_GridX = minX >= 0.0f ? Ftol(minX) : Ftol(minX) - 1;
    g_GridCols = maxX >= 0.0f ? Ftol(maxX) + 1 : Ftol(maxX);
    g_GridZ = minZ >= 0.0f ? Ftol(minZ) : Ftol(minZ) - 1;
    g_GridRows = maxZ >= 0.0f ? Ftol(maxZ) + 1 : Ftol(maxZ);
    HalVec3 p[5];
    for (s32 i = 0; i < 5; i++) {
        p[i].x = pts[i].x - (long double)g_GridX;
        p[i].y = pts[i].y;
        p[i].z = pts[i].z - (long double)g_GridZ;
    }
    g_GridCols -= g_GridX;
    g_GridRows -= g_GridZ;
    for (s32 z = 0; z < g_GridRows; z++) {
        for (s32 x = 0; x < g_GridCols; x++) {
            g_GridBottom[z * GRID_PITCH + x] = GRID_NONE;
            g_GridTop[z * GRID_PITCH + x] = GRID_NONE;
        }
    }
    World_ClipSpan(&p[0], &p[1], &p[2], scale);
    World_ClipSpan(&p[0], &p[2], &p[3], scale);
    World_ClipSpan(&p[0], &p[3], &p[4], scale);
    World_ClipSpan(&p[0], &p[4], &p[1], scale);
    World_ClipSpan(&p[1], &p[4], &p[3], scale);
    World_ClipSpan(&p[3], &p[2], &p[1], scale);
}
RE_HOOK(0x004D57DC, World_CullCells);

// Inserts e into the distance list next to `cur`, the entry added before it. *last: farthest.
static void Visible_Insert(VisibleTile* e, VisibleTile* cur, VisibleTile** last)
{
    if (e->dist2 > cur->dist2) {
        while (cur->next != NULL && e->dist2 > cur->next->dist2)
            cur = cur->next;
        e->next = cur->next;
        if (e->next != NULL)
            e->next->prev = e;
        else
            *last = e;
        e->prev = cur;
        cur->next = e;
    } else {
        while (cur->prev != NULL && !(e->dist2 >= cur->prev->dist2))
            cur = cur->prev;
        e->prev = cur->prev;
        if (e->prev != NULL)
            e->prev->next = e;
        e->next = cur;
        cur->prev = e;
    }
}

// 0x004d63ff (was World_BuildPatch): gets the cached tiles of all cells whose heights overlap the
// pyramid's range, places their patches relative to `centre` and sorts them by distance. Returns
// the farthest (or NULL). Cells outside the map use the nearest edge tile for the height test.
// Quirk: when g_WorldMaxTiles is reached, the rest of each row keeps last frame's g_GridTiles.
VisibleTile* __cdecl World_CollectTiles(HalVec3* eye, HalVec3* centre)
{
    s32 width = g_WorldMap.width;
    s32 height = g_WorldMap.height;
    s32 cols = g_GridCols;
    s32 rows = g_GridRows;
    s32 outside = 0;    // the grid extends past the map
    u16* cell;
    volatile f32 dz = ((long double)g_GridZ - eye->z) + 0.5f;
    VisibleTile* cur = NULL;
    VisibleTile* last = NULL;
    s32 count = 0;
    if (g_GridX < 0) {
        cell = g_WorldMap.tiles;
        outside = 1;
    } else if (g_GridX >= width) {
        cell = g_WorldMap.tiles + width - 1;
        outside = 1;
    } else {
        cell = g_WorldMap.tiles + g_GridX;
    }
    if (g_GridZ >= height) {
        cell += width * (height - 1);
        outside = 1;
    } else if (g_GridZ < 0) {
        outside = 1;
    } else {
        cell += width * g_GridZ;
    }
    if (g_GridX + g_GridCols >= width)
        outside = 1;
    if (g_GridZ + g_GridRows >= height)
        outside = 1;

    for (s32 row = 0; row < rows; row++, dz = dz + 1.0f) {
        volatile f32 dx = ((long double)g_GridX - eye->x) + 0.5f;
        for (s32 col = 0; col < cols; col++, dx = dx + 1.0f) {
            s32 g = row * GRID_PITCH + col;
            if (g_GridTop[g] == GRID_NONE && g_GridBottom[g] == GRID_NONE) {
                g_GridTiles[g] = NULL;
            } else {
                TileRec* rec = &g_WorldMap.recs[*cell & 0x1fff];
                if (rec->minH > g_GridTop[g] || rec->maxH < g_GridBottom[g]) {
                    g_GridBottom[g] = 0x7f;
                    g_GridTop[g] = 0x7f;
                    g_GridTiles[g] = NULL;
                } else {
                    VisibleTile* e = &g_SortedPool[count];
                    count++;
                    if (count >= g_WorldMaxTiles)
                        break;
                    e->tile = TileCache_Get(col + g_GridX, row + g_GridZ, 1);
                    if (e->tile != NULL) {
                        e->dist2 = (long double)dx * dx + (long double)dz * dz;
                        e->col = col;
                        e->row = row;
                        TileCache_Touch(e->tile, 1.0f);
                    }
                    if (e->tile == NULL) {
                        count--;
                        g_GridBottom[g] = 0x7e;
                        g_GridTop[g] = 0x7e;
                        g_GridTiles[g] = NULL;
                    } else {
                        g_GridTiles[g] = e;
                        HeightPatch* p = &e->tile->patch;
                        p->x = (s16)Ftol((((long double)(col + g_GridX) * 2.0f + g_WorldMap.boxMinX) - centre->x) *
                                         512.0f / 2.0f);
                        p->z = (s16)Ftol((((long double)(row + g_GridZ) * 2.0f + g_WorldMap.boxMinZ) - centre->z) *
                                         512.0f / 2.0f);
                        p->y = 0;
                        p->lod = 0;
                        if (cur == NULL) {
                            last = e;
                            e->prev = NULL;
                            e->next = NULL;
                        } else {
                            Visible_Insert(e, cur, &last);
                        }
                        cur = e;
                    }
                }
            }
            if (!outside || (col + g_GridX >= 0 && col + g_GridX + 1 < width))
                cell++;
        }
        // First cell of the next row.
        if (!outside) {
            cell += width - cols;
        } else {
            if (g_GridX < 0)
                cell = g_WorldMap.tiles;
            else if (g_GridX >= width)
                cell = g_WorldMap.tiles + width - 1;
            else
                cell = g_WorldMap.tiles + g_GridX;
            if (g_GridZ + row + 1 >= height)
                cell += width * (height - 1);
            else if (g_GridZ + row >= 0)
                cell += width * (g_GridZ + row + 1);
        }
    }
    return last;
}
RE_HOOK(0x004D63FF, World_CollectTiles);

static void Patch_SetLod(HeightPatch* p, u8 lod, u16 morph)
{
    p->lod = lod;
    for (s32 i = 0; i < 4; i++)
        p->edgeLod[i] = lod;
    for (s32 i = 0; i < 5; i++)
        p->morph[i] = morph;
}

static void Tile_SetColor(CachedTile* t, s32 vertex, u8 r, u8 g, u8 b)
{
    t->baked[vertex][0] = r;
    t->baked[vertex][1] = g;
    t->baked[vertex][2] = b;
}

static bool Grid_IsCoarse(s32 row, s32 col)
{
    VisibleTile* e = g_GridTiles[row * GRID_PITCH + col];
    return e != NULL && e->tile->patch.lod == 2;
}

enum { EDGE_LEFT, EDGE_RIGHT, EDGE_UP, EDGE_DOWN };     // HeightPatch.edgeLod, morph + 1

// Gives the shared edge of p and the neighbouring cell the coarser settings of the two.
static void Patch_MatchEdge(HeightPatch* p, s32 edge, VisibleTile* neighbour, s32 edge2)
{
    if (neighbour == NULL)
        return;
    HeightPatch* q = &neighbour->tile->patch;
    if (q->lod < p->lod) {
        q->edgeLod[edge2] = p->edgeLod[edge];
        q->morph[1 + edge2] = p->morph[1 + edge];
    } else {
        p->edgeLod[edge] = q->edgeLod[edge2];
        p->morph[1 + edge] = q->morph[1 + edge2];
    }
}

// 0x004d6a50 (was World_DrawTiles): picks the level of detail of every visible tile from the
// distance table, updates water and lighting, and links the patches for the HAL, `list` = the
// farthest first. The patches within g_WorldFogDist2 are cut off into a list of their own,
// *nearList (not written when there are none). Returns a cost: 1 to 3 per tile.
s32 __cdecl World_LinkPatches(VisibleTile* list, HeightPatch** nearList)
{
    HeightPatch* cut = NULL;
    if (list == NULL)
        return 0;
    s32 range = 0;              // between g_WorldDetailTab[range] and [range + 1]
    VisibleTile* fullEnd = NULL;    // the tiles nearer than this one are at full detail
#ifdef RE_ENHANCEMENTS
    const int fullDetail = option_FullDetail();
#endif
    while (!(list->dist2 >= g_WorldDetailTab[range + 1]))
        range++;

    s32 cost = 0;
    VisibleTile* e = list;
    for (;; e = e->prev) {
        CachedTile* t = e->tile;
        HeightPatch* p = &t->patch;
        u16 flags = t->flags;
        while (!(e->dist2 >= g_WorldDetailTab[range + 1])) {
            range++;
            if (range == 3)
                fullEnd = e->next;
        }
        u8 lod;
        volatile f32 morph = 0.0f;
        switch (range) {
        case 0:
            cost += 1;
            lod = 2;
            break;
        case 1:
        case 2:
            cost += 2;
            lod = 1;
            break;
        default:
            cost += 3;
            lod = 0;
            break;
        }
        if (range == 1 || range == 3)
            morph = ((long double)e->dist2 - g_WorldDetailTab[range + 1]) /
                    ((long double)g_WorldDetailTab[range] - g_WorldDetailTab[range + 1]);
#ifdef RE_ENHANCEMENTS
        // Full detail (video page): the hills no longer change shape as they come nearer. The tiles an area mark makes
        // coarse stay so (below): finer, their edges do not meet their neighbours'.
        if (fullDetail) {
            lod = 0;
            morph = 0.0f;
        }
#endif
        if (flags & TILEF_AREA4) {
            lod = 1;
            morph = 0.0f;
            if (g_DebugFlags & CTRLF_SHOW_AREAS) {
                t->baked[24][2] = 0;
                t->baked[24][1] = 0;
                t->baked[20][2] = 0;
                t->baked[20][0] = 0;
                t->baked[4][2] = 0;
                t->baked[4][0] = 0;
                t->baked[0][2] = 0;
                t->baked[0][1] = 0;
            }
        } else if (flags & TILEF_AREA8) {
            lod = 2;
            if (g_DebugFlags & CTRLF_SHOW_AREAS) {
                Tile_SetColor(t, 0, 0xff, 0xff, 0xff);
                Tile_SetColor(t, 4, 0, 0, 0);
                Tile_SetColor(t, 20, 0xff, 0xff, 0);
                Tile_SetColor(t, 24, 0xff, 0, 0xff);
            }
        }
        Patch_SetLod(p, lod, lod == 2 ? 0 : (u16)Ftol((long double)morph * 65535.0f));
        if (t->flags & (TILEF_WATER | TILEF_SHORE))
            Water_DrawTile(t);
        TileLight_UpdateTile(t);
        if (e->prev == NULL) {
            p->next = NULL;
            break;
        }
        HeightPatch* q = &e->prev->tile->patch;
        q->prev = p;
        p->next = q;
        if (cut == NULL && !(e->dist2 >= g_WorldFogDist2)) {
            q->prev = NULL;
            p->next = NULL;
            cut = q;
            *nearList = q;
        }
    }

    // Full detail tiles next to a coarsest one (an area mark) get the middle level.
#ifdef RE_ENHANCEMENTS
    if (fullDetail)
        fullEnd = NULL;   // all tiles are at full detail
#endif
    for (; e != fullEnd; e = e->next) {
        HeightPatch* p = &e->tile->patch;
        if (p->lod != 0)
            continue;
        if ((e->row > 0 && Grid_IsCoarse(e->row - 1, e->col)) ||
            (e->row < g_GridRows - 1 && Grid_IsCoarse(e->row + 1, e->col)) ||
            (e->col > 0 && Grid_IsCoarse(e->row, e->col - 1)) ||
            (e->col < g_GridCols - 1 && Grid_IsCoarse(e->row, e->col + 1)))
            Patch_SetLod(p, 1, 0);
    }

    for (e = list; e != NULL; e = e->prev) {
        HeightPatch* p = &e->tile->patch;
        VisibleTile** g = &g_GridTiles[e->row * GRID_PITCH + e->col];
        if (e->row > 0)
            Patch_MatchEdge(p, EDGE_UP, g[-GRID_PITCH], EDGE_DOWN);
        if (e->col > 0)
            Patch_MatchEdge(p, EDGE_LEFT, g[-1], EDGE_RIGHT);
    }
    list->tile->patch.prev = NULL;
    return cost;
}
RE_HOOK(0x004D6A50, World_LinkPatches);

// 0x004d5543: the terrain patches seen by viewport 0 with a field of view of fovDeg (widened by 4
// degrees). centre gets the origin of their coordinates: the whole cell at the eye, at height 0.
// Returns the far patches, *nearList the near ones (World_LinkPatches); NULL when none is visible.
HeightPatch* __cdecl World_Draw(HalVec3* centre, HeightPatch** nearList, f32 fovDeg)
{
    HalMatrix* cam = &g_ViewCamera->view;
    World_AgeTiles();
    g_DynColorFree = g_DynColorMax;
    g_DynColorBuf = g_DynColorBufs[g_FrameCount & 1];

    HalVec3* pts = g_ViewPyramid;
    pts[0].x = ((long double)cam->t.x - g_WorldMap.origin.x) / 2.0f;
    pts[0].y = ((long double)cam->t.y - g_WorldMap.origin.y) / 2.0f;
    pts[0].z = ((long double)cam->t.z - g_WorldMap.origin.z) / 2.0f;

    volatile f32 fov = (long double)fovDeg + 4.0f;
    HalVec3 v;
    v.x = -4.0f * g_ViewScale;
    v.y = -3.0f;
    volatile f32 half = (long double)fov / 2.0f * 3.1415927f / 180.0f;
    volatile double s = wd_sin((double)((long double)fov / 2.0f * 3.1415927f / 180.0f));
    half = s / (long double)wd_cos((double)half);
    v.z = 3.0f / (long double)half;
    half = wd_sin((double)((90.0f - (long double)fov / 2.0f) * 3.1415927f / 180.0f));
    g_ViewReach = (long double)g_WorldViewDist * g_ViewScale / half;
    hal_VecNormalize(&v);
    v.x = v.x * g_ViewReach;
    v.y = v.y * g_ViewReach;
    v.z = v.z * g_ViewReach;
#ifdef RE_ENHANCEMENTS
    v.x = v.x * (RE_GLOBAL(0x007907e8, f32) * 0.75f);   // g_halAspect: the same depth, wider
#endif

    HalMatrix m = *cam;
    m.t = pts[0];
    hal_MtxTransformPoint(&m, &v, &pts[1]);
    v.x = -v.x;
    hal_MtxTransformPoint(&m, &v, &pts[2]);
    v.y = -v.y;
    hal_MtxTransformPoint(&m, &v, &pts[3]);
    v.x = -v.x;
    hal_MtxTransformPoint(&m, &v, &pts[4]);

    centre->x = (f32)Ftol((long double)g_WorldMap.origin.x / 2.0f + pts[0].x) * 2.0f;
    centre->z = (f32)Ftol((long double)g_WorldMap.origin.z / 2.0f + pts[0].z) * 2.0f;
    centre->y = g_WorldMap.origin.y;
    World_CullCells(pts);
    VisibleTile* list = World_CollectTiles(pts, centre);
    if (list == NULL)
        return NULL;
    World_LinkPatches(list, nearList);
    return &list->tile->patch;
}
RE_HOOK(0x004D5543, World_Draw);

// ---------------------------------------------------------------------------------------------
// The terrain object.

typedef struct WorldVars {
    HalNode   node;         // +0x00 scaled so that heights are in sample steps
    HalObject farObj;       // +0x4c patches beyond g_WorldFogDist2
    HalObject nearObj;      // +0x90 the others
    u16       skyObj;       // +0xd4 Sky_Handler's object
    s32       frames;       // +0xd8 frames drawn
    HalVec3   lastDir;      // +0xdc view direction of the last frame
} WorldVars;
_Static_assert(sizeof(void*) != 4 || (sizeof(WorldVars) == 0xe8), "WorldVars");


#define g_UpgradeFlags704240 RE_GLOBAL(0x00704240, u32)
#define g_LoopFlags          RE_GLOBAL(0x00704D24, u32)
#define g_PlayerDying        RE_GLOBAL(0x00704FED, u8)

static void World_InitObject(HalObject* o, u32 flags)
{
    o->flags = flags;
    o->lights = NULL;
    o->numNormals = 0;
    o->numVerts = 0;
    o->prims = NULL;
    o->normals = NULL;
    o->verts = NULL;
    wd_ClearObjectViewFlags(o);
}

// While the view direction rests, renders the terrain (object quality bits) and the HUD flags
// differently from when it turns. [I]
static void World_UpdateQuality(WorldVars* w)
{
    HalVec3 dir;
    dir.x = g_ViewCamera->view.m[2];
    dir.y = g_ViewCamera->view.m[5];
    dir.z = g_ViewCamera->view.m[8];
    hal_VecNormalize(&dir);
    if (hal_VecDot(&dir, &w->lastDir) >= 0.9999f) {
        g_HudFlags |= 0x11;
        g_GameFlags704fe8 &= ~0x11u;
        w->farObj.flags = (w->farObj.flags & 0xcfffffff) | 0x30000000;
        w->nearObj.flags = (w->farObj.flags & 0xcfffffff) | 0x30000000;    // quirk: not its own
    } else {
        g_GameFlags704fe8 |= 0x11;
        g_HudFlags &= ~0x11u;
        w->farObj.flags &= 0xcfffffff;
        w->nearObj.flags &= 0xcfffffff;
    }
    if (g_InFrontend == 0 && (g_HudFlags & 1) == 0 && !wd_TowCableIsIdle()) {
        g_HudFlags |= 0x11;
        g_GameFlags704fe8 &= ~0x11u;
    }
}

// 0x004d4fc6: message 1 creates the terrain's HAL objects and the sky object, 4 draws the terrain
// (all levels but 10) and the sky, and sets the fog.
s32 __cdecl World_Handler(GameObj* obj, s16 msg, DrawMsgArgs* data)
{
    WorldVars* w = obj->mem;
    switch ((u16)msg) {
    case 1:
        w = gsys_malloc(sizeof(WorldVars), 0);
        obj->mem = w;
        if (w == NULL)
            Assert_Fail("wv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world.c", 0x788);
        w->farObj.next = &w->nearObj;
        w->farObj.source = NULL;
        w->farObj.prev = NULL;
        World_InitObject(&w->farObj, wd_LevelFarTerrainFlags() | HALOBJ_HEIGHTMAP | HALOBJ_NOZWRITE);
        w->nearObj.next = NULL;
        w->nearObj.prev = &w->farObj;
        w->nearObj.source = NULL;
        World_InitObject(&w->nearObj, wd_LevelNearTerrainFlags() | HALOBJ_HEIGHTMAP | HALOBJ_NOZWRITE);
        w->node.children = NULL;
        w->node.parent = NULL;
        w->node.prev = NULL;
        w->node.next = NULL;
        w->node.objects = &w->farObj;
        w->node.unk_14 = 0;
        hal_MtxIdentity(&w->node.local);
        wd_MtxPreScale(&w->node.local, 1.0f, g_WorldMap.heightScale / 16.0f, 1.0f);
        w->frames = 0;
        w->skyObj = wd_ObjCreate((void*)RE_CODE(0x004CC990), NULL, 4, 100);      // Sky_Handler
        break;

    case 4: {
        HalVec3 centre;
        HeightPatch* patches;
        HeightPatch* nearList = NULL;
        if (g_CurrentLevel == 10) {
            g_WorldViewDist = 22.0f;
            patches = NULL;
        } else {
            patches = World_Draw(&centre, &nearList, data->view->fovDeg);
        }
        w->nearObj.prims = nearList;
        World_UpdateLod(data->view);
        HalView* view = data->view;
        wd_SetFog(g_WorldFogColor[0], g_WorldFogColor[1], g_WorldFogColor[2],
                  (f32)((long double)view->zFar * g_WorldFogBase),
                  (f32)(32.0f / (view->zFar - (long double)view->zFar * g_WorldFogBase)));
        wd_EnableFog(1);
        if (g_InFrontend != 1) {
            w->frames++;
            if (w->frames > 4 && (g_UpgradeFlags704240 & GAMEF_HIGH_RES) == 0 && (g_LoopFlags & LOOP_PAUSED) == 0 && g_PlayerDying == 0)
                World_UpdateQuality(w);
        }
        w->lastDir.x = g_ViewCamera->view.m[2];
        w->lastDir.y = g_ViewCamera->view.m[5];
        w->lastDir.z = g_ViewCamera->view.m[8];
        hal_VecNormalize(&w->lastDir);
        if (patches != NULL) {
            w->farObj.prims = patches;
            wd_MtxSetScale(&w->node.local, 1.0f, g_WorldMap.heightScale / 16.0f, 1.0f);
            wd_MtxAddTranslation(&w->node.local, centre.x, centre.y, centre.z);
            w->node.next = *data->drawList[VPLIST_SECOND];
            if (w->node.next != NULL)
                w->node.next->prev = &w->node;
            *data->drawList[VPLIST_SECOND] = &w->node;
            w->node.prev = NULL;
        }
        if (g_InFrontend != 1 || g_CurrentLevel != 0x13)
            wd_SendToList(w->skyObj, 4, data);
        wd_IsRenderReady();     // twice, with the two flag words in ecx (a stub in this build)
        wd_IsRenderReady();
        break;
    }
    }
    return 1;
}
RE_HOOK(0x004D4FC6, World_Handler);
