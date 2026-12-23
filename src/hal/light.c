// Software lighting state (ddraw.c in the original, 0x00581e50..0x00582106): the light pool, the
// object-space light list and the vertex arrays used by light_ShadeVertices (0x00581510, original).
//
// Lights are HalLight records (0x58 bytes) in a pool of 32 (g_lightPool, free list g_lightFreeList).
// Two lists: view lights (set per view) and object lights (set per object, popped after it).
// light_Prepare transforms them into the object's space with the matrix set by light_SetMatrix.
#include <string.h>
#include "re/hook.h"
#include "hal/hal.h"

void __fastcall hal_MtxTransformPoint(HalMatrix* m, HalVec3* in, HalVec3* out);
void __fastcall hal_MtxRotateVector(HalMatrix* m, HalVec3* in, HalVec3* out);
f32 __fastcall hal_VecLength(HalVec3* v);
f32 __fastcall hal_VecNormalize(HalVec3* v);

RE_VAR(0x006D2758, HalLight[32], g_lightPool);  // 32 entries of 0x58 bytes
RE_VAR_DEF(0x006D2758, 0xb00, HalLight[32], g_lightPool);
#define g_lightPoolLast     (&g_lightPool[31])
RE_VAR(0x006D271C, HalLight *, g_lightFreeList);
RE_VAR_DEF(0x006D271C, 0x4, HalLight *, g_lightFreeList);
RE_VAR(0x006D2750, HalLight *, g_lightViewLights);
RE_VAR_DEF(0x006D2750, 0x4, HalLight *, g_lightViewLights);
RE_VAR(0x006DE2E0, HalLight *, g_lightObjLights);
RE_VAR_DEF(0x006DE2E0, 0x4, HalLight *, g_lightObjLights);
#define g_lightMatrix       RE_GLOBAL(0x006d2720, HalMatrix)  // object -> view
#define g_lightNormalBits   RE_ARRAY(0x006de258, u32)         // 32 dwords: "normal already shaded" bitmap
RE_VAR(0x006D2710, void *, g_lightAmbient);  // record read by light_ShadeVertices (+0xc, +0x10)
RE_VAR_DEF(0x006D2710, 0x4, void *, g_lightAmbient);
RE_VAR(0x006D270C, void *, g_lightVerts);
RE_VAR_DEF(0x006D270C, 0x4, void *, g_lightVerts);
#define g_lightNumVerts     RE_GLOBAL(0x006de2dc, u32)
#define g_lightVertsFloat   RE_GLOBAL(0x006de2d8, u8)
RE_VAR(0x006D2708, void *, g_lightNormals);
RE_VAR_DEF(0x006D2708, 0x4, void *, g_lightNormals);
#define g_lightNumNormals   RE_GLOBAL(0x006d2714, u32)
#define g_lightNormalsFloat RE_GLOBAL(0x006d2718, u8)

#ifdef __i386__
static inline long double x87_cos(long double a)
{
    long double r;
    __asm__("fcos" : "=t"(r) : "0"(a));
    return r;
}
#else
static inline long double x87_cos(long double a) { return __builtin_cosl(a); }
#endif

// 00581e50: vertex/normal arrays for the next light_ShadeVertices (Gouraud/lit meshes). The *Float flags
// say whether the arrays hold f32 xyz (12 bytes) or s16 xyz + pad (8 bytes, scaled by 1/256-ish). Stack args.
void __fastcall light_SetVertexArrays(void* verts, u32 numVerts, u8 vertsFloat, void* normals, u32 numNormals,
                                      u8 normalsFloat)
{
    g_lightVerts = verts;
    g_lightNumVerts = numVerts;
    g_lightVertsFloat = vertsFloat;
    g_lightNormals = normals;
    g_lightNumNormals = numNormals;
    g_lightNormalsFloat = normalsFloat;
}
RE_HOOK(0x00581E50, light_SetVertexArrays);

