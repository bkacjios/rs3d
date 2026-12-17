// Object type Turret (original src/Objects/GunTurret.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x0049F2C8: one-shot positional sound 0x26
__attribute__((noinline)) void __cdecl Turret_PlaySfx_26(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x26, 0x7F, 0x5A);
}
RE_HOOK(0x0049F2C8, Turret_PlaySfx_26);

// 0x0049F2F0: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl Turret_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7F, 0x50);
}
RE_HOOK(0x0049F2F0, Turret_PlaySfx_2a);

// 0x0049F318: stops the looping sound emitter
__attribute__((noinline)) void __cdecl Turret_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xd2, 0x8c);
}
RE_HOOK(0x0049F318, Turret_StopLoopSfx);

// 0x004A02F4: signed XZ angle
__attribute__((noinline)) f32 __cdecl Turret_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004A02F4, Turret_SignedAngleXZ);

// 0x004A0399: signed pitch angle
__attribute__((noinline)) f32 __cdecl Turret_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004A0399, Turret_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x0049FEA5: target selection with the turret's sight mode (actor +0x94, second mode 6 = unchanged); the attack state
// (+0x72) is set to 1 whether or not a target was found.
__attribute__((noinline)) void __cdecl Turret_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt(u8*, vars, 0x34);
    Ai_SelectTarget(VarAt(void*, vars, 0x38), *(s32*)(actor + 0x94), 6, dt);
    VarAt(u16, vars, 0x72) = 1;
}
RE_HOOK(0x0049FEA5, Turret_SelectTarget);

// 0x004A0588: hit flash timer (+0x7c) and its ramp (+0x80)
__attribute__((noinline)) void __cdecl Turret_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt(f32, vars, 0x7c), &VarAt(f32, vars, 0x80), dt);
}
RE_HOOK(0x004A0588, Turret_UpdateTimers);

// 0x004A03FC: loop (+0xd2 = running, +0xd0 = 0x2000, emitter at +0x8c)
__attribute__((noinline)) void __cdecl Turret_StartLoopSfx_27(void* vars)
{
    if (VarAt(u8, vars, 0xd2) == 0) {
        VarAt(u8, vars, 0xd2) = 1;
        VarAt(u16, vars, 0xd0) = 0x2000;
        Obj_StartLoopSfx(vars, 0x8c, 8.0f, 0.1f, 7, 0x27, 0x64, 0x28);
    }
}
RE_HOOK(0x004A03FC, Turret_StartLoopSfx_27);

// 0x0049F4A4: AI gun callback for the second barrel: locator "a", wobble, and fire weapon type 0 when the aim allows.
// Always returns 0.
__attribute__((noinline)) s32 __cdecl Turret_AimGun_B(GameObj* obj, s32 which)
{
    (void)which;
    static const f32 kSpread[3] = {2.0f, 2.0f, 4.0f};
    void* vars = obj->mem;
    ObjFrame gun;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a")), 0, &gun, NULL, 0);
    Ai_Wobble(VarAt(void*, vars, 0x38), &gun, 0);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 0, &gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 15.0f, 0.5f, 0x16, 0x7f, 0x28);
    }
    return 0;
}
RE_HOOK(0x0049F4A4, Turret_AimGun_B);

static const char kTurretFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GunTurret.c";
#define g_TurretMuzzleY RE_ARRAY(0x005FE1F8, f32)   // per turret type (+0x70): height factor of the aim point
#define g_TurretPitchHi RE_ARRAY(0x005FE210, f32)   // per type, stride 2 floats: allowed pitch up (degrees)
#define g_TurretPitchLo RE_ARRAY(0x005FE214, f32)   // same stride: allowed pitch down (stored as a limit on -pitch)

