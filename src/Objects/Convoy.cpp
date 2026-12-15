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

// 0x00499F77: engine loop (+0xce = running, +0xcc = 0x2000, emitter at +0x88); three variants by +0xcf
void __cdecl Convoy_StartLoopSfx_4c(void* vars)
{
    VarAt<u8>(vars, 0xce) = 1;
    VarAt<u16>(vars, 0xcc) = 0x2000;
    switch (VarAt<u8>(vars, 0xcf)) {
    case 0: Obj_StartLoopSfx(vars, 0x88, 5.0f, 0.4f, 0xf, 0x4c, 0x50, 0); break;
    case 1: Obj_StartLoopSfx(vars, 0x88, 5.0f, 0.1f, 0xf, 0x4c, 0x50, 0); break;
    case 2: Obj_StartLoopSfx(vars, 0x88, 8.0f, 0.6f, 0xf, 0x4c, 0x78, 0); break;
    }
}
RE_HOOK(0x00499F77, Convoy_StartLoopSfx_4c);

// 0x0049ADB6: second loop, state and emitter live in the block at ai+0x1a8 (flag +0x46, 0x2000 at +0x44, emitter at
// +0); for variants 0..2 of +0xcf (all identical)
void __cdecl Convoy_StartLoopSfx_4b(void* vars)
{
    u8* p = VarAt<u8*>(VarAt<u8*>(vars, 0x38), 0x1a8);
    if (p[0x46] == 0) {
        p[0x46] = 1;
        VarAt<u16>(p, 0x44) = 0x2000;
        switch (VarAt<u8>(vars, 0xcf)) {
        case 0:
        case 1:
        case 2: Obj_StartLoopSfxAt(p, vars, 8.0f, 0.1f, 7, 0x4b, 0x7f, 0x28); break;
        }
    }
}
RE_HOOK(0x0049ADB6, Convoy_StartLoopSfx_4b);

// 0x00499F44: stops the loop kept in the block at ai+0x1a8 (flag +0x46, emitter at +0)
void __cdecl Convoy_StopLoopSfx_A(void* vars)
{
    u8* p = VarAt<u8*>(VarAt<u8*>(vars, 0x38), 0x1a8);
    Obj_StopLoopSfx(p, 0x46, 0);
}
RE_HOOK(0x00499F44, Convoy_StopLoopSfx_A);

// 0x0049A040: stops the engine loop (flag +0xce, emitter +0x88)
void __cdecl Convoy_StopLoopSfx_B(void* vars) { Obj_StopLoopSfx(vars, 0xce, 0x88); }
RE_HOOK(0x0049A040, Convoy_StopLoopSfx_B);

// 0x004987AB: one-shot sound 0x21 by car type (+0x99): 0 or 1, other values are silent
void __cdecl Convoy_PlaySfx_21(void* vars)
{
    HalVec3* pos = static_cast<HalVec3*>(vars);
    switch (VarAt<u8>(vars, 0x99)) {
    case 0: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7d, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7d, 0x50); break;
    }
}
RE_HOOK(0x004987AB, Convoy_PlaySfx_21);

// 0x00499E1A: one-shot by variant (+0xcf): 0 and 1 play 0x21, 2 plays 0x22
void __cdecl Convoy_PlaySfx_21_22(void* vars)
{
    HalVec3* pos = static_cast<HalVec3*>(vars);
    switch (VarAt<u8>(vars, 0xcf)) {
    case 0: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7d, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7d, 0x50); break;
    case 2: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x22, 0x7d, 0x50); break;
    }
}
RE_HOOK(0x00499E1A, Convoy_PlaySfx_21_22);

// 0x00499EAF: one-shot sound 0x2a for variants 0..2 (+0xcf, identical)
void __cdecl Convoy_PlaySfx_2a(void* vars)
{
    HalVec3* pos = static_cast<HalVec3*>(vars);
    switch (VarAt<u8>(vars, 0xcf)) {
    case 0:
    case 1:
    case 2: Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x78, 0x50); break;
    }
}
RE_HOOK(0x00499EAF, Convoy_PlaySfx_2a);

