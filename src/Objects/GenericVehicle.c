// Object type Vehicle (original src/Objects/GenericVehicle.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Vehicles.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x0049D404: stops the looping sound emitter
__attribute__((noinline)) void __cdecl Vehicle_StopLoopSfx(VehicleVars* vars)
{
    Obj_StopLoopSfxOf(&vars->engineOn, &vars->engine);
}
RE_HOOK(0x0049D404, Vehicle_StopLoopSfx);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x0049D0E9: one-shot sound by kind 0..4 (anything else is silent)
__attribute__((noinline)) void __cdecl Vehicle_PlaySfx_21_23_22_24(VehicleVars* vars)
{
    HalVec3* pos = &vars->body.frame.pos;
    switch (vars->kind) {
    case 0: Obj_PlaySfx3D(pos, 20.0f, 0.8f, 0x21, 0x7f, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x23, 0x7f, 0x50); break;
    case 2: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x22, 0x7f, 0x50); break;
    case 3: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x21, 0x7f, 0x50); break;
    case 4: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x24, 0x7f, 0x50); break;
    }
}
RE_HOOK(0x0049D0E9, Vehicle_PlaySfx_21_23_22_24);

// 0x0049D1DD: one-shot sound 0x2a by kind 0..4
__attribute__((noinline)) void __cdecl Vehicle_PlaySfx_2a(VehicleVars* vars)
{
    HalVec3* pos = &vars->body.frame.pos;
    switch (vars->kind) {
    case 0: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7d, 0x50); break;
    case 2: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    case 3: Obj_PlaySfx3D(pos, 12.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    case 4: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    }
}
RE_HOOK(0x0049D1DD, Vehicle_PlaySfx_2a);

// 0x0049D2D1: engine loop by kind 0..3
__attribute__((noinline)) void __cdecl Vehicle_StartLoopSfx_52_3d_6b_6c(VehicleVars* vars)
{
    switch (vars->kind) {
    case 0:
        vars->engineOn = 1; vars->engineVolume = 0x78;
        Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 9.0f, 0.6f, 0xf, 0x52, 0x78, 0);
        break;
    case 1:
        vars->engineOn = 1; vars->engineVolume = 0x7d;
        Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 18.0f, 0.8f, 0xf, 0x3d, 0x7d, 0);
        break;
    case 2:
        vars->engineOn = 1; vars->engineVolume = 0x78;
        Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 15.0f, 0.6f, 0xf, 0x6b, 0x78, 0);
        break;
    case 3:
        vars->engineOn = 1; vars->engineVolume = 0x7c;
        Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 15.0f, 0.6f, 0xf, 0x6c, 0x7c, 0);
        break;
    }
}
RE_HOOK(0x0049D2D1, Vehicle_StartLoopSfx_52_3d_6b_6c);

// 0x0049D42E: hover bob (hoverPhase, hoverRate, the actor's hoverHeight)
__attribute__((noinline)) void __cdecl Vehicle_UpdateSpin(VehicleVars* vars, f32 dt) { Obj_Hover(&vars->body.frame.pos, dt, &vars->hoverPhase, &vars->hoverRate, &vars->actor->hoverHeight); }
RE_HOOK(0x0049D42E, Vehicle_UpdateSpin);

// 0x0049D057: init; moveSpeed comes from the actor's path and must be positive
__attribute__((noinline)) void __cdecl Vehicle_InitVars(GameObj* obj)
{
    VehicleVars* vars = obj->mem;
    vars->state = VEHICLE_NEW;
    vars->moveSpeed = vars->actor->path.speed;
    if (vars->moveSpeed <= 0.0f)
        Assert_Fail("genv->MoveSpeed > 0.0f", "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericVehicle.c", 0x93);
    Ai_InitHealth(vars->ai, &vars->actor->base.health, vars->actor);
    Ai_SetMode(vars->ai, (s16)vars->actor->side);
}
RE_HOOK(0x0049D057, Vehicle_InitVars);

