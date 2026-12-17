// Object type AttackCraft (original src/Objects/AttackCraft.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x00496ABC: stops the looping sound emitter
__attribute__((noinline)) void __cdecl AttackCraft_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xf8, 0xb4);
}
RE_HOOK(0x00496ABC, AttackCraft_StopLoopSfx);

// 0x00497AED: signed XZ angle
f32 __cdecl AttackCraft_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x00497AED, AttackCraft_SignedAngleXZ);

// 0x00497B92: signed pitch angle
f32 __cdecl AttackCraft_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x00497B92, AttackCraft_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x00497BF5: two hit flash timers (+0xa4[i], ramp +0xac[i])
__attribute__((noinline)) void __cdecl AttackCraft_UpdateTimers(void* vars, f32 dt)
{
    for (int i = 0; i < 2; i++)
        Obj_StepFlashTimer(&VarAt(f32, vars, 0xa4 + i * 4), &VarAt(f32, vars, 0xac + i * 4), dt);
}
RE_HOOK(0x00497BF5, AttackCraft_UpdateTimers);

// Per craft type pitch offsets added to the follow tilt (0x5FD8C8 + type * 0x60, two floats used)
#define g_AttackCraftTilt RE_ARRAY(0x005FD8C8, f32)

// 0x00497022: formation following of the two wing guns. Only craft types 0 and 1 (vars +0x99) follow; the tilt of
// gun i is vars +0x7c[i] plus the type's table entry, the yaw is vars +0x74[i].
__attribute__((noinline)) void __cdecl AttackCraft_UpdateFollowLeader(void* vars, f32 dt)
{
    u8 type = VarAt(u8, vars, 0x99);
    for (int i = 0; i < 2; i++) {
        if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1) {
            u8 saved[0x30];
            memcpy(saved, vars, sizeof saved);
            u8 followed = 0;
            u8 t = VarAt(u8, vars, 0x99);
            Obj_TiltFrameForFollow(vars, saved, VarAt(f32, vars, 0x7c + i * 4) + g_AttackCraftTilt[type * 0x18 + i],
                                   VarAt(f32, vars, 0x74 + i * 4));
            if (t <= 1) {
                followed = AiGroup_UpdateFollow(VarAt(void*, vars, 0x38));
                if (followed == 1) {
                    switch (i) {
                    case 0: Ai_UpdateGun(VarAt(void*, vars, 0x38), dt, 0, 0); break;
                    case 1: Ai_UpdateGun(VarAt(void*, vars, 0x38), dt, 0, 1); break;
                    }
                }
            }
            memcpy(vars, saved, sizeof saved);
        }
    }
}
RE_HOOK(0x00497022, AttackCraft_UpdateFollowLeader);

// 0x00496A15: engine loop of craft types 0 and 1 (+0xf8 = running, +0xf9 = volume 0x78, emitter at +0xb4)
__attribute__((noinline)) void __cdecl AttackCraft_StartLoopSfx_4c(void* vars)
{
    u8 type = VarAt(u8, vars, 0x99);
    if (type == 0 || type == 1) {
        VarAt(u8, vars, 0xf8) = 1;
        VarAt(u8, vars, 0xf9) = 0x78;
        Obj_StartLoopSfx(vars, 0xb4, 8.0f, 0.6f, 0xf, 0x4c, 0x78, 0);
    }
}
RE_HOOK(0x00496A15, AttackCraft_StartLoopSfx_4c);

// 0x004969AB: one-shot 0x2a by craft type (+0x99) 0 or 1
__attribute__((noinline)) void __cdecl AttackCraft_PlaySfx_2a(void* vars)
{
    HalVec3* pos = ((HalVec3*)(vars));
    switch (VarAt(u8, vars, 0x99)) {
    case 0: Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x7d, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x2a, 0x7d, 0x50); break;
    }
}
RE_HOOK(0x004969AB, AttackCraft_PlaySfx_2a);

// 0x00498252: hover bob (phase +0x84, rate +0x88, amplitude actor +0xa4)
__attribute__((noinline)) void __cdecl AttackCraft_UpdateSpin(void* vars, f32 dt) { Obj_UpdateHoverSpin(vars, dt, 0x84, 0x88, 0xa4); }
RE_HOOK(0x00498252, AttackCraft_UpdateSpin);

static const char kAttackCraftFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\AttackCraft.c";

// Per craft type (vars +0x99) gun parameters, 0x20 bytes at 0x5FD858: spread of gun A, spread of gun B, speed A, speed B.
typedef struct AttackCraftGunTable AttackCraftGunTable;
struct AttackCraftGunTable {
    f32 spreadA[3];
    f32 spreadB[3];
    f32 speedA;
    f32 speedB;
};
_Static_assert(sizeof(AttackCraftGunTable) == 0x20, "AttackCraftGunTable");
#define g_AttackCraftGuns RE_ARRAY(0x005FD858, AttackCraftGunTable)
s32 __cdecl AttackCraft_AimGun_A(GameObj* obj);
s32 __cdecl AttackCraft_AimGun_B(GameObj* obj);
s32 __cdecl AttackCraft_AimGun_C(GameObj* obj);

