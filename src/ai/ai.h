// AI record API (src/ai/ai.c, ai_movement.c). Public for the object handlers.
// Functions decompiled in src/ai/ai.c are declared; the rest are bound to the original by
// address. Prototypes from the call sites and verified against the disassembly where noted.
// `ai` is the AiRec (src/craft/craft.h); kept as void* here to match the callers.
#pragma once
#include "re/hook.h"
#include "craft/craft.h"
#include "world/level_actors.h"

// ---- decompiled (src/ai/ai.c) -------------------------------------------------------------
s32 __cdecl Ai_GetHealth(AiRec* ai);
s32 __cdecl Ai_SubHealth(AiRec* ai, s32 damage);
s32 __cdecl Ai_GetDamageTaken(AiRec* ai);
f32 __cdecl Ai_GetHealthFraction(AiRec* ai);
// Level record ("l3dParam": +6 object id, +0x10 pos, +0x1c Euler, +0x54 saved health) (verified).
s32 __cdecl Ai_InitHealth(AiRec* ai, s32* healthTable, void* l3dParam);   // returns the table value
u8 __cdecl Ai_OnDestroyed(AiRec* ai, u8 destroyed, void* l3dParam, u8 savePos, s32* flags);   // returns 1
void __cdecl Ai_SaveState(AiRec* ai, void* l3dParam);
u8 __cdecl Ai_IsVisible(HalVec3* center, f32 radius);   // sphere in an active viewport's view
u8 __cdecl Ai_ReturnFalse(void* ai, s32 flag);           // AiMove_TestFlag for flags above 0x80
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
// Two target classes (levels' actor fields, 6 = clear) and dt; 1 = target linked (verified).
u8 __cdecl Ai_SelectTarget(void* ai, s32 mode1, s32 mode2, f32 dt);
// Target link checks (ai->target, verified). Each returns 0 and keeps nothing when there is no
// linked target; a dead target (object flag 0x10) is unlinked.
u8 __cdecl Ai_HasTarget(void* ai);
u8 __cdecl Ai_TargetInPlayerRange(void* ai);             // playerRange / playerCosLimit cone
u8 __cdecl Ai_TargetInRange(void* ai);                   // range / cosLimit cone
u8 __cdecl Ai_TargetInCone(void* ai, f32 range, f32 coneDeg);   // radius range/4, cos(coneDeg)
// Target frame (pos, fwd, up, vel: 0x30 bytes); with out and a model, a copy whose pos is the
// model centre (Object_GetCenter). Asserts that the target list exists.
f32* __cdecl Ai_GetTargetFrame(void* ai, f32* out);
u16 __cdecl Ai_GetTargetId(void* ai);                    // 0xffff none
// Weapon_Fire from the AI's object with its damage scale; delay >= 0 sends the shot a MSG 10
// kind 2 (range = delay, mode 1, or 2 when delay is 0). Returns the shot id (verified).
u16 __cdecl Ai_FireWeapon(void* ai, s32 type, ObjFrame* frame, const f32* spread, s32 flags, f32 speed,
                          f32 delay);
// Starts gun `which`'s burst delay (only while it has a callback and is armed) (verified).
void __cdecl Ai_SetGunTarget(void* ai, f32 delay, s32 which);
void __cdecl Obj_SetFlag10(GameObj* obj);                // object flag 0x10: ignored as a target
void __cdecl Obj_ClearFlag10(GameObj* obj);
f32 __cdecl Ai_GetDamageScale(void* ai);                 // AiRec+0x14c (gun 0 +0x14), 1.0 by default
u8 __cdecl Ai_SetDamageScale(void* ai, u32 rawFloat);    // returns 1
static inline void Ai_SetVar14c(void* ai, u32 rawFloat) { Ai_SetDamageScale(ai, rawFloat); }   // old name

// Old names of the target checks used by some call sites.
static inline u8 AiGroup_Leave(void* ai) { return Ai_HasTarget(ai); }
static inline u8 AiGroup_UpdateFollow(void* ai) { return Ai_TargetInPlayerRange(ai); }
static inline u8 AiGroup_UpdateFormation(void* ai) { return Ai_TargetInRange(ai); }
static inline u8 AiGroup_UpdateRange(void* ai, f32 a, f32 b) { return Ai_TargetInCone(ai, a, b); }
static inline f32* AiGroup_GetLeaderPos(void* ai, f32* out) { return Ai_GetTargetFrame(ai, out); }
static inline u16 AiGroup_GetLeader(void* ai) { return Ai_GetTargetId(ai); }

