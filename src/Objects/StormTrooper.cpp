// Object type Trooper (original src/Objects/StormTrooper.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004ABCC2: one-shot positional sound 0x4e
void __cdecl Trooper_PlaySfx_4e(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x4e, 0x78, 0x3C);
}
RE_HOOK(0x004ABCC2, Trooper_PlaySfx_4e);

// 0x004ABCEA: one-shot positional sound 0xc
void __cdecl Trooper_PlaySfx_c(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0xc, 0x78, 0x3C);
}
RE_HOOK(0x004ABCEA, Trooper_PlaySfx_c);

// 0x004AC2E3: signed XZ angle
f32 __cdecl Trooper_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004AC2E3, Trooper_SignedAngleXZ);

// 0x004AC388: signed pitch angle
f32 __cdecl Trooper_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004AC388, Trooper_SignedAnglePitch);
