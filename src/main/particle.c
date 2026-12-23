// Particle emitters (particle.c, 0x00473139..0x00474ded): the API around the emitter object, the emitter object
// handler (0x473545), the particle spawner and the per-frame update. An emitter is a game object; its
// ParticleEmitter record is fetched with message MSG_GET_VARS.
#include <string.h>
#include "re/hook.h"
#include "main/viewport.h"
#include "main/renderfx.h"
#include "main/object.h"
#include "main/game.h"

// The original (MSVC 5) rounds to 32 bits at every store to a float variable or field and keeps expression temporaries
// on the x87 stack at full precision; this gives the same rounding points.
#pragma GCC optimize("excess-precision=standard")


RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (const char* name));
RE_FUNC(0x0046C416, u16*, __cdecl, Texture_LoadSet, (const char* resName, const char* nameFmt, u16* ids, u16 flags, s32 shareEvery));
RE_FUNC(0x00568B20, void, __fastcall, hal_VecCross, (HalVec3* out, HalVec3* a, HalVec3* b));
RE_FUNC(0x0046DB96, u16, __cdecl, Obj_Create, (void* handler, void* params, s32 flags, s32 priority));
RE_FUNC(0x0046E051, void, __cdecl, Obj_Delete, (u16 id));
RE_FUNC(0x0046D80A, s32, __cdecl, msg_SendToList, (u16 list, s16 msg, void* data));
RE_FUNC(0x0046E8D2, u16, __cdecl, Obj_MakeRef, (u16 ownerId, u16 targetId));
RE_FUNC(0x0056E970, u8, __fastcall, hal_UncacheObject, (HalObject* obj));
RE_FUNC(0x0056F5C0, void, __fastcall, hal_DebugPrint, (const char* s));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 size));
RE_FUNC(0x0056E960, void, __fastcall, hal_ClearObjectViewFlags, (HalObject* obj));
RE_FUNC(0x0046D459, void, __cdecl, List_Insert, (u16 list, void* obj));
RE_FUNC(0x0046E945, void, __cdecl, List_Free, (u16 list));
RE_FUNC(0x0046EACF, u16, __cdecl, Ref_GetId, (u16 ref));
RE_FUNC(0x0046E438, ShadowFrame*, __cdecl, Obj_GetFrame, (u16 id));
RE_FUNC(0x0046F260, void, __cdecl, Frame_ToMatrix, (HalMatrix* out, ShadowFrame* frame, f32 scale));
RE_FUNC(0x00568950, void, __fastcall, hal_MtxTransformPoint, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x00568670, void, __thiscall, hal_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x005685B0, void, __thiscall, hal_MtxSetTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x00569100, u32, __fastcall, hal_SphereInView, (void* view, HalMatrix* m, HalVec3* center, f32 radius, f32* out));
RE_FUNC(0x00568BB0, void, __fastcall, hal_QuatFromAxisIndex, (HalQuat* q, u8 axis, f32 deg));
RE_FUNC(0x00568C50, void, __fastcall, hal_QuatFromAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));
RE_FUNC(0x00568CE0, void, __fastcall, hal_QuatFromUnitAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));
RE_FUNC(0x00568D10, void, __fastcall, hal_QuatMul, (HalQuat* a, HalQuat* b, HalQuat* out));
RE_FUNC(0x00568D90, void, __fastcall, hal_QuatRotateVector, (HalQuat* q, HalVec3* in, HalVec3* out));
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));

RE_VAR(0x0064B79C, void *, particle_pool);
RE_VAR_DEF(0x0064B79C, 0x4, void *, particle_pool);
RE_VAR(0x00704CC4, u16 *, g_ParticleSprites);
RE_VAR_DEF(0x00704CC4, 0x4, u16 *, g_ParticleSprites);
RE_VAR(0x00704CC8, u32 *, particle_colors);
RE_VAR_DEF(0x00704CC8, 0x4, u32 *, particle_colors);
#define g_particleFreeHead RE_GLOBAL(0x0064B770, u16)   // first free particle of the pool, 0xffff none

#define g_particleTestForce RE_GLOBAL(0x0064B778, ParticleForce)
#define g_player0Obj       (g_Players[0].craftVars.objId)

