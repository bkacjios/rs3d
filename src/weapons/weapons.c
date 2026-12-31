// Projectile spawning (src/weapons/weapons.c, 0x004c3d33..). Decompiled from ROGUE SQUADRON.EXE
// v1.0 and checked against the disassembly. See docs/sim.md "Weapons".
#include "weapons/weapons.h"
#include "main/viewport.h"
#include "main/sfx.h"
#include "main/frame_step.h"
#include "world/level_actors.h"
#include "pc/option_pages.h"
#include "frontend/cheats.h"
#include <string.h>
RE_VAR_DEF(0x0064C5B8, 0x3c, ModelDef*[15], g_LaserModels);

// Damage per difficulty (u16[4] blocks): +0x00 default, +0x08 type 6, +0x10 bombs (8, 9),
// +0x18 missiles (10, 11, 14), +0x20 type 12, +0x28 type 13, +0x38 default for player 0's shots.
RE_VAR(0x0064C478, u16 *, WeaponPowerTab);
RE_VAR_DEF(0x0064C478, 0x4, u16 *, WeaponPowerTab);

RE_FUNC(0x0048AEEF, void, __cdecl, Speech_Stub, (s32 id));   // empty; called with 0xfa

static inline u16 Weapon_Damage(u32 offset)
{
    return *((u16*)(((u8*)(WeaponPowerTab)) + offset + g_Difficulty * 2));
}

static inline void Weapon_ScaleParams(ProjectileParams* p, const f32* params)
{
    p->size[0] = params[0] * 0.25f;
    p->size[1] = params[1] * 0.25f;
    p->size[2] = params[2] * 0.25f;
}

static inline void Weapon_SetSize(ProjectileParams* p, f32 s)
{
    p->size[2] = s;
    p->size[1] = s;
    p->size[0] = s;
}

// ---------------------------------------------------------------------------------------------
// Hit tests and light flashes (0x004c3a70..0x004c3d33).

// 0x004c3a70: the object of `list` (not ignoreId; 0xffff = none) whose model the sweep
// src->pos .. + src->vel * lead hits first (smallest out->frac below 2). Quirk: *out is
// overwritten by every model hit, so it holds the last hit tested, not necessarily the nearest.
u16 __cdecl Weapon_FindTargetAhead(ObjBody* src, f32 lead, u16 ignoreId, u16 list, WorldHit* out)
{
    HalVec3 delta;
    delta.x = src->vel.x * lead;
    delta.y = src->vel.y * lead;
    delta.z = src->vel.z * lead;
    f32 best = 2.0f;
    u16 bestId = NODE_NIL;
    ObjListIter it;
    for (u16 id = List_First(list, &it); id != NODE_NIL; id = List_Next(&it)) {
        if (ignoreId != NODE_NIL && ignoreId == id)
            continue;
        GameObj* obj = Obj_Get(id);
        if (obj->inst && Model_RayTest(obj->inst, &src->frame.pos, &delta, out) && !(out->frac >= best)) {
            best = out->frac;
            bestId = id;
        }
    }
    return bestId;
}
RE_HOOK(0x004C3A70, Weapon_FindTargetAhead);

// 0x004c3b73: the first object of `list` (not selfId, not ignoreId unless 0xffff) whose model
// the sweep src->pos .. + src->vel * dt hits; 0xffff = none.
u16 __cdecl Weapon_FindTargetNear(ObjBody* src, u16 selfId, f32 dt, u16 ignoreId, u16 list, WorldHit* out)
{
    HalVec3 delta;
    delta.x = src->vel.x * dt;
    delta.y = src->vel.y * dt;
    delta.z = src->vel.z * dt;
    ObjListIter it;
    for (u16 id = List_First(list, &it); id != NODE_NIL; id = List_Next(&it)) {
        if (id == selfId || (ignoreId != NODE_NIL && ignoreId == id))
            continue;
        GameObj* obj = Obj_Get(id);
        if (obj->inst && Model_RayTest(obj->inst, &src->frame.pos, &delta, out))
            return id;
    }
    return NODE_NIL;
}
RE_HOOK(0x004C3B73, Weapon_FindTargetNear);

// Dynamic light flash (DLight_Handler is the world's DLIGHT object): radius 6 one unit above
// pos (y points down), runs once through the 16 entries of wpn_explo_colors from `colour`, 20 per
// second.
static inline void Shockwave_Create(HalVec3* pos, u8 colour)
{
    DLightParams lp;
    lp.pos.x = pos->x;
    lp.pos.y = pos->y - 1.0f;
    lp.pos.z = pos->z;
    lp.radius = 6.0f;
    lp.palette = wpn_explo_colors;
    lp.colour = colour;
    lp.colour2 = (u8)(colour + 0x10);
    lp.rate = 20.0f;
    lp.flags = DLIGHT_PALETTE | DLIGHT_ONCE;
    Obj_Create(((void*)(DLight_Handler)), &lp, OBJF_EXT_MEM, 0xf);
}

// 0x004c3c64: explosion light, palette entries 0 and 0x10.
void __cdecl Shockwave_Spawn(HalVec3* pos)
{
    Shockwave_Create(pos, 0);
}
RE_HOOK(0x004C3C64, Shockwave_Spawn);

// 0x004c3cc8: as Shockwave_Spawn with palette entries type and type + 0x10.
void __cdecl Shockwave_SpawnType(HalVec3* pos, s8 type)
{
    Shockwave_Create(pos, (u8)type);
}
RE_HOOK(0x004C3CC8, Shockwave_SpawnType);

