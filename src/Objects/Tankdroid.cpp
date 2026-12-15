// Object type TankDroid (original src/Objects/Tankdroid.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004AD4BB: one-shot positional sound 0x21
void __cdecl TankDroid_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004AD4BB, TankDroid_PlaySfx_21);

// 0x004AD4E3: one-shot positional sound 0x2a
void __cdecl TankDroid_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x004AD4E3, TankDroid_PlaySfx_2a);

// 0x004ADD33: signed XZ angle
f32 __cdecl TankDroid_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004ADD33, TankDroid_SignedAngleXZ);

// 0x004ADDD8: signed pitch angle
f32 __cdecl TankDroid_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004ADDD8, TankDroid_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004AD7AE: target selection (actor modes +0xa8 / +0xac); a hit sets the attack flag (+0xf3)
void __cdecl TankDroid_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt<u8*>(vars, 0x34);
    if (Ai_SelectTarget(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0xa8), *(s32*)(actor + 0xac), dt) != 0)
        VarAt<u8>(vars, 0xf3) = 1;
}
RE_HOOK(0x004AD7AE, TankDroid_SelectTarget);

// 0x004ADE82: hit flash timer (+0xf8) and its ramp (+0xfc)
void __cdecl TankDroid_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt<f32>(vars, 0xf8), &VarAt<f32>(vars, 0xfc), dt);
}
RE_HOOK(0x004ADE82, TankDroid_UpdateTimers);

// 0x004AD7FE: formation following (pitch +0x58, yaw +0x54). While following, the cannon is updated every frame and a
// second gun once a target is inside 80 units (range value taken from the actor, indexed by difficulty).
void __cdecl TankDroid_UpdateFollowLeader(void* vars, f32 dt)
{
    void* ai = VarAt<void*>(vars, 0x38);
    if (AiGroup_Leave(ai) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt<f32>(vars, 0x58), VarAt<f32>(vars, 0x54));
        if (AiGroup_UpdateFollow(VarAt<void*>(vars, 0x38)) == 1) {
            Ai_UpdateGun(VarAt<void*>(vars, 0x38), dt, 0, 0);
            f32 range = *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xd4);
            if (AiGroup_UpdateRange(VarAt<void*>(vars, 0x38), 80.0f, range) == 1)
                Ai_UpdateGun(VarAt<void*>(vars, 0x38), dt, 0, 1);
        }
        memcpy(vars, saved, sizeof saved);
    }
}
RE_HOOK(0x004AD7FE, TankDroid_UpdateFollowLeader);

// 0x004AD535: tread loop (+0xf1 = running, emitter at +0xac)
void __cdecl TankDroid_StartLoopSfx_3b(void* vars)
{
    VarAt<u8>(vars, 0xf1) = 1;
    Obj_StartLoopSfx(vars, 0xac, 12.0f, 0.5f, 0xf, 0x3b, 0x78, 0);
}
RE_HOOK(0x004AD535, TankDroid_StartLoopSfx_3b);

// 0x004ADE3B: second loop (+0xf0 = running, emitter at +0x68)
void __cdecl TankDroid_StartLoopSfx_4a(void* vars)
{
    if (VarAt<u8>(vars, 0xf0) == 0) {
        VarAt<u8>(vars, 0xf0) = 1;
        Obj_StartLoopSfx(vars, 0x68, 8.0f, 0.1f, 7, 0x4a, 0x6e, 0x28);
    }
}
RE_HOOK(0x004ADE3B, TankDroid_StartLoopSfx_4a);

// 0x004AD50B / 0x004AD570: stop the two loops (flag +0xf0 / emitter +0x68, flag +0xf1 / emitter +0xac)
void __cdecl TankDroid_StopLoopSfx_A(void* vars) { Obj_StopLoopSfx(vars, 0xf0, 0x68); }
RE_HOOK(0x004AD50B, TankDroid_StopLoopSfx_A);
void __cdecl TankDroid_StopLoopSfx_B(void* vars) { Obj_StopLoopSfx(vars, 0xf1, 0xac); }
RE_HOOK(0x004AD570, TankDroid_StopLoopSfx_B);

// 0x004AD59D / 0x004AD797: AI gun callbacks, forward to TankDroid_AimGun with gun index 0 / 1
s32 __cdecl TankDroid_AimGun(GameObj* obj, s32 which);
s32 __cdecl TankDroid_AimGunCallback0(GameObj* a, s32 b) { (void)b; return TankDroid_AimGun(a, 0); }
RE_HOOK(0x004AD59D, TankDroid_AimGunCallback0);
s32 __cdecl TankDroid_AimGunCallback1(GameObj* a, s32 b) { (void)b; return TankDroid_AimGun(a, 1); }
RE_HOOK(0x004AD797, TankDroid_AimGunCallback1);

