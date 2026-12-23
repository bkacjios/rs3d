// Object type TankDroid (original src/Objects/Tankdroid.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Vehicles.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x004AD4BB: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl TankDroid_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004AD4BB, TankDroid_PlaySfx_21);

// 0x004AD4E3: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl TankDroid_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x004AD4E3, TankDroid_PlaySfx_2a);

// 0x004ADD33: signed XZ angle
f32 __cdecl TankDroid_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004ADD33, TankDroid_SignedAngleXZ);

// 0x004ADDD8: signed pitch angle
f32 __cdecl TankDroid_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004ADDD8, TankDroid_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004AD7AE: target selection (targetMode1 / targetMode2 of the actor); with a target the droid starts moving (TANK_MOVING)
__attribute__((noinline)) void __cdecl TankDroid_SelectTarget(TDROID_OBJECT_VARS* vars, f32 dt)
{
    TankDroidActor* actor = vars->actor;
    if (Ai_SelectTarget(vars->ai, actor->targetMode1, actor->targetMode2, dt) != 0)
        vars->state = TANK_MOVING;
}
RE_HOOK(0x004AD7AE, TankDroid_SelectTarget);

// 0x004ADE82: hit flash timer (flash) and the barrel's recoil
__attribute__((noinline)) void __cdecl TankDroid_UpdateTimers(TDROID_OBJECT_VARS* vars, f32 dt)
{
    Obj_StepFlashTimer(&vars->flash, &vars->recoil, dt);
}
RE_HOOK(0x004ADE82, TankDroid_UpdateTimers);

// 0x004AD7FE: formation following, with the frame turned to where the turret points (pitch, yaw). While following, the cannon is
// updated every frame, the machine gun only with a target inside 80 units (AiGroup_UpdateRange, which also gets the actor's gunTurn).
__attribute__((noinline)) void __cdecl TankDroid_UpdateFollowLeader(TDROID_OBJECT_VARS* vars, f32 dt)
{
    void* ai = vars->ai;
    if (AiGroup_Leave(ai) == 1) {
        ObjBody saved = vars->body;
        Obj_TiltFrameForFollow(&vars->body.frame, &saved.frame, vars->pitch, vars->yaw);
        if (AiGroup_UpdateFollow(vars->ai) == 1) {
            Ai_UpdateGun(vars->ai, dt, 0, 0);
            f32 range = ByDifficulty(vars->actor->gunTurn);
            if (AiGroup_UpdateRange(vars->ai, 80.0f, range) == 1)
                Ai_UpdateGun(vars->ai, dt, 0, 1);
        }
        vars->body = saved;
    }
}
RE_HOOK(0x004AD7FE, TankDroid_UpdateFollowLeader);

// 0x004AD535: starts the tread loop (treadSound)
__attribute__((noinline)) void __cdecl TankDroid_StartLoopSfx_3b(TDROID_OBJECT_VARS* vars)
{
    vars->treadSoundOn = 1;
    Obj_StartLoopSfxAt(&vars->treadSound, &vars->body.frame.pos, 12.0f, 0.5f, 0xf, 0x3b, 0x78, 0);
}
RE_HOOK(0x004AD535, TankDroid_StartLoopSfx_3b);

// 0x004ADE3B: starts the loop of the turning turret (turnSound), unless it runs
void __cdecl TankDroid_StartLoopSfx_4a(TDROID_OBJECT_VARS* vars)
{
    if (vars->turnSoundOn == 0) {
        vars->turnSoundOn = 1;
        Obj_StartLoopSfxAt(&vars->turnSound, &vars->body.frame.pos, 8.0f, 0.1f, 7, 0x4a, 0x6e, 0x28);
    }
}
RE_HOOK(0x004ADE3B, TankDroid_StartLoopSfx_4a);

// 0x004AD50B / 0x004AD570: stop the two loops (turnSound, treadSound)
__attribute__((noinline)) void __cdecl TankDroid_StopLoopSfx_A(TDROID_OBJECT_VARS* vars) { Obj_StopLoopSfxOf(&vars->turnSoundOn, &vars->turnSound); }
RE_HOOK(0x004AD50B, TankDroid_StopLoopSfx_A);
__attribute__((noinline)) void __cdecl TankDroid_StopLoopSfx_B(TDROID_OBJECT_VARS* vars) { Obj_StopLoopSfxOf(&vars->treadSoundOn, &vars->treadSound); }
RE_HOOK(0x004AD570, TankDroid_StopLoopSfx_B);

