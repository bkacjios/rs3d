// Object type AttackCraft (original src/Objects/AttackCraft.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x00496ABC: stops the looping sound emitter
void __cdecl AttackCraft_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xf8, 0xb4);
}
RE_HOOK(0x00496ABC, AttackCraft_StopLoopSfx);

// 0x00497AED: signed XZ angle
f32 __cdecl AttackCraft_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x00497AED, AttackCraft_SignedAngleXZ);

// 0x00497B92: signed pitch angle
f32 __cdecl AttackCraft_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x00497B92, AttackCraft_SignedAnglePitch);