// Ray query (Ai_CollectTargets etc., 0x60 bytes; the caller sets range).
typedef struct AiRayQuery {
    s16  count;             /* +0x00 */
    u16  ids[8];            /* +0x02 nearest first */
    u16  pad_12;
    f32  range;             /* +0x14 ray length; cut to the terrain hit */
    s16  done;              /* +0x18 iteration finished */
    u16  pad_1a;
    f32  hitDist;           /* +0x1c last hit (WorldHit.frac) */
    f32  dists[8];          /* +0x20 */
    ObjListIter iter;       /* +0x40 */
    u16  pad_46;
    HalVec3 delta;          /* +0x48 ray vector */
    HalVec3 origin;         /* +0x54 */
} AiRayQuery;
RE_CHECK_LAYOUT(sizeof(AiRayQuery) == 0x60, "AiRayQuery size");

// Cone query (Ai_FindBestTarget, 0x6c bytes).
typedef struct AiConeQuery {
    HalVec3 pos;            /* +0x00 */
    HalVec3 dir;            /* +0x0c */
    f32  coneDeg;           /* +0x18 half angle */
    f32  maxRange;          /* +0x1c */
    f32  minRange;          /* +0x20 */
    u8  *lists;             /* +0x24 OBJLIST_* numbers, 0xff-terminated */
    u16  ignoreId;          /* +0x28 */
    u8   skipFlag100;       /* +0x2a skip objects with GameObj flag 0x100 */
    u8   pad_2b;
    u16  ids[32];           /* +0x2c best first; ids[0] = 0xffff when none */
} AiConeQuery;
RE_LAYOUT32(AiConeQuery, 0x6c);

void __cdecl Ai_SwapTargets(f32* keys, u16* ids, s32 i, s32 j);
void __cdecl Ai_SortTargets(f32* keys, u16* ids, s32 lo, s32 hi);   // quicksort, smallest key first
u16 __cdecl Ai_FindVisibleTarget(f32* ray, u16 list, AiRayQuery* q);   // ray: pos, dir at +0xc
u16 __cdecl Ai_FindTargetInList(AiRayQuery* q);
s32 __cdecl Ai_CollectTargets(f32* ray, u16 list, AiRayQuery* q);      // up to 8, returns count
s32 __cdecl Ai_FindBestTarget(AiConeQuery* q);                         // up to 32, returns count

// ---- still original -------------------------------------------------------------------------
// Gun timers (AiGun in craft.h, AiRec+0x138 gun 0, +0x164 gun 1; src/ai/ai.c, verified, 10
// args). period, pause, shots, variance and coneDeg are f32 in the original and are passed here
// as their bit patterns (the actor data the callers copy): period = burst period (seconds,
// divided by the shot count), pause after a burst (0 = none), shots per burst (ftol, at least
// 1), random variance, e/f = x100 to s16, coneDeg <= 45.
void __cdecl Ai_SetupGun(void* ai, s32 period, s32 pause, s32 shots, s32 variance, void* callback, s32 which,
                         f32 e, f32 f, s32 coneDeg);
// Gun timer of gun `which` (verified; the third argument is not used).
void __cdecl Ai_UpdateGun(void* ai, f32 dt, s32 unused, s32 which);

// ---- movement (src/ai/ai_movement.c) --------------------------------------------------------
// AiPath / AiRoam: AiRec.move (craft.h). Mode in AiRec.moveMode: 1 path, 2 roam in a sphere,
// 3 roam in a box, 4 follow. Ai_ForwardHit (0x403c00) is bound in Objects/objects.h.
// Line-of-fire check of gun `which` (0, 1 or an AiGun*): 1 = may fire (ai_movement.c).
u8 __cdecl AiMove_GunAimSpeed(void* ai, ObjFrame* gunFrame, intptr_t which, f32* out);
u8 __cdecl AiMove_Lookahead(void* ai, ObjBody* target, f32 dist, s32 which, f32* out);
// Lead: where target (pos, fwd, up, vel) is once a shot of shotSpeed covers the distance.
void __cdecl AiMove_SteerToward(void* from, f32* target, f32 shotSpeed, f32* out);
// Obstacle probe: terrain (flags 1) and object lists (flags 2); returns the nearest distance.
enum { AIPROBE_GROUND = 1, AIPROBE_OBJECTS = 2 };      // AiMove_AvoidTerrain: what to test (flags), what was hit (outHits)
f32 __cdecl AiMove_AvoidTerrain(f32* origin, f32* dir, u16 selfId, u16* outId, f32 range, f32 stopDist,
                                f32* outDist, f32* outNormal, u32 flags, u8* outHits);
