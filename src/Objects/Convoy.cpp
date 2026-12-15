// Object type Convoy (original src/Objects/Convoy.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x0049ACAE: signed XZ angle
f32 __cdecl Convoy_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x0049ACAE, Convoy_SignedAngleXZ);

// 0x0049AD53: signed pitch angle
f32 __cdecl Convoy_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x0049AD53, Convoy_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x0049AE85: two hit flash timers, vars +0xdc[i] with ramps +0xe4[i], reached through the pointer at ai+0x1a8.
// (the Ghidra name UpdateTimers is right, the 0x38 member is the AI)
void __cdecl Convoy_UpdateTimers(void* vars, f32 dt)
{
    u8* t = VarAt<u8*>(VarAt<u8*>(vars, 0x38), 0x1a8);
    for (int i = 0; i < 2; i++)
        Obj_StepFlashTimer(&reinterpret_cast<f32*>(t + 0xdc)[i], &reinterpret_cast<f32*>(t + 0xe4)[i], dt);
}
RE_HOOK(0x0049AE85, Convoy_UpdateTimers);

// 0x0049A571: formation following of the two cars (pitch +0x6c[i], yaw +0x64[i]); each car that follows its leader
// updates its own gun (index i).
void __cdecl Convoy_UpdateFollowLeader(void* vars, f32 dt)
{
    for (int i = 0; i < 2; i++) {
        if (AiGroup_Leave(VarAt<void*>(vars, 0x38)) == 1) {
            u8 saved[0x30];
            memcpy(saved, vars, sizeof saved);
            Obj_TiltFrameForFollow(vars, saved, VarAt<f32>(vars, 0x6c + i * 4), VarAt<f32>(vars, 0x64 + i * 4));
            if (AiGroup_UpdateFollow(VarAt<void*>(vars, 0x38)) == 1) {
                switch (i) {
                case 0: Ai_UpdateGun(VarAt<void*>(vars, 0x38), dt, 0, 0); break;
                case 1: Ai_UpdateGun(VarAt<void*>(vars, 0x38), dt, 0, 1); break;
                }
            }
            memcpy(vars, saved, sizeof saved);
        }
    }
}
RE_HOOK(0x0049A571, Convoy_UpdateFollowLeader);
