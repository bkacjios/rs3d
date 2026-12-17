// frontend/cutscene.c: the in-engine cutscene player. Only the small helpers are ported so far
// (its own copy of the fade layer, world/resource teardown); Cutscene_Play (00429778) and the
// scene builders are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\cutscene.c.
#include "frontend/common.h"
#include "craft/slave1.h"
#include <string.h>
#include <stdio.h>

#define g_CutsceneFadeCount RE_GLOBAL(0x006477A8, s8)        // fade layers created so far (names the materials)
#define g_CutsceneFadeRate  RE_GLOBAL(0x006467A8, f32)       // alpha units per second
#define g_CutsceneFadeFull  RE_GLOBAL(0x006477B0, u8)        // frames spent at full alpha
#define g_CutsceneFade      RE_GLOBAL(0x006477AC, Backdrop*) // running fade, NULL when idle
#define g_CutsceneFadeName  RE_ARRAY(0x005EE7FC, char)       // "P____": texture name (byte 1 patched)
#define g_CutsceneMatName   RE_ARRAY(0x005EE7EC, char)       // "P____": material name template
#define g_LevelResGroup     RE_GLOBAL(0x007051F0, s32)

RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x004D8A11, void, __cdecl, World_Shutdown, (void));
RE_FUNC(0x0048CE2C, void, __cdecl, TextRes_Free, (void));
RE_FUNC(0x00586D40, u8, __stdcall, gsys_UnregisterResource, (s32 group));

#define CS_ASSERT(cond, text, line) FE_ASSERT(cond, text, "cutscene.c", line)

// 0042a0a8: returns a stored word (unused, first of two stubs)
u32 __cdecl Cutscene_NoOp(void)
{
    return RE_GLOBAL(0x00647624, u32);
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
    hal_MemCopy((void*)RE_ADDR(0x005F8898), (const void*)RE_ADDR(0x006474E8), 0x4c);
}
RE_HOOK(0x0042DDF2, Cutscene_ReleaseResources);

// 0043266f
FontLayer* __cdecl Cutscene_GetBackdropLayer(Backdrop* b)
{
    return b->layer;
}
RE_HOOK(0x0043266F, Cutscene_GetBackdropLayer);

// 00432753: copy of Fade_CreateLayer for the cutscene. Differences: RGBA16 material (4 "mips"
// worth of data, no size assert), tile counts rounded up, allocations tagged 0x100.
Backdrop* __cdecl Cutscene_CreateFadeLayer(s16 xsize, s16 ysize)
{
    HalMaterial mat = {};
    mat.flags = 1;
    mat.scaleU = 1.0f;
    mat.scaleV = 1.0f;
    memcpy(mat.name, g_CutsceneMatName, 6);
    HalTexInfo tex = {};
    tex.name = g_CutsceneFadeName;
    tex.mipCount = 1;
    tex.flags = HALTEX_RGBA16;

    CS_ASSERT((xsize & 63) == 0 && (ysize & 15) == 0, "(xsize&63) == ZERO && (ysize&15)==ZERO", 0x11cd);
    Backdrop* b = (Backdrop*)gsys_malloc(0x38, 0x100);
    CS_ASSERT(b != NULL, "b", 0x11d1);
    memset(b, 0, 0x38);
    b->tileW = 0x40;
    b->tileH = 0x10;
    b->mipCount = 4;
    b->numTiles = (u32)((s32)xsize + b->tileW - 1) / b->tileW;
    b->numTiles *= (u32)((s32)ysize + b->tileH - 1) / b->tileH;
    b->tileMaterials = (u16*)gsys_malloc(b->numTiles * 2, 0x100);
    CS_ASSERT(b->tileMaterials != NULL, "b->MaterialIDs", 0x11da);
    FontLayer* l = (FontLayer*)gsys_malloc(0x30, 0x100);
    b->layer = l;
    CS_ASSERT(l != NULL, "l", 0x11de);
    memset(l, 0, 0x30);
    l->materials = (u16*)gsys_malloc(b->numTiles * 2, 0x100);
    CS_ASSERT(l->materials != NULL, "l->map", 0x11e1);

    s32 blockSize = ((s32)b->tileW * (s32)b->tileH * (s32)b->mipCount) / 2;
    tex.width = b->tileW;
    tex.height = b->tileH;
    tex.mip[0] = (u8*)gsys_malloc((u32)blockSize, 0x100);
    CS_ASSERT(tex.mip[0] != NULL, "tex_info.data[0]", 0x11e8);
    memset(tex.mip[0], 0xff, (u32)blockSize);

    g_CutsceneFadeName[1] = (char)(g_CutsceneFadeCount + 0x41);
    mat.name[1] = (char)(g_CutsceneFadeCount + 0x41);
    b->tileMaterials[0] = (u16)hal_MaterialCreateAuto(&mat, &tex, 1);
    l->materials[0] = b->tileMaterials[0];
    CS_ASSERT(b->tileMaterials[0] != 0xffff, "b->MaterialIDs[0] != HAL_MATERR", 0x11ed);
    gsys_free(tex.mip[0]);

    l->numChars = (u16)(xsize / b->tileW);
    l->unk_0a = (u16)(ysize / b->tileH);
    l->scaleY = 1.0f;
    l->scaleX = 1.0f;
    for (u32 i = 1; i < b->numTiles; i++) {
        l->materials[i] = l->materials[0];
        b->tileMaterials[i] = 0xffff;
    }
    b->index = (u8)g_CutsceneFadeCount;
    g_CutsceneFadeCount++;
    return b;
}
RE_HOOK(0x00432753, Cutscene_CreateFadeLayer);

