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