// 0x004c3d33: creates a projectile object and returns its id (the original returns it in AX).
// Types: 0 player laser, 1, 4, 5 lasers (other priorities), 8, 9 bombs, 10, 11, 13, 14
// missiles, 12 charged blast (laser handler), others lasers. damage = table * damageScale.
#ifdef RE_ENHANCEMENTS
void Lead_Aim(ObjFrame* shot, f32 bolt);        // craft/xwing.c
#endif

s32 __cdecl Weapon_Fire(s32 type, s16 ownerId, ObjFrame* frame, const f32* params, u16 flags, f32 speed,
                        f32 damageScale)
{
#ifdef RE_ENHANCEMENTS
    ObjBody aimed;                              // Laser_Create copies as much
    if ((type == SHOT_LASER || type == SHOT_LASER_GREEN) && !g_InFrontend && (u16)ownerId == Player_GetObjId(0) &&
        CHEAT_ON(CHEAT_TARGETING) && (g_GameInfo.flags & GAMEF_DEMO) == 0 && option_AimAssist()) {      // the demos were recorded without
        memset(&aimed, 0, sizeof aimed);
        aimed.frame = *frame;
        Lead_Aim(&aimed.frame, speed);
        frame = &aimed.frame;
    }
#endif
    ProjectileParams p;
    if (!g_InFrontend && (u16)ownerId == Player_GetObjId(0))
        g_PlayerShotCount = g_PlayerShotCount + 1;
    p.speed = speed;
    p.frame = frame;
    p.type = type;
    p.ownerId = ownerId;
    p.flags = flags;

    bool generic = false;   // default damage, size from params
    switch (type) {
    case SHOT_LASER_GREEN: case SHOT_LASER_ATST: case SHOT_LASER_TIE: case SHOT_LASER_ATAT:
        if (!g_InFrontend)
            Speech_Stub(0xfa);
        generic = true;
        break;
    case SHOT_LASER_TROOPER:
        if (!g_InFrontend)
            Speech_Stub(0xfa);
        Weapon_ScaleParams(&p, params);
        p.damage = Weapon_Damage(0x08);
        break;
    case SHOT_AI_BOMB:
        if (!g_InFrontend)
            Speech_Stub(0xfa);
        // fall through
    case SHOT_BOMB:
        p.damage = Weapon_Damage(0x10);
        Weapon_SetSize(&p, 0.1f);
        break;
    case SHOT_AI_MISSILE:
        if (!g_InFrontend)
            Speech_Stub(0xfa);
        // fall through
    case SHOT_MISSILE:
        p.damage = Weapon_Damage(0x18);
        Weapon_SetSize(&p, 0.25f);
        break;
    case SHOT_ION:
        p.damage = Weapon_Damage(0x20);
        if (params)
            Weapon_ScaleParams(&p, params);
        else
            Weapon_SetSize(&p, 0.25f);
        break;
    case SHOT_TORPEDO:
        p.damage = Weapon_Damage(0x28);
        Weapon_SetSize(&p, 0.25f);
        break;
    case SHOT_CLUSTER:
        p.damage = Weapon_Damage(0x18);
        Weapon_ScaleParams(&p, params);
        break;
    default:
        generic = true;
        break;
    }
    if (generic) {
        if ((u16)ownerId == Player_GetObjId(0))
            p.damage = Weapon_Damage(0x38);
        else
            p.damage = Weapon_Damage(0x00);
        if (params)
            Weapon_ScaleParams(&p, params);
        else
            Weapon_SetSize(&p, 0.25f);
    }
    p.damage = (u16)(s32)((f32)p.damage * damageScale);

    u16 tmp_id;
    switch (type) {
    case SHOT_LASER_HOMING:
        tmp_id = Obj_Create(((void*)(Laser_Handler)), &p, OBJF_NO_MEM, 0x23);
        break;
    case SHOT_LASER_TIE: case SHOT_LASER_ATAT:
        tmp_id = Obj_Create(((void*)(Laser_Handler)), &p, OBJF_NO_MEM, 0xc);
        break;
    case SHOT_BOMB:
        tmp_id = Obj_Create(((void*)(Bomb_Handler)), &p, OBJF_NO_MEM, 0x23);
        break;
    case SHOT_AI_BOMB:
        tmp_id = Obj_Create(((void*)(Bomb_Handler)), &p, OBJF_NO_MEM, 0xc);
        break;
    case SHOT_MISSILE: case SHOT_TORPEDO: case SHOT_CLUSTER:
        tmp_id = Obj_Create(((void*)(Missile_Handler)), &p, OBJF_EXT_MEM, 0x23);
        break;
    case SHOT_AI_MISSILE:
        tmp_id = Obj_Create(((void*)(Missile_Handler)), &p, OBJF_EXT_MEM, 0xc);
        break;
    case SHOT_ION:
        tmp_id = Obj_Create(((void*)(Laser_Handler)), &p, OBJF_EXT_MEM, 0x23);
        break;
    default:
        // The player's laser (type 0) is created ahead of the AI shots.
        tmp_id = Obj_Create(((void*)(Laser_Handler)), &p, OBJF_EXT_MEM, type != SHOT_LASER ? 0xc : 0x23);
        break;
    }
    if (tmp_id == NODE_NIL)
        Assert_Fail("tmp_id != NODE_NIL", "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c", 0x500);
    return tmp_id;
}
RE_HOOK(0x004C3D33, Weapon_Fire);

