// HAL frame linking and end-of-frame (hal/hal.c): 0x0056e2c0 hal_SetClearRect, 0x0056e320,
// 0x0056e330 hal_FinishView, 0x0056e340 hal_LinkFrameDL, 0x0056e720 hal_EmitObjectLights,
// 0x0056e780 hal_TerminateFrameDL, 0x0056e7c0 hal_BackendEndScene, 0x0056e7e0 hal_EndFrame.
//
// Every view leaves a pile of DL blocks (setup DL, solid DLs, translucent DLs per depth bucket,
// bitmap DLs). hal_LinkFrameDL strings them together into one frame DL with DLOP_CALL ops, in
// draw order, so the backend only needs to run a single list (hal_EndFrame -> d3d_ExecuteDL).
#include <windows.h>
#include "re/hook.h"
#include "hal/hal.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

RE_FUNC(0x00569E70, HalDLBlock*, __cdecl, hal_DLAllocBlock, (void));
RE_FUNC(0x0056A1C0, void, __cdecl, hal_ClearTransBuckets, (void));
RE_FUNC(0x0056F2D0, u8*, __fastcall, hal_EmitDebugText, (u8* dl));
RE_FUNC(0x0056E900, void, __cdecl, hal_FreeUncached, (void));
RE_FUNC(0x00569F70, void, __cdecl, hal_TimerStopFrame, (void));
RE_FUNC(0x00569F60, void, __cdecl, hal_TimerStartFrame, (void));
RE_FUNC(0x0056A010, void, __cdecl, hal_TimerStopFlip, (void));
RE_FUNC(0x0056A000, void, __cdecl, hal_TimerStartFlip, (void));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x00573D50, void, __cdecl, glide_SwapBuffers, (void));
RE_FUNC(0x00573D90, u8, __fastcall, glide_RenderFrame, (u8* dl));
RE_FUNC(0x00578C10, void, __cdecl, d3d_Flip, (void));
RE_FUNC(0x00578C50, u8, __fastcall, d3d_RenderFrame, (u8* dl)); // jmp d3d_ExecuteDL (0x578c60)
RE_FUNC(0x005766D0, void, __cdecl, glide_Flush, (void));
RE_FUNC(0x00587660, void, __cdecl, gsys_Nop, (void));
RE_FUNC(0x00587FF0, u8, __cdecl, gsys_IsQuitRequested, (void));
RE_FUNC(0x00588010, void, __cdecl, gsys_AppThreadDone, (void));

RE_VAR(0x007ACE80, u8 *, g_halDLEnd);
#define g_halDriverType    RE_GLOBAL(0x00790830, u8)
RE_VAR(0x0073DD20, HalSolidEntry[1024], g_halSolidList);
RE_VAR_DEF(0x0073DD20, 0x4000, HalSolidEntry[1024], g_halSolidList);
#define g_halViewRecords   RE_ARRAY(0x0073dc00, HalViewRecord)
#define g_halViewIndex     RE_GLOBAL(0x0073d7bc, u32)
RE_VAR(0x007481A0, u8*[40], g_halBitmapDL);
RE_VAR_DEF(0x007481A0, 0xa0, u8*[40], g_halBitmapDL);
RE_VAR(0x00796660, void*[0x600], g_halTransBuckets);   // [view][0x60]: 0..0x3f depth buckets, 0x40..0x5f bitmap buckets
RE_VAR(0x0073D7C8, u8 *, g_halFrameDL);  // start of the linked frame DL
RE_VAR_DEF(0x0073D7C8, 0x4, u8 *, g_halFrameDL);
RE_VAR(0x0073DBE0, u8 *, g_halFrameDLTail);  // unwritten slot at the end of the frame DL (becomes a JUMP)
RE_VAR_DEF(0x0073DBE0, 0x4, u8 *, g_halFrameDLTail);
#define g_halIdentity      RE_ADDR(0x0063B010)                   // identity HalMatrix
RE_VAR(0x006D0224, HANDLE, g_halRenderSemaphore);
RE_VAR_DEF(0x006D0224, 0x4, HANDLE, g_halRenderSemaphore);
#define g_AppActive        RE_GLOBAL(0x00796650, u8)
#define g_halFrameParity   RE_GLOBAL(0x00790818, u8)
#define g_halInsetLeft     RE_GLOBAL(0x00790822, u16)
#define g_halInsetTop      RE_GLOBAL(0x00790824, u16)
#define g_halInsetRight    RE_GLOBAL(0x00790826, u16)
#define g_halInsetBottom   RE_GLOBAL(0x00790828, u16)
#define g_halInsetR        RE_GLOBAL(0x0079082a, u8)
#define g_halInsetG        RE_GLOBAL(0x0079082b, u8)
#define g_halInsetB        RE_GLOBAL(0x0079082c, u8)
#define g_halInsetOn       RE_GLOBAL(0x0079082e, u8)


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

