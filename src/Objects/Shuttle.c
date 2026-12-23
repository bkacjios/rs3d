// Object type Shuttle (original src/Objects/Shuttle.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Flyers.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x004A9BB7: one-shot positional sound 0x50
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_50_A(HalVec3* pos)
{
    if (((const SHUTTLE_OBJECT_VARS*)pos)->kind == SHUTTLE_RAPTOR)   // original: no sound in this state
        return;
    Obj_PlaySfx3D(pos, 10.0f, 0.1f, 0x50, 0x78, 0x28);
}
RE_HOOK(0x004A9BB7, Shuttle_PlaySfx_50_A);

// 0x004A9BEF: one-shot positional sound 0x50
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_50_B(HalVec3* pos)
{
    if (((const SHUTTLE_OBJECT_VARS*)pos)->kind == SHUTTLE_RAPTOR)   // original: no sound in this state
        return;
    Obj_PlaySfx3D(pos, 10.0f, 0.1f, 0x50, 0x78, 0x28);
}
RE_HOOK(0x004A9BEF, Shuttle_PlaySfx_50_B);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A9B34: engine loop; the SHUTTLE_RAPTOR has the heavier sound 0x53
__attribute__((noinline)) void __cdecl Shuttle_StartLoopSfx_39(SHUTTLE_OBJECT_VARS* vars)
{
    vars->engineOn = 1;
    if (vars->kind != SHUTTLE_RAPTOR)
        Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 14.0f, 0.4f, 0xf, 0x39, 0x78, 0x28);
    else
        Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 18.0f, 0.6f, 0xf, 0x53, 0x7f, 0x28);
}
RE_HOOK(0x004A9B34, Shuttle_StartLoopSfx_39);

// 0x004A9A7A: one-shot 0x22; the SHUTTLE_RAPTOR's is louder and closer
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_22(SHUTTLE_OBJECT_VARS* vars)
{
    HalVec3* pos = &vars->body.frame.pos;
    if (vars->kind != SHUTTLE_RAPTOR)
        Obj_PlaySfx3D(pos, 24.0f, 0.3f, 0x22, 0x7d, 0x50);
    else
        Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x22, 0x7f, 0x50);
}
RE_HOOK(0x004A9A7A, Shuttle_PlaySfx_22);

// 0x004A9AD7: one-shot 0x4f by kind
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_4f(SHUTTLE_OBJECT_VARS* vars)
{
    HalVec3* pos = &vars->body.frame.pos;
    if (vars->kind != SHUTTLE_RAPTOR)
        Obj_PlaySfx3D(pos, 18.0f, 0.1f, 0x4f, 0x78, 0x50);
    else
        Obj_PlaySfx3D(pos, 20.0f, 0.3f, 0x4f, 0x78, 0x50);
}
RE_HOOK(0x004A9AD7, Shuttle_PlaySfx_4f);


// 0x004A955E: AI gun callback of the SHUTTLE_IMPERIAL: fires only while
// wingAngle is >= 90. The gun alternates by `barrel`: locators "a_c"/"b_d" in pairs, `which` 0 aims
// (re-arms the AI target), 1 flips the barrel.
__attribute__((noinline)) s32 __cdecl Shuttle_AimGun_A(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {0.4f, 0.4f, 0.8f};
    SHUTTLE_OBJECT_VARS* vars = obj->data;
    if (vars->wingAngle >= 90.0f) {
        ObjFrame gun;
        const char* name;
        if (vars->barrel == 0)
            name = "a_c";
        else
            name = "b_d";
        Model_GetLocator(vars->inst, ((char*)(name)), which == 0 ? 0 : 1, &gun, NULL, 0);
        if (which == 0)
            Ai_SetGunTarget(vars->ai, 1.0f / 6.0f, 0);
        else
            vars->barrel ^= 1;
        f32 rate = ByDifficulty(vars->actor->light.aimTurn);
        if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
            Ai_TurnToLeader(vars->ai, &gun, 10.0f, rate);
        f32 delay;
        if (AiMove_GunAimSpeed(vars->ai, &gun, 0, &delay) == 1) {
            Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gun, kSpread, 1, 10.0f, delay);
            Obj_PlaySfx3D(&vars->body.frame.pos, 18.0f, 0.3f, 0x48, 0x6e, 0x28);
        }
    }
    return 0;
}
RE_HOOK(0x004A955E, Shuttle_AimGun_A);