// 0x0049F345: AI gun callback of the standard twin turret: two barrels "a_b" (sub 0 and 1), both must be aimed to fire
// (weapon type 2). Fires the second barrel with target flag 0. Always returns 0.
__attribute__((noinline)) s32 __cdecl Turret_AimGun_A(GameObj* obj)
{
    void* vars = obj->mem;
    static const f32 kSpread[3] = {2.0f, 2.0f, 4.0f};
    ObjFrame gunA, gunB;
    HalMatrix m;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 0, &gunA, &m, 0);
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 1, &gunB, &m, 1);
    Ai_Wobble(VarAt(void*, vars, 0x38), &gunA, 0);
    Ai_Wobble(VarAt(void*, vars, 0x38), &gunB, 1);
    f32 delayA, delayB;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunA, 0, &delayA) == 1 &&
        AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunB, 0, &delayB) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunA, kSpread, 1, 10.0f, delayA);
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunB, kSpread, 0, 10.0f, delayB);
        VarAt(f32, vars, 0x7c) = 0.0f;
        Obj_PlaySfx3D(((HalVec3*)(vars)), 18.0f, 0.5f, 0x16, 0x7f, 0x28);
    }
    return 0;
}
RE_HOOK(0x0049F345, Turret_AimGun_A);

// Fires the heavy shell(s) of Turret_AimGun_C / D from the two barrels "a_b". With `twin` (actor flag) both barrels fire
// per call, otherwise they alternate (+0x74 toggles). A shell can carry a message (actor flag `sendMsg`).
static void Turret_FireShells(void* vars, ObjFrame* f0, ObjFrame* f1, bool twin, bool sendMsg, const ShellInit* init,
                              bool shockwave)
{
    void* ai = VarAt(void*, vars, 0x38);
    u16 first = 0xffff, second = 0xffff;
    f32 delay0, delay1;
    if (!twin) {
        if (AiMove_GunAimSpeed(ai, f0, 0, &delay0) == 1) {
            first = Ai_FireWeapon(ai, 0xb, f0, NULL, 0, 5.0f, delay0);
            if (shockwave)
                Shockwave_SpawnType(&f0->pos, -0x80);
        }
        if (AiMove_GunAimSpeed(ai, f1, 0, &delay1) == 1) {
            second = Ai_FireWeapon(ai, 0xb, f1, NULL, 0, 5.0f, delay1);
            if (shockwave)
                Shockwave_SpawnType(&f1->pos, -0x80);
        }
    } else {
        VarAt(u16, vars, 0x74) ^= 1;
        ObjFrame* f = VarAt(u16, vars, 0x74) == 0 ? f1 : f0;
        f32 delay;
        if (AiMove_GunAimSpeed(ai, f, 0, &delay) == 1) {
            first = Ai_FireWeapon(ai, 0xb, f, NULL, 0, 5.0f, delay);
            if (shockwave)
                Shockwave_SpawnType(&f->pos, -0x80);
        }
    }
    if (sendMsg) {
        if (first != 0xffff)
            msg_SendToList(first, 10, ((ShellInit*)(init)));
        if (second != 0xffff)
            msg_SendToList(second, 10, ((ShellInit*)(init)));
    }
    if (first != 0xffff || second != 0xffff)
        Obj_PlaySfx3D(((HalVec3*)(vars)), 19.0f, 0.5f, 0x30, 0x7f, 0x28);
}

// 0x0049F557: artillery turret (type 1) gun callback. Only while the leader (target) is below 1/4 of the actor's height
// value (+0xd0) and the ammo counter (+0xc0 by difficulty) is positive: ammo drops by 1 (2 without the actor flag
// +0xc4), the barrels fire shells (weapon 0xb) with shockwaves. Returns 1 when the ammo ran out.
__attribute__((noinline)) s32 __cdecl Turret_AimGun_C(GameObj* obj)
{
    void* vars = obj->mem;
    u8* actor = VarAt(u8*, vars, 0x34);
    f32 leaderBuf[12];
    f32* leader = AiGroup_GetLeaderPos(VarAt(void*, vars, 0x38), leaderBuf);
    s32 result = 0;
    if (leader[1] <= *(f32*)(actor + 0xd0) * 0.25f) {
        s32* ammo = ((s32*)(actor + 0xc0 + g_Difficulty * 4));
        if (*ammo > 0) {
            *ammo = *ammo - (2 - (*(s32*)(actor + 0xc4) != 0));
            result = *ammo < 1;
            ShellInit init;
            init.type = 0;
            init.leader = AiGroup_GetLeader(VarAt(void*, vars, 0x38));
            init.life = ((f32)(*(s32*)(actor + 0xcc + g_Difficulty * 4))) * 0.033333335f;
            init.p8 = 0.0f;
            init.pC = 0.0f;
            init.minusOne = -1.0f;
            init.mode = 2;
            ObjFrame f0, f1;
            HalMatrix m;
            Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 0, &f0, &m, 0);
            Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 1, &f1, &m, 1);
            Ai_Wobble(VarAt(void*, vars, 0x38), &f0, 0);
            Ai_Wobble(VarAt(void*, vars, 0x38), &f1, 1);
            Turret_FireShells(vars, &f0, &f1, *(s32*)(actor + 0xc4) != 0, *(s32*)(actor + 0xc8) != 0, &init, true);
        }
    }
    return result;
}
RE_HOOK(0x0049F557, Turret_AimGun_C);

