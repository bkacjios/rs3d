// visual effects (Sfx_*, SfxObj_*), src/main/sfx_holger.c, sfx_jens.c, sfx_obj.c (0047f124-004876b9).
// Not audio: explosions, flashes, trails, glows, water spray, smoke and debris objects. They are built on
// Obj_Create handlers (main/sim.h) and the particle emitters (main/renderfx.h). All functions are __cdecl.
// This header declares only the Sfx_* / SfxObj_* API, so any package can include it. The bindings the
// effect code itself needs (particle emitters, globals, original functions of other areas) are in
// the private header src/main/sfx_local.h.
#pragma once
#include "re/hook.h"
#include "gsys/base.h"
#include "hal/hal.h"
#include "main/object.h"

// ---- sfx_holger.c ----
void __cdecl Sfx_SpawnDebris(HalVec3* pos, HalVec3* vel, f32 spin, f32 life, f32 scale);
void __cdecl Sfx_RandomConeDir(HalVec3* dir, HalVec3* out, f32 len, s32 spreadDeg, s32 yawRange, s32 yawBase);
void __cdecl Sfx_RandomConeDirMin(HalVec3* dir, HalVec3* out, f32 len, s32 spreadDeg, s32 minDeg, s32 yawRange, s32 yawBase);
void __cdecl Sfx_RandomRange(f32* out, f32 lo, f32 hi);
void __cdecl Sfx_SpawnShockwave(s32 type, void* frame, void* color, f32 startScale, f32 endScale, f32 life);
void __cdecl Sfx_SpawnExplosionFlash(s32 type, HalVec3* pos, HalVec3* dir, void* color, f32 startScale, f32 endScale,
                                     f32 lightScale, f32 life);
void __cdecl Sfx_SpawnFlash(HalVec3* pos, HalVec3* dir, void* color, f32 startScale, f32 endScale, f32 life);
void __cdecl Sfx_SpawnFlashDefault(HalVec3* pos, HalVec3* dir, void* color, f32 endScale, f32 life);
s16 __cdecl Sfx_CreateTrail(u16 parentObj, f32 width, s16 count, f32* offset, void* colours, u8 flagA, u8 flagB);
s16 __cdecl Sfx_CreateTrailAtNode(u16 parentObj, f32 width, s16 count, char* nodeName, u8 sub, void* colours, u8 flagA);
void __cdecl Sfx_KillTrail(s16 trailObj);

