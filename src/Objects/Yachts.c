// Object type Yacht (original src/Objects/Yachts.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Flyers.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x004C2AFD: one-shot positional sound 0x23
__attribute__((noinline)) void __cdecl Yacht_PlaySfx_23(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x23, 0x7D, 0x50);
}
RE_HOOK(0x004C2AFD, Yacht_PlaySfx_23);

// 0x004C2B25: one-shot positional sound 0x4f
__attribute__((noinline)) void __cdecl Yacht_PlaySfx_4f(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 18.0f, 0.3f, 0x4f, 0x78, 0x28);
}
RE_HOOK(0x004C2B25, Yacht_PlaySfx_4f);

// 0x004C2B4D: one-shot positional sound 0x35
__attribute__((noinline)) void __cdecl Yacht_PlaySfx_35(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.3f, 0x35, 0x7D, 0x50);
}
RE_HOOK(0x004C2B4D, Yacht_PlaySfx_35);

// 0x004C2B75: one-shot positional sound 0x44
__attribute__((noinline)) void __cdecl Yacht_PlaySfx_44(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x44, 0x7E, 0x5A);
}
RE_HOOK(0x004C2B75, Yacht_PlaySfx_44);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004C2B9D: starts the engine loop (engine)
__attribute__((noinline)) void __cdecl Yacht_StartLoopSfx_36(YachtVars* vars)
{
    vars->engineOn = 1;
    Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 10.0f, 0.1f, 0xf, 0x36, 0x6e, 0x28);
}
RE_HOOK(0x004C2B9D, Yacht_StartLoopSfx_36);

// 0x004C2927: AI reset (also called at spawn: `params` is the MSG_CREATE_ALT block when the yacht is a clone, then
// the clone's difficulty table gives the hit points). Without hit points left it is YACHT_STOPPED from the start. Both bob
// phases start at 0 with random rates; the initial forward / up vectors are saved in restFwd / restUp for Yacht_UpdateBob.
void __cdecl Yacht_OnAiReset(GameObj* obj, s32 arg2, SpawnAltParams* params)
{
    (void)arg2;
    YachtVars* vars = obj->data;
    YachtActor* a = vars->actor;
    Ai_InitHealth(vars->ai, &vars->actor->base.health, vars->actor);
    Ai_SetMode(vars->ai, (s16)vars->actor->side);
    if ((obj->flags & OBJF_CLONE) == 0) {
        vars->maxHitPoints = a->base.fullHealth;
        if (vars->maxHitPoints == 0) {
            vars->maxHitPoints = ByDifficulty(a->hitPoints);
            if (vars->maxHitPoints == 0)
                vars->maxHitPoints = 1;
        }
        vars->hitPoints = ByDifficulty(a->hitPoints);
    } else {
        vars->maxHitPoints = ByDifficulty(((YachtActor*)params->l3dCloneParam)->hitPoints);
        if (vars->maxHitPoints == 0)
            vars->maxHitPoints = 1;
        vars->hitPoints = (u32)vars->maxHitPoints;
    }
    vars->state = vars->hitPoints < 1 ? 2 : 0;
    vars->bobPhaseX = 0.0f;
    vars->bobRateX = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 320.0f)));
    vars->bobPhaseZ = 0.0f;
    vars->bobRateZ = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 320.0f)));
    vars->bobAmount = 0.0f;
    vars->restFwd = vars->body.frame.fwd;
    vars->restUp = vars->body.frame.up;
    vars->engineOn = 0;
}
RE_HOOK(0x004C2927, Yacht_OnAiReset);

