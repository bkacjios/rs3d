// Object frames and model instances (src/main/object.c, 0x0046f260..0x004730ec).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/sim.md.
//
// "object.c" in the original is the model side of an object: ObjFrame (position + forward/up
// vectors) and the model packages ("opkg": .HMT materials + .HOB models) with their instances.
// Not decompiled yet here: Model_LoadPackage, Model_CreateInst/CloneSingleInst, Model_Draw*,
// relocation and tint helpers (they stay original).
#include "simulation/object.h"
#include "simulation/extern.h"
#include "simulation/sim.h"
#include <string.h>

#define g_modelBuckets      RE_ARRAY(0x0064B240, u16)
#define g_modelEvenCount    RE_GLOBAL(0x0064B274, s32)
#define g_modelSimpleBlocks RE_GLOBAL(0x0064B278, u8*)
#define g_modelDirFree      RE_GLOBAL(0x0064B27C, u16)
#define g_modelOddCount     RE_GLOBAL(0x0064B280, s32)
#define g_modelDir          RE_ARRAY(0x0064B288, ModelDirEntry)
#define g_modelSimpleFree   RE_GLOBAL(0x0064B708, s32)
#define g_modelSimpleStack  RE_ARRAY(0x0064B710, u8)
#define g_modelSimpleUsed   RE_GLOBAL(0x00704CCC, s32)
#define g_SphereFreeCount   RE_GLOBAL(0x007079E0, u16)  // s32 in platform's globals; used as u16
#define g_sphereSlotStack   RE_ARRAY(0x00707A00, u8)

#define k_snapEpsilon       RE_GLOBAL(0x005C0398, double)  // 1e-7
#define k_radToDeg          RE_GLOBAL(0x005C03A0, f32)

RE_FUNC(0x00568130, double, __stdcall, hal_Atan2, (f32 y, f32 x));  // radians
RE_FUNC(0x0056E970, u8, __fastcall, hal_UncacheObject, (void* obj));

static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\object.c";
static const u16 ODIR_END = 0xffff;
static const int NUM_BUCKETS = 25;

// ---------------------------------------------------------------------------------------------
// Frames

// 0046f260: rotation columns are (right, up, fwd) with right = up x fwd; all scaled.
void __cdecl Frame_ToMatrix(HalMatrix* out, ObjFrame* f, f32 scale)
{
    out->m[0] = (f->up.y * f->fwd.z - f->up.z * f->fwd.y) * scale;
    out->m[3] = (f->up.z * f->fwd.x - f->up.x * f->fwd.z) * scale;
    out->m[6] = (f->up.x * f->fwd.y - f->up.y * f->fwd.x) * scale;
    out->m[1] = f->up.x * scale;
    out->m[4] = f->up.y * scale;
    out->m[7] = f->up.z * scale;
    out->m[2] = f->fwd.x * scale;
    out->m[5] = f->fwd.y * scale;
    out->m[8] = f->fwd.z * scale;
    out->t = f->pos;
}
RE_HOOK(0x0046F260, Frame_ToMatrix);

// 0046f34a: same with a scale per axis (x scales right, y up, z fwd).
void __cdecl Frame_ToMatrixScaled(HalMatrix* out, ObjFrame* f, HalVec3* scale)
{
    out->m[0] = (f->up.y * f->fwd.z - f->up.z * f->fwd.y) * scale->x;
    out->m[3] = (f->up.z * f->fwd.x - f->up.x * f->fwd.z) * scale->x;
    out->m[6] = (f->up.x * f->fwd.y - f->up.y * f->fwd.x) * scale->x;
    out->m[1] = f->up.x * scale->y;
    out->m[4] = f->up.y * scale->y;
    out->m[7] = f->up.z * scale->y;
    out->m[2] = f->fwd.x * scale->z;
    out->m[5] = f->fwd.y * scale->z;
    out->m[8] = f->fwd.z * scale->z;
    out->t = f->pos;
}
RE_HOOK(0x0046F34A, Frame_ToMatrixScaled);