// ---------------------------------------------------------------------------------------------
// Laser bolts (types 0..7, 12): 0x004c418f Laser_Handler, 0x004c546f Laser_Home.

static const char kWeaponsFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c";

RE_VAR_DEF(0x0064C4A8, 0x110, SND_EMITTER[4], g_LaserEmitters);
static inline SND_EMITTER* Laser_Emitter(u8 slot)
{
    return &g_LaserEmitters[slot];
}

// Gives the bolt's MusyX emitter back to the free stack.
static inline void Laser_ReleaseEmitter(LASER_VARS* v)
{
    sndRemoveEmitter(Laser_Emitter(v->soundSlot));
    g_LaserEmitterFree[g_LaserEmitterCount] = v->soundSlot;
    g_LaserEmitterCount = g_LaserEmitterCount + 1;
}

static inline bool Laser_IsHoming(u32 type)
{
    return type == SHOT_LASER_TIE || type == SHOT_LASER_ATAT || type == SHOT_LASER_HOMING;
}

// Sweep test ahead of the bolt: 3.5 frames of travel. During its first second the bolt cannot
// hit its owner.
static u16 Laser_Probe(LASER_VARS* v, f32 dt, WorldHit* hit)
{
    f32 lead = dt * 3.5f;
    u16 ignore = !(v->age >= 1.0f) ? v->ownerId : NODE_NIL;
    return Weapon_FindTargetAhead(&v->body, lead, ignore, g_ObjListIds[OBJLIST_SOLID], hit);
}

// 0x004c546f: turns a homing bolt toward its target by at most homeRate * 30 * dt degrees;
// homing stops when the target is gone or the bolt leaves the cone around homeDir.
void __cdecl Laser_Home(LASER_VARS* v, f32 dt)
{
    if (v->homing != 1)
        return;
    u16 id = List_First(v->targetList, NULL);
    if (id == NODE_NIL) {
        v->homing = 0;
        return;
    }
    GameObj* target = Obj_Get(id);
    ObjBody aim = *((ObjBody*)(target->frame));
    if (target->inst)
        Object_GetCenter(target->inst, &aim.frame.pos);
    HalVec3 dir;
    dir.x = aim.frame.pos.x - v->body.frame.pos.x;
    dir.y = aim.frame.pos.y - v->body.frame.pos.y;
    dir.z = aim.frame.pos.z - v->body.frame.pos.z;
    HalVec3 axis;
    hal_VecCross(&axis, &v->body.frame.fwd, &dir);
    if (hal_VecLength(&axis) > 9.9999997e-06f) {
        f32 maxTurn = v->homeRate * 30.0f * dt;
        hal_VecNormalize(&dir);
        f32 angle = Math_Acos(hal_VecDot(&dir, &v->body.frame.fwd)) * 57.29578f;
        if (angle > maxTurn)
            angle = maxTurn;
        else if (-maxTurn > angle)
            angle = -maxTurn;
        HalQuat q;
        hal_QuatFromAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &v->body.frame.fwd, &dir);
        v->body.frame.fwd = dir;
        hal_QuatRotateVector(&q, &v->body.frame.up, &dir);
        v->body.frame.up = dir;
        Frame_Orthonormalize(&v->body.frame);
        f32 d = hal_VecDot(&v->homeDir, &v->body.frame.fwd);
        if (!(d > v->homeCone))
            v->homing = 0;
    }
    v->body.vel.x = v->body.frame.fwd.x * v->homeSpeed;
    v->body.vel.y = v->body.frame.fwd.y * v->homeSpeed;
    v->body.vel.z = v->body.frame.fwd.z * v->homeSpeed;
}
RE_HOOK(0x004C546F, Laser_Home);