// 0x004C2BD8: gentle bob: two phases (bobPhaseX, bobPhaseZ; -1..1) tilt the saved orientation (restFwd, restUp) about X and Z
// by sin(pi * phase) * bobAmount degrees (it ramps up to 1 at 0.5/s). Original quirk: both phases run at bobRateX.
__attribute__((noinline)) void __cdecl Yacht_UpdateBob(YachtVars* vars, f32 dt)
{
    vars->bobPhaseX = dt * vars->bobRateX + vars->bobPhaseX;
    if (1.0f < vars->bobPhaseX)
        vars->bobPhaseX = vars->bobPhaseX - 2.0f;
    vars->bobPhaseZ = dt * vars->bobRateX + vars->bobPhaseZ;
    if (1.0f < vars->bobPhaseZ)
        vars->bobPhaseZ = vars->bobPhaseZ - 2.0f;
    vars->bobAmount = dt * 0.5f + vars->bobAmount;
    if (1.0f < vars->bobAmount)
        vars->bobAmount = 1.0f;
    HalQuat qx, qz, q;
    hal_QuatFromAxisIndex(&qx, 0, ((f32)(crt_sin(vars->bobPhaseX * 3.1415927f) * vars->bobAmount)));
    hal_QuatFromAxisIndex(&qz, 2, ((f32)(crt_sin(vars->bobPhaseZ * 3.1415927f) * vars->bobAmount)));
    hal_QuatMul(&qz, &qx, &q);
    HalVec3 out;
    hal_QuatRotateVector(&q, &vars->restFwd, &out);
    vars->body.frame.fwd.x = out.x;
    vars->body.frame.fwd.y = out.y;
    vars->body.frame.fwd.z = out.z;
    hal_QuatRotateVector(&q, &vars->restUp, &out);
    vars->body.frame.up.x = out.x;
    vars->body.frame.up.y = out.y;
    vars->body.frame.up.z = out.z;
}
RE_HOOK(0x004C2BD8, Yacht_UpdateBob);


static const char kYachtFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Yachts.c";