// 0046f44c
void __cdecl Frame_FromMatrix(ObjFrame* out, HalMatrix* m)
{
    out->pos = m->t;
    out->fwd.x = m->m[2];
    out->fwd.y = m->m[5];
    out->fwd.z = m->m[8];
    out->up.x = m->m[1];
    out->up.y = m->m[4];
    out->up.z = m->m[7];
    Frame_Orthonormalize(out);
}
RE_HOOK(0x0046F44C, Frame_FromMatrix);

// 0046f4c8: fwd keeps its direction; up is made perpendicular to it.
void __cdecl Frame_Orthonormalize(ObjFrame* f)
{
    HalVec3 right;
    hal_VecNormalize(&f->fwd);
    hal_VecCross(&right, &f->up, &f->fwd);
    hal_VecNormalize(&right);
    hal_VecCross(&f->up, &f->fwd, &right);
}
RE_HOOK(0x0046F4C8, Frame_Orthonormalize);

// 0046f513: also flushes tiny components to exactly 0.
void __cdecl Frame_OrthonormalizeSnap(ObjFrame* f)
{
    Frame_Orthonormalize(f);
    f32* c = &f->fwd.x;
    for (int i = 0; i < 6; i++) {
        if (crt_fabs(c[i]) < k_snapEpsilon)
            c[i] = 0.0f;
    }
}
RE_HOOK(0x0046F513, Frame_OrthonormalizeSnap);

// 0046f626: orientation from Euler angles in degrees, R = RotX(rx) * RotY(ry) * RotZ(rz).
void __cdecl Frame_SetRotation(ObjFrame* f, f32 rx, f32 ry, f32 rz)
{
    HalMatrix m;
    hal_MtxSetRotX(&m, rx);
    hal_MtxRotateY(&m, ry);
    hal_MtxRotateZ(&m, rz);
    f->fwd.x = m.m[2];
    f->fwd.y = m.m[5];
    f->fwd.z = m.m[8];
    f->up.x = m.m[1];
    f->up.y = m.m[4];
    f->up.z = m.m[7];
}
RE_HOOK(0x0046F626, Frame_SetRotation);

// 0046f68a: out = {pitch, yaw, roll} in degrees; roll is only 0 or 180 (upside down).
void __cdecl Frame_GetEuler(ObjFrame* f, f32* out)
{
    HalMatrix m;
    HalVec3 fwd, up;
    out[1] = (f32)(hal_Atan2(f->fwd.x, f->fwd.z) * k_radToDeg);
    hal_MtxSetRotY(&m, -out[1]);
    hal_MtxTransformPoint(&m, &f->fwd, &fwd);
    hal_MtxTransformPoint(&m, &f->up, &up);
    fwd.x = 0.0f;
    out[0] = (f32)(-hal_Atan2(fwd.y, fwd.z) * k_radToDeg);
    hal_MtxSetRotX(&m, -out[0]);
    hal_MtxTransformPoint(&m, &up, &fwd);
    if (fwd.y < 0.0f) {
        out[2] = 180.0f;
        out[0] = -out[0];
        out[1] = -out[1];
    } else {
        out[2] = 0.0f;
    }
}
RE_HOOK(0x0046F68A, Frame_GetEuler);

// 0046f76e: axis-aligned box test; box+0x10 = min corner, box+0x28 = size.
s32 __cdecl Box_ContainsPoint(HalVec3* p, void* box, s32 ignoreY)
{
    const f32* min = (const f32*)((u8*)box + 0x10);
    const f32* size = (const f32*)((u8*)box + 0x28);
    if (p->x < min[0] || p->x > min[0] + size[0])
        return 0;
    if (p->z < min[2] || p->z > min[2] + size[2])
        return 0;
    if (ignoreY == 0) {
        if (p->y < min[1] || p->y > min[1] + size[1])
            return 0;
    }
    return 1;
}
RE_HOOK(0x0046F76E, Box_ContainsPoint);

// ---------------------------------------------------------------------------------------------
// Model directory

