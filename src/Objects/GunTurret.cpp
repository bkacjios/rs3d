// Object type Turret (original src/Objects/GunTurret.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x0049F2C8: one-shot positional sound 0x26
void __cdecl Turret_PlaySfx_26(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x26, 0x7F, 0x5A);
}
RE_HOOK(0x0049F2C8, Turret_PlaySfx_26);

// 0x0049F2F0: one-shot positional sound 0x2a
void __cdecl Turret_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7F, 0x50);
}
RE_HOOK(0x0049F2F0, Turret_PlaySfx_2a);

// 0x0049F318: stops the looping sound emitter
void __cdecl Turret_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xd2, 0x8c);
}
RE_HOOK(0x0049F318, Turret_StopLoopSfx);

// 0x004A02F4: signed XZ angle
f32 __cdecl Turret_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004A02F4, Turret_SignedAngleXZ);

// 0x004A0399: signed pitch angle
f32 __cdecl Turret_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004A0399, Turret_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x0049FEA5: target selection with the turret's sight mode (actor +0x94, second mode 6 = unchanged); the attack state
// (+0x72) is set to 1 whether or not a target was found.
void __cdecl Turret_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt<u8*>(vars, 0x34);
    Ai_SelectTarget(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0x94), 6, dt);
    VarAt<u16>(vars, 0x72) = 1;
}
RE_HOOK(0x0049FEA5, Turret_SelectTarget);

// 0x004A0588: hit flash timer (+0x7c) and its ramp (+0x80)
void __cdecl Turret_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt<f32>(vars, 0x7c), &VarAt<f32>(vars, 0x80), dt);
}
RE_HOOK(0x004A0588, Turret_UpdateTimers);

// 0x004A03FC: loop (+0xd2 = running, +0xd0 = 0x2000, emitter at +0x8c)
void __cdecl Turret_StartLoopSfx_27(void* vars)
{
    if (VarAt<u8>(vars, 0xd2) == 0) {
        VarAt<u8>(vars, 0xd2) = 1;
        VarAt<u16>(vars, 0xd0) = 0x2000;
        Obj_StartLoopSfx(vars, 0x8c, 8.0f, 0.1f, 7, 0x27, 0x64, 0x28);
    }
}
RE_HOOK(0x004A03FC, Turret_StartLoopSfx_27);

// 0x0049F4A4: AI gun callback for the second barrel: locator "a", wobble, and fire weapon type 0 when the aim allows.
// Always returns 0.
s32 __cdecl Turret_AimGun_B(GameObj* obj, s32 which)
{
    (void)which;
    static const f32 kSpread[3] = {2.0f, 2.0f, 4.0f};
    void* vars = obj->mem;
    ObjFrame gun;
    Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a"), 0, &gun, nullptr, 0);
    Ai_Wobble(VarAt<void*>(vars, 0x38), &gun, 0);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt<void*>(vars, 0x38), 0, &gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 15.0f, 0.5f, 0x16, 0x7f, 0x28);
    }
    return 0;
}
RE_HOOK(0x0049F4A4, Turret_AimGun_B);

static const char kTurretFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GunTurret.c";
#define g_TurretMuzzleY RE_ARRAY(0x005FE1F8, f32)   // per turret type (+0x70): height factor of the aim point
#define g_TurretPitchHi RE_ARRAY(0x005FE210, f32)   // per type, stride 2 floats: allowed pitch up (degrees)
#define g_TurretPitchLo RE_ARRAY(0x005FE214, f32)   // same stride: allowed pitch down (stored as a limit on -pitch)

// Message 10 sent to the artillery shells of the turrets (types 1 and 4).
struct TurretShotInit {
    u16 type;      // 0
    u16 leader;    // group leader's object id
    f32 life;      // actor ammo value / 30
    u32 zero8;
    u32 zeroC;
    f32 minusOne;  // -1.0
    u8 mode;       // 2
    u8 pad[3];
};

