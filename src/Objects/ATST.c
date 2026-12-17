// Object type Atst (original src/Objects/ATST.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"
#include "main/sfx.h"

// 0x004944CA: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Atst_PlaySfx_21_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004944CA, Atst_PlaySfx_21_A);

// 0x004944F2: stops the looping sound emitter
__attribute__((noinline)) void __cdecl Atst_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xf8, 0xb4);
}
RE_HOOK(0x004944F2, Atst_StopLoopSfx);

// 0x00494667: one-shot positional sound 5
__attribute__((noinline)) void __cdecl Atst_PlaySfx_5(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 18.0f, 0.6f, 5, 0x78, 0x32);
}
RE_HOOK(0x00494667, Atst_PlaySfx_5);

// 0x0049468F: one-shot positional sound 6
__attribute__((noinline)) void __cdecl Atst_PlaySfx_6(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 16.0f, 0.5f, 6, 0x78, 0x32);
}
RE_HOOK(0x0049468F, Atst_PlaySfx_6);

// 0x00494D61: signed XZ angle
__attribute__((noinline)) f32 __cdecl Atst_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x00494D61, Atst_SignedAngleXZ);

// 0x00494E06: signed pitch angle
__attribute__((noinline)) f32 __cdecl Atst_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x00494E06, Atst_SignedAnglePitch);

// 0x004952AF: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Atst_PlaySfx_21_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004952AF, Atst_PlaySfx_21_B);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x00494804: asks the AI to pick a target using the actor's two sight modes (actor +0xac / +0xb0); a hit sets the
// attack state flag.
__attribute__((noinline)) void __cdecl Atst_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt(u8*, vars, 0x34);
    if (Ai_SelectTarget(VarAt(void*, vars, 0x38), *(s32*)(actor + 0xac), *(s32*)(actor + 0xb0), dt) != 0)
        VarAt(u8, vars, 0xfa) = 1;
}
RE_HOOK(0x00494804, Atst_SelectTarget);

// 0x004952D7: hit flash timer (+0x64) and its ramp (+0x68)
__attribute__((noinline)) void __cdecl Atst_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt(f32, vars, 0x64), &VarAt(f32, vars, 0x68), dt);
}
RE_HOOK(0x004952D7, Atst_UpdateTimers);

// 0x00494854: formation following; returns 1 when the group code moved the walker (AL)
__attribute__((noinline)) u8 __cdecl Atst_UpdateFollowLeader(void* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt(f32, vars, 0x5c), VarAt(f32, vars, 0x58));
        if (AiGroup_UpdateFollow(VarAt(void*, vars, 0x38)) == 1)
            followed = 1;
        memcpy(vars, saved, sizeof saved);
    }
    return followed;
}
RE_HOOK(0x00494854, Atst_UpdateFollowLeader);

// 0x004946B7: AI gun callback. which 0: locator "a", re-arms the aim, +0x6c = gun height above the body, +0x64 = 0.
// Otherwise locator "b": when the actor's difficulty value (+0xd8[difficulty]) is nonzero the walker turns toward
// the leader and wobbles. Fires weapon type 3 with the aim speed as delay. Always returns 0.
__attribute__((noinline)) s32 __cdecl Atst_AimGun(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {0.5f, 0.5f, 0.9f};
    void* vars = obj->mem;
    ObjFrame gun;
    if (which == 0) {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a")), 0, &gun, NULL, 0);
        Ai_SetGunTarget(VarAt(void*, vars, 0x38), 1.0f / 15.0f, 0);
        VarAt(f32, vars, 0x6c) = gun.pos.y - VarAt(f32, vars, 4);
        VarAt(u32, vars, 0x64) = 0;
    } else {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("b")), 0, &gun, NULL, 0);
        f32 turn = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xd8);
        if (turn != 0.0f) {
            Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gun, 10.0f, turn);
            Ai_Wobble(VarAt(void*, vars, 0x38), &gun, 0);
        }
    }
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 3, &gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 20.0f, 0.4f, 0xd, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x004946B7, Atst_AimGun);

// 0x00494E69: starts the walking loop once (+0xf8 = running, emitter at +0xb4)
__attribute__((noinline)) void __cdecl Atst_StartLoopSfx_49(void* vars)
{
    if (VarAt(u8, vars, 0xf8) == 0) {
        VarAt(u8, vars, 0xf8) = 1;
        Obj_StartLoopSfx(vars, 0xb4, 8.0f, 0.5f, 7, 0x49, 0x6e, 0x28);
    }
}
RE_HOOK(0x00494E69, Atst_StartLoopSfx_49);

