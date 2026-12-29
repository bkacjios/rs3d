// frontend/cutscene.c: the in-engine cutscene player. Only the small helpers are ported so far
// (its own copy of the fade layer, world/resource teardown); Cutscene_Play (00429778) and the
// scene builders are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\cutscene.c.
#include "frontend/common.h"
#include "vr/vr.h"
#include <math.h>
#include "bgfx_glue/modern.h"
#include "dx_glue/menu_scale.h"
#include "main/viewport.h"
#include "frontend/cutscene.h"
#include "craft/slave1.h"
#include <string.h>
#include <stdio.h>
#ifdef RE_ENHANCEMENTS
#include "craft/mod_ships.h"
static u8 s_csFlown[256];       // per object of the script: the player's ship (Cutscene_LoadCraftModel)
#endif
#define g_CsEventIdx    RE_GLOBAL(0x0064775C, u16)       // next event record of the running script

#define g_CutsceneFadeCount RE_GLOBAL(0x006477A8, s8)        // fade layers created so far (names the materials)
#define g_CutsceneFadeRate  RE_GLOBAL(0x006467A8, f32)       // alpha units per second
#define g_CutsceneFadeFull  RE_GLOBAL(0x006477B0, u8)        // frames spent at full alpha
RE_VAR(0x006477AC, Backdrop *, g_CutsceneFade);  // running fade, NULL when idle
RE_VAR_DEF(0x006477AC, 0x4, Backdrop *, g_CutsceneFade);
RE_VAR(0x00646824, ModelInst *, g_CsYWingInst);
RE_VAR_DEF(0x00646824, 0x4, ModelInst *, g_CsYWingInst);
#define g_CsWingRots        RE_ARRAY(0x006465B0, CsWingRot)  // [16]
#define g_CsCraftTable      RE_ARRAY(0x005ECF88, CsCraftInfo)
#define g_CsShadowTable     RE_ARRAY(0x005EDB08, CsShadowInfo)   // per entry of g_CsCraftTable
RE_VAR(0x00647624, f32 *, g_CsLastInst);
RE_VAR_DEF(0x00647624, 0x4, f32 *, g_CsLastInst);
RE_VAR(0x00647630, CsSlot *, cut_objs);   // one per object of the script
RE_VAR_DEF(0x00647630, 0x4, CsSlot *, cut_objs);
RE_VAR(0x005F8898, AppDescriptor, g_AppDescriptor);
RE_VAR(0x006474E8, AppDescriptor, g_CsSavedApp);        // g_AppDescriptor as it was before the cutscene
RE_VAR_DEF(0x006474E8, 0x4c, AppDescriptor, g_CsSavedApp);
RE_VAR(0x00647538, SND_LISTENER, g_CsListener);
RE_VAR_DEF(0x00647538, 0x88, SND_LISTENER, g_CsListener);
RE_VAR(0x006468B8, CsMissile[64], g_CsMissiles);
RE_VAR_DEF(0x006468B8, 0xc00, CsMissile[64], g_CsMissiles);
#define g_CutsceneFadeName  RE_ARRAY(0x005EE7FC, char)       // "P____": texture name (byte 1 patched)
#define g_CutsceneMatName   RE_ARRAY(0x005EE7EC, char)       // "P____": material name template
#define g_CsSongTable   ((u16*)RE_ADDR(0x005ECE10))               // {song id, ?} per music event id
#define k_CsMedalTint     RE_ARRAY(0x005ECD18, f32)   // [3][3] rgb per medal tier, up to 1.7
#define k_CsMaxTiles      RE_ARRAY(0x005EDF68, u16)   // tile count for World_Init per level (400..700)
#define k_strCsGunA       RE_ARRAY(0x005EE2A8, const char)   // "a"
#define k_strCsGunB       RE_ARRAY(0x005EE2B0, const char)   // "b"
#define k_strCsGunAB      RE_ARRAY(0x005EE2B8, const char)   // "a_b"
#define k_strCsGunCD      RE_ARRAY(0x005EE2C0, const char)   // "c_d"
#define g_CsListenerPos   RE_ARRAY(0x00646230, f32)   // [3] camera position of the last frame, for the listener's velocity
#define g_CsPicHeight     RE_GLOBAL(0x00646250, u16)   // height between the black bars
#define g_CsSongIds       RE_ARRAY(0x00646258, u32)   // songs loaded for the script's music events
#define g_CsBarHeight     RE_GLOBAL(0x00646298, u16)   // height of one black bar, 70/480 of the screen
#define g_CsProjNorms     RE_ARRAY(0x006462A0, HalVec3)   // scratch of Cutscene_ProjectPoint
#define g_CsNumSongs      RE_GLOBAL(0x006465A0, u32)   // entries of g_CsSongIds
#define g_CsProjCache     RE_ARRAY(0x00646718, u16)   // scratch of Cutscene_ProjectPoint
#define g_CsSeqIds        RE_ARRAY(0x00646810, s32)   // [4] music sequences started by event 1 (-1 none)
#define g_CsSkipListHead  RE_GLOBAL(0x00646820, u8)   // leave out the head of the second draw list (medal backdrop up)
#define g_CsBuildingHits  RE_GLOBAL(0x00646828, u8)   // destroyed buildings so far; every other one makes a sound
#define g_CsMusicVolume   RE_GLOBAL(0x00646830, u8)   // volume of the last music event, never read
#define g_CsBlankFrames   RE_GLOBAL(0x006474B8, u8)   // frames left to draw black with the subtitles only
#define g_CsSparkForce    RE_GLOBAL(0x006474C0, ParticleForce)   // gravity of the sparks (effect 6)
#define g_CsSparkAccel    RE_ARRAY(0x006474CC, f32)   // its accel
#define g_CsSparkIsPoint  RE_GLOBAL(0x006474E0, u8)   // its isPoint
#define g_CsFullHeight    RE_GLOBAL(0x006475C4, u16)   // height with the black bars
#define g_CsTurretsBreak  RE_GLOBAL(0x006475C8, u16)   // event 0x15: turrets and buildings get their destroyed model
#define g_CsScaleExtra    RE_GLOBAL(0x0064761C, f32)   // extra scale for type 0x1b objects
#define g_CsLinearKeys    RE_GLOBAL(0x00647628, u16)   // event 0x13: tracks go straight from key to key, no spline
#define g_CsEndAsked      RE_GLOBAL(0x0064762C, u8)   // event 10 or the end of the medal scene: fade out and stop
#define g_CsCamPos        RE_ARRAY(0x00647638, f32)   // [3] camera position
#define g_CsFxIds         RE_ARRAY(0x00647648, s32)   // [4] sound voices started by event 3 (-1 none)
#define g_CsCamera        ((struct Camera*)RE_ADDR(0x00647658))   // camera of g_Viewports[0]
#define g_CsCameraPos     RE_ARRAY(0x00647668, f32)   // its position
#define g_CsWidth         RE_GLOBAL(0x00647750, u16)   // screen width
#define g_CsShowYWing     RE_GLOBAL(0x00647754, u8)   // event 0x16: draw g_CsYWingInst on top
#define g_CsMedalColour   RE_ARRAY(0x00647758, u8)   // rgba for the model of slot 27
#define g_CsNumGroups     RE_GLOBAL(0x006477A4, u32)   // sound groups pushed for the script

RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x004D8A11, void, __cdecl, World_Shutdown, (void));
RE_FUNC(0x0048CE2C, void, __cdecl, TextRes_Free, (void));
RE_FUNC(0x00586D40, u8, __stdcall, gsys_UnregisterResource, (s32 group));

#define CS_ASSERT(cond, text, line) FE_ASSERT(cond, text, "cutscene.c", line)

// 0042a0a8: returns a stored word (unused, first of two stubs)
f32* __cdecl Cutscene_NoOp(void)
{
    return g_CsLastInst;
}
RE_HOOK(0x0042A0A8, Cutscene_NoOp);

// 0042a460
__attribute__((noipa)) void __cdecl Cutscene_NoOp2(void) {}
RE_HOOK(0x0042A460, Cutscene_NoOp2);

// 0042a719
__attribute__((noipa)) void __cdecl Cutscene_ShutdownWorld(void)
{
    Speech_Shutdown();
    World_Shutdown();
}
RE_HOOK(0x0042A719, Cutscene_ShutdownWorld);

// 0042ddf2: free the text, drop every resource group, restore the saved AppDescriptor
__attribute__((noipa)) void __cdecl Cutscene_ReleaseResources(void)
{
    TextRes_Free();
    gsys_UnregisterResource(g_LevelResGroup);
#ifndef RE_V10
    gsys_UnregisterResource(-1);
#endif
    hal_MemCopy(&g_AppDescriptor, &g_CsSavedApp, sizeof(AppDescriptor));
}
RE_HOOK(0x0042DDF2, Cutscene_ReleaseResources);

// 0043266f
FontLayer* __cdecl Cutscene_GetBackdropLayer(Backdrop* b)
{
    return b->Layer;
}
RE_HOOK(0x0043266F, Cutscene_GetBackdropLayer);

// 00432753: copy of Fade_CreateLayer for the cutscene. Differences: RGBA16 material (4 "mips"
// worth of data, no size assert), tile counts rounded up, allocations tagged 0x100.
Backdrop* __cdecl Cutscene_CreateFadeLayer(s16 xsize, s16 ysize)
{
    HalMaterial mat = {};
    mat.flags = HALMATF_TEXTURED;
    mat.scaleU = 1.0f;
    mat.scaleV = 1.0f;
    memcpy(mat.name, g_CutsceneMatName, 6);
    HalTexInfo tex_info = {};
    tex_info.name = g_CutsceneFadeName;
    tex_info.mipCount = 1;
    tex_info.flags = HALTEX_RGBA16;

    CS_ASSERT((xsize & 63) == 0 && (ysize & 15) == 0, "(xsize&63) == ZERO && (ysize&15)==ZERO", 0x11cd);
    Backdrop* b = (Backdrop*)gsys_malloc(sizeof(Backdrop), 0x100);
    CS_ASSERT(b != NULL, "b", 0x11d1);
    memset(b, 0, sizeof(Backdrop));
    b->tileW = 0x40;
    b->tileH = 0x10;
    b->mipCount = 4;
    b->numTiles = (u32)((s32)xsize + b->tileW - 1) / b->tileW;
    b->numTiles *= (u32)((s32)ysize + b->tileH - 1) / b->tileH;
    b->MaterialIDs = (u16*)gsys_malloc(b->numTiles * 2, 0x100);
    CS_ASSERT(b->MaterialIDs != NULL, "b->MaterialIDs", 0x11da);
    FontLayer* l = (FontLayer*)gsys_malloc(sizeof(FontLayer), 0x100);
    b->Layer = l;
    CS_ASSERT(l != NULL, "l", 0x11de);
    memset(l, 0, sizeof(FontLayer));
    l->tiles = (u16*)gsys_malloc(b->numTiles * 2, 0x100);
    CS_ASSERT(l->tiles != NULL, "l->map", 0x11e1);

    s32 blockSize = ((s32)b->tileW * (s32)b->tileH * (s32)b->mipCount) / 2;
    tex_info.width = b->tileW;
    tex_info.height = b->tileH;
    tex_info.mip[0] = (u8*)gsys_malloc((u32)blockSize, 0x100);
    CS_ASSERT(tex_info.mip[0] != NULL, "tex_info.data[0]", 0x11e8);
    memset(tex_info.mip[0], 0xff, (u32)blockSize);

    g_CutsceneFadeName[1] = (char)(g_CutsceneFadeCount + 0x41);
    mat.name[1] = (char)(g_CutsceneFadeCount + 0x41);
    b->MaterialIDs[0] = (u16)hal_MaterialCreateAuto(&mat, &tex_info, 1);
    l->tiles[0] = b->MaterialIDs[0];
    CS_ASSERT(b->MaterialIDs[0] != HAL_MATERR, "b->MaterialIDs[0] != HAL_MATERR", 0x11ed);
    gsys_free(tex_info.mip[0]);

    l->cols = (u16)(xsize / b->tileW);
    l->rows = (u16)(ysize / b->tileH);
    l->scaleY = 1.0f;
    l->scaleX = 1.0f;
    for (u32 i = 1; i < b->numTiles; i++) {
        l->tiles[i] = l->tiles[0];
        b->MaterialIDs[i] = HAL_MATERR;
    }
    b->index = (u8)g_CutsceneFadeCount;
    g_CutsceneFadeCount++;
    return b;
}
RE_HOOK(0x00432753, Cutscene_CreateFadeLayer);

// 0043267a: start a fade to black over the screen of `view`
__attribute__((noipa)) void __cdecl Cutscene_FadeBegin(LayerPool* pool, const HalView* view, f32 speed)
{
    if (g_CutsceneFade)
        return;
    g_CutsceneFadeFull = 0;
    g_CutsceneFadeRate = speed * 30.0f;
    g_CutsceneFade = Cutscene_CreateFadeLayer(0x40, 0x10);
    FontLayer* l = Cutscene_GetBackdropLayer(g_CutsceneFade);
    l->scaleX = (f32)view->width / 64.0f;
    l->scaleY = (f32)view->height / 16.0f;
    l->x = -((f32)view->width / 2.0f);
    l->y = -((f32)view->height / 2.0f);
    l->fog = -100.0f;
    l->flags |= 0x2400000 | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    LayerPool_Add(pool, l, 0);
    LayerPool_SetVisible(pool, l, 1);
}
RE_HOOK(0x0043267A, Cutscene_FadeBegin);

// 00432b46
__attribute__((noipa)) u8 __cdecl Cutscene_FadeIsActive(void)
{
    return g_CutsceneFade != NULL;
}
RE_HOOK(0x00432B46, Cutscene_FadeIsActive);

// 00432b57: like Fade_Update but "full" means alpha above 255 and the hold is 6 frames
__attribute__((noipa)) u8 __cdecl Cutscene_FadeUpdate(LayerPool* pool, const HalView* view, f32 dt)
{
    if (!g_CutsceneFade)
        return 0;
    FontLayer* l = g_CutsceneFade->Layer;
    f32 a = g_CutsceneFadeRate * dt + (f32)l->rgba[3];
    if (a <= 255.0f) {
        l->rgba[3] = (u8)(s32)a;
        return 0;
    }
    l->rgba[3] = 0xff;
    g_CutsceneFadeFull++;
    return g_CutsceneFadeFull > 6;
}
RE_HOOK(0x00432B57, Cutscene_FadeUpdate);

// 00432bdd: remove the fade layer from the pool (the backdrop itself is not freed)
__attribute__((noipa)) void __cdecl Cutscene_FadeEnd(LayerPool* pool)
{
    if (!g_CutsceneFade)
        return;
    LayerPool_Remove(pool, g_CutsceneFade->Layer);
    g_CutsceneFade = NULL;
}
RE_HOOK(0x00432BDD, Cutscene_FadeEnd);

// 00432c0a
__attribute__((noipa)) f32 __cdecl Cutscene_GetFadeProgress(void)
{
    if (!g_CutsceneFade)
        return 1.0f;
    return 1.0f - (f32)g_CutsceneFade->Layer->rgba[3] / 255.0f;
}
RE_HOOK(0x00432C0A, Cutscene_GetFadeProgress);

RE_FUNC(0x0046E464, u16, __cdecl, List_First, (u16 list, void* iter));
RE_FUNC(0x0046E051, void, __cdecl, Obj_Delete, (u16 id));
void __cdecl Cutscene_StartWingRot(void);

// 0042ed6e: delete every object of list `list`
__attribute__((noipa)) void __cdecl Cutscene_FreeList(s32 list)
{
    u8 iter[8];
    u16 id;
    while ((id = List_First(g_ObjListIds[list], iter)) != NODE_NIL)
        Obj_Delete(id);
}
RE_HOOK(0x0042ED6E, Cutscene_FreeList);

// 0042bc9e: compares `len` bytes; 1 when they differ (named FindObject in the first pass)
u8 __cdecl Cutscene_BytesDiffer(const char* a, const char* b, u32 len)
{
    for (u16 i = 0; i < len; i++) {
        if (a[i] != b[i])
            return 1;
    }
    return 0;
}
RE_HOOK(0x0042BC9E, Cutscene_BytesDiffer);

// 0042e6a9: clear the 16 wing rotations (`active` and `from` of the CsWingRot records at 006465b0)
__attribute__((noipa)) void __cdecl Cutscene_ClearSlots(void)
{
    for (u16 i = 0; i < 0x10; i++) {
        *((u8*)&g_CsWingRots[0].active + (u32)i * 0x14) = 0;
        *(u32*)((u8*)&g_CsWingRots[0].from + (u32)i * 0x14) = 0;
    }
    Cutscene_StartWingRot();
}
RE_HOOK(0x0042E6A9, Cutscene_ClearSlots);

// A cutscene scene-graph node (partial): intrusive sibling list {next, prev}, parent, first child
typedef struct CsNode {
    struct CsNode*next;
    struct CsNode*prev;
    struct CsNode*parent;
    struct CsNode*firstChild;
} CsNode;

// 0042c8b3: make `list` (a child) the last child of `node`; next is not cleared when appending
__attribute__((noipa)) void __cdecl Cutscene_LinkNode(CsNode* list, CsNode* node)
{
    list->parent = node;
    if (node->firstChild == NULL) {
        node->firstChild = list;
        list->prev = NULL;
        list->next = NULL;
    } else {
        CsNode* last = node->firstChild;
        while (last->next)
            last = last->next;
        last->next = list;
        list->prev = last;
    }
}
RE_HOOK(0x0042C8B3, Cutscene_LinkNode);

// Remove `node` from the sibling list starting at *head, if it is in it
static bool Cutscene_UnlinkFrom(CsNode* head, CsNode* node)
{
    for (CsNode* p = head; p; p = p->next) {
        if (p == node) {
            if (node->prev)
                node->prev->next = node->next;
            if (node->next)
                node->next->prev = node->prev;
            return true;
        }
    }
    return false;
}

// 0042c917: unlink `node` from the list headed at *head, else from its parent's child list.
// (When node is the head, the successor's prev link is left stale.)
void __cdecl Cutscene_UnlinkNode(CsNode** head, CsNode* node)
{
    if (*head == node) {
        *head = node->next;
        return;
    }
    if (Cutscene_UnlinkFrom(*head, node))
        return;
    CsNode* parent = node->parent;
    CS_ASSERT(parent != NULL, "parent", 0x7e3);
    if (parent->firstChild == node) {
        parent->firstChild = node->next;
        return;
    }
    if (Cutscene_UnlinkFrom(parent->firstChild, node))
        return;
    CS_ASSERT(false, "FALSE", 0x7f5);
}
RE_HOOK(0x0042C917, Cutscene_UnlinkNode);

// 0042b12f: piecewise-linear track of {value, slope, time} keys (12 bytes each). Writes the
// interpolated value at t to *out and returns the key index used.
u16 __cdecl Cutscene_FindKeyframe(const CsKey* track, f32* out, f32 t)
{
    u16 i = 0;
    while (track[i].time <= t)
        i++;
    if (i != 0)
        i--;
    *out = (t - track[i].time) * track[i].slope + track[i].value;
    return i;
}
RE_HOOK(0x0042B12F, Cutscene_FindKeyframe);

// 0042d55f: group number of an object id from the 0x5e entry {id, group} table at 005ece10
__attribute__((noipa)) s16 __cdecl Cutscene_FindGroup(u32 id)
{
    s16 group = -1;
    const u16* table = g_CsSongTable;
    for (u16 i = 0; i < 0x5e; i++) {
        if (table[i * 2] == id) {
            group = (s16)table[i * 2 + 1];
            break;
        }
    }
    CS_ASSERT((u16)group != 0xffff, "group != 0xffff", 0x95b);
    return group;
}
RE_HOOK(0x0042D55F, Cutscene_FindGroup);

// 0042e702: claim a free one of the 16 effect slots (0x14 bytes at 006465b0)
__attribute__((noipa)) void __cdecl Cutscene_AllocSlot(u16 id, f32 t, u32 a, u32 b)
{
    for (u16 i = 0; i < 0x10; i++) {
        CsWingRot* slot = &g_CsWingRots[i];
        if (slot->active == 0) {
            slot->slot = id;
            slot->active = 1;
            *(u32*)&slot->start = a;
            *(u32*)&slot->end = b;
            slot->to = t - 180.0f;
            return;
        }
    }
}
RE_HOOK(0x0042E702, Cutscene_AllocSlot);

// 0042ecbb: look through a model's node table (records: 7 byte name, count at +7, then count
// 0x24 byte entries) for a node called `name` (at most 6 chars) and report flag < count
__attribute__((noipa)) u8 __cdecl Cutscene_FindNode(ModelInst* model, const char* name, s32 flag)
{
    const char* rec = model->def->locators;
    while (*rec != '\0') {
        s32 i = 0;
        while (i < 6 && rec[i] == name[i] && name[i] != '\0')
            i++;
        if (rec[i] == name[i] && name[i] == '\0')
            return flag < (s32)(u8)rec[7];
        rec += (u32)(u8)rec[7] * 0x24 + 8;
    }
    return 0;
}
RE_HOOK(0x0042ECBB, Cutscene_FindNode);