// 00581e90: set the object -> view matrix and forget which normals were already shaded.
void __fastcall light_SetMatrix(HalMatrix* m)
{
    g_lightMatrix = *m;
    for (int i = 0; i < 0x20; i++)
        g_lightNormalBits[i] = 0;
}
RE_HOOK(0x00581E90, light_SetMatrix);

// 00581ec0
void __fastcall light_SetAmbient(void* ctx) { g_lightAmbient = ctx; }
RE_HOOK(0x00581EC0, light_SetAmbient);

// 00581ed0: chain the 32 pool entries into the free list.
void light_InitPool(void)
{
    g_lightFreeList = &g_lightPool[0];
    g_lightPool[0].prev = NULL;
    for (HalLight* l = &g_lightPool[0]; l < g_lightPoolLast; l++) {
        l->next = l + 1;
        l[1].prev = l;
    }
    g_lightPoolLast->next = NULL;
    g_lightViewLights = NULL;
    g_lightObjLights = NULL;
}
RE_HOOK(0x00581ED0, light_InitPool);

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
RE_HOOK(0x00581F10, light_FreeObjectLights);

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
RE_HOOK(0x00581F60, light_Add);

// 00581ff0: world -> object space. Reads worldPos / worldDir; writes pos, dir, rangeXf (length of the range
// vector after the matrix) and, for spots, cosHalfCone.
void __fastcall light_Transform(HalLight* l, HalMatrix* m)
{
    switch (l->type) {
    case HALLIGHT_DIRECTIONAL:
        hal_MtxRotateVector(m, &l->worldDir, &l->dir);
        hal_VecNormalize(&l->dir);
        break;
    case HALLIGHT_POINT:
    case HALLIGHT_SPOT:
        hal_MtxTransformPoint(m, &l->worldPos, &l->pos);
        if (l->type == HALLIGHT_SPOT) {
            hal_MtxRotateVector(m, &l->worldDir, &l->dir);
            hal_VecNormalize(&l->dir);
        }
        if (l->range != 0.0f) {
            HalVec3 in = {l->range, 0.0f, 0.0f};
            HalVec3 out;
            hal_MtxRotateVector(m, &in, &out);
            l->rangeXf = hal_VecLength(&out);
        }
        if (l->type == HALLIGHT_SPOT) {
            l->cosHalfCone = (f32)x87_cos((long double)l->coneDeg * (long double)g_degToRadHalf);
        }
        break;
    }
}
RE_HOOK(0x00581FF0, light_Transform);

// 00581fb0: transform all view lights and object lights with the current light matrix.
void light_Prepare(void)
{
    for (HalLight* l = g_lightViewLights; l; l = l->next)
        light_Transform(l, &g_lightMatrix);
    for (HalLight* l = g_lightObjLights; l; l = l->next)
        light_Transform(l, &g_lightMatrix);
}
RE_HOOK(0x00581FB0, light_Prepare);

// Ambient/shading record (g_lightAmbient, set per view by light_SetAmbient): scale factors of the three light sums.
typedef struct LightShading {
    u8  unk_00[4];
    f32 ambientScale;   /* +0x04 multiplies the ambient light sum */
    f32 diffuseScale;   /* +0x08 multiplies the plain N.L sum */
    f32 glowScale;      /* +0x0c 0 = off; else the second (curve-shaped) sum is added times 255 */
    u8  curve;          /* +0x10 bias of the glow curve, 0..255 */
} LightShading;

// Per-normal cache of the three light sums (0x400 entries; validity bit per entry in g_lightNormalBits).
typedef struct LightCacheEntry {
    f32 ambient[3];   /* +0x00 sum of ambient light colours */
    f32 diffuse[3];   /* +0x0c sum of N.L * colour */
    f32 glow[3];      /* +0x18 sum of shaped N.L * colour */
    f32 curve;        /* +0x24 curve byte the entry was computed with */
    u16 id;           /* +0x28 full normal id (the entry index is id & 0x3ff) */
    u16 pad;
} LightCacheEntry;
#define g_lightCache RE_ARRAY(0x006d3258, LightCacheEntry)

static inline f32 light_ReadS16(const u8* p, int k) { return (f32)((const s16*)p)[k] * (1.0f / 256.0f); }