enum { MSG_GET_VARS = 0x1000 };
#define PARTICLE_HANDLER RE_CODE(0x00473545)

// Returns the emitter record for object `id`, or NULL.
static ParticleEmitter* GetEmitter(s16 id)
{
    ParticleEmitter* em = NULL;
    if ((u16)id != NODE_NIL)
        msg_SendToList((u16)id, MSG_GET_VARS, &em);
    return em;
}

// 00473139 / 0047314f: after a model is released, make every cached HAL mesh of its node tree
// recompile (queue the DL chain for freeing, set HALOBJ_CACHE).
void Particle_UncacheModelNodes(HalNode* node)
{
    for (; node; node = node->next) {
        for (HalObject* o = node->objects; o; o = o->next) {
            if (o->flags & HALOBJ_CACHED) {
                hal_UncacheObject(o);
                o->flags |= HALOBJ_CACHE;
            }
        }
        if (node->children)
            Particle_UncacheModelNodes(node->children);
    }
}
RE_HOOK(0x0047314F, Particle_UncacheModelNodes);

void Particle_UncacheModel(void** model) { Particle_UncacheModelNodes((HalNode*)((ModelInst*)model)->def->root); }
RE_HOOK(0x00473139, Particle_UncacheModel);

// 0047331c
void Particle_Shutdown(void)
{
    gsys_free(particle_pool);
    gsys_free(g_ParticleSprites);
    gsys_free(particle_colors);
}
RE_HOOK(0x0047331C, Particle_Shutdown);

// 00473344: returns the object id of the new emitter.
u16 Particle_CreateEmitter(ParticleEmitterParams* params)
{
    return Obj_Create((void*)PARTICLE_HANDLER, params, OBJF_NO_MEM, 0xf);
}
RE_HOOK(0x00473344, Particle_CreateEmitter);

// 00473369
void Particle_DestroyEmitter(u16 id) { Obj_Delete(id); }
RE_HOOK(0x00473369, Particle_DestroyEmitter);

// 0047337b: up to two forces per emitter (NULL terminated list at +0x11c).
void Particle_AddForce(s16 id, ParticleForce* force)
{
    ParticleEmitter* em = GetEmitter(id);
    if (!em)
        return;
    for (int i = 0; i < 2; i++) {
        if (!em->forces[i]) {
            em->forces[i] = force;
            em->forces[i + 1] = NULL;
            return;
        }
    }
}
RE_HOOK(0x0047337B, Particle_AddForce);

// 00473404: follow object `objId` at a local offset; particles inherit `velInherit` of its velocity.
void Particle_AttachEmitter(s16 id, s16 objId, f32* offset, f32 velInherit)
{
    if ((u16)id == NODE_NIL || (u16)objId == NODE_NIL)
        return;
    ParticleEmitter* em = GetEmitter(id);
    if (!em)
        return;
    if (em->attachLink == NODE_NIL)
        em->attachLink = Obj_MakeRef((u16)id, (u16)objId);
    if (offset) {
        em->attachOffset[0] = offset[0];
        em->attachOffset[1] = offset[1];
        em->attachOffset[2] = offset[2];
    }
    em->velInherit = velInherit;
}
RE_HOOK(0x00473404, Particle_AttachEmitter);

// 004734b1
void Particle_SetEmitterPos(s16 id, f32* pos)
{
    ParticleEmitter* em = GetEmitter(id);
    if (!em)
        return;
    em->p.pos[0] = pos[0];
    em->p.pos[1] = pos[1];
    em->p.pos[2] = pos[2];
}
RE_HOOK(0x004734B1, Particle_SetEmitterPos);

// 00473504
ParticleEmitter* Particle_GetEmitter(s16 id) { return GetEmitter(id); }
RE_HOOK(0x00473504, Particle_GetEmitter);

// 00474de0
void Particle_DebugPrint(char* text) { hal_DebugPrint(text); }
RE_HOOK(0x00474DE0, Particle_DebugPrint);

static const char kParticleFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\particle.c";