// 0x0049451F: walk cycle clock for clip +0x7e (0..2; others do nothing): phase +0xac, length +0x98, wrap +0x94,
// event cursor s8 +0xfb, next event time +0xb0. Events alternate sounds 5 / 6.
__attribute__((noinline)) void __cdecl Atst_AdvanceAnim(void* vars, f32 dt, u8 hold)
{
    const f32* times;
    const s8* actions;
    switch (VarAt(s16, vars, 0x7e)) {
    case 0: times = ((const f32*)(RE_ADDR(0x005FD278))); actions = ((const s8*)(RE_ADDR(0x005FD28C))); break;
    case 1: times = ((const f32*)(RE_ADDR(0x005FD290))); actions = ((const s8*)(RE_ADDR(0x005FD298))); break;
    case 2: times = ((const f32*)(RE_ADDR(0x005FD2A0))); actions = ((const s8*)(RE_ADDR(0x005FD2B0))); break;
    default: return;
    }
    Obj_AdvanceAnim(s8, vars, dt, hold, 0xac, 0x98, 0x94, 0xfb, 0xb0, times, actions, Atst_PlaySfx_5, Atst_PlaySfx_6);
}
RE_HOOK(0x0049451F, Atst_AdvanceAnim);

static const char kAtstFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";

// 0x0049536C: starts the clip requested in +0xab (1: clip 2, 2: clip 1 and cursor +0x94 cleared, 3: clip 0; other
// values do nothing but the old animation is already freed). The clip length factors +0x98 / +0x9c are rescaled with the
// model scale (+0x54), the animation is rebuilt from the clip table at +0x80 and advanced once.
__attribute__((noinline)) void __cdecl Atst_SwitchAnim(void* vars)
{
    asys_DisableTrack(VarAt(s32, vars, 0x90));
    asys_Free(VarAt(s32, vars, 0x8c));
    switch (VarAt(u8, vars, 0xab)) {
    case 1:
        VarAt(s16, vars, 0x7e) = 2;
        VarAt(f32, vars, 0x98) = 1.0f / (VarAt(f32, vars, 0x98) * VarAt(f32, vars, 0x9c));
        VarAt(f32, vars, 0x9c) = 0.35576921701431274f / VarAt(f32, vars, 0x54);
        break;
    case 2:
        VarAt(u32, vars, 0x94) = 0;
        VarAt(s16, vars, 0x7e) = 1;
        VarAt(f32, vars, 0x98) = 1.0f / (VarAt(f32, vars, 0x98) * VarAt(f32, vars, 0x9c));
        VarAt(f32, vars, 0x9c) = 1.6818181276321411f / VarAt(f32, vars, 0x54);
        break;
    case 3:
        VarAt(s16, vars, 0x7e) = 0;
        VarAt(f32, vars, 0x98) = 1.0f / (VarAt(f32, vars, 0x98) * VarAt(f32, vars, 0x9c));
        VarAt(f32, vars, 0x9c) = 0.5f / VarAt(f32, vars, 0x54);
        break;
    default:
        return;
    }
    VarAt(f32, vars, 0x98) = 1.0f / (VarAt(f32, vars, 0x98) * VarAt(f32, vars, 0x9c));
    VarAt(s32, vars, 0x8c) = asys_Create(VarAt(void*, VarAt(u8*, vars, 0x30), 0x18),
                                         VarAt(void*, vars, 0x80 + VarAt(s16, vars, 0x7e) * 4));
    if (VarAt(s32, vars, 0x8c) == 0)
        Assert_Fail("atst->AnimationObjectHandle != 0", kAtstFile, 0x2f1);
    VarAt(s32, vars, 0x90) = asys_EnableTrack(VarAt(s32, vars, 0x8c), 0);
    if (VarAt(s32, vars, 0x90) == 0)
        Assert_Fail("atst->AnimationHandle != 0", kAtstFile, 0x2f3);
    asys_SetLength(VarAt(s32, vars, 0x8c), VarAt(f32, vars, 0x98));
    Atst_AdvanceAnim(vars, 10.0f, 1);
    VarAt(u8, vars, 0xab) = 0;
}
RE_HOOK(0x0049536C, Atst_SwitchAnim);

// ---- round 4 ---------------------------------------------------------------------------------------------------

