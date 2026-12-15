// missions: shared declarations for the object handlers (src/Objects/*.cpp).
#pragma once
#include "re/hook.h"
#include "platform/base.h"
#include "renderer/hal.h"
#include "simulation/object.h"
#include "simulation/sim.h"
#include "simulation/extern.h"   // Assert_Fail, hal_Vec*

// --- bindings to original functions of other areas -----------------------------------------
// audio (MusyX 3D sound): MSVC __fastcall, em in ECX, pos in EDX, the rest on the stack.
RE_FUNC(0x0058A6E3, u32, __fastcall, sndAddEmitter,
        (void* em, const HalVec3* pos, const HalVec3* dir, f32 maxDis, f32 comp, u32 flags, u16 fxId, u8 maxVol, u8 minVol));
RE_FUNC(0x0058ADA8, u32, __fastcall, sndRemoveEmitter, (void* em));
// renderer / simulation math
RE_FUNC(0x00568110, f32, __stdcall, Math_Acos, (f32 x));   // original: ret 4
// simulation AI: Ai_SelectTarget leaves "target found" in AL (annotation says void).
RE_FUNC(0x00401A6A, u8, __cdecl, Ai_SelectTarget, (void* ai, f32 range));

// --- globals shared by the object sources ---------------------------------------------------------------
#define g_ObjLists      RE_ARRAY(0x007071A0, u16)   // object list ids (OBJLIST_*), see platform/game.h
#define g_GameFlags     RE_ARRAY(0x0070547F, u8)    // mission flags [1..0x80], index 0 unused
#define g_GameCounters  RE_ARRAY(0x0070525C, s32)   // mission counters [1..0x80], index 0 unused
// Level actor table (Actor_LoadModels): +0x34 points to the array of actor records, indexed by actor number.
struct LevelActorTable { u8 pad_00[0x34]; void** actors; };
#define g_LevelActors   RE_GLOBAL(0x00704040, LevelActorTable*)

// Parameter block of Obj_CreateAlt / MSG_CREATE_ALT (Actor_SpawnAlt reads the clone actor at +0xc): an object
// generator hands it to the object it spawns so the new object can report its death back.
struct SpawnAltParams {
    const char* name;    // +0x00 name of the template actor that was chosen (a local buffer of the generator)
    void* appearObj;     // +0x04 actor record of the appear point (box, point or zone) or NULL
    HalVec3* appearPos;  // +0x08 its position (+0x10 in the record)
    void* clone;         // +0x0c actor record to clone (the level actor named by the generator)
    s32* killed;         // +0x10 generator's kill counter
    s32* alive;          // +0x14 generator's live counter
};
static_assert(sizeof(SpawnAltParams) == 0x18, "SpawnAltParams");

// WorldObjects.cpp: sets game flag `flag` to `state` and adds `delta` / `delta2` to two counters (0 index = skip).
void __cdecl Actor_ApplyFlags(s32 flag, s32 state, s32 counter, s32 delta, s32 counter2, s32 delta2);

// --- shared building blocks of the object code ---------------------------------------------------
// Every placed object keeps its variables in GameObj.mem. All vehicle-like types start with the same header
// (types/41_missions_objects.h ObjVarsHeader): ObjBody at +0, ModelInst* at +0x30, the level actor record at +0x34
// and the AiSys* at +0x38. Per type fields follow.

// One-shot positional sound at an object: the originals pass pos + 0x24 bytes (pos + 3 vectors) as dir.
static inline void Obj_PlaySfx3D(const HalVec3* pos, f32 maxDis, f32 comp, u16 fxId, u8 maxVol, u8 minVol)
{
    sndAddEmitter(nullptr, pos, pos + 3, maxDis, comp, 0, fxId, maxVol, minVol);
}

// Removes a looping emitter when its "running" byte is 1 (flagOfs / emitterOfs are offsets in the vars).
static inline void Obj_StopLoopSfx(void* vars, u32 flagOfs, u32 emitterOfs)
{
    u8* v = static_cast<u8*>(vars);
    if (v[flagOfs] == 1) {
        v[flagOfs] = 0;
        sndRemoveEmitter(v + emitterOfs);
    }
}

// Signed angle in degrees between two vectors, positive when the rotation from a to b is counter-clockwise
// seen from +Y. Copied once per object source file by the original compiler (inline helper).
static inline f32 Obj_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    f32 deg = Math_Acos(hal_VecDot(a, b) / (hal_VecLength(b) * hal_VecLength(a))) * 57.29578f;
    HalVec3 a2 = {a->x, 0.0f, a->z};
    HalVec3 b2 = {b->x, 0.0f, b->z};
    HalVec3 cross;
    hal_VecCross(&cross, &a2, &b2);
    return cross.y < 0.0f ? -deg : deg;
}

// Pitch variant: the sign comes from the second vector's height.
static inline f32 Obj_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    f32 deg = Math_Acos(hal_VecDot(a, b) / (hal_VecLength(b) * hal_VecLength(a))) * 57.29578f;
    return 0.0f < b->y ? -deg : deg;
}

// --- original functions used by the handlers (signatures taken from the disassembly) -------------------
// Models (simulation, src/main/object.c): not decompiled yet, called through the original.
RE_FUNC(0x004706D7, ModelInst*, __cdecl, Model_CreateInst, (const char* name));
RE_FUNC(0x004710E0, void, __cdecl, Model_FreeInst, (ModelInst* inst));
RE_FUNC(0x004715B2, u8, __cdecl, Model_Draw, (void* view, ModelInst* inst, ObjFrame* frame, f32 scale));   // 1 = drawn
// audio effects
RE_FUNC(0x004815A1, u32, __cdecl, Sfx_AttachCraftGlows, (u8* glows, ModelInst* inst));
RE_FUNC(0x00481B7B, void, __cdecl, Sfx_FreeGlows, (u8* glows));
RE_FUNC(0x00481C4E, void, __cdecl, Sfx_AnimateGlows, (u8* glows, ModelInst* inst, f32 dt));
RE_FUNC(0x00481D18, void, __cdecl, Sfx_DrawGlows, (u8* glows, ModelInst* inst, void* drawArgs));
RE_FUNC(0x00485A4A, void, __cdecl, Sfx_SpawnImpactByType, (ObjHitMsg* hit));
RE_FUNC(0x0048B44B, void, __cdecl, Speech_Queue, (s32 speechId, u8 volume, f32 delay, u16 flags));
// Level map nodes (simulation world): releases the node of a destroyed actor.
RE_FUNC(0x004CA9D0, s32, __cdecl, Map_AllocNode, (void* actor, ObjFrame* frame));
RE_FUNC(0x004CC03B, s32, __cdecl, L3d_IsNearViewer, (HalVec3* pos));   // nonzero while the viewer is close enough
RE_FUNC(0x004D9D7D, u16, __cdecl, Player_GetObjId, (s32 player));
// Named actors and AI choice lists (simulation ai/world)
RE_FUNC(0x004CBA48, void*, __cdecl, Actor_Find, (const char* name));                 // NULL if unknown
RE_FUNC(0x00401610, s32, __cdecl, Ai_GetChoice, (const char* list, s32 index, char* out));   // returns the next index
RE_FUNC(0x004016D0, s32, __cdecl, Ai_GetRandomChoice, (const char* list, char* out));
RE_FUNC(0x004015A7, u8, __cdecl, Ai_IsVisible, (HalVec3* center, f32 radius));
RE_FUNC(0x00403C00, u8, __cdecl, Ai_ForwardHit, (GameObj* obj, void* hit));
// WorldObjects.cpp
u32 __cdecl Actor_SpawnAlt(void* holder);
