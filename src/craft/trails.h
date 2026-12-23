// wing-tip trails and the speed glow of the engine (src/craft/trails.c, 0x0041e640..0x0041f98b).
// One trail set per player at 0x7080e0 (only player 0 exists: the tow cable state follows at 0x7080f8).
// See docs/sim.md "Trails".
#pragma once
#include "craft/craft_fn.h"

// The trail tables are in the original's data, so their pointers are 32-bit addresses.
// One trail of a craft's trail table (16 bytes).
typedef struct TrailDef TrailDef;
struct TrailDef {
    u32 node;             // +0x00 model locator, e.g. "trl2" (RE_IMAGE_PTR)
    u8 sub;               // +0x04 locator index
    u8 flags;             // +0x05 TRAILF_*; high nibble: colour index
    u8 pad_06[2];
    f32 width;            // +0x08 scaled by 0.0035 (wing) or 0.008 (boost)
    f32 life;             // +0x0c scaled by 6/7 (wing) or 3 (boost) to the point count
};
RE_LAYOUT(TrailDef, 0x10);

enum TrailFlags {
    TRAILF_WING  = 0x01,  // shown while the S-foil state (Craft_SetSFoil) is set
    TRAILF_BOOST = 0x02,  // shown while the craft is boosting / fast
};

// The trail table of a craft (CraftDesc.trailParams).
typedef struct TrailParams TrailParams;
struct TrailParams {
    u8 count;             // +0x00
    u8 pad_01[3];
    u32 defs;             // +0x04 RE_IMAGE_PTR
};
static inline const TrailDef* Trail_Defs(const TrailParams* p) { return RE_IMAGE_PTR(p->defs); }

enum TrailState {
    TRAILST_IDLE = 0,     // no wing trails; created when sfoilSet becomes nonzero
    TRAILST_ON   = 1,     // wing trails exist
    TRAILST_OFF  = 2,     // Trails_KillPlayer: never again until Trails_Reset
};

// Per-player trail state (0x18 bytes), "trail[tn]" in the asserts.
typedef struct TrailSet TrailSet;
struct TrailSet {
    CraftVars* cv;        // +0x00
    const TrailParams* params;   // +0x04
    u16* loc[2];          // +0x08 trail object ids per def (0xffff = none): [0] wing, [1] boost
    u8 state;             // +0x10 TrailState
    u8 boostOn;           // +0x11 boost trails exist
    u8 sfoilSet;          // +0x12 requested wing state (Craft_SetSFoil): 0 off, 1 or 2 picks the colours
    u8 sfoil;             // +0x13 wing state the trails were made with (Craft_GetSFoil)
    f32 sfoilTime;        // +0x14 seconds until sfoilSet drops to 0 (0 = hold)
};
RE_LAYOUT32(TrailSet, 0x18);

// A mesh vertex (8 bytes, s16 position).
typedef struct TrailGlowVert TrailGlowVert;
struct TrailGlowVert {
    s16 pos[3];
    u16 unk_06;
};

// Speed glow: up to 4 quads of the glw_a / glw_b meshes, scaled about their centre by speed.
#define TRAIL_GLOW_QUADS 4
RE_VAR(0x007080E0, TrailSet[1], g_Trails);
RE_VAR(0x00707FE0, ModelNamedObj*[2], g_TrailGlowEntry);  // Model_FindNamed2C entries (glw_a, glw_b)
#define g_TrailGlowCount  RE_GLOBAL(0x00707FF0, u8)
#define g_TrailGlowQuads  RE_GLOBAL(0x00707FF1, u8)
RE_VAR(0x00707FF4, TrailGlowVert*[TRAIL_GLOW_QUADS][4], g_TrailGlowVerts);  // live vertices
#define g_TrailGlowRest   (*(TrailGlowVert (*)[TRAIL_GLOW_QUADS][4])RE_ADDR(0x00708034))    // vertices as loaded
#define g_TrailGlowCenter (*(s16 (*)[TRAIL_GLOW_QUADS][4])RE_ADDR(0x007080B4))              // x, y, z, unused
#define g_TrailPrevSpeed  RE_GLOBAL(0x007080D4, f32)
#define g_TrailGlowScale  RE_GLOBAL(0x007080D8, f32)

// Glow tuning per craft type (0x24 bytes, table at 0x5e9fa0).
typedef struct TrailGlowTuning TrailGlowTuning;
struct TrailGlowTuning {
    f32 minSpeed, maxSpeed;   // +0x00 speed range mapped to baseScale .. baseScale + scaleRange
    f32 baseScale;            // +0x08
    f32 scaleRange;           // +0x0c
    f32 accelGain;            // +0x10 extra scale at maxAccel while speeding up
    f32 decelGain;            // +0x14 scale removed at maxAccel while slowing down
    f32 growRate;             // +0x18 scale per second toward a larger target
    f32 shrinkRate;           // +0x1c scale per second toward a smaller target
    f32 maxAccel;             // +0x20 clamp of |dspeed/dt|
};
RE_CHECK_LAYOUT(sizeof(TrailGlowTuning) == 0x24, "TrailGlowTuning size");
#define g_TrailGlowTuning RE_ARRAY(0x005E9FA0, TrailGlowTuning)

void __cdecl Trails_KillAll(u8 player);
void __cdecl Trails_KillPlayer(u8 player);
void __cdecl Trails_Reset(u8 player);
void __cdecl Trails_Clear(CraftVars* cv);
void __cdecl Trails_Create(CraftVars* cv, u8 player, const TrailParams* params);
void __cdecl Trails_SetupGlow(CraftVars* cv);
void __cdecl Trails_Free(u8 player);
void __cdecl Craft_SetSFoil(u8 player, u8 state, f32 time);
u8 __cdecl Craft_GetSFoil(u8 player);
f32 __cdecl Craft_GetSFoilTime(u8 player);
void __cdecl Craft_UpdateTrails(u8 player, f32 dt);
void __cdecl Trails_UpdateGlow(CraftVars* cv, f32 dt);