// 0x0049B336: hover bob (phase +0x80, rate +0x84, amplitude actor +0xa4)
void __cdecl Convoy_UpdateSpin(void* vars, f32 dt) { Obj_UpdateHoverSpin(vars, dt, 0x80, 0x84, 0xa4); }
RE_HOOK(0x0049B336, Convoy_UpdateSpin);

// 0x00498820: level reset hook, clears the type's static state word
#define g_ConvoyLevelState RE_GLOBAL(0x0064C3F0, u32)
void __cdecl Convoy_ResetLevel() { g_ConvoyLevelState = 0; }
RE_HOOK(0x00498820, Convoy_ResetLevel);

// Per car type (vars +0xcf) fire parameters of the Convoy guns: spread vector and an extra argument (always 10)
struct ConvoyGunTable {
    f32 spread[3];
    f32 arg;
};
#define g_ConvoyGuns RE_ARRAY(0x005FDBA0, ConvoyGunTable)

// Shared body of the Convoy gun callbacks A/B/D: fires `weaponType` from locator "a"; the sound differs.
static s32 Convoy_AimGunCommon(GameObj* obj, s32 weaponType, f32 maxDis, f32 comp, u8 maxVol)
{
    void* vars = obj->mem;
    ObjFrame gun;
    Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a"), 0, &gun, nullptr, 0);
    u8 car = VarAt<u8>(vars, 0xcf);
    f32 turn = *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xdc);
    if (turn != 0.0f)
        Ai_TurnToLeader(VarAt<void*>(vars, 0x38), &gun, g_ConvoyGuns[car].arg, turn);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 0, &delay) == 1) {
        VarAt<u32>(vars, 0xdc) = 0;
        Ai_FireWeapon(VarAt<void*>(vars, 0x38), weaponType, &gun, g_ConvoyGuns[car].spread, 1, g_ConvoyGuns[car].arg, delay);
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), maxDis, comp, 0x48, maxVol, 0x28);
    }
    return 0;
}

// 0x0049A06D / 0x0049A199 / 0x0049A445: AI gun callbacks (weapon types 0, 2, 0). The pointer to the second per-car
// block read first by the original is unused.
s32 __cdecl Convoy_AimGun_A(GameObj* obj, s32 which) { (void)which; return Convoy_AimGunCommon(obj, 0, 18.0f, 0.5f, 0x6e); }
RE_HOOK(0x0049A06D, Convoy_AimGun_A);
s32 __cdecl Convoy_AimGun_B(GameObj* obj, s32 which) { (void)which; return Convoy_AimGunCommon(obj, 2, 18.0f, 0.4f, 0x6e); }
RE_HOOK(0x0049A199, Convoy_AimGun_B);
s32 __cdecl Convoy_AimGun_D(GameObj* obj, s32 which) { (void)which; return Convoy_AimGunCommon(obj, 0, 19.0f, 0.5f, 0x78); }
RE_HOOK(0x0049A445, Convoy_AimGun_D);

// Per car type (vars +0xcf, stride 0x50) tables of the two turret guns: aim offset of the target (x,y,z per gun), yaw
// and pitch limits, and the recoil slide of the barrel.
struct ConvoyTurretTable {
    f32 aimOfs[2][3];
    f32 yawMax[2];
    f32 yawMin[2];
    f32 pitchMax[2];
    f32 pitchMin[2];
    f32 recoil[2];
    f32 pad[4];
};
#define g_ConvoyTurrets RE_ARRAY(0x005FDBF0, ConvoyTurretTable)
static const char kConvoyFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Convoy.c";

s32 __cdecl Convoy_AimGun_C(GameObj* obj, s32 which);

