// frontend/math_utility.c: small helpers of the front end. Original source path
// D:\Scoundrel\Code\RoguePC\src\frontend\math_utility.c.
#include "frontend/common.h"

#define g_FrontendFlag65 RE_GLOBAL(0x00704965, u8)

// 0043d2f8: unlock cheats from the medal table (19 missions, 0 none .. 3 gold):
// cheatFlags 0x200000/0x400000/0x800000 = all of missions 1-16 at bronze/silver/gold;
// 0x40000/0x80000/0x100000 = missions 17-19 likewise. g_FrontendFlag65 is set when a new tier
// of the first kind was reached (so the front end can announce it).
void __cdecl Medals_UpdateCheatUnlocks(u8* medals)
{
    u32 before = g_GameInfo.cheatFlags;
    bool bronze = true, silver = true, gold = true;
    for (u8 i = 0; i < 0x10; i++) {
        if (medals[i] < 3)
            gold = false;
        if (medals[i] < 2)
            silver = false;
        if (medals[i] == 0)
            bronze = false;
    }
    if (bronze)
        g_GameInfo.cheatFlags |= CTRLF_LEVEL_16;
    bool announce = bronze && (before & 0x200000) == 0;
    if (silver) {
        if ((g_GameInfo.cheatFlags & CTRLF_LEVEL_17) == 0)
            announce = true;
        g_GameInfo.cheatFlags |= CTRLF_LEVEL_17;
    }
    if (gold) {
        if ((g_GameInfo.cheatFlags & CTRLF_LEVEL_18) == 0)
            announce = true;
        g_GameInfo.cheatFlags |= CTRLF_LEVEL_18;
    }
    g_FrontendFlag65 = announce;
    bronze = silver = gold = true;
    for (u8 i = 0x10; i < 0x13; i++) {
        if (medals[i] < 3)
            gold = false;
        if (medals[i] < 2)
            silver = false;
        if (medals[i] == 0)
            bronze = false;
    }
    if (bronze)
        g_GameInfo.cheatFlags |= CTRLF_FALCON;
    if (silver)
        g_GameInfo.cheatFlags |= CTRLF_TIE;
    if (gold)
        g_GameInfo.cheatFlags |= CTRLF_ALL_CRAFT;
}
RE_HOOK(0x0043D2F8, Medals_UpdateCheatUnlocks);

// 0043d9c4: ease in/out on 0..1 (quadratic, symmetric about 0.5); input is clamped.
f32 __cdecl Math_SmoothStep(f32 t)
{
    if (t < 0.0f)
        t = 0.0f;
    else if (t > 1.0f)
        t = 1.0f;
    if (t > 0.5f)
        return 1.0f - (1.0f - t) * (1.0f - t) * 2.0f;
    return 2.0f * t * t;
}
RE_HOOK(0x0043D9C4, Math_SmoothStep);

// 0043e04e: out = a*(1-t) + b*t
void __cdecl Vec3_Lerp(f32* out, f32* a, f32* b, f32 t)
{
    f32 inv = 1.0f - t;
    FE_ASSERT(!(t < 0.0f || t > 1.0f), "t >= 0.0f && t <= 1.0f", "math_utility.c", 0xbf);
    out[0] = b[0] * t + a[0] * inv;
    out[1] = b[1] * t + a[1] * inv;
    out[2] = b[2] * t + a[2] * inv;
}
RE_HOOK(0x0043E04E, Vec3_Lerp);

RE_FUNC(0x005694B0, void, __fastcall, hal_SplineEval, (const HalSpline* spline, HalVec3* out, f32 t));
RE_FUNC(0x00568A80, f32, __fastcall, hal_VecNormalize, (HalVec3* v));
RE_FUNC(0x00568950, void, __fastcall, hal_MtxTransformPoint, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x00568820, void, __thiscall, hal_MtxSetRotY, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568020, f32, __stdcall, Math_Asin, (f32 x));          // radians
RE_FUNC(0x0059E160, double, __cdecl, crt_fabs, (double x));