// 0x0049D510: effects when a vehicle dies, by kind: 0 explosion + shockwave + 5..7 debris + shadow, 1 big
// (ring shockwave around the model centre with the model extents as its velocity, explosion, 15 pieces), 2..4 explosion.
__attribute__((noinline)) void __cdecl Vehicle_SpawnEffects(VehicleVars* vars)
{
    f32 extents[3];
    HalVec3 center;
    Sfx_GetObjectExtents(vars->ai->objId, extents, NULL);
    Object_GetCenter(vars->inst, &center);
    f32 size = vars->radius;
    switch (vars->kind) {
    case 0: {
        Shockwave_Spawn(&vars->body.frame.pos);
        Explosion_Spawn(&vars->body.frame.pos, size * 1.2000000476837158f);
        s32 count = crt_rand() % 3 + 5;
        for (s32 i = 0; i < count; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, vars->radius / 4.0f, 0x46, 0, 0);
            p.x = p.x + vars->body.frame.pos.x;
            p.y = p.y + vars->body.frame.pos.y;
            p.z = p.z + vars->body.frame.pos.z;
            Sfx_RandomRange(&v.x, 1.0f, 2.0f);
            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
            f32 life = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.6000000238418579));
            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
        Shadow_CreateObject(&vars->body.frame, 1.0f * vars->scale, 1.5f * vars->scale, 0xc);
        break;
    }
    case 1: {
        ObjBody frame;
        frame.frame.pos = center;
        frame.frame.fwd = vars->body.frame.fwd;
        frame.frame.up = vars->body.frame.up;
        frame.vel = (HalVec3){extents[0], extents[1], extents[2]};     // (its size)
        Sfx_SpawnShockwave(2, &frame, NULL, 0.8f, 1.2f, 0.6f);
        Explosion_Spawn(&vars->body.frame.pos, size * 5.0f);
        Shockwave_Spawn(&vars->body.frame.pos);
        for (s32 i = 0; i < 0xf; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, vars->radius / 4.0f, 0x32, 0, 0);
            p.x = p.x + vars->body.frame.pos.x;
            p.y = p.y + vars->body.frame.pos.y;
            p.z = p.z + vars->body.frame.pos.z;
            Sfx_RandomRange(&v.x, 1.5f, 4.0f);
            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
            f32 life = ((f32)(crt_fabs(Obj_RandSigned(25.600000381469727f)) + 2.5));
            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
        Shadow_CreateObject(&vars->body.frame, 6.0f * vars->scale, 10.0f * vars->scale, 0xc);
        break;
    }
    case 2:
    case 3:
    case 4: Explosion_Spawn(&vars->body.frame.pos, size * 3.0f); break;
    }
}
RE_HOOK(0x0049D510, Vehicle_SpawnEffects);

// Per kind shadow parameters (0x5FE000, 0x1c bytes each, kinds 0..4). A zero first field means no shadow.
typedef struct VehicleShadowDef VehicleShadowDef;
struct VehicleShadowDef {
    f32 enable;   // +0x00 nonzero: the vehicle has a shadow; copied to shadow+0x14
    f32 heightShift;     // +0x04 copied to shadow+0x10
    f32 length;   // +0x08 scaled by the vehicle scale: Shadow_Create halfLength
    f32 width;    // +0x0c scaled: Shadow_Create halfWidth
    f32 depth;    // +0x10 scaled, copied to shadow+0x04
    f32 maxAlpha;    // +0x14 copied to shadow+0x18
    u16 type;     // +0x18 Shadow_Create type
    u16 pad1a;
};
_Static_assert(sizeof(VehicleShadowDef) == 0x1c, "VehicleShadowDef");
#define g_VehicleShadowDefs RE_ARRAY(0x005FE000, VehicleShadowDef)

static const char kVehicleFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericVehicle.c";