// 0046f820
void __cdecl Model_InitSystem()
{
    for (int i = 0; i < 0x60; i++)
        g_modelDir[i].next = (u16)(i + 1);
    g_modelDir[0x5f].next = ODIR_END;
    for (int i = 0; i < NUM_BUCKETS; i++)
        g_modelBuckets[i] = ODIR_END;
    for (int i = 0; i < 0x80; i++)
        g_sphereSlotStack[i] = (u8)(i + 1);
    g_SphereFreeCount = 0x7f;
    g_modelDirFree = 0;
    g_modelOddCount = 0;
    g_modelEvenCount = 0;
    g_modelSimpleBlocks = (u8*)gsys_malloc(0x60 * 0x9c, 0);
    if (g_modelSimpleBlocks == NULL)
        Assert_Fail("simple_blocks != NULL", kFile, 0x87);
    for (int i = 0; i < 0x60; i++)
        g_modelSimpleStack[i] = (u8)i;
    g_modelSimpleFree = 0x60;
    g_modelSimpleUsed = 0;
}
RE_HOOK(0x0046F820, Model_InitSystem);

// 0046f942: frees every loaded package (entries keep pointing at the freed defs; the directory
// is rebuilt by Model_InitSystem). Quirk kept: entries are not returned to the free list.
void __cdecl Model_FreeAll()
{
    for (int b = 0; b < NUM_BUCKETS; b++) {
        while (g_modelBuckets[b] != ODIR_END) {
            u16 e = g_modelBuckets[b];
            if (g_modelDir[e].block != NULL)
                gsys_free(g_modelDir[e].block);
            g_modelBuckets[b] = g_modelDir[e].next;
        }
    }
}
RE_HOOK(0x0046F942, Model_FreeAll);

// Hash: sum of the (signed) name characters modulo 25.
static u16 Model_Lookup(const char* name)
{
    int sum = 0;
    for (u32 i = 0; name[i] != '\0'; i++)
        sum += (s8)name[i];
    u16 e = g_modelBuckets[sum % NUM_BUCKETS];
    while (e != ODIR_END) {
        const char* defName = ((ModelDef*)g_modelDir[e].def)->name;
        int i = 0;
        while (i < 16 && name[i] != '\0' && name[i] == defName[i])
            i++;
        if (name[i] == defName[i])
            break;
        e = g_modelDir[e].next;
    }
    return e;
}

// 004705eb
s32 __cdecl Model_Exists(char* name)
{
    return Model_Lookup(name) != ODIR_END;
}
RE_HOOK(0x004705EB, Model_Exists);

// 0047136c
ModelDef* __cdecl Model_FindPooledDef(char* name)
{
    u16 e = Model_Lookup(name);
    if (e == ODIR_END || (((ModelDef*)g_modelDir[e].def)->flags & 1) == 0)
        return NULL;
    return (ModelDef*)g_modelDir[e].def;
}
RE_HOOK(0x0047136C, Model_FindPooledDef);

// ---------------------------------------------------------------------------------------------
// Instances

static inline ModelDef* Def(ModelInst* inst) { return (ModelDef*)inst->def; }
static inline ModelNode* InstNode(ModelInst* inst, int i)
{
    return (ModelNode*)((u8*)inst + 0xc + i * 0x4c);
}

// 004710e0
void __cdecl Model_FreeInst(ModelInst* inst)
{
    ModelDef* def = Def(inst);
    if ((inst->flags & 0x1000) == 0) {
        def->refCount--;
        if (def->refCount == 0)
            Model_UncacheDef(def);
    }
    if (inst->sphereSlot != 0) {
        g_SphereFreeCount++;
        g_sphereSlotStack[g_SphereFreeCount] = inst->sphereSlot;
    }
    if (inst->flags & 0x80)
        g_modelEvenCount--;
    if (inst->flags & 0x100)
        g_modelOddCount--;
    if ((inst->flags & 4) == 0) {
        if ((inst->flags & 1) == 0 || (inst->flags & 0x1000) != 0)
            gsys_free(inst);
    } else {
        g_modelSimpleStack[g_modelSimpleFree] = (u8)(((u8*)inst - g_modelSimpleBlocks) / 0x9c);
        g_modelSimpleFree++;
        g_modelSimpleUsed--;
    }
}
RE_HOOK(0x004710E0, Model_FreeInst);