// 004731e0: allocate the pool of 128 particles as a doubly linked free list, and load the sprite frame table (part_spr)
// and the colour table (part_pal; the alpha of entry i comes from the dword at index 0x80 + i).
void Particle_Init(void)
{
    Particle* pool = gsys_malloc(0x80 * sizeof(Particle), 0);
    particle_pool = pool;
    if (!pool)
        hal_AssertFail("particle_pool != NULL", kParticleFile, 0x48);
    pool = particle_pool;
    for (int i = 0; i < 0x80; i++) {
        pool[i].prev = (i == 0) ? 0xffff : (u16)(i - 1);
        pool[i].next = (i == 0x7f) ? 0xffff : (u16)(i + 1);
    }
    g_particleFreeHead = 0;
    g_ParticleSprites = Texture_LoadSet("part_spr", NULL, NULL, 0, 0);
    particle_colors = Data_Load("part_pal");
    if (!particle_colors)
        hal_AssertFail("particle_colors != NULL", kParticleFile, 0x58);
    for (int i = 0; i < 0x80; i++)
        ((u8*)particle_colors)[i * 4 + 3] = ((u8*)particle_colors)[i * 4 + 0x200];
}
RE_HOOK(0x004731E0, Particle_Init);

// 00474b52: fill emitter parameters with the defaults. With a frame the position and axes come from it (side = fwd x
// up), otherwise the axis is +z and the side +x and the position is left alone.
void Particle_InitParams(ParticleEmitterParams* p, ShadowFrame* frame, int unused)
{
    (void)unused;
    if (!frame) {
        p->dir[0] = 0.0f;
        p->dir[1] = 0.0f;
        p->dir[2] = 1.0f;
        p->side[0] = 1.0f;
        p->side[1] = 0.0f;
        p->side[2] = 0.0f;
    } else {
        p->pos[0] = frame->pos[0];
        p->pos[1] = frame->pos[1];
        p->pos[2] = frame->pos[2];
        p->dir[0] = frame->fwd[0];
        p->dir[1] = frame->fwd[1];
        p->dir[2] = frame->fwd[2];
        hal_VecCross((HalVec3*)p->side, (HalVec3*)frame->fwd, (HalVec3*)frame->up);
    }
    p->vel[2] = 0.0f;
    p->vel[1] = 0.0f;
    p->vel[0] = 0.0f;
    p->speedVar = 0.0f;
    p->spawnRadius = 0.0f;
    p->spreadSide = 0;
    p->spreadDir = 0;
    p->rate = 10.0f;
    p->rateVar = 0.0f;
    p->rateDecay = 0.0f;
    p->life = 2.0f;
    p->lifeVar = 0.0f;
    p->drag = 0.0f;
    p->unk58 = 1.0f;
    p->unk5c = 0.7f;
    p->frames = g_ParticleSprites;
    p->colors = NULL;
    p->numFrames = 0;
    p->numColors = 0;
    p->sizeStart = 0xc;
    p->sizeEnd = 0;
    p->maxParticles = 0;
    p->flags = PF_TRANSLUCENT;
    p->meshFlags = 0;
    p->radius = 5.0f;
}
RE_HOOK(0x00474B52, Particle_InitParams);

// sqrt as the original CRT does it (fsqrt of the widened value, then one rounding to 32 bits). Calling sqrtf here gives
// results that differ in the last bit.
static f32 SqrtF(f32 x)
{
#ifdef __i386__
    long double r;
    __asm__("fsqrt" : "=t"(r) : "0"((long double)x));
    return (f32)r;
#else
    return (f32)__builtin_sqrt((double)x);
#endif
}

#define POOL ((Particle*)particle_pool)

// Random spread rotation around `axis`: an angle in [-spread/2, spread/2) degrees, or the identity for 0.
static void SpreadQuat(HalQuat* q, s16 spread, HalVec3* axis)
{
    if (spread == 0) {
        hal_QuatFromAxisIndex(q, 0, 0.0f);
        return;
    }
    u32 r = (u32)crt_rand() & 0xffff;
    s16 m = (s16)((s32)r % spread);
    hal_QuatFromUnitAxisAngle(q, axis, (f32)((s32)m - spread / 2));
}