// 0x0049C5F0: generic vehicle (speeders, shuttles, transports that follow a path). Always returns 1.
s32 __cdecl Vehicle_Handler(GameObj* obj, s16 msg, void* data)
{
    VehicleVars* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        GenVehicleActor* a = data;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(GENV_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kVehicleFile, 0x1d4);
        vars->actor = a;
        vars->inst = Model_CreateInst(Actor_Model(&a->base));
        if (vars->inst == NULL)
            Assert_Fail("genv->inst != NULL", kVehicleFile, 0x1da);
        vars->kind = (s16)a->kind;
        vars->body.frame.pos.x = a->base.hdr.pos.x;
        vars->body.frame.pos.y = a->base.hdr.pos.y;
        vars->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&vars->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        vars->body.vel.z = 0.0f;
        vars->body.vel.y = 0.0f;
        vars->body.vel.x = 0.0f;
        f32 one = 1.0f;
        vars->scale = one * a->base.scale.x;
        HalMatrix* mtx = &vars->inst->nodes[0].local;
        hal_MtxSetScale(mtx, one * a->base.scale.x, one * a->base.scale.y, one * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, vars->body.frame.pos.x, vars->body.frame.pos.y, vars->body.frame.pos.z);
        ModelDef* def = vars->inst->def;
        vars->radius = def->sphereScale * vars->scale;
        obj->frame = &vars->body.frame;
        obj->inst = vars->inst;
        vars->farTicks = 0;
        vars->hoverPhase = ((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0640640258789f;
        vars->hoverRate = 1.0f;
        vars->objNode = List_Insert(g_ObjLists[0xe], obj);
        s32 cls = a->side;
        vars->targetNode = List_Insert(g_ObjLists[cls == 1 ? 0x17 : 0x16 - (cls != 0)], obj);
        vars->sideNode = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (a->inRadarList != 0)
            vars->radarNode = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            vars->radarNode = 0xffff;
        AiSys_Create(&vars->ai, 0, obj, (void*)Vehicle_InitVars, NULL);
        vars->engineOn = 0;
        const char* pathName = (const char*)a + a->path.name;
        if (pathName[0] != '-') {
            u8* spline = Actor_Find(pathName);
            if (spline == NULL)
                Assert_Fail("Spline != NULL", kVehicleFile, 0x20d);
            AiMove_StartPathA(vars->ai, spline, vars->moveSpeed, a->path.start,
                              a->path.liftDist, a->path.liftRoll, 0);
            switch (vars->kind) {
            case 0: case 1: case 3: case 4:
                AiMove_SetFlags(vars->ai, MOVEF_GROUND | MOVEF_GROUND_TILT, 0);
                AiMove_SetVar40(vars->ai, a->path_a4);
                break;
            default: break;
            }
            Vehicle_StartLoopSfx_52_3d_6b_6c(vars);
        }
        VehicleShadowDef* sd = &g_VehicleShadowDefs[vars->kind];
        if (sd->enable != 0.0f) {
            f32 scale = vars->scale;
            Shadow* sh = Shadow_Create(sd->width * scale, sd->length * scale, sd->type);
            vars->shadow = sh;
            sh->fadeHeight = sd->enable;
            sh->offsFwd = sd->depth * vars->scale;
            sh->heightShift = sd->heightShift;
            sh->maxAlpha = sd->maxAlpha;
        } else {
            vars->shadow = NULL;
        }
        break;
    }
    case MSG_DESTROY: {
        GenVehicleActor* a = vars->actor;
        Vehicle_StopLoopSfx(vars);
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
        GenVehicleActor* a = vars->actor;
        switch (vars->state) {
        case VEHICLE_NEW:
            vars->state = VEHICLE_MOVING;
            // fall through
        case VEHICLE_MOVING:
            L3d_CheckZone(&vars->body, dt, a->base.zones);
            AiMove_Update(vars->ai, dt);
            Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame,
                           vars->scale);
            Vehicle_UpdateSpin(vars, dt);
            break;
        case VEHICLE_DYING:
            Vehicle_SpawnEffects(vars);
            Vehicle_PlaySfx_21_23_22_24(vars);
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (a->removeWhenFar == 0 || L3d_IsNearViewer(&vars->body.frame.pos) != 0) {
            vars->farTicks = 0;
        } else {
            vars->farTicks = (u16)vars->farTicks + g_FrameTicks;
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
        if (vars->engineOn != 0)
            snd3d_SetEmitter(&vars->engine, &vars->body.frame.pos, &vars->body.vel, vars->engineVolume);
        Model_Draw(args->view, vars->inst, &vars->body.frame, vars->radius);
        if (vars->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &vars->body.frame, vars->shadow);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = vars->ai;
        if (Ai_GetHealth(ai) > 0) {
            GenVehicleActor* a = vars->actor;
            Sfx_SpawnImpactByType((u8*)hit);
            Vehicle_PlaySfx_2a(vars);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                vars->state = VEHICLE_DYING;
                Node_Remove(vars->objNode, obj);
                if (vars->radarNode != 0xffff)
                    Node_Remove(vars->radarNode, obj);
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                Vehicle_StopLoopSfx(vars);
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
        case NOTE_SPEED:
            AiMove_SetSpeed(ai, note->speed.speed, note->speed.minSpeed, note->speed.blendTime, note->speed.relative);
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
RE_HOOK(0x0049C5F0, Vehicle_Handler);
