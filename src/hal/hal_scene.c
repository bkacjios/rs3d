// HAL scene walk (hal/hal.c): object -> display list dispatch and the recursive node walk.
// 0x0056b490 .. 0x0056b4b0 (alpha test query), 0x0056b4b0 hal_CompileObject, 0x0056c020 hal_DrawObject,
// 0x0056d020 hal_DrawNodeList.
//
// Every visible object ends up as an entry in the solid list (sorted by material later) and/or
// the translucent bucket lists (64 depth buckets per view, back to front). Both entries point at
// a pair of matrices (modelView, viewToModel) stored in the per-frame matrix pool.
#include "re/hook.h"
#include "hal/hal.h"
#include "main/object.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00573180, u8, __cdecl, d3d_IsAlphaTestSupported, (void));
RE_FUNC(0x0056B560, u32, __fastcall, hal_BuildMeshDL,
        (HalMatrix* modelView, HalMatrix* viewToModel, HalObject* obj, HalView* view, u8 addToLists));
RE_FUNC(0x0056C280, u8, __fastcall, hal_BuildObjectDL,
        (HalMatrix* modelView, HalMatrix* viewToModel, HalObject* obj, HalView* view));
RE_FUNC(0x0056E970, u8, __fastcall, hal_UncacheObject, (HalObject* obj));
RE_FUNC(0x0056BFF0, void, __fastcall, hal_SetFogDistance, (HalView* view, f32 dist));
RE_FUNC(0x00568550, void, __fastcall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x00568400, void, __fastcall, hal_MtxInverse, (HalMatrix* out, HalMatrix* in));
RE_FUNC(0x005682E0, void, __fastcall, hal_MtxMul, (HalMatrix* a, HalMatrix* b, HalMatrix* out));

#define g_halDriverType    RE_GLOBAL(0x00790830, u8)
#define g_halFrameStamp    RE_GLOBAL(0x00790814, u32)
RE_VAR(0x0073DD20, HalSolidEntry[1024], g_halSolidList);  // [HAL_MAX_SOLID_LISTS]
#define g_halSolidCount    RE_GLOBAL(0x00743174, u32)
RE_VAR(0x00797E80, HalTransEntry[512], g_halTransList);  // [HAL_MAX_TRANS_LISTS]
#define g_halTransCount    RE_GLOBAL(0x00796654, u32)
RE_VAR(0x00796660, HalTransEntry*[0x600], g_halTransBuckets);  // [view][0x60]; 64 depth buckets used
#define g_halViewIndex     RE_GLOBAL(0x0073d7bc, u32)
RE_VAR(0x0073D7C4, HalMatrix *, g_halMatrixPoolCur);
RE_VAR_DEF(0x0073D7C4, 0x4, HalMatrix *, g_halMatrixPoolCur);
#define g_halObjectsDrawn  RE_GLOBAL(0x0073d7b0, u32)           // stat: objects submitted this frame

// HalObject.flags2 bits (per-view state, cleared by hal_ClearObjectViewFlags)
enum {
    OBJ2_REBUILT = 0x20000000, // compiled this frame: use it without recompiling
    OBJ2_STALE = 0x40000000
};

// 0056b490: D3D asks the driver, Glide always supports alpha test.
u8 hal_IsAlphaTestSupported(void)
{
    if (g_halDriverType == 0)
        return 1;
    if (g_halDriverType == 1)
        return d3d_IsAlphaTestSupported();
#ifdef RE_MODERN_RENDERER
    if (g_halDriverType == HAL_DRIVER_MODERN)
        return 1;
#endif
    return 0;
}
RE_HOOK(0x0056B490, hal_IsAlphaTestSupported);

