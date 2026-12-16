// Small vector / Euler helpers (src/main/rsmath.c, 0x00477a20..0x00478010).
// Decompiled from ROGUE SQUADRON.EXE v1.0. Angles are degrees; see docs/sim.md.
// Not decompiled yet: the player AT-ST code in this file.
#include "simulation/object.h"
#include "simulation/extern.h"
#include "simulation/camera.h"   // Camera_UpdateCraft
#include "simulation/craft.h"

RE_FUNC(0x0059E094, double, __cdecl, crt_cos, (double x));
RE_FUNC(0x0059E334, double, __cdecl, crt_sin, (double x));
RE_FUNC(0x0059E3D0, double, __cdecl, crt_fmod, (double x, double y));

#define k_minLength   RE_GLOBAL(0x005C04B0, f32)  // 1e-4
#define k_zero        RE_GLOBAL(0x005C04C0, f32)
#define k_degToRad    RE_GLOBAL(0x005C04D4, f32)
#define k_180         RE_GLOBAL(0x005C04D8, f32)
#define k_360         RE_GLOBAL(0x005C04DC, f32)

// Normalizes v in place; leaves it unchanged when it is shorter than 1e-4.
void __cdecl Vec_SafeNormalize(HalVec3* v)
{
    f32 len = hal_VecLength(v);
    if (k_minLength <= len) {
        v->x = v->x / len;
        v->y = v->y / len;
        v->z = v->z / len;
    }
}
RE_HOOK(0x00477A20, Vec_SafeNormalize);

void __cdecl Vec_Scale(HalVec3* out, f32 s, HalVec3* v)
{
    out->x = v->x * s;
    out->y = v->y * s;
    out->z = v->z * s;
}
RE_HOOK(0x00477A6B, Vec_Scale);

// out = a + s * b
void __cdecl Vec_AddScaled(HalVec3* out, HalVec3* a, f32 s, HalVec3* b)
{
    out->x = b->x * s + a->x;
    out->y = b->y * s + a->y;
    out->z = b->z * s + a->z;
}
RE_HOOK(0x00477A9B, Vec_AddScaled);

RE_FUNC(0x00568020, f32, __stdcall, rs_Asin, (f32 x));   // Math_Asin (radians)
#define k_euMinLen  0.001f        // 0x5c04b4 (the roll test uses a double 0.001 at 0x5c04c8)
#define k_radToDeg  57.29578f     // 0x5c04b8

// 90 - asin(x) in degrees: the angle whose cosine is x.
static f32 Eu_AcosDeg(f32 x)
{
    return 90.0f - rs_Asin(x) * k_radToDeg;
}

// 0x00477adc: matrix -> position and Euler angles (yaw, pitch, roll) in degrees, the inverse of
// Mtx_FromPosEuler. Columns: 0 right, 1 up, 2 forward. Yaw and pitch come from the forward
// column, roll from the right column against the level side vector. When the forward column
// points almost straight up or down (horizontal length < 0.001), yaw is 0, pitch is +-90 and
// the heading goes into roll.
void __cdecl Mtx_ToEuler(HalMatrix* m, HalVec3* pos, f32* euler)
{
    pos->x = m->t.x;
    pos->y = m->t.y;
    pos->z = m->t.z;
    HalVec3 fwd = {m->m[2], m->m[5], m->m[8]};
    HalVec3 up = {m->m[1], m->m[4], m->m[7]};   // copied but not used
    HalVec3 right = {m->m[0], m->m[3], m->m[6]};
    (void)up;
    HalVec3 flat = {fwd.x, 0.0f, fwd.z};
    f32 flatLen = hal_VecLength(&flat);
    f32 a;

    if (flatLen < k_euMinLen) {
        a = Eu_AcosDeg(-right.x);
        if ((right.z > 0.0f) == (fwd.y > 0.0f))
            a = -a;
        euler[2] = a;
        euler[0] = 0.0f;
    } else {
        a = Eu_AcosDeg(flat.z / flatLen);
        if (fwd.x > 0.0f)
            a = -a;
        euler[0] = a;
    }

    if (flatLen < k_euMinLen) {
        euler[1] = 90.0f;
    } else {
        a = hal_VecDot(&flat, &fwd) / flatLen;
        if (a < 1.0f)
            euler[1] = Eu_AcosDeg(a);
        else
            euler[1] = 0.0f;
    }
    if (fwd.y < 0.0f)
        euler[1] = -euler[1];

    HalVec3 side = {flat.z, 0.0f, -flat.x};
    f32 sideLen = hal_VecLength(&side);
    if ((double)flatLen < 0.001)
        return;
    a = hal_VecDot(&side, &right) / sideLen;
    if (!(a < 1.0f))
        euler[2] = 0.0f;
    else if (!(a > -1.0f))
        euler[2] = 180.0f;
    else
        euler[2] = Eu_AcosDeg(a);
    if (right.y > 0.0f)
        euler[2] = -euler[2];
}
RE_HOOK(0x00477ADC, Mtx_ToEuler);

