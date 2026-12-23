// Ground shadows (shadows.c, 0x00487710..0x004886a0). A Shadow is a 3x3 vertex grid with four textured quads that
// is draped over the terrain under an object and linked into the view's render list every frame. Shadow objects
// (handlers 0x0048848f and 0x00488632) keep one alive for a static object or a fading explosion decal.
#include "re/hook.h"
#include "main/viewport.h"
#include "main/renderfx.h"
#include "main/frame_step.h"
#include "world/world_map.h"
#include "main/camera.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

s32 g_ShadowFadeStep = 0x20;

RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (const char* name));
RE_FUNC(0x0046C2D0, void, __cdecl, Bitmap_Relocate, (void* header, s32 base));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x0056E960, void, __fastcall, hal_ClearObjectViewFlags, (HalObject* obj));
RE_FUNC(0x0046DB96, u16, __cdecl, Obj_Create, (void* handler, void* params, s32 flags, s32 priority));
RE_FUNC(0x0046E051, void, __cdecl, Obj_Delete, (u16 id));
RE_FUNC(0x0046D459, void, __cdecl, List_Insert, (u16 list, void* obj));
RE_FUNC(0x004CC03B, s32, __cdecl, L3d_IsNearViewer, (HalVec3* pos));
RE_FUNC(0x004C8BA0, f32, __cdecl, World_GetHeight, (f32 x, f32 z, void* cache, void* out));
RE_FUNC(0x004C9973, s32, __cdecl, World_LineOfSight, (HalVec3* from, HalVec3* delta, void* cache, void* out));
RE_FUNC(0x00569100, u32, __fastcall, hal_SphereInView, (void* view, HalMatrix* m, HalVec3* center, f32 radius, f32* out));
RE_FUNC(0x005685B0, void, __thiscall, hal_MtxSetTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));

#define g_shadowPolyTemplate   RE_ARRAY(0x005FB2B8, u8)    // four 0x28 byte quads
#define g_shadowLosChecks      RE_GLOBAL(0x0064BD0C, u16) // line of sight tests done in frame g_shadowLosFrame
#define g_shadowLosFrame       RE_GLOBAL(0x0064BD10, u32)
#define SHADOW_LIST_OBJECT     g_ObjListIds[0x1a]
#define SHADOW_LIST_DECAL      g_ObjListIds[0x0a]

#define SHADOW_CALL_HEIGHT(x, z) World_GetHeight((x), (z), g_HeightCache, NULL)

// The height query returns on the x87 stack; the original stores it as a 32-bit float before using it.
static f32 Shadow_Height(f32 x, f32 z)
{
    volatile f32 h = World_GetHeight(x, z, g_HeightCache, NULL);
    return h;
}

static const char kShadowFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\shadows.c";

int Shadow_ObjectHandler(GameObj* obj, s16 msg, void* data);
int Shadow_DecalHandler(GameObj* obj, u32 msg, void* data);

// MSG_CREATE data of the two handlers.
typedef struct ShadowObjectParams {
    ShadowFrame* frame;
    f32 halfWidth, halfLength;
    u16 type;
} ShadowObjectParams;
typedef struct ShadowDecalParams {
    f32 x, z, halfWidth, halfLength;
    u16 type;
} ShadowDecalParams;

// 00487710: load the material of shadow `type` from the pl_crafts/shadows_TM bundle (an array of bitmaps) if it is
// not loaded yet. Types 9..12 are always loaded together with it.
void Shadow_LoadMaterial(int type)
{
    if ((u16)g_ShadowMaterials[type] != HAL_MATERR)
        return;
    BitmapRes* bundle = Data_Load("pl_crafts/shadows_TM");
    do {
        BitmapRes* entry = bundle;
        for (int i = 0; i < type; i++)
            entry = BitmapRes_Next(entry);
        HalTexInfo info;
        HalTexInfo* tex = BITMAP_OPEN(&entry->tex, &info);
        tex->flags |= HALTEXF_INTENSITY_A;
        HalMaterial tmpl;
        tmpl.flags = HALMATF_TEXTURED;
        tmpl.name[0] = '\0';
        g_ShadowMaterials[type] = (s16)hal_MaterialCreateAuto(&tmpl, tex, 1);
        type = SHADOW_FLYER;
        if ((u16)g_ShadowMaterials[SHADOW_FLYER] != HAL_MATERR) {
            type = SHADOW_BLOB;
            if ((u16)g_ShadowMaterials[SHADOW_BLOB] != HAL_MATERR) {
                type = SHADOW_BOX;
                if ((u16)g_ShadowMaterials[SHADOW_BOX] != HAL_MATERR) {
                    type = SHADOW_BURN;
                    if ((u16)g_ShadowMaterials[SHADOW_BURN] != HAL_MATERR)
                        break;
                }
            }
        }
    } while (1);
    gsys_free(bundle);
}
RE_HOOK(0x00487710, Shadow_LoadMaterial);

