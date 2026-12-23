// Object type AttackCraft (original src/Objects/AttackCraft.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Vehicles.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x00496ABC: stops the looping sound emitter
__attribute__((noinline)) void __cdecl AttackCraft_StopLoopSfx(AttackCraftVars* vars)
{
    Obj_StopLoopSfxOf(&vars->engineOn, &vars->engine);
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

// 0x00497BF5: the hit flash timers of the two guns and their recoil
__attribute__((noinline)) void __cdecl AttackCraft_UpdateTimers(AttackCraftVars* vars, f32 dt)
{
    for (int i = 0; i < 2; i++)
        Obj_StepFlashTimer(&vars->flash[i], &vars->recoil[i], dt);
}
RE_HOOK(0x00497BF5, AttackCraft_UpdateTimers);

// Per craft type pitch offsets added to the follow tilt (0x5FD8C8 + type * 0x60, two floats used)
#define g_AttackCraftTilt RE_ARRAY(0x005FD8C8, f32)

// 0x00497022: formation following of the two guns, for both kinds of craft; the tilt of
// gun i is pitch[i] plus the kind's table entry, the yaw is yaw[i].
__attribute__((noinline)) void __cdecl AttackCraft_UpdateFollowLeader(AttackCraftVars* vars, f32 dt)
{
    u8 type = vars->kind;
    for (int i = 0; i < 2; i++) {
        if (AiGroup_Leave(vars->ai) == 1) {
            ObjBody saved = vars->body;
            u8 followed = 0;
            u8 t = vars->kind;
            Obj_TiltFrameForFollow(&vars->body.frame, &saved.frame, vars->pitch[i] + g_AttackCraftTilt[type * 0x18 + i],
                                   vars->yaw[i]);
            if (t <= 1) {
                followed = AiGroup_UpdateFollow(vars->ai);
                if (followed == 1) {
                    switch (i) {
                    case 0: Ai_UpdateGun(vars->ai, dt, 0, 0); break;
                    case 1: Ai_UpdateGun(vars->ai, dt, 0, 1); break;
                    }
                }
            }
            vars->body = saved;
        }
    }
}
RE_HOOK(0x00497022, AttackCraft_UpdateFollowLeader);

// 0x00496A15: engine loop of both kinds (volume 0x78)
__attribute__((noinline)) void __cdecl AttackCraft_StartLoopSfx_4c(AttackCraftVars* vars)
{
    u8 type = vars->kind;
    if (type == 0 || type == 1) {
        vars->engineOn = 1;
        vars->engineVolume = 0x78;
        Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 8.0f, 0.6f, 0xf, 0x4c, 0x78, 0);
    }
}
RE_HOOK(0x00496A15, AttackCraft_StartLoopSfx_4c);

// 0x004969AB: one-shot 0x2a of both kinds
__attribute__((noinline)) void __cdecl AttackCraft_PlaySfx_2a(AttackCraftVars* vars)
{
    HalVec3* pos = &vars->body.frame.pos;
    switch (vars->kind) {
    case ATTACK_BOAT: Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x7d, 0x50); break;
    case ATTACK_SKIMMER: Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x2a, 0x7d, 0x50); break;
    }
}
RE_HOOK(0x004969AB, AttackCraft_PlaySfx_2a);

// 0x00498252: hover bob (hoverPhase, hoverRate, the actor's hoverHeight)
__attribute__((noinline)) void __cdecl AttackCraft_UpdateSpin(AttackCraftVars* vars, f32 dt) { Obj_Hover(&vars->body.frame.pos, dt, &vars->hoverPhase, &vars->hoverRate, &vars->actor->hoverHeight); }
RE_HOOK(0x00498252, AttackCraft_UpdateSpin);

static const char kAttackCraftFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\AttackCraft.c";

// Gun parameters per kind, 0x20 bytes at 0x5FD858: spread of gun A, spread of gun B, speed A, speed B.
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