void __cdecl Math_SinCosDeg(f32 deg, f32* s, f32* c)
{
    f32 rad = deg * k_degToRad;
    *c = (f32)crt_cos((double)rad);
    *s = (f32)crt_sin((double)rad);
}
RE_HOOK(0x00477E5A, Math_SinCosDeg);

// Sets the 3x3 part of m from (yaw, pitch, roll) in degrees; the translation is not touched.
// The forward column becomes (-sin yaw cos pitch, sin pitch, cos yaw cos pitch): the first angle
// is the heading about the vertical axis, the second the elevation (CraftVars yaw/pitch/roll order).
void __cdecl Mtx_SetEulerRot(HalMatrix* m, f32 yaw, f32 pitch, f32 roll)
{
    f32 sh, ch, se, ce, sr, cr;
    Math_SinCosDeg(yaw, &sh, &ch);
    Math_SinCosDeg(pitch, &se, &ce);
    Math_SinCosDeg(roll, &sr, &cr);
    m->m[0] = ch * cr - sh * sr * se;
    m->m[3] = -sr * ce;
    m->m[6] = ch * sr * se + sh * cr;
    m->m[2] = -sh * ce;
    m->m[5] = se;
    m->m[8] = ch * ce;
    m->m[1] = sh * cr * se + ch * sr;
    m->m[4] = cr * ce;
    m->m[7] = sh * sr - ch * cr * se;
}
RE_HOOK(0x00477D7B, Mtx_SetEulerRot);

void __cdecl Mtx_FromEuler(HalMatrix* m, f32 yaw, f32 pitch, f32 roll)
{
    m->t.x = 0.0f;
    m->t.y = 0.0f;
    m->t.z = 0.0f;
    Mtx_SetEulerRot(m, yaw, pitch, roll);
}
RE_HOOK(0x00477E97, Mtx_FromEuler);

void __cdecl Mtx_FromPosEuler(HalMatrix* m, HalVec3* pos, f32* euler)
{
    m->t.x = pos->x;
    m->t.y = pos->y;
    m->t.z = pos->z;
    Mtx_SetEulerRot(m, euler[0], euler[1], euler[2]);
}
RE_HOOK(0x00477ED2, Mtx_FromPosEuler);

// Interpolates between two angles in [-180, 180], going the short way across +-180.
f32 __cdecl Angle_Lerp(f32 a, f32 b, f32 t)
{
    f32 r;
    if ((k_zero <= a && k_zero <= b) || (a <= k_zero && b <= k_zero)) {
        r = (((b + k_180) - (a + k_180)) * t + a + k_180) - k_180;
    } else {
        double sum = crt_fabs((double)b) + crt_fabs((double)a);
        f32 span = (f32)sum;
        f32 step = span;
        if ((double)k_180 <= sum)
            step = k_360 - span;
        step = step * t;
        if (a <= k_zero)
            r = (k_180 < span) ? a - step : a + step;
        else
            r = (k_180 < span) ? a + step : a - step;
    }
    // The original computes fmod(r, 180.0) here and throws the result away.
    crt_fmod((double)r, 180.0);
    return r;
}
RE_HOOK(0x00477F7C, Angle_Lerp);

void __cdecl Euler_Lerp(f32* a, f32* b, f32 t, f32* out)
{
    out[0] = Angle_Lerp(a[0], b[0], t);
    out[1] = Angle_Lerp(a[1], b[1], t);
    out[2] = Angle_Lerp(a[2], b[2], t);
}
RE_HOOK(0x00477F1A, Euler_Lerp);

// ---------------------------------------------------------------------------------------------
// Player AT-ST (the walker cheat, 0x004780ca..)

// 0x00478330: the walker's chase camera follows player 0's craft matrix. The original first sets
// zoom to speed / 2 when speed > 2.296875, then overwrites it with 1.0 either way. vars is unused.
void __cdecl PlayerAtst_UpdateCamera(void* vars, f32 dt)
{
    (void)vars;
    CraftVars* cv = (CraftVars*)0x00704D44;   // player 0
    Camera_UpdateCraft(0, 0.046875f, 0.046875f, &cv->orient, 1.0f, dt);
}
RE_HOOK(0x00478330, PlayerAtst_UpdateCamera);
