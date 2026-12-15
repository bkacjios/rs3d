// simulation: player-craft runtime shared by src/craft/*.cpp. Globals by address, craft functions that
// are decompiled (declared) or still original (RE_FUNC), and the callees of other areas.
#pragma once
#include "simulation/craft.h"
#include "simulation/extern.h"
#include "simulation/sim.h"
#include "audio/snd.h"

// ---- player records -------------------------------------------------------------------------
// g_Players (0x704d40, stride 0x2a0) holds the CraftVars at +4. The flight code reads the status
// and the matrix of the player named by cv->player through this array, not through cv.
static inline CraftVars* Player_Craft(s32 player)
{
    return ((CraftVars*)(0x00704D44 + player * 0x2A0));
}

#define g_LoopMode       RE_GLOBAL(0x00704D28, u32)
#define g_PlayerDying    RE_GLOBAL(0x00704FED, u8)
#define g_GameLevel      RE_GLOBAL(0x00704220, u8)     // GameInfo.level
#define g_Difficulty     RE_GLOBAL(0x00705508, u32)
// GameInfo.cheatFlags (0x70423c), indexed by player like an array. Bits used by the flight code:
#define g_PlayerCtrlFlags RE_ARRAY(0x0070423C, u32)
enum PlayerCtrlFlag {
    CTRLF_ALT_MODE      = 0x0000001, // [I] alternative steering: roll on action 0x10 always, bank yaw on
    CTRLF_AUTO_PITCH    = 0x0000002, // [I] level the nose when the stick is centred and pitch > 60
    CTRLF_AUTO_LEVEL    = 0x0000004, // [I] roll back to level when the stick is centred
    CTRLF_INVERT_PITCH  = 0x0000008,
    CTRLF_LINEAR_STICK  = 0x0000080, // no squared stick response
    CTRLF_NO_CRASH      = 0x1000000, // [I] collisions do not hurt (cheat)
    CTRLF_ROLL_BUTTON   = 0x2000000, // [I] action 0x10 turns the turn axis into roll
};
typedef enum PlayerCtrlFlag PlayerCtrlFlag;
// GameInfo word at 0x704248 (cheatFlags[3]), game-wide craft options [I]:
//   0x00000002 big V-wing (model drawn at 1.4x, bigger shadow)
//   0x20000000 snowspeeder air brake turns twice as hard while the boost state is up
#define g_GameInfoFlags3 RE_GLOBAL(0x00704248, u32)
// Combined analog stick per device: [0] pitch axis, [1] turn axis (stride 0x14).
#define g_CtrlAxes       (((f32 (*)[5])(0x00706920)))
// Viewport camera object: +0 u16 flags (0x80: dying camera), +4 u16 camera mode (2, 3 = cockpit).
static inline u16* Viewport_Camera(s32 player)
{
    return *((u16**)(0x00705004 + player * 0x12C));
}

// Level box and altitude limits (set by Craft_PlaceAtStart)
#define g_LevelMaxX      RE_GLOBAL(0x00645A4C, f32)
#define g_LevelMaxZ      RE_GLOBAL(0x00645A50, f32)
#define g_LevelMinX      RE_GLOBAL(0x00645E74, f32)
#define g_LevelMinZ      RE_GLOBAL(0x00645E78, f32)
#define g_CraftMaxY      RE_GLOBAL(0x00645E70, f32)    // lowest flight level (y points down)
#define g_CraftMinY      RE_GLOBAL(0x00645E7C, f32)    // highest flight level
#define g_LevelCentre    RE_GLOBAL(0x00705460, HalVec3)
#define g_AutoPitchActive RE_GLOBAL(0x00645F70, u8)    // Craft_Fly: nose is being levelled
#define g_GroundPitchBlend RE_GLOBAL(0x00645A48, f32)  // Craft_LimitAltitude ground-craft blends
#define g_GroundRollBlend  RE_GLOBAL(0x00645C60, f32)
#define g_HeightLimit    RE_GLOBAL(0x00645A40, f32)
#define g_RegenEnabled   RE_GLOBAL(0x005E9384, u8)
#define g_HeightCache    RE_ARRAY(0x007064A4, u8)      // passed to World_GetHeight*

