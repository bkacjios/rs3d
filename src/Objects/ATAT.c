// Object type Atat (original src/Objects/ATAT.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"
#ifndef g_CurrentLevel
#define g_CurrentLevel RE_GLOBAL(0x00704264, u32)
#endif

// 0x0048F043: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl Atat_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x78, 0x50);
}
RE_HOOK(0x0048F043, Atat_PlaySfx_2a);

// 0x0048F06B: one-shot positional sound 0x61
__attribute__((noinline)) void __cdecl Atat_PlaySfx_61_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x61, 0x7F, 0x7F);
}
RE_HOOK(0x0048F06B, Atat_PlaySfx_61_A);

// 0x0048F093: one-shot positional sound 0x61
__attribute__((noinline)) void __cdecl Atat_PlaySfx_61_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x61, 0x7F, 0x7F);
}
RE_HOOK(0x0048F093, Atat_PlaySfx_61_B);

// 0x0048F0BB: one-shot positional sound 0x77
__attribute__((noinline)) void __cdecl Atat_PlaySfx_77(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x77, 0x7D, 0x7D);
}
RE_HOOK(0x0048F0BB, Atat_PlaySfx_77);

// 0x0048F0E3: stops the looping sound emitter
__attribute__((noinline)) void __cdecl Atat_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0x93, 0x94);
}
RE_HOOK(0x0048F0E3, Atat_StopLoopSfx);

// 0x0048F230: one-shot positional sound 8
__attribute__((noinline)) void __cdecl Atat_PlaySfx_8(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 8, 0x7F, 0x5A);
}
RE_HOOK(0x0048F230, Atat_PlaySfx_8);

// 0x0048F258: one-shot positional sound 9
__attribute__((noinline)) void __cdecl Atat_PlaySfx_9(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 15.0f, 0.6f, 9, 0x78, 0x28);
}
RE_HOOK(0x0048F258, Atat_PlaySfx_9);

// 0x0048F8EC: signed XZ angle
__attribute__((noinline)) f32 __cdecl Atat_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x0048F8EC, Atat_SignedAngleXZ);

// 0x0048F991: signed pitch angle
__attribute__((noinline)) f32 __cdecl Atat_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x0048F991, Atat_SignedAnglePitch);

// 0x0048FB88: one-shot positional sound 0x60
__attribute__((noinline)) void __cdecl Atat_PlaySfx_60(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x60, 0x7F, 0x7F);
}
RE_HOOK(0x0048FB88, Atat_PlaySfx_60);

// 0x004903D0: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Atat_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004903D0, Atat_PlaySfx_21);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// Parameter block of message 10 sent to a freshly fired walker shell (only the used fields are set).
typedef struct WalkerShotInit WalkerShotInit;
struct WalkerShotInit {
    u16 field_00;     // 0
    u16 leader;       // group leader's object id
    u8  pad_04[8];
    f32 field_0c;     // 5.0
    f32 field_10;     // 10.0 (ATAT) or a difficulty scaled value (ATPT)
};

// 0x0048F280: AI gun callback. which 0 = the first barrel (locator "a", also re-arms the aim), else "b".
// Fires weapon type 5 when the aim allows it. Always returns 0.
__attribute__((noinline)) s32 __cdecl Atat_AimGun(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {3.0f, 3.0f, 3.0f};
    void* vars = obj->mem;
    ObjFrame gun;
    if (which == 0) {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a")), 0, &gun, NULL, 0);
        Ai_SetGunTarget(VarAt(void*, vars, 0x38), 1.0f / 15.0f, 0);
    } else {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("b")), 0, &gun, NULL, 0);
    }
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 0, NULL) == 1) {
        WalkerShotInit init;
        init.field_00 = 0;
        init.leader = AiGroup_GetLeader(VarAt(void*, vars, 0x38));
        init.field_0c = 5.0f;
        init.field_10 = 10.0f;
        u16 shot = Ai_FireWeapon(VarAt(void*, vars, 0x38), 5, &gun, kSpread, 1, 10.0f, -1.0f);
        msg_SendToList(shot, 10, &init);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 20.0f, 0.4f, 0xd, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x0048F280, Atat_AimGun);

// 0x0048F9F4: starts the engine loop once (+0x93 = running, emitter at +0x94)
__attribute__((noinline)) void __cdecl Atat_StartLoopSfx_49(void* vars)
{
    if (VarAt(u8, vars, 0x93) == 0) {
        VarAt(u8, vars, 0x93) = 1;
        Obj_StartLoopSfx(vars, 0x94, 9.0f, 0.1f, 7, 0x49, 0x6e, 0x28);
    }
}
RE_HOOK(0x0048F9F4, Atat_StartLoopSfx_49);

// 0x0048F39B: formation following; the walker's frame is taken from model locator "a" while the group code runs.
// Returns 1 when the group code moved it.
__attribute__((noinline)) u8 __cdecl Atat_UpdateFollowLeader(void* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a")), 0, ((ObjFrame*)(vars)), NULL, 0);
        if (AiGroup_UpdateFollow(VarAt(void*, vars, 0x38)) == 1)
            followed = 1;
        memcpy(vars, saved, sizeof saved);
    }
    return followed;
}
RE_HOOK(0x0048F39B, Atat_UpdateFollowLeader);

// 0x0048F110: walk cycle clock (phase +0xf0, length +0x84, wrap value +0x80, event cursor s8 +0xe7, next event time
// +0xf4). Only runs while +0x6f == 0. Events alternate the two footstep sounds (tables at 0x5FC6C8 / 0x5FC6F0:
// times .139 .202 .378 .447 .632 .712 .881 .954 then 2.0, actions 0 1 0 1 0 1 0 1).
__attribute__((noinline)) void __cdecl Atat_AdvanceAnim(void* vars, f32 dt, u8 hold)
{
    if (VarAt(u8, vars, 0x6f) == 0)
        Obj_AdvanceAnim(s8, vars, dt, hold, 0xf0, 0x84, 0x80, 0xe7, 0xf4, ((const f32*)(RE_ADDR(0x005FC6C8))),
                            ((const s8*)(RE_ADDR(0x005FC6F0))), Atat_PlaySfx_8, Atat_PlaySfx_9);
}
RE_HOOK(0x0048F110, Atat_AdvanceAnim);

