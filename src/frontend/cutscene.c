// frontend/cutscene.c: the in-engine cutscene player. Only the small helpers are ported so far
// (its own copy of the fade layer, world/resource teardown); Cutscene_Play (00429778) and the
// scene builders are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\cutscene.c.
#include "frontend/common.h"
#include <string.h>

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

#define CS_ASSERT(cond, text, line) FRONTEND_ASSERT(cond, text, "cutscene.c", line)

// 0042a0a8: returns a stored word (unused, first of two stubs)
u32 __cdecl Cutscene_NoOp(void)
{
    return RE_GLOBAL(0x00647624, u32);
}
RE_HOOK(0x0042A0A8, Cutscene_NoOp);

// 0042a460
void __cdecl Cutscene_NoOp2(void) {}
RE_HOOK(0x0042A460, Cutscene_NoOp2);

// 0042a719
void __cdecl Cutscene_ShutdownWorld(void)
{
    Speech_Shutdown();
    World_Shutdown();
}
RE_HOOK(0x0042A719, Cutscene_ShutdownWorld);

// 0042ddf2: free the text, drop every resource group, restore the saved AppDescriptor
void __cdecl Cutscene_ReleaseResources(void)
{
    TextRes_Free();
    gsys_UnregisterResource(g_LevelResGroup);
    gsys_UnregisterResource(-1);
    hal_MemCopy((void*)0x005F8898, (const void*)0x006474E8, 0x4c);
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
void __cdecl Cutscene_FadeBegin(LayerPool* pool, const s32* screen, f32 speed)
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
u8 __cdecl Cutscene_FadeIsActive(void)
{
    return g_CutsceneFade != NULL;
}
RE_HOOK(0x00432B46, Cutscene_FadeIsActive);

// 00432b57: like Fade_Update but "full" means alpha above 255 and the hold is 6 frames
u8 __cdecl Cutscene_FadeUpdate(u32 unused0, u32 unused1, f32 dt)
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
void __cdecl Cutscene_FadeEnd(LayerPool* pool)
{
    if (!g_CutsceneFade)
        return;
    LayerPool_Remove(pool, g_CutsceneFade->layer);
    g_CutsceneFade = NULL;
}
RE_HOOK(0x00432BDD, Cutscene_FadeEnd);

// 00432c0a
f32 __cdecl Cutscene_GetFadeProgress(void)
{
    if (!g_CutsceneFade)
        return 1.0f;
    return 1.0f - (f32)g_CutsceneFade->layer->rgba[3] / 255.0f;
}
RE_HOOK(0x00432C0A, Cutscene_GetFadeProgress);

RE_FUNC(0x0046E464, u16, __cdecl, List_First, (u16 list, void* iter));
RE_FUNC(0x0046E051, void, __cdecl, Obj_Delete, (u16 id));
RE_FUNC(0x0042E792, void, __cdecl, Cutscene_StartWingRot, (void));

// 0042ed6e: delete every object of list `list`
void __cdecl Cutscene_FreeList(s32 list)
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
void __cdecl Cutscene_ClearSlots(void)
{
    for (u16 i = 0; i < 0x10; i++) {
        *(u8*)(0x006465C2 + (u32)i * 0x14) = 0;
        *(u32*)(0x006465B0 + (u32)i * 0x14) = 0;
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
void __cdecl Cutscene_LinkNode(CsNode* list, CsNode* node)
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
s16 __cdecl Cutscene_FindGroup(u32 id)
{
    s16 group = -1;
    const u16* table = (const u16*)0x005ECE10;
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
void __cdecl Cutscene_AllocSlot(u16 id, f32 t, u32 a, u32 b)
{
    for (u16 i = 0; i < 0x10; i++) {
        u8* slot = (u8*)0x006465B0 + (u32)i * 0x14;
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
u8 __cdecl Cutscene_FindNode(void** model, const char* name, s32 flag)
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
u8 __cdecl Cutscene_IsPlayable(u8 level, u8 type)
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
void __cdecl Cutscene_FindFreeMissile(const void* m)
{
    for (u32 i = 0; i < 0x40; i++) {
        u8* slot = (u8*)0x006468B8 + i * 0x30;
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
void __cdecl Cutscene_InitYWing(s8 level, s8 type)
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
    hal_MtxAddTranslation(m, 0.0f, 0.09f, 0.49f);
    hal_MtxMulQuat(m, q);
    hal_MtxAddTranslation(m, pos[0], pos[1], pos[2]);
}
RE_HOOK(0x0042F09F, Cutscene_UpdateYWing);

// 00431201: free the object list held in slot `idx` (0x13c bytes per slot, list id at +0xb8
// of the table at 00647630) together with its first emitter
void __cdecl Cutscene_SendListMessage(u32 idx)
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
void __cdecl Cutscene_ClearMissiles(void)
{
    for (u32 i = 0; i < 0x40; i++)
        *(u32*)((u8*)0x006468B8 + i * 0x30) = 0;
}
RE_HOOK(0x0042FF1A, Cutscene_ClearMissiles);

RE_FUNC(0x0056A0F0, u32, __fastcall, hal_GetFrameTiming, (HalFrameTiming* out));
RE_FUNC(0x0059E3D0, double, __cdecl, crt_fmod, (double x, double y));

// 00431c20: like Frontend_GetFrameDelta but without the upper clamp (floor of 1/60 only)
f32 __cdecl Cutscene_GetFrameTime(void)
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
    Model_ProjectLighting((u8*)a, m, p, scale, (u16*)0x00646718, (HalVec3*)0x006462A0);
}
RE_HOOK(0x00431CBB, Cutscene_ProjectPoint);
