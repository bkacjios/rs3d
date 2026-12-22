// main/sfx_jens.c (funcmap name): water spray, smoke, dust, fire and impact effects, 00482082-00486c6f. Visual only.
#include "sfx_local.h"

#define SFX_WATERSPRAY_HANDLER ((void*)RE_CODE(0x004826C4))
#define SFX_WRECKSMOKE_HANDLER ((void*)RE_CODE(0x00484534))
#define SFX_SPRITE_HANDLER     ((void*)RE_CODE(0x0048505F))
#define SFX_EMBER_HANDLER      ((void*)RE_CODE(0x00483DEC))

// Creation block of Sfx_WaterSprayHandler (0x20 bytes). type 0 = attached spray, 1 = ring, 2 = splash, 3 = column.
typedef struct SfxSprayParams {
    f32* dims;       // +0x00 three floats (radius, a, radius)
    void* pos;       // +0x04
    void* dir;       // +0x08 Sfx_SpawnWaterColumn only
    f32 grow;        // +0x0c radius growth (r1 - r0)
    f32 invLife;     // +0x10
    u32 unk14;
    f32 extra;       // +0x18
    u16 parentObj;   // +0x1c 0xffff = none
    u16 type;        // +0x1e
} SfxSprayParams;
_Static_assert(sizeof(SfxSprayParams) == 0x20, "SfxSprayParams");

// Emitter parameter block with the defaults every smoke/dust/fire spawner sets: radius 5, dir +Z, side +X.
static void Sfx_InitEmitter(SfxEmitterParams* p, HalVec3* pos)
{
    __builtin_memset(p, 0, sizeof *p);
    p->radius = 5.0f;
    p->pos = *pos;
    p->dir = (HalVec3){0.0f, 0.0f, 1.0f};
    p->side = (HalVec3){1.0f, 0.0f, 0.0f};
    p->meshFlags = 0x9000000;
}

// 004836f3: distance from the camera (viewport 0 view matrix translation).
f32 __cdecl Sfx_DistanceToCamera(HalVec3* pos)
{
    HalMatrix* v = &Viewport_ActiveCamera(0)->view;
    HalVec3 d = {pos->x - v->t.x, pos->y - v->t.y, pos->z - v->t.z};
    return hal_VecLength(&d);
}
RE_HOOK(0x004836F3, Sfx_DistanceToCamera);

// 0048393b: in front of the camera (angle cos > 0.17365 = within 80 degrees of the view axis) and farther than 0.
// *outDist receives the distance.
u8 __cdecl Sfx_IsVisible(HalVec3* pos, f32* outDist)
{
    HalMatrix* v = &Viewport_ActiveCamera(0)->view;
    HalVec3 d = {pos->x - v->t.x, pos->y - v->t.y, pos->z - v->t.z};
    HalVec3 fwd = {v->m[2], v->m[5], v->m[8]};
    *outDist = hal_VecLength(&d);
    if (!(*outDist <= 0.0f) && !(hal_VecDot(&fwd, &d) / *outDist <= 0.17364799976348877f)) return 1;
    return 0;
}
RE_HOOK(0x0048393B, Sfx_IsVisible);

// 004830a1: splash: spray object (type 2), dust puff and a flat flash at the water surface.
void __cdecl Sfx_SpawnWaterSplash(HalVec3* pos, f32 size, f32 height, f32 a, f32 life, f32 b)
{
    if (!g_sfxWaterSpray) return;
    f32 dims[3] = {size, a, size};
    SfxSprayParams p;
    p.parentObj = 0xffff;
    p.type = 2;
    p.pos = pos;
    p.dims = dims;
    p.extra = life;
    p.invLife = 1.0f / b;
    p.grow = height - size;
    Obj_Create(SFX_WATERSPRAY_HANDLER, &p, 1, 0xf);
    Sfx_SpawnDustPuff(pos, height * 0.75f, life * 0.4f);
    HalVec3 fp = {pos->x, pos->y - g_waterLevelOffs - 0.05f, pos->z};
    Sfx_SpawnFlash(&fp, NULL, NULL, size * 0.3f, height * 0.6f, b * 2.2f);
}
RE_HOOK(0x004830A1, Sfx_SpawnWaterSplash);

