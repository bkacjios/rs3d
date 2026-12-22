// HAL math library (hal/?hal_misc.c, 0x005682e0..0x00569610). Decompiled from ROGUE SQUADRON.EXE v1.0.
//
// All functions are MSVC __fastcall: the first two integer/pointer arguments in ECX/EDX, floats
// and the rest on the stack, callee pops.
//
// HalMatrix is an affine transform: 3x3 rotation m[9] (row-major) plus translation t.
// p' = R * p + t, so p'.x = m[0]*x + m[1]*y + m[2]*z + t.x.
// hal_MtxMul(a, b, out) gives out = a * b (b is applied first).
//
// Angles are in degrees. The original converts with the constant at 0x005e2e64 (deg->rad), or
// 0x005e2e68 (deg->rad/2) for quaternions. It uses the x87 fsin/fcos instructions; we use them
// too, so the results match bit for bit where the original keeps the 80-bit value. Quirk kept:
// some functions round the radian value to float before fcos and some don't. Each one is noted.
#include <math.h>
#include "re/hook.h"
#include "hal/hal.h"

typedef long double x87;

#define g_degToRad     RE_GLOBAL(0x005e2e64, f32)
#define g_degToRadHalf RE_GLOBAL(0x005e2e68, f32)
#define g_two          RE_GLOBAL(0x005e2e6c, f32)

#ifdef __i386__
static inline x87 x87_sin(x87 a)
{
    x87 r;
    __asm__("fsin" : "=t"(r) : "0"(a));
    return r;
}

static inline x87 x87_cos(x87 a)
{
    x87 r;
    __asm__("fcos" : "=t"(r) : "0"(a));
    return r;
}

static inline x87 x87_sqrt(x87 a)
{
    x87 r;
    __asm__("fsqrt" : "=t"(r) : "0"(a));
    return r;
}
#else
// No x87 (ARM): the C library's, in the widest type there is.
static inline x87 x87_sin(x87 a) { return __builtin_sinl(a); }
static inline x87 x87_cos(x87 a) { return __builtin_cosl(a); }
static inline x87 x87_sqrt(x87 a) { return __builtin_sqrtl(a); }
#endif

// 005682e0: out = a * b. Both inputs are copied first, so out may alias a or b.
void __fastcall hal_MtxMul(HalMatrix* a, HalMatrix* b, HalMatrix* out)
{
    HalMatrix A = *a;
    HalMatrix B = *b;
    for (int i = 0; i < 3; i++) {
        const f32* row = &A.m[i * 3];
        for (int j = 0; j < 3; j++)
            out->m[i * 3 + j] = B.m[3 + j] * row[1] + B.m[6 + j] * row[2] + B.m[j] * row[0];
        (&out->t.x)[i] = B.t.y * row[1] + B.t.z * row[2] + B.t.x * row[0] + (&A.t.x)[i];
    }
}
RE_HOOK(0x005682E0, hal_MtxMul);

// 00568390: out = proj * m. proj is 4x4 row-major; out row r = proj row r times [m | t].
void __fastcall hal_Mtx44MulMtx(HalMatrix44* proj, HalMatrix* m, HalMatrix44* out)
{
    const f32* p = proj->m;
    f32* o = out->m;
    for (int r = 0; r < 4; r++, p += 4, o += 4) {
        for (int j = 0; j < 3; j++)
            o[j] = p[1] * m->m[3 + j] + m->m[j] * p[0] + m->m[6 + j] * p[2];
        o[3] = m->t.z * p[2] + m->t.x * p[0] + m->t.y * p[1] + p[3];
    }
}
RE_HOOK(0x00568390, hal_Mtx44MulMtx);

// 00568400: out = inverse(in) (cofactors / determinant). It writes out while reading in, so
// out must not alias in. Same as the original.
void __fastcall hal_MtxInverse(HalMatrix* out, HalMatrix* in)
{
    const f32* s = in->m;
    f32* d = out->m;
    f32 c0 = s[4] * s[8] - s[7] * s[5];
    f32 c1 = -(s[3] * s[8] - s[6] * s[5]);
    f32 c2 = s[7] * s[3] - s[6] * s[4];
    f32 inv = 1.0f / (c0 * s[0] + c1 * s[1] + c2 * s[2]);
    c0 = inv * c0;
    d[0] = c0;
    c1 = inv * c1;
    d[3] = c1;
    c2 = inv * c2;
    d[6] = c2;
    d[1] = -((s[1] * s[8] - s[7] * s[2]) * inv);
    d[4] = (s[0] * s[8] - s[6] * s[2]) * inv;
    d[7] = -((s[7] * s[0] - s[6] * s[1]) * inv);
    d[2] = (s[1] * s[5] - s[4] * s[2]) * inv;
    d[5] = -((s[0] * s[5] - s[3] * s[2]) * inv);
    d[8] = (s[4] * s[0] - s[3] * s[1]) * inv;
    out->t.x = (-(c0 * in->t.x) - in->t.y * d[1]) - in->t.z * d[2];
    out->t.y = (-(c1 * in->t.x) - in->t.y * d[4]) - in->t.z * d[5];
    out->t.z = (-(c2 * in->t.x) - in->t.y * d[7]) - d[8] * in->t.z;
}
RE_HOOK(0x00568400, hal_MtxInverse);

