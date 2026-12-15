// simulation: the audio visual-effect functions (src/main/sfx_*.c) that simulation calls. The prototypes are
// copied from include/audio/sfx.h, which simulation cannot include yet: it also binds simulation/renderer functions
// (Math_Acos, World_GetHeight, Explosion_Spawn, ...) by address. Keep the two in step.
#pragma once
#include "simulation/object.h"

void __cdecl Sfx_SpawnDebris(HalVec3* pos, HalVec3* vel, f32 spin, f32 life, f32 scale);
void __cdecl Sfx_RandomConeDir(HalVec3* dir, HalVec3* out, f32 len, s32 spreadDeg, s32 yawRange, s32 yawBase);
void __cdecl Sfx_RandomRange(f32* out, f32 lo, f32 hi);
void __cdecl Sfx_SpawnExplosionFlash(s32 type, HalVec3* pos, HalVec3* dir, void* color, f32 startScale, f32 endScale,
                                     f32 lightScale, f32 life);
s16 __cdecl Sfx_CreateTrail(u16 parentObj, f32 width, s16 count, f32* offset, void* colours, u8 flagA, u8 flagB);
void __cdecl Sfx_KillTrail(s16 trailObj);
void __cdecl Sfx_SpawnWaterSplash(HalVec3* pos, f32 size, f32 height, f32 a, f32 life, f32 b);
u16 __cdecl Sfx_SpawnSmokePuff(HalVec3* pos, f32 size, f32 life);
u8 __cdecl Sfx_SpawnGroundImpact(HalVec3* pos, HalVec3* vel, u16 objId);
void __cdecl Sfx_SpawnBurningWreck(HalVec3* pos, u16 objId, f32 size, u8 persistent);
void __cdecl Sfx_SpawnSpriteDefault(HalVec3* pos, u16 objId, f32 a, f32 b, f32 life);
void __cdecl Sfx_BacktrackPos(f32* posVel, void* unused, f32* out, f32 t);
void __cdecl Sfx_SpawnBigExplosion(HalVec3* pos, f32 scale);
// pos is the ObjBody of the object (audio).
void __cdecl Sfx_SpawnSurfaceImpact(u16 objId, HalVec3* pos, f32 size, f32 a, f32 b, f32 c, f32 d, HalVec3* vel, f32 scale);