// 00473ca7: take a particle from the free list and initialise it from the emitter parameters. `baseVel` is added to
// the velocity (the emitter's own velocity; a NULL baseVel crashes on the y component like the original), `offset` is
// the spawn position relative to the emitter. With PF_CHILD_OBJECT the particle is a game object of childHandler
// (needs more than 3 free object slots). Returns the pool index or 0xffff.
u16 Particle_Spawn(ParticleEmitter* em, f32* baseVel, u16* listHead, f32* offset)
{
    u16 idx = g_particleFreeHead;
    if (idx == 0xffff)
        return 0xffff;
    if ((em->p.flags & PF_CHILD_OBJECT) && next_free_obj < 4)
        return 0xffff;

    Particle* pt = &POOL[idx];
    g_particleFreeHead = (u16)pt->next;
    if (g_particleFreeHead != 0xffff)
        POOL[g_particleFreeHead].prev = -1;
    if (listHead) {
        pt->next = (s16)*listHead;
        if ((u16)pt->next != 0xffff)
            POOL[(u16)pt->next].prev = (s16)idx;
        pt->prev = -1;
        *listHead = idx;
    }
    pt->flags = em->p.flags;

    HalVec3 v;
    if (em->p.spawnRadius != 0.0f) {
        // random point on a disc: rotate dir about (dir x side) by a random angle, scale by a random radius.
        // The x87 keeps the radius unrounded for the x component only (the other two reload the stored float).
        HalQuat q;
        hal_VecCross(&v, (HalVec3*)em->p.dir, (HalVec3*)em->p.side);
        hal_QuatFromAxisAngle(&q, &v, (f32)(crt_rand() % 360));
        hal_QuatRotateVector(&q, (HalVec3*)em->p.dir, &v);
        long double r = (long double)(crt_rand() % 100) * em->p.spawnRadius / 100.0f;
        f32 rf = (f32)r;
        pt->pos[0] = (f32)(r * v.x + offset[0]);
        pt->pos[1] = rf * v.y + offset[1];
        pt->pos[2] = rf * v.z + offset[2];
    } else {
        pt->pos[0] = offset[0];
        pt->pos[1] = offset[1];
        pt->pos[2] = offset[2];
    }

    HalQuat qDir, qSide, qSpread;
    SpreadQuat(&qDir, em->p.spreadDir, (HalVec3*)em->p.dir);
    SpreadQuat(&qSide, em->p.spreadSide, (HalVec3*)em->p.side);
    hal_QuatMul(&qDir, &qSide, &qSpread);

    if (em->p.speedVar != 0.0f) {
        f32 scale = ((f32)(crt_rand() % 100) * em->p.speedVar) / 100.0f + 1.0f - em->p.speedVar / 2.0f;
        hal_QuatRotateVector(&qSpread, (HalVec3*)em->p.vel, &v);
        pt->vel[0] = v.x * scale;
        pt->vel[1] = v.y * scale;
        pt->vel[2] = v.z * scale;
    } else {
        hal_QuatRotateVector(&qSpread, (HalVec3*)em->p.vel, (HalVec3*)pt->vel);
    }
    if (baseVel)
        pt->vel[0] = pt->vel[0] + baseVel[0];
    pt->vel[1] = pt->vel[1] + baseVel[1];
    pt->vel[2] = pt->vel[2] + baseVel[2];

    pt->life = ((f32)(crt_rand() % 100) * em->p.lifeVar) / 100.0f + em->p.life;

    if (em->p.flags & PF_CHILD_OBJECT) {
        // child object particle: +0x28 keeps the life (as f32), +0x24 the object id and +0x26 a weak reference to it
        memcpy(&pt->frameSpeed, &pt->life, sizeof(f32));
        struct { ParticleEmitter* em; Particle* pt; u32 zero0, zero1; } msg = { em, pt, 0, 0 };
        pt->frameCount = Obj_Create(em->p.childHandler, &msg, ((em->p.flags & PF_CHILD_MODE2) != 0) + 1, 0xf);
        pt->framePos = Obj_MakeRef(NODE_NIL, pt->frameCount);
        return idx;
    }

    pt->spr.flags = 0;
    if (em->p.flags & PF_RANDOM_FLIP)
        pt->spr.flags |= (u16)crt_rand() & HALSPR_RANDOM_FLIP;
    pt->frames = em->p.frames;
    if (em->p.numFrames > 1) {
        pt->frameCount = (u16)(em->p.numFrames << 8);
        f32 speed;
        if (em->p.flags & (PF_CLAMP_ANIM | PF_FRAME_RATE_FIXED))
            speed = (f32)em->p.pad6e;
        else
            speed = (f32)pt->frameCount / pt->life;
        pt->frameSpeed = (s16)(s32)(long long)speed;
    } else {
        pt->frameCount = 0x100;
        pt->frameSpeed = 0;
    }
    pt->framePos = 0;
    pt->spr.material = pt->frames[0];

    pt->colors = em->p.colors;
    if (em->p.numColors > 0) {
        pt->colorCount = (u16)(em->p.numColors << 8);
        pt->colorSpeed = (s16)(s32)(long long)((double)pt->colorCount / pt->life);
        pt->spr.flags |= HALSPR_OWN_COLOUR;
        pt->spr.rgba = pt->colors[0];
    } else {
        pt->colorCount = 0x100;
        pt->colorSpeed = 0;
    }
    pt->colorPos = 0;

    pt->spr.height = (f32)em->p.sizeStart / 256.0f;
    pt->spr.width = pt->spr.height;
    if (em->p.sizeEnd != 0 && em->p.sizeEnd != em->p.sizeStart)
        pt->sizeSpeed = (s16)(s32)(long long)((double)((s32)em->p.sizeEnd - (s32)em->p.sizeStart) / pt->life);
    else
        pt->sizeSpeed = 0;
    if (em->p.flags & PF_TRANSLUCENT)
        pt->spr.flags |= HALSPR_TRANSLUCENT;
    return idx;
}
RE_HOOK(0x00473CA7, Particle_Spawn);

