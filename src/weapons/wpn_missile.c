// Missiles and torpedoes (src/weapons/wpn_missile.c, 0x004c6630..). Decompiled from
// ROGUE SQUADRON.EXE v1.0 and checked against the disassembly. See docs/sim.md "Weapons".
#include "weapons/weapons.h"
#include "main/viewport.h"
#include "main/sfx.h"
#include "ai/ai.h"
#include "craft/craft_fire.h"
#include "craft/craft_fn.h"
#include "main/frame_step.h"

// __fastcall: out = in / |in|, returns |in|.
RE_FUNC(0x00568AC0, f32, __fastcall, hal_VecNormalizeTo, (HalVec3* out, HalVec3* in));

static const char kMissileFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\wpn_missile.c";

// MSG_MODIFY_SHOT data for missiles [I].
typedef struct MissileModifyMsg MissileModifyMsg;
struct MissileModifyMsg {
    s16 kind;           // +0x00 SHOTMOD_*
    u16 targetId;       // +0x02 kind 0
    f32 steerInterval;  // +0x04 kind 0: seconds between steering turns
    f32 MaxActiveTime;  // +0x08 kind 0: burn time (0 = 12 s), must be >= 0
    f32 maxSpeed;       // +0x0c kind 0: used when > 0
    f32 turnRate;       // +0x10 kind 0: degrees per 1/30 s, used when >= 0
    u8 mode;            // +0x14 kind 0: avoidGround (0 or 1; other values give 1)
    u8 pad_15[3];
    f32 value;          // +0x18 kinds 1, 3, 4
};

RE_VAR_DEF(0x0064C608, 0x110, SND_EMITTER[4], g_MissileEmitters);
static inline SND_EMITTER* Missile_Emitter(u8 slot)
{
    return &g_MissileEmitters[slot];
}

static inline void Missile_ReleaseEmitter(MISSILE_VARS* v)
{
    sndRemoveEmitter(Missile_Emitter(v->soundSlot));
    g_MissileEmitterFree[g_MissileEmitterCount] = v->soundSlot;
    g_MissileEmitterCount = g_MissileEmitterCount + 1;
}