// ---- CRT, math ------------------------------------------------------------------------------
RE_FUNC(0x0059E094, double, __cdecl, crt_cos, (double x));
RE_FUNC(0x0059E334, double, __cdecl, crt_sin, (double x));
RE_FUNC(0x00568020, f32, __stdcall, Math_Asin, (f32 x));   // radians
RE_FUNC(0x00568110, f32, __stdcall, Math_Acos, (f32 x));

// HAL (renderer), MSVC __fastcall: pointers/ints in ECX/EDX, floats on the stack
RE_FUNC(0x00568900, void, __fastcall, hal_MtxSetRotZ, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568670, void, __fastcall, hal_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568BB0, void, __fastcall, hal_QuatFromAxisIndex, (HalQuat* q, u8 axis, f32 deg));
RE_FUNC(0x00568C50, void, __fastcall, hal_QuatFromAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));
RE_FUNC(0x00568D90, void, __fastcall, hal_QuatRotateVector, (HalQuat* q, HalVec3* in, HalVec3* out));
RE_FUNC(0x005690D0, void, __fastcall, hal_MtxMulQuat, (HalMatrix* m, HalQuat* q));

// ---- other areas -------------------------------------------------------------------------
RE_FUNC(0x0046833E, s32, __cdecl, Ctrl_IsActionDown, (s32 device, s32 action));
RE_FUNC(0x004DE1DD, u8, __cdecl, FF_PlayEffect, (u32 effect, s32 gain, s32 direction, s32 durationMs, u8 rumbleMask));
// audio effect: 9 arguments (annotations/audio lists 4
RE_FUNC(0x004DE3AE, u8, __cdecl, FF_StopEffect, (u32 effect));
RE_FUNC(0x0048B44B, void, __cdecl, Speech_Queue, (s32 speechId, u8 volume, f32 delay, u16 flags));
// MusyX (audio), __fastcall
// sndAddEmitter, sndAddEmitterEx: include/audio/snd.h. sndRemoveEmitter stays here until audio publishes it.
RE_FUNC(0x0058ADA8, u32, __fastcall, sndRemoveEmitter, (void* em));
RE_FUNC(0x0058A620, u8, __fastcall, snd3d_SetEmitter, (void* em, HalVec3* pos, HalVec3* vel, u8 volume));
// audio: 6 args (pos, size, height, ?, life, ?); pos is the first HalVec3 of the record passed.
RE_FUNC(0x004830A1, void, __cdecl, Sfx_SpawnWaterSplash, (const void* pos, f32 size, f32 height, f32 a, f32 life, f32 b));
RE_FUNC(0x004869EB, void, __cdecl, Sfx_SpawnSurfaceImpact,
        (u16 objId, HalVec3* pos, f32 a, f32 b, f32 c, f32 d, f32 e, HalVec3* vel, f32 scale));

// ---- simulation, not decompiled yet ----------------------------------------------------------------
RE_FUNC(0x004C8BA0, f32, __cdecl, World_GetHeight, (f32 x, f32 z, void* cache, WorldHit* out));
RE_FUNC(0x004C8FB1, f32, __cdecl, World_GetHeightEx, (f32 x, f32 z, void* cache, WorldHit* out));
// Ground hit along from..from+delta; nonzero when hit, *out filled.
RE_FUNC(0x004C9973, s32, __cdecl, World_LineOfSight, (HalVec3* from, HalVec3* delta, void* cache, WorldHit* out));
// First object of `list` (not selfId) hit by the sweep pt..pt+delta: its id, or 0xffff.
RE_FUNC(0x004165BC, u16, __cdecl, Craft_SweepObjects,
        (ObjFrame* pt, HalVec3* delta, u16 selfId, f32 dt, WorldHit* out, u16 list));
