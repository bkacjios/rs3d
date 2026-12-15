// simulation: AI record API (src/ai/ai.c, ai_movement.c). Public for the object handlers (missions).
// Functions decompiled in src/ai/ai.cpp are declared; the rest are bound to the original by
// address. Prototypes from the call sites and verified against the disassembly where noted.
// `ai` is the AiRec (include/simulation/craft.h); kept as void* here to match the callers.
#pragma once
#include "re/hook.h"
#include "simulation/craft.h"

// ---- decompiled (src/ai/ai.cpp) -------------------------------------------------------------
s32 __cdecl Ai_GetHealth(AiRec* ai);
s32 __cdecl Ai_SubHealth(AiRec* ai, s32 damage);
s32 __cdecl Ai_GetDamageTaken(AiRec* ai);
f32 __cdecl Ai_GetHealthFraction(AiRec* ai);
void __cdecl Ai_SetMode(AiRec* ai, s16 mode);
s32 __cdecl Ai_GetMode(AiRec* ai);
s32 __cdecl Obj_GetAiMode(u16 id);
void __cdecl Ai_ClearTarget(AiRec* ai);
s32 __cdecl Ai_GetChoice(char* list, s32 index, char* out);
s32 __cdecl Ai_GetRandomChoice(char* list, char* out);
u8 __cdecl Ai_InRangeXZ(f32* frame, f32 radius, f32 cosLimit, f32* target);
u8 __cdecl Ai_InRangeXZEx(f32* frame, f32 radius, f32 cosLimit, f32* target, f32* outDist);
u8 __cdecl Ai_InViewCone(f32* frame, f32 radius, f32 cosLimit, f32* target, f32 unused, HalVec3* outAxis);
f32 __cdecl Ai_AngleTo(f32* frame, f32* target, HalVec3* outAxis);
f32 __cdecl Ai_AngleToEx(f32* frame, f32* target, HalVec3* outAxis, f32* outDist);
// Wander parameters (degrees, cosines stored); cdecl, 5 args (verified 0x4019be).
void __cdecl Ai_InitWander(void* ai, f32 coneA, f32 rateA, f32 coneB, f32 rateB);
// Turn frame's forward/up towards the group leader by at most `rate` degrees (verified 0x402b49).
void __cdecl Ai_TurnToLeader(void* ai, ObjFrame* frame, f32 maxDist, f32 rate);
// Random jitter of forward/up by ai+0x162 (s8); new random angles only when (u8)mode == 0.
void __cdecl Ai_Wobble(void* ai, ObjFrame* frame, s32 mode);

// ---- still original -------------------------------------------------------------------------
// Two target-mode ids (levels' actor fields, 6 = keep) and dt; "target found" in AL.
RE_FUNC(0x00401A6A, u8, __cdecl, Ai_SelectTarget, (void* ai, s32 mode1, s32 mode2, f32 dt));
RE_FUNC(0x00401000, s32, __cdecl, Ai_InitHealth, (void* ai, s32* healthTable, void* actor));   // > 0 = alive
RE_FUNC(0x004018DF, void, __cdecl, Ai_SaveState, (void* ai, void* actor));
RE_FUNC(0x0040217A, u8, __cdecl, AiGroup_Leave, (void* ai));            // 1 = the AI may move itself
RE_FUNC(0x00402230, u8, __cdecl, AiGroup_UpdateFollow, (void* ai));     // 1 = follows its leader
RE_FUNC(0x0040232F, u8, __cdecl, AiGroup_UpdateFormation, (void* ai));
RE_FUNC(0x0040242D, u8, __cdecl, AiGroup_UpdateRange, (void* ai, f32 a, f32 b));
RE_FUNC(0x00402549, f32*, __cdecl, AiGroup_GetLeaderPos, (void* ai, f32* out));
RE_FUNC(0x004025E1, u16, __cdecl, AiGroup_GetLeader, (void* ai));      // object id (AX)
RE_FUNC(0x00402761, void, __cdecl, Ai_SetupGun,
        (void* ai, s32 a, s32 b, s32 c, s32 d, void* callback, s32 which, f32 e, f32 f, s32 g));
RE_FUNC(0x004029DF, void, __cdecl, Ai_UpdateGun, (void* ai, f32 dt, s32 a, s32 which));
RE_FUNC(0x00402A26, u16, __cdecl, Ai_FireWeapon,
        (void* ai, s32 type, ObjFrame* frame, const f32* spread, s32 target, f32 arg, f32 delay));
RE_FUNC(0x00402AE9, void, __cdecl, Ai_SetGunTarget, (void* ai, f32 dt, s32 which));
RE_FUNC(0x00402B36, void, __cdecl, Ai_SetVar14c, (void* ai, u32 rawFloat));
RE_FUNC(0x00403509, u8, __cdecl, AiMove_GunAimSpeed, (void* ai, ObjFrame* gunFrame, s32 which, f32* out));
RE_FUNC(0x004037D7, void, __cdecl, AiMove_SteerToward, (void* frame, f32* to, f32 maxDist, f32* out));
RE_FUNC(0x004015A7, u8, __cdecl, Ai_IsVisible, (HalVec3* center, f32 radius));