// 0x004966CD: AI reset. Clears the wing gun state (+0x74[i], +0x7c[i], timers +0xa4[i] = 1.0, ramps +0xac[i]), +0xa0 =
// move speed and +0x9c = tracking speed by difficulty (both must be positive), then arms the guns by craft type
// (+0x99): 0 -> AimGun_A on gun 0 and AimGun_B on gun 1, 1 -> AimGun_C on gun 0.
__attribute__((noinline)) void __cdecl AttackCraft_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    u8* a = VarAt(u8*, vars, 0x34);
    VarAt(u8, vars, 0x9a) = 0;
    for (int i = 0; i < 2; i++) {
        VarAt(u32, vars, 0x74 + i * 4) = 0;
        VarAt(u32, vars, 0x7c + i * 4) = 0;
        VarAt(u32, vars, 0xa4 + i * 4) = 0x3f800000;
        VarAt(u32, vars, 0xac + i * 4) = 0;
    }
    VarAt(u8, vars, 0x9b) = 0;
    VarAt(u32, vars, 0xa0) = *(u32*)(VarAt(u8*, vars, 0x34) + 0x90);
    if (VarAt(f32, vars, 0xa0) <= 0.0f)
        Assert_Fail("acraft->MoveSpeed > 0.0f", kAttackCraftFile, 0xf1);
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)), VarAt(void*, vars, 0x34));
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xa8));
    VarAt(u32, vars, 0x9c) = *(u32*)(VarAt(u8*, vars, 0x34) + 0xc0 + g_Difficulty * 4);
    if (VarAt(f32, vars, 0x9c) <= 0.0f)
        Assert_Fail("acraft->TrackingSpeed > 0.0f", kAttackCraftFile, 0xf7);
    Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(VarAt(u8*, vars, 0x34) + 0xb8 + g_Difficulty * 4),
                  *(f32*)(VarAt(u8*, vars, 0x34) + 0xbc + g_Difficulty * 4),
                  *(f32*)(VarAt(u8*, vars, 0x34) + 0xc4 + g_Difficulty * 4),
                  *(f32*)(VarAt(u8*, vars, 0x34) + 0xc8 + g_Difficulty * 4));
    u8 type = VarAt(u8, vars, 0x99);
    if (type == 0) {
        Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0xcc), *(s32*)(a + 0xd0), *(s32*)(a + 0xd4), *(s32*)(a + 0xd8),
                    ((void*)(AttackCraft_AimGun_A)), 0, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedA, 15.0f, 0);
        Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0xcc), *(s32*)(a + 0xd0), *(s32*)(a + 0xd4), *(s32*)(a + 0xd8),
                    ((void*)(AttackCraft_AimGun_B)), 1, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedB, 15.0f, 0);
    } else if (type == 1) {
        Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0xcc), *(s32*)(a + 0xd0), *(s32*)(a + 0xd4), *(s32*)(a + 0xd8),
                    ((void*)(AttackCraft_AimGun_C)), 0, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedA, 15.0f, 0);
    }
}
RE_HOOK(0x004966CD, AttackCraft_OnAiReset);

// 0x00496AE9: type 0, gun 0: both locators "b_c" (sub 0 and 1) turn toward the leader and fire together (weapon 2) when
// both aim checks pass (the first one decides the delay of the first shot, the second that of the second).
s32 __cdecl AttackCraft_AimGun_A(GameObj* obj)
{
    void* vars = obj->mem;
    ObjFrame gunA, gunB;
    HalMatrix m;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("b_c")), 0, &gunA, &m, 0);
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("b_c")), 1, &gunB, &m, 1);
    f32 turn = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xdc);
    if (turn != 0.0f) {
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gunA, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedA, turn);
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gunB, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedA, turn);
    }
    f32 delayA, delayB;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunA, 0, &delayA) == 1 &&
        AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunB, 0, &delayB) == 1) {
        VarAt(u32, vars, 0xa4) = 0;
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunA, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].spreadA, 1,
                      g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedA, delayA);
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunB, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].spreadA, 0,
                      g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedA, delayB);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 14.0f, 0.1f, 0x1d, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x00496AE9, AttackCraft_AimGun_A);

// 0x00496D21: type 0, gun 1: one locator "a", spread B / speed B, timer +0xa8.
s32 __cdecl AttackCraft_AimGun_B(GameObj* obj)
{
    void* vars = obj->mem;
    ObjFrame gun;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a")), 0, &gun, NULL, 0);
    f32 turn = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xdc);
    if (turn != 0.0f)
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gun, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedB, turn);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 1, &delay) == 1) {
        VarAt(u32, vars, 0xa8) = 0;
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gun, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].spreadB, 1,
                      g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedB, delay);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 14.0f, 0.1f, 0x1d, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x00496D21, AttackCraft_AimGun_B);

