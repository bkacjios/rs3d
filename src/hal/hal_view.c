// HAL view compiler (hal/hal.c): 0x0056d110 hal_RenderView, 0x0056d4b0 hal_DrawBitmapList,
// 0x0056d580 hal_EmitBitmap.
//
// hal_RenderView builds the per-view "setup" DL (viewport, projection, clears, lights), walks the
// scene (hal_DrawNodeList) and records the 2D bitmap ranges of the view.
#include <string.h>
#include "re/hook.h"
#include "hal/hal.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

RE_FUNC(0x00569E70, HalDLBlock*, __cdecl, hal_DLAllocBlock, (void));
RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x0056A330, u8*, __fastcall, hal_EmitRenderMode, (u8* dl, u32 objFlags, HalView* view));
RE_FUNC(0x0056BEF0, u8*, __fastcall, hal_EmitOpaqueMaterial, (u8* dl, u16 mat, u32 objFlags, u32 flags));
RE_FUNC(0x0056BF40, u8*, __fastcall, hal_EmitTransMaterial, (u8* dl, u16 mat, u32 objFlags, u32 flags));
RE_FUNC(0x0056DDA0, u8*, __fastcall, hal_EmitClearRects, (u8* dl, u8 clearColor, u8 clearDepth));
RE_FUNC(0x0056DF80, u8*, __fastcall, hal_EmitBorders, (u8* dl));
RE_FUNC(0x0056D020, u8, __fastcall, hal_DrawNodeList,
        (HalNode* node, HalMatrix* parentModelView, HalMatrix* parentViewToModel, HalView* view));
RE_FUNC(0x00569880, u8, __fastcall, hal_MaterialGetTexSize, (u16 mat, u16* outW, u16* outH));
RE_FUNC(0x00568270, void, __fastcall, Mtx44_Perspective,
        (HalMatrix44* out, f32 fovDeg, f32 aspect, f32 zNear, f32 zFar));

#define g_halDLEnd         RE_GLOBAL(0x007ace80, u8*)
#define g_halFogStart      RE_GLOBAL(0x00743164, f32)
#define g_halSolidList     RE_ARRAY(0x0073dd20, HalSolidEntry)
#define g_halSolidCount    RE_GLOBAL(0x00743174, u32)
#define g_halViewIndex     RE_GLOBAL(0x0073d7bc, u32)
#define g_halViewRecords   RE_ARRAY(0x0073dc00, HalViewRecord)
#define g_halMatrixPoolCur RE_GLOBAL(0x0073d7c4, u8*) // advanced in bytes here (0x40 per projection)
#define g_halFrameParity   RE_GLOBAL(0x00790818, u8)
#define g_halFrameStamp    RE_GLOBAL(0x00790814, u32)
#define g_halWidth         RE_GLOBAL(0x007907e0, s16)
#define g_halHeight        RE_GLOBAL(0x007907e2, s16)
#define g_halBorderTop     RE_GLOBAL(0x007907e4, s16)
#define g_halModeHeight    RE_GLOBAL(0x007907e6, s16)
#define g_halAspect        RE_GLOBAL(0x007907e8, f32)
#define g_halClearEnable   RE_GLOBAL(0x0079081b, u8) // set by hal_SetBorderFlagA
#define g_halClearDepth    RE_GLOBAL(0x0079081c, u8)
#define g_halClearColour   RE_GLOBAL(0x0079081d, u8)
#define g_halClearPending  RE_GLOBAL(0x006d0220, u8)
#define g_halClipX0        RE_GLOBAL(0x00743170, s16)
#define g_halClipY0        RE_GLOBAL(0x0074317a, s16)
#define g_halClipX1        RE_GLOBAL(0x00743178, s16)
#define g_halClipY1        RE_GLOBAL(0x0074818c, s16)
#define g_halBitmapCount   RE_GLOBAL(0x0073dd00, u32)
#define g_halBitmapDL      RE_ARRAY(0x007481a0, u8*)  // first DL block of every bitmap this frame
#define g_halBitmapTrans   RE_ARRAY(0x00796760, void*) // per view: 32 bucket heads for translucent bitmaps
#define g_halBitmapNodeCnt RE_GLOBAL(0x007905d8, u32)
#define g_halBitmapNodes   RE_ARRAY(0x007905e0, u32)   // {next, dl} pairs

