// Object type ProbeDroid (original src/Objects/ProbeDroid.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Ground.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x004A4214: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x004A4214, ProbeDroid_PlaySfx_2a);

// 0x004A423C: one-shot positional sound 0x24
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_24(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x24, 0x7D, 0x28);
}
RE_HOOK(0x004A423C, ProbeDroid_PlaySfx_24);

// 0x004A4264: one-shot positional sound 0x73
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_73(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.4f, 0x73, 0x7D, 0x28);
}
RE_HOOK(0x004A4264, ProbeDroid_PlaySfx_73);

// 0x004A428C: one-shot positional sound 0x4f
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_4f(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x4f, 0x7D, 0x50);
}
RE_HOOK(0x004A428C, ProbeDroid_PlaySfx_4f);

// 0x004A4679: one-shot positional sound 0x1d
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_1d(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x1d, 0x73, 0x00);
}
RE_HOOK(0x004A4679, ProbeDroid_PlaySfx_1d);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A46A1: target selection (the actor's two target modes); passes "target found" on in AL
__attribute__((noinline)) u8 __cdecl ProbeDroid_SelectTarget(ProbeVars* vars, f32 dt)
{
    ProbeActor* actor = vars->actor;
    return Ai_SelectTarget(vars->ai, actor->targetMode1, actor->targetMode2, dt);
}
RE_HOOK(0x004A46A1, ProbeDroid_SelectTarget);

// 0x004A41E3: hover loop (without the hoverOn test)
__attribute__((noinline)) void __cdecl ProbeDroid_StartLoopSfx_1e(ProbeVars* vars)
{
    Obj_StartLoopSfxAt(&vars->hover, &vars->body.frame.pos, 15.0f, 0.8f, 0xf, 0x1e, 0x6e, 0);
}
RE_HOOK(0x004A41E3, ProbeDroid_StartLoopSfx_1e);

// 0x004A42B4: periodic hum: every 5 s (humTimer) the sound is played when the first player is within 10 units
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_1c(ProbeVars* vars, f32 dt)
{
    f32* timer = &vars->humTimer;
    (*timer) = (*timer) - dt;
    if ((*timer) <= 0.0f) {
        (*timer) = 5.0f;
        u16 player = List_First(g_ObjLists[1], NULL);
        if (player != 0xffff) {
            ObjFrame* pf = Obj_GetFrame(player);
            HalVec3* me = &vars->body.frame.pos;
            HalVec3 d = {pf->pos.x - me->x, pf->pos.y - me->y, pf->pos.z - me->z};
            if (hal_VecLength(&d) <= 10.0f)
                Obj_PlaySfx3D(me, 10.0f, 0.2f, 0x1c, 0x78, 0x50);
        }
    }
}
RE_HOOK(0x004A42B4, ProbeDroid_PlaySfx_1c);

// Original functions used below.

// Restarts the idle time: idleLimit = 1 + |((rand & 0x7f) - 64) / 32| seconds, idleTime = 0.
static void ProbeDroid_RestartIdle(ProbeVars* vars)
{
    vars->idleTime = 0.0f;
    vars->idleLimit = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 32.0f) + 1.0));
}

// 0x004A4394: AI reset (state PROBE_IDLE)
__attribute__((noinline)) void __cdecl ProbeDroid_OnAiReset(GameObj* obj)
{
    ProbeVars* vars = obj->mem;
    vars->state = PROBE_IDLE;
    ProbeDroid_RestartIdle(vars);
    ProbeActor* actor = vars->actor;
    Ai_InitHealth(vars->ai, &actor->base.health, actor);
    Ai_InitWander(vars->ai, ByDifficulty(actor->cone), ByDifficulty(actor->range),
                  ByDifficulty(actor->playerCone), ByDifficulty(actor->playerRange));
    Ai_SetMode(vars->ai, (s16)actor->side);
    extern s32 __cdecl ProbeDroid_FollowLeader(GameObj * obj);
    Ai_SetupGun(vars->ai, actor->gunPeriod, actor->gunPause, actor->gunShots,
                actor->gunVariance, (void*)ProbeDroid_FollowLeader, 0, 10.0f, 15.0f,
                ByDifficulty(actor->gun_c0));
    Ai_SetVar14c(vars->ai, actor->aiVar14c);
}
RE_HOOK(0x004A4394, ProbeDroid_OnAiReset);

