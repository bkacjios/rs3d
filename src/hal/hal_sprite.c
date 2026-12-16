// HAL sprite and heightmap compilers (hal/hal.c): 0x0056c2f0 hal_BuildSpriteDL,
// 0x0056c7e0 hal_EmitSprite, 0x0056ce40 hal_BuildHeightmapDL.
#include <math.h>
#include <string.h>
#include "re/hook.h"
#include "renderer/hal.h"

RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00569E70, HalDLBlock*, __cdecl, hal_DLAllocBlock, (void));
RE_FUNC(0x0056BE90, u8*, __cdecl, hal_NextSortStamp, (void));
RE_FUNC(0x0056A330, u8*, __fastcall, hal_EmitRenderMode, (u8* dl, u32 objFlags, HalView* view));
RE_FUNC(0x0056BEF0, u8*, __fastcall, hal_EmitOpaqueMaterial, (u8* dl, u16 mat, u32 objFlags, u32 flags));
RE_FUNC(0x0056BF40, u8*, __fastcall, hal_EmitTransMaterial, (u8* dl, u16 mat, u32 objFlags, u32 flags));
RE_FUNC(0x00568950, void, __fastcall, hal_MtxTransformPoint, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x005689D0, void, __fastcall, hal_MtxRotateVector, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x00568A80, f32, __fastcall, hal_VecNormalize, (HalVec3* v));
RE_FUNC(0x00568B00, f32, __fastcall, hal_VecDot, (HalVec3* a, HalVec3* b));
RE_FUNC(0x00568BA0, f32, __fastcall, hal_VecCross2D, (f32* a, f32* b));

#define g_halMaterials     RE_ARRAY(0x0079ae80, HalMaterial)
#define g_halDLEnd         RE_GLOBAL(0x007ace80, u8*)
#define g_halSortStamp     RE_GLOBAL(0x00797e60, u8)
#define g_halSortTabA      RE_ARRAY(0x00747188, u8)
#define g_halSortTabB      RE_ARRAY(0x00742d60, u8)
#define g_halSortHeadA     RE_ARRAY(0x00743180, void*)
#define g_halSortHeadB     RE_ARRAY(0x00741d60, void*)
#define g_halSolidList     RE_ARRAY(0x0073dd20, HalSolidEntry)
#define g_halSolidCount    RE_GLOBAL(0x00743174, u32)
#define g_halTransList     RE_ARRAY(0x00797e80, HalTransEntry)
#define g_halTransCount    RE_GLOBAL(0x00796654, u32)
#define g_halTransBuckets  RE_ARRAY(0x00796660, HalTransEntry*)
#define g_halViewIndex     RE_GLOBAL(0x0073d7bc, u32)
#define g_halMatrixPoolCur RE_GLOBAL(0x0073d7c4, HalMatrix*)
#define g_halFrameParity   RE_GLOBAL(0x00790818, u8)
#define g_halSpritePool    RE_ARRAY(0x007905d0, f32*)   // [2] vertex pools by frame parity (HAL_VTXBUF_SIZE vertices)
#define g_halSpriteVerts   RE_GLOBAL(0x00797e68, u32)   // vertices used this frame
#define g_halPatchCount    RE_GLOBAL(0x0073d7b8, u32)   // heightmap patches emitted (stat)
#define g_halWhite         RE_GLOBAL(0x0063b008, u32)   // 0xffffffff, default sprite colour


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

typedef struct SortNode SortNode;
struct SortNode {
    SortNode* next;
    HalSprite* spr;
};

enum { SPR_ROTATE = 1, SPR_ALIGN = 2, SPR_TRANSLUCENT = 0x100, SPR_OWNCOLOUR = 0x200, SPR_ROT90 = 0x400,
       SPR_FLIPU = 0x800, SPR_FLIPV = 0x1000 };


