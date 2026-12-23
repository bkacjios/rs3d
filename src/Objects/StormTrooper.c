// Object type Trooper (original src/Objects/StormTrooper.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Ground.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x004ABCC2: one-shot positional sound 0x4e
__attribute__((noinline)) void __cdecl Trooper_PlaySfx_4e(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x4e, 0x78, 0x3C);
}
RE_HOOK(0x004ABCC2, Trooper_PlaySfx_4e);

// 0x004ABCEA: one-shot positional sound 0xc
__attribute__((noinline)) void __cdecl Trooper_PlaySfx_c(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0xc, 0x78, 0x3C);
}
RE_HOOK(0x004ABCEA, Trooper_PlaySfx_c);

// 0x004AC2E3: signed XZ angle
f32 __cdecl Trooper_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004AC2E3, Trooper_SignedAngleXZ);

// 0x004AC388: signed pitch angle
f32 __cdecl Trooper_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004AC388, Trooper_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004ABDD2: target selection (the actor's targetMode, second mode 6 = unchanged); finding one sets the state to TROOPER_WALKING
__attribute__((noinline)) void __cdecl Trooper_SelectTarget(TrooperVars* vars, f32 dt)
{
    TrooperActor* actor = vars->actor;
    if (Ai_SelectTarget(vars->ai, actor->targetMode, AITARGET_NONE, dt) != 0)
        vars->state = TROOPER_WALKING;
}
RE_HOOK(0x004ABDD2, Trooper_SelectTarget);

// 0x004ABE94: formation following (pitch, yaw). When the group code reports a follow the
// state is set to TROOPER_STOPPING. The original also has a never taken else branch calling Trooper_UpdateFollowGun
// (0x4ABE16): the condition is the constant 1 (macro leftover).
void __cdecl Trooper_UpdateFollowGun(TrooperVars* vars, f32 dt);
__attribute__((noinline)) void __cdecl Trooper_UpdateFollowLeader(TrooperVars* vars, f32 dt)
{
    if (AiGroup_Leave(vars->ai) == 1) {
        ObjBody saved = vars->body;
        Obj_TiltFrameForFollow(&vars->body.frame, &saved.frame, vars->pitch, vars->yaw);
        if (AiGroup_UpdateFollow(vars->ai) == 1) {
            if (1)
                vars->state = TROOPER_STOPPING;
            else
                Trooper_UpdateFollowGun(vars, dt);
        }
        vars->body = saved;
    }
}
RE_HOOK(0x004ABE94, Trooper_UpdateFollowLeader);

// 0x004AAA7E: sends message 0xc (reset) to every object in OBJLIST_SOUND_BOXES (not the troopers)
void __cdecl Trooper_RespawnAll() { msg_SendToList(g_ObjListIds[OBJLIST_SOUND_BOXES], MSG_RESET, NULL); }
RE_HOOK(0x004AAA7E, Trooper_RespawnAll);

static const char kTrooperFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\StormTrooper.c";

// 0x004ABD12: AI gun callback. The shot leaves from the object frame lowered by 2.4 * scale, after turning toward
// the leader (45 degrees per second).
s32 __cdecl Trooper_GunCallback(GameObj* obj)
{
    static const f32 kSpread[3] = {0.5f, 0.5f, 0.5f};
    TrooperVars* vars = obj->data;
    u8 frameBuf[0x30];   // the original copies 12 dwords of the object body
    memcpy(frameBuf, vars, sizeof frameBuf);
    ObjFrame* gun = ((ObjFrame*)(frameBuf));
    gun->pos.y = gun->pos.y - 2.4f * vars->scale;
    Ai_TurnToLeader(vars->ai, gun, 10.0f, 45.0f);
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, gun, 0, &delay) == 1) {
        Ai_FireWeapon(vars->ai, SHOT_LASER_TROOPER, gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(&vars->body.frame.pos, 12.0f, 0.8f, 0x1d, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004ABD12, Trooper_GunCallback);

// 0x004ABB89: AI reset. MoveSpeed comes from the actor's path; the single gun is only set up for a TROOPER_STORM.
void __cdecl Trooper_OnAiReset(GameObj* obj)
{
    TrooperVars* trooper = obj->data;
    trooper->state = TROOPER_NEW;
    trooper->MoveSpeed = trooper->actor->path.SplineSpeed;
    if (trooper->MoveSpeed <= 0.0f)
        Assert_Fail("trooper->MoveSpeed > 0.0f", kTrooperFile, 0x9a);
    trooper->trackSpeed = 10.0f;
    Ai_InitHealth(trooper->ai, &trooper->actor->base.health, trooper->actor);
    Ai_SetMode(trooper->ai, (s16)trooper->actor->side);
    if (trooper->kind == TROOPER_STORM) {
        TrooperActor* a = trooper->actor;
        Ai_InitWander(trooper->ai, ByDifficulty(a->cone), ByDifficulty(a->range),
                      ByDifficulty(a->playerCone), ByDifficulty(a->playerRange));
        Ai_SetupGun(trooper->ai, 0x3f800000, 0, 0x3f800000, 0, (void*)Trooper_GunCallback, 0,
                    10.0f, 15.0f, 0);
    }
}
RE_HOOK(0x004ABB89, Trooper_OnAiReset);

// 0x004ABF58: turning like the walkers, without sounds, drop or clamps (yaw, pitch, trackSpeed)
__attribute__((noinline)) void __cdecl Trooper_UpdateMove(TrooperVars* vars, f32 dt)
{
    Obj_SteerBody(vars, vars->ai, dt, &vars->yaw, &vars->pitch, &vars->trackSpeed, NULL, -1e30f, 1e30f, false, 0.0f, NULL, NULL, Trooper_SignedAngleXZ,
                  Trooper_SignedAnglePitch);
}
RE_HOOK(0x004ABF58, Trooper_UpdateMove);

// 0x004AC3EB: swaps in the running ("gt_strun") or stand-and-shoot ("gt_stsht", arg 0) model
__attribute__((noinline)) void __cdecl Trooper_SwapModel(TrooperVars* trooper, s32 arg2)
{
    Model_FreeInst(trooper->inst);
    const char* name = arg2 == 0 ? "gt_stsht" : "gt_strun";
    trooper->inst = Model_CreateInst(name);
    if (trooper->inst == NULL)
        Assert_Fail("trooper->inst", kTrooperFile, 0x1ab);
    Obj_Get(trooper->ai->MyID)->inst = trooper->inst;
    Frame_ToMatrix(&trooper->inst->nodes[0].local, &trooper->body.frame, trooper->scale);
}
RE_HOOK(0x004AC3EB, Trooper_SwapModel);

// 0x004ABE16: the trooper keeps its gun armed while the leader's target is in the player's range: (re)arms gun 0 with
// the fixed timings (1.0, 0, 1.0, 0) and fires through Trooper_GunCallback.
__attribute__((noinline)) void __cdecl Trooper_UpdateFollowGun(TrooperVars* vars, f32 dt)
{
    if (Ai_HasTarget(vars->ai) == 1 && Ai_TargetInPlayerRange(vars->ai) == 1) {
        Ai_SetupGun(vars->ai, 0x3f800000, 0, 0x3f800000, 0, (void*)Trooper_GunCallback, 0, 10.0f,
                    15.0f, 0);
        Ai_UpdateGun(vars->ai, dt, 0, 0);
    }
}
RE_HOOK(0x004ABE16, Trooper_UpdateFollowGun);

// Texture animation bindings of the original (src/main/tex_anim.c prototypes: cdecl, 16-bit index).
RE_FUNC(0x0048C4B3, void, __cdecl, TexAnim_SetSpeed_, (u16 idx, f32 fps));
RE_FUNC(0x0048C4F0, u32, __cdecl, TexAnim_GetFrame_, (u16 idx));
// Texture animation ids (u16 array): [0] / [1] stormtrooper run and shoot sheets, [2] rebel pilot, [4] civilian, [6] imperial worker.

// 0x004AAAA0: stormtrooper and other infantry. The kind comes from the actor type: 0x3b TROOPER_STORM, 0x3c TROOPER_REBEL,
// 0x50 TROOPER_WORKER, others TROOPER_CIVILIAN. TROOPER_STOPPING plays the animation at 0x7041b0, TROOPER_SHOOTING the one
// at 0x7041b2. Always returns 1.
// Messages: 1 / 8 create (8: clone, `data` = SpawnAltParams), 2 destroy, 3 update, 4 draw, 5 hit, 7 forward hit, 9 AI
// commands (1 path params, 8 side change, 9 remove at once).
s32 __cdecl Trooper_Handler(GameObj* obj, s16 msg, void* data)
{
    TrooperVars* trooper = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        TrooperActor* a = data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        const char* modelName;
        obj->flags |= OBJF_NO_TARGET;
        const f32 animRate = 12.0f;
        if ((obj->flags & OBJF_CLONE) == 0) {
            trooper->actor = a;
            trooper->body.frame.pos.x = a->base.hdr.pos.x;
            trooper->body.frame.pos.y = a->base.hdr.pos.y;
            trooper->body.frame.pos.z = a->base.hdr.pos.z;
            pathName = (const char*)a + a->path.name;
        } else {
            a = alt->l3dCloneParam;
            trooper->actor = a;
            u8 where = ((u8*)alt->AppearObj)[2];
            if (where == 3 || (where > 5 && where <= 7)) {  // point (3) or roam area (6, 7): start at its position
                trooper->body.frame.pos = *alt->appearPos;
                pathName = alt->name;
            } else {
                trooper->body.frame.pos.x = 0.0f;
                trooper->body.frame.pos.y = 0.0f;
                trooper->body.frame.pos.z = 0.0f;
                pathName = "-";
            }
        }
        switch (a->base.hdr.BaseType) {
        case ACTORTYPE_STORMTROOPER:
            modelName = "gt_strun";
            trooper->kind = TROOPER_STORM;
            TexAnim_SetSpeed_(g_TrooperAnimIds[0], animRate * a->path.SplineSpeed);
            TexAnim_SetSpeed_(g_TrooperAnimIds[1], animRate * a->path.SplineSpeed);
            break;
        case ACTORTYPE_REBEL_PILOT:
            modelName = "gt_rprun";
            trooper->kind = TROOPER_REBEL;
            TexAnim_SetSpeed_(g_TrooperAnimIds[2], animRate * a->path.SplineSpeed);
            break;
        case ACTORTYPE_BLACK_TROOPER:
            modelName = "gt_iburun";
            trooper->kind = TROOPER_WORKER;
            TexAnim_SetSpeed_(g_TrooperAnimIds[6], animRate * a->path.SplineSpeed);
            break;
        default:
            modelName = "gt_civrun";
            trooper->kind = TROOPER_CIVILIAN;
            TexAnim_SetSpeed_(g_TrooperAnimIds[4], animRate * a->path.SplineSpeed);
            break;
        }
        trooper->inst = Model_CreateInst(modelName);
        if (trooper->inst == NULL)
            Assert_Fail("trooper->inst != NULL", kTrooperFile, 0x211);
        Frame_SetRotation(&trooper->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        trooper->body.vel.z = 0.0f;
        trooper->body.vel.y = 0.0f;
        trooper->body.vel.x = 0.0f;
        ModelDef* def = trooper->inst->def;
        f32 inv = 1.0f / def->radius;
        trooper->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &trooper->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, trooper->body.frame.pos.x, trooper->body.frame.pos.y, trooper->body.frame.pos.z);
        obj->frame = &trooper->body.frame;
        obj->inst = trooper->inst;
        trooper->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        s32 cls = a->side;
        trooper->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(cls)], obj);
        trooper->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(cls)], obj);
        if (a->inRadarList != 0)
            trooper->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
        else
            trooper->radarNode = NODE_NIL;
        List_Insert(g_ObjListIds[OBJLIST_TROOPERS], obj);               // (the node id is not kept)
        trooper->radius = def->sphereScale * trooper->scale;
        trooper->yaw = 0.0f;
        trooper->pitch = 0.0f;
        trooper->animFrame = 0;
        trooper->farTicks = 0;
        trooper->dustTimer = 0.0f;
        AiSys_Create(&trooper->ai, 0, obj, (void*)Trooper_OnAiReset, (u16)msg != MSG_CREATE ? (u8*)data : NULL);
        if (pathName[0] != '-') {
            AreaActor* LinkObj = Actor_Find(pathName);
            if (LinkObj == NULL)
                Assert_Fail("LinkObj != NULL", kTrooperFile, 0x242);
            switch (LinkObj->shape) {
            case ACTORCAT_PATH:                           // follows a path
                AiMove_StartPathA(trooper->ai, LinkObj, trooper->MoveSpeed, a->path.start,
                                  a->path.liftDist, a->path.liftRoll, 0);
                AiMove_SetFlags(trooper->ai, MOVEF_GROUND, 0);
                break;
            case L3D_CAT_TYPE_SPHERE:                     // roams a circle
                AiMove_StartRoam(trooper->ai, LinkObj, trooper->MoveSpeed, 5.0f);
                AiMove_SetRoam(trooper->ai, 4.0f, 3.0f, 22.5f, 180.0f, 1.0f);
                if (obj->flags & OBJF_CLONE) {                  // clones start at a random spot inside the circle
                    f32 radius = LinkObj->radius;
                    trooper->body.frame.pos.x = Obj_RandRange(&LinkObj->radius) + LinkObj->pos.x;
                    trooper->body.frame.pos.y = LinkObj->pos.y;
                    trooper->body.frame.pos.z = Obj_RandRange(&LinkObj->radius) + LinkObj->pos.z;
                    HalVec3 off;
                    // volatile: the original reloads the rounded f32 (GCC would keep the unrounded x87 sum)
                    off.x = Rounded(trooper->body.frame.pos.x) - LinkObj->pos.x;
                    off.y = trooper->body.frame.pos.y - LinkObj->pos.y;
                    off.z = Rounded(trooper->body.frame.pos.z) - LinkObj->pos.z;
                    volatile f32 len = hal_VecLength(&off);
                    if (len > radius) {
                        trooper->body.frame.pos.x = radius / len * *(volatile f32*)&off.x + LinkObj->pos.x;
                        trooper->body.frame.pos.z = radius / len * *(volatile f32*)&off.z + LinkObj->pos.z;
                    }
                    trooper->body.frame.pos.y = World_GetHeight(trooper->body.frame.pos.x, trooper->body.frame.pos.z, g_HeightCache, NULL);
                    trooper->body.frame.fwd.x = Obj_RandSigned(64.0f);
                    trooper->body.frame.fwd.y = 0.0f;
                    trooper->body.frame.fwd.z = Obj_RandSigned(64.0f);
                    hal_VecNormalize(&trooper->body.frame.fwd);
                }
                break;
            case L3D_CAT_TYPE_BOX:                        // roams a box
                AiMove_StartRoamBox(trooper->ai, LinkObj, trooper->MoveSpeed, 5.0f);
                AiMove_SetRoamBox(trooper->ai, 4.0f, 3.0f, 22.5f, 180.0f, 1.0f);
                if (obj->flags & OBJF_CLONE) {                  // clones start at a random spot inside the box (always on the +x / +z side)
                    trooper->body.frame.pos.x = ((f32)(crt_fabs(Obj_RandRange(&LinkObj->size.x)) + (double)LinkObj->pos.x));
                    trooper->body.frame.pos.z = ((f32)(crt_fabs(Obj_RandRange(&LinkObj->size.z)) + (double)LinkObj->pos.z));
                    trooper->body.frame.pos.y = World_GetHeight(trooper->body.frame.pos.x, trooper->body.frame.pos.z, g_HeightCache, NULL);
                    trooper->body.frame.fwd.x = Obj_RandSigned(64.0f);
                    trooper->body.frame.fwd.y = 0.0f;
                    trooper->body.frame.fwd.z = Obj_RandSigned(64.0f);
                    hal_VecNormalize(&trooper->body.frame.fwd);
                }
                break;
            default:
                Assert_Fail("0", kTrooperFile, 0x284);
                break;
            }
            AiMove_SetFlags(trooper->ai, MOVEF_GROUND, 0);
        }
        trooper->shadow = Shadow_Create(1.0f * trooper->scale, 1.0f * trooper->scale, SHADOW_BLOB);
        trooper->shadow->fadeHeight = 1.0f;
        trooper->shadow->heightShift = 0.0f;
        trooper->shadow->maxAlpha = 0.8f;
        break;
    }
    case MSG_DESTROY: {
        TrooperActor* a = trooper->actor;
        if (trooper->shadow != NULL)
            gsys_free(trooper->shadow);
        Ai_OnDestroyed(trooper->ai, Ai_GetHealth(trooper->ai) <= 0, a, 0,
                       &a->base.destroyed.counter);
        AiSys_Destroy(&trooper->ai);
        Model_FreeInst(trooper->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        switch (trooper->state) {
        case TROOPER_NEW:
            trooper->state = TROOPER_WALKING;
            // fall through
        case TROOPER_WALKING:
            trooper->animFrame = TexAnim_GetFrame_(((u16*)g_TrooperAnimIds)[trooper->kind * 2]);
            L3d_CheckZone(&trooper->body, dt, trooper->actor->base.zones);
            AiMove_Update(trooper->ai, dt);
            // Only the stormtroopers aim and steer; the other kinds just follow their path. The original has a
            // timed alternative (once per second through dustTimer) guarded by the constant 1: dead.
            if (trooper->kind == TROOPER_STORM) {
                if (1) {
                    if (trooper->animFrame > 1) {
                        Trooper_SelectTarget(trooper, dt);
                        Trooper_UpdateMove(trooper, dt);
                        Trooper_UpdateFollowLeader(trooper, dt);
                    }
                } else {
                    trooper->dustTimer = trooper->dustTimer + dt;
                    if (!(trooper->dustTimer < 1.0f)) {
                        trooper->dustTimer = trooper->dustTimer - 1.0f;
                        Trooper_SelectTarget(trooper, dt);
                        Trooper_UpdateMove(trooper, dt);
                        Trooper_UpdateFollowLeader(trooper, dt);
                    }
                }
            }
            break;
        case TROOPER_STOPPING:    // stopping to shoot: wait for the first frame of the animation
            trooper->animFrame = TexAnim_GetFrame_(g_TrooperAnimIds[0]);
            if (trooper->animFrame == 0) {
                Trooper_SwapModel(trooper, 0);
                trooper->state = TROOPER_SHOOTING;
                trooper->hasShot = 0;
            } else {
                L3d_CheckZone(&trooper->body, dt, trooper->actor->base.zones);
                AiMove_Update(trooper->ai, dt);
            }
            break;
        case TROOPER_SHOOTING:    // shooting: fires on frame 4, back to running on frame 0
            trooper->animFrame = TexAnim_GetFrame_(g_TrooperAnimIds[1]);
            if (trooper->animFrame == 0 && trooper->hasShot == 1) {
                Trooper_SwapModel(trooper, 1);
                trooper->state = TROOPER_WALKING;
            } else if (trooper->animFrame == 4) {
                Trooper_UpdateFollowGun(trooper, dt);
                trooper->hasShot = 1;
            }
            break;
        case TROOPER_DYING:
            Explosion_Spawn(&trooper->body.frame.pos, trooper->radius * 3.0f);
            Trooper_PlaySfx_4e(&trooper->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (trooper->actor->removeWhenFar == 0 || L3d_IsNearViewer(&trooper->body.frame.pos) != 0) {
            trooper->farTicks = 0;
        } else {
            trooper->farTicks = (u8)trooper->farTicks + g_FrameTicks;
            if (trooper->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(trooper->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        Frame_ToMatrix(&trooper->inst->nodes[0].local, &trooper->body.frame, trooper->scale);
        Model_Draw(args->view, trooper->inst, &trooper->body.frame, trooper->radius);
        if (trooper->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &trooper->body.frame, trooper->shadow);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = trooper->ai;
        if (Ai_GetHealth(ai) > 0) {
            TrooperActor* a = trooper->actor;
            Trooper_PlaySfx_c(&trooper->body.frame.pos);
            if (Ai_GetMode(ai) == SIDE_ENEMY && g_InFrontend == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                trooper->state = TROOPER_DYING;
                Node_Remove(trooper->objNode, obj);
                Node_Remove(trooper->targetNode, obj);
                Node_Remove(trooper->sideNode, obj);
                if (trooper->radarNode != NODE_NIL)
                    Node_Remove(trooper->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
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
        AiRec* ai = trooper->ai;
        switch (note->kind) {
        case NOTE_PATH_WAIT:
            AiMove_SetPathParams(ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
            break;
        case NOTE_SIDE:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = note->side;
                Node_Remove(trooper->targetNode, obj);
                trooper->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(trooper->sideNode, obj);
                trooper->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(side)], obj);
                if (trooper->radarNode != NODE_NIL) {
                    Node_Remove(trooper->radarNode, obj);
                    if (trooper->actor->inRadarList != 0)
                        trooper->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
                }
                Ai_SetMode(ai, (s16)side);
            }
            break;
        case NOTE_STOMP: {                                         // removed by the script: effects and delete at once
            TrooperActor* a = trooper->actor;
            Trooper_PlaySfx_4e(&trooper->body.frame.pos);
            Actor_ApplyEvent(&a->base.destroyed);
            Shadow_CreateObject(&trooper->body.frame, 1.0f * trooper->scale, 1.0f * trooper->scale, SHADOW_BURN);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        break;
    }
    default: break;
    }
    return 1;
}
RE_HOOK(0x004AAAA0, Trooper_Handler);