static void SetIdentityRotation(HalMatrix* m)
{
    m->m[0] = 1.0f; m->m[1] = 0.0f; m->m[2] = 0.0f;
    m->m[3] = 0.0f; m->m[4] = 1.0f; m->m[5] = 0.0f;
    m->m[6] = 0.0f; m->m[7] = 0.0f; m->m[8] = 1.0f;
}

// 00568550
void __fastcall hal_MtxIdentity(HalMatrix* m)
{
    SetIdentityRotation(m);
    m->t.x = m->t.y = m->t.z = 0.0f;
}
RE_HOOK(0x00568550, hal_MtxIdentity);

// 00568580
void __thiscall hal_MtxAddTranslation(HalMatrix* m, f32 x, f32 y, f32 z)
{
    m->t.x = x + m->t.x;
    m->t.y = y + m->t.y;
    m->t.z = z + m->t.z;
}
RE_HOOK(0x00568580, hal_MtxAddTranslation);

// 005685b0: identity rotation with translation (x, y, z).
void __thiscall hal_MtxSetTranslation(HalMatrix* m, f32 x, f32 y, f32 z)
{
    SetIdentityRotation(m);
    m->t.x = x;
    m->t.y = y;
    m->t.z = z;
}
RE_HOOK(0x005685B0, hal_MtxSetTranslation);

void __thiscall hal_MtxSetScale(HalMatrix* m, f32 sx, f32 sy, f32 sz);

// 005685f0: m = diag(sx, sy, sz) * m (translation scaled too).
void __thiscall hal_MtxPreScale(HalMatrix* m, f32 sx, f32 sy, f32 sz)
{
    HalMatrix s;
    hal_MtxSetScale(&s, sx, sy, sz);
    hal_MtxMul(&s, m, m);
}
RE_HOOK(0x005685F0, hal_MtxPreScale);

// 00568670
void __thiscall hal_MtxSetScale(HalMatrix* m, f32 sx, f32 sy, f32 sz)
{
    m->m[0] = sx; m->m[1] = 0.0f; m->m[2] = 0.0f;
    m->m[3] = 0.0f; m->m[4] = sy; m->m[5] = 0.0f;
    m->m[6] = 0.0f; m->m[7] = 0.0f; m->m[8] = sz;
    m->t.x = m->t.y = m->t.z = 0.0f;
}
RE_HOOK(0x00568670, hal_MtxSetScale);

// Rotation builders. `roundBeforeCos`: the original stores the radian value as a float before
// fcos (fsin uses the 80-bit value either way).
static void SetRotX(HalMatrix* m, f32 deg)
{
    x87 rad = (x87)deg * g_degToRad;
    x87 s = x87_sin(rad);
    x87 c = x87_cos((f32)rad);
    m->m[0] = 1.0f;     m->m[1] = 0.0f;      m->m[2] = 0.0f;
    m->m[3] = 0.0f;     m->m[4] = (f32)c;    m->m[5] = (f32)-s;
    m->m[6] = 0.0f;     m->m[7] = (f32)s;    m->m[8] = (f32)c;
    m->t.x = m->t.y = m->t.z = 0.0f;
}

static void SetRotY(HalMatrix* m, f32 deg, bool roundBeforeCos)
{
    x87 rad = (x87)deg * g_degToRad;
    x87 s = x87_sin(rad);
    x87 c = roundBeforeCos ? x87_cos((f32)rad) : x87_cos(rad);
    m->m[0] = (f32)c;   m->m[1] = 0.0f;      m->m[2] = (f32)s;
    m->m[3] = 0.0f;     m->m[4] = 1.0f;      m->m[5] = 0.0f;
    m->m[6] = (f32)-s;  m->m[7] = 0.0f;      m->m[8] = (f32)c;
    m->t.x = m->t.y = m->t.z = 0.0f;
}