// 0x00494365: AI reset callback. +0x64/+0x68 = hit flash timer / amplitude, restarted. Ai_InitHealth reads the health
// table at actor +0x6c; a dead walker gets state 2, a live one state 0 with the per-difficulty tracking speed (+0x60,
// actor +0xbc[difficulty], asserted > 0), wander (actor +0xb4..+0xc4[difficulty]), the gun (callback Atst_AimGun) and the
// start mode (actor +0xa0).
__attribute__((noinline)) void __cdecl Atst_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    u8* actor = VarAt(u8*, vars, 0x34);
    VarAt(f32, vars, 0x64) = 1.0f;
    VarAt(f32, vars, 0x68) = 0.0f;
    if (Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(actor + 0x6c)), actor) < 1) {
        VarAt(u8, vars, 0xfa) = 2;
        return;
    }
    VarAt(u8, vars, 0xfa) = 0;
    VarAt(u8, vars, 0x7c) = 0;
    VarAt(u32, vars, 0x60) = *(f32*)(actor + g_Difficulty * 4 + 0xbc);
    if (VarAt(f32, vars, 0x60) <= 0.0f)
        Assert_Fail("atst->TrackingSpeed > 0.0f", kAtstFile, 0xda);
    Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(actor + g_Difficulty * 4 + 0xb4),
                  *(f32*)(actor + g_Difficulty * 4 + 0xb8), *(f32*)(actor + g_Difficulty * 4 + 0xc0),
                  *(f32*)(actor + g_Difficulty * 4 + 0xc4));
    Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(actor + 0xc8), *(s32*)(actor + 0xcc), *(s32*)(actor + 0xd0),
                *(s32*)(actor + 0xd4), ((void*)(Atst_AimGun)), 0, 10.0f, 15.0f, 0);
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(actor + 0xa0));
}
RE_HOOK(0x00494365, Atst_OnAiReset);

// 0x004948FB: per-frame turning. +0x58 yaw, +0x5c pitch (degrees, the body's tilt relative to the frame), +0x60 turn
// rate. With a formation (group code accepted the frame) the walker turns toward the leader's position (relative to the
// body, lowered by +0x6c); otherwise the current tilt is eased back to straight ahead. Each frame turns at most
// dt*30*rate degrees. The turn starts the walking loop above 5 degrees and stops it below 0.001.
__attribute__((noinline)) void __cdecl Atst_UpdateMove(void* vars, f32 dt)
{
    static HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FD258)));   // (0, 0, 1)
    if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1 && AiGroup_UpdateFormation(VarAt(void*, vars, 0x38)) == 1) {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(VarAt(void*, vars, 0x38), leaderBuf);
        HalMatrix m, inv;
        Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local, dir, cur;
        hal_MtxTransformPoint(&inv, ((HalVec3*)(leader)), &local);
        local.y = local.y - VarAt(f32, vars, 0x6c);
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, VarAt(f32, vars, 0x5c));
        hal_MtxRotateY(&m, VarAt(f32, vars, 0x58));
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Atst_StopLoopSfx(vars);
            return;
        }
        if (angle > 5.0f)
            Atst_StartLoopSfx_49(vars);
        if (dt * 30.0f * VarAt(f32, vars, 0x60) < angle)
            angle = dt * 30.0f * VarAt(f32, vars, 0x60);
        HalVec3 axis;
        hal_VecCross(&axis, &cur, &dir);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Atst_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        VarAt(f32, vars, 0x58) = angle;
        VarAt(f32, vars, 0x5c) = Atst_SignedAnglePitch(kForward, &axis);
        // clamp: yaw to +-360, pitch to +-20
        if (VarAt(f32, vars, 0x58) > 360.0f)
            VarAt(f32, vars, 0x58) = 360.0f;
        else if (VarAt(f32, vars, 0x58) < -360.0f)
            VarAt(f32, vars, 0x58) = -360.0f;
        if (VarAt(f32, vars, 0x5c) > 20.0f)
            VarAt(f32, vars, 0x5c) = 20.0f;
        else if (VarAt(f32, vars, 0x5c) < -20.0f)
            VarAt(f32, vars, 0x5c) = -20.0f;
    } else {
        HalMatrix m;
        hal_MtxSetRotX(&m, VarAt(f32, vars, 0x5c));
        hal_MtxRotateY(&m, VarAt(f32, vars, 0x58));
        HalVec3 cur, axis, dir;
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(kForward, &cur)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Atst_StopLoopSfx(vars);
            return;
        }
        if (angle > 5.0f)
            Atst_StartLoopSfx_49(vars);
        if (dt * 30.0f * VarAt(f32, vars, 0x60) < angle)
            angle = dt * 30.0f * VarAt(f32, vars, 0x60);
        hal_VecCross(&axis, &cur, kForward);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Atst_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        VarAt(f32, vars, 0x58) = angle;
        VarAt(f32, vars, 0x5c) = Atst_SignedAnglePitch(kForward, &axis);
    }
}
RE_HOOK(0x004948FB, Atst_UpdateMove);