// 0x004A971F: gun callback of the SHUTTLE_HLS and SHUTTLE_M: needs a wingAngle >= 70, locators "a_b" / "c_d" by `barrel`;
// the turn rate is the actor's aimTurn (light or heavy).
__attribute__((noinline)) s32 __cdecl Shuttle_AimGun_B(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {1.0f, 1.0f, 1.0f};
    SHUTTLE_OBJECT_VARS* vars = obj->data;
    if (vars->wingAngle >= 70.0f) {
        ObjFrame gun;
        const char* name = vars->barrel == 0 ? "a_b" : "c_d";
        Model_GetLocator(vars->inst, ((char*)(name)), which == 0 ? 0 : 1, &gun, NULL, 0);
        if (which == 0)
            Ai_SetGunTarget(vars->ai, 1.0f / 6.0f, 0);
        else
            vars->barrel ^= 1;
        f32 rate;
        if (vars->kind == SHUTTLE_HLS)
            rate = ByDifficulty(vars->actor->light.aimTurn);
        else
            rate = ByDifficulty(vars->actor->heavy.aimTurn);
        if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
            Ai_TurnToLeader(vars->ai, &gun, 10.0f, rate);
        f32 delay;
        if (AiMove_GunAimSpeed(vars->ai, &gun, 0, &delay) == 1) {
            Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gun, kSpread, 1, 10.0f, delay);
            Obj_PlaySfx3D(&vars->body.frame.pos, 18.0f, 0.3f, 0x48, 0x6e, 0x28);
        }
    }
    return 0;
}
RE_HOOK(0x004A971F, Shuttle_AimGun_B);

// 0x004A990E: heavy gun of the SHUTTLE_M ("scnd" locator, sub index `barrel` which flips every call). Fires a shell
// (weapon 0xb) and tells it who leads the group.
__attribute__((noinline)) s32 __cdecl Shuttle_AimGun_C(GameObj* obj)
{
    static const f32 kSpread[3] = {1.0f, 1.0f, 1.0f};
    SHUTTLE_OBJECT_VARS* vars = obj->data;
    if (vars->wingAngle >= 70.0f) {
        ObjFrame gun;
        Model_GetLocator(vars->inst, "scnd", vars->barrel, &gun, NULL, 0);
        vars->barrel ^= 1;
        f32 rate = ByDifficulty(vars->actor->heavy.aimTurn);
        if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
            Ai_TurnToLeader(vars->ai, &gun, 5.0f, rate);
        f32 delay;
        if (AiMove_GunAimSpeed(vars->ai, &gun, 1, &delay) == 1) {
            u16 shell = Ai_FireWeapon(vars->ai, SHOT_AI_MISSILE, &gun, kSpread, 0, 5.0f, delay);
            ShellInit init;
            init.type = SHOTMOD_TARGET;
            init.p8 = 0.0f;
            init.life = 0.0f;
            init.pC = 0.0f;
            init.minusOne = -1.0f;
            init.mode = 1;
            init.leader = AiGroup_GetLeader(vars->ai);
            msg_SendToList(shell, MSG_MODIFY_SHOT, &init);
            Obj_PlaySfx3D(&vars->body.frame.pos, 18.0f, 0.3f, 0x30, 0x78, 0x50);
        }
    }
    return 0;
}
RE_HOOK(0x004A990E, Shuttle_AimGun_C);