// 00483197: smoke column emitter, optionally attached to parentObj (0xffff = free). a = size, d scales the particle cap.
u16 __cdecl Sfx_SpawnSmokeEmitter(HalVec3* pos, s16 parentObj, f32 size, f32 a, f32 rate, f32 count)
{
    f32 s0 = 1.0f * a * 0.5f;
    f32 s1 = 3.0f * a * 0.5f;
    if (g_sfxReduced) size = size * 0.5f;
    SfxEmitterParams p;
    Sfx_InitEmitter(&p, pos);
    p.vel.y = -1.0f * rate;
    p.spawnRadius = 0.1f * size * 0.25f;
    p.rate = 4.0f * size;
    p.life = 1.0f * size / rate;
    p.drag = 0.8f;
    p.unk58 = 1.0f;
    p.frames = g_ParticleSprites + 0x18 / 2;
    p.colors = g_ParticleColors;
    p.numFrames = 2;
    p.numColors = 0x10;
    p.sizeStart = (u16)(s32)(256.0f * s0 + 1.0f);
    p.sizeEnd = (u16)(s32)(256.0f * s1 + 1.0f);
    p.maxParticles = (s16)(s32)(p.rate * count);
    p.flags = 3;
    u16 id = Particle_CreateEmitter(&p);
    if ((u16)parentObj != 0xffff) Particle_AttachEmitter(id, (u16)parentObj, NULL, 0.0f);
    return id;
}
RE_HOOK(0x00483197, Sfx_SpawnSmokeEmitter);

// 0048335d: dust puff scaled by the camera distance, with a drag force.
u16 __cdecl Sfx_SpawnDustPuff(HalVec3* pos, f32 size, f32 life)
{
    size = Sfx_DistanceToCamera(pos) / 4.5f * size;
    f32 s0 = 1.0f * size * 0.5f;
    f32 s1 = 3.0f * size * 0.5f;
    SfxEmitterParams p;
    Sfx_InitEmitter(&p, pos);
    p.vel.y = -1.0f * life;
    p.spawnRadius = 0.025f;
    p.spreadDir = 30;
    p.spreadSide = 30;
    p.rate = 60.0f;
    p.life = 0.5f;
    p.drag = 0.05f;
    p.unk58 = 1.0f;
    p.frames = g_ParticleSprites + 0x1c / 2;
    p.numFrames = 1;
    p.colors = (u32*)((u8*)g_ParticleColors + (g_CurrentLevel == 4 ? 0xc0 : 0x80));
    p.numColors = 0x10;
    p.sizeStart = (u16)(s32)(256.0f * s0 + 1.0f);
    p.sizeEnd = (u16)(s32)(256.0f * s1 + 1.0f);
    p.maxParticles = 0x14;
    p.flags = 3;
    u16 id = Particle_CreateEmitter(&p);
    Particle_AddForce(id, g_sfxForceDust);
    return id;
}
RE_HOOK(0x0048335D, Sfx_SpawnDustPuff);

// 0048351c: fire emitter attached to parentObj (does nothing for 0xffff). `rate` == 0 is treated as 1.
u16 __cdecl Sfx_SpawnFireEmitter(HalVec3* pos, s16 parentObj, f32 size, f32 a, f32 rate, f32 count)
{
    if ((u16)parentObj == 0xffff) return 0xffff;
    f32 s0 = 1.0f * a * 0.5f;
    f32 s1 = 3.0f * a * 0.5f;
    if (rate == 0.0f) rate = 1.0f;
    SfxEmitterParams p;
    Sfx_InitEmitter(&p, pos);
    p.vel.y = -1e-4f;
    p.spawnRadius = 0.1f * size * 0.25f;
    p.rate = 4.0f * size;
    p.life = 1.0f * size / rate;
    p.drag = 0.8f;
    p.unk58 = 1.0f;
    p.frames = (u16*)RE_ADDR(0x00704120);
    p.numFrames = 0x14;
    p.pad6e = 0x1400;
    p.colors = NULL;
    p.numColors = 0;
    p.sizeStart = (u16)(s32)(256.0f * s0 + 1.0f);
    p.sizeEnd = (u16)(s32)(256.0f * s1 + 1.0f);
    p.maxParticles = (s16)(s32)(p.rate * count);
    p.flags = 0x1b;
    u16 id = Particle_CreateEmitter(&p);
    Particle_AttachEmitter(id, (u16)parentObj, NULL, 0.0f);
    return id;
}
RE_HOOK(0x0048351C, Sfx_SpawnFireEmitter);

