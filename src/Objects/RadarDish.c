// Object type RadarDish (original src/Objects/RadarDish.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Ground.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x004A5BC0: one-shot positional sound 0x26
__attribute__((noinline)) void __cdecl RadarDish_PlaySfx_26(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x26, 0x7F, 0x50);
}
RE_HOOK(0x004A5BC0, RadarDish_PlaySfx_26);

// 0x004A5BE8: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl RadarDish_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x7F, 0x50);
}
RE_HOOK(0x004A5BE8, RadarDish_PlaySfx_2a);

// 0x004A5C10: stops the looping sound emitter
__attribute__((noinline)) void __cdecl RadarDish_StopLoopSfx(RDISH_OBJECT_VARS* vars)
{
    Obj_StopLoopSfxOf(&vars->turnSoundOn, &vars->turnSound);
}
RE_HOOK(0x004A5C10, RadarDish_StopLoopSfx);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A4CC9: the bobbing of a probe droid (kept in this file by the original). While it goes up (step > 0) and past half
// way the factor decays by 0.98 (floor 1.0); the step grows by the factor and the height follows it; it stops when the
// factor reached 1.0 or the height passed 1.
// While stopped (step <= 0) the height shrinks by 0.9 per call and restarts the cycle (step 0.05, factor 1.1) below 0.05.
// `frames`: the length of the step in frames, 1 in the original (src/main/frame_step.h).
void RadarDish_StepSpin(ProbeVars* vars, f32 frames)
{
    f32* angle = &vars->bob;
    f32* step = &vars->bobStep;
    f32* accel = &vars->bobAccel;
    if ((*step) > 0.0f) {
        if ((*angle) > 0.5f) {
            (*accel) = (*accel) * Frame_Factor(0.98f, frames);
            if ((*accel) < 1.0f)
                (*accel) = 1.0f;
        }
        (*step) = (*step) * Frame_Factor(*accel, frames);
        (*angle) = 1.0f * (*step);
        if ((*accel) == 1.0f || !((*angle) < 1.0f))
            (*step) = 0.0f;
    } else {
        (*angle) = (*angle) * Frame_Factor(0.9f, frames);
        if ((*angle) < 0.05f) {
            (*step) = 0.05f;
            (*accel) = 1.1f;
        }
    }
}

void __cdecl RadarDish_UpdateSpin(ProbeVars* vars)
{
    RadarDish_StepSpin(vars, 1.0f);
}
RE_HOOK(0x004A4CC9, RadarDish_UpdateSpin);

f32 __cdecl Shield_SignedAngleXZ(HalVec3* a, HalVec3* b);
f32 __cdecl Shield_SignedAnglePitch(HalVec3* a, HalVec3* b);
void __cdecl Shield_StartLoopSfx_4b(RDISH_OBJECT_VARS* vars);

static const char kRadarFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\RadarDish.c";

// 0x004A5B00: init (state DISH_ALIVE); TrackingSpeed comes from the actor and must be positive
__attribute__((noinline)) void __cdecl RadarDish_InitVars(GameObj* obj)
{
    RDISH_OBJECT_VARS* rdish = obj->data;
    rdish->state = DISH_ALIVE;
    rdish->TrackingSpeed = rdish->actor->trackSpeed;
    if (rdish->TrackingSpeed <= 0.0f)
        Assert_Fail("rdish->TrackingSpeed > 0.0f", kRadarFile, 0x8b);
    Ai_InitHealth(rdish->ai, &rdish->actor->base.health, rdish->actor);
    Ai_InitWander(rdish->ai, rdish->actor->cone, rdish->actor->range,
                  0.0f, 0.0f);
    Ai_SetMode(rdish->ai, (s16)rdish->actor->side);
}
RE_HOOK(0x004A5B00, RadarDish_InitVars);