// 0043267a: start a fade to black over the screen (screen+0x10/+0x14 = width/height)
__attribute__((noipa)) void __cdecl Cutscene_FadeBegin(LayerPool* pool, const s32* screen, f32 speed)
{
    if (g_CutsceneFade)
        return;
    g_CutsceneFadeFull = 0;
    g_CutsceneFadeRate = speed * 30.0f;
    g_CutsceneFade = Cutscene_CreateFadeLayer(0x40, 0x10);
    FontLayer* l = Cutscene_GetBackdropLayer(g_CutsceneFade);
    l->scaleX = (f32)screen[4] / 64.0f;
    l->scaleY = (f32)screen[5] / 16.0f;
    l->x = -((f32)screen[4] / 2.0f);
    l->y = -((f32)screen[5] / 2.0f);
    l->unk_20 = 0xc2c80000;                 // -100.0f
    l->flags |= 0x2400003;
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
__attribute__((noipa)) u8 __cdecl Cutscene_FadeUpdate(u32 unused0, u32 unused1, f32 dt)
{
    if (!g_CutsceneFade)
        return 0;
    FontLayer* l = g_CutsceneFade->layer;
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
    LayerPool_Remove(pool, g_CutsceneFade->layer);
    g_CutsceneFade = NULL;
}
RE_HOOK(0x00432BDD, Cutscene_FadeEnd);

// 00432c0a
__attribute__((noipa)) f32 __cdecl Cutscene_GetFadeProgress(void)
{
    if (!g_CutsceneFade)
        return 1.0f;
    return 1.0f - (f32)g_CutsceneFade->layer->rgba[3] / 255.0f;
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
    while ((id = List_First(RE_ARRAY(0x007071A0, u16)[list], iter)) != 0xffff)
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

// 0042e6a9: clear the 16 effect slots (0x14 bytes each at 006465b0: dword +0, byte +0x12)
__attribute__((noipa)) void __cdecl Cutscene_ClearSlots(void)
{
    for (u16 i = 0; i < 0x10; i++) {
        *(u8*)(RE_ADDR(0x006465C2) + (u32)i * 0x14) = 0;
        *(u32*)(RE_ADDR(0x006465B0) + (u32)i * 0x14) = 0;
    }
    Cutscene_StartWingRot();
}
RE_HOOK(0x0042E6A9, Cutscene_ClearSlots);

// A cutscene scene-graph node (partial): intrusive sibling list {next, prev}, parent, first child
typedef struct CsNode {
    struct CsNode* next;
    struct CsNode* prev;
    struct CsNode* parent;
    struct CsNode* firstChild;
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
u16 __cdecl Cutscene_FindKeyframe(const f32* track, f32* out, f32 t)
{
    u16 i = 0;
    while (track[i * 3 + 2] <= t)
        i++;
    if (i != 0)
        i--;
    *out = (t - track[i * 3 + 2]) * track[i * 3 + 1] + track[i * 3];
    return i;
}
RE_HOOK(0x0042B12F, Cutscene_FindKeyframe);

// 0042d55f: group number of an object id from the 0x5e entry {id, group} table at 005ece10
__attribute__((noipa)) s16 __cdecl Cutscene_FindGroup(u32 id)
{
    s16 group = -1;
    const u16* table = (const u16*)RE_ADDR(0x005ECE10);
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
        u8* slot = (u8*)RE_ADDR(0x006465B0) + (u32)i * 0x14;
        if (slot[0x12] == 0) {
            *(u16*)(slot + 0x10) = id;
            slot[0x12] = 1;
            *(u32*)(slot + 8) = a;
            *(u32*)(slot + 0xc) = b;
            *(f32*)(slot + 4) = t - 180.0f;
            return;
        }
    }
}
RE_HOOK(0x0042E702, Cutscene_AllocSlot);

// 0042ecbb: look through a model's node table (records: 7 byte name, count at +7, then count
// 0x24 byte entries) for a node called `name` (at most 6 chars) and report flag < count
__attribute__((noipa)) u8 __cdecl Cutscene_FindNode(void** model, const char* name, s32 flag)
{
    const char* rec = *(const char**)((u8*)*model + 0x30);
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
    if (level == 3 && type == 2)
        ok = true;
    if (level == 0x13 && type == 2)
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
    u16 id = List_First(RE_ARRAY(0x007071A0, u16)[list], iter);
    while (id != 0xffff) {
        u8* obj = (u8*)Obj_Get(id);
        if (obj) {
            char** inst = *(char***)(obj + 0xc);
            if (inst && strcmp(name, *inst) == 0) {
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

// 0042ff4b: store a 0x30 byte missile record in the first free (word at +0 == 0) of 64 slots
__attribute__((noipa)) void __cdecl Cutscene_FindFreeMissile(const void* m)
{
    for (u32 i = 0; i < 0x40; i++) {
        u8* slot = (u8*)RE_ADDR(0x006468B8) + i * 0x30;
        if (*(u16*)slot == 0) {
            hal_MemCopy(slot, m, 0x30);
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
    RE_GLOBAL(0x00646824, void*) = NULL;
    if ((level == 4 && type == 1) || (level == 7 && type == 0)) {
        Model_LoadPackage("frontend/cut_ywng/cut_ywng", NULL, 1, 0x10000);
        RE_GLOBAL(0x00646824, void*) = Model_CreateInst("cut_ywng");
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
    u8* inst = RE_GLOBAL(0x00646824, u8*);
    if (!inst)
        return;
    HalMatrix* m = (HalMatrix*)(inst + 0x28);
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

// 00431201: free the object list held in slot `idx` (0x13c bytes per slot, list id at +0xb8
// of the table at 00647630) together with its first emitter
__attribute__((noipa)) void __cdecl Cutscene_SendListMessage(u32 idx)
{
    u8* slot = RE_GLOBAL(0x00647630, u8*) + (idx & 0xff) * 0x13c;
    u16 list = *(u16*)(slot + 0xb8);
    if (list != 0xffff) {
        u16 id = Ref_GetId(*(u16*)(slot + 0xb8));
        if (id != 0xffff)
            Particle_DestroyEmitter(id);
        List_Free(list);
        *(u16*)(slot + 0xb8) = 0xffff;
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

// 0042ff1a: free all 64 missile slots (word at +0 of each 0x30 byte record)
__attribute__((noipa)) void __cdecl Cutscene_ClearMissiles(void)
{
    for (u32 i = 0; i < 0x40; i++)
        *(u32*)((u8*)RE_ADDR(0x006468B8) + i * 0x30) = 0;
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
    RE_GLOBAL(0x00704FE4, u32)++;
    f32 rem = (f32)crt_fmod((double)t, (double)timing.unk_1c);
    if (rem > 0.0f) {
        if ((double)rem / (double)timing.unk_1c < 0.5)
            t = (f32)((double)t - (double)rem);
        else
            t = (f32)(((double)t + (double)timing.unk_1c) - (double)rem);
    }
    if (t <= 0.0f)
        t = 0x1.1111122p-6f;
    return t;
}
RE_HOOK(0x00431C20, Cutscene_GetFrameTime);

// 00431cbb: same walk as Frontend_ProjectPoint with the cutscene's own scratch tables
void Model_ProjectLighting(u8* a, HalMatrix* m, f32* p, f32 scale, u16* cache, HalVec3* norms);   // title.c
void __cdecl Cutscene_ProjectPoint(s32 a, HalMatrix* m, f32* p, f32 scale)
{
    Model_ProjectLighting((u8*)a, m, p, scale, (u16*)RE_ADDR(0x00646718), (HalVec3*)RE_ADDR(0x006462A0));
}
RE_HOOK(0x00431CBB, Cutscene_ProjectPoint);

// ---------------------------------------------------------------------------------------------
// Round 9: more of the cutscene player

RE_FUNC(0x0046D80A, s32, __cdecl, msg_SendToList, (u16 list, s16 msg, void* data));
RE_FUNC(0x00568950, void, __fastcall, hal_MtxTransformPoint, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x004734B1, void, __cdecl, Particle_SetEmitterPos, (s16 id, f32* pos));
#define g_CsObjLists RE_ARRAY(0x007071A0, u16)
#define g_CsWorldNodeId RE_GLOBAL(0x00704260, s32)
#define g_CsSlots RE_GLOBAL(0x00647630, u8*)         // 0x13c byte per-craft slots

// 0042a891: send the draw message (4, args at 006467b0) to lists 3,4,6,8,10,7 and the world node,
// then push the static node at 006475d0 on the front of the view's node list *view.
__attribute__((noipa)) void __cdecl Cutscene_SendDrawMessages(u32* view)
{
    void* args = (void*)RE_ADDR(0x006467B0);
    msg_SendToList(g_CsObjLists[3], 4, args);
    msg_SendToList(g_CsObjLists[4], 4, args);
    msg_SendToList(g_CsObjLists[6], 4, args);
    msg_SendToList(g_CsObjLists[8], 4, args);
    msg_SendToList(g_CsObjLists[10], 4, args);
    msg_SendToList(g_CsObjLists[7], 4, args);
    msg_SendToList((u16)g_CsWorldNodeId, 4, args);
    u32* node = (u32*)RE_ADDR(0x006475D0);
    node[0] = *view;
    if (node[0] != 0)
        ((u32*)node[0])[1] = (u32)node;
    node[1] = 0;
    *view = (u32)node;
}
RE_HOOK(0x0042A891, Cutscene_SendDrawMessages);

// 0042db0a: bubble sort of the script's extra-object records (0x18 bytes at script+0x58, count
// at +0x4e) into descending order of the dword at +4. Equal keys keep their place.
void __cdecl Cutscene_UpdateExtraObjects(u8* script)
{
    u16 count = *(u16*)(script + 0x4e);
    if (count <= 1)
        return;
    for (u16 i = 0; i < *(u16*)(script + 0x4e); i++) {
        for (u16 j = (u16)(i + 1); j < *(u16*)(script + 0x4e); j++) {
            u8* a = script + 0x58 + (u32)i * 0x18;
            u8* b = script + 0x58 + (u32)j * 0x18;
            if (*(u32*)(a + 4) > *(u32*)(b + 4)) {
                u8 tmp[0x18];
                hal_MemCopy(tmp, a, 0x18);
                hal_MemCopy(a, b, 0x18);
                hal_MemCopy(b, tmp, 0x18);
            }
        }
    }
}
RE_HOOK(0x0042DB0A, Cutscene_UpdateExtraObjects);

// 0043110f: for each of the obj's (+0x4a) craft slots with a list: move the list's first emitter
// to (0, -0.1, -0.4) in the slot's matrix (+0x88); if the list has no emitter left, free the list.
__attribute__((noipa)) void __cdecl Cutscene_ComputeBounds(u8* obj)
{
    for (u32 i = 0; i < *(u16*)(obj + 0x4a); i++) {
        u16 list = *(u16*)(g_CsSlots + i * 0x13c + 0xb8);
        if (list == 0xffff)
            continue;
        u16 emitter = Ref_GetId(list);
        if (emitter != 0xffff) {
            HalVec3 local = {0.0f, -0.1f, -0.4f};
            HalVec3 world;
            hal_MtxTransformPoint((HalMatrix*)(g_CsSlots + i * 0x13c + 0x88), &local, &world);
            Particle_SetEmitterPos((s16)emitter, (f32*)&world);
        } else {
            List_Free(list);
            *(u16*)(g_CsSlots + i * 0x13c + 0xb8) = 0xffff;
        }
    }
}
RE_HOOK(0x0043110F, Cutscene_ComputeBounds);

RE_FUNC(0x00568550, void, __thiscall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x005685F0, void, __thiscall, hal_MtxPreScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00471C50, void*, __cdecl, Model_FindNode, (void* inst, const char* name, void** outInfo));
f32 __cdecl Math_SmoothStep(f32 t);   // math_utility.c
#define g_CsScript RE_GLOBAL(0x006475C0, u8*)       // running script: +0x4e record count, records at +0x58 (0x18 bytes)

// 0042eabf: pose the two wing nodes of a craft model. For i = 0 (node a) and 1 (node b): reset the
// node matrix (+0x1c), then apply the node info record: flags +0x4c bit0 = translate by -(+0x50),
// bit1 = scale (+0x5c), bit2 = quaternion (+0x68); rotate about Z by +angle (a) / -angle (b); bit3 =
// extra offset (+0x78) which is added to the bit0 translation or applied alone.
void __cdecl Cutscene_ApplyTransform(u8* nodeA, u8* nodeB, u8* infoA, u8* infoB, f32 angle)
{
    if (!nodeA || !nodeB)
        return;
    for (u16 i = 0; i < 2; i++) {
        HalMatrix* m = (HalMatrix*)((i == 0 ? nodeA : nodeB) + 0x1c);
        u8* info = i == 0 ? infoA : infoB;
        u32 flags;
        hal_MtxIdentity(m);
        flags = *(u32*)(info + 0x4c);
        if (flags & 1)
            hal_MtxAddTranslation(m, -*(f32*)(info + 0x50), -*(f32*)(info + 0x54), -*(f32*)(info + 0x58));
        if (*(u32*)(info + 0x4c) & 2)
            hal_MtxPreScale(m, *(f32*)(info + 0x5c), *(f32*)(info + 0x60), *(f32*)(info + 0x64));
        if (*(u32*)(info + 0x4c) & 4)
            hal_MtxMulQuat(m, (HalQuat*)(info + 0x68));
        f32 a = i == 0 ? angle : -angle;
        hal_MtxRotateZ(m, a);
        if ((*(u32*)(info + 0x4c) & 8) && (*(u32*)(info + 0x4c) & 1)) {
            hal_MtxAddTranslation(m, *(f32*)(info + 0x78) + *(f32*)(info + 0x50),
                                  *(f32*)(info + 0x7c) + *(f32*)(info + 0x54),
                                  *(f32*)(info + 0x80) + *(f32*)(info + 0x58));
        } else if (*(u32*)(info + 0x4c) & 8) {
            hal_MtxAddTranslation(m, *(f32*)(info + 0x78), *(f32*)(info + 0x7c), *(f32*)(info + 0x80));
        } else if (*(u32*)(info + 0x4c) & 1) {
            hal_MtxAddTranslation(m, *(f32*)(info + 0x50), *(f32*)(info + 0x54), *(f32*)(info + 0x58));
        }
    }
}
RE_HOOK(0x0042EABF, Cutscene_ApplyTransform);

// Craft types whose model has "wngrot_a/b" nodes: 2, 0xf, 0x10
static bool Cutscene_HasWingRot(u8 type)
{
    return type == 2 || (type > 0xe && type <= 0x10);
}

// 0042e792: for every script record of kind 0xb with +4 == 0 and +0x10 == 0 whose craft (u16 at
// +0x60, slot table 0x13c bytes per entry, type byte at +2) has wing nodes: pose them at the
// record's angle (u32 at +0x64).
void __cdecl Cutscene_StartWingRot(void)
{
    for (u16 i = 0; i < *(u16*)(g_CsScript + 0x4e); i++) {
        u8* rec = g_CsScript + 0x58 + (u32)i * 0x18;
        if (*(u32*)rec != 0xb || *(u32*)(rec + 4) != 0 || *(u32*)(rec + 0x10) != 0)
            continue;
        u16 craft = *(u16*)(rec + 8);
        u8 type = g_CsSlots[(u32)craft * 0x13c + 2];
        if (!Cutscene_HasWingRot(type))
            continue;
        f32 angle = (f32)*(u32*)(rec + 0xc);
        void* infoA;
        void* infoB;
        void* nodeA = Model_FindNode(*(void**)(g_CsSlots + (u32)craft * 0x13c + 0x50), "wngrot_a", &infoA);
        void* nodeB = Model_FindNode(*(void**)(g_CsSlots + (u32)craft * 0x13c + 0x50), "wngrot_b", &infoB);
        Cutscene_ApplyTransform(nodeA, nodeB, infoA, infoB, angle);
    }
}
RE_HOOK(0x0042E792, Cutscene_StartWingRot);

// 0042e915: advance the 16 wing-rotation slots (0x14 bytes at 006465b0: +0 from, +4 to, +8 start
// time, +0xc end time, +0x10 craft, +0x12 active). Angle = smoothstep(clamped progress) between
// from and to; at progress > 1 the slot ends with from = to.
__attribute__((noipa)) void __cdecl Cutscene_UpdateWingRot(f32 dt)
{
    for (u16 i = 0; i < 0x10; i++) {
        u8* s = (u8*)RE_ADDR(0x006465B0) + (u32)i * 0x14;
        if (s[0x12] == 0)
            continue;
        u8 type = g_CsSlots[(u32)*(u16*)(s + 0x10) * 0x13c + 2];
        double kd = ((double)dt - (double)*(f32*)(s + 8)) / ((double)*(f32*)(s + 0xc) - (double)*(f32*)(s + 8));
        f32 k = (f32)kd;
        if (kd > 1.0) {   // the original compares the unrounded x87 value here
            k = 1.0f;
            s[0x12] = 0;
            *(f32*)s = *(f32*)(s + 4);
        } else if (k < 0.0f) {
            k = 0.0f;
        }
        k = Math_SmoothStep(k);
        if (!Cutscene_HasWingRot(type)) {
            s[0x12] = 0;
            continue;
        }
        f32 angle = (f32)(((double)*(f32*)(s + 4) - (double)*(f32*)s) * (double)k + (double)*(f32*)s);
        void* infoA;
        void* infoB;
        void* nodeA = Model_FindNode(*(void**)(g_CsSlots + (u32)*(u16*)(s + 0x10) * 0x13c + 0x50), "wngrot_a", &infoA);
        void* nodeB = Model_FindNode(*(void**)(g_CsSlots + (u32)*(u16*)(s + 0x10) * 0x13c + 0x50), "wngrot_b", &infoB);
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
// (+0x10/+0x14 w/h, +0x18/+0x1c centre, +0x20/+0x24/+0x28 view constants) and create two layer pools.
__attribute__((noipa)) void __cdecl Cutscene_InitDisplay(s32* out, s8 type)
{
    u8* app = (u8*)RE_ADDR(0x005F8898);
    hal_MemCopy((void*)RE_ADDR(0x006474E8), app, 0x4c);
    RE_GLOBAL(0x00647750, u16) = 0x280;
    RE_GLOBAL(0x00646250, u16) = 0x154;
    RE_GLOBAL(0x00646298, u16) = (u16)(s32)((double)(s32)*(s16*)(app + 0x14) * (double)70.0f / (double)480.0f);
    if ((u8)type == 0x13)
        RE_GLOBAL(0x00646298, u16) = 0;
    RE_GLOBAL(0x00647750, u16) = *(u16*)(app + 0x12);
    RE_GLOBAL(0x00646250, u16) = (u16)(*(s16*)(app + 0x14) - RE_GLOBAL(0x00646298, u16) * 2);
    RE_GLOBAL(0x006475C4, u16) = (u16)(RE_GLOBAL(0x00646250, u16) + RE_GLOBAL(0x00646298, u16) * 2);
    *(u16*)(app + 0x12) = RE_GLOBAL(0x00647750, u16);
    *(u16*)(app + 0x14) = RE_GLOBAL(0x00646250, u16);
    *(u16*)(app + 0x34) = RE_GLOBAL(0x00646298, u16);
    *(u16*)(app + 0x36) = RE_GLOBAL(0x00646298, u16);
    app[0x20] = 0x12;
    app[0x21] = 0x10;
    app[0x22] = 6;
    gsys_ChangeMode(app + 0x10, app + 0x2c, app + 0x1c);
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
    out[1] = 0;
    out[2] = 0;
    out[3] = 0;
    out[4] = RE_GLOBAL(0x00647750, u16);
    out[5] = RE_GLOBAL(0x00646250, u16);
    out[6] = RE_GLOBAL(0x00647750, u16) >> 1;
    out[7] = RE_GLOBAL(0x00646250, u16) >> 1;
    *(u32*)&out[8] = 0x42820000;     // 65.0f
    *(u32*)&out[9] = 0x3df00000;     // 0.1171875f
    *(u32*)&out[10] = 0x42bb8000;    // 93.75f
    hal_SetDefaultRenderMode(1);
    RE_GLOBAL(0x0064623C, LayerPool*) = LayerPool_Create(4);
    RE_GLOBAL(0x00647644, LayerPool*) = LayerPool_Create(4);
}
RE_HOOK(0x0042DBF1, Cutscene_InitDisplay);

RE_FUNC(0x0046F44C, void, __cdecl, Frame_FromMatrix, (void* out, HalMatrix* m));
RE_FUNC(0x005685B0, void, __thiscall, hal_MtxSetTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x00568790, void, __fastcall, hal_MtxRotateY, (HalMatrix* m, f32 deg));
RE_FUNC(0x0056E960, u8, __thiscall, hal_ClearObjectViewFlags, (void* obj));
RE_FUNC(0x005682E0, void, __fastcall, hal_MtxMul, (HalMatrix* a, HalMatrix* b, HalMatrix* out));

// 0042a728: build the static draw-message block at 006467b0 (view list head `out`, four list heads
// at 00646798.., the node at 006475d0 and the dummy object at 00647760 with a 512.0 radius) and
// the view matrix translation from the frame of `m`.
__attribute__((noipa)) void __cdecl Cutscene_InitNodeMatrices(u32* out, HalMatrix* m)
{
    *out = 0;
    for (u8 i = 0; i < 4; i++)
        ((u32*)RE_ADDR(0x00646798))[i] = 0;
    u32* blk = (u32*)RE_ADDR(0x006467B0);
    blk[0] = (u32)out;
    blk[1] = RE_ADDR(0x00646798);
    blk[2] = RE_ADDR(0x0064679C);
    blk[3] = RE_ADDR(0x006467A0);
    blk[4] = RE_ADDR(0x006467A4);
    blk[5] = RE_ADDR(0x006465A8);
    *(u32*)RE_ADDR(0x006467F8) = RE_ADDR(0x00647760);
    *(u32*)RE_ADDR(0x006465A8) = 0;
    *(u32*)RE_ADDR(0x006465AC) = RE_ADDR(0x006466F0);
    Frame_FromMatrix((void*)RE_ADDR(0x006467C8), m);
    *(u32*)RE_ADDR(0x006475DC) = 0;
    *(u32*)RE_ADDR(0x006475D8) = *(u32*)RE_ADDR(0x006475DC);
    *(u32*)RE_ADDR(0x006475D4) = *(u32*)RE_ADDR(0x006475D8);
    *(u32*)RE_ADDR(0x006475D0) = *(u32*)RE_ADDR(0x006475D4);
    *(u32*)RE_ADDR(0x006475E4) = 0;
    *(u32*)RE_ADDR(0x006475E0) = RE_ADDR(0x00647760);
    hal_MtxSetTranslation((HalMatrix*)RE_ADDR(0x006475EC), *(f32*)RE_ADDR(0x006467C8), *(f32*)RE_ADDR(0x006467CC), *(f32*)RE_ADDR(0x006467D0));
    *(u32*)RE_ADDR(0x00647768) = 0;
    *(u32*)RE_ADDR(0x00647764) = *(u32*)RE_ADDR(0x00647768);
    *(u32*)RE_ADDR(0x00647760) = *(u32*)RE_ADDR(0x00647764);
    *(u32*)RE_ADDR(0x0064776C) = 0x49000000;    // 524288.0f
    *(u32*)RE_ADDR(0x00647770) = 0;
    *(u32*)RE_ADDR(0x00647778) = 0;
    *(u32*)RE_ADDR(0x00647774) = *(u32*)RE_ADDR(0x00647778);
    *(u32*)RE_ADDR(0x00647780) = 0;
    hal_ClearObjectViewFlags((void*)RE_ADDR(0x00647760));
}
RE_HOOK(0x0042A728, Cutscene_InitNodeMatrices);

// 00430780: three 32 entry 4 byte colour ramps for the fire effect (pointers at 00646800): odd
// entries fade with 0xff - 7j (table 0 all channels, 1 byte 1 only, 2 byte 0 plus a third of it in
// byte 1); even entries are zero except table 2 ({0x50, 0x50, 0xc8, 0xc8}).
void __cdecl Cutscene_InitFire(void)
{
    u8** tables = (u8**)RE_ADDR(0x00646800);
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

// 0042d8d6: per craft slot (count at script+0x4a; flag 0x80 of the byte at script+i*0x4c+0x13f7):
// without the flag zero the +0x70 vector and reset the +0x88 matrix. With it compose the matrix
// from the model's node chain (inst+0x50 -> +0xc, next at +8, node matrix at +0x1c, at most 8 deep)
// and copy the resulting translation (+0xac..) to +0x70.
void __cdecl Cutscene_UpdateTimers(u8* script)
{
    for (s16 i = 0; i < *(u16*)(script + 0x4a); i++) {
        u8* slot = g_CsSlots + (s32)i * 0x13c;
        if (!(script[(s32)i * 0x4c + 0x13f7] & 0x80)) {
            *(u32*)(slot + 0x70) = 0;
            *(u32*)(slot + 0x74) = 0;
            *(u32*)(slot + 0x78) = 0;
            hal_MtxIdentity((HalMatrix*)(slot + 0x88));
            continue;
        }
        HalMatrix* mats[9];
        s16 n = 0;
        u8* node = *(u8**)(slot + 0x50) + 0xc;
        for (;;) {
            mats[n] = (HalMatrix*)(node + 0x1c);
            if (*(u32*)(node + 8) == 0)
                break;
            node = *(u8**)(node + 8);
            n++;
            CS_ASSERT(n < 8, "i < 8", 0x9e0);
            if (n >= 9)
                break;
        }
        hal_MtxIdentity((HalMatrix*)(g_CsSlots + (s32)i * 0x13c + 0x88));
        for (s16 k = n; k >= 0; k--) {
            u8 tmp[0x30];
            memcpy(tmp, g_CsSlots + (s32)i * 0x13c + 0x88, 0x30);
            hal_MtxMul((HalMatrix*)tmp, mats[k], (HalMatrix*)(g_CsSlots + (s32)i * 0x13c + 0x88));
        }
        slot = g_CsSlots + (s32)i * 0x13c;
        *(u32*)(slot + 0x70) = *(u32*)(slot + 0xac);
        *(u32*)(slot + 0x74) = *(u32*)(slot + 0xb0);
        *(u32*)(slot + 0x78) = *(u32*)(slot + 0xb4);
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
void __cdecl Cutscene_PlaceObject(const f32* a, f32* out, f32 t, f32 c, s8 d)
{
    u32 n = *(u32*)(g_CsScript + 0x44);
    s32 idx = (s32)((double)n / (double)c * (double)t);
    f32 k[4];
    k[0] = (f32)((double)(idx - 1) / ((double)n / (double)c));
    k[1] = (f32)((double)idx / ((double)n / (double)c));
    k[2] = (f32)((double)(idx + 1) / ((double)n / (double)c));
    k[3] = (f32)((double)(idx + 2) / ((double)n / (double)c));
    if (k[0] < 0.0f || k[2] > 1.0f || k[3] > 1.0f ||
        !(RE_GLOBAL(0x00647628, u16) == 0 || (u8)d != 0)) {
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
    if (RE_GLOBAL(0x006475C8, u16) != 0) {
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
        if (RE_GLOBAL(0x00704220, u8) == 7 && !isTurret) {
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
        RE_GLOBAL(0x00646828, u8)++;
        if (RE_GLOBAL(0x00646828, u8) & 1)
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
RE_FUNC(0x0056DF70, u8, __fastcall, hal_SetClearRectList, (void* list));
RE_FUNC(0x0056EA90, u8, __fastcall, hal_SetBorderFlagA, (u8 on));
RE_FUNC(0x0056EAA0, u8, __fastcall, hal_SetBorderFlagB, (u8 on));
RE_FUNC(0x0056EAB0, u8, __fastcall, hal_SetBorderFlagC, (u8 on));
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (void* view));
RE_FUNC(0x0056E330, u8, __cdecl, hal_FinishView, (void));
RE_FUNC(0x0048BD5C, void, __cdecl, Subtitles_Draw, (void* view));
RE_FUNC(0x0043AA6F, FontLayer*, __cdecl, LayerPool_BuildDrawList, (LayerPool* p));

// 0042a96d: render the cutscene frame. While the pause counter (byte 006474b8) is positive: one
// black view with only the subtitles. Otherwise 1) the 3D lists (0x646798) with the border colour
// 00703f88 and the backdrop layers of pool 00647644, 2) the second list (0x64679c, or its head's
// first link when byte 00646820 is set) with no layers, 3) the original lists plus the subtitle pool
// 0064623c, and 4) the optional Y-wing model (00646824) alone with a narrow view (+0x24 = 0.1171875,
// +0x28 = 27.34375). `flag` is the cutscene type (0x13 / 10 change the border setup).
__attribute__((noipa)) void __cdecl Cutscene_RenderView(u32* v, s8 flag)
{
    if (RE_GLOBAL(0x006474B8, u8) > 0) {
        hal_SetBorderColor(0, 0, 0);
        hal_SetClearRectList(NULL);
        hal_SetBorderFlagA(1);
        v[0] = 0;
        v[2] = 0;
        v[3] = 0;
        Subtitles_Draw(v);
        hal_RenderView(v);
        RE_GLOBAL(0x006474B8, u8)--;
        return;
    }
    if ((u8)flag != 0x13) {
        if ((u8)flag == 10) {
            hal_SetBorderFlagA(0);
        } else if (RE_GLOBAL(0x006465A8, u32) == 0) {
            hal_SetBorderFlagA(0);
        } else {
            hal_SetClearRectList((void*)RE_ADDR(0x006465A8));
            hal_SetBorderFlagA(1);
        }
    } else {
        hal_SetBorderFlagA(1);
    }
    u32 savedList = v[0];
    v[0] = RE_GLOBAL(0x00646798, u32);
    v[2] = 0;
    v[3] = (u32)LayerPool_BuildDrawList(RE_GLOBAL(0x00647644, LayerPool*));
    hal_SetBorderColor(RE_GLOBAL(0x00703F88, u8), RE_GLOBAL(0x00703F89, u8), RE_GLOBAL(0x00703F8A, u8));
    hal_RenderView(v);
    hal_FinishView();
    hal_SetBorderFlagA(0);
    v[3] = 0;
    v[0] = RE_GLOBAL(0x0064679C, u32);
    if (RE_GLOBAL(0x00646820, u8))
        v[0] = *(u32*)v[0];
    hal_RenderView(v);
    hal_FinishView();
    v[0] = savedList;
    v[2] = (u32)LayerPool_BuildDrawList(RE_GLOBAL(0x0064623C, LayerPool*));
    Subtitles_Draw(v);
    hal_RenderView(v);

    u32* ywing = RE_GLOBAL(0x00646824, u32*);
    if (ywing && RE_GLOBAL(0x00647754, u8)) {
        hal_FinishView();
        hal_RenderView(v);
        u32 saveA = v[9];
        u32 saveB = v[10];
        v[9] = 0x3df00000;
        v[10] = 0x41dac000;
        hal_SetBorderFlagA(1);
        hal_SetBorderFlagC(0);
        hal_SetBorderFlagB(1);
        hal_SetClearRectList(NULL);
        v[0] = 0;
        ywing = RE_GLOBAL(0x00646824, u32*);
        ywing[3] = v[0];
        if (ywing[3] != 0)
            ((u32*)ywing[3])[1] = (u32)&ywing[3];
        ywing[4] = 0;
        v[0] = (u32)&ywing[3];
        hal_RenderView(v);
        hal_SetBorderFlagC(1);
        hal_SetBorderFlagA(0);
        v[9] = saveA;
        v[10] = saveB;
    }
}
RE_HOOK(0x0042A96D, Cutscene_RenderView);

// 004312ae: walk the script records: kind 0x15 stores its word at +8 in 006475c8 (the turret
// effects flag); with the medal-cutscene flag (0070426c) set and tier 0 kind 6/0 records turn
// into kind 7 / model 0x1b; kind 0x12 records name the craft model of slot (+8 or +0xc when
// craft == 5): the model path is copied to obj+0x13d8+slot*0x4c, craft 5 slot 0x63 stops the scan.
void __cdecl Cutscene_LoadCraftModel(u8* obj, s8 craft)
{
    static const char* const models[9] = {"pl_crafts/xwing", "pl_crafts/ywing", "pl_crafts/awing",
                                          "pl_crafts/vwing", "pl_crafts/snowspeeder", "pl_crafts/falcon",
#ifdef RE_V10
                                          "tie_inter", "pl_crafts/t16", "pl_crafts/koelsch"};
#else
                                          "tie_inter", "pl_crafts/t16", "koelsch"};
#endif
    for (u32 i = 0; i < *(u16*)(obj + 0x4e); i++) {
        u32* rec = (u32*)(obj + 0x58 + i * 0x18);
        if (rec[0] == 0x15)
            RE_GLOBAL(0x006475C8, u16) = *(u16*)&rec[2];
        if (RE_GLOBAL(0x0070426C, u8) != 0 && RE_GLOBAL(0x00647620, u8) == 0) {
            if (rec[0] == 6 && rec[2] == 0x1b)
                rec[0] = 7;
            if (rec[0] == 0) {
                rec[0] = 7;
                rec[2] = 0x1b;
            }
        }
        if (rec[0] == 0x12) {
            u32 slot = rec[2];
            if (rec[3] != 0 && (u8)craft == 5) {
                slot = rec[3];
                if (slot == 0x63)
                    return;
            }
#ifdef RE_SLAVE1
            if ((u8)craft == 8 && g_Slave1Selected) {
                crt_strcpy((char*)(obj + 0x13d8 + slot * 0x4c), SLAVE1_MODEL);
                continue;
            }
#endif
            if ((u8)craft <= 8)
                crt_strcpy((char*)(obj + 0x13d8 + slot * 0x4c), models[(u8)craft]);
        }
    }
}
RE_HOOK(0x004312AE, Cutscene_LoadCraftModel);

RE_FUNC(0x0046F820, void, __cdecl, Model_InitSystem, (void));
RE_FUNC(0x0056EA60, u8, __fastcall, hal_EnableFog, (u8 on));
RE_FUNC(0x004D7BE6, void, __cdecl, World_Init, (u32 worldId));
RE_FUNC(0x004D8A8C, void, __cdecl, World_SetDetail, (f32 a, f32 b));
RE_FUNC(0x004D8A7F, void, __cdecl, World_SetVar6507f4, (f32 v));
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
    *(u32*)RE_ADDR(0x00703F44) = 0x3f666666;
    *(u32*)RE_ADDR(0x00703DC4) = 0x40a00000;
    hal_EnableFog(1);
    World_Init(*(u16*)(RE_ADDR(0x005EDF68) + level * 2));
    World_SetDetail(16.0f, 24.0f);
    {
        u32 bits = 0x3fb4b4b5;
        World_SetVar6507f4(*(f32*)&bits);
    }
    *(u16*)RE_ADDR(0x00704260) = Obj_Create((void*)World_Handler, NULL, 4, 0x64);
    CS_ASSERT(*(u16*)RE_ADDR(0x00704260) != 0xffff, "world_node_id != NODE_NIL", 0x593);
    switch (level) {
    case 2:
        *(u32*)RE_ADDR(0x00703F44) = 0x3e99999a;
        break;
    case 3:
        if (RE_GLOBAL(0x0070426C, u8) != 0) {
            RE_GLOBAL(0x00703F88, u8) = 0;
            RE_GLOBAL(0x00703F89, u8) = 0;
            RE_GLOBAL(0x00703F8A, u8) = 0;
            RE_GLOBAL(0x006475CC, Backdrop*) = Cutscene_CreateBackdrop("big_cor", 0x40, 0x20, 0);
            LayerPool_Add(RE_GLOBAL(0x00647644, LayerPool*), Cutscene_GetBackdropLayer(RE_GLOBAL(0x006475CC, Backdrop*)), 0x14);
            Cutscene_InitFire();
        }
        break;
    case 6:
        Model_LoadPackage("imp_stuff/atst", NULL, 1, 0);
        Model_LoadPackage("imp_stuff/atat", NULL, 1, 0);
        break;
    case 0xf:
        Model_LoadPackage("imp_stuff/wrld_dvfx", NULL, 0, 0);
        break;
    case 0x13:
        World_SetVar6507f4(1.0f);
        RE_GLOBAL(0x00703F88, u8) = 0xff;
        RE_GLOBAL(0x00703F89, u8) = 0xff;
        RE_GLOBAL(0x00703F8A, u8) = 0xff;
        RE_GLOBAL(0x00646714, Backdrop*) = Cutscene_CreateBackdrop("nin_pc", 0x40, 0x20, 0);
        RE_GLOBAL(0x0064682C, Backdrop*) = Cutscene_CreateBackdrop("f5", 0x40, 0x20, 0);
        RE_GLOBAL(0x00646710, Backdrop*) = Cutscene_CreateBackdrop("factor", 0x80, 0x20, 1);
        LayerPool_Add(RE_GLOBAL(0x00647644, LayerPool*), Cutscene_GetBackdropLayer(RE_GLOBAL(0x00646714, Backdrop*)), 0x14);
        LayerPool_Add(RE_GLOBAL(0x00647644, LayerPool*), Cutscene_GetBackdropLayer(RE_GLOBAL(0x0064682C, Backdrop*)), 0x16);
        LayerPool_Add(RE_GLOBAL(0x00647644, LayerPool*), Cutscene_GetBackdropLayer(RE_GLOBAL(0x00646710, Backdrop*)), 0x14);
        *(u32*)RE_ADDR(0x00703F44) = 0x3f79999a;
        *(u32*)RE_ADDR(0x00703DC4) = 0x40a00000;
        break;
    }
    Weapons_Init();
    TexAnim_Init(0x10);
    SongMgr_ClearBoxStates();
    Particle_Init();
    Speech_Init(0, RE_GLOBAL(0x00704252, u8));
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
void __cdecl Cutscene_ResetState(u8* script)
{
    u16* idTable = (u16*)RE_ADDR(0x005ECE10);
    RE_GLOBAL(0x006465A0, u32) = 0;
    RE_GLOBAL(0x006477A4, u32) = RE_GLOBAL(0x006465A0, u32);
    u32 count = *(u16*)(script + 0x4e);
    for (u32 i = 0; i < count; i++) {
        u32* r = (u32*)(script + 0x58 + i * 0x18);
        if (r[0] == 1)
            r[2] &= 0xffff;
    }
    for (u32 i = 0; i < *(u16*)(script + 0x4e); i++) {
        u32* r = (u32*)(script + 0x58 + i * 0x18);
        if (r[0] != 1)
            continue;
        if ((r[2] & 0x10000) != 0x10000) {
            u32 snd = idTable[(r[2] & 0xffff) * 2];
            s32 group = Cutscene_FindGroup(snd);
            Audio_PushGroup(group);
            RE_GLOBAL(0x006477A4, u32)++;
            for (u32 j = i + 1; j < *(u16*)(script + 0x4e); j++) {
                u32* r2 = (u32*)(script + 0x58 + j * 0x18);
                if (r2[0] == 1 && Cutscene_FindGroup(idTable[(r2[2] & 0xffff) * 2]) == group)
                    r2[2] |= 0x10000;
            }
        }
        if ((r[2] & 0x20000) != 0x20000) {
            u32 snd = idTable[(r[2] & 0xffff) * 2];
            Audio_LoadSong(RE_GLOBAL(0x00704FF0, u32), (s32)snd);
            ((u32*)RE_ADDR(0x00646258))[RE_GLOBAL(0x006465A0, u32)] = snd;
            RE_GLOBAL(0x006465A0, u32)++;
            for (u32 j = i + 1; j < *(u16*)(script + 0x4e); j++) {
                u32* r2 = (u32*)(script + 0x58 + j * 0x18);
                if (r2[0] == 1 && (r2[2] & 0xffff) == (r[2] & 0xffff))
                    r2[2] |= 0x20000;
            }
        }
    }
    sndVolume(0x7b, 0xfa, 0xfe);
    sndVolume(0x7f, 0xfa, 0xfd);
    for (u32 i = 0; i < *(u16*)(script + 0x4e); i++) {
        u32* r = (u32*)(script + 0x58 + i * 0x18);
        if (r[0] == 1)
            r[2] &= 0xffff;
    }
}
RE_HOOK(0x0042D5F0, Cutscene_ResetState);

// 0042abe1: evaluate the cutscene camera for track set `cam` of `script` at time t: position
// (view+0x20, scratch 00647638.. scaled by 0.25 for the Y-wing model), orientation as an axis/angle
// (roll 2.5 duration tracks) turned into the matrix `m` (scaled to the letterboxed aspect), its
// inverse into view+0x2c. Positions the Y-wing prop and returns the position vector.
__attribute__((noipa)) f32* __cdecl Cutscene_CreateInstance(u8* view, u8* script, u32 cam, HalMatrix* m, f32 t)
{
    #define CAM_TRACK(off) ((const f32*)(script + 0x25ac + *(u32*)(script + (cam & 0xff) * 0x20 + (off)) * 12))
    f32* pos = (f32*)RE_ADDR(0x00647638);
    f32 angle, ax[3];
    Cutscene_PlaceObject(CAM_TRACK(0x1334), (f32*)(view + 0x20), t, 8.0f, 1);
    Cutscene_PlaceObject(CAM_TRACK(0x1318), &pos[0], t, 8.0f, 0);
    Cutscene_PlaceObject(CAM_TRACK(0x131c), &pos[1], t, 8.0f, 0);
    Cutscene_PlaceObject(CAM_TRACK(0x1320), &pos[2], t, 8.0f, 0);
    Cutscene_PlaceObject(CAM_TRACK(0x1330), &angle, t, 2.5f, 1);
    Cutscene_PlaceObject(CAM_TRACK(0x1324), &ax[0], t, 2.5f, 1);
    Cutscene_PlaceObject(CAM_TRACK(0x1328), &ax[1], t, 2.5f, 1);
    Cutscene_PlaceObject(CAM_TRACK(0x132c), &ax[2], t, 2.5f, 1);
    #undef CAM_TRACK
    pos[0] = (f32)((double)pos[0] * (double)0.25f);
    pos[1] = (f32)((double)pos[1] * (double)0.25f);
    pos[2] = (f32)((double)pos[2] * (double)0.25f);
    f32 aspect = (f32)((double)RE_GLOBAL(0x00646250, u16) / (double)RE_GLOBAL(0x006475C4, u16));
    hal_MtxSetScale(m, aspect, aspect, 1.0f);
    HalQuat q;
    hal_QuatFromAxisAngle(&q, (HalVec3*)ax, angle);
    hal_MtxMulQuat(m, &q);
    hal_MtxAddTranslation(m, pos[0], pos[1], pos[2]);
    *(u32*)RE_ADDR(0x00705004) = RE_ADDR(0x00647658);
    *(u32*)RE_ADDR(0x00647668) = *(u32*)&pos[0];
    *(u32*)RE_ADDR(0x0064766C) = *(u32*)&pos[1];
    *(u32*)RE_ADDR(0x00647670) = *(u32*)&pos[2];
    hal_MtxInverse((HalMatrix*)(view + 0x2c), m);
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
    Backdrop* b = (Backdrop*)gsys_malloc(0x38, 0x100);
    CS_ASSERT(b != NULL, "b", 0x115c);
    memset(b, 0, 0x38);
    char path[0x48];
    sprintf(path, "backdrop/%s", name);
    u8* img = (u8*)Data_Load(path);
    b->info = (BackdropInfo*)img;
    CS_ASSERT(img != NULL, "b->Image", 0x1161);
    b->flags = 0;
    b->tileW = w;
    b->tileH = h;
    b->index = (u8)g_CutsceneFadeCount;
    g_CutsceneFadeCount++;
    s32 palEntries = 0x100;
    b->mipCount = 2;
    if ((*(u16*)img & 0xf) == 0) {
        b->mipCount = 1;
        palEntries = 0x10;
    }
    if ((*(u16*)img & 0xf) == 2)
        b->mipCount = 4;
    if ((*(u16*)img & 0xf) == 3)
        b->mipCount = 8;
    u16 imgW = *(u16*)(img + 4);
    u16 imgH = *(u16*)(img + 6);
    b->numTiles = (u32)((s32)imgW + b->tileW - 1) / b->tileW;
    b->numTiles *= (u32)((s32)imgH + b->tileH - 1) / b->tileH;
    b->tileMaterials = (u16*)gsys_malloc(b->numTiles * 2, 0x100);
    CS_ASSERT(b->tileMaterials != NULL, "b->MaterialIDs", 0x1175);
    for (u32 i = 0; i < b->numTiles; i++)
        b->tileMaterials[i] = 0xffff;
    FontLayer* l = (FontLayer*)gsys_malloc(0x30, 0x100);
    b->layer = l;
    CS_ASSERT(b->layer != NULL, "b->Layer", 0x1178);
    memset(b->layer, 0, 0x30);
    b->layer->materials = (u16*)gsys_malloc(b->numTiles * 2, 0x100);
    CS_ASSERT(b->layer->materials != NULL, "b->Layer->map", 0x117b);

    char matName[8], texName[8];
    strcpy(matName, "P____");
    strcpy(texName, "Q_____");
    matName[1] = (char)(0x41 + (s8)b->index);
    texName[1] = (char)(0x41 + (s8)b->index);
    HalMaterial mat;
    HalTexInfo tex;
    memset(&mat, 0, 0x24);
    memset(&tex, 0, 0x34);
    strcpy(mat.name, matName);
    tex.name = texName;
    tex.width = b->tileW;
    tex.height = b->tileH;
    tex.mipCount = 1;
    // palette flag mask: the original's `neg; sbb; and 0x2000`
    tex.flags = (u16)(*(u16*)img | ((u8)mode ? 0x2000 : 0));
    tex.palette = img + 0xc;
    s32 tileBytes = ((s32)b->tileW * (s32)b->tileH * (s32)b->mipCount) / 2;
    tex.mip[0] = (u8*)gsys_malloc((u32)tileBytes, 0x100);
    CS_ASSERT(tex.mip[0] != NULL, "tex_info.data[0]", 0x118f);
    u8* pixels = img + 0xc + (((*(u16*)img & 0x8000) ? 1 : 0) + 3) * palEntries;
    u32 kind = *(u16*)img & 0xf;
    if (kind == 4 || kind == 5 || kind == 2 || kind == 3)
        pixels = img + 0xc;                 // no palette
    u32 tilesX = (u32)imgW / b->tileW;
    for (u32 i = 0; i < b->numTiles; i++) {
        sprintf(mat.name + 2, "%03ld", (long)i);
        sprintf(tex.name + 2, "%03ld", (long)i);
        u32 col = i % tilesX;
        u32 row = i / tilesX;
        u32 off = col * b->tileW;
        off += row * b->tileH * imgW;
        off *= b->mipCount;
        off >>= 1;
        for (u32 y = 0; y < b->tileH; y++) {
            u8* dst = tex.mip[0] + ((y * b->tileW * b->mipCount) >> 1);
            u8* src = pixels + off + ((y * imgW * b->mipCount) >> 1);
            hal_MemCopy(dst, src, (u32)(((s32)b->tileW * (s32)b->mipCount) / 2));
        }
        l->materials[i] = (u16)hal_MaterialCreateAuto(&mat, &tex, 1);
        b->tileMaterials[i] = l->materials[i];
        CS_ASSERT(b->tileMaterials[i] != 0xffff, "b->MaterialIDs[i] != HAL_MATERR", 0x11a6);
    }
    gsys_free(tex.mip[0]);
    l->numChars = (u16)((s32)imgW / b->tileW);
    l->unk_0a = (u16)((s32)imgH / b->tileH);
    l->scaleX = 1.0f;
    l->scaleY = 1.0f;
    l->rgba[0] = 0xff;
    l->rgba[1] = 0xff;
    l->rgba[2] = 0xff;
    l->rgba[3] = 0xff;
    gsys_free(b->info);
    b->info = NULL;
    return b;
}
RE_HOOK(0x00431F8F, Cutscene_CreateBackdrop);

RE_FUNC(0x00469060, void*, __cdecl, Data_LoadResourceEx, (const char* name, u16 memFlags));
RE_FUNC(0x004876F2, void, __cdecl, SfxObj_InitEffects, (void));
RE_FUNC(0x004CF997, void, __cdecl, TileCache_Nop1, (u32 arg));
RE_FUNC(0x0059E470, int, __cdecl, crt_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059ED00, u32, __cdecl, crt_strlen, (const char* s));
void __cdecl Cutscene_CreateCrafts(u8* script, s8 level, s8 pass);

// 0042a133: load the script resource "cuts/id<level>_<type name>" (type names at 005ecd08), apply
// the craft models, allocate and reset one 0x13c byte slot per craft (slot+1 = length of the model
// name without trailing digits/underscores, except "pl_crafts/t16"), then build the crafts (two passes
// around the effect init), the extra objects and the sound lists. Level 0x13 with progress bit 1 uses
// the V-wing for both ships.
__attribute__((noipa)) u8* __cdecl Cutscene_LoadScript(s8 level, u32 type)
{
    char name[0x20];
    crt_sprintf(name, "cuts/id%d_%s", (u8)level, ((const char* const*)RE_ADDR(0x005ECD08))[type & 0xff]);
    u8* script = (u8*)Data_LoadResourceEx(name, 0x100);
    Cutscene_LoadCraftModel(script, (s8)RE_GLOBAL(0x00704221, u8));
    RE_GLOBAL(0x0064775C, u16) = 0;
    if ((u8)level == 0x13 && (RE_GLOBAL(0x00704248, u32) & 2)) {
        crt_strcpy((char*)(script + 0x1d58), "pl_crafts/vwing");
        crt_strcpy((char*)(script + 0x1e3c), "pl_crafts/vwing");
    }
    g_CsSlots = (u8*)gsys_malloc((u32)*(u16*)(script + 0x4a) * 0x13c, 0x100);
    CS_ASSERT(g_CsSlots != NULL, "cut_objs", 0x50e);
    memset(g_CsSlots, 0, (u32)*(u16*)(script + 0x4a) * 0x13c);
    for (u32 i = 0; i < *(u16*)(script + 0x4a); i++) {
        u8* slot = g_CsSlots + i * 0x13c;
        slot[0] = 0;
        *(u32*)(slot + 0x68) = 0x40a00000;   // 5.0f
        *(u16*)(slot + 0xb8) = 0xffff;
        hal_MtxIdentity((HalMatrix*)(slot + 0x88));
        char* model = (char*)(script + 0x13d8 + i * 0x4c);
        s32 k = (s32)crt_strlen(model) - 1;
        slot[1] = (u8)k;
#ifdef RE_SLAVE1
        if (crt_strcmp(model, SLAVE1_MODEL) == 0)
            continue;   // like the T-16: the digit is part of the name
#endif
        if (crt_strcmp(model, "pl_crafts/t16") != 0 && model[k] >= '0' && model[k] <= '9') {
            while ((model[k] >= '0' && model[k] <= '9') || model[k] == '_')
                k--;
            g_CsSlots[i * 0x13c + 1] = (u8)k;
        }
    }
    Cutscene_UpdateExtraObjects(script);
    Cutscene_CreateCrafts(script, level, 0);
    SfxObj_InitEffects();
    Cutscene_CreateCrafts(script, level, 1);
    if ((u8)level != 10)
        TileCache_Nop1(0x5dc0);
    Cutscene_ResetState(script);
    for (u32 i = 0; i < 4; i++) {
        ((u32*)RE_ADDR(0x00646810))[i] = 0xffffffff;
        ((u32*)RE_ADDR(0x00647648))[i] = 0xffffffff;
    }
    return script;
}
RE_HOOK(0x0042A133, Cutscene_LoadScript);

RE_FUNC(0x0058AEB7, u32, __fastcall, sndUpdateListener, (void* li, HalVec3* pos, HalVec3* vel, HalVec3* fwd, HalVec3* up, u8 vol));
RE_FUNC(0x0058A620, u8, __fastcall, snd3d_SetEmitter, (void* em, HalVec3* pos, HalVec3* vel, u8 volume));
RE_FUNC(0x00568A50, f32, __fastcall, hal_VecLength, (HalVec3* v));

// 0042e358: position the sound listener at the camera (view+0x24..: position, +8/+0x14/+0x20 the
// forward axis, +4/+0x10/+0x1c negated as up). The listener velocity is the position change over
// dt, limited to 50 units/s-ish (scaled by 50 / (1.5 * speed) when faster than 50). Then every
// craft slot with flag 2 in byte +3 updates its 3D emitter (+0xbc) with its position (+0x70), velocity
// from the previous position (+0x7c) and volume (+0x100; 0 for state 1), and stores the position.
// x87 double precision for the sub/div steps.
__attribute__((noipa)) void __cdecl Cutscene_UpdateSound3D(u8* script, u8* view, f32 dt)
{
    f32* camPos = (f32*)(view + 0x24);
    HalVec3 pos = {camPos[0], camPos[1], camPos[2]};
    HalVec3 vel;
    f32* prev = (f32*)RE_ADDR(0x00646230);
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
    sndUpdateListener((void*)RE_ADDR(0x00647538), &pos, &vel, &fwd, &up, 0x7f);

    for (u16 i = 0; i < *(u16*)(script + 0x4a); i++) {
        u8* slot = g_CsSlots + (u32)i * 0x13c;
        if (!(slot[3] & 2))
            continue;
        f32 vol = (f32)(s32)(slot[0] == 1 ? 0 : slot[0x100]);
        f32* sp = (f32*)(slot + 0x70);
        f32* sprev = (f32*)(slot + 0x7c);
        HalVec3 ev;
        ev.x = (f32)((double)sp[0] - (double)sprev[0]);
        ev.y = (f32)((double)sp[1] - (double)sprev[1]);
        ev.z = (f32)((double)sp[2] - (double)sprev[2]);
        if (dt > 0.0f) {
            ev.x = (f32)((1.0 / (double)dt) * (double)ev.x);
            ev.y = (f32)((1.0 / (double)dt) * (double)ev.y);
            ev.z = (f32)((1.0 / (double)dt) * (double)ev.z);
        }
        snd3d_SetEmitter(slot + 0xbc, (HalVec3*)sp, &ev, (u8)(s32)vol);
        sprev[0] = sp[0];
        sprev[1] = sp[1];
        sprev[2] = sp[2];
    }
}
RE_HOOK(0x0042E358, Cutscene_UpdateSound3D);

RE_FUNC(0x0059E094, double, __cdecl, crt_cos, (double x));
#define g_CsHudFlags RE_GLOBAL(0x0070512C, u32)
#define g_CsGameFlags RE_GLOBAL(0x00704FE8, u32)
RE_FUNC(0x00470E81, void, __cdecl, Model_TintInst, (void* inst, u8* rgba));

// 0043154a: per-frame state of the level 0x13 (final) cutscene at frame `a`: three backdrop layers
// ("factor" 0x646710 at 0.34 x 0.48, "f5" 0x64682c at 0.38 x 0.47, "nin_pc" 0x646714 at 0.476 x
// 0.578 of the 240 line grid) with their visibility windows (a > 0x3e3, a > 0x3e3, a < 0x5f); the
// border fades from white over frames 0x2e9..0x307; a detail change for 0x12d..0x13f; the clear
// flag; the HUD/game flag swap for frames 0x30c..0x3e3 when flag 1 of 00704240 is clear. Returns
// the playback speed multiplier (2.0 before frame 0x50 and 0x78..0x302, ramping 1 -> 2 on 0x6e..0x78).
__attribute__((noipa)) f32 __cdecl Cutscene_SetFovA(u32 a)
{
    FontLayer* l = Cutscene_GetBackdropLayer(RE_GLOBAL(0x00646710, Backdrop*));
    l->scaleX = (f32)((double)RE_GLOBAL(0x00647750, u16) * (double)0.34f / (double)240.0f);
    l->scaleY = (f32)((double)RE_GLOBAL(0x006475C4, u16) * (double)0.48f / (double)240.0f);
    l->x = (f32)((double)-256.0f * (double)l->scaleX);
    l->y = (f32)((double)-48.0f * (double)l->scaleY + (double)5.0f);
    l->flags |= 0x2400001;
    LayerPool_SetVisible(RE_GLOBAL(0x00647644, LayerPool*), l, 0x3e3 < a);

    FontLayer* l2 = Cutscene_GetBackdropLayer(RE_GLOBAL(0x0064682C, Backdrop*));
    l2->scaleX = (f32)((double)RE_GLOBAL(0x00647750, u16) * (double)0.38f / (double)240.0f);
    l2->scaleY = (f32)((double)RE_GLOBAL(0x006475C4, u16) * (double)0.47f / (double)240.0f);
    l2->x = (f32)((double)-96.0f * (double)l2->scaleX);
    l2->y = (f32)((double)-128.0f * (double)l2->scaleY);
    l2->flags |= 0x2400001;
    LayerPool_SetVisible(RE_GLOBAL(0x00647644, LayerPool*), l2, 0x3e3 < a);

    FontLayer* l3 = Cutscene_GetBackdropLayer(RE_GLOBAL(0x00646714, Backdrop*));
    l3->scaleX = (f32)((double)RE_GLOBAL(0x00647750, u16) * (double)0.476f / (double)240.0f);
    l3->scaleY = (f32)((double)RE_GLOBAL(0x006475C4, u16) * (double)0.578f / (double)240.0f);
    l3->x = (f32)((double)-192.0f * (double)l3->scaleX);
    l3->y = (f32)((double)-64.0f * (double)l3->scaleY);
    l3->flags |= 0x2400000;
    LayerPool_SetVisible(RE_GLOBAL(0x00647644, LayerPool*), l3, a < 0x5f);

    if (a >= 0x2e9 && a <= 0x307) {
        f32 t = (f32)(((double)a - (double)745.0f) / (double)30.0f);
        double v = (double)Math_SmoothStep((f32)((double)1.0f - (double)t)) * (double)255.0f;
        f32 vf = (f32)v;
        RE_GLOBAL(0x00703F88, u8) = (u8)(s32)v;       // first store uses the unrounded x87 value
        RE_GLOBAL(0x00703F89, u8) = (u8)(s32)vf;
        RE_GLOBAL(0x00703F8A, u8) = (u8)(s32)vf;
    }
    if (a > 0x12c && a < 0x140)
        World_SetDetail(19.75f, 19.75f);
    RE_GLOBAL(0x006474B8, u8) = 0;
    f32 speed = 1.0f;
    if (a < 0x50)
        speed = 2.0f;
    if (a >= 0x6e && a <= 0x78)
        speed = (f32)(((double)a - (double)110.0f) / (double)10.0f + (double)1.0f);
    if (a > 0x78 && a < 0x302)
        speed = 2.0f;
    if (!(RE_GLOBAL(0x00704240, u32) & 1)) {
        if (a >= 0x30c && a <= 0x3e3) {
            g_CsHudFlags |= 0x11;
            g_CsGameFlags &= ~0x11u;
        } else {
            g_CsHudFlags &= ~0x11u;
            g_CsGameFlags |= 0x11;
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
    u8 tier = RE_GLOBAL(0x00647620, u8);
    FontLayer* l = Cutscene_GetBackdropLayer(RE_GLOBAL(0x006475CC, Backdrop*));
    l->scaleX = (f32)((double)RE_GLOBAL(0x00647750, u16) * (double)0.8f / (double)240.0f);
    l->scaleY = (f32)((double)RE_GLOBAL(0x006475C4, u16) * (double)1.0f / (double)240.0f);
    l->x = (f32)((double)-64.0f * (double)l->scaleX + (double)4.0f);
    l->y = (f32)((double)-64.0f * (double)l->scaleY + (double)5.0f);
    l->flags |= 0x2400003;
    // `neg; sbb; and al,0x24; add 0x1a4` leaves 0xc8 (not 0x1c8) for a non-zero tier
    u32 limit = tier ? 0xc8 : 0x1a4;
    LayerPool_SetVisible(RE_GLOBAL(0x00647644, LayerPool*), l, a < limit);
    l->rgba[0] = 0xff;
    l->rgba[1] = 0xff;
    l->rgba[2] = 0xff;
    RE_GLOBAL(0x00647758, u8) = 0xff;
    RE_GLOBAL(0x00647759, u8) = 0xff;
    RE_GLOBAL(0x0064775A, u8) = 0xff;
    f32 f = 1.0f;
    *(u32*)RE_ADDR(0x0064761C) = 0x3fab851f;      // 1.34f
    if (a >= 0xaa && a <= 0xc8)
        f = (f32)((double)1.0 - ((double)a - 170.0) / 30.0);
    if (a >= 0x186 && a <= 0x1a4)
        f = (f32)(((double)a - 390.0) / 30.0);
    RE_GLOBAL(0x0064775B, u8) = (u8)(s32)(((double)1.0f - (double)f) * (double)255.0f);
    f32 alpha = tier ? (f32)((double)f * (double)255.0f) : 255.0f;
    l->rgba[3] = (u8)(s32)alpha;
    if (tier > 0) {
        if ((a >= 0xaa && a <= 0xc8) || (a >= 0x186 && a <= 0x1a4)) {
            const f32* col = (const f32*)(RE_ADDR(0x005ECD18) + (u32)(tier - 1) * 0xc);
            RE_GLOBAL(0x00647758, u8) = (u8)(s32)((double)col[0] * (double)255.0f / (double)1.7f);
            RE_GLOBAL(0x00647759, u8) = (u8)(s32)((double)col[1] * (double)255.0f / (double)1.7f);
            RE_GLOBAL(0x0064775A, u8) = (u8)(s32)((double)col[2] * (double)255.0f / (double)1.7f);
            Model_TintInst(*(void**)(g_CsSlots + 0x21a8), (u8*)RE_ADDR(0x00647758));
        }
        if (a >= 0xab && a <= 0x1a3) {
            f32 pt[3];
            double t = (double)g_CutsceneTime * (double)30.0f;
            pt[0] = (f32)(crt_cos(t * (double)1.1f * (double)3.1415927f / (double)180.0f) * 50.0);
            pt[1] = (f32)(crt_sin(t * (double)1.2f * (double)3.1415927f / (double)180.0f) * 50.0);
            pt[2] = (f32)(crt_sin(t * (double)1.3f * (double)3.1415927f / (double)180.0f) * 10.0);
            Cutscene_ProjectPoint((s32)(*(u8**)(g_CsSlots + 0x21a8) + 0x58), (HalMatrix*)(g_CsSlots + 0x21dc), pt, 0.9f);
        }
    }
    RE_GLOBAL(0x00646820, u8) = a < 0x1a4;
}
RE_HOOK(0x004318A5, Cutscene_SetFovB);

#define g_CsAttachPos RE_ARRAY(0x00646240, f32)     // [3] result of the last Cutscene_AttachObject (also its return value)
#define g_CsScaleExtra RE_GLOBAL(0x0064761C, f32)   // extra scale for type 0x1b objects
#define g_CsCraftScale RE_ARRAY(0x005ECFDC, u8)     // 0x5c byte craft info records, f32 scale at +0

// 0042c402: place object `id` of the script at the pose its animation tracks give at time t and
// write the result to matrix m. The record (0x4c bytes at script+0x13d8) holds track indices (0xc
// byte track headers at script+0x25ac): +0x20/24/28 position, +0x2c scale, +0x30/34/38 rotation
// axis, +0x3c rotation angle, +0x40/44/48 pivot offset. With flag 0x40 in +0x1f the tracks are
// sampled with Cutscene_PlaceObject, otherwise the fields hold the constant values themselves.
// Position and offset are scaled by 0.25. Flag 0x80 takes the scale from the craft table of the
// slot (names starting "l_" use it as is, others 2/9 of it unless it is zero). Returns the position.
void* __cdecl Cutscene_AttachObject(u8* script, u32 id, HalMatrix* m, f32 t)
{
    u8* rec = script + 0x13d8 + (id & 0xff) * 0x4c;
    f32 scale, pivot[3], axis[3], angle;
    f32* pos = g_CsAttachPos;
    if ((rec[0x1f] & 0x40) == 0x40) {
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x20) * 0xc), &pos[0], t, 6.0f, 0);
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x24) * 0xc), &pos[1], t, 6.0f, 0);
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x28) * 0xc), &pos[2], t, 6.0f, 0);
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x2c) * 0xc), &scale, t, 6.0f, 0);
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x40) * 0xc), &pivot[0], t, 3.5f, 0);
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x44) * 0xc), &pivot[1], t, 3.5f, 0);
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x48) * 0xc), &pivot[2], t, 3.5f, 0);
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x30) * 0xc), &axis[0], t, 3.5f, 1);
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x34) * 0xc), &axis[1], t, 3.5f, 1);
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x38) * 0xc), &axis[2], t, 3.5f, 1);
        Cutscene_PlaceObject((f32*)(script + 0x25ac + *(s32*)(rec + 0x3c) * 0xc), &angle, t, 3.5f, 1);
    } else {
        pos[0] = *(f32*)(rec + 0x20);
        pos[1] = *(f32*)(rec + 0x24);
        pos[2] = *(f32*)(rec + 0x28);
        scale = *(f32*)(rec + 0x2c);
        pivot[0] = *(f32*)(rec + 0x40);
        pivot[1] = *(f32*)(rec + 0x44);
        pivot[2] = *(f32*)(rec + 0x48);
        axis[0] = *(f32*)(rec + 0x30);
        axis[1] = *(f32*)(rec + 0x34);
        axis[2] = *(f32*)(rec + 0x38);
        angle = *(f32*)(rec + 0x3c);
    }
    pos[0] *= 0.25f;
    pos[1] *= 0.25f;
    pos[2] *= 0.25f;
    pivot[0] *= 0.25f;
    pivot[1] *= 0.25f;
    pivot[2] *= 0.25f;

    u8* slot = g_CsSlots + (id & 0xff) * 0x13c;
    if (rec[0x1f] & 0x80) {
        f32 craftScale = *(f32*)(g_CsCraftScale + (u32)slot[2] * 0x5c);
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
    *(f32*)(slot + 0x64) = scale;

    hal_MtxSetTranslation(m, -pivot[0], -pivot[1], -pivot[2]);
    if (slot[2] == 0x1a || slot[2] == 0x1b)
        hal_MtxRotateY(m, 180.0f);
    HalQuat q;
    hal_QuatFromAxisAngle(&q, (HalVec3*)axis, angle);
    hal_MtxMulQuat(m, &q);
    hal_MtxPreScale(m, scale, scale, scale);
    if (slot[2] == 0x1b)
        hal_MtxPreScale(m, g_CsScaleExtra, g_CsScaleExtra, g_CsScaleExtra);
    hal_MtxAddTranslation(m, pivot[0] + pos[0], pivot[1] + pos[1], pivot[2] + pos[2]);
    return pos;
}
RE_HOOK(0x0042C402, Cutscene_AttachObject);

