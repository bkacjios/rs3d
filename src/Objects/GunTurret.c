// Object type Turret (original src/Objects/GunTurret.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Ground.h"
#include "main/viewport.h"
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
__attribute__((noinline)) void __cdecl Turret_StopLoopSfx(GTURRET_OBJECT_VARS* vars)
{
    Obj_StopLoopSfxOf(&vars->turnSoundOn, &vars->turnSound);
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

// 0x0049FEA5: target selection with the actor's targetMode (second mode 6 = unchanged); the state
// is set to TURRET_ACTIVE whether or not a target was found.
__attribute__((noinline)) void __cdecl Turret_SelectTarget(GTURRET_OBJECT_VARS* vars, f32 dt)
{
    TurretActor* actor = vars->actor;
    Ai_SelectTarget(vars->ai, actor->targetMode, AITARGET_NONE, dt);
    vars->state = TURRET_ACTIVE;
}
RE_HOOK(0x0049FEA5, Turret_SelectTarget);

// 0x004A0588: hit flash timer and its recoil
__attribute__((noinline)) void __cdecl Turret_UpdateTimers(GTURRET_OBJECT_VARS* vars, f32 dt)
{
    Obj_StepFlashTimer(&vars->flash, &vars->recoil, dt);
}
RE_HOOK(0x004A0588, Turret_UpdateTimers);

// 0x004A03FC: loop of the turning turret (turnPitch 0x2000)
__attribute__((noinline)) void __cdecl Turret_StartLoopSfx_27(GTURRET_OBJECT_VARS* vars)
{
    if (vars->turnSoundOn == 0) {
        vars->turnSoundOn = 1;
        vars->turnPitch = 0x2000;
        Obj_StartLoopSfxAt(&vars->turnSound, &vars->body.frame.pos, 8.0f, 0.1f, 7, 0x27, 0x64, 0x28);
    }
}
RE_HOOK(0x004A03FC, Turret_StartLoopSfx_27);

// 0x0049F4A4: AI gun callback for the second barrel: locator "a", wobble, and fire weapon type 0 when the aim allows.
// Always returns 0.
__attribute__((noinline)) s32 __cdecl Turret_AimGun_B(GameObj* obj, s32 which)
{
    (void)which;
    static const f32 kSpread[3] = {2.0f, 2.0f, 4.0f};
    GTURRET_OBJECT_VARS* vars = obj->data;
    ObjFrame gun;
    Model_GetLocator(vars->inst, "a", 0, &gun, NULL, 0);
    Ai_Wobble(vars->ai, &gun, 0);
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, &gun, 0, &delay) == 1) {
        Ai_FireWeapon(vars->ai, SHOT_LASER, &gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(&vars->body.frame.pos, 15.0f, 0.5f, 0x16, 0x7f, 0x28);
    }
    return 0;
}
RE_HOOK(0x0049F4A4, Turret_AimGun_B);

static const char kTurretFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GunTurret.c";
#define g_TurretMuzzleY RE_ARRAY(0x005FE1F8, f32)   // per TurretKind: height factor of the aim point
#define g_TurretPitchHi RE_ARRAY(0x005FE210, f32)   // per type, stride 2 floats: allowed pitch up (degrees)
#define g_TurretPitchLo RE_ARRAY(0x005FE214, f32)   // same stride: allowed pitch down (stored as a limit on -pitch)

// 0x0049F345: AI gun callback of the standard twin turret: two barrels "a_b" (sub 0 and 1), both must be aimed to fire
// (weapon type 2). Fires the second barrel with target flag 0. Always returns 0.
__attribute__((noinline)) s32 __cdecl Turret_AimGun_A(GameObj* obj)
{
    GTURRET_OBJECT_VARS* vars = obj->data;
    static const f32 kSpread[3] = {2.0f, 2.0f, 4.0f};
    ObjFrame gunA, gunB;
    HalMatrix m;
    Model_GetLocator(vars->inst, "a_b", 0, &gunA, &m, 0);
    Model_GetLocator(vars->inst, "a_b", 1, &gunB, &m, 1);
    Ai_Wobble(vars->ai, &gunA, 0);
    Ai_Wobble(vars->ai, &gunB, 1);
    f32 delayA, delayB;
    if (AiMove_GunAimSpeed(vars->ai, &gunA, 0, &delayA) == 1 &&
        AiMove_GunAimSpeed(vars->ai, &gunB, 0, &delayB) == 1) {
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gunA, kSpread, 1, 10.0f, delayA);
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gunB, kSpread, 0, 10.0f, delayB);
        vars->flash = 0.0f;
        Obj_PlaySfx3D(&vars->body.frame.pos, 18.0f, 0.5f, 0x16, 0x7f, 0x28);
    }
    return 0;
}
RE_HOOK(0x0049F345, Turret_AimGun_A);

