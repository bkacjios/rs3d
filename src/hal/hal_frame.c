// HAL frame setup and display-list emit helpers (hal/hal.c, hal_material.c callers):
// frame timing, per-frame list reset, DLOP_RENDER_MODE / viewport / clear / border emitters.
// 0x0056a000..0x0056a430, 0x0056be90..0x0056c020, 0x0056dda0..0x0056df80.
//
// All emitters follow one pattern: reserve space in the current 4 KB block (if the command does
// not fit, write DLOP_NEXT_BLOCK (0xff), allocate a new block and continue there), write the
// command and return the pointer after it. g_halDLEnd is the last usable byte of the block.
#include <string.h>
#include "re/hook.h"
#include "hal/hal.h"
RE_VAR(0x00796660, void*[0x600], g_halTransBuckets);

RE_FUNC(0x005766C0, void, __cdecl, glide_TexNextFrame, (void));
RE_FUNC(0x00587660, void, __cdecl, gsys_Nop, (void));
RE_FUNC(0x00573D10, void, __cdecl, hal_TimerStart, (u32* sw));
RE_FUNC(0x00573D22, u32, __cdecl, hal_TimerLap, (u32* sw));
RE_FUNC(0x0057C4E0, u8*, __fastcall, d3d_EmitTextureOps, (u8* dl, u16 mat, u8 flags));
RE_FUNC(0x0057C590, u8*, __fastcall, d3d_EmitOpaqueOps, (u8* dl, u32 objFlags, u16 mat, u8 flags));
RE_FUNC(0x0057C650, u8*, __fastcall, d3d_EmitTransOps, (u8* dl, u32 objFlags, u16 mat, u8 flags));
RE_FUNC(0x00569EE0, void, __fastcall, hal_DLFreeChain, (HalDLBlock* b));
RE_FUNC(0x00569E70, HalDLBlock*, __cdecl, hal_DLAllocBlock, (void));

