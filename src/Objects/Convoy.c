// Object type Convoy (original src/Objects/Convoy.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Vehicles.h"
#include "main/viewport.h"
#include "main/frame_step.h"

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

// 0x0049AE85: the hit flash timers of the two guns and their recoil.
// (the Ghidra name UpdateTimers is right, the 0x38 member is the AI)
__attribute__((noinline)) void __cdecl Convoy_UpdateTimers(CONVOY_OBJECT_VARS* vars, f32 dt)
{
    for (int i = 0; i < 2; i++)
        Obj_StepFlashTimer(&vars->flash[i], &vars->recoil[i], dt);
}
RE_HOOK(0x0049AE85, Convoy_UpdateTimers);

// 0x0049A571: formation following of the two guns (pitch[i], yaw[i]); each one that follows the leader
// updates its own gun (index i).
__attribute__((noinline)) void __cdecl Convoy_UpdateFollowLeader(CONVOY_OBJECT_VARS* vars, f32 dt)
{
    for (int i = 0; i < 2; i++) {
        if (AiGroup_Leave(vars->ai) == 1) {
            ObjBody saved = vars->body;
            Obj_TiltFrameForFollow(&vars->body.frame, &saved.frame, vars->pitch[i], vars->yaw[i]);
            if (AiGroup_UpdateFollow(vars->ai) == 1) {
                switch (i) {
                case 0: Ai_UpdateGun(vars->ai, dt, 0, 0); break;
                case 1: Ai_UpdateGun(vars->ai, dt, 0, 1); break;
                }
            }
            vars->body = saved;
        }
    }
}
RE_HOOK(0x0049A571, Convoy_UpdateFollowLeader);

// 0x00499F77: engine loop (enginePitch 0x2000); three variants by kind
__attribute__((noinline)) void __cdecl Convoy_StartLoopSfx_4c(CONVOY_OBJECT_VARS* vars)
{
    vars->engineOn = 1;
    vars->enginePitch = 0x2000;
    switch (vars->kind) {
    case CONVOY_TRANSPORT: Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 5.0f, 0.4f, 0xf, 0x4c, 0x50, 0); break;
    case CONVOY_CARGO: Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 5.0f, 0.1f, 0xf, 0x4c, 0x50, 0); break;
    case CONVOY_COMBAT: Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 8.0f, 0.6f, 0xf, 0x4c, 0x78, 0); break;
    }
}
RE_HOOK(0x00499F77, Convoy_StartLoopSfx_4c);

// 0x0049ADB6: the loop of the turning guns, kept in the AI's ConvoyAi (turnPitch 0x2000);
// for all three kinds (all identical)
__attribute__((noinline)) void __cdecl Convoy_StartLoopSfx_4b(CONVOY_OBJECT_VARS* vars)
{
    ConvoyAi* p = vars->ai->vars;
    if (p->turnSoundOn == 0) {
        p->turnSoundOn = 1;
        p->turnPitch = 0x2000;
        switch (vars->kind) {
        case CONVOY_TRANSPORT:
        case CONVOY_CARGO:
        case CONVOY_COMBAT: Obj_StartLoopSfxAt(&p->turnSound, &vars->body.frame.pos, 8.0f, 0.1f, 7, 0x4b, 0x7f, 0x28); break;
        }
    }
}
RE_HOOK(0x0049ADB6, Convoy_StartLoopSfx_4b);

// 0x00499F44: stops the loop of the turning guns
__attribute__((noinline)) void __cdecl Convoy_StopLoopSfx_A(CONVOY_OBJECT_VARS* vars)
{
    ConvoyAi* p = vars->ai->vars;
    Obj_StopLoopSfxOf(&p->turnSoundOn, &p->turnSound);
}
RE_HOOK(0x00499F44, Convoy_StopLoopSfx_A);

// 0x0049A040: stops the engine loop
__attribute__((noinline)) void __cdecl Convoy_StopLoopSfx_B(CONVOY_OBJECT_VARS* vars) { Obj_StopLoopSfxOf(&vars->engineOn, &vars->engine); }
RE_HOOK(0x0049A040, Convoy_StopLoopSfx_B);

