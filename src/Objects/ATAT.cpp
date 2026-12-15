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

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// Parameter block of message 10 sent to a freshly fired walker shell (only the used fields are set).
struct WalkerShotInit {
    u16 field_00;     // 0
    u16 leader;       // group leader's object id
    u8  pad_04[8];
    f32 field_0c;     // 5.0
    f32 field_10;     // 10.0 (ATAT) or a difficulty scaled value (ATPT)
};

// 0x0048F280: AI gun callback. which 0 = the first barrel (locator "a", also re-arms the aim), else "b".
// Fires weapon type 5 when the aim allows it. Always returns 0.
s32 __cdecl Atat_AimGun(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {3.0f, 3.0f, 3.0f};
    void* vars = obj->mem;
    ObjFrame gun;
    if (which == 0) {
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a"), 0, &gun, nullptr, 0);
        Ai_SetGunTarget(VarAt<void*>(vars, 0x38), 1.0f / 15.0f, 0);
    } else {
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("b"), 0, &gun, nullptr, 0);
    }
    if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 0, nullptr) == 1) {
        WalkerShotInit init;
        init.field_00 = 0;
        init.leader = AiGroup_GetLeader(VarAt<void*>(vars, 0x38));
        init.field_0c = 5.0f;
        init.field_10 = 10.0f;
        u16 shot = Ai_FireWeapon(VarAt<void*>(vars, 0x38), 5, &gun, kSpread, 1, 10.0f, -1.0f);
        msg_SendToList(shot, 10, &init);
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 20.0f, 0.4f, 0xd, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x0048F280, Atat_AimGun);

// 0x0048F9F4: starts the engine loop once (+0x93 = running, emitter at +0x94)
void __cdecl Atat_StartLoopSfx_49(void* vars)
{
    if (VarAt<u8>(vars, 0x93) == 0) {
        VarAt<u8>(vars, 0x93) = 1;
        Obj_StartLoopSfx(vars, 0x94, 9.0f, 0.1f, 7, 0x49, 0x6e, 0x28);
    }
}
RE_HOOK(0x0048F9F4, Atat_StartLoopSfx_49);

// 0x0048F39B: formation following; the walker's frame is taken from model locator "a" while the group code runs.
// Returns 1 when the group code moved it.
u8 __cdecl Atat_UpdateFollowLeader(void* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(VarAt<void*>(vars, 0x38)) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a"), 0, static_cast<ObjFrame*>(vars), nullptr, 0);
        if (AiGroup_UpdateFollow(VarAt<void*>(vars, 0x38)) == 1)
            followed = 1;
        memcpy(vars, saved, sizeof saved);
    }
    return followed;
}
RE_HOOK(0x0048F39B, Atat_UpdateFollowLeader);

// 0x0048F110: walk cycle clock (phase +0xf0, length +0x84, wrap value +0x80, event cursor s8 +0xe7, next event time
// +0xf4). Only runs while +0x6f == 0. Events alternate the two footstep sounds (tables at 0x5FC6C8 / 0x5FC6F0:
// times .139 .202 .378 .447 .632 .712 .881 .954 then 2.0, actions 0 1 0 1 0 1 0 1).
void __cdecl Atat_AdvanceAnim(void* vars, f32 dt, u8 hold)
{
    if (VarAt<u8>(vars, 0x6f) == 0)
        Obj_AdvanceAnim<s8>(vars, dt, hold, 0xf0, 0x84, 0x80, 0xe7, 0xf4, reinterpret_cast<const f32*>(0x005FC6C8),
                            reinterpret_cast<const s8*>(0x005FC6F0), Atat_PlaySfx_8, Atat_PlaySfx_9);
}
RE_HOOK(0x0048F110, Atat_AdvanceAnim);

// 0x0048FBB0: creates the two smoke/steam attachments "sb" and "sh" on the walker (object ids at +0xe0 / +0xe2),
// offset below the hull by 20 and 5 times the scale at +0x54
void __cdecl Atat_AttachEffects(void* vars, GameObj* obj)
{
    HalVec3 offset = {0.0f, 0.0f, 0.0f};
    offset.y = -20.0f * VarAt<f32>(vars, 0x54);
    VarAt<u16>(vars, 0xe0) = Attach_CreateAtLocator(obj->id, const_cast<char*>("sb"), &offset);
    offset.y = -5.0f * VarAt<f32>(vars, 0x54);
    VarAt<u16>(vars, 0xe2) = Attach_CreateAtLocator(obj->id, const_cast<char*>("sh"), &offset);
}
RE_HOOK(0x0048FBB0, Atat_AttachEffects);

