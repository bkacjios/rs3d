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

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x00497BF5: two hit flash timers (+0xa4[i], ramp +0xac[i])
void __cdecl AttackCraft_UpdateTimers(void* vars, f32 dt)
{
    for (int i = 0; i < 2; i++)
        Obj_StepFlashTimer(&VarAt<f32>(vars, 0xa4 + i * 4), &VarAt<f32>(vars, 0xac + i * 4), dt);
}
RE_HOOK(0x00497BF5, AttackCraft_UpdateTimers);

// Per craft type pitch offsets added to the follow tilt (0x5FD8C8 + type * 0x60, two floats used)
#define g_AttackCraftTilt RE_ARRAY(0x005FD8C8, f32)

// 0x00497022: formation following of the two wing guns. Only craft types 0 and 1 (vars +0x99) follow; the tilt of
// gun i is vars +0x7c[i] plus the type's table entry, the yaw is vars +0x74[i].
void __cdecl AttackCraft_UpdateFollowLeader(void* vars, f32 dt)
{
    u8 type = VarAt<u8>(vars, 0x99);
    for (int i = 0; i < 2; i++) {
        if (AiGroup_Leave(VarAt<void*>(vars, 0x38)) == 1) {
            u8 saved[0x30];
            memcpy(saved, vars, sizeof saved);
            u8 followed = 0;
            u8 t = VarAt<u8>(vars, 0x99);
            Obj_TiltFrameForFollow(vars, saved, VarAt<f32>(vars, 0x7c + i * 4) + g_AttackCraftTilt[type * 0x18 + i],
                                   VarAt<f32>(vars, 0x74 + i * 4));
            if (t <= 1) {
                followed = AiGroup_UpdateFollow(VarAt<void*>(vars, 0x38));
                if (followed == 1) {
                    switch (i) {
                    case 0: Ai_UpdateGun(VarAt<void*>(vars, 0x38), dt, 0, 0); break;
                    case 1: Ai_UpdateGun(VarAt<void*>(vars, 0x38), dt, 0, 1); break;
                    }
                }
            }
            memcpy(vars, saved, sizeof saved);
        }
    }
}
RE_HOOK(0x00497022, AttackCraft_UpdateFollowLeader);

// 0x00496A15: engine loop of craft types 0 and 1 (+0xf8 = running, +0xf9 = volume 0x78, emitter at +0xb4)
void __cdecl AttackCraft_StartLoopSfx_4c(void* vars)
{
    u8 type = VarAt<u8>(vars, 0x99);
    if (type == 0 || type == 1) {
        VarAt<u8>(vars, 0xf8) = 1;
        VarAt<u8>(vars, 0xf9) = 0x78;
        Obj_StartLoopSfx(vars, 0xb4, 8.0f, 0.6f, 0xf, 0x4c, 0x78, 0);
    }
}
RE_HOOK(0x00496A15, AttackCraft_StartLoopSfx_4c);

// 0x004969AB: one-shot 0x2a by craft type (+0x99) 0 or 1
void __cdecl AttackCraft_PlaySfx_2a(void* vars)
{
    HalVec3* pos = static_cast<HalVec3*>(vars);
    switch (VarAt<u8>(vars, 0x99)) {
    case 0: Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x7d, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x2a, 0x7d, 0x50); break;
    }
}
RE_HOOK(0x004969AB, AttackCraft_PlaySfx_2a);

// 0x00498252: hover bob (phase +0x84, rate +0x88, amplitude actor +0xa4)
void __cdecl AttackCraft_UpdateSpin(void* vars, f32 dt) { Obj_UpdateHoverSpin(vars, dt, 0x84, 0x88, 0xa4); }
RE_HOOK(0x00498252, AttackCraft_UpdateSpin);