// 0048373c: smoke puff, only when visible; fewer particles with distance.
u16 __cdecl Sfx_SpawnSmokePuff(HalVec3* pos, f32 size, f32 life)
{
    f32 dist;
    if (!Sfx_IsVisible(pos, &dist)) return 0xffff;
    s32 maxP = 20;
    if (!(dist <= 6.0f)) {
        maxP = (s32)((f32)maxP * 6.0f / dist);
        if (maxP < 1) maxP = 1;
    }
    size = dist / 4.5f * size;
    f32 s1 = 3.0f * size * 0.5f;
    f32 s2 = 1.0f * size * 0.0005f;
    SfxEmitterParams p;
    Sfx_InitEmitter(&p, pos);
    p.vel.y = -1.0f * life;
    p.spawnRadius = 0.025f;
    p.spreadDir = 360;
    p.spreadSide = 360;
    p.rate = 120.0f;
    p.life = 1.0f;
    p.unk58 = 1.0f;
    p.frames = g_ParticleSprites + 0x1e / 2;
    p.colors = (u32*)((u8*)g_ParticleColors + 0x100);
    p.numFrames = 1;
    p.numColors = 0x10;
    p.sizeStart = (u16)(s32)(256.0f * s1 + 1.0f);
    p.sizeEnd = (u16)(s32)(256.0f * s2 + 1.0f);
    p.maxParticles = (s16)maxP;
    p.flags = 0xb;
    u16 id = Particle_CreateEmitter(&p);
    Particle_AddForce(id, g_sfxForceSmoke);
    return id;
}
RE_HOOK(0x0048373C, Sfx_SpawnSmokePuff);

// 00483c0f: expanding water ring (spray object type 1).
void __cdecl Sfx_SpawnWaterRing(HalVec3* pos, f32 r0, f32 r1, f32 a, f32 life)
{
    if (!g_sfxWaterSpray) return;
    f32 dims[3] = {r0, a, r0};
    SfxSprayParams p;
    p.parentObj = 0xffff;
    p.type = 1;
    p.pos = pos;
    p.dims = dims;
    p.extra = a;
    p.invLife = 1.0f / life;
    p.grow = r1 - r0;
    Obj_Create(SFX_WATERSPRAY_HANDLER, &p, 1, 0xf);
}
RE_HOOK(0x00483C0F, Sfx_SpawnWaterRing);

// 00484243: water column (spray object type 3) along dir.
void __cdecl Sfx_SpawnWaterColumn(HalVec3* pos, HalVec3* dir, f32 r0, f32 r1, f32 a, f32 b, f32 life)
{
    if (!g_sfxWaterSpray) return;
    f32 dims[3] = {r0, a, r0};
    SfxSprayParams p;
    p.parentObj = 0xffff;
    p.type = 3;
    p.pos = pos;
    p.dims = dims;
    p.extra = b;
    p.invLife = 1.0f / life;
    p.grow = r1 - r0;
    p.dir = dir;
    Obj_Create(SFX_WATERSPRAY_HANDLER, &p, 1, 0xf);
}
RE_HOOK(0x00484243, Sfx_SpawnWaterColumn);

// 004839d9: bullet hits the ground (type 0) or water (type 1); returns 1 for water. On land: scorch flash, decal for
// the player's own shots, rare debris or smoke; level 0xd adds embers high up. On water: dust, flash and ring.
u8 __cdecl Sfx_SpawnGroundImpact(HalVec3* pos, HalVec3* vel, u16 objId)
{
    s32 type = World_GetSurfaceType(pos->x, pos->z, g_HeightCache);
    if (type == 0) {
        Flash_Spawn(&pos->x, 0.5f, g_sfxHitColor);
#ifdef RE_N64
        // N64 0x8007483C: the decal, debris, smoke and embers only for the player's own shots
        if (objId != Player_GetObjId(0))
            return 0;
#endif
        if (objId == Player_GetObjId(0) && g_lastDecalTime + 0.1f < g_missionTime) {
            g_lastDecalTime = g_missionTime;
            Shadow_CreateDecal(pos->x, pos->z, 0.08f, 0.08f, 0xc);
        }
        s32 r = crt_rand() % 100;
        if (r < 2) {
            HalVec3 d = {vel->x, -1.0f, vel->z};
            Sfx_SpawnDebris(pos, &d, 20.0f, 0.5f, 0.1f);
        } else if (r < 10) {
            Sfx_SpawnSmokeEmitter(pos, (s16)0xffff, 1.2f, 0.25f, 0.8f, 0.5f);
        }
        if (g_CurrentLevel == 0xd && !(pos->y < 10.0f)) Sfx_SpawnEmbers(pos, 0.1f);
        return 0;
    }
    if (type != 1) return 0;
    HalVec3 p = {pos->x, 0.0f, pos->z};
    p.y = World_GetHeight(p.x, p.z, g_HeightCache, NULL) - g_waterLevelOffs;
    if (g_CurrentLevel != 0xd) {
        Sfx_SpawnDustPuff(&p, 0.1f, 0.4f);
        Flash_Spawn(&p.x, 0.5f, g_sfxRingColor);
        Sfx_SpawnWaterRing(&p, 0.05f, 0.4f, 0.3f, 0.3f);
    } else if (objId == Player_GetObjId(0)) {
        Sfx_SpawnEmbers(pos, 0.1f);
    }
    return 1;
}
RE_HOOK(0x004839D9, Sfx_SpawnGroundImpact);