static void Missile_Create(GameObj* obj, MISSILE_VARS* mv, ProjectileParams* p)
{
    if (obj->flags & OBJF_SMALL_MEM)
        Assert_Fail("sizeof(MISSILE_VARS) <= OBJ_UMEM_SMALL_SIZE", kMissileFile, 0x1d5);
    mv->inst = Model_CreateInst(g_ProjectileModelNames[p->type]);
    if (!mv->inst)
        Assert_Fail("mv->inst != NULL", kMissileFile, 0x1d8);
    mv->inst->lodDist = g_MissileLod;
    obj->frame = &mv->body.frame;
    obj->inst = mv->inst;
    ObjFrame* src = p->frame;
    mv->scale.x = p->size[0];
    mv->scale.y = p->size[1];
    mv->scale.z = p->size[2];
    mv->body.frame.fwd = src->fwd;
    mv->body.frame.up = src->up;
    mv->body.vel.x = src->fwd.x * p->speed;
    mv->body.vel.y = src->fwd.y * p->speed;
    mv->body.vel.z = src->fwd.z * p->speed;
    // Start one frame ahead, pushed forward by the model length (def->radiusSq [I]) * scale.z.
    f32 ahead = (f32)(crt_sqrt((double)mv->inst->def->radiusSq) *
                      mv->scale.z);
    mv->body.frame.pos.x = src->fwd.x * ahead + src->pos.x + mv->body.vel.x * 1.0f / 30.0f;
    mv->body.frame.pos.y = src->fwd.y * ahead + src->pos.y + mv->body.vel.y * 1.0f / 30.0f;
    mv->body.frame.pos.z = src->fwd.z * ahead + src->pos.z + mv->body.vel.z * 1.0f / 30.0f;
    mv->speed = hal_VecLength(&mv->body.vel);
    mv->accel = 0.0f;
    mv->damage = p->damage;
    mv->ownerId = p->ownerId;
    mv->age = 0.0f;
    mv->homeDelay = 0.2f;
    mv->type = (s16)p->type;
    mv->hasTarget = 0;
    mv->homing = 0;
    mv->targetList = NODE_NIL;
    mv->burnedOut = 0;
    mv->steerTimer = 0.0f;
    mv->steerInterval = 0.0f;
    mv->avoidGround = 1;
    if (mv->type == SHOT_CLUSTER) {
        mv->burnTime = 0.2f;
        mv->splits = 1;
    } else {
        mv->burnTime = 3.0f;
        mv->splits = 0;
    }
    if (g_InFrontend)
        mv->burnTime = 0.8f;
    mv->unk_c2 = 0;
    mv->passTarget = 0;
    mv->turnRate = 5.0f;
    mv->maxSpeed = 5.0f;
    mv->targetIsPlayer = 0;
    mv->soundTimer = 0.0f;
    mv->soundSlot = 0xff;
    mv->soundOn = 0;

    DLightParams lp;
    lp.pos = mv->body.frame.pos;
    lp.radius = 1.3f;
    lp.palette = wpn_explo_colors;
    lp.colour = g_LaserLightColour[mv->type];
    lp.colour2 = (u8)(g_LaserLightColour[mv->type] + 0x10);
    lp.rate = 60.0f;
    lp.flags = DLIGHT_PALETTE;
    mv->lightId = Obj_Create(((void*)(DLight_Handler)), &lp, OBJF_EXT_MEM, (s8)(obj->priority + 10));

    u8* colours;
    switch (mv->type) {
    case SHOT_MISSILE: case SHOT_CLUSTER:
        colours = g_ParticleColors_bytes + 0x140;
        List_Insert(g_ObjListIds[OBJLIST_SHOTS_A], obj);
        break;
    case SHOT_TORPEDO:
        colours = g_ParticleColors_bytes + 0x180;
        List_Insert(g_ObjListIds[OBJLIST_SHOTS_A], obj);
#ifndef RE_V10
        // Player 0's torpedo from the Naboo starfighter (craft type 8) gets its own colours.
        if ((u16)p->ownerId == Player_GetObjId(0) && Player_GetCraftType(0) == CRAFT_NABOO) {
            colours = g_ParticleColors_bytes + 0x1a0;
            if (mv->lightId != NODE_NIL) {
                lp.palette = wpn_explo_colors;
                lp.colour = 0x30;
                lp.colour2 = 0x40;
                lp.rate = 60.0f;
                lp.flags = DLIGHT_COLOR | DLIGHT_PALETTE;
                msg_SendToList(mv->lightId, DLIGHT_MSG_SET, &lp);
            }
        }
#endif
        break;
    default:
        colours = g_ParticleColors_bytes + 0x160;
        List_Insert(g_ObjListIds[OBJLIST_SHOTS_B], obj);
        break;
    }
    // Missiles can be shot down: they are in the target class 0xe.
    List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
    HalVec3 offset;
    offset.y = 0.0f;
    offset.x = offset.y;
    offset.z = -0.1f;
    mv->trailId = Sfx_CreateTrail(obj->id, 0.03f, 0xc, &offset.x, colours, 0, 1);
}

#define g_MissileRayDelta  RE_GLOBAL(0x0064C468, HalVec3)    // Missile_FindTarget scratch
RE_VAR(0x0064C480, WorldHit, g_MissileRayHit);  // Missile_FindTarget scratch
RE_VAR_DEF(0x0064C480, 0x28, WorldHit, g_MissileRayHit);