// 0x0048FBB0: creates the two smoke/steam attachments "sb" and "sh" on the walker (object ids at +0xe0 / +0xe2),
// offset below the hull by 20 and 5 times the scale at +0x54
__attribute__((noinline)) void __cdecl Atat_AttachEffects(void* vars, GameObj* obj)
{
    HalVec3 offset = {0.0f, 0.0f, 0.0f};
    offset.y = -20.0f * VarAt(f32, vars, 0x54);
    VarAt(u16, vars, 0xe0) = Attach_CreateAtLocator(obj->id, ((char*)("sb")), &offset);
    offset.y = -5.0f * VarAt(f32, vars, 0x54);
    VarAt(u16, vars, 0xe2) = Attach_CreateAtLocator(obj->id, ((char*)("sh")), &offset);
}
RE_HOOK(0x0048FBB0, Atat_AttachEffects);

// 0x0048FC2B: deletes the attachments: mode < 2 the first, mode != 1 the second
__attribute__((noinline)) void __cdecl Atat_DetachEffects(void* vars, s32 mode)
{
    if (mode < 2 && VarAt(u16, vars, 0xe0) != 0xffff) {
        Obj_Delete(VarAt(u16, vars, 0xe0));
        VarAt(u16, vars, 0xe0) = 0xffff;
    }
    if (mode != 1 && VarAt(u16, vars, 0xe2) != 0xffff) {
        Obj_Delete(VarAt(u16, vars, 0xe2));
        VarAt(u16, vars, 0xe2) = 0xffff;
    }
}
RE_HOOK(0x0048FC2B, Atat_DetachEffects);

static const char kAtatFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";

// 0x0048FA3E: switches to the next clip (index +0x6f is set to 1): frees the old animation, rescales the clip length
// factors (+0x84, +0x88), saves the AI state and rebuilds the animation object from the clip table at +0x70.
__attribute__((noinline)) void __cdecl Atat_SwitchAnim(void* vars)
{
    asys_DisableTrack(VarAt(s32, vars, 0x7c));
    asys_Free(VarAt(s32, vars, 0x78));
    VarAt(u8, vars, 0x6f) = 1;
    VarAt(f32, vars, 0x84) = 1.0f / (VarAt(f32, vars, 0x84) * VarAt(f32, vars, 0x88));
    VarAt(f32, vars, 0x88) = 0.101220004f / VarAt(f32, vars, 0x54);
    Atat_PlaySfx_60(((HalVec3*)(vars)));
    VarAt(u8, vars, 0x6d) = 0;
    Ai_SaveState(VarAt(void*, vars, 0x38), VarAt(void*, vars, 0x34));
    VarAt(f32, vars, 0x84) = 1.0f / (VarAt(f32, vars, 0x84) * VarAt(f32, vars, 0x88));
    VarAt(s32, vars, 0x78) = asys_Create(VarAt(void*, VarAt(u8*, vars, 0x30), 0x18),
                                         VarAt(void*, vars, 0x70 + VarAt(u8, vars, 0x6f) * 4));
    if (VarAt(s32, vars, 0x78) == 0)
        Assert_Fail("atat->AnimationObjectHandle != 0", kAtatFile, 0x2e4);
    VarAt(s32, vars, 0x7c) = asys_EnableTrack(VarAt(s32, vars, 0x78), 0);
    if (VarAt(s32, vars, 0x7c) == 0)
        Assert_Fail("atat->AnimationHandle != 0", kAtatFile, 0x2e6);
    asys_SetLength(VarAt(s32, vars, 0x78), VarAt(f32, vars, 0x84));
    Atat_AdvanceAnim(vars, 10.0f, 1);
    VarAt(u8, vars, 0x90) = 0;
}
RE_HOOK(0x0048FA3E, Atat_SwitchAnim);

// ---- round 4 ---------------------------------------------------------------------------------------------------

// 0x0048EE89: AI reset callback. Ai_SetMode (actor +0xa0) runs before the state test. A live walker whose actor flag
// 0x80000000 (+0x4c) is clear is fully set up: state +0xe6 = 0, turn rate +0xf8 = actor +0xb8[difficulty] * 3 (asserted
// > 0), wander, gun (callback Atat_AimGun) and the AI's +0x14c value (actor +0xd8). A live walker with the flag keeps
// state 3 (no AI), a dead one state 4.
__attribute__((noinline)) void __cdecl Atat_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    s32 health = Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)),
                               VarAt(void*, vars, 0x34));
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xa0));
    if (health > 0 && (*(u32*)(VarAt(u8*, vars, 0x34) + 0x4c) & 0x80000000) == 0) {
        u8* actor = VarAt(u8*, vars, 0x34);
        VarAt(u8, vars, 0xe6) = 0;
        VarAt(u32, vars, 0xf8) = *(u32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xb8);
        VarAt(f32, vars, 0xf8) = VarAt(f32, vars, 0xf8) * 3.0f;
        if (!(VarAt(f32, vars, 0xf8) > 0.0f))   // (the original asserts on NaN as well: test ah,0x41)
            Assert_Fail("atat->TrackingSpeed > 0.0f", kAtatFile, 0x126);
        Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(actor + g_Difficulty * 4 + 0xb0),
                      *(f32*)(actor + g_Difficulty * 4 + 0xb4), *(f32*)(actor + g_Difficulty * 4 + 0xbc),
                      *(f32*)(actor + g_Difficulty * 4 + 0xc0));
        Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(actor + 0xc4), *(s32*)(actor + 0xc8), *(s32*)(actor + 0xcc),
                    *(s32*)(actor + 0xd0), ((void*)(Atat_AimGun)), 0, 10.0f, 15.0f, 0);
        Ai_SetVar14c(VarAt(void*, vars, 0x38), *(u32*)(actor + 0xd8));
    } else if (health > 0) {
        VarAt(u8, vars, 0xe6) = 3;
    } else {
        VarAt(u8, vars, 0xe6) = 4;
    }
}
RE_HOOK(0x0048EE89, Atat_OnAiReset);