// 004844ce: fire ball at pos; with `persistent` also a long-lived smoke object that follows objId.
void __cdecl Sfx_SpawnBurningWreck(HalVec3* pos, u16 objId, f32 size, u8 persistent)
{
    if (pos) Fireball_SpawnEx(&pos->x, size, size * 2.0f, NULL);
    if (persistent) {
        struct { f32 a; f32 size; u16 objId; u16 pad; } p = {0.6f, size, objId, 0};
        Obj_Create(SFX_WRECKSMOKE_HANDLER, &p, 4, 0xa);
    }
}
RE_HOOK(0x004844CE, Sfx_SpawnBurningWreck);

// 00484fd5: billboard sprite object (priority 0x64). life <= 0 counts as 1.
s16 __cdecl Sfx_SpawnSprite(HalVec3* pos, u16 objId, f32 a, f32 b, f32 s0, f32 s1, f32 s2, f32 s3, f32 s4, f32 life)
{
    struct { HalVec3* pos; f32 a; f32 b; f32 invLife; f32 s0, s1, s2, s3, s4; u16 objId; u16 pad; } p;
    p.pos = pos;
    f32 l = (life > 0.0f) ? life : 1.0f;
    p.invLife = 1.0f / l;
    p.a = a;
    p.b = b;
    p.objId = objId;
    p.s0 = s0;
    p.s1 = s1;
    p.s2 = s2;
    p.s3 = s3;
    p.s4 = s4;
    return (s16)Obj_Create(SFX_SPRITE_HANDLER, &p, 1, 0x64);
}
RE_HOOK(0x00484FD5, Sfx_SpawnSprite);

// 00485508: sprite with the default scales.
void __cdecl Sfx_SpawnSpriteDefault(HalVec3* pos, u16 objId, f32 a, f32 b, f32 life)
{
    Sfx_SpawnSprite(pos, objId, a, b, 1.3333334f, 1.0f, 1.0f, 3.0f, 0.5f, life);
}
RE_HOOK(0x00485508, Sfx_SpawnSpriteDefault);

// 00485543: out = pos - vel * t (posVel = position followed by velocity).
void __cdecl Sfx_BacktrackPos(f32* posVel, void* unused, f32* out, f32 t)
{
    out[0] = posVel[0] - posVel[3] * t;
    out[1] = posVel[1] - posVel[4] * t;
    out[2] = posVel[2] - posVel[5] * t;
}
RE_HOOK(0x00485543, Sfx_BacktrackPos);

// 00485585
void __cdecl Sfx_RandomSurfacePoint(u16 objId, f32* outWorld, f32 scale)
{
    Sfx_RandomSurfacePointEx(objId, outWorld, NULL, scale);
}
RE_HOOK(0x00485585, Sfx_RandomSurfacePoint);

// 00483c7e: burst of embers on the ground below pos (count shrinks with distance, at most 7), a flash and a smoke
// puff. The original callers also push two more arguments that are ignored.
void __cdecl Sfx_SpawnEmbers(HalVec3* pos, f32 size)
{
    u8 colA[4] = {0x80, 0x30, 0x30, 0xff};
    u8 colB[4] = {0x7c, 0x22, 0x06, 0xff};
    f32 d = Sfx_DistanceToCamera(pos) / 2.5f;
    size = size * d;
    s32 n = (s32)((d > 0.0f) ? 7.0f / d : 1.0f);
    if (n > 7) n = 7;
    HalVec3 p = {pos->x, 0.0f, pos->z};
    p.y = World_GetHeight(p.x, p.z, g_HeightCache, NULL);
    struct { HalVec3* pos; void* colA; void* colB; f32 size; u16 id; u16 pad; } prm;
    prm.pos = &p;
    prm.id = 0xffff;
    prm.colA = colA;
    prm.colB = colB;
    for (s32 i = 0; i < n; i++) {
        prm.size = ((f32)(crt_rand() & 0x7f) - 64.0f) / 1280.0f + size;
        if (prm.size <= 0.0f) prm.size = 0.001f;
        Obj_Create(SFX_EMBER_HANDLER, &prm, 1, 0xa);
    }
    Sfx_SpawnExplosionFlash(0x8002, &p, NULL, colA, 0.05f, 0.18f, 0.4f, 0.5f);
    Sfx_SpawnSmokePuff(&p, 0.1f, 0.4f);
}
RE_HOOK(0x00483C7E, Sfx_SpawnEmbers);