#define g_halMaterials       RE_ARRAY(0x0079ae80, HalMaterial)
#define g_halDriverType      RE_GLOBAL(0x00790830, u8)
#define g_halFrameParity     RE_GLOBAL(0x00790818, u8)
#define g_halFrameStamp      RE_GLOBAL(0x00790814, u32)
#define g_halFogEnable       RE_GLOBAL(0x00790819, u8)
#define g_halDefaultRenderMode RE_GLOBAL(0x007907f0, u32)
#define g_halRenderModeTable RE_ARRAY(0x0063aff4, u8)       // dword entries, index = quality (flags>>22 & 7)
#define g_halFogStart        RE_GLOBAL(0x00743164, f32)     // (fogDist-near)/(far-near) of the current object/view
#define g_halNearOverFog     RE_GLOBAL(0x007482a0, f32)     // near / fogDist
RE_VAR(0x007ACE80, u8 *, g_halDLEnd);
RE_VAR(0x00741D40, HalDLBlock**, g_halDLHeadPtr);
RE_VAR_DEF(0x00741D40, 0x4, HalDLBlock**, g_halDLHeadPtr);
RE_VAR(0x00743160, HalDLBlock**, g_halDLTailPtr);
RE_VAR_DEF(0x00743160, 0x4, HalDLBlock**, g_halDLTailPtr);
RE_VAR(0x00743168, HalDLBlock*[2], g_halFrameHead);  // frame DL chain heads by parity
RE_VAR_DEF(0x00743168, 0x8, HalDLBlock*[2], g_halFrameHead);
RE_VAR(0x0073D7D0, HalMatrix *[2], g_halMatrixPool);  // by frame parity
RE_VAR(0x0073D7D8, HalDLBlock*, g_halFrameTail);  // shared tail of the current frame chain
RE_VAR_DEF(0x0073D7D8, 0x4, HalDLBlock*, g_halFrameTail);
#define g_halWidth           RE_GLOBAL(0x007907e0, s16)
#define g_halHeight          RE_GLOBAL(0x007907e2, s16)
#define g_halBorderTop       RE_GLOBAL(0x007907e4, s16)
#define g_halBorderR         RE_GLOBAL(0x0079081e, u8)
#define g_halBorderG         RE_GLOBAL(0x0079081f, u8)
#define g_halBorderB         RE_GLOBAL(0x00790820, u8)
// Frame/border layout of the view inside the mode (set by the mode code): left band width,
// top band height, right band start x, bottom band start y, and the fill colour.
#define g_halInsetLeft       RE_GLOBAL(0x00790822, u16)
#define g_halInsetTop        RE_GLOBAL(0x00790824, u16)
#define g_halInsetRight      RE_GLOBAL(0x00790826, u16)
#define g_halInsetBottom     RE_GLOBAL(0x00790828, u16)
#define g_halInsetR          RE_GLOBAL(0x0079082a, u8)
#define g_halInsetG          RE_GLOBAL(0x0079082b, u8)
#define g_halInsetB          RE_GLOBAL(0x0079082c, u8)
#define g_halClearPending    RE_GLOBAL(0x006d0220, u8)
#define g_halClearPendingSrc RE_GLOBAL(0x0079082e, u8)
RE_VAR(0x006D01D8, ClearRectList*, g_halClearRectList);  // or NULL
RE_VAR_DEF(0x006D01D8, 0x4, ClearRectList*, g_halClearRectList);
// Current hardware viewport rectangle (clip limits for clear rects).
#define g_halClipX0          RE_GLOBAL(0x00743170, s16)
#define g_halClipY0          RE_GLOBAL(0x0074317a, s16)
#define g_halClipX1          RE_GLOBAL(0x00743178, s16)
#define g_halClipY1          RE_GLOBAL(0x0074818c, s16)
#define g_halTriCount        RE_GLOBAL(0x0073d7b4, u32)
#define g_halViewIndex       RE_GLOBAL(0x0073d7bc, u32)
#define g_halSolidCount      RE_GLOBAL(0x00743174, u32)
#define g_halTransCount      RE_GLOBAL(0x00796654, u32)
#define g_halUncacheCount    RE_GLOBAL(0x0073d7c0, u32)
RE_VAR(0x0073D7C4, HalMatrix *, g_halMatrixPoolCur);
RE_VAR(0x0073DBE0, u8 *, g_halFrameDLTail);
#define g_halCpuMHz          RE_GLOBAL(0x0079664e, u16)
#define g_halSwFrame         RE_ARRAY(0x006d0204, u32)
#define g_halSwTotal         RE_ARRAY(0x006d020c, u32)
#define g_halSwFlip          RE_ARRAY(0x006d0214, u32)
#define g_halTimeSumFrame    RE_GLOBAL(0x006d01e0, f32)
#define g_halTimeCntFrame    RE_GLOBAL(0x006d01e4, f32)
#define g_halTimeSumRender   RE_GLOBAL(0x006d01e8, f32)
#define g_halTimeCntRender   RE_GLOBAL(0x006d01ec, f32)
#define g_halTimeRender      RE_GLOBAL(0x006d01f0, f32)
#define g_halTimeFrame       RE_GLOBAL(0x006d01f4, f32)
#define g_halTimeTotal       RE_GLOBAL(0x006d01f8, f32)
#define g_halTimeFlip        RE_GLOBAL(0x006d021c, f32)
#define g_halSortStamp       RE_GLOBAL(0x00797e60, u8)
#define g_halSortPosA        RE_GLOBAL(0x00797e64, u32)          // wrap 0x1002, ring over g_halSortTabA
#define g_halSortPosB        RE_GLOBAL(0x00796600, u32)          // wrap 0x400, ring over g_halSortTabB
#define g_halSortTabA        RE_ARRAY(0x00747188, u8)            // 0x1002 bytes
#define g_halSortTabB        RE_ARRAY(0x00742d60, u8)            // 0x400 bytes
RE_VAR(0x00790840, HalSortNode[3000], g_halSortScratch);  // returned by hal_NextSortStamp
RE_VAR_DEF(0x00790840, 0x5dc0, HalSortNode[3000], g_halSortScratch);

// Reserve n bytes for a command; start a new block when the current one cannot hold it.
static inline u8* DLReserve(u8* dl, u32 n)
{
    if (g_halDLEnd < dl + n) {
        *dl = DLOP_NEXT_BLOCK;
        HalDLBlock* b = hal_DLAllocBlock();
        dl = b->data;
        g_halDLEnd = b->data + 0xfff;
    }
    return dl;
}

