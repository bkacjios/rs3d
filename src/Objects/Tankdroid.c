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
__attribute__((noinline)) void __cdecl TankDroid_SelectTarget(TankDroidVars* vars, f32 dt)
{
    TankDroidActor* actor = vars->actor;
    if (Ai_SelectTarget(vars->ai, actor->targetMode1, actor->targetMode2, dt) != 0)
        vars->state = TANK_MOVING;
}
RE_HOOK(0x004AD7AE, TankDroid_SelectTarget);

// 0x004ADE82: hit flash timer (flash) and the barrel's recoil
__attribute__((noinline)) void __cdecl TankDroid_UpdateTimers(TankDroidVars* vars, f32 dt)
{
    Obj_StepFlashTimer(&vars->flash, &vars->recoil, dt);
}
RE_HOOK(0x004ADE82, TankDroid_UpdateTimers);

// 0x004AD7FE: formation following, with the frame turned to where the turret points (pitch, yaw). While following, the cannon is
// updated every frame, the machine gun only with a target inside 80 units (AiGroup_UpdateRange, which also gets the actor's gunTurn).
__attribute__((noinline)) void __cdecl TankDroid_UpdateFollowLeader(TankDroidVars* vars, f32 dt)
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
__attribute__((noinline)) void __cdecl TankDroid_StartLoopSfx_3b(TankDroidVars* vars)
{
    vars->treadSoundOn = 1;
    Obj_StartLoopSfxAt(&vars->treadSound, &vars->body.frame.pos, 12.0f, 0.5f, 0xf, 0x3b, 0x78, 0);
}
RE_HOOK(0x004AD535, TankDroid_StartLoopSfx_3b);

// 0x004ADE3B: starts the loop of the turning turret (turnSound), unless it runs
void __cdecl TankDroid_StartLoopSfx_4a(TankDroidVars* vars)
{
    if (vars->turnSoundOn == 0) {
        vars->turnSoundOn = 1;
        Obj_StartLoopSfxAt(&vars->turnSound, &vars->body.frame.pos, 8.0f, 0.1f, 7, 0x4a, 0x6e, 0x28);
    }
}
RE_HOOK(0x004ADE3B, TankDroid_StartLoopSfx_4a);

// 0x004AD50B / 0x004AD570: stop the two loops (turnSound, treadSound)
__attribute__((noinline)) void __cdecl TankDroid_StopLoopSfx_A(TankDroidVars* vars) { Obj_StopLoopSfxOf(&vars->turnSoundOn, &vars->turnSound); }
RE_HOOK(0x004AD50B, TankDroid_StopLoopSfx_A);
__attribute__((noinline)) void __cdecl TankDroid_StopLoopSfx_B(TankDroidVars* vars) { Obj_StopLoopSfxOf(&vars->treadSoundOn, &vars->treadSound); }
RE_HOOK(0x004AD570, TankDroid_StopLoopSfx_B);

// 0x004AD59D / 0x004AD797: AI gun callbacks, forward to TankDroid_AimGun with gun index 0 / 1
s32 __cdecl TankDroid_AimGun(GameObj* obj, s32 burst, s32 which);
s32 __cdecl TankDroid_AimGunCallback0(GameObj* a, s32 b) { return TankDroid_AimGun(a, b, 0); }
RE_HOOK(0x004AD59D, TankDroid_AimGunCallback0);
s32 __cdecl TankDroid_AimGunCallback1(GameObj* a, s32 b) { return TankDroid_AimGun(a, b, 1); }
RE_HOOK(0x004AD797, TankDroid_AimGunCallback1);

// 0x004AD304: AI reset. trackSpeed, how fast the turret turns, comes from the actor by difficulty and must be positive.
__attribute__((noinline)) void __cdecl TankDroid_OnAiReset(GameObj* obj)
{
    TankDroidVars* vars = obj->mem;
    TankDroidActor* actor = vars->actor;
    vars->state = TANK_NEW;
    vars->flash = 1.0f;
    vars->recoil = 0.0f;
    vars->trackSpeed = ByDifficulty(actor->trackSpeed);
    if (vars->trackSpeed <= 0.0f)
        Assert_Fail("tdroid->TrackingSpeed > 0.0f", "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c", 0xa3);
    Ai_InitHealth(vars->ai, &vars->actor->base.health, vars->actor);
    Ai_InitWander(vars->ai, ByDifficulty(vars->actor->cone),
                  ByDifficulty(vars->actor->range),
                  ByDifficulty(vars->actor->playerCone),
                  ByDifficulty(vars->actor->playerRange));
    Ai_SetupGun(vars->ai, actor->gunPeriod, actor->gunPause, actor->gunShots,
                actor->gunVariance, (void*)TankDroid_AimGunCallback0, 0, 10.0f, 15.0f, 0);
    Ai_SetupGun(vars->ai, actor->gunPeriod, actor->gunPause, actor->gunShots,
                actor->gunVariance, (void*)TankDroid_AimGunCallback1, 1, 10.0f, 15.0f, 0);
    Ai_SetMode(vars->ai, (s16)vars->actor->side);
}
RE_HOOK(0x004AD304, TankDroid_OnAiReset);

