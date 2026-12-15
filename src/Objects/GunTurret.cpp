// Object type Turret (original src/Objects/GunTurret.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x0049F2C8: one-shot positional sound 0x26
void __cdecl Turret_PlaySfx_26(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x26, 0x7F, 0x5A);
}
RE_HOOK(0x0049F2C8, Turret_PlaySfx_26);

// 0x0049F2F0: one-shot positional sound 0x2a
void __cdecl Turret_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7F, 0x50);
}
RE_HOOK(0x0049F2F0, Turret_PlaySfx_2a);

// 0x0049F318: stops the looping sound emitter
void __cdecl Turret_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xd2, 0x8c);
}
RE_HOOK(0x0049F318, Turret_StopLoopSfx);

// 0x004A02F4: signed XZ angle
f32 __cdecl Turret_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004A02F4, Turret_SignedAngleXZ);

// 0x004A0399: signed pitch angle
f32 __cdecl Turret_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004A0399, Turret_SignedAnglePitch);