// 0x0048F41E: per-frame turning, like Atst_UpdateMove but with its own limits: +0x58 yaw clamped to +-22, +0x5c pitch
// to +-30 (formation branch only), turn rate +0xf8 (degrees per second, no extra factor). The walking loop sound runs
// while the remaining angle is above 5 degrees. The formation branch steers toward the leader (10 units) and aims at a
// body relative point scaled with the model scale (+0x54).
__attribute__((noinline)) void __cdecl Atat_UpdateMove(void* vars, f32 dt)
{
    static HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FC6A8)));   // (0, 0, 1)
    if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1 && AiGroup_UpdateFormation(VarAt(void*, vars, 0x38)) == 1) {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(VarAt(void*, vars, 0x38), leaderBuf);
        HalVec3 steer;
        AiMove_SteerToward(vars, leader, 10.0f, &steer.x);
        HalMatrix m, inv;
        Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local, dir, cur;
        hal_MtxTransformPoint(&inv, &steer, &local);
        local.x = -0.851764976978302f * VarAt(f32, vars, 0x54) + local.x;
        local.y = 55.25859832763672f * VarAt(f32, vars, 0x54) + local.y;
        local.z = -33.59379959106445f * VarAt(f32, vars, 0x54) + local.z;
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, VarAt(f32, vars, 0x5c));
        hal_MtxRotateY(&m, VarAt(f32, vars, 0x58));
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Atat_StopLoopSfx(vars);
            return;
        }
        if (angle > 5.0f)
            Atat_StartLoopSfx_49(vars);
        else
            Atat_StopLoopSfx(vars);
        if (!(angle <= VarAt(f32, vars, 0xf8) * dt))   // (also taken for NaN: test ah,1 / je)
            angle = VarAt(f32, vars, 0xf8) * dt;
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
        VarAt(f32, vars, 0x58) = angle;
        VarAt(f32, vars, 0x5c) = Atat_SignedAnglePitch(kForward, &axis);
        if (VarAt(f32, vars, 0x58) > 22.0f)
            VarAt(f32, vars, 0x58) = 22.0f;
        else if (!(VarAt(f32, vars, 0x58) >= -22.0f))   // (also taken for NaN)
            VarAt(f32, vars, 0x58) = -22.0f;
        if (VarAt(f32, vars, 0x5c) > 30.0f)
            VarAt(f32, vars, 0x5c) = 30.0f;
        else if (!(VarAt(f32, vars, 0x5c) >= -30.0f))   // (also taken for NaN)
            VarAt(f32, vars, 0x5c) = -30.0f;
    } else {
        HalMatrix m;
        hal_MtxSetRotX(&m, VarAt(f32, vars, 0x5c));
        hal_MtxRotateY(&m, VarAt(f32, vars, 0x58));
        HalVec3 cur, axis, dir;
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(kForward, &cur)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Atat_StopLoopSfx(vars);
            return;
        }
        if (angle > 5.0f)
            Atat_StartLoopSfx_49(vars);
        else
            Atat_StopLoopSfx(vars);
        if (!(angle <= VarAt(f32, vars, 0xf8) * dt))   // (also taken for NaN: test ah,1 / je)
            angle = VarAt(f32, vars, 0xf8) * dt;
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
        VarAt(f32, vars, 0x58) = angle;
        VarAt(f32, vars, 0x5c) = Atat_SignedAnglePitch(kForward, &axis);
    }
}
RE_HOOK(0x0048F41E, Atat_UpdateMove);

// 0x0048FCA1: foot stomp. Cycles through the four feet ("sf1".."sf4", index +0x6e): every object of list 0x11 that is
// lower than 0.05 above the foot and within (scale / 0.042175) * 0.3239 of it in the ground plane gets message 9
// (the data block is 0x1c bytes, only byte +0x18 = 9 is set).
__attribute__((noinline)) void __cdecl Atat_StompNearby(void* vars)
{
    char name[4] = {'s', 'f', ((char)(VarAt(u8, vars, 0x6e) + '1')), 0};
    ObjFrame foot;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), name, 0, &foot, NULL, 0);
    ObjListIter it;
    u8 data[0x1c] = {};
    for (u16 id = List_First(g_ObjLists[0x11], &it); id != 0xffff; id = List_Next(&it)) {
        ObjFrame* f = Obj_GetFrame(id);
        f32 dy = f->pos.y - foot.pos.y;
        if (!(dy >= 0.05f)) {                 // (a NaN height passes: test ah,1 / je)
            f32 dx = f->pos.x - foot.pos.x;
            f32 dz = f->pos.z - foot.pos.z;
            f32 radius = (VarAt(f32, vars, 0x54) / 0.04217499867081642f) * 0.3239000141620636f;
            if (radius * radius >= dz * dz + dx * dx) {
                data[0x18] = 9;
                msg_SendToList(id, 9, data);
            }
        }
    }
    VarAt(u8, vars, 0x6e) = (VarAt(u8, vars, 0x6e) + 1) & 3;
}
RE_HOOK(0x0048FCA1, Atat_StompNearby);

