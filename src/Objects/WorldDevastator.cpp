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

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004BF088: hit flash timer (+0x98) and its ramp (+0x9c)
void __cdecl Devastator_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt<f32>(vars, 0x98), &VarAt<f32>(vars, 0x9c), dt);
}
RE_HOOK(0x004BF088, Devastator_UpdateTimers);

// 0x004BEFDB: formation following (pitch +0x90, yaw +0x8c); returns 1 when the group code moved the ship
u8 __cdecl Devastator_UpdateFollowLeader(void* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(VarAt<void*>(vars, 0x38)) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt<f32>(vars, 0x90), VarAt<f32>(vars, 0x8c));
        if (AiGroup_UpdateFollow(VarAt<void*>(vars, 0x38)) == 1)
            followed = 1;
        memcpy(vars, saved, sizeof saved);
    }
    return followed;
}
RE_HOOK(0x004BEFDB, Devastator_UpdateFollowLeader);

// 0x004BB7E2: two one-shot sounds at once (0x75 and 0x77)
void __cdecl Devastator_PlaySfx_75_77(void* vars)
{
    HalVec3* pos = static_cast<HalVec3*>(vars);
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x75, 0x7f, 0x64);
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x77, 0x7f, 0x64);
}
RE_HOOK(0x004BB7E2, Devastator_PlaySfx_75_77);

// 0x004BAC53: hover bob (phase +0x54, rate +0x58, amplitude actor +0xa4)
void __cdecl Devastator_UpdateSpin(void* vars, f32 dt) { Obj_UpdateHoverSpin(vars, dt, 0x54, 0x58, 0xa4); }
RE_HOOK(0x004BAC53, Devastator_UpdateSpin);

// 0x004B8B60: level reset hook, clears the type's static state byte
#define g_DevastatorLevelState RE_GLOBAL(0x0064C400, u8)
void __cdecl Devastator_ResetLevel() { g_DevastatorLevelState = 0; }
RE_HOOK(0x004B8B60, Devastator_ResetLevel);