// 0x00499AE0: AI reset. Clears both turrets (yaw +0x64[i], pitch +0x6c[i], speed scale +0xdc[i] = 1.0, recoil +0xe4[i]),
// +0xd8 = move speed, +0xd4 = tracking speed by difficulty (both must be positive), then arms the guns by car type
// (+0xcf): 0 -> A, 1 -> B, 2 -> D on gun 0 plus C on gun 1.
void __cdecl Convoy_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    u8* a = VarAt<u8*>(vars, 0x34);
    VarAt<u8>(vars, 0xd1) = 0;
    for (int i = 0; i < 2; i++) {
        VarAt<u32>(vars, 0x64 + i * 4) = 0;
        VarAt<u32>(vars, 0x6c + i * 4) = 0;
        VarAt<u32>(vars, 0xdc + i * 4) = 0x3f800000;
        VarAt<u32>(vars, 0xe4 + i * 4) = 0;
    }
    VarAt<u16>(vars, 0xd2) = 0;
    VarAt<u32>(vars, 0xd8) = *(u32*)(VarAt<u8*>(vars, 0x34) + 0x90);
    if (VarAt<f32>(vars, 0xd8) <= 0.0f)
        Assert_Fail("convoy->MoveSpeed > 0.0f", kConvoyFile, 0xfc);
    Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(VarAt<u8*>(vars, 0x34) + 0x6c), VarAt<void*>(vars, 0x34));
    Ai_SetMode(VarAt<AiRec*>(vars, 0x38), *(s16*)(VarAt<u8*>(vars, 0x34) + 0xa8));
    VarAt<u32>(vars, 0xd4) = *(u32*)(VarAt<u8*>(vars, 0x34) + 0xc0 + g_Difficulty * 4);
    if (VarAt<f32>(vars, 0xd4) <= 0.0f)
        Assert_Fail("convoy->TrackingSpeed > 0.0f", kConvoyFile, 0x102);
    a = VarAt<u8*>(vars, 0x34);
    Ai_InitWander(VarAt<void*>(vars, 0x38), *(f32*)(a + 0xb8 + g_Difficulty * 4), *(f32*)(a + 0xbc + g_Difficulty * 4),
                  *(f32*)(a + 0xc4 + g_Difficulty * 4), *(f32*)(a + 0xc8 + g_Difficulty * 4));
    u8 car = VarAt<u8>(vars, 0xcf);
    void* ai = VarAt<void*>(vars, 0x38);
    u8* act = VarAt<u8*>(vars, 0x34);
    s32 g0 = *(s32*)(act + 0xcc), g1 = *(s32*)(act + 0xd0), g2 = *(s32*)(act + 0xd4), g3 = *(s32*)(act + 0xd8);
    if (car == 0) {
        Ai_SetupGun(ai, g0, g1, g2, g3, reinterpret_cast<void*>(Convoy_AimGun_A), 0, g_ConvoyGuns[car].arg, 15.0f, 0);
    } else if (car == 1) {
        Ai_SetupGun(ai, g0, g1, g2, g3, reinterpret_cast<void*>(Convoy_AimGun_B), 0, g_ConvoyGuns[car].arg, 15.0f, 0);
    } else if (car == 2) {
        Ai_SetupGun(ai, g0, g1, g2, g3, reinterpret_cast<void*>(Convoy_AimGun_D), 0, g_ConvoyGuns[car].arg, 15.0f, 0);
        Ai_SetupGun(ai, g0, g1, g2, g3, reinterpret_cast<void*>(Convoy_AimGun_C), 1, g_ConvoyGuns[3].arg, 15.0f, 0);
    }
}
RE_HOOK(0x00499AE0, Convoy_OnAiReset);