// 0x0048FDC1: effects of a dying walker, kind 0 = the explosion (sprite, explosion, shockwave, three flashes, 80 debris
// pieces, two shadows under the wreck), kind 1 = the head ("sh" locator): small explosion, smoke, 12 pieces, shockwave,
// shadow, and actor flag 0x40000000. (The original keeps a dead switch on the level behind an always true test.)
__attribute__((noinline)) void __cdecl Atat_SpawnEffects_A(void* vars, s32 kind)
{
    u8 flashColor[4] = {0x9c, 0x52, 0x10, 0xff};
    ObjFrame loc;
    if (kind == 0) {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("sb")), 0, &loc, NULL, 0);
        HalVec3 pos = loc.pos;
        f32 s = VarAt(f32, vars, 0x54) * 23.710729598999023f;
        Sfx_SpawnSpriteDefault(&pos, 0xffff, 10.0f * s, 30.0f * s, 0.5f);
        Explosion_Spawn(&pos, VarAt(f32, vars, 0x50) * 4.0f);
        Shockwave_Spawn(((HalVec3*)(vars)));
        Atat_PlaySfx_21(((HalVec3*)(vars)));
        s32 pieces;
        if (1) {
            pieces = 0x50;
        } else {   // dead: a switch on the level behind an always true test
            switch (g_CurrentLevel) {
            case 3: case 6: case 9: case 0xd:
                pieces = 0xf;
                goto spawnPieces;
            default:
                pieces = 0x28;
                break;
            }
        }
        Sfx_SpawnExplosionFlash(0x8002, &pos, NULL, NULL, 2.2f * s, 3.5f * s, 1.0f, 1.0f);
        Sfx_SpawnExplosionFlash(0x8003, &pos, NULL, NULL, 2.0f * s, 3.3f * s, 1.0f, 0.9f);
        Sfx_SpawnExplosionFlash(1, &pos, NULL, flashColor, 1.0f * s, 4.9f * s, 1.5f, 2.0f);
    spawnPieces:
        for (s32 i = 0; i < pieces; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x50) / 2.0f, 0xa0, 0, 0);
            p.x = p.x + pos.x;
            p.y = p.y + pos.y;
            p.z = p.z + pos.z;
            Sfx_RandomRange(&v.x, 1.5f, 3.0f);
            f32 scale = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 213.3333282470703f) + 0.30000001192092896));
            f32 life = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 25.600000381469727f) + 2.0));
            f32 spin = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 8.0f) + 15.0));
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
        Shadow_CreateObject(&loc, 38.400001525878906f * VarAt(f32, vars, 0x54), 64.0f * VarAt(f32, vars, 0x54), 0xc);
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("sh")), 0, &loc, NULL, 0);
        Shadow_CreateObject(&loc, 30.0f * VarAt(f32, vars, 0x54), 35.0f * VarAt(f32, vars, 0x54), 0xc);
    } else if (kind == 1) {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("sh")), 0, &loc, NULL, 0);
        HalVec3 pos = loc.pos;
        f32 s = VarAt(f32, vars, 0x54) * 23.710729598999023f;
        Atat_PlaySfx_21(((HalVec3*)(vars)));
        pos.y = pos.y - 0.5f;
        Explosion_Spawn(&pos, s * 3.0f);
        Sfx_SpawnExplosionFlash(2, &pos, NULL, NULL, 0.4f * s, 0.7f * s, 1.0f, 1.0f);
        Sfx_SpawnSmokeEmitter(((HalVec3*)(&loc)), 0xffff, 2.0f, 1.0f * s, 0.800000011920929f, 0.6f);
        for (s32 i = 0; i < 12; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x50) / 8.0f, 0xa0, 0, 0);
            p.x = p.x + pos.x;
            p.y = p.y + pos.y;
            p.z = p.z + pos.z;
            Sfx_RandomRange(&v.x, 1.5f, 3.0f);
            f32 scale = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 320.0f) + 0.30000001192092896));
            f32 life = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 42.66666793823242f) + 1.0));
            f32 spin = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 12.800000190734863f) + 12.0));
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
        Shockwave_Spawn(((HalVec3*)(vars)));
        Shadow_CreateObject(&loc, 30.0f * VarAt(f32, vars, 0x54), 35.0f * VarAt(f32, vars, 0x54), 0xc);
        *(u32*)(VarAt(u8*, vars, 0x34) + 0x4c) |= 0x40000000;
    }
}
RE_HOOK(0x0048FDC1, Atat_SpawnEffects_A);

// 0x004903F8: dust puffs along the foot of the walker: the face of the AI's object (locator "sb" minus half the face
// edges) is walked in three steps along edge V and, offset by edge U, again; Atpt_SpawnEffects is called on each point
// with the ground height (World_GetHeight).
__attribute__((noinline)) void __cdecl Atat_SpawnEffects_B(void* vars)
{
    ObjFrame loc;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("sb")), 0, &loc, NULL, 0);
    f32 origin[3], edgeU[3], edgeV[3];
    Sfx_GetObjectFace(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198), origin, edgeU, edgeV, 0.699999988079071f);
    origin[0] = (loc.pos.x - edgeU[0] / 2.0f) - edgeV[0] / 2.0f;
    origin[1] = (loc.pos.y - edgeU[1] / 2.0f) - edgeV[1] / 2.0f;
    origin[2] = (loc.pos.z - edgeU[2] / 2.0f) - edgeV[2] / 2.0f;
    for (s32 i = 0; i < 3; i++) {
        f32 p[3];
        p[0] = edgeV[0] / 2.0f * ((f32)(i)) + origin[0];
        p[2] = edgeV[2] / 2.0f * ((f32)(i)) + origin[2];
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Atpt_SpawnEffects(p);
        p[0] = origin[0] + edgeU[0] + edgeV[0] / 2.0f * ((f32)(i));
        p[2] = origin[2] + edgeU[2] + edgeV[2] / 2.0f * ((f32)(i));
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Atpt_SpawnEffects(p);
    }
}
RE_HOOK(0x004903F8, Atat_SpawnEffects_B);

// ---- round 10: the message handler -----------------------------------------------------------------------------

#define g_LoopEvents RE_GLOBAL(0x00704D38, u32)   // bit 7 is the "walker finished dying" event the level script waits for
void* AnimSystem_Load(char* name);   // src/main/misc.c
typedef void(__cdecl* AtatFreeGlowsFn)(u8* glow, ModelInst* inst);

// The wreck of a killed walker: the kill flags are announced unless the walker was already counted (+0x91), the
// explosion is spawned and the object removed. (The original has this block twice: for a body hit in the first states
// and for any hit that is not on the head or the neck.)
static inline void Atat_BlowUp(void* vars, GameObj* obj)
{
    if (VarAt(u8, vars, 0x91) == 0) {
        u8* a = VarAt(u8*, vars, 0x34);
        Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74), *(s32*)(a + 0x80),
                         *(s32*)(a + 0x84));
    }
    Atat_SpawnEffects_A(vars, 0);
    VarAt(u8, vars, 0x92) = 1;
    Obj_Delete(obj->id);
}

