// Snowspeeder tow cable (src/craft/towcable.c). Decompiled from ROGUE SQUADRON.EXE v1.0. TowCable_Update (rope simulation), TowCable_SegmentMatrix,
// TowCable_Draw and TowCable_CheckWrap are still original.
#include "craft/towcable.h"
#include "main/viewport.h"
#include "craft/craft_obj.h"
#include "weapons/weapons.h"
#include "main/camera.h"
RE_VAR_DEF(0x007080F8, 0x4, TowSegment *, g_TowSegs);

static const char k_towFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\towcable.c";

// 0x0041d560: allocate the segments and give each a "cable" model instance.
void __cdecl TowCable_Create(void)
{
    g_TowSegs = (TowSegment*)gsys_malloc(TOW_SEGMENTS * sizeof(TowSegment), 0);
    if (g_TowSegs == NULL)
        Assert_Fail("tc_info!=NULL", k_towFile, 0x83);
    Model_LoadPackage("gnrc_stuff/tow_cable", NULL, 0, 0);
    ModelDef* def = Model_FindPooledDef((char*)"cable");
    if (def == NULL)
        Assert_Fail("op!=NULL", k_towFile, 0x87);
    for (u32 i = 0; i < TOW_SEGMENTS; i++)
        Model_CreateSingleInst(def, &g_TowSegs[i].inst.inst);
    g_TowCable.serial = 0;
}
RE_HOOK(0x0041D560, TowCable_Create);

// 0x0041d61f
void __cdecl TowCable_Reset(void)
{
    g_TowCable.state = TOWST_IDLE;
}
RE_HOOK(0x0041D61F, TowCable_Reset);

// 0x0041d634: hook the cable at `frame` (frame + velocity, 0x30 bytes copied), optionally with
// an anchor point. Clears the caller's two wrap flags.
void __cdecl TowCable_Attach(ObjFrame* frame, f32* anchor, u8* flags)
{
    TowCable* tc = &g_TowCable;
    if (anchor != NULL) {
        tc->anchor.x = anchor[0];
        tc->anchor.y = anchor[1];
        tc->anchor.z = anchor[2];
        tc->hasAnchor = 1;
    } else {
        tc->hasAnchor = 0;
    }
    tc->state = TOWST_ATTACH;
    const f32* src = (const f32*)frame;
    for (int i = 0; i < 12; i++)
        tc->hook[i] = src[i];
    tc->head = 0;
    tc->count = 0;
    flags[0] = 0;
    flags[1] = 0;
    tc->serial = tc->serial + 1;
}
RE_HOOK(0x0041D634, TowCable_Attach);

// 0x0041d6b6
u32 __cdecl TowCable_GetSerial(void)
{
    return g_TowCable.serial;
}
RE_HOOK(0x0041D6B6, TowCable_GetSerial);

// 0x0041e03b: tc->end = tip of the head segment (pos + forward column), or 0 if not placed.
void __cdecl TowCable_UpdateEnd(TowCable* tc)
{
    TowSegment* s = &g_TowSegs[tc->head];
    if (s->active == 0) {
        tc->end.z = 0.0f;
        tc->end.y = 0.0f;
        tc->end.x = 0.0f;
    } else {
        tc->end.x = s->pos.x + s->mtx.m[2];
        tc->end.y = s->pos.y + s->mtx.m[5];
        tc->end.z = s->pos.z + s->mtx.m[8];
    }
}
RE_HOOK(0x0041E03B, TowCable_UpdateEnd);

// 0x0041e127: empty; TowCable_Update stores its result (0) in hasAnchor.
u8 __cdecl TowCable_Nop(void)
{
    return 0;
}
RE_HOOK(0x0041E127, TowCable_Nop);

// 0x0041e2c3
void __cdecl TowCable_Release(void)
{
    TowCable* tc = &g_TowCable;
    tc->state = TOWST_RELEASED;
    TowCable_UpdateEnd(tc);
    tc->endFallSpeed = 0.0f;
}
RE_HOOK(0x0041E2C3, TowCable_Release);

// 0x0041e2ee
void __cdecl TowCable_Wrap(void)
{
    TowCable* tc = &g_TowCable;
    tc->state = TOWST_WRAPPED;
    TowCable_UpdateEnd(tc);
    tc->endFallSpeed = 0.0f;
}
RE_HOOK(0x0041E2EE, TowCable_Wrap);