// 0047121d: drops the compiled display lists of every object of every LOD.
void __cdecl Model_UncacheDef(ModelDef* def)
{
    for (int lod = 0; lod < 4 && def->lod[lod] != NULL; lod++) {
        u32* entry = (u32*)def->lod[lod];
        for (u32 n = *(u16*)def->lod[lod]; (s32)n > 0; n--) {
            while (true) {
                entry++;
                HalObject* obj = (HalObject*)*entry;
                if (obj == NULL)
                    break;
                if (obj->flags & 0x10) {
                    hal_UncacheObject(obj);
                    obj->flags |= 8;
                }
            }
        }
    }
}
RE_HOOK(0x0047121D, Model_UncacheDef);

// 004712d5
void __cdecl Model_Uncache(ModelInst* inst)
{
    if (inst != NULL) {
        Model_UncacheDef(Def(inst));
        return;
    }
    for (int b = 0; b < NUM_BUCKETS; b++) {
        for (u16 e = g_modelBuckets[b]; e != ODIR_END; e = g_modelDir[e].next) {
            if ((((ModelDef*)g_modelDir[e].def)->flags & 2) == 0)
                Model_UncacheDef((ModelDef*)g_modelDir[e].def);
        }
    }
}
RE_HOOK(0x004712D5, Model_Uncache);

// 0047147e: relinks each node's object chain to the objects of LOD `lod`. The object copies
// (0x44 bytes each) follow the node records; the LOD table lists, per node, a 0-terminated run of
// source objects.
void __cdecl Model_SetLod(ModelInst* inst, s32 lod)
{
    ModelDef* def = Def(inst);
    u16* table = (u16*)def->lod[lod];
    if (table == NULL || table[1] > def->skeleton[1])
        return;
    u16 numNodes = def->skeleton[0];
    u32* copy = (u32*)((u8*)inst + 0xc + numNodes * 0x4c);
    u32* src = (u32*)table;
    ModelNode* node = InstNode(inst, 0);
    for (int i = 0; src++, i < (int)numNodes; i++) {
        if (*src == 0) {
            node->objects = NULL;
        } else {
            node->objects = copy;
            u32* prev = NULL;
            do {
                copy[0] = src[1] == 0 ? 0 : (u32)(copy + 0x11);   // next
                copy[1] = (u32)prev;
                copy[2] = *src;                                    // source object
                prev = copy;
                copy += 0x11;
                src++;
            } while (*src != 0);
        }
        node = (ModelNode*)((u8*)node + 0x4c);
    }
    inst->lod = (u8)lod;
}
RE_HOOK(0x0047147E, Model_SetLod);

// 00471c01
void __cdecl Model_ReleaseSphereSlot(ModelInst* inst)
{
    if (inst->sphereSlot != 0 && (inst->flags & 0x20) == 0) {
        g_SphereFreeCount++;
        g_sphereSlotStack[g_SphereFreeCount] = inst->sphereSlot;
        inst->sphereSlot = 0;
    }
}
RE_HOOK(0x00471C01, Model_ReleaseSphereSlot);

// 00471c50: node by name (table of {char name[9], u8 node}).
ModelNode* __cdecl Model_FindNode(ModelInst* inst, char* name, void** outInfo)
{
    const char* e = (const char*)Def(inst)->nodeNames;
    if (e == NULL)
        return NULL;
    for (; *e != '\0'; e += 10) {
        for (int i = 0; i < 9 && e[i] == name[i]; i++) {
            if (name[i] == '\0') {
                u8 node = (u8)e[9];
                if (outInfo != NULL)
                    *outInfo = *(void**)((u8*)Def(inst)->skeleton + 8 + node * 8);
                return InstNode(inst, node);
            }
        }
    }
    return NULL;
}
RE_HOOK(0x00471C50, Model_FindNode);

// 00471cfc
void* __cdecl Model_FindNamed2C(ModelInst* inst, char* name)
{
    u32* e = (u32*)Def(inst)->names2C;
    if (e == NULL)
        return NULL;
    for (; *e != 0; e += 3) {
        const char* n = (const char*)(e + 1);
        for (u32 i = 0; i < 7 && n[i] == name[i]; i++) {
            if (name[i] == '\0')
                return e;
        }
    }
    return NULL;
}
RE_HOOK(0x00471CFC, Model_FindNamed2C);

// 00471d73
f32 __cdecl Model_GetRadius(ModelInst* inst)
{
    return Def(inst)->radius;
}
RE_HOOK(0x00471D73, Model_GetRadius);

