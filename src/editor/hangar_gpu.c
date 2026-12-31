// RE_EDITOR: see hangar_gpu.h.
#ifdef RE_EDITOR
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "re/hook.h"
#include "main/object.h"
#include "main/camera.h"
#include "main/game.h"
#include "craft/glow.h"
#include "craft/scripted_ship.h"
#include "frontend/hangar.h"
#include "bgfx_glue/modern.h"
#include "editor/editor.h"
#include "editor/hangar_gpu.h"

RE_FUNC(0x0043DA43, u8, __cdecl, ed_TestBox, (HalView* view, HalMatrix* m, f32* min, f32* max, s8 skipDepth));    // Frustum_TestBox
RE_FUNC(0x00568400, void, __fastcall, ed_MtxInverse, (HalMatrix* out, HalMatrix* in));
RE_FUNC(0x00471D89, void, __cdecl, ed_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));      // Model_SetDrawFlags
RE_FUNC(0x00414850, u16, __cdecl, ed_LoadCanopy, (const char* name));               // Glow_LoadTexture
RE_FUNC(0x00414948, void, __cdecl, ed_MapCanopy, (HalObject* obj, HalMatrix* m, HalVec3* eye));            // Glow_MapCanopy
RE_FUNC(0x0056D110, u32, __fastcall, ed_RenderView, (HalView* view));
RE_FUNC(0x004710E0, void, __cdecl, ed_FreeInst, (ModelInst* inst));
u8 hal_FinishView(void);
u8 __fastcall hal_SetClearRectList(ClearRectList* list);
u8 __fastcall hal_SetBorderFlagA(u8 on);
u8 __fastcall hal_SetBorderFlagB(u8 on);
u8 __fastcall hal_SetBorderFlagC(u8 on);
u8 __fastcall hal_EnableFog(u8 on);
u32 __fastcall hal_MaterialFree(u16 mat);
ModelNamedObj* __cdecl Model_FindNamed2C(ModelInst* inst, char* name);              // main/object.c
void __cdecl Model_RemapMaterial(void* obj, u16 from, s32 to);
CraftGlow* __cdecl Glow_Create(ModelInst* inst);                                    // craft/craft_fx.c
void __cdecl Glow_Draw(CraftGlow* g, HalVec3* eye, f32 speed);
void __cdecl Glow_Free(CraftGlow* g);
// frontend/select_craft.c
void hangar_EdLoadShadows(s16 materials[14]);
void hangar_EdMakeShadow(HangarShadow* s, const s16 materials[14], u32 shape);
void hangar_EdShadowAlpha(HangarShadow* s, u8 alpha);
void hangar_EdSun(void);

enum { MOST_PACKAGES = 160, MOST_INSTANCES = 512, MOST_SHADOWS = 160, SHADOW_KINDS = 14 };

static struct {
    char name[128];
    int bad;
    EdPackage p;
} s_packages[MOST_PACKAGES];
static int s_numPackages;

typedef struct Instance {               // they are kept and used again for the same model
    ModelInst* inst;
    CraftGlow* glow;
    ModelNamedObj* canopy;              // of a ship with a script, which has no glow
    EngineRest rests[2];
    int layer, used, ship;
    float flames;
} Instance;
static Instance s_instances[MOST_INSTANCES];
static int s_numInstances;
static int s_order[MOST_INSTANCES], s_numOrder;     // as they were given this time

static struct { HangarShadow quad; int shape; } s_shadows[MOST_SHADOWS];
static int s_numShadows;

static s16 s_shadowMaterials[SHADOW_KINDS];
static u16 s_canopy;
static int s_loaded;                    // these two
static HalView s_view;
static HalVec3 s_eye;
static int s_making, s_shown;

int edgpu_Can(void) { return editor_Editing() && g_halDriverType == HAL_DRIVER_MODERN; }
int edgpu_Shown(void) { return s_shown; }

static int Find(const char* package)
{
    for (int i = 0; i < s_numPackages; i++)
        if (strcmp(s_packages[i].name, package) == 0)
            return i;
    return -1;
}

int edgpu_Has(const char* package) { return Find(package) >= 0; }

int edgpu_Load(const char* package, const void* hmt, uint32_t hmtSize, const void* hob, uint32_t hobSize, int metal)
{
    if (s_numPackages == MOST_PACKAGES)
        return 0;
    const int i = s_numPackages++;
    snprintf(s_packages[i].name, sizeof s_packages[0].name, "%s", package);
    s_packages[i].p = (EdPackage){.hmt = hmt, .hob = hob, .hmtSize = hmtSize, .hobSize = hobSize, .metal = metal};
    s_packages[i].bad = !hmt || !hob || !ed_LoadPackage(&s_packages[i].p, "hangar");
    s_packages[i].p.hmt = s_packages[i].p.hob = NULL;
    if (s_packages[i].bad)
        re_LogAt(RE_LOG_WARNING, "hangar: %s cannot be drawn by the renderer\n", package);
    return !s_packages[i].bad;
}