// 0x00496E3E: type 1: locators "a" and "b" fire together (A with speed A, B with speed B); both timers reset.
s32 __cdecl AttackCraft_AimGun_C(GameObj* obj)
{
    void* vars = obj->mem;
    ObjFrame gunA, gunB;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a")), 0, &gunA, NULL, 0);
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("b")), 0, &gunB, NULL, 0);
    f32 turn = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xdc);
    if (turn != 0.0f) {
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gunA, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedA, turn);
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gunB, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedB, turn);
    }
    f32 delayA, delayB;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunA, 0, &delayA) == 1 &&
        AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunB, 0, &delayB) == 1) {
        VarAt(u32, vars, 0xa4) = 0;
        VarAt(u32, vars, 0xa8) = 0;
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunA, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].spreadA, 1,
                      g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedA, delayA);
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunB, g_AttackCraftGuns[VarAt(u8, vars, 0x99)].spreadB, 0,
                      g_AttackCraftGuns[VarAt(u8, vars, 0x99)].speedB, delayB);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 14.0f, 0.1f, 0x1d, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x00496E3E, AttackCraft_AimGun_C);

// Per craft type (vars +0x99) aiming table of the two wing guns (0x60 bytes at 0x5FD8B0): where to aim relative to the
// target (scaled by vars +0x70), the angle added to the gun angles, and the yaw / pitch limits.
typedef struct AttackCraftAimTable AttackCraftAimTable;
struct AttackCraftAimTable {
    f32 aim[2][3];      // +0x00 offset added to the target in the craft's frame
    f32 tilt[2];        // +0x18 same table as g_AttackCraftTilt (nonzero = the gun may turn all the way round)
    f32 yawMax[2];      // +0x20
    f32 yawMin[2];      // +0x28
    f32 pitchMax[2];    // +0x30
    f32 pitchMin[2];    // +0x38
    f32 recoil[2];      // +0x40 how far the gun nodes slide back per unit of recoil (+0xac[i])
    f32 unused[6];      // +0x48
};
_Static_assert(sizeof(AttackCraftAimTable) == 0x60, "AttackCraftAimTable");
#define g_AttackCraftAim RE_ARRAY(0x005FD8B0, AttackCraftAimTable)