static void SetRotZ(HalMatrix* m, f32 deg)
{
    x87 rad = (x87)deg * g_degToRad;
    x87 s = x87_sin(rad);
    x87 c = x87_cos((f32)rad);
    m->m[0] = (f32)c;   m->m[1] = (f32)-s;   m->m[2] = 0.0f;
    m->m[3] = (f32)s;   m->m[4] = (f32)c;    m->m[5] = 0.0f;
    m->m[6] = 0.0f;     m->m[7] = 0.0f;      m->m[8] = 1.0f;
    m->t.x = m->t.y = m->t.z = 0.0f;
}

// 005686b0: m = RotX(deg) * m
void __fastcall hal_MtxRotateX(HalMatrix* m, f32 deg)
{
    HalMatrix r;
    SetRotX(&r, deg);
    hal_MtxMul(&r, m, m);
}
RE_HOOK(0x005686B0, hal_MtxRotateX);

// 00568740
void __fastcall hal_MtxSetRotX(HalMatrix* m, f32 deg)
{
    SetRotX(m, deg);
}
RE_HOOK(0x00568740, hal_MtxSetRotX);

// 00568790: m = RotY(deg) * m (radians rounded to float before fcos).
void __fastcall hal_MtxRotateY(HalMatrix* m, f32 deg)
{
    HalMatrix r;
    SetRotY(&r, deg, true);
    hal_MtxMul(&r, m, m);
}
RE_HOOK(0x00568790, hal_MtxRotateY);

// 00568820: cos taken from the unrounded 80-bit radian value (unlike the X/Z versions).
void __fastcall hal_MtxSetRotY(HalMatrix* m, f32 deg)
{
    SetRotY(m, deg, false);
}
RE_HOOK(0x00568820, hal_MtxSetRotY);

// 00568870
void __fastcall hal_MtxRotateZ(HalMatrix* m, f32 deg)
{
    HalMatrix r;
    SetRotZ(&r, deg);
    hal_MtxMul(&r, m, m);
}
RE_HOOK(0x00568870, hal_MtxRotateZ);

// 00568900
void __fastcall hal_MtxSetRotZ(HalMatrix* m, f32 deg)
{
    SetRotZ(m, deg);
}
RE_HOOK(0x00568900, hal_MtxSetRotZ);

// 00568950: out = R * in + t (in is read completely first, so out may alias in).
void __fastcall hal_MtxTransformPoint(HalMatrix* m, HalVec3* in, HalVec3* out)
{
    f32 x = in->x, y = in->y, z = in->z;
    out->x = x * m->m[0] + y * m->m[1] + z * m->m[2] + m->t.x;
    out->y = x * m->m[3] + y * m->m[4] + z * m->m[5] + m->t.y;
    out->z = x * m->m[6] + y * m->m[7] + z * m->m[8] + m->t.z;
}
RE_HOOK(0x00568950, hal_MtxTransformPoint);

// 005689d0: out = R * in
void __fastcall hal_MtxRotateVector(HalMatrix* m, HalVec3* in, HalVec3* out)
{
    f32 x = in->x, y = in->y, z = in->z;
    out->x = x * m->m[0] + y * m->m[1] + z * m->m[2];
    out->y = x * m->m[3] + y * m->m[4] + z * m->m[5];
    out->z = x * m->m[6] + y * m->m[7] + z * m->m[8];
}
RE_HOOK(0x005689D0, hal_MtxRotateVector);

// 00568a50: returns in ST0 at full x87 precision.
f32 __fastcall hal_VecLength(HalVec3* v)
{
    return (f32)x87_sqrt((x87)v->z * v->z + (x87)v->y * v->y + (x87)v->x * v->x);
}
RE_HOOK(0x00568A50, hal_VecLength);

// What the callers declare is f32. In st(0) it is the same register as an x87 value; elsewhere it is not (ARM: s0, d0).
#ifdef __i386__
typedef x87 x87_ret;
#else
typedef f32 x87_ret;
#endif

// 00568a80: no zero-length check (divides by 0 like the original).
// Returns the length: the original leaves it (unrounded) in st(0), and ~150 callers store it.
x87_ret __fastcall hal_VecNormalize(HalVec3* v)
{
    x87 len = x87_sqrt((x87)v->z * v->z + (x87)v->y * v->y + (x87)v->x * v->x);
    v->x = (f32)(v->x / len);
    v->y = (f32)(v->y / len);
    v->z = (f32)(v->z / len);
    return (x87_ret)len;
}
RE_HOOK(0x00568A80, hal_VecNormalize);

// 00568ac0: returns the length in st(0), as hal_VecNormalize.
x87_ret __fastcall hal_VecNormalizeTo(HalVec3* out, HalVec3* in)
{
    x87 len = x87_sqrt((x87)in->z * in->z + (x87)in->y * in->y + (x87)in->x * in->x);
    out->x = (f32)(in->x / len);
    out->y = (f32)(in->y / len);
    out->z = (f32)(in->z / len);
    return (x87_ret)len;
}
RE_HOOK(0x00568AC0, hal_VecNormalizeTo);