// 0056c7e0: emit one camera-facing sprite: 4 view-space vertices in the per-frame sprite pool,
// then DLOP_VERTICES (float, 4 verts, no normals) and a textured flat quad (op 0x33).
// The sprite is rotated by `angle` (flag 1), or aligned to its projected velocity pos2 (flag 2);
// the pivot (1/256 units, from the centre) is the rotation centre. Flags 0x800/0x1000 flip U/V,
// 0x400 rotates the texture 90 degrees, 0x200 uses the sprite's own colour (else white).
// A velocity-aligned sprite with zero projected velocity is skipped (returns dl unchanged, but
// its vertex slot stays allocated).
u8* __fastcall hal_EmitSprite(u8* dl, HalSprite* spr, HalMatrix* modelView)
{
    HalVec3 local, pos;
    local.x = spr->pos[0] * (1.0f / 256.0f);
    local.y = spr->pos[1] * (1.0f / 256.0f);
    local.z = spr->pos[2] * (1.0f / 256.0f);
    hal_MtxTransformPoint(modelView, &local, &pos);

    u32 used = g_halSpriteVerts;
    f32* vtx = g_halSpritePool[g_halFrameParity] + used * 3;
    g_halSpriteVerts = used + 4;
    if (g_halSpriteVerts >= HAL_VTXBUF_SIZE)
        hal_AssertFail("hal_vtx_num<HAL_VTXBUF_SIZE", "hal.c", 0x43f);
    vtx[2] = vtx[5] = vtx[8] = vtx[11] = pos.z;

    const f32 w = spr->width;
    const f32 h = spr->height;
    const u16 flags = spr->flags;
    if ((flags & (SPR_ROTATE | SPR_ALIGN)) == 0) {
        pos.x -= w * 0.5f;
        pos.y -= h * 0.5f;
        vtx[0] = pos.x;
        vtx[1] = pos.y;
        vtx[3] = pos.x + w;
        vtx[4] = pos.y;
        vtx[6] = pos.x;
        vtx[7] = pos.y + h;
        vtx[9] = pos.x + w;
        vtx[10] = pos.y + h;
    } else {
        f32 pivotX = spr->pivotX * (1.0f / 256.0f);
        f32 pivotY = spr->pivotY * (1.0f / 256.0f);
        f32 sn, cs;
        if (!(flags & SPR_ALIGN)) {
            long double ang = (flags & SPR_ROTATE) ? (long double)spr->angle * (long double)0.017453292f : 0.0L;
            if (flags & SPR_ROT90)
                ang += (long double)1.5707964f;
            sn = (f32)sinl(ang);
            cs = (f32)cosl(ang);
        } else {
            HalVec3 v2, dir;
            v2.x = spr->pos2[0] * (1.0f / 256.0f);
            v2.y = spr->pos2[1] * (1.0f / 256.0f);
            v2.z = spr->pos2[2] * (1.0f / 256.0f);
            hal_MtxRotateVector(modelView, &v2, &dir);
            dir.z = 0.0f;
            if (dir.x == 0.0f && dir.y == 0.0f)
                return dl;
            hal_VecNormalize(&dir);
            HalVec3 down = {0.0f, -1.0f, 0.0f};
            cs = hal_VecDot(&down, &dir);
            sn = sqrtf(1.0f - cs * cs);
            if (hal_VecCross2D(&down.x, &dir.x) > 0.0f)
                sn = -sn;
        }
        const f32 a = w * 0.5f + pivotX; // pivot distances from the left/top edge
        const f32 b = h * 0.5f + pivotY;
        const f32 cA = cs * a, sB = sn * b, sA = sn * a, cB = cs * b;
        vtx[0] = pos.x - cA - sB;
        vtx[1] = (sA + pos.y) - cB;
        const f32 wr = w - a; // remaining width/height beyond the pivot
        const f32 wc = wr * cs;
        const f32 ws = wr * sn;
        vtx[3] = (wc + pos.x) - sB;
        vtx[4] = (pos.y - ws) - cB;
        const f32 hr = h - b;
        const f32 hs = hr * sn;
        const f32 hc = hr * cs;
        vtx[6] = (pos.x - cA) + hs;
        vtx[7] = hc + sA + pos.y;
        vtx[9] = hs + wc + pos.x;
        vtx[10] = (pos.y - ws) + hc;
    }

    const f32 uL = (flags & SPR_FLIPU) ? 1.0f : 0.0f;
    const f32 uR = (flags & SPR_FLIPU) ? 0.0f : 1.0f;
    const f32 vT = (flags & SPR_FLIPV) ? 1.0f : 0.0f;
    const f32 vB = (flags & SPR_FLIPV) ? 0.0f : 1.0f;

    dl = Reserve(dl, 0x14);
    HalDLVertices* hv = (HalDLVertices*)dl;
    hv->op = DLOP_VERTICES;
    hv->isFloat = 1;
    hv->b2 = 1;
    hv->verts = vtx;
    hv->normals = NULL;
    hv->count = 4;
    hv->normalCount = 0;
    dl += 0x14;

    dl = Reserve(dl, 0x34);
    dl[0] = DLOP_QUAD_FT;
    Put32(dl, 4, 0x8c);
    Put16(dl, 8, 0);
    Put16(dl, 10, 1);
    Put16(dl, 12, 3);
    Put16(dl, 14, 2);
    Put16(dl, 2, 0);
    Put32(dl, 0x10, (flags & SPR_OWNCOLOUR) ? spr->rgba : g_halWhite);
    f32 uv[8];
    if (flags & SPR_ROT90) {
        uv[0] = uL; uv[1] = vB; uv[2] = uL; uv[3] = vT;
        uv[4] = uR; uv[5] = vT; uv[6] = uR; uv[7] = vB;
    } else {
        uv[0] = uL; uv[1] = vT; uv[2] = uR; uv[3] = vT;
        uv[4] = uR; uv[5] = vB; uv[6] = uL; uv[7] = vB;
    }
    for (int i = 0; i < 8; i++)
        PutF(dl, 0x14 + i * 4, uv[i]);
    return dl + 0x34;
}
RE_HOOK(0x0056C7E0, hal_EmitSprite);