// ---- sfx_jens.c ----
void __cdecl Sfx_SpawnWaterSplash(HalVec3* pos, f32 size, f32 height, f32 a, f32 life, f32 b);
u16 __cdecl Sfx_SpawnSmokeEmitter(HalVec3* pos, s16 parentObj, f32 size, f32 a, f32 rate, f32 count);
u16 __cdecl Sfx_SpawnDustPuff(HalVec3* pos, f32 size, f32 life);
u16 __cdecl Sfx_SpawnFireEmitter(HalVec3* pos, s16 parentObj, f32 size, f32 a, f32 rate, f32 count);
f32 __cdecl Sfx_DistanceToCamera(HalVec3* pos);
u16 __cdecl Sfx_SpawnSmokePuff(HalVec3* pos, f32 size, f32 life);
u8 __cdecl Sfx_IsVisible(HalVec3* pos, f32* outDist);
u8 __cdecl Sfx_SpawnGroundImpact(HalVec3* pos, HalVec3* vel, u16 objId);
void __cdecl Sfx_SpawnWaterRing(HalVec3* pos, f32 r0, f32 r1, f32 a, f32 life);
void __cdecl Sfx_SpawnEmbers(HalVec3* pos, f32 size);   // callers may push two more (ignored) arguments
void __cdecl Sfx_GetObjectExtents(u16 objId, f32* halfSize, f32* center);
void __cdecl Sfx_RandomSurfacePointLocal(u16 objId, f32* outLocal, f32 scale);
void __cdecl Sfx_SpawnWaterColumn(HalVec3* pos, HalVec3* dir, f32 r0, f32 r1, f32 a, f32 b, f32 life);
void __cdecl Sfx_SpawnBurningWreck(HalVec3* pos, u16 objId, f32 size, u8 persistent);
s16 __cdecl Sfx_SpawnSprite(HalVec3* pos, u16 objId, f32 a, f32 b, f32 s0, f32 s1, f32 s2, f32 s3, f32 s4, f32 life);
void __cdecl Sfx_SpawnSpriteDefault(HalVec3* pos, u16 objId, f32 a, f32 b, f32 life);
void __cdecl Sfx_BacktrackPos(f32* posVel, void* unused, f32* out, f32 t);
void __cdecl Sfx_RandomSurfacePoint(u16 objId, f32* outWorld, f32 scale);
void __cdecl Sfx_GetObjectFace(u16 objId, f32* origin, f32* edgeX, f32* edgeZ, f32 scale);
void __cdecl Sfx_SpawnImpactByType(void* hit);
void __cdecl Sfx_SpawnBigExplosion(HalVec3* pos, f32 scale);
u16 __cdecl Sfx_AttachWaterSpray(u16 objId, f32* dims);
void __cdecl Sfx_SpawnWake(u16 objId, HalVec3* pos, f32 size, f32 a, f32 b, f32 c, f32 d, HalVec3* vel, f32 scale);
u16 __cdecl Sfx_AttachEmitterToNode(u16 parentObj, HalVec3* pos, f32* offset, f32 size, f32 rate, u32* colors);
void __cdecl Sfx_SpawnSurfaceImpact(u16 objId, HalVec3* pos, f32 size, f32 a, f32 b, f32 c, f32 d, HalVec3* vel, f32 scale);
void __cdecl Sfx_RandomSurfacePointEx(u16 objId, f32* outWorld, f32* outLocal, f32 scale);

// ---- sfx_obj.c ----
void __cdecl SfxObj_GetWorldMatrix(void* node, HalMatrix* out);
void __cdecl SfxObj_RandomDir(HalVec3* out, s16 range);
void __cdecl SfxObj_InitDetachParams(void* params);
u16 __cdecl SfxObj_Detach(void* params, GameObj* obj, const char* node);
void __cdecl Sfx_RandomDirFromCamera(HalVec3* outScaled, HalVec3* dir, f32 scale, s32 spread, s32 base, u8 mode);
u8 __cdecl Sfx_AttachGlow(void* glowRec, ModelInst* inst, char* name, u32 flags, s32 sub, u16 phase);
u32 __cdecl Sfx_AttachCraftGlows(void* glows, ModelInst* inst);
void __cdecl Sfx_FreeGlows(void* glows);
void __cdecl Sfx_AnimateGlows(void* glows, void* unused, f32 dt);
void __cdecl Sfx_DrawGlows(void* glows, ModelInst* inst, void* drawArgs);
void __cdecl Sfx_UpdateLevelStrikes(void);
void __cdecl Sfx_Init(void);
void __cdecl Sfx_InitWaterSpray(void);

// ---- handlers (sfx_handlers.c) ----
s32 __cdecl Sfx_EmberHandler(GameObj* obj, s16 msg, void* data);
s32 __cdecl Sfx_WreckSmokeHandler(GameObj* obj, s16 msg, void* data);
s32 __cdecl Sfx_SpriteHandler(GameObj* obj, s16 msg, void* data);
s32 __cdecl Sfx_WakeHandler(GameObj* obj, s16 msg, void* data);
s32 __cdecl Sfx_ShockwaveHandler(GameObj* obj, s16 msg, void* data);
s32 __cdecl Sfx_DebrisHandler(GameObj* obj, s16 msg, void* data);
s32 __cdecl SfxObj_DetachHandler(GameObj* obj, s16 msg, void* data);
s32 __cdecl Sfx_WaterSprayHandler(GameObj* obj, s16 msg, void* data);
s32 __cdecl Sfx_TrailHandler(GameObj* obj, s16 msg, void* data);