// 0042a0b2: which (level, type) pairs have a cutscene: levels < 16 with type 0/1, plus type 2
// for levels 3 and 0x13
__attribute__((noipa)) u8 __cdecl Cutscene_IsPlayable(u8 level, u8 type)
{
    bool ok = level < 0x10 && type < 2;
    if (level == LEVEL_CORELLIA && type == 2)
        ok = true;
    if (level == LEVEL_TEST && type == 2)
        ok = true;
    return ok;
}
RE_HOOK(0x0042A0B2, Cutscene_IsPlayable);

RE_FUNC(0x0046E422, void*, __cdecl, Obj_Get, (u16 id));
RE_FUNC(0x0046E537, u16, __cdecl, List_Next, (void* iter));

// 0042fe81: find the object of list `list` whose instance name equals `name`; its id goes to
// *out when out != NULL. Returns the GameObj or NULL.
void* __cdecl Cutscene_CreateObject(const char* name, s32 list, u16* out)
{
    u8 iter[8];
    u16 id = List_First(g_ObjListIds[list], iter);
    while (id != NODE_NIL) {
        GameObj* obj = Obj_Get(id);
        if (obj) {
            ModelInst* inst = obj->inst;
            if (inst && strcmp(name, inst->def->name) == 0) {
                if (out)
                    *out = id;
                return obj;
            }
        }
        id = List_Next(iter);
    }
    return NULL;
}
RE_HOOK(0x0042FE81, Cutscene_CreateObject);

// 0042ff4b: store a missile record in the first free of the 64 slots
__attribute__((noipa)) void __cdecl Cutscene_FindFreeMissile(const void* m)
{
    for (u32 i = 0; i < 0x40; i++) {
        CsMissile* slot = &g_CsMissiles[i];
        if (slot->state == 0) {
            hal_MemCopy(slot, m, sizeof(CsMissile));
            return;
        }
    }
}
RE_HOOK(0x0042FF4B, Cutscene_FindFreeMissile);

RE_FUNC(0x0046FA6C, void, __cdecl, Model_LoadPackage, (const char* name, void* tint, u32 texFlags, u32 objFlags));
RE_FUNC(0x004706D7, void*, __cdecl, Model_CreateInst, (const char* name));
RE_FUNC(0x0046EACF, u16, __cdecl, Ref_GetId, (u16 list));
RE_FUNC(0x00473369, void, __cdecl, Particle_DestroyEmitter, (u16 id));
RE_FUNC(0x0046E945, void, __cdecl, List_Free, (u16 list));

// 0042f033: the Y-wing flyby model is only loaded for (level 4, type 1) and (level 7, type 0)
__attribute__((noipa)) void __cdecl Cutscene_InitYWing(s8 level, s8 type)
{
    g_CsYWingInst = NULL;
    if ((level == LEVEL_GERRARD_V && type == 1) || (level == LEVEL_KILE_II && type == 0)) {
        Model_LoadPackage("frontend/cut_ywng/cut_ywng", NULL, 1, 0x10000);
        g_CsYWingInst = Model_CreateInst("cut_ywng");
    }
}
RE_HOOK(0x0042F033, Cutscene_InitYWing);

RE_FUNC(0x00568670, void, __thiscall, hal_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568870, void, __thiscall, hal_MtxRotateZ, (HalMatrix* m, f32 deg));
RE_FUNC(0x005686B0, void, __thiscall, hal_MtxRotateX, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568580, void, __thiscall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x005690D0, void, __fastcall, hal_MtxMulQuat, (HalMatrix* m, HalQuat* q));
RE_FUNC(0x0059E334, double, __cdecl, crt_sin, (double x));
#define g_CutsceneTime RE_GLOBAL(0x00647634, f32)   // seconds since Cutscene_Play started

// 0042f09f: pose the Y-wing flyby model (scale 0.1, wobbling +-4 deg about Z and +-1.5 deg about X
// with the cutscene time, nudged by (0, 0.09, 0.49), then rotated by q and moved to pos)
void __cdecl Cutscene_UpdateYWing(const f32* pos, HalQuat* q)
{
    ModelInst* inst = g_CsYWingInst;
    if (!inst)
        return;
    HalMatrix* m = &inst->nodes[0].local;
    hal_MtxSetScale(m, 0.1f, 0.1f, 0.1f);
    f32 roll = (f32)(crt_sin((double)g_CutsceneTime * 1.2f) * 4.0);
    hal_MtxRotateZ(m, roll);
    f32 pitch = (f32)(crt_sin((double)g_CutsceneTime * 2.0f) * 1.5);
    hal_MtxRotateX(m, pitch);
    hal_MtxAddTranslation(m, 0.0f, 0.0899999961f, 0.49f);
    hal_MtxMulQuat(m, q);
    hal_MtxAddTranslation(m, pos[0], pos[1], pos[2]);
}
RE_HOOK(0x0042F09F, Cutscene_UpdateYWing);

// 00431201: free the emitter list of the slot `idx` together with its first emitter
__attribute__((noipa)) void __cdecl Cutscene_SendListMessage(u32 idx)
{
    CsSlot* slot = &cut_objs[idx & 0xff];
    u16 list = slot->emitters;
    if (list != NODE_NIL) {
        u16 id = Ref_GetId(slot->emitters);
        if (id != NODE_NIL)
            Particle_DestroyEmitter(id);
        List_Free(list);
        slot->emitters = NODE_NIL;
    }
}
RE_HOOK(0x00431201, Cutscene_SendListMessage);

// 00432c4b: model name of the turret-like object types used in cutscenes
const char* __cdecl Frontend_GetTurretModelName(u8 objType)
{
    switch (objType) {
    case 0x0d: return "i_gtu_hi";
    case 0x28: return "megaturret";
    case 0x2a: return "b_lrsp";
    case 0x2b: return "reb_transport";
    case 0x2e: return "r_combat";
    case 0x41: return "r_tur_hi";
    case 0x42: return "b_ttu_hi";
    default: return NULL;
    }
}
RE_HOOK(0x00432C4B, Frontend_GetTurretModelName);

// 0042ff1a: free all 64 missile slots
__attribute__((noipa)) void __cdecl Cutscene_ClearMissiles(void)
{
    for (u32 i = 0; i < 0x40; i++)
        g_CsMissiles[i].state = 0;
}
RE_HOOK(0x0042FF1A, Cutscene_ClearMissiles);

RE_FUNC(0x0056A0F0, u32, __fastcall, hal_GetFrameTiming, (HalFrameTiming* out));
RE_FUNC(0x0059E3D0, double, __cdecl, crt_fmod, (double x, double y));

// 00431c20: like Frontend_GetFrameDelta but without the upper clamp (floor of 1/60 only)
__attribute__((noipa)) f32 __cdecl Cutscene_GetFrameTime(void)
{
    HalFrameTiming timing;
    hal_GetFrameTiming(&timing);
    f32 t = timing.flipTime;
    g_RenderFrameCount++;
    f32 rem = (f32)crt_fmod((double)t, (double)timing.refreshPeriod);
    if (rem > 0.0f) {
        if ((double)rem / (double)timing.refreshPeriod < 0.5)
            t = (f32)((double)t - (double)rem);
        else
            t = (f32)(((double)t + (double)timing.refreshPeriod) - (double)rem);
    }
    if (t <= 0.0f)
        t = 0x1.1111122p-6f;
#ifdef RE_VR
    vr_FrameTime(&t);
#endif
    return t;
}
RE_HOOK(0x00431C20, Cutscene_GetFrameTime);

// 00431cbb: same walk as Frontend_ProjectPoint with the cutscene's own scratch tables
void Model_ProjectLighting(HalObject* a, HalMatrix* m, f32* p, f32 scale, u16* cache, HalVec3* norms);   // title.c
void __cdecl Cutscene_ProjectPoint(HalObject* a, HalMatrix* m, f32* p, f32 scale)
{
    Model_ProjectLighting(a, m, p, scale, g_CsProjCache, g_CsProjNorms);
}
RE_HOOK(0x00431CBB, Cutscene_ProjectPoint);

// ---------------------------------------------------------------------------------------------
// Round 9: more of the cutscene player

RE_FUNC(0x0046D80A, s32, __cdecl, msg_SendToList, (u16 list, s16 msg, void* data));
RE_FUNC(0x00568950, void, __fastcall, hal_MtxTransformPoint, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x004734B1, void, __cdecl, Particle_SetEmitterPos, (s16 id, f32* pos));

RE_VAR(0x006475D0, HalNode, g_CsOverlayNode);
RE_VAR_DEF(0x006475D0, 0x4c, HalNode, g_CsOverlayNode);
RE_VAR(0x00647760, HalObject, g_CsOverlayObj);
RE_VAR_DEF(0x00647760, 0x44, HalObject, g_CsOverlayObj);

// MSG_DRAW data of the cutscene, with its lists and the rectangles to clear (as Viewport has them)
RE_VAR(0x006467B0, DrawMsgArgs, g_CsDraw);
RE_VAR_DEF(0x006467B0, 0x50, DrawMsgArgs, g_CsDraw);
RE_VAR(0x00646798, HalNode*[VPLIST_COUNT], g_CsDrawLists);
RE_VAR_DEF(0x00646798, 0x10, HalNode*[VPLIST_COUNT], g_CsDrawLists);
RE_VAR(0x006465A8, ClearRectList, g_CsClear);
RE_VAR_DEF(0x006465A8, 0x8, ClearRectList, g_CsClear);
RE_VAR(0x006466F0, ClearRect[4], g_CsClearRects);
RE_VAR_DEF(0x006466F0, 0x20, ClearRect[4], g_CsClearRects);

// 0042a891: send the draw message (4, g_CsDraw) to lists 3,4,6,8,10,7 and the world node,
// then push the static node at 006475d0 on the front of the view's node list.
__attribute__((noipa)) void __cdecl Cutscene_SendDrawMessages(HalView* view)
{
    void* args = &g_CsDraw;
    msg_SendToList(g_ObjListIds[OBJLIST_SHOTS_A], MSG_DRAW, args);
    msg_SendToList(g_ObjListIds[OBJLIST_SHOTS_B], MSG_DRAW, args);
    msg_SendToList(g_ObjListIds[OBJLIST_ENEMY_BUILDING], MSG_DRAW, args);
    msg_SendToList(g_ObjListIds[OBJLIST_FRIEND_BUILDING], MSG_DRAW, args);
    msg_SendToList(g_ObjListIds[OBJLIST_MISC], MSG_DRAW, args);
    msg_SendToList(g_ObjListIds[OBJLIST_ENEMY_GROUND], MSG_DRAW, args);
    msg_SendToList((u16)*(s32*)&world_node_id, MSG_DRAW, args);
    HalNode* node = &g_CsOverlayNode;
    node->next = view->root;
    if (node->next != NULL)
        node->next->prev = node;
    node->prev = NULL;
    view->root = node;
}
RE_HOOK(0x0042A891, Cutscene_SendDrawMessages);

// 0042db0a: sort the script's events into ascending order of their frame (exchange sort).
void __cdecl Cutscene_UpdateExtraObjects(CsScript* script)
{
    u16 count = script->numEvents;
    if (count <= 1)
        return;
    for (u16 i = 0; i < script->numEvents; i++) {
        for (u16 j = (u16)(i + 1); j < script->numEvents; j++) {
            CsEvent* a = &script->events[i];
            CsEvent* b = &script->events[j];
            if (a->frame > b->frame) {
                CsEvent tmp;
                tmp = *a;
                *a = *b;
                *b = tmp;
            }
        }
    }
}
RE_HOOK(0x0042DB0A, Cutscene_UpdateExtraObjects);

// 0043110f: for each of the script's objects with an emitter list: move the list's first emitter
// to (0, -0.1, -0.4) in the slot's world matrix; if the list has no emitter left, free the list.
__attribute__((noipa)) void __cdecl Cutscene_ComputeBounds(CsScript* obj)
{
    for (u32 i = 0; i < obj->numObjects; i++) {
        u16 list = cut_objs[i].emitters;
        if (list == NODE_NIL)
            continue;
        u16 emitter = Ref_GetId(list);
        if (emitter != NODE_NIL) {
            HalVec3 local = {0.0f, -0.1f, -0.4f};
            HalVec3 world;
            hal_MtxTransformPoint(&cut_objs[i].world, &local, &world);
            Particle_SetEmitterPos((s16)emitter, (f32*)&world);
        } else {
            List_Free(list);
            cut_objs[i].emitters = NODE_NIL;
        }
    }
}
RE_HOOK(0x0043110F, Cutscene_ComputeBounds);

RE_FUNC(0x00568550, void, __thiscall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x005685F0, void, __thiscall, hal_MtxPreScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00471C50, void*, __cdecl, Model_FindNode, (void* inst, const char* name, void** outInfo));
f32 __cdecl Math_SmoothStep(f32 t);   // math_utility.c
RE_VAR(0x006475C0, CsScript *, g_CsScript);
RE_VAR_DEF(0x006475C0, 0x4, CsScript *, g_CsScript);
RE_VAR(0x0064623C, LayerPool *, g_CsFadePool);
RE_VAR_DEF(0x0064623C, 0x4, LayerPool *, g_CsFadePool);
RE_VAR(0x00646710, Backdrop *, g_CsFactorBackdrop);
RE_VAR_DEF(0x00646710, 0x4, Backdrop *, g_CsFactorBackdrop);
RE_VAR(0x00646714, Backdrop *, g_CsNintendoBackdrop);
RE_VAR_DEF(0x00646714, 0x4, Backdrop *, g_CsNintendoBackdrop);
RE_VAR(0x0064682C, Backdrop *, g_CsFactor5Backdrop);
RE_VAR_DEF(0x0064682C, 0x4, Backdrop *, g_CsFactor5Backdrop);
RE_VAR(0x006475CC, Backdrop *, g_CsLogoBackdrop);
RE_VAR_DEF(0x006475CC, 0x4, Backdrop *, g_CsLogoBackdrop);
RE_VAR(0x00647644, LayerPool *, g_CsLayerPool);
RE_VAR_DEF(0x00647644, 0x4, LayerPool *, g_CsLayerPool);

// 0042eabf: pose the two wing nodes of a craft model. For node a and node b: reset the node's matrix, then apply
// the node info: flags bit0 = translate by -pivot, bit1 = scale, bit2 = quaternion (rot); rotate about Z by
// +angle (a) / -angle (b); bit3 = extra offset, which is added to the bit0 translation back or applied alone.
void __cdecl Cutscene_ApplyTransform(ModelNode* nodeA, ModelNode* nodeB, CsNodeInfo* infoA, CsNodeInfo* infoB, f32 angle)
{
    if (!nodeA || !nodeB)
        return;
    for (u16 i = 0; i < 2; i++) {
        HalMatrix* m = &(i == 0 ? nodeA : nodeB)->local;
        CsNodeInfo* info = i == 0 ? infoA : infoB;
        u32 flags;
        hal_MtxIdentity(m);
        flags = info->flags;
        if (flags & NODE_PIVOT)
            hal_MtxAddTranslation(m, -info->pivot.x, -info->pivot.y, -info->pivot.z);
        if (info->flags & NODE_SCALE)
            hal_MtxPreScale(m, info->scale.x, info->scale.y, info->scale.z);
        if (info->flags & NODE_ROT)
            hal_MtxMulQuat(m, &info->rot);
        f32 a = i == 0 ? angle : -angle;
        hal_MtxRotateZ(m, a);
        if ((info->flags & NODE_OFFSET) && (info->flags & NODE_PIVOT)) {
            hal_MtxAddTranslation(m, info->offset.x + info->pivot.x,
                                  info->offset.y + info->pivot.y,
                                  info->offset.z + info->pivot.z);
        } else if (info->flags & NODE_OFFSET) {
            hal_MtxAddTranslation(m, info->offset.x, info->offset.y, info->offset.z);
        } else if (info->flags & NODE_PIVOT) {
            hal_MtxAddTranslation(m, info->pivot.x, info->pivot.y, info->pivot.z);
        }
    }
}
RE_HOOK(0x0042EABF, Cutscene_ApplyTransform);

// Craft types whose model has "wngrot_a/b" nodes: 2, 0xf, 0x10
static bool Cutscene_HasWingRot(u8 type)
{
    return type == 2 || (type > 0xe && type <= 0x10);
}

// 0042e792: for every script event of kind 0xb at frame 0 with arg[2] == 0 whose craft (arg[0])
// has wing nodes: pose them at the event's angle (arg[1]).
void __cdecl Cutscene_StartWingRot(void)
{
    for (u16 i = 0; i < g_CsScript->numEvents; i++) {
        CsEvent* rec = &g_CsScript->events[i];
        if (rec->kind != 0xb || rec->frame != 0 || rec->arg[2] != 0)
            continue;
        u16 craft = (u16)rec->arg[0];
        u8 type = cut_objs[craft].craft;
        if (!Cutscene_HasWingRot(type))
            continue;
        f32 angle = (f32)rec->arg[1];
        void* infoA;
        void* infoB;
        void* nodeA = Model_FindNode(cut_objs[craft].Instance, "wngrot_a", &infoA);
        void* nodeB = Model_FindNode(cut_objs[craft].Instance, "wngrot_b", &infoB);
        Cutscene_ApplyTransform(nodeA, nodeB, infoA, infoB, angle);
    }
}
RE_HOOK(0x0042E792, Cutscene_StartWingRot);

// 0042e915: advance the 16 wing rotations (CsWingRot). Angle = smoothstep(clamped progress) between
// from and to; at progress > 1 the slot ends with from = to.
__attribute__((noipa)) void __cdecl Cutscene_UpdateWingRot(f32 dt)
{
    for (u16 i = 0; i < 0x10; i++) {
        CsWingRot* s = &g_CsWingRots[i];
        if (s->active == 0)
            continue;
        u8 type = cut_objs[s->slot].craft;
        double kd = ((double)dt - (double)s->start) / ((double)s->end - (double)s->start);
        f32 k = (f32)kd;
        if (kd > 1.0) {   // the original compares the unrounded x87 value here
            k = 1.0f;
            s->active = 0;
            s->from = s->to;
        } else if (k < 0.0f) {
            k = 0.0f;
        }
        k = Math_SmoothStep(k);
        if (!Cutscene_HasWingRot(type)) {
            s->active = 0;
            continue;
        }
        f32 angle = (f32)(((double)s->to - (double)s->from) * (double)k + (double)s->from);
        void* infoA;
        void* infoB;
        void* nodeA = Model_FindNode(cut_objs[s->slot].Instance, "wngrot_a", &infoA);
        void* nodeB = Model_FindNode(cut_objs[s->slot].Instance, "wngrot_b", &infoB);
        Cutscene_ApplyTransform(nodeA, nodeB, infoA, infoB, angle);
    }
}
RE_HOOK(0x0042E915, Cutscene_UpdateWingRot);

RE_FUNC(0x00586B90, s32, __stdcall, gsys_RegisterResource, (const char* name));
RE_FUNC(0x00588070, void, __fastcall, gsys_ChangeMode, (void* video, void* hal, void* sound));
RE_FUNC(0x00488860, void, __cdecl, SongMgr_Stub0, (s32 arg));
RE_FUNC(0x0046D250, void, __cdecl, Node_InitPool, (void));
RE_FUNC(0x0046D9C8, void, __cdecl, Obj_InitPool, (void));
RE_FUNC(0x00466160, void, __cdecl, ObjLists_Create, (void));
RE_FUNC(0x0045D2B0, void, __cdecl, Audio_LoadSoundBanks, (void));
RE_FUNC(0x0048CCF2, void, __cdecl, TextRes_LoadGame, (const char* name));
RE_FUNC(0x0048BB70, void, __cdecl, Subtitles_Init, (void));
RE_FUNC(0x0048BC6E, void, __cdecl, Subtitles_SetPosition, (s16 x, s16 y));
RE_FUNC(0x0056E9C0, u32, __fastcall, hal_SetDefaultRenderMode, (u32 mode));