// 0047253e
void __cdecl HalObjList_SetFlags(void* objList, u32 set, u32 clear)
{
    for (HalObject* o = (HalObject*)objList; o != NULL; o = o->next)
        o->flags = (o->flags & ~clear) | set;
}
RE_HOOK(0x0047253E, HalObjList_SetFlags);

// 00472574: node layout here: +0 next sibling, +0xc first child, +0x10 object list.
void __cdecl HalNodeTree_SetFlags(void* node, u32 set, u32 clear)
{
    for (u32* n = (u32*)node; n != NULL; n = (u32*)n[0]) {
        if (n[4] != 0)
            HalObjList_SetFlags((void*)n[4], set, clear);
        if (n[3] != 0)
            HalNodeTree_SetFlags((void*)n[3], set, clear);
    }
}
RE_HOOK(0x00472574, HalNodeTree_SetFlags);

// 00471d89
void __cdecl Model_SetDrawFlags(ModelInst* inst, void* objList, u32 set, u32 clear)
{
    if (inst == NULL)
        HalObjList_SetFlags(objList, set, clear);
    else
        HalNodeTree_SetFlags(Def(inst)->root, set, clear);
}
RE_HOOK(0x00471D89, Model_SetDrawFlags);

// 00471dcc: primitives are variable-sized records: size in bits 22..27 of word 1 (in dwords),
// material id in the high half of word 2.
void __cdecl Model_RemapMaterial(void* obj, u16 from, s32 to)
{
    // obj->prims is a chain of meshes: +0 next, +8 first primitive, +0xc primitive count.
    for (u32* mesh = (u32*)((HalObject*)obj)->prims; mesh != NULL; mesh = (u32*)mesh[0]) {
        u8* prim = (u8*)mesh[2];
        for (s32 n = (s32)mesh[3]; n > 0; n--) {
            u32* p = (u32*)prim;
            if (from == 0xffff || (p[2] >> 16) == from)
                p[2] = (p[2] & 0xffff) | ((u32)to << 16);
            prim += (p[1] & 0x3f000000) >> 22;
        }
    }
}
RE_HOOK(0x00471DCC, Model_RemapMaterial);

// Locator groups: {char name[6], u8 node, u8 count, ModelLocator[count]} back to back, "" ends.
static inline const char* Locator_NextGroup(const char* g)
{
    return g + (u8)g[7] * 0x24 + 8;
}

static inline bool Locator_NameIs(const char* g, const char* name)
{
    int i = 0;
    while (i < 6 && g[i] == name[i] && name[i] != '\0')
        i++;
    return g[i] == name[i] && name[i] == '\0';
}

// 00471e76: number of locators in the group (0 if absent); index receives the group index.
u8 __cdecl Model_FindLocator(ModelInst* inst, char* name, s32* index)
{
    const char* g = Def(inst)->locators;
    s32 i = 0;
    while (true) {
        if (*g == '\0')
            return 0;
        if (Locator_NameIs(g, name))
            break;
        g = Locator_NextGroup(g);
        i++;
    }
    if (index != NULL)
        *index = i;
    return (u8)g[7];
}
RE_HOOK(0x00471E76, Model_FindLocator);

// World-of-model matrix of the locator's node: the node's local matrix times its parents'. Uses
// two scratch matrices alternately; the last product goes to mtx when given.
static void Locator_Resolve(ModelInst* inst, const char* g, s32 sub, ObjFrame* out, HalMatrix* mtx,
                            s32 useMtx)
{
    if ((s32)(u8)g[7] <= sub)
        sub = (u8)g[7] - 1;
    ModelLocator* loc = (ModelLocator*)(g + sub * 0x24 + 8);
    HalMatrix scratch[2];
    HalMatrix* m;
    if (mtx == NULL || useMtx == 0) {
        ModelNode* node = InstNode(inst, (u8)g[6]);
        if (node->parent == NULL) {
            if (mtx == NULL) {
                m = &node->local;
            } else {
                m = mtx;
                hal_MemCopy(mtx, &node->local, 0x30);
            }
        } else {
            u32 flip = 0;   // the original reuses a leftover counter; only the parity differs
            HalMatrix* acc = &node->local;
            m = acc;
            while ((node = node->parent) != NULL) {
                if (node->parent == NULL && mtx != NULL) {
                    m = mtx;
                } else {
                    flip++;
                    m = &scratch[flip & 1];
                }
                hal_MtxMul(&node->local, acc, m);
                acc = m;
            }
        }
    } else {
        m = mtx;    // caller supplies the node matrix
    }
    hal_MtxTransformPoint(m, &loc->pos, &out->pos);
    hal_MtxRotateVector(m, &loc->fwd, &out->fwd);
    hal_VecNormalize(&out->fwd);
    hal_MtxRotateVector(m, &loc->up, &out->up);
    hal_VecNormalize(&out->up);
}