// 0x0049F97A: gun callback of the type 4 turret. Actor +0xc0 == 0: plain twin cannons (like A). Otherwise like C
// (ammo at +0xc4, height value +0xd4, flags +0xc8/+0xcc, life +0xd0) but without shockwaves. Always returns 0.
__attribute__((noinline)) s32 __cdecl Turret_AimGun_D(GameObj* obj)
{
    void* vars = obj->mem;
    u8* actor = VarAt(u8*, vars, 0x34);
    static const f32 kSpread[3] = {2.0f, 2.0f, 4.0f};
    ObjFrame f0, f1;
    HalMatrix m;
    if (*(s32*)(actor + 0xc0) == 0) {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 0, &f0, &m, 0);
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 1, &f1, &m, 1);
        Ai_Wobble(VarAt(void*, vars, 0x38), &f0, 0);
        Ai_Wobble(VarAt(void*, vars, 0x38), &f1, 1);
        f32 d0, d1;
        if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &f0, 0, &d0) == 1 &&
            AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &f1, 0, &d1) == 1) {
            Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &f0, kSpread, 1, 10.0f, d0);
            Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &f1, kSpread, 0, 10.0f, d1);
            Obj_PlaySfx3D(((HalVec3*)(vars)), 18.0f, 0.5f, 0x16, 0x7f, 0x28);
        }
    } else {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(VarAt(void*, vars, 0x38), leaderBuf);
        s32* ammo = ((s32*)(actor + 0xc4 + g_Difficulty * 4));
        if (leader[1] <= *(f32*)(actor + 0xd4) * 0.25f && *ammo > 0) {
            *ammo = *ammo - (2 - (*(s32*)(actor + 0xc8) != 0));
            ShellInit init;
            init.type = 0;
            init.leader = AiGroup_GetLeader(VarAt(void*, vars, 0x38));
            init.life = ((f32)(*(s32*)(actor + 0xd0 + g_Difficulty * 4))) * 0.033333335f;
            init.p8 = 0.0f;
            init.pC = 0.0f;
            init.minusOne = -1.0f;
            init.mode = 2;
            Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 0, &f0, &m, 0);
            Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 1, &f1, &m, 1);
            Ai_Wobble(VarAt(void*, vars, 0x38), &f0, 0);
            Ai_Wobble(VarAt(void*, vars, 0x38), &f1, 1);
            Turret_FireShells(vars, &f0, &f1, *(s32*)(actor + 0xc8) != 0, *(s32*)(actor + 0xcc) != 0, &init, false);
        }
    }
    return 0;
}
RE_HOOK(0x0049F97A, Turret_AimGun_D);