// 0x004c64e4: unused (no callers). Casts a ray of half the frame's forward vector from the
// frame of `vars` against the models of `list`; the first object hit returns 1 and *out gets the hit
// record's normal. A zero forward vector returns 0. `range` is not read.
s32 __cdecl Missile_FindTarget(CraftVars* vars, f32 range, HalVec3* out, u16 list)
{
    (void)range;
    const ObjFrame* f = &vars->body.frame;
    g_MissileRayDelta.x = f->fwd.x * 0.5f;
    g_MissileRayDelta.y = f->fwd.y * 0.5f;
    g_MissileRayDelta.z = f->fwd.z * 0.5f;
    // NaN counts as zero (fcomp, C3).
    if (!(g_MissileRayDelta.x < 0.0f || g_MissileRayDelta.x > 0.0f) &&
        !(g_MissileRayDelta.y < 0.0f || g_MissileRayDelta.y > 0.0f) &&
        !(g_MissileRayDelta.z < 0.0f || g_MissileRayDelta.z > 0.0f))
        return 0;
    ObjListIter it;
    for (u16 id = List_First(list, &it); id != NODE_NIL; id = List_Next(&it)) {
        if (vars->objId == id)
            continue;
        GameObj* obj = Obj_Get(id);
        if (obj->inst && Model_RayTest(obj->inst, (HalVec3*)&f->pos, &g_MissileRayDelta, &g_MissileRayHit)) {
            *out = g_MissileRayHit.normal;
            return 1;
        }
    }
    return 0;
}
RE_HOOK(0x004C64E4, Missile_FindTarget);

// ---------------------------------------------------------------------------------------------
// Engine sound and steering helpers (0x004c7657..0x004c81cd).

// 0x004c7657: stops the engine sound emitter of a missile that targets the player.
void __cdecl Missile_StopSound(MISSILE_VARS* v)
{
    if (v->soundOn == 1) {
        v->soundOn = 0;
        sndRemoveEmitter(&v->emitter);
    }
}
RE_HOOK(0x004C7657, Missile_StopSound);

// 0x004c7c8c: starts the looping engine sound (fx 0x41) if it is not on.
void __cdecl Missile_PlaySound(MISSILE_VARS* v)
{
    if (v->soundOn == 0) {
        v->soundOn = 1;
        sndAddEmitterEx(&v->emitter, &v->body.frame.pos, &v->body.vel, 24.0f, 0.1f, 7, 0x41, 1, 0x7f, 0x28);
    }
}
RE_HOOK(0x004C7C8C, Missile_PlaySound);

// 0x004c7bfc: warning sound of a missile homing on the player. Within 6 units the engine loops;
// farther away a one-shot beep (fx 0x40) repeats every dist / 25 seconds.
void __cdecl Missile_UpdateSound(MISSILE_VARS* v, f32 dist, f32 dt)
{
    v->soundTimer = v->soundTimer - dt;
    if (!(dist > 6.0f)) {
        v->soundTimer = 0.0f;
        Missile_PlaySound(v);
    } else if (!(v->soundTimer > 0.0f)) {
        Missile_StopSound(v);
        v->soundTimer = dist / 25.0f;
        sndAddEmitter(NULL, &v->body.frame.pos, &v->body.vel, 24.0f, 0.1f, 0, 0x40, 0x7f, 0x28);
    }
}
RE_HOOK(0x004C7BFC, Missile_UpdateSound);

// Turns fwd and up by q and re-orthonormalizes the frame.
static inline void Missile_Rotate(MISSILE_VARS* v, HalQuat* q)
{
    HalVec3 t;
    hal_QuatRotateVector(q, &v->body.frame.fwd, &t);
    v->body.frame.fwd = t;
    hal_QuatRotateVector(q, &v->body.frame.up, &t);
    v->body.frame.up = t;
    Frame_Orthonormalize(&v->body.frame);
}