// 0x004987AB: one-shot sound 0x21 of the attack craft, by kind
__attribute__((noinline)) void __cdecl Convoy_PlaySfx_21(AttackCraftVars* vars)
{
    HalVec3* pos = &vars->body.frame.pos;
    switch (vars->kind) {
    case ATTACK_BOAT: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7d, 0x50); break;
    case ATTACK_SKIMMER: Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7d, 0x50); break;
    }
}
RE_HOOK(0x004987AB, Convoy_PlaySfx_21);

// 0x00499E1A: one-shot by kind: CONVOY_TRANSPORT and CONVOY_CARGO play 0x21, CONVOY_COMBAT plays 0x22
__attribute__((noinline)) void __cdecl Convoy_PlaySfx_21_22(CONVOY_OBJECT_VARS* vars)
{
    HalVec3* pos = &vars->body.frame.pos;
    switch (vars->kind) {
    case CONVOY_TRANSPORT: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7d, 0x50); break;
    case CONVOY_CARGO: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7d, 0x50); break;
    case CONVOY_COMBAT: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x22, 0x7d, 0x50); break;
    }
}
RE_HOOK(0x00499E1A, Convoy_PlaySfx_21_22);

// 0x00499EAF: one-shot sound 0x2a for all three kinds (identical)
__attribute__((noinline)) void __cdecl Convoy_PlaySfx_2a(CONVOY_OBJECT_VARS* vars)
{
    HalVec3* pos = &vars->body.frame.pos;
    switch (vars->kind) {
    case CONVOY_TRANSPORT:
    case CONVOY_CARGO:
    case CONVOY_COMBAT: Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x78, 0x50); break;
    }
}
RE_HOOK(0x00499EAF, Convoy_PlaySfx_2a);

// 0x0049B336: hover bob (hoverPhase, hoverRate, the actor's hoverHeight)
__attribute__((noinline)) void __cdecl Convoy_UpdateSpin(CONVOY_OBJECT_VARS* vars, f32 dt) { Obj_Hover(&vars->body.frame.pos, dt, &vars->hoverPhase, &vars->hoverRate, &vars->actor->hoverHeight); }
RE_HOOK(0x0049B336, Convoy_UpdateSpin);

// 0x00498820: level reset hook, clears the speech time
#define g_ConvoyComplainTime RE_GLOBAL(0x0064C3F0, f32)   // mission time from which the next friendly fire complaint is allowed
void __cdecl Convoy_ResetLevel() { *(u32*)&g_ConvoyComplainTime = 0; }
RE_HOOK(0x00498820, Convoy_ResetLevel);

// Fire parameters of the guns per kind: spread vector and an extra argument (always 10)
typedef struct ConvoyGunTable ConvoyGunTable;
struct ConvoyGunTable {
    f32 spread[3];
    f32 arg;
};
#define g_ConvoyGuns RE_ARRAY(0x005FDBA0, ConvoyGunTable)

// Shared body of the Convoy gun callbacks A/B/D: fires `weaponType` from locator "a"; the sound differs.
static s32 Convoy_AimGunCommon(GameObj* obj, s32 weaponType, f32 maxDis, f32 comp, u8 maxVol)
{
    CONVOY_OBJECT_VARS* vars = obj->data;
    ObjFrame gun;
    Model_GetLocator(vars->inst, "a", 0, &gun, NULL, 0);
    u8 car = vars->kind;
    f32 turn = ByDifficulty(vars->actor->aimTurn);
    if (turn != 0.0f)
        Ai_TurnToLeader(vars->ai, &gun, g_ConvoyGuns[car].arg, turn);
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, &gun, 0, &delay) == 1) {
        vars->flash[0] = 0.0f;
        Ai_FireWeapon(vars->ai, weaponType, &gun, g_ConvoyGuns[car].spread, 1, g_ConvoyGuns[car].arg, delay);
        Obj_PlaySfx3D(&vars->body.frame.pos, maxDis, comp, 0x48, maxVol, 0x28);
    }
    return 0;
}