// 0056b4b0: compile an object's display list outside the normal scene walk and keep it
// (flags |= CACHE, clear CACHED). parent is the object's world matrix (NULL = identity, no
// lights/view). Sprite and heightmap objects cannot be compiled this way (returns 0).
u32 __fastcall hal_CompileObject(HalObject* obj, HalMatrix* parent, HalView* view)
{
    if (obj->flags & HALOBJ_FIXEDDEPTH) {
        if (!view)
            hal_AssertFail("view!=NULL", "hal.c", 0x40d);
        hal_SetFogDistance(view, obj->fogDist);
    }
    if (obj->flags & (HALOBJ_SPRITES | HALOBJ_HEIGHTMAP))
        return 0;
    obj->flags = (obj->flags & ~HALOBJ_CACHED) | HALOBJ_CACHE;
    HalMatrix modelView, viewToModel;
    if (!parent) {
        hal_MtxIdentity(&modelView);
        hal_BuildMeshDL(&modelView, NULL, obj, NULL, 0);
    } else {
        hal_MtxInverse(&viewToModel, parent);
        hal_MtxInverse(&modelView, &view->matrix);
        hal_MtxMul(&modelView, parent, &modelView);
        hal_BuildMeshDL(&modelView, &viewToModel, obj, view, 0);
    }
    return 1;
}
RE_HOOK(0x0056B4B0, hal_CompileObject);

// Queue the already compiled DL of `src` (obj itself or its shared original) for rendering.
static void QueueObject(HalMatrix* modelView, HalObject* obj, HalObject* src)
{
    if (src->solidDL) {
        if (g_halSolidCount >= HAL_MAX_SOLID_LISTS)
            hal_AssertFail("hal_solidlist_num<MAX_SOLID_LISTS", "hal.c", 0x624);
        HalSolidEntry* e = &g_halSolidList[g_halSolidCount];
        e->dl = src->solidDL;
        e->modelView = g_halMatrixPoolCur;
        e->viewToModel = g_halMatrixPoolCur + 1;
        e->object = obj;
        g_halSolidCount++;
    }
    if (src->transDL) {
        // depth bucket = view-space z of the object origin * 256 / 512, clamped to 0..63
        int z = (int)(modelView->t.z * 256.0f);
        int bucket = (z + ((z >> 31) & 0x1ff)) >> 9;
        if (bucket < 0)
            bucket = 0;
        else if (bucket >= 0x40)
            bucket = 0x3f;
        if ((int)g_halTransCount >= HAL_MAX_TRANS_LISTS)
            hal_AssertFail("hal_translist_num<MAX_TRANS_LISTS", "hal.c", 0x632);
        HalTransEntry** head = &g_halTransBuckets[g_halViewIndex * 0x60 + bucket];
        HalTransEntry* e = &g_halTransList[g_halTransCount];
        HalTransEntry* prev = *head;
        *head = e;
        e->next = prev;
        e->dl = src->transDL;
        e->modelView = g_halMatrixPoolCur;
        e->viewToModel = g_halMatrixPoolCur + 1;
        e->object = obj;
        e->noSolidPart = src->solidDL == NULL;
        g_halTransCount++;
    }
}

// 0056c020: compile (or reuse the cached/shared) display list of one object and queue it.
// obj->flags: INSTANCE 4 = geometry owned by obj->source; CACHE 8 / CACHED 0x10 = DL kept between
// frames; DYNAMIC 0x260 = rebuild every frame. flags2 0x20000000 marks "rebuilt for this view".
// Returns 0 if the DL could not be built (list/pool overflow).
u8 __fastcall hal_DrawObject(HalMatrix* modelView, HalMatrix* viewToModel, HalObject* obj, HalView* view)
{
    g_halObjectsDrawn++;
    HalObject* src;
    if (obj->flags & HALOBJ_INSTANCE) {
        src = obj->source;
        if (g_halFrameStamp != src->viewStamp) {
            if (!(src->flags & HALOBJ_CACHED)) {
                if (!hal_BuildObjectDL(modelView, viewToModel, src, view))
                    return 0;
                src->flags2 |= OBJ2_REBUILT;
                return 1;
            }
            if (src->flags & HALOBJ_DYNAMIC) {
                src->flags2 &= ~OBJ2_STALE;
                hal_UncacheObject(src);
                src->flags2 |= OBJ2_REBUILT;
                return hal_BuildObjectDL(modelView, viewToModel, src, view);
            }
        }
    } else if ((obj->flags & HALOBJ_CACHE) && (obj->flags & HALOBJ_CACHED)) {
        if (obj->flags & HALOBJ_DYNAMIC) {
            if (obj->flags2 & OBJ2_REBUILT) {
                obj->flags2 &= ~OBJ2_REBUILT;
                return 1;
            }
            obj->flags2 &= ~OBJ2_STALE;
            hal_UncacheObject(obj);
            obj->flags2 |= OBJ2_REBUILT;
            return hal_BuildObjectDL(modelView, viewToModel, obj, view);
        }
        src = obj;
    } else {
        if (!(obj->flags2 & OBJ2_REBUILT))
            return hal_BuildObjectDL(modelView, viewToModel, obj, view);
        obj->flags2 &= ~OBJ2_REBUILT;
        if (g_halFrameStamp != obj->viewStamp)
            return hal_BuildObjectDL(modelView, viewToModel, obj, view);
        src = obj->source;
    }
    QueueObject(modelView, obj, src);
    return 1;
}
RE_HOOK(0x0056C020, hal_DrawObject);