// 0x004A9295: AI reset by kind: SHUTTLE_IMPERIAL uses gun A, SHUTTLE_HLS gun B, SHUTTLE_M gun B plus the heavy
// gun C on slot 1.
__attribute__((noinline)) void __cdecl Shuttle_OnAiReset(GameObj* obj)
{
    SHUTTLE_OBJECT_VARS* vars = obj->data;
    vars->state = SHUTTLE_PARKED;
    vars->barrel = 0;
    ShuttleActor* a = vars->actor;
    Ai_InitHealth(vars->ai, &a->base.health, a);
    Ai_SetMode(vars->ai, (s16)vars->actor->side);
    u8 kind = vars->kind;
    void* ai = vars->ai;
    if (kind == SHUTTLE_IMPERIAL || kind == SHUTTLE_HLS) {
        Ai_InitWander(ai, ByDifficulty(a->light.cone), ByDifficulty(a->light.range),
                      ByDifficulty(a->light.cone), ByDifficulty(a->light.range));
        Ai_SetupGun(ai, a->light.gunPeriod, a->light.gunPause, a->light.gunShots, a->light.gunVariance,
                    ((void*)(kind == SHUTTLE_IMPERIAL ? Shuttle_AimGun_A : Shuttle_AimGun_B)), 0, 10.0f, 15.0f, 0);
    } else if (kind == SHUTTLE_M) {
        Ai_InitWander(ai, ByDifficulty(a->heavy.cone), ByDifficulty(a->heavy.range),
                      ByDifficulty(a->heavy.cone), ByDifficulty(a->heavy.range));
        Ai_SetupGun(ai, a->heavy.gunPeriod, a->heavy.gunPause, a->heavy.gunShots, a->heavy.gunVariance,
                    (void*)Shuttle_AimGun_B, 0, 10.0f, 15.0f, 0);
        Ai_SetupGun(ai, a->heavy.shellPeriod, a->heavy.shellPause, a->heavy.shellShots, a->heavy.shellVariance,
                    (void*)Shuttle_AimGun_C, 1, 5.0f, 50.0f, 0);
    }
}
RE_HOOK(0x004A9295, Shuttle_OnAiReset);

// 0x004A9C27: opens (wingRate positive) or closes (negative) the wings: wingPhase runs 0..1 and
// wingAngle = (1 - (cos(pi * phase) + 1) / 2) * 110 degrees. The rate clears when a limit is reached.
__attribute__((noinline)) void __cdecl Shuttle_UpdateTimers(SHUTTLE_OBJECT_VARS* vars, f32 dt)
{
    f32* rate = &vars->wingRate;
    f32* phase = &vars->wingPhase;
    if ((*rate) <= 0.0f) {
        if ((*rate) < 0.0f) {
            (*phase) = (*rate) * dt + (*phase);
            if ((*phase) < 0.0f) {
                (*phase) = 0.0f;
                (*rate) = 0.0f;
            }
            vars->wingAngle = ((f32)((1.0 - (crt_cos((*phase) * 3.1415927410125732) + 1.0) / 2.0) * 110.0));
        }
    } else {
        (*phase) = (*rate) * dt + (*phase);
        if (1.0f < (*phase)) {
            (*phase) = 1.0f;
            (*rate) = 0.0f;
        }
        vars->wingAngle = ((f32)((1.0 - (crt_cos((*phase) * 3.1415927410125732) + 1.0) / 2.0) * 110.0));
    }
}
RE_HOOK(0x004A9C27, Shuttle_UpdateTimers);

// 0x004AA13E: SHUTTLE_FALLING: moves by the velocity, ends (SHUTTLE_CRASHED) near a target or on the ground, gains 2.2/s
// downward speed and tumbles about tumbleAxis at tumbleRate.
__attribute__((noinline)) void __cdecl Shuttle_UpdateDying(SHUTTLE_OBJECT_VARS* vars, f32 dt)
{
    if (vars->state != SHUTTLE_FALLING)
        return;
    vars->body.frame.pos.x = vars->body.vel.x * dt + vars->body.frame.pos.x;
    vars->body.frame.pos.y = vars->body.vel.y * dt + vars->body.frame.pos.y;
    vars->body.frame.pos.z = vars->body.vel.z * dt + vars->body.frame.pos.z;
    if (Ai_FindTargetNear(vars->ai, dt, 100) == 1)
        vars->state = SHUTTLE_CRASHED;
    vars->body.vel.y = 2.2f * dt + vars->body.vel.y;
    f32 ground = World_GetHeight(vars->body.frame.pos.x, vars->body.frame.pos.z, g_HeightCache, NULL);
    if (ground < vars->body.frame.pos.y) {
        vars->body.frame.pos.y = ground;
        vars->state = SHUTTLE_CRASHED;
    }
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, &vars->tumbleAxis, -vars->tumbleRate);
    HalVec3 out;
    hal_QuatRotateVector(&q, &vars->body.frame.fwd, &out);
    vars->body.frame.fwd.x = out.x;
    vars->body.frame.fwd.y = out.y;
    vars->body.frame.fwd.z = out.z;
    hal_QuatRotateVector(&q, &vars->body.frame.up, &out);
    vars->body.frame.up.x = out.x;
    vars->body.frame.up.y = out.y;
    vars->body.frame.up.z = out.z;
}
RE_HOOK(0x004AA13E, Shuttle_UpdateDying);

