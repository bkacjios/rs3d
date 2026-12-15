// Projectile spawning (src/weapons/weapons.c, 0x004c3d33..). Decompiled from ROGUE SQUADRON.EXE
// v1.0 and checked against the disassembly. See docs/sim.md "Weapons".
#include "simulation/weapons.h"

// Damage per difficulty (u16[4] blocks): +0x00 default, +0x08 type 6, +0x10 bombs (8, 9),
// +0x18 missiles (10, 11, 14), +0x20 type 12, +0x28 type 13, +0x38 default for player 0's shots.
#define g_WeaponDamage    RE_GLOBAL(0x0064C478, u16*)
#define g_AudioDataStatic RE_GLOBAL(0x007041CF, u8)    // audio g_audioDataStatic; when set no shot is counted
#define g_PlayerShotCount RE_GLOBAL(0x007041D4, s32)   // shots fired by player 0 (mission stats) [I]

RE_FUNC(0x0048AEEF, void, __cdecl, Speech_Stub, (s32 id));   // empty; called with 0xfa
RE_FUNC(0x004C56D3, s32, __cdecl, Bomb_Handler, (GameObj* obj, s16 msg, void* data));
RE_FUNC(0x004C6630, s32, __cdecl, Missile_Handler, (GameObj* obj, s16 msg, void* data));