// 0x0049718C: turns the two wing guns (yaw +0x74[i], pitch +0x7c[i]) toward the AI target (aimed ahead of it by the shot
// speed), at most dt * 30 * tracking speed (+0x9c) degrees per call, limited by the type's table. Type 0's second gun
// shoots backwards, so it asks the AI with the forward vector flipped. Without a target the guns return to centre.
__attribute__((noinline)) void __cdecl AttackCraft_UpdateMove(void* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FD848)));   // (0, 0, 1)
    for (s32 i = 0; i < 2; i++) {
        HalMatrix m, inv;
        Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
        hal_MtxInverse(&inv, &m);
        u8 type = VarAt(u8, vars, 0x99);
        u8 hasTarget;
        if (type != 0) {
            hasTarget = Ai_HasTarget(VarAt(void*, vars, 0x38)) == 1 && Ai_TargetInRange(VarAt(void*, vars, 0x38)) == 1;
        } else if (i == 0) {
            hasTarget = Ai_HasTarget(VarAt(void*, vars, 0x38)) == 1 && Ai_TargetInRange(VarAt(void*, vars, 0x38)) == 1;
        } else {
            // the rear gun looks backwards: flip the forward vector (+0xc) around the query
            HalVec3 saved = *((HalVec3*)(((u8*)(vars)) + 0xc));
            VarAt(f32, vars, 0xc) = VarAt(f32, vars, 0xc) * -1.0f;
            VarAt(f32, vars, 0x10) = VarAt(f32, vars, 0x10) * -1.0f;
            VarAt(f32, vars, 0x14) = VarAt(f32, vars, 0x14) * -1.0f;
            hasTarget = Ai_HasTarget(VarAt(void*, vars, 0x38)) == 1 && Ai_TargetInRange(VarAt(void*, vars, 0x38)) == 1;
            *((HalVec3*)(((u8*)(vars)) + 0xc)) = saved;
        }
        const AttackCraftAimTable* t = &g_AttackCraftAim[type];
        f32* yaw = &VarAt(f32, vars, 0x74 + i * 4);
        f32* pitch = &VarAt(f32, vars, 0x7c + i * 4);
        HalVec3 cur, dir, axis, target;
        f32 angle;
        if (hasTarget == 1) {
            u8 targetBuf[0x30];
            f32* tf = Ai_GetTargetFrame(VarAt(void*, vars, 0x38), ((f32*)(targetBuf)));
            HalVec3 lead, local;
            AiMove_SteerToward(vars, tf, (&g_AttackCraftGuns[type].speedA)[i], ((f32*)(&lead)));
            hal_MtxTransformPoint(&inv, &lead, &local);
            local.x = t->aim[i][0] * VarAt(f32, vars, 0x70) + local.x;
            local.y = t->aim[i][1] * VarAt(f32, vars, 0x70) + local.y;
            local.z = t->aim[i][2] * VarAt(f32, vars, 0x70) + local.z;
            hal_VecNormalizeTo(&dir, &local);
            hal_MtxSetRotX(&m, *pitch + t->tilt[i]);
            hal_MtxRotateY(&m, *yaw);
            hal_MtxTransformPoint(&m, kForward, &cur);
            angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
            if (!(angle > 0.001f))
                continue;
            if (dt * 30.0f * VarAt(f32, vars, 0x9c) < angle)
                angle = dt * 30.0f * VarAt(f32, vars, 0x9c);
            hal_VecCross(&axis, &cur, &dir);
            hal_VecNormalize(&axis);
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &cur, &target);
            axis.x = target.x;
            axis.y = 0.0f;
            axis.z = target.z;
            angle = AttackCraft_SignedAngleXZ(kForward, &axis);
            hal_MtxSetRotY(&m, -angle + t->tilt[i]);
            hal_MtxTransformPoint(&m, &target, &axis);
            axis.x = 0.0f;
            *yaw = angle + t->tilt[i];
            *pitch = AttackCraft_SignedAnglePitch(kForward, &axis) + t->tilt[i];
            if (t->tilt[i] == 0.0f) {
                if (*yaw > t->yawMax[i])
                    *yaw = t->yawMax[i];
                else if (*yaw < t->yawMin[i])
                    *yaw = t->yawMin[i];
                if (*pitch > t->pitchMax[i])
                    *pitch = t->pitchMax[i];
                else if (*pitch < t->pitchMin[i])
                    *pitch = t->pitchMin[i];
            } else {
                if (*yaw > 180.0f) {
                    if (360.0f - *yaw > t->yawMax[i])
                        *yaw = 360.0f - t->yawMax[i];
                } else if (*yaw > t->yawMax[i]) {
                    *yaw = t->yawMax[i];
                }
                if (*pitch > 180.0f) {
                    if (360.0f - *pitch > t->pitchMax[i])
                        *pitch = 360.0f - t->pitchMax[i];
                } else if (-*pitch < t->pitchMin[i]) {
                    *pitch = -t->pitchMin[i];
                }
            }
        } else {
            hal_MtxSetRotX(&m, *pitch);
            hal_MtxRotateY(&m, *yaw);
            hal_MtxTransformPoint(&m, kForward, &cur);
            angle = Math_Acos(hal_VecDot(kForward, &cur)) * 57.29578f;
            if (!(angle > 0.001f))
                continue;
            if (dt * 30.0f * VarAt(f32, vars, 0x9c) < angle)
                angle = dt * 30.0f * VarAt(f32, vars, 0x9c);
            hal_VecCross(&axis, &cur, kForward);
            hal_VecNormalize(&axis);
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &cur, &target);
            axis.x = target.x;
            axis.y = 0.0f;
            axis.z = target.z;
            angle = AttackCraft_SignedAngleXZ(kForward, &axis);
            hal_MtxSetRotY(&m, -angle);
            hal_MtxTransformPoint(&m, &target, &axis);
            axis.x = 0.0f;
            *yaw = angle;
            *pitch = AttackCraft_SignedAnglePitch(kForward, &axis);
        }
    }
}
RE_HOOK(0x0049718C, AttackCraft_UpdateMove);