// 0x004A9D3F: effects when the shuttle is shot down (arg4 == SHOT_ION: only the tumble): mode 0 blows it up at once
// (SHUTTLE_VANISH) with an explosion, a ring shockwave (smaller for all but the SHUTTLE_IMPERIAL), smoke and 5..9 debris
// pieces; mode 1 makes it fall (SHUTTLE_FALLING) with a smoke / fire trail. Both then pick a random tumbleAxis and
// tumbleRate.
__attribute__((noinline)) void __cdecl Shuttle_SpawnEffects(SHUTTLE_OBJECT_VARS* vars, s32 arg2, s32 arg3, s32 arg4)
{
    (void)arg2;
    (void)arg3;
    s32 mode = 0;
    if (arg4 == SHOT_ION)
        mode = 2;
    if (mode == 0) {
        f32 size = vars->radius;
        Explosion_Spawn(&vars->body.frame.pos, size * 4.0f);
        vars->state = SHUTTLE_VANISH;
        ObjBody frame;
        frame = vars->body;
        f32 velScale = vars->kind == SHUTTLE_IMPERIAL ? 1.0f : 0.6f;
        frame.vel.x = size * velScale;
        frame.vel.y = size * velScale;
        frame.vel.z = size * velScale;
        Sfx_SpawnShockwave(2, &frame, NULL, size * 0.8f, size * 1.2f, 0.5f);
        Sfx_SpawnSmokeEmitter(&vars->body.frame.pos, NODE_NIL, 1.0f, 0.7f, 1.2f, 0.5f);
        s32 count = crt_rand() % 5 + 5;
        for (s32 i = 0; i < count; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, vars->radius / 2.0f, 0x87, 0, 0);
            p.x = p.x + vars->body.frame.pos.x;
            p.y = p.y + vars->body.frame.pos.y;
            p.z = p.z + vars->body.frame.pos.z;
            Sfx_RandomRange(&v.x, 3.0f, 4.0f);
            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
            f32 life = ((f32)(crt_fabs(Obj_RandSigned(128.0f)) + 1.0));
            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(32.0f) * 5.0f) + 40.0));
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
    } else if (mode == 1) {
        vars->state = SHUTTLE_FALLING;
        Obj_SpawnCrippleTrail(&vars->body, vars->ai->MyID);
    } else {
        vars->state = SHUTTLE_FALLING;
    }
    Obj_RandomTumble(&vars->tumbleAxis, &vars->tumbleRate, 16.0f, 4.0);
}
RE_HOOK(0x004A9D3F, Shuttle_SpawnEffects);

// ---- round 10: the message handler -----------------------------------------------------------------------------

static const char kShuttleFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shuttle.c";

// The wing nodes rock about Z by wingAngle, the second wing the other way. (Obj_NodeMatrixBegin / End
// are the common pivot / scale / quaternion and offset parts.)
static inline void Shuttle_PoseWing(ModelNode* node, const void* info, f32 angle)
{
    HalMatrix* m = &node->local;
    Obj_NodeMatrixBegin(m, info);
    hal_MtxRotateZ(m, angle);
    Obj_NodeMatrixEnd(m, info);
}