static void Laser_Create(GameObj* obj, ProjectileParams* p)
{
    LASER_VARS* v = ((LASER_VARS*)(obj->data));
    u16 player = Player_GetObjId(0);
    // Every third bolt starts in hit-test phase 1 or 2 (see MSG_UPDATE).
    if (g_LaserProbePhase == 1)
        obj->flags |= OBJF_PROBE_1;
    else if (g_LaserProbePhase == 2)
        obj->flags |= OBJF_PROBE_2;
    g_LaserProbePhase = (u8)((g_LaserProbePhase + 1) % 3);

    p->type &= LASER_TYPE_MASK;   // written back into the caller's record
    if (p->type == SHOT_LASER_HOMING || (p->type > SHOT_LASER_ATST && p->type <= SHOT_LASER_ATAT)) {
        // Homing bolts need more than the object's memory block. MSG_DESTROY never frees it.
        obj->data = gsys_malloc(sizeof(LASER_VARS), 0);
        v = ((LASER_VARS*)(obj->data));
        if (!obj->data)
            Assert_Fail("obj->data != NULL", kWeaponsFile, 0x148);
    } else if (obj->flags & OBJF_SMALL_MEM) {
        Assert_Fail("sizeof(LASER_VARS) <= OBJ_UMEM_SMALL_SIZE", kWeaponsFile, 0x14b);
    }
    Model_CreateSingleInst(g_LaserModels[p->type], &v->inst.inst);
    ModelInst* inst = &v->inst.inst;
    inst->lodDist = (u16)p->ownerId == player ? g_LaserLodPlayer : g_LaserLodOther;

    v->body = *((ObjBody*)(p->frame));
    v->body.vel.x = v->body.frame.fwd.x * p->speed;
    v->body.vel.y = v->body.frame.fwd.y * p->speed;
    v->body.vel.z = v->body.frame.fwd.z * p->speed;
    v->size.x = p->size[0];
    v->size.y = p->size[1];
    v->size.z = p->size[2];
    obj->frame = &v->body.frame;
    // Start one frame (1/30 s) ahead, pushed forward by the model length (def->radiusSq is its
    // square [I]) times the z scale.
    f32 ahead = (f32)(crt_sqrt((double)inst->def->radiusSq) *
                      v->size.z);
    v->body.frame.pos.x = v->body.frame.fwd.x * ahead + p->frame->pos.x + v->body.vel.x * 1.0f / 30.0f;
    v->body.frame.pos.y = v->body.frame.fwd.y * ahead + p->frame->pos.y + v->body.vel.y * 1.0f / 30.0f;
    v->body.frame.pos.z = v->body.frame.fwd.z * ahead + p->frame->pos.z + v->body.vel.z * 1.0f / 30.0f;
    v->damage = p->damage;
    v->ownerId = p->ownerId;
    v->age = 0.0f;
    v->lifetime = 1.5f;
    if (v->ownerId == player)
        v->lifetime = 1.875f;
    v->soundSlot = 0xff;
    v->type = (u8)p->type;
    switch (v->type) {
    case SHOT_LASER_HOMING: case SHOT_LASER_TIE: case SHOT_LASER_ATAT:
        v->targetList = NODE_NIL;
        v->homing = 0;
        v->homeSpeed = p->speed;
        // fall through
    case SHOT_LASER_GREEN: case SHOT_LASER_ATST: case SHOT_LASER_TROOPER:
        List_Insert(g_ObjListIds[OBJLIST_SHOTS_B], obj);
        break;
    default:
        List_Insert(g_ObjListIds[OBJLIST_SHOTS_A], obj);
        break;
    }
    if (g_CurrentLevelId == LEVEL_TALORAAN)
        p->flags = 0;
    if ((s16)p->flags == 0) {
        v->lightId = NODE_NIL;
    } else if (v->ownerId == player || hal_VecDot(&g_LaserWorldUp, &v->body.frame.fwd) > -0.17364810f) {
        // A dynamic light follows the bolt (not for AI shots aimed more than 10 degrees down).
        DLightParams lp;
        lp.pos = v->body.frame.pos;
        lp.radius = 1.3f;
        lp.palette = wpn_explo_colors;
        lp.colour = g_LaserLightColour[v->type];
        lp.colour2 = (u8)(g_LaserLightColour[v->type] + 0x10);
        lp.rate = 60.0f;
        lp.flags = DLIGHT_PALETTE;
        v->lightId = Obj_Create(((void*)(DLight_Handler)), &lp, OBJF_EXT_MEM, (s8)(obj->priority + 10));
    } else {
        // Ask the owner for what it is; for a gun turret there is a ground flash instead.
        s16 query[2] = { -1, -1 };
        msg_SendToList(v->ownerId, MSG_QUERY, query);
        if (query[1] == ACTORTYPE_GUN_TURRET)
            Shockwave_SpawnType(&v->body.frame.pos, (s8)0xb0);
        v->lightId = NODE_NIL;
    }
}

static void Laser_Destroy(LASER_VARS* v)
{
    u32 t = v->type & LASER_TYPE_MASK;
    if ((t == SHOT_LASER_HOMING || (t > SHOT_LASER_ATST && t <= SHOT_LASER_ATAT)) && v->targetList != NODE_NIL &&
        List_First(v->targetList, NULL) != NODE_NIL)
        Node_Remove(v->targetNode, Obj_Get(v->targetNode));
    if (v->lightId != NODE_NIL)
        Obj_Delete(v->lightId);
    if (v->soundSlot != 0xff)
        Laser_ReleaseEmitter(v);
}