// View-space depth of a sprite centre, 4 buckets per unit, 0..0x1ff.
static u32 SpriteBucket(const HalMatrix* m, const HalSprite* s)
{
    f32 x = s->pos[0] * (1.0f / 256.0f);
    f32 y = s->pos[1] * (1.0f / 256.0f);
    f32 z = s->pos[2] * (1.0f / 256.0f);
    f32 d = y * m->m[7] + z * m->m[8];
    d = x * m->m[6] + d;
    d += m->t.z;
    int b = (int)(d * 256.0f * (1.0f / 64.0f));
    if (b < 0)
        b = 0;
    else if (b >= 0x200)
        b = 0x1ff;
    return (u32)b;
}

// 0056c2f0: compile a billboard list. Opaque sprites are bucketed by texture, translucent ones by
// depth (back to front). Quirk preserved: for opaque sprites only the head of each texture
// bucket is emitted (the most recently listed sprite of that texture). Both DLs are queued with
// NULL matrices (sprites are already camera space after hal_EmitSprite's transform; the
// modelView is applied at emit time). Returns 1.
u32 __fastcall hal_BuildSpriteDL(HalMatrix* modelView, HalObject* obj, HalView* view)
{
    int minA = 0x7fffffff, maxA = (int)0x80000000;
    bool hasOpaque = false, hasTrans = false;
    SortNode* node = (SortNode*)hal_NextSortStamp();
    const u8 stamp = g_halSortStamp;

    for (HalSprite* s = (HalSprite*)obj->prims; s; s = s->next) {
        SortNode* n = node++;
        n->spr = s;
        if (!(s->flags & SPR_TRANSLUCENT)) {
            hasOpaque = true;
            int idx = g_halMaterials[s->material].texture * 2 + 2;
            if (idx < minA)
                minA = idx;
            if (idx > maxA)
                maxA = idx;
            if (g_halSortTabA[idx] == stamp) {
                n->next = (SortNode*)g_halSortHeadA[idx];
            } else {
                n->next = NULL;
                g_halSortTabA[idx] = stamp;
            }
            g_halSortHeadA[idx] = n;
        } else {
            hasTrans = true;
            u32 idx = SpriteBucket(modelView, s);
            if (g_halSortTabB[idx] == stamp) {
                n->next = (SortNode*)g_halSortHeadB[idx];
            } else {
                n->next = NULL;
                g_halSortTabB[idx] = stamp;
            }
            g_halSortHeadB[idx] = n;
        }
    }

    if (hasOpaque) {
        HalDLBlock* blk = hal_DLAllocBlock();
        u8* dl = blk->data;
        g_halDLEnd = blk->data + 0xfff;
        obj->solidDL = dl;
        HalSolidEntry* e = &g_halSolidList[g_halSolidCount];
        e->dl = dl;
        e->modelView = NULL;
        e->viewToModel = NULL;
        e->object = obj;
        g_halSolidCount++;
        if (g_halSolidCount >= HAL_MAX_SOLID_LISTS)
            hal_AssertFail("hal_solidlist_num<MAX_SOLID_LIST", "hal.c", 0x562);
        dl = hal_EmitRenderMode(dl, obj->flags, view);
        dl = Reserve(dl, 4);
        dl[0] = DLOP_SORT_PASS;
        dl[1] = 0;
        dl += 4;
        dl = Reserve(dl, 4);
        dl[0] = DLOP_CULL;
        dl[1] = 0;
        dl += 4;
        for (int idx = minA; idx <= maxA; idx++) {
            if (g_halSortTabA[idx] != stamp)
                continue;
            HalSprite* s = ((SortNode*)g_halSortHeadA[idx])->spr;
            dl = hal_EmitOpaqueMaterial(dl, s->material, obj->flags, 0);
            dl = hal_EmitSprite(dl, s, modelView);
        }
        dl = Reserve(dl, 4);
        dl[0] = DLOP_END;
    } else {
        obj->solidDL = NULL;
    }

    if (!hasTrans) {
        obj->transDL = NULL;
        return 1;
    }
    HalDLBlock* blk = hal_DLAllocBlock();
    u8* dl = blk->data;
    g_halDLEnd = blk->data + 0xfff;
    obj->transDL = dl;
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
    e->modelView = NULL;
    e->viewToModel = NULL;
    e->object = obj;
    e->noSolidPart = !hasOpaque;
    g_halTransCount++;
    if ((int)g_halTransCount >= HAL_MAX_TRANS_LISTS)
        hal_AssertFail("hal_translist_num<MAX_TRANS_LIST", "hal.c", 0x58d);
    dl = hal_EmitRenderMode(dl, obj->flags, view);
    dl = Reserve(dl, 4);
    dl[0] = DLOP_SORT_PASS;
    dl[1] = 0;
    dl += 4;
    dl = Reserve(dl, 4);
    dl[0] = DLOP_CULL;
    dl[1] = 0;
    dl += 4;
    u32 prevMat = 0xffffffff;
    for (int idx = 0x3ff; idx >= 0; idx--) {
        if (g_halSortTabB[idx] != stamp)
            continue;
        for (SortNode* n = (SortNode*)g_halSortHeadB[idx]; n; n = n->next) {
            u32 mat = n->spr->material;
            if (mat != prevMat) {
                dl = hal_EmitTransMaterial(dl, (u16)mat, obj->flags, 0);
                prevMat = mat;
            }
            dl = hal_EmitSprite(dl, n->spr, modelView);
        }
    }
    dl = Reserve(dl, 4);
    dl[0] = DLOP_END;
    return 1;
}
RE_HOOK(0x0056C2F0, hal_BuildSpriteDL);