static f32 CyclesToSeconds(u32 cycles)
{
    return (f32)((long double)cycles / ((long double)g_halCpuMHz * 1000000.0f));
}

static bool StopwatchUnset(const u32* sw) { return sw[0] == 0xffffffff && sw[1] == 0xffffffff; }

// ---------------------------------------------------------------------------------------------
// timing

// 0056a000 / 0056a010: flip stopwatch. Stop before any Start yields 0 (stopwatch is -1/-1).
void hal_TimerStartFlip(void) { hal_TimerStart(g_halSwFlip); }
RE_HOOK(0x0056A000, hal_TimerStartFlip);

void hal_TimerStopFlip(void)
{
    if (StopwatchUnset(g_halSwFlip)) {
        g_halTimeFlip = 0.0f;
        return;
    }
    g_halTimeFlip = CyclesToSeconds(hal_TimerLap(g_halSwFlip));
}
RE_HOOK(0x0056A010, hal_TimerStopFlip);

void hal_TimerStartFrame(void);

// 0056a080: clear the running averages and the stopwatches, restart the frame timer.
void hal_TimerReset(void)
{
    g_halTimeSumFrame = 0;
    g_halTimeCntFrame = 0;
    g_halTimeSumRender = 0;
    g_halTimeCntRender = 0;
    g_halTimeRender = 0;
    g_halTimeFrame = 0;
    g_halTimeFlip = 0;
    g_halSwFlip[1] = g_halSwFlip[0] = 0xffffffff;
    g_halSwTotal[1] = g_halSwTotal[0] = 0xffffffff;
    hal_TimerStartFrame();
}
RE_HOOK(0x0056A080, hal_TimerReset);

// 0056a0f0: fill in frame statistics (seconds). The "total" stopwatch measures the time between
// two calls, which is the game loop's dt.
u32 __fastcall hal_GetFrameTiming(HalFrameTiming* out)
{
    if (StopwatchUnset(g_halSwTotal)) {
        g_halTimeTotal = 0.0f;
        hal_TimerStart(g_halSwTotal);
    } else {
        g_halTimeTotal = CyclesToSeconds(hal_TimerLap(g_halSwTotal));
    }
    g_halTimeSumFrame = g_halTimeSumFrame + g_halTimeFrame;
    g_halTimeCntFrame = g_halTimeCntFrame + 1.0f;
    g_halTimeSumRender = g_halTimeSumRender + g_halTimeRender;
    g_halTimeCntRender = g_halTimeCntRender + 1.0f;
    out->unk_00[0] = 0.0f;
    out->unk_00[1] = 0.0f;
    out->unk_00[2] = 0.0f;
    out->frameTime = g_halTimeFrame;
    out->renderTime = g_halTimeRender;
    out->refreshPeriod = 0.0f;
    out->sinceLastCall = g_halTimeTotal;
    out->avgFrameTime = g_halTimeSumFrame / g_halTimeCntFrame;
    out->avgRenderTime = g_halTimeSumRender / g_halTimeCntRender;
    out->flipTime = g_halTimeFlip;
    return 1;
}
RE_HOOK(0x0056A0F0, hal_GetFrameTiming);

// ---------------------------------------------------------------------------------------------
// per-frame reset

// 0056a1c0: reset the view/solid/trans counters and the 16 per-view translucent bucket tables
// (64 bucket heads + 32 more dwords per view, 0x180 bytes, contiguous from 00796660).
void hal_ClearTransBuckets(void)
{
    g_halViewIndex = 0;
    g_halSolidCount = 0;
    g_halTransCount = 0;
    RE_GLOBAL(0x0073dd00, u32) = 0;
    RE_GLOBAL(0x007905d8, u32) = 0;
    memset(g_halTransBuckets, 0, sizeof g_halTransBuckets);
}
RE_HOOK(0x0056A1C0, hal_ClearTransBuckets);