// 0x0049A06D / 0x0049A199 / 0x0049A445: AI gun callbacks (weapon types 0, 2, 0). The pointer to the second per-car
// block read first by the original is unused.
s32 __cdecl Convoy_AimGun_A(GameObj* obj, s32 which) { (void)which; return Convoy_AimGunCommon(obj, SHOT_LASER, 18.0f, 0.5f, 0x6e); }
RE_HOOK(0x0049A06D, Convoy_AimGun_A);
s32 __cdecl Convoy_AimGun_B(GameObj* obj, s32 which) { (void)which; return Convoy_AimGunCommon(obj, SHOT_LASER_GREEN, 18.0f, 0.4f, 0x6e); }
RE_HOOK(0x0049A199, Convoy_AimGun_B);
s32 __cdecl Convoy_AimGun_D(GameObj* obj, s32 which) { (void)which; return Convoy_AimGunCommon(obj, SHOT_LASER, 19.0f, 0.5f, 0x78); }
RE_HOOK(0x0049A445, Convoy_AimGun_D);

// Tables of the two guns per kind (0x50 bytes each): aim offset of the target (x,y,z per gun), yaw
// and pitch limits, and the recoil slide of the barrel.
typedef struct ConvoyTurretTable ConvoyTurretTable;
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

// 0x00499AE0: AI reset. Clears both guns (yaw, pitch, recoil; flash = 1.0), takes
// MoveSpeed and TrackingSpeed from the actor (both must be positive), then arms the guns by
// kind: CONVOY_TRANSPORT -> A, CONVOY_CARGO -> B, CONVOY_COMBAT -> D on gun 0 plus C on gun 1.
__attribute__((noinline)) void __cdecl Convoy_OnAiReset(GameObj* obj)
{
    CONVOY_OBJECT_VARS* convoy = obj->data;
    CraftActor* a = convoy->actor;
    convoy->state = CONVOY_NEW;
    for (int i = 0; i < 2; i++) {
        convoy->yaw[i] = 0.0f;
        convoy->pitch[i] = 0.0f;
        convoy->flash[i] = 1.0f;
        convoy->recoil[i] = 0.0f;
    }
    convoy->unk_d2 = 0;
    convoy->MoveSpeed = convoy->actor->path.SplineSpeed;
    if (convoy->MoveSpeed <= 0.0f)
        Assert_Fail("convoy->MoveSpeed > 0.0f", kConvoyFile, 0xfc);
    Ai_InitHealth(convoy->ai, &convoy->actor->base.health, convoy->actor);
    Ai_SetMode(convoy->ai, (s16)convoy->actor->side);
    convoy->TrackingSpeed = ByDifficulty(convoy->actor->trackSpeed);
    if (convoy->TrackingSpeed <= 0.0f)
        Assert_Fail("convoy->TrackingSpeed > 0.0f", kConvoyFile, 0x102);
    a = convoy->actor;
    Ai_InitWander(convoy->ai, ByDifficulty(a->cone), ByDifficulty(a->range),
                  ByDifficulty(a->playerCone), ByDifficulty(a->playerRange));
    u8 car = convoy->kind;
    void* ai = convoy->ai;
    CraftActor* act = convoy->actor;
    s32 g0 = act->gunPeriod, g1 = act->gunPause, g2 = act->gunShots, g3 = act->gunVariance;
    if (car == 0) {
        Ai_SetupGun(ai, g0, g1, g2, g3, (void*)Convoy_AimGun_A, 0, g_ConvoyGuns[car].arg, 15.0f, 0);
    } else if (car == 1) {
        Ai_SetupGun(ai, g0, g1, g2, g3, (void*)Convoy_AimGun_B, 0, g_ConvoyGuns[car].arg, 15.0f, 0);
    } else if (car == 2) {
        Ai_SetupGun(ai, g0, g1, g2, g3, (void*)Convoy_AimGun_D, 0, g_ConvoyGuns[car].arg, 15.0f, 0);
        Ai_SetupGun(ai, g0, g1, g2, g3, (void*)Convoy_AimGun_C, 1, g_ConvoyGuns[3].arg, 15.0f, 0);
    }
}
RE_HOOK(0x00499AE0, Convoy_OnAiReset);