// 00568b00
f32 __fastcall hal_VecDot(HalVec3* a, HalVec3* b)
{
    return (f32)((x87)a->x * b->x + (x87)a->y * b->y + (x87)a->z * b->z);
}
RE_HOOK(0x00568B00, hal_VecDot);

// 00568b20: out = a x b (inputs read first; out may alias).
void __fastcall hal_VecCross(HalVec3* out, HalVec3* a, HalVec3* b)
{
    f32 ax = a->x, ay = a->y, az = a->z;
    f32 bx = b->x, by = b->y, bz = b->z;
    out->x = bz * ay - by * az;
    out->y = bx * az - ax * bz;
    out->z = ax * by - bx * ay;
}
RE_HOOK(0x00568B20, hal_VecCross);

// 00568ba0: 2D cross product a.x*b.y - a.y*b.x
f32 __fastcall hal_VecCross2D(f32* a, f32* b)
{
    return (f32)((x87)b[1] * a[0] - (x87)a[1] * b[0]);
}
RE_HOOK(0x00568BA0, hal_VecCross2D);

// 00568bb0: axis 0/1/2 = +X/+Y/+Z, 3/4/5 = -X/-Y/-Z; any other value gives a zero axis.
void __fastcall hal_QuatFromAxisIndex(HalQuat* q, u8 axis, f32 deg)
{
    q->z = 0.0f;
    q->y = 0.0f;
    q->x = 0.0f;
    switch (axis) {
    case 0: q->x = 1.0f; break;
    case 1: q->y = 1.0f; break;
    case 2: q->z = 1.0f; break;
    case 3: q->x = -1.0f; break;
    case 4: q->y = -1.0f; break;
    case 5: q->z = -1.0f; break;
    }
    x87 half = (x87)deg * g_degToRadHalf;
    q->w = (f32)x87_cos(half);
    x87 s = x87_sin(half);
    q->x = (f32)(s * q->x);
    q->y = (f32)(s * q->y);
    q->z = (f32)(s * q->z);
}
RE_HOOK(0x00568BB0, hal_QuatFromAxisIndex);

// 00568c50: axis need not be unit length. A zero angle or zero axis gives the identity.
void __fastcall hal_QuatFromAxisAngle(HalQuat* q, HalVec3* axis, f32 deg)
{
    f32 half = deg * g_degToRadHalf;
    f32 len = hal_VecLength(axis);
    if (half == 0.0f || len == 0.0f) {
        q->w = 1.0f;
        q->z = 0.0f;
        q->y = 0.0f;
        q->x = 0.0f;
        return;
    }
    q->w = (f32)x87_cos(half);
    x87 s = x87_sin(half) / (x87)len;
    q->x = (f32)(s * axis->x);
    q->y = (f32)(s * axis->y);
    q->z = (f32)(s * axis->z);
}
RE_HOOK(0x00568C50, hal_QuatFromAxisAngle);

// 00568ce0: axis must be unit length.
void __fastcall hal_QuatFromUnitAxisAngle(HalQuat* q, HalVec3* axis, f32 deg)
{
    x87 half = (x87)deg * g_degToRadHalf;
    q->w = (f32)x87_cos(half);
    x87 s = x87_sin(half);
    q->x = (f32)(s * axis->x);
    q->y = (f32)(s * axis->y);
    q->z = (f32)(s * axis->z);
}
RE_HOOK(0x00568CE0, hal_QuatFromUnitAxisAngle);

// 00568d90: out = q * (0, v) * conj(q) (q assumed unit length).
void __fastcall hal_QuatRotateVector(HalQuat* q, HalVec3* v, HalVec3* out)
{
    f32 w = -(q->x * v->x + v->z * q->z + q->y * v->y);
    f32 a = (q->y * v->z + q->w * v->x) - q->z * v->y;
    f32 b = (v->x * q->z + q->w * v->y) - q->x * v->z;
    f32 c = (q->x * v->y + q->w * v->z) - q->y * v->x;
    out->x = (c * q->y + (a * q->w - w * q->x)) - b * q->z;
    out->y = (a * q->z + (b * q->w - w * q->y)) - c * q->x;
    out->z = (b * q->x + (c * q->w - w * q->z)) - a * q->y;
}
RE_HOOK(0x00568D90, hal_QuatRotateVector);