// 0056a2c0: point the DL builder at the frame chain of the current parity.
void hal_ResetFrameDL(void)
{
    g_halDLTailPtr = &g_halFrameTail;
    g_halDLHeadPtr = &g_halFrameHead[g_halFrameParity];
}
RE_HOOK(0x0056A2C0, hal_ResetFrameDL);

#ifdef RE_FIXES
// End of this frame's matrix pool (hal.h, HAL_MATRIX_POOL_SIZE). The original writes past it in a busy frame.
static u8* s_matrixPoolEnd;

u8 hal_MatrixPoolRoom(u32 bytes)
{
    if (s_matrixPoolEnd && (u8*)g_halMatrixPoolCur + bytes <= s_matrixPoolEnd)
        return 1;
    static u8 logged;
    if (!logged) {
        logged = 1;
        re_Log("hal: matrix pool full (0x%x bytes): what does not fit is left out of the frame\n", HAL_MATRIX_POOL_SIZE);
    }
    return 0;
}
#endif

// 0056a210: start a frame: reset stats and lists, free the DL chain this parity used two frames
// ago, switch to the other matrix pool, and let the backend know (Glide: texture cache
// next frame; D3D: no-op).
u32 hal_BeginFrame(void)
{
    RE_GLOBAL(0x0073d7b0, u32) = 0;
    RE_GLOBAL(0x0073d7b8, u32) = 0;
    g_halTriCount = 0;
    hal_DLFreeChain(g_halFrameHead[g_halFrameParity]);
    g_halFrameTail = NULL;
    g_halFrameHead[g_halFrameParity] = NULL;
    hal_ResetFrameDL();
    g_halUncacheCount = 0;
    g_halFrameDLTail = NULL;
    RE_GLOBAL(0x00797e68, u32) = 0;
    g_halMatrixPoolCur = g_halMatrixPool[g_halFrameParity];
#ifdef RE_FIXES
    s_matrixPoolEnd = (u8*)g_halMatrixPool[g_halFrameParity] + HAL_MATRIX_POOL_SIZE;
#endif
    g_halClearPending = g_halClearPendingSrc;
    hal_ClearTransBuckets();
    if (g_halDriverType == 0)
        glide_TexNextFrame();
    else if (g_halDriverType == 1)
        gsys_Nop();
    return 1;
}
RE_HOOK(0x0056A210, hal_BeginFrame);

// 0056a2f0: reset the material-sort ring tables (see hal_NextSortStamp).
void hal_ClearSortTables(void)
{
    memset(g_halSortTabA, 0, 0x1002);
    memset(g_halSortTabB, 0, 0x400);
    g_halSortStamp = 1;
    g_halSortPosA = 0;
    g_halSortPosB = 0;
}
RE_HOOK(0x0056A2F0, hal_ClearSortTables);

// 0056be90: new material sort stamp (1..255, never 0). Entries of the two ring tables are
// zeroed 32 at a time so stale stamps expire. Returns the scratch table at 00790840.
HalSortNode* hal_NextSortStamp(void)
{
    if (++g_halSortStamp == 0)
        g_halSortStamp = 1;
    for (int i = 0; i < 0x20; i++) {
        g_halSortTabA[g_halSortPosA] = 0;
        if (++g_halSortPosA == 0x1002)
            g_halSortPosA = 0;
        g_halSortTabB[g_halSortPosB] = 0;
        if (++g_halSortPosB == 0x400)
            g_halSortPosB = 0;
    }
    return g_halSortScratch;
}
RE_HOOK(0x0056BE90, hal_NextSortStamp);

// ---------------------------------------------------------------------------------------------
// emitters