// 0042dbf1: set up the cutscene display: save the AppDescriptor (to 006474e8), letterbox it
// (bars = 70/480 of the height, none for type 0x13), switch mode, register the "data" resource
// groups, init object pools, sounds, text and subtitles, fill the screen record `out`
// (size, centre, field of view, near and far plane) and create two layer pools.
__attribute__((noipa)) void __cdecl Cutscene_InitDisplay(HalView* view, s8 type)
{
    AppDescriptor* app = &g_AppDescriptor;
    hal_MemCopy(&g_CsSavedApp, app, sizeof(AppDescriptor));
    g_CsWidth = 0x280;
    g_CsPicHeight = 0x154;
    g_CsBarHeight = (u16)(s32)((double)(s32)(s16)app->video.height * (double)70.0f / (double)480.0f);
    if ((u8)type == 0x13)
        g_CsBarHeight = 0;
    g_CsWidth = app->video.width;
    g_CsPicHeight = (u16)((s16)app->video.height - g_CsBarHeight * 2);
    g_CsFullHeight = (u16)(g_CsPicHeight + g_CsBarHeight * 2);
    app->video.width = g_CsWidth;
    app->video.height = g_CsPicHeight;
    app->hal.borderTop = g_CsBarHeight;
    app->hal.borderBottom = g_CsBarHeight;
    app->sound.enabled = 0x12;
    app->sound.voices = 0x10;
    app->sound.channels = 6;
#ifdef RE_VR
    if (vr_Session())
        menuScale_Wide(1);                // in the size of an eye's picture
#endif
    gsys_ChangeMode(&app->video, &app->hal, &app->sound);
    g_LevelResGroup = gsys_RegisterResource("data");
#ifndef RE_V10
    gsys_RegisterResource("data2");
#endif
    SongMgr_Stub0(2);
    Node_InitPool();
    Obj_InitPool();
    ObjLists_Create();
    Audio_LoadSoundBanks();
    TextRes_LoadGame("game_TXT");
    Subtitles_Init();
    Subtitles_SetPosition(0, -4);
    view->lights = NULL;
    view->bitmaps = NULL;
    view->backBitmaps = NULL;
    view->width = g_CsWidth;
    view->height = g_CsPicHeight;
    view->centerX = g_CsWidth >> 1;
    view->centerY = g_CsPicHeight >> 1;
    view->fovDeg = 65.0f;
    view->zNear = 0.1171875f;
    view->zFar = 93.75f;
    hal_SetDefaultRenderMode(1);
    g_CsFadePool = LayerPool_Create(4);
    g_CsLayerPool = LayerPool_Create(4);
}
RE_HOOK(0x0042DBF1, Cutscene_InitDisplay);

RE_FUNC(0x0046F44C, void, __cdecl, Frame_FromMatrix, (void* out, HalMatrix* m));
RE_FUNC(0x005685B0, void, __thiscall, hal_MtxSetTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x00568790, void, __fastcall, hal_MtxRotateY, (HalMatrix* m, f32 deg));
RE_FUNC(0x0056E960, u8, __thiscall, hal_ClearObjectViewFlags, (void* obj));
RE_FUNC(0x005682E0, void, __fastcall, hal_MtxMul, (HalMatrix* a, HalMatrix* b, HalMatrix* out));

// 0042a728: build the static draw message (g_CsDraw, g_CsDrawLists, g_CsClear), the overlay node and its dummy
// object with a 512.0 radius, and the view matrix translation from the frame of `m`.
__attribute__((noipa)) void __cdecl Cutscene_InitNodeMatrices(HalView* view, HalMatrix* m)
{
    view->root = NULL;
    for (u8 i = 0; i < 4; i++)
        g_CsDrawLists[i] = NULL;
    g_CsDraw.view = view;
    g_CsDraw.drawList[0] = &g_CsDrawLists[0];
    g_CsDraw.drawList[1] = &g_CsDrawLists[1];
    g_CsDraw.drawList[2] = &g_CsDrawLists[2];
    g_CsDraw.drawList[3] = &g_CsDrawLists[3];
    g_CsDraw.clear = &g_CsClear;
    g_CsDraw.overlay = &g_CsOverlayObj;
    g_CsClear.count = 0;
    g_CsClear.rects = g_CsClearRects;
    Frame_FromMatrix(&g_CsDraw.camera, m);
    HalNode* node = &g_CsOverlayNode;
    node->children = NULL;
    node->parent = NULL;
    node->prev = NULL;
    node->next = NULL;
    node->unk_14 = 0;
    node->objects = &g_CsOverlayObj;
    hal_MtxSetTranslation(&node->local, g_CsDraw.camera.pos.x, g_CsDraw.camera.pos.y, g_CsDraw.camera.pos.z);
    HalObject* obj = &g_CsOverlayObj;
    obj->source = NULL;
    obj->prev = NULL;
    obj->next = NULL;
    obj->flags = HALOBJ_SPRITES | 0x9000000;
    obj->lights = NULL;
    obj->numNormals = 0;
    obj->numVerts = 0;
    obj->prims = NULL;
    hal_ClearObjectViewFlags(obj);
}
RE_HOOK(0x0042A728, Cutscene_InitNodeMatrices);

RE_VAR(0x00646800, u32*[4], fire_colors);  // [3] colour tables chosen at random for type 6
RE_VAR_DEF(0x00646800, 0x10, u32*[4], fire_colors);

// 00430780: three 32 entry 4 byte colour ramps for the fire effect (pointers at 00646800): odd
// entries fade with 0xff - 7j (table 0 all channels, 1 byte 1 only, 2 byte 0 plus a third of it in
// byte 1); even entries are zero except table 2 ({0x50, 0x50, 0xc8, 0xc8}).
void __cdecl Cutscene_InitFire(void)
{
    u8** tables = (u8**)fire_colors;
    for (s8 i = 0; i < 3; i++) {
        tables[i] = (u8*)gsys_malloc(0x80, 0x100);
        CS_ASSERT(tables[i] != NULL, "fire_colors[i]", 0xe3f);
        for (s8 j = 0; j < 0x20; j++) {
            u8 v8 = 0, v10 = 0, vc = 0, v4 = 0xff;
            if (j & 1) {
                switch (i) {
                case 0:
                    v4 = (u8)(0xff - j * 7);
                    v8 = v4;
                    v10 = v8;
                    vc = v10;
                    break;
                case 1:
                    v10 = (u8)(0xff - j * 7);
                    break;
                case 2:
                    vc = (u8)(0xff - j * 7);
                    v10 = (u8)(vc / 3);
                    break;
                }
            } else {
                switch (i) {
                case 0:
                case 1:
                    v4 = 0;
                    v8 = v4;
                    v10 = v8;
                    vc = v10;
                    break;
                case 2:
                    v4 = 0xc8;
                    v8 = v4;
                    v10 = 0x50;
                    vc = v10;
                    break;
                }
            }
            tables[i][j * 4 + 0] = vc;
            tables[i][j * 4 + 1] = v10;
            tables[i][j * 4 + 2] = v8;
            tables[i][j * 4 + 3] = v4;
        }
    }
}
RE_HOOK(0x00430780, Cutscene_InitFire);

// 0042d8d6: work out where every object of the script is. Without a model (CSOBJ_MODEL) its slot gets the position 0
// and an identity world matrix. With one the world matrix is composed from the model's node and
// its parents (at most 8 deep), and its translation copied to pos.
void __cdecl Cutscene_UpdateTimers(CsScript* script)
{
    for (s16 i = 0; i < script->numObjects; i++) {
        CsSlot* slot = &cut_objs[i];
        if (!(script->objects[i].flags & CSOBJ_MODEL)) {
            slot->pos.x = 0.0f;
            slot->pos.y = 0.0f;
            slot->pos.z = 0.0f;
            hal_MtxIdentity(&slot->world);
            continue;
        }
        HalMatrix* mats[9];
        s16 n = 0;
        ModelNode* node = slot->Instance->nodes;
        for (;;) {
            mats[n] = &node->local;
            if (node->parent == NULL)
                break;
            node = node->parent;
            n++;
            CS_ASSERT(n < 8, "i < 8", 0x9e0);
            if (n >= 9)
                break;
        }
        hal_MtxIdentity(&cut_objs[i].world);
        for (s16 k = n; k >= 0; k--) {
            HalMatrix tmp = cut_objs[i].world;
            hal_MtxMul(&tmp, mats[k], &cut_objs[i].world);
        }
        slot = &cut_objs[i];
        slot->pos.x = slot->world.t.x;
        slot->pos.y = slot->world.t.y;
        slot->pos.z = slot->world.t.z;
    }
}
RE_HOOK(0x0042D8D6, Cutscene_UpdateTimers);

RE_FUNC(0x0047F95D, void, __cdecl, Sfx_RandomRange, (f32* out, f32 lo, f32 hi));
void __cdecl Cutscene_UpdateObject(u8 id, u8 kind, f32* pos, f32* out);
RE_FUNC(0x0059E570, int, __cdecl, crt_strcmp, (const char* a, const char* b));
RE_FUNC(0x0059EC10, char*, __cdecl, crt_strcpy, (char* dst, const char* src));

// 0042aed3: sample the keyframe track `a` (see Cutscene_FindKeyframe) at time t (arg c is the
// duration the script's key count n = script[0x44] maps onto). With flag 00647628 clear, or when the
// last argument is set, use a Catmull-Rom spline through the 4 keys around key index n/c*t;
// near the ends (k0 < 0, k2 or k3 > 1) or with the flag set and d clear, plain linear keyframes.
// All of it is x87 double precision, rounded to f32 where the original stores a float.
void __cdecl Cutscene_PlaceObject(const CsKey* a, f32* out, f32 t, f32 c, s8 d)
{
    u32 n = g_CsScript->numFrames;
    s32 idx = (s32)(long long)((double)n / (double)c * (double)t);
    f32 k[4];
    k[0] = (f32)((double)(idx - 1) / ((double)n / (double)c));
    k[1] = (f32)((double)idx / ((double)n / (double)c));
    k[2] = (f32)((double)(idx + 1) / ((double)n / (double)c));
    k[3] = (f32)((double)(idx + 2) / ((double)n / (double)c));
    if (k[0] < 0.0f || k[2] > 1.0f || k[3] > 1.0f ||
        !(g_CsLinearKeys == 0 || (u8)d != 0)) {
        Cutscene_FindKeyframe(a, out, t);
        return;
    }
    f32 v[4];
    for (u16 j = 0; j < 4; j++)
        Cutscene_FindKeyframe(a, &v[j], k[j]);
    double dd = (double)k[2] - (double)k[1];
    f32 dt = (f32)dd;
    if (dd < (double)5.0e-5f)
        dt = 5.0e-5f;                       // 0x3851b717
    double ud = ((double)t - (double)k[1]) / (double)dt;
    f32 u = (f32)ud;
    double p2 = ud * (double)u;
    f32 u2 = (f32)p2;
    double p3 = p2 * (double)u;
    f32 u3 = (f32)p3;
    f32 w0 = (f32)((-0.5 * (double)u3 + (double)u2) + (-0.5 * (double)u));
    f32 w1 = (f32)((1.5 * (double)u3 + (-2.5 * (double)u2)) + 1.0);
    f32 w2 = (f32)((-1.5 * (double)u3 + 2.0 * (double)u2) + 0.5 * (double)u);
    f32 w3 = (f32)(0.5 * (double)u3 + (-0.5 * (double)u2));
    *out = (f32)((((double)w0 * (double)v[0] + (double)w1 * (double)v[1]) + (double)w2 * (double)v[2]) +
                 (double)w3 * (double)v[3]);
}
RE_HOOK(0x0042AED3, Cutscene_PlaceObject);

// 0042edb4: for the model `name`, when a script is running (word 006475c8): the turret models (and
// on level 7 the buildings selected by `c` 1..4) get a destroyed-model name copied to `dst`; the
// building ones also toggle a counter (byte 00646828) so only every other call plays the effect.
// Returns whether it is one of those; if so and `obj` is given, plays a random-pitch (0.8..1.5) sound.
u8 __cdecl Cutscene_CreateTurret(const char* name, char* dst, void* obj, u8 c)
{
    u8 isTurret = 0;
    u8 isBuilding = 0;
    if (g_CsTurretsBreak != 0) {
        if (crt_strcmp(name, "i_gtu_hi") == 0) {
            if (dst) crt_strcpy(dst, "i_gtu_hi_dst");
            isTurret = 1;
        }
        if (crt_strcmp(name, "i_mtu_hi") == 0) {
            if (dst) crt_strcpy(dst, "i_gtu_hi_dst");
            isTurret = 1;
        }
        if (crt_strcmp(name, "megaturret") == 0) {
            if (dst) crt_strcpy(dst, "megaturdst");
            isTurret = 1;
        }
        if (crt_strcmp(name, "r_tur_hi") == 0) {
            if (dst) crt_strcpy(dst, "r_tur_dst");
            isTurret = 1;
        }
        if (crt_strcmp(name, "b_ttu_hi") == 0) {
            if (dst) crt_strcpy(dst, "b_ttu_dst");
            isTurret = 1;
        }
        if (g_GameInfo.level == LEVEL_KILE_II && !isTurret) {
            static const char* const dsts[4] = {"bld_a_dst", "bld_b_dst", "bld_c_dst", "fueltnk_dst"};
            u32 sel = (u32)c - 1;
            if (sel <= 3) {
                if (dst) crt_strcpy(dst, dsts[sel]);
                isBuilding = 1;
                isTurret = 1;
            }
        }
    }
    u8 play = 1;
    if (isBuilding) {
        g_CsBuildingHits++;
        if (g_CsBuildingHits & 1)
            play = 0;
    }
    if (isTurret && obj && play) {
        f32 v[3] = {0.3f, 1.0f, 0.2f};
        Sfx_RandomRange(v, 0.8f, 1.5f);
        Cutscene_UpdateObject(0, 5, obj, v);
    }
    return isTurret;
}
RE_HOOK(0x0042EDB4, Cutscene_CreateTurret);

RE_FUNC(0x0056EA70, u8, __fastcall, hal_SetBorderColor, (u8 r, u8 g, u8 b));
RE_FUNC(0x0056DF70, u8, __fastcall, hal_SetClearRectList, (ClearRectList* list));
RE_FUNC(0x0056EA90, u8, __fastcall, hal_SetBorderFlagA, (u8 on));
RE_FUNC(0x0056EAA0, u8, __fastcall, hal_SetBorderFlagB, (u8 on));
RE_FUNC(0x0056EAB0, u8, __fastcall, hal_SetBorderFlagC, (u8 on));
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (HalView* view));
RE_FUNC(0x0056E330, u8, __cdecl, hal_FinishView, (void));
RE_FUNC(0x0048BD5C, void, __cdecl, Subtitles_Draw, (HalView* view));
RE_FUNC(0x0043AA6F, FontLayer*, __cdecl, LayerPool_BuildDrawList, (LayerPool* p));

// 0042a96d: render the cutscene frame. While the pause counter (byte 006474b8) is positive: one
// black view with only the subtitles. Otherwise 1) the first list with the border colour
// 00703f88 and the backdrop layers of pool 00647644, 2) the second list (or its head's
// first link when byte 00646820 is set) with no layers, 3) the original lists plus the subtitle pool
// 0064623c, and 4) the optional Y-wing model (00646824) alone with a narrow view (near plane 0.1171875,
// far plane 27.34375). `flag` is the cutscene type (0x13 / 10 change the border setup).
__attribute__((noipa)) void __cdecl Cutscene_RenderView(HalView* v, s8 flag)
{
    if (g_CsBlankFrames > 0) {
        hal_SetBorderColor(0, 0, 0);
        hal_SetClearRectList(NULL);
        hal_SetBorderFlagA(1);
        v->root = NULL;
        v->bitmaps = NULL;
        v->backBitmaps = NULL;
        Subtitles_Draw(v);
        hal_RenderView(v);
        g_CsBlankFrames--;
        return;
    }
    if ((u8)flag != 0x13) {
        if ((u8)flag == 10) {
            hal_SetBorderFlagA(0);
        } else if (g_CsClear.count == 0) {
            hal_SetBorderFlagA(0);
        } else {
            hal_SetClearRectList(&g_CsClear);
            hal_SetBorderFlagA(1);
        }
    } else {
        hal_SetBorderFlagA(1);
    }
    HalNode* savedList = v->root;
    v->root = g_CsDrawLists[VPLIST_FIRST];
    v->bitmaps = NULL;
    v->backBitmaps = LayerPool_BuildDrawList(g_CsLayerPool);
    hal_SetBorderColor(g_WorldFogColor[0], g_WorldFogColor[1], g_WorldFogColor[2]);
    hal_RenderView(v);
    hal_FinishView();
    hal_SetBorderFlagA(0);
    v->backBitmaps = NULL;
    v->root = g_CsDrawLists[VPLIST_SECOND];
    if (g_CsSkipListHead)
        v->root = v->root->next;
    hal_RenderView(v);
    hal_FinishView();
    v->root = savedList;
    v->bitmaps = LayerPool_BuildDrawList(g_CsFadePool);
    Subtitles_Draw(v);
    hal_RenderView(v);

    ModelInst* ywing = (ModelInst*)g_CsYWingInst;
    if (ywing && g_CsShowYWing) {
        hal_FinishView();
        hal_RenderView(v);
        f32 saveA = v->zNear;
        f32 saveB = v->zFar;
        v->zNear = 0.1171875f;
        v->zFar = 27.34375f;
        hal_SetBorderFlagA(1);
        hal_SetBorderFlagC(0);
        hal_SetBorderFlagB(1);
        hal_SetClearRectList(NULL);
        v->root = NULL;
        ywing = (ModelInst*)g_CsYWingInst;
        ywing->drawNext = v->root;
        if (ywing->drawNext != NULL)
            ((ModelNode*)ywing->drawNext)->drawPrev = &ywing->drawNext;
        ywing->drawPrev = NULL;
        v->root = (HalNode*)&ywing->drawNext;
        hal_RenderView(v);
        hal_SetBorderFlagC(1);
        hal_SetBorderFlagA(0);
        v->zNear = saveA;
        v->zFar = saveB;
    }
}
RE_HOOK(0x0042A96D, Cutscene_RenderView);

// 004312ae: walk the script's events: kind 0x15 stores its arg[0] in 006475c8 (the turret
// effects flag); with the medal-cutscene flag (0070426c) set and tier 0, kind 0 and kind 6 for slot 0x1b turn
// into kind 7 for slot 0x1b; kind 0x12 names the slot of the player's craft (arg[0], or arg[1] if set when
// craft == 5): the model path is copied to that object, slot 0x63 for craft 5 stops the scan.
void __cdecl Cutscene_LoadCraftModel(CsScript* script, s8 craft)
{
    static const char* const models[9] = {"pl_crafts/xwing", "pl_crafts/ywing", "pl_crafts/awing",
                                          "pl_crafts/vwing", "pl_crafts/snowspeeder", "pl_crafts/falcon",
#ifdef RE_V10
                                          "tie_inter", "pl_crafts/t16", "pl_crafts/koelsch"};
#else
                                          "tie_inter", "pl_crafts/t16", "koelsch"};
#endif
#ifdef RE_ENHANCEMENTS
    memset(s_csFlown, 0, sizeof s_csFlown);
#endif
    for (u32 i = 0; i < script->numEvents; i++) {
        CsEvent* rec = &script->events[i];
        if (rec->kind == 0x15)
            g_CsTurretsBreak = (u16)rec->arg[0];
        if (g_MedalCutscene != 0 && g_MedalTier == 0) {
            if (rec->kind == 6 && rec->arg[0] == 0x1b)
                rec->kind = 7;
            if (rec->kind == 0) {
                rec->kind = 7;
                rec->arg[0] = 0x1b;
            }
        }
        if (rec->kind == 0x12) {
            u32 slot = rec->arg[0];
            if (rec->arg[1] != 0 && (u8)craft == 5) {
                slot = rec->arg[1];
                if (slot == 0x63)
                    return;
            }
#ifdef RE_SLAVE1
            if ((u8)craft == 8 && g_Slave1Selected) {
                crt_strcpy(script->objects[slot].model, SLAVE1_MODEL);
                s_csFlown[slot & 0xff] = 1;
                continue;
            }
#endif
            if ((u8)craft <= 8)
                crt_strcpy(script->objects[slot].model, models[(u8)craft]);
#ifdef RE_ENHANCEMENTS
            if ((u8)craft == CRAFT_TIE)
                crt_strcpy(script->objects[slot].model, tie_Variant()->model);
            s_csFlown[slot & 0xff] = 1;
#endif
        }
    }
}
RE_HOOK(0x004312AE, Cutscene_LoadCraftModel);

