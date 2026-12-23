// HAL mesh compiler (hal/hal.c): packed polygon records -> display list.
// 0x0056a430 hal_EmitPolygon, 0x0056b460 hal_TexGetFlags, 0x0056b560 hal_BuildMeshDL,
// 0x0056c280 hal_BuildObjectDL.
//
// hal_BuildMeshDL sorts the polygons of an object into material buckets (opaque: by texture,
// translucent: by view-space depth of the first vertex), then emits one opaque DL and one
// translucent DL from the buckets via hal_EmitPolygon.
#include <string.h>
#include "re/hook.h"
#include "hal/hal.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00569E70, HalDLBlock*, __cdecl, hal_DLAllocBlock, (void));
RE_FUNC(0x0056A2C0, void, __cdecl, hal_ResetFrameDL, (void));
RE_FUNC(0x0056BFA0, void, __fastcall, hal_ObjectBeginDL, (HalObject* obj));
RE_FUNC(0x0056BE90, HalSortNode*, __cdecl, hal_NextSortStamp, (void));
RE_FUNC(0x0056A330, u8*, __fastcall, hal_EmitRenderMode, (u8* dl, u32 objFlags, HalView* view));
RE_FUNC(0x0056BEF0, u8*, __fastcall, hal_EmitOpaqueMaterial, (u8* dl, u16 mat, u32 objFlags, u32 flags));
RE_FUNC(0x0056BF40, u8*, __fastcall, hal_EmitTransMaterial, (u8* dl, u16 mat, u32 objFlags, u32 flags));
RE_FUNC(0x00570FB0, u16, __fastcall, glide_TexGetFlags, (u16 tex));
RE_FUNC(0x00573160, u16, __fastcall, d3dtex_GetFlags, (u16 tex));
RE_FUNC(0x0056BFF0, void, __fastcall, hal_SetFogDistance, (HalView* view, f32 dist));
u32 __fastcall hal_BuildSpriteDL(HalMatrix* modelView, HalObject* obj, HalView* view);
u32 __fastcall hal_BuildHeightmapDL(HalMatrix* modelView, HalObject* obj, HalView* view);

#define g_halMaterials     RE_ARRAY(0x0079ae80, HalMaterial)
#define g_halDriverType    RE_GLOBAL(0x00790830, u8)
RE_VAR(0x007ACE80, u8 *, g_halDLEnd);
#define g_halSortStamp     RE_GLOBAL(0x00797e60, u8)
#define g_halSortTabA      RE_ARRAY(0x00747188, u8)     // [0x1002] stamp per opaque bucket
#define g_halSortTabB      RE_ARRAY(0x00742d60, u8)     // [0x400] stamp per translucent bucket
RE_VAR(0x00743180, HalSortNode*[4098], g_halSortHeadA);  // [0x1002] list heads
RE_VAR_DEF(0x00743180, 0x4008, HalSortNode*[4098], g_halSortHeadA);
RE_VAR(0x00741D60, HalSortNode*[1024], g_halSortHeadB);  // [0x400] list heads
RE_VAR_DEF(0x00741D60, 0x1000, HalSortNode*[1024], g_halSortHeadB);
#define g_halNoColourKeySplit RE_GLOBAL(0x0079081a, u8)
RE_VAR(0x0073DD20, HalSolidEntry[1024], g_halSolidList);
#define g_halSolidCount    RE_GLOBAL(0x00743174, u32)
RE_VAR(0x00797E80, HalTransEntry[512], g_halTransList);
RE_VAR_DEF(0x00797E80, 0x3000, HalTransEntry[512], g_halTransList);
#define g_halTransCount    RE_GLOBAL(0x00796654, u32)
RE_VAR(0x00796660, HalTransEntry*[0x600], g_halTransBuckets);
RE_VAR_DEF(0x00796660, 0x1800, HalTransEntry*[0x600], g_halTransBuckets);
#define g_halViewIndex     RE_GLOBAL(0x0073d7bc, u32)
RE_VAR(0x0073D7C4, HalMatrix *, g_halMatrixPoolCur);