// 0x0049F345: AI gun callback of the standard twin turret: two barrels "a_b" (sub 0 and 1), both must be aimed to fire
// (weapon type 2). Fires the second barrel with target flag 0. Always returns 0.
s32 __cdecl Turret_AimGun_A(GameObj* obj)
{
    void* vars = obj->mem;
    static const f32 kSpread[3] = {2.0f, 2.0f, 4.0f};
    ObjFrame gunA, gunB;
    HalMatrix m;
    Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), 0, &gunA, &m, 0);
    Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), 1, &gunB, &m, 1);
    Ai_Wobble(VarAt<void*>(vars, 0x38), &gunA, 0);
    Ai_Wobble(VarAt<void*>(vars, 0x38), &gunB, 1);
    f32 delayA, delayB;
    if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gunA, 0, &delayA) == 1 &&
        AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gunB, 0, &delayB) == 1) {
        Ai_FireWeapon(VarAt<void*>(vars, 0x38), 2, &gunA, kSpread, 1, 10.0f, delayA);
        Ai_FireWeapon(VarAt<void*>(vars, 0x38), 2, &gunB, kSpread, 0, 10.0f, delayB);
        VarAt<f32>(vars, 0x7c) = 0.0f;
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 18.0f, 0.5f, 0x16, 0x7f, 0x28);
    }
    return 0;
}
RE_HOOK(0x0049F345, Turret_AimGun_A);

// Fires the heavy shell(s) of Turret_AimGun_C / D from the two barrels "a_b". With `twin` (actor flag) both barrels fire
// per call, otherwise they alternate (+0x74 toggles). A shell can carry a message (actor flag `sendMsg`).
static void Turret_FireShells(void* vars, ObjFrame* f0, ObjFrame* f1, bool twin, bool sendMsg, const TurretShotInit* init,
                              bool shockwave)
{
    void* ai = VarAt<void*>(vars, 0x38);
    u16 first = 0xffff, second = 0xffff;
    f32 delay0, delay1;
    if (!twin) {
        if (AiMove_GunAimSpeed(ai, f0, 0, &delay0) == 1) {
            first = Ai_FireWeapon(ai, 0xb, f0, nullptr, 0, 5.0f, delay0);
            if (shockwave)
                Shockwave_SpawnType(&f0->pos, -0x80);
        }
        if (AiMove_GunAimSpeed(ai, f1, 0, &delay1) == 1) {
            second = Ai_FireWeapon(ai, 0xb, f1, nullptr, 0, 5.0f, delay1);
            if (shockwave)
                Shockwave_SpawnType(&f1->pos, -0x80);
        }
    } else {
        VarAt<u16>(vars, 0x74) ^= 1;
        ObjFrame* f = VarAt<u16>(vars, 0x74) == 0 ? f1 : f0;
        f32 delay;
        if (AiMove_GunAimSpeed(ai, f, 0, &delay) == 1) {
            first = Ai_FireWeapon(ai, 0xb, f, nullptr, 0, 5.0f, delay);
            if (shockwave)
                Shockwave_SpawnType(&f->pos, -0x80);
        }
    }
    if (sendMsg) {
        if (first != 0xffff)
            msg_SendToList(first, 10, const_cast<TurretShotInit*>(init));
        if (second != 0xffff)
            msg_SendToList(second, 10, const_cast<TurretShotInit*>(init));
    }
    if (first != 0xffff || second != 0xffff)
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 19.0f, 0.5f, 0x30, 0x7f, 0x28);
}