// 0x004A44F8: AI gun callback. The probe fires toward the group leader: the gun frame sits on the probe, forward = the
// direction to the leader, up = the world up made orthogonal to it.
s32 __cdecl ProbeDroid_FollowLeader(GameObj* obj)
{
    ProbeVars* vars = obj->mem;
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    f32 leaderBuf[12];
    f32* leader = AiGroup_GetLeaderPos(vars->ai, leaderBuf);
    HalVec3* pos = &vars->body.frame.pos;
    HalVec3 dir = {leader[0] - pos->x, leader[1] - pos->y, leader[2] - pos->z};
    HalVec3 side;
    hal_VecCross(&side, &up, &dir);
    hal_VecCross(&up, &dir, &side);
    hal_VecNormalize(&up);
    hal_VecNormalize(&side);
    hal_VecNormalize(&dir);
    ObjFrame gun;
    gun.fwd = dir;
    gun.up = up;
    gun.pos = *pos;
    Ai_Wobble(vars->ai, &gun, 0);
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, &gun, 0, &delay) == 1) {
        Ai_FireWeapon(vars->ai, 3, &gun, NULL, 1, 10.0f, delay);
        ProbeDroid_PlaySfx_1d(pos);
    }
    return 0;
}
RE_HOOK(0x004A44F8, ProbeDroid_FollowLeader);

// 0x004A46D3: gun update while the group follow succeeds (any nonzero result)
__attribute__((noinline)) void __cdecl ProbeDroid_UpdateGun(ProbeVars* vars, f32 dt)
{
    if (AiGroup_UpdateFollow(vars->ai) != 0)
        Ai_UpdateGun(vars->ai, dt, 0, 0);
}
RE_HOOK(0x004A46D3, ProbeDroid_UpdateGun);

// 0x004A4707: picks the next wander target: a random offset (each axis +-wanderRange, clamped to it less the radius) around
// the home position, or the current position when wanderRange is 0; then a random
// speed (0.25 + |..|/128) and the state PROBE_FLYING.
__attribute__((noinline)) void __cdecl ProbeDroid_PickWanderTarget(ProbeVars* vars)
{
    f32 range = vars->wanderRange;
    if (range <= 0.0f) {
        vars->target.x = vars->body.frame.pos.x;
        vars->target.y = vars->body.frame.pos.y;
        vars->target.z = vars->body.frame.pos.z;
    } else {
        HalVec3 off;
        off.x = (((f32)(crt_rand() & 0x7f)) - 64.0f) / (64.0f / vars->wanderRange);
        off.y = (((f32)(crt_rand() & 0x7f)) - 64.0f) / (64.0f / vars->wanderRange);
        off.z = (((f32)(crt_rand() & 0x7f)) - 64.0f) / (64.0f / vars->wanderRange);
        if (vars->wanderRange - vars->radius < hal_VecLength(&off)) {
            hal_VecNormalize(&off);
            off.x = (vars->wanderRange - vars->radius) * off.x;
            off.y = (vars->wanderRange - vars->radius) * off.y;
            off.z = (vars->wanderRange - vars->radius) * off.z;
        }
        vars->target.x = vars->home.x + off.x;
        vars->target.y = vars->home.y + off.y;
        vars->target.z = vars->home.z + off.z;
    }
    vars->speed = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 128.0f) + 0.25));
    vars->state = PROBE_FLYING;
}
RE_HOOK(0x004A4707, ProbeDroid_PickWanderTarget);

// Ends the flight: state PROBE_ON_LAND, and the shadow is freed.
static void ProbeDroid_Land(ProbeVars* vars)
{
    if (vars->shadow != NULL) {
        gsys_free(vars->shadow);
        vars->shadow = NULL;
    }
}