// 0x004A5C3A: the dish turns toward the target (frame of Ai_GetTargetFrame, lowered by dishHeight) when one is in range:
// yaw, pitch (limited to -50..24 degrees, sign flipped) at TrackingSpeed; the model faces -Z. Otherwise it
// idles, spinning its yaw by dt * 30 * TrackingSpeed degrees (mod 360).
__attribute__((noinline)) void __cdecl RadarDish_UpdateMove(RDISH_OBJECT_VARS* vars, f32 dt)
{
    HalVec3* const kBack = ((HalVec3*)(RE_ADDR(0x005FEA28)));   // (0, 0, -1)
    if (Ai_HasTarget(vars->ai) == 1 && Ai_TargetInRange(vars->ai) == 1) {
        f32* target = Ai_GetTargetFrame(vars->ai, NULL);
        HalMatrix m, inv;
        Frame_ToMatrix(&m, &vars->body.frame, 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local, dir, cur;
        hal_MtxTransformPoint(&inv, ((HalVec3*)(target)), &local);
        local.y = local.y - vars->dishHeight;
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, vars->pitch);
        hal_MtxRotateY(&m, vars->yaw);
        hal_MtxTransformPoint(&m, kBack, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (angle <= 0.001f) {
            RadarDish_StopLoopSfx(vars);
            return;
        }
        if (10.0f < angle)
            Shield_StartLoopSfx_4b(vars);
        if (dt * 30.0f * vars->TrackingSpeed < angle)
            angle = dt * 30.0f * vars->TrackingSpeed;
        HalVec3 axis;
        hal_VecCross(&axis, &cur, &dir);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Shield_SignedAngleXZ(kBack, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        vars->yaw = angle;
        vars->pitch = -Shield_SignedAnglePitch(kBack, &axis);
        if (vars->pitch > 24.0f)
            vars->pitch = 24.0f;
        else if (vars->pitch < -50.0f)
            vars->pitch = -50.0f;
    } else {
        vars->yaw = ((f32)(crt_fmod(dt * 30.0f * vars->TrackingSpeed + vars->yaw, 360.0)));
    }
}
RE_HOOK(0x004A5C3A, RadarDish_UpdateMove);



// 0x004A4DC0: radar dish (model "b_lrsp"; the "top_tran" node turns with the yaw, the "dish" node tilts).
// Always returns 1.
s32 __cdecl RadarDish_Handler(GameObj* obj, s16 msg, void* data)
{
    RDISH_OBJECT_VARS* rdish = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        DishActor* a = data;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(RDISH_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kRadarFile, 0x169);
        rdish->actor = a;
        rdish->inst = Model_CreateInst("b_lrsp");
        if (rdish->inst == NULL)
            Assert_Fail("rdish->inst != NULL", kRadarFile, 0x16f);
        rdish->body.frame.pos.x = a->base.hdr.pos.x;
        rdish->body.frame.pos.y = a->base.hdr.pos.y;
        rdish->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&rdish->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y + 180.0f, a->base.hdr.euler.z);
        rdish->body.vel.z = 0.0f;
        rdish->body.vel.y = 0.0f;
        rdish->body.vel.x = 0.0f;
        ModelDef* def = rdish->inst->def;
        f32 inv = 1.0f / def->radius;
        rdish->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &rdish->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y + 180.0f);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, rdish->body.frame.pos.x, rdish->body.frame.pos.y, rdish->body.frame.pos.z);
        obj->frame = &rdish->body.frame;
        obj->inst = rdish->inst;
        rdish->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        s32 cls = a->side;
        rdish->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR_BUILDING3(cls)], obj);
        rdish->dishHeight = rdish->scale / 0.05f * -4.0f;
        rdish->tnode_Dish = Model_FindNode(rdish->inst, "top_tran", &rdish->dishInfo);
        if (rdish->tnode_Dish == NULL)
            Assert_Fail("rdish->tnode_Dish != NULL", kRadarFile, 0x18b);
        rdish->tnode_Antenna = Model_FindNode(rdish->inst, "dish", &rdish->antennaInfo);
        if (rdish->tnode_Antenna == NULL)
            Assert_Fail("rdish->tnode_Antenna != NULL", kRadarFile, 0x18d);
        rdish->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(cls)], obj);
        if (a->inRadarList != 0)
            rdish->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
        else
            rdish->radarNode = NODE_NIL;
        rdish->radius = def->sphereScale * rdish->scale;
        rdish->yaw = 0.0f;
        rdish->pitch = 0.0f;
        rdish->farTicks = 0;
        rdish->turnSoundOn = 0;
        AiSys_Create(&rdish->ai, 0, obj, (void*)RadarDish_InitVars, NULL);
        Sfx_AttachCraftGlows(&rdish->glows, rdish->inst);
        break;
    }
    case MSG_DESTROY: {
        DishActor* a = rdish->actor;
        RadarDish_StopLoopSfx(rdish);
        Ai_OnDestroyed(rdish->ai, Ai_GetHealth(rdish->ai) <= 0, a, 0,
                       &a->base.destroyed.counter);
        AiSys_Destroy(&rdish->ai);
        Sfx_FreeGlows(&rdish->glows);
        Model_FreeInst(rdish->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        DishActor* a = rdish->actor;
        switch (rdish->state) {
        case DISH_ALIVE:
            if (g_ScriptBytes[3] == 1) {
                if (a->spins != 0) {
                    rdish->yaw =
                        ((f32)(crt_fmod(dt * 30.0f * rdish->TrackingSpeed + rdish->yaw, 360.0)));
                } else {
                    Ai_SelectTarget(rdish->ai, a->targetMode, AITARGET_NONE, dt);
                    RadarDish_UpdateMove(rdish, dt);
                }
            }
            break;
        case DISH_DYING: {
            HalVec3 center;
            Object_GetCenter(rdish->inst, &center);
            f32 size = rdish->scale * 20.0f;
            Explosion_Spawn(&center, rdish->radius * 3.0f);
            Shockwave_Spawn(&rdish->body.frame.pos);
            Sfx_SpawnExplosionFlash(0x8002, &center, NULL, NULL, 0.75f * size, 1.2f * size, 1.0f, 0.4f);
            Sfx_SpawnSmokeEmitter(&center, -1, 1.6f, 2.5f * size, 1.5f, 1.0f);
            s32 count = crt_rand() % 3 + 7;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, rdish->radius / 3.0f, 0x3c, 0, 0);
                p.x = p.x + center.x;
                p.y = p.y + center.y;
                p.z = p.z + center.z;
                Sfx_RandomRange(&v.x, 1.5f, 3.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(42.66666793823242f)) + 2.5));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
            Shadow_CreateObject(&rdish->body.frame, 35.0f * rdish->scale, 35.0f * rdish->scale, SHADOW_BURN);
            RadarDish_PlaySfx_26(&rdish->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (L3d_IsNearViewer(&rdish->body.frame.pos) != 0) {
            rdish->farTicks = 0;
        } else {
            rdish->farTicks = (u16)rdish->farTicks + g_FrameTicks;
            if (rdish->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(rdish->ai);
        if (rdish->glows.type != SFXGLOW_NONE)
            Sfx_AnimateGlows(&rdish->glows, rdish->inst, *(f32*)data);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        // dish yaw
        ModelNode* node = rdish->tnode_Dish;
        const void* info = rdish->dishInfo;
        HalMatrix* nm = &node->local;
        Obj_NodeMatrixBegin(nm, info);
        hal_MtxRotateY(nm, rdish->yaw);
        Obj_NodeMatrixEnd(nm, info);
        // antenna pitch
        node = rdish->tnode_Antenna;
        info = rdish->antennaInfo;
        nm = &node->local;
        Obj_NodeMatrixBegin(nm, info);
        hal_MtxRotateX(nm, rdish->pitch);
        Obj_NodeMatrixEnd(nm, info);
        Frame_ToMatrix(&rdish->inst->nodes[0].local, &rdish->body.frame,
                       rdish->scale);
        if (Model_Draw(args->view, rdish->inst, &rdish->body.frame, rdish->radius) != 0 &&
            rdish->glows.type != SFXGLOW_NONE)
            Sfx_DrawGlows(&rdish->glows, rdish->inst, (u8*)data);
        if (rdish->turnSoundOn != 0)
            snd3d_SetEmitter(&rdish->turnSound, &rdish->body.frame.pos, &rdish->body.vel, 0x64);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = rdish->ai;
        if (Ai_GetHealth(ai) > 0) {
            DishActor* a = rdish->actor;
            Sfx_SpawnImpactByType((u8*)hit);
            RadarDish_PlaySfx_2a(&rdish->body.frame.pos);
            if (Ai_GetMode(ai) == SIDE_ENEMY && g_InFrontend == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                rdish->state = DISH_DYING;
                Node_Remove(rdish->objNode, obj);
                Node_Remove(rdish->targetNode, obj);
                Node_Remove(rdish->sideNode, obj);
                if (rdish->radarNode != NODE_NIL)
                    Node_Remove(rdish->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                RadarDish_StopLoopSfx(rdish);
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_FORWARD_HIT:
        Ai_ForwardHit(obj, data);
        break;
    default: break;
    }
    return 1;
}
RE_HOOK(0x004A4DC0, RadarDish_Handler);