// 0x004AD304: AI reset. The walk turn rate (+0xf4) comes from the actor by difficulty and must be positive.
void __cdecl TankDroid_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    u8* actor = VarAt<u8*>(vars, 0x34);
    VarAt<u8>(vars, 0xf3) = 0;
    VarAt<f32>(vars, 0xf8) = 1.0f;
    VarAt<f32>(vars, 0xfc) = 0.0f;
    VarAt<f32>(vars, 0xf4) = *(f32*)(actor + g_Difficulty * 4 + 0xb8);
    if (VarAt<f32>(vars, 0xf4) <= 0.0f)
        Assert_Fail("tdroid->TrackingSpeed > 0.0f", "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c", 0xa3);
    Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(VarAt<u8*>(vars, 0x34) + 0x6c), VarAt<void*>(vars, 0x34));
    Ai_InitWander(VarAt<void*>(vars, 0x38), *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xb0),
                  *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xb4),
                  *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xbc),
                  *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xc0));
    Ai_SetupGun(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0xc4), *(s32*)(actor + 0xc8), *(s32*)(actor + 0xcc),
                *(s32*)(actor + 0xd0), reinterpret_cast<void*>(TankDroid_AimGunCallback0), 0, 10.0f, 15.0f, 0);
    Ai_SetupGun(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0xc4), *(s32*)(actor + 0xc8), *(s32*)(actor + 0xcc),
                *(s32*)(actor + 0xd0), reinterpret_cast<void*>(TankDroid_AimGunCallback1), 1, 10.0f, 15.0f, 0);
    Ai_SetMode(VarAt<AiRec*>(vars, 0x38), *(s16*)(VarAt<u8*>(vars, 0x34) + 0xa0));
}
RE_HOOK(0x004AD304, TankDroid_OnAiReset);

// 0x004AD5B4: AI gun callback (`which` 0 = cannon from locator "a", else machine gun from "b").
// The cannon shot gets a message (type 2) whose value (+0x18) is (10 + actor range) / 4, capped at 50, and it resets the
// fire timer +0xf8. The machine gun first turns toward the leader when the actor allows it.
s32 __cdecl TankDroid_AimGun(GameObj* obj, s32 which)
{
    void* vars = obj->mem;
    static const f32 kCannonSpread[3] = {1.0f, 1.0f, 1.5f};
    static const f32 kGunSpread[3] = {0.5f, 0.5f, 0.9f};
    ObjFrame gun;
    f32 delay;
    if (which == 0) {
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a"), 0, &gun, nullptr, 0);
        if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 0, &delay) == 1) {
            ShotInit init;
            memset(&init, 0, sizeof init);
            init.value = (10.0f + *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xc0)) * 0.25f;
            init.flag = 0;
            if (!(init.value <= 50.0f))
                init.value = 50.0f;
            init.type = 2;
            VarAt<f32>(vars, 0xf8) = 0.0f;
            u16 shot = Ai_FireWeapon(VarAt<void*>(vars, 0x38), 2, &gun, kCannonSpread, 1, 10.0f, delay);
            msg_SendToList(shot, 10, &init);
            Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 10.0f, 0.3f, 0xd, 0x7d, 0x28);
        }
    } else {
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("b"), 0, &gun, nullptr, 0);
        f32 rate = *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xd4);
        if (rate != 0.0f)
            Ai_TurnToLeader(VarAt<void*>(vars, 0x38), &gun, 10.0f, rate);
        if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 1, &delay) == 1) {
            Ai_FireWeapon(VarAt<void*>(vars, 0x38), 2, &gun, kGunSpread, 1, 10.0f, delay);
            Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 10.0f, 0.1f, 0x1d, 0x78, 0x28);
        }
    }
    return 0;
}
RE_HOOK(0x004AD5B4, TankDroid_AimGun);

// 0x004AD8FD: per-frame turning toward the leader / back to straight (see Atst_UpdateMove; yaw +0x54, pitch +0x58, turn
// rate +0xf4, drop +0x5c). The formation branch also limits the pitch to -10..35 degrees.
void __cdecl TankDroid_UpdateMove(void* vars, f32 dt)
{
    Obj_SteerBody(vars, dt, 0x54, 0x58, 0xf4, 0x5c, -10.0f, 35.0f, false, 0.0f, TankDroid_StartLoopSfx_4a,
                  TankDroid_StopLoopSfx_A, TankDroid_SignedAngleXZ, TankDroid_SignedAnglePitch);
}
RE_HOOK(0x004AD8FD, TankDroid_UpdateMove);