// Speed builds up by a growing step (accel += 0.4 per call) up to maxSpeed, then the missile
// moves along fwd.
static inline void Missile_Advance(MISSILE_VARS* v, f32 dt)
{
#ifdef RE_ENHANCEMENTS
    // the same speed at the same time as with whole steps
    const f32 frames = Frame_Steps(dt);
    f32 was = v->accel;
    v->accel = was + 0.4f * frames;
    v->speed = v->speed + ((was + v->accel) * 0.5f + 0.2f) * frames;
#else
    v->accel = v->accel + 0.4f;
    v->speed = v->speed + v->accel;
#endif
    if (v->speed > v->maxSpeed)
        v->speed = v->maxSpeed;
    v->body.vel.x = v->body.frame.fwd.x * v->speed;
    v->body.vel.y = v->body.frame.fwd.y * v->speed;
    v->body.vel.z = v->body.frame.fwd.z * v->speed;
    v->body.frame.pos.x = v->body.vel.x * dt + v->body.frame.pos.x;
    v->body.frame.pos.y = v->body.vel.y * dt + v->body.frame.pos.y;
    v->body.frame.pos.z = v->body.vel.z * dt + v->body.frame.pos.z;
}

// 0x004c767b: homing. Every steerInterval seconds fwd turns toward the target by at most
// turnRate degrees per 1/30 s; with avoidGround the missile then pitches up (y points down, so
// a positive angle about up x flat-fwd) when the ground under a look-ahead point is less than
// 0.1 below it. Quirk: the look-ahead offset is 4 / vel per axis (not vel / |vel|), times
// 30 * dt. Then it accelerates and moves (Missile_Advance).
void __cdecl Missile_Steer(MISSILE_VARS* v, ObjBody* target, f32 dt)
{
    v->steerTimer = v->steerTimer - dt;
    if (!(v->steerTimer > 0.0f)) {
        v->steerTimer = v->steerInterval;
        HalVec3 dir;
        dir.x = target->frame.pos.x - v->body.frame.pos.x;
        dir.y = target->frame.pos.y - v->body.frame.pos.y;
        dir.z = target->frame.pos.z - v->body.frame.pos.z;
        if (v->targetIsPlayer)
            Missile_UpdateSound(v, hal_VecLength(&dir), dt);
        if (!(hal_VecLength(&dir) >= 4.0f))
            v->avoidGround = 0;
        HalVec3 dirN;
        hal_VecNormalizeTo(&dirN, &dir);
        HalVec3 axis;
        hal_VecCross(&axis, &v->body.frame.fwd, &dirN);
        if (hal_VecLength(&axis) > 1e-5f) {
            f32 maxTurn = v->turnRate * 30.0f * dt;
            f32 ang = Math_Acos(hal_VecDot(&dirN, &v->body.frame.fwd)) * 57.29578f;
            if (ang > maxTurn)
                ang = maxTurn;
            else if (-maxTurn > ang)
                ang = -maxTurn;
            HalQuat q;
            hal_QuatFromAxisAngle(&q, &axis, ang);
            Missile_Rotate(v, &q);
        }
        if (v->avoidGround == 1) {
            f32 step = 30.0f * dt;
            f32 inv;
            HalVec3 ahead;
            inv = (v->body.vel.x == 0.0f || v->body.vel.x != v->body.vel.x) ? 0.0f : 1.0f / v->body.vel.x;
            ahead.x = inv * 4.0f * step + v->body.frame.pos.x;
            inv = (v->body.vel.y == 0.0f || v->body.vel.y != v->body.vel.y) ? 0.0f : 1.0f / v->body.vel.y;
            ahead.y = inv * 4.0f * step + v->body.frame.pos.y;
            inv = (v->body.vel.z == 0.0f || v->body.vel.z != v->body.vel.z) ? 0.0f : 1.0f / v->body.vel.z;
            ahead.z = inv * 4.0f * step + v->body.frame.pos.z;
            f32 below = World_GetHeight(ahead.x, ahead.z, g_HeightCache, NULL) - v->body.frame.pos.y;
            if (!(below >= 0.1f)) {
                f32 pitch = (v->turnRate + 2.0f) * v->speed * (30.0f * dt);
                HalVec3 flat;
                flat.x = v->body.frame.fwd.x;
                flat.y = 0.0f;
                flat.z = v->body.frame.fwd.z;
                HalVec3 upAxis = { 0.0f, 1.0f, 0.0f };
                hal_VecNormalize(&flat);
                HalVec3 side;
                hal_VecCross(&side, &upAxis, &flat);
                if (hal_VecLength(&side) > 1e-6f) {
                    HalQuat q;
                    if (!(pitch >= 0.0f)) {
                        hal_QuatFromAxisAngle(&q, &side, pitch >= -15.0f ? pitch : -15.0f);
                        Missile_Rotate(v, &q);
                    } else if (pitch > 0.0f) {
                        hal_QuatFromAxisAngle(&q, &side, pitch > 15.0f ? 15.0f : pitch);
                        Missile_Rotate(v, &q);
                    }
                }
            }
        }
    }
    Missile_Advance(v, dt);
}
RE_HOOK(0x004C767B, Missile_Steer);