// 0x004A4886: movement by state: PROBE_IDLE only bobs, PROBE_FLYING goes to the wander target: the velocity
// is the direction times the speed, the probe yaws toward it by at most 15 deg/s; arriving (within 0.5) goes idle.
// PROBE_FALLING / PROBE_RISING, dying: tumbles about tumbleAxis at tumbleRate * 5 and falls (rising: for idleLimit seconds
// first); a target in range (Ai_FindTargetNear) or the ground ends it with PROBE_ON_LAND (PROBE_IN_WATER on a surface type
// that is not 0).
__attribute__((noinline)) void __cdecl ProbeDroid_UpdateMove(ProbeVars* vars, f32 dt)
{
    switch (vars->state) {
    case PROBE_FLYING: {
        HalVec3* pos = &vars->body.frame.pos;
        HalVec3 to = {vars->target.x - pos->x, vars->target.y - pos->y, vars->target.z - pos->z};
        hal_VecNormalizeTo(&vars->body.vel, &to);
        if (hal_VecLength(&to) <= 0.5f) {
            vars->state = PROBE_IDLE;
            ProbeDroid_RestartIdle(vars);
            vars->body.vel.x = 0.0f;
            vars->body.vel.y = 0.0f;
            vars->body.vel.z = 0.0f;
        } else {
            to.y = 0.0f;
            hal_VecNormalize(&to);
            HalVec3 fwd = {vars->body.frame.fwd.x, 0.0f, vars->body.frame.fwd.z};
            hal_VecNormalize(&fwd);
            f32 turn = -Math_Asin(hal_VecDot(&fwd, &to)) * 57.29578f;
            if (15.0 * dt < crt_fabs(turn))
                turn = (0.0f <= turn ? 1.0f : -1.0f) * 15.0f * dt;
            if (crt_fabs(turn) > 9.999999747378752e-05) {
                HalQuat q;
                hal_QuatFromUnitAxisAngle(&q, &vars->body.frame.up, turn);
                hal_QuatRotateVector(&q, &vars->body.frame.fwd,
                                     &vars->body.frame.fwd);
                Frame_Orthonormalize(&vars->body.frame);
            }
            vars->body.vel.x = vars->body.vel.x * vars->speed;
            vars->body.vel.y = vars->body.vel.y * vars->speed;
            vars->body.vel.z = vars->body.vel.z * vars->speed;
            vars->body.frame.pos.x = vars->body.vel.x * dt + vars->body.frame.pos.x;
            vars->body.frame.pos.y = vars->body.vel.y * dt + vars->body.frame.pos.y;
            vars->body.frame.pos.z = vars->body.vel.z * dt + vars->body.frame.pos.z;
        }
    }
        // fall through: the spin runs in states 0 and 1
    case PROBE_IDLE:
        RadarDish_StepSpin(vars, Frame_Steps(dt));
        break;
    case PROBE_FALLING:
    case PROBE_RISING: {
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &vars->tumbleAxis,
                                  vars->tumbleRate * dt * 5.0f);
        hal_QuatRotateVector(&q, &vars->body.frame.fwd,
                             &vars->body.frame.fwd);
        hal_QuatRotateVector(&q, &vars->body.frame.up,
                             &vars->body.frame.up);
        bool end = false;
        if (vars->state == PROBE_RISING) {
            vars->body.vel.y = 1.2f * dt + vars->body.vel.y;
            vars->idleLimit = vars->idleLimit - dt;
            if (!(0.0f < vars->idleLimit)) {
                vars->blast = 1;
                end = true;
            }
        } else {
            vars->body.vel.y = 2.2f * dt + vars->body.vel.y;
        }
        if (!end) {
            vars->body.frame.pos.y = vars->body.vel.y * dt + vars->body.frame.pos.y;
            vars->body.frame.pos.x = vars->body.vel.x * dt + vars->body.frame.pos.x;
            vars->body.frame.pos.z = vars->body.vel.z * dt + vars->body.frame.pos.z;
            if (Ai_FindTargetNear(vars->ai, dt, 10) == 1) {
                end = true;
            } else {
                f32 ground = World_GetHeight(vars->body.frame.pos.x, vars->body.frame.pos.z, g_HeightCache, NULL);
                if (!(ground < vars->body.frame.pos.y))   // y grows downward: landed once below the ground height
                    return;
                vars->blast = 2;
                vars->body.frame.pos.y = ground;
                vars->state =
                    ((u16)((World_GetSurfaceType(vars->body.frame.pos.x, vars->body.frame.pos.z, g_HeightCache) != 0) + 4));
                ProbeDroid_Land(vars);
                return;
            }
        }
        vars->state = PROBE_ON_LAND;
        ProbeDroid_Land(vars);
        break;
    }
    default: break;
    }
}
RE_HOOK(0x004A4886, ProbeDroid_UpdateMove);