// 0x004966CD: AI reset. Clears the state of the guns (yaw, pitch, recoil; flash = 1.0), takes MoveSpeed and TrackingSpeed
// from the actor (both must be positive), then arms the guns by
// kind: ATTACK_BOAT -> AimGun_A on gun 0 and AimGun_B on gun 1, ATTACK_SKIMMER -> AimGun_C on gun 0.
__attribute__((noinline)) void __cdecl AttackCraft_OnAiReset(GameObj* obj)
{
    AttackCraftVars* acraft = obj->data;
    CraftActor* a = acraft->actor;
    acraft->state = ATTACK_NEW;
    for (int i = 0; i < 2; i++) {
        acraft->yaw[i] = 0.0f;
        acraft->pitch[i] = 0.0f;
        acraft->flash[i] = 1.0f;
        acraft->recoil[i] = 0.0f;
    }
    acraft->unk_9b = 0;
    acraft->MoveSpeed = acraft->actor->path.SplineSpeed;
    if (acraft->MoveSpeed <= 0.0f)
        Assert_Fail("acraft->MoveSpeed > 0.0f", kAttackCraftFile, 0xf1);
    Ai_InitHealth(acraft->ai, &acraft->actor->base.health, acraft->actor);
    Ai_SetMode(acraft->ai, (s16)acraft->actor->side);
    acraft->TrackingSpeed = ByDifficulty(acraft->actor->trackSpeed);
    if (acraft->TrackingSpeed <= 0.0f)
        Assert_Fail("acraft->TrackingSpeed > 0.0f", kAttackCraftFile, 0xf7);
    Ai_InitWander(acraft->ai, ByDifficulty(acraft->actor->cone),
                  ByDifficulty(acraft->actor->range),
                  ByDifficulty(acraft->actor->playerCone),
                  ByDifficulty(acraft->actor->playerRange));
    u8 type = acraft->kind;
    if (type == 0) {
        Ai_SetupGun(acraft->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance,
                    (void*)AttackCraft_AimGun_A, 0, g_AttackCraftGuns[acraft->kind].speedA, 15.0f, 0);
        Ai_SetupGun(acraft->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance,
                    (void*)AttackCraft_AimGun_B, 1, g_AttackCraftGuns[acraft->kind].speedB, 15.0f, 0);
    } else if (type == 1) {
        Ai_SetupGun(acraft->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance,
                    (void*)AttackCraft_AimGun_C, 0, g_AttackCraftGuns[acraft->kind].speedA, 15.0f, 0);
    }
}
RE_HOOK(0x004966CD, AttackCraft_OnAiReset);

// 0x00496AE9: type 0, gun 0: both locators "b_c" (sub 0 and 1) turn toward the leader and fire together (weapon 2) when
// both aim checks pass (the first one decides the delay of the first shot, the second that of the second).
s32 __cdecl AttackCraft_AimGun_A(GameObj* obj)
{
    AttackCraftVars* vars = obj->data;
    ObjFrame gunA, gunB;
    HalMatrix m;
    Model_GetLocator(vars->inst, "b_c", 0, &gunA, &m, 0);
    Model_GetLocator(vars->inst, "b_c", 1, &gunB, &m, 1);
    f32 turn = ByDifficulty(vars->actor->aimTurn);
    if (turn != 0.0f) {
        Ai_TurnToLeader(vars->ai, &gunA, g_AttackCraftGuns[vars->kind].speedA, turn);
        Ai_TurnToLeader(vars->ai, &gunB, g_AttackCraftGuns[vars->kind].speedA, turn);
    }
    f32 delayA, delayB;
    if (AiMove_GunAimSpeed(vars->ai, &gunA, 0, &delayA) == 1 &&
        AiMove_GunAimSpeed(vars->ai, &gunB, 0, &delayB) == 1) {
        vars->flash[0] = 0.0f;
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gunA, g_AttackCraftGuns[vars->kind].spreadA, 1,
                      g_AttackCraftGuns[vars->kind].speedA, delayA);
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gunB, g_AttackCraftGuns[vars->kind].spreadA, 0,
                      g_AttackCraftGuns[vars->kind].speedA, delayB);
        Obj_PlaySfx3D(&vars->body.frame.pos, 14.0f, 0.1f, 0x1d, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x00496AE9, AttackCraft_AimGun_A);

