// Object type Atpt (original src/Objects/ATPT.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x00491FDD: one-shot positional sound 0x21
void __cdecl Atpt_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x00491FDD, Atpt_PlaySfx_21);

// 0x00492005: one-shot positional sound 0x2a
void __cdecl Atpt_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x00492005, Atpt_PlaySfx_2a);

// 0x00492155: one-shot positional sound 0x62
void __cdecl Atpt_PlaySfx_62(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 12.0f, 0.3f, 0x62, 0x78, 0x28);
}
RE_HOOK(0x00492155, Atpt_PlaySfx_62);

// 0x0049217D: one-shot positional sound 99
void __cdecl Atpt_PlaySfx_63(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 12.0f, 0.3f, 99, 0x78, 0x28);
}
RE_HOOK(0x0049217D, Atpt_PlaySfx_63);

// 0x0049280C: signed XZ angle
f32 __cdecl Atpt_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x0049280C, Atpt_SignedAngleXZ);

// 0x004928B1: signed pitch angle
f32 __cdecl Atpt_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004928B1, Atpt_SignedAnglePitch);