// MSG_UPDATE. Returns after deleting the object.
static void Laser_Update(GameObj* obj, LASER_VARS* v, f32* dtp)
{
    u8 groundHit = 0;
    u8 waterImpact = 0;
    HalVec3 tmp;
    v->age = v->age + *dtp;
    if (!(v->age < v->lifetime || v->age != v->age)) {
        if (v->type & LASER_EXPLODE_AT_END) {
            groundHit = 1;
            goto impact;
        }
        // Past its lifetime the bolt shrinks and weakens until it is gone.
        v->type = v->type & LASER_TYPE_MASK;
        if (v->lightId != NODE_NIL) {
            Obj_Delete(v->lightId);
            v->lightId = NODE_NIL;
        }
        v->size.z = v->size.z - 0.2f * Frame_Steps(*dtp);
        for (s32 n = Frame_WholeSteps(v->age - v->lifetime, *dtp); n > 0 && v->damage > 1; n--)
            v->damage = v->damage - 1;
        if (!(v->size.z > 0.0f)) {
            Obj_Delete(obj->id);
            return;
        }
    }
    {
        // Object hit test, spread over three frames: flags & 0x600 is the frame phase in which
        // this bolt tests. A hit further than a third (two thirds) of the sweep is left to the
        // next (second next) phase.
        WorldHit hit;
        u32 phase = g_RenderFrameCount % 3;
        u16 hitId;
        if (phase == 0 && (obj->flags & (OBJF_PROBE_1 | OBJF_PROBE_2)) == 0) {
            hitId = Laser_Probe(v, *dtp, &hit);
            if (hitId != NODE_NIL && hit.frac > 0.34f) {
                hitId = NODE_NIL;
                if (hit.frac > 0.67f)
                    obj->flags |= OBJF_PROBE_2;
                else
                    obj->flags |= OBJF_PROBE_1;
            }
        } else if (phase == 1 && (obj->flags & (OBJF_PROBE_1 | OBJF_PROBE_2)) == OBJF_PROBE_1) {
            hitId = Laser_Probe(v, *dtp, &hit);
            if (hitId != NODE_NIL && hit.frac > 0.34f) {
                hitId = NODE_NIL;
                if (hit.frac > 0.67f) {
                    obj->flags &= (u16)~(OBJF_PROBE_1 | OBJF_PROBE_2);
                } else {
                    obj->flags &= (u16)~OBJF_PROBE_1;
                    obj->flags |= OBJF_PROBE_2;
                }
            }
        } else if (phase == 2 && (obj->flags & (OBJF_PROBE_1 | OBJF_PROBE_2)) == OBJF_PROBE_2) {
            hitId = Laser_Probe(v, *dtp, &hit);
            if (hitId != NODE_NIL && hit.frac > 0.34f) {
                hitId = NODE_NIL;
                if (hit.frac > 0.67f) {
                    obj->flags |= OBJF_PROBE_1;
                    obj->flags &= (u16)~OBJF_PROBE_2;
                } else {
                    obj->flags &= (u16)~(OBJF_PROBE_1 | OBJF_PROBE_2);
                }
            }
        } else {
            hitId = NODE_NIL;
        }
        if (hitId != NODE_NIL) {
            if (v->ownerId == Player_GetObjId(0))
                g_PlayerHitCount = g_PlayerHitCount + 1;
            ObjHitMsg m;
            m.sourceId = (s16)obj->id;
            m.shooterId = v->ownerId;
            m.type = v->type & LASER_TYPE_MASK;
            m.damage = v->damage;
            m.pos = &hit.pos.x;
            msg_SendToList(hitId, MSG_HIT, &m);
            // The receiver clears sourceId when it took the hit.
            if ((u16)m.sourceId == NODE_NIL) {
                Explosion_SpawnSmall(&hit.pos);
                goto sound;
            }
        }
        // Terrain: quirk, the test is "ground height <= bolt y" (y points down).
        if (!(v->type & LASER_NO_GROUND))
            groundHit = !(World_GetHeight(v->body.frame.pos.x, v->body.frame.pos.z, g_HeightCache, NULL) >
                          v->body.frame.pos.y);
    }
impact:
    if (groundHit) {
        tmp.x = v->body.frame.pos.x - v->body.vel.x * *dtp;
        tmp.y = v->body.frame.pos.y - v->body.vel.y * *dtp;
        tmp.z = v->body.frame.pos.z - v->body.vel.z * *dtp;
        waterImpact = Sfx_SpawnGroundImpact(&tmp, &v->body.frame.fwd, (u16)v->ownerId);
    sound:
        tmp.x = 0.0f;
        tmp.y = 0.0f;
        tmp.z = 0.0f;
        if (!waterImpact)
            sndAddEmitter(NULL, &v->body.frame.pos, &tmp, 24.0f, 0.5f, 0, 0xc, 0x78, 0x1e);
        else
            sndAddEmitter(NULL, &v->body.frame.pos, &tmp, 18.0f, 0.5f, 0, 0x74, 0x78, 0x1e);
        Obj_Delete(obj->id);
        return;
    }

    if (Laser_IsHoming(v->type & LASER_TYPE_MASK))
        Laser_Home(v, *dtp);
    v->body.frame.pos.x = v->body.vel.x * *dtp + v->body.frame.pos.x;
    v->body.frame.pos.y = v->body.vel.y * *dtp + v->body.frame.pos.y;
    v->body.frame.pos.z = v->body.vel.z * *dtp + v->body.frame.pos.z;
    if (v->lightId != NODE_NIL) {
        DLightParams lp;   // only pos, radius and flags are set (flags 1: move)
        lp.pos = v->body.frame.pos;
        lp.radius = 1.3f;
        lp.flags = DLIGHT_POS;
        msg_SendToList(v->lightId, DLIGHT_MSG_SET, &lp);
    }

    // Fly-by sound: one of 4 emitters while within 1.5 units of the listener.
    f32 d, dist2;
    d = v->body.frame.pos.x - g_ListenerPos.x;
    dist2 = d * d;
    d = v->body.frame.pos.y - g_ListenerPos.y;
    dist2 = d * d + dist2;
    d = v->body.frame.pos.z - g_ListenerPos.z;
    dist2 = d * d + dist2;
    if (v->soundSlot != 0xff) {
        if (!(dist2 > 2.25f)) {
            snd3d_SetEmitter(Laser_Emitter(v->soundSlot), &v->body.frame.pos, &v->body.vel, 0x50);
        } else {
            Laser_ReleaseEmitter(v);
            v->soundSlot = 0xff;
        }
    } else if (g_LaserEmitterCount > 0 && !(dist2 >= 2.25f)) {
        g_LaserEmitterCount = g_LaserEmitterCount - 1;
        v->soundSlot = g_LaserEmitterFree[g_LaserEmitterCount];
        sndAddEmitterEx(Laser_Emitter(v->soundSlot), &v->body.frame.pos, &v->body.vel, 1.5f, 0.5f, 0xf, 0x29,
                        0xa, 0x50, 0x14);
    }
}