// 0x00496D21: gun 1 of the ATTACK_BOAT: one locator "a", spread B / speed B, flash[1].
s32 __cdecl AttackCraft_AimGun_B(GameObj* obj)
{
    AttackCraftVars* vars = obj->data;
    ObjFrame gun;
    Model_GetLocator(vars->inst, "a", 0, &gun, NULL, 0);
    f32 turn = ByDifficulty(vars->actor->aimTurn);
    if (turn != 0.0f)
        Ai_TurnToLeader(vars->ai, &gun, g_AttackCraftGuns[vars->kind].speedB, turn);
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, &gun, 1, &delay) == 1) {
        vars->flash[1] = 0.0f;
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gun, g_AttackCraftGuns[vars->kind].spreadB, 1,
                      g_AttackCraftGuns[vars->kind].speedB, delay);
        Obj_PlaySfx3D(&vars->body.frame.pos, 14.0f, 0.1f, 0x1d, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x00496D21, AttackCraft_AimGun_B);

// 0x00496E3E: type 1: locators "a" and "b" fire together (A with speed A, B with speed B); both timers reset.
s32 __cdecl AttackCraft_AimGun_C(GameObj* obj)
{
    AttackCraftVars* vars = obj->data;
    ObjFrame gunA, gunB;
    Model_GetLocator(vars->inst, "a", 0, &gunA, NULL, 0);
    Model_GetLocator(vars->inst, "b", 0, &gunB, NULL, 0);
    f32 turn = ByDifficulty(vars->actor->aimTurn);
    if (turn != 0.0f) {
        Ai_TurnToLeader(vars->ai, &gunA, g_AttackCraftGuns[vars->kind].speedA, turn);
        Ai_TurnToLeader(vars->ai, &gunB, g_AttackCraftGuns[vars->kind].speedB, turn);
    }
    f32 delayA, delayB;
    if (AiMove_GunAimSpeed(vars->ai, &gunA, 0, &delayA) == 1 &&
        AiMove_GunAimSpeed(vars->ai, &gunB, 0, &delayB) == 1) {
        vars->flash[0] = 0.0f;
        vars->flash[1] = 0.0f;
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gunA, g_AttackCraftGuns[vars->kind].spreadA, 1,
                      g_AttackCraftGuns[vars->kind].speedA, delayA);
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gunB, g_AttackCraftGuns[vars->kind].spreadB, 0,
                      g_AttackCraftGuns[vars->kind].speedB, delayB);
        Obj_PlaySfx3D(&vars->body.frame.pos, 14.0f, 0.1f, 0x1d, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x00496E3E, AttackCraft_AimGun_C);

// Aiming table of the two guns per kind (0x60 bytes at 0x5FD8B0): where to aim relative to the
// target (multiplied by the model scale), the angle added to the gun angles, and the yaw / pitch limits.
typedef struct AttackCraftAimTable AttackCraftAimTable;
struct AttackCraftAimTable {
    f32 aim[2][3];      // +0x00 offset added to the target in the craft's frame
    f32 tilt[2];        // +0x18 same table as g_AttackCraftTilt (nonzero = the gun may turn all the way round)
    f32 yawMax[2];      // +0x20
    f32 yawMin[2];      // +0x28
    f32 pitchMax[2];    // +0x30
    f32 pitchMin[2];    // +0x38
    f32 recoil[2];      // +0x40 how far the gun nodes slide back per unit of recoil
    f32 unused[6];      // +0x48
};
_Static_assert(sizeof(AttackCraftAimTable) == 0x60, "AttackCraftAimTable");
#define g_AttackCraftAim RE_ARRAY(0x005FD8B0, AttackCraftAimTable)