// 0x0041e319: a wrapped cable whose attach serial matches is released (the walker died).
u32 __cdecl TowCable_CheckTarget(u32 serial)
{
    u32 state = g_TowCable.state;
    if (state == TOWST_WRAPPED && g_TowCable.serial == serial)
        g_TowCable.state = TOWST_RELEASED;
    return state;
}
RE_HOOK(0x0041E319, TowCable_CheckTarget);

// 0x0041e33c
u8 __cdecl TowCable_IsIdle(void)
{
    return (g_TowCable.state == TOWST_IDLE || g_TowCable.state == TOWST_RELEASED) ? 1 : 0;
}
RE_HOOK(0x0041E33C, TowCable_IsIdle);

// 0x0041e5f0
void __cdecl TowCable_Free(void)
{
    for (u32 i = 0; i < TOW_SEGMENTS; i++)
        Model_FreeInst(&g_TowSegs[i].inst.inst);
    gsys_free(g_TowSegs);
}
RE_HOOK(0x0041E5F0, TowCable_Free);

// Up vector the segments are built around.
#define k_towUp RE_GLOBAL(0x005E9ED0, HalVec3)   // (0, 1, 0)

// 0x0041df87: segment matrix: columns (side, up, dir) at pos, scaled (0.0004, 0.0004, length)
// in model space (the cable model is a unit-length strand along z). tc is not used.
void __cdecl TowCable_SegmentMatrix(TowCable* tc, TowSegment* seg, HalVec3* dir, f32 length, HalVec3* pos)
{
    (void)tc;
    HalMatrix m;
    m.t = *pos;
    m.m[2] = dir->x;
    m.m[5] = dir->y;
    m.m[8] = dir->z;
    HalVec3 side, up;
    hal_VecCross(&side, &k_towUp, dir);
    hal_VecNormalize(&side);
    m.m[0] = side.x;
    m.m[3] = side.y;
    m.m[6] = side.z;
    hal_VecCross(&up, dir, &side);
    m.m[1] = up.x;
    m.m[4] = up.y;
    m.m[7] = up.z;
    HalMatrix scale;
    hal_MtxSetScale(&scale, 0.0004f, 0.0004f, length);
    hal_MtxMul(&m, &scale, &seg->mtx);
}
RE_HOOK(0x0041DF87, TowCable_SegmentMatrix);

// 0x0041e12e: draw the placed segments, newest first. The strand is widened with the distance
// from viewport 0's camera (width factor (dist - 1.2) * 6.2, clamped to 1..15) so it stays
// visible far away. drawArgs is the DrawMsgArgs.
void __cdecl TowCable_Draw(void* drawArgs)
{
    TowCable* tc = &g_TowCable;
    if (tc->state == TOWST_IDLE)
        return;
    for (s32 i = 0; i < tc->count; i++) {
        s32 idx = tc->head - i;
        if (idx < 0)
            idx += TOW_SEGMENTS;
        TowSegment* seg = &g_TowSegs[idx];
        if (seg->active == 0)
            continue;
        Camera* cam = Viewport_ActiveCamera(0);
        HalVec3 d = { seg->pos.x - cam->pos.x, seg->pos.y - cam->pos.y, seg->pos.z - cam->pos.z };
        long double wl = ((long double)hal_VecLength(&d) - 1.2f) * 6.2f;
        f32 w = (f32)wl;
        if (!(wl >= 1.0f))   // x87: NaN too
            w = 1.0f;
        else if (w > 15.0f)
            w = 15.0f;
        HalVec3 center = { seg->mtx.m[6] * 0.165f + seg->pos.x, seg->mtx.m[7] * 0.165f + seg->pos.y,
                           seg->mtx.m[8] * 0.165f + seg->pos.z };
        HalMatrix scale;
        hal_MtxSetScale(&scale, w, w, 1.0f);
        hal_MtxMul(&seg->mtx, &scale, ModelInst_Matrix(&seg->inst.inst));
        Model_Draw(((DrawMsgArgs*)drawArgs)->view, &seg->inst.inst, (ObjFrame*)&center, 0.33f);
    }
}
RE_HOOK(0x0041E12E, TowCable_Draw);

