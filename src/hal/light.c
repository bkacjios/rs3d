// Software lighting state (ddraw.c in the original, 0x00581e50..0x00582106): the light pool, the
// object-space light list and the vertex arrays used by light_ShadeVertices (0x00581510, original).
//
// Lights are HalLight records (0x58 bytes) in a pool of 32 (g_lightPool, free list g_lightFreeList).
// Two lists: view lights (set per view) and object lights (set per object, popped after it).
// light_Prepare transforms them into the object's space with the matrix set by light_SetMatrix.
#include "re/hook.h"
#include "renderer/hal.h"

void __fastcall hal_MtxTransformPoint(HalMatrix* m, HalVec3* in, HalVec3* out);
void __fastcall hal_MtxRotateVector(HalMatrix* m, HalVec3* in, HalVec3* out);
f32 __fastcall hal_VecLength(HalVec3* v);
f32 __fastcall hal_VecNormalize(HalVec3* v);

#define g_lightPool         RE_ARRAY(0x006d2758, HalLight)    // 32 entries of 0x58 bytes
#define g_lightPoolEnd      0x006d3200                        // address of the last entry
#define g_lightFreeList     RE_GLOBAL(0x006d271c, HalLight*)
#define g_lightViewLights   RE_GLOBAL(0x006d2750, HalLight*)
#define g_lightObjLights    RE_GLOBAL(0x006de2e0, HalLight*)
#define g_lightMatrix       RE_GLOBAL(0x006d2720, HalMatrix)  // object -> view
#define g_lightNormalBits   RE_ARRAY(0x006de258, u32)         // 32 dwords: "normal already shaded" bitmap
#define g_lightAmbient      RE_GLOBAL(0x006d2710, void*)      // record read by light_ShadeVertices (+0xc, +0x10)
#define g_lightVerts        RE_GLOBAL(0x006d270c, void*)
#define g_lightVertsExtra   RE_GLOBAL(0x006de2dc, void*)
#define g_lightVertsFloat   RE_GLOBAL(0x006de2d8, u8)
#define g_lightNormals      RE_GLOBAL(0x006d2708, void*)
#define g_lightArg5         RE_GLOBAL(0x006d2714, void*)
#define g_lightNormalsFloat RE_GLOBAL(0x006d2718, u8)

static inline long double x87_cos(long double a)
{
    long double r;
    __asm__("fcos" : "=t"(r) : "0"(a));
    return r;
}

// 00581e50: vertex/normal arrays for the next light_ShadeVertices (Gouraud/lit meshes). The *Float flags
// say whether the arrays hold f32 xyz (12 bytes) or s16 xyz + pad (8 bytes, scaled by 1/256-ish). Stack args.
void __fastcall light_SetVertexArrays(void* verts, void* vertsExtra, u8 vertsFloat, void* normals, void* arg5,
                                      u8 normalsFloat)
{
    g_lightVerts = verts;
    g_lightVertsExtra = vertsExtra;
    g_lightVertsFloat = vertsFloat;
    g_lightNormals = normals;
    g_lightArg5 = arg5;
    g_lightNormalsFloat = normalsFloat;
}
RE_HOOK(0x00581e50, light_SetVertexArrays);

// 00581e90: set the object -> view matrix and forget which normals were already shaded.
void __fastcall light_SetMatrix(HalMatrix* m)
{
    g_lightMatrix = *m;
    for (int i = 0; i < 0x20; i++)
        g_lightNormalBits[i] = 0;
}
RE_HOOK(0x00581e90, light_SetMatrix);

// 00581ec0
void __fastcall light_SetAmbient(void* ctx) { g_lightAmbient = ctx; }
RE_HOOK(0x00581ec0, light_SetAmbient);

// 00581ed0: chain the 32 pool entries into the free list.
void light_InitPool(void)
{
    g_lightFreeList = &g_lightPool[0];
    g_lightPool[0].prev = NULL;
    for (HalLight* l = &g_lightPool[0]; (uintptr_t)l < g_lightPoolEnd; l++) {
        l->next = l + 1;
        l[1].prev = l;
    }
    ((HalLight*)g_lightPoolEnd)->next = NULL;
    g_lightViewLights = NULL;
    g_lightObjLights = NULL;
}
RE_HOOK(0x00581ed0, light_InitPool);

// 00581f10: return the object light list to the free list (its tail gets linked to the old free head).
void light_FreeObjectLights(void)
{
    HalLight* head = g_lightObjLights;
    if (!head)
        return;
    HalLight* tail = head;
    while (tail->next)
        tail = tail->next;
    tail->next = g_lightFreeList;
    if (g_lightFreeList)
        g_lightFreeList->prev = tail;
    g_lightObjLights = NULL;
    g_lightFreeList = head;
}
RE_HOOK(0x00581f10, light_FreeObjectLights);

// 00581f60: copy `src` into a pool entry and push it on the view or object light list (dropped when the pool is empty).
void __fastcall light_Add(HalLight* src, u8 viewLight)
{
    HalLight** list = viewLight ? &g_lightViewLights : &g_lightObjLights;
    HalLight* l = g_lightFreeList;
    if (!l)
        return;
    g_lightFreeList = l->next;
    if (g_lightFreeList)
        g_lightFreeList->prev = NULL;
    *l = *src;
    l->next = *list;
    if (*list)
        (*list)->prev = l;
    l->prev = NULL;
    *list = l;
}
RE_HOOK(0x00581f60, light_Add);

// 00581ff0: world -> object space. Reads world pos (+0x0c) / dir (+0x18); writes pos (+0x38), dir (+0x44),
// rangeXf (+0x50: length of the range vector after the matrix) and, for spots, cosHalfCone (+0x54).
void __fastcall light_Transform(HalLight* l, HalMatrix* m)
{
    HalVec3* worldPos = (HalVec3*)((u8*)l + 0x0c);
    HalVec3* worldDir = (HalVec3*)((u8*)l + 0x18);
    switch (l->type) {
    case 1:     // directional
        hal_MtxRotateVector(m, worldDir, &l->dir);
        hal_VecNormalize(&l->dir);
        break;
    case 2:     // point
    case 3:     // spot
        hal_MtxTransformPoint(m, worldPos, &l->pos);
        if (l->type == 3) {
            hal_MtxRotateVector(m, worldDir, &l->dir);
            hal_VecNormalize(&l->dir);
        }
        if (l->range != 0.0f) {
            HalVec3 in = {l->range, 0.0f, 0.0f};
            HalVec3 out;
            hal_MtxRotateVector(m, &in, &out);
            l->rangeXf = hal_VecLength(&out);
        }
        if (l->type == 3) {
            l->cosHalfCone = (f32)x87_cos((long double)l->coneDeg * (long double)RE_GLOBAL(0x005e2e68, f32));
        }
        break;
    }
}
RE_HOOK(0x00581ff0, light_Transform);

// 00581fb0: transform all view lights and object lights with the current light matrix.
void light_Prepare(void)
{
    for (HalLight* l = g_lightViewLights; l; l = l->next)
        light_Transform(l, &g_lightMatrix);
    for (HalLight* l = g_lightObjLights; l; l = l->next)
        light_Transform(l, &g_lightMatrix);
}
RE_HOOK(0x00581fb0, light_Prepare);