// 0x0049A2C5: twin gun callback (type 2 cars, gun 1): locators "a_b" 0 and 1; both barrels turn toward the leader at
// the actor's turn rate (+0xdc by difficulty) and fire together (weapon 0) when the aim check passes.
s32 __cdecl Convoy_AimGun_C(GameObj* obj, s32 which)
{
    (void)which;
    void* vars = obj->mem;
    ObjFrame gunA, gunB;
    HalMatrix m;
    Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), 0, &gunA, &m, 0);
    Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), 1, &gunB, &m, 1);
    f32 turn = *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xdc);
    if (turn != 0.0f) {
        Ai_TurnToLeader(VarAt<void*>(vars, 0x38), &gunA, g_ConvoyGuns[3].arg, turn);
        Ai_TurnToLeader(VarAt<void*>(vars, 0x38), &gunB, g_ConvoyGuns[3].arg, turn);
    }
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gunA, 1, &delay) == 1) {
        VarAt<u32>(vars, 0xe0) = 0;
        Ai_FireWeapon(VarAt<void*>(vars, 0x38), 0, &gunA, g_ConvoyGuns[3].spread, 1, g_ConvoyGuns[3].arg, delay);
        Ai_FireWeapon(VarAt<void*>(vars, 0x38), 0, &gunB, g_ConvoyGuns[3].spread, 0, g_ConvoyGuns[3].arg, delay);
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 18.0f, 0.3f, 0x1d, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x0049A2C5, Convoy_AimGun_C);

// 0x0049A67E: turret tracking, once per gun i (0, 1): turns yaw +0x64[i] / pitch +0x6c[i] toward the leader (offset by
// the car's aim table), limited by the rate +0xd4 * 30 deg/s and the per-type yaw / pitch limits (hitting a limit stops
// the motor sound); with no target both return to zero.
void __cdecl Convoy_UpdateMove(void* vars, f32 dt)
{
    HalVec3* const kFwd = reinterpret_cast<HalVec3*>(0x005FDB38);   // (0, 0, 1)
    u8 car = VarAt<u8>(vars, 0xcf);
    for (s32 i = 0; i < 2; i++) {
        f32* yaw = &VarAt<f32>(vars, 0x64 + i * 4);
        f32* pitch = &VarAt<f32>(vars, 0x6c + i * 4);
        if (Ai_HasTarget(VarAt<void*>(vars, 0x38)) == 1 && Ai_TargetInRange(VarAt<void*>(vars, 0x38)) == 1) {
            u8 targetBuf[0x30];
            f32* target = Ai_GetTargetFrame(VarAt<void*>(vars, 0x38), reinterpret_cast<f32*>(targetBuf));
            HalMatrix m, inv;
            Frame_ToMatrix(&m, static_cast<ObjFrame*>(vars), 1.0f);
            hal_MtxInverse(&inv, &m);
            HalVec3 local, dir, cur;
            hal_MtxTransformPoint(&inv, reinterpret_cast<HalVec3*>(target), &local);
            const ConvoyTurretTable& t = g_ConvoyTurrets[car];
            local.x = t.aimOfs[i][0] * VarAt<f32>(vars, 0x60) + local.x;
            local.y = t.aimOfs[i][1] * VarAt<f32>(vars, 0x60) + local.y;
            local.z = t.aimOfs[i][2] * VarAt<f32>(vars, 0x60) + local.z;
            hal_VecNormalizeTo(&dir, &local);
            hal_MtxSetRotX(&m, *pitch);
            hal_MtxRotateY(&m, *yaw);
            hal_MtxTransformPoint(&m, kFwd, &cur);
            f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
            if (angle <= 0.001f) {
                Convoy_StopLoopSfx_A(vars);
                continue;
            }
            bool startSfx = false;
            if (angle > 10.0f)
                startSfx = true;
            if (dt * 30.0f * VarAt<f32>(vars, 0xd4) < angle)
                angle = dt * 30.0f * VarAt<f32>(vars, 0xd4);
            HalVec3 axis;
            hal_VecCross(&axis, &cur, &dir);
            hal_VecNormalize(&axis);
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &cur, &dir);
            axis.x = dir.x;
            axis.y = 0.0f;
            axis.z = dir.z;
            angle = Convoy_SignedAngleXZ(kFwd, &axis);
            hal_MtxSetRotY(&m, -angle);
            hal_MtxTransformPoint(&m, &dir, &axis);
            axis.x = 0.0f;
            *yaw = angle;
            *pitch = Convoy_SignedAnglePitch(kFwd, &axis);
            if (!(*yaw <= t.yawMax[i])) {
                *yaw = t.yawMax[i];
                startSfx = false;
            } else if (*yaw < t.yawMin[i]) {
                *yaw = t.yawMin[i];
                startSfx = false;
            }
            if (!(*pitch <= t.pitchMax[i])) {
                *pitch = t.pitchMax[i];
                startSfx = false;
            } else if (*pitch < t.pitchMin[i]) {
                *pitch = t.pitchMin[i];
                startSfx = false;
            }
            if (startSfx)
                Convoy_StartLoopSfx_4b(vars);
        } else {
            HalMatrix m;
            hal_MtxSetRotX(&m, *pitch);
            hal_MtxRotateY(&m, *yaw);
            HalVec3 cur, dir, axis;
            hal_MtxTransformPoint(&m, kFwd, &cur);
            f32 angle = Math_Acos(hal_VecDot(kFwd, &cur)) * 57.29578f;
            if (angle <= 0.001f) {
                Convoy_StopLoopSfx_A(vars);
                continue;
            }
            if (angle > 10.0f)
                Convoy_StartLoopSfx_4b(vars);
            if (dt * 30.0f * VarAt<f32>(vars, 0xd4) < angle)
                angle = dt * 30.0f * VarAt<f32>(vars, 0xd4);
            hal_VecCross(&axis, &cur, kFwd);
            hal_VecNormalize(&axis);
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &cur, &dir);
            axis.x = dir.x;
            axis.y = 0.0f;
            axis.z = dir.z;
            angle = Convoy_SignedAngleXZ(kFwd, &axis);
            hal_MtxSetRotY(&m, -angle);
            hal_MtxTransformPoint(&m, &dir, &axis);
            axis.x = 0.0f;
            *yaw = angle;
            *pitch = Convoy_SignedAnglePitch(kFwd, &axis);
        }
    }
}
RE_HOOK(0x0049A67E, Convoy_UpdateMove);