// 0x0041e377: follow the speeder around the walker's four legs (frames at stride 0x30 from
// `legs`). flags[0] = direction (0 none yet, 1 increasing leg index, 2 decreasing), flags[1] =
// current leg. Returns 0 (the cable slips) when the nearest leg is farther than radius or the
// speeder skipped a leg / turned back; a full lap (passing leg 0 going up, leg 3 going down)
// increments *laps.
u8 __cdecl TowCable_CheckWrap(ObjBody* body, u8* flags, HalVec3* legs, f32 radius, u8* laps)
{
    const HalVec3* pos = (const HalVec3*)body;
    f32 best = 1000.0f;
    u8 nearest;   // (uninitialised in the original if no distance compares below 1000)
    for (u8 i = 0; i < 4; i++) {
        const HalVec3* leg = (const HalVec3*)((const u8*)legs + i * 0x30);
        HalVec3 d = { leg->x - pos->x, leg->y - pos->y, leg->z - pos->z };
        f32 len = hal_VecLength(&d);
        if (!(len >= best)) {   // x87: NaN counts as nearer
            best = len;
            nearest = i;
        }
    }
    if (best > radius)
        return 0;
    const u8 leg = flags[1];
    if (nearest == leg)
        return 1;
    const u8 next = leg == 3 ? 0 : leg + 1;
    const u8 prev = leg == 0 ? 3 : leg - 1;
    switch (flags[0]) {
    case 0:
        if (nearest == next) {
            flags[1] = nearest;
            flags[0] = 1;
            return 1;
        }
        if (nearest == prev) {
            flags[1] = nearest;
            flags[0] = 2;
            return 1;
        }
        return 0;
    case 1:
        if (nearest == next) {
            if (next == 0)
                (*laps)++;
            flags[1] = next;
            return 1;
        }
        return 0;
    case 2:
        if (nearest == prev) {
            if (prev == 3)
                (*laps)++;
            flags[1] = prev;
            return 1;
        }
        return 0;
    }
    return 0;
}
RE_HOOK(0x0041E377, TowCable_CheckWrap);

// x87 `fcomp 0.0; test ah,0x40`: NaN counts as zero.
static inline bool Tow_IsZero(f32 x)
{
    return !(x < 0.0f || x > 0.0f);
}

static inline s32 Tow_Index(s32 head, s32 back)
{
    s32 idx = head - back;
    if (idx < 0)
        idx += TOW_SEGMENTS;
    return idx;
}

