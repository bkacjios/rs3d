// simulation: craft engine sound and model effects (src/craft/craft_fx.c, 0x00414510..0x0041574f):
// the engine sound object, the engine flame flicker and the environment-mapped canopy / chrome.
// See docs/sim.md "Engine sound and glow".
#pragma once
#include "simulation/craft_fn.h"

// Engine sound tuning per craft type (0x18 bytes, table at 0x5e9420).
typedef struct EngineSoundDef EngineSoundDef;
struct EngineSoundDef {
    u16 fx;               // +0x00 sound effect id
    u8 minVol;            // +0x02 sndAddEmitter minVol
    u8 maxVol;            // +0x03 sndAddEmitter maxVol and snd3d_SetEmitter volume
    f32 comp;             // +0x04
    f32 maxDis;           // +0x08
    f32 minSpeed;         // +0x0c speed of the lowest engine pitch
    f32 maxSpeed;         // +0x10 speed of pitch + pitchRange
    u16 pitchRange;       // +0x14 pitch bend added from minSpeed to maxSpeed
    u16 climbPitch;       // +0x16 pitch bend lost per unit of forward.y (diving raises it)
};
_Static_assert(sizeof(EngineSoundDef) == 0x18, "EngineSoundDef size");
#define g_EngineSoundDefs RE_ARRAY(0x005E9420, EngineSoundDef)

// EngineSound_Handler variables (obj->mem).
typedef struct EngineSound EngineSound;
struct EngineSound {
    u16 craftId;          // +0x00 craft object
    u16 craftRef;         // +0x02 Obj_MakeRef list that holds the craft
    u16 craftType;        // +0x04 index into g_EngineSoundDefs
    u8 unk_06;            // +0x06 cleared, not read
    u8 pad_07;
    u8 emitter[0x44];     // +0x08 SND_EMITTER
    EngineSoundDef* def;  // +0x4c
};
_Static_assert(sizeof(EngineSound) == 0x50, "EngineSound size");

// EngineSound_Handler MSG_CREATE data.
typedef struct EngineSoundParams EngineSoundParams;
struct EngineSoundParams {
    u16 craftId;
    u16 craftType;
};

// Model effects of a craft (0x34 bytes): Glow_Handler variables (obj->mem), or a Glow_Create block
// (frontend craft models). "var" in the asserts.
typedef struct CraftGlow CraftGlow;
struct CraftGlow {
    u16 objId;            // +0x00 craft object (Glow_Handler)
    s16 kind;             // +0x02 model: 0 awing, 1 vwing, 2 xwing, 3 ywing, 4 snowspeeder,
                          //       5 falcon, 6 tie_inter, 7 t16, 8 koelsch; -1 none (no effects)
    ModelInst* inst;      // +0x04
    HalObject** wnd;      // +0x08 "wnd_a" canopy, mapped by view direction (Glow_MapCanopy)
    HalObject** crm[2];   // +0x0c "crm_a", "crm_b" chrome, koelsch only (Glow_MapChrome)
    HalObject** eng[2];   // +0x14 "eng_a", "eng_b" engine flames (Glow_Flicker)
    TrailGlowVert* engRest[2];  // +0x1c copy of the first 16 vertices of each flame mesh
    s16 unk_24[2];        // +0x24 cleared, not read
    u8 pad_28[4];
    f32 minSpeed;         // +0x2c speed of the smallest flicker
    f32 maxSpeed;         // +0x30 speed of a flicker of 1024 units
};
_Static_assert(sizeof(CraftGlow) == 0x34, "CraftGlow size");

#define g_GlowMaterial RE_GLOBAL(0x0070815C, u16)   // canopy env-map material (Glow_LoadTexture)

s32 __cdecl EngineSound_Handler(GameObj* obj, s16 msg, void* data);
u16 __cdecl Glow_LoadTexture(char* name);
void __cdecl Glow_MapCanopy(HalObject* obj, HalMatrix* m, HalVec3* eye);
void __cdecl Glow_MapChrome(HalObject* obj, HalMatrix* m, HalVec3* eye);
void __cdecl Glow_Flicker(TrailGlowVert* verts, TrailGlowVert* rest, u16 amount);
void __cdecl Glow_Setup(ModelInst* inst, CraftGlow* g, u16 unused);
void __cdecl Glow_Free(CraftGlow* g);
void __cdecl Glow_Draw(CraftGlow* g, HalVec3* eye, f32 speed);
CraftGlow* __cdecl Glow_Create(ModelInst* inst);
s32 __cdecl Glow_Handler(GameObj* obj, s16 msg, void* data);