s32 __cdecl Model_DrawGrowing(void* view, ModelInst* inst, ObjFrame* frame, f32 scale, f32 grow);   // object.c
static const char kProbeDroidFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ProbeDroid.c";

// Random unit-ish vector for tumbleAxis: components in [-1, 1), drawn again while the vector is zero.
static inline __attribute__((always_inline)) void ProbeDroid_RandomSpinAxis(ProbeVars* vars)
{
    do {
        vars->tumbleAxis.x = Obj_RandSigned(64.0f);
        vars->tumbleAxis.y = Obj_RandSigned(64.0f);
        vars->tumbleAxis.z = Obj_RandSigned(64.0f);
        f32 len = hal_VecLength(&vars->tumbleAxis);
        if (len < 0.0f || len > 0.0f)
            break;
    } while (1);
    hal_VecNormalize(&vars->tumbleAxis);
    vars->tumbleRate = Obj_RandSigned(0.355555564f);
}

#ifdef RE_ENHANCEMENTS
// The shadow is laid out along the droid's forward axis (Shadow_ConformToTerrain), so in the original it turns, shrinks and
// flips on the ground while the shot droid tumbles. Here it keeps the heading the droid had when it was hit: forward x and z
// and the up axis's y (it only ever turned about the vertical) are kept in the wander target, which only
// PROBE_IDLE and PROBE_FLYING use.
static void ProbeDroid_KeepShadowHeading(ProbeVars* vars)
{
    if (vars->state > 1)
        return;
    vars->target.x = vars->body.frame.fwd.x;
    vars->target.y = vars->body.frame.up.y;
    vars->target.z = vars->body.frame.fwd.z;
}

static ObjFrame* ProbeDroid_ShadowFrame(ProbeVars* vars, ObjFrame* kept)
{
    const s16 state = vars->state;
    if (state != PROBE_FALLING && state != PROBE_RISING)
        return &vars->body.frame;
    kept->pos = vars->body.frame.pos;
    kept->fwd = (HalVec3){vars->target.x, 0.0f, vars->target.z};
    kept->up = (HalVec3){0.0f, vars->target.y, 0.0f};
    return kept;
}
#endif