// 0056a330: DLOP_RENDER_MODE from the object flags: bit0 point sampling (flag 0x8000), bit1 fixed
// depth (0x80000), bit2 fog (global fog on and object flag 0x10000 clear). The quality index
// (flags>>22 & 7) selects the render-quality byte from the table at 0063aff4, 0 = default. With a
// view the depth range is the view's zNear/zFar; without one it is 0.2 .. 1.0.
u8* __fastcall hal_EmitRenderMode(u8* dl, u32 objFlags, HalView* view)
{
    u16 mode = (objFlags >> 15) & 1;
    if (objFlags & HALOBJ_FIXEDDEPTH)
        mode |= 2;
    if (!(objFlags & HALOBJ_NOFOG) && g_halFogEnable)
        mode |= 4;
    u8 quality;
    if ((objFlags & HALOBJ_QUALITY_MASK) == 0)
        quality = (u8)g_halDefaultRenderMode;
    else
        quality = g_halRenderModeTable[((objFlags >> 22) & 7) * 4];
    dl = DLReserve(dl, 0x14);
    HalDLRenderMode* c = (HalDLRenderMode*)dl;
    c->op = DLOP_RENDER_MODE;
    c->flags = mode;
    c->dither = quality;
    c->fogStart = g_halFogStart;
    c->nearOverFog = g_halNearOverFog;
    if (view) {
        c->depthNum = view->zNear;
        c->depthDen = view->zFar;
    } else {
        c->depthNum = 0.2f;
        c->depthDen = 1.0f;
    }
    return dl + 0x14;
}
RE_HOOK(0x0056A330, hal_EmitRenderMode);

// 0056bef0: material setup ops for an opaque list entry. Untextured materials (or flag 4) get
// only the colour/depth ops; textured ones get the texture ops first.
u8* __fastcall hal_EmitOpaqueMaterial(u8* dl, u16 mat, u32 objFlags, u32 flags)
{
    if (!(g_halMaterials[mat].flags & 1) || (flags & 4))
        return d3d_EmitOpaqueOps(dl, objFlags, mat, (u8)flags | 4);
    dl = d3d_EmitTextureOps(dl, mat, (u8)flags);
    return d3d_EmitOpaqueOps(dl, objFlags, mat, (u8)flags);
}
RE_HOOK(0x0056BEF0, hal_EmitOpaqueMaterial);

// 0056bf40: same for translucent entries (flag bit0 = translucent pass is always set for the
// texture ops).
u8* __fastcall hal_EmitTransMaterial(u8* dl, u16 mat, u32 objFlags, u32 flags)
{
    u8 f = (u8)flags | 1;
    if (!(g_halMaterials[mat].flags & 1) || (flags & 4))
        return d3d_EmitTransOps(dl, objFlags, mat, (u8)flags | 5);
    dl = d3d_EmitTextureOps(dl, mat, f);
    return d3d_EmitTransOps(dl, objFlags, mat, f);
}
RE_HOOK(0x0056BF40, hal_EmitTransMaterial);

// 0056bfe0
void __fastcall hal_ObjectStamp(HalObject* obj) { obj->viewStamp = g_halFrameStamp; }
RE_HOOK(0x0056BFE0, hal_ObjectStamp);

// 0056bfa0: start compiling a cacheable object: from now on commands go to the object's private
// chain (dlBlocks .. dlTail) instead of the frame chain.
void __fastcall hal_ObjectBeginDL(HalObject* obj)
{
    hal_ObjectStamp(obj);
    if (obj->flags & HALOBJ_CACHE) {
        g_halDLHeadPtr = &obj->dlBlocks;
        g_halDLTailPtr = &obj->dlTail;
        *g_halDLHeadPtr = NULL;
        obj->dlTail = NULL;
        obj->flags |= HALOBJ_CACHED;
    }
}
RE_HOOK(0x0056BFA0, hal_ObjectBeginDL);

// 0056bff0: per-object fog distance for DLOP_RENDER_MODE (view = the HalView being rendered).
void __fastcall hal_SetFogDistance(HalView* view, f32 dist)
{
    g_halFogStart = (dist - view->zNear) / (view->zFar - view->zNear);
    g_halNearOverFog = view->zNear / dist;
}
RE_HOOK(0x0056BFF0, hal_SetFogDistance);

// Emit DLOP_VIEWPORT (x0,y0,x1,y1, z range 0.5..1.0) followed by DLOP_CLEAR with the border colour.
static u8* EmitViewportClear(u8* dl, s16 x0, s16 y0, s16 x1, s16 y1, u8 clearColor, u8 clearDepth,
                             u8 r, u8 g, u8 b)
{
    dl = DLReserve(dl, 0x14);
    HalDLViewport* vp = (HalDLViewport*)dl;
    vp->op = DLOP_VIEWPORT;
    vp->x0 = x0;
    vp->y0 = y0;
    vp->x1 = x1;
    vp->y1 = y1;
    vp->zNear = 0.5f;
    vp->zFar = 1.0f;
    dl += 0x14;
    dl = DLReserve(dl, 0x1c);
    HalDLClear* c = (HalDLClear*)dl;
    c->op = DLOP_CLEAR;
    c->clearColor = clearColor;
    c->clearDepth = clearDepth;
    c->r = r;
    c->g = g;
    c->b = b;
    c->a = 0xff;
    return dl + 8;
}

