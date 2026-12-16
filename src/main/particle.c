// Particle emitters (particle.c, 0x00473139..0x00473544, 0x00474de0): the thin API around the emitter
// object (handler 0x473545, still original). An emitter is a game object; its ParticleEmitter record
// is fetched with message 0x1000 (GET_VARS).
#include "re/hook.h"
#include "renderer/renderfx.h"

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

#define g_particlePool  RE_GLOBAL(0x0064B79C, void*)
#define g_particleSpr   RE_GLOBAL(0x00704CC4, void*)
#define g_particlePal   RE_GLOBAL(0x00704CC8, void*)
#define g_particleFreeHead RE_GLOBAL(0x0064B770, u16)   // first free particle of the pool, 0xffff none

enum { MSG_GET_VARS = 0x1000, PARTICLE_HANDLER = 0x00473545 };

// Returns the emitter record for object `id`, or NULL.
static ParticleEmitter* GetEmitter(s16 id)
{
    ParticleEmitter* em = NULL;
    if ((u16)id != 0xffff)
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
RE_HOOK(0x0047314f, Particle_UncacheModelNodes);

void Particle_UncacheModel(void** model) { Particle_UncacheModelNodes(*(HalNode**)((u8*)*model + 0x10)); }
RE_HOOK(0x00473139, Particle_UncacheModel);

// 0047331c
void Particle_Shutdown(void)
{
    gsys_free(g_particlePool);
    gsys_free(g_particleSpr);
    gsys_free(g_particlePal);
}
RE_HOOK(0x0047331c, Particle_Shutdown);

// 00473344: returns the object id of the new emitter.
u16 Particle_CreateEmitter(ParticleEmitterParams* params)
{
    return Obj_Create((void*)PARTICLE_HANDLER, params, 4, 0xf);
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
RE_HOOK(0x0047337b, Particle_AddForce);

// 00473404: follow object `objId` at a local offset; particles inherit `velInherit` of its velocity.
void Particle_AttachEmitter(s16 id, s16 objId, f32* offset, f32 velInherit)
{
    if ((u16)id == 0xffff || (u16)objId == 0xffff)
        return;
    ParticleEmitter* em = GetEmitter(id);
    if (!em)
        return;
    if (em->attachLink == 0xffff)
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
RE_HOOK(0x004734b1, Particle_SetEmitterPos);

// 00473504
ParticleEmitter* Particle_GetEmitter(s16 id) { return GetEmitter(id); }
RE_HOOK(0x00473504, Particle_GetEmitter);

// 00474de0
void Particle_DebugPrint(char* text) { hal_DebugPrint(text); }
RE_HOOK(0x00474de0, Particle_DebugPrint);

static const char kParticleFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\particle.c";

// 004731e0: allocate the pool of 128 particles as a doubly linked free list, and load the sprite frame table (part_spr)
// and the colour table (part_pal; the alpha of entry i comes from the dword at index 0x80 + i).
void Particle_Init(void)
{
    Particle* pool = gsys_malloc(0x3600, 0);
    g_particlePool = pool;
    if (!pool)
        hal_AssertFail("particle_pool != NULL", kParticleFile, 0x48);
    pool = g_particlePool;
    for (int i = 0; i < 0x80; i++) {
        pool[i].prev = (i == 0) ? 0xffff : (u16)(i - 1);
        pool[i].next = (i == 0x7f) ? 0xffff : (u16)(i + 1);
    }
    g_particleFreeHead = 0;
    g_particleSpr = Texture_LoadSet("part_spr", NULL, NULL, 0, 0);
    g_particlePal = Data_Load("part_pal");
    if (!g_particlePal)
        hal_AssertFail("particle_colors != NULL", kParticleFile, 0x58);
    for (int i = 0; i < 0x80; i++)
        ((u8*)g_particlePal)[i * 4 + 3] = ((u8*)g_particlePal)[i * 4 + 0x200];
}
RE_HOOK(0x004731e0, Particle_Init);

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
    p->frames = g_particleSpr;
    p->colors = NULL;
    p->numFrames = 0;
    p->numColors = 0;
    p->sizeStart = 0xc;
    p->sizeEnd = 0;
    p->maxParticles = 0;
    p->flags = 1;
    p->meshFlags = 0;
    p->radius = 5.0f;
}
RE_HOOK(0x00474b52, Particle_InitParams);
