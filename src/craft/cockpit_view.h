// simulation: the cockpit model of the first-person view (src/craft/cockpit.c, 0x0040d660..0x0040e38b).
// One cockpit object per player (Cockpit_Handler, created by GameLoop_CreatePlayerCraft), its
// variables at *0x645a3c. See docs/sim.md "Cockpit view".
#pragma once
#include "craft/craft_fn.h"

#define COCKPIT_MAX_LIGHTS 6

// Cockpit variables (0x1e8 bytes, gsys_malloc'd: "cv" in the asserts).
typedef struct CockpitVars CockpitVars;
struct CockpitVars {
    ModelInst* inst;      // +0x000 "cockpit_inst": c_xwg, c_ywg, ... by craft type
    s32 player;           // +0x004
    HalVec3 sway;         // +0x008 model offset in craft space: x from the turn stick, y from the
                          //        pitch stick (both spring back), z = pitch stick * 0.005
    f32 hideTimer;        // +0x014 cockpit not drawn while > 0 (Y-wing secondary view: 2 s);
                          //        mirrored in g_CockpitHideTimer
    u8 lights[COCKPIT_MAX_LIGHTS][0x48];   // +0x018 Hud_SetupFace records of the warning lights
    f32 lightTimer[COCKPIT_MAX_LIGHTS];    // +0x1c8 time left in the current blink phase
    u8 numLights;         // +0x1e0
    u8 lightPhase[COCKPIT_MAX_LIGHTS];     // +0x1e1 0 off, 1 fade in, 2 on, 3 fade out
    u8 pad_1e7;
};
_Static_assert(sizeof(CockpitVars) == 0x1e8, "CockpitVars size");

// A warning light of a cockpit model (8 bytes, lists at 0x5e9080 by craft type, NULL-terminated).
// The 6th letter of the name picks the colour: 'r', 'g' or 'w' ("ckpg1r").
typedef struct CockpitLightDef CockpitLightDef;
struct CockpitLightDef {
    const char* name;
    u8 blink;             // row of g_CockpitBlink
    u8 pad[3];
};

#define g_Cockpit          RE_GLOBAL(0x00645A3C, CockpitVars*)
#define g_CockpitModels    RE_ARRAY(0x005E8D48, const char*)    // [craft type] model names
#define g_CockpitOffsets   RE_ARRAY(0x005E8CD8, HalVec3)        // [craft type] eye offset (scaled)
#define g_CockpitScales    RE_ARRAY(0x005E8D70, f32)            // [craft type] model scale
#define g_CockpitNearZ     RE_ARRAY(0x005E8E08, f32)            // [craft type] near plane in the cockpit
#define g_CockpitFarZ      RE_ARRAY(0x005E8E30, f32)            // [craft type] far plane
#define g_CockpitClipNear  RE_GLOBAL(0x005E8E54, f32)           // current (Cockpit_GetClipRange)
#define g_CockpitClipFar   RE_GLOBAL(0x005E8E58, f32)
#define g_CockpitBlink     (*(f32 (*)[][4])RE_ADDR(0x005E8E60))          // [blink][phase] phase lengths (s)
#define g_CockpitLights    RE_ARRAY(0x005E9080, CockpitLightDef*)   // [craft type]
#define g_CockpitWhite     ((u8*)RE_ADDR(0x005E9070))                    // RGBA; [3] is set per light
#define g_CockpitGreen     ((u8*)RE_ADDR(0x005E9074))
#define g_CockpitRed       ((u8*)RE_ADDR(0x005E9078))

void __cdecl Cockpit_HitShake(CraftVars* cv, HalVec3* dir, f32 strength);
s32 __cdecl Cockpit_Handler(GameObj* obj, s16 msg, void* data);
void __cdecl Cockpit_InitLights(CockpitVars* ck, u8 craftType);
void __cdecl Cockpit_UpdateLights(CockpitVars* ck, u8 craftType, f32 dt);
HalObject** __cdecl Cockpit_FindNamed(char* name);
void __cdecl Cockpit_GetMatrix(HalMatrix* out);
void __cdecl Cockpit_GetClipRange(f32* nearZ, f32* farZ);