static inline u8* EmitCall(u8* dl, u8* target)
{
    dl = Reserve(dl, sizeof(HalDLPointer));
    dl[0] = DLOP_CALL;
    ((HalDLPointer*)dl)->list = target;
    return dl + sizeof(HalDLPointer);
}


// 0056e2c0: set the inset-frame rectangle and colour (drawn by hal_EmitBorders as bands around the
// 3D view). __fastcall with one ignored leading argument (ECX): (ignored, x0, y0, x1, y1, r, g, b).
u8 __fastcall hal_SetClearRect(u32 unused, u16 x0, u16 y0, u16 x1, u16 y1, u8 r, u8 g, u8 b)
{
    (void)unused;
    g_halInsetLeft = x0;
    g_halInsetTop = y0;
    g_halInsetRight = x1;
    g_halInsetBottom = y1;
    g_halInsetR = r;
    g_halInsetG = g;
    g_halInsetB = b;
    g_halInsetOn = 1;
    return 1;
}
RE_HOOK(0x0056E2C0, hal_SetClearRect);

// 0056e320
u8 hal_ClearRectOff(void)
{
    g_halInsetOn = 0;
    return 1;
}
RE_HOOK(0x0056E320, hal_ClearRectOff);

// 0056e720: DLOP_LIGHT (b1 = 0, object light) for each light of the object (instances use the
// shared original's lights). Returns the write pointer.
u8* __fastcall hal_EmitObjectLights(u8* dl, HalObject* obj)
{
    if (obj->flags & HALOBJ_INSTANCE)
        obj = obj->source;
    for (HalLight* l = obj->lights; l; l = l->next) {
        dl = Reserve(dl, sizeof(HalDLLight));
        dl[0] = DLOP_LIGHT;
        dl[1] = 0;
        ((HalDLLight*)dl)->light = *l;
        dl += sizeof(HalDLLight);
    }
    return dl;
}
RE_HOOK(0x0056E720, hal_EmitObjectLights);

// Emit "load matrix, (lights), call DL" for one solid/translucent list entry. A NULL modelView
// loads the identity (sprites and heightmaps are already in view space); lights are only sent
// when the entry has a viewToModel matrix.
static u8* EmitEntry(u8* dl, HalMatrix* modelView, HalMatrix* viewToModel, HalObject* obj, u8* callDL)
{
    dl = Reserve(dl, sizeof(HalDLPointer));
    dl[0] = DLOP_LOAD_MATRIX;
    ((HalDLPointer*)dl)->matrix = modelView ? modelView : (HalMatrix*)g_halIdentity;
    dl += sizeof(HalDLPointer);
    if (viewToModel) {
        dl = Reserve(dl, sizeof(HalDLPointer));
        dl[0] = DLOP_LIGHT_MATRIX;
        ((HalDLPointer*)dl)->matrix = viewToModel;
        dl = hal_EmitObjectLights(dl + sizeof(HalDLPointer), obj);
    }
    return EmitCall(dl, callDL);
}

// 0056e340: append the frame's views to the frame DL (starting a new block chained by a JUMP from
// the previous tail). Per view, in draw order: the view setup DL, the "underlay" bitmaps, every
// solid list entry, translucent buckets 0x3f..0 (far to near), the overlay bitmaps, translucent
// bitmap buckets 0x5f..0x40. Leaves g_halFrameDLTail at an unwritten slot.
void hal_LinkFrameDL(void)
{
    HalDLBlock* blk = hal_DLAllocBlock();
    u8* dl = blk->data;
    g_halDLEnd = blk->data + 0xfff;
    if (g_halFrameDLTail) {
        g_halFrameDLTail[0] = DLOP_JUMP;
        ((HalDLPointer*)g_halFrameDLTail)->list = dl;
    } else {
        g_halFrameDL = dl;
    }
    for (u32 v = 0; v < g_halViewIndex; v++) {
        const HalViewRecord* rec = &g_halViewRecords[v];
        void** buckets = &g_halTransBuckets[v * 0x60];
        dl = EmitCall(dl, g_halSolidList[rec->firstSolid].dl);
        for (u32 i = rec->bitmapFirst; (int)i < (int)rec->bitmapEnd; i++)
            dl = EmitCall(dl, g_halBitmapDL[i]);
        for (u32 i = rec->firstSolid + 1; i < rec->endSolid; i++) {
            const HalSolidEntry* e = &g_halSolidList[i];
            dl = EmitEntry(dl, e->modelView, e->viewToModel, e->object, e->dl);
        }
        for (int b = 0x3f; b >= 0; b--) {
            for (HalTransEntry* t = (HalTransEntry*)buckets[b]; t; t = t->next)
                dl = EmitEntry(dl, t->modelView, t->viewToModel, t->object, t->dl);
        }
        for (u32 i = rec->bitmapFirstA; (int)i < (int)rec->bitmapEndA; i++)
            dl = EmitCall(dl, g_halBitmapDL[i]);
        for (int b = 0x5f; b >= 0x40; b--) {
            for (HalBitmapNode* n = (HalBitmapNode*)buckets[b]; n; n = n->next)
                dl = EmitCall(dl, n->dl);
        }
    }
    dl = Reserve(dl, sizeof(HalDLPointer));
    g_halFrameDLTail = dl;
}
RE_HOOK(0x0056E340, hal_LinkFrameDL);