// 2D bitmap: a cols x rows grid of HAL materials drawn as screen-space rectangles.
typedef struct HalBitmap HalBitmap;
struct HalBitmap {
    HalBitmap* next;   // +0x00
    u32 unk_04;
    u16 cols;          // +0x08
    u16 rows;          // +0x0a
    u16* tiles;        // +0x0c material per tile, 0xffff = empty
    s16* positions;    // +0x10 per-tile (x, y) offsets when flags & 0x10
    u32 flags;         // +0x14 1 translucent, 2 own colour, 4 depth test, 8 depth write, 0x10 free tile positions,
                       //       0x20 point filter, 0xfc00000 render quality (as HalObject.flags)
    f32 x, y;          // +0x18 offset from the view centre
    f32 fog;           // +0x20 translucent bucket / fog start (flags & 0xc)
    f32 scaleX, scaleY;// +0x24
    u8 rgba[4];        // +0x2c
};


static inline u8* Reserve(u8* dl, u32 n)
{
    if (g_halDLEnd < dl + n) {
        *dl = DLOP_NEXT_BLOCK;
        HalDLBlock* b = hal_DLAllocBlock();
        dl = b->data;
        g_halDLEnd = b->data + 0xfff;
    }
    return dl;
}

static inline void PutF(u8* d, u32 off, f32 v) { memcpy(d + off, &v, 4); }
#ifdef RE_ENHANCEMENTS
// The 2D code (HUD, texts, reticles) stretches 4:3 positions and sizes over the width of the screen. On a wide screen they
// are narrowed to the 4:3 part in the middle: right proportions, and what is projected for 4:3 (reticles, lock marker) stays
// on its target. Pictures over the whole width (fades, wipes) stay as they are.
static void NarrowBitmap(HalBitmap* bm, const HalView* view)
{
    f32 left = 0.0f, right = 0.0f;
    bool any = false;
    const u16* pos = (bm->flags & 0x10) ? (const u16*)bm->positions : NULL;
    for (u32 row = 0, i = 0; row < bm->rows; row++) {
        f32 x = 0.0f;
        for (u32 col = 0; col < bm->cols; col++, i++) {
            u16 w = 0, h = 0;
            if (bm->tiles[i] == 0xffff)
                continue;
            hal_MaterialGetTexSize(bm->tiles[i], &w, &h);
            x = pos ? (f32)(s16)pos[i * 2] : (f32)(col * w);
            if (!any || x < left)
                left = x;
            if (!any || x + (f32)w > right)
                right = x + (f32)w;
            any = true;
        }
    }
    left = bm->x + left * bm->scaleX;
    right = bm->x + right * bm->scaleX;
    f32 half = (f32)view->width * 0.5f;
    if (left <= 1.0f - half && right >= half - 1.0f)
        return;
    f32 k = 1.3333334f / g_halAspect;
    bm->x *= k;
    bm->scaleX *= k;
}
#endif

static inline f32 Recip1(f32 n) { return (f32)(1.0L / (long double)n + 1.0L); }


