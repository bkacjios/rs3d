// Object type RadarDish (original src/Objects/RadarDish.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004A5BC0: one-shot positional sound 0x26
void __cdecl RadarDish_PlaySfx_26(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x26, 0x7F, 0x50);
}
RE_HOOK(0x004A5BC0, RadarDish_PlaySfx_26);

// 0x004A5BE8: one-shot positional sound 0x2a
void __cdecl RadarDish_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x7F, 0x50);
}
RE_HOOK(0x004A5BE8, RadarDish_PlaySfx_2a);

// 0x004A5C10: stops the looping sound emitter
void __cdecl RadarDish_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xb0, 0x6c);
}
RE_HOOK(0x004A5C10, RadarDish_StopLoopSfx);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A4CC9: rotation of the dish. +0x4c is the angular step, +0x48 the angle fraction and +0x50 the acceleration
// factor. While spinning up (step > 0) and past half a turn the factor decays by 0.98 (floor 1.0); the step grows by
// the factor and the angle follows it; the spin stops when the factor reached 1.0 or the angle passed one full turn.
// While stopped (step <= 0) the angle shrinks by 0.9 per call and restarts the cycle (step 0.05, factor 1.1) below 0.05.
void __cdecl RadarDish_UpdateSpin(void* vars)
{
    f32& angle = VarAt<f32>(vars, 0x48);
    f32& step = VarAt<f32>(vars, 0x4c);
    f32& accel = VarAt<f32>(vars, 0x50);
    if (step > 0.0f) {
        if (angle > 0.5f) {
            accel = accel * 0.98f;
            if (accel < 1.0f)
                accel = 1.0f;
        }
        step = step * accel;
        angle = 1.0f * step;
        if (accel == 1.0f || !(angle < 1.0f))
            step = 0.0f;
    } else {
        angle = angle * 0.9f;
        if (angle < 0.05f) {
            step = 0.05f;
            accel = 1.1f;
        }
    }
}
RE_HOOK(0x004A4CC9, RadarDish_UpdateSpin);

f32 __cdecl Shield_SignedAngleXZ(HalVec3* a, HalVec3* b);
f32 __cdecl Shield_SignedAnglePitch(HalVec3* a, HalVec3* b);
void __cdecl Shield_StartLoopSfx_4b(void* vars);

static const char kRadarFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\RadarDish.c";

// 0x004A5B00: init (state +0xb1 = 1); tracking speed (+0x60) comes from the actor and must be positive
void __cdecl RadarDish_InitVars(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt<u8>(vars, 0xb1) = 1;
    VarAt<u32>(vars, 0x60) = *(u32*)(VarAt<u8*>(vars, 0x34) + 0x94);
    if (VarAt<f32>(vars, 0x60) <= 0.0f)
        Assert_Fail("rdish->TrackingSpeed > 0.0f", kRadarFile, 0x8b);
    Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(VarAt<u8*>(vars, 0x34) + 0x6c), VarAt<void*>(vars, 0x34));
    Ai_InitWander(VarAt<void*>(vars, 0x38), *(f32*)(VarAt<u8*>(vars, 0x34) + 0xa0), *(f32*)(VarAt<u8*>(vars, 0x34) + 0xa4),
                  0.0f, 0.0f);
    Ai_SetMode(VarAt<AiRec*>(vars, 0x38), *(s16*)(VarAt<u8*>(vars, 0x34) + 0x8c));
}
RE_HOOK(0x004A5B00, RadarDish_InitVars);

// 0x004A5C3A: the dish turns toward the target (frame of Ai_GetTargetFrame, lowered by +0x5c) when one is in range:
// yaw +0x54, pitch +0x58 (limited to -50..24 degrees, sign flipped), rate +0x60; the model faces -Z. Otherwise it
// idles, spinning its yaw by dt * 30 * rate degrees (mod 360).
void __cdecl RadarDish_UpdateMove(void* vars, f32 dt)
{
    HalVec3* const kBack = reinterpret_cast<HalVec3*>(0x005FEA28);   // (0, 0, -1)
    if (Ai_HasTarget(VarAt<void*>(vars, 0x38)) == 1 && Ai_TargetInRange(VarAt<void*>(vars, 0x38)) == 1) {
        f32* target = Ai_GetTargetFrame(VarAt<void*>(vars, 0x38), nullptr);
        HalMatrix m, inv;
        Frame_ToMatrix(&m, static_cast<ObjFrame*>(vars), 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local, dir, cur;
        hal_MtxTransformPoint(&inv, reinterpret_cast<HalVec3*>(target), &local);
        local.y = local.y - VarAt<f32>(vars, 0x5c);
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, VarAt<f32>(vars, 0x58));
        hal_MtxRotateY(&m, VarAt<f32>(vars, 0x54));
        hal_MtxTransformPoint(&m, kBack, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (angle <= 0.001f) {
            RadarDish_StopLoopSfx(vars);
            return;
        }
        if (10.0f < angle)
            Shield_StartLoopSfx_4b(vars);
        if (dt * 30.0f * VarAt<f32>(vars, 0x60) < angle)
            angle = dt * 30.0f * VarAt<f32>(vars, 0x60);
        HalVec3 axis;
        hal_VecCross(&axis, &cur, &dir);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Shield_SignedAngleXZ(kBack, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        VarAt<f32>(vars, 0x54) = angle;
        VarAt<f32>(vars, 0x58) = -Shield_SignedAnglePitch(kBack, &axis);
        if (!(VarAt<f32>(vars, 0x58) <= 24.0f))
            VarAt<f32>(vars, 0x58) = 24.0f;
        else if (VarAt<f32>(vars, 0x58) < -50.0f)
            VarAt<f32>(vars, 0x58) = -50.0f;
    } else {
        VarAt<f32>(vars, 0x54) = static_cast<f32>(crt_fmod(dt * 30.0f * VarAt<f32>(vars, 0x60) + VarAt<f32>(vars, 0x54), 360.0));
    }
}
RE_HOOK(0x004A5C3A, RadarDish_UpdateMove);