// 0x0048FC2B: deletes the attachments: mode < 2 the first, mode != 1 the second
void __cdecl Atat_DetachEffects(void* vars, s32 mode)
{
    if (mode < 2 && VarAt<u16>(vars, 0xe0) != 0xffff) {
        Obj_Delete(VarAt<u16>(vars, 0xe0));
        VarAt<u16>(vars, 0xe0) = 0xffff;
    }
    if (mode != 1 && VarAt<u16>(vars, 0xe2) != 0xffff) {
        Obj_Delete(VarAt<u16>(vars, 0xe2));
        VarAt<u16>(vars, 0xe2) = 0xffff;
    }
}
RE_HOOK(0x0048FC2B, Atat_DetachEffects);

static const char kAtatFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";

// 0x0048FA3E: switches to the next clip (index +0x6f is set to 1): frees the old animation, rescales the clip length
// factors (+0x84, +0x88), saves the AI state and rebuilds the animation object from the clip table at +0x70.
void __cdecl Atat_SwitchAnim(void* vars)
{
    asys_DisableTrack(VarAt<s32>(vars, 0x7c));
    asys_Free(VarAt<s32>(vars, 0x78));
    VarAt<u8>(vars, 0x6f) = 1;
    VarAt<f32>(vars, 0x84) = 1.0f / (VarAt<f32>(vars, 0x84) * VarAt<f32>(vars, 0x88));
    VarAt<f32>(vars, 0x88) = 0.10122f / VarAt<f32>(vars, 0x54);
    Atat_PlaySfx_60(static_cast<HalVec3*>(vars));
    VarAt<u8>(vars, 0x6d) = 0;
    Ai_SaveState(VarAt<void*>(vars, 0x38), VarAt<void*>(vars, 0x34));
    VarAt<f32>(vars, 0x84) = 1.0f / (VarAt<f32>(vars, 0x84) * VarAt<f32>(vars, 0x88));
    VarAt<s32>(vars, 0x78) = asys_Create(VarAt<void*>(VarAt<u8*>(vars, 0x30), 0x18),
                                         VarAt<void*>(vars, 0x70 + VarAt<u8>(vars, 0x6f) * 4));
    if (VarAt<s32>(vars, 0x78) == 0)
        Assert_Fail("atat->AnimationObjectHandle != 0", kAtatFile, 0x2e4);
    VarAt<s32>(vars, 0x7c) = asys_EnableTrack(VarAt<s32>(vars, 0x78), 0);
    if (VarAt<s32>(vars, 0x7c) == 0)
        Assert_Fail("atat->AnimationHandle != 0", kAtatFile, 0x2e6);
    asys_SetLength(VarAt<s32>(vars, 0x78), VarAt<f32>(vars, 0x84));
    Atat_AdvanceAnim(vars, 10.0f, 1);
    VarAt<u8>(vars, 0x90) = 0;
}
RE_HOOK(0x0048FA3E, Atat_SwitchAnim);

// ---- round 4 ---------------------------------------------------------------------------------------------------

// 0x0048EE89: AI reset callback. Ai_SetMode (actor +0xa0) runs before the state test. A live walker whose actor flag
// 0x80000000 (+0x4c) is clear is fully set up: state +0xe6 = 0, turn rate +0xf8 = actor +0xb8[difficulty] * 3 (asserted
// > 0), wander, gun (callback Atat_AimGun) and the AI's +0x14c value (actor +0xd8). A live walker with the flag keeps
// state 3 (no AI), a dead one state 4.
void __cdecl Atat_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    s32 health = Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(VarAt<u8*>(vars, 0x34) + 0x6c),
                               VarAt<void*>(vars, 0x34));
    Ai_SetMode(VarAt<void*>(vars, 0x38), *(s32*)(VarAt<u8*>(vars, 0x34) + 0xa0));
    if (health > 0 && (*(u32*)(VarAt<u8*>(vars, 0x34) + 0x4c) & 0x80000000) == 0) {
        u8* actor = VarAt<u8*>(vars, 0x34);
        VarAt<u8>(vars, 0xe6) = 0;
        VarAt<u32>(vars, 0xf8) = *(u32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xb8);
        VarAt<f32>(vars, 0xf8) = VarAt<f32>(vars, 0xf8) * 3.0f;
        if (VarAt<f32>(vars, 0xf8) <= 0.0f)
            Assert_Fail("atat->TrackingSpeed > 0.0f", kAtatFile, 0x126);
        Ai_InitWander(VarAt<void*>(vars, 0x38), *(u32*)(actor + g_Difficulty * 4 + 0xb0),
                      *(u32*)(actor + g_Difficulty * 4 + 0xb4), *(u32*)(actor + g_Difficulty * 4 + 0xbc),
                      *(u32*)(actor + g_Difficulty * 4 + 0xc0));
        Ai_SetupGun(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0xc4), *(s32*)(actor + 0xc8), *(s32*)(actor + 0xcc),
                    *(s32*)(actor + 0xd0), reinterpret_cast<void*>(Atat_AimGun), 0, 10.0f, 15.0f, 0);
        Ai_SetVar14c(VarAt<void*>(vars, 0x38), *(u32*)(actor + 0xd8));
    } else if (health > 0) {
        VarAt<u8>(vars, 0xe6) = 3;
    } else {
        VarAt<u8>(vars, 0xe6) = 4;
    }
}
RE_HOOK(0x0048EE89, Atat_OnAiReset);