// 0056d580: emit one 2D bitmap as a separate DL block (g_halBitmapDL / translucent bitmap
// buckets, drawn after the 3D lists): render mode, then one DLOP_RECT2D per non-empty tile.
// Tiles are laid out on a grid of the first tile's texture size scaled by scaleX/Y, or at the
// positions table when flags & 0x10 (then each tile uses its own texture size).
// u1/v1 = 1/size + 1 (a quirk: the texel-edge guard is added, not subtracted).
// Quirk: hal_MaterialGetTexSize does not write its outputs for untextured materials; the
// original passes its stale tile-size locals, which this port keeps (tileW/tileH persist).
void __fastcall hal_EmitBitmap(HalBitmap* bm, HalView* view)
{
#ifdef RE_ENHANCEMENTS
    HalBitmap narrow;
    if (g_halAspect > 1.334f) {
        narrow = *bm;
        NarrowBitmap(&narrow, view);
        bm = &narrow;
    }
#endif
    HalDLBlock* blk = hal_DLAllocBlock();
    u8* const start = blk->data;
    u8* dl = start;
    g_halDLEnd = blk->data + 0xfff;
    const u32 bf = bm->flags;
    u32 rm = 0x90000;
    if (!(bf & 4))
        rm = 0xb0000;
    if (!(bf & 8))
        rm |= 0x40000;
    if (bf & 0x20)
        rm |= 0x8000;
    rm |= bf & 0xfc00000;
    g_halFogStart = (bf & 0xc) ? bm->fog : -1.0f;

    dl = hal_EmitRenderMode(dl, rm, view);
    dl = Reserve(dl, 4);
    dl[0] = DLOP_CULL;
    dl[1] = 0;
    dl += 4;
    dl = Reserve(dl, 4);
    dl[0] = DLOP_SORT_PASS;
    dl[1] = 0;
    dl += 4;

    const int originX = (int)((f32)view->centerX + bm->x);
    const int originY = (int)((f32)view->centerY + bm->y);
    const bool freePos = (bf & 0x10) != 0;
    const bool trans = (bf & 1) != 0;
    u32 tileW = 0, tileH = 0; // [esp+0x10], [esp+0x14]
    f32 u1 = 0, v1 = 0;       // right/bottom texture coordinate

    if (!freePos) {
        // size and texture coordinates come from the first non-empty tile
        u32 i = 0;
        while (bm->tiles[i] == 0xffff)
            i++;
        hal_MaterialGetTexSize(bm->tiles[i], (u16*)&tileW, (u16*)&tileH);
        const u32 w = tileW & 0xffff, h = tileH & 0xffff;
        u1 = Recip1((f32)w);
        v1 = Recip1((f32)h);
        tileW = (u32)(int)((f32)w * bm->scaleX);
        tileH = (u32)(int)((f32)h * bm->scaleY);
    }

    if (!trans) {
        g_halBitmapDL[g_halBitmapCount] = start;
        g_halBitmapCount++;
    } else {
        // translucent bitmaps are bucketed by fog value (0..0x1f) and drawn with the 3D translucents
        u32 b = 0;
        if (bf & 0xc) {
            b = (u32)(int)(bm->fog * 256.0f * (1.0f / 1024.0f));
            if (b >= 0x20)
                b = 0x1f;
        }
        void** head = &g_halBitmapTrans[g_halViewIndex * 0x60 + b];
        u32* node = &g_halBitmapNodes[g_halBitmapNodeCnt * 2];
        g_halBitmapNodeCnt++;
        node[0] = (u32)(uintptr_t)*head;
        *head = node;
        node[1] = (u32)(uintptr_t)start;
    }

    u32 prevMat = 0xffff;
    u32 idx = 0;
    int y = originY;
    const u16* posIt = NULL;
    for (u32 row = 0; row < bm->rows; row++) {
        int x = originX;
        if (freePos)
            posIt = (const u16*)(bm->positions + idx * 2);
        for (u32 col = 0; col < bm->cols; col++) {
            u16 mat = bm->tiles[idx];
            if (mat != 0xffff) {
                if (mat != prevMat) {
                    dl = trans ? hal_EmitTransMaterial(dl, mat, rm, 0) : hal_EmitOpaqueMaterial(dl, mat, rm, 0);
                    prevMat = mat;
                }
                if (freePos) {
                    hal_MaterialGetTexSize(bm->tiles[idx], (u16*)&tileW, (u16*)&tileH);
                    u32 w = tileW & 0xffff, h = tileH & 0xffff;
                    if (!trans) {
                        u1 = Recip1((f32)w);
                        v1 = Recip1((f32)h);
                        tileW = (u32)(int)((f32)w * bm->scaleX);
                        tileH = (u32)(int)((f32)h * bm->scaleY);
                    } else {
                        tileW = (u32)(int)((f32)w * bm->scaleX);
                        if ((u16)tileW == 0)
                            tileW = 1;
                        tileH = (u32)(int)((f32)h * bm->scaleY);
                        if ((u16)tileH == 0)
                            tileH = 1;
                        u1 = Recip1((f32)(tileW & 0xffff));
                        v1 = Recip1((f32)(tileH & 0xffff));
                    }
                    x = (s16)((u16)(int)((f32)(s16)posIt[0] * bm->scaleX) + originX);
                    y = (s16)((u16)(int)((f32)(s16)posIt[1] * bm->scaleY) + originY);
                }
                const int sx = (s16)x, sy = (s16)y;
                dl = Reserve(dl, 0x28);
                dl[0] = DLOP_RECT2D;
                PutF(dl, 4, (f32)sx);
                PutF(dl, 8, (f32)sy);
                PutF(dl, 0xc, (f32)(int)((tileW & 0xffff) + sx));
                PutF(dl, 0x10, (f32)(int)((tileH & 0xffff) + sy));
                PutF(dl, 0x14, 0.0f);
                PutF(dl, 0x18, 0.0f);
                PutF(dl, 0x1c, u1);
                PutF(dl, 0x20, v1);
                if (bf & 2)
                    memcpy(dl + 0x24, bm->rgba, 4);
                else
                    memset(dl + 0x24, 0xff, 4);
                dl += 0x28;
            }
            posIt += 2;
            x += (int)tileW;
            idx++;
        }
        y += (int)tileH;
    }
    dl = Reserve(dl, 4);
    dl[0] = DLOP_END;
}
RE_HOOK(0x0056D580, hal_EmitBitmap);