// 004742cb: age the emitter's particles by `dt`. Dead particles (life < 0, or a child object that was deleted) go
// back to the free list. The others get gravity (constant forces) and point attractors, drag, and are moved by their
// velocity plus `emitterDelta` (so they trail a moving emitter). Plain particles advance their frame/colour/size
// animation and are linked into `spriteList` (if not NULL) with the position as 10.2 fixed point; child objects
// get message 4 with {emitter, particle, dt, drawCtx}.
void Particle_UpdateList(ParticleEmitter* em, f32 dt, f32* emitterDelta, HalSprite** spriteList, void* drawCtx)
{
    f32 drag = em->p.drag;
    ParticleForce** forces = em->forces;
    f32 gx = 0.0f, gy = 0.0f, gz = 0.0f;
    u16 numPoint = 0;
    for (u16 i = 0; forces[i]; i++) {
        if (!forces[i]->isPoint) {
            gx = gx + forces[i]->accel[0];
            gy = gy + forces[i]->accel[1];
            gz = gz + forces[i]->accel[2];
        } else {
            numPoint++;
        }
    }
    f32 dgx = gx * dt;
    f32 dgy = gy * dt;
    f32 dgz = gz * dt;
    if (numPoint == 0)
        forces = NULL;

    u16 next;
    for (u16 idx = em->particles; idx != 0xffff; idx = next) {
        Particle* pt = &POOL[idx];
        next = (u16)pt->next;
        pt->life = pt->life - dt;

        if (pt->life < 0.0f || ((pt->flags & PF_CHILD_OBJECT) && Ref_GetId(pt->framePos) == NODE_NIL)) {
            if (pt->flags & PF_CHILD_OBJECT) {
                if (Ref_GetId(pt->framePos) != NODE_NIL)
                    Obj_Delete(pt->frameCount);
                List_Free(pt->framePos);
            }
            if ((u16)pt->prev == 0xffff) {
                em->particles = next;
                if (next != 0xffff)
                    POOL[next].prev = -1;
            } else {
                POOL[(u16)pt->prev].next = (s16)next;
                if (next != 0xffff)
                    POOL[next].prev = pt->prev;
            }
            pt->next = (s16)g_particleFreeHead;
            if (g_particleFreeHead != 0xffff)
                POOL[g_particleFreeHead].prev = (s16)idx;
            pt->prev = -1;
            g_particleFreeHead = idx;
            continue;
        }

        f32 ax = dgx, ay = dgy, az = dgz;
        if (forces) {
            for (u16 j = 0; forces[j]; j++) {
                ParticleForce* f = forces[j];
                if (!f->isPoint)
                    continue;
                f32 distSq = ((pt->pos[0] + em->p.pos[0]) - f->pos[0]) * ((pt->pos[0] + em->p.pos[0]) - f->pos[0])
                           + ((pt->pos[1] + em->p.pos[1]) - f->pos[1]) * ((pt->pos[1] + em->p.pos[1]) - f->pos[1])
                           + ((pt->pos[2] + em->p.pos[2]) - f->pos[2]) * ((pt->pos[2] + em->p.pos[2]) - f->pos[2]);
                if (!(distSq < f->radiusSq))
                    continue;
                f32 dist = SqrtF(distSq);
                f32 t = (1.0f - distSq / f->radiusSq) * dt;
                f32 k = f->strength * t / dist;
                if (k != 0.0f) {
                    ax = ((f->pos[0] - pt->pos[0]) - em->p.pos[0]) * k + ax;
                    ay = ((f->pos[1] - pt->pos[1]) - em->p.pos[1]) * k + ay;
                    az = ((f->pos[2] - pt->pos[2]) - em->p.pos[2]) * k + az;
                }
                ax = f->accel[0] * t + ax;
                ay = f->accel[1] * t + ay;
                az = f->accel[2] * t + az;
            }
        }

        pt->vel[0] = pt->vel[0] + ax;
        ax = pt->vel[0] * dt;
        pt->vel[1] = pt->vel[1] + ay;
        ay = pt->vel[1] * dt;
        pt->vel[2] = pt->vel[2] + az;
        az = pt->vel[2] * dt;
        if (drag != 0.0f) {
            ax = ax - ax * drag;
            ay = ay - ay * drag;
            az = az - az * drag;
        }
        pt->pos[0] = ax + emitterDelta[0] + pt->pos[0];
        pt->pos[1] = ay + emitterDelta[1] + pt->pos[1];
        pt->pos[2] = az + emitterDelta[2] + pt->pos[2];

        if (pt->flags & PF_CHILD_OBJECT) {
            if (Ref_GetId(pt->framePos) != NODE_NIL) {
                struct { ParticleEmitter* em; Particle* pt; f32 dt; void* drawCtx; } msg = { em, pt, dt, drawCtx };
                msg_SendToList(pt->frameCount, MSG_DRAW, &msg);
            }
            continue;
        }

        pt->spr.pos[0] = (s16)(s32)(pt->pos[0] * 256.0f * 4.0f);
        pt->spr.pos[1] = (s16)(s32)(pt->pos[1] * 256.0f * 4.0f);
        pt->spr.pos[2] = (s16)(s32)(pt->pos[2] * 256.0f * 4.0f);

        // frame animation: 8.8 position; the speeds are read as unsigned words
        u16 oldPos = pt->framePos & 0xff00;
        pt->framePos = (u16)(s32)((double)pt->framePos + (double)(u16)pt->frameSpeed * dt);
        if ((pt->framePos & 0xff00) != oldPos) {
            if (pt->framePos >= pt->frameCount) {
                if (pt->flags & PF_CLAMP_ANIM) {
                    pt->framePos = pt->frameCount - 0x100;
                    pt->frameSpeed = 0;
                } else {
                    pt->framePos = pt->framePos - pt->frameCount;
                }
            }
            pt->spr.material = pt->frames[pt->framePos >> 8];
        }

        // colour animation (no wrap: the speed makes it reach the last colour as the particle dies)
        oldPos = pt->colorPos & 0xff00;
        pt->colorPos = (u16)(s32)((double)pt->colorPos + (double)(u16)pt->colorSpeed * dt);
        if ((pt->colorPos & 0xff00) != oldPos)
            pt->spr.rgba = pt->colors[pt->colorPos >> 8];

        pt->spr.width = ((f32)pt->sizeSpeed / 256.0f) * dt + pt->spr.width;
        if (pt->spr.width < 0.0001f)
            pt->spr.width = 0.0001f;
        pt->spr.height = pt->spr.width;

        if (spriteList) {
            pt->spr.next = *spriteList;
            if (pt->spr.next)
                pt->spr.next->prev = &pt->spr;
            pt->spr.prev = NULL;
            *spriteList = &pt->spr;
        }
    }
}
RE_HOOK(0x004742CB, Particle_UpdateList);