// Fires the heavy shell(s) of Turret_AimGun_C / D from the two barrels "a_b". Without `twin` both barrels fire
// per call, with it they alternate (`barrel` toggles). A shell can carry a message (`sendMsg`).
static void Turret_FireShells(GTURRET_OBJECT_VARS* vars, ObjFrame* f0, ObjFrame* f1, bool twin, bool sendMsg, const ShellInit* init,
                              bool shockwave)
{
    void* ai = vars->ai;
    u16 first = NODE_NIL, second = NODE_NIL;
    f32 delay0, delay1;
    if (!twin) {
        if (AiMove_GunAimSpeed(ai, f0, 0, &delay0) == 1) {
            first = Ai_FireWeapon(ai, SHOT_AI_MISSILE, f0, NULL, 0, 5.0f, delay0);
            if (shockwave)
                Shockwave_SpawnType(&f0->pos, -0x80);
        }
        if (AiMove_GunAimSpeed(ai, f1, 0, &delay1) == 1) {
            second = Ai_FireWeapon(ai, SHOT_AI_MISSILE, f1, NULL, 0, 5.0f, delay1);
            if (shockwave)
                Shockwave_SpawnType(&f1->pos, -0x80);
        }
    } else {
        vars->barrel ^= 1;
        ObjFrame* f = vars->barrel == 0 ? f1 : f0;
        f32 delay;
        if (AiMove_GunAimSpeed(ai, f, 0, &delay) == 1) {
            first = Ai_FireWeapon(ai, SHOT_AI_MISSILE, f, NULL, 0, 5.0f, delay);
            if (shockwave)
                Shockwave_SpawnType(&f->pos, -0x80);
        }
    }
    if (sendMsg) {
        if (first != NODE_NIL)
            msg_SendToList(first, MSG_MODIFY_SHOT, ((ShellInit*)(init)));
        if (second != NODE_NIL)
            msg_SendToList(second, MSG_MODIFY_SHOT, ((ShellInit*)(init)));
    }
    if (first != NODE_NIL || second != NODE_NIL)
        Obj_PlaySfx3D(&vars->body.frame.pos, 19.0f, 0.5f, 0x30, 0x7f, 0x28);
}

// 0x0049F557: gun callback of the TURRET_ARTILLERY. Only while the leader (target) is below 1/4 of the shells' `height`
// and `ammo` is positive: ammo drops by 1 (2 without
// `alternate`), the barrels fire shells (weapon 0xb) with shockwaves. Returns 1 when the ammo ran out.
__attribute__((noinline)) s32 __cdecl Turret_AimGun_C(GameObj* obj)
{
    GTURRET_OBJECT_VARS* vars = obj->data;
    TurretShells* shells = &vars->actor->artillery;
    f32 leaderBuf[12];
    f32* leader = AiGroup_GetLeaderPos(vars->ai, leaderBuf);
    s32 result = 0;
    if (leader[1] <= shells->height * 0.25f) {
        s32* ammo = &ByDifficulty(shells->ammo);
        if (*ammo > 0) {
            *ammo = *ammo - (2 - (shells->alternate != 0));
            result = *ammo < 1;
            ShellInit init;
            init.type = SHOTMOD_TARGET;
            init.leader = AiGroup_GetLeader(vars->ai);
            init.life = ((f32)ByDifficulty(shells->life)) * 0.033333335f;
            init.p8 = 0.0f;
            init.pC = 0.0f;
            init.minusOne = -1.0f;
            init.mode = 2;
            ObjFrame f0, f1;
            HalMatrix m;
            Model_GetLocator(vars->inst, "a_b", 0, &f0, &m, 0);
            Model_GetLocator(vars->inst, "a_b", 1, &f1, &m, 1);
            Ai_Wobble(vars->ai, &f0, 0);
            Ai_Wobble(vars->ai, &f1, 1);
            Turret_FireShells(vars, &f0, &f1, shells->alternate != 0, shells->homing != 0, &init, true);
        }
    }
    return result;
}
RE_HOOK(0x0049F557, Turret_AimGun_C);