static inline u16 Weapon_Damage(u32 offset)
{
    return *reinterpret_cast<u16*>(reinterpret_cast<u8*>(g_WeaponDamage) + offset + g_Difficulty * 2);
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

// 0x004c3d33: creates a projectile object and returns its id (the original returns it in AX).
// Types: 0 player laser, 1, 4, 5 lasers (other priorities), 8, 9 bombs, 10, 11, 13, 14
// missiles, 12 charged blast (laser handler), others lasers. damage = table * damageScale.
s32 __cdecl Weapon_Fire(s32 type, s16 ownerId, ObjFrame* frame, const f32* params, u16 flags, f32 speed,
                        f32 damageScale)
{
    ProjectileParams p;
    if (!g_AudioDataStatic && (u16)ownerId == Player_GetObjId(0))
        g_PlayerShotCount = g_PlayerShotCount + 1;
    p.speed = speed;
    p.frame = frame;
    p.type = type;
    p.ownerId = ownerId;
    p.flags = flags;

    bool generic = false;   // default damage, size from params
    switch (type) {
    case 2: case 3: case 4: case 5:
        if (!g_AudioDataStatic)
            Speech_Stub(0xfa);
        generic = true;
        break;
    case 6:
        if (!g_AudioDataStatic)
            Speech_Stub(0xfa);
        Weapon_ScaleParams(&p, params);
        p.damage = Weapon_Damage(0x08);
        break;
    case 9:
        if (!g_AudioDataStatic)
            Speech_Stub(0xfa);
        // fall through
    case 8:
        p.damage = Weapon_Damage(0x10);
        Weapon_SetSize(&p, 0.1f);
        break;
    case 11:
        if (!g_AudioDataStatic)
            Speech_Stub(0xfa);
        // fall through
    case 10:
        p.damage = Weapon_Damage(0x18);
        Weapon_SetSize(&p, 0.25f);
        break;
    case 12:
        p.damage = Weapon_Damage(0x20);
        if (params)
            Weapon_ScaleParams(&p, params);
        else
            Weapon_SetSize(&p, 0.25f);
        break;
    case 13:
        p.damage = Weapon_Damage(0x28);
        Weapon_SetSize(&p, 0.25f);
        break;
    case 14:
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

    u16 id;
    switch (type) {
    case 1:
        id = Obj_Create(reinterpret_cast<void*>(Laser_Handler), &p, 4, 0x23);
        break;
    case 4: case 5:
        id = Obj_Create(reinterpret_cast<void*>(Laser_Handler), &p, 4, 0xc);
        break;
    case 8:
        id = Obj_Create(reinterpret_cast<void*>(Bomb_Handler), &p, 4, 0x23);
        break;
    case 9:
        id = Obj_Create(reinterpret_cast<void*>(Bomb_Handler), &p, 4, 0xc);
        break;
    case 10: case 13: case 14:
        id = Obj_Create(reinterpret_cast<void*>(Missile_Handler), &p, 2, 0x23);
        break;
    case 11:
        id = Obj_Create(reinterpret_cast<void*>(Missile_Handler), &p, 2, 0xc);
        break;
    case 12:
        id = Obj_Create(reinterpret_cast<void*>(Laser_Handler), &p, 2, 0x23);
        break;
    default:
        // The player's laser (type 0) is created ahead of the AI shots.
        id = Obj_Create(reinterpret_cast<void*>(Laser_Handler), &p, 2, type != 0 ? 0xc : 0x23);
        break;
    }
    if (id == 0xffff)
        Assert_Fail("tmp_id != NODE_NIL", "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c", 0x500);
    return id;
}
RE_HOOK(0x004C3D33, Weapon_Fire);

// ---------------------------------------------------------------------------------------------
// Laser bolts (types 0..7, 12): 0x004c418f Laser_Handler, 0x004c546f Laser_Home.

static const char kWeaponsFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c";

static inline void* Laser_Emitter(u8 slot)
{
    return g_LaserEmitters + slot * 0x44;
}

// Gives the bolt's MusyX emitter back to the free stack.
static inline void Laser_ReleaseEmitter(LaserVars* v)
{
    sndRemoveEmitter(Laser_Emitter(v->soundSlot));
    g_LaserEmitterFree[g_LaserEmitterCount] = v->soundSlot;
    g_LaserEmitterCount = g_LaserEmitterCount + 1;
}

static inline bool Laser_IsHoming(u32 type)
{
    return type == 4 || type == 5 || type == 1;
}

// Sweep test ahead of the bolt: 3.5 frames of travel. During its first second the bolt cannot
// hit its owner.
static u16 Laser_Probe(LaserVars* v, f32 dt, WorldHit* hit)
{
    f32 lead = dt * 3.5f;
    u16 ignore = !(v->age >= 1.0f) ? v->ownerId : 0xffff;
    return Weapon_FindTargetAhead(&v->body, lead, ignore, g_ObjListIds[0xe], hit);
}

// 0x004c546f: turns a homing bolt toward its target by at most homeRate * 30 * dt degrees;
// homing stops when the target is gone or the bolt leaves the cone around homeDir.
void __cdecl Laser_Home(LaserVars* v, f32 dt)
{
    if (v->homing != 1)
        return;
    u16 id = List_First(v->targetList, nullptr);
    if (id == 0xffff) {
        v->homing = 0;
        return;
    }
    GameObj* target = Obj_Get(id);
    ObjBody aim = *static_cast<ObjBody*>(target->frame);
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
    LaserVars* v = static_cast<LaserVars*>(obj->mem);
    u16 player = Player_GetObjId(0);
    // Every third bolt starts in hit-test phase 1 or 2 (see MSG_UPDATE).
    if (g_LaserProbePhase == 1)
        obj->flags |= 0x200;
    else if (g_LaserProbePhase == 2)
        obj->flags |= 0x400;
    g_LaserProbePhase = (u8)((g_LaserProbePhase + 1) % 3);

    p->type &= LASER_TYPE_MASK;   // written back into the caller's record
    if (p->type == 1 || (p->type > 3 && p->type <= 5)) {
        // Homing bolts need more than the object's memory block. MSG_DESTROY never frees it.
        obj->mem = gsys_malloc(sizeof(LaserVars), 0);
        v = static_cast<LaserVars*>(obj->mem);
        if (!obj->mem)
            Assert_Fail("obj->data != NULL", kWeaponsFile, 0x148);
    } else if (obj->flags & OBJF_SMALL_MEM) {
        Assert_Fail("sizeof(LASER_VARS) <= OBJ_UMEM_SMALL_SIZE", kWeaponsFile, 0x14b);
    }
    Model_CreateSingleInst(g_LaserModels[p->type], v);
    ModelInst* inst = reinterpret_cast<ModelInst*>(v->inst);
    inst->lodDist = (u16)p->ownerId == player ? g_LaserLodPlayer : g_LaserLodOther;

    v->body = *reinterpret_cast<ObjBody*>(p->frame);
    v->body.vel.x = v->body.frame.fwd.x * p->speed;
    v->body.vel.y = v->body.frame.fwd.y * p->speed;
    v->body.vel.z = v->body.frame.fwd.z * p->speed;
    v->size.x = p->size[0];
    v->size.y = p->size[1];
    v->size.z = p->size[2];
    obj->frame = &v->body.frame;
    // Start one frame (1/30 s) ahead, pushed forward by the model length (def +0x48 holds its
    // square [I]) times the z scale.
    f32 ahead = (f32)(crt_sqrt((double)*reinterpret_cast<f32*>(static_cast<u8*>(inst->def) + 0x48)) *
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
    case 1: case 4: case 5:
        v->targetList = 0xffff;
        v->homing = 0;
        v->homeSpeed = p->speed;
        // fall through
    case 2: case 3: case 6:
        List_Insert(g_ObjListIds[4], obj);
        break;
    default:
        List_Insert(g_ObjListIds[3], obj);
        break;
    }
    if (g_CurrentLevel == 10)
        p->flags = 0;
    if ((s16)p->flags == 0) {
        v->lightId = 0xffff;
    } else if (v->ownerId == player || hal_VecDot(&g_LaserWorldUp, &v->body.frame.fwd) > -0.17364810f) {
        // A dynamic light follows the bolt (not for AI shots aimed more than 10 degrees down).
        DLightParams lp;
        lp.pos = v->body.frame.pos;
        lp.radius = 1.3f;
        lp.palette = g_LightPalette;
        lp.colour = g_LaserLightColour[v->type];
        lp.colour2 = (u8)(g_LaserLightColour[v->type] + 0x10);
        lp.fadeTime = 60.0f;
        lp.flags = 0x100;
        v->lightId = Obj_Create(reinterpret_cast<void*>(Shockwave_Handler), &lp, 2, (s8)(obj->priority + 10));
    } else {
        // Ask the owner for its class (MSG 0xb); class 0xd gets a ground flash instead.
        s16 query[2] = { -1, -1 };
        msg_SendToList(v->ownerId, 0xb, query);
        if (query[1] == 0xd)
            Shockwave_SpawnType(&v->body.frame.pos, (s8)0xb0);
        v->lightId = 0xffff;
    }
}

static void Laser_Destroy(LaserVars* v)
{
    u32 t = v->type & LASER_TYPE_MASK;
    if ((t == 1 || (t > 3 && t <= 5)) && v->targetList != 0xffff &&
        List_First(v->targetList, nullptr) != 0xffff)
        Node_Remove(v->targetNode, Obj_Get(v->targetNode));
    if (v->lightId != 0xffff)
        Obj_Delete(v->lightId);
    if (v->soundSlot != 0xff)
        Laser_ReleaseEmitter(v);
}

// MSG_UPDATE. Returns after deleting the object.
static void Laser_Update(GameObj* obj, LaserVars* v, f32* dtp)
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
        if (v->lightId != 0xffff) {
            Obj_Delete(v->lightId);
            v->lightId = 0xffff;
        }
        v->size.z = v->size.z - 0.2f;
        if (v->damage > 1)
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
        if (phase == 0 && (obj->flags & 0x600) == 0) {
            hitId = Laser_Probe(v, *dtp, &hit);
            if (hitId != 0xffff && hit.unk_18 > 0.34f) {
                hitId = 0xffff;
                if (hit.unk_18 > 0.67f)
                    obj->flags |= 0x400;
                else
                    obj->flags |= 0x200;
            }
        } else if (phase == 1 && (obj->flags & 0x600) == 0x200) {
            hitId = Laser_Probe(v, *dtp, &hit);
            if (hitId != 0xffff && hit.unk_18 > 0.34f) {
                hitId = 0xffff;
                if (hit.unk_18 > 0.67f) {
                    obj->flags &= 0xf9ff;
                } else {
                    obj->flags &= 0xfdff;
                    obj->flags |= 0x400;
                }
            }
        } else if (phase == 2 && (obj->flags & 0x600) == 0x400) {
            hitId = Laser_Probe(v, *dtp, &hit);
            if (hitId != 0xffff && hit.unk_18 > 0.34f) {
                hitId = 0xffff;
                if (hit.unk_18 > 0.67f) {
                    obj->flags |= 0x200;
                    obj->flags &= 0xfbff;
                } else {
                    obj->flags &= 0xf9ff;
                }
            }
        } else {
            hitId = 0xffff;
        }
        if (hitId != 0xffff) {
            if (v->ownerId == Player_GetObjId(0))
                g_PlayerHitCount = g_PlayerHitCount + 1;
            ObjHitMsg m;
            m.sourceId = (s16)obj->id;
            m.unk_02 = v->ownerId;
            m.type = v->type & LASER_TYPE_MASK;
            m.damage = v->damage;
            m.pos = &hit.pos.x;
            msg_SendToList(hitId, MSG_HIT, &m);
            // The receiver clears sourceId when it took the hit.
            if ((u16)m.sourceId == 0xffff) {
                Explosion_SpawnSmall(&hit.pos);
                goto sound;
            }
        }
        // Terrain: quirk, the test is "ground height <= bolt y" (y points down).
        if (!(v->type & LASER_NO_GROUND))
            groundHit = !(World_GetHeight(v->body.frame.pos.x, v->body.frame.pos.z, g_HeightCache, nullptr) >
                          v->body.frame.pos.y);
    }
impact:
    if (groundHit) {
        tmp.x = v->body.frame.pos.x - v->body.vel.x * *dtp;
        tmp.y = v->body.frame.pos.y - v->body.vel.y * *dtp;
        tmp.z = v->body.frame.pos.z - v->body.vel.z * *dtp;
        waterImpact = (u8)Sfx_SpawnGroundImpact(&tmp, &v->body.frame.fwd, v->ownerId, 0);
    sound:
        tmp.x = 0.0f;
        tmp.y = 0.0f;
        tmp.z = 0.0f;
        if (!waterImpact)
            sndAddEmitter(nullptr, &v->body.frame.pos, &tmp, 24.0f, 0.5f, 0, 0xc, 0x78, 0x1e);
        else
            sndAddEmitter(nullptr, &v->body.frame.pos, &tmp, 18.0f, 0.5f, 0, 0x74, 0x78, 0x1e);
        Obj_Delete(obj->id);
        return;
    }

    if (Laser_IsHoming(v->type & LASER_TYPE_MASK))
        Laser_Home(v, *dtp);
    v->body.frame.pos.x = v->body.vel.x * *dtp + v->body.frame.pos.x;
    v->body.frame.pos.y = v->body.vel.y * *dtp + v->body.frame.pos.y;
    v->body.frame.pos.z = v->body.vel.z * *dtp + v->body.frame.pos.z;
    if (v->lightId != 0xffff) {
        DLightParams lp;   // only pos, radius and flags are set (flags 1: move)
        lp.pos = v->body.frame.pos;
        lp.radius = 1.3f;
        lp.flags = 1;
        msg_SendToList(v->lightId, 0x1000, &lp);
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

static void Laser_Modify(GameObj* obj, LaserVars* v, LaserModifyMsg* m)
{
    switch (m->kind) {
    case 0:
        // Home on targetId inside a cone of coneDeg around the current direction.
        if (!Laser_IsHoming(v->type & LASER_TYPE_MASK))
            break;
        v->homing = 0;
        if (m->targetId == 0xffff || m->coneDeg == 0.0f || m->coneDeg != m->coneDeg)
            break;
        if (v->targetList == 0xffff)
            v->targetList = List_Create(obj);
        if (v->targetList == 0xffff)
            break;
        v->targetNode = List_Insert(v->targetList, Obj_Get(m->targetId));
        if (v->targetNode == 0xffff)
            break;
        v->homing = 1;
        v->homeDir = v->body.frame.fwd;
        v->homeCone = (f32)crt_cos((double)(m->coneDeg * 0.017453292f));
        v->homeRate = m->turnRate;
        break;
    case 1: {
        f32 dmg = (f32)v->damage * m->value;
        if (dmg > 65535.0f)
            dmg = 65535.0f;
        v->damage = (u16)(s32)dmg;
        break;
    }
    case 2:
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
    LaserVars* v = static_cast<LaserVars*>(obj->mem);
    switch ((u16)msg) {
    case MSG_CREATE:
        Laser_Create(obj, static_cast<ProjectileParams*>(data));
        break;
    case MSG_DESTROY:
        Laser_Destroy(v);
        break;
    case MSG_UPDATE:
        Laser_Update(obj, v, static_cast<f32*>(data));
        break;
    case MSG_DRAW:
        Frame_ToMatrixScaled(reinterpret_cast<HalMatrix*>(v->inst + 0x28), &v->body.frame, &v->size);
        Model_Draw(*static_cast<void**>(data), reinterpret_cast<ModelInst*>(v->inst), &v->body.frame, 1.0f);
        break;
    case 10:
        Laser_Modify(obj, v, static_cast<LaserModifyMsg*>(data));
        break;
    case 0xb:
        // Class query: 0x1000 for bolts, 0x1001 for the charged blast (type 12).
        static_cast<u16*>(data)[1] = (u16)(((v->type & LASER_TYPE_MASK) == 0xc) + 0x1000);
        return 1;
    }
    return 1;
}
RE_HOOK(0x004C418F, Laser_Handler);
