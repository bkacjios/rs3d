// Object frames and model instances (src/main/object.c, 0x0046f260..0x004730ec).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/sim.md.
//
// "object.c" in the original is the model side of an object: ObjFrame (position + forward/up
// vectors) and the model packages ("opkg": .HMT materials + .HOB models) with their instances.
#include "main/object.h"
#include "main/extern.h"
#include "main/sim.h"
#ifdef RE_ENHANCEMENTS
#include "pc/option_pages.h"
#endif
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif
#include <stdio.h>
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
#define g_SphereFreeCount   RE_GLOBAL(0x007079E0, u16)  // s32 in the globals; used as u16
#define g_sphereSlotStack   RE_ARRAY(0x00707A00, u8)

#define k_snapEpsilon       RE_GLOBAL(0x005C0398, double)  // 1e-7
#define k_radToDeg          RE_GLOBAL(0x005C03A0, f32)

#ifdef __i386__
RE_FUNC(0x00568130, double, __stdcall, hal_Atan2, (f32 y, f32 x));  // radians
#else   // Math_Atan2 returns f32: not the same register as a double's here
RE_FUNC(0x00568130, f32, __stdcall, hal_Atan2, (f32 y, f32 x));
#endif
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

#ifdef RE_EDITOR
// Not original: the editor's asset picker lists what Model_CreateInst can find (editor/editor.h).
void ed_ForEachLoadedModel(void (*fn)(const char* name, void* ctx), void* ctx)
{
    for (int b = 0; b < NUM_BUCKETS; b++) {
        for (u16 e = g_modelBuckets[b]; e != ODIR_END; e = g_modelDir[e].next) {
            char name[17];
            memcpy(name, ((ModelDef*)g_modelDir[e].def)->name, 16);
            name[16] = '\0';
            fn(name, ctx);
        }
    }
}
#endif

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