// 0x0049F97A: gun callback of the TURRET_TWIN. Without hasShells: plain twin cannons (like A). Otherwise like C
// but without shockwaves. Always returns 0.
__attribute__((noinline)) s32 __cdecl Turret_AimGun_D(GameObj* obj)
{
    GTURRET_OBJECT_VARS* vars = obj->data;
    TurretShells* shells = &vars->actor->twin.shells;
    static const f32 kSpread[3] = {2.0f, 2.0f, 4.0f};
    ObjFrame f0, f1;
    HalMatrix m;
    if (!vars->actor->twin.hasShells) {
        Model_GetLocator(vars->inst, "a_b", 0, &f0, &m, 0);
        Model_GetLocator(vars->inst, "a_b", 1, &f1, &m, 1);
        Ai_Wobble(vars->ai, &f0, 0);
        Ai_Wobble(vars->ai, &f1, 1);
        f32 d0, d1;
        if (AiMove_GunAimSpeed(vars->ai, &f0, 0, &d0) == 1 &&
            AiMove_GunAimSpeed(vars->ai, &f1, 0, &d1) == 1) {
            Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &f0, kSpread, 1, 10.0f, d0);
            Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &f1, kSpread, 0, 10.0f, d1);
            Obj_PlaySfx3D(&vars->body.frame.pos, 18.0f, 0.5f, 0x16, 0x7f, 0x28);
        }
    } else {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(vars->ai, leaderBuf);
        s32* ammo = &ByDifficulty(shells->ammo);
        if (leader[1] <= shells->height * 0.25f && *ammo > 0) {
            *ammo = *ammo - (2 - (shells->alternate != 0));
            ShellInit init;
            init.type = SHOTMOD_TARGET;
            init.leader = AiGroup_GetLeader(vars->ai);
            init.life = ((f32)ByDifficulty(shells->life)) * 0.033333335f;
            init.p8 = 0.0f;
            init.pC = 0.0f;
            init.minusOne = -1.0f;
            init.mode = 2;
            Model_GetLocator(vars->inst, "a_b", 0, &f0, &m, 0);
            Model_GetLocator(vars->inst, "a_b", 1, &f1, &m, 1);
            Ai_Wobble(vars->ai, &f0, 0);
            Ai_Wobble(vars->ai, &f1, 1);
            Turret_FireShells(vars, &f0, &f1, shells->alternate != 0, shells->homing != 0, &init, false);
        }
    }
    return 0;
}
RE_HOOK(0x0049F97A, Turret_AimGun_D);

// 0x0049EFDE: AI reset. The state is TURRET_WRECK when the AI has no health, else TURRET_NEW. The gun callback depends on
// the kind: TURRET_ARTILLERY C, TURRET_REBEL B, TURRET_TWIN D, others A.
__attribute__((noinline)) void __cdecl Turret_OnAiReset(GameObj* obj)
{
    GTURRET_OBJECT_VARS* turret = obj->data;
    if (Ai_InitHealth(turret->ai, &turret->actor->base.health,
                      turret->actor) < 1)
        turret->state = TURRET_WRECK;
    else
        turret->state = TURRET_NEW;
    turret->blastTimer = 0.0f;
    turret->flash = 1.0f;
    turret->recoil = 0.0f;
    turret->barrel = 0;
    turret->TrackingSpeed = ByDifficulty(turret->actor->trackSpeed);
    if (turret->TrackingSpeed <= 0.0f)
        Assert_Fail("turret->TrackingSpeed > 0.0f", kTurretFile, 0xa7);
    TurretActor* a = turret->actor;
    Ai_InitWander(turret->ai, ByDifficulty(a->cone), ByDifficulty(a->range),
                  ByDifficulty(a->playerCone), ByDifficulty(a->playerRange));
    Ai_SetMode(turret->ai, (s16)turret->actor->side);
    a = turret->actor;
    void* cb;
    f32 p1, p2;
    switch (turret->kind) {
    case TURRET_ARTILLERY: cb = (void*)Turret_AimGun_C; p1 = 5.0f; p2 = 50.0f; break;
    case TURRET_REBEL: cb = (void*)Turret_AimGun_B; p1 = 10.0f; p2 = 15.0f; break;
    case TURRET_TWIN: cb = (void*)Turret_AimGun_D; p1 = 10.0f; p2 = 50.0f; break;
    default: cb = (void*)Turret_AimGun_A; p1 = 10.0f; p2 = 15.0f; break;
    }
    Ai_SetupGun(turret->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance, cb, 0,
                p1, p2, ByDifficulty(a->gun_bc));
}
RE_HOOK(0x0049EFDE, Turret_OnAiReset);