// 0x004AD59D / 0x004AD797: AI gun callbacks, forward to TankDroid_AimGun with gun index 0 / 1
s32 __cdecl TankDroid_AimGun(GameObj* obj, s32 burst, s32 which);
s32 __cdecl TankDroid_AimGunCallback0(GameObj* a, s32 b) { return TankDroid_AimGun(a, b, 0); }
RE_HOOK(0x004AD59D, TankDroid_AimGunCallback0);
s32 __cdecl TankDroid_AimGunCallback1(GameObj* a, s32 b) { return TankDroid_AimGun(a, b, 1); }
RE_HOOK(0x004AD797, TankDroid_AimGunCallback1);

// 0x004AD304: AI reset. TrackingSpeed, how fast the turret turns, comes from the actor by difficulty and must be positive.
__attribute__((noinline)) void __cdecl TankDroid_OnAiReset(GameObj* obj)
{
    TDROID_OBJECT_VARS* tdroid = obj->data;
    TankDroidActor* actor = tdroid->actor;
    tdroid->state = TANK_NEW;
    tdroid->flash = 1.0f;
    tdroid->recoil = 0.0f;
    tdroid->TrackingSpeed = ByDifficulty(actor->trackSpeed);
    if (tdroid->TrackingSpeed <= 0.0f)
        Assert_Fail("tdroid->TrackingSpeed > 0.0f", "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c", 0xa3);
    Ai_InitHealth(tdroid->ai, &tdroid->actor->base.health, tdroid->actor);
    Ai_InitWander(tdroid->ai, ByDifficulty(tdroid->actor->cone),
                  ByDifficulty(tdroid->actor->range),
                  ByDifficulty(tdroid->actor->playerCone),
                  ByDifficulty(tdroid->actor->playerRange));
    Ai_SetupGun(tdroid->ai, actor->gunPeriod, actor->gunPause, actor->gunShots,
                actor->gunVariance, (void*)TankDroid_AimGunCallback0, 0, 10.0f, 15.0f, 0);
    Ai_SetupGun(tdroid->ai, actor->gunPeriod, actor->gunPause, actor->gunShots,
                actor->gunVariance, (void*)TankDroid_AimGunCallback1, 1, 10.0f, 15.0f, 0);
    Ai_SetMode(tdroid->ai, (s16)tdroid->actor->side);
}
RE_HOOK(0x004AD304, TankDroid_OnAiReset);

// 0x004AD5B4: AI gun callback (`which` 0 = cannon from locator "a", else machine gun from "b").
// The cannon shot gets a message (type 2) whose value is (10 + the actor's playerRange) / 4, capped at 50, and it restarts the
// flash timer. The machine gun first turns toward the leader when the actor allows it (gunTurn).
s32 __cdecl TankDroid_AimGun(GameObj* obj, s32 burst, s32 which)
{
    (void)burst;
    TDROID_OBJECT_VARS* vars = obj->data;
    static const f32 kCannonSpread[3] = {1.0f, 1.0f, 1.5f};
    static const f32 kGunSpread[3] = {0.5f, 0.5f, 0.9f};
    ObjFrame gun;
    f32 delay;
    if (which == 0) {
        Model_GetLocator(vars->inst, "a", 0, &gun, NULL, 0);
        if (AiMove_GunAimSpeed(vars->ai, &gun, 0, &delay) == 1) {
            ShotInit init;
            memset(&init, 0, sizeof init);
            init.value = (10.0f + ByDifficulty(vars->actor->playerRange)) * 0.25f;
            init.flag = 0;
            if (init.value > 50.0f)
                init.value = 50.0f;
            init.type = SHOTMOD_RANGE;
            vars->flash = 0.0f;
            u16 shot = Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gun, kCannonSpread, 1, 10.0f, delay);
            msg_SendToList(shot, MSG_MODIFY_SHOT, &init);
            Obj_PlaySfx3D(&vars->body.frame.pos, 10.0f, 0.3f, 0xd, 0x7d, 0x28);
        }
    } else {
        Model_GetLocator(vars->inst, "b", 0, &gun, NULL, 0);
        f32 rate = ByDifficulty(vars->actor->gunTurn);
        if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
            Ai_TurnToLeader(vars->ai, &gun, 10.0f, rate);
        if (AiMove_GunAimSpeed(vars->ai, &gun, 1, &delay) == 1) {
            Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gun, kGunSpread, 1, 10.0f, delay);
            Obj_PlaySfx3D(&vars->body.frame.pos, 10.0f, 0.1f, 0x1d, 0x78, 0x28);
        }
    }
    return 0;
}
RE_HOOK(0x004AD5B4, TankDroid_AimGun);