// 0056dda0: for every rectangle of the clear list (or the whole viewport if none is set) emit a
// viewport + clear pair, clipped to the current viewport. Rect coordinates are relative to the
// top border. Returns the new write pointer.
u8* __fastcall hal_EmitClearRects(u8* dl, u8 clearColor, u8 clearDepth)
{
    ClearRect defaultRect;
    ClearRectList defaultList;
    const ClearRectList* list = g_halClearRectList;
    if (!list) {
        defaultRect.x0 = g_halClipX0;
        defaultRect.y0 = g_halClipY0 - g_halBorderTop;
        defaultRect.x1 = g_halClipX1;
        defaultRect.y1 = g_halClipY1 - g_halBorderTop;
        defaultList.count = 1;
        defaultList.rects = &defaultRect;
        list = &defaultList;
    }
    const ClearRect* rect = list->rects;
    for (u32 i = 0; i < (u32)list->count; i++, rect++) {
        // clamp to the viewport (compare as the original: rect values zero-extended)
        s32 x0 = rect->x0 > g_halClipX0 ? rect->x0 : g_halClipX0;
        s32 y0 = (u16)(rect->y0 + g_halBorderTop);
        if (y0 <= g_halClipY0)
            y0 = g_halClipY0;
        s32 x1 = g_halClipX1 <= rect->x1 ? g_halClipX1 : rect->x1;
        s32 y1 = (u16)(rect->y1 + g_halBorderTop);
        if (g_halClipY1 <= y1)
            y1 = g_halClipY1;
        dl = EmitViewportClear(dl, (s16)x0, (s16)y0, (s16)x1, (s16)y1, clearColor, clearDepth, g_halBorderR,
                               g_halBorderG, g_halBorderB);
    }
    return dl;
}
RE_HOOK(0x0056DDA0, hal_EmitClearRects);

// 0056df70
u8 __fastcall hal_SetClearRectList(ClearRectList* list)
{
    g_halClearRectList = list;
    return 1;
}
RE_HOOK(0x0056DF70, hal_SetClearRectList);

// 0056df80: clear the frame bands around the 3D view (top, bottom, left, right) in the inset
// colour; colour only, no depth.
u8* __fastcall hal_EmitBorders(u8* dl)
{
    if (g_halInsetTop != 0)
        dl = EmitViewportClear(dl, 0, g_halBorderTop, g_halWidth - 1, (s16)(g_halBorderTop + g_halInsetTop), 1, 0,
                               g_halInsetR, g_halInsetG, g_halInsetB);
    if (g_halInsetBottom < g_halHeight)
        dl = EmitViewportClear(dl, 0, (s16)(g_halInsetBottom + g_halBorderTop), g_halWidth - 1,
                               (s16)(g_halHeight + g_halBorderTop - 1), 1, 0, g_halInsetR, g_halInsetG, g_halInsetB);
    if (g_halInsetLeft != 0)
        dl = EmitViewportClear(dl, 0, (s16)(g_halBorderTop + 1 + g_halInsetTop), g_halInsetLeft,
                               (s16)(g_halInsetBottom + g_halBorderTop), 1, 0, g_halInsetR, g_halInsetG,
                               g_halInsetB);
    if (g_halInsetRight < g_halWidth)
        dl = EmitViewportClear(dl, g_halInsetRight, (s16)(g_halBorderTop + 1 + g_halInsetTop), g_halWidth - 1,
                               (s16)(g_halInsetBottom + g_halBorderTop), 1, 0, g_halInsetR, g_halInsetG,
                               g_halInsetB);
    return dl;
}
RE_HOOK(0x0056DF80, hal_EmitBorders);
