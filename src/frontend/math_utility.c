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
        g_GameInfo.cheatFlags |= 0x200000;
    bool announce = bronze && (before & 0x200000) == 0;
    if (silver) {
        if ((g_GameInfo.cheatFlags & 0x400000) == 0)
            announce = true;
        g_GameInfo.cheatFlags |= 0x400000;
    }
    if (gold) {
        if ((g_GameInfo.cheatFlags & 0x800000) == 0)
            announce = true;
        g_GameInfo.cheatFlags |= 0x800000;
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
        g_GameInfo.cheatFlags |= 0x40000;
    if (silver)
        g_GameInfo.cheatFlags |= 0x80000;
    if (gold)
        g_GameInfo.cheatFlags |= 0x100000;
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
    FRONTEND_ASSERT(!(t < 0.0f || t > 1.0f), "t >= 0.0f && t <= 1.0f", "math_utility.c", 0xbf);
    out[0] = b[0] * t + a[0] * inv;
    out[1] = b[1] * t + a[1] * inv;
    out[2] = b[2] * t + a[2] * inv;
}
RE_HOOK(0x0043E04E, Vec3_Lerp);

RE_FUNC(0x005694B0, void, __fastcall, hal_SplineEval, (void* keys, HalVec3* out, f32 t));
RE_FUNC(0x0043D62A, void, __cdecl, Camera_SplineLookAtEx,
        (void* spline, f32* offset, f32* outPos, f32* angles, f32 smooth, f32 one, f32 t));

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
