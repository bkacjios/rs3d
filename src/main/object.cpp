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
    if (g_modelSimpleBlocks == nullptr)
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
            if (g_modelDir[e].block != nullptr)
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
        return nullptr;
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
    for (int lod = 0; lod < 4 && def->lod[lod] != nullptr; lod++) {
        u32* entry = (u32*)def->lod[lod];
        for (u32 n = *(u16*)def->lod[lod]; (s32)n > 0; n--) {
            while (true) {
                entry++;
                HalObject* obj = (HalObject*)*entry;
                if (obj == nullptr)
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
    if (inst != nullptr) {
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
    if (table == nullptr || table[1] > def->skeleton[1])
        return;
    u16 numNodes = def->skeleton[0];
    u32* copy = (u32*)((u8*)inst + 0xc + numNodes * 0x4c);
    u32* src = (u32*)table;
    ModelNode* node = InstNode(inst, 0);
    for (int i = 0; src++, i < (int)numNodes; i++) {
        if (*src == 0) {
            node->objects = nullptr;
        } else {
            node->objects = copy;
            u32* prev = nullptr;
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
    if (e == nullptr)
        return nullptr;
    for (; *e != '\0'; e += 10) {
        for (int i = 0; i < 9 && e[i] == name[i]; i++) {
            if (name[i] == '\0') {
                u8 node = (u8)e[9];
                if (outInfo != nullptr)
                    *outInfo = *(void**)((u8*)Def(inst)->skeleton + 8 + node * 8);
                return InstNode(inst, node);
            }
        }
    }
    return nullptr;
}
RE_HOOK(0x00471C50, Model_FindNode);

// 00471cfc
void* __cdecl Model_FindNamed2C(ModelInst* inst, char* name)
{
    u32* e = (u32*)Def(inst)->names2C;
    if (e == nullptr)
        return nullptr;
    for (; *e != 0; e += 3) {
        const char* n = (const char*)(e + 1);
        for (u32 i = 0; i < 7 && n[i] == name[i]; i++) {
            if (name[i] == '\0')
                return e;
        }
    }
    return nullptr;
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
    for (HalObject* o = (HalObject*)objList; o != nullptr; o = o->next)
        o->flags = (o->flags & ~clear) | set;
}
RE_HOOK(0x0047253E, HalObjList_SetFlags);

// 00472574: node layout here: +0 next sibling, +0xc first child, +0x10 object list.
void __cdecl HalNodeTree_SetFlags(void* node, u32 set, u32 clear)
{
    for (u32* n = (u32*)node; n != nullptr; n = (u32*)n[0]) {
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
    if (inst == nullptr)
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
    for (u32* mesh = (u32*)((HalObject*)obj)->prims; mesh != nullptr; mesh = (u32*)mesh[0]) {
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
    if (index != nullptr)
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
    if (mtx == nullptr || useMtx == 0) {
        ModelNode* node = InstNode(inst, (u8)g[6]);
        if (node->parent == nullptr) {
            if (mtx == nullptr) {
                m = &node->local;
            } else {
                m = mtx;
                hal_MemCopy(mtx, &node->local, 0x30);
            }
        } else {
            u32 flip = 0;   // the original reuses a leftover counter; only the parity differs
            HalMatrix* acc = &node->local;
            m = acc;
            while ((node = node->parent) != nullptr) {
                if (node->parent == nullptr && mtx != nullptr) {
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
    if (name == nullptr) {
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
    if (name != nullptr)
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
            return nullptr;
        if (Locator_NameIs(g, name))
            break;
        g = Locator_NextGroup(g);
    }
    return (ModelLocator*)(g + sub * 0x24 + 8);
}
RE_HOOK(0x00472398, Model_GetLocatorRaw);