// 00487927: set up the HAL object of a shadow (nine vertices, four quads copied from the template) with `material`. Types
// using the half-size textures (the fifth and the thirteenth material) get half-width UVs on the outer quads.
void Shadow_InitGeometry(Shadow* sh, f32 uScale, f32 vScale, u16 material)
{
    (void)uScale;
    (void)vScale;
    sh->hal.node.children = NULL;
    sh->hal.node.parent = NULL;
    sh->hal.node.prev = NULL;
    sh->hal.node.next = NULL;
    sh->hal.node.objects = &sh->hal.obj;
    sh->hal.node.unk_14 = 0;
    sh->hal.obj.prev = NULL;
    sh->hal.obj.next = NULL;
    sh->hal.obj.source = NULL;
    sh->hal.obj.flags = HALOBJ_FLOAT_VERTS | HALOBJ_NOZTEST | HALOBJ_NOZWRITE | HALOBJ_UNLIT | HALOBJ_QUALITY(2) |
                       HALOBJ_QUALITY_B(1);
    sh->hal.obj.fogDist = 0.0f;
    sh->hal.obj.lights = NULL;
    sh->hal.obj.numVerts = 9;
    sh->hal.obj.numNormals = 0;
    sh->hal.obj.prims = &sh->prims;
    sh->hal.obj.verts = sh->verts;
    sh->hal.obj.normals = NULL;
    hal_ClearObjectViewFlags(&sh->hal.obj);
    sh->prims.prev = NULL;
    sh->prims.next = NULL;
    sh->prims.polys = sh->polys;
    sh->prims.count = 4;
    hal_MemCopy(sh->polys, g_shadowPolyTemplate, 0xa0);
    for (int i = 3; i >= 0; i--) {
        sh->polys[i].pad08 = 0;
        sh->polys[i].material = material;
    }
    if (material == (u16)g_ShadowMaterials[SHADOW_FALCON] || material == (u16)g_ShadowMaterials[SHADOW_BURN]) {
        sh->polys[3].uv[1][0] = 0x800;
        sh->polys[3].uv[0][0] = 0x800;
        sh->polys[2].uv[3][0] = 0x800;
        sh->polys[2].uv[2][0] = 0x800;
        sh->polys[1].uv[1][0] = 0x800;
        sh->polys[1].uv[0][0] = 0x800;
        sh->polys[0].uv[3][0] = 0x800;
        sh->polys[0].uv[2][0] = 0x800;
        sh->polys[3].uv[3][0] = 0x1000;
        sh->polys[3].uv[2][0] = 0x1000;
        sh->polys[1].uv[3][0] = 0x1000;
        sh->polys[1].uv[2][0] = 0x1000;
    }
}
RE_HOOK(0x00487927, Shadow_InitGeometry);

// 0048785b: allocate a shadow of the given size and shadow type (low four bits select the material). Defaults: light
// shift 0.5, fade height 2.0, full alpha.
static Shadow* GroundShadow_Create(f32 halfWidth, f32 halfLength, u32 type)
{
    Shadow* sv = gsys_malloc(sizeof(Shadow), 0);
    if (!sv)
        hal_AssertFail("sv != NULL", kShadowFile, 0xe8);
    Shadow_LoadMaterial(type & 0xffff & 0xf);
    Shadow_InitGeometry(sv, 1.0f, 1.0f, (u16)g_ShadowMaterials[type & 0xffff & 0xf]);
    sv->halfWidth = halfWidth;
    sv->halfLength = halfLength;
    sv->offsFwd = 0.0f;
    sv->offsSide = 0.0f;
    sv->fadeHeight = 2.0f;
    sv->maxAlpha = 1.0f;
    sv->heightShift = 0.5f;
    sv->losTimer = 0;
    sv->alpha = 0xff;
    return sv;
}
RE_HOOK(0x0048785B, GroundShadow_Create);