// Reserve n bytes for a command: continue in a fresh block when the current one is full.
static inline u8* Reserve(u8* dl, u32 n)
{
    if (g_halDLEnd < dl + n) {
        *dl = DLOP_NEXT_BLOCK;
        HalDLBlock* b = hal_DLAllocBlock();
        dl = b->data;
        g_halDLEnd = b->data + 0xfff;
    }
    return dl;
}

static inline void Put16(u8* d, u32 off, u16 v) { memcpy(d + off, &v, 2); }
static inline void Put32(u8* d, u32 off, u32 v) { memcpy(d + off, &v, 4); }
static inline void PutF(u8* d, u32 off, f32 v) { memcpy(d + off, &v, 4); }


// 0056b460: 1 if the texture has a colour key (the only flag the mesh compiler cares about).
static u8 TexHasColourKey(u16 tex)
{
    if (g_halDriverType == 0)
        return (glide_TexGetFlags(tex) >> 14) & 1;
    if (g_halDriverType == 1)
        return (d3dtex_GetFlags(tex) >> 14) & 1;
#ifdef RE_MODERN_RENDERER
    if (g_halDriverType == HAL_DRIVER_MODERN)
        return (modern_TexGetFlags(tex) >> 14) & 1;
#endif
    return 0;
}

u16 __fastcall hal_TexGetFlags(u16 tex) { return TexHasColourKey(tex); }
RE_HOOK(0x0056B460, hal_TexGetFlags);

// 0056a430: append one polygon record as a DL triangle/quad command.
//
// Record: dword0 = flags (0x80 front-face-only culling, 0x40 lit, 0x30 shading mode, 8 quad,
// 4 textured, 2 translucent, 0x100 skip), dword1 = five 6-bit offsets (in dwords from the record
// start): bits 0-5 uv (s16 pairs, 12.4... scaled by 1/4096), 6-11 normal indices (u16), 12-17
// colours (u32 rgba), 18-23 vertex indices (u16), 24-29 record length.
// Shading mode (flags & 0x30): 0x10 = one normal for the face + per-vertex colour, 0x20 = per
// vertex normals + one colour if lit (0x40) else flat, 0x30 = per-vertex normals and colours,
// 0 = flat. Flat commands carry one normal and one colour.
//
// `prevFlags` is the previous polygon's flags (callers pass ~flags for the first one, forcing
// the cull op); a DLOP_CULL is emitted when bit 0x80 differs. Returns this polygon's flags.
// dl is advanced past the emitted commands. (obj and view are unused.)
u32 __fastcall hal_EmitPolygon(u8** dlp, u32* poly, HalObject* obj, u32 prevFlags, HalView* view)
{
    (void)obj;
    (void)view;
    const u32 flags = poly[0];
    const u32 w1 = poly[1];
    const u16* vtx = (const u16*)(poly + ((w1 >> 18) & 0x3f));
    const u32* col = poly + ((w1 >> 12) & 0x3f);
    const u16* nrm = (const u16*)(poly + ((w1 >> 6) & 0x3f));
    const s16* uv = (const s16*)(poly + (w1 & 0x3f));
    u8* d = *dlp;

    if ((flags ^ prevFlags) & 0x80) {
        d = Reserve(d, 4);
        d[0] = DLOP_CULL;
        d[1] = ~(flags >> 7) & 1;
        d += 4;
    }

    const bool quad = (flags & 8) != 0;
    const bool tex = (flags & 4) != 0;
    const bool lit = (flags & 0x40) != 0;
    const u32 mode = flags & 0x30;
    // 0 flat, 1 gouraud with the face normal, 2 gouraud lit with one colour, 3 full gouraud
    int cls = 0;
    if (mode == 0x10)
        cls = 1;
    else if (mode == 0x20)
        cls = lit ? 2 : 0;
    else if (mode == 0x30)
        cls = 3;
    const int nv = quad ? 4 : 3;

    u32 size;
    u32 uvOff;
    u8 op;
    if (cls != 0) {
        op = (quad ? DLOP_QUAD_G : DLOP_TRI_G) + (tex ? 1 : 0);
        size = quad ? 0x28 : 0x20;
        uvOff = size;
        if (tex)
            size += quad ? 0x20 : 0x18;
    } else {
        op = (quad ? DLOP_QUAD_F : DLOP_TRI_F) + (tex ? 1 : 0);
        size = 0x14;
        uvOff = 0x14;
        if (tex)
            size += quad ? 0x20 : 0x18;
    }
    d = Reserve(d, size);
    d[0] = op;
    Put32(d, 4, flags);
    for (int i = 0; i < nv; i++)
        Put16(d, 8 + i * 2, vtx[i]);
    if (cls != 0) {
        const u32 nOff = quad ? 0x10 : 0x0e;
        const u32 cOff = quad ? 0x18 : 0x14;
        for (int i = 0; i < nv; i++) {
            Put16(d, nOff + i * 2, cls == 1 ? nrm[0] : nrm[i]);
            Put32(d, cOff + i * 4, (cls == 2) ? col[0] : col[i]);
        }
    } else {
        Put16(d, quad ? 2 : 0x0e, nrm[0]);
        Put32(d, 0x10, col[0]);
    }
    if (tex) {
        for (int i = 0; i < nv * 2; i++)
            PutF(d, uvOff + i * 4, (f32)uv[i] * (1.0f / 4096.0f));
    }
    *dlp = d + size;
    return flags;
}
RE_HOOK(0x0056A430, hal_EmitPolygon);