// 00471f3f
s32 __cdecl Model_GetLocator(ModelInst* inst, char* name, s32 sub, ObjFrame* out, HalMatrix* mtx,
                             s32 useMtx)
{
    const char* g = Def(inst)->locators;
    while (true) {
        if (*g == '\0')
            return 0;
        if (Locator_NameIs(g, name))
            break;
        g = Locator_NextGroup(g);
    }
    Locator_Resolve(inst, g, sub, out, mtx, useMtx);
    return 1;
}
RE_HOOK(0x00471F3F, Model_GetLocator);

// 0047213f: name NULL selects the group by *index; otherwise the group's index is stored there.
s32 __cdecl Model_GetLocatorEx(ModelInst* inst, char* name, s32 sub, s32* index, ObjFrame* out,
                               HalMatrix* mtx, s32 useMtx)
{
    const char* g = Def(inst)->locators;
    s32 i = 0;
    if (name == NULL) {
        for (i = *index; i > 0; i--)
            g = Locator_NextGroup(g);
    } else {
        while (true) {
            if (*g == '\0')
                return 0;
            if (Locator_NameIs(g, name))
                break;
            i++;
            g = Locator_NextGroup(g);
        }
    }
    Locator_Resolve(inst, g, sub, out, mtx, useMtx);
    if (name != NULL)
        *index = i;
    return 1;
}
RE_HOOK(0x0047213F, Model_GetLocatorEx);

// 00472398
ModelLocator* __cdecl Model_GetLocatorRaw(ModelInst* inst, char* name, s32 sub)
{
    const char* g = Def(inst)->locators;
    while (true) {
        if (*g == '\0')
            return NULL;
        if (Locator_NameIs(g, name))
            break;
        g = Locator_NextGroup(g);
    }
    return (ModelLocator*)(g + sub * 0x24 + 8);
}
RE_HOOK(0x00472398, Model_GetLocatorRaw);

// ---------------------------------------------------------------------------------------------
// Instance helpers (round 19)

RE_FUNC(0x0056B4B0, u32, __fastcall, obj_CompileObject, (HalObject* obj, HalMatrix* parent, void* view));
RE_FUNC(0x0056E960, void, __fastcall, obj_ClearObjectViewFlags, (HalObject* obj));
RE_FUNC(0x00569100, u32, __fastcall, obj_SphereInView,
        (void* view, HalMatrix* m, HalVec3* center, f32 radius, f32* outDepth));

// Locator iterator (Model_LocatorIterFirst/Next): the group name, its locator count and the
// next group. Quirk kept: the name is copied with strcpy, so a 6-character group name runs on
// into the node and count bytes (count is rewritten right after).
typedef struct LocatorIter {
    char        name[6];    // +0x00
    u16         count;      // +0x06
    const char* next;       // +0x08 next group, NULL when done
} LocatorIter;

// 004719a6: sphere test of the frame position against the view; inst is unused.
u8 __cdecl Model_IsVisible(void* view, ModelInst* inst, ObjFrame* frame, f32 scale)
{
    (void)inst;
    f32 depth;
    return (u8)obj_SphereInView(view, NULL, (HalVec3*)frame, scale, &depth);
}
RE_HOOK(0x004719A6, Model_IsVisible);

