// Object type Destroyable (original src/Objects/Destroyable.c, actor handler 0x0049B430).
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Ground.h"
#include "main/viewport.h"
#include "main/frame_step.h"
#ifndef g_CurrentLevel
#define g_CurrentLevel RE_GLOBAL(0x00704264, u32)
#endif

// 0x0049C36E: one-shot positional sound `fxId` at the object (vars starts with the frame)
__attribute__((noinline)) void __cdecl Destroyable_PlaySfx(DestroyableVars* vars, u16 fxId)
{
    Obj_PlaySfx3D(&vars->body.frame.pos, 24.0f, 0.8f, fxId, 0x7f, 0x50);
}
RE_HOOK(0x0049C36E, Destroyable_PlaySfx);

// 0x0049C399: swaps a building to its wreck model: the instance is freed and a new one created by the actor's `wreck`
// (1..3 "bld_a/b/c_dst", 4 "fueltnk_dst", 5 none (returns 0), else the actor's own model); the node matrix is
// rebuilt from the actor (scale 0.25 * wreckSize, or the actor's scale over the model radius when that is 0, its rotation,
// translation = the object's position), and the object is put in the draw list.
__attribute__((noinline)) u8 __cdecl Destroyable_SwapModel(GameObj* obj, DestroyableVars* vars)
{
    DestroyableActor* a = vars->actor;
    f32 radius = vars->inst->def->radius;
    Model_FreeInst(vars->inst);
    const char* name;
    switch (a->wreck - 1) {
    case 0: name = "bld_a_dst"; break;
    case 1: name = "bld_b_dst"; break;
    case 2: name = "bld_c_dst"; break;
    case 3: name = "fueltnk_dst"; break;
    case 4: vars->inst = NULL; return 0;
    default: name = Actor_Model(&a->base);
    }
    obj->inst = NULL;
    vars->inst = Model_CreateInst(((char*)(name)));
    if (vars->inst == NULL)
        Assert_Fail("generic->inst != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericDestroyable.c", 0x5b);
    f32 sz = a->wreckSize.z != 0.0f ? a->wreckSize.z * 0.25f : 1.0f * a->base.scale.z * radius;
    f32 sy = a->wreckSize.y != 0.0f ? a->wreckSize.y * 0.25f : 1.0f * a->base.scale.y * radius;
    f32 sx = a->wreckSize.x != 0.0f ? a->wreckSize.x * 0.25f : 1.0f * a->base.scale.x * radius;
    HalMatrix* m = &vars->inst->nodes[0].local;
    hal_MtxSetScale(m, sx, sy, sz);
    hal_MtxRotateX(m, a->base.hdr.euler.x);
    hal_MtxRotateY(m, a->base.hdr.euler.y);
    hal_MtxRotateZ(m, a->base.hdr.euler.z);
    hal_MtxAddTranslation(m, vars->body.frame.pos.x, vars->body.frame.pos.y, vars->body.frame.pos.z);
    List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
    return 1;
}
RE_HOOK(0x0049C399, Destroyable_SwapModel);

u8 __cdecl Cutscene_CreateTurret(const char* name, char* dst, void* obj, u8 c);   // src/frontend/cutscene.c
static const char kDestroyableFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericDestroyable.c";