// 0x004C19D0: yacht (a big ship that follows a path). The vars are gsys_malloc'ed. Always returns 1.
// Messages: 1 / 8 create (8: clone of another yacht, `data` = SpawnAltParams), 2 destroy, 3 update, 4 draw, 5 hit,
// 6 "a shot passed" (random sidestep away from the object whose id is in `data`), 7 forward hit, 9 AI commands.
s32 __cdecl Yacht_Handler(GameObj* obj, s16 msg, void* data)
{
    YachtVars* yacht = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        YachtActor* a = data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        yacht = gsys_malloc(sizeof *yacht, 0);
        obj->data = yacht;
        if (obj->data == NULL)
            Assert_Fail("obj->data", kYachtFile, 0x146);
        if ((obj->flags & OBJF_CLONE) == 0) {
            yacht->actor = a;
            yacht->body.frame.pos.x = a->base.hdr.pos.x;
            yacht->body.frame.pos.y = a->base.hdr.pos.y;
            yacht->body.frame.pos.z = a->base.hdr.pos.z;
            pathName = (const char*)a + a->path.name;
        } else {
            a = alt->l3dCloneParam;
            yacht->actor = a;
            if (((const LevelActor*)alt->AppearObj)->noHealth == 3) {          // appears at a point actor: use its position and the generator's name
                yacht->body.frame.pos = *alt->appearPos;
                pathName = alt->name;
            } else {
                yacht->body.frame.pos.x = 0.0f;
                yacht->body.frame.pos.y = 0.0f;
                yacht->body.frame.pos.z = 0.0f;
                pathName = "-";
            }
        }
        yacht->inst = Model_CreateInst(Actor_Model(&a->base));
        if (yacht->inst == NULL)
            Assert_Fail("yacht->inst != NULL", kYachtFile, 0x167);
        Frame_SetRotation(&yacht->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        yacht->body.vel.z = 0.0f;
        yacht->body.vel.y = 0.0f;
        yacht->body.vel.x = 0.0f;
        HalMatrix* mtx = &yacht->inst->nodes[0].local;
        hal_MtxSetScale(mtx, a->base.scale.x, a->base.scale.y, a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, yacht->body.frame.pos.x, yacht->body.frame.pos.y, yacht->body.frame.pos.z);
        obj->frame = &yacht->body.frame;
        obj->inst = yacht->inst;
        yacht->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        s32 cls = a->side;
        // list choices as in the original (note: sideNode uses the AIR lists here but the GROUND lists on a side change)
        yacht->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR3(cls)], obj);
        yacht->sideNode = List_Insert(g_ObjListIds[cls == SIDE_ENEMY ? OBJLIST_ENEMY_AIR : OBJLIST_FRIEND_AIR], obj);
        if (a->inRadarList != 0)
            yacht->radarNode = List_Insert(g_ObjListIds[cls == SIDE_ENEMY ? OBJLIST_ENEMY_MARKED : OBJLIST_FRIEND_MARKED], obj);
        else
            yacht->radarNode = NODE_NIL;
        ModelDef* def = yacht->inst->def;
        yacht->radius = def->sphereScale * a->base.scale.x * 1.25f;
        AiSys_Create(&yacht->ai, 0, obj, (void*)Yacht_OnAiReset, (u16)msg != MSG_CREATE ? (u8*)data : NULL);
        if (yacht->state != YACHT_STOPPED && pathName[0] != '-') {
            u8* Spline = Actor_Find(pathName);
            if (Spline == NULL)
                Assert_Fail("Spline != NULL", kYachtFile, 0x18b);
            AiMove_StartPathA(yacht->ai, Spline, a->path.SplineSpeed, a->path.start,
                              a->path.liftDist, a->path.liftRoll, 0x3f000000);
            AiMove_SetFlags(yacht->ai, MOVEF_NOTE_SPEED, 0);
            AiMove_SetSpeed(yacht->ai, (f32)yacht->hitPoints / (f32)yacht->maxHitPoints, 0.0f,
                            0.0f, 1);
            yacht->state = YACHT_MOVING;
            if (a->resetBlend != 0)
                AiMove_ResetBlend(yacht->ai);
            Yacht_StartLoopSfx_36(yacht);
        }
        yacht->farTicks = 0;
        yacht->unk_48 = 0;
        if (yacht->hitPoints <= 0) {               // created already wrecked: burning wrecks only
            for (s32 i = 0; i < 6; i++)
                Sfx_SpawnBurningWreck(NULL, obj->id, 0.6f, 1);
        }
        Sfx_AttachCraftGlows(&yacht->glows, yacht->inst);
        break;
    }
    case MSG_DESTROY: {
        YachtActor* a = yacht->actor;
        if (yacht->engineOn == 1)
            sndRemoveEmitter(&yacht->engine);
        Ai_OnDestroyed(yacht->ai, Ai_GetHealth(yacht->ai) <= 0, a, 0,
                       &a->base.destroyed.counter);
        AiSys_Destroy(&yacht->ai);
        Sfx_FreeGlows(&yacht->glows);
        Model_FreeInst(yacht->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        L3d_CheckZone(&yacht->body, dt, yacht->actor->base.zones);
        switch (yacht->state) {
        case YACHT_NEW: break;
        case YACHT_MOVING:
            AiMove_Update(yacht->ai, dt);
            break;
        case YACHT_DYING: {
            s32 count = crt_rand() % 5 + 5;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, yacht->radius / 2.0f, 0x5a, 0, 0);
                p.x = p.x + yacht->body.frame.pos.x;
                p.y = p.y + yacht->body.frame.pos.y;
                p.z = p.z + yacht->body.frame.pos.z;
                Sfx_RandomRange(&v.x, 2.0f, 4.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.333328f)) + 0.30000001192092896));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(25.6000004f)) + 2.0));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(32.0f) * 5.0f) + 20.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
            Sfx_SpawnFlashDefault(&yacht->body.frame.pos, NULL, NULL, 2.5f, 1.0f);
            Explosion_Spawn(&yacht->body.frame.pos, yacht->radius * 3.0f);
            Yacht_PlaySfx_23(&yacht->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        }
        case YACHT_STOPPED:
            Yacht_UpdateBob(yacht, dt);
            break;
        default: break;
        }
        if (yacht->actor->removeWhenFar == 0 || L3d_IsNearViewer(&yacht->body.frame.pos) != 0) {
            yacht->farTicks = 0;
        } else {
            yacht->farTicks = yacht->farTicks + g_FrameTicks;
            if (yacht->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        if (yacht->glows.type != SFXGLOW_NONE)
            Sfx_AnimateGlows(&yacht->glows, yacht->inst, *(f32*)data);
        Ai_DeleteIfOwned(yacht->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        Frame_ToMatrixScaled(&yacht->inst->nodes[0].local, &yacht->body.frame,
                             &yacht->actor->base.scale);
        if (Model_Draw(args->view, yacht->inst, &yacht->body.frame, yacht->radius) != 0 &&
            yacht->glows.type != SFXGLOW_NONE)
            Sfx_DrawGlows(&yacht->glows, yacht->inst, (u8*)data);
        if (yacht->engineOn == 1)
            snd3d_SetEmitter(&yacht->engine, &yacht->body.frame.pos, &yacht->body.vel, 0x6e);
        break;
    }
    case MSG_CONTACT: {                                             // data: u16 object id of whoever fired past us
        u16* who = (u16*)data;
        if (*who != NODE_NIL) {
            ObjFrame* other = Obj_GetFrame(*who);
            HalVec3 v;
            v.x = yacht->body.frame.pos.x - other->pos.x;
            v.y = yacht->body.frame.pos.y - other->pos.y;
            v.z = yacht->body.frame.pos.z - other->pos.z;
            f32 len = hal_VecLength(&v);
            if (len > 0.0f) {
                v.x = v.x / len * 0.2f;
                v.y = v.y / len * 0.2f;
                v.z = v.z / len * 0.2f;
                AiMove_RandomOffset(yacht->ai, &v);
            }
        }
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = yacht->ai;
        YachtActor* a = yacht->actor;
        if (hit->type == SHOT_ION && a->fireproof == 0) {   // fire damage: counts down the hit points, no wreck state change
            if (hit->pos != NULL) {
                HalVec3 spot;
                Sfx_BacktrackPos(hit->pos, NULL, &spot.x, 0.2f);
                Fireball_Spawn(&spot, 0.4f);
            }
            if (yacht->hitPoints > 0) {
                Yacht_PlaySfx_35(&yacht->body.frame.pos);
                if (Ai_GetMode(ai) == SIDE_ENEMY && g_InFrontend == 0)
                    Speech_Stub(0x1f4);
                yacht->hitPoints = yacht->hitPoints - hit->damage;
                if (yacht->hitPoints <= 0) {
                    yacht->hitPoints = 0;
                    if ((obj->flags & OBJF_CLONE) == 0) {
                        ByDifficulty(a->hitPoints) = yacht->hitPoints;
                        Ai_SaveState(ai, a);
                    }
                    Yacht_PlaySfx_44(&yacht->body.frame.pos);
                    Actor_ApplyEvent(&a->burnt);
                    for (s32 i = 0; i < 6; i++)
                        Sfx_SpawnBurningWreck(NULL, obj->id, 0.6f, 1);
                }
                f32 minSpeed = yacht->hitPoints > 0 ? 0.1f : 0.0f;
                AiMove_SetSpeed(ai, (f32)yacht->hitPoints / (f32)yacht->maxHitPoints, minSpeed, 4.0f, 1);
            }
        } else if (Ai_GetHealth(ai) > 0) {
            Sfx_SpawnImpactByType((u8*)hit);
            Yacht_PlaySfx_4f(&yacht->body.frame.pos);
            if (Ai_GetMode(ai) == SIDE_ENEMY && g_InFrontend == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                yacht->state = YACHT_DYING;
                Node_Remove(yacht->objNode, obj);
                Node_Remove(yacht->targetNode, obj);
                Node_Remove(yacht->sideNode, obj);
                if (yacht->radarNode != NODE_NIL)
                    Node_Remove(yacht->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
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
        AiRec* ai = yacht->ai;
        switch (note->kind) {
        case NOTE_PATH_WAIT:
            AiMove_SetPathParams(ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
            break;
        case NOTE_CLIP_SPEED:    // stop and bob on the spot (from the saved orientation)
            if (!(note->Now < 0.0f || note->Now > 0.0f)) {   // x == 0 (also true for NaN: fcomp / test ah,0x40)
                AiMove_Stop(ai);
                yacht->state = YACHT_STOPPED;
                yacht->restFwd = yacht->body.frame.fwd;
                yacht->restUp = yacht->body.frame.up;
            }
            break;
        case NOTE_SIDE:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = note->side;
                Node_Remove(yacht->targetNode, obj);
                yacht->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(yacht->sideNode, obj);
                yacht->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(side)], obj);
                if (yacht->radarNode != NODE_NIL) {
                    Node_Remove(yacht->radarNode, obj);
                    if (yacht->actor->inRadarList != 0)
                        yacht->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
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
RE_HOOK(0x004C19D0, Yacht_Handler);