// Depth bucket of a translucent polygon: view-space z of its first vertex, 4 buckets per unit
// (0..0x1ff). Bit 0x200 splits off the decal/two-sided polygons (flags 0x10, or 0x60 together).
static u32 TransBucket(HalMatrix* modelView, HalObject* obj, const u32* poly)
{
    u32 vi = *(const u16*)(poly + ((poly[1] >> 18) & 0x3f));
    const HalMatrix* m = modelView;
    f32 z;
    if (obj->flags & 1) {
        const f32* v = (const f32*)obj->verts + vi * 3;
        z = v[1] * m->m[7] + v[2] * m->m[8];
        z = v[0] * m->m[6] + z;
    } else {
        const s16* v = (const s16*)obj->verts + vi * 4;
        f32 x = (f32)v[0] * (1.0f / 256.0f);
        f32 y = (f32)v[1] * (1.0f / 256.0f);
        f32 zz = (f32)v[2] * (1.0f / 256.0f);
        z = y * m->m[7] + zz * m->m[8];
        z = x * m->m[6] + z;
    }
    z += m->t.z;
    int b = (int)(z * 256.0f * (1.0f / 64.0f));
    if (b < 0)
        b = 0;
    else if (b >= 0x200)
        b = 0x1ff;
    return (u32)b;
}

static inline bool IsDecal(u32 flags) { return (flags & 0x10) || (flags & 0x60) == 0x60; }

// Header common to the solid and translucent DLs: render mode, lighting enable, vertex load.
static u8* EmitObjectHeader(u8* dl, HalObject* obj, HalView* view)
{
    dl = hal_EmitRenderMode(dl, obj->flags, view);
    dl = Reserve(dl, 4);
    dl[0] = DLOP_LIGHTING;
    dl[1] = ~(obj->flags >> 20) & 1;
    dl += 4;
    dl = Reserve(dl, sizeof(HalDLVertices));
    HalDLVertices* v = (HalDLVertices*)dl;
    dl[0] = DLOP_VERTICES;
    dl[1] = obj->flags & 1;
    dl[2] = (obj->flags >> 1) & 1;
    v->verts = obj->verts;
    v->normals = obj->normals;
    v->count = obj->numVerts;
    v->normalCount = obj->numNormals;
    return dl + sizeof(HalDLVertices);
}

