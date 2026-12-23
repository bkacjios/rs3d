// Object type Shuttle (original src/Objects/Shuttle.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Flyers.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x004A9BB7: one-shot positional sound 0x50
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_50_A(HalVec3* pos)
{
    if (((const ShuttleVars*)pos)->kind == SHUTTLE_RAPTOR)   // original: no sound in this state
        return;
    Obj_PlaySfx3D(pos, 10.0f, 0.1f, 0x50, 0x78, 0x28);
}
RE_HOOK(0x004A9BB7, Shuttle_PlaySfx_50_A);

// 0x004A9BEF: one-shot positional sound 0x50
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_50_B(HalVec3* pos)
{
    if (((const ShuttleVars*)pos)->kind == SHUTTLE_RAPTOR)   // original: no sound in this state
        return;
    Obj_PlaySfx3D(pos, 10.0f, 0.1f, 0x50, 0x78, 0x28);
}
RE_HOOK(0x004A9BEF, Shuttle_PlaySfx_50_B);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A9B34: engine loop; the SHUTTLE_RAPTOR has the heavier sound 0x53
__attribute__((noinline)) void __cdecl Shuttle_StartLoopSfx_39(ShuttleVars* vars)
{
    vars->engineOn = 1;
    if (vars->kind != SHUTTLE_RAPTOR)
        Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 14.0f, 0.4f, 0xf, 0x39, 0x78, 0x28);
    else
        Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 18.0f, 0.6f, 0xf, 0x53, 0x7f, 0x28);
}
RE_HOOK(0x004A9B34, Shuttle_StartLoopSfx_39);

// 0x004A9A7A: one-shot 0x22; the SHUTTLE_RAPTOR's is louder and closer
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_22(ShuttleVars* vars)
{
    HalVec3* pos = &vars->body.frame.pos;
    if (vars->kind != SHUTTLE_RAPTOR)
        Obj_PlaySfx3D(pos, 24.0f, 0.3f, 0x22, 0x7d, 0x50);
    else
        Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x22, 0x7f, 0x50);
}
RE_HOOK(0x004A9A7A, Shuttle_PlaySfx_22);