RE_FUNC(0x0046F820, void, __cdecl, Model_InitSystem, (void));
RE_FUNC(0x0056EA60, u8, __fastcall, hal_EnableFog, (u8 on));
RE_FUNC(0x004D7BE6, void, __cdecl, World_Init, (u32 worldId));
RE_FUNC(0x004D8A8C, void, __cdecl, World_SetDetailBits, (u32 a, u32 b));
RE_FUNC(0x004D8A7F, void, __cdecl, World_SetVar6507f4Bits, (u32 v));
// world.c stores them as they come: the floats' bits, in integer registers as on x86's stack
static u32 FloatBits(f32 f) { u32 u; memcpy(&u, &f, 4); return u; }
#define World_SetDetail(a, b) World_SetDetailBits(FloatBits(a), FloatBits(b))
#define World_SetVar6507f4(v) World_SetVar6507f4Bits(FloatBits(v))
RE_FUNC(0x0046DB96, u16, __cdecl, Obj_Create, (void* handler, void* params, u16 flags, s8 priority));
RE_FUNC(0x004D4FC6, s32, __cdecl, World_Handler, (void* obj, s16 msg, void* data));
Backdrop* __cdecl Cutscene_CreateBackdrop(const char* name, u16 w, u16 h, s8 mode);
RE_FUNC(0x004C632F, void, __cdecl, Weapons_Init, (void));
RE_FUNC(0x0048C380, void, __cdecl, TexAnim_Init, (s32 count));
RE_FUNC(0x0048882E, void, __cdecl, SongMgr_ClearBoxStates, (void));
RE_FUNC(0x004731E0, void, __cdecl, Particle_Init, (void));
RE_FUNC(0x0048AF00, u8, __cdecl, Speech_Init, (u8 packageId, u8 volume));

// 0042a465: set up the 3D world for the cutscene of `level`: world model/fog, the world node, then
// per-level extras: 2 darker fog; 3 (medal flag 0070426c) a "big_cor" backdrop and the fire ramps;
// 6 the AT-ST/AT-AT packages; 0xf "wrld_dvfx"; 0x13 the three backdrops ("nin_pc", "f5", "factor"),
// white border and light fog. Then weapons, texture animation, boxes, particles and speech.
__attribute__((noipa)) void __cdecl Cutscene_SetupWorld(u32 level)
{
    Model_InitSystem();
    *(u32*)&g_WorldFogBase = 0x3f666666;
    *(u32*)&g_WorldVar703dc4 = 0x40a00000;
    hal_EnableFog(1);
    World_Init(k_CsMaxTiles[level]);
    World_SetDetail(16.0f, 24.0f);
    {
        u32 bits = 0x3fb4b4b5;
        World_SetVar6507f4(*(f32*)&bits);
    }
    world_node_id = Obj_Create((void*)World_Handler, NULL, OBJF_NO_MEM, 0x64);
    CS_ASSERT(world_node_id != NODE_NIL, "world_node_id != NODE_NIL", 0x593);
    switch (level) {
    case LEVEL_NONNAH:
        *(u32*)&g_WorldFogBase = 0x3e99999a;
        break;
    case LEVEL_CORELLIA:
        if (g_MedalCutscene != 0) {
            g_WorldFogColor[0] = 0;
            g_WorldFogColor[1] = 0;
            g_WorldFogColor[2] = 0;
            g_CsLogoBackdrop = Cutscene_CreateBackdrop("big_cor", 0x40, 0x20, 0);
            LayerPool_Add(g_CsLayerPool, Cutscene_GetBackdropLayer(g_CsLogoBackdrop), 0x14);
            Cutscene_InitFire();
        }
        break;
    case LEVEL_CONSTRUCTION_YARDS:
        Model_LoadPackage("imp_stuff/atst", NULL, 1, 0);
        Model_LoadPackage("imp_stuff/atat", NULL, 1, 0);
        break;
    case LEVEL_CALAMARI:
        Model_LoadPackage("imp_stuff/wrld_dvfx", NULL, 0, 0);
        break;
    case LEVEL_TEST:
        World_SetVar6507f4(1.0f);
        g_WorldFogColor[0] = 0xff;
        g_WorldFogColor[1] = 0xff;
        g_WorldFogColor[2] = 0xff;
        g_CsNintendoBackdrop = Cutscene_CreateBackdrop("nin_pc", 0x40, 0x20, 0);
        g_CsFactor5Backdrop = Cutscene_CreateBackdrop("f5", 0x40, 0x20, 0);
        g_CsFactorBackdrop = Cutscene_CreateBackdrop("factor", 0x80, 0x20, 1);
        LayerPool_Add(g_CsLayerPool, Cutscene_GetBackdropLayer(g_CsNintendoBackdrop), 0x14);
        LayerPool_Add(g_CsLayerPool, Cutscene_GetBackdropLayer(g_CsFactor5Backdrop), 0x16);
        LayerPool_Add(g_CsLayerPool, Cutscene_GetBackdropLayer(g_CsFactorBackdrop), 0x14);
        *(u32*)&g_WorldFogBase = 0x3f79999a;
        *(u32*)&g_WorldVar703dc4 = 0x40a00000;
        break;
    }
    Weapons_Init();
    TexAnim_Init(0x10);
    SongMgr_ClearBoxStates();
    Particle_Init();
    Speech_Init(0, g_GameInfo.volume[2]);
}
RE_HOOK(0x0042A465, Cutscene_SetupWorld);

RE_FUNC(0x00568C50, void, __fastcall, hal_QuatFromAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));
RE_FUNC(0x00568400, void, __fastcall, hal_MtxInverse, (HalMatrix* out, HalMatrix* in));
RE_FUNC(0x0045D488, s32, __cdecl, Audio_PushGroup, (s32 groupId));
RE_FUNC(0x0045D4B4, s32, __cdecl, Audio_LoadSong, (u32 thread, s32 songId));
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (u8 vol, u16 timeMs, u8 group));

// 0042d5f0: prepare the sound side of a script. Script records of kind 1 (sound requests, id in
// the low word of +8; bit 16 = "group already pushed", bit 17 = "song already loaded") are walked:
// each distinct sound group is pushed once (count 006477a4) and each distinct song loaded once
// (ids kept at 00646258, count 006465a0); the bit flags are cleared at the end again. Then the
// two music volume groups 0xfe/0xfd are set to 0x7b/0x7f.
void __cdecl Cutscene_ResetState(CsScript* script)
{
    u16* idTable = g_CsSongTable;
    g_CsNumSongs = 0;
    g_CsNumGroups = g_CsNumSongs;
    u32 count = script->numEvents;
    for (u32 i = 0; i < count; i++) {
        CsEvent* r = &script->events[i];
        if (r->kind == 1)
            r->arg[0] &= 0xffff;
    }
    for (u32 i = 0; i < script->numEvents; i++) {
        CsEvent* r = &script->events[i];
        if (r->kind != 1)
            continue;
        if ((r->arg[0] & 0x10000) != 0x10000) {
            u32 snd = idTable[(r->arg[0] & 0xffff) * 2];
            s32 group = Cutscene_FindGroup(snd);
            Audio_PushGroup(group);
            g_CsNumGroups++;
            for (u32 j = i + 1; j < script->numEvents; j++) {
                CsEvent* r2 = &script->events[j];
                if (r2->kind == 1 && Cutscene_FindGroup(idTable[(r2->arg[0] & 0xffff) * 2]) == group)
                    r2->arg[0] |= 0x10000;
            }
        }
        if ((r->arg[0] & 0x20000) != 0x20000) {
            u32 snd = idTable[(r->arg[0] & 0xffff) * 2];
            Audio_LoadSong(g_GameThreadId, (s32)snd);
            g_CsSongIds[g_CsNumSongs] = snd;
            g_CsNumSongs++;
            for (u32 j = i + 1; j < script->numEvents; j++) {
                CsEvent* r2 = &script->events[j];
                if (r2->kind == 1 && (r2->arg[0] & 0xffff) == (r->arg[0] & 0xffff))
                    r2->arg[0] |= 0x20000;
            }
        }
    }
    sndVolume(0x7b, 0xfa, 0xfe);
    sndVolume(0x7f, 0xfa, 0xfd);
    for (u32 i = 0; i < script->numEvents; i++) {
        CsEvent* r = &script->events[i];
        if (r->kind == 1)
            r->arg[0] &= 0xffff;
    }
}
RE_HOOK(0x0042D5F0, Cutscene_ResetState);

// 0042abe1: evaluate the cutscene camera for track set `cam` of `script` at time t: field of view
// (view->fovDeg), position (scratch 00647638.., scaled by 0.25), orientation as an axis/angle
// (roll 2.5 duration tracks) turned into the matrix `m` (scaled to the letterboxed aspect), its
// inverse into view->matrix. Positions the Y-wing prop and returns the position vector.
__attribute__((noipa)) f32* __cdecl Cutscene_CreateInstance(HalView* view, CsScript* script, u32 cam, HalMatrix* m, f32 t)
{
    const CsCamera* c = &script->cameras[cam & 0xff];
    f32* pos = g_CsCamPos;
    f32 angle, ax[3];
    Cutscene_PlaceObject(&script->keys[c->fov], &view->fovDeg, t, 8.0f, 1);
    Cutscene_PlaceObject(&script->keys[c->pos[0]], &pos[0], t, 8.0f, 0);
    Cutscene_PlaceObject(&script->keys[c->pos[1]], &pos[1], t, 8.0f, 0);
    Cutscene_PlaceObject(&script->keys[c->pos[2]], &pos[2], t, 8.0f, 0);
    Cutscene_PlaceObject(&script->keys[c->angle], &angle, t, 2.5f, 1);
    Cutscene_PlaceObject(&script->keys[c->axis[0]], &ax[0], t, 2.5f, 1);
    Cutscene_PlaceObject(&script->keys[c->axis[1]], &ax[1], t, 2.5f, 1);
    Cutscene_PlaceObject(&script->keys[c->axis[2]], &ax[2], t, 2.5f, 1);
    pos[0] = (f32)((double)pos[0] * (double)0.25f);
    pos[1] = (f32)((double)pos[1] * (double)0.25f);
    pos[2] = (f32)((double)pos[2] * (double)0.25f);
    f32 aspect = (f32)((double)g_CsPicHeight / (double)g_CsFullHeight);
    hal_MtxSetScale(m, aspect, aspect, 1.0f);
    HalQuat q;
    hal_QuatFromAxisAngle(&q, (HalVec3*)ax, angle);
    hal_MtxMulQuat(m, &q);
    hal_MtxAddTranslation(m, pos[0], pos[1], pos[2]);
    g_Viewports[0].camera = g_CsCamera;
    *(u32*)&g_CsCameraPos[0] = *(u32*)&pos[0];
    *(u32*)&g_CsCameraPos[1] = *(u32*)&pos[1];
    *(u32*)&g_CsCameraPos[2] = *(u32*)&pos[2];
    hal_MtxInverse(&view->matrix, m);
    Cutscene_UpdateYWing(pos, &q);
    return pos;
}
RE_HOOK(0x0042ABE1, Cutscene_CreateInstance);

// 00431f8f: load the raw image "backdrop/<name>" (header u16 flags/kind at +0, width +4, height
// +6, palette/pixels from +0xc) and cut it into tiles of w x h that become materials of one layer.
// Own copy of the backdrop loader without JPEG: kind (flags & 0xf) 0 = CI4 (16 colours), 1 = CI8,
// 2 = RGBA16, 3 = RGBA32, 4/5 = intensity; bit 15 = palette entries are 4 bytes. `mode` != 0 sets
// texture flag 0x2000. Frees the source image when done.
Backdrop* __cdecl Cutscene_CreateBackdrop(const char* name, u16 w, u16 h, s8 mode)
{
    Backdrop* b = (Backdrop*)gsys_malloc(sizeof(Backdrop), 0x100);
    CS_ASSERT(b != NULL, "b", 0x115c);
    memset(b, 0, sizeof(Backdrop));
    char path[0x48];
    sprintf(path, "backdrop/%s", name);
    u8* img = (u8*)Data_Load(path);
    b->Image = (BackdropInfo*)img;
    CS_ASSERT(img != NULL, "b->Image", 0x1161);
    b->flags = 0;
    b->tileW = w;
    b->tileH = h;
    b->index = (u8)g_CutsceneFadeCount;
    g_CutsceneFadeCount++;
    s32 palEntries = 0x100;
    b->mipCount = 2;
    if ((((HalImage*)img)->kind & 0xf) == 0) {
        b->mipCount = 1;
        palEntries = 0x10;
    }
    if ((((HalImage*)img)->kind & 0xf) == 2)
        b->mipCount = 4;
    if ((((HalImage*)img)->kind & 0xf) == 3)
        b->mipCount = 8;
    u16 imgW = ((HalImage*)img)->width;
    u16 imgH = ((HalImage*)img)->height;
    b->numTiles = (u32)((s32)imgW + b->tileW - 1) / b->tileW;
    b->numTiles *= (u32)((s32)imgH + b->tileH - 1) / b->tileH;
    b->MaterialIDs = (u16*)gsys_malloc(b->numTiles * 2, 0x100);
    CS_ASSERT(b->MaterialIDs != NULL, "b->MaterialIDs", 0x1175);
    for (u32 i = 0; i < b->numTiles; i++)
        b->MaterialIDs[i] = HAL_MATERR;
    FontLayer* l = (FontLayer*)gsys_malloc(sizeof(FontLayer), 0x100);
    b->Layer = l;
    CS_ASSERT(b->Layer != NULL, "b->Layer", 0x1178);
    memset(b->Layer, 0, sizeof(FontLayer));
    b->Layer->tiles = (u16*)gsys_malloc(b->numTiles * 2, 0x100);
    CS_ASSERT(b->Layer->tiles != NULL, "b->Layer->map", 0x117b);

    char matName[8], texName[8];
    strcpy(matName, "P____");
    strcpy(texName, "Q_____");
    matName[1] = (char)(0x41 + (s8)b->index);
    texName[1] = (char)(0x41 + (s8)b->index);
    HalMaterial mat;
    HalTexInfo tex_info;
    memset(&mat, 0, sizeof(mat));
    memset(&tex_info, 0, sizeof(tex_info));
    strcpy(mat.name, matName);
    tex_info.name = texName;
    tex_info.width = b->tileW;
    tex_info.height = b->tileH;
    tex_info.mipCount = 1;
    // palette flag mask: the original's `neg; sbb; and 0x2000`
    tex_info.flags = (u16)(*(u16*)img | ((u8)mode ? HALTEXF_INTENSITY_A : 0));
    tex_info.palette = img + 0xc;
    s32 tileBytes = ((s32)b->tileW * (s32)b->tileH * (s32)b->mipCount) / 2;
    tex_info.mip[0] = (u8*)gsys_malloc((u32)tileBytes, 0x100);
    CS_ASSERT(tex_info.mip[0] != NULL, "tex_info.data[0]", 0x118f);
    u8* pixels = img + 0xc + (((*(u16*)img & 0x8000) ? 1 : 0) + 3) * palEntries;
    u32 kind = *(u16*)img & 0xf;
    if (kind == 4 || kind == 5 || kind == 2 || kind == 3)
        pixels = img + 0xc;                 // no palette
    u32 tilesX = (u32)imgW / b->tileW;
    for (u32 i = 0; i < b->numTiles; i++) {
        sprintf(mat.name + 2, "%03ld", (long)i);
        sprintf(tex_info.name + 2, "%03ld", (long)i);
        u32 col = i % tilesX;
        u32 row = i / tilesX;
        u32 off = col * b->tileW;
        off += row * b->tileH * imgW;
        off *= b->mipCount;
        off >>= 1;
        for (u32 y = 0; y < b->tileH; y++) {
            u8* dst = tex_info.mip[0] + ((y * b->tileW * b->mipCount) >> 1);
            u8* src = pixels + off + ((y * imgW * b->mipCount) >> 1);
            hal_MemCopy(dst, src, (u32)(((s32)b->tileW * (s32)b->mipCount) / 2));
        }
        l->tiles[i] = (u16)hal_MaterialCreateAuto(&mat, &tex_info, 1);
        b->MaterialIDs[i] = l->tiles[i];
        CS_ASSERT(b->MaterialIDs[i] != HAL_MATERR, "b->MaterialIDs[i] != HAL_MATERR", 0x11a6);
    }
    gsys_free(tex_info.mip[0]);
    l->cols = (u16)((s32)imgW / b->tileW);
    l->rows = (u16)((s32)imgH / b->tileH);
    l->scaleX = 1.0f;
    l->scaleY = 1.0f;
    l->rgba[0] = 0xff;
    l->rgba[1] = 0xff;
    l->rgba[2] = 0xff;
    l->rgba[3] = 0xff;
    gsys_free(b->Image);
    b->Image = NULL;
    return b;
}
RE_HOOK(0x00431F8F, Cutscene_CreateBackdrop);

RE_FUNC(0x00469060, void*, __cdecl, Data_LoadResourceEx, (const char* name, u16 memFlags));
RE_FUNC(0x004876F2, void, __cdecl, SfxObj_InitEffects, (void));
RE_FUNC(0x004CF997, void, __cdecl, TileCache_Nop1, (u32 arg));
RE_FUNC(0x0059E470, int, __cdecl, crt_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059ED00, u32, __cdecl, crt_strlen, (const char* s));
void __cdecl Cutscene_CreateCrafts(CsScript* script, s8 level, s8 pass);

// 0042a133: load the script resource "cuts/id<level>_<type name>" (type names at 005ecd08), apply
// the craft models, allocate and reset one CsSlot per object (nameEnd = the last character of the model
// name without trailing digits/underscores, except "pl_crafts/t16"), then build the crafts (two passes
// around the effect init), the extra objects and the sound lists. Level 0x13 with progress bit 1 uses
// the V-wing for both ships.
__attribute__((noipa)) CsScript* __cdecl Cutscene_LoadScript(s8 level, u32 type)
{
    char name[0x20];
    crt_sprintf(name, "cuts/id%d_%s", (u8)level, (const char*)RE_IMAGE_PTR(RE_IMAGE(0x005ECD08, u32)[type & 0xff]));
    CsScript* script = Data_LoadResourceEx(name, 0x100);
    Cutscene_LoadCraftModel(script, (s8)g_GameInfo.craft);
    g_CsEventIdx = 0;
    if ((u8)level == LEVEL_TEST && (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_CAR))) {
        crt_strcpy(script->objects[32].model, "pl_crafts/vwing");
        crt_strcpy(script->objects[35].model, "pl_crafts/vwing");
    }
    cut_objs = gsys_malloc(script->numObjects * sizeof(CsSlot), 0x100);
    CS_ASSERT(cut_objs != NULL, "cut_objs", 0x50e);
    memset(cut_objs, 0, script->numObjects * sizeof(CsSlot));
    for (u32 i = 0; i < script->numObjects; i++) {
        CsSlot* slot = &cut_objs[i];
        slot->hidden = 0;
        slot->animSpeed = 5.0f;
        slot->emitters = NODE_NIL;
        hal_MtxIdentity(&slot->world);
        char* model = script->objects[i].model;
        s32 k = (s32)crt_strlen(model) - 1;
        slot->nameEnd = (u8)k;
#ifdef RE_SLAVE1
        if (crt_strcmp(model, SLAVE1_MODEL) == 0)
            continue;   // like the T-16: the digit is part of the name
#endif
        if (crt_strcmp(model, "pl_crafts/t16") != 0 && model[k] >= '0' && model[k] <= '9') {
            while ((model[k] >= '0' && model[k] <= '9') || model[k] == '_')
                k--;
            cut_objs[i].nameEnd = (u8)k;
        }
    }
    Cutscene_UpdateExtraObjects(script);
    Cutscene_CreateCrafts(script, level, 0);
    SfxObj_InitEffects();
    Cutscene_CreateCrafts(script, level, 1);
    if ((u8)level != LEVEL_TALORAAN)
        TileCache_Nop1(0x5dc0);
    Cutscene_ResetState(script);
    for (u32 i = 0; i < 4; i++) {
        ((u32*)g_CsSeqIds)[i] = 0xffffffff;
        ((u32*)g_CsFxIds)[i] = 0xffffffff;
    }
    return script;
}
RE_HOOK(0x0042A133, Cutscene_LoadScript);

RE_FUNC(0x0058AEB7, u32, __fastcall, sndUpdateListener, (void* li, HalVec3* pos, HalVec3* vel, HalVec3* fwd, HalVec3* up, u8 vol));
RE_FUNC(0x0058A620, u8, __fastcall, snd3d_SetEmitter, (void* em, HalVec3* pos, HalVec3* vel, u8 volume));
RE_FUNC(0x00568A50, f32, __fastcall, hal_VecLength, (HalVec3* v));