// 004842b8: half extents of an object's bounding box scaled by its node matrix (column lengths, in double
// precision) and, when `center` is given, the box centre in the object's own frame.
void __cdecl Sfx_GetObjectExtents(u16 objId, f32* halfSize, f32* center)
{
    GameObj* obj = Obj_Get(objId);
    u8* inst = (u8*)obj->inst;
    HalMatrix* mtx = (HalMatrix*)(inst + 0x28);
    HalVec3* bmin = (HalVec3*)(*(u8**)inst + 0x5c);
    HalVec3* bmax = (HalVec3*)(*(u8**)inst + 0x68);
    HalVec3 p0, p1;
    hal_MtxTransformPoint(mtx, bmin, &p0);
    hal_MtxTransformPoint(mtx, bmax, &p1);
    double dx = (double)(bmax->x - bmin->x);
    halfSize[0] = (f32)(crt_sqrt((double)(mtx->m[0] * mtx->m[0] + mtx->m[3] * mtx->m[3] + mtx->m[6] * mtx->m[6])) * dx);
    double dy = (double)(bmax->y - bmin->y);
    halfSize[1] = (f32)(crt_sqrt((double)(mtx->m[1] * mtx->m[1] + mtx->m[4] * mtx->m[4] + mtx->m[7] * mtx->m[7])) * dy);
    double dz = (double)(bmax->z - bmin->z);
    halfSize[2] = (f32)(crt_sqrt((double)(mtx->m[2] * mtx->m[2] + mtx->m[5] * mtx->m[5] + mtx->m[8] * mtx->m[8])) * dz);
    if (center) {
        center[0] = (p1.x - p0.x) / 2.0f + p0.x;
        center[1] = (p1.y - p0.y) / 2.0f + p0.y;
        center[2] = (p1.z - p0.z) / 2.0f + p0.z;
        HalMatrix fm, inv;
        Frame_ToMatrix(&fm, Obj_GetFrame(objId), 1.0f);
        hal_MtxInverse(&inv, &fm);
        hal_MtxTransformPoint(&inv, (HalVec3*)center, (HalVec3*)center);
    }
}
RE_HOOK(0x004842B8, Sfx_GetObjectExtents);

// Random offset in [-0.5, 0.5) of a box half extent along one axis: ((rand & 0x7f) - 64) / (64 / (half * 0.5 * scale)).
static f32 Sfx_RandomOnAxis(f32 half, f32 scale)
{
    f32 r = (f32)(crt_rand() & 0x7f) - 64.0f;
    return r / (64.0f / (half * 0.5f * scale));
}