static void Laser_Modify(GameObj* obj, LASER_VARS* v, LaserModifyMsg* m)
{
    switch (m->kind) {
    case SHOTMOD_TARGET:
        // Home on targetId inside a cone of coneDeg around the current direction.
        if (!Laser_IsHoming(v->type & LASER_TYPE_MASK))
            break;
        v->homing = 0;
        if (m->targetId == NODE_NIL || m->coneDeg == 0.0f || m->coneDeg != m->coneDeg)
            break;
        if (v->targetList == NODE_NIL)
            v->targetList = List_Create(obj);
        if (v->targetList == NODE_NIL)
            break;
        v->targetNode = List_Insert(v->targetList, Obj_Get(m->targetId));
        if (v->targetNode == NODE_NIL)
            break;
        v->homing = 1;
        v->homeDir = v->body.frame.fwd;
        v->homeCone = (f32)crt_cos((double)(m->coneDeg * 0.017453292f));
        v->homeRate = m->turnRate;
        break;
    case SHOTMOD_DAMAGE: {
        f32 dmg = (f32)v->damage * m->value;
        if (dmg > 65535.0f)
            dmg = 65535.0f;
        v->damage = (u16)(s32)dmg;
        break;
    }
    case SHOTMOD_RANGE:
        if (!(m->value == 0.0f || m->value != m->value))
            v->lifetime = m->value / hal_VecLength(&v->body.vel);
        if (m->mode != 0) {
            v->type = v->type | LASER_NO_GROUND;
            if (m->mode == 1)
                v->type = v->type | LASER_EXPLODE_AT_END;
        }
        break;
    }
}

// 0x004c418f
s32 __cdecl Laser_Handler(GameObj* obj, s16 msg, void* data)
{
    LASER_VARS* v = ((LASER_VARS*)(obj->data));
    switch ((u16)msg) {
    case MSG_CREATE:
        Laser_Create(obj, ((ProjectileParams*)(data)));
        break;
    case MSG_DESTROY:
        Laser_Destroy(v);
        break;
    case MSG_UPDATE:
        Laser_Update(obj, v, ((f32*)(data)));
        break;
    case MSG_DRAW:
        Frame_ToMatrixScaled(ModelInst_Matrix(&v->inst.inst), &v->body.frame, &v->size);
        Model_Draw(((DrawMsgArgs*)data)->view, &v->inst.inst, &v->body.frame, 1.0f);
        break;
    case MSG_MODIFY_SHOT:
        Laser_Modify(obj, v, ((LaserModifyMsg*)(data)));
        break;
    case MSG_QUERY:
        ((u16*)(data))[1] = (u16)(((v->type & LASER_TYPE_MASK) == SHOT_ION) + SHOTCLASS_LASER);   // or SHOTCLASS_ION
        return 1;
    }
    return 1;
}
RE_HOOK(0x004C418F, Laser_Handler);

// ---------------------------------------------------------------------------------------------
// Bombs (types 8, 9): 0x004c56d3 Bomb_Handler, 0x004c619b Bomb_DamageArea.

// 0x004c619b: MSG_HIT (SHOT_AI_BOMB, no source, no position) to every object of class 0xe within the
// blast radius except ignoreId (the object hit directly).
// damage = ftol(sqrt((r - dist) / r) * v->damage).
void __cdecl Bomb_DamageArea(BombVars* v, u16 ignoreId)
{
    ObjHitMsg m;
    m.sourceId = -1;
    m.shooterId = NODE_NIL;
    m.type = SHOT_AI_BOMB;
    m.pos = NULL;
    ObjListIter it;
    for (u16 id = List_First(g_ObjListIds[OBJLIST_SOLID], &it); id != NODE_NIL; id = List_Next(&it)) {
        if (id == ignoreId)
            continue;
        void* inst = Obj_Get(id)->inst;
        if (!inst)
            continue;
        HalVec3 d;
        Object_GetCenter(inst, &d);
        d.x = d.x - v->pos.x;
        d.y = d.y - v->pos.y;
        d.z = d.z - v->pos.z;
        f32 dist2 = d.x * d.x + d.y * d.y + d.z * d.z;
        if (!(v->radius * v->radius >= dist2))
            continue;
        double damage = (double)v->damage;
        double r = (double)v->radius;
        m.damage = (u16)(s32)(crt_sqrt((r - crt_sqrt((double)dist2)) / v->radius) * damage);
        msg_SendToList(id, MSG_HIT, &m);
    }
}
RE_HOOK(0x004C619B, Bomb_DamageArea);