// 00488412: write `alpha` into every quad of the list.
void Shadow_SetAlpha(ShadowPrimList* prims, u8 alpha)
{
    ShadowPoly* poly = prims->polys;
    for (u32 i = 0; i < prims->count; i++)
        poly[i].rgba[3] = alpha;
}
RE_HOOK(0x00488412, Shadow_SetAlpha);

// 00488456: spawn a static shadow object under `frame` (the pointer is kept by the object).
void Shadow_CreateObject(ShadowFrame* frame, f32 halfWidth, f32 halfLength, u16 type)
{
    ShadowObjectParams params = {frame, halfWidth, halfLength, type};
    Obj_Create(Shadow_ObjectHandler, &params, OBJF_SMALL_MEM, 10);
}
RE_HOOK(0x00488456, Shadow_CreateObject);

// 004885f3: spawn a fading decal on the ground at (x, z), e.g. under an explosion.
void Shadow_CreateDecal(f32 x, f32 z, f32 halfWidth, f32 halfLength, u16 type)
{
    ShadowDecalParams params = {x, z, halfWidth, halfLength, type};
    Obj_Create(Shadow_DecalHandler, &params, OBJF_SMALL_MEM, 10);
}
RE_HOOK(0x004885F3, Shadow_CreateDecal);

// 00487f49: lay out the 3x3 vertex grid of `sh` on the ground below `center`. The outer corners are the footprint
// rectangle (length along the frame's forward axis, width along side = up x forward, flipped when the frame is upside
// down), the other five vertices are midpoints, and every vertex height is the terrain height relative to the centre.
void Shadow_ConformToTerrain(f32* center, Shadow* sh, ShadowFrame* frame, f32 unused1, f32 unused2)
{
    (void)unused1;
    (void)unused2;
    f32 hw = sh->halfWidth, hl = sh->halfLength;
    f32 (*v)[3] = sh->verts;
    f32 sx, sz;
    long double cx = (long double)frame->up[1] * frame->fwd[2] - (long double)frame->up[2] * frame->fwd[1];
    long double cz = (long double)frame->up[0] * frame->fwd[1] - (long double)frame->up[1] * frame->fwd[0];
    if (frame->up[1] < 0.0f) {
        cx = -cx;
        cz = -cz;
    }
    sx = (f32)(cx * hw);
    sz = (f32)(cz * hw);
    f32 fx = frame->fwd[0], fz = frame->fwd[2];
    v[0][0] = (f32)((long double)fx * hl - sx);
    v[0][2] = (f32)((long double)fz * hl - sz);
    v[2][0] = (f32)((long double)fx * hl + sx);
    v[2][2] = (f32)((long double)fz * hl + sz);
    v[6][0] = (f32)(-(long double)fx * hl - sx);
    v[6][2] = (f32)(-(long double)fz * hl - sz);
    v[8][0] = (f32)(-(long double)fx * hl + sx);
    v[8][2] = (f32)(-(long double)fz * hl + sz);
    static const int corners[4] = {0, 2, 6, 8};
    for (int i = 0; i < 4; i++) {
        int c = corners[i];
        f32 h = SHADOW_CALL_HEIGHT((f32)((long double)center[0] + v[c][0]), (f32)((long double)center[2] + v[c][2]));
        v[c][1] = (f32)((long double)h - center[1]);
    }
    // midpoints: {target, from, to} where the midpoint is (to - from) / 2 + from
    static const int mid[5][3] = {{1, 0, 2}, {3, 0, 6}, {4, 0, 8}, {5, 8, 2}, {7, 8, 6}};
    for (int i = 0; i < 5; i++) {
        int t = mid[i][0], a = mid[i][1], b = mid[i][2];
        v[t][0] = (f32)(((long double)v[b][0] - v[a][0]) / 2.0f + v[a][0]);
        v[t][2] = (f32)(((long double)v[b][2] - v[a][2]) / 2.0f + v[a][2]);
    }
    for (int i = 0; i < 5; i++) {
        int t = mid[i][0];
        f32 h = SHADOW_CALL_HEIGHT((f32)((long double)center[0] + v[t][0]), (f32)((long double)center[2] + v[t][2]));
        v[t][1] = (f32)((long double)h - center[1]);
    }
}
RE_HOOK(0x00487F49, Shadow_ConformToTerrain);