// 0x0049F557: artillery turret (type 1) gun callback. Only while the leader (target) is below 1/4 of the actor's height
// value (+0xd0) and the ammo counter (+0xc0 by difficulty) is positive: ammo drops by 1 (2 without the actor flag
// +0xc4), the barrels fire shells (weapon 0xb) with shockwaves. Returns 1 when the ammo ran out.
s32 __cdecl Turret_AimGun_C(GameObj* obj)
{
    void* vars = obj->mem;
    u8* actor = VarAt<u8*>(vars, 0x34);
    f32 leaderBuf[12];
    f32* leader = AiGroup_GetLeaderPos(VarAt<void*>(vars, 0x38), leaderBuf);
    s32 result = 0;
    if (leader[1] <= *(f32*)(actor + 0xd0) * 0.25f) {
        s32* ammo = reinterpret_cast<s32*>(actor + 0xc0 + g_Difficulty * 4);
        if (*ammo > 0) {
            *ammo = *ammo - (2 - (*(s32*)(actor + 0xc4) != 0));
            result = *ammo < 1;
            TurretShotInit init;
            init.type = 0;
            init.leader = AiGroup_GetLeader(VarAt<void*>(vars, 0x38));
            init.life = static_cast<f32>(*(s32*)(actor + 0xcc + g_Difficulty * 4)) * 0.033333335f;
            init.zero8 = 0;
            init.zeroC = 0;
            init.minusOne = -1.0f;
            init.mode = 2;
            ObjFrame f0, f1;
            HalMatrix m;
            Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), 0, &f0, &m, 0);
            Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), 1, &f1, &m, 1);
            Ai_Wobble(VarAt<void*>(vars, 0x38), &f0, 0);
            Ai_Wobble(VarAt<void*>(vars, 0x38), &f1, 1);
            Turret_FireShells(vars, &f0, &f1, *(s32*)(actor + 0xc4) != 0, *(s32*)(actor + 0xc8) != 0, &init, true);
        }
    }
    return result;
}
RE_HOOK(0x0049F557, Turret_AimGun_C);

// 0x0049F97A: gun callback of the type 4 turret. Actor +0xc0 == 0: plain twin cannons (like A). Otherwise like C
// (ammo at +0xc4, height value +0xd4, flags +0xc8/+0xcc, life +0xd0) but without shockwaves. Always returns 0.
s32 __cdecl Turret_AimGun_D(GameObj* obj)
{
    void* vars = obj->mem;
    u8* actor = VarAt<u8*>(vars, 0x34);
    static const f32 kSpread[3] = {2.0f, 2.0f, 4.0f};
    ObjFrame f0, f1;
    HalMatrix m;
    if (*(s32*)(actor + 0xc0) == 0) {
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), 0, &f0, &m, 0);
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), 1, &f1, &m, 1);
        Ai_Wobble(VarAt<void*>(vars, 0x38), &f0, 0);
        Ai_Wobble(VarAt<void*>(vars, 0x38), &f1, 1);
        f32 d0, d1;
        if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &f0, 0, &d0) == 1 &&
            AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &f1, 0, &d1) == 1) {
            Ai_FireWeapon(VarAt<void*>(vars, 0x38), 2, &f0, kSpread, 1, 10.0f, d0);
            Ai_FireWeapon(VarAt<void*>(vars, 0x38), 2, &f1, kSpread, 0, 10.0f, d1);
            Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 18.0f, 0.5f, 0x16, 0x7f, 0x28);
        }
    } else {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(VarAt<void*>(vars, 0x38), leaderBuf);
        s32* ammo = reinterpret_cast<s32*>(actor + 0xc4 + g_Difficulty * 4);
        if (leader[1] <= *(f32*)(actor + 0xd4) * 0.25f && *ammo > 0) {
            *ammo = *ammo - (2 - (*(s32*)(actor + 0xc8) != 0));
            TurretShotInit init;
            init.type = 0;
            init.leader = AiGroup_GetLeader(VarAt<void*>(vars, 0x38));
            init.life = static_cast<f32>(*(s32*)(actor + 0xd0 + g_Difficulty * 4)) * 0.033333335f;
            init.zero8 = 0;
            init.zeroC = 0;
            init.minusOne = -1.0f;
            init.mode = 2;
            Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), 0, &f0, &m, 0);
            Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), 1, &f1, &m, 1);
            Ai_Wobble(VarAt<void*>(vars, 0x38), &f0, 0);
            Ai_Wobble(VarAt<void*>(vars, 0x38), &f1, 1);
            Turret_FireShells(vars, &f0, &f1, *(s32*)(actor + 0xc8) != 0, *(s32*)(actor + 0xcc) != 0, &init, false);
        }
    }
    return 0;
}
RE_HOOK(0x0049F97A, Turret_AimGun_D);