// 00568e40: rotation part from a (not necessarily unit) quaternion; translation set to 0.
void __fastcall hal_QuatToMtx(HalQuat* q, HalMatrix* m)
{
    f32 s = g_two / (q->z * q->z + q->y * q->y + q->x * q->x + q->w * q->w);
    f32 sy = s * q->y;
    f32 sz = s * q->z;
    f32 xw = s * q->x * q->w;
    f32 xx = s * q->x * q->x;
    m->m[0] = 1.0f - (sz * q->z + sy * q->y);
    m->m[3] = sy * q->x + sz * q->w;
    m->m[6] = sz * q->x - sy * q->w;
    m->m[1] = sy * q->x - sz * q->w;
    m->m[4] = 1.0f - (sz * q->z + xx);
    m->m[7] = sz * q->y + xw;
    m->m[2] = sz * q->x + sy * q->w;
    m->m[5] = sz * q->y - xw;
    m->t.z = 0.0f;
    m->t.y = 0.0f;
    m->t.x = 0.0f;
    m->m[8] = 1.0f - (sy * q->y + xx);
}
RE_HOOK(0x00568E40, hal_QuatToMtx);

// ---------------------------------------------------------------------------------------------
// Quaternion product, slerp, frustum test, splines (00568d10 .. 00569610)

// 00568d10: out = a * b (Hamilton product, w first). out must not alias a or b: the original
// writes out->w before reading the vector parts again.
void __fastcall hal_QuatMul(HalQuat* a, HalQuat* b, HalQuat* out)
{
    HalVec3 cross;
    f32 ww = a->w * b->w;
    f32 dot = hal_VecDot((HalVec3*)&a->x, (HalVec3*)&b->x);
    out->w = ww - dot;
    hal_VecCross(&cross, (HalVec3*)&a->x, (HalVec3*)&b->x);
    out->x = a->w * b->x + a->x * b->w + cross.x;
    out->y = b->y * a->w + a->y * b->w + cross.y;
    out->z = b->z * a->w + a->z * b->w + cross.z;
}
RE_HOOK(0x00568D10, hal_QuatMul);

// 00568f60: spherical interpolation, out = slerp(a, b, t). Intermediate values stay in x87
// registers; the angle and sine are rounded to double. The arc cosine is the EXE's CRT function (005a3e10, argument and
// result in st(0)).
// Quirk kept: when a.b is close to -1 (opposite quaternions) the original builds the orthogonal
// quaternion (-a.y, a.x, -a.w, a.z) into out and blends towards it with sin() over a quarter
// turn, and the w component of out is left as a.z (it is not blended).
#ifdef __i386__
static inline x87 crt_CIacos(x87 x)
{
    x87 r;
    __asm__ volatile("call *%2" : "=t"(r) : "0"(x), "r"(RE_CODE(0x005A3E10))
                     : "eax", "ecx", "edx", "st(1)", "st(2)", "st(3)", "st(4)", "st(5)", "st(6)", "st(7)", "memory", "cc");
    return r;
}
#else
static inline x87 crt_CIacos(x87 x) { return __builtin_acosl(x); }
#endif

void __fastcall hal_QuatSlerp(HalQuat* a, HalQuat* b, f32 t, HalQuat* out)
{
    x87 dotx = (x87)a->y * b->y + (x87)a->x * b->x + (x87)b->z * a->z + (x87)a->w * b->w;
    volatile double dot = (double)dotx;     // only the first test uses the unrounded sum
    if (dotx + (x87)1.0 > (x87)1e-5) {
        x87 s1, s2; // weight of a, weight of b
        if (!((x87)1.0 - dot > (x87)1e-5)) {
            s1 = (x87)1.0f - (x87)t;
            s2 = (x87)t;
        } else {
            volatile double theta = (double)crt_CIacos(dot);
            volatile double sn = (double)x87_sqrt((x87)1.0 - (x87)dot * dot);
            s1 = x87_sin(((x87)1.0f - (x87)t) * theta / sn);
            s2 = x87_sin((x87)t * theta / sn);
        }
        out->x = (f32)((x87)a->x * s1 + (x87)b->x * s2);
        out->y = (f32)((x87)a->y * s1 + (x87)b->y * s2);
        out->z = (f32)((x87)a->z * s1 + (x87)b->z * s2);
        out->w = (f32)((x87)a->w * s1 + (x87)b->w * s2);
        return;
    }
    const double kQuarterTurn = 1.570796327; // 005e2e78 (the original constant has only these digits)
    out->x = -a->y;
    out->y = a->x;
    out->z = -a->w;
    out->w = a->z;
    x87 s1 = x87_sin(((x87)1.0f - (x87)t) * kQuarterTurn);
    x87 s2 = x87_sin((x87)t * kQuarterTurn);
    out->x = (f32)((x87)out->x * s2 + (x87)a->x * s1);
    out->y = (f32)((x87)out->y * s2 + (x87)a->y * s1);
    out->z = (f32)((x87)out->z * s2 + (x87)a->z * s1);
}
RE_HOOK(0x00568F60, hal_QuatSlerp);