// 00473545: emitter object handler. Messages: 1 create (params = ParticleEmitterParams, copied into a new record),
// 2 destroy (frees the particles), 3 update (data = f32* dt: accumulate the number of particles to spawn),
// 4 draw (data = view list head pointer: follow the attached object, spawn, update, link the sprite object into the
// view when its cull sphere is visible), 0x1000 return the record.
s32 Particle_EmitterHandler(GameObj* obj, u32 msg, void* data)
{
    ParticleEmitter* vars = obj->data;
    switch (msg & 0xffff) {
    case MSG_CREATE: {
        vars = gsys_malloc(sizeof(ParticleEmitter), 0);
        obj->data = vars;
        if (!vars)
            hal_AssertFail("vars != NULL", kParticleFile, 0xdc);
        hal_MemCopy(vars, data, sizeof(ParticleEmitterParams));
        vars->spawnAccum = 0.0f;
        vars->dtAccum = 0.0f;
        vars->particles = 0xffff;
        vars->forces[0] = NULL;
        vars->attachLink = NODE_NIL;
        vars->attachOffset[2] = 0.0f;
        vars->attachOffset[1] = 0.0f;
        vars->attachOffset[0] = 0.0f;
        vars->velInherit = 0.0f;
        vars->vel[2] = 0.0f;
        vars->vel[1] = 0.0f;
        vars->vel[0] = 0.0f;
        vars->dead = 0;
        // the HAL node/object that carries the sprite list (not every field is initialised, like the original)
        vars->hal.node.children = NULL;
        vars->hal.node.parent = NULL;
        vars->hal.node.prev = NULL;
        vars->hal.node.next = NULL;
        vars->hal.node.objects = &vars->hal.obj;
        vars->hal.node.unk_14 = 0;
        vars->hal.obj.source = NULL;
        vars->hal.obj.prev = NULL;
        vars->hal.obj.next = NULL;
        vars->hal.obj.lights = NULL;
        vars->hal.obj.numNormals = 0;
        vars->hal.obj.numVerts = 0;
        vars->hal.obj.flags = vars->p.meshFlags | HALOBJ_SPRITES;
        vars->hal.obj.prims = NULL;
        hal_ClearObjectViewFlags(&vars->hal.obj);
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        break;
    }
    case MSG_DESTROY:
        List_Free(vars->attachLink);
        if (vars->particles != 0xffff) {
            f32 zero[3] = { 0.0f, 0.0f, 0.0f };
            Particle_UpdateList(vars, 10000.0f, zero, NULL, NULL);
            if (vars->particles != 0xffff)
                hal_AssertFail("vars->particles == NODE_NIL", kParticleFile, 0x104);
        }
        break;
    case MSG_UPDATE:
        if (!vars->dead) {
            vars->spawnAccum = (((f32)(crt_rand() % 100) * vars->p.rateVar) / 100.0f + vars->p.rate) * *(f32*)data + vars->spawnAccum;
        } else {
            vars->spawnAccum = 0.0f;
            if (vars->particles == 0xffff)
                Obj_Delete(((GameObj*)obj)->id);
        }
        vars->dtAccum = vars->dtAccum + *(f32*)data;
        break;
    case MSG_DRAW: {
        f32 delta[3] = { 0.0f, 0.0f, 0.0f };
        if (vars->attachLink != NODE_NIL && 0.0f < vars->dtAccum) {
            u16 target = Ref_GetId(vars->attachLink);
            if (target == NODE_NIL) {
                vars->dead = 1;
            } else {
                ShadowFrame* frame = Obj_GetFrame(target);
                HalMatrix m;
                Frame_ToMatrix(&m, frame, 1.0f);
                hal_MtxTransformPoint(&m, (HalVec3*)vars->attachOffset, (HalVec3*)delta);
                // delta = where the attach point is now minus the emitter position; the emitter moves there
                // (the x87 keeps the unrounded difference on the stack while it stores the rounded one in delta)
                for (int i = 0; i < 3; i++) {
                    long double d = (long double)delta[i] - vars->p.pos[i];
                    delta[i] = (f32)d;
                    vars->p.pos[i] = (f32)(d + vars->p.pos[i]);
                }
                vars->vel[0] = (delta[0] / vars->dtAccum) * vars->velInherit;
                vars->vel[1] = (delta[1] / vars->dtAccum) * vars->velInherit;
                vars->vel[2] = (delta[2] / vars->dtAccum) * vars->velInherit;
                if ((vars->p.flags & PF_FOLLOW_ORIENT) && 1.0f < vars->spawnAccum) {
                    vars->p.dir[0] = frame->fwd[0];
                    vars->p.dir[1] = frame->fwd[1];
                    vars->p.dir[2] = frame->fwd[2];
                    hal_VecCross((HalVec3*)vars->p.side, (HalVec3*)frame->fwd, (HalVec3*)frame->up);
                }
            }
        }
        // new particles are spread backwards along the movement of this frame
        delta[0] = -delta[0] / 4.0f;
        delta[1] = -delta[1] / 4.0f;
        delta[2] = -delta[2] / 4.0f;

        if (!(vars->spawnAccum < 1.0f)) {
            f32 n;
            for (n = 1.0f; vars->spawnAccum >= n; n = n + 1.0f) {
                f32 t = n / vars->spawnAccum + -1.0f;
                f32 off[3] = { delta[0] * t, delta[1] * t, delta[2] * t };
                Particle_Spawn(vars, vars->vel, &vars->particles, off);
                if (vars->p.maxParticles != 0) {
                    vars->p.maxParticles = (s16)(vars->p.maxParticles - 1);
                    if (vars->p.maxParticles == 0) {
                        vars->dead = 1;
                        break;
                    }
                }
            }
            vars->spawnAccum = vars->spawnAccum - (n - 1.0f);
        }
        vars->p.rate = vars->p.rate - vars->p.rateDecay * vars->dtAccum;
        if (vars->p.rate < 0.0f)
            vars->dead = 1;

        vars->hal.obj.prims = NULL;
        Particle_UpdateList(vars, vars->dtAccum, delta, (HalSprite**)&vars->hal.obj.prims, data);
        vars->dtAccum = 0.0f;
        if (vars->hal.obj.prims) {
            hal_MtxSetScale(&vars->hal.node.local, 0.25f, 0.25f, 0.25f);
            hal_MtxSetTranslation(&vars->hal.node.local, vars->p.pos[0], vars->p.pos[1], vars->p.pos[2]);
            if (hal_SphereInView(((DrawMsgArgs*)data)->view, NULL, (HalVec3*)vars->p.pos, vars->p.radius, NULL) & 0xff) {
                // link the emitter's node at the head of the view's node list (data: DrawMsgArgs)
                HalView* view = ((DrawMsgArgs*)data)->view;
                vars->hal.node.next = view->root;
                if (vars->hal.node.next)
                    vars->hal.node.next->prev = &vars->hal.node;
                vars->hal.node.prev = NULL;
                view->root = &vars->hal.node;
            }
        }
        break;
    }
    case MSG_GET_VARS:
        *(ParticleEmitter**)data = vars;
        break;
    }
    return 1;
}
RE_HOOK(0x00473545, Particle_EmitterHandler);