// 0x00494EB3: death. Frees the walk animation, spawns the explosion (center of the model unless actor +0xa8 is set),
// shockwave, flashes, smoke and 5..7 debris pieces. Actor +0xa8 chooses the aftermath: 0 swaps in the wreck model "atstdest"
// (state 2, the AI saves its state), 1 puts a shadow under the corpse, anything else just goes to state 3.
// (The original keeps an unreachable switch on the level number behind an always true test.)
__attribute__((noinline)) void __cdecl Atst_SwapModel(void* vars)
{
    u8 flashColor[4] = {0x9c, 0x52, 0x10, 0xff};
    if (VarAt(s32, vars, 0x80) != 0) {
        VarAt(s32, vars, 0x80) = 0;
        asys_DisableTrack(VarAt(s32, vars, 0x90));
        asys_Free(VarAt(s32, vars, 0x8c));
    }
    HalVec3 center = {VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8)};
    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa8) == 0)
        Object_GetCenter(VarAt(ModelInst*, vars, 0x30), &center);
    f32 scale = VarAt(f32, vars, 0x54) * 2.0f;
    Explosion_Spawn(&center, VarAt(f32, vars, 0x50) * 4.0f);
    Shockwave_Spawn(((HalVec3*)(vars)));
    Atst_PlaySfx_21_B(((HalVec3*)(vars)));
    Sfx_SpawnExplosionFlash(0x8002, &center, NULL, NULL, 0.75f * scale, 1.2f * scale, 1.0f, 0.6f);
    Sfx_SpawnExplosionFlash(0x8001, &center, NULL, flashColor, 0.75f * scale, 0.9f * scale, 1.0f, 0.4f);
    Sfx_SpawnSmokeEmitter(&center, 0xffff, 1.6f, 0.5f * scale, 1.5f, 1.0f);
    s32 pieces = crt_rand() % 3 + 5;
    for (s32 i = 0; i < pieces; i++) {
        HalVec3 pos, vel;
        Sfx_RandomConeDir(&pos, &vel, VarAt(f32, vars, 0x50) / 2.0f, 0x3c, 0, 0);
        pos.x = pos.x + center.x;
        pos.y = pos.y + center.y;
        pos.z = pos.z + center.z;
        Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
        f32 s = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 320.0f) + 0.20000000298023224));
        f32 life = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 128.0f) + 1.7999999523162842));
        f32 spin = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 12.800000190734863f) + 12.0));
        Sfx_SpawnDebris(&pos, &vel, spin, life, s);
    }
    s32 after = *(s32*)(VarAt(u8*, vars, 0x34) + 0xa8);
    if (after == 0) {
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("atstdest");
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("atst->inst", kAtstFile, 0x29c);
        Frame_ToMatrix(((HalMatrix*)(VarAt(u8*, vars, 0x30) + 0x28)), ((ObjFrame*)(vars)),
                       VarAt(f32, vars, 0x54));
        Obj_Get(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198))->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u8, vars, 0xfa) = 2;
        Ai_SaveState(VarAt(void*, vars, 0x38), VarAt(void*, vars, 0x34));
    } else {
        if (after == 1)
            Shadow_CreateObject(vars, 1.75f * VarAt(f32, vars, 0x54), 2.25f * VarAt(f32, vars, 0x54), 0xc);
        VarAt(u8, vars, 0xfa) = 3;
    }
}
RE_HOOK(0x00494EB3, Atst_SwapModel);

// ---- round 9: the message handler ---------------------------------------------------------------------------------

void* AnimSystem_Load(char* name);   // src/main/misc.c

