// Ground shadows (shadows.c, 0x00487710..0x004886a0). A Shadow is a 3x3 vertex grid with four textured quads that
// is draped over the terrain under an object and linked into the view's render list every frame. Shadow objects
// (handlers 0x0048848f and 0x00488632) keep one alive for a static object or a fading explosion decal.
#include "re/hook.h"
#include "main/renderfx.h"
#include "main/frame_step.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

s32 g_ShadowFadeStep = 0x20;

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 size));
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
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));

#define g_shadowMaterials      RE_ARRAY(0x00704CA0, s16)   // material per shadow type (0..15), -1 = not loaded
#define g_shadowPolyTemplate   RE_ARRAY(0x005FB2B8, u8)    // four 0x28 byte quads
#define g_shadowLosChecks      RE_GLOBAL(0x0064BD0C, u16) // line of sight tests done in frame g_shadowLosFrame
#define g_shadowLosFrame       RE_GLOBAL(0x0064BD10, u32)
#define g_RenderFrameCount     RE_GLOBAL(0x00704FE4, u32)
#define g_lightDirObj          RE_GLOBAL(0x00703FE8, f32*) // +0x10 and +0x18: horizontal light direction (x, z)
#define g_viewCamera           RE_GLOBAL(0x00705004, u8*)  // viewport 0 camera, position at +0x4c
#define g_heightCache          RE_ARRAY(0x007064A4, u8)
#define SHADOW_LIST_OBJECT     RE_GLOBAL(0x007071D4, u16)
#define SHADOW_LIST_DECAL      RE_GLOBAL(0x007071B4, u16)

#define SHADOW_CALL_HEIGHT(x, z) World_GetHeight((x), (z), g_heightCache, NULL)

// The height query returns on the x87 stack; the original stores it as a 32-bit float before using it.
static f32 Shadow_Height(f32 x, f32 z)
{
    volatile f32 h = World_GetHeight(x, z, g_heightCache, NULL);
    return h;
}

static const char kShadowFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\shadows.c";

int Shadow_ObjectHandler(void* obj, s16 msg, void* data);
int Shadow_DecalHandler(void* obj, u32 msg, f32* data);