// 004855a1: random point on one of the three camera-facing sides of an object's bounding box (scaled by `scale`).
// outWorld gets the world position, outLocal (optional) the point in the object's frame before the final transform.
void __cdecl Sfx_RandomSurfacePointEx(u16 objId, f32* outWorld, f32* outLocal, f32 scale)
{
    Camera* cam = Viewport_ActiveCamera(0);
    ObjFrame* f = Obj_GetFrame(objId);
    HalVec3 v = {f->pos.x - cam->view.t.x, f->pos.y - cam->view.t.y, f->pos.z - cam->view.t.z};
    f32 len = hal_VecLength(&v);
    if (len == 0.0f) {
        outWorld[0] = f->pos.x;
        outWorld[1] = f->pos.y;
        outWorld[2] = f->pos.z;
        return;
    }
    v.x /= len;
    v.y /= len;
    v.z /= len;
    f32 dotFwd = hal_VecDot(&f->fwd, &v);
    f32 dotUp = hal_VecDot(&f->up, &v);
    HalVec3 right;
    hal_VecCross(&right, &f->up, &f->fwd);
    f32 dotRight = hal_VecDot(&right, &v);
    f32 half[3], center[3];
    Sfx_GetObjectExtents(objId, half, center);
    HalVec3 p;
    switch (crt_rand() % 3) {
    case 0:
        p.x = Sfx_RandomOnAxis(half[0], scale);
        p.y = Sfx_RandomOnAxis(half[1], scale);
        p.z = dotFwd < 0.0f ? half[2] * 0.5f * scale : half[2] * -0.5f * scale;
        break;
    case 1:
        p.x = Sfx_RandomOnAxis(half[0], scale);
        p.y = dotUp < 0.0f ? half[1] * 0.5f * scale : half[1] * -0.5f * scale;
        p.z = Sfx_RandomOnAxis(half[2], scale);
        break;
    case 2:
        p.x = dotRight < 0.0f ? half[0] * 0.5f * scale : half[0] * -0.5f * scale;
        p.y = Sfx_RandomOnAxis(half[1], scale);
        p.z = Sfx_RandomOnAxis(half[2], scale);
        break;
    }
    p.x = center[0] + p.x;
    p.y = center[1] + p.y;
    p.z = center[2] + p.z;
    if (outLocal) {
        outLocal[0] = p.x;
        outLocal[1] = p.y;
        outLocal[2] = p.z;
    }
    HalMatrix fm;
    Frame_ToMatrix(&fm, f, 1.0f);
    hal_MtxTransformPoint(&fm, &p, (HalVec3*)outWorld);
}
RE_HOOK(0x004855A1, Sfx_RandomSurfacePointEx);

// 004858c4
void __cdecl Sfx_RandomSurfacePointLocal(u16 objId, f32* outLocal, f32 scale)
{
    f32 world[3];
    Sfx_RandomSurfacePointEx(objId, world, outLocal, scale);
}
RE_HOOK(0x004858C4, Sfx_RandomSurfacePointLocal);

// 004858e7: top face of an object's bounding box (scaled by `scale`) in world space: *origin is the corner, *edgeX and
// *edgeZ are the two edge vectors from it.
void __cdecl Sfx_GetObjectFace(u16 objId, f32* origin, f32* edgeX, f32* edgeZ, f32 scale)
{
    HalMatrix m;
    Frame_ToMatrix(&m, Obj_GetFrame(objId), 1.0f);
    f32 half[3], c[3];
    Sfx_GetObjectExtents(objId, half, c);
    HalVec3 p;
    p.x = c[0] - half[0] * 0.5f * scale;
    p.y = half[1] * 0.5f * scale + c[1];
    p.z = c[2] - half[2] * 0.5f * scale;
    hal_MtxTransformPoint(&m, &p, (HalVec3*)origin);
    p.x = half[0] * 0.5f * scale + c[0];
    p.y = half[1] * 0.5f * scale + c[1];
    p.z = c[2] - half[2] * 0.5f * scale;
    hal_MtxTransformPoint(&m, &p, &p);
    edgeX[0] = p.x - origin[0];
    edgeX[1] = p.y - origin[1];
    edgeX[2] = p.z - origin[2];
    p.x = c[0] - half[0] * 0.5f * scale;
    p.y = half[1] * 0.5f * scale + c[1];
    p.z = half[2] * 0.5f * scale + c[2];
    hal_MtxTransformPoint(&m, &p, &p);
    edgeZ[0] = p.x - origin[0];
    edgeZ[1] = p.y - origin[1];
    edgeZ[2] = p.z - origin[2];
}
RE_HOOK(0x004858E7, Sfx_GetObjectFace);

// 00485a4a: effect for a hit record {?, u16 type at +4, HalVec3* pos at +8}. Types 10, 11, 13 and 14 explode, 12 burns
// and everything but 8 and 9 below 8 / above 14 makes a smoke puff plus a small explosion.
void __cdecl Sfx_SpawnImpactByType(u8* rec)
{
    HalVec3* src = *(HalVec3**)(rec + 8);
    if (!src) return;
    HalVec3 pos;
    if (RE_GLOBAL(0x00704D28, u32) == 0) Sfx_BacktrackPos((f32*)src, NULL, (f32*)&pos, 0.2f);
    else pos = *src;
    switch ((u32)*(u16*)(rec + 4) - 8) {
    case 0:
    case 1:
        break;
    case 4:
        Sfx_SpawnBurningWreck(&pos, 0xffff, 0.4f, 0);
        break;
    case 2:
    case 3:
    case 5:
    case 6:
        Explosion_Spawn((f32*)&pos, 0.6f);
        break;
    default:
        Sfx_SpawnSmokePuff(&pos, 0.05f, 0.2f);
        Explosion_Spawn((f32*)&pos, 0.2f);
        break;
    }
}
RE_HOOK(0x00485A4A, Sfx_SpawnImpactByType);