// 0x0049EFDE: AI reset. State +0x72 is 3 (dead) when the AI has no health, else 0. The gun callback depends on the
// turret type (+0x70): 1 artillery (C), 3 (B), 4 (D), others (A).
void __cdecl Turret_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    if (Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(VarAt<u8*>(vars, 0x34) + 0x6c),
                      VarAt<void*>(vars, 0x34)) < 1)
        VarAt<u16>(vars, 0x72) = 3;
    else
        VarAt<u16>(vars, 0x72) = 0;
    VarAt<u32>(vars, 0x84) = 0;
    VarAt<f32>(vars, 0x7c) = 1.0f;
    VarAt<f32>(vars, 0x80) = 0.0f;
    VarAt<u16>(vars, 0x74) = 0;
    VarAt<u32>(vars, 0x78) = *(u32*)(VarAt<u8*>(vars, 0x34) + 0x9c + g_Difficulty * 4);
    if (VarAt<f32>(vars, 0x78) <= 0.0f)
        Assert_Fail("turret->TrackingSpeed > 0.0f", kTurretFile, 0xa7);
    u8* a = VarAt<u8*>(vars, 0x34);
    Ai_InitWander(VarAt<void*>(vars, 0x38), *(f32*)(a + 0x98 + g_Difficulty * 4), *(f32*)(a + 0xa0 + g_Difficulty * 4),
                  *(f32*)(a + 0xa4 + g_Difficulty * 4), *(f32*)(a + 0xa8 + g_Difficulty * 4));
    Ai_SetMode(VarAt<AiRec*>(vars, 0x38), *(s16*)(VarAt<u8*>(vars, 0x34) + 0x8c));
    a = VarAt<u8*>(vars, 0x34);
    void* cb;
    f32 p1, p2;
    switch (VarAt<s16>(vars, 0x70)) {
    case 1: cb = reinterpret_cast<void*>(Turret_AimGun_C); p1 = 5.0f; p2 = 50.0f; break;
    case 3: cb = reinterpret_cast<void*>(Turret_AimGun_B); p1 = 10.0f; p2 = 15.0f; break;
    case 4: cb = reinterpret_cast<void*>(Turret_AimGun_D); p1 = 10.0f; p2 = 50.0f; break;
    default: cb = reinterpret_cast<void*>(Turret_AimGun_A); p1 = 10.0f; p2 = 15.0f; break;
    }
    Ai_SetupGun(VarAt<void*>(vars, 0x38), *(s32*)(a + 0xac), *(s32*)(a + 0xb0), *(s32*)(a + 0xb4), *(s32*)(a + 0xb8), cb, 0,
                p1, p2, *(s32*)(a + 0xbc + g_Difficulty * 4));
}
RE_HOOK(0x0049EFDE, Turret_OnAiReset);