// 0x004AD5B4: AI gun callback (`which` 0 = cannon from locator "a", else machine gun from "b").
// The cannon shot gets a message (type 2) whose value is (10 + the actor's playerRange) / 4, capped at 50, and it restarts the
// flash timer. The machine gun first turns toward the leader when the actor allows it (gunTurn).
s32 __cdecl TankDroid_AimGun(GameObj* obj, s32 burst, s32 which)
{
    (void)burst;
    TankDroidVars* vars = obj->mem;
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
            init.type = 2;
            vars->flash = 0.0f;
            u16 shot = Ai_FireWeapon(vars->ai, 2, &gun, kCannonSpread, 1, 10.0f, delay);
            msg_SendToList(shot, 10, &init);
            Obj_PlaySfx3D(&vars->body.frame.pos, 10.0f, 0.3f, 0xd, 0x7d, 0x28);
        }
    } else {
        Model_GetLocator(vars->inst, "b", 0, &gun, NULL, 0);
        f32 rate = ByDifficulty(vars->actor->gunTurn);
        if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
            Ai_TurnToLeader(vars->ai, &gun, 10.0f, rate);
        if (AiMove_GunAimSpeed(vars->ai, &gun, 1, &delay) == 1) {
            Ai_FireWeapon(vars->ai, 2, &gun, kGunSpread, 1, 10.0f, delay);
            Obj_PlaySfx3D(&vars->body.frame.pos, 10.0f, 0.1f, 0x1d, 0x78, 0x28);
        }
    }
    return 0;
}
RE_HOOK(0x004AD5B4, TankDroid_AimGun);

// 0x004AD8FD: per-frame turning of the turret (yaw, pitch at trackSpeed, aiming from gunHeight) toward the leader / back to
// straight (see Atst_UpdateMove). The formation branch also limits the pitch to -10..35 degrees.
__attribute__((noinline)) void __cdecl TankDroid_UpdateMove(TankDroidVars* vars, f32 dt)
{
    Obj_SteerBody(vars, vars->ai, dt, &vars->yaw, &vars->pitch, &vars->trackSpeed, &vars->gunHeight, -10.0f, 35.0f, false, 0.0f, (ObjVarsFn)TankDroid_StartLoopSfx_4a,
                  (ObjVarsFn)TankDroid_StopLoopSfx_A, TankDroid_SignedAngleXZ, TankDroid_SignedAnglePitch);
}
RE_HOOK(0x004AD8FD, TankDroid_UpdateMove);

static const char kTankFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c";