// 0x00497CFF: rebuilds the node matrices of the guns: the two turret yaw nodes (+0x3c[i], info +0x54[i]: rotate about Y by
// +0x74[i]), the two barrel nodes (+0x44[i], info +0x5c[i]: slide back by the recoil, pitch about X by +0x7c[i]) and the
// two recoil-only nodes (+0x4c[i], info +0x64[i]). Only while the craft is alive. The craft's model matrix is refreshed
// first (scale +0x70).
__attribute__((noinline)) void __cdecl AttackCraft_UpdateDrawFrames(void* vars, f32 dt)
{
    (void)dt;   // the original's callers pass it, the function ignores it
    Frame_ToMatrix(((HalMatrix*)(VarAt(u8*, vars, 0x30) + 0x28)), ((ObjFrame*)(vars)), VarAt(f32, vars, 0x70));
    if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0)
        return;
    for (s32 i = 0; i < 2; i++) {
        u8 type = VarAt(u8, vars, 0x99);
        if (VarAt(u8*, vars, 0x3c + i * 4) != NULL) {
            HalMatrix* m = ((HalMatrix*)(VarAt(u8*, vars, 0x3c + i * 4) + 0x1c));
            u8* info = VarAt(u8*, vars, 0x54 + i * 4);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateY(m, VarAt(f32, vars, 0x74 + i * 4));
            Obj_NodeMatrixEnd(m, info);
        }
        if (VarAt(u8*, vars, 0x44 + i * 4) != NULL) {
            HalMatrix* m = ((HalMatrix*)(VarAt(u8*, vars, 0x44 + i * 4) + 0x1c));
            u8* info = VarAt(u8*, vars, 0x5c + i * 4);
            Obj_NodeMatrixBegin(m, info);
            if (VarAt(u32, vars, 0x4c + i * 4) == 0)
                hal_MtxAddTranslation(m, 0.0f, 0.0f, -VarAt(f32, vars, 0xac + i * 4) * g_AttackCraftAim[type].recoil[i]);
            hal_MtxRotateX(m, VarAt(f32, vars, 0x7c + i * 4));
            Obj_NodeMatrixEnd(m, info);
        }
        if (VarAt(u8*, vars, 0x4c + i * 4) != NULL) {
            HalMatrix* m = ((HalMatrix*)(VarAt(u8*, vars, 0x4c + i * 4) + 0x1c));
            u8* info = VarAt(u8*, vars, 0x64 + i * 4);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxAddTranslation(m, 0.0f, 0.0f, -VarAt(f32, vars, 0xac + i * 4) * g_AttackCraftAim[type].recoil[i]);
            Obj_NodeMatrixEnd(m, info);
        }
    }
}
RE_HOOK(0x00497CFF, AttackCraft_UpdateDrawFrames);

void __cdecl Convoy_PlaySfx_21(void* vars);   // Convoy.c (the explosion sound is shared)

// 0x00498349: death effects by craft type (+0x99): 0 and 1 spawn an explosion at the model centre, a shockwave, the
// explosion sound, flashes (type 1 only), 4..6 (type 0) or 10..14 (type 1) pieces of debris and a water splash.
__attribute__((noinline)) void __cdecl AttackCraft_SpawnEffects(void* vars)
{
    u8 flashColor[4] = {0xce, 0xfe, 0xfb, 0xff};
    u8 type = VarAt(u8, vars, 0x99);
    HalVec3 center;
    if (type == 0) {
        Object_GetCenter(VarAt(ModelInst*, vars, 0x30), &center);
        f32 s = VarAt(f32, vars, 0x70) * 13.333f;
        Explosion_Spawn(&center, VarAt(f32, vars, 0x6c) * 2.5f);
        Shockwave_Spawn(((HalVec3*)(vars)));
        Convoy_PlaySfx_21(vars);
        s32 pieces = crt_rand() % 3 + 4;
        for (s32 i = 0; i < pieces; i++) {
            HalVec3 pos, vel;
            Sfx_RandomConeDir(&pos, &vel, VarAt(f32, vars, 0x6c) / 2.0f, 0x3c, 0, 0);
            pos.x = pos.x + center.x;
            pos.y = pos.y + center.y;
            pos.z = pos.z + center.z;
            Sfx_RandomRange(&vel.x, 2.0f, 3.0f);
            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
            f32 life = ((f32)(crt_fabs(Obj_RandSigned(64.0f)) + 1.0));
            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
            Sfx_SpawnDebris(&pos, &vel, spin, life, scale);
        }
        Sfx_SpawnWaterSplash(((HalVec3*)(vars)), s * 1.5f, s * 2.5f, s * 3.0f, s * 6.0f, 1.0f);
    } else if (type == 1) {
        Object_GetCenter(VarAt(ModelInst*, vars, 0x30), &center);
        f32 s = VarAt(f32, vars, 0x70) * 40.0f;
        Explosion_Spawn(&center, VarAt(f32, vars, 0x6c) * 2.5f);
        Shockwave_Spawn(((HalVec3*)(vars)));
        Convoy_PlaySfx_21(vars);
        Sfx_SpawnExplosionFlash(0x8002, &center, NULL, NULL, 0.75f * s, 1.2f * s, 1.0f, 0.6f);
        Sfx_SpawnExplosionFlash(0x8001, &center, NULL, flashColor, 0.5f * s, 0.7f * s, 1.0f, 0.4f);
        s32 pieces = crt_rand() % 5 + 10;
        for (s32 i = 0; i < pieces; i++) {
            HalVec3 pos, vel;
            Sfx_RandomConeDir(&pos, &vel, VarAt(f32, vars, 0x6c) / 2.0f, 0x3c, 0, 0);
            pos.x = pos.x + center.x;
            pos.y = pos.y + center.y;
            pos.z = pos.z + center.z;
            Sfx_RandomRange(&vel.x, 2.0f, 3.0f);
            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
            f32 life = ((f32)(crt_fabs(Obj_RandSigned(32.0f)) + 2.5));
            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
            Sfx_SpawnDebris(&pos, &vel, spin, life, scale);
        }
        Sfx_SpawnWaterSplash(((HalVec3*)(vars)), s * 4.0f, s * 6.0f, s * 5.0f, s * 10.0f, 2.0f);
    }
}
RE_HOOK(0x00498349, AttackCraft_SpawnEffects);