// 00474cd7: debug helper (no callers): an emitter on object `objId` with the particle sprite and colour tables and
// a point force at (113, 0, 115) that is set up but never registered with the emitter; attached to player 0.
void Particle_CreateTestEmitter(u16 objId)
{
    ShadowFrame* frame = Obj_GetFrame(objId);
    if (!frame)
        return;
    ParticleEmitterParams p;
    Particle_InitParams(&p, frame, 0);
    p.frames = g_ParticleSprites;
    p.numFrames = 6;
    p.colors = (u32*)particle_colors;
    p.numColors = 0x10;
    p.sizeStart = 0x19;
    p.sizeEnd = 0x100;
    p.unk58 = 1.0f;
    p.flags |= PF_FOLLOW_ORIENT;
    p.vel[1] = -1.0f;
    p.spreadDir = 0x168;
    u16 em = Particle_CreateEmitter(&p);
    ParticleForce* f = &g_particleTestForce;
    f->isPoint = 1;
    f->pos[0] = 113.0f;
    f->pos[1] = 0.0f;
    f->pos[2] = 115.0f;
    f->accel[0] = 0.0f;
    f->accel[1] = 0.0f;
    f->accel[2] = 0.0f;
    f->radiusSq = 128.0f;
    f->strength = 1.0f;
    Particle_AttachEmitter(em, g_player0Obj, NULL, 0.0f);
}
RE_HOOK(0x00474CD7, Particle_CreateTestEmitter);