// 0056e330: end of a view group: link what was compiled so far and reset the per-view lists.
u8 hal_FinishView(void)
{
    hal_LinkFrameDL();
    hal_ClearTransBuckets();
    return 1;
}
RE_HOOK(0x0056E330, hal_FinishView);

// 0056e780: final link, debug text and DLOP_END.
u8 hal_TerminateFrameDL(void)
{
    hal_LinkFrameDL();
    u8* dl = hal_EmitDebugText(g_halFrameDLTail);
    dl = Reserve(dl, 4);
    dl[0] = DLOP_END;
    return 1;
}
RE_HOOK(0x0056E780, hal_TerminateFrameDL);

// 0056e7c0: backend "end scene": Glide flushes, D3D does nothing.
void hal_BackendEndScene(void)
{
    if (g_halDriverType == 0)
        glide_Flush();
    else if (g_halDriverType == 1)
        gsys_Nop();
}
RE_HOOK(0x0056E7C0, hal_BackendEndScene);

// 0056e7e0: run the finished frame DL on the backend and flip. Takes the render semaphore (the
// frame-buffer lock functions use it too). While the application is inactive it releases the
// semaphore and sleeps (answering quit requests). D3D flips first (shows the previous frame) and
// then renders this frame into the new back buffer; Glide swaps first, too. Returns the
// backend's render result (0 if the device is not ready).
u8 hal_EndFrame(void)
{
    hal_TimerStopFrame();
    WaitForSingleObject(g_halRenderSemaphore, INFINITE);
    if (!g_AppActive) {
        ReleaseSemaphore(g_halRenderSemaphore, 1, NULL);
        do {
            if (gsys_IsQuitRequested())
                gsys_AppThreadDone();
            Sleep(50);
        } while (!g_AppActive);
        WaitForSingleObject(g_halRenderSemaphore, INFINITE);
    } else if (gsys_IsQuitRequested()) {
        ReleaseSemaphore(g_halRenderSemaphore, 1, NULL);
        gsys_AppThreadDone();
    }
    u8 result = 0;
    if (g_halDriverType == 1) {
        if (hal_IsRenderReady()) {
            d3d_Flip();
            hal_TimerStopFlip();
            hal_TimerStartFlip();
            hal_TimerStartFrame();
            hal_FreeUncached();
            g_halFrameParity ^= 1;
            result = d3d_RenderFrame(g_halFrameDL);
        }
#ifdef RE_MODERN_RENDERER
    } else if (g_halDriverType == HAL_DRIVER_MODERN) {
        if (hal_IsRenderReady()) {
            modern_Flip();
            hal_TimerStopFlip();
            hal_TimerStartFlip();
            hal_TimerStartFrame();
            hal_FreeUncached();
            g_halFrameParity ^= 1;
            result = modern_RenderFrame(g_halFrameDL);
        }
        modern_RtNoteCamera(NULL);
#endif
    } else if (g_halDriverType == 0) {
        if (hal_IsRenderReady()) {
            glide_SwapBuffers();
            hal_TimerStopFlip();
            hal_TimerStartFlip();
            hal_TimerStartFrame();
            hal_FreeUncached();
            g_halFrameParity ^= 1;
            result = glide_RenderFrame(g_halFrameDL);
        }
    }
    ReleaseSemaphore(g_halRenderSemaphore, 1, NULL);
    return result;
}
RE_HOOK(0x0056E7E0, hal_EndFrame);