// 0x004A2FD0: probe droid (actor type with model "probe_droid"). Always returns 1.
// Messages: 1 create (only), 2 destroy, 3 update, 4 draw, 5 hit, 6 collision (data: u16 other object id, byte +2 is set
// to tell the sender it was handled).
s32 __cdecl ProbeDroid_Handler(GameObj* obj, s16 msg, void* data)
{
    ProbeVars* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        ProbeActor* a = data;
        vars = gsys_malloc(sizeof *vars, 0);
        obj->mem = vars;
        if (vars == NULL)
            Assert_Fail("droid!=NULL", kProbeDroidFile, 0x223);
        vars->actor = a;
        vars->inst = Model_CreateInst("probe_droid");
        if (vars->inst == NULL)
            Assert_Fail("droid->inst != NULL", kProbeDroidFile, 0x228);
        vars->inst->lodDist = (f32*)RE_ADDR(0x005FE98C);
        Frame_SetRotation(&vars->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        vars->body.frame.pos.x = a->base.hdr.pos.x;
        vars->body.frame.pos.y = a->base.hdr.pos.y;
        vars->body.frame.pos.z = a->base.hdr.pos.z;
        vars->body.vel.z = 0.0001f;
        vars->body.vel.y = 0.0001f;
        vars->body.vel.x = 0.0001f;
        vars->scale = a->base.scale.x;
        if (a->base.scale.y > vars->scale)
            vars->scale = a->base.scale.y;
        if (a->base.scale.z > vars->scale)
            vars->scale = a->base.scale.z;
        Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame, vars->scale);
        obj->frame = &vars->body.frame;
        obj->inst = vars->inst;
        s32 side = a->side;
        vars->sideNode = List_Insert(g_ObjLists[side != 1 ? 0 : 5], obj);
        if (a->inRadarList != 0)
            vars->radarNode = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
        else
            vars->radarNode = 0xffff;
        vars->objNode = List_Insert(g_ObjLists[14], obj);
        vars->targetNode = List_Insert(g_ObjLists[0x19 - (side != 1)], obj);
        vars->bob = 1.0f;
        vars->bobStep = 0.0f;
        vars->farTicks = 0;
        vars->radius = vars->inst->def->sphereScale * vars->scale;
        AiSys_Create(&vars->ai, 0, obj, (void*)ProbeDroid_OnAiReset, NULL);
        const char* pathName = (const char*)a + a->areaName;
        AreaActor* link = NULL;
        if (pathName[0] != '-')
            link = Actor_Find(pathName);
        if (link != NULL) {                              // wanders around the area of the linked actor
            vars->home.x = link->pos.x;
            vars->home.y = link->pos.y;
            vars->home.z = link->pos.z;
            vars->wanderRange = link->radius - vars->radius;
            if (vars->wanderRange < 0.0f)
                vars->wanderRange = 0.0f;
        } else {                                         // no (valid) link: around its own position
            vars->home.x = vars->body.frame.pos.x;
            vars->home.y = vars->body.frame.pos.y;
            vars->home.z = vars->body.frame.pos.z;
            vars->wanderRange = 1.0f;
        }
        vars->shadow = Shadow_Create(0.2f, 0.2f, 10);
        vars->shadow->fadeHeight = 7.0f;
        vars->shadow->heightShift = 0.2f;
        ProbeDroid_StartLoopSfx_1e(vars);
        vars->hoverOn = 1;
        vars->humTimer = 0.0f;
        Sfx_AttachCraftGlows(&vars->glows, vars->inst);
        break;
    }
    case MSG_DESTROY: {
        ProbeActor* a;
        if (vars->hoverOn == 1)
            sndRemoveEmitter(&vars->hover);
        if (vars->shadow != NULL)
            gsys_free(vars->shadow);
        a = vars->actor;
        Ai_OnDestroyed(vars->ai, vars->state > 1, a, 0, &a->base.destroyed.counter);
        Sfx_FreeGlows(&vars->glows);
        AiSys_Destroy(&vars->ai);
        Model_FreeInst(vars->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        L3d_CheckZone(&vars->body, dt, vars->actor->base.zones);
        switch (vars->state) {
        case PROBE_IDLE:
            vars->idleTime = vars->idleTime + dt;
            if (!(vars->idleTime < vars->idleLimit))   // idle time over: pick a new wander point
                ProbeDroid_PickWanderTarget(vars);
            ProbeDroid_UpdateMove(vars, dt);
            ProbeDroid_SelectTarget(vars, dt);
            ProbeDroid_UpdateGun(vars, dt);
            break;
        case PROBE_FLYING:
            ProbeDroid_UpdateMove(vars, dt);
            ProbeDroid_PlaySfx_1c(vars, dt);
            ProbeDroid_SelectTarget(vars, dt);
            ProbeDroid_UpdateGun(vars, dt);
            break;
        case PROBE_FALLING:
        case PROBE_RISING:
            ProbeDroid_UpdateMove(vars, dt);
            break;
        case PROBE_ON_LAND: {                                         // crashed on the ground
            if (vars->blast != 0) {
                s32 pieces = crt_rand() % 3 + 2;
                for (s32 i = 0; i < pieces; i++) {
                    HalVec3 pos, vel;
                    if (vars->blast == 2)
                        Sfx_RandomConeDir(&pos, &vel, vars->radius / 2.0f, 0x1e, 0, 0);
                    else
                        Sfx_RandomConeDir(&pos, &vel, vars->radius / 2.0f, 0x5a, 0, 0);
                    pos.x = pos.x + vars->body.frame.pos.x;
                    pos.y = pos.y + vars->body.frame.pos.y;
                    pos.z = pos.z + vars->body.frame.pos.z;
                    Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
                    Sfx_SpawnDebris(&pos, &vel, 60.0f, 0.8f, 0.3f);
                }
                if (vars->blast == 2)
                    Sfx_SpawnFlashDefault(&vars->body.frame.pos, NULL, NULL, 0.5f, 1.0f);
            }
            Explosion_Spawn(&vars->body.frame.pos, vars->radius * 4.0f);
            Shockwave_Spawn(&vars->body.frame.pos);
            ProbeDroid_PlaySfx_24(&vars->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        }
        case PROBE_IN_WATER: {                                         // crashed into water
            s32 pieces = crt_rand() % 3 + 3;
            for (s32 i = 0; i < pieces; i++) {
                HalVec3 pos, vel;
                Sfx_RandomConeDir(&pos, &vel, vars->radius / 2.0f, 0x50, 0, 0);
                pos.x = pos.x + vars->body.frame.pos.x;
                pos.y = pos.y + vars->body.frame.pos.y;
                pos.z = pos.z + vars->body.frame.pos.z;
                Sfx_RandomRange(&vel.x, 1.0f, 2.5f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(80.0f)) + 0.5));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 20.0));
                Sfx_SpawnDebris(&pos, &vel, spin, life, scale);
                Sfx_SpawnSmokePuff(&pos, 0.05f, 0.2f);
            }
            Sfx_SpawnWaterSplash(&vars->body.frame.pos, 0.05f, 0.8f, 0.8f, 1.0f, 1.0f);
            Shockwave_Spawn(&vars->body.frame.pos);
            ProbeDroid_PlaySfx_73(&vars->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (L3d_IsNearViewer(&vars->body.frame.pos) != 0) {
            vars->farTicks = 0;
        } else {
            vars->farTicks = vars->farTicks + g_FrameTicks;
            if (vars->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(vars->ai);
        if (vars->glows.type != SFXGLOW_NONE)
            Sfx_AnimateGlows(&vars->glows, vars->inst, *(f32*)data);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        HalVec3 saved;
        saved.x = vars->body.frame.pos.x;
        saved.y = vars->body.frame.pos.y;
        saved.z = vars->body.frame.pos.z;
        vars->body.frame.pos.y = (vars->bob - 0.5f) * -0.08f + vars->body.frame.pos.y;   // bobbing
        if (Model_DrawGrowing(args->view, vars->inst, &vars->body.frame, vars->actor->base.scale.x, 0.02f) != 0 &&
            vars->glows.type != SFXGLOW_NONE)
            Sfx_DrawGlows(&vars->glows, vars->inst, (u8*)data);
        vars->body.frame.pos.x = saved.x;
        vars->body.frame.pos.y = saved.y;
        vars->body.frame.pos.z = saved.z;
        if (vars->shadow != NULL) {
#ifdef RE_ENHANCEMENTS
            ObjFrame kept;
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, ProbeDroid_ShadowFrame(vars, &kept), vars->shadow);
#else
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &vars->body.frame, vars->shadow);
#endif
        }
        if (vars->hoverOn == 1)
            snd3d_SetEmitter(&vars->hover, &vars->body.frame.pos, &vars->body.vel, 0x6e);
        break;
    }
    case 6: {
        u16* other = (u16*)data;
        if (vars->state != PROBE_FALLING && *other != 0xffff) {
            ObjFrame* of = Obj_GetFrame(*other);
            vars->body.vel.x = vars->body.frame.pos.x - of->pos.x;
            vars->body.vel.y = vars->body.frame.pos.y - of->pos.y;
            vars->body.vel.z = vars->body.frame.pos.z - of->pos.z;
            hal_VecNormalize(&vars->body.vel);
            vars->body.vel.x = vars->body.vel.x * 1.5f;
            vars->body.vel.y = vars->body.vel.y * 1.5f;
            vars->body.vel.z = vars->body.vel.z * 1.5f;
#ifdef RE_ENHANCEMENTS
            ProbeDroid_KeepShadowHeading(vars);
#endif
            vars->state = PROBE_FALLING;
            ProbeDroid_RandomSpinAxis(vars);
            Explosion_Spawn(&vars->body.frame.pos, 0.5f);
            ProbeDroid_PlaySfx_4f(&vars->body.frame.pos);
            ProbeActor* a = vars->actor;
            if (ByDifficulty(a->base.health) > 0) {
                ByDifficulty(a->base.health) = 0;
                Node_Remove(vars->objNode, obj);
                Node_Remove(vars->targetNode, obj);
                Node_Remove(vars->sideNode, obj);
                if (vars->radarNode != 0xffff)
                    Node_Remove(vars->radarNode, obj);
                List_Insert(g_ObjLists[10], obj);
                a = vars->actor;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Obj_SetFlag10(obj);
            }
            ObjHitMsg hit;                                // a fatal hit (type 7, 50 damage) for the other object
            hit.sourceId = -1;
            hit.shooterId = 0xffff;
            hit.type = 7;
            hit.damage = 0x32;
            hit.pos = NULL;
            msg_SendToList(*other, 5, &hit);
        }
        *((u8*)data + 2) = 1;
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        if (Ai_GetHealth(vars->ai) > 0) {
            Sfx_SpawnImpactByType((u8*)data);
            ProbeDroid_PlaySfx_2a(&vars->body.frame.pos);
            if (Ai_SubHealth(vars->ai, hit->damage) <= 0) {
                if (hit->pos != NULL) {                   // knocked along the projectile's velocity
                    vars->body.vel.x = hit->pos[3] * 1.5f;
                    vars->body.vel.y = hit->pos[4] * 1.5f;
                    vars->body.vel.z = hit->pos[5] * 1.5f;
                }
#ifdef RE_ENHANCEMENTS
                ProbeDroid_KeepShadowHeading(vars);
#endif
                ProbeDroid_RandomSpinAxis(vars);
                if (vars->hoverOn == 1) {
                    vars->hoverOn = 0;
                    sndRemoveEmitter(&vars->hover);
                }
                if (hit->type != 0xc) {
                    switch (crt_rand() & 3) {
                    case 0: {                             // blows up on the spot
                        HalVec3 dir;
                        vars->state = PROBE_ON_LAND;
                        vars->blast = (u8)(crt_rand() & 1);
                        Sfx_RandomDirFromCamera(NULL, &dir, 0.0f, 0, 5, 1);
                        Sfx_SpawnExplosionFlash(1, &vars->body.frame.pos, &dir, NULL, 0.1f, 0.5f, 0.1f, 1.0f);
                        break;
                    }
                    case 1:                               // rises briefly, then falls
                        vars->state = PROBE_RISING;
                        vars->body.vel.x = vars->body.vel.x * 1.5f;
                        vars->body.vel.y = vars->body.vel.y * 1.5f;
                        vars->body.vel.z = vars->body.vel.z * 1.5f;
                        vars->idleLimit = 0.5f;
                        Explosion_SpawnSmall(&vars->body.frame.pos);
                        ProbeDroid_PlaySfx_24(&vars->body.frame.pos);
                        break;
                    case 2:                               // falls smoking
                        vars->state = PROBE_FALLING;
                        Explosion_SpawnSmall(&vars->body.frame.pos);
                        ProbeDroid_PlaySfx_24(&vars->body.frame.pos);
                        Sfx_SpawnSmokeEmitter(&vars->body.frame.pos, obj->id, 1.5f, 0.7f, 1.2f, 1.0f);
                        break;
                    case 3:                               // falls burning
                        vars->state = PROBE_FALLING;
                        Explosion_SpawnSmall(&vars->body.frame.pos);
                        ProbeDroid_PlaySfx_24(&vars->body.frame.pos);
                        Sfx_SpawnFireEmitter(&vars->body.frame.pos, obj->id, 1.5f, 0.4f, 1.2f, 1.0f);
                        break;
                    default: break;
                    }
                } else {
                    vars->state = PROBE_FALLING;
                    ProbeDroid_PlaySfx_24(&vars->body.frame.pos);
                }
                Node_Remove(vars->objNode, obj);
                Node_Remove(vars->targetNode, obj);
                Node_Remove(vars->sideNode, obj);
                if (vars->radarNode != 0xffff)
                    Node_Remove(vars->radarNode, obj);
                List_Insert(g_ObjLists[10], obj);
                ProbeActor* a = vars->actor;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Obj_SetFlag10(obj);
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    default: break;
    }
    return 1;
}
RE_HOOK(0x004A2FD0, ProbeDroid_Handler);