// 00487b58: place the shadow under `frame` (NULL for a static shadow that keeps its stored position) and, if it is
// visible, link it into `renderList`. The shadow is offset along the light direction by its height above ground. Its
// alpha fades in and out (+-0x20 per frame) depending on a camera line-of-sight test (at most three per frame, spread
// out by a random countdown) and falls off with height above the ground.
void Shadow_Draw(HalNode** renderList, void* view, ShadowFrame* frame, Shadow* sh)
{
#ifdef RE_MODERN_RENDERER
    if (renderList && modern_RtShadows())   // ray-traced sun shadows instead
        return;
#endif
    HalVec3 pos;
    f32 t;
    if (!frame) {
        pos = sh->hal.node.local.t;
    } else {
        f32 side = sh->offsSide, fwd = sh->offsFwd;
        long double ax = (long double)frame->fwd[0] * fwd + frame->pos[0];
        long double crossX = (long double)frame->up[1] * frame->fwd[2] - (long double)frame->up[2] * frame->fwd[1];
        pos.x = (f32)(ax + crossX * side);
        long double az = (long double)frame->fwd[2] * fwd + frame->pos[2];
        long double crossZ = (long double)frame->up[0] * frame->fwd[1] - (long double)frame->up[1] * frame->fwd[0];
        pos.z = (f32)(az + crossZ * side);
        pos.y = Shadow_Height(pos.x, pos.z);
        HalVec3* light = &world_hmap.sun[0]->pos;   // its direction
        t = (f32)(((long double)pos.y - frame->pos[1]) * sh->heightShift);
        pos.x = (f32)((long double)light->x * t + pos.x);
        pos.z = (f32)((long double)light->z * t + pos.z);
        pos.y = Shadow_Height(pos.x, pos.z);
    }
    if (renderList && !(hal_SphereInView(view, NULL, &pos, 1.0f, NULL) & 0xff))
        return;
    if (--sh->losTimer < 1) {
        if (g_shadowLosFrame != g_RenderFrameCount) {
            g_shadowLosFrame = g_RenderFrameCount;
            g_shadowLosChecks = 0;
        }
        if (g_shadowLosChecks < 3) {
            g_shadowLosChecks++;
            HalVec3 delta;
            delta.x = (f32)((long double)g_Viewports[0].camera->view.t.x - pos.x);
            delta.y = (f32)((long double)g_Viewports[0].camera->view.t.y - pos.y);
            delta.z = (f32)((long double)g_Viewports[0].camera->view.t.z - pos.z);
            if (World_LineOfSight(&pos, &delta, g_HeightCache, NULL)) {
                int a = sh->alpha;
                sh->alpha = (s16)-(a < 0 ? -a : a);
            } else if (sh->alpha < 1) {
                sh->alpha = (s16)(sh->alpha == 0 ? 1 : -sh->alpha);
            }
            sh->losTimer = (s16)((crt_rand() & 7) + 4);
        } else {
            sh->losTimer = (s16)(crt_rand() & 7);
        }
    }
    if (sh->alpha == 0)
        return;
    if (sh->alpha < 0) {
        sh->alpha += g_ShadowFadeStep;
        if (sh->alpha >= 0)
            sh->alpha = 0;
    } else {
        sh->alpha += g_ShadowFadeStep;
        if (sh->alpha > 0xff)
            sh->alpha = 0xff;
    }
    int absAlpha = sh->alpha < 0 ? -sh->alpha : sh->alpha;
    if (!frame) {
        Shadow_SetAlpha(&sh->prims, (u8)(s32)((long double)absAlpha * sh->maxAlpha));
    } else {
        long double fade = 1.0L - ((long double)pos.y - frame->pos[1]) / sh->fadeHeight;
        t = (f32)fade;
        if (fade < 0.0L)
            return;
        if (!(t <= 1.0f))
            t = 1.0f;
        volatile f32 scaled = (f32)((long double)t * sh->maxAlpha);
        Shadow_SetAlpha(&sh->prims, (u8)(s32)((long double)absAlpha * scaled));
        Shadow_ConformToTerrain(&pos.x, sh, frame, 0.5f, 0.5f);
        hal_MtxSetTranslation(&sh->hal.node.local, pos.x, pos.y, pos.z);
    }
    if (renderList) {
        sh->hal.node.next = *renderList;
        if (sh->hal.node.next)
            sh->hal.node.next->prev = &sh->hal.node;
        *renderList = &sh->hal.node;
        sh->hal.node.prev = NULL;
    }
}
RE_HOOK(0x00487B58, Shadow_Draw);