// 0x004A9AD7: one-shot 0x4f by kind
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_4f(ShuttleVars* vars)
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
    ShuttleVars* vars = obj->mem;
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
            Ai_FireWeapon(vars->ai, 2, &gun, kSpread, 1, 10.0f, delay);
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
    ShuttleVars* vars = obj->mem;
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
            Ai_FireWeapon(vars->ai, 2, &gun, kSpread, 1, 10.0f, delay);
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
    ShuttleVars* vars = obj->mem;
    if (vars->wingAngle >= 70.0f) {
        ObjFrame gun;
        Model_GetLocator(vars->inst, "scnd", vars->barrel, &gun, NULL, 0);
        vars->barrel ^= 1;
        f32 rate = ByDifficulty(vars->actor->heavy.aimTurn);
        if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
            Ai_TurnToLeader(vars->ai, &gun, 5.0f, rate);
        f32 delay;
        if (AiMove_GunAimSpeed(vars->ai, &gun, 1, &delay) == 1) {
            u16 shell = Ai_FireWeapon(vars->ai, 0xb, &gun, kSpread, 0, 5.0f, delay);
            ShellInit init;
            init.type = 0;
            init.p8 = 0.0f;
            init.life = 0.0f;
            init.pC = 0.0f;
            init.minusOne = -1.0f;
            init.mode = 1;
            init.leader = AiGroup_GetLeader(vars->ai);
            msg_SendToList(shell, 10, &init);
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
    ShuttleVars* vars = obj->mem;
    vars->state = SHUTTLE_PARKED;
    vars->barrel = 0;
    ShuttleActor* a = vars->actor;
    Ai_InitHealth(vars->ai, &a->base.health, a);
    Ai_SetMode(vars->ai, (s16)vars->actor->side);
    u8 kind = vars->kind;
    void* ai = vars->ai;
    if (kind == 0 || kind == 1) {
        Ai_InitWander(ai, ByDifficulty(a->light.cone), ByDifficulty(a->light.range),
                      ByDifficulty(a->light.cone), ByDifficulty(a->light.range));
        Ai_SetupGun(ai, a->light.gunPeriod, a->light.gunPause, a->light.gunShots, a->light.gunVariance,
                    ((void*)(kind == 0 ? Shuttle_AimGun_A : Shuttle_AimGun_B)), 0, 10.0f, 15.0f, 0);
    } else if (kind == 2) {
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
__attribute__((noinline)) void __cdecl Shuttle_UpdateTimers(ShuttleVars* vars, f32 dt)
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
__attribute__((noinline)) void __cdecl Shuttle_UpdateDying(ShuttleVars* vars, f32 dt)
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

// 0x004A9D3F: effects when the shuttle is shot down (arg4 == 0xc: only the tumble): mode 0 blows it up at once
// (SHUTTLE_VANISH) with an explosion, a ring shockwave (smaller for all but the SHUTTLE_IMPERIAL), smoke and 5..9 debris
// pieces; mode 1 makes it fall (SHUTTLE_FALLING) with a smoke / fire trail. Both then pick a random tumbleAxis and
// tumbleRate.
__attribute__((noinline)) void __cdecl Shuttle_SpawnEffects(ShuttleVars* vars, s32 arg2, s32 arg3, s32 arg4)
{
    (void)arg2;
    (void)arg3;
    s32 mode = 0;
    if (arg4 == 0xc)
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
        Sfx_SpawnSmokeEmitter(&vars->body.frame.pos, 0xffff, 1.0f, 0.7f, 1.2f, 0.5f);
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
        Obj_SpawnCrippleTrail(&vars->body, vars->ai->objId);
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
    ShuttleVars* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        ShuttleActor* a = data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        s32 kind = 0;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(SHUTTLE_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kShuttleFile, 0x2d4);
        if (!(obj->flags & OBJF_CLONE)) {
            vars->actor = a;
            vars->body.frame.pos.x = a->base.hdr.pos.x;
            vars->body.frame.pos.y = a->base.hdr.pos.y;
            vars->body.frame.pos.z = a->base.hdr.pos.z;
            pathName = (const char*)a + a->path.name;
        } else {
            a = alt->clone;
            vars->actor = a;
            if (((const LevelActor*)alt->appearObj)->noHealth == 3) {
                vars->body.frame.pos = *alt->appearPos;
                pathName = alt->name;
            } else {
                vars->body.frame.pos.x = 0.0f;
                vars->body.frame.pos.y = 0.0f;
                vars->body.frame.pos.z = 0.0f;
                pathName = "-";
            }
        }
        switch (a->base.hdr.type) {
        case 0x24:
            kind = 0;
            vars->inst = Model_CreateInst("imp_shuttle");
            break;
        case 0x2c:
            kind = 1;
            vars->inst = Model_CreateInst("v_hls_hi");
            break;
        case 0x48:
            kind = 2;
            vars->inst = Model_CreateInst("mshuttle");
            break;
        case 0x4d:
            kind = 3;
            vars->inst = Model_CreateInst("raptor");
            break;
        default: break;
        }
        if (vars->inst == NULL)
            Assert_Fail("shuttle->inst != NULL", kShuttleFile, 0x306);
        vars->inst->flags |= INSTF_BIG_SPHERE;
        vars->inst->lodDist = (f32*)RE_ADDR(0x005FEDD8);
        vars->kind = (u8)kind;
        Frame_SetRotation(&vars->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        vars->body.vel.z = 0.0001f;                // 1e-4 in each velocity component
        vars->body.vel.y = 0.0001f;
        vars->body.vel.x = 0.0001f;
        f32 inv = 1.0f / vars->inst->def->radius;
        vars->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &vars->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, vars->body.frame.pos.x, vars->body.frame.pos.y, vars->body.frame.pos.z);
        if (vars->kind != SHUTTLE_RAPTOR) {
            vars->wing1 = Model_FindNode(vars->inst, "wngrot_a", &vars->wing1Info);
            if (vars->wing1 == NULL)
                Assert_Fail("shuttle->tnode_Wing1 != NULL", kShuttleFile, 0x31d);
            vars->wing2 = Model_FindNode(vars->inst, "wngrot_b", &vars->wing2Info);
            if (vars->wing2 == NULL)
                Assert_Fail("shuttle->tnode_Wing2 != NULL", kShuttleFile, 0x31f);
        }
        obj->frame = &vars->body.frame;
        obj->inst = vars->inst;
        s32 cls = a->side;
        vars->objNode = List_Insert(g_ObjLists[14], obj);
        vars->targetNode = List_Insert(g_ObjLists[0x19 - (cls != 1)], obj);
        vars->sideNode = List_Insert(g_ObjLists[5 - 5 * (cls != 1)], obj);
        if (a->inRadarList != 0)
            vars->radarNode = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            vars->radarNode = 0xffff;
        vars->radius = vars->inst->def->sphereScale * vars->actor->base.scale.x;
        AiSys_Create(&vars->ai, 0, obj, (void*)Shuttle_OnAiReset, (u16)msg != 1 ? (u8*)data : NULL);
        if (pathName[0] == '+') {                           // follow the "+area" a leader pointed at
            u16 flags = 0;
            AiMove_StartFollow(vars->ai, (char*)pathName + 1, vars->actor->path.speed,
                               vars->actor->follow_ac, vars->actor->follow_a8);
            if (vars->actor->followFlag40 != 0)
                flags |= MOVEF_BLIND_GROUND;
            if (vars->actor->followFlag80 != 0)
                flags |= MOVEF_BLIND_OBJECTS;
            AiMove_SetFlags(vars->ai, flags, (u16)~flags);
        } else if (pathName[0] != '-') {
            u8* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("Spline != NULL", kShuttleFile, 0x34b);
            ShuttleActor* act = vars->actor;
            AiMove_StartPathA(vars->ai, link, act->path.speed, act->path.start,
                              act->path.liftDist, act->path.liftRoll, 0x3f000000);   // (last argument is the float 0.5)
            vars->state = SHUTTLE_FLYING;
            u32 flags = MOVEF_NOTE_WAITED;
            if (vars->actor->pathFlag != 0)
                flags |= MOVEF_LEVEL;
            AiMove_SetFlags(vars->ai, (u16)flags, 0);
            if (((ShuttleActor*)vars->actor)->resetBlend != 0)
                AiMove_ResetBlend(vars->ai);
        }
        vars->farTicks = 0;
        if (vars->actor->wingsOpen != 0) {      // starts with the wings open
            vars->wingAngle = 110.0f;
            vars->wingPhase = 1.0f;
        } else {
            vars->wingAngle = 0.0f;
            vars->wingPhase = 0.0f;
        }
        vars->wingRate = 0.0f;
        Shuttle_StartLoopSfx_39(vars);
        Sfx_AttachCraftGlows(&vars->glows, vars->inst);
        break;
    }
    case MSG_DESTROY: {
        if (vars->engineOn == 1)                     // (the running flag stays set)
            sndRemoveEmitter(&vars->engine);
        ShuttleActor* a = vars->actor;
        Ai_OnDestroyed(vars->ai, Ai_GetHealth(vars->ai) <= 0, a, 0, &a->base.destroyed.counter);
        AiSys_Destroy(&vars->ai);
        Sfx_FreeGlows(&vars->glows);
        Model_FreeInst(vars->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        L3d_CheckZone(&vars->body, dt, vars->actor->base.zones);
        switch (vars->state) {
        case SHUTTLE_PARKED:
            Shuttle_UpdateTimers(vars, dt);
            break;
        case SHUTTLE_FLYING:
            AiMove_Update(vars->ai, dt);
            Shuttle_UpdateTimers(vars, dt);
            switch (vars->kind) {
            case SHUTTLE_IMPERIAL:
            case SHUTTLE_HLS:
                Ai_SelectTarget(vars->ai, vars->actor->targetMode, 6, dt);
                if (Ai_TargetInPlayerRange(vars->ai) == 1)
                    Ai_UpdateGun(vars->ai, dt, 0, 0);
                break;
            case SHUTTLE_M: {
                ShuttleActor* a = vars->actor;
                Ai_SelectTarget(vars->ai, a->targetMode, a->heavy.targetMode2, dt);
                if (Ai_TargetInPlayerRange(vars->ai) == 1)
                    Ai_UpdateGun(vars->ai, dt, 0, 0);
                if (Ai_TargetInCone(vars->ai, ByDifficulty(a->heavy.shellCone),
                                    ByDifficulty(a->heavy.shellRange)) == 1)
                    Ai_UpdateGun(vars->ai, dt, 0, 1);
                break;
            }
            default: break;
            }
            break;
        case SHUTTLE_FALLING:
            Shuttle_UpdateDying(vars, dt);
            break;
        case SHUTTLE_CRASHED: {                                           // landed wreck: debris, smoke, flash, shockwave and a big explosion
            s32 count = crt_rand() % 5 + 5;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, vars->radius / 2.0f, 0x5a, 0, 0);
                p.x = p.x + vars->body.frame.pos.x;
                p.y = p.y + vars->body.frame.pos.y;
                p.z = p.z + vars->body.frame.pos.z;
                Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(128.0f)) + 1.0));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(32.0f) * 5.0f) + 40.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
            Sfx_SpawnSmokeEmitter(&vars->body.frame.pos, 0xffff, 2.0f, 1.5f, 1.2f, 0.8f);
            Sfx_SpawnFlashDefault(&vars->body.frame.pos, NULL, NULL, 2.5f, 1.0f);
            ObjBody frame;
            frame = vars->body;
            f32 velScale = vars->kind == SHUTTLE_IMPERIAL ? 1.0f : 0.6f;
            frame.vel.x = vars->radius * velScale;
            frame.vel.y = vars->radius * velScale;
            frame.vel.z = vars->radius * velScale;
            Sfx_SpawnShockwave(2, &frame, NULL, vars->radius * 0.8f, vars->radius * 1.2f, 0.5f);
            Explosion_Spawn(&vars->body.frame.pos, vars->radius * 4.0f);
            Shuttle_PlaySfx_22(vars);
            Obj_Delete(obj->id);
            return 1;
        }
        case SHUTTLE_VANISH:
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (vars->actor->removeWhenFar == 0 || L3d_IsNearViewer(&vars->body.frame.pos) != 0) {
            vars->farTicks = 0;
        } else {
            vars->farTicks = vars->farTicks + g_FrameTicks;
            if (vars->farTicks > 0x14) {            // out of sight for 20 frames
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
        if (vars->kind != SHUTTLE_RAPTOR) {
            Shuttle_PoseWing(vars->wing1, vars->wing1Info, vars->wingAngle);
            Shuttle_PoseWing(vars->wing2, vars->wing2Info, -vars->wingAngle);
        }
        Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame, vars->scale);
        if (Model_Draw(args->view, vars->inst, &vars->body.frame, vars->radius) != 0 &&
            vars->glows.type != SFXGLOW_NONE)
            Sfx_DrawGlows(&vars->glows, vars->inst, (u8*)data);
        if (vars->engineOn == 1)
            snd3d_SetEmitter(&vars->engine, &vars->body.frame.pos, &vars->body.vel, 0x6e);
        break;
    }
    case 6: {                                               // collision with another object: nudge the AI away from it
        u16* other = (u16*)data;
        if (*other != 0xffff) {
            f32* at = (f32*)Obj_GetFrame(*other);
            HalVec3 away;
            away.x = vars->body.frame.pos.x - at[0];
            away.y = vars->body.frame.pos.y - at[1];
            away.z = vars->body.frame.pos.z - at[2];
            f32 len = hal_VecLength(&away);
            if (len > 0.0f) {
                away.x = away.x / len * 0.2f;
                away.y = away.y / len * 0.2f;
                away.z = away.z / len * 0.2f;
                AiMove_RandomOffset(vars->ai, &away);
            }
        }
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = vars->ai;
        if (Ai_GetHealth(ai) > 0) {
            if (hit->pos != NULL) {
                f32 at[3];
                Sfx_BacktrackPos(hit->pos, NULL, at, 0.2f);
                if (hit->type != 0xc) {
                    Sfx_SpawnSmokePuff((HalVec3*)at, 0.05f, 0.2f);
                    Explosion_Spawn((HalVec3*)at, 0.2f);
                } else {
                    Fireball_Spawn((HalVec3*)at, 0.4f);
                }
            }
            Shuttle_PlaySfx_4f(vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                Shuttle_SpawnEffects(vars, (u16)hit->sourceId, hit->shooterId, hit->type);
                Node_Remove(vars->objNode, obj);
                Node_Remove(vars->targetNode, obj);
                Node_Remove(vars->sideNode, obj);
                if (vars->radarNode != 0xffff)
                    Node_Remove(vars->radarNode, obj);
                List_Insert(g_ObjLists[10], obj);             // (the node id is dropped)
                ShuttleActor* a = vars->actor;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Obj_SetFlag10(obj);
            }
        }
        if ((u16)hit->sourceId != 0xffff)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 9: {
        ActorNote* note = data;
        switch ((s8)note->kind) {
        case NOTE_USER:    // user event: param 1 picks closing (0) / opening, param 2 the time
            if (note->user.what == 1) {
                if ((s32)note->user.param1 == 0) {
                    if (!(note->user.param2 > 0.0f))
                        Assert_Fail("ev->Kind.User.Param2 > 0.0f", kShuttleFile, 0x4ab);
                    vars->wingRate = -1.0f / note->user.param2;
                    Shuttle_PlaySfx_50_B(&vars->body.frame.pos);
                } else {
                    if (!(note->user.param2 > 0.0f))
                        Assert_Fail("ev->Kind.User.Param2 > 0.0f", kShuttleFile, 0x4b2);
                    vars->wingRate = 1.0f / note->user.param2;
                    Shuttle_PlaySfx_50_A(&vars->body.frame.pos);
                }
            }
            break;
        case NOTE_PATH_WAIT:                                             // new path parameters
            AiMove_SetPathParams(vars->ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
            break;
        case NOTE_RELAY_HIT:    // a fatal hit (type 7) for the object, unless it is the heavy kind
            if (vars->kind != SHUTTLE_M) {
                ObjHitMsg hit;
                hit.sourceId = note->hit.sourceId;
                hit.shooterId = 0xffff;
                hit.type = 7;
                hit.damage = note->hit.damage;
                hit.pos = NULL;
                msg_SendToList(obj->id, 5, &hit);
            }
            break;
        case NOTE_FOLLOW: {                                           // follow a "+area" at the current speed
            const char* name = note->follow;
            if (name[0] == '+') {
                u16 flags = 0;
                AiMove_StartFollow(vars->ai, (char*)name + 1, AiMove_GetSpeed(vars->ai),
                                   vars->actor->follow_ac, vars->actor->follow_a8);
                if (vars->actor->followFlag40 != 0)
                    flags |= MOVEF_BLIND_GROUND;
                if (vars->actor->followFlag80 != 0)
                    flags |= MOVEF_BLIND_OBJECTS;
                AiMove_SetFlags(vars->ai, flags, (u16)~flags);
            }
            break;
        }
        case 8:                                             // side change
            if (Ai_GetHealth(vars->ai) > 0) {
                u32 side = note->side;
                Node_Remove(vars->targetNode, obj);
                vars->targetNode = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(vars->sideNode, obj);
                vars->sideNode = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (vars->radarNode != 0xffff) {
                    Node_Remove(vars->radarNode, obj);
                    if (vars->actor->inRadarList != 0)
                        vars->radarNode = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(vars->ai, (s16)side);
            }
            break;
        default: break;
        }
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    default: break;
    }
    return 1;
}
RE_HOOK(0x004A7A20, Shuttle_Handler);