// 0x0049EFDE: AI reset. State +0x72 is 3 (dead) when the AI has no health, else 0. The gun callback depends on the
// turret type (+0x70): 1 artillery (C), 3 (B), 4 (D), others (A).
__attribute__((noinline)) void __cdecl Turret_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    if (Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)),
                      VarAt(void*, vars, 0x34)) < 1)
        VarAt(u16, vars, 0x72) = 3;
    else
        VarAt(u16, vars, 0x72) = 0;
    VarAt(u32, vars, 0x84) = 0;
    VarAt(f32, vars, 0x7c) = 1.0f;
    VarAt(f32, vars, 0x80) = 0.0f;
    VarAt(u16, vars, 0x74) = 0;
    VarAt(u32, vars, 0x78) = *(u32*)(VarAt(u8*, vars, 0x34) + 0x9c + g_Difficulty * 4);
    if (VarAt(f32, vars, 0x78) <= 0.0f)
        Assert_Fail("turret->TrackingSpeed > 0.0f", kTurretFile, 0xa7);
    u8* a = VarAt(u8*, vars, 0x34);
    Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(a + 0x98 + g_Difficulty * 4), *(f32*)(a + 0xa0 + g_Difficulty * 4),
                  *(f32*)(a + 0xa4 + g_Difficulty * 4), *(f32*)(a + 0xa8 + g_Difficulty * 4));
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0x8c));
    a = VarAt(u8*, vars, 0x34);
    void* cb;
    f32 p1, p2;
    switch (VarAt(s16, vars, 0x70)) {
    case 1: cb = ((void*)(Turret_AimGun_C)); p1 = 5.0f; p2 = 50.0f; break;
    case 3: cb = ((void*)(Turret_AimGun_B)); p1 = 10.0f; p2 = 15.0f; break;
    case 4: cb = ((void*)(Turret_AimGun_D)); p1 = 10.0f; p2 = 50.0f; break;
    default: cb = ((void*)(Turret_AimGun_A)); p1 = 10.0f; p2 = 15.0f; break;
    }
    Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0xac), *(s32*)(a + 0xb0), *(s32*)(a + 0xb4), *(s32*)(a + 0xb8), cb, 0,
                p1, p2, *(s32*)(a + 0xbc + g_Difficulty * 4));
}
RE_HOOK(0x0049EFDE, Turret_OnAiReset);

// 0x0049FED5: aims the turret at the leader. Yaw +0x5c / pitch +0x60 are stored 180 degrees offset (the model faces
// -Z); the frame's forward vector is rotated by them just long enough to ask the group code whether to follow.
// Turn rate +0x78, the aim point is lifted by g_TurretMuzzleY[type] * +0x54. Pitch is limited per type; the turn loop
// sound runs while turning faster than 10 degrees.
__attribute__((noinline)) void __cdecl Turret_UpdateMove(void* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FE1D8)));   // (0, 0, 1)
    HalVec3 savedFwd = {VarAt(f32, vars, 0xc), VarAt(f32, vars, 0x10), VarAt(f32, vars, 0x14)};
    HalMatrix tilt;
    hal_MtxSetRotX(&tilt, VarAt(f32, vars, 0x60));
    hal_MtxRotateY(&tilt, VarAt(f32, vars, 0x5c) + 180.0f);
    hal_MtxTransformPoint(&tilt, &savedFwd, ((HalVec3*)(((u8*)(vars)) + 0xc)));
    bool follow = AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1 && AiGroup_UpdateFormation(VarAt(void*, vars, 0x38)) == 1;
    VarAt(f32, vars, 0xc) = savedFwd.x;
    VarAt(f32, vars, 0x10) = savedFwd.y;
    VarAt(f32, vars, 0x14) = savedFwd.z;
    if (!follow)
        return;
    f32 leaderBuf[12];
    f32* leader = AiGroup_GetLeaderPos(VarAt(void*, vars, 0x38), leaderBuf);
    f32 steer[3];
    AiMove_SteerToward(vars, leader, VarAt(s16, vars, 0x70) == 1 ? 5.0f : 10.0f, steer);
    HalMatrix m, inv;
    Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
    hal_MtxInverse(&inv, &m);
    HalVec3 cur, dir, axis;
    hal_MtxTransformPoint(&inv, ((HalVec3*)(steer)), &cur);
    cur.y = g_TurretMuzzleY[VarAt(s16, vars, 0x70)] * VarAt(f32, vars, 0x54) + cur.y;
    hal_VecNormalizeTo(&dir, &cur);
    hal_MtxSetRotX(&m, VarAt(f32, vars, 0x60) + 180.0f);
    hal_MtxRotateY(&m, VarAt(f32, vars, 0x5c));
    hal_MtxTransformPoint(&m, kForward, &cur);
    f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
    if (angle <= 0.001f) {
        Turret_StopLoopSfx(vars);
        return;
    }
    bool slow = angle <= 10.0f;
    if (dt * 30.0f * VarAt(f32, vars, 0x78) < angle)
        angle = dt * 30.0f * VarAt(f32, vars, 0x78);
    hal_VecCross(&axis, &cur, &dir);
    hal_VecNormalize(&axis);
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, &axis, angle);
    hal_QuatRotateVector(&q, &cur, &dir);
    axis.x = dir.x;
    axis.y = 0.0f;
    axis.z = dir.z;
    angle = Turret_SignedAngleXZ(kForward, &axis);
    hal_MtxSetRotY(&m, -angle + 180.0f);
    hal_MtxTransformPoint(&m, &dir, &axis);
    axis.x = 0.0f;
    VarAt(f32, vars, 0x5c) = angle + 180.0f;
    VarAt(f32, vars, 0x60) = Turret_SignedAnglePitch(kForward, &axis) + 180.0f;
    s32 type = VarAt(s16, vars, 0x70);
    f32* pitch = &VarAt(f32, vars, 0x60);
    if ((*pitch) <= 180.0f) {
        if (-(*pitch) < g_TurretPitchLo[type * 2])
            (*pitch) = -g_TurretPitchLo[type * 2];
    } else if (g_TurretPitchHi[type * 2] < 360.0f - (*pitch)) {
        (*pitch) = 360.0f - g_TurretPitchHi[type * 2];
    }
    if (slow)
        Turret_StopLoopSfx(vars);
    else
        Turret_StartLoopSfx_27(vars);
}
RE_HOOK(0x0049FED5, Turret_UpdateMove);

