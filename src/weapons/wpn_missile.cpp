// Missiles and torpedoes (src/weapons/wpn_missile.c, 0x004c6630..). Decompiled from
// ROGUE SQUADRON.EXE v1.0 and checked against the disassembly. See docs/sim.md "Weapons".
#include "simulation/weapons.h"

static const char kMissileFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\wpn_missile.c";

// MSG 10 data for missiles [I].
struct MissileModifyMsg {
    s16 kind;           // +0x00 0 target, 1 scale damage, 3 turn rate + damage, 4 homing delay, 5 flag
    u16 targetId;       // +0x02 kind 0
    f32 unk_04;         // +0x04 kind 0 -> unk_64
    f32 maxActiveTime;  // +0x08 kind 0: burn time (0 = 12 s), must be >= 0
    f32 turnRate;       // +0x0c kind 0: used when > 0
    f32 unk_10;         // +0x10 kind 0: unk_68 when >= 0
    u8 mode;            // +0x14 kind 0
    u8 pad_15[3];
    f32 value;          // +0x18 kinds 1, 3, 4
};

static inline void* Missile_Emitter(u8 slot)
{
    return g_MissileEmitters + slot * 0x44;
}

static inline void Missile_ReleaseEmitter(MissileVars* v)
{
    sndRemoveEmitter(Missile_Emitter(v->soundSlot));
    g_MissileEmitterFree[g_MissileEmitterCount] = v->soundSlot;
    g_MissileEmitterCount = g_MissileEmitterCount + 1;
}

static void Missile_Create(GameObj* obj, MissileVars* v, ProjectileParams* p)
{
    if (obj->flags & OBJF_SMALL_MEM)
        Assert_Fail("sizeof(MISSILE_VARS) <= OBJ_UMEM_SMALL_SIZE", kMissileFile, 0x1d5);
    v->inst = Model_CreateInst(g_ProjectileModelNames[p->type]);
    if (!v->inst)
        Assert_Fail("mv->inst != NULL", kMissileFile, 0x1d8);
    v->inst->lodDist = g_MissileLod;
    obj->frame = &v->body.frame;
    obj->inst = v->inst;
    ObjFrame* src = p->frame;
    v->scale.x = p->size[0];
    v->scale.y = p->size[1];
    v->scale.z = p->size[2];
    v->body.frame.fwd = src->fwd;
    v->body.frame.up = src->up;
    v->body.vel.x = src->fwd.x * p->speed;
    v->body.vel.y = src->fwd.y * p->speed;
    v->body.vel.z = src->fwd.z * p->speed;
    // Start one frame ahead, pushed forward by the model length (def +0x48 squared [I]) * scale.z.
    f32 ahead = (f32)(crt_sqrt((double)*reinterpret_cast<f32*>(static_cast<u8*>(v->inst->def) + 0x48)) *
                      v->scale.z);
    v->body.frame.pos.x = src->fwd.x * ahead + src->pos.x + v->body.vel.x * 1.0f / 30.0f;
    v->body.frame.pos.y = src->fwd.y * ahead + src->pos.y + v->body.vel.y * 1.0f / 30.0f;
    v->body.frame.pos.z = src->fwd.z * ahead + src->pos.z + v->body.vel.z * 1.0f / 30.0f;
    v->speed = hal_VecLength(&v->body.vel);
    v->unk_5c = 0.0f;
    v->damage = p->damage;
    v->ownerId = p->ownerId;
    v->age = 0.0f;
    v->homeDelay = 0.2f;
    v->type = (s16)p->type;
    v->hasTarget = 0;
    v->homing = 0;
    v->targetList = 0xffff;
    v->burnedOut = 0;
    v->unk_60 = 0.0f;
    v->unk_64 = 0.0f;
    v->mode = 1;
    if (v->type == 0xe) {
        v->burnTime = 0.2f;
        v->splits = 1;
    } else {
        v->burnTime = 3.0f;
        v->splits = 0;
    }
    if (g_AudioDataStatic)
        v->burnTime = 0.8f;
    v->unk_c2 = 0;
    v->unk_c3 = 0;
    v->unk_68 = 5.0f;
    v->turnRate = 5.0f;
    v->targetIsPlayer = 0;
    v->unk_74 = 0.0f;
    v->soundSlot = 0xff;
    v->soundOn = 0;

    DLightParams lp;
    lp.pos = v->body.frame.pos;
    lp.radius = 1.3f;
    lp.palette = g_LightPalette;
    lp.colour = g_LaserLightColour[v->type];
    lp.colour2 = (u8)(g_LaserLightColour[v->type] + 0x10);
    lp.fadeTime = 60.0f;
    lp.flags = 0x100;
    v->lightId = Obj_Create(reinterpret_cast<void*>(Shockwave_Handler), &lp, 2, (s8)(obj->priority + 10));

    u8* colours;
    switch (v->type) {
    case 10: case 0xe:
        colours = g_ParticleColours + 0x140;
        List_Insert(g_ObjListIds[3], obj);
        break;
    case 0xd:
        colours = g_ParticleColours + 0x180;
        List_Insert(g_ObjListIds[3], obj);
        // The player's upgraded torpedo (secondary state 8 [I]) gets its own colours.
        if ((u16)p->ownerId == Player_GetObjId(0) && Player_GetUnk290(0) == 8) {
            colours = g_ParticleColours + 0x1a0;
            if (v->lightId != 0xffff) {
                lp.palette = g_LightPalette;
                lp.colour = 0x30;
                lp.colour2 = 0x40;
                lp.fadeTime = 60.0f;
                lp.flags = 0x102;
                msg_SendToList(v->lightId, 0x1000, &lp);
            }
        }
        break;
    default:
        colours = g_ParticleColours + 0x160;
        List_Insert(g_ObjListIds[4], obj);
        break;
    }
    // Missiles can be shot down: they are in the target class 0xe.
    List_Insert(g_ObjListIds[0xe], obj);
    HalVec3 offset;
    offset.y = 0.0f;
    offset.x = offset.y;
    offset.z = -0.1f;
    v->trailId = Sfx_CreateTrail(obj->id, 0.03f, 0xc, &offset, colours, 0, 1);
}