RE_FUNC(0x004D9D7D, u16, __cdecl, Player_GetObjId, (s32 player));
#define g_ObjListIds     RE_ARRAY(0x007071A0, u16)     // list id per object class
// 0x5e970c: u16 object classes the craft collides with ({0xe, 0xffff}); the same address as a
// char* table holds the collision locator names for indices 1..5: zt, zb, zl, zr, zf.
#define g_CollideClasses RE_ARRAY(0x005E970C, u16)
#define g_CollideLocators RE_ARRAY(0x005E970C, char*)
#define g_WorldUp        RE_GLOBAL(0x005E9700, HalVec3)   // (0, 1, 0)
RE_FUNC(0x004CC520, s32, __cdecl, L3d_CheckZone, (ObjBody* body, f32 dt, u16* zones));
RE_FUNC(0x0041E749, void, __cdecl, Trails_KillPlayer, (u8 player));
RE_FUNC(0x004CA7E6, s32, __cdecl, World_GetSurfaceType, (f32 x, f32 z, void* cache));


// ---- simulation, decompiled (src/craft/cockpit.cpp) ------------------------------------------------
#define g_WarningTimer   RE_GLOBAL(0x00645F68, f32)
#define g_HitCommentUrgent RE_GLOBAL(0x00645F6C, u8)
#define g_KnockbackRumble RE_GLOBAL(0x00645F74, s32)
void __cdecl Craft_StopScrapeSound(CraftVars* cv);
void __cdecl Craft_TickWarningTimer(CraftVars* cv, f32 dt);
void __cdecl Craft_PlayCrashSound(CraftVars* cv, s8 heavy);
void __cdecl Craft_PlayWindSound(CraftVars* cv);
void __cdecl Craft_SayHitComment(CraftVars* cv);
void __cdecl Craft_ApplyKnockback(CraftVars* cv, f32 dt);
void __cdecl Craft_PlayScrapeSound(CraftVars* cv);
void __cdecl Craft_UpdateScrapeSound(CraftVars* cv);
void __cdecl Craft_Nop(CraftVars* cv, f32 dt);
void __cdecl Craft_UpdateInvulnerable(CraftVars* cv, f32 dt);
f32 __cdecl Craft_GetHeightLimit(void);
f32 __cdecl Craft_GetMinHeight(void);
u8 __cdecl Craft_Collide(CraftVars* cv, f32 dt, f32* pitch, f32* yaw, f32* roll, u8* groundHit);
void __cdecl Craft_RegenShields(CraftVars* cv, f32 dt);
void __cdecl Craft_Fly(CraftVars* cv, f32 dt);
void __cdecl Craft_SteerInBounds(CraftVars* cv, f32 dt);
void __cdecl Craft_LimitAltitude(CraftVars* cv, f32 dt, f32* pitch, f32* yaw, f32* roll,
                                 u8* autoPitch, u8* autoLevel);
void __cdecl Craft_UpdateMatrix(CraftVars* cv);
void __cdecl Craft_Explode(CraftVars* cv, s8 inWater);
void __cdecl Craft_Die(CraftVars* cv);
void __cdecl Craft_ClampToGround(CraftVars* cv);
void __cdecl Craft_CreateCrashShadow(CraftVars* cv);
void __cdecl Craft_UpdateDying(CraftVars* cv, f32 dt);
void __cdecl Craft_UpdateCrashed(CraftVars* cv, f32 dt);
void __cdecl Craft_SettleOnGround(CraftVars* cv);
u8 __cdecl Craft_InCrashGrace(CraftVars* cv);
// src/craft/craft_fx.c
void __cdecl CraftFx_PlayHitSound(CraftVars* cv);
void __cdecl CraftFx_DamageSpeech(CraftVars* cv);
u8 __cdecl CraftFx_ApplyDamage(CraftVars* cv, f32 damage);   // 1 = the craft died
void __cdecl CraftFx_Kill(CraftVars* cv);
// With a craft: sets the rumble listener. Without: rumbles when pos is within radius * 5 (7).
u8 __cdecl CraftFx_ExplosionRumble(CraftVars* listener, f32* pos, f32 a, f32 radius, f32 b);
