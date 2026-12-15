// audio: visual effects (Sfx_*, SfxObj_*), src/main/sfx_holger.c, sfx_jens.c, sfx_obj.c (0047f124-004876b9).
// Not audio: explosions, flashes, trails, glows, water spray, smoke and debris objects. They are built on
// Obj_Create handlers (simulation/sim.h) and the particle emitters of renderer. All functions are __cdecl.
// missions (include/missions/objects.h) still binds some of these by address: a TU must not see both headers.
#pragma once
#include "re/hook.h"
#include "platform/base.h"
#include "renderer/hal.h"
#include "simulation/object.h"
#include "simulation/sim.h"
#include "simulation/extern.h"
#include "simulation/camera.h"

// ---- renderer particle emitters (types/24_renderer_renderfx.h ParticleEmitterParams, 0x80 bytes) ----
typedef struct SfxEmitterParams {
    f32 radius; HalVec3 pos; HalVec3 vel; f32 speedVar; HalVec3 dir; HalVec3 side; f32 spawnRadius;
    s16 spreadDir; s16 spreadSide; f32 rate; f32 rateVar; f32 rateDecay; f32 life; f32 lifeVar; f32 drag;
    f32 unk58; f32 unk5c; void* childHandler; u16* frames; u32* colors; u8 numFrames; u8 numColors; u16 pad6e;
    u16 sizeStart; u16 sizeEnd; s16 maxParticles; u16 pad76; u32 meshFlags; u16 flags; u16 pad7e;
} SfxEmitterParams;
_Static_assert(sizeof(SfxEmitterParams) == 0x80, "SfxEmitterParams");

RE_FUNC(0x00473344, u16, __cdecl, Particle_CreateEmitter, (SfxEmitterParams* params));
RE_FUNC(0x0047337B, void, __cdecl, Particle_AddForce, (s16 id, void* force));
RE_FUNC(0x00473404, void, __cdecl, Particle_AttachEmitter, (u16 id, u16 objId, f32* offset, f32 velInherit));
#define g_ParticleSprites RE_GLOBAL(0x00704CC4, u16*)   // sprite material table
#define g_ParticleColors  RE_GLOBAL(0x00704CC8, u32*)   // colour table (part_pal)

// ---- globals of the effect code ----
#define g_sfxReduced     RE_GLOBAL(0x0064AF0C, u8)      // reduced-effects flag (halves sizes, skips some flashes)
#define g_sfxWaterSpray  RE_GLOBAL(0x0064BC88, u8)      // water spray model loaded (Sfx_InitWaterSpray)
#define g_waterLevelOffs RE_GLOBAL(0x00703DC8, f32)     // subtracted from the ground height of water
#define g_missionTime    RE_GLOBAL(0x00704268, f32)
#define g_lastDecalTime  RE_GLOBAL(0x0064BCDC, f32)     // time of the last ground decal of the player
#define g_sfxForceDust   ((void*)0x0064BCB8)            // particle force of the dust puff
#define g_sfxForceSmoke  ((void*)0x0064BC90)            // particle force of the smoke puff
#define g_sfxRingColor   ((void*)0x00704080)
#define g_sfxHitColor    ((void*)0x007040E0)

// ---- original functions and globals of other areas (own bindings: simulation/craft_fn.h binds Sfx_* too) ----
#define g_CurrentLevel RE_GLOBAL(0x00704264, u32)
#define g_HeightCache  RE_ARRAY(0x007064A4, u8)
RE_FUNC(0x004D9D7D, u16, __cdecl, Player_GetObjId, (s32 player));
RE_FUNC(0x004CA7E6, s32, __cdecl, World_GetSurfaceType, (f32 x, f32 z, void* cache));
RE_FUNC(0x004C8BA0, f32, __cdecl, World_GetHeight, (f32 x, f32 z, void* cache, void* out));
RE_FUNC(0x004C359B, void, __cdecl, Flash_Spawn, (f32* pos, f32 scale, void* color));
RE_FUNC(0x004885F3, void, __cdecl, Shadow_CreateDecal, (f32 x, f32 z, f32 halfWidth, f32 halfLength, u16 type));
RE_FUNC(0x004C3534, void, __cdecl, Fireball_SpawnEx, (f32* pos, f32 a, f32 b, f32 c));
RE_FUNC(0x004C300B, void, __cdecl, Explosion_Spawn, (f32* pos, f32 scale));
RE_FUNC(0x00414437, u8, __cdecl, CraftFx_ExplosionRumble, (void* listener, f32* pos, f32 a, f32 radius, f32 b));

RE_FUNC(0x00568CE0, void, __fastcall, hal_QuatFromUnitAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));
RE_FUNC(0x00568C50, void, __fastcall, hal_QuatFromAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));
RE_FUNC(0x00568D90, void, __fastcall, hal_QuatRotateVector, (HalQuat* q, HalVec3* in, HalVec3* out));
RE_FUNC(0x00568AC0, f32, __fastcall, hal_VecNormalizeTo, (HalVec3* out, HalVec3* in));
RE_FUNC(0x00568020, f32, __stdcall, Math_Asin, (f32 x));
RE_FUNC(0x00471E76, s32, __cdecl, Model_FindLocator, (ModelInst* inst, char* name, s32* index));