// 0x00492BC0: message handler of the Imperial all-terrain scout transport walker (AT-ST).
// Vars: +0x34 actor, +0x38 AI, +0x3c/+0x40 head and chin gun nodes (infos +0x44/+0x48), +0x4c shadow, +0x50 draw radius,
// +0x54 scale, +0x58/+0x5c yaw/pitch of the head, +0x68 gun recoil, +0x70/+0x72/+0x76/+0x78 object list nodes,
// +0x7a attached offset object, +0x7e clip, +0x8c/+0x90 animation + track handles, +0xf9 frames out of sight,
// +0xfa state (0 new, 1 walking, 2 wreck (model swapped), 3 gone).
s32 __cdecl Atst_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        u8* a = (u8*)data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        if (obj->flags & 1)
            Assert_Fail("sizeof(ATST_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kAtstFile, 0x316);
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
            if (((u8*)alt->appearObj)[2] == 3) {            // appears at a point actor: its position and the generator's name
                memcpy(vars, alt->appearPos, 12);
                pathName = alt->name;
            } else {
                VarAt(u32, vars, 0) = 0;
                VarAt(u32, vars, 4) = 0;
                VarAt(u32, vars, 8) = 0;
                pathName = "-";
            }
        }
        s32 health = *(s32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0x6c);     // a walker without health starts as a wreck
        const char* modelName = health > 0 ? "atst" : "atstdest";
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(modelName);
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("atst->inst != NULL", kAtstFile, 0x339);
        *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = RE_ADDR(0x005FD248);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        f32 inv = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(f32, vars, 0x54) = inv * *(f32*)(a + 0x28);
        VarAt(f32, vars, 0x6c) = VarAt(f32, vars, 0x54) / 0.25f * -0.5204769968986511f;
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
            VarAt(u16, vars, 0x70) = List_Insert(g_ObjLists[14], obj);
            VarAt(u16, vars, 0x72) = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
            VarAt(void*, vars, 0x3c) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "atst_hed", (void**)((u8*)vars + 0x44));
            if (VarAt(void*, vars, 0x3c) == NULL)
                Assert_Fail("atst->tnode_Body != NULL", kAtstFile, 0x355);
            VarAt(void*, vars, 0x40) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "atst_chn", (void**)((u8*)vars + 0x48));
            if (VarAt(void*, vars, 0x40) == NULL)
                Assert_Fail("atst->tnode_Guns != NULL", kAtstFile, 0x357);
            VarAt(u16, vars, 0x76) = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
            if (*(s32*)(a + 0xa4) != 0)
                VarAt(u16, vars, 0x78) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
            else
                VarAt(u16, vars, 0x78) = 0xffff;
            HalVec3 off;                                    // the walker's centre: an attached object at the hull
            off.x = 0.0f * VarAt(f32, vars, 0x54);
            off.y = -1.7999999523162842f * VarAt(f32, vars, 0x54);
            off.z = 0.0f * VarAt(f32, vars, 0x54);
            VarAt(u16, vars, 0x7a) = Attach_CreateOffset(obj->id, &off);
        } else {
            List_Insert(g_ObjLists[10], obj);               // (the node id is dropped)
            VarAt(u16, vars, 0x70) = List_Insert(g_ObjLists[14], obj);
            VarAt(u16, vars, 0x7a) = 0xffff;
        }
        VarAt(f32, vars, 0x50) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(f32, vars, 0x54);
        VarAt(u32, vars, 0x58) = 0;
        VarAt(u32, vars, 0x5c) = 0;
        VarAt(u8, vars, 0xf9) = 0;
        VarAt(u8, vars, 0xf8) = 0;
        VarAt(void*, vars, 0x4c) = Shadow_Create(0.699999988079071f * VarAt(f32, vars, 0x54), 0.8999999761581421f * VarAt(f32, vars, 0x54), 0xa);
        VarAt(u32, VarAt(u8*, vars, 0x4c), 0x14) = 0x3f800000;
        VarAt(f32, VarAt(u8*, vars, 0x4c), 4) = -0.6499999761581421f * VarAt(f32, vars, 0x54);
        VarAt(u32, VarAt(u8*, vars, 0x4c), 0x10) = 0;
        VarAt(u32, VarAt(u8*, vars, 0x4c), 0x18) = 0x3f19999a;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)Atst_OnAiReset, (u16)msg != 1 ? (u8*)data : NULL);
        if (health > 0) {
            if (pathName[0] != '-') {
                u8* link = Actor_Find(pathName);
                if (link == NULL)
                    Assert_Fail("Spline != NULL", kAtstFile, 0x387);
                u8* act = VarAt(u8*, vars, 0x34);
                AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), link, *(f32*)(act + 0x90), *(f32*)(act + 0x9c),
                                  *(u32*)(act + 0x94), *(u32*)(act + 0x98), 0);
                AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 7, 0);
            }
            VarAt(s16, vars, 0x7e) = 0;
            VarAt(f32, vars, 0x9c) = 0.5f / VarAt(f32, vars, 0x54);
            VarAt(u32, vars, 0xac) = 0;
            VarAt(u32, vars, 0xb0) = *(u32*)RE_ADDR(0x005FD278);       // first event time of the walk clip
            VarAt(u8, vars, 0xfb) = 0;
            VarAt(u8, vars, 0xab) = 0;
            VarAt(void*, vars, 0x80) = AnimSystem_Load("imp_stuff/atst_walk");
            if (VarAt(void*, vars, 0x80) == NULL)
                Assert_Fail("atst->AnimationData[ANIM_TYPE_WALK] != NULL", kAtstFile, 0x396);
            VarAt(void*, vars, 0x84) = AnimSystem_Load("imp_stuff/atst_start");
            if (VarAt(void*, vars, 0x84) == NULL)
                Assert_Fail("atst->AnimationData[ANIM_TYPE_START] != NULL", kAtstFile, 0x398);
            VarAt(void*, vars, 0x88) = AnimSystem_Load("imp_stuff/atst_stop");
            if (VarAt(void*, vars, 0x88) == NULL)
                Assert_Fail("atst->AnimationData[ANIM_TYPE_STOP] != NULL", kAtstFile, 0x39a);
            VarAt(s32, vars, 0x8c) = asys_Create(VarAt(void*, VarAt(u8*, vars, 0x30), 0x18),
                                                 VarAt(void*, vars, 0x80 + VarAt(s16, vars, 0x7e) * 4));
            if (VarAt(s32, vars, 0x8c) == 0)
                Assert_Fail("atst->AnimationObjectHandle != 0", kAtstFile, 0x39c);
            VarAt(s32, vars, 0x90) = asys_EnableTrack(VarAt(s32, vars, 0x8c), 0);
            if (VarAt(s32, vars, 0x90) == 0)
                Assert_Fail("atst->AnimationHandle != 0", kAtstFile, 0x39e);
            VarAt(f32, vars, 0x94) = (f32)crt_fabs(Obj_RandSigned(64.0f));      // random start phase of the walk cycle
            f32 splineSpeed = *(f32*)(VarAt(u8*, vars, 0x34) + 0x90);
            if (splineSpeed == 0.0f || splineSpeed != splineSpeed)               // (the original's test also catches NaN)
                Assert_Fail("atst->l3dParam->SplineSpeed != 0.0f", kAtstFile, 0x3a0);
            VarAt(f32, vars, 0x98) = 1.0f / (*(f32*)(VarAt(u8*, vars, 0x34) + 0x90) * VarAt(f32, vars, 0x9c));
            asys_SetLength(VarAt(s32, vars, 0x8c), VarAt(f32, vars, 0x98));
            asys_SetTime(VarAt(s32, vars, 0x8c), 0.0f);
        } else {                                            // a wreck has no animations
            VarAt(u32, vars, 0x88) = 0;
            VarAt(u32, vars, 0x84) = 0;
            VarAt(u32, vars, 0x80) = 0;
        }
        break;
    }
    case MSG_DESTROY: {
        if (VarAt(void*, vars, 0x80) != NULL) {
            VarAt(u32, vars, 0x80) = 0;
            asys_DisableTrack(VarAt(s32, vars, 0x90));
            asys_Free(VarAt(s32, vars, 0x8c));
        }
        Atst_StopLoopSfx(vars);
        if (VarAt(void*, vars, 0x4c) != NULL)
            gsys_free(VarAt(void*, vars, 0x4c));
        if (VarAt(u16, vars, 0x7a) != 0xffff) {
            Obj_Delete(VarAt(u16, vars, 0x7a));
            VarAt(u16, vars, 0x7a) = 0xffff;
        }
        u8* a = VarAt(u8*, vars, 0x34);
        if (!(obj->flags & 0x20))
            Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), *(s32*)(a + 0xa8) != 0, a, 0, (s32*)(a + 0x70));
        else
            Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0, (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        Atst_UpdateTimers(vars, dt * 4.0f);
        switch (VarAt(u8, vars, 0xfa)) {
        case 0:
            VarAt(u8, vars, 0xfa) = 1;
            // fall through
        case 1:
            switch (VarAt(s16, vars, 0x7e)) {
            case 0:                                         // walk cycle: the clip wraps above 1.0
                L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
                AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
                VarAt(f32, vars, 0x94) = dt / VarAt(f32, vars, 0x98) + VarAt(f32, vars, 0x94);
                if (VarAt(f32, vars, 0x94) > 1.0f) {
                    VarAt(f32, vars, 0x94) = VarAt(f32, vars, 0x94) - 1.0f;
                    if (VarAt(s8, vars, 0xab) != 0)
                        Atst_SwitchAnim(vars);
                }
                Atst_AdvanceAnim(vars, dt, 0);
                break;
            case 1:                                         // stop clip: when it ends switch back to the walk clip (3)
                L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
                AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
                VarAt(f32, vars, 0x94) = dt / VarAt(f32, vars, 0x98) + VarAt(f32, vars, 0x94);
                if (VarAt(f32, vars, 0x94) > 1.0f) {
                    VarAt(f32, vars, 0x94) = VarAt(f32, vars, 0x94) - 1.0f;
                    VarAt(u8, vars, 0xab) = 3;
                    Atst_SwitchAnim(vars);
                }
                Atst_AdvanceAnim(vars, dt, 0);
                break;
            case 2:                                         // start clip: plays once, then the path parameters apply
                if (VarAt(f32, vars, 0x94) < 1.0f) {
                    VarAt(f32, vars, 0x94) = dt / VarAt(f32, vars, 0x98) + VarAt(f32, vars, 0x94);
                    if (VarAt(f32, vars, 0x94) >= 1.0f) {
                        VarAt(f32, vars, 0x94) = 1.0f;
                        AiMove_SetPathParams(VarAt(AiRec*, vars, 0x38), VarAt(u32, vars, 0xa0), VarAt(u8, vars, 0xa9),
                                             VarAt(u8, vars, 0xaa), VarAt(u8, vars, 0xa8), VarAt(u32, vars, 0xa4));
                    } else if (VarAt(f32, vars, 0x94) < 0.25f) {    // (the walker only moves during the first quarter)
                        L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
                        AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
                        Atst_AdvanceAnim(vars, dt, 0);
                    }
                } else {
                    AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
                    if (VarAt(s8, vars, 0xab) != 0)
                        Atst_SwitchAnim(vars);
                }
                break;
            default: break;
            }
            asys_SetTime(VarAt(s32, vars, 0x8c), VarAt(f32, vars, 0x94) * VarAt(f32, vars, 0x98));
            Atst_SelectTarget(vars, dt);
            Atst_UpdateMove(vars, dt);
            if (Atst_UpdateFollowLeader(vars) == 1)
                Ai_UpdateGun(VarAt(AiRec*, vars, 0x38), dt, 0, 0);
            break;
        case 3:                                             // gone
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (*(s32*)(VarAt(u8*, vars, 0x34) + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u8, vars, 0xf9) = 0;
        } else {
            VarAt(u8, vars, 0xf9) = VarAt(u8, vars, 0xf9) + g_FrameTicks;
            if (VarAt(u8, vars, 0xf9) > 0x14) {             // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        if (Model_IsVisible(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x50))) {
            if (VarAt(s8, vars, 0xfa) != 2) {
                // line of sight from the camera to a point just behind the walker: hidden walkers keep their animation frozen
                // (volatile: the original rounds the point to f32 before subtracting the camera position)
                volatile f32 x = VarAt(f32, vars, 0) - VarAt(f32, vars, 0xc) * VarAt(f32, vars, 0x54) * 0.30000001192092896f;
                volatile f32 y = VarAt(f32, vars, 4) - VarAt(f32, vars, 0x54) * 2.5999999046325684f;
                volatile f32 z = VarAt(f32, vars, 8) - VarAt(f32, vars, 0x14) * VarAt(f32, vars, 0x54) * 0.30000001192092896f;
                HalVec3 from, delta;
                u8* cam = *(u8**)RE_ADDR(0x00705004);
                from.x = *(f32*)(cam + 0x4c);
                from.y = *(f32*)(cam + 0x50);
                from.z = *(f32*)(cam + 0x54);
                delta.x = x - from.x;
                delta.y = y - from.y;
                delta.z = z - from.z;
                if (World_LineOfSight(&from, &delta, g_HeightCache, NULL) == 0)
                    asys_Apply(VarAt(s32, vars, 0x8c));
                // head: pitch -+0x5c about X, yaw +0x58 about Y, composed onto its node matrix
                HalMatrix* m = (HalMatrix*)(VarAt(u8*, vars, 0x3c) + 0x1c);
                HalMatrix rot, node;
                hal_MtxSetRotX(&rot, -VarAt(f32, vars, 0x5c));
                hal_MtxRotateY(&rot, VarAt(f32, vars, 0x58));
                hal_MemCopy(&node, m, 0x30);
                hal_MtxMul(&node, &rot, m);
                // chin guns: recoil +0x68 (8 units per unit) along Z
                m = (HalMatrix*)(VarAt(u8*, vars, 0x40) + 0x1c);
                u8* info = VarAt(u8*, vars, 0x48);
                Obj_NodeMatrixBegin(m, info);
                hal_MtxAddTranslation(m, 0.0f, 0.0f, VarAt(f32, vars, 0x68) * 8.0f);
                Obj_NodeMatrixEnd(m, info);
            }
            if (VarAt(u8, vars, 0xf8) != 0)
                snd3d_SetEmitter((u8*)vars + 0xb4, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x64);
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x54));
            Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x50));
        } else {
            if (VarAt(u8, vars, 0xf8) != 0)
                snd3d_SetEmitter((u8*)vars + 0xb4, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x64);
            Model_ReleaseSphereSlot(VarAt(ModelInst*, vars, 0x30));
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x54));
        }
        if (VarAt(void*, vars, 0x4c) != NULL)
            Shadow_Draw(args[2], args[0], (ObjFrame*)vars, VarAt(void*, vars, 0x4c));
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (VarAt(s8, vars, 0xfa) == 2) {                   // shooting at the wreck: sparks or a small explosion at the hit point
            if (hit->pos != NULL) {
                // The original recomputes the size as "state == 2 ? 0.15 : 0.4" here, so the 0.4 and the
                // smoke-puff branch behind "state != 2" below are dead.
                f32 size = VarAt(s8, vars, 0xfa) == 2 ? 0.15000000596046448f : 0.4000000059604645f;
                if (hit->type == 0xc) {
                    Sfx_SpawnBurningWreck((HalVec3*)hit->pos, 0xffff, size, 0);
                } else if (VarAt(s8, vars, 0xfa) != 2) {
                    HalVec3 at;
                    Sfx_BacktrackPos((f32*)hit->pos, NULL, &at.x, 0.2f);
                    Sfx_SpawnSmokePuff(&at, 0.05f, 0.2f);
                    Explosion_Spawn(&at, 0.2f);
                } else {
                    Explosion_Spawn((HalVec3*)hit->pos, size);
                }
            }
        } else {
            Sfx_SpawnImpactByType((u8*)data);
        }
        if (Ai_GetHealth(ai) > 0) {
            Atst_PlaySfx_21_A((HalVec3*)vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                Atst_SwapModel(vars);
                if (VarAt(void*, vars, 0x4c) != NULL)
                    gsys_free(VarAt(void*, vars, 0x4c));
                VarAt(u32, vars, 0x4c) = 0;
                Node_Remove(VarAt(u16, vars, 0x72), obj);
                Node_Remove(VarAt(u16, vars, 0x76), obj);
                if (VarAt(u16, vars, 0x78) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x78), obj);
                List_Insert(g_ObjLists[10], obj);             // (the node id is dropped)
                u8* a = VarAt(u8*, vars, 0x34);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                if (VarAt(u16, vars, 0x7a) != 0xffff) {
                    Obj_Delete(VarAt(u16, vars, 0x7a));
                    VarAt(u16, vars, 0x7a) = 0xffff;
                }
                Atst_StopLoopSfx(vars);
            }
        }
        if ((u16)hit->sourceId != 0xffff)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 9: {
        u8* d = (u8*)data;
        switch ((s8)d[0x18]) {
        case 1:                                             // new path parameters, applied when the start clip ends
            VarAt(u8, vars, 0xa9) = d[9];
            VarAt(u8, vars, 0xaa) = d[0xa];
            VarAt(u8, vars, 0xa8) = d[8];
            VarAt(u32, vars, 0xa4) = *(u32*)(d + 4);
            VarAt(u32, vars, 0xa0) = *(u32*)d;
            VarAt(u8, vars, 0xab) = 1;
            break;
        case 2: {                                           // new walking speed
            f32 speed = *(f32*)d;
            if (speed == 0.0f || speed != speed)
                Assert_Fail("ev->Kind.Speed.Now != 0.0f", kAtstFile, 0x50a);
            VarAt(f32, vars, 0x98) = 1.0f / (*(f32*)d * VarAt(f32, vars, 0x9c));
            asys_SetLength(VarAt(s32, vars, 0x8c), VarAt(f32, vars, 0x98));
            break;
        }
        case 3:
            VarAt(u8, vars, 0xab) = 2;
            break;
        case 8:                                             // side change
            if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x72), obj);
                VarAt(u16, vars, 0x72) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x76), obj);
                VarAt(u16, vars, 0x76) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x78) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x78), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa4) != 0)
                        VarAt(u16, vars, 0x78) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(VarAt(AiRec*, vars, 0x38), (s16)side);
            }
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
RE_HOOK(0x00492BC0, Atst_Handler);