// 0x0049B430: generic destroyable object (buildings, tanks, turrets placed by the level: the model comes from the actor
// record).
// Quirk of the original: message 9 (NOTE_SIDE changes the side) falls through into message 0xb, so it also overwrites the
// start of the note with the answer to an ActorQuery (type 0x14 and the health). Always returns 1.
s32 __cdecl Destroyable_Handler(GameObj* obj, s16 msg, void* data)
{
    DestroyableVars* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        DestroyableActor* a = data;
        obj->frame = &vars->body.frame;
        vars->actor = a;
        vars->body.frame.pos.x = a->base.hdr.pos.x;
        vars->body.frame.pos.y = a->base.hdr.pos.y;
        vars->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&vars->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        vars->body.vel.z = 0.0f;
        vars->body.vel.y = 0.0f;
        vars->body.vel.x = 0.0f;
        vars->farTicks = 0;
        vars->isWreck = 0;
        vars->inst = Model_CreateInst(Actor_Model(&a->base));
        if (vars->inst == NULL)
            Assert_Fail("generic->inst != NULL", kDestroyableFile, 0x9c);
        // the largest actor scale; the model gets the flag of the axis that is largest when it is Y or Z
        f32 big;
        ModelInst* inst = vars->inst;
        if (a->base.scale.x < a->base.scale.y) {
            if (a->base.scale.z < a->base.scale.y) {
                inst->flags |= INSTF_SCALE_Y;
                big = a->base.scale.y;
            } else {
                inst->flags |= INSTF_SCALE_Z;
                big = a->base.scale.z;
            }
        } else if (a->base.scale.x < a->base.scale.z) {
            inst->flags |= INSTF_SCALE_Z;
            big = a->base.scale.z;
        } else {
            big = a->base.scale.x;
        }
        vars->radius = inst->def->sphereScale * big;
        u8 swap;
        if (g_AudioDataStatic != 0)
            swap = Cutscene_CreateTurret(Actor_Model(&a->base), NULL, &a->base.hdr.pos, (u8)a->wreck);
        else
            swap = ByDifficulty(a->base.health) <= 0;
        if (swap == 0) {
            s32 cls = a->side;
            Frame_ToMatrixScaled(&vars->inst->nodes[0].local, &vars->body.frame,
                                 &a->base.scale);
            vars->sideNode = List_Insert(g_ObjLists[6 + 2 * (cls != 1)], obj);
            if (a->noTarget == 0) {
                vars->targetNode = List_Insert(g_ObjLists[cls == 1 ? 0x13 : 0x14 + (cls != 0)], obj);
            } else {
                vars->targetNode = 0xffff;
                obj->flags |= OBJF_NO_TARGET;
            }
            if (a->inRadarList != 0)
                vars->radarNode = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
            else
                vars->radarNode = 0xffff;
            vars->objNode = List_Insert(g_ObjLists[0xe], obj);
            obj->inst = vars->inst;
            vars->inst->flags |= INSTF_KEEP_SPHERE;
        } else {
            Destroyable_SwapModel(obj, vars);
        }
        Sfx_AttachCraftGlows(&vars->glows, vars->inst);
        vars->hasGlows = 1;
        break;
    }
    case MSG_DESTROY:
        vars->actor->base.hdr.objId = 0xffff;
        if (vars->isWreck == 0)
            Map_AllocNode(vars->actor, (ObjFrame*)&vars->actor->base.hdr.pos);
        Sfx_FreeGlows(&vars->glows);
        if (vars->inst != NULL)
            Model_FreeInst(vars->inst);
        break;
    case MSG_UPDATE:
        if (L3d_IsNearViewer(&vars->body.frame.pos) != 0) {
            vars->farTicks = 0;
        } else {
            vars->farTicks = vars->farTicks + g_FrameTicks;
            if (vars->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        if (vars->hasGlows != 0 && vars->glows.type != SFXGLOW_NONE)
            Sfx_AnimateGlows(&vars->glows, vars->inst, *(f32*)data);
        break;
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        vars->hasGlows =
            Model_Draw(args->view, vars->inst, &vars->body.frame, vars->radius);
        if (vars->hasGlows != 0 && vars->glows.type != SFXGLOW_NONE)
            Sfx_DrawGlows(&vars->glows, vars->inst, (u8*)data);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        DestroyableActor* a = vars->actor;
        s32* health = &a->base.health;
        if (health[g_Difficulty] > 0) {
            // playerProof actors only take damage that was not caused by the player
            if (a->playerProof == 0 || hit->shooterId != (u16)Player_GetObjId(0))
                health[g_Difficulty] = health[g_Difficulty] - hit->damage;
            if (hit->pos != NULL) {
                u8 debris = 0;
                HalVec3 p;
                if (g_AudioDataStatic == 0) {
                    if (g_LoopMode == 0)
                        Sfx_BacktrackPos(hit->pos, NULL, &p.x, 0.2f);
                    else
                        p = *(HalVec3*)hit->pos;
                } else {
                    p = *(HalVec3*)hit->pos;
                }
                switch (hit->type) {
                case 8: case 9: break;
                case 10: case 11: case 13: case 14:
                    Explosion_Spawn(&p, 0.6f);
                    debris = 1;
                    break;
                case 12:
                    Sfx_SpawnBurningWreck(&p, 0xffff, 0.4f, 0);
                    break;
                default:
                    Explosion_Spawn(&p, 0.2f);
                    Sfx_SpawnSmokePuff(&p, 0.05f, 0.2f);
                    debris = 1;
                    break;
                }
                if (debris && crt_rand() % 100 < 5) {
                    HalVec3 v;
                    Sfx_RandomDirFromCamera(NULL, &v, 0.0f, 0x14, 5, 1);
                    Sfx_RandomRange(&v.x, -0.7f, -1.5f);
                    f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                    f32 life = ((f32)(crt_fabs(Obj_RandSigned(128.0f)) + 0.6000000238418579));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                    Sfx_SpawnDebris(&p, &v, spin, life, scale);
                }
            }
            Destroyable_PlaySfx(vars, 0xc);
            if (health[g_Difficulty] <= 0) {
                HalVec3 center;
                f32 v = ((f32)crt_sqrt((double)vars->inst->def->radiusSq));
                Object_GetCenter(vars->inst, &center);
                Explosion_Spawn(&center, v);
                // the impact of the hit scales the blast (default 1)
                v = hit->pos != NULL ? ((const WorldHit*)hit->pos)->impact : 1.0f;
                if (v > 3.0f) {
                    f32 frame[12];
                    hal_MemCopy(frame, vars, 0x30);
                    Sfx_GetObjectExtents(obj->id, &frame[9], NULL);   // the extents replace the velocity
                    Sfx_SpawnShockwave(2, frame, NULL, 0.8f, 1.0f, 0.4f);
                }
                if (v > 6.0f)
                    v = 6.0f;
                f32 big = v > 3.0f ? 3.0f : (v < 1.0f ? 1.0f : v);
                f32 half = v / 2.0f;
                f32 atLeast1 = v < 1.0f ? 1.0f : v;
                s32 count = (s32)((f32)(crt_rand() % 3 + 4) * atLeast1);
                // The original has a dead cap of 12 pieces on levels 3, 6, 9 and 0xd (the test `0 &&` never passes).
                if (g_CurrentLevel == 3 || g_CurrentLevel == 6 || g_CurrentLevel == 9 || g_CurrentLevel == 0xd) {
                    if (0 && count > 12)
                        count = 12;
                }
                for (s32 i = 0; i < count; i++) {
                    HalVec3 p, vel;
                    Sfx_RandomConeDir(&p, &vel, vars->radius / 2.0f, 0x3c, 0, 0);
                    p.x = p.x + vars->body.frame.pos.x;
                    p.y = p.y + vars->body.frame.pos.y;
                    p.z = p.z + vars->body.frame.pos.z;
                    Sfx_RandomRange(&vel.x, 2.0f, 3.5f);
                    f32 scale = ((f32)((crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224) * half));
                    f32 life = ((f32)((crt_fabs(Obj_RandSigned(128.0f)) + 1.0) * big));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                    Sfx_SpawnDebris(&p, &vel, spin, life, scale);
                }
                v = 2.5f * half;
                if (v < 1.0f)
                    v = 1.0f;
                if (v > 3.0f)
                    v = 3.0f;
                Object_GetCenter(vars->inst, &center);
                center.y = World_GetHeight(center.x, center.z, g_HeightCache, NULL);   // the smoke starts on the ground
                f32 size = (RE_GLOBAL(0x00704240, u32) & GAMEF_HIGH_RES) ? v / 1.5f : v;
                Sfx_SpawnSmokeEmitter(&center, -1, size, 0.8f * big, 0.8f * big,
                                      ((f32)(crt_fabs(Obj_RandSigned(64.0f)) + 1.5)));
                Destroyable_PlaySfx(vars, 0x22);
                Node_Remove(vars->objNode, obj);
                Node_Remove(vars->sideNode, obj);
                if (vars->radarNode != 0xffff)
                    Node_Remove(vars->radarNode, obj);
                if (vars->targetNode != 0xffff)
                    Node_Remove(vars->targetNode, obj);
                if (g_AudioDataStatic == 0) {
                    Actor_ApplyEvent(&a->base.destroyed);
                    Ai_CountMode1(obj);
                    Obj_SetFlag10(obj);
                }
                if (Destroyable_SwapModel(obj, vars) == 0) {
                    vars->isWreck = 1;
                    if (hit->sourceId != -1)
                        Obj_Delete((u16)hit->sourceId);
                    Obj_Delete(obj->id);
                    return 1;
                }
                Sfx_FreeGlows(&vars->glows);
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 9: {
        ActorNote* note = data;
        DestroyableActor* a = vars->actor;
        if (note->kind == NOTE_SIDE && ByDifficulty(a->base.health) > 0) {
            u32 side = note->side;
            if (vars->targetNode != 0xffff)
                Node_Remove(vars->targetNode, obj);
            if (a->noTarget == 0)
                vars->targetNode = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
            Node_Remove(vars->sideNode, obj);
            vars->sideNode = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
            if (vars->radarNode != 0xffff) {
                Node_Remove(vars->radarNode, obj);
                if (a->inRadarList != 0)
                    vars->radarNode = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
            }
            obj->flags |= (u16)((3 - side) << 6);
        }
        // falls through into message 0xb
    }
    // fall through
    case 0xb:
        ((ActorQuery*)data)->type = 0x14;
        ((ActorQuery*)data)->health = ByDifficulty(vars->actor->base.health);
        return 1;
    default: break;
    }
    return 1;
}
RE_HOOK(0x0049B430, Destroyable_Handler);