RE_FUNC(0x0056E960, u8, __fastcall, hal_ClearObjectViewFlags, (HalObject* obj));
RE_FUNC(0x0046FA6C, void, __cdecl, Model_LoadPackage, (char* name, void* tint, u32 texFlags, u32 objFlags));
RE_FUNC(0x004706D7, ModelInst*, __cdecl, Model_CreateInst, (char* name));
RE_FUNC(0x004705EB, s32, __cdecl, Model_Exists, (char* name));
RE_FUNC(0x004710E0, void, __cdecl, Model_FreeInst, (ModelInst* inst));
RE_FUNC(0x00471DCC, void, __cdecl, Model_RemapMaterial, (void* obj, u16 from, s32 to));
RE_FUNC(0x00569B00, u16, __fastcall, hal_MaterialFind, (char* name));
RE_FUNC(0x005697E0, u32, __fastcall, hal_MaterialFree, (u16 mat));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (void* tmpl, void* tex, u32 reset));
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (char* name));
RE_FUNC(0x0046C2D0, void, __cdecl, Bitmap_Relocate, (void* header, s32 base));
RE_FUNC(0x0059EC10, char*, __cdecl, crt_strcpy, (char* dst, const char* src));
RE_FUNC(0x0048C617, u16, __cdecl, TexAnim_Load, (char* materialName, char* resName));
RE_FUNC(0x0048C451, void, __cdecl, TexAnim_Play, (u16 idx, f32 fps, u16 flags));

RE_FUNC(0x00568110, f32, __stdcall, Math_Acos, (f32 x));
RE_FUNC(0x00569100, u32, __fastcall, hal_SphereInView, (void* camera, HalMatrix* m, HalVec3* center, f32 radius, f32* outDepth));

RE_FUNC(0x005685B0, void, __fastcall, hal_MtxSetTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));

RE_FUNC(0x0059E094, double, __cdecl, crt_cos, (double x));
RE_FUNC(0x0059E334, double, __cdecl, crt_sin, (double x));

RE_FUNC(0x00470C63, ModelInst*, __cdecl, Model_CloneSingleInst, (char* name));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (ModelInst* inst, void* objList, u32 set, u32 clear));
RE_FUNC(0x00470E81, void, __cdecl, Model_TintInst, (ModelInst* inst, u8* rgba));
RE_FUNC(0x004715B2, s32, __cdecl, Model_Draw, (void* view, ModelInst* inst, ObjFrame* frame, f32 scale));

RE_FUNC(0x0047EFC0, u16, __cdecl, Craft_SpawnSmoke, (u16 objId, void* at, f32 a, f32 b, f32 c));   // simulation

RE_FUNC(0x00568580, void, __fastcall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x00471C50, void*, __cdecl, Model_FindNode, (void* inst, const char* name, void** outInfo));

// Object frame followed by a scale vector (0x30 bytes): the frame block handed to the shockwave sprite.
typedef struct SfxFrame {
    ObjFrame f;
    f32 scale[3];
} SfxFrame;
_Static_assert(sizeof(SfxFrame) == 0x30, "SfxFrame");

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
void __cdecl Sfx_SpawnImpactByType(u8* rec);
void __cdecl Sfx_SpawnBigExplosion(HalVec3* pos, f32 scale);
u16 __cdecl Sfx_AttachWaterSpray(u16 objId, f32* dims);
void __cdecl Sfx_SpawnWake(u16 objId, HalVec3* pos, f32 size, f32 a, f32 b, f32 c, f32 d, HalVec3* vel, f32 scale);
u16 __cdecl Sfx_AttachEmitterToNode(u16 parentObj, HalVec3* pos, f32* offset, f32 size, f32 rate, u32* colors);
void __cdecl Sfx_SpawnSurfaceImpact(u16 objId, HalVec3* pos, f32 size, f32 a, f32 b, f32 c, f32 d, HalVec3* vel, f32 scale);
void __cdecl Sfx_RandomSurfacePointEx(u16 objId, f32* outWorld, f32* outLocal, f32 scale);

// ---- sfx_obj.c ----
void __cdecl SfxObj_GetWorldMatrix(void* node, HalMatrix* out);
void __cdecl SfxObj_RandomDir(HalVec3* out, s16 range);
void __cdecl SfxObj_InitDetachParams(f32* p);
void __cdecl SfxObj_Detach(u16* out, GameObj* obj, void* params);
void __cdecl Sfx_RandomDirFromCamera(HalVec3* outScaled, HalVec3* dir, f32 scale, s32 spread, s32 base, u8 mode);
u8 __cdecl Sfx_AttachGlow(u8* glow, ModelInst* inst, char* name, u32 flags, s32 sub, u16 phase);
u32 __cdecl Sfx_AttachCraftGlows(u8* glow, ModelInst* inst);
void __cdecl Sfx_FreeGlows(u8* glow);
void __cdecl Sfx_AnimateGlows(u8* glow, void* unused, f32 dt);
void __cdecl Sfx_DrawGlows(u8* glow, ModelInst* inst, u8* view);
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