// 005690d0: m = QuatToMtx(q) * m (q applied after m).
void __fastcall hal_MtxMulQuat(HalMatrix* m, HalQuat* q)
{
    HalMatrix r;
    hal_QuatToMtx(q, &r);
    hal_MtxMul(&r, m, m);
}
RE_HOOK(0x005690D0, hal_MtxMulQuat);

// Cached cot(fov/2) used by the projection (006d01d0 = fov key, 006d01d4 = cot value).
#define g_cotFovKey RE_GLOBAL(0x006d01d0, f32)
#define g_cotFovVal RE_GLOBAL(0x006d01d4, f32)
#define g_halWidth        RE_GLOBAL(0x007907e0, s16)
#define g_halModeHeight   RE_GLOBAL(0x007907e6, s16)
#define g_halAspect       RE_GLOBAL(0x007907e8, f32)

static x87 CotHalfFov(f32 fovDeg)
{
    if (fovDeg == g_cotFovKey)
        return g_cotFovVal;
    g_cotFovKey = fovDeg;
    x87 half = (x87)fovDeg * g_degToRadHalf;
    x87 c = x87_cos(half) / x87_sin(half);
    g_cotFovVal = (f32)c;
    return c;
}

// 00569100: is a bounding sphere (centre in the space of m, radius in world units; radius 0 =
// point) inside the view frustum? camera is a HalView-like record (+0x10 width, +0x14 height,
// +0x20 fov, +0x24 zNear, +0x28 zFar, +0x2c default view matrix). m == NULL uses camera+0x2c.
// outDepth, if given, receives the view-space z of the centre. The original returns garbage in
// the upper bits of EAX when it answers "outside"; callers only look at AL, so we return 0/1.
// The sphere is treated as a circle in the projected x/y plane (distance of its centre to the
// screen rectangle corners/edges against the projected radius).
u32 __fastcall hal_SphereInView(void* camera, HalMatrix* m, HalVec3* center, f32 radius, f32* outDepth)
{
    const u8* cam = (const u8*)camera;
    const f32 zNear = *(const f32*)(cam + 0x24);
    const f32 zFar = *(const f32*)(cam + 0x28);
    const f32 fov = *(const f32*)(cam + 0x20);
    const s32 viewW = *(const s32*)(cam + 0x10);
    const s32 viewH = *(const s32*)(cam + 0x14);
    if (!m)
        m = (HalMatrix*)(cam + 0x2c);
    HalVec3 p;
    hal_MtxTransformPoint(m, center, &p);
    if (outDepth)
        *outDepth = p.z;

    // x half-extent of the frustum at unit distance, relative to y
    x87 aspect = ((x87)g_halModeHeight / (x87)g_halWidth) * ((x87)viewW / (x87)viewH) * g_halAspect;

    if (radius == 0.0f) {
        if (p.z <= 0.0f || p.z >= zFar)
            return 0;
        x87 k = CotHalfFov(fov) / p.z;
        f32 fx = (f32)(((x87)p.x * k) / aspect);
        f32 fy = (f32)((x87)p.y * k);
        if (-1.0f >= fx || 1.0f <= fx || fy <= -1.0f)
            return 0;
        return fy < 1.0f ? 1 : 0;
    }

    HalVec3 axis;
    static const HalVec3 kDiag = {0.57735026f, 0.57735026f, 0.57735026f}; // 0063af60
    hal_MtxRotateVector(m, (HalVec3*)&kDiag, &axis);
    volatile f32 r = (f32)(x87_sqrt((x87)axis.z * axis.z + (x87)axis.y * axis.y + (x87)axis.x * axis.x) * radius);
    if (p.z + r <= 0.0f)
        return 0;
    f32 z = p.z < zNear ? zNear : p.z; // sphere centre clamped to the near plane
    if (z - r >= zFar)
        return 0;
    x87 k = CotHalfFov(fov) / z;
    x87 rad = k * r; // projected radius
    f32 px = (f32)((x87)p.x * k);
    f32 py = (f32)((x87)p.y * k);
    f32 left = (f32)(-aspect - px);   // distance from the centre to the left edge ( > 0: centre is left of it)
    f32 bottom = -1.0f - py;
    x87 right = aspect - px;
    f32 top = 1.0f - py;

    // d2 = squared distance from the centre to the nearest rectangle corner/edge
    x87 e;      // outside distance in x (edge value)
    bool edge;  // true: only one axis outside, compare |e| to rad
    x87 d2;
    if (right >= 0.0f) {
        if (left > 0.0f) {
            // centre left of the frustum
            if (top >= 0.0f) {
                if (bottom <= 0.0f)
                    return rad > left ? 1 : 0;
                d2 = (x87)bottom * bottom;
            } else {
                d2 = (x87)top * top;
            }
            d2 = (x87)left * left + d2;
            return rad * rad > d2 ? 1 : 0;
        }
        if (top >= 0.0f) {
            if (bottom <= 0.0f)
                return 1; // centre inside
            return rad > bottom ? 1 : 0;
        }
        e = top;
        edge = true;
    } else {
        if (top >= 0.0f) {
            if (bottom <= 0.0f) {
                e = right;
                edge = true;
            } else {
                d2 = (x87)bottom * bottom;
                edge = false;
            }
        } else {
            d2 = (x87)top * top;
            edge = false;
        }
        if (!edge) {
            d2 = right * right + d2;
            return rad * rad > d2 ? 1 : 0;
        }
    }
    (void)edge;
    return rad > (e < 0 ? -e : e) ? 1 : 0;
}
RE_HOOK(0x00569100, hal_SphereInView);