// 0x004AC490: tank droid (model "tankdroid"; "toptrns" turns with the yaw, "barreltr" with the pitch and slides back by
// `recoil` after a shot). Always returns 1.
s32 __cdecl TankDroid_Handler(GameObj* obj, s16 msg, void* data)
{
    TankDroidVars* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        TankDroidActor* a = data;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(TDROID_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kTankFile, 0x242);
        vars->actor = a;
        vars->inst = Model_CreateInst("tankdroid");
        if (vars->inst == NULL)
            Assert_Fail("tdroid->inst != NULL", kTankFile, 0x248);
        vars->inst->lodDist = (f32*)RE_ADDR(0x005FF4A0);
        vars->body.frame.pos.x = a->base.hdr.pos.x;
        vars->body.frame.pos.y = a->base.hdr.pos.y;
        vars->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&vars->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        vars->body.vel.z = 0.0f;
        vars->body.vel.y = 0.0f;
        vars->body.vel.x = 0.0f;
        ModelDef* def = vars->inst->def;
        f32 inv = 1.0f / def->radius;
        vars->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &vars->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, vars->body.frame.pos.x, vars->body.frame.pos.y, vars->body.frame.pos.z);
        obj->frame = &vars->body.frame;
        obj->inst = vars->inst;
        vars->objNode = List_Insert(g_ObjLists[0xe], obj);
        s32 cls = a->side;
        vars->targetNode = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
        vars->gunHeight = vars->scale / 0.075f * -0.54f;
        vars->turret = Model_FindNode(vars->inst, "toptrns", &vars->turretInfo);
        if (vars->turret == NULL)
            Assert_Fail("tdroid->tnode_Guns != NULL", kTankFile, 0x265);
        vars->barrel = Model_FindNode(vars->inst, "barreltr", &vars->barrelInfo);
        if (vars->barrel == NULL)
            Assert_Fail("tdroid->tnode_Barrels != NULL", kTankFile, 0x267);
        vars->sideNode = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (a->inRadarList != 0)
            vars->radarNode = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            vars->radarNode = 0xffff;
        vars->radius = def->sphereScale * vars->scale;
        vars->yaw = 0.0f;
        vars->pitch = 0.0f;
        vars->farTicks = 0;
        vars->turnSoundOn = 0;
        vars->treadSoundOn = 0;
        AiSys_Create(&vars->ai, 0, obj, (void*)TankDroid_OnAiReset, NULL);
        const char* pathName = (const char*)a + a->path.name;
        if (pathName[0] != '-') {
            u8* spline = Actor_Find(pathName);
            if (spline == NULL)
                Assert_Fail("Spline != NULL", kTankFile, 0x283);
            AiMove_StartPathA(vars->ai, spline, ByDifficulty(a->path.speed), 0, 0, 0, 0);
            AiMove_SetFlags(vars->ai, MOVEF_NOTE_SPEED | MOVEF_NOTE_WAITED | MOVEF_GROUND, 0);
            TankDroid_StartLoopSfx_3b(vars);
        }
        break;
    }
    case MSG_DESTROY: {
        TankDroidActor* a = vars->actor;
        TankDroid_StopLoopSfx_A(vars);
        TankDroid_StopLoopSfx_B(vars);
        Ai_OnDestroyed(vars->ai, Ai_GetHealth(vars->ai) <= 0, a, 0,
                       &a->base.destroyed.counter);
        AiSys_Destroy(&vars->ai);
        Model_FreeInst(vars->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        TankDroid_UpdateTimers(vars, dt * 4.0f);
        switch (vars->state) {
        case TANK_NEW:
            vars->state = TANK_MOVING;
            // fall through
        case TANK_MOVING:
            L3d_CheckZone(&vars->body, dt, vars->actor->base.zones);
            AiMove_Update(vars->ai, dt);
            TankDroid_SelectTarget(vars, dt);
            TankDroid_UpdateMove(vars, dt);
            TankDroid_UpdateFollowLeader(vars, dt);
            break;
        case TANK_DYING: {
            if (1) {   // always true in the original (a disabled #if)
                s32 count = crt_rand() % 2 + 3;
                for (s32 i = 0; i < count; i++) {
                    HalVec3 p, v;
                    Sfx_RandomConeDir(&p, &v, vars->radius / 2.0f, 0x5a, 0, 0);
                    p.x = p.x + vars->body.frame.pos.x;
                    p.y = p.y + vars->body.frame.pos.y;
                    p.z = p.z + vars->body.frame.pos.z;
                    Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                    f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                    f32 life = ((f32)(crt_fabs(Obj_RandSigned(91.42857360839844f)) + 0.6000000238418579));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 27.0));
                    Sfx_SpawnDebris(&p, &v, spin, life, scale);
                }
            }
            Sfx_SpawnSmokeEmitter(&vars->body.frame.pos, -1, 1.0f, 0.7f, 1.2f, 0.5f);
            Shadow_CreateObject(&vars->body.frame, 8.0f * vars->scale, 10.0f * vars->scale, 0xc);
            Explosion_Spawn(&vars->body.frame.pos, vars->radius * 5.0f);
            Shockwave_Spawn(&vars->body.frame.pos);
            TankDroid_PlaySfx_21(&vars->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (L3d_IsNearViewer(&vars->body.frame.pos) != 0) {
            vars->farTicks = 0;
        } else {
            vars->farTicks = (u8)vars->farTicks + g_FrameTicks;
            if (vars->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(vars->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        // turret yaw
        ModelNode* node = vars->turret;
        const void* info = vars->turretInfo;
        HalMatrix* nm = &node->local;
        Obj_NodeMatrixBegin(nm, info);
        hal_MtxRotateY(nm, vars->yaw);
        Obj_NodeMatrixEnd(nm, info);
        // barrel: recoil along -Z (hit flash amplitude), then pitch
        node = vars->barrel;
        info = vars->barrelInfo;
        nm = &node->local;
        Obj_NodeMatrixBegin(nm, info);
        hal_MtxAddTranslation(nm, 0.0f, 0.0f, -vars->recoil * 1.2f);
        hal_MtxRotateX(nm, vars->pitch);
        Obj_NodeMatrixEnd(nm, info);
        if (vars->turnSoundOn != 0)
            snd3d_SetEmitter(&vars->turnSound, &vars->body.frame.pos, &vars->body.vel, 0x64);
        Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame,
                       vars->scale);
        Model_Draw(args->view, vars->inst, &vars->body.frame, vars->radius);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = vars->ai;
        if (Ai_GetHealth(ai) > 0) {
            TankDroidActor* a = vars->actor;
            Sfx_SpawnImpactByType((u8*)hit);
            TankDroid_PlaySfx_2a(&vars->body.frame.pos);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                vars->state = TANK_DYING;
                Node_Remove(vars->objNode, obj);
                Node_Remove(vars->targetNode, obj);
                Node_Remove(vars->sideNode, obj);
                if (vars->radarNode != 0xffff)
                    Node_Remove(vars->radarNode, obj);
                List_Insert(g_ObjLists[10], obj);
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                TankDroid_StopLoopSfx_A(vars);
                TankDroid_StopLoopSfx_B(vars);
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
        ActorNote* note = data;
        AiRec* ai = vars->ai;
        switch (note->kind) {
        case NOTE_PATH_WAIT:
            AiMove_SetPathParams(ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
            break;
        case NOTE_SIDE:
            if (Ai_GetHealth(ai) > 0) {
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