// A value the original keeps in a stack float: round to f32 here too.
static inline f32 MF(f32 v)
{
    volatile f32 t = v;
    return t;
}

// 0043d62a: camera on a spline looking along its direction. The spline (keys) is sampled at t' =
// 0.999 t + 0.001 and 0.0009 earlier (both plus `offset`); the second point goes to outPos, the
// direction between them gives yaw angles[1] (four quadrants of asin, in degrees, -180..180) and,
// after turning it into the yaw frame, pitch angles[0] (-270..90 style quadrants); the roll
// angles[2] follows the yaw change: (wrapped delta yaw * smooth + roll) * 0.9375. `unused` is ignored.
void __cdecl Camera_SplineLookAtEx(void* spline, f32* offset, f32* outPos, f32* angles, f32 smooth, f32 unused, f32 t)
{
    f32 prevYaw = angles[1];
    HalVec3 p0, p1, dir, v;
    HalMatrix rot;
    t = MF(t * 0.999f + 0.001f);
    hal_SplineEval(spline, &p0, MF(t - 0.0009f));
    p0.x = MF(p0.x + offset[0]);
    p0.y = MF(p0.y + offset[1]);
    p0.z = MF(p0.z + offset[2]);
    hal_SplineEval(spline, &p1, t);
    p1.x = MF(p1.x + offset[0]);
    p1.y = MF(p1.y + offset[1]);
    p1.z = MF(p1.z + offset[2]);
    dir.x = MF(p1.x - p0.x);
    dir.y = MF(p1.y - p0.y);
    dir.z = MF(p1.z - p0.z);
    outPos[0] = p1.x;
    outPos[1] = p1.y;
    outPos[2] = p1.z;
    v = dir;
    v.y = 0.0f;
    hal_VecNormalize(&v);
    const f32 deg = 57.29578f;
    // "!(x >= 0)": a spline that stands still or goes straight up normalises to NaN, which counts as negative
    if (!(v.x >= 0.0f) && !(v.z >= 0.0f))
        angles[1] = (f32)(crt_fabs(Math_Asin(-v.x) * deg) - 180.0);
    else if (v.x >= 0.0f && !(v.z >= 0.0f))
        angles[1] = (f32)(-crt_fabs(Math_Asin(v.x) * deg) - 180.0);
    else if (!(v.x >= 0.0f) && v.z >= 0.0f)
        angles[1] = (f32)-crt_fabs(Math_Asin(-v.x) * deg);
    else
        angles[1] = (f32)crt_fabs(Math_Asin(v.x) * deg);
    hal_MtxSetRotY(&rot, -angles[1]);
    hal_MtxTransformPoint(&rot, &dir, &v);
    v.x = 0.0f;
    hal_VecNormalize(&v);
    if (!(v.y >= 0.0f) && !(v.z >= 0.0f))
        angles[0] = (f32)(crt_fabs(Math_Asin(-v.z) * deg) - 270.0);
    else if (v.y >= 0.0f && !(v.z >= 0.0f))
        angles[0] = (f32)(-crt_fabs(Math_Asin(-v.z) * deg) - 90.0);
    else if (!(v.y >= 0.0f) && v.z >= 0.0f)
        angles[0] = (f32)(-crt_fabs(Math_Asin(v.z) * deg) - 270.0);
    else
        angles[0] = (f32)(crt_fabs(Math_Asin(v.z) * deg) - 90.0);
    long double delta = (long double)angles[1] - (long double)prevYaw;
    f32 turn = MF((f32)delta);
    if (delta > 180.0f)
        turn = MF(turn - 360.0f);
    if (turn < -180.0f)
        turn = MF(turn + 360.0f);
    angles[2] = (turn * smooth + angles[2]) * 0.9375f;
}
RE_HOOK(0x0043D62A, Camera_SplineLookAtEx);

// 0043d5b0: spline position at t = 0 plus an offset
void __cdecl Spline_EvalOffset(void* spline, const HalVec3* offset, HalVec3* out)
{
    hal_SplineEval(spline, out, 0.0f);
    out->x += offset->x;
    out->y += offset->y;
    out->z += offset->z;
}
RE_HOOK(0x0043D5B0, Spline_EvalOffset);