// 0x004A0452: swaps in the wreck model by turret type (+0x70) and rebuilds its matrix from the actor's scale (+0x28..),
// rotation (+0x1c..) and the object position.
__attribute__((noinline)) void __cdecl Turret_SwapModel(void* vars)
{
    Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
    const char* name;
    switch (VarAt(s16, vars, 0x70)) {
    case 2: name = "megaturdst"; break;
    case 3: name = "r_tur_dst"; break;
    case 4: name = "b_ttu_dst"; break;
    default: name = "i_gtu_hi_dst"; break;
    }
    VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(name);
    if (VarAt(ModelInst*, vars, 0x30) == NULL)
        Assert_Fail("turret->inst", kTurretFile, 0x2da);
    u8* actor = VarAt(u8*, vars, 0x34);
    HalMatrix* m = ((HalMatrix*)(VarAt(u8*, vars, 0x30) + 0x28));
    hal_MtxSetScale(m, *(f32*)(actor + 0x28), *(f32*)(actor + 0x2c), *(f32*)(actor + 0x30));
    hal_MtxRotateX(m, *(f32*)(actor + 0x1c));
    hal_MtxRotateY(m, *(f32*)(actor + 0x20));
    hal_MtxRotateZ(m, *(f32*)(actor + 0x24));
    hal_MtxAddTranslation(m, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
}
RE_HOOK(0x004A0452, Turret_SwapModel);

#define g_ScriptBytes RE_ARRAY(0x007041C0, u8)   // level script bytes; [0..5] enable the turret types (Turret_Handler update)
RE_FUNC(0x0058F4A0, u32, __fastcall, sndFXPitchBend, (u32 voice, u16 pitch));

// 0x0049D9A0: gun turrets (actor types 0x1e twin turret "i_mtu_hi", 0x28 mega turret, 0x41 "r_tur_hi", 0x42 "b_ttu_hi", every
// other type the standard "i_gtu_hi"; the wrecks are the *_dst models). Vars: +0..0x2b ObjBody, +0x30 ModelInst*, +0x34 actor
// record, +0x38 AiRec*, +0x3c / +0x40 / +0x44 body, guns and barrel nodes with their info records at +0x48 / +0x4c / +0x50,
// +0x54 model scale factor, +0x58 draw scale, +0x5c yaw, +0x60 pitch, +0x64 / +0x66 / +0x68 / +0x6a list nodes (0xffff = none;
// +0x64 is the one removed when the wreck appears, +0x6a only when actor +0x90 is set), +0x6c s32 frames out of sight, +0x70
// s16 turret type (0 standard, 1 twin, 2 mega, 3 "r_tur", 4 "b_ttu"), +0x72 s16 state (0 new, 1 active, 2 exploding, 3 wreck),
// +0x7c / +0x80 hit flash, +0x84 f32 timer, +0x88 s32 small explosions left, +0x8c loop emitter, +0xd0 pitch, +0xd2 loop
// running. A turret created with no health left is a wreck from the start (wreck model, no AI list entries).
// Messages: 1 create, 2 destroy, 3 update, 4 draw, 5 hit, 7 forward hit, 9 AI commands (8 side change, then forwarded like 7),
// 11 query (writes the actor type to data+2). Always returns 1.
s32 __cdecl Turret_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        s16 type;
        s32 health;
        const char* modelName;
        if (obj->flags & 1)
            Assert_Fail("sizeof(GTURRET_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kTurretFile, 0x325);
        switch (*(u16*)a) {
        case 0x1e: type = 1; break;
        case 0x28: type = 2; break;
        case 0x41: type = 3; break;
        case 0x42: type = 4; break;
        default: type = 0; break;
        }
        VarAt(u8*, vars, 0x34) = a;
        health = *(s32*)(a + g_Difficulty * 4 + 0x6c);
        switch (type) {
        case 1: modelName = health > 0 ? "i_mtu_hi" : "i_gtu_hi_dst"; break;
        case 2: modelName = health > 0 ? "megaturret" : "megaturdst"; break;
        case 3: modelName = health > 0 ? "r_tur_hi" : "r_tur_dst"; break;
        case 4: modelName = health > 0 ? "b_ttu_hi" : "b_ttu_dst"; break;
        default: modelName = health > 0 ? "i_gtu_hi" : "i_gtu_hi_dst"; break;
        }
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(modelName);
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("turret->inst != NULL", kTurretFile, 0x352);
        VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
        VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
        VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        f32 inv = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(f32, vars, 0x54) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, *(f32*)(a + 0x28), *(f32*)(a + 0x2c), *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        if (health > 0) {
            const char *bodyName, *gunsName, *barrelName;
            VarAt(u16, vars, 0x64) = List_Insert(g_ObjLists[14], obj);
            VarAt(u16, vars, 0x66) = List_Insert(g_ObjLists[0x17 - (*(s32*)(a + 0x8c) != 1)], obj);
            if (type > 0 && type <= 2) {                      // the twin and mega turrets: "barrels" as the barrel node
                bodyName = "top_tran";
                gunsName = "barrel_t";
                barrelName = "barrels";
            } else {
                bodyName = "top_tran";
                gunsName = "barrel_t";
                barrelName = "rohr_tra";
            }
            VarAt(void*, vars, 0x3c) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), bodyName, (void**)((u8*)vars + 0x48));
            if (VarAt(void*, vars, 0x3c) == NULL)
                Assert_Fail("turret->tnode_Body != NULL", kTurretFile, 0x380);
            VarAt(void*, vars, 0x40) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), gunsName, (void**)((u8*)vars + 0x4c));
            if (VarAt(void*, vars, 0x40) == NULL)
                Assert_Fail("turret->tnode_Guns != NULL", kTurretFile, 0x382);
            VarAt(void*, vars, 0x44) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), barrelName, (void**)((u8*)vars + 0x50));
            if (VarAt(void*, vars, 0x44) == NULL)
                Assert_Fail("turret->tnode_Barrels != NULL", kTurretFile, 0x384);
            VarAt(u16, vars, 0x68) = List_Insert(g_ObjLists[*(s32*)(a + 0x8c) != 1 ? 8 : 6], obj);
            if (*(s32*)(a + 0x90) != 0)
                VarAt(u16, vars, 0x6a) = List_Insert(g_ObjLists[0xd - (*(s32*)(a + 0x8c) != 1)], obj);
            else
                VarAt(u16, vars, 0x6a) = 0xffff;
        } else {
            List_Insert(g_ObjLists[10], obj);                 // a wreck: only the list of dead things (the node id is dropped)
        }
        VarAt(f32, vars, 0x58) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(f32, vars, 0x54);
        VarAt(s16, vars, 0x70) = type;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)Turret_OnAiReset, NULL);
        VarAt(u32, vars, 0x5c) = 0;
        VarAt(u32, vars, 0x60) = 0;
        VarAt(u32, vars, 0x6c) = 0;
        VarAt(u8, vars, 0xd2) = 0;
        break;
    }
    case MSG_DESTROY: {
        u8* a;
        Turret_StopLoopSfx(vars);
        a = VarAt(u8*, vars, 0x34);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), 0, a, 0, (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        VarAt(f32, vars, 0x84) = VarAt(f32, vars, 0x84) - dt;
        switch (VarAt(s16, vars, 0x72)) {
        case 0:
            Turret_SelectTarget(vars, 10.0f);
            break;
        case 1: {
            s32 scriptIndex = 0;
            switch (VarAt(s16, vars, 0x70)) {
            case 0: scriptIndex = 0; break;
            case 1: scriptIndex = 1; break;
            case 2: scriptIndex = 2; break;
            case 3: scriptIndex = 4; break;
            case 4: scriptIndex = 5; break;
            default: break;
            }
            if (g_ScriptBytes[scriptIndex] == 1) {
                Turret_SelectTarget(vars, dt);
                Turret_UpdateMove(vars, dt);
                // The forward vector (+0xc) is turned by pitch and yaw (+180: the model faces -Z) just for the range check
                // of the AI, then restored.
                HalVec3 saved = *(HalVec3*)((u8*)vars + 0xc);
                HalMatrix m;
                hal_MtxSetRotX(&m, VarAt(f32, vars, 0x60));
                hal_MtxRotateY(&m, VarAt(f32, vars, 0x5c) + 180.0f);
                hal_MtxTransformPoint(&m, &saved, (HalVec3*)((u8*)vars + 0xc));
                u8 inRange = Ai_TargetInPlayerRange(VarAt(AiRec*, vars, 0x38));
                *(HalVec3*)((u8*)vars + 0xc) = saved;
                if (inRange != 0)
                    Ai_UpdateGun(VarAt(AiRec*, vars, 0x38), dt, 0, 0);
            }
            break;
        }
        case 2:                                               // blowing up: small explosions until the counter runs out
            VarAt(f32, vars, 0x84) = VarAt(f32, vars, 0x84) - dt;   // (the timer is reduced twice per frame in this state)
            if (!(VarAt(f32, vars, 0x84) > 0.0)) {
                VarAt(f32, vars, 0x84) = ((f32)(crt_fabs(Obj_RandSigned(800.0f)) + 0.10000000149011612));
                HalVec3 pos;
                pos.x = Obj_RandSigned(400.0f) * 4.0f + VarAt(f32, vars, 0);
                pos.y = ((f32)((double)VarAt(f32, vars, 4) - crt_fabs(Obj_RandSigned(320.0f) * 4.0f)));
                pos.z = Obj_RandSigned(400.0f) * 4.0f + VarAt(f32, vars, 8);
                Explosion_SpawnSmall(&pos);
                Turret_PlaySfx_2a((HalVec3*)vars);
                VarAt(s32, vars, 0x88) = VarAt(s32, vars, 0x88) - 1;
                if (VarAt(s32, vars, 0x88) <= 0) {
                    Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x58) * 3.0f);
                    Shockwave_Spawn((HalVec3*)vars);
                    Turret_PlaySfx_26((HalVec3*)vars);
                    VarAt(s16, vars, 0x72) = 3;
                    Turret_SwapModel(vars);
                    obj->inst = NULL;
                    Node_Remove(VarAt(u16, vars, 0x64), obj);
                    s32 count = VarAt(s16, vars, 0x70) != 2 ? crt_rand() % 4 + 3 : crt_rand() % 3 + 5;
                    for (s32 i = 0; i < count; i++) {
                        HalVec3 p, v;
                        Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x58) / 2.0f, 0x3c, 0, 0);
                        p.x = p.x + VarAt(f32, vars, 0);
                        p.y = p.y + VarAt(f32, vars, 4);
                        p.z = p.z + VarAt(f32, vars, 8);
                        Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                        if (VarAt(s16, vars, 0x70) != 2) {
                            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
                            f32 life = ((f32)(crt_fabs(Obj_RandSigned(42.66666793823242f)) + 2.0));
                            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                            Sfx_SpawnDebris(&p, &v, spin, life, scale);
                        } else {
                            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(128.0f)) + 0.5));
                            f32 life = ((f32)(crt_fabs(Obj_RandSigned(25.600000381469727f)) + 3.0));
                            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(8.0f)) + 18.0));
                            Sfx_SpawnDebris(&p, &v, spin, life, scale);
                        }
                    }
                }
            }
            break;
        default: break;
        }
        if (VarAt(s16, vars, 0x70) != 1)
            Turret_UpdateTimers(vars, dt * 4.0f);
        if (L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(s32, vars, 0x6c) = 0;
        } else {
            VarAt(s32, vars, 0x6c) = VarAt(s32, vars, 0x6c) + g_FrameTicks;
            if (VarAt(s32, vars, 0x6c) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        if (VarAt(s16, vars, 0x72) != 3) {
            // the three moving nodes: body (yaw), guns (pitch) and barrels (recoil), see Obj_NodeMatrixBegin
            HalMatrix* m = (HalMatrix*)(VarAt(u8*, vars, 0x3c) + 0x1c);
            u8* info = VarAt(u8*, vars, 0x48);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateY(m, VarAt(f32, vars, 0x5c));
            Obj_NodeMatrixEnd(m, info);
            m = (HalMatrix*)(VarAt(u8*, vars, 0x40) + 0x1c);
            info = VarAt(u8*, vars, 0x4c);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateX(m, VarAt(f32, vars, 0x60));
            Obj_NodeMatrixEnd(m, info);
            m = (HalMatrix*)(VarAt(u8*, vars, 0x44) + 0x1c);
            info = VarAt(u8*, vars, 0x50);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxAddTranslation(m, 0.0f, 0.0f, VarAt(f32, vars, 0x80) * 4.0f);
            Obj_NodeMatrixEnd(m, info);
        }
        if (VarAt(u8, vars, 0xd2) != 0) {
            snd3d_SetEmitter((u8*)vars + 0x8c, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 100);
            u16 pitch = VarAt(u16, vars, 0xd0);
            sndFXPitchBend(sndCheckEmitter((u8*)vars + 0x8c), pitch);
        }
        Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x58));
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            Sfx_SpawnImpactByType((u8*)data);
            Turret_PlaySfx_2a((HalVec3*)vars);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                Turret_StopLoopSfx(vars);
                VarAt(s16, vars, 0x72) = 2;
                VarAt(u32, vars, 0x84) = 0;
                VarAt(s32, vars, 0x88) = crt_rand() % 3 + 3;
                if (g_CurrentLevel != 0x11)
                    Sfx_SpawnSmokeEmitter((HalVec3*)vars, (s16)0xffff, 1.6f, 0.7f, 1.2f, 1.5f);
                Node_Remove(VarAt(u16, vars, 0x66), obj);
                Node_Remove(VarAt(u16, vars, 0x68), obj);
                if (VarAt(u16, vars, 0x6a) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x6a), obj);
                List_Insert(g_ObjLists[10], obj);             // (the node id is dropped)
                u8* a = VarAt(u8*, vars, 0x34);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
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
        if (d[0x18] == 8 && Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) > 0) {      // side change
            u32 side = *(u32*)d;
            Node_Remove(VarAt(u16, vars, 0x66), obj);
            VarAt(u16, vars, 0x66) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
            Node_Remove(VarAt(u16, vars, 0x68), obj);
            VarAt(u16, vars, 0x68) = List_Insert(g_ObjLists[side != 1 ? 9 : 7], obj);
            if (VarAt(u16, vars, 0x6a) != 0xffff) {
                Node_Remove(VarAt(u16, vars, 0x6a), obj);
                if (*(s32*)(VarAt(u8*, vars, 0x34) + 0x90) != 0)
                    VarAt(u16, vars, 0x6a) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
            }
            Ai_SetMode(VarAt(AiRec*, vars, 0x38), (s16)side);
        }
        Ai_ForwardHit(obj, data);
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    case 0xb:
        *(u16*)((u8*)data + 2) = *(u16*)VarAt(u8*, vars, 0x34);
        return 1;
    default: break;
    }
    return 1;
}
RE_HOOK(0x0049D9A0, Turret_Handler);