// 00581510 (fastcall, ecx = out, edx = vtx, stack rgba, nrm, polyFlags; ret 0xc): out[4 per vertex] = r,g,b,a (0..255).
// Vertex count: 1 unless polyFlags has 0x10 (per-vertex colour) or 0x20 (per-vertex normal): then 3, or 4 with 0x8.
// rgba index = i if 0x10 else 0, normal index = i if 0x20 else 0; vtx always advances (u16 vertex indices).
// Per vertex: sum the lights into three RGB sums (ambient; N.L; N.L reshaped by the curve byte, attenuated, with the
// spot cone), cached per normal id (the cache ignores the vertex position: point lights get the first vertex's
// result for every vertex using the same normal). colour *= min(1, ambient*a + diffuse*b) per channel, then
// + glow * c * 255 clamped to 255.
void __fastcall light_ShadeVertices(f32* out, const u16* vtx, const void* rgbaPtr, const u16* nrm, u32 polyFlags)
{
    const u8* rgba = rgbaPtr;
    const LightShading* sh;
    s32 last = (polyFlags & (HALPOLY_COLOURS | HALPOLY_NORMALS)) ? (s32)((u8)((polyFlags & HALPOLY_QUAD) | 0x10) >> 3) : 0;
    u32 perColor = polyFlags & HALPOLY_COLOURS, perNormal = polyFlags & HALPOLY_NORMALS;
    for (s32 i = 0; i <= last; i++, out += 4, vtx++) {
        u32 ci = perColor ? (u32)i : 0;
        for (int k = 0; k < 4; k++)
            out[k] = (f32)rgba[ci * 4 + k];
        u32 id = nrm[perNormal ? (u32)i : 0];
        sh = g_lightAmbient;
        f32 curve = (f32)sh->curve;
        u32 idx = id & 0x3ff;
        u32 bit = 1u << (id & 0x1f);
        u32* word = &g_lightNormalBits[idx >> 5];
        LightCacheEntry* ce = &g_lightCache[idx];
        f32 A[3] = {0, 0, 0}, B[3] = {0, 0, 0}, C[3] = {0, 0, 0};
        if ((*word & bit) && ce->id == id && (ce->curve == curve || sh->glowScale == 0.0f || sh->glowScale != sh->glowScale)) {
            for (int k = 0; k < 3; k++) {
                A[k] = ce->ambient[k];
                B[k] = ce->diffuse[k];
                C[k] = ce->glow[k];
            }
        } else {
            u8* normals = g_lightNormals;
            for (int list = 0; list < 2; list++) {
                for (HalLight* l = list == 0 ? g_lightViewLights : g_lightObjLights; l; l = l->next) {
                    const f32* col = l->color;
                    if (l->type > HALLIGHT_SPOT)
                        continue;
                    if (l->type == HALLIGHT_AMBIENT) {
                        A[0] += col[0];
                        A[1] += col[1];
                        A[2] += col[2];
                        continue;
                    }
                    f32 nt[3];
                    const f32* n;
                    if (g_lightNormalsFloat) {
                        n = (const f32*)(normals + id * 12);
                    } else {
                        for (int k = 0; k < 3; k++)
                            nt[k] = light_ReadS16(normals + id * 8, k);
                        n = nt;
                    }
                    f32 att = 1.0f;
                    f32 d;
                    if (l->type == HALLIGHT_DIRECTIONAL) {
                        d = l->dir.z * n[2] + l->dir.y * n[1] + l->dir.x * n[0];
                        if (!(d > 0.0f))
                            continue;
                    } else {
                        u32 vi = *vtx;
                        f32 vt[3];
                        const f32* v;
                        if (g_lightVertsFloat) {
                            v = (const f32*)((u8*)g_lightVerts + vi * 12);
                        } else {
                            for (int k = 0; k < 3; k++)
                                vt[k] = light_ReadS16((u8*)g_lightVerts + vi * 8, k);
                            v = vt;
                        }
                        HalVec3 diff = {v[0] - l->pos.x, v[1] - l->pos.y, v[2] - l->pos.z};
                        f32 len = hal_VecNormalize(&diff);
                        if (l->range != 0.0f && !(len < l->rangeXf))
                            continue;
                        d = diff.z * n[2] + diff.y * n[1] + diff.x * n[0];
                        if (!(d > 0.0f))
                            continue;
                        if (l->type == HALLIGHT_SPOT &&
                            (diff.z * l->dir.z + diff.y * l->dir.y + diff.x * l->dir.x) < l->cosHalfCone)
                            continue;
                        if (l->range != 0.0f)
                            att = (l->rangeXf - len) / l->rangeXf;
                    }
                    f32 x = att * d;
                    for (int k = 0; k < 3; k++)
                        B[k] = x * col[k] + B[k];
                    // glow: d reshaped by the curve byte, times the attenuation (att is 1 for directional lights)
                    f32 e = d / ((curve - d * curve) + d);
                    f32 r = att * e;
                    for (int k = 0; k < 3; k++)
                        C[k] = r * col[k] + C[k];
                }
            }
            for (int k = 0; k < 3; k++) {
                ce->ambient[k] = A[k];
                ce->diffuse[k] = B[k];
                ce->glow[k] = C[k];
            }
            ce->curve = curve;
            ce->id = (u16)id;
            *word |= bit;
        }
        sh = g_lightAmbient;
        for (int k = 0; k < 3; k++) {
            f32 t = A[k] * sh->ambientScale + B[k] * sh->diffuseScale;
            if (!(t >= 1.0f))
                out[k] *= t;
        }
        if (sh->glowScale != 0.0f && sh->glowScale == sh->glowScale) {
            for (int k = 0; k < 3; k++) {
                f32 s = out[k] + (C[k] * sh->glowScale) * 255.0f;
                out[k] = s;
                if (s > 255.0f)
                    out[k] = 255.0f;
            }
        }
    }
}
RE_HOOK(0x00581510, light_ShadeVertices);