// 0x0049FED5: aims the turret at the leader. Yaw +0x5c / pitch +0x60 are stored 180 degrees offset (the model faces
// -Z); the frame's forward vector is rotated by them just long enough to ask the group code whether to follow.
// Turn rate +0x78, the aim point is lifted by g_TurretMuzzleY[type] * +0x54. Pitch is limited per type; the turn loop
// sound runs while turning faster than 10 degrees.
void __cdecl Turret_UpdateMove(void* vars, f32 dt)
{
    HalVec3* const kForward = reinterpret_cast<HalVec3*>(0x005FE1D8);   // (0, 0, 1)
    HalVec3 savedFwd = {VarAt<f32>(vars, 0xc), VarAt<f32>(vars, 0x10), VarAt<f32>(vars, 0x14)};
    HalMatrix tilt;
    hal_MtxSetRotX(&tilt, VarAt<f32>(vars, 0x60));
    hal_MtxRotateY(&tilt, VarAt<f32>(vars, 0x5c) + 180.0f);
    hal_MtxTransformPoint(&tilt, &savedFwd, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0xc));
    bool follow = AiGroup_Leave(VarAt<void*>(vars, 0x38)) == 1 && AiGroup_UpdateFormation(VarAt<void*>(vars, 0x38)) == 1;
    VarAt<f32>(vars, 0xc) = savedFwd.x;
    VarAt<f32>(vars, 0x10) = savedFwd.y;
    VarAt<f32>(vars, 0x14) = savedFwd.z;
    if (!follow)
        return;
    f32 leaderBuf[12];
    f32* leader = AiGroup_GetLeaderPos(VarAt<void*>(vars, 0x38), leaderBuf);
    f32 steer[3];
    AiMove_SteerToward(vars, leader, VarAt<s16>(vars, 0x70) == 1 ? 5.0f : 10.0f, steer);
    HalMatrix m, inv;
    Frame_ToMatrix(&m, static_cast<ObjFrame*>(vars), 1.0f);
    hal_MtxInverse(&inv, &m);
    HalVec3 cur, dir, axis;
    hal_MtxTransformPoint(&inv, reinterpret_cast<HalVec3*>(steer), &cur);
    cur.y = g_TurretMuzzleY[VarAt<s16>(vars, 0x70)] * VarAt<f32>(vars, 0x54) + cur.y;
    hal_VecNormalizeTo(&dir, &cur);
    hal_MtxSetRotX(&m, VarAt<f32>(vars, 0x60) + 180.0f);
    hal_MtxRotateY(&m, VarAt<f32>(vars, 0x5c));
    hal_MtxTransformPoint(&m, kForward, &cur);
    f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
    if (angle <= 0.001f) {
        Turret_StopLoopSfx(vars);
        return;
    }
    bool slow = angle <= 10.0f;
    if (dt * 30.0f * VarAt<f32>(vars, 0x78) < angle)
        angle = dt * 30.0f * VarAt<f32>(vars, 0x78);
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
    VarAt<f32>(vars, 0x5c) = angle + 180.0f;
    VarAt<f32>(vars, 0x60) = Turret_SignedAnglePitch(kForward, &axis) + 180.0f;
    s32 type = VarAt<s16>(vars, 0x70);
    f32& pitch = VarAt<f32>(vars, 0x60);
    if (pitch <= 180.0f) {
        if (-pitch < g_TurretPitchLo[type * 2])
            pitch = -g_TurretPitchLo[type * 2];
    } else if (g_TurretPitchHi[type * 2] < 360.0f - pitch) {
        pitch = 360.0f - g_TurretPitchHi[type * 2];
    }
    if (slow)
        Turret_StopLoopSfx(vars);
    else
        Turret_StartLoopSfx_27(vars);
}
RE_HOOK(0x0049FED5, Turret_UpdateMove);

// 0x004A0452: swaps in the wreck model by turret type (+0x70) and rebuilds its matrix from the actor's scale (+0x28..),
// rotation (+0x1c..) and the object position.
void __cdecl Turret_SwapModel(void* vars)
{
    Model_FreeInst(VarAt<ModelInst*>(vars, 0x30));
    const char* name;
    switch (VarAt<s16>(vars, 0x70)) {
    case 2: name = "megaturdst"; break;
    case 3: name = "r_tur_dst"; break;
    case 4: name = "b_ttu_dst"; break;
    default: name = "i_gtu_hi_dst"; break;
    }
    VarAt<ModelInst*>(vars, 0x30) = Model_CreateInst(name);
    if (VarAt<ModelInst*>(vars, 0x30) == nullptr)
        Assert_Fail("turret->inst", kTurretFile, 0x2da);
    u8* actor = VarAt<u8*>(vars, 0x34);
    HalMatrix* m = reinterpret_cast<HalMatrix*>(VarAt<u8*>(vars, 0x30) + 0x28);
    hal_MtxSetScale(m, *(f32*)(actor + 0x28), *(f32*)(actor + 0x2c), *(f32*)(actor + 0x30));
    hal_MtxRotateX(m, *(f32*)(actor + 0x1c));
    hal_MtxRotateY(m, *(f32*)(actor + 0x20));
    hal_MtxRotateZ(m, *(f32*)(actor + 0x24));
    hal_MtxAddTranslation(m, VarAt<f32>(vars, 0), VarAt<f32>(vars, 4), VarAt<f32>(vars, 8));
}
RE_HOOK(0x004A0452, Turret_SwapModel);