// 00484ea2: big explosion: two flashes and, when the point is more than 2 units above the ground, a ground decal.
void __cdecl Sfx_SpawnBigExplosion(HalVec3* pos, f32 scale)
{
    u8 col[4] = {0xe7, 0xfa, 0xff, 0xff};
    Sfx_SpawnExplosionFlash(3, pos, NULL, col, 0.1f * scale, 0.7f * scale, 0.7f * scale, 0.37f * scale);
    Sfx_SpawnExplosionFlash(1, pos, NULL, col, 0.15f * scale, 1.5f * scale, 0.5f * scale, 0.7f * scale);
    f32 h = World_GetHeight(pos->x, pos->z, g_HeightCache, NULL);
    if (h - 2.0f < pos->y) {
        struct { f32 x, y, z, size; u16 type; u16 pad; u32 color; u8 a, b; u16 pad2; f32 life; } d;
        d.x = pos->x;
        d.y = h - 2.0f;
        d.z = pos->z;
        d.size = 4.0f;
        d.color = RE_GLOBAL(0x00704070, u32);
        d.a = 0x30;
        d.b = 0x40;
        d.life = 30.0f;
        d.type = 0x300;
        Obj_Create((void*)RE_CODE(0x004D40E1), &d, 2, 0xf);
    }
}
RE_HOOK(0x00484EA2, Sfx_SpawnBigExplosion);

// 0048266d: attach a water spray object (type 0) to objId; the priority is the owner's plus one. Returns 0xffff
// without the spray model.
u16 __cdecl Sfx_AttachWaterSpray(u16 objId, f32* dims)
{
    if (!g_sfxWaterSpray) return 0xffff;
    SfxSprayParams p;
    p.parentObj = objId;
    p.dims = dims;
    p.type = 0;
    return Obj_Create(SFX_WATERSPRAY_HANDLER, &p, 1, Obj_Get(objId)->priority + 1);
}
RE_HOOK(0x0048266D, Sfx_AttachWaterSpray);

// Creation block of the wake / surface impact spray handler (0x00486107, 0x30 bytes).
typedef struct SfxWakeParams {
    HalVec3* pos;     // +0x00
    HalVec3* vel;     // +0x04 velocity of the object
    void* colA;       // +0x08
    void* colB;       // +0x0c
    f32 halfSize;     // +0x10
    f32 c;            // +0x14
    f32 a;            // +0x18
    f32 b;            // +0x1c
    f32 invLife;      // +0x20
    f32 scale;        // +0x24
    f32 k;            // +0x28 always 0.3
    u16 objId;        // +0x2c
    u16 pad;
} SfxWakeParams;
_Static_assert(sizeof(SfxWakeParams) == 0x30, "SfxWakeParams");

#define SFX_WAKE_HANDLER ((void*)RE_CODE(0x00486107))

// 00486054: wake spray behind a moving frame (needs a velocity at +0x24 of the record). pos is really an ObjBody*.
void __cdecl Sfx_SpawnWake(u16 objId, HalVec3* pos, f32 size, f32 a, f32 b, f32 c, f32 d, HalVec3* vel, f32 scale)
{
    if (!g_sfxWaterSpray) return;
    if (c <= 0.0f) return;
    if (hal_VecLength((HalVec3*)((u8*)pos + 0x24)) <= 0.0f) return;
    SfxWakeParams p;
    p.pos = pos;
    p.halfSize = size / 2.0f;
    p.c = c;
    p.a = a;
    p.b = b;
    p.invLife = 1.0f / d;
    p.objId = objId;
    p.vel = vel;
    p.scale = scale;
    p.k = 0.3f;
    p.colA = (void*)RE_ADDR(0x005FAED4);
    p.colB = NULL;
    Obj_Create(SFX_WAKE_HANDLER, &p, 2, 0xf);
}
RE_HOOK(0x00486054, Sfx_SpawnWake);

