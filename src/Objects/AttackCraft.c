// Object type AttackCraft (original src/Objects/AttackCraft.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x00496ABC: stops the looping sound emitter
void __cdecl AttackCraft_StopLoopSfx(void* vars)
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
void __cdecl AttackCraft_UpdateTimers(void* vars, f32 dt)
{
    for (int i = 0; i < 2; i++)
        Obj_StepFlashTimer(&VarAt(f32, vars, 0xa4 + i * 4), &VarAt(f32, vars, 0xac + i * 4), dt);
}
RE_HOOK(0x00497BF5, AttackCraft_UpdateTimers);

// Per craft type pitch offsets added to the follow tilt (0x5FD8C8 + type * 0x60, two floats used)
#define g_AttackCraftTilt RE_ARRAY(0x005FD8C8, f32)

// 0x00497022: formation following of the two wing guns. Only craft types 0 and 1 (vars +0x99) follow; the tilt of
// gun i is vars +0x7c[i] plus the type's table entry, the yaw is vars +0x74[i].
void __cdecl AttackCraft_UpdateFollowLeader(void* vars, f32 dt)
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
void __cdecl AttackCraft_StartLoopSfx_4c(void* vars)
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
void __cdecl AttackCraft_PlaySfx_2a(void* vars)
{
    HalVec3* pos = ((HalVec3*)(vars));
    switch (VarAt(u8, vars, 0x99)) {
    case 0: Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x7d, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x2a, 0x7d, 0x50); break;
    }
}
RE_HOOK(0x004969AB, AttackCraft_PlaySfx_2a);

// 0x00498252: hover bob (phase +0x84, rate +0x88, amplitude actor +0xa4)
void __cdecl AttackCraft_UpdateSpin(void* vars, f32 dt) { Obj_UpdateHoverSpin(vars, dt, 0x84, 0x88, 0xa4); }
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
void __cdecl AttackCraft_OnAiReset(GameObj* obj)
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
    f32 unused[8];      // +0x40 (read by other functions)
};
_Static_assert(sizeof(AttackCraftAimTable) == 0x60, "AttackCraftAimTable");
#define g_AttackCraftAim RE_ARRAY(0x005FD8B0, AttackCraftAimTable)

// 0x0049718C: turns the two wing guns (yaw +0x74[i], pitch +0x7c[i]) toward the AI target (aimed ahead of it by the shot
// speed), at most dt * 30 * tracking speed (+0x9c) degrees per call, limited by the type's table. Type 0's second gun
// shoots backwards, so it asks the AI with the forward vector flipped. Without a target the guns return to centre.
void __cdecl AttackCraft_UpdateMove(void* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(0x005FD848));   // (0, 0, 1)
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
                if (!(*yaw <= t->yawMax[i]))
                    *yaw = t->yawMax[i];
                else if (*yaw < t->yawMin[i])
                    *yaw = t->yawMin[i];
                if (!(*pitch <= t->pitchMax[i]))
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
