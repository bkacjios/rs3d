// Object type Trooper (original src/Objects/StormTrooper.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004ABCC2: one-shot positional sound 0x4e
void __cdecl Trooper_PlaySfx_4e(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x4e, 0x78, 0x3C);
}
RE_HOOK(0x004ABCC2, Trooper_PlaySfx_4e);

// 0x004ABCEA: one-shot positional sound 0xc
void __cdecl Trooper_PlaySfx_c(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0xc, 0x78, 0x3C);
}
RE_HOOK(0x004ABCEA, Trooper_PlaySfx_c);

// 0x004AC2E3: signed XZ angle
f32 __cdecl Trooper_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004AC2E3, Trooper_SignedAngleXZ);

// 0x004AC388: signed pitch angle
f32 __cdecl Trooper_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004AC388, Trooper_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004ABDD2: target selection (actor mode +0xa8, second mode 6 = unchanged); a hit sets the attack state (+0x64)
void __cdecl Trooper_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt<u8*>(vars, 0x34);
    if (Ai_SelectTarget(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0xa8), 6, dt) != 0)
        VarAt<u16>(vars, 0x64) = 1;
}
RE_HOOK(0x004ABDD2, Trooper_SelectTarget);

// 0x004ABE94: formation following (pitch +0x4c, yaw +0x48). When the group code reports a follow the attack state
// (+0x64) is set to 3. The original also has a never taken else branch calling Trooper_UpdateFollowGun (0x4ABE16):
// the condition is the constant 1 (macro leftover), so it is dropped here.
void __cdecl Trooper_UpdateFollowLeader(void* vars, f32 dt)
{
    (void)dt;
    if (AiGroup_Leave(VarAt<void*>(vars, 0x38)) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt<f32>(vars, 0x4c), VarAt<f32>(vars, 0x48));
        if (AiGroup_UpdateFollow(VarAt<void*>(vars, 0x38)) == 1)
            VarAt<u16>(vars, 0x64) = 3;
        memcpy(vars, saved, sizeof saved);
    }
}
RE_HOOK(0x004ABE94, Trooper_UpdateFollowLeader);

// 0x004AAA7E: sends message 0xc (reset) to every object in list 30 (the troopers)
void __cdecl Trooper_RespawnAll() { msg_SendToList(g_ObjLists[30], 0xc, nullptr); }
RE_HOOK(0x004AAA7E, Trooper_RespawnAll);