// 0x004c7cd0: after burn-out the missile noses over toward +y (down) by up to 15 degrees per
// call and falls: vel.y gets the growing accel on top of fwd * speed (no maxSpeed cap here).
void __cdecl Missile_Turn(MISSILE_VARS* v, f32 dt)
{
    HalVec3 down = { 0.0f, 1.0f, 0.0f };
    const f32 maxTurn = 15.0f * Frame_Steps(dt);
    f32 ang = Math_Acos(hal_VecDot(&down, &v->body.frame.fwd)) * 57.29578f;
    if (crt_fabs((double)ang) > 1.0) {
        HalVec3 axis;
        hal_VecCross(&axis, &v->body.frame.fwd, &down);
        if (hal_VecLength(&axis) > 1e-5f) {
            // acos * 57.3 is never negative: the first branch is dead. The original leaves q
            // uninitialized for ang == 0, which the test above excludes.
            HalQuat q;
            if (!(ang >= 0.0f))
                hal_QuatFromUnitAxisAngle(&q, &axis, ang >= -maxTurn ? ang : -maxTurn);
            else if (ang > 0.0f)
                hal_QuatFromUnitAxisAngle(&q, &axis, ang > maxTurn ? maxTurn : ang);
            Missile_Rotate(v, &q);
        }
    }
    v->accel = v->accel + 0.4f * Frame_Steps(dt);
    v->body.vel.x = v->body.frame.fwd.x * v->speed;
    v->body.vel.y = v->body.frame.fwd.y * v->speed + v->accel;
    v->body.vel.z = v->body.frame.fwd.z * v->speed;
    v->body.frame.pos.x = v->body.vel.x * dt + v->body.frame.pos.x;
    v->body.frame.pos.y = v->body.vel.y * dt + v->body.frame.pos.y;
    v->body.frame.pos.z = v->body.vel.z * dt + v->body.frame.pos.z;
}
RE_HOOK(0x004C7CD0, Missile_Turn);

#define g_SplitMissileSize RE_ARRAY(0x00601FB8, f32)   // Weapon_Fire params of the parts (0.5, 0.5, ...)

// 0x004c80f7: up to `max` targets of OBJLIST_ATTACHED and the three enemy lists in a cone of coneDeg (half
// angle) within `range` ahead of frame. Fewer than max are repeated round robin to fill `out`;
// returns the count after filling (max), or 0 when none. max * 2 bytes are copied to out.
s32 __cdecl Missile_PickTarget(ObjFrame* frame, s32 max, f32 range, f32 coneDeg, u16* out)
{
    u8 lists[5] = { OBJLIST_ATTACHED, OBJLIST_ENEMY_AIR, OBJLIST_ENEMY_BUILDING, OBJLIST_ENEMY_GROUND, 0xff };
    AiConeQuery q;
    q.pos = frame->pos;
    q.dir = frame->fwd;
    q.coneDeg = coneDeg;
    q.maxRange = range;
    q.minRange = 0.0f;
    q.lists = lists;
    q.ignoreId = NODE_NIL;
    q.skipFlag100 = 1;
    s32 n = Ai_FindBestTarget(&q);
    if (n > 0 && n < max) {
        for (s32 j = 0; n < max; n++, j++)
            q.ids[n] = q.ids[j];
    }
    hal_MemCopy(out, q.ids, (u32)max * 2);
    return n;
}
RE_HOOK(0x004C80F7, Missile_PickTarget);