// 0046f9ba: compiles the display lists of every object in the node tree (siblings and
// children) except those in skipList, whose 12-byte entries start with the object pointer
// and end with a NULL entry.
void __cdecl Model_CompileNodeTree(HalNode* node, void** skipList)
{
    for (; node != NULL; node = node->next) {
        for (HalObject* obj = node->objects; obj != NULL; obj = obj->next) {
            s32 i = 0;
            while (skipList[i * 3] != NULL && obj != skipList[i * 3])
                i++;
            if (skipList[i * 3] == NULL)
                obj_CompileObject(obj, NULL, NULL);
        }
        if (node->children != NULL)
            Model_CompileNodeTree(node->children, skipList);
    }
}
RE_HOOK(0x0046F9BA, Model_CompileNodeTree);

// Single-object instance (0x9c bytes): ModelInst header, one node at +0x0c, one HalObject at
// +0x58 that shares the model's first object (source).
#define SINST_NODE(i)   ((HalNode*)((u8*)(i) + 0x0c))
#define SINST_OBJ(i)    ((HalObject*)((u8*)(i) + 0x58))

// 00470b6f: buf may be NULL (allocated). Bumps the model's reference count.
ModelInst* __cdecl Model_CreateSingleInst(ModelDef* def, ModelInst* buf)
{
    ModelInst* inst = buf;
    if (inst == NULL) {
        inst = gsys_malloc(0x9c, 0);
        if (inst == NULL)
            Assert_Fail("in != NULL", kFile, 0x2a8);
    }
    inst->def = def;
    def->refCount++;
    inst->lodDist = NULL;
    inst->flags = 1;
    inst->lod = 0;
    inst->sphereSlot = 0;
    HalNode* node = SINST_NODE(inst);   // its next/prev are the instance's draw links
    node->children = NULL;
    node->unk_08 = 0;
    node->next = NULL;
    node->prev = NULL;
    node->objects = SINST_OBJ(inst);
    node->unk_14 = 0;
    HalObject* obj = SINST_OBJ(inst);
    obj->unk_04 = 0;
    obj->next = NULL;
    obj->source = ((HalObject**)def->lod[0])[1];
    obj->flags = 4;
    obj_ClearObjectViewFlags(obj);
    return inst;
}
RE_HOOK(0x00470B6F, Model_CreateSingleInst);

// 00470c63: private copy of the model's first object (its size is stored in the dword before
// it), with the mesh pointers moved into the copy; NULL if no model has that name.
ModelInst* __cdecl Model_CloneSingleInst(char* name)
{
    u16 e = Model_Lookup(name);
    if (e == ODIR_END)
        return NULL;
    ModelDef* def = (ModelDef*)g_modelDir[e].def;
    u8* src = ((u8**)def->lod[0])[1];
    u32 size = ((u32*)src)[-1];
    ModelInst* inst = gsys_malloc(size + 0x58, 0);
    if (inst == NULL)
        Assert_Fail("in != NULL", kFile, 0x2de);
    HalObject* obj = SINST_OBJ(inst);
    hal_MemCopy(obj, src, size);
    inst->def = g_modelDir[e].def;
    inst->lodDist = NULL;
    inst->flags = 0x1001;
    inst->lod = 0;
    inst->sphereSlot = 0;
    HalNode* node = SINST_NODE(inst);
    node->children = NULL;
    node->unk_08 = 0;
    node->next = NULL;
    node->prev = NULL;
    node->objects = obj;
    node->unk_14 = 0;
    obj->unk_04 = 0;
    obj->next = NULL;
    obj->flags &= ~8u;
    // Relocate the mesh header and its polygon pointer from src into the copy (not a refCount
    // bump: the original does not touch def->refCount here).
    obj->prims = (u8*)inst + 0x58 + ((u8*)obj->prims - src);
    HalMesh* mesh = obj->prims;
    mesh->polys = (u32*)((u8*)inst + 0x58 + ((u8*)mesh->polys - src));
    obj_ClearObjectViewFlags(obj);
    return inst;
}
RE_HOOK(0x00470C63, Model_CloneSingleInst);

