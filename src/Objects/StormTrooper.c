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
    if (Ai_SelectTarget(vars->ai, actor->targetMode, 6, dt) != 0)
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

// 0x004AAA7E: sends message 0xc (reset) to every object in list 30 (the troopers)
void __cdecl Trooper_RespawnAll() { msg_SendToList(g_ObjLists[30], 0xc, NULL); }
RE_HOOK(0x004AAA7E, Trooper_RespawnAll);

static const char kTrooperFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\StormTrooper.c";

// 0x004ABD12: AI gun callback. The shot leaves from the object frame lowered by 2.4 * scale, after turning toward
// the leader (45 degrees per second).
s32 __cdecl Trooper_GunCallback(GameObj* obj)
{
    static const f32 kSpread[3] = {0.5f, 0.5f, 0.5f};
    TrooperVars* vars = obj->mem;
    u8 frameBuf[0x30];   // the original copies 12 dwords of the object body
    memcpy(frameBuf, vars, sizeof frameBuf);
    ObjFrame* gun = ((ObjFrame*)(frameBuf));
    gun->pos.y = gun->pos.y - 2.4f * vars->scale;
    Ai_TurnToLeader(vars->ai, gun, 10.0f, 45.0f);
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, gun, 0, &delay) == 1) {
        Ai_FireWeapon(vars->ai, 6, gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(&vars->body.frame.pos, 12.0f, 0.8f, 0x1d, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004ABD12, Trooper_GunCallback);

// 0x004ABB89: AI reset. moveSpeed comes from the actor's path; the single gun is only set up for a TROOPER_STORM.
void __cdecl Trooper_OnAiReset(GameObj* obj)
{
    TrooperVars* vars = obj->mem;
    vars->state = TROOPER_NEW;
    vars->moveSpeed = vars->actor->path.speed;
    if (vars->moveSpeed <= 0.0f)
        Assert_Fail("trooper->MoveSpeed > 0.0f", kTrooperFile, 0x9a);
    vars->trackSpeed = 10.0f;
    Ai_InitHealth(vars->ai, &vars->actor->base.health, vars->actor);
    Ai_SetMode(vars->ai, (s16)vars->actor->side);
    if (vars->kind == TROOPER_STORM) {
        TrooperActor* a = vars->actor;
        Ai_InitWander(vars->ai, ByDifficulty(a->cone), ByDifficulty(a->range),
                      ByDifficulty(a->playerCone), ByDifficulty(a->playerRange));
        Ai_SetupGun(vars->ai, 0x3f800000, 0, 0x3f800000, 0, (void*)Trooper_GunCallback, 0,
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
__attribute__((noinline)) void __cdecl Trooper_SwapModel(TrooperVars* vars, s32 arg2)
{
    Model_FreeInst(vars->inst);
    const char* name = arg2 == 0 ? "gt_stsht" : "gt_strun";
    vars->inst = Model_CreateInst(name);
    if (vars->inst == NULL)
        Assert_Fail("trooper->inst", kTrooperFile, 0x1ab);
    Obj_Get(vars->ai->objId)->inst = vars->inst;
    Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame, vars->scale);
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
#define g_TrooperAnimIds RE_ARRAY(0x007041B0, u16)

// 0x004AAAA0: stormtrooper and other infantry. The kind comes from the actor type: 0x3b TROOPER_STORM, 0x3c TROOPER_REBEL,
// 0x50 TROOPER_WORKER, others TROOPER_CIVILIAN. TROOPER_STOPPING plays the animation at 0x7041b0, TROOPER_SHOOTING the one
// at 0x7041b2. Always returns 1.
// Messages: 1 / 8 create (8: clone, `data` = SpawnAltParams), 2 destroy, 3 update, 4 draw, 5 hit, 7 forward hit, 9 AI
// commands (1 path params, 8 side change, 9 remove at once).
s32 __cdecl Trooper_Handler(GameObj* obj, s16 msg, void* data)
{
    TrooperVars* vars = obj->mem;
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
            vars->actor = a;
            vars->body.frame.pos.x = a->base.hdr.pos.x;
            vars->body.frame.pos.y = a->base.hdr.pos.y;
            vars->body.frame.pos.z = a->base.hdr.pos.z;
            pathName = (const char*)a + a->path.name;
        } else {
            a = alt->clone;
            vars->actor = a;
            u8 where = ((u8*)alt->appearObj)[2];
            if (where == 3 || (where > 5 && where <= 7)) {  // point (3) or roam area (6, 7): start at its position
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
        case 0x3b:
            modelName = "gt_strun";
            vars->kind = TROOPER_STORM;
            TexAnim_SetSpeed_(g_TrooperAnimIds[0], animRate * a->path.speed);
            TexAnim_SetSpeed_(g_TrooperAnimIds[1], animRate * a->path.speed);
            break;
        case 0x3c:
            modelName = "gt_rprun";
            vars->kind = TROOPER_REBEL;
            TexAnim_SetSpeed_(g_TrooperAnimIds[2], animRate * a->path.speed);
            break;
        case 0x50:
            modelName = "gt_iburun";
            vars->kind = TROOPER_WORKER;
            TexAnim_SetSpeed_(g_TrooperAnimIds[6], animRate * a->path.speed);
            break;
        default:
            modelName = "gt_civrun";
            vars->kind = TROOPER_CIVILIAN;
            TexAnim_SetSpeed_(g_TrooperAnimIds[4], animRate * a->path.speed);
            break;
        }
        vars->inst = Model_CreateInst(modelName);
        if (vars->inst == NULL)
            Assert_Fail("trooper->inst != NULL", kTrooperFile, 0x211);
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
        vars->objNode = List_Insert(g_ObjLists[14], obj);
        s32 cls = a->side;
        vars->targetNode = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
        vars->sideNode = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (a->inRadarList != 0)
            vars->radarNode = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            vars->radarNode = 0xffff;
        List_Insert(g_ObjLists[0x11], obj);               // (the node id is not kept)
        vars->radius = def->sphereScale * vars->scale;
        vars->yaw = 0.0f;
        vars->pitch = 0.0f;
        vars->animFrame = 0;
        vars->farTicks = 0;
        vars->dustTimer = 0.0f;
        AiSys_Create(&vars->ai, 0, obj, (void*)Trooper_OnAiReset, (u16)msg != 1 ? (u8*)data : NULL);
        if (pathName[0] != '-') {
            AreaActor* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("LinkObj != NULL", kTrooperFile, 0x242);
            switch (link->shape) {
            case 3:                                       // follows a path
                AiMove_StartPathA(vars->ai, link, vars->moveSpeed, a->path.start,
                                  a->path.liftDist, a->path.liftRoll, 0);
                AiMove_SetFlags(vars->ai, MOVEF_GROUND, 0);
                break;
            case 7:                                       // roams a circle
                AiMove_StartRoam(vars->ai, link, vars->moveSpeed, 5.0f);
                AiMove_SetRoam(vars->ai, 4.0f, 3.0f, 22.5f, 180.0f, 1.0f);
                if (obj->flags & OBJF_CLONE) {                  // clones start at a random spot inside the circle
                    f32 radius = link->radius;
                    vars->body.frame.pos.x = Obj_RandRange(&link->radius) + link->pos.x;
                    vars->body.frame.pos.y = link->pos.y;
                    vars->body.frame.pos.z = Obj_RandRange(&link->radius) + link->pos.z;
                    HalVec3 off;
                    // volatile: the original reloads the rounded f32 (GCC would keep the unrounded x87 sum)
                    off.x = Rounded(vars->body.frame.pos.x) - link->pos.x;
                    off.y = vars->body.frame.pos.y - link->pos.y;
                    off.z = Rounded(vars->body.frame.pos.z) - link->pos.z;
                    volatile f32 len = hal_VecLength(&off);
                    if (len > radius) {
                        vars->body.frame.pos.x = radius / len * *(volatile f32*)&off.x + link->pos.x;
                        vars->body.frame.pos.z = radius / len * *(volatile f32*)&off.z + link->pos.z;
                    }
                    vars->body.frame.pos.y = World_GetHeight(vars->body.frame.pos.x, vars->body.frame.pos.z, g_HeightCache, NULL);
                    vars->body.frame.fwd.x = Obj_RandSigned(64.0f);
                    vars->body.frame.fwd.y = 0.0f;
                    vars->body.frame.fwd.z = Obj_RandSigned(64.0f);
                    hal_VecNormalize(&vars->body.frame.fwd);
                }
                break;
            case 6:                                       // roams a box
                AiMove_StartRoamBox(vars->ai, link, vars->moveSpeed, 5.0f);
                AiMove_SetRoamBox(vars->ai, 4.0f, 3.0f, 22.5f, 180.0f, 1.0f);
                if (obj->flags & OBJF_CLONE) {                  // clones start at a random spot inside the box (always on the +x / +z side)
                    vars->body.frame.pos.x = ((f32)(crt_fabs(Obj_RandRange(&link->size.x)) + (double)link->pos.x));
                    vars->body.frame.pos.z = ((f32)(crt_fabs(Obj_RandRange(&link->size.z)) + (double)link->pos.z));
                    vars->body.frame.pos.y = World_GetHeight(vars->body.frame.pos.x, vars->body.frame.pos.z, g_HeightCache, NULL);
                    vars->body.frame.fwd.x = Obj_RandSigned(64.0f);
                    vars->body.frame.fwd.y = 0.0f;
                    vars->body.frame.fwd.z = Obj_RandSigned(64.0f);
                    hal_VecNormalize(&vars->body.frame.fwd);
                }
                break;
            default:
                Assert_Fail("0", kTrooperFile, 0x284);
                break;
            }
            AiMove_SetFlags(vars->ai, MOVEF_GROUND, 0);
        }
        vars->shadow = Shadow_Create(1.0f * vars->scale, 1.0f * vars->scale, 10);
        vars->shadow->fadeHeight = 1.0f;
        vars->shadow->heightShift = 0.0f;
        vars->shadow->maxAlpha = 0.8f;
        break;
    }
    case MSG_DESTROY: {
        TrooperActor* a = vars->actor;
        if (vars->shadow != NULL)
            gsys_free(vars->shadow);
        Ai_OnDestroyed(vars->ai, Ai_GetHealth(vars->ai) <= 0, a, 0,
                       &a->base.destroyed.counter);
        AiSys_Destroy(&vars->ai);
        Model_FreeInst(vars->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        switch (vars->state) {
        case TROOPER_NEW:
            vars->state = TROOPER_WALKING;
            // fall through
        case TROOPER_WALKING:
            vars->animFrame = TexAnim_GetFrame_(((u16*)g_TrooperAnimIds)[vars->kind * 2]);
            L3d_CheckZone(&vars->body, dt, vars->actor->base.zones);
            AiMove_Update(vars->ai, dt);
            // Only the stormtroopers aim and steer; the other kinds just follow their path. The original has a
            // timed alternative (once per second through dustTimer) guarded by the constant 1: dead.
            if (vars->kind == TROOPER_STORM) {
                if (1) {
                    if (vars->animFrame > 1) {
                        Trooper_SelectTarget(vars, dt);
                        Trooper_UpdateMove(vars, dt);
                        Trooper_UpdateFollowLeader(vars, dt);
                    }
                } else {
                    vars->dustTimer = vars->dustTimer + dt;
                    if (!(vars->dustTimer < 1.0f)) {
                        vars->dustTimer = vars->dustTimer - 1.0f;
                        Trooper_SelectTarget(vars, dt);
                        Trooper_UpdateMove(vars, dt);
                        Trooper_UpdateFollowLeader(vars, dt);
                    }
                }
            }
            break;
        case TROOPER_STOPPING:    // stopping to shoot: wait for the first frame of the animation
            vars->animFrame = TexAnim_GetFrame_(g_TrooperAnimIds[0]);
            if (vars->animFrame == 0) {
                Trooper_SwapModel(vars, 0);
                vars->state = TROOPER_SHOOTING;
                vars->hasShot = 0;
            } else {
                L3d_CheckZone(&vars->body, dt, vars->actor->base.zones);
                AiMove_Update(vars->ai, dt);
            }
            break;
        case TROOPER_SHOOTING:    // shooting: fires on frame 4, back to running on frame 0
            vars->animFrame = TexAnim_GetFrame_(g_TrooperAnimIds[1]);
            if (vars->animFrame == 0 && vars->hasShot == 1) {
                Trooper_SwapModel(vars, 1);
                vars->state = TROOPER_WALKING;
            } else if (vars->animFrame == 4) {
                Trooper_UpdateFollowGun(vars, dt);
                vars->hasShot = 1;
            }
            break;
        case TROOPER_DYING:
            Explosion_Spawn(&vars->body.frame.pos, vars->radius * 3.0f);
            Trooper_PlaySfx_4e(&vars->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (vars->actor->removeWhenFar == 0 || L3d_IsNearViewer(&vars->body.frame.pos) != 0) {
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
        Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame, vars->scale);
        Model_Draw(args->view, vars->inst, &vars->body.frame, vars->radius);
        if (vars->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &vars->body.frame, vars->shadow);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = vars->ai;
        if (Ai_GetHealth(ai) > 0) {
            TrooperActor* a = vars->actor;
            Trooper_PlaySfx_c(&vars->body.frame.pos);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                vars->state = TROOPER_DYING;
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
        case 9: {                                         // removed by the script: effects and delete at once
            TrooperActor* a = vars->actor;
            Trooper_PlaySfx_4e(&vars->body.frame.pos);
            Actor_ApplyEvent(&a->base.destroyed);
            Shadow_CreateObject(&vars->body.frame, 1.0f * vars->scale, 1.0f * vars->scale, 0xc);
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