static void Bomb_Create(GameObj* obj, ProjectileParams* p)
{
    obj->data = gsys_malloc(sizeof(BombVars), 0);
    BombVars* wv = ((BombVars*)(obj->data));
    if (!wv)
        Assert_Fail("wv != NULL", kWeaponsFile, 0x371);
    ViewSprite* s = &wv->sprite[0];
    s->z = 0;
    s->y = 0;
    s->x = 0;
    s->pivotY = 0;
    s->pivotX = 0;
    s->flags = HALSPR_TRANSLUCENT | HALSPR_OWN_COLOUR;
    s->rgba[0] = 0xff;
    s->rgba[1] = 0xff;
    s->rgba[2] = 0xff;
    s->rgba[3] = 0xff;
    s->sprite = g_BombSpriteId;
    s->height = p->size[0];
    s->width = s->height;
    // The launch frame is an ObjBody: the bomb keeps the carrier's velocity.
    ObjBody* src = ((ObjBody*)(p->frame));
    wv->vel = src->vel;
    wv->scale[0] = p->size[0];
    wv->pos.x = wv->vel.x * 1.0f / 30.0f + src->frame.pos.x;
    wv->pos.y = wv->vel.y * 1.0f / 30.0f + src->frame.pos.y;
    wv->pos.z = wv->vel.z * 1.0f / 30.0f + src->frame.pos.z;
    wv->sprite[1] = wv->sprite[0];
    wv->sprite[2] = wv->sprite[0];
    wv->trail[0] = wv->pos;
    wv->trail[1] = wv->pos;
    wv->scale[1] = wv->scale[0];
    wv->scale[2] = wv->scale[0];
    wv->sprite[1].rgba[3] = 0xc0;
    wv->sprite[2].rgba[3] = 0x60;
    wv->sprite[1].width = wv->sprite[0].width * 1.1f;
    wv->sprite[1].height = wv->sprite[0].height * 1.1f;
    wv->sprite[2].width = wv->sprite[0].width * 1.2f;
    wv->sprite[2].height = wv->sprite[0].height * 1.2f;
    wv->damage = p->damage;
    wv->ownerId = p->ownerId;
    wv->age = 0.0f;
    wv->type = (u8)p->type;
    wv->radius = 2.5f;
    wv->exploded = 0;
    List_Insert(g_ObjListIds[OBJLIST_SHOTS_B], obj);
}

static void Bomb_Update(GameObj* obj, BombVars* v, f32 dt)
{
    v->pos.x = v->vel.x * dt + v->pos.x;
    v->pos.y = v->vel.y * dt + v->pos.y;
    v->pos.z = v->vel.z * dt + v->pos.z;
    HalVec3 d;
    d.x = v->trail[0].x - v->pos.x;
    d.y = v->trail[0].y - v->pos.y;
    d.z = v->trail[0].z - v->pos.z;
    v->trail[0].x = d.x * 0.1f + v->pos.x;
    v->trail[0].y = d.y * 0.1f + v->pos.y;
    v->trail[0].z = d.z * 0.1f + v->pos.z;
    d.x = v->trail[1].x - v->trail[0].x;
    d.y = v->trail[1].y - v->trail[0].y;
    d.z = v->trail[1].z - v->trail[0].z;
    v->trail[1].x = d.x * 0.1f + v->trail[0].x;
    v->trail[1].y = d.y * 0.1f + v->trail[0].y;
    v->trail[1].z = d.z * 0.1f + v->trail[0].z;
    v->vel.y = 12.0f * dt + v->vel.y;   // gravity

    ObjBody body;
    body.frame.pos = v->pos;
    body.vel = v->vel;
    body.frame.up.x = 0.0f;
    body.frame.up.y = 0.0f;
    body.frame.up.z = 0.0f;
    body.frame.fwd.x = 0.0f;
    body.frame.fwd.y = 0.0f;
    body.frame.fwd.z = 1.0f;
    WorldHit hit;
    u16 ignore = !(v->age >= 1.0f) ? v->ownerId : NODE_NIL;
    u16 hitId = Weapon_FindTargetAhead(&body, dt, ignore, g_ObjListIds[OBJLIST_SOLID], &hit);
    if (hitId != NODE_NIL) {
        if (!g_InFrontend && v->ownerId == Player_GetObjId(0))
            g_PlayerHitCount = g_PlayerHitCount + 1;
        ObjHitMsg m;
        m.sourceId = (s16)obj->id;
        m.shooterId = v->ownerId;
        m.type = v->type;
        m.damage = v->damage;
        m.pos = &hit.pos.x;
        msg_SendToList(hitId, MSG_HIT, &m);
        v->exploded = 1;
    } else {
        // Ground: quirk as for the lasers, "height <= y" is a hit (y points down).
        f32 h = World_GetHeight(v->pos.x, v->pos.z, g_HeightCache, NULL);
        if (h > v->pos.y)
            return;
        v->pos.y = h;
        if (World_GetSurfaceType(v->pos.x, v->pos.z, g_HeightCache) == SURFACE_WATER)
            Sfx_SpawnWaterSplash(&v->pos, 0.6f, 1.2f, 1.0f, 2.0f, 0.5f);
    }
    if (v->radius > 0.0f)
        Bomb_DamageArea(v, hitId);
    v->exploded = 1;
    Obj_Delete(obj->id);
}

// MSG_DRAW: the bomb and its trail are camera-relative sprites (* 256) pushed on the view's
// sprite list (DrawMsgArgs.overlay).
static void Bomb_Draw(BombVars* v, DrawMsgArgs* args)
{
    if (!(u8)hal_SphereInView(args->view, NULL, &v->pos, 0.5f, NULL))
        return;
    const HalVec3* cam = &args->camera.pos;
    ViewSprite** head = (ViewSprite**)&args->overlay->prims;
    ViewSprite* s = &v->sprite[0];
    s->x = (s16)(s32)((v->pos.x - cam->x) * 256.0f);
    s->y = (s16)(s32)((v->pos.y - cam->y) * 256.0f);
    s->z = (s16)(s32)((v->pos.z - cam->z) * 256.0f);
    s->next = *head;
    if (s->next)
        s->next->prev = s;
    s->prev = NULL;
    *head = s;
    for (s32 i = 0; i < 2; i++) {
        s = &v->sprite[i + 1];
        s->x = (s16)(s32)((v->trail[i].x - cam->x) * 256.0f);
        s->y = (s16)(s32)((v->trail[i].y - cam->y) * 256.0f);
        s->z = (s16)(s32)((v->trail[i].z - cam->z) * 256.0f);
        s->next = *head;
        if (s->next)
            s->next->prev = s;
        s->prev = NULL;
        *head = s;
    }
}

