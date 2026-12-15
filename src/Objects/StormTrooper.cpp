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

static const char kTrooperFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\StormTrooper.c";

// 0x004ABD12: AI gun callback. The shot leaves from the object frame lowered by 2.4 * scale (+0x44), after turning toward
// the leader (45 degrees per second).
s32 __cdecl Trooper_GunCallback(GameObj* obj)
{
    static const f32 kSpread[3] = {0.5f, 0.5f, 0.5f};
    void* vars = obj->mem;
    u8 frameBuf[0x30];   // the original copies 12 dwords of the object body
    memcpy(frameBuf, vars, sizeof frameBuf);
    ObjFrame* gun = reinterpret_cast<ObjFrame*>(frameBuf);
    gun->pos.y = gun->pos.y - 2.4f * VarAt<f32>(vars, 0x44);
    Ai_TurnToLeader(VarAt<void*>(vars, 0x38), gun, 10.0f, 45.0f);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), gun, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt<void*>(vars, 0x38), 6, gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 12.0f, 0.8f, 0x1d, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004ABD12, Trooper_GunCallback);

// 0x004ABB89: AI reset. Move speed (+0x58) comes from the actor; the single gun is only set up while +0x60 is 0.
void __cdecl Trooper_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt<u16>(vars, 0x64) = 0;
    VarAt<u32>(vars, 0x58) = *(u32*)(VarAt<u8*>(vars, 0x34) + 0x90);
    if (VarAt<f32>(vars, 0x58) <= 0.0f)
        Assert_Fail("trooper->MoveSpeed > 0.0f", kTrooperFile, 0x9a);
    VarAt<f32>(vars, 0x5c) = 10.0f;
    Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(VarAt<u8*>(vars, 0x34) + 0x6c), VarAt<void*>(vars, 0x34));
    Ai_SetMode(VarAt<AiRec*>(vars, 0x38), *(s16*)(VarAt<u8*>(vars, 0x34) + 0xa0));
    if (VarAt<s16>(vars, 0x60) == 0) {
        u8* a = VarAt<u8*>(vars, 0x34);
        Ai_InitWander(VarAt<void*>(vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0xac), *(f32*)(a + g_Difficulty * 4 + 0xb0),
                      *(f32*)(a + g_Difficulty * 4 + 0xb4), *(f32*)(a + g_Difficulty * 4 + 0xb8));
        Ai_SetupGun(VarAt<void*>(vars, 0x38), 0x3f800000, 0, 0x3f800000, 0, reinterpret_cast<void*>(Trooper_GunCallback), 0,
                    10.0f, 15.0f, 0);
    }
}
RE_HOOK(0x004ABB89, Trooper_OnAiReset);

// 0x004ABF58: turning like the walkers, without sounds, drop or clamps (yaw +0x48, pitch +0x4c, rate +0x5c)
void __cdecl Trooper_UpdateMove(void* vars, f32 dt)
{
    Obj_SteerBody(vars, dt, 0x48, 0x4c, 0x5c, ~0u, -1e30f, 1e30f, false, 0.0f, nullptr, nullptr, Trooper_SignedAngleXZ,
                  Trooper_SignedAnglePitch);
}
RE_HOOK(0x004ABF58, Trooper_UpdateMove);

// 0x004AC3EB: swaps in the running ("gt_strun") or stand-and-shoot ("gt_stsht", arg 0) model
void __cdecl Trooper_SwapModel(void* vars, s32 arg2)
{
    Model_FreeInst(VarAt<ModelInst*>(vars, 0x30));
    const char* name = arg2 == 0 ? "gt_stsht" : "gt_strun";
    VarAt<ModelInst*>(vars, 0x30) = Model_CreateInst(name);
    if (VarAt<ModelInst*>(vars, 0x30) == nullptr)
        Assert_Fail("trooper->inst", kTrooperFile, 0x1ab);
    Obj_Get(VarAt<u16>(VarAt<u8*>(vars, 0x38), 0x198))->inst = VarAt<ModelInst*>(vars, 0x30);
    Frame_ToMatrix(reinterpret_cast<HalMatrix*>(VarAt<u8*>(vars, 0x30) + 0x28), static_cast<ObjFrame*>(vars), VarAt<f32>(vars, 0x44));
}
RE_HOOK(0x004AC3EB, Trooper_SwapModel);

// 0x004ABE16: the trooper keeps its gun armed while the leader's target is in the player's range: (re)arms gun 0 with
// the fixed timings (1.0, 0, 1.0, 0) and fires through Trooper_GunCallback.
void __cdecl Trooper_UpdateFollowGun(void* vars, f32 dt)
{
    if (Ai_HasTarget(VarAt<void*>(vars, 0x38)) == 1 && Ai_TargetInPlayerRange(VarAt<void*>(vars, 0x38)) == 1) {
        Ai_SetupGun(VarAt<void*>(vars, 0x38), 0x3f800000, 0, 0x3f800000, 0, reinterpret_cast<void*>(Trooper_GunCallback), 0, 10.0f,
                    15.0f, 0);
        Ai_UpdateGun(VarAt<void*>(vars, 0x38), dt, 0, 0);
    }
}
RE_HOOK(0x004ABE16, Trooper_UpdateFollowGun);
