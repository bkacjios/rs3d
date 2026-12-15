// Object type Devastator (original src/Objects/WorldDevastator.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004BA736: one-shot positional sound 0x23
void __cdecl Devastator_PlaySfx_23(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x23, 0x7F, 0x64);
}
RE_HOOK(0x004BA736, Devastator_PlaySfx_23);

// 0x004BEED3: signed XZ angle
f32 __cdecl Devastator_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004BEED3, Devastator_SignedAngleXZ);

// 0x004BEF78: signed pitch angle
f32 __cdecl Devastator_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004BEF78, Devastator_SignedAnglePitch);
