// Object type Atat (original src/Objects/ATAT.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x0048F043: one-shot positional sound 0x2a
void __cdecl Atat_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x78, 0x50);
}
RE_HOOK(0x0048F043, Atat_PlaySfx_2a);

// 0x0048F06B: one-shot positional sound 0x61
void __cdecl Atat_PlaySfx_61_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x61, 0x7F, 0x7F);
}
RE_HOOK(0x0048F06B, Atat_PlaySfx_61_A);

// 0x0048F093: one-shot positional sound 0x61
void __cdecl Atat_PlaySfx_61_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x61, 0x7F, 0x7F);
}
RE_HOOK(0x0048F093, Atat_PlaySfx_61_B);

// 0x0048F0BB: one-shot positional sound 0x77
void __cdecl Atat_PlaySfx_77(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x77, 0x7D, 0x7D);
}
RE_HOOK(0x0048F0BB, Atat_PlaySfx_77);

// 0x0048F0E3: stops the looping sound emitter
void __cdecl Atat_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0x93, 0x94);
}
RE_HOOK(0x0048F0E3, Atat_StopLoopSfx);

// 0x0048F230: one-shot positional sound 8
void __cdecl Atat_PlaySfx_8(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 8, 0x7F, 0x5A);
}
RE_HOOK(0x0048F230, Atat_PlaySfx_8);

// 0x0048F258: one-shot positional sound 9
void __cdecl Atat_PlaySfx_9(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 15.0f, 0.6f, 9, 0x78, 0x28);
}
RE_HOOK(0x0048F258, Atat_PlaySfx_9);

// 0x0048F8EC: signed XZ angle
f32 __cdecl Atat_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x0048F8EC, Atat_SignedAngleXZ);

// 0x0048F991: signed pitch angle
f32 __cdecl Atat_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x0048F991, Atat_SignedAnglePitch);

// 0x0048FB88: one-shot positional sound 0x60
void __cdecl Atat_PlaySfx_60(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x60, 0x7F, 0x7F);
}
RE_HOOK(0x0048FB88, Atat_PlaySfx_60);

// 0x004903D0: one-shot positional sound 0x21
void __cdecl Atat_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004903D0, Atat_PlaySfx_21);