// Per craft type (0 assault boat, 1 waveskimmer) model node names, 0x60 bytes at 0x5FD898 (the aim table follows the
// first record, the unused tail of each aim record is the next type's names): [0] gun swivel nodes (vars +0x3c, info
// +0x54), [1] barrel nodes (vars +0x44, info +0x5c), [2] recoil only nodes (vars +0x4c, info +0x64).
typedef struct AttackCraftNodeNames AttackCraftNodeNames;
struct AttackCraftNodeNames {
    const char* swivel[2];
    const char* barrel[2];
    const char* recoil[2];
    u8 pad[0x48];
};
_Static_assert(sizeof(AttackCraftNodeNames) == 0x60, "AttackCraftNodeNames");
#define g_AttackCraftNodes RE_ARRAY(0x005FD898, AttackCraftNodeNames)

// Per craft type shadow description, 0x1c bytes at 0x64C3B8 (filled in at run time). `enabled` is a float used as flag
// and also copied into the shadow's +0x14; sizes are scaled by the model scale (vars +0x70).
typedef struct AttackCraftShadowInfo AttackCraftShadowInfo;
struct AttackCraftShadowInfo {
    u32 enabled;     // +0x00 (f32 bits)
    u32 shadow10;    // +0x04 -> Shadow +0x10
    f32 halfLength;  // +0x08
    f32 halfWidth;   // +0x0c
    f32 shadow04;    // +0x10 -> Shadow +0x04 (x scale)
    u32 shadow18;    // +0x14 -> Shadow +0x18
    u16 type;        // +0x18 material type for Shadow_Create
    u16 pad;
};
_Static_assert(sizeof(AttackCraftShadowInfo) == 0x1c, "AttackCraftShadowInfo");
#define g_AttackCraftShadow RE_ARRAY(0x0064C3B8, AttackCraftShadowInfo)

typedef void(__cdecl* AttackCraftFreeGlowsFn)(u8* glow, ModelInst* inst);   // Sfx_FreeGlows takes the instance (the annotated prototype lists one)