// 0056d020: recursive scene walk. For every node: modelView = parent * local, viewToModel =
// inverse(local) * parentViewToModel (NULL parent = view root). If the node has objects, both
// matrices are copied into the frame matrix pool and each object is drawn; stops at the first
// object that fails. Returns 0 if drawing failed anywhere.
u8 __fastcall hal_DrawNodeList(HalNode* node, HalMatrix* parentModelView, HalMatrix* parentViewToModel,
                               HalView* view)
{
    u8 ok = 1;
#ifdef RE_MODERN_RENDERER
    static u8 noCast;   // in the nodes of a model that casts no sun shadows (modern_RtNoCast): all its parts
    const u8 outerNoCast = noCast;
#endif
    do {
        HalMatrix modelView, viewToModel, tmp;
#ifdef RE_MODERN_RENDERER
        // A model instance links its first node (select_craft.c's Hangar_UpdateVisible).
        noCast = outerNoCast || (modern_RtShadows() && modern_RtIsNoCast((const u8*)node - offsetof(ModelInst, nodes)));
#endif
        hal_MtxMul(parentModelView, &node->local, &modelView);
        if (!parentViewToModel) {
            hal_MtxInverse(&viewToModel, &node->local);
        } else {
            hal_MtxInverse(&tmp, &node->local);
            hal_MtxMul(&tmp, parentViewToModel, &viewToModel);
        }
        u8 draw = node->objects != NULL;
#ifdef RE_FIXES
        // Full pool: this node's objects are left out of the frame instead of written past the end (hal.h).
        draw = draw && hal_MatrixPoolRoom(2 * sizeof(HalMatrix));
#endif
        if (draw) {
            g_halMatrixPoolCur[0] = modelView;
            g_halMatrixPoolCur[1] = viewToModel;
#ifdef RE_MODERN_RENDERER
            if (noCast)
                modern_RtNoCastMatrix(&g_halMatrixPoolCur[0]);
            if (g_modernOptions.reflections &&
                modern_IsMetal(node->objects->flags & HALOBJ_INSTANCE ? node->objects->source : node->objects))
                modern_MetalMatrix(&g_halMatrixPoolCur[0]);
#endif
            for (HalObject* obj = node->objects; obj; obj = obj->next) {
                if (!ok) // an earlier object failed: stop (ok is already 0)
                    break;
                ok = hal_DrawObject(&g_halMatrixPoolCur[0], &g_halMatrixPoolCur[1], obj, view);
            }
            g_halMatrixPoolCur += 2;
        }
        if (node->children)
            ok = hal_DrawNodeList(node->children, &modelView, &viewToModel, view);
        node = node->next;
    } while (node && ok);
#ifdef RE_MODERN_RENDERER
    noCast = outerNoCast;
#endif
    return ok;
}
RE_HOOK(0x0056D020, hal_DrawNodeList);