// 00569610: dst = vec * mat (row vector times 4x4; dst[j] = sum_i vec[i] * mat[i*4 + j]).
void __fastcall hal_Mtx44MulVec4(f32* dst, f32* mat, f32* vec)
{
    f32 v0 = vec[0], v1 = vec[1], v2 = vec[2], v3 = vec[3];
    dst[0] = (f32)((x87)mat[0] * v0 + (x87)mat[4] * v1 + (x87)mat[8] * v2 + (x87)mat[12] * v3);
    dst[1] = (f32)((x87)mat[5] * v1 + (x87)mat[9] * v2 + (x87)mat[1] * v0 + (x87)mat[13] * v3);
    dst[2] = (f32)((x87)mat[6] * v1 + (x87)mat[10] * v2 + (x87)mat[2] * v0 + (x87)mat[14] * v3);
    dst[3] = (f32)((x87)mat[7] * v1 + (x87)mat[11] * v2 + (x87)mat[3] * v0 + (x87)mat[15] * v3);
}
RE_HOOK(0x00569610, hal_Mtx44MulVec4);

// 00569510: one cubic (Catmull-Rom style) segment of a key spline. k0->+4 points at the key
// positions (HalVec3 each); the segment uses keys idx-3 .. idx. t in [0,1]. Basis matrix at
// 0063af6c. out = (t^3, t^2, t, 1) * Basis * [P(idx-3); P(idx-2); P(idx-1); P(idx)].
void __fastcall hal_SplineSegment(void* k0, int idx, f32 t, HalVec3* out)
{
    const HalVec3* keys = *(const HalVec3**)((u8*)k0 + 4);
    f32 pts[16];
    for (int i = 0; i < 4; i++) {
        const HalVec3* k = &keys[idx - 3 + i];
        pts[i * 4 + 0] = k->x;
        pts[i * 4 + 1] = k->y;
        pts[i * 4 + 2] = k->z;
        pts[i * 4 + 3] = 0.0f;
    }
    f32 tv[4] = {t * t * t, t * t, t, 1.0f};
    f32 coef[4], res[4];
    hal_Mtx44MulVec4(coef, (f32*)RE_ADDR(0x0063AF6C), tv);
    hal_Mtx44MulVec4(res, pts, coef);
    out->x = res[0];
    out->y = res[1];
    out->z = res[2];
}
RE_HOOK(0x00569510, hal_SplineSegment);

// 005694b0: keyed spline at time t. keys+8 -> sorted key times. Finds the first time > t (index
// 0 if even times[0] > t, which reads times[-1]: original quirk) and evaluates segment idx+2.
void __fastcall hal_SplineEval(void* keys, HalVec3* out, f32 t)
{
    const f32* times = *(const f32**)((u8*)keys + 8);
    int idx = 0;
    if (times[0] <= t) {
        const f32* p = times;
        do {
            p++;
            idx++;
        } while (*p <= t);
    }
    hal_SplineSegment(keys, idx + 2, (t - times[idx - 1]) / (times[idx] - times[idx - 1]), out);
}
RE_HOOK(0x005694B0, hal_SplineEval);

// ---------------------------------------------------------------------------------------------
// asin / acos / atan2 (0x00568020 .. 0x00568270). __stdcall, result in st(0). Polynomial
// approximations: asin(v) ~ v + v^3/6 + 0.075 v^5 + 0.0446 v^7 + 0.0474 v^9 (the series is
// skipped for |v| < 0.001); outside |x| < 0.7071 it uses asin(x) = +-pi/2 -+ asin(sqrt(1-x^2)).

