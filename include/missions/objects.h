// missions: shared declarations for the object handlers (src/Objects/*.cpp).
#pragma once
#include "re/hook.h"
#include "platform/base.h"
#include "renderer/hal.h"
#include "simulation/object.h"
#include "simulation/sim.h"
#include "simulation/extern.h"   // Assert_Fail, hal_Vec*

// --- bindings to original functions of other areas -----------------------------------------
// audio (MusyX 3D sound): MSVC __fastcall, em in ECX, pos in EDX, the rest on the stack.
RE_FUNC(0x0058A6E3, u32, __fastcall, sndAddEmitter,
        (void* em, const HalVec3* pos, const HalVec3* dir, f32 maxDis, f32 comp, u32 flags, u16 fxId, u8 maxVol, u8 minVol));
RE_FUNC(0x0058ADA8, u32, __fastcall, sndRemoveEmitter, (void* em));
// renderer / simulation math
RE_FUNC(0x00568110, f32, __stdcall, Math_Acos, (f32 x));   // original: ret 4
// simulation AI: Ai_SelectTarget leaves "target found" in AL (annotation says void).
RE_FUNC(0x00401A6A, u8, __cdecl, Ai_SelectTarget, (void* ai, f32 range));

// --- shared building blocks of the object code ---------------------------------------------------
// Every placed object keeps its variables in GameObj.mem. All vehicle-like types start with the same header
// (types/41_missions_objects.h ObjVarsHeader): ObjBody at +0, ModelInst* at +0x30, the level actor record at +0x34
// and the AiSys* at +0x38. Per type fields follow.

// One-shot positional sound at an object: the originals pass pos + 0x24 bytes (pos + 3 vectors) as dir.
static inline void Obj_PlaySfx3D(const HalVec3* pos, f32 maxDis, f32 comp, u16 fxId, u8 maxVol, u8 minVol)
{
    sndAddEmitter(nullptr, pos, pos + 3, maxDis, comp, 0, fxId, maxVol, minVol);
}

// Removes a looping emitter when its "running" byte is 1 (flagOfs / emitterOfs are offsets in the vars).
static inline void Obj_StopLoopSfx(void* vars, u32 flagOfs, u32 emitterOfs)
{
    u8* v = static_cast<u8*>(vars);
    if (v[flagOfs] == 1) {
        v[flagOfs] = 0;
        sndRemoveEmitter(v + emitterOfs);
    }
}

// Signed angle in degrees between two vectors, positive when the rotation from a to b is counter-clockwise
// seen from +Y. Copied once per object source file by the original compiler (inline helper).
static inline f32 Obj_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    f32 deg = Math_Acos(hal_VecDot(a, b) / (hal_VecLength(b) * hal_VecLength(a))) * 57.29578f;
    HalVec3 a2 = {a->x, 0.0f, a->z};
    HalVec3 b2 = {b->x, 0.0f, b->z};
    HalVec3 cross;
    hal_VecCross(&cross, &a2, &b2);
    return cross.y < 0.0f ? -deg : deg;
}

// Pitch variant: the sign comes from the second vector's height.
static inline f32 Obj_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    f32 deg = Math_Acos(hal_VecDot(a, b) / (hal_VecLength(b) * hal_VecLength(a))) * 57.29578f;
    return 0.0f < b->y ? -deg : deg;
}