// 004867f3: smoke emitter of a node: sprite 0x1c, 5 particles, attached to `parentObj` at *offset.
u16 __cdecl Sfx_AttachEmitterToNode(u16 parentObj, HalVec3* pos, f32* offset, f32 size, f32 rate, u32* colors)
{
    if (parentObj == 0xffff) Assert_Fail((char*)RE_ADDR(0x005FB244), (char*)RE_ADDR(0x005FB214), 0x7f3);
    f32 s0 = 1.0f * size * 0.5f;
    f32 s1 = 3.0f * size * 0.5f;
    SfxEmitterParams p;
    Sfx_InitEmitter(&p, pos);
    p.vel.y = -1.0f * rate;
    p.spawnRadius = 0.025f;
    p.spreadDir = 30;
    p.spreadSide = 30;
    p.rate = 10.0f;
    p.life = 0.5f;
    p.drag = 0.05f;
    p.unk58 = 1.0f;
    p.frames = g_ParticleSprites + 0x1c / 2;
    if (colors) p.colors = colors;
    else p.colors = (u32*)((u8*)g_ParticleColors + (g_CurrentLevel == 4 ? 0xc0 : 0x80));
    p.numFrames = 1;
    p.numColors = 0x10;
    p.sizeStart = (u16)(s32)(256.0f * s0 + 1.0f);
    p.sizeEnd = (u16)(s32)(256.0f * s1 + 1.0f);
    p.maxParticles = 5;
    p.flags = 3;
    u16 id = Particle_CreateEmitter(&p);
    Particle_AddForce(id, g_sfxForceDust);
    Particle_AttachEmitter(id, parentObj, offset, 0.0f);
    return id;
}
RE_HOOK(0x004867F3, Sfx_AttachEmitterToNode);

// 004869eb: spray where an object touches the ground or water (rate limited to every 4/8 frames of 1/30 s), plus on
// level 13 a few embers and a smoke puff. pos is really an ObjBody* (velocity at +0x24).
void __cdecl Sfx_SpawnSurfaceImpact(u16 objId, HalVec3* pos, f32 size, f32 a, f32 b, f32 c, f32 d, HalVec3* vel, f32 scale)
{
    if (!g_sfxWaterSpray) return;
    if (g_missionTime < RE_GLOBAL(0x0064BCE0, f32)) return;
    RE_GLOBAL(0x0064BCE0, f32) = (1.0f / 30.0f) * (g_sfxReduced ? 8.0f : 4.0f) + g_missionTime;
    if (!(c <= 0.0f) && !(hal_VecLength((HalVec3*)((u8*)pos + 0x24)) <= 0.0f)) {
        SfxWakeParams p;
        if (World_GetSurfaceType(pos->x, pos->z, g_HeightCache) == 0) {
            p.colB = g_sfxHitColor;
            p.colA = p.colB;
        } else {
            p.colA = (void*)RE_ADDR(0x005FAED4);
            p.colB = NULL;
        }
        p.pos = pos;
        p.halfSize = size / 2.0f;
        p.c = c;
        p.a = a;
        p.b = b;
        p.invLife = 1.0f / d;
        p.objId = objId;
        p.vel = vel;
        p.scale = scale;
        p.k = 0.3f;
        Obj_Create(SFX_WAKE_HANDLER, &p, 2, 0xf);
    }
    if (g_CurrentLevel != 13) return;
    u8 colA[4] = {0xc4, 0x60, 0x60, 0xff};
    u8 colB[4] = {0xa6, 0x39, 0x1c, 0xff};
    f32 dist = Sfx_DistanceToCamera(pos) / 2.5f;
    f32 sz = dist * 0.05f;
    s32 n = (s32)((dist > 0.0f) ? 7.0f / dist : 1.0f);
    if (n > 7) n = 7;
    HalVec3 p3 = {pos->x, 0.0f, pos->z};
    p3.y = World_GetHeight(p3.x, p3.z, g_HeightCache, NULL);
    struct { HalVec3* pos; void* colA; void* colB; f32 size; u16 id; u16 pad; } prm;
    prm.pos = &p3;
    prm.id = 0xffff;
    prm.colA = colA;
    prm.colB = colB;
    for (s32 i = 0; i < n; i++) {
        prm.size = ((f32)(crt_rand() & 0x7f) - 64.0f) / 1280.0f + sz;
        if (prm.size <= 0.0f) prm.size = 0.001f;
        Obj_Create(SFX_EMBER_HANDLER, &prm, 1, 0xa);
    }
    Sfx_SpawnSmokePuff(&p3, 0.1f, 0.5f);
}
RE_HOOK(0x004869EB, Sfx_SpawnSurfaceImpact);