// 0048848f: handler of the static shadow objects made by Shadow_CreateObject. The object's vars are a
// ShadowObjVars.
int Shadow_ObjectHandler(GameObj* obj, s16 msg, void* data)
{
    ShadowObjVars* vars = obj->data;
    if (msg == MSG_CREATE) {
        ShadowObjectParams* in = data;
        Shadow* sh = GroundShadow_Create(in->halfWidth, in->halfLength, in->type);
        vars->shadow = sh;
        if (!sh) {
            Obj_Delete(obj->id);
            return 1;
        }
        sh->heightShift = 0.0f;
        sh->fadeHeight = 100.0f;
        Shadow_Draw(NULL, NULL, in->frame, sh);
        sh->hal.obj.flags = (sh->hal.obj.flags & ~HALOBJ_QUALITY_B_MASK) | HALOBJ_QUALITY_B(4);
        vars->pos[0] = sh->hal.node.local.t.x;
        vars->pos[1] = sh->hal.node.local.t.y;
        vars->pos[2] = sh->hal.node.local.t.z;
        List_Insert(SHADOW_LIST_OBJECT, obj);
    } else if (msg == MSG_DESTROY) {
        gsys_free(vars->shadow);
    } else if (msg == MSG_DRAW) {
        if (!L3d_IsNearViewer((HalVec3*)vars->pos)) {
            Obj_Delete(obj->id);
            return 1;
        }
        DrawMsgArgs* d = data;
        Shadow_Draw(d->drawList[VPLIST_SECOND], d->view, NULL, vars->shadow);
    }
    return 1;
}
RE_HOOK(0x0048848F, Shadow_ObjectHandler);

// 00488632: handler of the fading ground decals made by Shadow_CreateDecal (vars as above, fade 1 -> 0 at 0.5
// per second). On create the decal is laid flat at (x, terrain, z) facing +z.
int Shadow_DecalHandler(GameObj* obj, u32 msg, void* data)
{
    ShadowObjVars* vars = obj->data;
    switch (msg & 0xffff) {
    case MSG_CREATE: {
        vars->fade = 1.0f;
        ShadowDecalParams* in = data;
        Shadow* sh = GroundShadow_Create(in->halfWidth, in->halfLength, in->type);
        vars->shadow = sh;
        if (!sh) {
            Obj_Delete(obj->id);
            return 1;
        }
        sh->maxAlpha = vars->fade;
        sh->heightShift = 0.0f;
        sh->fadeHeight = 100.0f;
        ShadowFrame frame = {{in->x, 0.0f, in->z}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}};
        Shadow_Draw(NULL, NULL, &frame, sh);
        sh->hal.obj.flags = (sh->hal.obj.flags & ~HALOBJ_QUALITY_B_MASK) | HALOBJ_QUALITY_B(4);
        vars->pos[0] = sh->hal.node.local.t.x;
        vars->pos[1] = sh->hal.node.local.t.y;
        vars->pos[2] = sh->hal.node.local.t.z;
        List_Insert(SHADOW_LIST_DECAL, obj);
        break;
    }
    case MSG_DESTROY:
        gsys_free(vars->shadow);
        break;
    case MSG_UPDATE:
        vars->fade = (f32)((long double)vars->fade - (long double)0.5f * *(f32*)data);
        if (vars->fade <= 0.0f) {
            Obj_Delete(obj->id);
            return 1;
        }
        vars->shadow->maxAlpha = vars->fade;
        break;
    case MSG_DRAW: {
        DrawMsgArgs* d = data;
        Shadow_Draw(d->drawList[VPLIST_SECOND], d->view, NULL, vars->shadow);
        break;
    }
    }
    return 1;
}
RE_HOOK(0x00488632, Shadow_DecalHandler);