// 0042e358: position the sound listener at the camera (view->t; its third column is the forward axis,
// the second one negated is up). The listener velocity is the position change over
// dt, limited to 50 units/s-ish (scaled by 50 / (1.5 * speed) when faster than 50). Then every
// craft slot with CSCRAFT_SOUND updates its 3D emitter with its position, velocity
// from the previous position and volume (0 while hidden), and stores the position.
// x87 double precision for the sub/div steps.
__attribute__((noipa)) void __cdecl Cutscene_UpdateSound3D(CsScript* script, HalMatrix* view, f32 dt)
{
    f32* camPos = &view->t.x;
    HalVec3 pos = {camPos[0], camPos[1], camPos[2]};
    HalVec3 vel;
    f32* prev = g_CsListenerPos;
    if (dt > 0.0f) {
        vel.x = (f32)(((double)pos.x - (double)prev[0]) / (double)dt);
        vel.y = (f32)(((double)pos.y - (double)prev[1]) / (double)dt);
        vel.z = (f32)(((double)pos.z - (double)prev[2]) / (double)dt);
    } else {
        vel.x = 0.0f;
        vel.y = 0.0f;
        vel.z = 0.0f;
    }
    prev[0] = pos.x;
    prev[1] = pos.y;
    prev[2] = pos.z;
    f32 len = hal_VecLength(&vel);
    if (len > 50.0f) {
        vel.x = (f32)((50.0 / ((double)len * 1.5)) * (double)vel.x);
        vel.y = (f32)((50.0 / ((double)len * 1.5)) * (double)vel.y);
        vel.z = (f32)((50.0 / ((double)len * 1.5)) * (double)vel.z);
    }
    f32* vw = (f32*)view;
    HalVec3 fwd = {vw[2], vw[5], vw[8]};
    HalVec3 up = {-vw[1], -vw[4], -vw[7]};
    sndUpdateListener(&g_CsListener, &pos, &vel, &fwd, &up, 0x7f);

    for (u16 i = 0; i < script->numObjects; i++) {
        CsSlot* slot = &cut_objs[i];
        if (!(slot->flags & CSCRAFT_SOUND))
            continue;
        f32 vol = (f32)(s32)(slot->hidden == 1 ? 0 : slot->volume);
        f32* sp = &slot->pos.x;
        f32* sprev = &slot->prevPos.x;
        HalVec3 ev;
        ev.x = (f32)((double)sp[0] - (double)sprev[0]);
        ev.y = (f32)((double)sp[1] - (double)sprev[1]);
        ev.z = (f32)((double)sp[2] - (double)sprev[2]);
        if (dt > 0.0f) {
            ev.x = (f32)((1.0 / (double)dt) * (double)ev.x);
            ev.y = (f32)((1.0 / (double)dt) * (double)ev.y);
            ev.z = (f32)((1.0 / (double)dt) * (double)ev.z);
        }
        snd3d_SetEmitter(&slot->sound, (HalVec3*)sp, &ev, (u8)(s32)vol);
        sprev[0] = sp[0];
        sprev[1] = sp[1];
        sprev[2] = sp[2];
    }
}
RE_HOOK(0x0042E358, Cutscene_UpdateSound3D);

RE_FUNC(0x0059E094, double, __cdecl, crt_cos, (double x));
RE_FUNC(0x00470E81, void, __cdecl, Model_TintInst, (void* inst, u8* rgba));

// 0043154a: per-frame state of the level 0x13 (final) cutscene at frame `a`: three backdrop layers
// ("factor" 0x646710 at 0.34 x 0.48, "f5" 0x64682c at 0.38 x 0.47, "nin_pc" 0x646714 at 0.476 x
// 0.578 of the 240 line grid) with their visibility windows (a > 0x3e3, a > 0x3e3, a < 0x5f); the
// border fades from white over frames 0x2e9..0x307; a detail change for 0x12d..0x13f; the clear
// flag; the HUD/game flag swap for frames 0x30c..0x3e3 when flag 1 of 00704240 is clear. Returns
// the playback speed multiplier (2.0 before frame 0x50 and 0x78..0x302, ramping 1 -> 2 on 0x6e..0x78).
__attribute__((noipa)) f32 __cdecl Cutscene_SetFovA(u32 a)
{
    FontLayer* l = Cutscene_GetBackdropLayer(g_CsFactorBackdrop);
    l->scaleX = (f32)((double)g_CsWidth * (double)0.34f / (double)240.0f);
    l->scaleY = (f32)((double)g_CsFullHeight * (double)0.48f / (double)240.0f);
    l->x = (f32)((double)-256.0f * (double)l->scaleX);
    l->y = (f32)((double)-48.0f * (double)l->scaleY + (double)5.0f);
    l->flags |= 0x2400000 | HALBMP_TRANSLUCENT;
    LayerPool_SetVisible(g_CsLayerPool, l, 0x3e3 < a);

    FontLayer* l2 = Cutscene_GetBackdropLayer(g_CsFactor5Backdrop);
    l2->scaleX = (f32)((double)g_CsWidth * (double)0.38f / (double)240.0f);
    l2->scaleY = (f32)((double)g_CsFullHeight * (double)0.47f / (double)240.0f);
    l2->x = (f32)((double)-96.0f * (double)l2->scaleX);
    l2->y = (f32)((double)-128.0f * (double)l2->scaleY);
    l2->flags |= 0x2400000 | HALBMP_TRANSLUCENT;
    LayerPool_SetVisible(g_CsLayerPool, l2, 0x3e3 < a);

    FontLayer* l3 = Cutscene_GetBackdropLayer(g_CsNintendoBackdrop);
    l3->scaleX = (f32)((double)g_CsWidth * (double)0.476f / (double)240.0f);
    l3->scaleY = (f32)((double)g_CsFullHeight * (double)0.578f / (double)240.0f);
    l3->x = (f32)((double)-192.0f * (double)l3->scaleX);
    l3->y = (f32)((double)-64.0f * (double)l3->scaleY);
    l3->flags |= 0x2400000;
    LayerPool_SetVisible(g_CsLayerPool, l3, a < 0x5f);

    if (a >= 0x2e9 && a <= 0x307) {
        f32 t = (f32)(((double)a - (double)745.0f) / (double)30.0f);
        double v = (double)Math_SmoothStep((f32)((double)1.0f - (double)t)) * (double)255.0f;
        f32 vf = (f32)v;
        g_WorldFogColor[0] = (u8)(s32)v;       // first store uses the unrounded x87 value
        g_WorldFogColor[1] = (u8)(s32)vf;
        g_WorldFogColor[2] = (u8)(s32)vf;
    }
    if (a > 0x12c && a < 0x140)
        World_SetDetail(19.75f, 19.75f);
    g_CsBlankFrames = 0;
    f32 speed = 1.0f;
    if (a < 0x50)
        speed = 2.0f;
    if (a >= 0x6e && a <= 0x78)
        speed = (f32)(((double)a - (double)110.0f) / (double)10.0f + (double)1.0f);
    if (a > 0x78 && a < 0x302)
        speed = 2.0f;
    if (!(g_GameInfo.flags & GAMEF_HIGH_RES)) {
        if (a >= 0x30c && a <= 0x3e3) {
            g_HudFlags |= 0x11;
            g_GameFlags704fe8 &= ~0x11u;
        } else {
            g_HudFlags &= ~0x11u;
            g_GameFlags704fe8 |= 0x11;
        }
    }
    return speed;
}
RE_HOOK(0x0043154A, Cutscene_SetFovA);

// 004318a5: per-frame state of the medal cutscene (level 3, type 2) at frame `a`: the "big_cor"
// backdrop (0x6475cc) is sized to the screen, visible while a < 0x1a4 (0xc8 with a medal tier), fades
// in/out around frames 0xaa..0xc8 and 0x186..0x1a4 and tints the model of slot 27 with the tier
// colour (table 005ecd18, 3 floats per tier, divided by 1.7); between frames 0xab..0x1a3 a light
// point circles (50 x cos/sin of the time) and is projected on that model. Sets 00646820 = a < 0x1a4.
__attribute__((noipa)) void __cdecl Cutscene_SetFovB(u32 a)
{
    u8 tier = g_MedalTier;
    FontLayer* l = Cutscene_GetBackdropLayer(g_CsLogoBackdrop);
    l->scaleX = (f32)((double)g_CsWidth * (double)0.8f / (double)240.0f);
    l->scaleY = (f32)((double)g_CsFullHeight * (double)1.0f / (double)240.0f);
    l->x = (f32)((double)-64.0f * (double)l->scaleX + (double)4.0f);
    l->y = (f32)((double)-64.0f * (double)l->scaleY + (double)5.0f);
    l->flags |= 0x2400000 | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    // `neg; sbb; and al,0x24; add 0x1a4` leaves 0xc8 (not 0x1c8) for a non-zero tier
    u32 limit = tier ? 0xc8 : 0x1a4;
    LayerPool_SetVisible(g_CsLayerPool, l, a < limit);
    l->rgba[0] = 0xff;
    l->rgba[1] = 0xff;
    l->rgba[2] = 0xff;
    g_CsMedalColour[0] = 0xff;
    g_CsMedalColour[1] = 0xff;
    g_CsMedalColour[2] = 0xff;
    f32 f = 1.0f;
    *(u32*)&g_CsScaleExtra = 0x3fab851f;      // 1.34f
    if (a >= 0xaa && a <= 0xc8)
        f = (f32)((double)1.0 - ((double)a - 170.0) / 30.0);
    if (a >= 0x186 && a <= 0x1a4)
        f = (f32)(((double)a - 390.0) / 30.0);
    g_CsMedalColour[3] = (u8)(s32)(((double)1.0f - (double)f) * (double)255.0f);
    f32 alpha = tier ? (f32)((double)f * (double)255.0f) : 255.0f;
    l->rgba[3] = (u8)(s32)alpha;
    if (tier > 0) {
        if ((a >= 0xaa && a <= 0xc8) || (a >= 0x186 && a <= 0x1a4)) {
            const f32* col = (const f32*)((u8*)k_CsMedalTint + (u32)(tier - 1) * 0xc);
            g_CsMedalColour[0] = (u8)(s32)((double)col[0] * (double)255.0f / (double)1.7f);
            g_CsMedalColour[1] = (u8)(s32)((double)col[1] * (double)255.0f / (double)1.7f);
            g_CsMedalColour[2] = (u8)(s32)((double)col[2] * (double)255.0f / (double)1.7f);
            Model_TintInst(cut_objs[27].SimpleInstance, g_CsMedalColour);
        }
        if (a >= 0xab && a <= 0x1a3) {
            f32 pt[3];
            double t = (double)g_CutsceneTime * (double)30.0f;
            pt[0] = (f32)(crt_cos(t * (double)1.1f * (double)3.1415927f / (double)180.0f) * 50.0);
            pt[1] = (f32)(crt_sin(t * (double)1.2f * (double)3.1415927f / (double)180.0f) * 50.0);
            pt[2] = (f32)(crt_sin(t * (double)1.3f * (double)3.1415927f / (double)180.0f) * 10.0);
            Cutscene_ProjectPoint(Cs_SingleObject(cut_objs[27].SimpleInstance), &cut_objs[27].world, pt, 0.9f);
        }
    }
    g_CsSkipListHead = a < 0x1a4;
}
RE_HOOK(0x004318A5, Cutscene_SetFovB);

#define g_CsAttachPos RE_ARRAY(0x00646240, f32)     // [3] result of the last Cutscene_AttachObject (also its return value)

// 0042c402: place object `id` of the script at the pose its animation tracks give at time t and
// write the result to matrix m. With CSOBJ_ANIMATED the CsValues of the CsObject are tracks, sampled with
// Cutscene_PlaceObject, otherwise they hold the constant values themselves.
// Position and pivot are scaled by 0.25. CSOBJ_MODEL takes the scale from the craft table of the
// slot (names starting "l_" use it as is, others 2/9 of the object's times it unless it is zero). Returns the position.
void* __cdecl Cutscene_AttachObject(CsScript* script, u32 id, HalMatrix* m, f32 t)
{
    CsObject* rec = &script->objects[id & 0xff];
    f32 scale, pivot[3], axis[3], angle;
    f32* pos = g_CsAttachPos;
    if ((rec->flags & CSOBJ_ANIMATED) == CSOBJ_ANIMATED) {
        Cutscene_PlaceObject(&script->keys[rec->pos[0].track], &pos[0], t, 6.0f, 0);
        Cutscene_PlaceObject(&script->keys[rec->pos[1].track], &pos[1], t, 6.0f, 0);
        Cutscene_PlaceObject(&script->keys[rec->pos[2].track], &pos[2], t, 6.0f, 0);
        Cutscene_PlaceObject(&script->keys[rec->scale.track], &scale, t, 6.0f, 0);
        Cutscene_PlaceObject(&script->keys[rec->pivot[0].track], &pivot[0], t, 3.5f, 0);
        Cutscene_PlaceObject(&script->keys[rec->pivot[1].track], &pivot[1], t, 3.5f, 0);
        Cutscene_PlaceObject(&script->keys[rec->pivot[2].track], &pivot[2], t, 3.5f, 0);
        Cutscene_PlaceObject(&script->keys[rec->axis[0].track], &axis[0], t, 3.5f, 1);
        Cutscene_PlaceObject(&script->keys[rec->axis[1].track], &axis[1], t, 3.5f, 1);
        Cutscene_PlaceObject(&script->keys[rec->axis[2].track], &axis[2], t, 3.5f, 1);
        Cutscene_PlaceObject(&script->keys[rec->angle.track], &angle, t, 3.5f, 1);
    } else {
        pos[0] = rec->pos[0].value;
        pos[1] = rec->pos[1].value;
        pos[2] = rec->pos[2].value;
        scale = rec->scale.value;
        pivot[0] = rec->pivot[0].value;
        pivot[1] = rec->pivot[1].value;
        pivot[2] = rec->pivot[2].value;
        axis[0] = rec->axis[0].value;
        axis[1] = rec->axis[1].value;
        axis[2] = rec->axis[2].value;
        angle = rec->angle.value;
    }
    pos[0] *= 0.25f;
    pos[1] *= 0.25f;
    pos[2] *= 0.25f;
    pivot[0] *= 0.25f;
    pivot[1] *= 0.25f;
    pivot[2] *= 0.25f;

    CsSlot* slot = &cut_objs[id & 0xff];
    if (rec->flags & CSOBJ_MODEL) {
        f32 craftScale = g_CsCraftTable[slot->craft].scale;
        if (!Cutscene_BytesDiffer((const char*)rec, "l_", 2)) {
            scale = craftScale;
        } else {
            volatile f32 rounded = scale * 0.22222222f;     // 0x3e638e39, stored as f32 before the next multiply
            scale = rounded;
            if (craftScale != 0.0f)
                scale *= craftScale;
        }
    } else {
        scale = 1.0f;
    }
    slot->scale = scale;

    hal_MtxSetTranslation(m, -pivot[0], -pivot[1], -pivot[2]);
#ifdef RE_ENHANCEMENTS
    // The scenes with cloud cars have them the wrong way round; the one flown by the player is in the place of another ship.
    if (slot->craft == 0x1b || (slot->craft == 0x1a && !s_csFlown[id & 0xff]))
#else
    if (slot->craft == 0x1a || slot->craft == 0x1b)
#endif
        hal_MtxRotateY(m, 180.0f);
    HalQuat q;
    hal_QuatFromAxisAngle(&q, (HalVec3*)axis, angle);
    hal_MtxMulQuat(m, &q);
    hal_MtxPreScale(m, scale, scale, scale);
    if (slot->craft == 0x1b)
        hal_MtxPreScale(m, g_CsScaleExtra, g_CsScaleExtra, g_CsScaleExtra);
    hal_MtxAddTranslation(m, pivot[0] + pos[0], pivot[1] + pos[1], pivot[2] + pos[2]);
    return pos;
}
RE_HOOK(0x0042C402, Cutscene_AttachObject);

RE_FUNC(0x00569100, u32, __fastcall, hal_SphereInView, (void* view, HalMatrix* m, HalVec3* center, f32 radius, f32* outDepth));
RE_FUNC(0x00487B58, void, __cdecl, Shadow_Draw, (HalNode** renderList, void* view, f32* frame, void* shadow));
RE_FUNC(0x00583E90, void, __fastcall, asys_SetTime, (s32 handle, f32 t));
RE_FUNC(0x00583F70, void, __fastcall, asys_Apply, (s32 handle));
RE_FUNC(0x004153E0, void, __cdecl, Glow_Draw, (void* glow, f32* eye, f32 speed));
RE_FUNC(0x00481C4E, void, __cdecl, Sfx_AnimateGlows, (void* glow, void* model, f32 dt));
RE_FUNC(0x00481D18, void, __cdecl, Sfx_DrawGlows, (void* glow, void* model, void* drawArgs));

// 0042bcf4: per-frame update of the craft slots of a cutscene script: place every object
// (Cutscene_AttachObject; with CSOBJ_MODEL the matrix is that of the model's first node, otherwise that of
// the slot's own node), refresh the world matrices
// (Cutscene_UpdateTimers), clear every slot's links and re-link them into the view's object list
// (head = view->root; CSOBJ_PARENT of the object's flags names the parent slot, 0x3f = root). Models
// of slots with CSCRAFT_SHADOW that are not hidden also draw their shadow. Finally every model
// that is in the view and not hidden animates (asys time = fmod(dt * animSpeed, 1)),
// draws its glow and its lights; the others leave the list. `glowDt` is the original's 4th
// argument (passed on to Sfx_AnimateGlows as its dt).
__attribute__((noipa)) void __cdecl Cutscene_UpdateTracks(HalView* view, CsScript* script, f32 dt, f32 glowDt)
{
    for (u32 i = 0; i < script->numObjects; i++) {
        CsSlot* slot = &cut_objs[i];
        if (script->objects[i].flags & CSOBJ_MODEL)
            Cutscene_AttachObject(script, (u8)i, &slot->Instance->nodes[0].local, dt);
        else
            Cutscene_AttachObject(script, (u8)i, &slot->node.local, dt);
    }
    Cutscene_UpdateTimers(script);
    for (u32 i = 0; i < script->numObjects; i++) {
        CsSlot* slot = &cut_objs[i];
        ModelInst* inst = slot->Instance;
        if (inst == NULL) {
            slot->node.child = NULL;
            slot->node.drawPrev = NULL;
            slot->node.drawNext = NULL;
            slot->node.parent = NULL;
        } else {
            inst->nodes[0].drawPrev = NULL;
            inst->nodes[0].drawNext = NULL;
            inst->nodes[0].parent = NULL;
        }
    }
    for (u32 i = 0; i < script->numObjects; i++) {
        u8 rec = script->objects[i].flags;
        CsSlot* slot = &cut_objs[i];
        CsSlot* parent = &cut_objs[rec & 0x3f];
        if (rec & 0x80) {
            CsNode* node = (CsNode*)slot->Instance->nodes;
            if ((rec & 0x3f) == 0x3f) {
                node->next = (CsNode*)view->root;
                if (node->next)
                    node->next->prev = node;
                node->prev = NULL;
                view->root = (HalNode*)node;
            } else {
                Cutscene_LinkNode(node, (CsNode*)&parent->node);
            }
            if ((slot->flags & CSCRAFT_SHADOW) && slot->hidden == 0) {
                f32 frame[12];
                Frame_FromMatrix(frame, &slot->world);
                frame[0] += g_CsShadowTable[slot->craft].offsetX;
                frame[2] += g_CsShadowTable[slot->craft].offsetZ;
                Shadow_Draw(&g_CsDrawLists[VPLIST_SECOND], view, frame, slot->shadow);
            }
        } else {
            CsNode* node = (CsNode*)&slot->node;
            if ((rec & 0x3f) == 0x3f) {
                node->next = (CsNode*)view->root;
                if (node->next)
                    node->next->prev = node;
                node->prev = NULL;
                view->root = (HalNode*)node;
            } else {
                Cutscene_LinkNode(node, (CsNode*)&parent->node);
            }
        }
    }
    for (u32 i = 0; i < script->numObjects; i++) {
        if (!(script->objects[i].flags & CSOBJ_MODEL))
            continue;
        CsSlot* slot = &cut_objs[i];
        ModelInst* inst = slot->Instance;
        f32 depth;
        f32 radius = slot->Instance->def->sphereScale * slot->scale;
        if (!hal_SphereInView(view, &view->matrix, &slot->pos, radius, &depth) ||
            slot->hidden != 0) {
            Cutscene_UnlinkNode((CsNode**)&view->root, (CsNode*)inst->nodes);
            continue;
        }
        if (slot->anim != 0xffff) {
            double t = crt_fmod((double)dt * (double)slot->animSpeed, 1.0);
            asys_SetTime(slot->anim, (f32)t);
            asys_Apply(slot->anim);
        }
        if (slot->flags & CSCRAFT_GLOW)
            Glow_Draw(slot->CraftFX, (f32*)g_CsLastInst, 6.0f);
        if (slot->SimpleInstance == NULL && slot->glows.type != SFXGLOW_NONE) {
            Sfx_AnimateGlows(&slot->glows, inst, glowDt);
            Sfx_DrawGlows(&slot->glows, inst, &g_CsDraw);
        }
    }
}
RE_HOOK(0x0042BCF4, Cutscene_UpdateTracks);

RE_FUNC(0x0058A6E3, u32, __fastcall, sndAddEmitter, (void* em, HalVec3* pos, HalVec3* dir, f32 maxDis, f32 comp,
                                                     u32 flags, u16 fxId, u8 maxVol, u8 minVol));
RE_FUNC(0x0058AD55, u32, __fastcall, sndAddEmitterEx, (void* em, HalVec3* pos, HalVec3* dir, f32 maxDis, f32 comp,
                                                       u32 flags, u16 fxId, u32 groupId, u8 maxVol, u8 minVol));