// 0x004A7A20: message handler of the Imperial shuttles. The actor type picks the kind: 0x24 SHUTTLE_IMPERIAL
// ("imp_shuttle"), 0x2c SHUTTLE_HLS ("v_hls_hi"), 0x48 SHUTTLE_M ("mshuttle"), 0x4d SHUTTLE_RAPTOR ("raptor", without
// wing nodes).
s32 __cdecl Shuttle_Handler(GameObj* obj, s16 msg, void* data)
{
    SHUTTLE_OBJECT_VARS* shuttle = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        ShuttleActor* a = data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        s32 kind = SHUTTLE_IMPERIAL;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(SHUTTLE_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kShuttleFile, 0x2d4);
        if (!(obj->flags & OBJF_CLONE)) {
            shuttle->actor = a;
            shuttle->body.frame.pos.x = a->base.hdr.pos.x;
            shuttle->body.frame.pos.y = a->base.hdr.pos.y;
            shuttle->body.frame.pos.z = a->base.hdr.pos.z;
            pathName = (const char*)a + a->path.name;
        } else {
            a = alt->l3dCloneParam;
            shuttle->actor = a;
            if (((const LevelActor*)alt->AppearObj)->noHealth == 3) {
                shuttle->body.frame.pos = *alt->appearPos;
                pathName = alt->name;
            } else {
                shuttle->body.frame.pos.x = 0.0f;
                shuttle->body.frame.pos.y = 0.0f;
                shuttle->body.frame.pos.z = 0.0f;
                pathName = "-";
            }
        }
        switch (a->base.hdr.BaseType) {
        case ACTORTYPE_SHUTTLE:
            kind = SHUTTLE_IMPERIAL;
            shuttle->inst = Model_CreateInst("imp_shuttle");
            break;
        case ACTORTYPE_HEAVY_SHUTTLE:
            kind = SHUTTLE_HLS;
            shuttle->inst = Model_CreateInst("v_hls_hi");
            break;
        case ACTORTYPE_BOSS_SHUTTLE:
            kind = SHUTTLE_M;
            shuttle->inst = Model_CreateInst("mshuttle");
            break;
        case ACTORTYPE_RAPTOR:
            kind = SHUTTLE_RAPTOR;
            shuttle->inst = Model_CreateInst("raptor");
            break;
        default: break;
        }
        if (shuttle->inst == NULL)
            Assert_Fail("shuttle->inst != NULL", kShuttleFile, 0x306);
        shuttle->inst->flags |= INSTF_BIG_SPHERE;
        shuttle->inst->lodDist = (f32*)RE_ADDR(0x005FEDD8);
        shuttle->kind = (u8)kind;
        Frame_SetRotation(&shuttle->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        shuttle->body.vel.z = 0.0001f;             // 1e-4 in each velocity component
        shuttle->body.vel.y = 0.0001f;
        shuttle->body.vel.x = 0.0001f;
        f32 inv = 1.0f / shuttle->inst->def->radius;
        shuttle->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &shuttle->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, shuttle->body.frame.pos.x, shuttle->body.frame.pos.y, shuttle->body.frame.pos.z);
        if (shuttle->kind != SHUTTLE_RAPTOR) {
            shuttle->tnode_Wing1 = Model_FindNode(shuttle->inst, "wngrot_a", &shuttle->wing1Info);
            if (shuttle->tnode_Wing1 == NULL)
                Assert_Fail("shuttle->tnode_Wing1 != NULL", kShuttleFile, 0x31d);
            shuttle->tnode_Wing2 = Model_FindNode(shuttle->inst, "wngrot_b", &shuttle->wing2Info);
            if (shuttle->tnode_Wing2 == NULL)
                Assert_Fail("shuttle->tnode_Wing2 != NULL", kShuttleFile, 0x31f);
        }
        obj->frame = &shuttle->body.frame;
        obj->inst = shuttle->inst;
        s32 cls = a->side;
        shuttle->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        shuttle->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR_SHUTTLE(cls)], obj);
        shuttle->sideNode = List_Insert(g_ObjListIds[OBJLIST_ENEMY_AIR - (OBJLIST_ENEMY_AIR - OBJLIST_FRIEND_AIR) * (cls != SIDE_ENEMY)], obj);
        if (a->inRadarList != 0)
            shuttle->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
        else
            shuttle->radarNode = NODE_NIL;
        shuttle->radius = shuttle->inst->def->sphereScale * shuttle->actor->base.scale.x;
        AiSys_Create(&shuttle->ai, 0, obj, (void*)Shuttle_OnAiReset, (u16)msg != MSG_CREATE ? (u8*)data : NULL);
        if (pathName[0] == '+') {                           // follow the "+area" a leader pointed at
            u16 flags = 0;
            AiMove_StartFollow(shuttle->ai, (char*)pathName + 1, shuttle->actor->path.SplineSpeed,
                               shuttle->actor->follow_ac, shuttle->actor->follow_a8);
            if (shuttle->actor->followFlag40 != 0)
                flags |= MOVEF_BLIND_GROUND;
            if (shuttle->actor->followFlag80 != 0)
                flags |= MOVEF_BLIND_OBJECTS;
            AiMove_SetFlags(shuttle->ai, flags, (u16)~flags);
        } else if (pathName[0] != '-') {
            u8* Spline = Actor_Find(pathName);
            if (Spline == NULL)
                Assert_Fail("Spline != NULL", kShuttleFile, 0x34b);
            ShuttleActor* act = shuttle->actor;
            AiMove_StartPathA(shuttle->ai, Spline, act->path.SplineSpeed, act->path.start,
                              act->path.liftDist, act->path.liftRoll, 0x3f000000);   // (last argument is the float 0.5)
            shuttle->state = SHUTTLE_FLYING;
            u32 flags = MOVEF_NOTE_WAITED;
            if (shuttle->actor->pathFlag != 0)
                flags |= MOVEF_LEVEL;
            AiMove_SetFlags(shuttle->ai, (u16)flags, 0);
            if (((ShuttleActor*)shuttle->actor)->resetBlend != 0)
                AiMove_ResetBlend(shuttle->ai);
        }
        shuttle->farTicks = 0;
        if (shuttle->actor->wingsOpen != 0) {   // starts with the wings open
            shuttle->wingAngle = 110.0f;
            shuttle->wingPhase = 1.0f;
        } else {
            shuttle->wingAngle = 0.0f;
            shuttle->wingPhase = 0.0f;
        }
        shuttle->wingRate = 0.0f;
        Shuttle_StartLoopSfx_39(shuttle);
        Sfx_AttachCraftGlows(&shuttle->glows, shuttle->inst);
        break;
    }
    case MSG_DESTROY: {
        if (shuttle->engineOn == 1)                  // (the running flag stays set)
            sndRemoveEmitter(&shuttle->engine);
        ShuttleActor* a = shuttle->actor;
        Ai_OnDestroyed(shuttle->ai, Ai_GetHealth(shuttle->ai) <= 0, a, 0, &a->base.destroyed.counter);
        AiSys_Destroy(&shuttle->ai);
        Sfx_FreeGlows(&shuttle->glows);
        Model_FreeInst(shuttle->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        L3d_CheckZone(&shuttle->body, dt, shuttle->actor->base.zones);
        switch (shuttle->state) {
        case SHUTTLE_PARKED:
            Shuttle_UpdateTimers(shuttle, dt);
            break;
        case SHUTTLE_FLYING:
            AiMove_Update(shuttle->ai, dt);
            Shuttle_UpdateTimers(shuttle, dt);
            switch (shuttle->kind) {
            case SHUTTLE_IMPERIAL:
            case SHUTTLE_HLS:
                Ai_SelectTarget(shuttle->ai, shuttle->actor->targetMode, AITARGET_NONE, dt);
                if (Ai_TargetInPlayerRange(shuttle->ai) == 1)
                    Ai_UpdateGun(shuttle->ai, dt, 0, 0);
                break;
            case SHUTTLE_M: {
                ShuttleActor* a = shuttle->actor;
                Ai_SelectTarget(shuttle->ai, a->targetMode, a->heavy.targetMode2, dt);
                if (Ai_TargetInPlayerRange(shuttle->ai) == 1)
                    Ai_UpdateGun(shuttle->ai, dt, 0, 0);
                if (Ai_TargetInCone(shuttle->ai, ByDifficulty(a->heavy.shellCone),
                                    ByDifficulty(a->heavy.shellRange)) == 1)
                    Ai_UpdateGun(shuttle->ai, dt, 0, 1);
                break;
            }
            default: break;
            }
            break;
        case SHUTTLE_FALLING:
            Shuttle_UpdateDying(shuttle, dt);
            break;
        case SHUTTLE_CRASHED: {                                           // landed wreck: debris, smoke, flash, shockwave and a big explosion
            s32 count = crt_rand() % 5 + 5;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, shuttle->radius / 2.0f, 0x5a, 0, 0);
                p.x = p.x + shuttle->body.frame.pos.x;
                p.y = p.y + shuttle->body.frame.pos.y;
                p.z = p.z + shuttle->body.frame.pos.z;
                Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(128.0f)) + 1.0));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(32.0f) * 5.0f) + 40.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
            Sfx_SpawnSmokeEmitter(&shuttle->body.frame.pos, NODE_NIL, 2.0f, 1.5f, 1.2f, 0.8f);
            Sfx_SpawnFlashDefault(&shuttle->body.frame.pos, NULL, NULL, 2.5f, 1.0f);
            ObjBody frame;
            frame = shuttle->body;
            f32 velScale = shuttle->kind == SHUTTLE_IMPERIAL ? 1.0f : 0.6f;
            frame.vel.x = shuttle->radius * velScale;
            frame.vel.y = shuttle->radius * velScale;
            frame.vel.z = shuttle->radius * velScale;
            Sfx_SpawnShockwave(2, &frame, NULL, shuttle->radius * 0.8f, shuttle->radius * 1.2f, 0.5f);
            Explosion_Spawn(&shuttle->body.frame.pos, shuttle->radius * 4.0f);
            Shuttle_PlaySfx_22(shuttle);
            Obj_Delete(obj->id);
            return 1;
        }
        case SHUTTLE_VANISH:
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (shuttle->actor->removeWhenFar == 0 || L3d_IsNearViewer(&shuttle->body.frame.pos) != 0) {
            shuttle->farTicks = 0;
        } else {
            shuttle->farTicks = shuttle->farTicks + g_FrameTicks;
            if (shuttle->farTicks > 0x14) {         // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(shuttle->ai);
        if (shuttle->glows.type != SFXGLOW_NONE)
            Sfx_AnimateGlows(&shuttle->glows, shuttle->inst, *(f32*)data);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if (shuttle->kind != SHUTTLE_RAPTOR) {
            Shuttle_PoseWing(shuttle->tnode_Wing1, shuttle->wing1Info, shuttle->wingAngle);
            Shuttle_PoseWing(shuttle->tnode_Wing2, shuttle->wing2Info, -shuttle->wingAngle);
        }
        Frame_ToMatrix(&shuttle->inst->nodes[0].local, &shuttle->body.frame, shuttle->scale);
        if (Model_Draw(args->view, shuttle->inst, &shuttle->body.frame, shuttle->radius) != 0 &&
            shuttle->glows.type != SFXGLOW_NONE)
            Sfx_DrawGlows(&shuttle->glows, shuttle->inst, (u8*)data);
        if (shuttle->engineOn == 1)
            snd3d_SetEmitter(&shuttle->engine, &shuttle->body.frame.pos, &shuttle->body.vel, 0x6e);
        break;
    }
    case MSG_CONTACT: {                                               // collision with another object: nudge the AI away from it
        u16* other = (u16*)data;
        if (*other != NODE_NIL) {
            f32* at = (f32*)Obj_GetFrame(*other);
            HalVec3 away;
            away.x = shuttle->body.frame.pos.x - at[0];
            away.y = shuttle->body.frame.pos.y - at[1];
            away.z = shuttle->body.frame.pos.z - at[2];
            f32 len = hal_VecLength(&away);
            if (len > 0.0f) {
                away.x = away.x / len * 0.2f;
                away.y = away.y / len * 0.2f;
                away.z = away.z / len * 0.2f;
                AiMove_RandomOffset(shuttle->ai, &away);
            }
        }
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = shuttle->ai;
        if (Ai_GetHealth(ai) > 0) {
            if (hit->pos != NULL) {
                f32 at[3];
                Sfx_BacktrackPos(hit->pos, NULL, at, 0.2f);
                if (hit->type != SHOT_ION) {
                    Sfx_SpawnSmokePuff((HalVec3*)at, 0.05f, 0.2f);
                    Explosion_Spawn((HalVec3*)at, 0.2f);
                } else {
                    Fireball_Spawn((HalVec3*)at, 0.4f);
                }
            }
            Shuttle_PlaySfx_4f(shuttle);
            if (Ai_GetMode(ai) == SIDE_ENEMY && g_InFrontend == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                Shuttle_SpawnEffects(shuttle, (u16)hit->sourceId, hit->shooterId, hit->type);
                Node_Remove(shuttle->objNode, obj);
                Node_Remove(shuttle->targetNode, obj);
                Node_Remove(shuttle->sideNode, obj);
                if (shuttle->radarNode != NODE_NIL)
                    Node_Remove(shuttle->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);             // (the node id is dropped)
                ShuttleActor* a = shuttle->actor;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Obj_SetFlag10(obj);
            }
        }
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_NOTE: {
        ActorNote* ev = data;
        switch ((s8)ev->kind) {
        case NOTE_USER:    // user event: param 1 picks closing (0) / opening, param 2 the time
            if (ev->User.what == 1) {
                if ((s32)ev->User.param1 == 0) {
                    if (!(ev->User.Param2 > 0.0f))
                        Assert_Fail("ev->Kind.User.Param2 > 0.0f", kShuttleFile, 0x4ab);
                    shuttle->wingRate = -1.0f / ev->User.Param2;
                    Shuttle_PlaySfx_50_B(&shuttle->body.frame.pos);
                } else {
                    if (!(ev->User.Param2 > 0.0f))
                        Assert_Fail("ev->Kind.User.Param2 > 0.0f", kShuttleFile, 0x4b2);
                    shuttle->wingRate = 1.0f / ev->User.Param2;
                    Shuttle_PlaySfx_50_A(&shuttle->body.frame.pos);
                }
            }
            break;
        case NOTE_PATH_WAIT:                                             // new path parameters
            AiMove_SetPathParams(shuttle->ai, ev->wait.waitTime, ev->wait.flag, ev->wait.flagValue, ev->wait.counter, ev->wait.count);
            break;
        case NOTE_RELAY_HIT:    // a fatal hit (type 7) for the object, unless it is the heavy kind
            if (shuttle->kind != SHUTTLE_M) {
                ObjHitMsg hit;
                hit.sourceId = ev->hit.sourceId;
                hit.shooterId = NODE_NIL;
                hit.type = SHOT_NONE;
                hit.damage = ev->hit.damage;
                hit.pos = NULL;
                msg_SendToList(obj->id, MSG_HIT, &hit);
            }
            break;
        case NOTE_FOLLOW: {                                           // follow a "+area" at the current speed
            const char* name = ev->follow;
            if (name[0] == '+') {
                u16 flags = 0;
                AiMove_StartFollow(shuttle->ai, (char*)name + 1, AiMove_GetSpeed(shuttle->ai),
                                   shuttle->actor->follow_ac, shuttle->actor->follow_a8);
                if (shuttle->actor->followFlag40 != 0)
                    flags |= MOVEF_BLIND_GROUND;
                if (shuttle->actor->followFlag80 != 0)
                    flags |= MOVEF_BLIND_OBJECTS;
                AiMove_SetFlags(shuttle->ai, flags, (u16)~flags);
            }
            break;
        }
        case NOTE_SIDE:                                             // side change
            if (Ai_GetHealth(shuttle->ai) > 0) {
                u32 side = ev->side;
                Node_Remove(shuttle->targetNode, obj);
                shuttle->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(shuttle->sideNode, obj);
                shuttle->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(side)], obj);
                if (shuttle->radarNode != NODE_NIL) {
                    Node_Remove(shuttle->radarNode, obj);
                    if (shuttle->actor->inRadarList != 0)
                        shuttle->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
                }
                Ai_SetMode(shuttle->ai, (s16)side);
            }
            break;
        default: break;
        }
        break;
    }
    case MSG_FORWARD_HIT:
        Ai_ForwardHit(obj, data);
        break;
    default: break;
    }
    return 1;
}
RE_HOOK(0x004A7A20, Shuttle_Handler);