// 0056d4b0: emit every bitmap of a list and record the [first, end) range of bitmap DLs in the
// view record (overlay 0: list at view+0xc -> fields +0xc/+0xe, overlay 1: view+8 -> +8/+0xa).
void __fastcall hal_DrawBitmapList(HalBitmap* list, HalView* view, u8 overlay)
{
    HalViewRecord* rec = &g_halViewRecords[g_halViewIndex];
    u16* first = overlay ? &rec->bitmapFirstA : &rec->bitmapFirst;
    u16* end = overlay ? &rec->bitmapEndA : &rec->bitmapEnd;
    if (!list) {
        *first = 0;
        *end = 0;
        return;
    }
    *first = (u16)g_halBitmapCount;
    for (; list; list = list->next)
        hal_EmitBitmap(list, view);
    *end = (u16)g_halBitmapCount;
}
RE_HOOK(0x0056D4B0, hal_DrawBitmapList);

// 0056d110: compile one view (called once per viewport per frame). Records the view's solid list
// range, emits the view-setup DL (begin view, screen rect, projection, clears/borders, viewport,
// view lights), draws the scene tree and the bitmap lists, then bumps the view index and frame
// stamp. Returns 0 if drawing the scene failed.
u8 __fastcall hal_RenderView(HalView* view)
{
    u8 ok = 1;
    const int hw = view->width / 2, hh = view->height / 2;
    g_halClipX0 = (s16)(view->centerX - hw);
    g_halClipX1 = (s16)(hw + view->centerX - 1);
    g_halClipY0 = (s16)((s16)(view->centerY - hh) + g_halBorderTop);
    g_halClipY1 = (s16)(hh + view->centerY - 1 + g_halBorderTop);

    HalDLBlock* blk = hal_DLAllocBlock();
    u8* dl = blk->data;
#ifdef RE_FIXES
    // The only entry of the list taken without the check the others make: a full list was written one past its end.
    if (g_halSolidCount >= HAL_MAX_SOLID_LISTS)
        hal_AssertFail("hal_solidlist_num<MAX_SOLID_LISTS", "hal_view.c", __LINE__);
#endif
    HalSolidEntry* e = &g_halSolidList[g_halSolidCount];
    e->dl = dl;
    e->modelView = NULL;
    e->viewToModel = NULL;
    g_halDLEnd = blk->data + 0xfff;
    g_halViewRecords[g_halViewIndex].firstSolid = g_halSolidCount;
    g_halSolidCount++;

    dl = Reserve(dl, 4);
    dl[0] = DLOP_BEGIN_VIEW;
    dl += 4;
    dl = Reserve(dl, 0x14);
    dl[0] = DLOP_SCREEN;
    PutF(dl, 4, (f32)view->centerX);
    PutF(dl, 8, (f32)((int)g_halBorderTop + view->centerY));
    PutF(dl, 0xc, (f32)view->width);
    PutF(dl, 0x10, (f32)view->height);
    dl += 0x14;

    // aspect = (modeHeight / modeWidth) * (viewW / viewH) * global aspect
    long double asp = (long double)g_halModeHeight / (long double)g_halWidth;
    asp = asp * ((long double)view->width / (long double)view->height);
    f32 aspect = (f32)(asp * g_halAspect);
#ifdef RE_FIXES
    // Full pool (hal.h): the projection goes to a spare matrix of this frame instead of past the end of the pool.
    static HalMatrix44 s_spareProjection[2];   // by frame parity, like the pools: the other frame may still be drawn
    const u8 inPool = hal_MatrixPoolRoom(sizeof(HalMatrix44));
    u8* proj = inPool ? g_halMatrixPoolCur : (u8*)&s_spareProjection[g_halFrameParity & 1];
#else
    u8* proj = g_halMatrixPoolCur;
#endif
    Mtx44_Perspective((HalMatrix44*)proj, view->fovDeg, aspect, view->zNear, view->zFar);
    dl = Reserve(dl, 8);
    dl[0] = DLOP_PROJECTION;
    memcpy(dl + 4, &proj, 4);
    dl += 8;
#ifdef RE_FIXES
    if (inPool)
#endif
        g_halMatrixPoolCur += 0x40;

    if (g_halClearEnable && (g_halClearDepth || g_halClearColour))
        dl = hal_EmitClearRects(dl, g_halClearColour, g_halClearDepth);
    if (g_halClearPending) {
        g_halClearPending = 0;
        dl = hal_EmitBorders(dl);
    }

    dl = Reserve(dl, 0x14);
    HalDLViewport* vp = (HalDLViewport*)dl;
    vp->op = DLOP_VIEWPORT;
    vp->x0 = g_halClipX0 < 0 ? 0 : g_halClipX0;
    vp->y0 = g_halClipY0 < g_halBorderTop ? g_halBorderTop : g_halClipY0;
    vp->x1 = g_halClipX1 < g_halWidth ? g_halClipX1 : (s16)(g_halWidth - 1);
    int limitY = (int)g_halHeight + (int)g_halBorderTop;
    vp->y1 = (g_halClipY1 < limitY) ? g_halClipY1 : (s16)(limitY - 1);
    vp->zNear = view->zNear;
    vp->zFar = view->zFar;
    dl += 0x14;

    for (HalLight* l = view->lights; l; l = l->next) {
        dl = Reserve(dl, 0x5c);
        dl[0] = DLOP_LIGHT;
        dl[1] = 1;
        memcpy(dl + 4, l, 0x58);
        dl += 0x5c;
    }
    dl = Reserve(dl, 4);
    dl[0] = DLOP_END;

#ifdef RE_MODERN_RENDERER
    modern_RtNoteCamera((const HalMatrix*)&view->cullFlags);   // which views see through one camera (sun shadows)
#endif
    if (view->root)
        ok = hal_DrawNodeList(view->root, (HalMatrix*)&view->cullFlags, NULL, view);
    g_halViewRecords[g_halViewIndex].endSolid = g_halSolidCount;
    hal_DrawBitmapList((HalBitmap*)(uintptr_t)view->unk_0c, view, 0);
    hal_DrawBitmapList((HalBitmap*)view->bitmaps, view, 1);
    g_halViewIndex++;
    g_halFrameStamp++;
    if (g_halFrameStamp == 0)
        g_halFrameStamp = 1;
    return ok;
}
RE_HOOK(0x0056D110, hal_RenderView);