// 00487710: load the material of shadow `type` from the pl_crafts/shadows_TM bundle (an array of bitmaps) if it is
// not loaded yet. Types 9..12 are always loaded together with it.
void Shadow_LoadMaterial(int type)
{
    if ((u16)g_shadowMaterials[type] != 0xffff)
        return;
    u8* bundle = Data_Load("pl_crafts/shadows_TM");
    do {
        u8* entry = bundle;
        for (int i = 0; i < type; i++)
            entry = (u8*)(((uintptr_t)entry + *(u32*)entry + 7) & ~3u);
        Bitmap_Relocate(entry + 4, (s32)(entry + 4));
        *(u16*)(entry + 0x32) |= 0x2000;
        HalMaterial tmpl;
        tmpl.flags = 1;
        tmpl.name[0] = '\0';
        g_shadowMaterials[type] = (s16)hal_MaterialCreateAuto(&tmpl, (HalTexInfo*)(entry + 4), 1);
        type = 9;
        if ((u16)g_shadowMaterials[9] != 0xffff) {
            type = 10;
            if ((u16)g_shadowMaterials[10] != 0xffff) {
                type = 11;
                if ((u16)g_shadowMaterials[11] != 0xffff) {
                    type = 12;
                    if ((u16)g_shadowMaterials[12] != 0xffff)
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
    sh->hal.node.unk_08 = 0;
    sh->hal.node.prev = NULL;
    sh->hal.node.next = NULL;
    sh->hal.node.objects = &sh->hal.obj;
    sh->hal.node.unk_14 = 0;
    sh->hal.obj.unk_04 = 0;
    sh->hal.obj.next = NULL;
    sh->hal.obj.source = NULL;
    sh->hal.obj.flags = 0x02960001;
    sh->hal.obj.fogDist = 0.0f;
    sh->hal.obj.lights = NULL;
    sh->hal.obj.numVerts = 9;
    sh->hal.obj.numNormals = 0;
    sh->hal.obj.prims = &sh->prims;
    sh->hal.obj.verts = sh->verts;
    sh->hal.obj.normals = NULL;
    hal_ClearObjectViewFlags(&sh->hal.obj);
    sh->prims.unk04 = 0;
    sh->prims.next = NULL;
    sh->prims.polys = sh->polys;
    sh->prims.count = 4;
    hal_MemCopy(sh->polys, g_shadowPolyTemplate, 0xa0);
    for (int i = 3; i >= 0; i--) {
        sh->polys[i].pad08 = 0;
        sh->polys[i].material = material;
    }
    if (material == (u16)g_shadowMaterials[5] || material == (u16)g_shadowMaterials[12]) {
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
    Shadow* sh = gsys_malloc(0x1cc, 0);
    if (!sh)
        hal_AssertFail("sv != NULL", kShadowFile, 0xe8);
    Shadow_LoadMaterial(type & 0xffff & 0xf);
    Shadow_InitGeometry(sh, 1.0f, 1.0f, (u16)g_shadowMaterials[type & 0xffff & 0xf]);
    sh->halfWidth = halfWidth;
    sh->halfLength = halfLength;
    sh->offsFwd = 0.0f;
    sh->offsSide = 0.0f;
    sh->fadeHeight = 2.0f;
    sh->maxAlpha = 1.0f;
    sh->heightShift = 0.5f;
    sh->losTimer = 0;
    sh->alpha = 0xff;
    return sh;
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
    struct {
        ShadowFrame* frame;
        f32 halfWidth, halfLength;
        u16 type;
    } params = {frame, halfWidth, halfLength, type};
    Obj_Create(Shadow_ObjectHandler, &params, 1, 10);
}
RE_HOOK(0x00488456, Shadow_CreateObject);

// 004885f3: spawn a fading decal on the ground at (x, z), e.g. under an explosion.
void Shadow_CreateDecal(f32 x, f32 z, f32 halfWidth, f32 halfLength, u16 type)
{
    struct {
        f32 x, z, halfWidth, halfLength;
        u16 type;
    } params = {x, z, halfWidth, halfLength, type};
    Obj_Create(Shadow_DecalHandler, &params, 1, 10);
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
void Shadow_Draw(void** renderList, void* view, ShadowFrame* frame, Shadow* sh)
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
        f32* light = g_lightDirObj + 4;
        t = (f32)(((long double)pos.y - frame->pos[1]) * sh->heightShift);
        pos.x = (f32)((long double)light[0] * t + pos.x);
        pos.z = (f32)((long double)light[2] * t + pos.z);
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
            delta.x = (f32)((long double)*(f32*)(g_viewCamera + 0x4c) - pos.x);
            delta.y = (f32)((long double)*(f32*)(g_viewCamera + 0x50) - pos.y);
            delta.z = (f32)((long double)*(f32*)(g_viewCamera + 0x54) - pos.z);
            if (World_LineOfSight(&pos, &delta, g_heightCache, NULL)) {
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
        *renderList = &sh->hal;
        sh->hal.node.prev = NULL;
    }
}
RE_HOOK(0x00487B58, Shadow_Draw);

// 0048848f: handler of the static shadow objects made by Shadow_CreateObject. The object's vars hold the shadow
// position (+0x00..0x08) and the Shadow (+0x0c).
int Shadow_ObjectHandler(void* obj, s16 msg, void* data)
{
    f32* vars = *(f32**)((u8*)obj + 4);
    if (msg == 1) {
        struct { ShadowFrame* frame; f32 halfWidth, halfLength; u16 type; }* in = data;
        Shadow* sh = GroundShadow_Create(in->halfWidth, in->halfLength, in->type);
        *(Shadow**)(vars + 3) = sh;
        if (!sh) {
            Obj_Delete(*(u16*)((u8*)obj + 0x16));
            return 1;
        }
        sh->heightShift = 0.0f;
        sh->fadeHeight = 100.0f;
        Shadow_Draw(NULL, NULL, in->frame, sh);
        sh->hal.obj.flags = (sh->hal.obj.flags & 0xf1ffffff) | 0x8000000;
        vars[0] = sh->hal.node.local.t.x;
        vars[1] = sh->hal.node.local.t.y;
        vars[2] = sh->hal.node.local.t.z;
        List_Insert(SHADOW_LIST_OBJECT, obj);
    } else if (msg == 2) {
        gsys_free(*(void**)(vars + 3));
    } else if (msg == 4) {
        if (!L3d_IsNearViewer((HalVec3*)vars)) {
            Obj_Delete(*(u16*)((u8*)obj + 0x16));
            return 1;
        }
        void** d = data;
        Shadow_Draw((void**)d[2], d[0], NULL, *(Shadow**)(vars + 3));
    }
    return 1;
}
RE_HOOK(0x0048848F, Shadow_ObjectHandler);

// 00488632: handler of the fading ground decals made by Shadow_CreateDecal (vars as above, +0x10 the fade 1 -> 0 at 0.5
// per second). On create the decal is laid flat at (x, terrain, z) facing +z.
int Shadow_DecalHandler(void* obj, u32 msg, f32* data)
{
    f32* vars = *(f32**)((u8*)obj + 4);
    switch (msg & 0xffff) {
    case 1: {
        vars[4] = 1.0f;
        Shadow* sh = GroundShadow_Create(data[2], data[3], *(u16*)(data + 4));
        *(Shadow**)(vars + 3) = sh;
        if (!sh) {
            Obj_Delete(*(u16*)((u8*)obj + 0x16));
            return 1;
        }
        sh->maxAlpha = vars[4];
        sh->heightShift = 0.0f;
        sh->fadeHeight = 100.0f;
        ShadowFrame frame = {{data[0], 0.0f, data[1]}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}};
        Shadow_Draw(NULL, NULL, &frame, sh);
        sh->hal.obj.flags = (sh->hal.obj.flags & 0xf1ffffff) | 0x8000000;
        vars[0] = sh->hal.node.local.t.x;
        vars[1] = sh->hal.node.local.t.y;
        vars[2] = sh->hal.node.local.t.z;
        List_Insert(SHADOW_LIST_DECAL, obj);
        break;
    }
    case 2:
        gsys_free(*(void**)(vars + 3));
        break;
    case 3:
        vars[4] = (f32)((long double)vars[4] - (long double)0.5f * data[0]);
        if (vars[4] <= 0.0f) {
            Obj_Delete(*(u16*)((u8*)obj + 0x16));
            return 1;
        }
        ((Shadow*)(*(Shadow**)(vars + 3)))->maxAlpha = vars[4];
        break;
    case 4:
        Shadow_Draw(*(void***)(data + 2), *(void**)data, NULL, *(Shadow**)(vars + 3));
        break;
    }
    return 1;
}
RE_HOOK(0x00488632, Shadow_DecalHandler);