// 0043d5f5: Camera_SplineLookAtEx with smooth = one = 1.0, then roll cleared
void __cdecl Camera_SplineLookAt(void* spline, f32* offset, f32* outPos, f32* angles, f32 t)
{
    Camera_SplineLookAtEx(spline, offset, outPos, angles, 1.0f, 1.0f, t);
    angles[2] = 0.0f;
}
RE_HOOK(0x0043D5F5, Camera_SplineLookAt);

RE_FUNC(0x005682E0, void, __fastcall, Frustum_MtxMul, (HalMatrix* a, HalMatrix* b, HalMatrix* out));
#define FRUSTUM_CORNERS RE_ARRAY(0x005F1220, HalVec3)   // 8 corner signs (-1 = min, +1 = max)
#define FRUSTUM_EDGES   RE_ARRAY(0x005F1280, u8)        // 12 corner pairs

// 0043da43: is the box min..max (in model space, placed by matrix m) visible in `view`?
// The 8 corners are transformed; unless skipDepth, a
// corner in front of the near plane whose perspective projection (1/z) lands inside +-1 makes the
// box visible at once (a corner at z == 0 too). Then x/y are scaled by 4/3 (aspect) and every box
// edge not completely behind the near plane is tested against the frustum with 4-bit outcodes
// (x < -z, x > z, y < -z, y > z); an edge whose ends share no outside plane makes the box visible.
u8 __cdecl Frustum_TestBox(HalView* view, HalMatrix* m, f32* min, f32* max, s8 skipDepth)
{
    HalMatrix mtx;
    HalVec3 c[8];
    f32 nearZ;
    Frustum_MtxMul(&view->matrix, m, &mtx);
    for (u8 i = 0; i < 8; i++) {
        c[i].x = (FRUSTUM_CORNERS[i].x < 0.0f) ? min[0] : max[0];
        c[i].y = (FRUSTUM_CORNERS[i].y < 0.0f) ? min[1] : max[1];
        c[i].z = (FRUSTUM_CORNERS[i].z < 0.0f) ? min[2] : max[2];
        hal_MtxTransformPoint(&mtx, &c[i], &c[i]);
        if (skipDepth == 0) {
            if (!(c[i].z < 0.0f || c[i].z > 0.0f))   // zero (or NaN)
                return 1;
            f32 px = (f32)(1.0L / c[i].z * c[i].x);
            f32 py = (f32)(1.0L / c[i].z * c[i].y);
            f32 pz = (f32)(1.0L / c[i].z * c[i].z);
            if (pz > view->zNear && crt_fabs(px) < 1.0 && crt_fabs(py) < 1.0)
                return 1;
        }
#ifdef RE_ENHANCEMENTS
        c[i].x = c[i].x * (1.7777778f / RE_GLOBAL(0x007907e8, f32));   // g_halAspect: wide screens show more to the sides
#else
        c[i].x = c[i].x * 1.3333334f;
#endif
        c[i].y = c[i].y * 1.3333334f;
    }
    for (u8 i = 0; i < 12; i++) {
        HalVec3* a = &c[FRUSTUM_EDGES[i * 2]];
        HalVec3* b = &c[FRUSTUM_EDGES[i * 2 + 1]];
        nearZ = view->zNear;
        if (!(a->z > nearZ) && !(b->z > nearZ))
            continue;
        u8 ca = 0, cb = 0;
        if (!(-a->z <= a->x)) ca |= 1;
        if (!(a->x <= a->z)) ca |= 2;
        if (!(-a->z <= a->y)) ca |= 4;
        if (!(a->y <= a->z)) ca |= 8;
        if (!(-b->z <= b->x)) cb |= 1;
        if (!(b->x <= b->z)) cb |= 2;
        if (!(-b->z <= b->y)) cb |= 4;
        if (!(b->y <= b->z)) cb |= 8;
        if ((ca & cb) == 0)
            return 1;
    }
    return 0;
}
RE_HOOK(0x0043DA43, Frustum_TestBox);
