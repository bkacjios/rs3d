// Object type Atst (original src/Objects/ATST.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004944CA: one-shot positional sound 0x21
void __cdecl Atst_PlaySfx_21_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004944CA, Atst_PlaySfx_21_A);

// 0x004944F2: stops the looping sound emitter
void __cdecl Atst_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xf8, 0xb4);
}
RE_HOOK(0x004944F2, Atst_StopLoopSfx);

// 0x00494667: one-shot positional sound 5
void __cdecl Atst_PlaySfx_5(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 18.0f, 0.6f, 5, 0x78, 0x32);
}
RE_HOOK(0x00494667, Atst_PlaySfx_5);

// 0x0049468F: one-shot positional sound 6
void __cdecl Atst_PlaySfx_6(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 16.0f, 0.5f, 6, 0x78, 0x32);
}
RE_HOOK(0x0049468F, Atst_PlaySfx_6);

// 0x00494D61: signed XZ angle
f32 __cdecl Atst_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x00494D61, Atst_SignedAngleXZ);

// 0x00494E06: signed pitch angle
f32 __cdecl Atst_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x00494E06, Atst_SignedAnglePitch);

// 0x004952AF: one-shot positional sound 0x21
void __cdecl Atst_PlaySfx_21_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004952AF, Atst_PlaySfx_21_B);