// 0x004c7ec5: cluster missile burn-out: 7 missiles (type 10) from the current position, one
// straight ahead and six tilted 6.25 degrees out, 60 degrees apart around fwd. With passTarget
// each part gets one of up to 7 targets (Missile_PickTarget, 35 units, 35 degrees); every part
// gets SHOTMOD_CLUSTER_PART. Returns 1 (0 only when no part was fired, which cannot happen).
u8 __cdecl Missile_Split(MISSILE_VARS* v, f32 dt)
{
    (void)dt;
    u16 targets[7];
    s32 n;
    if (!v->passTarget || (n = Missile_PickTarget(&v->body.frame, 7, 35.0f, 35.0f, targets)) == 0) {
        v->passTarget = 0;
        n = 7;
    }
    if (n == 0)
        return 0;
    MissileModifyMsg m;
    m.steerInterval = 0.0f;
    m.MaxActiveTime = 15.0f;
    m.maxSpeed = 10.0f;
    m.turnRate = 7.5f;
    m.mode = 1;
    // The launch frame is read as an ObjBody: vel holds a copy of fwd.
    ObjBody launch;
    launch.frame.pos = v->body.frame.pos;
    HalQuat tilt;
    for (s32 i = 0; i < 7; i++) {
        if (i == 0) {
            launch.frame.fwd = v->body.frame.fwd;
            launch.frame.up = v->body.frame.up;
            launch.vel = launch.frame.fwd;
            HalVec3 axis;
            hal_VecCross(&axis, &v->body.frame.up, &v->body.frame.fwd);
            hal_QuatFromUnitAxisAngle(&tilt, &axis, 6.25f);
        } else {
            HalQuat roll, q;
            hal_QuatFromUnitAxisAngle(&roll, &v->body.frame.fwd, (f32)i * 60.0f);
            hal_QuatMul(&roll, &tilt, &q);
            hal_QuatRotateVector(&q, &v->body.frame.fwd, &launch.frame.fwd);
            hal_QuatRotateVector(&q, &v->body.frame.up, &launch.frame.up);
            launch.vel = launch.frame.fwd;
        }
        u16 id = (u16)Weapon_Fire(SHOT_MISSILE, (s16)v->ownerId, &launch.frame, g_SplitMissileSize, 0, v->speed, 1.0f);
        if (v->passTarget) {
            m.kind = SHOTMOD_TARGET;
            m.targetId = targets[i];
            msg_SendToList(id, MSG_MODIFY_SHOT, &m);
        }
        m.kind = SHOTMOD_CLUSTER_PART;
        msg_SendToList(id, MSG_MODIFY_SHOT, &m);
    }
    return 1;
}
RE_HOOK(0x004C7EC5, Missile_Split);

// 0x004c81cd: all 4 fly-by emitter slots free.
void __cdecl Missile_InitSlots(void)
{
    for (s32 i = 0; i < 4; i++)
        g_MissileEmitterFree[i] = (u8)i;
    g_MissileEmitterCount = 4;
}
RE_HOOK(0x004C81CD, Missile_InitSlots);

static void Missile_Destroy(MISSILE_VARS* v)
{
    if (v->lightId != NODE_NIL)
        Obj_Delete(v->lightId);
    Missile_StopSound(v);
    if (v->soundSlot != 0xff)
        Missile_ReleaseEmitter(v);
    if (v->homing == 1 && v->targetList != NODE_NIL && List_First(v->targetList, NULL) != NODE_NIL)
        Node_Remove(v->targetNode, Obj_Get(v->targetNode));
    Model_FreeInst(v->inst);
}