// 0x0041d6c0: rope simulation, once per frame from the speeder. hook = the speeder's hook frame;
// legs = the walker's four leg frames (stride 0x30), or NULL.
//   attach (1):  first segment from the hook to the attach point.
//   payout (2):  the head segment stretches from its start to the hook; at 0.33 a new one starts.
//   payout and wrapped (3): segments 2.. are pulled towards the nearest leg at 0.42 units/s
//                (not closer than 0.17), then every segment is re-aimed at the next newer one.
//   released (4): segments and the cable end fall (gravity 0.22 units/s^2, y down) onto the
//                ground; once all have landed the cable goes idle.
void __cdecl TowCable_Update(ObjFrame* hook, HalVec3* legs, f32 dt)
{
    TowCable* tc = &g_TowCable;
    TowSegment* segs = g_TowSegs;
    HalVec3 d;
    f32 len;
    s32 i;
    bool released;

    switch (tc->state) {
    case TOWST_ATTACH:
        if (tc->hasAnchor)
            tc->hasAnchor = TowCable_Nop();
        d = (HalVec3){ tc->hook[0] - hook->pos.x, tc->hook[1] - hook->pos.y, tc->hook[2] - hook->pos.z };
        len = hal_VecLength(&d);
        if (!Tow_IsZero(len)) {
            d.x = d.x / len;
            d.y = d.y / len;
            d.z = d.z / len;
            TowCable_SegmentMatrix(tc, &segs[0], &d, len, &hook->pos);
            segs[0].pos = hook->pos;
            segs[0].fallSpeed = 0.0f;
            segs[0].settled = 0;
            segs[0].active = 1;
            tc->count = 1;
            tc->state = TOWST_PAYOUT;
        }
        return;

    case TOWST_PAYOUT: {
        if (tc->hasAnchor)
            tc->hasAnchor = TowCable_Nop();
        TowSegment* h = &segs[tc->head];
        d = (HalVec3){ h->pos.x - hook->pos.x, h->pos.y - hook->pos.y, h->pos.z - hook->pos.z };
        len = hal_VecLength(&d);
        if (!Tow_IsZero(len)) {
            h->active = 1;
            d.x = d.x / len;
            d.y = d.y / len;
            d.z = d.z / len;
        }
        if (h->active) {
            TowCable_SegmentMatrix(tc, h, &d, len, &hook->pos);
            if (len >= 0.33f) {   // x87: not for NaN
                tc->head = (u8)((tc->head + 1) % TOW_SEGMENTS);
                if (tc->count < TOW_SEGMENTS)
                    tc->count++;
                TowSegment* n = &segs[tc->head];
                n->pos = hook->pos;
                n->fallSpeed = 0.0f;
                n->settled = 0;
                n->active = 0;
            }
        }
    }
        // fall through
    case TOWST_WRAPPED: {
        if (legs == NULL)
            return;
        const f32 step = dt * 0.42f;
        for (i = 2; i < tc->count; i++) {
            TowSegment* seg = &segs[Tow_Index(tc->head, i)];
            if (!seg->active)
                continue;
            f32 best = 1000.0f;
            HalVec3 bd = { 0.0f, 0.0f, 0.0f };   // (uninitialised in the original; only read
                                                 //  when no leg is within 1000)
            for (s32 j = 0; j < 4; j++) {
                const HalVec3* leg = (const HalVec3*)((const u8*)legs + j * 0x30);
                d = (HalVec3){ leg->x - seg->pos.x, leg->y - seg->pos.y, leg->z - seg->pos.z };
                f32 l = hal_VecLength(&d);
                if (best > l) {
                    best = l;
                    bd = d;
                }
            }
            if (best > 0.17f) {
                f32 f = step / best;
                seg->pos.x = bd.x * f + seg->pos.x;
                seg->pos.y = bd.y * f + seg->pos.y;
                seg->pos.z = bd.z * f + seg->pos.z;
            }
        }
        i = 1;
        TowCable_UpdateEnd(tc);
        released = false;
        break;
    }

    case TOWST_RELEASED:
        for (i = 0; i < tc->count; i++) {
            TowSegment* seg = &segs[Tow_Index(tc->head, i)];
            if (!seg->active)
                continue;
            seg->pos.y = seg->fallSpeed * dt + seg->pos.y;
            seg->fallSpeed = 0.22f * dt + seg->fallSpeed;
            f32 h = World_GetHeight(seg->pos.x, seg->pos.z, g_HeightCache, NULL);
            if (!(h >= seg->pos.y)) {   // x87: NaN lands too
                seg->pos.y = h;
                seg->settled = 1;
            }
        }
        tc->end.y = tc->endFallSpeed * dt + tc->end.y;
        tc->endFallSpeed = 0.22f * dt + tc->endFallSpeed;
        {
            f32 h = World_GetHeight(tc->end.x, tc->end.z, g_HeightCache, NULL);
            if (!(h >= tc->end.y))
                tc->end.y = h;
        }
        i = 0;
        released = true;
        break;

    default:
        return;
    }

    // Re-aim each segment (from i on) at the next newer one; the newest at the cable end.
    bool unsettled = false;
    for (; i < tc->count; i++) {
        s32 idx = Tow_Index(tc->head, i);
        TowSegment* seg = &segs[idx];
        if (!seg->active)
            continue;
        if (i != 0) {
            TowSegment* next = &segs[Tow_Index(tc->head, i - 1)];
            d = (HalVec3){ next->pos.x - seg->pos.x, next->pos.y - seg->pos.y, next->pos.z - seg->pos.z };
        } else {
            d = (HalVec3){ tc->end.x - seg->pos.x, tc->end.y - seg->pos.y, tc->end.z - seg->pos.z };
        }
        unsettled |= seg->settled == 0;
        len = hal_VecNormalize(&d);
        TowCable_SegmentMatrix(tc, seg, &d, len, &seg->pos);
    }
    if (!unsettled && released)
        tc->state = TOWST_IDLE;
}
RE_HOOK(0x0041D6C0, TowCable_Update);