RE_FUNC(0x0058B021, u32, __fastcall, sndAddListener,
        (void* li, f32* pos, f32* dir, f32* heading, f32* up, f32 frontSurDis, f32 backSurDis, f32 soundSpeed, u32 flags, u8 vol));

// 0042de1f: give every craft slot with CSCRAFT_SOUND a looping 3D sound emitter at its position, chosen by
// its craft: 0..6 use sndAddEmitter, 7..10, 0xe and 0xf..0x11 the Ex variant with voice-limit group 1;
// 0xb..0xd and above 0x11 get none. Stores the volume. Then register the camera `view` as the listener (position
// view[9..11], forward = column 2 of the orientation, up = negated column 1) and remember its position
// (00646230) for Cutscene_UpdateSound3D.
__attribute__((noipa)) void __cdecl Cutscene_UpdateListener(CsScript* script, f32* view)
{
    HalVec3 still = {0.0f, 0.0f, 0.0f};
    for (u32 i = 0; i < script->numObjects; i++) {
        CsSlot* slot = &cut_objs[i];
        if (!(slot->flags & CSCRAFT_SOUND))
            continue;
        slot->volume = 0;
        void* em = &slot->sound;
        HalVec3* pos = &slot->pos;
        switch (slot->craft) {
        case 0:  sndAddEmitter(em, pos, &still, 10.0f, 0.3f, 0xf, 0x0f, 0x78, 0); slot->volume = 0x5a; break;
        case 1:  sndAddEmitter(em, pos, &still, 10.0f, 0.3f, 0xf, 0x12, 0x78, 0); slot->volume = 0x64; break;
        case 2:  sndAddEmitter(em, pos, &still, 10.0f, 0.5f, 0xf, 0x0e, 0x78, 0); slot->volume = 0x64; break;
        case 3:  sndAddEmitter(em, pos, &still, 10.0f, 0.3f, 0xf, 0x11, 0x78, 0); slot->volume = 0x64; break;
        case 4:  sndAddEmitter(em, pos, &still, 10.0f, 0.0f, 0xf, 0x13, 0x78, 0); slot->volume = 0x5a; break;
        case 5:  sndAddEmitter(em, pos, &still, 12.0f, 0.6f, 0xf, 0x2e, 0x78, 0); slot->volume = 0x78; break;
        case 6:
#ifdef RE_SLAVE1
                 if (g_Slave1Selected && s_csFlown[i & 0xff]) {
                     Slave1_AddEngine(em, pos, &still, SLAVE1_ENGINE_VOL);
                     slot->volume = SLAVE1_ENGINE_VOL;
                     break;
                 }
#endif
                 sndAddEmitter(em, pos, &still, 10.0f, 0.7f, 0xf, 0x6f, 0x5a, 0); slot->volume = 0x6e; break;
#ifdef RE_ENHANCEMENTS
        case 0x1a:              // the player's cloud car, below
#endif
        case 7: case 8: case 9: case 10:
#ifdef RE_ENHANCEMENTS
                 if (s_csFlown[i & 0xff] && tie_Variant()->soundCraft == ENGINE_CLOUD_CAR) {
                     tie_AddCloudCarEngine(em, pos, &still, tie_Variant()->soundFlags, CLOUD_CAR_ENGINE_VOL);
                     slot->volume = CLOUD_CAR_ENGINE_VOL;
                     break;
                 }
                 sndAddEmitterEx(em, pos, &still, 21.0f, 0.6f, 0xfu | (s_csFlown[i & 0xff] ? tie_Variant()->soundFlags : 0), 7, 1, 0x7f, 0x28);
                 slot->volume = 0x7f;
                 break;
#endif
                 sndAddEmitterEx(em, pos, &still, 21.0f, 0.6f, 0xf, 7, 1, 0x7f, 0x28); slot->volume = 0x7f; break;
        case 0xe:
                 sndAddEmitterEx(em, pos, &still, 34.0f, 0.8f, 0xf, 0x38, 1, 0x7f, 0x50); slot->volume = 0x7f; break;
        case 0xf: case 0x10: case 0x11:
                 sndAddEmitterEx(em, pos, &still, 10.0f, 0.4f, 0xf, 0x39, 1, 0x5a, 0x28); slot->volume = 0x78; break;
        default: break;
        }
    }
    HalVec3 eye = {view[9], view[10], view[11]};
    HalVec3 dir = {view[2], view[5], view[8]};
    HalVec3 up = {-view[1], -view[4], -view[7]};
    sndAddListener(&g_CsListener, (f32*)&eye, (f32*)&dir, (f32*)&dir, (f32*)&up, 2.0f, 2.0f, 50.0f, 1, 0x7f);
    g_CsListenerPos[0] = eye.x;
    g_CsListenerPos[1] = eye.y;
    g_CsListenerPos[2] = eye.z;
}
RE_HOOK(0x0042DE1F, Cutscene_UpdateListener);

#include "main/renderfx.h"
RE_FUNC(0x00474B52, void, __cdecl, Particle_InitParams, (ParticleEmitterParams* p, void* frame, s32 unused));
RE_FUNC(0x00473344, u16, __cdecl, Particle_CreateEmitter, (ParticleEmitterParams* params));
RE_FUNC(0x0047337B, void, __cdecl, Particle_AddForce, (s16 id, void* force));
RE_FUNC(0x0046E8D2, u16, __cdecl, Obj_MakeRef, (u16 ownerId, u16 targetId));
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));
RE_VAR(0x00704CC4, u16 *, g_ParticleSprites);
RE_VAR(0x00704CC8, u32 *, particle_colors);

// 00430956: start the particle emitter of effect `kind` for craft slot `id`. The emitter sits at
// `pos` pointing along `out` (both given), else at the slot's world matrix. Kinds 0, 1 are
// 20/s engine-like sprite trails (1 faster and heavier), 2 / 4 / 5 explosion puffs of increasing
// size, 3 a plain puff, 6 sparks falling with a downward force (always a stand-alone emitter).
// Without `pos` the emitter's reference is stored in the slot (emitters) after freeing the old one.
void __cdecl Cutscene_UpdateObject(u8 id, u8 kind, f32* pos, f32* out)
{
    f32 frame[12];          // pos, forward, up, and a zero vector
    if (pos == NULL || out == NULL) {
        CS_ASSERT(cut_objs[id].Instance != NULL, "cut_objs[id].Instance != NULL", 0xe76);
        Frame_FromMatrix(frame, &cut_objs[id].world);
    } else {
        frame[0] = pos[0];
        frame[1] = pos[1];
        frame[2] = pos[2];
        frame[3] = out[0];
        frame[4] = out[1];
        frame[5] = out[2];
        frame[6] = 0.0f;
        frame[7] = 1.0f;
        frame[8] = 0.0f;
        frame[9] = 0.0f;
        frame[10] = 0.0f;
        frame[11] = 0.0f;
    }
    ParticleEmitterParams p;
    Particle_InitParams(&p, frame, 0);
    const f32 fx = frame[3], fy = frame[4], fz = frame[5];

    switch (kind) {
    case 0:
    case 1:
        p.frames = g_ParticleSprites + 0xc;
        p.numFrames = 2;
        p.colors = (u32*)particle_colors;
        p.numColors = 0x10;
        p.sizeStart = 0xc;
        p.sizeEnd = 0x55;
        p.unk58 = 1.0f;
        p.flags |= PF_RANDOM_FLIP;
        p.spreadDir = 0xf;
        p.spreadSide = 0xf;
        p.spawnRadius = 0.01f;
        p.drag = 0.95f;
        p.rate = 20.0f;
        p.rateDecay = 20.0f / 8.0f;
        p.vel[0] = -fx;
        p.vel[1] = -fy;
        p.vel[2] = -fz;
        if (kind == 0) {
            p.vel[1] = p.vel[1] - 0.1f;
        } else {
            p.vel[1] = (f32)((double)p.vel[1] - 0.2);
            p.vel[0] *= 3.5f;
            p.vel[1] *= 3.5f;
            p.vel[2] *= 3.5f;
        }
        break;
    case 2:
    case 4:
    case 5:
        p.frames = g_ExplosionTex;
        p.numFrames = 0xb;
        p.pad6e = 0x1e00;
        p.colors = particle_colors + 0x10;
        p.numColors = 0x10;
        p.flags |= PF_RANDOM_FLIP | PF_CLAMP_ANIM;
        p.sizeStart = kind == 2 ? 0x40 : kind == 4 ? 0x2c0 : 0x230;
        p.sizeEnd = kind == 2 ? 0x55 : kind == 4 ? 0xb00 : 0x8c0;
        p.unk58 = 1.0f;
        p.spreadDir = 0;
        p.spreadSide = 0;
        p.spawnRadius = 0.0f;
        p.drag = 0.8f;
        p.meshFlags |= 0x9000000;
        p.rate = kind == 5 ? 5.0f : 8.0f;
        p.life = 1.0f;
        p.maxParticles = kind == 5 ? 0x96 : 0x64;
        {
            f32 s = kind == 2 ? 1.75f : kind == 4 ? 1.75f : 2.25f;
            p.vel[0] = -fx * s;
            p.vel[1] = -fy * s;
            p.vel[2] = -fz * s;
        }
        break;
    case 3:
        p.frames = g_ExplosionTex;
        p.numFrames = 0x14;
        p.pad6e = 0;
        p.colors = NULL;
        p.numColors = 0;
        p.flags |= PF_RANDOM_FLIP;
        p.sizeStart = 0x40;
        p.sizeEnd = 0x55;
        p.unk58 = 1.0f;
        p.spreadDir = 0;
        p.spreadSide = 0;
        p.spawnRadius = 0.0f;
        p.drag = 0.8f;
        p.meshFlags |= 0x9000000;
        p.rate = 8.0f;
        p.life = 1.0f;
        p.maxParticles = 0x64;
        p.vel[0] = -fx;
        p.vel[1] = (f32)((double)(-fy) - 0.2);
        p.vel[2] = -fz;
        p.vel[0] *= 1.5f;
        p.vel[1] *= 1.5f;
        p.vel[2] *= 1.5f;
        break;
    case 6: {
        p.frames = g_ParticleSprites + 0x10;
        p.numFrames = 1;
        p.pad6e = 0;
        p.colors = fire_colors[crt_rand() % 3];
        p.numColors = 0x20;
        p.flags |= PF_RANDOM_FLIP;
        p.sizeStart = 0x1e;
        p.sizeEnd = 1;
        p.unk58 = 1.0f;
        p.drag = 0.0f;
        p.meshFlags |= 0x9000000;
        p.rate = 80.0f;
        p.life = 3.0f;
        p.maxParticles = 0x1e;
        p.vel[0] = 0.0f;
        p.vel[1] = -0.25f;
        p.vel[2] = 0.0f;
        p.dir[0] = 1.2f;
        p.dir[1] = 0.0f;
        p.dir[2] = 0.0f;
        p.side[0] = 0.0f;
        p.side[1] = 0.0f;
        p.side[2] = 1.2f;
        p.spreadDir = 0x1c;
        p.spreadSide = 0x1c;
        p.spawnRadius = 0.02f;
        *(u32*)g_CsSparkAccel = 0;              // force at 006474c0: gravity-like (0, 0.25, 0)
        g_CsSparkAccel[1] = 0.25f;
        *(u32*)&g_CsSparkAccel[2] = 0;
        g_CsSparkIsPoint = 0;
        u16 em = Particle_CreateEmitter(&p);
        Particle_AddForce((s16)em, &g_CsSparkForce);
        return;
    }
    default:
        break;
    }

    if (pos == NULL) {
        CsSlot* slot = &cut_objs[id];
        if (slot->emitters != NODE_NIL)
            Cutscene_SendListMessage(id);
        u16 em = Particle_CreateEmitter(&p);
        cut_objs[id].emitters = Obj_MakeRef(NODE_NIL, em);
    } else {
        Particle_CreateEmitter(&p);
    }
}
RE_HOOK(0x00430956, Cutscene_UpdateObject);

RE_FUNC(0x004C300B, void, __cdecl, Explosion_Spawn, (HalVec3* pos, f32 scale));
RE_FUNC(0x004710E0, void, __cdecl, Model_FreeInst, (void* inst));
RE_FUNC(0x0047F7D4, void, __cdecl, Sfx_RandomConeDir, (HalVec3* dir, HalVec3* out, f32 len, s32 spreadDeg, s32 yawRange, s32 yawBase));
RE_FUNC(0x0047F124, void, __cdecl, Sfx_SpawnDebris, (HalVec3* pos, HalVec3* vel, f32 spin, f32 life, f32 scale));
RE_FUNC(0x0047FE00, void, __cdecl, Sfx_SpawnExplosionFlash, (s32 type, HalVec3* pos, HalVec3* dir, void* color, f32 startScale, f32 endScale, f32 lightScale, f32 life));

typedef struct CsFlashColor {
    u8 rgba[4];
    f32 intensity;
} CsFlashColor;

// float constants whose 7-digit decimal form does not round to the original bits
static f32 Cs_Bits(u32 bits)
{
    f32 f;
    memcpy(&f, &bits, 4);
    return f;
}

// (rand & 0x7f) - 64: the original computes it in x87 as fild / fsub 64.0
static double Cs_RandSigned(void)
{
    return (double)(crt_rand() & 0x7f) - 64.0;
}

// 0042ff98: step the 64 scripted effect records (see CsMissile); `view` is the object list head
// that missile models are linked into.
__attribute__((noipa)) void __cdecl Cutscene_UpdateMissiles(HalView* view, f32 dt)
{
    HalVec3 still = {0.0f, 0.0f, 0.0f};
    HalVec3 at;                 // scratch position (shared by all states)
    HalVec3 dir;
    for (u32 i = 0; i < 0x40; i++) {
        CsMissile* m = &g_CsMissiles[i];
        if (m->state != 0) {
            m->life = m->life - dt;
            if (m->life < 0.0f) {
                m->life = 0.0f;
                m->state = 0;
            }
        }
        switch (m->state) {
        case 1:
            if (crt_rand() % (s32)m->sub == 0) {
                HalVec3 p;
                p.x = (f32)(Cs_RandSigned() / (64.0 / (double)m->spread[0]) + (double)m->pos[0]);
                p.y = (f32)(Cs_RandSigned() / (64.0 / (double)m->spread[1]) + (double)m->pos[1]);
                p.z = (f32)(Cs_RandSigned() / (64.0 / (double)m->spread[2]) + (double)m->pos[2]);
                Explosion_Spawn(&p, (f32)(Cs_RandSigned() / (64.0 / (double)m->scaleSpread) + (double)m->scaleBase));
            }
            break;
        case 2:
            for (u32 k = 0; k < 3; k++) {
                if (!(crt_rand() & 1))
                    continue;
                f32 l = m->life;
                if (l > 1.0f)
                    l = 1.0f;
                HalVec3 vel;
                Sfx_RandomConeDir(&at, &vel, 2.0f, 0x23, 0x60, -2);
                Sfx_RandomRange(&vel.x, 2.0f, 8.0f);
                f32 scale = (f32)(Cs_RandSigned() / 320.0 + (double)0.6f);
                f32 life = (f32)((Cs_RandSigned() / 256.0 + 1.25) * (double)l);
                f32 spin = (f32)(Cs_RandSigned() / (double)12.8f + 14.0);
                Sfx_SpawnDebris((HalVec3*)m->pos, &vel, spin, life, scale);
            }
            break;
        case 3:
            m->spread[0] += dt;
            if (m->spread[0] > 0.075f) {
                CsFlashColor color;
                color.rgba[0] = 0xff;
                color.rgba[1] = 0xff;
                color.rgba[2] = 0xff;
                color.rgba[3] = 0x80;
                at.x = m->pos[0];
                at.y = m->pos[1];
                at.z = (f32)(Cs_RandSigned() / 128.0 * 30.0 + (double)m->pos[2]);
                color.intensity = Math_SmoothStep((f32)((double)m->life / (double)3.5f));
                dir.x = 0.0f;
                dir.y = 1.0f;
                dir.z = 0.0f;
                Sfx_SpawnExplosionFlash(2, &at, &dir, &color, 0.5f, 3.0f, 1.0f, 0.35f);
                for (u32 k = 0; k < 8; k++) {
                    HalVec3 p;
                    p.x = (f32)(Cs_RandSigned() / (double)Cs_Bits(0x422aaaab) + (double)at.x);
                    p.y = at.y;
                    p.z = (f32)(Cs_RandSigned() / (double)25.6f + (double)at.z);
                    Explosion_Spawn(&p, (f32)(Cs_RandSigned() / (double)Cs_Bits(0x41e38e39) + 4.0));
                }
                m->spread[0] = 0.0f;
            }
            break;
        case 4: {
            bool fly = true;
            if (m->sub == 0) {
                m->inst = Model_CreateInst("i_missile");
                m->t = 0.0f;
                m->sub = 1;
                at.x = m->pos[0];
                at.y = (f32)((double)m->pos[1] + (double)1.5f);
                at.z = m->pos[2];
                if (!(crt_rand() & 1))
                    sndAddEmitter(NULL, &at, &still, 24.0f, 0.2f, 0, (crt_rand() & 1) ? 0x30 : 0x35, 0x55, 0);
            } else if (m->sub != 1) {
                fly = false;
                if (m->sub == 2) {
                    m->t = m->t + 1.0f;
                    if (m->t > 3.0f) {
                        Model_FreeInst(m->inst);
                        m->life = 0.0f;
                    }
                }
            }
            if (!fly)
                break;
            m->t = (f32)((double)dt * (double)1.1f + (double)m->t);
            at.x = m->pos[0];
            at.y = (f32)(crt_sin(((double)1.0f - (double)m->t) * (double)1.5707964f) * 1.5 + (double)m->pos[1]);
            at.z = m->pos[2];
            if (m->t > 1.0f) {
                HalVec3 down = {0.0f, -1.0f, 0.0f};
                Cutscene_UpdateObject(0, 6, m->pos, (f32*)&down);
                if (!(crt_rand() & 1))
                    sndAddEmitter(NULL, &at, &still, 24.0f, 0.2f, 0, 0xc, 0x78, 0);
                m->t = 0.0f;
                m->sub = 2;
            } else {
                HalMatrix* mtx = ModelInst_Matrix((ModelInst*)m->inst);
                hal_MtxSetScale(mtx, 0.1f, 0.1f, 0.1f);
                hal_MtxRotateX(mtx, 90.0f);
                hal_MtxAddTranslation(mtx, at.x, at.y, at.z);
                CsNode* node = (CsNode*)((ModelInst*)m->inst)->nodes;
                node->next = (CsNode*)view->root;
                if (node->next)
                    node->next->prev = node;
                node->prev = NULL;
                view->root = (HalNode*)node;
            }
            break;
        }
        case 5:
            m->t = m->t + dt;
            if (m->t > 0.3f) {
#ifdef RE_FIXES
                CsMissile rec = {};         // RE_FIXES: zeroed; the original copies uninitialised stack for the unset fields
#else
                CsMissile rec;
#endif
                rec.pos[0] = (f32)(Cs_RandSigned() / (64.0 / (double)m->spread[0]) + (double)m->pos[0]);
                rec.pos[1] = (f32)(Cs_RandSigned() / (64.0 / (double)m->spread[1]) + (double)m->pos[1]);
                rec.pos[2] = (f32)(Cs_RandSigned() / (64.0 / (double)m->spread[2]) + (double)m->pos[2]);
                rec.sub = 0;
                rec.life = 99.0f;
                rec.t = 0.0f;
                rec.state = 4;
                Cutscene_FindFreeMissile(&rec);
                m->t = 0.0f;
            }
            break;
        default:
            break;
        }
    }
}
RE_HOOK(0x0042FF98, Cutscene_UpdateMissiles);

void __cdecl Cutscene_BuildScene(CsEvent* ev);
RE_FUNC(0x0048B44B, void, __cdecl, Speech_Queue, (s32 speechId, u8 volume, f32 delay, u16 flags));
RE_FUNC(0x0058EE59, u32, __fastcall, sndFXStart, (u16 fxId, u8 vol, u8 pan));
RE_FUNC(0x0058F878, u32, __fastcall, sndFXKeyOff, (u32 vid));
RE_FUNC(0x00597258, u32, __fastcall, sndSeqPlay, (u16 groupId, u16 songId, void* data, void* para));
RE_FUNC(0x00594EE1, void, __fastcall, sndSeqVolume, (u8 vol, u16 timeMs, u32 seqId, u8 endAction));
RE_FUNC(0x0045D6C0, void*, __cdecl, Audio_GetSongData, (s32 songId));
RE_FUNC(0x004C3C64, void, __cdecl, Shockwave_Spawn, (HalVec3* pos));
RE_FUNC(0x004844CE, void, __cdecl, Sfx_SpawnBurningWreck, (void* pos, u16 objId, f32 size, u8 persistent));
RE_FUNC(0x004830A1, void, __cdecl, Sfx_SpawnWaterSplash, (f32* pos, f32 size, f32 height, f32 a, f32 life, f32 b));
RE_FUNC(0x004C3D33, s32, __cdecl, Weapon_Fire, (s32 type, s16 ownerId, f32* frame, const void* params, u16 flags, f32 speed, f32 damageScale));
RE_FUNC(0x00471F3F, s32, __cdecl, Model_GetLocator, (void* inst, const char* name, s32 sub, f32* out, HalMatrix* mtx, s32 useMtx));
RE_FUNC(0x00568A80, f32, __fastcall, hal_VecNormalize, (HalVec3* v));
#define g_CsFxTable     ((u16*)RE_ADDR(0x005ECD40))               // sound effect id per sound event id
#define g_CsMusicFade   RE_GLOBAL(0x005ECD14, u32)       // fade time (ms) of the sequence volume changes