// Trailer: pop lights, lighting off, end of list.
static u8* EmitObjectTrailer(u8* dl)
{
    dl = Reserve(dl, 4);
    dl[0] = DLOP_POP_LIGHTS;
    dl += 4;
    dl = Reserve(dl, 4);
    dl[0] = DLOP_LIGHTING;
    dl[1] = 0;
    dl += 4;
    dl = Reserve(dl, 4);
    dl[0] = DLOP_END;
    return dl + 4;
}

// 0056b560: compile a mesh object. Sets obj->solidDL / transDL (NULL if empty). With addToLists
// the DLs are also queued in the solid list / translucent depth bucket of the current view.
// Always returns 1.
u32 __fastcall hal_BuildMeshDL(HalMatrix* modelView, HalMatrix* viewToModel, HalObject* obj, HalView* view,
                               u8 addToLists)
{
    (void)viewToModel;
    hal_ObjectBeginDL(obj);
    bool hasOpaque = false;
    bool hasTrans = false;
    HalSortNode* node = hal_NextSortStamp();
    const u8 stamp = g_halSortStamp;

    // pass 1: bucket every polygon
    for (HalMesh* mesh = (HalMesh*)obj->prims; mesh; mesh = mesh->next) {
        u32* p = mesh->polys;
        for (u32 i = 0; i < mesh->numPolys; i++) {
            u32 flags = p[0];
            if (!(flags & 0x100)) {
                bool toTrans = (flags & 2) != 0;
                u32 idx = 0;
                if (!toTrans) {
                    hasOpaque = true;
                    u32 mat = p[2] >> 16;
                    if ((g_halMaterials[mat].flags & 1) && (flags & 4)) {
                        // textured: colour-keyed textures go to the translucent pass
                        if (!g_halNoColourKeySplit && TexHasColourKey(g_halMaterials[mat].texture))
                            toTrans = true;
                        else
                            idx = g_halMaterials[mat].texture * 2 + 2;
                    }
                }
                if (toTrans) {
                    hasTrans = true;
                    idx = TransBucket(modelView, obj, p);
                    if (IsDecal(flags))
                        idx |= 0x200;
                    HalSortNode* n = node++;
                    n->poly = p;
                    if (g_halSortTabB[idx] == stamp) {
                        n->next = g_halSortHeadB[idx];
                    } else {
                        n->next = NULL;
                        g_halSortTabB[idx] = stamp;
                    }
                    g_halSortHeadB[idx] = n;
                } else {
                    if (IsDecal(flags))
                        idx |= 1;
                    HalSortNode* n = node++;
                    n->poly = p;
                    if (g_halSortTabA[idx] == stamp) {
                        n->next = g_halSortHeadA[idx];
                    } else {
                        n->next = NULL;
                        g_halSortTabA[idx] = stamp;
                    }
                    g_halSortHeadA[idx] = n;
                }
            }
            p += (p[1] >> 24) & 0x3f;
        }
    }

    // opaque DL: buckets in index order (index 0/1 untextured, then by texture); bit 0 = decal
    if (hasOpaque) {
        HalDLBlock* blk = hal_DLAllocBlock();
        u8* dl = blk->data;
        g_halDLEnd = blk->data + 0xfff;
        obj->solidDL = dl;
        if (addToLists) {
            HalSolidEntry* e = &g_halSolidList[g_halSolidCount];
            e->dl = dl;
            e->modelView = g_halMatrixPoolCur;
            e->viewToModel = g_halMatrixPoolCur + 1;
            e->object = obj;
            g_halSolidCount++;
            if (g_halSolidCount >= HAL_MAX_SOLID_LISTS)
                hal_AssertFail("hal_solidlist_num<MAX_SOLID_LISTS", "hal.c", 0x351);
        }
        dl = EmitObjectHeader(dl, obj, view);
        u32 prevMat = 0xffffffff;
        for (u32 idx = 0; idx < 0x1002; idx++) {
            if (g_halSortTabA[idx] != stamp)
                continue;
            HalSortNode* n = g_halSortHeadA[idx];
            dl = Reserve(dl, 4);
            dl[0] = DLOP_SORT_PASS;
            dl[1] = idx & 1;
            dl += 4;
            u32 mat = n->poly[2] >> 16;
            if (mat != prevMat) {
                dl = hal_EmitOpaqueMaterial(dl, (u16)mat, obj->flags, (idx & ~1u) != 0 ? 0 : 4);
                prevMat = mat;
            }
            u32 state = ~n->poly[0];
            do {
                state = hal_EmitPolygon(&dl, n->poly, obj, state, view);
                n = n->next;
            } while (n);
        }
        dl = EmitObjectTrailer(dl);
    } else {
        obj->solidDL = NULL;
    }

    // translucent DL: back to front (highest bucket first)
    if (hasTrans) {
        HalDLBlock* blk = hal_DLAllocBlock();
        u8* dl = blk->data;
        g_halDLEnd = blk->data + 0xfff;
        obj->transDL = dl;
        if (addToLists) {
            int b = (int)(modelView->t.z * 256.0f * (1.0f / 512.0f));
            if (b < 0)
                b = 0;
            else if (b >= 0x40)
                b = 0x3f;
            HalTransEntry** head = &g_halTransBuckets[g_halViewIndex * 0x60 + b];
            HalTransEntry* e = &g_halTransList[g_halTransCount];
            HalTransEntry* prev = *head;
            *head = e;
            e->next = prev;
            e->dl = dl;
            e->modelView = g_halMatrixPoolCur;
            e->viewToModel = g_halMatrixPoolCur + 1;
            e->object = obj;
            e->noSolidPart = !hasOpaque;
            g_halTransCount++;
            if ((int)g_halTransCount >= HAL_MAX_TRANS_LISTS)
                hal_AssertFail("hal_translist_num<MAX_TRANS_LISTS", "hal.c", 0x3ab);
        }
        dl = EmitObjectHeader(dl, obj, view);
        u32 prevMat = 0xffffffff;
        for (int idx = 0x3ff; idx >= 0; idx--) {
            if (g_halSortTabB[idx] != stamp)
                continue;
            HalSortNode* n = g_halSortHeadB[idx];
            u32 state = ~n->poly[0];
            do {
                u32 mat = n->poly[2] >> 16;
                if (mat != prevMat) {
                    dl = Reserve(dl, 4);
                    dl[0] = DLOP_SORT_PASS;
                    dl[1] = (idx & 0x200) ? 1 : 0;
                    dl += 4;
                    dl = hal_EmitTransMaterial(dl, (u16)mat, obj->flags, ~n->poly[0] & 4);
                    prevMat = mat;
                }
                state = hal_EmitPolygon(&dl, n->poly, obj, state, view);
                n = n->next;
            } while (n);
        }
        dl = EmitObjectTrailer(dl);
    } else {
        obj->transDL = NULL;
    }
    hal_ResetFrameDL();
    return 1;
}
RE_HOOK(0x0056B560, hal_BuildMeshDL);

// 0056c280: build the DL of any object: sprites (0x40000000), heightmaps (0x80000000) or mesh.
u8 __fastcall hal_BuildObjectDL(HalMatrix* modelView, HalMatrix* viewToModel, HalObject* obj, HalView* view)
{
    if (obj->flags & HALOBJ_FIXEDDEPTH)
        hal_SetFogDistance(view, obj->fogDist);
    if (obj->flags & HALOBJ_SPRITES)
        return (u8)hal_BuildSpriteDL(modelView, obj, view);
    if (obj->flags & HALOBJ_HEIGHTMAP)
        return (u8)hal_BuildHeightmapDL(modelView, obj, view);
    return (u8)hal_BuildMeshDL(modelView, viewToModel, obj, view, 1);
}
RE_HOOK(0x0056C280, hal_BuildObjectDL);