// 0x0048D0B2: message handler of the Imperial all-terrain armoured transport (AT-AT).
// Vars: +0x30 model, +0x34 actor, +0x38 AI, +0x3c/+0x40 neck and head nodes (infos +0x44/+0x48), +0x4c shadow, +0x50 draw
// radius, +0x54 scale, +0x58/+0x5c head yaw / neck pitch, +0x60/+0x62/+0x66/+0x68/+0x6a object list nodes, +0x6c killed by
// script (event 0xe), +0x6d death clip step, +0x6e foot, +0x6f clip (0 walk, 1 die), +0x70/+0x74 clip data, +0x78/+0x7c
// animation + track, +0x80 clip phase, +0x84 / +0x88 clip length factors, +0x90 clip finished, +0x91 killed / counted,
// +0x92 counted as destroyed, +0x93 loop running, +0x94 emitter, +0xdc saved speed / damage fraction, +0xe0/+0xe2 effect
// attachments, +0xe4 frames out of sight, +0xe6 state (0 new, 1 walking, 2 dying clip, 3 clip over, 4 headless, 5 gone
// with a delay), +0xe7 sound cursor, +0xe8/+0xec event receiver, +0xf0 / +0xf4 sound clock, +0xf8 turn rate / delay,
// +0xfc effect timer.
s32 __cdecl Atat_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        u8* a = (u8*)data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        if (obj->flags & 1)
            Assert_Fail("sizeof(ATAT_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kAtatFile, 0x3ff);
        obj->flags |= 0x100;
        if (!(obj->flags & 0x20)) {
            VarAt(u8*, vars, 0x34) = a;
            VarAt(u32, vars, 0) = *(u32*)(a + 0x10);
            VarAt(u32, vars, 4) = *(u32*)(a + 0x14);
            VarAt(u32, vars, 8) = *(u32*)(a + 0x18);
            pathName = (const char*)a + *(s32*)(a + 0x8c);
        } else {
            a = (u8*)alt->clone;
            VarAt(u8*, vars, 0x34) = a;
            if (((u8*)alt->appearObj)[2] == 3) {
                memcpy(vars, alt->appearPos, 12);
                pathName = alt->name;
            } else {
                VarAt(u32, vars, 0) = 0;
                VarAt(u32, vars, 4) = 0;
                VarAt(u32, vars, 8) = 0;
                pathName = "-";
            }
        }
        s32 health = *(s32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0x6c);   // a walker without health starts as a wreck
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("atat");
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("atat->inst != NULL", kAtatFile, 0x421);
        *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = RE_ADDR(0x005FC6A0);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        f32 inv = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(f32, vars, 0x54) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        if (health > 0) {
            s32 cls = *(s32*)(a + 0xa0);
            VarAt(u16, vars, 0x60) = List_Insert(g_ObjLists[14], obj);
            VarAt(void*, vars, 0x3c) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "joint_4", (void**)((u8*)vars + 0x44));
            if (VarAt(void*, vars, 0x3c) == NULL)
                Assert_Fail("atat->tnode_Neck != NULL", kAtatFile, 0x43a);
            VarAt(void*, vars, 0x40) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "head", (void**)((u8*)vars + 0x48));
            if (VarAt(void*, vars, 0x40) == NULL)
                Assert_Fail("atat->tnode_Head != NULL", kAtatFile, 0x43c);
            VarAt(u16, vars, 0x66) = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
            if (*(s32*)(a + 0xa4) != 0)
                VarAt(u16, vars, 0x68) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
            else
                VarAt(u16, vars, 0x68) = 0xffff;
            if (!(*(u32*)(VarAt(u8*, vars, 0x34) + 0x4c) & 0x40000000)) {
                Atat_AttachEffects(vars, obj);
            } else {
                VarAt(u16, vars, 0xe0) = 0xffff;
                VarAt(u16, vars, 0xe2) = 0xffff;
            }
            if (!(*(u32*)(VarAt(u8*, vars, 0x34) + 0x4c) & 0xc0000000))
                VarAt(u16, vars, 0x62) = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
            else
                VarAt(u16, vars, 0x62) = 0xffff;
        } else {
            VarAt(u16, vars, 0x60) = List_Insert(g_ObjLists[14], obj);
            List_Insert(g_ObjLists[10], obj);               // (the node id is dropped)
            VarAt(void*, vars, 0x3c) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "joint_4", (void**)((u8*)vars + 0x44));
            if (VarAt(void*, vars, 0x3c) == NULL)
                Assert_Fail("atat->tnode_Neck != NULL", kAtatFile, 0x458);
            VarAt(void*, vars, 0x40) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "head", (void**)((u8*)vars + 0x48));
            if (VarAt(void*, vars, 0x40) == NULL)
                Assert_Fail("atat->tnode_Head != NULL", kAtatFile, 0x45a);
            VarAt(u16, vars, 0xe0) = 0xffff;
            VarAt(u16, vars, 0xe2) = 0xffff;
        }
        VarAt(f32, vars, 0x50) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(f32, vars, 0x54);
        VarAt(u32, vars, 0x58) = 0;
        VarAt(u32, vars, 0x5c) = 0;
        VarAt(u8, vars, 0x91) = 0;
        VarAt(u8, vars, 0x6c) = 0;
        VarAt(u8, vars, 0x92) = 0;
        VarAt(u8, vars, 0x6e) = 0;
        VarAt(u16, vars, 0xe4) = 0;
        VarAt(u8, vars, 0x93) = 0;
        VarAt(void*, vars, 0x4c) = Shadow_Create(12.0f * VarAt(f32, vars, 0x54), 32.0f * VarAt(f32, vars, 0x54), 0xb);
        VarAt(u32, VarAt(u8*, vars, 0x4c), 0x14) = 0x40e00000;
        VarAt(f32, VarAt(u8*, vars, 0x4c), 4) = 0.0f * VarAt(f32, vars, 0x54);
        VarAt(u32, VarAt(u8*, vars, 0x4c), 0x10) = 0;
        VarAt(u32, VarAt(u8*, vars, 0x4c), 0x18) = 0x3f19999a;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)Atat_OnAiReset, (u16)msg != 1 ? (u8*)data : NULL);
        VarAt(u32, vars, 0xfc) = 0;
        if (health > 0) {
            VarAt(u32, vars, 0xd8) = 0;
            if ((*(u32*)(VarAt(u8*, vars, 0x34) + 0x4c) & 0x80000000) == 0 && pathName[0] != '-') {
                u8* link = Actor_Find(pathName);
                if (link == NULL)
                    Assert_Fail("Spline != NULL", kAtatFile, 0x483);
                u8* act = VarAt(u8*, vars, 0x34);
                AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), link, *(f32*)(act + 0x90), *(f32*)(act + 0x9c),
                                  *(u32*)(act + 0x94), *(u32*)(act + 0x98), 0);
                AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 0x24, 0);
            }
        }
        VarAt(u8, vars, 0x90) = 0;
        VarAt(void*, vars, 0x70) = AnimSystem_Load("imp_stuff/atat_walk");
        if (VarAt(void*, vars, 0x70) == NULL)
            Assert_Fail("atat->AnimationData[ANIM_TYPE_WALK] != NULL", kAtatFile, 0x48c);
        VarAt(void*, vars, 0x74) = AnimSystem_Load("imp_stuff/atat_die");
        if (VarAt(void*, vars, 0x74) == NULL)
            Assert_Fail("atat->AnimationData[ANIM_TYPE_DIE] != NULL", kAtatFile, 0x48e);
        if (health > 0 && (*(u32*)(VarAt(u8*, vars, 0x34) + 0x4c) & 0x80000000) == 0) {
            VarAt(u8, vars, 0x6f) = 0;
            VarAt(f32, vars, 0x88) = 0.0379575f / VarAt(f32, vars, 0x54);
            VarAt(u32, vars, 0xf0) = 0;
            VarAt(u32, vars, 0xf4) = *(u32*)RE_ADDR(0x005FC6C8);       // first event time of the walk clip
            VarAt(u8, vars, 0xe7) = 0;
            VarAt(f32, vars, 0x80) = (f32)crt_fabs(Obj_RandSigned(64.0f));      // random start phase of the walk cycle
            VarAt(u16, vars, 0x6a) = List_Insert(g_ObjLists[0x10], obj);
        } else {
            VarAt(u8, vars, 0x6f) = 1;
            VarAt(f32, vars, 0x88) = 0.101220004f / VarAt(f32, vars, 0x54);
            VarAt(f32, vars, 0xf0) = 2.0f;
            VarAt(u32, vars, 0xf4) = *(u32*)RE_ADDR(0x005FC6C8);
            VarAt(u8, vars, 0xe7) = 0;
            VarAt(f32, vars, 0x80) = 1.0f;
            *(u16*)((u8*)VarAt(ModelInst*, vars, 0x30) + 8) |= 0x40;
            VarAt(u8, vars, 0x91) = 1;
            VarAt(u16, vars, 0x6a) = 0xffff;
            Ai_ClearTarget(VarAt(AiRec*, vars, 0x38));
            Obj_SetFlag10(obj);
        }
        VarAt(s32, vars, 0x78) = asys_Create(VarAt(void*, VarAt(u8*, vars, 0x30), 0x18),
                                             VarAt(void*, vars, 0x70 + VarAt(u8, vars, 0x6f) * 4));
        if (VarAt(s32, vars, 0x78) == 0)
            Assert_Fail("atat->AnimationObjectHandle != 0", kAtatFile, 0x4ab);
        VarAt(s32, vars, 0x7c) = asys_EnableTrack(VarAt(s32, vars, 0x78), 0);
        if (VarAt(s32, vars, 0x7c) == 0)
            Assert_Fail("atat->AnimationHandle != 0", kAtatFile, 0x4ad);
        {
            f32 splineSpeed = *(f32*)(VarAt(u8*, vars, 0x34) + 0x90);
            if (!(splineSpeed < 0.0f || splineSpeed > 0.0f))     // (equal or NaN: test ah,0x40)
                Assert_Fail("atat->l3dParam->SplineSpeed != 0.0f", kAtatFile, 0x4ae);
        }
        VarAt(f32, vars, 0x84) = 1.0f / (*(f32*)(VarAt(u8*, vars, 0x34) + 0x90) * VarAt(f32, vars, 0x88));
        if (VarAt(u8, vars, 0xe6) == 4 || (*(u32*)(VarAt(u8*, vars, 0x34) + 0x4c) & 0x40000000)) {
            asys_SetLength(VarAt(s32, vars, 0x78), 1.0f);
            asys_SetTime(VarAt(s32, vars, 0x78), 1.0f);
            u8 params[0x30];
            SfxObj_InitDetachParams((f32*)params);
            *(u32*)(params + 0x18) = 0;
            SfxObj_Detach((u16*)params, obj, (void*)"joint_4");
        } else {
            asys_SetLength(VarAt(s32, vars, 0x78), VarAt(f32, vars, 0x84));
            asys_SetTime(VarAt(s32, vars, 0x78), VarAt(f32, vars, 0x80));
        }
        break;
    }
    case MSG_DESTROY: {
        if (VarAt(void*, vars, 0x70) != NULL) {
            VarAt(u32, vars, 0x70) = 0;
            asys_DisableTrack(VarAt(s32, vars, 0x7c));
            asys_Free(VarAt(s32, vars, 0x78));
        }
        Atat_StopLoopSfx(vars);
        gsys_free(VarAt(void*, vars, 0x4c));
        Atat_DetachEffects(vars, 0);
        u8* a = VarAt(u8*, vars, 0x34);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), VarAt(u8, vars, 0x92), a, 0, (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        switch (VarAt(u8, vars, 0xe6)) {
        case 0:
            VarAt(u8, vars, 0xe6) = 1;
            // fall through
        case 1:
            if (VarAt(u8, vars, 0x6f) == 0) {
                L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
                AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
                VarAt(f32, vars, 0x80) = dt / VarAt(f32, vars, 0x84) + VarAt(f32, vars, 0x80);
                if (VarAt(u8, vars, 0x6c) == 1)
                    VarAt(f32, vars, 0x80) = 1.0f;
                if (VarAt(f32, vars, 0x80) >= 1.0f) {
                    VarAt(f32, vars, 0x80) = VarAt(f32, vars, 0x80) - 1.0f;
                    if (VarAt(u8, vars, 0x91) == 1) {
                        if (VarAt(u8, vars, 0x6c) != 0) {   // killed by a script event: tell its receiver the walker is down
                            u8 ev[0x1c];
                            ev[0x18] = 0xe;
                            *(u16*)ev = obj->id;
                            *(u32*)(ev + 4) = VarAt(u32, vars, 0xec);
                            msg_SendToList(VarAt(u16, vars, 0xe8), 9, ev);
                        }
                        VarAt(u8, vars, 0x90) = 1;
                        VarAt(u8, vars, 0xe6) = 2;
                        *(u16*)((u8*)VarAt(ModelInst*, vars, 0x30) + 8) |= 0x40;
                    }
                    if (VarAt(s8, vars, 0x90) != 0)
                        Atat_SwitchAnim(vars);
                }
                Atat_AdvanceAnim(vars, dt, 0);
            }
            asys_SetTime(VarAt(s32, vars, 0x78), VarAt(f32, vars, 0x80) * VarAt(f32, vars, 0x84));
            Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), *(s32*)(VarAt(u8*, vars, 0x34) + 0xa8),
                            *(s32*)(VarAt(u8*, vars, 0x34) + 0xac), dt);
            Atat_UpdateMove(vars, dt);
            if (Atat_UpdateFollowLeader(vars) == 1)
                Ai_UpdateGun(VarAt(AiRec*, vars, 0x38), dt, 0, 0);
            Atat_StompNearby(vars);
            break;
        case 2:                                             // the dying clip: footsteps, then the fall
            VarAt(f32, vars, 0x80) = dt / VarAt(f32, vars, 0x84) + VarAt(f32, vars, 0x80);
            switch (VarAt(s8, vars, 0x6d)) {
            case 0:
                if (VarAt(f32, vars, 0x80) > 0.42f) {
                    VarAt(s8, vars, 0x6d) = VarAt(s8, vars, 0x6d) + 1;
                    Atat_PlaySfx_61_A((HalVec3*)vars);
                }
                break;
            case 1:
                if (VarAt(f32, vars, 0x80) > 0.68f) {
                    VarAt(s8, vars, 0x6d) = VarAt(s8, vars, 0x6d) + 1;
                    Atat_PlaySfx_61_B((HalVec3*)vars);
                }
                break;
            case 2:
                if (VarAt(f32, vars, 0x80) > 0.75f) {
                    VarAt(s8, vars, 0x6d) = VarAt(s8, vars, 0x6d) + 1;
                    Atat_SpawnEffects_B(vars);
                }
                // fall through (the next step is tested in the same frame)
            case 3:
                if (VarAt(f32, vars, 0x80) > 0.92f) {
                    VarAt(s8, vars, 0x6d) = VarAt(s8, vars, 0x6d) + 1;
                    Atat_PlaySfx_77((HalVec3*)vars);
                }
                break;
            default: break;
            }
            if (VarAt(f32, vars, 0x80) > 1.0f) {
                if (VarAt(u8, vars, 0x6c) != 0)
                    g_LoopEvents |= 0x80;
                VarAt(f32, vars, 0x80) = 1.0f;
                VarAt(u8, vars, 0xe6) = 3;
                s32 health = Ai_GetHealth(VarAt(AiRec*, vars, 0x38));
                f32 fraction = *(f32*)(VarAt(u8*, vars, 0x34) + 0xdc);
                if (fraction > 0.0f && fraction < 1.0f) {   // the actor value is the share of the health that is left
                    Ai_SubHealth(VarAt(AiRec*, vars, 0x38), (s32)(health * fraction));
                } else if (!(fraction < 0.0f || fraction > 0.0f)) {
                    Ai_SubHealth(VarAt(AiRec*, vars, 0x38), health + 10);
                    Atat_SpawnEffects_A(vars, 0);
                    VarAt(u8, vars, 0xe6) = 5;
                    VarAt(f32, vars, 0xf8) = 1.0f;
                    g_LoopEvents &= ~0x80u;
                    VarAt(u8, vars, 0x92) = 1;
                    return 1;
                } else if (health > (s32)*(f32*)(VarAt(u8*, vars, 0x34) + 0xdc)) {
                    Ai_SubHealth(VarAt(AiRec*, vars, 0x38), health - (s32)*(f32*)(VarAt(u8*, vars, 0x34) + 0xdc));
                }
                u8* a = VarAt(u8*, vars, 0x34);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Node_Remove(VarAt(u16, vars, 0x62), obj);
            }
            asys_SetTime(VarAt(s32, vars, 0x78), VarAt(f32, vars, 0x80) * VarAt(f32, vars, 0x84));
            Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), 6, 6, dt);
            Atat_UpdateMove(vars, dt);
            break;
        case 3:
            asys_SetLength(VarAt(s32, vars, 0x78), 1.0f);
            asys_SetTime(VarAt(s32, vars, 0x78), 1.0f);
            if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0) {
                Atat_SpawnEffects_A(vars, 0);
                Obj_Delete(obj->id);
                return 1;
            }
            break;
        case 5:                                             // gone, waiting for the delay
            VarAt(f32, vars, 0xf8) = VarAt(f32, vars, 0xf8) - dt;
            if (!(VarAt(f32, vars, 0xf8) > 0.0f)) {
                g_LoopEvents |= 0x80;
                VarAt(u8, vars, 0x92) = 1;
                Obj_Delete(obj->id);
            }
            return 1;
        default: break;
        }
        if (VarAt(f32, vars, 0xfc) < 0.0f || VarAt(f32, vars, 0xfc) > 0.0f) {   // effect timer (equal and NaN skip)
            VarAt(f32, vars, 0xfc) = VarAt(f32, vars, 0xfc) - dt;
            if (!(VarAt(f32, vars, 0xfc) > 0.0f)) {
                VarAt(u32, vars, 0xfc) = 0;
                *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = RE_ADDR(0x005FC6A0);
            }
        }
        if (*(s32*)(VarAt(u8*, vars, 0x34) + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u16, vars, 0xe4) = 0;
        } else {
            VarAt(u16, vars, 0xe4) = VarAt(u16, vars, 0xe4) + g_FrameTicks;
            if (VarAt(s16, vars, 0xe4) > 0x14) {            // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        if (VarAt(u8, vars, 0xe6) == 5)
            return 1;
        if (Model_IsVisible(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x50))) {
            if (VarAt(u8, vars, 0xe6) != 4) {
                // line of sight from the camera to a point well below the walker: hidden walkers keep their animation frozen
                // (volatile: the original rounds the point to f32 before subtracting the camera position)
                volatile f32 x = VarAt(f32, vars, 0);
                volatile f32 y = VarAt(f32, vars, 4) - VarAt(f32, vars, 0x54) * 80.0f;
                volatile f32 z = VarAt(f32, vars, 8);
                HalVec3 from, delta;
                u8* cam = *(u8**)RE_ADDR(0x00705004);
                from.x = *(f32*)(cam + 0x4c);
                from.y = *(f32*)(cam + 0x50);
                from.z = *(f32*)(cam + 0x54);
                delta.x = x - from.x;
                delta.y = y - from.y;
                delta.z = z - from.z;
                if (World_LineOfSight(&from, &delta, g_HeightCache, NULL) == 0)
                    asys_Apply(VarAt(s32, vars, 0x78));
                // neck: pitch +0x5c / 2 about X around its pivot, then the head yaw +0x58 / 4 on top of it
                HalMatrix* m = (HalMatrix*)(VarAt(u8*, vars, 0x3c) + 0x1c);
                u8* info = VarAt(u8*, vars, 0x44);
                hal_MtxAddTranslation(m, -*(f32*)(info + 0x50), -*(f32*)(info + 0x54), -*(f32*)(info + 0x58));
                hal_MtxRotateX(m, VarAt(f32, vars, 0x5c) / 2.0f);
                hal_MtxAddTranslation(m, *(f32*)(info + 0x50), *(f32*)(info + 0x54), *(f32*)(info + 0x58));
                HalMatrix rot, node;
                hal_MtxSetRotY(&rot, VarAt(f32, vars, 0x58) / 4.0f);
                hal_MemCopy(&node, m, 0x30);
                hal_MtxMul(&node, &rot, m);
                // head: pitch +0x5c / 2, yaw +0x58, composed onto its node matrix
                m = (HalMatrix*)(VarAt(u8*, vars, 0x40) + 0x1c);
                info = VarAt(u8*, vars, 0x48);
                Obj_NodeMatrixBegin(m, info);
                hal_MtxRotateX(m, VarAt(f32, vars, 0x5c) / 2.0f);
                hal_MtxRotateY(m, VarAt(f32, vars, 0x58));
                Obj_NodeMatrixEnd(m, info);
            }
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x54));
            Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x50));
        } else {
            Model_ReleaseSphereSlot(VarAt(ModelInst*, vars, 0x30));
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x54));
        }
        if (VarAt(u8, vars, 0x93) != 0)
            snd3d_SetEmitter((u8*)vars + 0x94, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x64);
        if (VarAt(void*, vars, 0x4c) != NULL) {
            ObjFrame at;
            Model_GetLocator(VarAt(ModelInst*, vars, 0x30), "sb", 0, &at, NULL, 0);
            Shadow_Draw(args[2], args[0], &at, VarAt(void*, vars, 0x4c));
        }
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        Sfx_SpawnImpactByType((u8*)data);
        Atat_PlaySfx_2a((HalVec3*)vars);
        if (Ai_GetHealth(ai) > 0) {
            bool headHit = false;                           // head and neck hits cut the head off
            f32 factor;                                     // damage factor of the hit part
            const char* part = hit->pos != NULL ? *(const char**)((u8*)hit->pos + 0x24) : NULL;
            if (part != NULL) {
                if (strcmp(part, "body") == 0) {
                    factor = VarAt(u8, vars, 0xe6) > 1 ? 0.2f : 0.1f;
                } else if (strcmp(part, "head") == 0) {
                    factor = 0.6f;
                    headHit = true;
                } else if (strcmp(part, "neck") == 0) {
                    factor = 1.0f;
                    headHit = true;
                } else {
                    factor = VarAt(u8, vars, 0xe6) > 1 ? 0.2f : 0.1f;
                }
            } else {
                factor = VarAt(u8, vars, 0xe6) > 1 ? 0.2f : 0.1f;
            }
            bool early = false;
            switch (VarAt(u8, vars, 0xe6)) {
            case 0:
            case 1:
                early = true;
                // fall through
            case 2:
            case 3:
                hit->damage = (u16)(s32)(hit->damage * factor);
                break;
            default: break;
            }
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                if (early) {
                    Atat_BlowUp(vars, obj);
                } else if (!headHit) {
                    Atat_BlowUp(vars, obj);
                } else {
                    Atat_StopLoopSfx(vars);
                    Atat_SpawnEffects_A(vars, 1);
                    u8 params[0x30];
                    SfxObj_InitDetachParams((f32*)params);
                    *(u32*)(params + 0x18) = 0;
                    SfxObj_Detach((u16*)params, obj, (void*)"joint_4");
                    VarAt(u8, vars, 0xe6) = 4;
                    *(u16*)((u8*)VarAt(ModelInst*, vars, 0x30) + 8) &= 0xffbf;
                    Atat_DetachEffects(vars, 2);
                    s32 left = Ai_SubHealth(ai, 0);
                    Ai_SubHealth(ai, left - 0x1f4);
                }
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
            }
        }
        if ((u16)hit->sourceId != 0xffff)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 9: {
        u8* d = (u8*)data;
        switch ((s8)d[0x18]) {
        case 8:                                             // side change
            if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x62), obj);
                VarAt(u16, vars, 0x62) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x66), obj);
                VarAt(u16, vars, 0x66) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x68) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x68), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa4) != 0)
                        VarAt(u16, vars, 0x68) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(VarAt(AiRec*, vars, 0x38), (s16)side);
            }
            break;
        case 0xc:                                           // stop (the walker stands still for 3 s after the next 0xd)
            VarAt(f32, vars, 0xdc) = AiMove_GetSpeed(VarAt(AiRec*, vars, 0x38));
            AiMove_SetSpeed(VarAt(AiRec*, vars, 0x38), 0.0f, 0.0f, 0.0f, 0);
            *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = RE_ADDR(0x005FC6A4);
            VarAt(u32, vars, 0xfc) = 0;
            break;
        case 0xd:                                           // walk on at the saved speed
            AiMove_SetSpeed(VarAt(AiRec*, vars, 0x38), VarAt(f32, vars, 0xdc), 0.0f, 0.0f, 0);
            VarAt(f32, vars, 0xfc) = 3.0f;
            break;
        case 0xe:                                           // kill by script: play the dying clip, report back when it ends
            VarAt(u8, vars, 0x91) = 1;
            *(u32*)(VarAt(u8*, vars, 0x34) + 0x4c) |= 0x80000000;
            VarAt(u32, vars, 0xec) = *(u32*)(d + 4);
            VarAt(u16, vars, 0xe8) = *(u16*)d;
            VarAt(u8, vars, 0x6c) = 1;
            VarAt(f32, vars, 0xfc) = 3.0f;
            if (VarAt(u16, vars, 0x6a) != 0xffff) {
                Node_Remove(VarAt(u16, vars, 0x6a), obj);
                VarAt(u16, vars, 0x6a) = 0xffff;
            }
            Ai_ClearTarget(VarAt(AiRec*, vars, 0x38));
            Obj_SetFlag10(obj);
            break;
        default: break;
        }
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    default: break;
    }
    return 1;
}
RE_HOOK(0x0048D0B2, Atat_Handler);