// 0x0049FED5: aims the turret at the leader. Yaw and pitch are stored 180 degrees offset (the model faces
// -Z); the frame's forward vector is rotated by them just long enough to ask the group code whether to follow.
// It turns at TrackingSpeed, the aim point is lifted by g_TurretMuzzleY[kind] * scale. Pitch is limited per kind; the turn loop
// sound runs while turning faster than 10 degrees.
__attribute__((noinline)) void __cdecl Turret_UpdateMove(GTURRET_OBJECT_VARS* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FE1D8)));   // (0, 0, 1)
    HalVec3 savedFwd = vars->body.frame.fwd;
    HalMatrix tilt;
    hal_MtxSetRotX(&tilt, vars->pitch);
    hal_MtxRotateY(&tilt, vars->yaw + 180.0f);
    hal_MtxTransformPoint(&tilt, &savedFwd, &vars->body.frame.fwd);
    bool follow = AiGroup_Leave(vars->ai) == 1 && AiGroup_UpdateFormation(vars->ai) == 1;
    vars->body.frame.fwd = savedFwd;
    if (!follow)
        return;
    f32 leaderBuf[12];
    f32* leader = AiGroup_GetLeaderPos(vars->ai, leaderBuf);
    f32 steer[3];
    AiMove_SteerToward(&vars->body.frame, leader, vars->kind == TURRET_ARTILLERY ? 5.0f : 10.0f, steer);
    HalMatrix m, inv;
    Frame_ToMatrix(&m, &vars->body.frame, 1.0f);
    hal_MtxInverse(&inv, &m);
    HalVec3 cur, dir, axis;
    hal_MtxTransformPoint(&inv, ((HalVec3*)(steer)), &cur);
    cur.y = g_TurretMuzzleY[vars->kind] * vars->scale + cur.y;
    hal_VecNormalizeTo(&dir, &cur);
    hal_MtxSetRotX(&m, vars->pitch + 180.0f);
    hal_MtxRotateY(&m, vars->yaw);
    hal_MtxTransformPoint(&m, kForward, &cur);
    f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
    if (angle <= 0.001f) {
        Turret_StopLoopSfx(vars);
        return;
    }
    bool slow = angle <= 10.0f;
    if (dt * 30.0f * vars->TrackingSpeed < angle)
        angle = dt * 30.0f * vars->TrackingSpeed;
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
    vars->yaw = angle + 180.0f;
    vars->pitch = Turret_SignedAnglePitch(kForward, &axis) + 180.0f;
    s32 type = vars->kind;
    f32* pitch = &vars->pitch;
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

// 0x004A0452: swaps in the wreck model of the kind and rebuilds its matrix from the actor's scale,
// rotation and the object position.
__attribute__((noinline)) void __cdecl Turret_SwapModel(GTURRET_OBJECT_VARS* turret)
{
    Model_FreeInst(turret->inst);
    const char* name;
    switch (turret->kind) {
    case TURRET_MEGA: name = "megaturdst"; break;
    case TURRET_REBEL: name = "r_tur_dst"; break;
    case TURRET_TWIN: name = "b_ttu_dst"; break;
    default: name = "i_gtu_hi_dst"; break;
    }
    turret->inst = Model_CreateInst(name);
    if (turret->inst == NULL)
        Assert_Fail("turret->inst", kTurretFile, 0x2da);
    TurretActor* actor = turret->actor;
    HalMatrix* m = &turret->inst->nodes[0].local;
    hal_MtxSetScale(m, actor->base.scale.x, actor->base.scale.y, actor->base.scale.z);
    hal_MtxRotateX(m, actor->base.hdr.euler.x);
    hal_MtxRotateY(m, actor->base.hdr.euler.y);
    hal_MtxRotateZ(m, actor->base.hdr.euler.z);
    hal_MtxAddTranslation(m, turret->body.frame.pos.x, turret->body.frame.pos.y, turret->body.frame.pos.z);
}
RE_HOOK(0x004A0452, Turret_SwapModel);

