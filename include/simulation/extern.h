// simulation: original functions of other areas (and the CRT) that the simulation code calls.
// Bound by address; a call lands in the owning area's replacement if it hooked one.
#pragma once
#include "re/hook.h"
#include "platform/base.h"
#include "renderer/hal.h"

// CRT / runtime
RE_FUNC(0x0059DCF0, void, __cdecl, Assert_Fail, (const char* expr, const char* file, int line));
RE_FUNC(0x0059E160, double, __cdecl, crt_fabs, (double x));
RE_FUNC(0x0059E274, double, __cdecl, crt_sqrt, (double x));
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));

// gsys (platform)
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));

// HAL math (renderer, src/hal/hal_misc.cpp). MSVC __fastcall: two pointers in ECX/EDX, rest on stack.
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
RE_FUNC(0x005682E0, void, __fastcall, hal_MtxMul, (HalMatrix* a, HalMatrix* b, HalMatrix* out));
RE_FUNC(0x00568400, void, __fastcall, hal_MtxInverse, (HalMatrix* out, HalMatrix* in));
RE_FUNC(0x00568550, void, __fastcall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x005686B0, void, __fastcall, hal_MtxRotateX, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568740, void, __fastcall, hal_MtxSetRotX, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568790, void, __fastcall, hal_MtxRotateY, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568820, void, __fastcall, hal_MtxSetRotY, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568870, void, __fastcall, hal_MtxRotateZ, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568950, void, __fastcall, hal_MtxTransformPoint, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x005689D0, void, __fastcall, hal_MtxRotateVector, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x00568A50, f32, __fastcall, hal_VecLength, (HalVec3* v));
RE_FUNC(0x00568A80, f32, __fastcall, hal_VecNormalize, (HalVec3* v));
RE_FUNC(0x00568B00, f32, __fastcall, hal_VecDot, (HalVec3* a, HalVec3* b));
RE_FUNC(0x00568B20, void, __fastcall, hal_VecCross, (HalVec3* out, HalVec3* a, HalVec3* b));
RE_FUNC(0x00568D10, void, __fastcall, hal_QuatMul, (HalQuat* a, HalQuat* b, HalQuat* out));   // out = a * b, no aliasing
RE_FUNC(0x00568F60, void, __fastcall, hal_QuatSlerp, (HalQuat* a, HalQuat* b, f32 t, HalQuat* out));
RE_FUNC(0x00568E40, void, __fastcall, hal_QuatToMtx, (HalQuat* q, HalMatrix* m));   // rotation; m.t = 0

// HAL (renderer, src/hal/hal_misc.c, decompiled): angle 0..2*pi of (cos q, sin p). stdcall.
f32 __stdcall Math_Atan2(f32 p, f32 q);

// Camera (frontend, still original): evaluate the spline header (count, points, end) at t; writes
// the position to outPos and Euler angles to angles.
RE_FUNC(0x0043D5F5, void, __cdecl, Camera_SplineLookAt, (void* spline, f32* offset, f32* outPos, f32* angles, f32 t));
// AiMove_UpdatePath passes 1.0f as `one` (frontend annotation: unused).
RE_FUNC(0x0043D62A, void, __cdecl, Camera_SplineLookAtEx,
        (void* spline, f32* offset, f32* outPos, f32* angles, f32 smooth, f32 one, f32 t));

// object.c, still original: ray origin..origin+dir against the instance's bounding sphere;
// the hit parameter in units of |dir| (a large constant on a miss).
RE_FUNC(0x00465FEB, f32, __cdecl, Object_RaySphereHit, (void* inst, f32* origin, f32* dir));