RE_FUNC(0x00569100, u32, __fastcall, hal_SphereInView, (void* view, HalMatrix* m, HalVec3* center, f32 radius, f32* outDepth));
RE_FUNC(0x00487B58, void, __cdecl, Shadow_Draw, (void* renderList, void* view, f32* frame, void* shadow));
RE_FUNC(0x00583E90, void, __fastcall, asys_SetTime, (s32 handle, f32 t));
RE_FUNC(0x00583F70, void, __fastcall, asys_Apply, (s32 handle));
RE_FUNC(0x004153E0, void, __cdecl, Glow_Draw, (void* glow, f32* eye, f32 speed));
RE_FUNC(0x00481C4E, void, __cdecl, Sfx_AnimateGlows, (u8* glow, void* model, f32 dt));
RE_FUNC(0x00481D18, void, __cdecl, Sfx_DrawGlows, (u8* glow, void* model, u8* view));

// 0042bcf4: per-frame update of the craft slots of a cutscene script: place every object
// (Cutscene_AttachObject; flag 0x80 of record byte +0x13f7+i*0x4c = model object, its matrix is at
// inst+0x28, otherwise the slot's own matrix at +0x20), refresh the world matrices
// (Cutscene_UpdateTimers), clear every slot's links and re-link them into the view's object list
// (head = *view; the low 6 bits of the record byte name the parent slot, 0x3f = root). Model
// objects of slots with flag 4 in +3 and a zero +0 also draw their shadow. Finally every model
// object that is in the view (and whose +0 is zero) animates (asys time = fmod(dt * +0x68, 1)),
// draws its glow and its lights; the others leave the list. `glowDt` is the original's 4th
// argument (passed on to Sfx_AnimateGlows as its dt).
__attribute__((noipa)) void __cdecl Cutscene_UpdateTracks(CsNode** view, u8* script, f32 dt, f32 glowDt)
{
    for (u32 i = 0; i < *(u16*)(script + 0x4a); i++) {
        u8* slot = g_CsSlots + i * 0x13c;
        if (script[i * 0x4c + 0x13f7] & 0x80)
            Cutscene_AttachObject(script, (u8)i, (HalMatrix*)(*(u8**)(slot + 0x50) + 0x28), dt);
        else
            Cutscene_AttachObject(script, (u8)i, (HalMatrix*)(slot + 0x20), dt);
    }
    Cutscene_UpdateTimers(script);
    for (u32 i = 0; i < *(u16*)(script + 0x4a); i++) {
        u8* slot = g_CsSlots + i * 0x13c;
        u8* inst = *(u8**)(slot + 0x50);
        if (inst == NULL) {
            *(u32*)(slot + 0x10) = 0;
            *(u32*)(slot + 0x08) = 0;
            *(u32*)(slot + 0x04) = 0;
            *(u32*)(slot + 0x0c) = 0;
        } else {
            *(u32*)(inst + 0x10) = 0;
            *(u32*)(inst + 0x0c) = 0;
            *(u32*)(inst + 0x14) = 0;
        }
    }
    for (u32 i = 0; i < *(u16*)(script + 0x4a); i++) {
        u8 rec = script[i * 0x4c + 0x13f7];
        u8* slot = g_CsSlots + i * 0x13c;
        u8* parent = g_CsSlots + (u32)(rec & 0x3f) * 0x13c;
        if (rec & 0x80) {
            CsNode* node = (CsNode*)(*(u8**)(slot + 0x50) + 0xc);
            if ((rec & 0x3f) == 0x3f) {
                node->next = *view;
                if (node->next)
                    node->next->prev = node;
                node->prev = NULL;
                *view = node;
            } else {
                Cutscene_LinkNode(node, (CsNode*)(parent + 4));
            }
            if ((slot[3] & 4) && slot[0] == 0) {
                f32 frame[12];
                Frame_FromMatrix(frame, (HalMatrix*)(slot + 0x88));
                frame[0] += *(f32*)(RE_ADDR(0x005EDB14) + (u32)slot[2] * 0x14);
                frame[2] += *(f32*)(RE_ADDR(0x005EDB18) + (u32)slot[2] * 0x14);
                Shadow_Draw((void*)RE_ADDR(0x0064679C), view, frame, *(void**)(slot + 0x6c));
            }
        } else {
            CsNode* node = (CsNode*)(slot + 4);
            if ((rec & 0x3f) == 0x3f) {
                node->next = *view;
                if (node->next)
                    node->next->prev = node;
                node->prev = NULL;
                *view = node;
            } else {
                Cutscene_LinkNode(node, (CsNode*)(parent + 4));
            }
        }
    }
    for (u32 i = 0; i < *(u16*)(script + 0x4a); i++) {
        if (!(script[i * 0x4c + 0x13f7] & 0x80))
            continue;
        u8* slot = g_CsSlots + i * 0x13c;
        u8* inst = *(u8**)(slot + 0x50);
        f32 depth;
        f32 radius = *(f32*)(**(u8***)(slot + 0x50) + 0x44) * *(f32*)(slot + 0x64);
        if (!hal_SphereInView(view, (HalMatrix*)((u8*)view + 0x2c), (HalVec3*)(slot + 0x70), radius, &depth) ||
            slot[0] != 0) {
            Cutscene_UnlinkNode(view, (CsNode*)(inst + 0xc));
            continue;
        }
        if (*(s32*)(slot + 0x58) != 0xffff) {
            double t = crt_fmod((double)dt * (double)*(f32*)(slot + 0x68), 1.0);
            asys_SetTime(*(s32*)(slot + 0x58), (f32)t);
            asys_Apply(*(s32*)(slot + 0x58));
        }
        if (slot[3] & 1)
            Glow_Draw(*(void**)(slot + 0x60), (f32*)RE_GLOBAL(0x00647624, u32), 6.0f);
        if (*(u32*)(slot + 0x54) == 0 && slot[0x104] != 0xff) {
            Sfx_AnimateGlows(slot + 0x104, inst, glowDt);
            Sfx_DrawGlows(slot + 0x104, inst, (u8*)RE_ADDR(0x006467B0));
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

// 0042de1f: give every craft slot with flag 2 in byte +3 a looping 3D sound emitter (+0xbc) at its
// position (+0x70), chosen by its type (+2): types 0..6 use sndAddEmitter, 7..10, 0xe and 0xf..0x11 the Ex
// variant with voice-limit group 1; 0xb..0xd and above 0x11 get none. Stores the volume (+0x100). Then register the camera `view` as the listener (position
// +0x24, forward = column 2 of the orientation, up = negated column 1) and remember its position
// (00646230) for Cutscene_UpdateSound3D.
__attribute__((noipa)) void __cdecl Cutscene_UpdateListener(u8* script, f32* view)
{
    HalVec3 still = {0.0f, 0.0f, 0.0f};
    for (u32 i = 0; i < *(u16*)(script + 0x4a); i++) {
        u8* slot = g_CsSlots + i * 0x13c;
        if (!(slot[3] & 2))
            continue;
        slot[0x100] = 0;
        void* em = slot + 0xbc;
        HalVec3* pos = (HalVec3*)(slot + 0x70);
        switch (slot[2]) {
        case 0:  sndAddEmitter(em, pos, &still, 10.0f, 0.3f, 0xf, 0x0f, 0x78, 0); slot[0x100] = 0x5a; break;
        case 1:  sndAddEmitter(em, pos, &still, 10.0f, 0.3f, 0xf, 0x12, 0x78, 0); slot[0x100] = 0x64; break;
        case 2:  sndAddEmitter(em, pos, &still, 10.0f, 0.5f, 0xf, 0x0e, 0x78, 0); slot[0x100] = 0x64; break;
        case 3:  sndAddEmitter(em, pos, &still, 10.0f, 0.3f, 0xf, 0x11, 0x78, 0); slot[0x100] = 0x64; break;
        case 4:  sndAddEmitter(em, pos, &still, 10.0f, 0.0f, 0xf, 0x13, 0x78, 0); slot[0x100] = 0x5a; break;
        case 5:  sndAddEmitter(em, pos, &still, 12.0f, 0.6f, 0xf, 0x2e, 0x78, 0); slot[0x100] = 0x78; break;
        case 6:  sndAddEmitter(em, pos, &still, 10.0f, 0.7f, 0xf, 0x6f, 0x5a, 0); slot[0x100] = 0x6e; break;
        case 7: case 8: case 9: case 10:
                 sndAddEmitterEx(em, pos, &still, 21.0f, 0.6f, 0xf, 7, 1, 0x7f, 0x28); slot[0x100] = 0x7f; break;
        case 0xe:
                 sndAddEmitterEx(em, pos, &still, 34.0f, 0.8f, 0xf, 0x38, 1, 0x7f, 0x50); slot[0x100] = 0x7f; break;
        case 0xf: case 0x10: case 0x11:
                 sndAddEmitterEx(em, pos, &still, 10.0f, 0.4f, 0xf, 0x39, 1, 0x5a, 0x28); slot[0x100] = 0x78; break;
        default: break;
        }
    }
    HalVec3 eye = {view[9], view[10], view[11]};
    HalVec3 dir = {view[2], view[5], view[8]};
    HalVec3 up = {-view[1], -view[4], -view[7]};
    sndAddListener((void*)RE_ADDR(0x00647538), (f32*)&eye, (f32*)&dir, (f32*)&dir, (f32*)&up, 2.0f, 2.0f, 50.0f, 1, 0x7f);
    ((f32*)RE_ADDR(0x00646230))[0] = eye.x;
    ((f32*)RE_ADDR(0x00646230))[1] = eye.y;
    ((f32*)RE_ADDR(0x00646230))[2] = eye.z;
}
RE_HOOK(0x0042DE1F, Cutscene_UpdateListener);

#include "main/renderfx.h"
RE_FUNC(0x00474B52, void, __cdecl, Particle_InitParams, (ParticleEmitterParams* p, void* frame, s32 unused));
RE_FUNC(0x00473344, u16, __cdecl, Particle_CreateEmitter, (ParticleEmitterParams* params));
RE_FUNC(0x0047337B, void, __cdecl, Particle_AddForce, (s16 id, void* force));
RE_FUNC(0x0046E8D2, u16, __cdecl, Obj_MakeRef, (u16 ownerId, u16 targetId));
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));
#define g_ParticleSprites RE_GLOBAL(0x00704CC4, u16*)
#define g_ParticleColors  RE_GLOBAL(0x00704CC8, u32*)
#define g_ExplosionFrames ((u16*)RE_ADDR(0x00704120))             // "explo2_IMGS" frames
#define g_CsSparkColors   RE_ARRAY(0x00646800, u32*)     // [3] colour tables chosen at random for type 6

// 00430956: start the particle emitter of effect `kind` for craft slot `id`. The emitter sits at
// `pos` pointing along `out` (both given), else at the slot's world matrix (+0x88). Kinds 0, 1 are
// 20/s engine-like sprite trails (1 faster and heavier), 2 / 4 / 5 explosion puffs of increasing
// size, 3 a plain puff, 6 sparks falling with a downward force (always a stand-alone emitter).
// Without `pos` the emitter's reference is stored in the slot (+0xb8) after freeing the old one.
void __cdecl Cutscene_UpdateObject(u8 id, u8 kind, f32* pos, f32* out)
{
    f32 frame[12];          // pos, forward, up, and a zero vector
    if (pos == NULL || out == NULL) {
        CS_ASSERT(*(u32*)(g_CsSlots + (u32)id * 0x13c + 0x50) != 0, "cut_objs[id].Instance != NULL", 0xe76);
        Frame_FromMatrix(frame, (HalMatrix*)(g_CsSlots + (u32)id * 0x13c + 0x88));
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
        p.colors = g_ParticleColors;
        p.numColors = 0x10;
        p.sizeStart = 0xc;
        p.sizeEnd = 0x55;
        p.unk58 = 1.0f;
        p.flags |= 8;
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
        p.frames = g_ExplosionFrames;
        p.numFrames = 0xb;
        p.pad6e = 0x1e00;
        p.colors = g_ParticleColors + 0x10;
        p.numColors = 0x10;
        p.flags |= 0x18;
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
        p.frames = g_ExplosionFrames;
        p.numFrames = 0x14;
        p.pad6e = 0;
        p.colors = NULL;
        p.numColors = 0;
        p.flags |= 8;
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
        p.colors = g_CsSparkColors[crt_rand() % 3];
        p.numColors = 0x20;
        p.flags |= 8;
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
        RE_GLOBAL(0x006474CC, u32) = 0;              // force at 006474c0: gravity-like (0, 0.25, 0)
        RE_GLOBAL(0x006474D0, f32) = 0.25f;
        RE_GLOBAL(0x006474D4, u32) = 0;
        RE_GLOBAL(0x006474E0, u8) = 0;
        u16 em = Particle_CreateEmitter(&p);
        Particle_AddForce((s16)em, (void*)RE_ADDR(0x006474C0));
        return;
    }
    default:
        break;
    }

    if (pos == NULL) {
        u8* slot = g_CsSlots + (u32)id * 0x13c;
        if (*(u16*)(slot + 0xb8) != 0xffff)
            Cutscene_SendListMessage(id);
        u16 em = Particle_CreateEmitter(&p);
        *(u16*)(g_CsSlots + (u32)id * 0x13c + 0xb8) = Obj_MakeRef(0xffff, em);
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

// One of the 64 effect records at 006468b8 (0x30 bytes). state: 0 free, 1 random explosions,
// 2 debris, 3 delayed flash + explosions, 4 missile; `life` (+0x24) counts down to free the record.
typedef struct CsMissile {
    u16 state;
    u16 sub;            // state 1: spawn period (1 in n frames); state 4: 0 init, 1 flying, 2 exploded
    f32 pos[3];
    f32 spread[3];      // state 1: random offset range per axis (state 3: [0] is a timer)
    f32 scaleBase;
    f32 scaleSpread;
    f32 life;
    f32 t;              // elapsed time in the current stage
    u8* inst;           // state 4: "i_missile" ModelInst
} CsMissile;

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
__attribute__((noipa)) void __cdecl Cutscene_UpdateMissiles(CsNode** view, f32 dt)
{
    HalVec3 still = {0.0f, 0.0f, 0.0f};
    HalVec3 at;                 // scratch position (shared by all states)
    HalVec3 dir;
    for (u32 i = 0; i < 0x40; i++) {
        CsMissile* m = (CsMissile*)RE_ADDR(0x006468B8) + i;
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
                HalMatrix* mtx = (HalMatrix*)(m->inst + 0x28);
                hal_MtxSetScale(mtx, 0.1f, 0.1f, 0.1f);
                hal_MtxRotateX(mtx, 90.0f);
                hal_MtxAddTranslation(mtx, at.x, at.y, at.z);
                CsNode* node = (CsNode*)(m->inst + 0xc);
                node->next = *view;
                if (node->next)
                    node->next->prev = node;
                node->prev = NULL;
                *view = node;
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

void __cdecl Cutscene_BuildScene(u8* ev);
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
#define g_CsEventIdx    RE_GLOBAL(0x0064775C, u16)       // next event record of the running script
#define g_CsSeqIds      RE_ARRAY(0x00646810, s32)        // [4] music sequences started by event 1 (-1 none)
#define g_CsFxIds       RE_ARRAY(0x00647648, s32)        // [4] sound voices started by event 3 (-1 none)
#define g_CsSongTable   ((u16*)RE_ADDR(0x005ECE10))               // {song id, ?} per music event id
#define g_CsFxTable     ((u16*)RE_ADDR(0x005ECD40))               // sound effect id per sound event id
#define g_CsMusicFade   RE_GLOBAL(0x005ECD14, u32)       // fade time (ms) of the sequence volume changes
#define g_CurrentLevelNo RE_GLOBAL(0x00704264, u32)

// 0042ca35: run the script's timed events (records of 0x18 bytes at script+0x58: type, time at +4, up
// to four u32 operands) from the cursor 0064775c while their time (in the units of `id`) has been
// reached, at most 200. `a` is the value returned (event 4 replaces it with its operand, which also
// sets 006474b8 = 3); `c` suppresses speech and effect sounds when set. Event types: 0 speech, 1/2
// start/stop music sequence, 3 sound effect, 4 return value, 5 effect at a craft (0 explosion + shockwave,
// 1 burning wreck, 2 three flashes, 3 debris, 4 water splash), 6/7 craft off/on, 8 fire weapon from
// the craft's gun locators, 9 music fade time, 0xa flag 0064762c, 0xb effect slot, 0xc key off a
// voice, 0xd craft animation speed, 0xe volume, 0xf Cutscene_BuildScene, 0x10 Cutscene_UpdateObject,
// 0x11 World_SetDetail, 0x13/0x15/0x16 flags, 0x14 free list 3.
__attribute__((noipa)) u8 __cdecl Cutscene_ProcessEvent(u8* script, u32 id, u8 a, u32 b, s8 c)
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
        u32* ev = (u32*)(script + 0x58 + (u32)g_CsEventIdx * 0x18);
        if (id < ev[1])
            return result;
        switch (ev[0]) {
        case 0:
            if ((u8)c == 0)
                Speech_Queue(ev[2], ev[3] == 0 ? 0x7f : (u8)ev[3], 0.0f, 3);
            break;
        case 1:
            ev[4] &= 3;
            if (g_CsSeqIds[ev[4]] == -1) {
                u32 song = g_CsSongTable[ev[2] * 2];
                color.word = Cutscene_FindGroup(song);
                u32 seq = sndSeqPlay((u16)color.word, (u16)song, Audio_GetSongData(song), NULL);
                if (seq != 0xffffffff) {
                    g_CsSeqIds[ev[4]] = (s32)seq;
                    sndSeqVolume(ev[3] == 0 ? 0x7f : (u8)ev[3], (u16)g_CsMusicFade, (u32)g_CsSeqIds[ev[4]], 0);
                    RE_GLOBAL(0x00646830, u8) = ev[3] == 0 ? 0x7f : (u8)ev[3];
                }
            }
            break;
        case 2:
            ev[2] &= 3;
            if (g_CsSeqIds[ev[2]] != -1) {
                sndSeqVolume(0, (u16)g_CsMusicFade, (u32)g_CsSeqIds[ev[2]], 1);
                g_CsSeqIds[ev[2]] = -1;
            }
            break;
        case 3:
            if ((u8)c == 0) {
                ev[5] &= 3;
                u8 pan = ev[4] == 0 ? 0x40 : (u8)ev[4];
                u8 vol = ev[3] == 0 ? 0x7f : (u8)ev[3];
                g_CsFxIds[ev[5]] = (s32)sndFXStart(g_CsFxTable[ev[2]], vol, pan);
            }
            break;
        case 4:
            result = (u8)ev[2];
            RE_GLOBAL(0x006474B8, u8) = 3;
            break;
        case 5: {
            f32 scale = ev[3] == 0 ? 1.0f : (f32)((double)ev[3] / (double)500.0f);
            HalVec3* pos = (HalVec3*)(g_CsSlots + ev[2] * 0x13c + 0x70);
            switch (ev[4]) {
            case 0:
                Explosion_Spawn(pos, scale);
                Shockwave_Spawn(pos);
                break;
            case 1:
                Sfx_SpawnBurningWreck(pos, 0xffff, scale, 0);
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
            g_CsSlots[ev[2] * 0x13c] = 0;
            break;
        case 7:
            g_CsSlots[ev[2] * 0x13c] = 1;
            if (ev[2] < *(u16*)(script + 0x4a))
                Cutscene_SendListMessage((u8)ev[2]);
            break;
        case 8: {
            if (ev[3] >= 0xf)
                break;
            const char* names[4] = {(const char*)RE_ADDR(0x005EE2A8), (const char*)RE_ADDR(0x005EE2B0), (const char*)RE_ADDR(0x005EE2B8),
                                    (const char*)RE_ADDR(0x005EE2C0)};
            f32 params[3] = {1.0f, 1.0f, 1.0f};
            u8* slot = g_CsSlots + ev[2] * 0x13c;
            if (*(u32*)(slot + 0x50) == 0)
                break;
            f32 speed = ev[4] == 0 ? 2.5f : (f32)((double)ev[4] / (double)10.0f);
            f32 frame[12];
            if (ev[3] == 0xd) {
                Frame_FromMatrix(frame, (HalMatrix*)(slot + 0x88));
                frame[9] = 0.0f;
                frame[10] = 0.0f;
                frame[11] = 0.0f;
                frame[0] = frame[0] + 0.0f;
                frame[1] = frame[1] + 0.1f;
                frame[2] = frame[2] + 0.0f;
                Weapon_Fire((s32)ev[3], -1, frame, params, 1, speed, 1.0f);
            } else {
                if (g_CurrentLevelNo == 0x13) {
                    params[0] = params[0] * 2.0f;
                    params[1] = params[1] * 2.0f;
                    params[2] = params[2] * 2.0f;
                }
                for (u32 k = 0; k < 8; k++) {
                    void* inst = *(void**)(slot + 0x50);
                    if (!Cutscene_FindNode(inst, names[k >> 1], (s32)(k & 1)))
                        continue;
                    if (Model_GetLocator(inst, names[k >> 1], (s32)(k & 1), frame, NULL, 0) == 0)
                        continue;
                    frame[9] = 0.0f;
                    frame[10] = 0.0f;
                    frame[11] = 0.0f;
                    if (slot[2] == 0xb) {
                        frame[4] = 0.5f;
                        hal_VecNormalize((HalVec3*)&frame[3]);
                    }
                    Weapon_Fire((s32)ev[3], -1, frame, params, 1, speed, 1.0f);
                }
            }
            if (ev[5] != 0)
                sndFXStart((u16)ev[5], 0x7f, 0x40);
            break;
        }
        case 9:
            g_CsMusicFade = ev[2];
            break;
        case 10:
            RE_GLOBAL(0x0064762C, u8) = 1;
            break;
        case 0xb:
            if (ev[4] != 0) {
                f32 when = (f32)((double)(u32)(id + ev[4]) / ((double)*(f32*)(script + 0x54) * (double)*(f32*)(script + 0x50)));
                u32 whenBits;
                memcpy(&whenBits, &when, 4);
                Cutscene_AllocSlot((u16)ev[2], (f32)(double)ev[3], b, whenBits);
            }
            break;
        case 0xc:
            if (g_CsFxIds[ev[2]] != -1) {
                sndFXKeyOff((u32)g_CsFxIds[ev[2]]);
                g_CsFxIds[ev[2]] = -1;
            }
            break;
        case 0xd:
            *(f32*)(g_CsSlots + ev[2] * 0x13c + 0x68) = (f32)((double)ev[3] / (double)10.0f);
            break;
        case 0xe:
            sndVolume((u8)ev[2], (u16)ev[3], 0xfd);
            break;
        case 0xf:
            Cutscene_BuildScene((u8*)ev);
            break;
        case 0x10:
            Cutscene_UpdateObject((u8)ev[2], (u8)ev[3], NULL, NULL);
            break;
        case 0x11:
            World_SetDetail((f32)ev[2], (f32)ev[3]);
            break;
        case 0x13:
            RE_GLOBAL(0x00647628, u16) = (u16)ev[2];
            break;
        case 0x14:
            Cutscene_FreeList(3);
            break;
        case 0x15:
            RE_GLOBAL(0x006475C8, u16) = (u16)ev[2];
            break;
        case 0x16:
            RE_GLOBAL(0x00647754, u8) = ev[2] != 0;
            break;
        default:
            break;
        }
        g_CsEventIdx++;
        if (g_CsEventIdx == *(u16*)(script + 0x4e))
            return result;
    }
}
RE_HOOK(0x0042CA35, Cutscene_ProcessEvent);

RE_FUNC(0x00470C63, void*, __cdecl, Model_CloneSingleInst, (const char* name));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));
RE_FUNC(0x004815A1, u32, __cdecl, Sfx_AttachCraftGlows, (u8* glow, void* inst));
RE_FUNC(0x004155AD, void*, __cdecl, Glow_Create, (void* inst));
RE_FUNC(0x0048785B, u8*, __cdecl, ShadowObj_Create, (f32 halfWidth, f32 halfLength, u32 type));
RE_FUNC(0x00583B00, void, __fastcall, asys_Relocate, (void* data));
RE_FUNC(0x00583A70, s32, __fastcall, asys_Create, (void* root, void* data));
RE_FUNC(0x00583C80, s32, __fastcall, asys_EnableTrack, (s32 handle, s32 track));
RE_FUNC(0x00583F20, void, __fastcall, asys_SetLength, (s32 handle, f32 len));
RE_FUNC(0x00473139, void, __cdecl, Particle_UncacheModel, (void* model));
RE_FUNC(0x004B8B6C, void, __cdecl, Devastator_SplitDebris, (void* vars, void* arg2));
#define g_CsCraftTable   RE_ARRAY(0x005ECF88, u8)        // 0x5c byte craft records: +0 model path, +0x20 name, +0x30 info, +0x3c anim file, +0x54 scale, +0x58 flags
#define g_CsAnimData     RE_ARRAY(0x00646838, void*)     // [32] loaded animation data per craft type

// 0042b1c2: models and animations of the script's craft slots (records with flag 0x80). Pass 0 only loads the
// model packages (each distinct one once, unless the record name starts "l_"); any other pass
// builds the instances: craft type (slot+2) by name in the craft table, flags (slot+3: 1 glow, 4 shadow,
// 8 uncache particles, 0x10 simple instance, 0x20/0x40 draw flag tweaks), animation (slot+0x58) from
// the type's anim file, the instance's +4 pointer set to the craft record's +0x30 data. `level` 0x13
// substitutes the rebel transport "rmobil" for the "vwing" model when progress bit 2 is set.
void __cdecl Cutscene_CreateCrafts(u8* script, s8 level, s8 pass)
{
    char path[0x102];                // the original has 0x40 bytes here; a longer cut index would run into its other locals
    char loaded[0x20][0x20];
    char name[0x40];
    u8 nloaded = 0;
    for (s16 i = 0; i < 0x20; i++)
        g_CsAnimData[i] = NULL;
    for (s16 i = 0; (s32)i < (s32)*(u16*)(script + 0x4a); i++) {
        if (!(script[(s32)i * 0x4c + 0x13f7] & 0x80))
            continue;
        crt_strcpy(path, (const char*)(script + (s32)i * 0x4c + 0x13d8));
        path[g_CsSlots[(s32)i * 0x13c + 1] + 1] = 0;    // keeps the first (slot byte 1) + 1 characters of the record name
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
        u8 craft = 0;
        const char* record = &name[k];
#ifdef RE_SLAVE1
        if (crt_strcmp(record, SLAVE1_MODEL) == 0)
            record = "koelsch";   // no record of its own
#endif
        while (crt_strcmp((const char*)(g_CsCraftTable + 0x20 + (u32)craft * 0x5c), "***") != 0) {
            if (crt_strcmp(record, (const char*)(g_CsCraftTable + 0x20 + (u32)craft * 0x5c)) == 0)
                break;
            craft++;
        }
        u8* info = g_CsCraftTable + (u32)craft * 0x5c;
        if (Cutscene_BytesDiffer(path, "l_", 2)) {
            bool found = false;
            const char* pkg = crt_strlen((const char*)info) != 0 ? (const char*)info : path;
            if ((u8)level == 0x13 && (RE_GLOBAL(0x00704248, u32) & 2) && crt_strcmp(pkg, "pl_crafts/vwing") == 0)
                pkg = "pl_crafts/rmobil";
            for (u8 q = 0; q < nloaded; q++) {
                if (crt_strcmp(loaded[q], pkg) == 0) {
                    found = true;
                    break;
                }
            }
            if (!found && (u8)pass == 0) {
                Model_LoadPackage(pkg, NULL, (*(u32*)(info + 0x58) & 0x40) != 0,
                                  (*(u32*)(info + 0x58) & 0x20) ? 0x10000 : 0);
                crt_strcpy(loaded[nloaded], pkg);
                nloaded++;
            }
        }
        if ((u8)pass == 0)
            continue;

        u8* slot = g_CsSlots + (s32)i * 0x13c;
        slot[2] = craft;
        slot[3] = info[0x58];
        if (slot[3] & 0x10) {
            void* single = Model_CloneSingleInst(&name[k]);
            *(void**)(g_CsSlots + (s32)i * 0x13c + 0x54) = single;
            CS_ASSERT(*(void**)(g_CsSlots + (s32)i * 0x13c + 0x54) != NULL, "cut_objs[i].SimpleInstance", 0x778);
            slot = g_CsSlots + (s32)i * 0x13c;
            *(void**)(slot + 0x50) = *(void**)(slot + 0x54);
            u8* model = **(u8***)(slot + 0x50);
            u8* node = *(u8**)(model + 0x10);
            u8* object = *(u8**)(node + 0x10);
            *(u32*)(object + 0xc) &= ~8u;                    // clears flag 8 of the model's first object
            *(u32*)(*(u8**)(slot + 0x54) + 0x64) &= ~8u;
        } else {
            void* inst = Model_CreateInst(&name[k]);
            slot = g_CsSlots + (s32)i * 0x13c;
            *(void**)(slot + 0x50) = inst;
            *(u32*)(slot + 0x54) = 0;
            CS_ASSERT(*(void**)(slot + 0x50) != NULL, "cut_objs[i].Instance", 0x77f);
            if ((slot[3] & 0x20) && !(slot[3] & 0x40))
                Model_SetDrawFlags(*(void**)(slot + 0x50), NULL, 0x10000, 0);
            Sfx_AttachCraftGlows(slot + 0x104, *(void**)(slot + 0x50));
        }
        slot = g_CsSlots + (s32)i * 0x13c;
        *(u8**)(*(u8**)(slot + 0x50) + 4) = g_CsCraftTable + (u32)craft * 0x5c + 0x30;
        *(u32*)(slot + 0x60) = 0;
        if (slot[3] & 1) {
            *(void**)(slot + 0x60) = Glow_Create(*(void**)(slot + 0x50));
            CS_ASSERT(*(void**)(g_CsSlots + (s32)i * 0x13c + 0x60) != NULL, "cut_objs[i].CraftFX", 0x78d);
        }
        slot = g_CsSlots + (s32)i * 0x13c;
        if (slot[3] & 4) {
            u8* sh = ShadowObj_Create(*(f32*)(RE_ADDR(0x005EDB0C) + (u32)craft * 0x14), *(f32*)(RE_ADDR(0x005EDB10) + (u32)craft * 0x14),
                                      *(u16*)(RE_ADDR(0x005EDB08) + (u32)craft * 0x14));
            slot = g_CsSlots + (s32)i * 0x13c;
            *(u8**)(slot + 0x6c) = sh;
            *(f32*)(sh + 0x14) = 7.0f;
            *(f32*)(sh + 0x10) = 0.2f;
        }
        slot = g_CsSlots + (s32)i * 0x13c;
        *(u32*)(slot + 0x58) = 0xffff;
        if ((s8)info[0x3c] != 0) {
            if (g_CsAnimData[craft] == NULL) {
                g_CsAnimData[craft] = Data_LoadResourceEx((const char*)(info + 0x3c), 0x100);
                CS_ASSERT(g_CsAnimData[craft] != NULL, "CUT_AnimData[lod_index]", 0x79c);
                asys_Relocate(g_CsAnimData[craft]);
            }
            slot = g_CsSlots + (s32)i * 0x13c;
            *(s32*)(slot + 0x58) = asys_Create(*(void**)(*(u8**)(slot + 0x50) + 0x18), g_CsAnimData[craft]);
            slot = g_CsSlots + (s32)i * 0x13c;
            *(s32*)(slot + 0x5c) = asys_EnableTrack(*(s32*)(slot + 0x58), 0);
            asys_SetLength(*(s32*)(g_CsSlots + (s32)i * 0x13c + 0x58), 1.0f);
        }
        slot = g_CsSlots + (s32)i * 0x13c;
        if ((slot[3] & 8) && !(RE_GLOBAL(0x00704240, u32) & 1)) {
            Model_SetDrawFlags(*(void**)(slot + 0x50), NULL, 0x20000000, 0);
            Particle_UncacheModel(*(void**)(g_CsSlots + (s32)i * 0x13c + 0x50));
        }
        slot = g_CsSlots + (s32)i * 0x13c;
        if (slot[2] == 0xe)
            Devastator_SplitDebris(NULL, *(void**)(slot + 0x50));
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

typedef struct CsHitMsg {
    u16 a, b, c, d;
    f32* pos;
} CsHitMsg;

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

void __cdecl Cutscene_BuildScene(u8* ev)
{
    CsFlashColor color = { { 0xff, 0xff, 0xff, 0x80 }, 0.0f };
    CsHitMsg msg;
    HalVec3 pos, at, vel;
    HalVec3 up = { 0.0f, 1.0f, 0.0f };
    CsMissile rec;
    u16 id;
    msg.a = 0xffff;
    msg.b = 0xffff;
    msg.c = 7;
    msg.d = 10000;
    msg.pos = &pos.x;
    u32 scene = *(u32*)(ev + 8);
    if (scene > 9)
        return;
    u8* obj;

    switch (scene) {
    case 0: {
        obj = (u8*)Cutscene_CreateObject("b_fac_hi", 0xe, NULL);
        if (obj) {
            u8* inst = *(u8**)(obj + 4);
            memset(&rec, 0, sizeof rec);
            rec.state = 1;
            u8* shape = **(u8***)(inst + 0x30);
            rec.scaleBase = (f32)(crt_sqrt((double)*(f32*)(shape + 0x48)) / 4.0);
            rec.scaleSpread = 6.0f;
            rec.pos[0] = *(f32*)(inst + 0);
            rec.pos[1] = (f32)((double)*(f32*)(inst + 4) - ((double)rec.scaleBase / 2.0) * (double)*(f32*)(*(u8**)(inst + 0x34) + 0x28));
            rec.pos[2] = *(f32*)(inst + 8);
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
        obj = (u8*)Cutscene_CreateObject("b_fac_hi", 0xe, &id);
        if (obj) {
            memcpy(&pos, *(void**)(obj + 8), sizeof pos);
            pos.y = pos.y - 3.0f;
            Cs_BlastFlashes(&pos, &up, &color);
            Cs_Flash(2, &pos, &up, &color, 0.5f, 12.0f, 0.75f, 0.25f);
            msg_SendToList(id, 5, &msg);
        }
        /* fall through */
    case 3:
        obj = (u8*)Cutscene_CreateObject("b_pwrtran_hi", 0xe, &id);
        if (obj) {
            memcpy(&pos, *(void**)(obj + 8), sizeof pos);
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
            msg_SendToList(id, 5, &msg);
        }
        /* fall through */
    case 4:
        obj = (u8*)Cutscene_CreateObject("b_20sb_hi", 0xe, &id);
        if (obj) {
            memcpy(&pos, *(void**)(obj + 8), sizeof pos);
            pos.y = pos.y - 7.0f;
            Cs_BlastFlashes(&pos, &up, &color);
            Cs_Flash(2, &pos, &up, &color, 0.5f, 8.0f, 0.75f, 0.35f);
            msg_SendToList(id, 5, &msg);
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
        u8* s0 = g_CsSlots + 0x2ce0;
        pos.x = *(f32*)(s0 + 0) - 1.25f;
        pos.y = *(f32*)(s0 + 4);
        pos.z = *(f32*)(s0 + 8) + 0.5f;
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
            Sfx_SpawnSprite(&pos, 0xffff, 10.0f, 20.0f, 1.0f, 3.0f, 2.0f, 0.45f, 0.5f, 0.2f);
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

#define g_CsFlags       RE_GLOBAL(0x00704240, u32)      // 1 muted, 0x20 demo/auto, 0x400/0x800 skip
#define g_CsVolMaster   RE_GLOBAL(0x00704250, u8)
#define g_CsVolMusic    RE_GLOBAL(0x00704251, u8)
#define g_CsVolSpeech   RE_GLOBAL(0x00704252, u8)
#define g_CsFrame       RE_GLOBAL(0x0064624C, s32)      // current cutscene frame
#define g_CsScript      RE_GLOBAL(0x006475C0, u8*)
#define g_CsFadePool    RE_GLOBAL(0x0064623C, LayerPool*)
#define g_CsLastInst    RE_GLOBAL(0x00647624, f32*)
#define g_CsMatrix      ((HalMatrix*)RE_ADDR(0x00647680))

void __cdecl Cutscene_Play(u16 level, s8 type, u8 flag)
{
    if (!Cutscene_IsPlayable((u8)level, (u8)type))
        return;
    u8 savedMaster = g_CsVolMaster;
    u8 savedMusic = g_CsVolMusic;
    u8 savedSpeech = g_CsVolSpeech;
    u8 wasMuted = (u8)(g_CsFlags & 1);
    if ((u8)type == 2 || (g_CsFlags & 0x20)) {
        g_CsVolMaster = 0x7f;
        g_CsVolMusic = 0x7f;
        g_CsVolSpeech = 0x7f;
        if (RE_GLOBAL(0x00704253, u8))
            g_CsFlags |= 1;
        Settings_ApplyAudio();
    }
    RE_GLOBAL(0x00704264, u32) = level;
    RE_GLOBAL(0x00704220, u8) = (u8)RE_GLOBAL(0x00704264, u32);
    RE_GLOBAL(0x00705508, u32) = 0;
    RE_GLOBAL(0x00647628, u16) = 0;
    RE_GLOBAL(0x00647634, u32) = 0;
    RE_GLOBAL(0x00646828, u8) = 0;
    RE_GLOBAL(0x00704FE4, u32) = 0;
    RE_GLOBAL(0x006474B8, u8) = 3;
    RE_GLOBAL(0x007041CF, u8) = 1;          // g_audioDataStatic
    RE_GLOBAL(0x00704200, u8) = (u8)type == 1;
    RE_GLOBAL(0x0070426C, u8) = (u8)type == 2 && level == 3;
    RE_GLOBAL(0x0064762C, u8) = 0;
    RE_GLOBAL(0x006475C8, u16) = 0;
    RE_GLOBAL(0x00647754, u8) = 0;
    f32 speed = 1.0f;
    RE_GLOBAL(0x00646820, u8) = 0;
    RE_GLOBAL(0x00704268, f32) = 0.0f;

    u32 view[0x17];
    Cutscene_InitDisplay((s32*)view, (s8)(u8)level);
    Cutscene_SetupWorld(level);
    Cutscene_InitYWing((s8)(u8)level, type);
    g_CsScript = Cutscene_LoadScript((s8)(u8)level, (u8)type);
    Cutscene_ClearSlots();
    Cutscene_ClearMissiles();
    g_CsFrame = 0;
    f32 t = 0.0f;
    s8 cam;
    for (cam = 0; cam < 6; cam++) {
        if (*(u32*)(g_CsScript + cam * 0x20 + 0x1318) != 0)
            break;
    }
    view[0] = 0;
    for (s32 k = 0; k < 4; k++)
        ((u32*)RE_ADDR(0x00646798))[k] = 0;
    g_CsLastInst = Cutscene_CreateInstance((u8*)view, g_CsScript, (u8)cam, g_CsMatrix, 0.0f);
    Cutscene_UpdateListener(g_CsScript, (f32*)g_CsMatrix);

    for (;;) {
        f32 dt = Cutscene_GetFrameTime();
        gsys_PollInput();
        Input_PollMenu();
        RE_GLOBAL(0x00647634, f32) = (f32)((double)RE_GLOBAL(0x00647634, f32) + (double)dt);
        RE_GLOBAL(0x00704268, f32) = (f32)((double)RE_GLOBAL(0x00704268, f32) + (double)dt);
        if (Cutscene_FadeUpdate((u32)g_CsFadePool, (u32)view, dt))
            break;
        f32 fade = Cutscene_GetFadeProgress();
        if (*(u32*)&fade != 0x3f800000)
            Speech_SetGainScale(fade);
        double tt = (double)dt * (double)speed / (double)*(f32*)(g_CsScript + 0x50) + (double)t;
        t = (f32)tt;
        if (!(tt < (double)0.99995f))
            t = Cs_Bits(0x3f7ffcb9);
        g_CsFrame = (s32)((double)t * (double)*(f32*)(g_CsScript + 0x54) * (double)*(f32*)(g_CsScript + 0x50));

        u8 skip;
        if ((u8)type != 2) {
            if (g_CsFlags & 0x20)
                skip = 1;
            else
                skip = Settings_GetSeenBit((u8)(level + ((u8)type ? 0x16 : 6)));
        } else if (level == 0x13) {
            u8 seen = g_CsFrame < 0x5f ? 0 : Settings_GetSeenBit(0);
            skip = seen;
        } else {
            skip = 0;
        }
        skip = 1;                                // original always allows skipping
        if (RE_GLOBAL(0x0070426C, u8)) {
            switch (RE_GLOBAL(0x00647620, u8)) {
            case 0:
            case 1:
                if (g_CsFrame > 0x221)
                    RE_GLOBAL(0x0064762C, u8) = 1;
                break;
            case 2:
                if (g_CsFrame > 0x47e)
                    RE_GLOBAL(0x0064762C, u8) = 1;
                break;
            default:
                break;
            }
        }
        if (g_CsFlags & 0x400)
            skip = 1;
        if (g_CsFlags & 0x20)
            skip = 1;
        if (skip)
            skip = (Input_GetMenuKeys(flag) & 0xd001) != 0;
        else
            skip = 0;
        if (((g_CsFlags & 0x400) || (g_CsFlags & 0x20)) && skip)
            g_CsFlags |= 0x800;
        skip = (skip || RE_GLOBAL(0x0064762C, u8)) ? 1 : 0;

        if ((u32)g_CsFrame >= *(u32*)(g_CsScript + 0x44) - 10 || skip) {
            if (!Cutscene_FadeIsActive()) {
                u8 medal = RE_GLOBAL(0x0070426C, u8);
                Cutscene_FadeBegin(g_CsFadePool, (const s32*)view, (f32)(medal ? 6 : 0x10));
                sndVolume(0, medal ? 0x546 : 0x12c, 0xfd);
                sndVolume(0, 0x12c, 0xfe);
            }
        }
        hal_IsRenderReady();
        cam = (s8)Cutscene_ProcessEvent(g_CsScript, g_CsFrame, (u8)cam, *(u32*)&t, 0);
        g_CsLastInst = Cutscene_CreateInstance((u8*)view, g_CsScript, (u8)cam, g_CsMatrix, t);
        Cutscene_InitNodeMatrices(view, g_CsMatrix);
        Cutscene_UpdateTracks((CsNode**)view, g_CsScript, t, dt);
        Cutscene_UpdateWingRot(t);
        Cutscene_UpdateMissiles((CsNode**)view, dt);
        Cutscene_ComputeBounds(g_CsScript);
        f32 msgDt = dt;
        static const u8 lists[7] = { 6, 8, 10, 3, 4, 7, 27 };
        for (int n = 0; n < 7; n++)
            msg_SendToList(g_CsObjLists[lists[n]], 3, &msgDt);
        Water_Update(dt);
        TexAnim_Tick(dt);
        World_UpdateTexAnims(dt);
        if ((u8)type == 2) {
            if (level == 3)
                Cutscene_SetFovB((u32)g_CsFrame);
            else if (level == 0x13)
                speed = Cutscene_SetFovA((u32)g_CsFrame);
        }
        L3d_UpdateTriggersAt(g_CsLastInst);
        Cutscene_SendDrawMessages(view);
        Speech_Update(dt);
        Subtitles_Update(dt);
        Cutscene_UpdateSound3D(g_CsScript, (u8*)g_CsMatrix, dt);
        hal_BeginFrame();
        Cutscene_RenderView(view, (s8)(u8)level);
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
    if ((u8)type == 2 || (g_CsFlags & 0x20)) {
        g_CsVolMaster = savedMaster;
        g_CsVolMusic = savedMusic;
        g_CsVolSpeech = savedSpeech;
        Settings_ApplyAudio();
        g_CsFlags &= ~1u;
        if (wasMuted)
            g_CsFlags |= 1;
    }
    RE_GLOBAL(0x007041CF, u8) = 0;
    RE_GLOBAL(0x00704200, u8) = 0;
    RE_GLOBAL(0x0070426C, u8) = 0;
    if ((u8)type == 2 && level == 0x13)
        Settings_SetSeenBit(0);
    if (!(g_CsFlags & 0x20) && (u8)type != 2)
        Settings_SetSeenBit((u8)(level + ((u8)type ? 0x16 : 6)));
    SongMgr_Stub1();
}
RE_HOOK(0x00429778, Cutscene_Play);