static x87 AsinSeries(x87 v)
{
    x87 v2 = v * v;
    x87 v3 = v2 * v;
    x87 v5 = v3 * v2;
    x87 v7 = v5 * v2;
    x87 v9 = v7 * v2;
    x87 s = v9 * (x87)0.0474460013f + v7 * (x87)0.0446428582f;
    s = s + v5 * (x87)0.075f;
    s = s + v3 * (x87)0.1666666716f;
    return v + s;
}

// 00568020: Math_Asin(x), radians in [-pi/2, pi/2].
f32 __stdcall Math_Asin(f32 x)
{
    const f32 kHalfPi = 1.5707963705f;
    if (x > 0.9999989867f)
        return kHalfPi;
    if (x < -0.9999989867f)
        return -kHalfPi;
    x87 v;
    bool direct = false;
    if (x < 0.7071067691f && x > -0.7071067691f) {
        v = x;
        direct = true;
    } else {
        v = x87_sqrt(1.0L - (x87)x * x);
        if (x < 0.0f)
            v = -v;
    }
    if (v >= (x87)0.001f || v <= (x87)-0.001f)
        v = AsinSeries(v);
    if (direct)
        return (f32)v;
    return (f32)(x < 0.0f ? (x87)-kHalfPi - v : (x87)kHalfPi - v);
}
RE_HOOK(0x00568020, Math_Asin);

// 00568110: Math_Acos(x) = pi/2 - asin(x).
f32 __stdcall Math_Acos(f32 x) { return (f32)((x87)1.5707963705f - (x87)Math_Asin(x)); }
RE_HOOK(0x00568110, Math_Acos);

// 00568130: Math_Atan2(p, q): the angle (0 .. 2*pi, NOT -pi..pi) whose sine is p/r and cosine q/r
// with r = sqrt(p^2+q^2); 0 if r is 0 or the input is not positive-definite. Argument order is
// (sin, cos) = (y, x). Computed with asin of the smaller-magnitude component.
f32 __stdcall Math_Atan2(f32 p, f32 q)
{
    const f32 pi = 3.1415927410f, twoPi = 6.2831854820f, halfPi = 1.5707963705f, threeHalfPi = 4.7123889923f;
    x87 r2 = (x87)p * p + (x87)q * q;
    if (!(r2 > 0.0L))
        return 0.0f;
    x87 r = x87_sqrt(r2);
    q = (f32)((x87)q / r);
    p = (f32)((x87)p / r);
    if (fabsf(q) > fabsf(p)) {
        if (p >= 0.0f)
            return q >= 0.0f ? Math_Asin(p) : (f32)((x87)pi - Math_Asin(p));
        return q >= 0.0f ? (f32)((x87)twoPi - Math_Asin(-p)) : (f32)((x87)Math_Asin(-p) + pi);
    }
    if (p >= 0.0f)
        return q >= 0.0f ? (f32)((x87)halfPi - Math_Asin(q)) : (f32)((x87)Math_Asin(-q) + halfPi);
    return q >= 0.0f ? (f32)((x87)Math_Asin(q) + threeHalfPi) : (f32)((x87)threeHalfPi - Math_Asin(-q));
}
RE_HOOK(0x00568130, Math_Atan2);

// 00568270: Mtx44_Perspective(out, fovDeg, aspect, zNear, zFar). __fastcall (out in ECX), ret 0x10.
// Not a standard projection: with s = 1/(tan(fov/2) * zNear), d = zFar - zNear it writes
// m[0] = s/aspect, m[5] = s, m[10] = 1/d, m[11] = -zNear/d, m[14] = 1/zNear; everything else 0.
void __fastcall Mtx44_Perspective(HalMatrix44* out, f32 fovDeg, f32 aspect, f32 zNear, f32 zFar)
{
    for (int i = 0; i < 16; i++)
        out->m[i] = 0.0f;
    x87 a = ((x87)fovDeg * (x87)3.1415927410f) * (x87)0.0027777778450f;
    x87 t = x87_sin(a) / x87_cos(a);
    x87 s = 1.0L / (t * zNear);
    out->m[0] = (f32)(s / aspect);
    out->m[5] = (f32)s;
    x87 d = (x87)zFar - zNear;
    out->m[10] = (f32)(1.0L / d);
    out->m[11] = -(f32)((x87)zNear / d);
    out->m[14] = (f32)(1.0L / zNear);
}
RE_HOOK(0x00568270, Mtx44_Perspective);