RE_FUNC(0x0058F4A0, u32, __fastcall, sndFXPitchBend, (u32 voice, u16 pitch));

// 0x0049D9A0: gun turrets (actor types 0x1e twin turret "i_mtu_hi", 0x28 mega turret, 0x41 "r_tur_hi", 0x42 "b_ttu_hi", every
// other type the standard "i_gtu_hi"; the wrecks are the *_dst models). objNode is the list node that is
// removed when the wreck appears.
// A turret created with no health left is a wreck from the start (wreck model, no AI list entries).
// Messages: 1 create, 2 destroy, 3 update, 4 draw, 5 hit, 7 forward hit, 9 AI commands (8 side change, then forwarded like 7),
// 11 query (writes the actor type to the ActorQuery). Always returns 1.
s32 __cdecl Turret_Handler(GameObj* obj, s16 msg, void* data)
{
    GTURRET_OBJECT_VARS* turret = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        TurretActor* a = data;
        s16 type;
        s32 health;
        const char* modelName;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(GTURRET_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kTurretFile, 0x325);
        switch (a->base.hdr.BaseType) {
        case ACTORTYPE_MISSILE_TURRET: type = TURRET_ARTILLERY; break;
        case ACTORTYPE_MEGA_TURRET: type = TURRET_MEGA; break;
        case ACTORTYPE_REBEL_TURRET: type = TURRET_REBEL; break;
        case ACTORTYPE_TWIN_TURRET: type = TURRET_TWIN; break;
        default: type = TURRET_GUN; break;
        }
        turret->actor = a;
        health = ByDifficulty(a->base.health);
        switch (type) {
        case TURRET_ARTILLERY: modelName = health > 0 ? "i_mtu_hi" : "i_gtu_hi_dst"; break;
        case TURRET_MEGA: modelName = health > 0 ? "megaturret" : "megaturdst"; break;
        case TURRET_REBEL: modelName = health > 0 ? "r_tur_hi" : "r_tur_dst"; break;
        case TURRET_TWIN: modelName = health > 0 ? "b_ttu_hi" : "b_ttu_dst"; break;
        default: modelName = health > 0 ? "i_gtu_hi" : "i_gtu_hi_dst"; break;
        }
        turret->inst = Model_CreateInst(modelName);
        if (turret->inst == NULL)
            Assert_Fail("turret->inst != NULL", kTurretFile, 0x352);
        turret->body.frame.pos.x = a->base.hdr.pos.x;
        turret->body.frame.pos.y = a->base.hdr.pos.y;
        turret->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&turret->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        turret->body.vel.z = 0.0f;
        turret->body.vel.y = 0.0f;
        turret->body.vel.x = 0.0f;
        f32 inv = 1.0f / turret->inst->def->radius;
        turret->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &turret->inst->nodes[0].local;
        hal_MtxSetScale(mtx, a->base.scale.x, a->base.scale.y, a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, turret->body.frame.pos.x, turret->body.frame.pos.y, turret->body.frame.pos.z);
        obj->frame = &turret->body.frame;
        obj->inst = turret->inst;
        if (health > 0) {
            const char *bodyName, *gunsName, *barrelName;
            turret->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
            turret->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(a->side)], obj);
            if (type > TURRET_GUN && type <= TURRET_MEGA) {   // the twin and mega turrets: "barrels" as the barrel node
                bodyName = "top_tran";
                gunsName = "barrel_t";
                barrelName = "barrels";
            } else {
                bodyName = "top_tran";
                gunsName = "barrel_t";
                barrelName = "rohr_tra";
            }
            turret->tnode_Body = Model_FindNode(turret->inst, bodyName, &turret->turretInfo);
            if (turret->tnode_Body == NULL)
                Assert_Fail("turret->tnode_Body != NULL", kTurretFile, 0x380);
            turret->tnode_Guns = Model_FindNode(turret->inst, gunsName, &turret->gunsInfo);
            if (turret->tnode_Guns == NULL)
                Assert_Fail("turret->tnode_Guns != NULL", kTurretFile, 0x382);
            turret->tnode_Barrels = Model_FindNode(turret->inst, barrelName, &turret->barrelsInfo);
            if (turret->tnode_Barrels == NULL)
                Assert_Fail("turret->tnode_Barrels != NULL", kTurretFile, 0x384);
            turret->sideNode = List_Insert(g_ObjListIds[a->side != SIDE_ENEMY ? OBJLIST_FRIEND_BUILDING : OBJLIST_ENEMY_BUILDING], obj);
            if (a->inRadarList != 0)
                turret->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(a->side)], obj);
            else
                turret->radarNode = NODE_NIL;
        } else {
            List_Insert(g_ObjListIds[OBJLIST_MISC], obj);                 // a wreck: only the list of dead things (the node id is dropped)
        }
        turret->radius = turret->inst->def->sphereScale * turret->scale;
        turret->kind = type;
        AiSys_Create(&turret->ai, 0, obj, (void*)Turret_OnAiReset, NULL);
        turret->yaw = 0.0f;
        turret->pitch = 0.0f;
        turret->farTicks = 0;
        turret->turnSoundOn = 0;
        break;
    }
    case MSG_DESTROY: {
        TurretActor* a;
        Turret_StopLoopSfx(turret);
        a = turret->actor;
        Ai_OnDestroyed(turret->ai, 0, a, 0, &a->base.destroyed.counter);
        AiSys_Destroy(&turret->ai);
        Model_FreeInst(turret->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        turret->blastTimer = turret->blastTimer - dt;
        switch (turret->state) {
        case TURRET_NEW:
            Turret_SelectTarget(turret, 10.0f);
            break;
        case TURRET_ACTIVE: {
            s32 scriptIndex = 0;
            switch (turret->kind) {
            case TURRET_GUN: scriptIndex = 0; break;
            case TURRET_ARTILLERY: scriptIndex = 1; break;
            case TURRET_MEGA: scriptIndex = 2; break;
            case TURRET_REBEL: scriptIndex = 4; break;
            case TURRET_TWIN: scriptIndex = 5; break;
            default: break;
            }
            if (g_ScriptBytes[scriptIndex] == 1) {
                Turret_SelectTarget(turret, dt);
                Turret_UpdateMove(turret, dt);
                // The forward vector is turned by pitch and yaw (+180: the model faces -Z) just for the range check
                // of the AI, then restored.
                HalVec3 saved = turret->body.frame.fwd;
                HalMatrix m;
                hal_MtxSetRotX(&m, turret->pitch);
                hal_MtxRotateY(&m, turret->yaw + 180.0f);
                hal_MtxTransformPoint(&m, &saved, &turret->body.frame.fwd);
                u8 inRange = Ai_TargetInPlayerRange(turret->ai);
                turret->body.frame.fwd = saved;
                if (inRange != 0)
                    Ai_UpdateGun(turret->ai, dt, 0, 0);
            }
            break;
        }
        case TURRET_EXPLODING:    // blowing up: small explosions until the counter runs out
            turret->blastTimer = turret->blastTimer - dt; // (the timer is reduced twice per frame in this state)
            if (!(turret->blastTimer > 0.0)) {
                turret->blastTimer = ((f32)(crt_fabs(Obj_RandSigned(800.0f)) + 0.10000000149011612));
                HalVec3 pos;
                pos.x = Obj_RandSigned(400.0f) * 4.0f + turret->body.frame.pos.x;
                pos.y = ((f32)((double)turret->body.frame.pos.y - crt_fabs(Obj_RandSigned(320.0f) * 4.0f)));
                pos.z = Obj_RandSigned(400.0f) * 4.0f + turret->body.frame.pos.z;
                Explosion_SpawnSmall(&pos);
                Turret_PlaySfx_2a(&turret->body.frame.pos);
                turret->blastsLeft = turret->blastsLeft - 1;
                if (turret->blastsLeft <= 0) {
                    Explosion_Spawn(&turret->body.frame.pos, turret->radius * 3.0f);
                    Shockwave_Spawn(&turret->body.frame.pos);
                    Turret_PlaySfx_26(&turret->body.frame.pos);
                    turret->state = TURRET_WRECK;
                    Turret_SwapModel(turret);
                    obj->inst = NULL;
                    Node_Remove(turret->objNode, obj);
                    s32 count = turret->kind != TURRET_MEGA ? crt_rand() % 4 + 3 : crt_rand() % 3 + 5;
                    for (s32 i = 0; i < count; i++) {
                        HalVec3 p, v;
                        Sfx_RandomConeDir(&p, &v, turret->radius / 2.0f, 0x3c, 0, 0);
                        p.x = p.x + turret->body.frame.pos.x;
                        p.y = p.y + turret->body.frame.pos.y;
                        p.z = p.z + turret->body.frame.pos.z;
                        Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                        if (turret->kind != TURRET_MEGA) {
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
        if (turret->kind != TURRET_ARTILLERY)
            Turret_UpdateTimers(turret, dt * 4.0f);
        if (L3d_IsNearViewer(&turret->body.frame.pos) != 0) {
            turret->farTicks = 0;
        } else {
            turret->farTicks = turret->farTicks + g_FrameTicks;
            if (turret->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(turret->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if (turret->state != TURRET_WRECK) {
            // the three moving nodes: body (yaw), guns (pitch) and barrels (recoil), see Obj_NodeMatrixBegin
            HalMatrix* m = &turret->tnode_Body->local;
            const void* info = turret->turretInfo;
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateY(m, turret->yaw);
            Obj_NodeMatrixEnd(m, info);
            m = &turret->tnode_Guns->local;
            info = turret->gunsInfo;
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateX(m, turret->pitch);
            Obj_NodeMatrixEnd(m, info);
            m = &turret->tnode_Barrels->local;
            info = turret->barrelsInfo;
            Obj_NodeMatrixBegin(m, info);
            hal_MtxAddTranslation(m, 0.0f, 0.0f, turret->recoil * 4.0f);
            Obj_NodeMatrixEnd(m, info);
        }
        if (turret->turnSoundOn != 0) {
            snd3d_SetEmitter(&turret->turnSound, &turret->body.frame.pos, &turret->body.vel, 100);
            u16 pitch = turret->turnPitch;
            sndFXPitchBend(sndCheckEmitter(&turret->turnSound), pitch);
        }
        Model_Draw(args->view, turret->inst, &turret->body.frame, turret->radius);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = turret->ai;
        if (Ai_GetHealth(ai) > 0) {
            Sfx_SpawnImpactByType((u8*)data);
            Turret_PlaySfx_2a(&turret->body.frame.pos);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                Turret_StopLoopSfx(turret);
                turret->state = TURRET_EXPLODING;
                turret->blastTimer = 0.0f;
                turret->blastsLeft = crt_rand() % 3 + 3;
                if (g_CurrentLevelId != LEVEL_BONUS_2)
                    Sfx_SpawnSmokeEmitter(&turret->body.frame.pos, (s16)NODE_NIL, 1.6f, 0.7f, 1.2f, 1.5f);
                Node_Remove(turret->targetNode, obj);
                Node_Remove(turret->sideNode, obj);
                if (turret->radarNode != NODE_NIL)
                    Node_Remove(turret->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);             // (the node id is dropped)
                TurretActor* a = turret->actor;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
            }
        }
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_NOTE: {
        ActorNote* note = data;
        if (note->kind == NOTE_SIDE && Ai_GetHealth(turret->ai) > 0) {    // side change
            u32 side = note->side;
            Node_Remove(turret->targetNode, obj);
            turret->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
            Node_Remove(turret->sideNode, obj);
            turret->sideNode = List_Insert(g_ObjListIds[side != SIDE_ENEMY ? OBJLIST_FRIEND_GROUND : OBJLIST_ENEMY_GROUND], obj);
            if (turret->radarNode != NODE_NIL) {
                Node_Remove(turret->radarNode, obj);
                if (turret->actor->inRadarList != 0)
                    turret->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
            }
            Ai_SetMode(turret->ai, (s16)side);
        }
        Ai_ForwardHit(obj, data);
        break;
    }
    case MSG_FORWARD_HIT:
        Ai_ForwardHit(obj, data);
        break;
    case MSG_QUERY:
        ((ActorQuery*)data)->type = turret->actor->base.hdr.BaseType;
        return 1;
    default: break;
    }
    return 1;
}
RE_HOOK(0x0049D9A0, Turret_Handler);