#ifdef RE_MODERN_RENDERER
// For lighting on the GPU (bgfx_glue/modern_exec.c, vs_game.sc): what light_ShadeVertices would use now, as LIGHT_GPU_TEXELS
// RGBA texels: the shading record (ambient, diffuse and glow scale, the glow's curve; the glow scale 0 where the original
// leaves it out), the number of lights, then per light (type, rangeXf, cosHalfCone, 1 if it has a range), pos, dir, colour.
// 0 if there is no shading record.
int light_PackForGpu(f32* out)
{
    const LightShading* sh = g_lightAmbient;
    if (!sh)
        return 0;
    memset(out, 0, LIGHT_GPU_TEXELS * 4 * sizeof *out);
    out[0] = sh->ambientScale;
    out[1] = sh->diffuseScale;
    out[2] = sh->glowScale != 0.0f && sh->glowScale == sh->glowScale ? sh->glowScale : 0.0f;
    out[3] = (f32)sh->curve;
    int n = 0;
    for (int list = 0; list < 2; list++)
        for (HalLight* l = list == 0 ? g_lightViewLights : g_lightObjLights; l && n < LIGHT_GPU_MAX; l = l->next) {
            if (l->type > HALLIGHT_SPOT)
                continue;
            f32* t = out + 8 + n++ * 16;
            const f32* col = l->color;
            t[0] = l->type;
            t[1] = l->rangeXf;
            t[2] = l->cosHalfCone;
            t[3] = l->range != 0.0f;
            t[4] = l->pos.x, t[5] = l->pos.y, t[6] = l->pos.z;
            t[8] = l->dir.x, t[9] = l->dir.y, t[10] = l->dir.z;
            t[12] = col[0], t[13] = col[1], t[14] = col[2];
        }
    out[4] = (f32)n;
    return 1;
}

void light_GpuArrays(const void** verts, u8* vertsFloat, const void** normals, u8* normalsFloat)
{
    *verts = g_lightVerts;
    *vertsFloat = g_lightVertsFloat;
    *normals = g_lightNormals;
    *normalsFloat = g_lightNormalsFloat;
}
#endif