// 0x0049718C: turns the two guns (yaw[i], pitch[i]) toward the AI target (aimed ahead of it by the shot
// speed), at most dt * 30 * TrackingSpeed degrees per call, limited by the kind's table. The ATTACK_BOAT's second gun
// shoots backwards, so it asks the AI with the forward vector flipped. Without a target the guns return to centre.
__attribute__((noinline)) void __cdecl AttackCraft_UpdateMove(AttackCraftVars* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FD848)));   // (0, 0, 1)
    for (s32 i = 0; i < 2; i++) {
        HalMatrix m, inv;
        Frame_ToMatrix(&m, &vars->body.frame, 1.0f);
        hal_MtxInverse(&inv, &m);
        u8 type = vars->kind;
        u8 hasTarget;
        if (type != 0) {
            hasTarget = Ai_HasTarget(vars->ai) == 1 && Ai_TargetInRange(vars->ai) == 1;
        } else if (i == 0) {
            hasTarget = Ai_HasTarget(vars->ai) == 1 && Ai_TargetInRange(vars->ai) == 1;
        } else {
            // the rear gun looks backwards: flip the forward vector around the query
            HalVec3 saved = vars->body.frame.fwd;
            vars->body.frame.fwd.x = vars->body.frame.fwd.x * -1.0f;
            vars->body.frame.fwd.y = vars->body.frame.fwd.y * -1.0f;
            vars->body.frame.fwd.z = vars->body.frame.fwd.z * -1.0f;
            hasTarget = Ai_HasTarget(vars->ai) == 1 && Ai_TargetInRange(vars->ai) == 1;
            vars->body.frame.fwd = saved;
        }
        const AttackCraftAimTable* t = &g_AttackCraftAim[type];
        f32* yaw = &vars->yaw[i];
        f32* pitch = &vars->pitch[i];
        HalVec3 cur, dir, axis, target;
        f32 angle;
        if (hasTarget == 1) {
            u8 targetBuf[0x30];
            f32* tf = Ai_GetTargetFrame(vars->ai, ((f32*)(targetBuf)));
            HalVec3 lead, local;
            AiMove_SteerToward(&vars->body.frame, tf, (&g_AttackCraftGuns[type].speedA)[i], ((f32*)(&lead)));
            hal_MtxTransformPoint(&inv, &lead, &local);
            local.x = t->aim[i][0] * vars->scale + local.x;
            local.y = t->aim[i][1] * vars->scale + local.y;
            local.z = t->aim[i][2] * vars->scale + local.z;
            hal_VecNormalizeTo(&dir, &local);
            hal_MtxSetRotX(&m, *pitch + t->tilt[i]);
            hal_MtxRotateY(&m, *yaw);
            hal_MtxTransformPoint(&m, kForward, &cur);
            angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
            if (!(angle > 0.001f))
                continue;
            if (dt * 30.0f * vars->TrackingSpeed < angle)
                angle = dt * 30.0f * vars->TrackingSpeed;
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
            if (dt * 30.0f * vars->TrackingSpeed < angle)
                angle = dt * 30.0f * vars->TrackingSpeed;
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

// 0x00497CFF: rebuilds the node matrices of the guns: the two swivels (rotate about Y by
// yaw[i]), the two barrels (slide back by the recoil, pitch about X by pitch[i]) and the
// two slides (recoil only). Only while the craft is alive. The craft's model matrix is refreshed
// first.
__attribute__((noinline)) void __cdecl AttackCraft_UpdateDrawFrames(AttackCraftVars* vars, f32 dt)
{
    (void)dt;   // the original's callers pass it, the function ignores it
    Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame, vars->scale);
    if (Ai_GetHealth(vars->ai) <= 0)
        return;
    for (s32 i = 0; i < 2; i++) {
        u8 type = vars->kind;
        if (vars->swivel[i] != NULL) {
            HalMatrix* m = &vars->swivel[i]->local;
            u8* info = vars->swivelInfo[i];
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateY(m, vars->yaw[i]);
            Obj_NodeMatrixEnd(m, info);
        }
        if (vars->barrel[i] != NULL) {
            HalMatrix* m = &vars->barrel[i]->local;
            u8* info = vars->barrelInfo[i];
            Obj_NodeMatrixBegin(m, info);
            if (vars->slide[i] == NULL)
                hal_MtxAddTranslation(m, 0.0f, 0.0f, -vars->recoil[i] * g_AttackCraftAim[type].recoil[i]);
            hal_MtxRotateX(m, vars->pitch[i]);
            Obj_NodeMatrixEnd(m, info);
        }
        if (vars->slide[i] != NULL) {
            HalMatrix* m = &vars->slide[i]->local;
            u8* info = vars->slideInfo[i];
            Obj_NodeMatrixBegin(m, info);
            hal_MtxAddTranslation(m, 0.0f, 0.0f, -vars->recoil[i] * g_AttackCraftAim[type].recoil[i]);
            Obj_NodeMatrixEnd(m, info);
        }
    }
}
RE_HOOK(0x00497CFF, AttackCraft_UpdateDrawFrames);

void __cdecl Convoy_PlaySfx_21(AttackCraftVars* vars);   // Convoy.c (the explosion sound is shared)

// 0x00498349: death effects by kind: both spawn an explosion at the model centre, a shockwave, the
// explosion sound, flashes (skimmer only), 4..6 (boat) or 10..14 (skimmer) pieces of debris and a water splash.
__attribute__((noinline)) void __cdecl AttackCraft_SpawnEffects(AttackCraftVars* vars)
{
    u8 flashColor[4] = {0xce, 0xfe, 0xfb, 0xff};
    u8 type = vars->kind;
    HalVec3 center;
    if (type == 0) {
        Object_GetCenter(vars->inst, &center);
        f32 s = vars->scale * 13.333f;
        Explosion_Spawn(&center, vars->radius * 2.5f);
        Shockwave_Spawn(&vars->body.frame.pos);
        Convoy_PlaySfx_21(vars);
        s32 pieces = crt_rand() % 3 + 4;
        for (s32 i = 0; i < pieces; i++) {
            HalVec3 pos, vel;
            Sfx_RandomConeDir(&pos, &vel, vars->radius / 2.0f, 0x3c, 0, 0);
            pos.x = pos.x + center.x;
            pos.y = pos.y + center.y;
            pos.z = pos.z + center.z;
            Sfx_RandomRange(&vel.x, 2.0f, 3.0f);
            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
            f32 life = ((f32)(crt_fabs(Obj_RandSigned(64.0f)) + 1.0));
            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
            Sfx_SpawnDebris(&pos, &vel, spin, life, scale);
        }
        Sfx_SpawnWaterSplash(&vars->body.frame.pos, s * 1.5f, s * 2.5f, s * 3.0f, s * 6.0f, 1.0f);
    } else if (type == 1) {
        Object_GetCenter(vars->inst, &center);
        f32 s = vars->scale * 40.0f;
        Explosion_Spawn(&center, vars->radius * 2.5f);
        Shockwave_Spawn(&vars->body.frame.pos);
        Convoy_PlaySfx_21(vars);
        Sfx_SpawnExplosionFlash(0x8002, &center, NULL, NULL, 0.75f * s, 1.2f * s, 1.0f, 0.6f);
        Sfx_SpawnExplosionFlash(0x8001, &center, NULL, flashColor, 0.5f * s, 0.7f * s, 1.0f, 0.4f);
        s32 pieces = crt_rand() % 5 + 10;
        for (s32 i = 0; i < pieces; i++) {
            HalVec3 pos, vel;
            Sfx_RandomConeDir(&pos, &vel, vars->radius / 2.0f, 0x3c, 0, 0);
            pos.x = pos.x + center.x;
            pos.y = pos.y + center.y;
            pos.z = pos.z + center.z;
            Sfx_RandomRange(&vel.x, 2.0f, 3.0f);
            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
            f32 life = ((f32)(crt_fabs(Obj_RandSigned(32.0f)) + 2.5));
            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
            Sfx_SpawnDebris(&pos, &vel, spin, life, scale);
        }
        Sfx_SpawnWaterSplash(&vars->body.frame.pos, s * 4.0f, s * 6.0f, s * 5.0f, s * 10.0f, 2.0f);
    }
}
RE_HOOK(0x00498349, AttackCraft_SpawnEffects);

// Model node names per kind, 0x60 bytes at 0x5FD898 (the aim table follows the
// first record, the unused tail of each aim record is the next kind's names): [0] the swivels, [1] the barrels,
// [2] the slides.
typedef struct AttackCraftNodeNames AttackCraftNodeNames;
struct AttackCraftNodeNames {     // names: RE_IMAGE_PTR, 0 = none
    u32 swivel[2];
    u32 barrel[2];
    u32 recoil[2];
    u8 pad[0x48];
};
RE_LAYOUT(AttackCraftNodeNames, 0x60);
#define g_AttackCraftNodes RE_IMAGE(0x005FD898, AttackCraftNodeNames)

// Shadow description per kind, 0x1c bytes at 0x64C3B8 (filled in at run time). The sizes are multiplied by the model scale.
typedef struct AttackCraftShadowInfo AttackCraftShadowInfo;
struct AttackCraftShadowInfo {
    f32 fadeHeight;  // +0x00 0 = no shadow
    f32 heightShift; // +0x04
    f32 halfLength;  // +0x08
    f32 halfWidth;   // +0x0c
    f32 offsFwd;     // +0x10 (x scale)
    f32 maxAlpha;    // +0x14
    u16 type;        // +0x18 material type for Shadow_Create
    u16 pad;
};
_Static_assert(sizeof(AttackCraftShadowInfo) == 0x1c, "AttackCraftShadowInfo");
#define g_AttackCraftShadow RE_ARRAY(0x0064C3B8, AttackCraftShadowInfo)


// 0x00495570: assault boat / waveskimmer (actor types 0x3e / 0x40). Always returns 1.
// Only message 1 creates (there is no clone message). 9: 1 path params, 5 speed, 8 side change.
s32 __cdecl AttackCraft_Handler(GameObj* obj, s16 msg, void* data)
{
    AttackCraftVars* acraft = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        CraftActor* a = data;
        const char* modelName = NULL;
        acraft = gsys_malloc(sizeof *acraft, 0);
        obj->data = acraft;
        acraft->actor = a;
        switch (a->base.hdr.BaseType) {
        case ACTORTYPE_ASSAULT_BOAT:
            acraft->kind = ATTACK_BOAT;
            modelName = "assault_boat";
            break;
        case ACTORTYPE_SKIMMER:
            acraft->kind = ATTACK_SKIMMER;
            modelName = "waveskimmer";
            break;
        default:
            Assert_Fail("0", kAttackCraftFile, 0x3de);
            break;
        }
        acraft->inst = Model_CreateInst(modelName);
        if (acraft->inst == NULL)
            Assert_Fail("acraft->inst != NULL", kAttackCraftFile, 0x3ea);
        ModelDef* def = acraft->inst->def;
        acraft->inst->lodDist = def->lod[2] == NULL ? (f32*)RE_ADDR(0x005FD838) : (f32*)RE_ADDR(0x005FD840);
        acraft->body.frame.pos.x = a->base.hdr.pos.x;
        acraft->body.frame.pos.y = a->base.hdr.pos.y;
        acraft->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&acraft->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        acraft->body.vel.z = 0.0f;
        acraft->body.vel.y = 0.0f;
        acraft->body.vel.x = 0.0f;
        f32 inv = 1.0f / def->radius;
        acraft->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &acraft->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, acraft->body.frame.pos.x, acraft->body.frame.pos.y, acraft->body.frame.pos.z);
        acraft->radius = def->sphereScale * acraft->scale;
        obj->frame = &acraft->body.frame;
        obj->inst = acraft->inst;
        acraft->farTicks = 0;
        acraft->hoverPhase = Obj_RandSigned(64.0640640258789f);
        acraft->hoverRate = 1.0f;
        acraft->wakeTimer = 0.0f;
        for (s32 i = 0; i < 2; i++) {
            u8 type = acraft->kind;
            const AttackCraftNodeNames* names = &g_AttackCraftNodes[type];
            if (names->swivel[i] != 0)
                acraft->swivel[i] = Model_FindNode(acraft->inst, RE_IMAGE_PTR(names->swivel[i]), &acraft->swivelInfo[i]);
            else
                acraft->swivel[i] = NULL;
            if (names->barrel[i] != 0)
                acraft->barrel[i] = Model_FindNode(acraft->inst, RE_IMAGE_PTR(names->barrel[i]), &acraft->barrelInfo[i]);
            else
                acraft->barrel[i] = NULL;
            if (names->recoil[i] != 0)
                acraft->slide[i] = Model_FindNode(acraft->inst, RE_IMAGE_PTR(names->recoil[i]), &acraft->slideInfo[i]);
            else
                acraft->slide[i] = NULL;
        }
        acraft->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        s32 cls = a->side;
        acraft->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(cls)], obj);
        acraft->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(cls)], obj);
        if (a->inRadarList != 0)
            acraft->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
        else
            acraft->radarNode = NODE_NIL;
        AiSys_Create(&acraft->ai, 0, obj, (void*)AttackCraft_OnAiReset, NULL);
        acraft->engineOn = 0;
        const char* pathName = (const char*)a + a->path.name;
        if (pathName[0] != '-') {
            u8* Spline = Actor_Find(pathName);
            if (Spline == NULL)
                Assert_Fail("Spline != NULL", kAttackCraftFile, 0x42e);
            CraftActor* act = acraft->actor;
            AiMove_StartPathA(acraft->ai, Spline, acraft->MoveSpeed, act->path.start,
                              act->path.liftDist, act->path.liftRoll, 0);
            AiMove_SetFlags(acraft->ai, MOVEF_GROUND | MOVEF_GROUND_TILT, 0);
            AiMove_SetVar40(acraft->ai, acraft->actor->path_a0);
            AttackCraft_StartLoopSfx_4c(acraft);
        }
        {
            const AttackCraftShadowInfo* si = &g_AttackCraftShadow[acraft->kind];
            f32 enabled = si->fadeHeight;
            if (enabled < 0.0f || enabled > 0.0f) {       // (the original tests x != 0 with the unordered case skipped)
                acraft->shadow = Shadow_Create(si->halfWidth * acraft->scale, si->halfLength * acraft->scale, si->type);
                acraft->shadow->fadeHeight = si->fadeHeight;
                acraft->shadow->offsFwd = si->offsFwd * acraft->scale;
                acraft->shadow->heightShift = si->heightShift;
                acraft->shadow->maxAlpha = si->maxAlpha;
            } else {
                acraft->shadow = NULL;
            }
        }
        Sfx_AttachCraftGlows(&acraft->glows, acraft->inst);
        break;
    }
    case MSG_DESTROY: {
        CraftActor* a = acraft->actor;
        AttackCraft_StopLoopSfx(acraft);
        if (acraft->shadow != NULL)
            gsys_free(acraft->shadow);
        Ai_OnDestroyed(acraft->ai, Ai_GetHealth(acraft->ai) <= 0, a, 0, &a->base.destroyed.counter);
        AiSys_Destroy(&acraft->ai);
        Sfx_FreeGlows(&acraft->glows);
        Model_FreeInst(acraft->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        AttackCraft_UpdateTimers(acraft, dt * 4.0f);
        switch (acraft->state) {
        case ATTACK_NEW:
            acraft->state = ATTACK_MOVING;
            // fall through
        case ATTACK_MOVING: {
            CraftActor* a = acraft->actor;
            L3d_CheckZone(&acraft->body, dt, a->base.zones);
            AiMove_Update(acraft->ai, dt);
            AttackCraft_UpdateSpin(acraft, dt);
            AttackCraft_UpdateDrawFrames(acraft, dt);
            u8 type = acraft->kind;
            if (type == 0 || type == 1) {
                a = acraft->actor;
                Ai_SelectTarget(acraft->ai, a->targetMode1, a->targetMode2, dt);
                AttackCraft_UpdateMove(acraft, dt);
                AttackCraft_UpdateFollowLeader(acraft, dt);
                acraft->wakeTimer = acraft->wakeTimer - dt;
                if (!(acraft->wakeTimer > 0.0f)) { // wake timer ran out (or NaN)
                    if (g_CurrentLevelId == 3 && 0)       // constant false in the original
                        acraft->wakeTimer = 0.2f;
                    else
                        acraft->wakeTimer = 0.1f;
                    f32 s = acraft->scale;
                    if (type == 0) {
                        HalVec3 vel;
                        vel.x = 0.0f;
                        vel.y = 0.0f;
                        vel.z = s / 0.05f * -0.7f;
                        Sfx_SpawnWake(obj->id, &acraft->body.frame.pos, acraft->scale / 0.05f * 0.5f, 8.0f, 50.0f, 1.0f, 0.6f, &vel,
                                      acraft->scale / 0.05f * 0.8f);
                    } else {
                        ObjBody f0, f1;
                        HalMatrix m;
                        Model_GetLocator(acraft->inst, "wk1", 0, &f0.frame, &m, 0);
                        Model_GetLocator(acraft->inst, "wk1", 1, &f1.frame, &m, 1);
                        f0.vel = acraft->body.vel;
                        f1.vel = acraft->body.vel;
                        f0.frame.pos.y = f0.frame.pos.y - 0.1f;
                        f1.frame.pos.y = f1.frame.pos.y - 0.1f;
                        HalVec3 vel;
                        vel.x = acraft->scale / 0.0375f * -1.52f;
                        vel.y = -0.1f;
                        vel.z = acraft->scale / 0.0375f * -0.8f;
                        Sfx_SpawnWake(obj->id, (HalVec3*)&f0, acraft->scale / 0.0375f * 0.35f, 12.0f, 50.0f, 1.0f, 0.6f, &vel,
                                      acraft->scale / 0.0375f * 0.8f);
                        vel.x = acraft->scale / 0.0375f * 1.52f;
                        vel.y = -0.1f;
                        vel.z = acraft->scale / 0.0375f * -0.8f;
                        Sfx_SpawnWake(obj->id, (HalVec3*)&f1, acraft->scale / 0.0375f * 0.35f, 12.0f, 50.0f, 1.0f, 0.6f, &vel,
                                      acraft->scale / 0.0375f * 0.8f);
                    }
                }
            }
            break;
        }
        case ATTACK_DYING:
            AttackCraft_SpawnEffects(acraft);
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (acraft->actor->removeWhenFar == 0 || L3d_IsNearViewer(&acraft->body.frame.pos) != 0) {
            acraft->farTicks = 0;
        } else {
            acraft->farTicks = (u8)acraft->farTicks + g_FrameTicks;
            if (acraft->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(acraft->ai);
        if (acraft->glows.type != SFXGLOW_NONE)
            Sfx_AnimateGlows(&acraft->glows, acraft->inst, *(f32*)data);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if (acraft->engineOn != 0)
            snd3d_SetEmitter(&acraft->engine, &acraft->body.frame.pos, &acraft->body.vel, acraft->engineVolume);
        if (Model_Draw(args->view, acraft->inst, &acraft->body.frame, acraft->radius) != 0 &&
            acraft->glows.type != SFXGLOW_NONE)
            Sfx_DrawGlows(&acraft->glows, acraft->inst, (u8*)data); // (the whole draw args, not args->view)
        if (acraft->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &acraft->body.frame, acraft->shadow);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = acraft->ai;
        if (Ai_GetHealth(ai) > 0) {
            CraftActor* a;
            Sfx_SpawnImpactByType((u8*)data);
            AttackCraft_PlaySfx_2a(acraft);
            if (Ai_GetMode(ai) == SIDE_ENEMY && g_InFrontend == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                acraft->state = ATTACK_DYING;
                Node_Remove(acraft->objNode, obj);
                if (acraft->radarNode != NODE_NIL)
                    Node_Remove(acraft->radarNode, obj);
                a = acraft->actor;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                AttackCraft_StopLoopSfx(acraft);
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_FORWARD_HIT:
        Ai_ForwardHit(obj, data);
        break;
    case MSG_NOTE: {
        ActorNote* note = data;
        AiRec* ai = acraft->ai;
        switch (note->kind) {
        case NOTE_PATH_WAIT:
            AiMove_SetPathParams(ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
            break;
        case NOTE_SPEED:
            AiMove_SetSpeed(ai, note->speed.speed, note->speed.minSpeed, note->speed.blendTime, note->speed.relative);
            break;
        case NOTE_SIDE:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = note->side;
                Node_Remove(acraft->targetNode, obj);
                acraft->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(acraft->sideNode, obj);
                acraft->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(side)], obj);
                if (acraft->radarNode != NODE_NIL) {
                    Node_Remove(acraft->radarNode, obj);
                    if (acraft->actor->inRadarList != 0)
                        acraft->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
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