#ifdef RE_MODERN_RENDERER
// Ray-traced sun shadows (bgfx_glue/modern_rt.c): a model off screen casts its shadow into the view all the same. It is
// queued if a sphere over its shadow is in view: the model's moved away from the sun by 8 radii and 8 radii larger. The
// GPU leaves out its pixels; the shadow no longer comes and goes as it leaves the screen.
static int Model_ShadowInView(void* view, const HalVec3* pos, f32 scale)
{
    if (!modern_RtShadows())
        return 0;
    const f32* d = RE_GLOBAL(0x00703FE8, f32*) + 4;   // the level's light, as Shadow_Draw has it: its way through the world
    const f32 len = (f32)crt_sqrt((double)(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
    if (!(len > 0.0f))
        return 0;
    const f32 reach = 8.0f * scale / len;
    HalVec3 c = {pos->x + d[0] * reach, pos->y + d[1] * reach, pos->z + d[2] * reach};
    f32 depth;
    return (u8)obj_SphereInView(view, NULL, &c, 9.0f * scale, &depth) != 0;
}
#endif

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
    volatile f32 v = (f32)c * t;    // rounded to f32 before the truncation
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

// ---------------------------------------------------------------------------------------------
// Drawing and loading (round 19)

#define g_RenderFrameCount   RE_GLOBAL(0x00704FE4, u32)
#define g_inFrontend RE_GLOBAL(0x007041CF, u8)     // set in the frontend (g_audioDataStatic)
#define g_defaultLodDist     RE_ARRAY(0x005F9570, f32)
#define g_LevelResGroup      RE_GLOBAL(0x007051F0, s32)
#define g_GameThreadId       RE_GLOBAL(0x00704FF0, u32)
#define g_OpkgType           RE_GLOBAL(0x00704FF4, s16)

RE_FUNC(0x00568580, void, __thiscall, obj_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x005685F0, void, __thiscall, obj_MtxPreScale, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x005690D0, void, __fastcall, obj_MtxMulQuat, (HalMatrix* m, HalQuat* q));
RE_FUNC(0x005698B0, u32, __fastcall, obj_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x00469130, int, __cdecl, obj_HalveTexture, (HalTexInfo* tex));
RE_FUNC(0x00587390, u8, __stdcall, gsys_ResourceExists, (s32 group, char* name));
RE_FUNC(0x005873F0, u32, __stdcall, gsys_GetResourceLength, (s32 group, char* name));
RE_FUNC(0x00586E60, int, __stdcall, gsys_LoadResource, (u32 thread, u16* asyncStatus, s32 group, char* name, u16 flags));
RE_FUNC(0x00587500, u8, __stdcall, gsys_GetData, (u32 thread, u16* asyncStatus, int slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x005872D0, u8, __stdcall, gsys_UnloadResource, (u32 thread, int slot));

// Adds base to the file offset *p unless it is 0 (= NULL). The fields are read as pointers later,
// so the access must be allowed to alias them.
typedef u32 __attribute__((may_alias)) FileOffset;
static inline void Reloc(void* p, u32 base)
{
    FileOffset* ofs = (FileOffset*)p;
    if (*ofs != 0)
        *ofs += base;
}

// 004725d4: turns the file offsets of an object list into pointers and marks the objects as
// cacheable. Objects listed in skipList (12-byte entries, NULL-ended) keep their geometry in the
// package at `base`; the others have it at texBase (the same address unless the package was
// loaded in two parts). matMap (may be NULL) maps the file's material numbers to HAL materials.
// Quirk kept: without matMap the polygon offsets stay unrelocated.
void __cdecl Model_RelocObjects(void* obj, s32 base, s32 texBase, void* matMap, void* skipList)
{
    for (HalObject* o = (HalObject*)obj; o != NULL; o = o->next) {
        u32 geo = (u32)texBase;
        for (void** e = (void**)skipList; *e != NULL; e += 3) {
            if (*e == o) {
                geo = (u32)base;
                break;
            }
        }
        ((u32*)o)[-1] -= (u32)o - (u32)base;    // end offset -> object size
        o->flags |= 0x100008;
        Reloc(&o->next, (u32)base);
        Reloc(&o->unk_04, (u32)base);
        if (o->prims != NULL) {
            o->prims = (u8*)o->prims + geo;
            for (HalMesh* mesh = (HalMesh*)o->prims; mesh != NULL; mesh = mesh->next) {
                Reloc(&mesh->next, geo);
                Reloc(&mesh->unk_04, geo);
                if (mesh->polys != NULL && matMap != NULL) {
                    Reloc(&mesh->polys, geo);
                    u32* p = mesh->polys;
                    for (u32 i = 0; i < mesh->numPolys; i++) {
                        p[2] = (u32)((u16*)matMap)[p[2] >> 16] << 16;
                        p = (u32*)((u8*)p + ((p[1] & 0x3f000000) >> 22));
                    }
                }
            }
        }
        Reloc(&o->verts, geo);
        Reloc(&o->normals, geo);
    }
}
RE_HOOK(0x004725D4, Model_RelocObjects);

// Node of a model file: a HalNode followed by the transform its matrix is built from.
typedef struct ModelFileNode {
    HalNode node;       // +0x00
    u32     flags;      // +0x4c 1 pivot, 2 scale, 4 rot, 8 trans
    HalVec3 pivot;      // +0x50
    HalVec3 scale;      // +0x5c
    HalQuat rot;        // +0x68
    HalVec3 trans;      // +0x78
} ModelFileNode;
_Static_assert(sizeof(ModelFileNode) == 0x84, "ModelFileNode");

// 004727a4: relocates a node tree (siblings and children) with its objects, and builds each
// node's matrix: to the pivot, scale, rotate, back from the pivot plus the translation.
void __cdecl Model_RelocNodes(void* node, s32 base, s32 texBase, void* matMap, void* skipList)
{
    for (ModelFileNode* n = (ModelFileNode*)node; n != NULL; n = (ModelFileNode*)n->node.next) {
        Reloc(&n->node.next, (u32)base);
        Reloc(&n->node.prev, (u32)base);
        Reloc(&n->node.unk_08, (u32)base);
        Reloc(&n->node.children, (u32)base);
        if (n->node.objects != NULL) {
            Reloc(&n->node.objects, (u32)base);
            Model_RelocObjects(n->node.objects, base, texBase, matMap, skipList);
        }
        if (n->node.children != NULL)
            Model_RelocNodes(n->node.children, base, texBase, matMap, skipList);

        HalMatrix* m = &n->node.local;
        hal_MtxIdentity(m);
        if (n->flags & 1)
            obj_MtxAddTranslation(m, -n->pivot.x, -n->pivot.y, -n->pivot.z);
        if (n->flags & 2)
            obj_MtxPreScale(m, n->scale.x, n->scale.y, n->scale.z);
        if (n->flags & 4)
            obj_MtxMulQuat(m, &n->rot);
        if ((n->flags & 8) && (n->flags & 1))
            obj_MtxAddTranslation(m, n->trans.x + n->pivot.x, n->trans.y + n->pivot.y,
                                  n->trans.z + n->pivot.z);
        else if (n->flags & 8)
            obj_MtxAddTranslation(m, n->trans.x, n->trans.y, n->trans.z);
        else if (n->flags & 1)
            obj_MtxAddTranslation(m, n->pivot.x, n->pivot.y, n->pivot.z);
    }
}
RE_HOOK(0x004727A4, Model_RelocNodes);

// LOD for a view depth: the first switch distance beyond it, at most the last LOD the model
// has. Quirk kept: for a model with all four LODs the fifth slot looked at is nodeNames, so it
// can give LOD 4 (Model_SetLod then reads nodeNames as an object table).
static void Model_SelectLod(ModelInst* inst, ModelDef* def, f32 depth)
{
    const f32* dist = inst->lodDist;
    if (dist == NULL)
        dist = g_defaultLodDist;
    void** next = (void**)((u8*)def + 0x1c);    // &def->lod[1]
    s32 lod = 0;
#ifdef RE_ENHANCEMENTS
    if (!option_FullModels())   // Full models (video page): models no longer change as they come nearer
#endif
    while (lod < 4 && next[lod] != NULL && !(dist[lod] > depth))
        lod++;
    if (lod != (s32)inst->lod)
        Model_SetLod(inst, lod);
}

// Blinking models (inst flag 8): once per frame and model, at full detail only, toggles the
// objects between HAL flags 0x120 and 0xa0 and has them recompiled.
static void Model_Blink(ModelInst* inst, ModelDef* def)
{
    if ((inst->flags & 8) == 0 || inst->lod != 0 || def->blinkFrame > g_RenderFrameCount)
        return;
    def->blinkFrame = g_RenderFrameCount + 1;
    def->flags ^= 0x10;
    HalNodeTree_SetFlags(def->root, (def->flags & 0x10) ? 0x120 : 0xa0, 0x100000);
}

// Puts the instance at the head of the view's node list.
static void Model_LinkToView(void* view, ModelInst* inst)
{
    void** head = (void**)view;
    inst->drawNext = *head;
    if (inst->drawNext != NULL)
        ((void**)inst->drawNext)[1] = &inst->drawNext;
    inst->drawPrev = NULL;
    *head = &inst->drawNext;
}

// Visibility test of this frame's half of the instances. Flag 0x80 puts an instance in the half
// tested on even frames, 0x100 in the one tested on odd frames; on first use it joins the smaller
// half and is tested at once.
static bool Model_FrameTest(void* view, ModelInst* inst, ObjFrame* frame, f32 scale, f32* depth)
{
    if ((inst->flags & 0x180) == 0) {
        u16* even = (u16*)&g_modelEvenCount;
        u16* odd = (u16*)&g_modelOddCount;
        if (*even < *odd) {
            inst->flags |= 0x80;
            (*even)++;
        } else {
            inst->flags |= 0x100;
            (*odd)++;
        }
    }
    if ((u8)obj_SphereInView(view, NULL, &frame->pos, scale, depth) == 0
#ifdef RE_MODERN_RENDERER
        && !Model_ShadowInView(view, &frame->pos, scale)
#endif
    ) {
        inst->flags &= 0xfdff;
        return false;
    }
    inst->flags |= 0x200;
    return true;
}

// 004715b2: queues the instance in the view if it is visible (returns 1). `scale` is the radius
// of the bounding sphere at frame->pos. Each instance is only tested every other frame and uses
// the last result (flag 0x200) in between; the LOD changes only on tested frames.
// Quirk kept: in the frontend every instance is tested every frame, but the LOD is never
// updated.
s32 __cdecl Model_Draw(void* view, ModelInst* inst, ObjFrame* frame, f32 scale)
{
    ModelDef* def = Def(inst);
    bool tested = false;
    f32 depth;
    Model_ReleaseSphereSlot(inst);
    if (g_inFrontend != 0) {
        if ((u8)obj_SphereInView(view, NULL, &frame->pos, scale, &depth) != 0)
            inst->flags |= 0x200;
        else
            inst->flags &= 0xfdff;
    } else {
        u16 skip = (g_RenderFrameCount & 1) ? 0x80 : 0x100;
        if ((inst->flags & skip) == 0) {
            if (!Model_FrameTest(view, inst, frame, scale, &depth))
                return 0;
            tested = true;
        }
    }
    if ((inst->flags & 0x200) == 0)
        return 0;
    if (def->lod[1] != NULL && tested)
        Model_SelectLod(inst, def, depth);
    Model_Blink(inst, def);
    Model_LinkToView(view, inst);
    return 1;
}
RE_HOOK(0x004715B2, Model_Draw);

// 004719c9: Model_Draw for a model that grows with distance, tested every frame: the node
// matrix scale is scale + grow * depth / view far distance, grow at most.
s32 __cdecl Model_DrawGrowing(void* view, ModelInst* inst, ObjFrame* frame, f32 scale, f32 grow)
{
    ModelDef* def = Def(inst);
    HalMatrix* mtx = (HalMatrix*)((u8*)inst + 0x28);
    f32 depth;
    Model_ReleaseSphereSlot(inst);
    if ((u8)obj_SphereInView(view, NULL, &frame->pos, (scale + grow) * def->sphereScale, &depth) == 0
#ifdef RE_MODERN_RENDERER
        && !Model_ShadowInView(view, &frame->pos, (scale + grow) * def->sphereScale)
#endif
    ) {
        Frame_ToMatrix(mtx, frame, scale);
        return 0;
    }
    if (def->lod[1] != NULL)
        Model_SelectLod(inst, def, depth);
    Model_Blink(inst, def);
    long double ratio = (long double)depth / *(f32*)((u8*)view + 0x28);     // zFar
    f32 extra = ratio > 1.0L ? grow : (f32)((f32)ratio * (long double)grow);
    Frame_ToMatrix(mtx, frame, scale + extra);
    Model_LinkToView(view, inst);
    return 1;
}
RE_HOOK(0x004719C9, Model_DrawGrowing);

// 004706d7: new instance of the model called `name`, NULL if none is loaded. Small pooled models
// (def flag 1: one node, one object) come from the simple pool while it has blocks. Layout: the
// header, one ModelNode per skeleton entry, then the object copies of every LOD 0 object.
ModelInst* __cdecl Model_CreateInst(char* name)
{
    u16 e = Model_Lookup(name);
    if (e == ODIR_END)
        return NULL;
    ModelDef* def = (ModelDef*)g_modelDir[e].def;
    u16* skel = def->skeleton;                  // [0] nodes, [1] objects
    u32* src = (u32*)def->lod[0] + 1;           // per node a 0-terminated run of objects
    ModelInst* inst;
    if ((def->flags & 1) && (u8)g_modelSimpleFree != 0) {
        g_modelSimpleFree--;
        inst = (ModelInst*)(g_modelSimpleBlocks + g_modelSimpleStack[(u8)g_modelSimpleFree] * 0x9c);
        inst->flags = 4;
        g_modelSimpleUsed++;
    } else {
        inst = (ModelInst*)gsys_malloc(skel[0] * 0x4c + skel[1] * 0x44 + 0xc, 0);
        if (inst == NULL)
            Assert_Fail("inst != NULL", kFile, 0x256);
        inst->flags = 0;
    }
    ModelNode* nodes = InstNode(inst, 0);
    def->refCount++;
    inst->def = def;
    inst->lodDist = NULL;
    inst->lod = 0;
    inst->sphereSlot = 0;
    HalObject* obj = (HalObject*)(nodes + skel[0]);
    for (s32 i = 0; i < (s32)skel[1]; i++) {
        obj[i].flags = 4;
        obj_ClearObjectViewFlags(&obj[i]);
    }
    for (s32 i = 0; i < (s32)skel[0]; i++) {
        // Skeleton entry: four 6-bit node numbers (1-based, 0 = none), then the model's node.
        u32 links = *(u32*)((u8*)skel + 4 + i * 8);
        HalNode* from = *(HalNode**)((u8*)skel + 8 + i * 8);
        u32 next = (links >> 24) & 0x3f, prev = (links >> 18) & 0x3f;
        u32 parent = (links >> 12) & 0x3f, child = (links >> 6) & 0x3f;
        ModelNode* n = &nodes[i];
        n->drawNext = next ? &nodes[next - 1] : NULL;
        n->drawPrev = prev ? &nodes[prev - 1] : NULL;
        n->parent = parent ? &nodes[parent - 1] : NULL;
        n->child = child ? &nodes[child - 1] : NULL;
        n->unk_14 = from->unk_14;
        n->unk_18 = from->unk_18;
        hal_MemCopy(&n->local, &from->local, 0x30);
        if (*src == 0) {
            n->objects = NULL;
        } else {
            n->objects = obj;
            HalObject* last = NULL;
            do {
                obj->next = src[1] != 0 ? obj + 1 : NULL;
                obj->unk_04 = (u32)last;
                obj->source = (HalObject*)*src;
                obj->flags = 4;
                last = obj;
                obj++;
                src++;
            } while (*src != 0);
        }
        src++;
    }
    return inst;
}
RE_HOOK(0x004706D7, Model_CreateInst);

// Loads the whole resource (kept open only for the read) into dst.
static void Opkg_ReadResource(char* name, u32 size, void* dst)
{
    int slot = gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, name, 0);
    gsys_GetData(g_GameThreadId, NULL, slot, 0, size, dst);
    gsys_UnloadResource(g_GameThreadId, slot);
}

// .HMT file: header, material records at +8, and a texture table (u16 count, records at +4).
typedef struct HmtFile {
    u16         numMaterials;   // +0
    u16         pad;
    u8*         textures;       // +4 file offset of the texture table, 0 = none
    HalMaterial mat[];          // +8; .texture is an index into the table
} HmtFile;

// .HOB file: header and the models; everything else is reached through them.
typedef struct HobFile {
    u16      numModels;         // +0
    u16      pad;
    u32      headerSize;        // +4 size of the part without geometry (unused here, see below)
    ModelDef model[];           // +8
} HobFile;
_Static_assert(sizeof(ModelDef) == 0x74, "ModelDef");

// 0046fa6c: loads the package `name`: materials and textures (.HMT) and models (.HOB), and
// registers each model in the directory. tint (f32[3], NULL = none) multiplies the vertex
// colours, texFlags 2 halves the textures and 2|4 quarters them, objFlags are HAL flags set on
// every object. With g_OpkgType > 0 the first letter of the file name becomes that digit if such
// a file exists. Names with "koelsch"/"kolsch" always come from resource group 1; "koelsch"
// itself is never tinted.
// The original has a second way to load, chosen by a local (`compile`) that is always 0: allocate
// the file with flag 4 as well, compile every object at once, then keep only a copy of the first
// headerSize + 4 bytes. It is dead; it is written out as the original has it.
// Quirk kept: a package without materials returns early, leaking the .HMT, and loads no models.
void __cdecl Model_LoadPackage(char* name, void* tint, u32 texFlags, u32 objFlags)
{
    char file[0x50];
    char* variant = NULL;
    s32 type = g_OpkgType;
    s32 group = g_LevelResGroup;
    u8 compile = 0;
    sprintf(file, "%s_HMT", name);
    if (type > 0) {
        variant = file;
        for (s32 i = 0; file[i] != '\0'; i++) {
            if (file[i] == '/')
                variant = &file[i + 1];
        }
        *variant = (char)(type + '0');
        if (gsys_ResourceExists(g_LevelResGroup, file) != 1) {
            sprintf(file, "%s_HMT", name);
            type = 0;
        }
    }
#ifndef RE_V10
    if (strstr(file, "koelsch") != NULL || strstr(file, "kolsch") != NULL)
        g_LevelResGroup = 1;
#endif

    u32 size = gsys_GetResourceLength(g_LevelResGroup, file);
#ifdef RE_EDITOR
    // Not original: a package the data lacks is left out, not fatal (the test level, lv_j, has no sky; the original
    // asserts here, on the allocation of 0 bytes).
    if (size == 0) {
        re_Log("Model_LoadPackage: no %s, left out\n", file);
        g_LevelResGroup = group;
        return;
    }
#endif
    HmtFile* omat = (HmtFile*)gsys_malloc(size, 0);
    if (omat == NULL)
        Assert_Fail("omat != NULL", kFile, 0x114);
    Opkg_ReadResource(file, size, omat);
#ifndef RE_V10
    if (strcmp(name, "koelsch") == 0)
        tint = NULL;
#endif

    u8* table = NULL;
    if (omat->textures != NULL) {
        table = (u8*)omat + (u32)omat->textures;
        omat->textures = table;
        for (s32 i = 0; i < (s32)*(u16*)table; i++) {
            HalTexInfo* t = (HalTexInfo*)(table + 4 + i * 0x34);
            Reloc(&t->palette, (u32)omat);
            Reloc(&t->name, (u32)omat);
            for (s32 m = 0; m < 8; m++)
                Reloc(&t->mip[m], (u32)omat);
            if (texFlags & 2) {
                obj_HalveTexture(t);
                if (texFlags & 4)
                    obj_HalveTexture(t);
            }
        }
    }
    if (omat->numMaterials == 0) {
        g_LevelResGroup = group;
        return;
    }
    u16* matList = (u16*)gsys_malloc(omat->numMaterials * 2, 0);
    if (matList == NULL)
        Assert_Fail("mat_list != NULL", kFile, 0x14f);
    for (s32 i = 0; i < (s32)omat->numMaterials; i++) {
        HalMaterial* mat = &omat->mat[i];
        HalTexInfo* t = (mat->flags & 1) ? (HalTexInfo*)(table + 4 + mat->texture * 0x34) : NULL;
        matList[i] = (u16)obj_MaterialCreateAuto(mat, t, 0);
    }
    gsys_free(omat);

    sprintf(file, "%s_HOB", name);
    if (type > 0)
        *variant = (char)(type + '0');
    size = gsys_GetResourceLength(g_LevelResGroup, file);
    HobFile* opkg = (HobFile*)gsys_malloc(size, compile ? 0x104 : 0x100);
    if (opkg == NULL)
        opkg = (HobFile*)gsys_malloc(size, 0x100);      // the original tries again the same way
    if (opkg == NULL)
        Assert_Fail("opkg != NULL", kFile, 0x16f);
    Opkg_ReadResource(file, size, opkg);

    u32 srcBase = (u32)opkg;
    u32 base = srcBase;
    HobFile* fileBlock = NULL;
    if (compile) {
        fileBlock = opkg;
        opkg = (HobFile*)gsys_malloc(fileBlock->headerSize + 4, 0x100);
        if (opkg == NULL)
            Assert_Fail("opkg != NULL", kFile, 0x17d);
        hal_MemCopy(opkg, fileBlock, fileBlock->headerSize + 4);
        srcBase = base;
        base = (u32)opkg;
    }
#ifdef RE_MODERN_RENDERER
    modern_NotePackage(opkg, compile ? fileBlock->headerSize + 4 : size,
                       strncmp(name, "imp_stuff/", 10) == 0 || strncmp(name, "pl_crafts/", 10) == 0);
#endif
    for (s32 i = 0; i < (s32)opkg->numModels; i++) {
        ModelDef* def = &opkg->model[i];
        def->flags = 1;
        def->refCount = 0;
        def->blinkFrame = g_RenderFrameCount;
        // These four are relocated even when the offset is 0.
        def->nodeNames = (ModelNodeName*)((u8*)def->nodeNames + base);
        u32* names = (u32*)((u8*)def->names2C + base);
        def->names2C = names;
        for (u32* n = names; *n != 0; n += 3)
            *n += base;
        def->locators += base;
        def->shapes = (ModelShape*)((u8*)def->shapes + base);

        Reloc(&def->root, base);
        if (def->skeleton != NULL) {
            u16* skel = (u16*)((u8*)def->skeleton + base);
            def->skeleton = skel;
            for (s32 k = 0; k < (s32)skel[0]; k++)
                *(u32*)((u8*)skel + 8 + k * 8) += base;
            if (skel[0] != 1 || skel[1] != 1)
                def->flags &= 0xfffe;
        }
        for (s32 lod = 0; lod < 4; lod++) {
            if (def->lod[lod] == NULL)
                continue;
            u32* list = (u32*)((u8*)def->lod[lod] + base);
            def->lod[lod] = list;
            s32 k = 0;
            for (s32 node = 0; node < (s32)*(u16*)list; node++, k++) {
                for (; list[k + 1] != 0; k++) {
                    list[k + 1] += base;
                    if (lod > 0) {      // LOD 0 objects are relocated through the node tree
                        HalObject* o = (HalObject*)list[k + 1];
                        o->next = NULL;
                        Model_RelocObjects(o, (s32)base, (s32)srcBase, matList, names);
                        if (tint != NULL)
                            Model_TintObjects(o, (f32*)tint);
                        if (objFlags != 0)
                            HalObjList_SetFlags(o, objFlags, 0);
                    }
                }
            }
        }
        Model_RelocNodes(def->root, (s32)base, (s32)srcBase, matList, names);
        if (objFlags != 0)
            HalNodeTree_SetFlags(def->root, objFlags, 0);
        if (tint != NULL)
            Model_TintNodes((HalNode*)def->root, (f32*)tint);

        if (compile) {
            Model_CompileNodeTree((HalNode*)def->root, (void**)names);
            for (s32 lod = 1; lod < 4; lod++) {
                if (def->lod[lod] == NULL)
                    continue;
                u32* list = (u32*)def->lod[lod];
                s32 k = 0;
                for (s32 node = 0; node < (s32)*(u16*)list; node++, k++) {
                    for (; list[k + 1] != 0; k++)
                        obj_CompileObject((HalObject*)list[k + 1], NULL, NULL);
                }
            }
            def->refCount = 1;
            def->flags |= 2;
        }

        s32 hash = 0;
        for (s32 k = 0; k < 16 && def->name[k] != '\0'; k++)
            hash += (s8)def->name[k];
        hash %= NUM_BUCKETS;
        u16 j = g_modelDirFree;
        if (j == ODIR_END)
            Assert_Fail("j != ODIR_END", kFile, 0x1f5);
        g_modelDirFree = g_modelDir[j].next;
        g_modelDir[j].next = g_modelBuckets[hash];
        g_modelBuckets[hash] = j;
        g_modelDir[j].def = def;
        g_modelDir[j].block = i == 0 ? opkg : NULL;
    }
    if (compile)
        gsys_free(fileBlock);
    gsys_free(matList);
    g_LevelResGroup = group;
}
RE_HOOK(0x0046FA6C, Model_LoadPackage);