// 0x00495570: assault boat / waveskimmer (actor types 0x3e / 0x40). Vars (see the AttackCraft_* helpers): +0x30 ModelInst*,
// +0x34 actor record, +0x38 AiRec*, +0x3c / +0x44 / +0x4c gun swivel / barrel / recoil nodes, +0x54 / +0x5c / +0x64 their
// info, +0x6c draw scale, +0x70 model scale, +0x74 / +0x7c gun yaw / pitch, +0x84 / +0x88 hover spin, +0x8c shadow, +0x90 /
// +0x92 / +0x94 / +0x96 list nodes (0xffff = none), +0x98 s8 frames out of sight, +0x99 craft type, +0x9a state (0 new,
// 1 moving, 2 dying), +0xa0 move speed, +0xf8 sound loop running, +0xfc wake timer, +0x100 glows. Always returns 1.
// Only message 1 creates (there is no clone message). 9: 1 path params, 5 speed, 8 side change.
s32 __cdecl AttackCraft_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        const char* modelName = NULL;
        vars = gsys_malloc(0x138, 0);
        obj->mem = vars;
        VarAt(u8*, vars, 0x34) = a;
        switch (*(u16*)a) {
        case 0x3e:
            VarAt(u8, vars, 0x99) = 0;
            modelName = "assault_boat";
            break;
        case 0x40:
            VarAt(u8, vars, 0x99) = 1;
            modelName = "waveskimmer";
            break;
        default:
            Assert_Fail("0", kAttackCraftFile, 0x3de);
            break;
        }
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(modelName);
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("acraft->inst != NULL", kAttackCraftFile, 0x3ea);
        u8* def = *(u8**)VarAt(ModelInst*, vars, 0x30);
        *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = VarAt(s32, def, 0x20) == 0 ? RE_ADDR(0x005FD838) : RE_ADDR(0x005FD840);   // data pointer chosen by the model def
        VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
        VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
        VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        f32 inv = 1.0f / VarAt(f32, def, 0x34);
        VarAt(f32, vars, 0x70) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        VarAt(f32, vars, 0x6c) = VarAt(f32, def, 0x44) * VarAt(f32, vars, 0x70);
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u8, vars, 0x98) = 0;
        VarAt(f32, vars, 0x84) = Obj_RandSigned(64.0640640258789f);
        VarAt(u32, vars, 0x88) = 0x3f800000;
        VarAt(u32, vars, 0xfc) = 0;
        for (s32 i = 0; i < 2; i++) {
            u8 type = VarAt(u8, vars, 0x99);
            const AttackCraftNodeNames* names = &g_AttackCraftNodes[type];
            if (names->swivel[i] != NULL)
                VarAt(void*, vars, 0x3c + i * 4) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), names->swivel[i], (void**)((u8*)vars + 0x54 + i * 4));
            else
                VarAt(u32, vars, 0x3c + i * 4) = 0;
            if (names->barrel[i] != NULL)
                VarAt(void*, vars, 0x44 + i * 4) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), names->barrel[i], (void**)((u8*)vars + 0x5c + i * 4));
            else
                VarAt(u32, vars, 0x44 + i * 4) = 0;
            if (names->recoil[i] != NULL)
                VarAt(void*, vars, 0x4c + i * 4) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), names->recoil[i], (void**)((u8*)vars + 0x64 + i * 4));
            else
                VarAt(u32, vars, 0x4c + i * 4) = 0;
        }
        VarAt(u16, vars, 0x90) = List_Insert(g_ObjLists[14], obj);
        s32 cls = *(s32*)(a + 0xa8);
        VarAt(u16, vars, 0x92) = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
        VarAt(u16, vars, 0x94) = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (*(s32*)(a + 0xac) != 0)
            VarAt(u16, vars, 0x96) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            VarAt(u16, vars, 0x96) = 0xffff;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)AttackCraft_OnAiReset, NULL);
        VarAt(u8, vars, 0xf8) = 0;
        const char* pathName = (const char*)a + *(s32*)(a + 0x8c);
        if (pathName[0] != '-') {
            u8* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("Spline != NULL", kAttackCraftFile, 0x42e);
            u8* act = VarAt(u8*, vars, 0x34);
            AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), link, VarAt(f32, vars, 0xa0), *(f32*)(act + 0x9c),
                              *(u32*)(act + 0x94), *(u32*)(act + 0x98), 0);
            AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 0x14, 0);
            AiMove_SetVar40(VarAt(AiRec*, vars, 0x38), *(f32*)(VarAt(u8*, vars, 0x34) + 0xa0));
            AttackCraft_StartLoopSfx_4c(vars);
        }
        {
            const AttackCraftShadowInfo* si = &g_AttackCraftShadow[VarAt(u8, vars, 0x99)];
            f32 enabled = *(const f32*)&si->enabled;
            if (enabled < 0.0f || enabled > 0.0f) {       // (the original tests x != 0 with the unordered case skipped)
                VarAt(void*, vars, 0x8c) = Shadow_Create(si->halfWidth * VarAt(f32, vars, 0x70), si->halfLength * VarAt(f32, vars, 0x70), si->type);
                VarAt(u32, VarAt(u8*, vars, 0x8c), 0x14) = si->enabled;
                VarAt(f32, VarAt(u8*, vars, 0x8c), 4) = si->shadow04 * VarAt(f32, vars, 0x70);
                VarAt(u32, VarAt(u8*, vars, 0x8c), 0x10) = si->shadow10;
                VarAt(u32, VarAt(u8*, vars, 0x8c), 0x18) = si->shadow18;
            } else {
                VarAt(u32, vars, 0x8c) = 0;
            }
        }
        Sfx_AttachCraftGlows((u8*)vars + 0x100, VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_DESTROY: {
        u8* a = VarAt(u8*, vars, 0x34);
        AttackCraft_StopLoopSfx(vars);
        if (VarAt(void*, vars, 0x8c) != NULL)
            gsys_free(VarAt(void*, vars, 0x8c));
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0, (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        ((AttackCraftFreeGlowsFn)Sfx_FreeGlows)((u8*)vars + 0x100, VarAt(ModelInst*, vars, 0x30));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        AttackCraft_UpdateTimers(vars, dt * 4.0f);
        switch (VarAt(u8, vars, 0x9a)) {
        case 0:
            VarAt(u8, vars, 0x9a) = 1;
            // fall through
        case 1: {
            u8* a = VarAt(u8*, vars, 0x34);
            L3d_CheckZone((ObjBody*)vars, dt, (u16*)(a + 0x34));
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            AttackCraft_UpdateSpin(vars, dt);
            AttackCraft_UpdateDrawFrames(vars, dt);
            u8 type = VarAt(u8, vars, 0x99);
            if (type == 0 || type == 1) {
                a = VarAt(u8*, vars, 0x34);
                Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), *(s32*)(a + 0xb0), *(s32*)(a + 0xb4), dt);
                AttackCraft_UpdateMove(vars, dt);
                AttackCraft_UpdateFollowLeader(vars, dt);
                VarAt(f32, vars, 0xfc) = VarAt(f32, vars, 0xfc) - dt;
                if (!(VarAt(f32, vars, 0xfc) > 0.0f)) {   // wake timer ran out (or NaN)
                    if (RE_GLOBAL(0x00704264, s32) == 3 && 0)       // constant false in the original
                        VarAt(f32, vars, 0xfc) = 0.2f;
                    else
                        VarAt(f32, vars, 0xfc) = 0.1f;
                    f32 s = VarAt(f32, vars, 0x70);
                    if (type == 0) {
                        HalVec3 vel;
                        vel.x = 0.0f;
                        vel.y = 0.0f;
                        vel.z = s / 0.05f * -0.7f;
                        Sfx_SpawnWake(obj->id, (HalVec3*)vars, VarAt(f32, vars, 0x70) / 0.05f * 0.5f, 8.0f, 50.0f, 1.0f, 0.6f, &vel,
                                      VarAt(f32, vars, 0x70) / 0.05f * 0.8f);
                    } else {
                        ObjBody f0, f1;
                        HalMatrix m;
                        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), "wk1", 0, &f0.frame, &m, 0);
                        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), "wk1", 1, &f1.frame, &m, 1);
                        f0.vel = *(HalVec3*)((u8*)vars + 0x24);
                        f1.vel = *(HalVec3*)((u8*)vars + 0x24);
                        f0.frame.pos.y = f0.frame.pos.y - 0.1f;
                        f1.frame.pos.y = f1.frame.pos.y - 0.1f;
                        HalVec3 vel;
                        vel.x = VarAt(f32, vars, 0x70) / 0.0375f * -1.52f;
                        vel.y = -0.1f;
                        vel.z = VarAt(f32, vars, 0x70) / 0.0375f * -0.8f;
                        Sfx_SpawnWake(obj->id, (HalVec3*)&f0, VarAt(f32, vars, 0x70) / 0.0375f * 0.35f, 12.0f, 50.0f, 1.0f, 0.6f, &vel,
                                      VarAt(f32, vars, 0x70) / 0.0375f * 0.8f);
                        vel.x = VarAt(f32, vars, 0x70) / 0.0375f * 1.52f;
                        vel.y = -0.1f;
                        vel.z = VarAt(f32, vars, 0x70) / 0.0375f * -0.8f;
                        Sfx_SpawnWake(obj->id, (HalVec3*)&f1, VarAt(f32, vars, 0x70) / 0.0375f * 0.35f, 12.0f, 50.0f, 1.0f, 0.6f, &vel,
                                      VarAt(f32, vars, 0x70) / 0.0375f * 0.8f);
                    }
                }
            }
            break;
        }
        case 2:
            AttackCraft_SpawnEffects(vars);
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (*(s32*)(VarAt(u8*, vars, 0x34) + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u8, vars, 0x98) = 0;
        } else {
            VarAt(u8, vars, 0x98) = VarAt(u8, vars, 0x98) + g_FrameTicks;
            if (VarAt(s8, vars, 0x98) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        if (VarAt(u8, vars, 0x100) != 0xff)
            Sfx_AnimateGlows((u8*)vars + 0x100, VarAt(ModelInst*, vars, 0x30), *(f32*)data);
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        if (VarAt(u8, vars, 0xf8) != 0)
            snd3d_SetEmitter((u8*)vars + 0xb4, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), VarAt(u8, vars, 0xf9));
        if (Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x6c)) != 0 &&
            VarAt(u8, vars, 0x100) != 0xff)
            Sfx_DrawGlows((u8*)vars + 0x100, VarAt(ModelInst*, vars, 0x30), (u8*)data);   // (the whole draw args, not args[0])
        if (VarAt(void*, vars, 0x8c) != NULL)
            Shadow_Draw(args[2], args[0], (ObjFrame*)vars, VarAt(void*, vars, 0x8c));
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            u8* a;
            Sfx_SpawnImpactByType((u8*)data);
            AttackCraft_PlaySfx_2a(vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                VarAt(u8, vars, 0x9a) = 2;
                Node_Remove(VarAt(u16, vars, 0x90), obj);
                if (VarAt(u16, vars, 0x96) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x96), obj);
                a = VarAt(u8*, vars, 0x34);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                AttackCraft_StopLoopSfx(vars);
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    case 9: {
        u8* d = (u8*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        switch (d[0x18]) {
        case 1:
            AiMove_SetPathParams(ai, *(u32*)d, d[9], d[0xa], d[8], *(u32*)(d + 4));
            break;
        case 5:
            AiMove_SetSpeed(ai, *(f32*)(d + 4), *(f32*)(d + 8), *(f32*)(d + 0xc), d[0x10]);
            break;
        case 8:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x92), obj);
                VarAt(u16, vars, 0x92) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x94), obj);
                VarAt(u16, vars, 0x94) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x96) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x96), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xac) != 0)
                        VarAt(u16, vars, 0x96) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(ai, (s16)side);
            }
            break;
        default: break;
        }
        break;
    }
    default: break;
    }
    return 1;
}
RE_HOOK(0x00495570, AttackCraft_Handler);