static void Missile_Destroy(MissileVars* v)
{
    if (v->lightId != 0xffff)
        Obj_Delete(v->lightId);
    Missile_StopSound(v);
    if (v->soundSlot != 0xff)
        Missile_ReleaseEmitter(v);
    if (v->homing == 1 && v->targetList != 0xffff && List_First(v->targetList, nullptr) != 0xffff)
        Node_Remove(v->targetNode, Obj_Get(v->targetNode));
    Model_FreeInst(v->inst);
}

// MSG_UPDATE.
static void Missile_Update(GameObj* obj, MissileVars* v, f32 dt)
{
    v->age = v->age + dt;
    if (v->age >= v->homeDelay && v->hasTarget == 1)
        v->homing = 1;
    if (v->burnedOut == 0) {
        if (v->age >= v->burnTime) {
            v->burnedOut = 1;
            v->unk_5c = 0.0f;
            Missile_StopSound(v);
            if ((u16)v->trailId != 0xffff)
                Sfx_KillTrail(v->trailId);
            if (v->splits) {
                Missile_Split(v, dt);
                Obj_Delete(obj->id);
                return;
            }
        }
        bool steered = false;
        if (v->homing != 0 && v->targetList != 0xffff) {
            u16 id = List_First(v->targetList, nullptr);
            if (id == 0xffff) {
                v->homing = 0;
            } else {
                GameObj* target = Obj_Get(id);
                if (target->inst) {
                    ObjBody aim = *static_cast<ObjBody*>(target->frame);
                    Object_GetCenter(target->inst, &aim.frame.pos);
                    Missile_Steer(v, &aim, dt);
                } else {
                    if (!target->frame)
                        Assert_Fail("obj->common != NULL", kMissileFile, 0x2ae);
                    Missile_Steer(v, static_cast<ObjBody*>(target->frame), dt);
                }
                steered = true;
            }
        }
        if (!steered) {
            v->body.frame.pos.x = v->body.vel.x * dt + v->body.frame.pos.x;
            v->body.frame.pos.y = v->body.vel.y * dt + v->body.frame.pos.y;
            v->body.frame.pos.z = v->body.vel.z * dt + v->body.frame.pos.z;
        }
        WorldHit hit;
        u16 ignore = !(v->age >= 1.0f) ? v->ownerId : 0xffff;
        u16 hitId = Weapon_FindTargetNear(&v->body, obj->id, dt, ignore, g_ObjListIds[0xe], &hit);
        if (hitId != 0xffff) {
            if (v->ownerId == Player_GetObjId(0))
                g_PlayerHitCount = g_PlayerHitCount + 1;
            ObjHitMsg m;
            m.sourceId = (s16)obj->id;
            m.unk_02 = v->ownerId;
            m.type = (u16)v->type;
            m.damage = v->damage;
            m.pos = &hit.pos.x;
            msg_SendToList(hitId, MSG_HIT, &m);
            if ((u16)m.sourceId == 0xffff)
                goto explode;   // the target took it
        }
    } else {
        Missile_Turn(v, dt);
    }
    {
        // Ground: quirk as for the lasers, "height <= y" is a hit (y points down).
        f32 h = World_GetHeight(v->body.frame.pos.x, v->body.frame.pos.z, g_HeightCache, nullptr);
        if (!(h > v->body.frame.pos.y)) {
            v->body.frame.pos.y = h;
            goto explode;
        }
    }
    if (v->lightId != 0xffff) {
        DLightParams lp;   // only pos, radius and flags (1: move)
        lp.pos = v->body.frame.pos;
        lp.radius = 1.3f;
        lp.flags = 1;
        msg_SendToList(v->lightId, 0x1000, &lp);
    }
    {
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
                snd3d_SetEmitter(Missile_Emitter(v->soundSlot), &v->body.frame.pos, &v->body.vel, 0x50);
            } else {
                Missile_ReleaseEmitter(v);
                v->soundSlot = 0xff;
            }
        } else if (g_MissileEmitterCount > 0 && !(dist2 >= 2.25f)) {
            g_MissileEmitterCount = g_MissileEmitterCount - 1;
            v->soundSlot = g_MissileEmitterFree[g_MissileEmitterCount];
            sndAddEmitterEx(Missile_Emitter(v->soundSlot), &v->body.frame.pos, &v->body.vel, 1.5f, 0.5f, 0xf,
                            0x33, 0xa, 0x50, 0x14);
        }
    }
    return;