// 0042ca35: run the script's timed events (CsEvent) from the cursor 0064775c while their frame (`id` is the
// current one) has been reached, at most 200. `a` is the value returned (event 4 replaces it with its operand, which also
// sets 006474b8 = 3); `c` suppresses speech and effect sounds when set. Event types: 0 speech, 1/2
// start/stop music sequence, 3 sound effect, 4 return value, 5 effect at a craft (0 explosion + shockwave,
// 1 burning wreck, 2 three flashes, 3 debris, 4 water splash), 6/7 craft off/on, 8 fire weapon from
// the craft's gun locators, 9 music fade time, 0xa flag 0064762c, 0xb effect slot, 0xc key off a
// voice, 0xd craft animation speed, 0xe volume, 0xf Cutscene_BuildScene, 0x10 Cutscene_UpdateObject,
// 0x11 World_SetDetail, 0x13/0x15/0x16 flags, 0x14 free list 3.
__attribute__((noipa)) u8 __cdecl Cutscene_ProcessEvent(CsScript* script, u32 id, u8 a, u32 b, s8 c)
{
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    struct {
        u8 rgba[4];
        s32 word;       // the original leaves the group of event 1 (or stack garbage) here, 8 bytes are handed on
    } color = {{0xff, 0xff, 0xff, 0x80}, 0};
    u8 result = a;
    for (;;) {
        if (g_CsEventIdx >= 200)
            return result;
        CsEvent* ev = &script->events[g_CsEventIdx];
        if (id < ev->frame)
            return result;
        switch (ev->kind) {
        case 0:
            if ((u8)c == 0)
                Speech_Queue(ev->arg[0], ev->arg[1] == 0 ? 0x7f : (u8)ev->arg[1], 0.0f, 3);
            break;
        case 1:
            ev->arg[2] &= 3;
            if (g_CsSeqIds[ev->arg[2]] == -1) {
                u32 song = g_CsSongTable[ev->arg[0] * 2];
                color.word = Cutscene_FindGroup(song);
                u32 seq = sndSeqPlay((u16)color.word, (u16)song, Audio_GetSongData(song), NULL);
                if (seq != 0xffffffff) {
                    g_CsSeqIds[ev->arg[2]] = (s32)seq;
                    sndSeqVolume(ev->arg[1] == 0 ? 0x7f : (u8)ev->arg[1], (u16)g_CsMusicFade, (u32)g_CsSeqIds[ev->arg[2]], 0);
                    g_CsMusicVolume = ev->arg[1] == 0 ? 0x7f : (u8)ev->arg[1];
                }
            }
            break;
        case 2:
            ev->arg[0] &= 3;
            if (g_CsSeqIds[ev->arg[0]] != -1) {
                sndSeqVolume(0, (u16)g_CsMusicFade, (u32)g_CsSeqIds[ev->arg[0]], 1);
                g_CsSeqIds[ev->arg[0]] = -1;
            }
            break;
        case 3:
            if ((u8)c == 0) {
                ev->arg[3] &= 3;
                u8 pan = ev->arg[2] == 0 ? 0x40 : (u8)ev->arg[2];
                u8 vol = ev->arg[1] == 0 ? 0x7f : (u8)ev->arg[1];
                g_CsFxIds[ev->arg[3]] = (s32)sndFXStart(g_CsFxTable[ev->arg[0]], vol, pan);
            }
            break;
        case 4:
            result = (u8)ev->arg[0];
            g_CsBlankFrames = 3;
            break;
        case 5: {
            f32 scale = ev->arg[1] == 0 ? 1.0f : (f32)((double)ev->arg[1] / (double)500.0f);
            HalVec3* pos = &cut_objs[ev->arg[0]].pos;
            switch (ev->arg[2]) {
            case 0:
                Explosion_Spawn(pos, scale);
                Shockwave_Spawn(pos);
                break;
            case 1:
                Sfx_SpawnBurningWreck(pos, NODE_NIL, scale, 0);
                break;
            case 2:
                Sfx_SpawnExplosionFlash(0, pos, &up, &color, 0.5f, scale, 1.5f, 0.7f);
                scale = scale * 0.9f;
                Sfx_SpawnExplosionFlash(0, pos, &up, &color, 0.5f, scale, 1.5f, 1.4f);
                scale = scale * 0.9f;
                Sfx_SpawnExplosionFlash(0, pos, &up, &color, 0.5f, scale, 1.5f, 2.1f);
                break;
            case 3:
                for (u32 k = 0; k < 8; k++) {
                    HalVec3 dir, vel;
                    Sfx_RandomConeDir(&dir, &vel, 1.0f, 0xf, 0x4b, (s32)(k * 0x2d));
                    Sfx_RandomRange(&vel.x, 0.3f, 0.8f);
                    f32 life = (f32)(Cs_RandSigned() / (double)256.0f + (double)0.7f);
                    f32 spin = (f32)(Cs_RandSigned() / (double)12.8f + (double)14.0f);
                    Sfx_SpawnDebris(pos, &vel, spin, life, 0.8f);
                }
                break;
            case 4:
                Sfx_SpawnWaterSplash(&pos->x, (f32)((double)scale / (double)10.0f), scale,
                                     (f32)((double)scale / (double)10.0f), scale, 1.0f);
                break;
            default:
                break;
            }
            break;
        }
        case 6:
            cut_objs[ev->arg[0]].hidden = 0;
            break;
        case 7:
            cut_objs[ev->arg[0]].hidden = 1;
            if (ev->arg[0] < script->numObjects)
                Cutscene_SendListMessage((u8)ev->arg[0]);
            break;
        case 8: {
            if (ev->arg[1] >= 0xf)
                break;
            const char* names[4] = {k_strCsGunA, k_strCsGunB, k_strCsGunAB,
                                    k_strCsGunCD};
            f32 params[3] = {1.0f, 1.0f, 1.0f};
            CsSlot* slot = &cut_objs[ev->arg[0]];
            if (slot->Instance == NULL)
                break;
            f32 speed = ev->arg[2] == 0 ? 2.5f : (f32)((double)ev->arg[2] / (double)10.0f);
            f32 frame[12];
            if (ev->arg[1] == 0xd) {
                Frame_FromMatrix(frame, &slot->world);
                frame[9] = 0.0f;
                frame[10] = 0.0f;
                frame[11] = 0.0f;
                frame[0] = frame[0] + 0.0f;
                frame[1] = frame[1] + 0.1f;
                frame[2] = frame[2] + 0.0f;
                Weapon_Fire((s32)ev->arg[1], -1, frame, params, 1, speed, 1.0f);
            } else {
                if (g_CurrentLevelId == LEVEL_TEST) {
                    params[0] = params[0] * 2.0f;
                    params[1] = params[1] * 2.0f;
                    params[2] = params[2] * 2.0f;
                }
                for (u32 k = 0; k < 8; k++) {
                    void* inst = slot->Instance;
                    if (!Cutscene_FindNode(inst, names[k >> 1], (s32)(k & 1)))
                        continue;
                    if (Model_GetLocator(inst, names[k >> 1], (s32)(k & 1), frame, NULL, 0) == 0)
                        continue;
                    frame[9] = 0.0f;
                    frame[10] = 0.0f;
                    frame[11] = 0.0f;
                    if (slot->craft == 0xb) {
                        frame[4] = 0.5f;
                        hal_VecNormalize((HalVec3*)&frame[3]);
                    }
                    Weapon_Fire((s32)ev->arg[1], -1, frame, params, 1, speed, 1.0f);
                }
            }
            if (ev->arg[3] != 0)
                sndFXStart((u16)ev->arg[3], 0x7f, 0x40);
            break;
        }
        case 9:
            g_CsMusicFade = ev->arg[0];
            break;
        case 10:
            g_CsEndAsked = 1;
            break;
        case 0xb:
            if (ev->arg[2] != 0) {
                f32 when = (f32)((double)(u32)(id + ev->arg[2]) / ((double)script->fps * (double)script->seconds));
                u32 whenBits;
                memcpy(&whenBits, &when, 4);
                Cutscene_AllocSlot((u16)ev->arg[0], (f32)(double)ev->arg[1], b, whenBits);
            }
            break;
        case 0xc:
            if (g_CsFxIds[ev->arg[0]] != -1) {
                sndFXKeyOff((u32)g_CsFxIds[ev->arg[0]]);
                g_CsFxIds[ev->arg[0]] = -1;
            }
            break;
        case 0xd:
            cut_objs[ev->arg[0]].animSpeed = (f32)((double)ev->arg[1] / (double)10.0f);
            break;
        case 0xe:
            sndVolume((u8)ev->arg[0], (u16)ev->arg[1], 0xfd);
            break;
        case 0xf:
            Cutscene_BuildScene(ev);
            break;
        case 0x10:
            Cutscene_UpdateObject((u8)ev->arg[0], (u8)ev->arg[1], NULL, NULL);
            break;
        case 0x11:
            World_SetDetail((f32)ev->arg[0], (f32)ev->arg[1]);
            break;
        case 0x13:
            g_CsLinearKeys = (u16)ev->arg[0];
            break;
        case 0x14:
            Cutscene_FreeList(3);
            break;
        case 0x15:
            g_CsTurretsBreak = (u16)ev->arg[0];
            break;
        case 0x16:
            g_CsShowYWing = ev->arg[0] != 0;
            break;
        default:
            break;
        }
        g_CsEventIdx++;
        if (g_CsEventIdx == script->numEvents)
            return result;
    }
}
RE_HOOK(0x0042CA35, Cutscene_ProcessEvent);

RE_FUNC(0x00470C63, void*, __cdecl, Model_CloneSingleInst, (const char* name));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));
RE_FUNC(0x004815A1, u32, __cdecl, Sfx_AttachCraftGlows, (void* glow, void* inst));
RE_FUNC(0x004155AD, void*, __cdecl, Glow_Create, (void* inst));
RE_FUNC(0x0048785B, u8*, __cdecl, ShadowObj_Create, (f32 halfWidth, f32 halfLength, u32 type));
RE_FUNC(0x00583B00, void, __fastcall, asys_Relocate, (void* data));
RE_FUNC(0x00583A70, s32, __fastcall, asys_Create, (void* root, void* data));
RE_FUNC(0x00583C80, s32, __fastcall, asys_EnableTrack, (s32 handle, s32 track));
RE_FUNC(0x00583F20, void, __fastcall, asys_SetLength, (s32 handle, f32 len));
RE_FUNC(0x00473139, void, __cdecl, Particle_UncacheModel, (void* model));
RE_FUNC(0x004B8B6C, void, __cdecl, Devastator_SplitDebris, (void* vars, void* arg2));
RE_VAR(0x00646838, void*[32], CUT_AnimData);  // [32] loaded animation data per craft type
RE_VAR_DEF(0x00646838, 0x80, void*[32], CUT_AnimData);

// The entry of a model in the craft table; that of "***" if it has none.
static u8 Cutscene_FindCraft(const char* model)
{
#ifdef RE_ENHANCEMENTS
    const ModShip* own = modship_ByModel(model);    // not in the game's table: another's sound, shadow and distances
    if (own != NULL)
        model = own->cutscene;
#endif
#ifdef RE_SLAVE1
    if (strcmp(model, SLAVE1_MODEL) == 0)
        model = "koelsch";
#endif
    u8 i = 0;
    while (crt_strcmp(g_CsCraftTable[i].name, "***") != 0) {
        if (crt_strcmp(model, g_CsCraftTable[i].name) == 0)
            break;
        i++;
    }
    return i;
}

// 0042b1c2: models and animations of the script's craft slots (objects with CSOBJ_MODEL). Pass 0 only loads the
// model packages (each distinct one once, unless the object's name starts "l_"); any other pass
// builds the instances: craft by name in the craft table, flags (CSCRAFT_*, 0x20/0x40 draw flag tweaks), animation from
// the craft's anim file, the LOD distances of the instance from its CsCraftInfo. `level` 0x13
// substitutes the rebel transport "rmobil" for the "vwing" model when progress bit 2 is set.
void __cdecl Cutscene_CreateCrafts(CsScript* script, s8 level, s8 pass)
{
    char path[0x102];                // the original has 0x40 bytes here; a longer cut index would run into its other locals
    char loaded[0x20][0x20];
    char name[0x40];
    u8 nloaded = 0;
    for (s16 i = 0; i < 0x20; i++)
        CUT_AnimData[i] = NULL;
    for (s16 i = 0; (s32)i < (s32)script->numObjects; i++) {
        if (!(script->objects[i].flags & CSOBJ_MODEL))
            continue;
        crt_strcpy(path, script->objects[i].model);
        path[cut_objs[i].nameEnd + 1] = 0;    // keeps the first (slot byte 1) + 1 characters of the record name
        s16 k = (s16)(crt_strlen(path) - 1);
        for (; k >= 0; k--) {
            if (path[k] == '/') {
                k++;
                break;
            }
        }
        if (k < 0)
            k = 0;
        if (!Cutscene_BytesDiffer(&path[k], "l_", 2))
            k += 2;
        crt_strcpy(name, path);
        // Original quirk: j is stepped twice per round (body end and loop increment), so only every
        // second character is lowercased, and the bound uses the length of name + k.
        for (s16 j = k; (u32)(s32)j < crt_strlen(&name[k]); j++) {
            if (name[j] >= 'A' && name[j] <= 'Z')
                name[j] |= 0x20;
            j++;
        }
        const u8 lod_index = Cutscene_FindCraft(&name[k]);
        CsCraftInfo* info = &g_CsCraftTable[lod_index];
        if (Cutscene_BytesDiffer(path, "l_", 2)) {
            bool found = false;
            const char* pkg = crt_strlen(info->package) != 0 ? info->package : path;
            if ((u8)level == LEVEL_TEST && (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_CAR)) && crt_strcmp(pkg, "pl_crafts/vwing") == 0)
                pkg = "pl_crafts/rmobil";
#ifdef RE_ENHANCEMENTS
            const ModShip* own = modship_ByModel(&name[k]);
            if (own != NULL)
                pkg = own->package;
#endif
            for (u8 q = 0; q < nloaded; q++) {
                if (crt_strcmp(loaded[q], pkg) == 0) {
                    found = true;
                    break;
                }
            }
            if (!found && (u8)pass == 0) {
                Model_LoadPackage(pkg, NULL, (info->flags & 0x40) != 0,
                                  (info->flags & 0x20) ? 0x10000 : 0);
                crt_strcpy(loaded[nloaded], pkg);
                nloaded++;
            }
        }
        if ((u8)pass == 0)
            continue;

        CsSlot* slot = &cut_objs[i];
        slot->craft = lod_index;
        slot->flags = (u8)info->flags;
#ifdef RE_ENHANCEMENTS
        if (lod_index == 0x1a && s_csFlown[i & 0xff])
            slot->flags |= CSCRAFT_SOUND;       // the game's cloud cars are silent in its scenes
#endif
        if (slot->flags & CSCRAFT_SINGLE) {
            void* single = Model_CloneSingleInst(&name[k]);
            cut_objs[i].SimpleInstance = single;
            CS_ASSERT(cut_objs[i].SimpleInstance != NULL, "cut_objs[i].SimpleInstance", 0x778);
            slot = &cut_objs[i];
            slot->Instance = slot->SimpleInstance;
            ModelDef* model = slot->Instance->def;
            HalNode* node = model->root;
            node->objects->flags &= ~HALOBJ_CACHE;
            Cs_SingleObject(slot->SimpleInstance)->flags &= ~HALOBJ_CACHE;
        } else {
            void* inst = Model_CreateInst(&name[k]);
            slot = &cut_objs[i];
            slot->Instance = inst;
            slot->SimpleInstance = NULL;
            CS_ASSERT(slot->Instance != NULL, "cut_objs[i].Instance", 0x77f);
            if ((slot->flags & 0x20) && !(slot->flags & 0x40))
                Model_SetDrawFlags(slot->Instance, NULL, 0x10000, 0);
            Sfx_AttachCraftGlows(&slot->glows, slot->Instance);
        }
        slot = &cut_objs[i];
        slot->Instance->lodDist = g_CsCraftTable[lod_index].lodDist;
        slot->CraftFX = NULL;
        if (slot->flags & CSCRAFT_GLOW) {
            slot->CraftFX = Glow_Create(slot->Instance);
            CS_ASSERT(cut_objs[i].CraftFX != NULL, "cut_objs[i].CraftFX", 0x78d);
        }
        slot = &cut_objs[i];
        if (slot->flags & CSCRAFT_SHADOW) {
            Shadow* sh = (Shadow*)ShadowObj_Create(g_CsShadowTable[lod_index].width, g_CsShadowTable[lod_index].length,
                                      g_CsShadowTable[lod_index].material);
            slot = &cut_objs[i];
            slot->shadow = sh;
            sh->fadeHeight = 7.0f;
            sh->heightShift = 0.2f;
        }
        slot = &cut_objs[i];
        slot->anim = 0xffff;
        if ((s8)info->animFile[0] != 0) {
            if (CUT_AnimData[lod_index] == NULL) {
                CUT_AnimData[lod_index] = Data_LoadResourceEx(info->animFile, 0x100);
                CS_ASSERT(CUT_AnimData[lod_index] != NULL, "CUT_AnimData[lod_index]", 0x79c);
                asys_Relocate(CUT_AnimData[lod_index]);
            }
            slot = &cut_objs[i];
            slot->anim = asys_Create(slot->Instance->nodes[0].child, CUT_AnimData[lod_index]);
            slot = &cut_objs[i];
            slot->animTrack = asys_EnableTrack(slot->anim, 0);
            asys_SetLength(cut_objs[i].anim, 1.0f);
        }
        slot = &cut_objs[i];
        if ((slot->flags & CSCRAFT_UNCACHE) && !(g_GameInfo.flags & GAMEF_HIGH_RES)) {
            Model_SetDrawFlags(slot->Instance, NULL, 0x20000000, 0);
            Particle_UncacheModel(cut_objs[i].Instance);
        }
        slot = &cut_objs[i];
        if (slot->craft == 0xe)
            Devastator_SplitDebris(NULL, slot->Instance);
    }
}
RE_HOOK(0x0042B1C2, Cutscene_CreateCrafts);

// ---------------------------------------------------------------------------
// 0042f171: event 0xf, scripted explosions of the power station / shuttle bay scenes. ev[2] (dword
// at +8) selects the scene. Effects are spawned directly (flashes, debris, sprite) or as scripted
// effect records (CsMissile, see Cutscene_UpdateMissiles). Cases 1 and 3 fall through into the next
// case and case 3 into case 4, as in the original.
RE_FUNC(0x0059E274, double, __cdecl, crt_sqrt, (double x));
RE_FUNC(0x0059E160, double, __cdecl, crt_fabs, (double x));
RE_FUNC(0x00484FD5, s16, __cdecl, Sfx_SpawnSprite, (HalVec3* pos, u16 objId, f32 a, f32 b, f32 s0, f32 s1, f32 s2, f32 s3, f32 s4, f32 life));

static void Cs_Flash(s32 type, HalVec3* pos, HalVec3* dir, CsFlashColor* col, f32 start, f32 end, f32 light, f32 life)
{
    Sfx_SpawnExplosionFlash(type, pos, dir, col, start, end, light, life);
}

// the three flashes shared by the building blasts
static void Cs_BlastFlashes(HalVec3* pos, HalVec3* up, CsFlashColor* col)
{
    Cs_Flash(0, pos, up, col, 0.5f, 15.0f, 1.5f, 0.7f);
    Cs_Flash(0, pos, up, col, 0.5f, 14.0f, 1.5f, 1.4f);
    Cs_Flash(0, pos, up, col, 0.5f, 13.0f, 1.5f, 2.1f);
}

