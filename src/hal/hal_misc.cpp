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
#include "re/hook.h"
#include "renderer/hal.h"

typedef long double x87;

#define g_degToRad     RE_GLOBAL(0x005e2e64, f32)
#define g_degToRadHalf RE_GLOBAL(0x005e2e68, f32)
#define g_two          RE_GLOBAL(0x005e2e6c, f32)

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
RE_HOOK(0x005682e0, hal_MtxMul);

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
void __fastcall hal_MtxAddTranslation(HalMatrix* m, f32 x, f32 y, f32 z)
{
    m->t.x = x + m->t.x;
    m->t.y = y + m->t.y;
    m->t.z = z + m->t.z;
}
RE_HOOK(0x00568580, hal_MtxAddTranslation);

// 005685b0: identity rotation with translation (x, y, z).
void __fastcall hal_MtxSetTranslation(HalMatrix* m, f32 x, f32 y, f32 z)
{
    SetIdentityRotation(m);
    m->t.x = x;
    m->t.y = y;
    m->t.z = z;
}
RE_HOOK(0x005685b0, hal_MtxSetTranslation);

void __fastcall hal_MtxSetScale(HalMatrix* m, f32 sx, f32 sy, f32 sz);

// 005685f0: m = diag(sx, sy, sz) * m (translation scaled too).
void __fastcall hal_MtxPreScale(HalMatrix* m, f32 sx, f32 sy, f32 sz)
{
    HalMatrix s;
    hal_MtxSetScale(&s, sx, sy, sz);
    hal_MtxMul(&s, m, m);
}
RE_HOOK(0x005685f0, hal_MtxPreScale);

// 00568670
void __fastcall hal_MtxSetScale(HalMatrix* m, f32 sx, f32 sy, f32 sz)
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
RE_HOOK(0x005686b0, hal_MtxRotateX);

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
RE_HOOK(0x005689d0, hal_MtxRotateVector);

// 00568a50: returns in ST0 at full x87 precision.
f32 __fastcall hal_VecLength(HalVec3* v)
{
    return (f32)x87_sqrt((x87)v->z * v->z + (x87)v->y * v->y + (x87)v->x * v->x);
}
RE_HOOK(0x00568a50, hal_VecLength);

// 00568a80: no zero-length check (divides by 0 like the original).
void __fastcall hal_VecNormalize(HalVec3* v)
{
    f32 len = (f32)x87_sqrt(v->z * v->z + v->y * v->y + v->x * v->x);
    v->x = v->x / len;
    v->y = v->y / len;
    v->z = v->z / len;
}
RE_HOOK(0x00568a80, hal_VecNormalize);

// 00568ac0
void __fastcall hal_VecNormalizeTo(HalVec3* out, HalVec3* in)
{
    f32 len = (f32)x87_sqrt(in->z * in->z + in->y * in->y + in->x * in->x);
    out->x = in->x / len;
    out->y = in->y / len;
    out->z = in->z / len;
}
RE_HOOK(0x00568ac0, hal_VecNormalizeTo);

// 00568b00
f32 __fastcall hal_VecDot(HalVec3* a, HalVec3* b)
{
    return (f32)((x87)a->x * b->x + (x87)a->y * b->y + (x87)a->z * b->z);
}
RE_HOOK(0x00568b00, hal_VecDot);

// 00568b20: out = a x b (inputs read first; out may alias).
void __fastcall hal_VecCross(HalVec3* out, HalVec3* a, HalVec3* b)
{
    f32 ax = a->x, ay = a->y, az = a->z;
    f32 bx = b->x, by = b->y, bz = b->z;
    out->x = bz * ay - by * az;
    out->y = bx * az - ax * bz;
    out->z = ax * by - bx * ay;
}
RE_HOOK(0x00568b20, hal_VecCross);

// 00568ba0: 2D cross product a.x*b.y - a.y*b.x
f32 __fastcall hal_VecCross2D(f32* a, f32* b)
{
    return (f32)((x87)b[1] * a[0] - (x87)a[1] * b[0]);
}
RE_HOOK(0x00568ba0, hal_VecCross2D);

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
RE_HOOK(0x00568bb0, hal_QuatFromAxisIndex);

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
RE_HOOK(0x00568c50, hal_QuatFromAxisAngle);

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
RE_HOOK(0x00568ce0, hal_QuatFromUnitAxisAngle);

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
RE_HOOK(0x00568d90, hal_QuatRotateVector);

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
RE_HOOK(0x00568e40, hal_QuatToMtx);
