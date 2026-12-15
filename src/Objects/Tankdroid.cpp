// Object type TankDroid (original src/Objects/Tankdroid.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004AD4BB: one-shot positional sound 0x21
void __cdecl TankDroid_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004AD4BB, TankDroid_PlaySfx_21);

// 0x004AD4E3: one-shot positional sound 0x2a
void __cdecl TankDroid_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x004AD4E3, TankDroid_PlaySfx_2a);

// 0x004ADD33: signed XZ angle
f32 __cdecl TankDroid_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004ADD33, TankDroid_SignedAngleXZ);

// 0x004ADDD8: signed pitch angle
f32 __cdecl TankDroid_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004ADDD8, TankDroid_SignedAnglePitch);