// MSG_UPDATE.
static void Missile_Update(GameObj* obj, MISSILE_VARS* v, f32 dt)
{
    v->age = v->age + dt;
    if (v->age >= v->homeDelay && v->hasTarget == 1)
        v->homing = 1;
    if (v->burnedOut == 0) {
        if (v->age >= v->burnTime) {
            v->burnedOut = 1;
            v->accel = 0.0f;
            Missile_StopSound(v);
            if ((u16)v->trailId != NODE_NIL)
                Sfx_KillTrail(v->trailId);
            if (v->splits) {
                Missile_Split(v, dt);
                Obj_Delete(obj->id);
                return;
            }
        }
        bool steered = false;
        if (v->homing != 0 && v->targetList != NODE_NIL) {
            u16 id = List_First(v->targetList, NULL);
            if (id == NODE_NIL) {
                v->homing = 0;
            } else {
                GameObj* target = Obj_Get(id);
                if (target->inst) {
                    ObjBody aim = *((ObjBody*)(target->frame));
                    Object_GetCenter(target->inst, &aim.frame.pos);
                    Missile_Steer(v, &aim, dt);
                } else {
                    if (!target->frame)
                        Assert_Fail("obj->common != NULL", kMissileFile, 0x2ae);
                    Missile_Steer(v, ((ObjBody*)(target->frame)), dt);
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
        u16 ignore = !(v->age >= 1.0f) ? v->ownerId : NODE_NIL;
        u16 hitId = Weapon_FindTargetNear(&v->body, obj->id, dt, ignore, g_ObjListIds[OBJLIST_SOLID], &hit);
        if (hitId != NODE_NIL) {
            if (v->ownerId == Player_GetObjId(0))
                g_PlayerHitCount = g_PlayerHitCount + 1;
            ObjHitMsg m;
            m.sourceId = (s16)obj->id;
            m.shooterId = v->ownerId;
            m.type = (u16)v->type;
            m.damage = v->damage;
            m.pos = &hit.pos.x;
            msg_SendToList(hitId, MSG_HIT, &m);
            if ((u16)m.sourceId == NODE_NIL)
                goto explode;   // the target took it
        }
    } else {
        Missile_Turn(v, dt);
    }
    {
        // Ground: quirk as for the lasers, "height <= y" is a hit (y points down).
        f32 h = World_GetHeight(v->body.frame.pos.x, v->body.frame.pos.z, g_HeightCache, NULL);
        if (!(h > v->body.frame.pos.y)) {
            v->body.frame.pos.y = h;
            goto explode;
        }
    }
    if (v->lightId != NODE_NIL) {
        DLightParams lp;   // only pos, radius and flags (1: move)
        lp.pos = v->body.frame.pos;
        lp.radius = 1.3f;
        lp.flags = DLIGHT_POS;
        msg_SendToList(v->lightId, DLIGHT_MSG_SET, &lp);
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
    sndAddEmitter(NULL, &v->body.frame.pos, &zero, 24.0f, 0.5f, 0, 0x21, 0x7d, 0x50);
    Shockwave_Spawn(&v->body.frame.pos);
    Obj_Delete(obj->id);
}

static void Missile_ScaleDamage(MISSILE_VARS* v, f32 factor)
{
    f32 dmg = (f32)v->damage * factor;
    if (dmg > 65535.0f)
        dmg = 65535.0f;
    v->damage = (u16)(s32)dmg;
}

// MSG_MODIFY_SHOT. Returns 0 when the handler returns at once (it returns 1 either way).
static void Missile_Modify(GameObj* obj, MISSILE_VARS* v, MissileModifyMsg* mc)
{
    switch (mc->kind) {
    case SHOTMOD_TARGET:
        if (v->type == SHOT_CLUSTER) {
            v->passTarget = 1;   // cluster missiles pass the target to their parts [I]
            return;
        }
        if (mc->targetId == NODE_NIL)
            return;
        if (v->targetList == NODE_NIL)
            v->targetList = List_Create(obj);
        if (v->targetList == NODE_NIL)
            return;
        v->targetNode = List_Insert(v->targetList, Obj_Get(mc->targetId));
        if (v->targetNode == NODE_NIL)
            return;
        v->hasTarget = 1;
        v->steerInterval = mc->steerInterval;
        if (!(mc->MaxActiveTime >= 0.0f))
            Assert_Fail("mc->MaxActiveTime >= 0.0f", kMissileFile, 0x33f);
        if (!(mc->MaxActiveTime == 0.0f || mc->MaxActiveTime != mc->MaxActiveTime))
            v->burnTime = mc->MaxActiveTime;
        else
            v->burnTime = 12.0f;
        if (mc->mode == 0 || mc->mode == 1)
            v->avoidGround = mc->mode;
        else
            v->avoidGround = 1;
        if (mc->maxSpeed > 0.0f)
            v->maxSpeed = mc->maxSpeed;
        if (mc->turnRate >= 0.0f)
            v->turnRate = mc->turnRate;
        if (mc->targetId == Player_GetObjId(0))
            v->targetIsPlayer = 1;
        break;
    case SHOTMOD_MAX_SPEED:
        v->maxSpeed = mc->value;
        // fall through
    case SHOTMOD_DAMAGE:
        Missile_ScaleDamage(v, mc->value);
        break;
    case SHOTMOD_HOME_DELAY:
        v->homeDelay = mc->value;
        break;
    case SHOTMOD_CLUSTER_PART:
        v->unk_c2 = 1;
        break;
    }
}

// 0x004c6630
s32 __cdecl Missile_Handler(GameObj* obj, s16 msg, void* data)
{
    MISSILE_VARS* v = ((MISSILE_VARS*)(obj->data));
    switch ((u16)msg) {
    case MSG_CREATE:
        Missile_Create(obj, v, ((ProjectileParams*)(data)));
        break;
    case MSG_DESTROY:
        Missile_Destroy(v);
        break;
    case MSG_UPDATE:
        Missile_Update(obj, v, *((f32*)(data)));
        return 1;
    case MSG_DRAW:
        Frame_ToMatrixScaled(ModelInst_Matrix(v->inst), &v->body.frame,
                             &v->scale);
        Model_Draw(((DrawMsgArgs*)data)->view, v->inst, &v->body.frame, 1.0f);
        if (v->soundOn)
            snd3d_SetEmitter(&v->emitter, &v->body.frame.pos, &v->body.vel, 0x28);
        break;
    case MSG_HIT: {
        // Only type 11 missiles can be shot down. Quirk: the sound's direction is its position.
        if (v->type != SHOT_AI_MISSILE)
            return 1;
        ObjHitMsg* hit = ((ObjHitMsg*)(data));
        if (hit->pos)
            Explosion_Spawn(((HalVec3*)(hit->pos)), 0.4f);
        sndAddEmitter(NULL, &v->body.frame.pos, &v->body.frame.pos, 20.0f, 0.4f, 0, 0x22, 0x78, 0x50);
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        Obj_Delete(obj->id);
        return 1;
    }
    case MSG_MODIFY_SHOT:
        Missile_Modify(obj, v, ((MissileModifyMsg*)(data)));
        return 1;
    case MSG_QUERY: {
        u16* reply = ((u16*)(data));
        switch (v->type) {
        case SHOT_MISSILE: case SHOT_AI_MISSILE: reply[1] = SHOTCLASS_MISSILE; break;
        case SHOT_TORPEDO: reply[1] = SHOTCLASS_TORPEDO; break;
        case SHOT_CLUSTER: reply[1] = SHOTCLASS_CLUSTER; break;
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x004C6630, Missile_Handler);
