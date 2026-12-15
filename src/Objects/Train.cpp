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