// 0x0048F41E: per-frame turning, like Atst_UpdateMove but with its own limits: +0x58 yaw clamped to +-22, +0x5c pitch
// to +-30 (formation branch only), turn rate +0xf8 (degrees per second, no extra factor). The walking loop sound runs
// while the remaining angle is above 5 degrees. The formation branch steers toward the leader (10 units) and aims at a
// body relative point scaled with the model scale (+0x54).
void __cdecl Atat_UpdateMove(void* vars, f32 dt)
{
    static HalVec3* const kForward = reinterpret_cast<HalVec3*>(0x005FC6A8);   // (0, 0, 1)
    if (AiGroup_Leave(VarAt<void*>(vars, 0x38)) == 1 && AiGroup_UpdateFormation(VarAt<void*>(vars, 0x38)) == 1) {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(VarAt<void*>(vars, 0x38), leaderBuf);
        HalVec3 steer;
        AiMove_SteerToward(vars, leader, 10.0f, &steer.x);
        HalMatrix m, inv;
        Frame_ToMatrix(&m, static_cast<ObjFrame*>(vars), 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local, dir, cur;
        hal_MtxTransformPoint(&inv, &steer, &local);
        local.x = -0.851764976978302f * VarAt<f32>(vars, 0x54) + local.x;
        local.y = 55.25859832763672f * VarAt<f32>(vars, 0x54) + local.y;
        local.z = -33.59379959106445f * VarAt<f32>(vars, 0x54) + local.z;
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, VarAt<f32>(vars, 0x5c));
        hal_MtxRotateY(&m, VarAt<f32>(vars, 0x58));
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Atat_StopLoopSfx(vars);
            return;
        }
        if (!(angle <= 5.0f))
            Atat_StartLoopSfx_49(vars);
        else
            Atat_StopLoopSfx(vars);
        if (VarAt<f32>(vars, 0xf8) * dt < angle)
            angle = VarAt<f32>(vars, 0xf8) * dt;
        HalVec3 axis;
        hal_VecCross(&axis, &cur, &dir);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Atat_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        VarAt<f32>(vars, 0x58) = angle;
        VarAt<f32>(vars, 0x5c) = Atat_SignedAnglePitch(kForward, &axis);
        if (!(VarAt<f32>(vars, 0x58) <= 22.0f))
            VarAt<f32>(vars, 0x58) = 22.0f;
        else if (VarAt<f32>(vars, 0x58) < -22.0f)
            VarAt<f32>(vars, 0x58) = -22.0f;
        if (!(VarAt<f32>(vars, 0x5c) <= 30.0f))
            VarAt<f32>(vars, 0x5c) = 30.0f;
        else if (VarAt<f32>(vars, 0x5c) < -30.0f)
            VarAt<f32>(vars, 0x5c) = -30.0f;
    } else {
        HalMatrix m;
        hal_MtxSetRotX(&m, VarAt<f32>(vars, 0x5c));
        hal_MtxRotateY(&m, VarAt<f32>(vars, 0x58));
        HalVec3 cur, axis, dir;
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(kForward, &cur)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Atat_StopLoopSfx(vars);
            return;
        }
        if (!(angle <= 5.0f))
            Atat_StartLoopSfx_49(vars);
        else
            Atat_StopLoopSfx(vars);
        if (VarAt<f32>(vars, 0xf8) * dt < angle)
            angle = VarAt<f32>(vars, 0xf8) * dt;
        hal_VecCross(&axis, &cur, kForward);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Atat_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        VarAt<f32>(vars, 0x58) = angle;
        VarAt<f32>(vars, 0x5c) = Atat_SignedAnglePitch(kForward, &axis);
    }
}
RE_HOOK(0x0048F41E, Atat_UpdateMove);
