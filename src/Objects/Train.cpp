// Object type Train (original src/Objects/Train.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004B2916: one-shot positional sound 0x23
void __cdecl Train_PlaySfx_23(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x23, 0x7D, 0x50);
}
RE_HOOK(0x004B2916, Train_PlaySfx_23);

// 0x004B293E: one-shot positional sound 0x2a
void __cdecl Train_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x2a, 0x6E, 0x50);
}
RE_HOOK(0x004B293E, Train_PlaySfx_2a);

// 0x004B2966: one-shot positional sound 0x35
void __cdecl Train_PlaySfx_35(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 18.0f, 0.3f, 0x35, 0x78, 0x50);
}
RE_HOOK(0x004B2966, Train_PlaySfx_35);

// 0x004B4312: signed XZ angle
f32 __cdecl Train_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004B4312, Train_SignedAngleXZ);

// 0x004B43B7: signed pitch angle
f32 __cdecl Train_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004B43B7, Train_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004B0BB9: one-shot sound 1 at the train (vars starts with the frame); only when the byte at +0x86 is set.
// Afterwards the voice of the emitter at vars+0x40 (the loop emitter), if it has one, is set to volume 0x7f.
void __cdecl Train_PlaySfx_0(void* vars)
{
    if (VarAt<u8>(vars, 0x86) != 0) {
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 24.0f, 0.8f, 1, 0x7f, 0x50);
        sndFXVolume(sndCheckEmitter(reinterpret_cast<u8*>(vars) + 0x40), 0x7f);
    }
}
RE_HOOK(0x004B0BB9, Train_PlaySfx_0);

// 0x004B49D4: three hit flash timers (+0x10[i], ramp +0x1c[i]) in the block pointed to by ai+0x1a8
void __cdecl Train_UpdateTimers(void* vars, f32 dt)
{
    u8* t = VarAt<u8*>(VarAt<u8*>(vars, 0x38), 0x1a8);
    for (int i = 0; i < 3; i++)
        Obj_StepFlashTimer(&reinterpret_cast<f32*>(t + 0x10)[i], &reinterpret_cast<f32*>(t + 0x1c)[i], dt);
}
RE_HOOK(0x004B49D4, Train_UpdateTimers);

// 0x004B29CA: engine loop kept in the block at ai+0x1a8 (+0xb1 = running, +0xb2 = volume 0x78, emitter at +0x6c);
// started for variants 0 and 3 of vars +0xb2
void __cdecl Train_StartLoopSfx_45(void* vars)
{
    u8* p = VarAt<u8*>(VarAt<u8*>(vars, 0x38), 0x1a8);
    switch (VarAt<u8>(vars, 0xb2)) {
    case 0:
    case 3:
        p[0xb1] = 1;
        p[0xb2] = 0x78;
        Obj_StartLoopSfxAt(p + 0x6c, vars, 10.0f, 0.6f, 0xf, 0x45, 0x78, 0);
        break;
    }
}
RE_HOOK(0x004B29CA, Train_StartLoopSfx_45);

// 0x004B441A: second loop in the same block (+0xb0 = running, emitter at +0x28)
void __cdecl Train_StartLoopSfx_27(void* vars)
{
    u8* p = VarAt<u8*>(VarAt<u8*>(vars, 0x38), 0x1a8);
    if (p[0xb0] == 0) {
        p[0xb0] = 1;
        Obj_StartLoopSfxAt(p + 0x28, vars, 8.0f, 0.1f, 7, 0x27, 0x6e, 0x28);
    }
}
RE_HOOK(0x004B441A, Train_StartLoopSfx_27);

// 0x004B298E / 0x004B2A79: stop the two loops kept in the block at ai+0x1a8 (flag +0xb0 / emitter +0x28, flag +0xb1 /
// emitter +0x6c)
void __cdecl Train_StopLoopSfx_A(void* vars)
{
    Obj_StopLoopSfx(VarAt<u8*>(VarAt<u8*>(vars, 0x38), 0x1a8), 0xb0, 0x28);
}
RE_HOOK(0x004B298E, Train_StopLoopSfx_A);
void __cdecl Train_StopLoopSfx_B(void* vars)
{
    Obj_StopLoopSfx(VarAt<u8*>(VarAt<u8*>(vars, 0x38), 0x1a8), 0xb1, 0x6c);
}
RE_HOOK(0x004B2A79, Train_StopLoopSfx_B);

// 0x004B5915: wheel roll bob. The phase/rate pair lives in the block at ai+0x1a8 ([0] phase -1..1, [1] rate); the
// train's height gets sin(pi * phase) * actor amplitude (+0xa0) * 0.25 added.
void __cdecl Train_UpdateWheelRoll(void* vars, f32 dt)
{
    f32* p = VarAt<f32*>(VarAt<u8*>(vars, 0x38), 0x1a8);
    p[0] = dt * p[1] + p[0];
    if (p[0] > 1.0f)
        p[0] = p[0] - 2.0f;
    double y = VarAt<f32>(vars, 4);
    f32 amp = *reinterpret_cast<f32*>(VarAt<u8*>(vars, 0x34) + 0xa0);
    VarAt<f32>(vars, 4) = static_cast<f32>(crt_sin(static_cast<double>(p[0]) * 3.1415927410125732) * amp * 0.25 + y);
}
RE_HOOK(0x004B5915, Train_UpdateWheelRoll);

// 0x004B5910: empty (level reset hook of a type without static state)
void __cdecl Train_Nop() {}
RE_HOOK(0x004B5910, Train_Nop);

// 0x004B2E96 / 0x004B323A: AI gun callbacks, forward to Train_AimGun_D with gun index 0 / 1 (not decompiled yet)
RE_FUNC(0x004B2EAD, s32, __cdecl, Train_AimGun_D, (s32 a, s32 b, s32 which));
s32 __cdecl Train_AimGunCallback0(s32 a, s32 b) { return Train_AimGun_D(a, b, 0); }
RE_HOOK(0x004B2E96, Train_AimGunCallback0);
s32 __cdecl Train_AimGunCallback1(s32 a, s32 b) { return Train_AimGun_D(a, b, 1); }
RE_HOOK(0x004B323A, Train_AimGunCallback1);