explode:
    HalVec3 zero;
    zero.x = 0.0f;
    zero.y = 0.0f;
    zero.z = 0.0f;
    Explosion_SpawnSmall(&v->body.frame.pos);
    sndAddEmitter(nullptr, &v->body.frame.pos, &zero, 24.0f, 0.5f, 0, 0x21, 0x7d, 0x50);
    Shockwave_Spawn(&v->body.frame.pos);
    Obj_Delete(obj->id);
}

static void Missile_ScaleDamage(MissileVars* v, f32 factor)
{
    f32 dmg = (f32)v->damage * factor;
    if (dmg > 65535.0f)
        dmg = 65535.0f;
    v->damage = (u16)(s32)dmg;
}

// MSG 10. Returns 0 when the handler returns at once (it returns 1 either way).
static void Missile_Modify(GameObj* obj, MissileVars* v, MissileModifyMsg* m)
{
    switch (m->kind) {
    case 0:
        if (v->type == 0xe) {
            v->unk_c3 = 1;   // cluster missiles pass the target to their parts [I]
            return;
        }
        if (m->targetId == 0xffff)
            return;
        if (v->targetList == 0xffff)
            v->targetList = List_Create(obj);
        if (v->targetList == 0xffff)
            return;
        v->targetNode = List_Insert(v->targetList, Obj_Get(m->targetId));
        if (v->targetNode == 0xffff)
            return;
        v->hasTarget = 1;
        v->unk_64 = m->unk_04;
        if (!(m->maxActiveTime >= 0.0f))
            Assert_Fail("mc->MaxActiveTime >= 0.0f", kMissileFile, 0x33f);
        if (!(m->maxActiveTime == 0.0f || m->maxActiveTime != m->maxActiveTime))
            v->burnTime = m->maxActiveTime;
        else
            v->burnTime = 12.0f;
        if (m->mode == 0 || m->mode == 1)
            v->mode = m->mode;
        else
            v->mode = 1;
        if (m->turnRate > 0.0f)
            v->turnRate = m->turnRate;
        if (m->unk_10 >= 0.0f)
            v->unk_68 = m->unk_10;
        if (m->targetId == Player_GetObjId(0))
            v->targetIsPlayer = 1;
        break;
    case 3:
        v->turnRate = m->value;
        // fall through
    case 1:
        Missile_ScaleDamage(v, m->value);
        break;
    case 4:
        v->homeDelay = m->value;
        break;
    case 5:
        v->unk_c2 = 1;
        break;
    }
}

// 0x004c6630
s32 __cdecl Missile_Handler(GameObj* obj, s16 msg, void* data)
{
    MissileVars* v = static_cast<MissileVars*>(obj->mem);
    switch ((u16)msg) {
    case MSG_CREATE:
        Missile_Create(obj, v, static_cast<ProjectileParams*>(data));
        break;
    case MSG_DESTROY:
        Missile_Destroy(v);
        break;
    case MSG_UPDATE:
        Missile_Update(obj, v, *static_cast<f32*>(data));
        return 1;
    case MSG_DRAW:
        Frame_ToMatrixScaled(reinterpret_cast<HalMatrix*>(reinterpret_cast<u8*>(v->inst) + 0x28), &v->body.frame,
                             &v->scale);
        Model_Draw(*static_cast<void**>(data), v->inst, &v->body.frame, 1.0f);
        if (v->soundOn)
            snd3d_SetEmitter(v->emitter, &v->body.frame.pos, &v->body.vel, 0x28);
        break;
    case MSG_HIT: {
        // Only type 11 missiles can be shot down. Quirk: the sound's direction is its position.
        if (v->type != 0xb)
            return 1;
        ObjHitMsg* hit = static_cast<ObjHitMsg*>(data);
        if (hit->pos)
            Explosion_Spawn(reinterpret_cast<HalVec3*>(hit->pos), 0.4f);
        sndAddEmitter(nullptr, &v->body.frame.pos, &v->body.frame.pos, 20.0f, 0.4f, 0, 0x22, 0x78, 0x50);
        if ((u16)hit->sourceId != 0xffff)
            Obj_Delete((u16)hit->sourceId);
        Obj_Delete(obj->id);
        return 1;
    }
    case 10:
        Missile_Modify(obj, v, static_cast<MissileModifyMsg*>(data));
        return 1;
    case 0xb: {
        // Class query.
        u16* reply = static_cast<u16*>(data);
        switch (v->type) {
        case 10: case 0xb: reply[1] = 0x1002; break;
        case 0xd: reply[1] = 0x1003; break;
        case 0xe: reply[1] = 0x1004; break;
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x004C6630, Missile_Handler);