// 0x0049AFA0: rebuilds the two turret node matrices (nodes at +0x3c[i], their info at +0x4c[i]: yaw about Y) and the
// two barrel node matrices (nodes +0x44[i], info +0x54[i]: slide back by recoil +0xe4[i] * table, then pitch about X).
void __cdecl Convoy_UpdateDrawFrames(void* vars)
{
    u8 car = VarAt<u8>(vars, 0xcf);
    for (s32 i = 0; i < 2; i++) {
        if (VarAt<u8*>(vars, 0x3c + i * 4) != nullptr) {
            HalMatrix* m = reinterpret_cast<HalMatrix*>(VarAt<u8*>(vars, 0x3c + i * 4) + 0x1c);
            u8* info = VarAt<u8*>(vars, 0x4c + i * 4);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateY(m, VarAt<f32>(vars, 0x64 + i * 4));
            Obj_NodeMatrixEnd(m, info);
        }
        if (VarAt<u8*>(vars, 0x44 + i * 4) != nullptr) {
            HalMatrix* m = reinterpret_cast<HalMatrix*>(VarAt<u8*>(vars, 0x44 + i * 4) + 0x1c);
            u8* info = VarAt<u8*>(vars, 0x54 + i * 4);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxAddTranslation(m, -VarAt<f32>(vars, 0xe4 + i * 4) * g_ConvoyTurrets[car].recoil[i], 0.0f, 0.0f);
            hal_MtxRotateX(m, VarAt<f32>(vars, 0x6c + i * 4));
            Obj_NodeMatrixEnd(m, info);
        }
    }
}
RE_HOOK(0x0049AFA0, Convoy_UpdateDrawFrames);