void __cdecl Ai_CountMode1(GameObj* obj);
u8 __cdecl AiMove_StartPath(AiRec* ai, PathActor* def, f32 speed, f32 startFrac, u32 liftDist, u32 liftRoll, u32 tangentSmooth,
                              u8 reset);
u8 __cdecl AiMove_StartPathA(AiRec* ai, void* def, f32 speed, f32 startFrac, u32 liftDist, u32 liftRoll, u32 tangentSmooth);
u8 __cdecl AiMove_StartPathB(AiRec* ai, PathActor* def, f32 speed, f32 startFrac, u32 liftDist, u32 liftRoll, u32 tangentSmooth);
u8 __cdecl AiMove_SetVariance(AiRec* ai, f32 MaxVariance, f32 b, f32 TurnLimit);
void __cdecl AiMove_RandomOffset(AiRec* ai, HalVec3* offset);
void __cdecl AiMove_Update(AiRec* ai, f32 dt);
u8 __cdecl AiMove_UpdatePath(AiRec* ai, f32 dt);                       // 1 after path event 0x4e
u8 __cdecl AiMove_PickBranch(AiRec* ai, AiPath* spline);               // 0: no next path
void __cdecl AiMove_PathSpline(AiRec* ai, AiPath* p, ObjBody* body, f32 dt);   // variance; ai unused
u8 __cdecl AiMove_PathEvents(AiRec* ai, void* node);                   // 1 for event 0x4e
u8 __cdecl AiMove_TestFlag(void* ai, s32 flag);
u8 __cdecl AiMove_SetPathParams(AiRec* ai, u32 a, u8 b, u8 c, u8 d, u32 e);
void __cdecl AiMove_SetFlags(AiRec* ai, u16 set, u16 clear);
void __cdecl AiMove_ResetBlend(AiRec* ai);
void __cdecl AiMove_SetSpeed(AiRec* ai, f32 speed, f32 minSpeed, f32 blendTime, u8 relative);
f32 __cdecl AiMove_GetSpeed(AiRec* ai);
void __cdecl AiMove_Stop(AiRec* ai);
f32 __cdecl AiMove_SetVar40(AiRec* ai, f32 value);
u8 __cdecl AiMove_StartRoam(AiRec* ai, void* area, f32 speed, f32 turnRate);      // mode 2 (sphere)
u8 __cdecl AiMove_StartRoamBox(AiRec* ai, void* area, f32 speed, f32 turnRate);   // mode 3 (box)
u8 __cdecl AiMove_SetRoam(AiRec* ai, f32 period, f32 periodVar, f32 angle, f32 angleVar, f32 turnRate);
u8 __cdecl AiMove_SetRoamBox(AiRec* ai, f32 period, f32 periodVar, f32 angle, f32 angleVar, f32 turnRate);
void __cdecl AiMove_UpdateRoam(AiRec* ai, f32 dt);
void __cdecl AiMove_UpdateRoamBox(AiRec* ai, f32 dt);
// still original
void __cdecl AiMove_UpdateFollow(AiRec* ai, f32 dt);                    // mode 4 (chase)
u8 __cdecl AiMove_StartFollow(AiRec* ai, char* areaName, f32 cruiseSpeed, f32 maxTurn, s32 skillLevel);
void __cdecl AiMove_Sense(AiRec* ai, f32 dt);
void __cdecl AiMove_SenseHit(s32 probe, HalVec3* n, f32 dist, AiSense* s);
void __cdecl AiMove_SenseHitLow(s32 probe, HalVec3* n, f32 dist, AiSense* s);
s32 __cdecl AiMove_PickDirection(AiRec* ai, f32 dt, f32* outPitch, f32* outYaw);