// 0056ce40: compile a heightmap object: one DLOP_HEIGHTMAP (0x34 bytes) per patch record
// (12 dwords copied verbatim, including the list link; the material index is the u16 at +0x2c).
// b1 of the op is "material is textured". Quirk preserved: when a patch repeats the previous
// material, b1 is the low byte of the material index instead (the original reloads bl from the
// saved index). Solid list only (viewToModel NULL). Returns 1.
u32 __fastcall hal_BuildHeightmapDL(HalMatrix* modelView, HalObject* obj, HalView* view)
{
    (void)modelView;
    if (!obj->prims) {
        obj->solidDL = NULL;
        obj->transDL = NULL;
        return 1;
    }
    HalDLBlock* blk = hal_DLAllocBlock();
    u8* dl = blk->data;
    g_halDLEnd = blk->data + 0xfff;
    obj->solidDL = dl;
    HalSolidEntry* e = &g_halSolidList[g_halSolidCount];
    e->dl = dl;
    e->modelView = g_halMatrixPoolCur;
    e->viewToModel = NULL;
    e->object = obj;
    g_halSolidCount++;
    if (g_halSolidCount >= HAL_MAX_SOLID_LISTS)
        hal_AssertFail("hal_solidlist_num<MAX_SOLID_LIST", "hal.c", 0x5d3);
    dl = hal_EmitRenderMode(dl, obj->flags, view);
    dl = Reserve(dl, 4);
    dl[0] = DLOP_SORT_PASS;
    dl[1] = 1;
    dl += 4;
    dl = Reserve(dl, 4);
    dl[0] = DLOP_CULL;
    dl[1] = 1;
    dl += 4;
    u16 prevMat = 0xffff;
    for (u8* patch = (u8*)obj->prims; patch; patch = *(u8**)patch) {
        u16 mat;
        memcpy(&mat, patch + 0x2c, 2);
        u8 b1 = (u8)prevMat;
        if (mat != prevMat) {
            b1 = g_halMaterials[mat].flags & 1;
            dl = hal_EmitOpaqueMaterial(dl, mat, obj->flags, b1 ? 0 : 4);
            prevMat = mat;
        }
        dl = Reserve(dl, 0x34);
        dl[0] = DLOP_HEIGHTMAP;
        dl[1] = b1;
        memcpy(dl + 4, patch, 0x30);
        dl += 0x34;
        g_halPatchCount++;
    }
    dl = Reserve(dl, 4);
    dl[0] = DLOP_END;
    obj->transDL = NULL;
    return 1;
}
RE_HOOK(0x0056CE40, hal_BuildHeightmapDL);