// 0x0049A2C5: twin gun callback (CONVOY_COMBAT, gun 1): locators "a_b" 0 and 1; both barrels turn toward the leader at
// the actor's aimTurn and fire together (weapon 0) when the aim check passes.
s32 __cdecl Convoy_AimGun_C(GameObj* obj, s32 which)
{
    (void)which;
    CONVOY_OBJECT_VARS* vars = obj->data;
    ObjFrame gunA, gunB;
    HalMatrix m;
    Model_GetLocator(vars->inst, "a_b", 0, &gunA, &m, 0);
    Model_GetLocator(vars->inst, "a_b", 1, &gunB, &m, 1);
    f32 turn = ByDifficulty(vars->actor->aimTurn);
    if (turn != 0.0f) {
        Ai_TurnToLeader(vars->ai, &gunA, g_ConvoyGuns[3].arg, turn);
        Ai_TurnToLeader(vars->ai, &gunB, g_ConvoyGuns[3].arg, turn);
    }
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, &gunA, 1, &delay) == 1) {
        vars->flash[1] = 0.0f;
        Ai_FireWeapon(vars->ai, SHOT_LASER, &gunA, g_ConvoyGuns[3].spread, 1, g_ConvoyGuns[3].arg, delay);
        Ai_FireWeapon(vars->ai, SHOT_LASER, &gunB, g_ConvoyGuns[3].spread, 0, g_ConvoyGuns[3].arg, delay);
        Obj_PlaySfx3D(&vars->body.frame.pos, 18.0f, 0.3f, 0x1d, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x0049A2C5, Convoy_AimGun_C);

// 0x0049A67E: turret tracking, once per gun i (0, 1): turns yaw[i] / pitch[i] toward the leader (offset by
// the kind's aim table), limited by TrackingSpeed * 30 deg/s and the kind's yaw / pitch limits (hitting a limit stops
// the motor sound); with no target both return to zero.
__attribute__((noinline)) void __cdecl Convoy_UpdateMove(CONVOY_OBJECT_VARS* vars, f32 dt)
{
    HalVec3* const kFwd = ((HalVec3*)(RE_ADDR(0x005FDB38)));   // (0, 0, 1)
    u8 car = vars->kind;
    for (s32 i = 0; i < 2; i++) {
        f32* yaw = &vars->yaw[i];
        f32* pitch = &vars->pitch[i];
        if (Ai_HasTarget(vars->ai) == 1 && Ai_TargetInRange(vars->ai) == 1) {
            u8 targetBuf[0x30];
            f32* target = Ai_GetTargetFrame(vars->ai, ((f32*)(targetBuf)));
            HalMatrix m, inv;
            Frame_ToMatrix(&m, &vars->body.frame, 1.0f);
            hal_MtxInverse(&inv, &m);
            HalVec3 local, dir, cur;
            hal_MtxTransformPoint(&inv, ((HalVec3*)(target)), &local);
            const ConvoyTurretTable* t = &g_ConvoyTurrets[car];
            local.x = (*t).aimOfs[i][0] * vars->scale + local.x;
            local.y = (*t).aimOfs[i][1] * vars->scale + local.y;
            local.z = (*t).aimOfs[i][2] * vars->scale + local.z;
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
            if (dt * 30.0f * vars->TrackingSpeed < angle)
                angle = dt * 30.0f * vars->TrackingSpeed;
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
            if (*yaw > (*t).yawMax[i]) {
                *yaw = (*t).yawMax[i];
                startSfx = false;
            } else if (*yaw < (*t).yawMin[i]) {
                *yaw = (*t).yawMin[i];
                startSfx = false;
            }
            if (*pitch > (*t).pitchMax[i]) {
                *pitch = (*t).pitchMax[i];
                startSfx = false;
            } else if (*pitch < (*t).pitchMin[i]) {
                *pitch = (*t).pitchMin[i];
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
            if (dt * 30.0f * vars->TrackingSpeed < angle)
                angle = dt * 30.0f * vars->TrackingSpeed;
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

// 0x0049AFA0: rebuilds the matrices of the two swivels (yaw about Y) and the
// two barrels (slide back along Z by the recoil * table, then pitch
// about X), then the model root matrix from the frame.
__attribute__((noinline)) void __cdecl Convoy_UpdateDrawFrames(CONVOY_OBJECT_VARS* vars, f32 dt)
{
    (void)dt;   // the original's callers pass it, the function ignores it
    u8 car = vars->kind;
    for (s32 i = 0; i < 2; i++) {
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
            hal_MtxAddTranslation(m, 0.0f, 0.0f, -vars->recoil[i] * g_ConvoyTurrets[car].recoil[i]);
            hal_MtxRotateX(m, vars->pitch[i]);
            Obj_NodeMatrixEnd(m, info);
        }
    }
    Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame, vars->scale);
}
RE_HOOK(0x0049AFA0, Convoy_UpdateDrawFrames);

// Per car type shadow description, 0x1c bytes at 0x5FDB48. The first four words are copied into the shadow block as is.
typedef struct ConvoyShadowInfo ConvoyShadowInfo;
struct ConvoyShadowInfo {
    f32 fadeHeight;  // +0x00
    f32 heightShift; // +0x04
    f32 halfLength;  // +0x08
    f32 halfWidth;   // +0x0c
    f32 offsFwd;     // +0x10 (times the model scale)
    f32 maxAlpha;    // +0x14
    u16 type;        // +0x18 material type for Shadow_Create
    u16 pad;
};
_Static_assert(sizeof(ConvoyShadowInfo) == 0x1c, "ConvoyShadowInfo");
#define g_ConvoyShadow RE_ARRAY(0x005FDB48, ConvoyShadowInfo)

// Model node names per kind, 0x50 bytes at 0x5FDBE0: the swivels, the barrels.
typedef struct ConvoyNodeNames ConvoyNodeNames;
struct ConvoyNodeNames {     // names: RE_IMAGE_PTR, 0 = none
    u32 swivel[2];
    u32 barrel[2];
    u8 pad[0x40];
};
RE_LAYOUT(ConvoyNodeNames, 0x50);
#define g_ConvoyNodes RE_IMAGE(0x005FDBE0, ConvoyNodeNames)


// 0x0049882F: convoy cars (actor types 0x2b rebel transport, 0x2d cargo, 0x2e combat ship). obj->data is the small object
// memory (no allocation). Always returns 1. Only message 1 creates (no clone message).
s32 __cdecl Convoy_Handler(GameObj* obj, s16 msg, void* data)
{
    CONVOY_OBJECT_VARS* convoy = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        CraftActor* a = data;
        const char* modelName = NULL;
        ConvoyAi* block;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(CONVOY_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kConvoyFile, 0x3ce);
        convoy->actor = a;
        switch (a->base.hdr.BaseType) {
        case ACTORTYPE_REBEL_TRANSPORT:
            convoy->kind = CONVOY_TRANSPORT;
            modelName = "reb_transport";
            break;
        case ACTORTYPE_CARGO:
            convoy->kind = CONVOY_CARGO;
            modelName = "cargo_v01";
            break;
        case ACTORTYPE_REBEL_COMBAT:
            convoy->kind = CONVOY_COMBAT;
            modelName = "r_combat";
            break;
        default:
            Assert_Fail("0", kConvoyFile, 0x3d6);
            break;
        }
        convoy->inst = Model_CreateInst(modelName);
        if (convoy->inst == NULL)
            Assert_Fail("convoy->inst != NULL", kConvoyFile, 0x3e6);
        convoy->inst->lodDist = (f32*)RE_ADDR(0x005FDB30);
        convoy->body.frame.pos.x = a->base.hdr.pos.x;
        convoy->body.frame.pos.y = a->base.hdr.pos.y;
        convoy->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&convoy->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        convoy->body.vel.z = 0.0f;
        convoy->body.vel.y = 0.0f;
        convoy->body.vel.x = 0.0f;
        f32 inv = 1.0f / convoy->inst->def->radius;
        f32 scale = inv * a->base.scale.x;               // (kept in a float so that the later products use the rounded value)
        convoy->scale = scale;
        HalMatrix* mtx = &convoy->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, convoy->body.frame.pos.x, convoy->body.frame.pos.y, convoy->body.frame.pos.z);
        convoy->radius = convoy->inst->def->sphereScale * scale;
        obj->frame = &convoy->body.frame;
        obj->inst = convoy->inst;
        convoy->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        s32 cls = a->side;
        convoy->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(cls)], obj);
        convoy->farTicks = 0;
        convoy->hoverPhase = Obj_RandSigned(64.0640640258789f);
        convoy->hoverRate = 1.0f;
        for (s32 i = 0; i < 2; i++) {
            const ConvoyNodeNames* names = &g_ConvoyNodes[convoy->kind];
            if (names->swivel[i] != 0)
                convoy->swivel[i] = Model_FindNode(convoy->inst, RE_IMAGE_PTR(names->swivel[i]), &convoy->swivelInfo[i]);
            else
                convoy->swivel[i] = NULL;
            names = &g_ConvoyNodes[convoy->kind];
            if (names->barrel[i] != 0)
                convoy->barrel[i] = Model_FindNode(convoy->inst, RE_IMAGE_PTR(names->barrel[i]), &convoy->barrelInfo[i]);
            else
                convoy->barrel[i] = NULL;
        }
        convoy->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(cls)], obj);
        if (a->inRadarList != 0)
            convoy->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
        else
            convoy->radarNode = NODE_NIL;
        AiSys_Create(&convoy->ai, sizeof(ConvoyAi), obj, (void*)Convoy_OnAiReset, NULL);
        block = convoy->ai->vars;
        block->turnSoundOn = 0;
        convoy->engineOn = 0;
        const char* pathName = (const char*)a + a->path.name;
        if (pathName[0] != '-') {
            u8* Spline = Actor_Find(pathName);
            if (Spline == NULL)
                Assert_Fail("Spline != NULL", kConvoyFile, 0x429);
            CraftActor* act = convoy->actor;
            AiMove_StartPathA(convoy->ai, Spline, convoy->MoveSpeed, act->path.start,
                              act->path.liftDist, act->path.liftRoll, 0);
            AiMove_SetVar40(convoy->ai, convoy->actor->path_a0);
            AiMove_SetFlags(convoy->ai, MOVEF_NOTE_SPEED | MOVEF_NOTE_WAITED | MOVEF_GROUND | MOVEF_GROUND_TILT, 0);
            Convoy_StartLoopSfx_4c(convoy);
        }
        {
            const ConvoyShadowInfo* si = &g_ConvoyShadow[convoy->kind];
            convoy->shadow = Shadow_Create(si->halfWidth * scale, si->halfLength * scale, si->type);
            si = &g_ConvoyShadow[convoy->kind];
            convoy->shadow->fadeHeight = si->fadeHeight;
            convoy->shadow->offsFwd = si->offsFwd * scale;
            convoy->shadow->heightShift = si->heightShift;
            convoy->shadow->maxAlpha = si->maxAlpha;
        }
        Sfx_AttachCraftGlows(&block->glows, convoy->inst);
        break;
    }
    case MSG_DESTROY: {
        ConvoyAi* block = convoy->ai->vars;
        CraftActor* a;
        Convoy_StopLoopSfx_A(convoy);
        Convoy_StopLoopSfx_B(convoy);
        Sfx_FreeGlows(&block->glows);
        if (convoy->shadow != NULL)
            gsys_free(convoy->shadow);
        a = convoy->actor;
        Ai_OnDestroyed(convoy->ai, Ai_GetHealth(convoy->ai) <= 0, a, 0, &a->base.destroyed.counter);
        AiSys_Destroy(&convoy->ai);
        Model_FreeInst(convoy->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        ConvoyAi* block = convoy->ai->vars;
        Convoy_UpdateTimers(convoy, dt * 4.0f);
        switch (convoy->state) {
        case CONVOY_NEW:
            convoy->state = CONVOY_MOVING;
            // fall through
        case CONVOY_MOVING: {
            CraftActor* a = convoy->actor;
            L3d_CheckZone(&convoy->body, dt, a->base.zones);
            AiMove_Update(convoy->ai, dt);
            Convoy_UpdateSpin(convoy, dt);
            Convoy_UpdateDrawFrames(convoy, dt);
            a = convoy->actor;
            Ai_SelectTarget(convoy->ai, a->targetMode1, a->targetMode2, dt);
            Convoy_UpdateMove(convoy, dt);
            Convoy_UpdateFollowLeader(convoy, dt);
            break;
        }
        case CONVOY_DYING: {
            Convoy_UpdateDrawFrames(convoy, dt);
            u8 car = convoy->kind;
            if (car <= 1) {                               // transport / cargo ship: two fragments per round, front and back
                s32 pieces = (crt_rand() & 1) + 2;
                for (s32 i = 0; i < pieces; i++) {
                    HalVec3 pos, vel;
                    Sfx_RandomConeDir(&pos, &vel, convoy->radius / 2.0f, 0x5a, 0, 0);
                    pos.x = ((convoy->body.frame.fwd.x * convoy->radius) / 1.5f + convoy->body.frame.pos.x) + pos.x;
                    pos.y = ((convoy->body.frame.fwd.y * convoy->radius) / 1.5f + convoy->body.frame.pos.y) + pos.y;
                    pos.z = ((convoy->body.frame.fwd.z * convoy->radius) / 1.5f + convoy->body.frame.pos.z) + pos.z;
                    Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
                    Sfx_SpawnDebris(&pos, &vel, 30.0f, 0.8f, 0.3f);
                    Sfx_RandomConeDir(&pos, &vel, convoy->radius / 2.0f, 0x5a, 0, 0);
                    pos.x = (convoy->body.frame.pos.x - ((convoy->body.frame.fwd.x * convoy->radius) / 1.5f)) + pos.x;
                    pos.y = (convoy->body.frame.pos.y - ((convoy->body.frame.fwd.y * convoy->radius) / 1.5f)) + pos.y;
                    pos.z = (convoy->body.frame.pos.z - ((convoy->body.frame.fwd.z * convoy->radius) / 1.5f)) + pos.z;
                    Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
                    Sfx_SpawnDebris(&pos, &vel, 30.0f, 0.8f, 0.3f);
                }
                Sfx_SpawnSmokeEmitter(&convoy->body.frame.pos, -1, 1.0f, 0.7f, 1.2f, 0.5f);
                ObjBody sw;
                sw = convoy->body;
                sw.vel.x = convoy->radius * 0.4f;
                sw.vel.y = convoy->radius * 0.4f;
                sw.vel.z = convoy->radius * 0.9f;
                Sfx_SpawnShockwave(2, &sw, NULL, convoy->radius * 1.0f, convoy->radius * 1.5f, 0.35f);
                Shadow_CreateObject(&convoy->body.frame, g_ConvoyShadow[convoy->kind].halfWidth * convoy->scale * 4.0f,
                                    g_ConvoyShadow[convoy->kind].halfLength * convoy->scale * 1.5f, SHADOW_BURN);
            } else {                                      // combat ship
                s32 pieces = crt_rand() % 3 + 3;
                for (s32 i = 0; i < pieces; i++) {
                    HalVec3 pos, vel;
                    Sfx_RandomConeDir(&pos, &vel, convoy->radius / 2.0f, 0x5a, 0, 0);
                    pos.x = pos.x + convoy->body.frame.pos.x;
                    pos.y = pos.y + convoy->body.frame.pos.y;
                    pos.z = pos.z + convoy->body.frame.pos.z;
                    Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
                    Sfx_SpawnDebris(&pos, &vel, 30.0f, 0.8f, 0.3f);
                }
                Sfx_SpawnSmokeEmitter(&convoy->body.frame.pos, -1, 1.0f, 0.7f, 1.2f, 0.5f);
                ObjBody sw;
                sw = convoy->body;
                sw.vel.x = convoy->radius * 0.8f;
                sw.vel.y = convoy->radius * 0.4f;
                sw.vel.z = convoy->radius * 0.8f;
                Sfx_SpawnShockwave(2, &sw, NULL, convoy->radius * 1.0f, convoy->radius * 1.5f, 0.35f);
                Shadow_CreateObject(&convoy->body.frame, g_ConvoyShadow[convoy->kind].halfWidth * convoy->scale * 2.5f,
                                    g_ConvoyShadow[convoy->kind].halfLength * convoy->scale * 1.5f, SHADOW_BURN);
            }
            Explosion_Spawn(&convoy->body.frame.pos, convoy->radius * 5.0f);
            Convoy_PlaySfx_21_22(convoy);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (L3d_IsNearViewer(&convoy->body.frame.pos) != 0 || convoy->actor->removeWhenFar == 0) {
            convoy->farTicks = 0;
        } else {
            convoy->farTicks = (u8)convoy->farTicks + g_FrameTicks;
            if (convoy->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(convoy->ai);
        if (block->glows.type != 0xff)
            Sfx_AnimateGlows(&block->glows, convoy->inst, *(f32*)data);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        ConvoyAi* block = convoy->ai->vars;
        if (block->turnSoundOn != 0)
            snd3d_SetEmitter(&block->turnSound, &convoy->body.frame.pos, &convoy->body.vel, 0x7f);
        if (convoy->engineOn != 0)
            snd3d_SetEmitter(&convoy->engine, &convoy->body.frame.pos, &convoy->body.vel, 0x7f);
        if (Model_Draw(args->view, convoy->inst, &convoy->body.frame, convoy->radius) != 0 && block->glows.type != 0xff)
            Sfx_DrawGlows(&block->glows, convoy->inst, (u8*)data);
        if (convoy->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &convoy->body.frame, convoy->shadow);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = convoy->ai;
        if (Ai_GetHealth(ai) > 0) {
            Sfx_SpawnImpactByType((u8*)data);
            Convoy_PlaySfx_2a(convoy);
            if (Ai_GetMode(ai) == SIDE_ENEMY && g_InFrontend == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                CraftActor* a;
                convoy->state = CONVOY_DYING;
                Node_Remove(convoy->objNode, obj);
                Node_Remove(convoy->targetNode, obj);
                Node_Remove(convoy->sideNode, obj);
                if (convoy->radarNode != NODE_NIL)
                    Node_Remove(convoy->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
                a = convoy->actor;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                Convoy_StopLoopSfx_A(convoy);
                Convoy_StopLoopSfx_B(convoy);
            } else if (hit->shooterId != NODE_NIL && Ai_GetMode(ai) == SIDE_FRIEND && hit->shooterId == (Player_GetObjId(0) & 0xffff) &&
                       g_ConvoyComplainTime < g_MissionTime) {   // the player hit a friendly: complain at most every 20 s
                g_ConvoyComplainTime = g_MissionTime + 20.0f;
                Speech_Queue(0x217, 0x73, 0, 0);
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
        AiRec* ai = convoy->ai;
        switch (note->kind) {
        case NOTE_PATH_WAIT:
            AiMove_SetPathParams(ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
            break;
        case NOTE_SIDE:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = note->side;
                Node_Remove(convoy->targetNode, obj);
                convoy->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(convoy->sideNode, obj);
                convoy->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(side)], obj);
                if (convoy->radarNode != NODE_NIL) {
                    Node_Remove(convoy->radarNode, obj);
                    if (convoy->actor->inRadarList != 0)
                        convoy->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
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
RE_HOOK(0x0049882F, Convoy_Handler);