void edgpu_Begin(const float eye[3], const float right[3], const float down[3], const float forward[3], float fov, float farthest)
{
    if (!s_loaded) {
        const u16 level = g_GlowMaterial;
        s_canopy = ed_LoadCanopy("frontend/ref_TM");
        g_GlowMaterial = level;
        hangar_EdLoadShadows(s_shadowMaterials);
        s_loaded = 1;
    }
    for (int i = 0; i < s_numInstances; i++)
        s_instances[i].used = 0;
    s_numOrder = s_numShadows = 0;
    s_making = 1;
    // the level's view and the camera that hal_RenderView is to look through (as editor_AfterCamera); fov is of the scene's rectangle, and
    // the picture may be higher than that, or wider
    const HalView* level = &g_Viewports[0].view.hal;
    s_view = (HalView){.width = level->width, .height = level->height, .centerX = level->centerX, .centerY = level->centerY,
        .zNear = 0.1171875f, .zFar = farthest};
    int x, y, w, h;
    float px, py, pw, ph, k = 1.0f;
    ed_PictureRect(&px, &py, &pw, &ph);
    if (editor_SceneRect(&x, &y, &w, &h) && h > 0 && ph > 0)
        k = ph / (float)h;
    s_view.fovDeg = 2.0f * atanf(tanf(fov * 3.14159265f / 360.0f) * k) * 57.2957795f;
    HalMatrix m;
    for (int i = 0; i < 3; i++) {
        m.m[i * 3] = right[i];
        m.m[i * 3 + 1] = down[i];
        m.m[i * 3 + 2] = forward[i];
    }
    m.t = s_eye = (HalVec3){eye[0], eye[1], eye[2]};
    ed_MtxInverse(&s_view.matrix, &m);
}

static Instance* Take(ModelDef* def, int layer)
{
    for (int i = 0; i < s_numInstances; i++)
        if (!s_instances[i].used && s_instances[i].inst->def == def && s_instances[i].layer == layer)
            return &s_instances[i];
    if (s_numInstances == MOST_INSTANCES)
        return NULL;
    ModelInst* inst = ed_ModelCreateFrom(def);
    if (inst == NULL)
        return NULL;
    Instance* in = &s_instances[s_numInstances++];
    *in = (Instance){.inst = inst, .layer = layer};
    if (layer != EDGPU_NEAR)            // as Hangar_Init
        ed_SetDrawFlags(inst, NULL, layer == EDGPU_FIRST ? HALOBJ_NOZWRITE : HALOBJ_NOZWRITE | HALOBJ_NOZTEST, 0);
    return in;
}

static void Pose(Instance* in, const EdPose* p)
{
    static ShipPose pose;
    memset(&pose, 0, sizeof pose);
    pose.numParts = (u32)p->parts;
    pose.thrust = p->thrust;
    for (int i = 0; i < p->parts; i++) {
        memcpy(pose.parts[i].name, p->part[i].name, sizeof pose.parts[i].name);
        pose.parts[i].x = p->part[i].turn[0];
        pose.parts[i].y = p->part[i].turn[1];
        pose.parts[i].z = p->part[i].turn[2];
    }
    scripted_TurnParts(NULL, in->inst, &pose);
    scripted_SetThrust(in->rests, in->inst, pose.thrust);
    if (in->canopy == NULL && (in->canopy = Model_FindNamed2C(in->inst, "wnd_a")) != NULL) {     // as Glow_Setup
        in->canopy->fn->flags &= ~HALOBJ_CACHE;
        Model_RemapMaterial(in->canopy->fn, 0xffff, s_canopy);
    }
}