void __cdecl Cutscene_BuildScene(CsEvent* ev)
{
    CsFlashColor color = { { 0xff, 0xff, 0xff, 0x80 }, 0.0f };
    ObjHitMsg msg;
    HalVec3 pos, at, vel;
    HalVec3 up = { 0.0f, 1.0f, 0.0f };
    CsMissile rec;
    u16 id;
    msg.sourceId = -1;
    msg.shooterId = NODE_NIL;
    msg.type = SHOT_NONE;
    msg.damage = 10000;
    msg.pos = &pos.x;
    u32 scene = ev->arg[0];
    if (scene > 9)
        return;
    GameObj* obj;

    switch (scene) {
    case 0: {
        obj = Cutscene_CreateObject("b_fac_hi", OBJLIST_SOLID, NULL);
        if (obj) {
            CsBuildingVars* inst = obj->data;
            memset(&rec, 0, sizeof rec);
            rec.state = 1;
            ModelDef* shape = inst->inst->def;
            rec.scaleBase = (f32)(crt_sqrt((double)shape->radiusSq) / 4.0);
            rec.scaleSpread = 6.0f;
            rec.pos[0] = inst->pos.x;
            rec.pos[1] = (f32)((double)inst->pos.y - ((double)rec.scaleBase / 2.0) * (double)inst->actor->scale);
            rec.pos[2] = inst->pos.z;
            rec.life = 6.0f;
            rec.sub = 3;
            rec.spread[0] = 4.0f;
            rec.spread[1] = 5.0f;
            rec.spread[2] = 4.0f;
            Cutscene_FindFreeMissile(&rec);
        }
        break;
    }
    case 1:
        obj = Cutscene_CreateObject("b_fac_hi", OBJLIST_SOLID, &id);
        if (obj) {
            memcpy(&pos, obj->frame, sizeof pos);
            pos.y = pos.y - 3.0f;
            Cs_BlastFlashes(&pos, &up, &color);
            Cs_Flash(2, &pos, &up, &color, 0.5f, 12.0f, 0.75f, 0.25f);
            msg_SendToList(id, MSG_HIT, &msg);
        }
        /* fall through */
    case 3:
        obj = Cutscene_CreateObject("b_pwrtran_hi", OBJLIST_SOLID, &id);
        if (obj) {
            memcpy(&pos, obj->frame, sizeof pos);
            pos.y = pos.y - 6.0f;
            Cs_BlastFlashes(&pos, &up, &color);
            for (u16 q = 0; q < 12; q++) {
                Sfx_RandomConeDir(&at, &vel, 1.5f, 0x78, 0, 0);
                at.x = pos.x + at.x;
                at.y = pos.y + at.y;
                at.z = pos.z + at.z;
                Sfx_RandomRange(&vel.x, 2.0f, 4.0f);
                f32 scale = (f32)((crt_fabs(((double)(crt_rand() & 0x7f) - 64.0) / 320.0) + (double)0.6f) * 1.5);
                f32 life = (f32)((crt_fabs(((double)(crt_rand() & 0x7f) - 64.0) / 128.0) + 1.0) * 3.0 + 6.0);
                f32 spin = (f32)(crt_fabs(((double)(crt_rand() & 0x7f) - 64.0) / (double)12.8f) + 12.0);
                Sfx_SpawnDebris(&at, &vel, spin, life, scale);
            }
            msg_SendToList(id, MSG_HIT, &msg);
        }
        /* fall through */
    case 4:
        obj = Cutscene_CreateObject("b_20sb_hi", OBJLIST_SOLID, &id);
        if (obj) {
            memcpy(&pos, obj->frame, sizeof pos);
            pos.y = pos.y - 7.0f;
            Cs_BlastFlashes(&pos, &up, &color);
            Cs_Flash(2, &pos, &up, &color, 0.5f, 8.0f, 0.75f, 0.35f);
            msg_SendToList(id, MSG_HIT, &msg);
            vel.x = 0.0f;
            vel.y = 1.0f;
            vel.z = 0.0f;
            static const f32 offs[4][3] = { { -3.2f, 4.0f, -1.2f }, { 2.5f, 4.0f, -0.8f }, { -1.0f, 4.0f, 1.2f }, { 2.8f, 4.0f, 1.7f } };
            for (int n = 0; n < 4; n++) {
                at.x = pos.x + offs[n][0];
                at.y = pos.y + offs[n][1];
                at.z = pos.z + offs[n][2];
                Cutscene_UpdateObject(0, 4, &at.x, &vel.x);
            }
        }
        break;
    case 5: {
        pos.x = Cs_Bits(0x433fee14) * 0.25f;
        pos.y = Cs_Bits(0x408147ae) * 0.25f;
        pos.z = Cs_Bits(0x4318f5c3) * 0.25f;
        for (u16 q = 0; q < 12; q++) {
            Sfx_RandomConeDir(&at, &vel, 2.0f, 0x19, 0x60, -2);
            Sfx_RandomRange(&vel.x, 2.0f, 8.0f);
            f32 scale = (f32)(((double)(crt_rand() & 0x7f) - 64.0) / 320.0 + (double)0.6f);
            f32 life = (f32)(((double)(crt_rand() & 0x7f) - 64.0) / 256.0 + 1.25);
            f32 spin = (f32)(((double)(crt_rand() & 0x7f) - 64.0) / 8.0 + 11.0);
            Sfx_SpawnDebris(&pos, &vel, spin, life, scale);
        }
        Cs_Flash(2, &pos, &vel, &color, 0.7f, Cs_Bits(0x3f570a3e), 1.0f, 0.55f);
        Cs_Flash(2, &pos, &vel, &color, 0.5f, 1.26f, 1.0f, 0.5f);
        Cs_Flash(2, &pos, &vel, &color, 0.3f, Cs_Bits(0x3fd70a3e), 1.0f, 0.45f);
        memset(&rec, 0, sizeof rec);
        rec.state = 2;
        memcpy(rec.pos, &pos, sizeof pos);
        rec.life = 3.0f;
        Cutscene_FindFreeMissile(&rec);
        rec.state = 1;
        rec.scaleBase = 1.7f;
        rec.scaleSpread = 0.8f;
        rec.spread[0] = 0.4f;
        rec.spread[1] = 0.4f;
        rec.spread[2] = 0.4f;
        rec.life = 1.5f;
        rec.sub = 1;
        Cutscene_FindFreeMissile(&rec);
        break;
    }
    case 6:
    case 7: {
        HalVec3* s0 = &cut_objs[36].pos;
        pos.x = s0->x - 1.25f;
        pos.y = s0->y;
        pos.z = s0->z + 0.5f;
        if (scene == 6) {
            memset(&rec, 0, sizeof rec);
            memcpy(rec.pos, &pos, sizeof pos);
            rec.life = 3.5f;
            rec.spread[0] = 0.0f;
            rec.state = 3;
            Cutscene_FindFreeMissile(&rec);
            rec.state = 1;
            rec.scaleBase = 5.0f;
            rec.scaleSpread = 2.0f;
            rec.spread[0] = 9.0f;
            rec.spread[1] = 0.01f;
            rec.spread[2] = 4.5f;
            rec.life = 2.5f;
            rec.sub = 2;
            Cutscene_FindFreeMissile(&rec);
            rec.life = 2.0f;
            rec.sub = 1;
            rec.spread[0] = (f32)((double)rec.spread[0] * (double)Cs_Bits(0x3f352bd4));
            rec.spread[1] = (f32)((double)rec.spread[1] * (double)Cs_Bits(0x3f352bd4));
            rec.spread[2] = (f32)((double)rec.spread[2] * (double)Cs_Bits(0x3f352bd4));
            Cutscene_FindFreeMissile(&rec);
            vel.x = 1.0f;
            vel.y = 0.1f;
            vel.z = 0.1f;
            hal_VecNormalize(&vel);
            Cs_Flash(0, &pos, &vel, &color, 0.5f, 22.0f, 1.5f, 1.2f);
            Cs_Flash(0, &pos, &vel, &color, 0.5f, 21.0f, 1.5f, 2.4f);
            Cs_Flash(0, &pos, &vel, &color, 0.5f, 20.0f, 1.5f, 3.6f);
            Cs_Flash(0, &pos, &vel, &color, 0.5f, 19.0f, 1.5f, 4.8f);
        } else {
            pos.y = pos.y + 2.9f;
            Sfx_SpawnSprite(&pos, NODE_NIL, 10.0f, 20.0f, 1.0f, 3.0f, 2.0f, 0.45f, 0.5f, 0.2f);
            pos.y = pos.y - 2.9f;
            color.rgba[0] = 0x8c;
            color.rgba[1] = 0x1e;
            color.rgba[2] = 0x1e;
            color.rgba[3] = 0x40;
            vel.x = 1.0f;
            vel.y = 0.1f;
            vel.z = 0.1f;
            Cs_Flash(1, &pos, &vel, &color, 0.5f, 6.0f, 6.5f, 1.5f);
            Cs_Flash(1, &pos, &vel, &color, 0.5f, 5.0f, 5.0f, 1.0f);
        }
        break;
    }
    case 8:
    case 9:
        memset(&rec, 0, sizeof rec);
        rec.life = scene == 8 ? 6.0f : 20.0f;
        rec.t = 0.0f;
        if (scene == 8) {
            rec.pos[0] = 82.5f;
            rec.pos[1] = -1.6f;
            rec.pos[2] = 77.5f;
            rec.spread[0] = 1.6f;
            rec.spread[1] = 0.3f;
            rec.spread[2] = 1.6f;
        } else {
            rec.pos[0] = 144.3f;
            rec.pos[1] = -12.5f;
            rec.pos[2] = 73.0f;
            rec.spread[0] = 1.6f;
            rec.spread[1] = 0.8f;
            rec.spread[2] = 1.6f;
        }
        rec.state = 5;
        Cutscene_FindFreeMissile(&rec);
        break;
    default:
        break;
    }
}
RE_HOOK(0x0042F171, Cutscene_BuildScene);

// ---------------------------------------------------------------------------
// 00429778: play a cutscene (type 0 = mission intro, 1 = mission outro, 2 = medal/ending cutscene),
// running its own frame loop until the fade-out finishes.

u8 __cdecl Settings_GetSeenBit(u8 bit);
void __cdecl Settings_SetSeenBit(u8 bit);
void __cdecl Settings_ApplyAudio(void);
void __cdecl Input_PollMenu(void);
u32 __cdecl Input_GetMenuKeys(u32 player);
void __cdecl Speech_SetGainScale(f32 scale);
void __cdecl Speech_Update(f32 dt);
void __cdecl Subtitles_Update(f32 dt);
void __cdecl Water_Update(f32 dt);
void __cdecl TexAnim_Tick(f32 dt);
void __cdecl World_UpdateTexAnims(f32 dt);
void __cdecl L3d_UpdateTriggersAt(const f32* pos);
void __cdecl Debug_ScreenshotKey(void);
void __cdecl Audio_Shutdown(void);
void __cdecl SongMgr_Stub1(void);
RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x0056A210, u32, __cdecl, hal_BeginFrame, (void));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x0056E7C0, void, __cdecl, hal_BackendEndScene, (void));

#define g_CsFrame       RE_GLOBAL(0x0064624C, s32)      // current cutscene frame
#define g_CsMatrix      ((HalMatrix*)RE_ADDR(0x00647680))

void __cdecl Cutscene_Play(u16 level, s8 type, u8 flag)
{
    if (!Cutscene_IsPlayable((u8)level, (u8)type))
        return;
    u8 savedMaster = g_GameInfo.volume[0];
    u8 savedMusic = g_GameInfo.volume[1];
    u8 savedSpeech = g_GameInfo.volume[2];
    u8 wasEnhanced = (u8)(g_GameInfo.flags & GAMEF_HIGH_RES);
    if ((u8)type == 2 || (g_GameInfo.flags & GAMEF_DEMO)) {
        g_GameInfo.volume[0] = 0x7f;
        g_GameInfo.volume[1] = 0x7f;
        g_GameInfo.volume[2] = 0x7f;
        if (g_GameInfo.expansionPak)
            g_GameInfo.flags |= GAMEF_HIGH_RES;
        Settings_ApplyAudio();
    }
    g_CurrentLevelId = level;
    g_GameInfo.level = (u8)g_CurrentLevelId;
    g_Difficulty = 0;
    g_CsLinearKeys = 0;
    *(u32*)&g_CutsceneTime = 0;
    g_CsBuildingHits = 0;
    g_RenderFrameCount = 0;
    g_CsBlankFrames = 3;
    g_InFrontend = 1;
    l3d_HideType32 = (u8)type == 1;
    g_MedalCutscene = (u8)type == 2 && level == LEVEL_CORELLIA;
    g_CsEndAsked = 0;
    g_CsTurretsBreak = 0;
    g_CsShowYWing = 0;
    f32 speed = 1.0f;
    g_CsSkipListHead = 0;
    g_MissionTime = 0.0f;

    HalView view;
    Cutscene_InitDisplay(&view, (s8)(u8)level);
    Cutscene_SetupWorld(level);
    Cutscene_InitYWing((s8)(u8)level, type);
    g_CsScript = Cutscene_LoadScript((s8)(u8)level, (u8)type);
    Cutscene_ClearSlots();
    Cutscene_ClearMissiles();
    g_CsFrame = 0;
    f32 t = 0.0f;
    s8 cam;
    for (cam = 0; cam < 6; cam++) {
        if (g_CsScript->cameras[cam].pos[0] != 0)
            break;
    }
    view.root = NULL;
    for (s32 k = 0; k < 4; k++)
        g_CsDrawLists[k] = NULL;
    g_CsLastInst = Cutscene_CreateInstance(&view, g_CsScript, (u8)cam, g_CsMatrix, 0.0f);
    Cutscene_UpdateListener(g_CsScript, (f32*)g_CsMatrix);

    for (;;) {
        f32 dt = Cutscene_GetFrameTime();
        gsys_PollInput();
        Input_PollMenu();
        g_CutsceneTime = (f32)((double)g_CutsceneTime + (double)dt);
        g_MissionTime = (f32)((double)g_MissionTime + (double)dt);
        if (Cutscene_FadeUpdate(g_CsFadePool, &view, dt))
            break;
        f32 fade = Cutscene_GetFadeProgress();
        if (*(u32*)&fade != 0x3f800000)
            Speech_SetGainScale(fade);
        double tt = (double)dt * (double)speed / (double)g_CsScript->seconds + (double)t;
        t = (f32)tt;
        if (!(tt < (double)0.99995f))
            t = Cs_Bits(0x3f7ffcb9);
        g_CsFrame = (s32)((double)t * (double)g_CsScript->fps * (double)g_CsScript->seconds);

        u8 skip;
        if ((u8)type != 2) {
            if (g_GameInfo.flags & GAMEF_DEMO)
                skip = 1;
            else
                skip = Settings_GetSeenBit((u8)(level + ((u8)type ? 0x16 : 6)));
        } else if (level == LEVEL_TEST) {
            u8 seen = g_CsFrame < 0x5f ? 0 : Settings_GetSeenBit(0);
            skip = seen;
        } else {
            skip = 0;
        }
        skip = 1;                                // original always allows skipping
        if (g_MedalCutscene) {
            switch (g_MedalTier) {
            case 0:
            case 1:
                if (g_CsFrame > 0x221)
                    g_CsEndAsked = 1;
                break;
            case 2:
                if (g_CsFrame > 0x47e)
                    g_CsEndAsked = 1;
                break;
            default:
                break;
            }
        }
        if (g_GameInfo.flags & GAMEF_ALL_CUTSCENES)
            skip = 1;
        if (g_GameInfo.flags & GAMEF_DEMO)
            skip = 1;
        if (skip)
            skip = (Input_GetMenuKeys(flag) & (MENUKEY_SPACE | MENUKEYS_SKIP)) != 0;
        else
            skip = 0;
        if (((g_GameInfo.flags & GAMEF_ALL_CUTSCENES) || (g_GameInfo.flags & GAMEF_DEMO)) && skip)
            g_GameInfo.flags |= GAMEF_CUTSCENE_ABORT;
        skip = (skip || g_CsEndAsked) ? 1 : 0;

        if ((u32)g_CsFrame >= g_CsScript->numFrames - 10 || skip) {
            if (!Cutscene_FadeIsActive()) {
                u8 medal = g_MedalCutscene;
                Cutscene_FadeBegin(g_CsFadePool, &view, (f32)(medal ? 6 : 0x10));
                sndVolume(0, medal ? 0x546 : 0x12c, 0xfd);
                sndVolume(0, 0x12c, 0xfe);
            }
        }
        hal_IsRenderReady();
        cam = (s8)Cutscene_ProcessEvent(g_CsScript, g_CsFrame, (u8)cam, *(u32*)&t, 0);
        g_CsLastInst = Cutscene_CreateInstance(&view, g_CsScript, (u8)cam, g_CsMatrix, t);
#ifdef RE_VR
        // The opening is on the screen until the game's logo is gone (Cutscene_SetFovA), then it grows around the player.
        static f32 grown;
        if (level == LEVEL_TEST && (u8)type == 2) {
            grown = g_CsFrame < 0x5f ? 0.0f : grown + dt / 4.0f;
            vr_Grow(grown);
            // The Factor 5 logo and the guns on it wait below the LucasArts logo until the camera turns to them.
            vr_Veil(g_CsFrame < 0x2d8 ? 0.0f : (g_CsFrame - 0x2d8) * 0.1f,
                    fminf(fmaxf((g_CsFrame - 0x2e9) / 30.0f, 0.0f), 1.0f));   // the ground goes with the white (Cutscene_SetFovA)
            for (u32 i = 0; g_CsFrame < 0x307 && i < g_CsScript->numObjects; i++)
                if ((g_CsScript->objects[i].flags & CSOBJ_MODEL) &&
                    (!crt_strcmp(g_CsScript->objects[i].model, "factor") || !Cutscene_BytesDiffer(g_CsScript->objects[i].model, "i_gtu_hi", 8)))
                    modern_Veil(cut_objs[i].Instance);
        }
        if (level != LEVEL_TEST || (u8)type != 2 || g_CsFrame >= 0x5f)
            vr_Scene(&view, g_CsShowYWing ? VR_SCENE_COCKPIT : VR_SCENE_FILM);
        if (vr_Seeing())
            hal_MtxInverse(g_CsMatrix, &view.matrix);
#endif
        Cutscene_InitNodeMatrices(&view, g_CsMatrix);
        Cutscene_UpdateTracks(&view, g_CsScript, t, dt);
        Cutscene_UpdateWingRot(t);
        Cutscene_UpdateMissiles(&view, dt);
        Cutscene_ComputeBounds(g_CsScript);
        f32 msgDt = dt;
        static const u8 lists[7] = { OBJLIST_ENEMY_BUILDING, OBJLIST_FRIEND_BUILDING, OBJLIST_MISC, OBJLIST_SHOTS_A, OBJLIST_SHOTS_B, OBJLIST_ENEMY_GROUND, OBJLIST_LIGHTS };
        for (int n = 0; n < 7; n++)
            msg_SendToList(g_ObjListIds[lists[n]], MSG_UPDATE, &msgDt);
        Water_Update(dt);
        TexAnim_Tick(dt);
        World_UpdateTexAnims(dt);
        if ((u8)type == 2) {
            if (level == LEVEL_CORELLIA)
                Cutscene_SetFovB((u32)g_CsFrame);
            else if (level == LEVEL_TEST)
                speed = Cutscene_SetFovA((u32)g_CsFrame);
        }
        L3d_UpdateTriggersAt(g_CsLastInst);
        Cutscene_SendDrawMessages(&view);
        Speech_Update(dt);
        Subtitles_Update(dt);
        Cutscene_UpdateSound3D(g_CsScript, (HalMatrix*)g_CsMatrix, dt);
        hal_BeginFrame();
        Cutscene_RenderView(&view, (s8)(u8)level);
        vr_SceneEnd(&view);
        hal_TerminateFrameDL();
        hal_EndFrame();
        Debug_ScreenshotKey();
    }

    hal_BackendEndScene();
    Cutscene_FadeEnd(g_CsFadePool);
    Audio_Shutdown();
    Cutscene_NoOp2();
    Cutscene_ShutdownWorld();
    Cutscene_ReleaseResources();
    if ((u8)type == 2 || (g_GameInfo.flags & GAMEF_DEMO)) {
        g_GameInfo.volume[0] = savedMaster;
        g_GameInfo.volume[1] = savedMusic;
        g_GameInfo.volume[2] = savedSpeech;
        Settings_ApplyAudio();
        g_GameInfo.flags &= ~GAMEF_HIGH_RES;
        if (wasEnhanced)
            g_GameInfo.flags |= GAMEF_HIGH_RES;
    }
    g_InFrontend = 0;
    l3d_HideType32 = 0;
    g_MedalCutscene = 0;
    if ((u8)type == 2 && level == LEVEL_TEST)
        Settings_SetSeenBit(0);
    if (!(g_GameInfo.flags & GAMEF_DEMO) && (u8)type != 2)
        Settings_SetSeenBit((u8)(level + ((u8)type ? 0x16 : 6)));
    SongMgr_Stub1();
}
RE_HOOK(0x00429778, Cutscene_Play);