// 0x004c56d3
s32 __cdecl Bomb_Handler(GameObj* obj, s16 msg, void* data)
{
    BombVars* v = ((BombVars*)(obj->data));
    switch ((u16)msg) {
    case MSG_CREATE:
        Bomb_Create(obj, ((ProjectileParams*)(data)));
        break;
    case MSG_DESTROY:
        // gsys_malloc'd memory is not freed here.
        if (v->exploded) {
            HalVec3 zero = { 0.0f, 0.0f, 0.0f };
            Sfx_SpawnBigExplosion(&v->pos, 1.0f);
            sndAddEmitter(NULL, &v->pos, &zero, 24.0f, 0.4f, 0, v->type == SHOT_BOMB ? 0x21 : 0x6e, 0x78, 0x50);
        }
        break;
    case MSG_UPDATE:
        Bomb_Update(obj, v, *((f32*)(data)));
        return 1;
    case MSG_DRAW:
        Bomb_Draw(v, data);
        break;
    case MSG_MODIFY_SHOT: {
        LaserModifyMsg* m = ((LaserModifyMsg*)(data));
        if (m->kind == SHOTMOD_DAMAGE) {
            f32 dmg = (f32)v->damage * m->value;
            if (dmg > 65535.0f)
                dmg = 65535.0f;
            v->damage = (u16)(s32)dmg;
        } else if (m->kind == SHOTMOD_RADIUS) {
            v->radius = m->value;
        }
        break;
    }
    case MSG_QUERY:
        ((u16*)(data))[1] = SHOTCLASS_BOMB;
        return 1;
    }
    return 1;
}
RE_HOOK(0x004C56D3, Bomb_Handler);

// ---------------------------------------------------------------------------------------------
// Set-up (0x004c6313..0x004c64e4).


RE_FUNC(0x0046C343, u16, __cdecl, Texture_LoadResource, (const char* resName, const char* texName, u16 flags));
RE_FUNC(0x0046FA6C, void*, __cdecl, Model_LoadPackage, (const char* path, void* mask, u32 flags, u32 size));
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (const char* name));
RE_FUNC(0x00586E60, s32, __stdcall, gsys_LoadResource, (u32 thread, u16* asyncStatus, s32 group, const char* name,
        u16 flags));
RE_FUNC(0x00587500, u8, __stdcall, gsys_GetData, (u32 thread, u16* asyncStatus, s32 slot, u32 offset, u32 length,
        void* dest));
RE_FUNC(0x005872D0, u8, __stdcall, gsys_UnloadResource, (u32 thread, s32 slot));

// 0x004c6313
void __cdecl Bomb_LoadSprite(void)
{
    g_BombSpriteId = Texture_LoadResource("weapon_spr/tie_bomb", NULL, 0);
}
RE_HOOK(0x004C6313, Bomb_LoadSprite);

// 0x004c632f: level start. Loads the "weapons" model package and the projectile models (their
// first object's node gets flag 0x10000 [I]), the bomb sprite, the explosion textures, the
// 256-entry RGBA light palette "lights_PAL", the damage table "weapon_info", and frees the
// laser and missile sound slots.
void __cdecl Weapons_Init(void)
{
    Model_LoadPackage("weapons", NULL, 0, 0);
    for (s32 i = 0; i < 15; i++) {
        if (g_ProjectileModelNames[i]) {
            g_LaserModels[i] = Model_FindPooledDef((char*)g_ProjectileModelNames[i]);
            ((ModelDef*)g_LaserModels[i])->root->objects->flags |= HALOBJ_NOFOG;
        } else {
            g_LaserModels[i] = NULL;
        }
    }
    Bomb_LoadSprite();
    Explosion_LoadTextures();
    wpn_explo_colors = gsys_malloc(0x400, 0);
    if (!wpn_explo_colors)
        Assert_Fail("wpn_explo_colors != NULL", kWeaponsFile, 0x543);
    s32 slot = gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, "lights_PAL", 1);
    gsys_GetData(g_GameThreadId, NULL, slot, 0, 0x400, wpn_explo_colors);
    gsys_UnloadResource(g_GameThreadId, slot);
    for (s32 i = 0; i < 4; i++)
        g_LaserEmitterFree[i] = (u8)i;
    g_LaserEmitterCount = 4;
    Missile_InitSlots();
    WeaponPowerTab = (u16*)Data_Load("weapon_info");
    if (!WeaponPowerTab)
        Assert_Fail("WeaponPowerTab != NULL", kWeaponsFile, 0x554);
    g_ScriptValue = 0.5f;
    g_LaserProbePhase = 0;
}
RE_HOOK(0x004C632F, Weapons_Init);

// 0x004c64c8
void __cdecl Weapons_Shutdown(void)
{
    gsys_free(WeaponPowerTab);
    gsys_free(wpn_explo_colors);
}
RE_HOOK(0x004C64C8, Weapons_Shutdown);

RE_VAR_DATA(0x00601CE0, 0x3c, const char*[15], g_ProjectileModelNames,
{
    "red_laser", "red_laser", "green_laser", "red_laser", "green_laser", "red_laser", "red_laser",
    NULL, NULL, NULL, "i_missile", "i_missile", "ion_laser", "ph_torp", "i_missile",
});