int edgpu_Add(const EdGpuThing* t)
{
    HalMatrix m;
    memcpy(m.m, t->turn, sizeof m.m);
    m.t = (HalVec3){t->pos[0], t->pos[1], t->pos[2]};
    if (t->package == NULL) {
        if (s_numShadows == MOST_SHADOWS || t->shape < 0 || t->shape >= SHADOW_KINDS)
            return 0;
        HangarShadow* s = &s_shadows[s_numShadows].quad;
        // each anew: the alpha and the shape may have changed. Its lists are made every frame (HALOBJ_DYNAMIC_20)
        hangar_EdMakeShadow(s, s_shadowMaterials, (u32)t->shape);
        s_numShadows++;
        if (t->alpha >= 0.0f)
            hangar_EdShadowAlpha(s, (u8)(s32)t->alpha);
        s->hal.node.local = m;
        return 1;
    }
    const int i = Find(t->package);
    if (i < 0 || s_packages[i].bad)
        return 0;
    ModelDef* def = NULL;
    for (u32 k = 0; k < s_packages[i].p.numModels && def == NULL; k++)
        if (strncmp(s_packages[i].p.models[k].name, t->model, sizeof def->name) == 0)
            def = &s_packages[i].p.models[k];
    Instance* in = def ? Take(def, t->layer) : NULL;
    if (in == NULL)
        return 0;
    in->used = 1;
    in->ship = t->ship;
    in->flames = t->flames;
    s_order[s_numOrder++] = (int)(in - s_instances);
    if (t->pose != NULL)
        Pose(in, t->pose);
    if (t->flames > 0.0f && in->glow == NULL) {
        const u16 level = g_GlowMaterial;
        g_GlowMaterial = s_canopy;
        in->glow = Glow_Create(in->inst);
        g_GlowMaterial = level;
    }
    *ModelInst_Matrix(in->inst) = m;    // after the pose
    return 1;
}

void edgpu_End(void)
{
    s_shown = s_making;
    s_making = 0;
}

static void Link(HalNode* node)
{
    node->next = s_view.root;
    if (node->next != NULL)
        node->next->prev = node;
    node->prev = NULL;
    s_view.root = node;
}

static void LinkLayer(int layer)
{
    for (int k = 0; k < s_numOrder; k++) {
        Instance* in = &s_instances[s_order[k]];
        ModelDef* def = in->inst->def;
        // the room also where only its nearest part is in the way of the near plane
        if (in->layer != layer || (!ed_TestBox(&s_view, ModelInst_Matrix(in->inst), &def->boxMin.x, &def->boxMax.x, !in->ship)))
            continue;
        if (!in->ship && modern_RtShadows())        // the ships cast shadows on the room, not the other way round
            modern_RtNoCast(in->inst);
        Link((HalNode*)in->inst->nodes);
    }
}

// As Hangar_Run draws it.
void edgpu_Render(void)
{
    s_shown = 0;
    const u8 clear = g_halClearEnable, depth = g_halClearDepth, colour = g_halClearColour, fog = g_halFogEnable, front = g_FrontendActive;
    g_FrontendActive = 1;                           // the chrome's reflections are those of the hangar
    for (int k = 0; k < s_numOrder; k++) {
        Instance* in = &s_instances[s_order[k]];
        if (in->glow != NULL && in->glow->kind >= 0)
            Glow_Draw(in->glow, &s_eye, in->flames);
        else if (in->canopy != NULL)
            ed_MapCanopy(in->canopy->fn, ModelInst_Matrix(in->inst), &s_eye);
    }
    g_FrontendActive = front;
    hal_EnableFog(0);
    hal_SetClearRectList(NULL);
    hal_SetBorderFlagA(1);
    hal_SetBorderFlagC(0);
    hal_SetBorderFlagB(1);
    s_view.root = NULL;
    if (!modern_RtShadows())                        // else they are cast
        for (int i = 0; i < s_numShadows; i++)
            Link(&s_shadows[i].quad.hal.node);
    LinkLayer(EDGPU_FAR);
    LinkLayer(EDGPU_FIRST);
    hangar_EdSun();
    ed_RenderView(&s_view);
    hal_FinishView();
    hal_SetBorderFlagA(0);
    s_view.root = NULL;
    LinkLayer(EDGPU_NEAR);
    hangar_EdSun();
    ed_RenderView(&s_view);
    hal_SetBorderFlagA(clear);
    hal_SetBorderFlagB(depth);
    hal_SetBorderFlagC(colour);
    hal_EnableFog(fog);
}

void edgpu_Reset(void)
{
    s_shown = s_making = 0;
    s_numOrder = s_numShadows = 0;
    for (int i = 0; i < s_numPackages; i++)
        if (!s_packages[i].bad)
            ed_DropLists(&s_packages[i].p);
    for (int i = 0; i < s_numInstances; i++) {
        Instance* in = &s_instances[i];
        if (in->glow != NULL) {
            if (in->glow->kind >= 0)
                Glow_Free(in->glow);
            gsys_free(in->glow);
        }
        free(in->rests[0].v);
        free(in->rests[1].v);
        ed_FreeInst(in->inst);
    }
    s_numInstances = 0;
    for (int i = 0; i < s_numPackages; i++)
        if (!s_packages[i].bad)
            ed_FreePackage(&s_packages[i].p);
    s_numPackages = 0;
    if (s_loaded) {
        hal_MaterialFree(s_canopy);
        for (int i = 0; i < SHADOW_KINDS; i++)
            hal_MaterialFree((u16)s_shadowMaterials[i]);
    }
    s_loaded = 0;
}
#endif