// 00470e81: vertex colours of a cloned single object = the model's colours * rgba / 255
// (8.8 fixed point). Polygon flag 0x10: three colours (0x8: four, the fourth from colour 0).
void __cdecl Model_TintInst(ModelInst* inst, u8* rgba)
{
    s32 k[4];
    for (int c = 0; c < 4; c++)
        k[c] = ((s32)rgba[c] << 8) / 0xff;
    HalMesh* mesh = SINST_NODE(inst)->objects->prims;
    u8* dst = (u8*)mesh->polys;
    HalNode* root = Def(inst)->root;
    u8* src = (u8*)((HalMesh*)root->objects->prims)->polys;
    for (s32 n = (s32)mesh->numPolys; n > 0; n--) {
        u32 ofs = (((u32*)dst)[1] & 0x3f000) >> 10;
        u8* d = dst + ofs;
        u8* s = src + ofs;
        for (int c = 0; c < 4; c++)
            d[c] = (u8)((s[c] * k[c]) >> 8);
        if (*(u32*)dst & 0x10) {
            for (int c = 0; c < 8; c++)
                d[4 + c] = (u8)((s[4 + c] * k[c & 3]) >> 8);
            if (*(u32*)dst & 8) {
                for (int c = 0; c < 4; c++)
                    d[0xc + c] = (u8)((s[c] * k[c]) >> 8);
            }
        }
        u32 len = (((u32*)dst)[1] & 0x3f000000) >> 22;
        dst += len;
        src += len;
    }
}
RE_HOOK(0x00470E81, Model_TintInst);

// One colour channel times a float tint, clamped to 0..255 (NaN gives 0, as the x87 compare).
static u8 Tint_Channel(u8 c, f32 t)
{
    f32 v = (f32)c * t;
    if (!(v >= 0.0f))
        return 0;
    if (!(v < 256.0f))
        return 255;
    return (u8)(s32)v;
}

// 004729d4: multiplies the vertex colours (rgb only) of every mesh polygon in the object list
// by tint[3] in place.
void __cdecl Model_TintObjects(HalObject* objList, f32* tint)
{
    for (HalObject* obj = objList; obj != NULL; obj = obj->next) {
        for (HalMesh* mesh = obj->prims; mesh != NULL; mesh = mesh->next) {
            if (mesh->polys == NULL)
                continue;
            u32* p = mesh->polys;
            for (u32 i = 0; i < mesh->numPolys; i++) {
                u8* d = (u8*)p + ((p[1] & 0x3f000) >> 10);
                if ((p[0] & 0x10) == 0) {
                    for (int c = 0; c < 3; c++)
                        d[c] = Tint_Channel(d[c], tint[c]);
                } else {
                    for (int v = 0; v < 3; v++)
                        for (int c = 0; c < 3; c++)
                            d[v * 4 + c] = Tint_Channel(d[v * 4 + c], tint[c]);
                    if (p[0] & 8) {
                        for (int c = 0; c < 3; c++)
                            d[0xc + c] = Tint_Channel(d[0xc + c], tint[c]);
                    }
                }
                p = (u32*)((u8*)p + ((p[1] & 0x3f000000) >> 22));
            }
        }
    }
}
RE_HOOK(0x004729D4, Model_TintObjects);

// 004730ec: Model_TintObjects over the node tree (siblings and children).
void __cdecl Model_TintNodes(HalNode* node, f32* tint)
{
    for (; node != NULL; node = node->next) {
        if (node->objects != NULL)
            Model_TintObjects(node->objects, tint);
        if (node->children != NULL)
            Model_TintNodes(node->children, tint);
    }
}
RE_HOOK(0x004730EC, Model_TintNodes);

// 0047244e: first locator group of the instance's model; 0 if it has none.
u8 __cdecl Model_LocatorIterFirst(ModelInst* inst, LocatorIter* it)
{
    it->next = NULL;
    it->name[0] = '\0';
    it->count = 0;
    const char* g = Def(inst)->locators;
    if (g == NULL || *g == '\0')
        return 0;
    strcpy((char*)it, g);
    it->count = (u8)g[7];
    it->next = Locator_NextGroup(g);
    return 1;
}
RE_HOOK(0x0047244E, Model_LocatorIterFirst);

// 004724c7
u8 __cdecl Model_LocatorIterNext(LocatorIter* it)
{
    const char* g = it->next;
    if (g != NULL && *g != '\0') {
        strcpy((char*)it, g);
        it->count = (u8)g[7];
        it->next = Locator_NextGroup(g);
        return 1;
    }
    it->next = NULL;
    it->name[0] = '\0';
    it->count = 0;
    return 0;
}
RE_HOOK(0x004724C7, Model_LocatorIterNext);