// 0x004AD8FD: per-frame turning of the turret (yaw, pitch at TrackingSpeed, aiming from gunHeight) toward the leader / back to
// straight (see Atst_UpdateMove). The formation branch also limits the pitch to -10..35 degrees.
__attribute__((noinline)) void __cdecl TankDroid_UpdateMove(TDROID_OBJECT_VARS* vars, f32 dt)
{
    Obj_SteerBody(vars, vars->ai, dt, &vars->yaw, &vars->pitch, &vars->TrackingSpeed, &vars->gunHeight, -10.0f, 35.0f, false, 0.0f, (ObjVarsFn)TankDroid_StartLoopSfx_4a,
                  (ObjVarsFn)TankDroid_StopLoopSfx_A, TankDroid_SignedAngleXZ, TankDroid_SignedAnglePitch);
}
RE_HOOK(0x004AD8FD, TankDroid_UpdateMove);

static const char kTankFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c";

// 0x004AC490: tank droid (model "tankdroid"; "toptrns" turns with the yaw, "barreltr" with the pitch and slides back by
// `recoil` after a shot). Always returns 1.
s32 __cdecl TankDroid_Handler(GameObj* obj, s16 msg, void* data)
{
    TDROID_OBJECT_VARS* tdroid = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        TankDroidActor* a = data;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(TDROID_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kTankFile, 0x242);
        tdroid->actor = a;
        tdroid->inst = Model_CreateInst("tankdroid");
        if (tdroid->inst == NULL)
            Assert_Fail("tdroid->inst != NULL", kTankFile, 0x248);
        tdroid->inst->lodDist = (f32*)RE_ADDR(0x005FF4A0);
        tdroid->body.frame.pos.x = a->base.hdr.pos.x;
        tdroid->body.frame.pos.y = a->base.hdr.pos.y;
        tdroid->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&tdroid->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        tdroid->body.vel.z = 0.0f;
        tdroid->body.vel.y = 0.0f;
        tdroid->body.vel.x = 0.0f;
        ModelDef* def = tdroid->inst->def;
        f32 inv = 1.0f / def->radius;
        tdroid->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &tdroid->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, tdroid->body.frame.pos.x, tdroid->body.frame.pos.y, tdroid->body.frame.pos.z);
        obj->frame = &tdroid->body.frame;
        obj->inst = tdroid->inst;
        tdroid->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        s32 cls = a->side;
        tdroid->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(cls)], obj);
        tdroid->gunHeight = tdroid->scale / 0.075f * -0.54f;
        tdroid->tnode_Guns = Model_FindNode(tdroid->inst, "toptrns", &tdroid->turretInfo);
        if (tdroid->tnode_Guns == NULL)
            Assert_Fail("tdroid->tnode_Guns != NULL", kTankFile, 0x265);
        tdroid->tnode_Barrels = Model_FindNode(tdroid->inst, "barreltr", &tdroid->barrelInfo);
        if (tdroid->tnode_Barrels == NULL)
            Assert_Fail("tdroid->tnode_Barrels != NULL", kTankFile, 0x267);
        tdroid->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(cls)], obj);
        if (a->inRadarList != 0)
            tdroid->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
        else
            tdroid->radarNode = NODE_NIL;
        tdroid->radius = def->sphereScale * tdroid->scale;
        tdroid->yaw = 0.0f;
        tdroid->pitch = 0.0f;
        tdroid->farTicks = 0;
        tdroid->turnSoundOn = 0;
        tdroid->treadSoundOn = 0;
        AiSys_Create(&tdroid->ai, 0, obj, (void*)TankDroid_OnAiReset, NULL);
        const char* pathName = (const char*)a + a->path.name;
        if (pathName[0] != '-') {
            u8* Spline = Actor_Find(pathName);
            if (Spline == NULL)
                Assert_Fail("Spline != NULL", kTankFile, 0x283);
            AiMove_StartPathA(tdroid->ai, Spline, ByDifficulty(a->path.SplineSpeed), 0, 0, 0, 0);
            AiMove_SetFlags(tdroid->ai, MOVEF_NOTE_SPEED | MOVEF_NOTE_WAITED | MOVEF_GROUND, 0);
            TankDroid_StartLoopSfx_3b(tdroid);
        }
        break;
    }
    case MSG_DESTROY: {
        TankDroidActor* a = tdroid->actor;
        TankDroid_StopLoopSfx_A(tdroid);
        TankDroid_StopLoopSfx_B(tdroid);
        Ai_OnDestroyed(tdroid->ai, Ai_GetHealth(tdroid->ai) <= 0, a, 0,
                       &a->base.destroyed.counter);
        AiSys_Destroy(&tdroid->ai);
        Model_FreeInst(tdroid->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        TankDroid_UpdateTimers(tdroid, dt * 4.0f);
        switch (tdroid->state) {
        case TANK_NEW:
            tdroid->state = TANK_MOVING;
            // fall through
        case TANK_MOVING:
            L3d_CheckZone(&tdroid->body, dt, tdroid->actor->base.zones);
            AiMove_Update(tdroid->ai, dt);
            TankDroid_SelectTarget(tdroid, dt);
            TankDroid_UpdateMove(tdroid, dt);
            TankDroid_UpdateFollowLeader(tdroid, dt);
            break;
        case TANK_DYING: {
            if (1) {   // always true in the original (a disabled #if)
                s32 count = crt_rand() % 2 + 3;
                for (s32 i = 0; i < count; i++) {
                    HalVec3 p, v;
                    Sfx_RandomConeDir(&p, &v, tdroid->radius / 2.0f, 0x5a, 0, 0);
                    p.x = p.x + tdroid->body.frame.pos.x;
                    p.y = p.y + tdroid->body.frame.pos.y;
                    p.z = p.z + tdroid->body.frame.pos.z;
                    Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                    f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                    f32 life = ((f32)(crt_fabs(Obj_RandSigned(91.42857360839844f)) + 0.6000000238418579));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 27.0));
                    Sfx_SpawnDebris(&p, &v, spin, life, scale);
                }
            }
            Sfx_SpawnSmokeEmitter(&tdroid->body.frame.pos, -1, 1.0f, 0.7f, 1.2f, 0.5f);
            Shadow_CreateObject(&tdroid->body.frame, 8.0f * tdroid->scale, 10.0f * tdroid->scale, SHADOW_BURN);
            Explosion_Spawn(&tdroid->body.frame.pos, tdroid->radius * 5.0f);
            Shockwave_Spawn(&tdroid->body.frame.pos);
            TankDroid_PlaySfx_21(&tdroid->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (L3d_IsNearViewer(&tdroid->body.frame.pos) != 0) {
            tdroid->farTicks = 0;
        } else {
            tdroid->farTicks = (u8)tdroid->farTicks + g_FrameTicks;
            if (tdroid->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(tdroid->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        // turret yaw
        ModelNode* node = tdroid->tnode_Guns;
        const void* info = tdroid->turretInfo;
        HalMatrix* nm = &node->local;
        Obj_NodeMatrixBegin(nm, info);
        hal_MtxRotateY(nm, tdroid->yaw);
        Obj_NodeMatrixEnd(nm, info);
        // barrel: recoil along -Z (hit flash amplitude), then pitch
        node = tdroid->tnode_Barrels;
        info = tdroid->barrelInfo;
        nm = &node->local;
        Obj_NodeMatrixBegin(nm, info);
        hal_MtxAddTranslation(nm, 0.0f, 0.0f, -tdroid->recoil * 1.2f);
        hal_MtxRotateX(nm, tdroid->pitch);
        Obj_NodeMatrixEnd(nm, info);
        if (tdroid->turnSoundOn != 0)
            snd3d_SetEmitter(&tdroid->turnSound, &tdroid->body.frame.pos, &tdroid->body.vel, 0x64);
        Frame_ToMatrix(&tdroid->inst->nodes[0].local, &tdroid->body.frame,
                       tdroid->scale);
        Model_Draw(args->view, tdroid->inst, &tdroid->body.frame, tdroid->radius);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = tdroid->ai;
        if (Ai_GetHealth(ai) > 0) {
            TankDroidActor* a = tdroid->actor;
            Sfx_SpawnImpactByType((u8*)hit);
            TankDroid_PlaySfx_2a(&tdroid->body.frame.pos);
            if (Ai_GetMode(ai) == SIDE_ENEMY && g_InFrontend == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                tdroid->state = TANK_DYING;
                Node_Remove(tdroid->objNode, obj);
                Node_Remove(tdroid->targetNode, obj);
                Node_Remove(tdroid->sideNode, obj);
                if (tdroid->radarNode != NODE_NIL)
                    Node_Remove(tdroid->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                TankDroid_StopLoopSfx_A(tdroid);
                TankDroid_StopLoopSfx_B(tdroid);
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
        AiRec* ai = tdroid->ai;
        switch (note->kind) {
        case NOTE_PATH_WAIT:
            AiMove_SetPathParams(ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
            break;
        case NOTE_SIDE:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = note->side;
                Node_Remove(tdroid->targetNode, obj);
                tdroid->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(tdroid->sideNode, obj);
                tdroid->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(side)], obj);
                if (tdroid->radarNode != NODE_NIL) {
                    Node_Remove(tdroid->radarNode, obj);
                    if (tdroid->actor->inRadarList != 0)
                        tdroid->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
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
RE_HOOK(0x004AC490, TankDroid_Handler);
