// AI movement controller (src/ai/ai_movement.c, 0x00403509..0x0040aa5c): path following
// (mode 1), roaming inside a sphere (mode 2) or a box (mode 3) around an area actor, and
// chasing the player round obstacles (mode 4). The state lives in AiRec.move (src/craft/craft.h).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/sim.md.
#include "ai/ai.h"
#include <string.h>
#include "craft/craft.h"
#include "craft/craft_fn.h"
#include "craft/craft_fire.h"
#include "main/extern.h"
#include "main/sim.h"
#include "main/frame_step.h"
#include "Objects/objects.h"   // Actor_Find, g_GameCounters

#define g_AiProbeLists    RE_ARRAY(0x005E8050, u8)    // {list, sphere test} pairs, 0xff ends: 0,1 1,1 5,1 6,0 7,1 8,0 9,1
#define k_mvPi            RE_GLOBAL(0x005BF31C, f32)  // 3.1415927
#define k_mvTiny          RE_GLOBAL(0x005BF330, f32)  // 1e-4 degrees
#define k_mvEps           RE_GLOBAL(0x005BF368, f32)  // 1e-5
#define k_mvSpeedDiv      RE_GLOBAL(0x005BF34C, f32)  // 4.0: variance effects scale with speed / 4
#define k_mvRightAngle    RE_GLOBAL(0x005BF360, f32)  // 90.0
#define k_mvDegToRad      RE_GLOBAL(0x005BF364, f32)  // 0.017453292
#define k_mvOneD          RE_GLOBAL(0x005BF320, double) // 1.0
#define k_mvTwoD          RE_GLOBAL(0x005BF328, double) // 2.0
#define k_mvQuarterD      RE_GLOBAL(0x005BF358, double) // 0.25
#define k_mvMinusOne      RE_GLOBAL(0x005BF350, f32)  // -1.0

#define k_mvOne           RE_GLOBAL(0x005BF2F8, f32)  // 1.0
#define k_mvZero          RE_GLOBAL(0x005BF2FC, f32)  // 0.0
#define k_mvFullTurn      RE_GLOBAL(0x005BF300, f32)  // 360.0
#define k_mvQuarter       RE_GLOBAL(0x005BF304, f32)  // 0.25
#define k_mvTwo           RE_GLOBAL(0x005BF308, f32)  // 2.0
#define k_mvOffsetRoll    RE_GLOBAL(0x005BF310, double) // 45.0
#define k_mvMaxFlag       RE_GLOBAL(0x005BF338, f32)  // 256.0 (LAST_GAME_SYSTEM_FLAG)
#define k_mvMaxCounter    RE_GLOBAL(0x005BF33C, f32)  // 128.0 (MAX_GAME_COUNTERS)
#define k_mvRadToDeg      RE_GLOBAL(0x005BF318, f32)  // 57.29578
#define k_mvFps           RE_GLOBAL(0x005BF334, f32)  // 30.0
#define k_mvHalfTurn      RE_GLOBAL(0x005BF340, f32)  // 180.0
#define k_mvAligned       RE_GLOBAL(0x005BF344, f32)  // 0.01 degrees
#define k_mvRandHalf      RE_GLOBAL(0x005BF348, f32)  // 64.0: (rand & 0x7f) - 64 is -64..63
#define k_mvReaimAngle    RE_GLOBAL(0x005BF36C, f32)  // 112.5 degrees
#define k_mvBoxSlack      RE_GLOBAL(0x005BF370, f32)  // -0.25

static const char k_mvFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_movement.c";

// x87 "== 0" (fcomp + test ah,0x40): NaN counts as zero.
static inline int Mv_IsZero(f32 x)
{
    return !(x < 0.0f || x > 0.0f);
}

// x87 "==" (fcomp + test ah,0x40): NaN compares equal.
static inline int Mv_IsEq(f32 a, f32 b)
{
    return !(a < b || a > b);
}

// MSG 9 (AI event) data sent to the AI's own object. Kinds: 0 path event 0x1a, 1 flag/counter
// hint (path event 0x22), 2 new path speed (a0 = f32), 3 a path wait ended, 4 new target
// classes (path event 0x20; a0 = weapon, as in ActorNote), 7 path event 0x4e (record; sent from g_AiPathEventMsg).
typedef struct AiPathEventMsg {
    union {
        struct {
            u32  a0;                // +0x00
            u32  a1;                // +0x04
            u8   b8, b9, b10, b11;  // +0x08
            u32  a3, a4, a5;        // +0x0c
        };
        const void* record;         // +0x00 of kind 7
    };
    u8   kind;              // +0x18, as in ActorNote
    u8   pad_19[3];
} AiPathEventMsg;
_Static_assert(offsetof(AiPathEventMsg, kind) == 0x18, "AiPathEventMsg.kind");
RE_VAR(0x00645A18, AiPathEventMsg, g_AiPathEventMsg);      // path event 0x4e, sent by AiMove_UpdatePath
RE_VAR_DEF(0x00645A18, 0x1c, AiPathEventMsg, g_AiPathEventMsg);

// fabs((rand(0..127) - 64) / (64 / range)) + base: a random value in base .. base + range.
static f32 Mv_RandomAbove(f32 base, f32 range)
{
    return (f32)(crt_fabs((double)(((f32)(crt_rand() & 0x7f) - k_mvRandHalf) / (k_mvRandHalf / range))) +
                 (double)base);
}

// ---------------------------------------------------------------------------------------------
// Aiming helpers

// 0x00403509: may the gun fire? Casts a ray from `gunFrame` (pos, fwd) over the gun's range
// (AiGun.rangeX100 / 100) through OBJLIST_SOLID. `which` is gun 0, gun 1 or an AiGun*. The gun
// records whether the terrain cut the ray (AiGun.blocked) and the ray length (fireRange); *out gets
// the cut length, else 0. Returns 1 when nothing is hit or the first object hit (other than
// the AI itself) is fair game: for an AI in mode 1 one not in mode 1 (with target.idleOnly:
// one in mode 0), for the others one in mode 1.
u8 __cdecl AiMove_GunAimSpeed(void* aiv, ObjFrame* gunFrame, intptr_t which, f32* out)
{
    AiRec* ai = (AiRec*)aiv;
    AiGun* gun = which == 0 ? &ai->guns[0] : which == 1 ? &ai->guns[1] : (AiGun*)which;
    f32 range = (f32)gun->rangeX100 / k_percent;
    AiRayQuery q;
    q.range = range;
    u8 blocked = 0;
    s32 n = Ai_CollectTargets((f32*)gunFrame, g_ObjListIds[OBJLIST_SOLID], &q);
    if (q.range < range || q.range > range) {
        blocked = 1;
        if (out != NULL)
            *out = q.range;
    } else if (out != NULL) {
        *out = 0.0f;
    }
    gun->blocked = blocked;
    gun->fireRange = q.range;
    if (n == 0)
        return 1;
    for (s32 i = 0; i < n; i++) {
        if (q.ids[i] != ai->MyID) {
            s32 mode = Obj_GetAiMode(q.ids[i]);
            if (ai->mode == SIDE_ENEMY)
                return ai->target.idleOnly == 0 ? mode != SIDE_ENEMY : mode == SIDE_FRIEND;
            return mode == SIDE_ENEMY;
        }
        if (i + 1 == n)
            return 1;
    }
    return 0;
}
RE_HOOK(0x00403509, AiMove_GunAimSpeed);

// 0x00403784: AiMove_GunAimSpeed for `target` moved `dist` along its forward vector.
u8 __cdecl AiMove_Lookahead(void* ai, ObjBody* target, f32 dist, s32 which, f32* out)
{
    ObjBody b;
    hal_MemCopy(&b, target, sizeof(b));
    b.frame.pos.x = b.frame.fwd.x * dist + b.frame.pos.x;
    b.frame.pos.y = b.frame.fwd.y * dist + b.frame.pos.y;
    b.frame.pos.z = b.frame.fwd.z * dist + b.frame.pos.z;
    return AiMove_GunAimSpeed(ai, (ObjFrame*)&b, which, out);
}
RE_HOOK(0x00403784, AiMove_Lookahead);

// 0x004037d7: where `target` will be when a shot from `from` with `shotSpeed` reaches its
// current position (no lead without a positive speed).
void __cdecl AiMove_SteerToward(void* from, f32* target, f32 shotSpeed, f32* out)
{
    const f32* p = (const f32*)from;
    HalVec3 d;
    d.x = target[0] - p[0];
    d.y = target[1] - p[1];
    d.z = target[2] - p[2];
    f32 dist = hal_VecLength(&d);
    f32 t;
    if (shotSpeed > 0.0f)
        t = dist / shotSpeed;
    else
        t = 0.0f;
    out[0] = target[9] * t + target[0];
    out[1] = target[10] * t + target[1];
    out[2] = target[11] * t + target[2];
}
RE_HOOK(0x004037D7, AiMove_SteerToward);

// 0x00403876: obstacle probe along origin + dir * range. flags 1: terrain (World_LineOfSight;
// *outId = 0xffff, *outNormal = the smooth ground normal there, *outDist), flags 2: the
// objects of the lists in g_AiProbeLists (model ray test or bounding sphere). Each scan
// stops at the object `selfId` (the rest of that list is skipped). outHits gets 1 for the
// terrain, 2 for an object; *outId is the nearest object. Returns the nearest distance
// (range when nothing is hit), early once one is no farther than stopDist.
f32 __cdecl AiMove_AvoidTerrain(f32* origin, f32* dir, u16 selfId, u16* outId, f32 range, f32 stopDist,
                                f32* outDist, f32* outNormal, u32 flags, u8* outHits)
{
    f32 best = range;
    *outId = selfId;
    *outHits = 0;
    if (Mv_IsZero(range))
        return best;
    HalVec3 delta;
    WorldHit hit;
    delta.x = dir[0] * range;
    delta.y = dir[1] * range;
    delta.z = dir[2] * range;
    if ((flags & 0xff & AIPROBE_GROUND) != 0 && World_LineOfSight((HalVec3*)origin, &delta, g_HeightCache, &hit) != 0) {
        delta.x = hit.pos.x - origin[0];
        delta.y = hit.pos.y - origin[1];
        delta.z = hit.pos.z - origin[2];
        *outId = NODE_NIL;
        World_GetHeightEx(hit.pos.x, hit.pos.z, g_HeightCache, &hit);
        outNormal[0] = hit.normal.x;
        outNormal[1] = hit.normal.y;
        outNormal[2] = hit.normal.z;
        *outHits = *outHits | AIPROBE_GROUND;
        if (outDist != NULL)
            *outDist = hit.dist;
        best = hit.dist;
        if (!(best > stopDist))
            return best;
    }
    if ((flags & 0xff & AIPROBE_OBJECTS) == 0)
        return best;
    for (s32 i = 0; g_AiProbeLists[i * 2] != 0xff; i++) {
        ObjListIter it;
        u8 sphere = g_AiProbeLists[i * 2 + 1];
        for (u16 id = List_First(g_ObjListIds[g_AiProbeLists[i * 2]], &it); id != NODE_NIL && id != selfId;
             id = List_Next(&it)) {
            GameObj* obj = Obj_Get(id);
            if (obj->inst == NULL)
                continue;
            if (sphere == 0) {
                if (Model_RayTest(obj->inst, (HalVec3*)origin, &delta, &hit) == 0 || hit.dist >= best)
                    continue;
                best = hit.dist;
            } else {
                f32 t = Object_RaySphereHit(obj->inst, origin, &delta.x);
                if (!(t > 0.0f) || t >= best)
                    continue;
                best = t;
            }
            *outId = id;
            *outHits = *outHits | AIPROBE_OBJECTS;
            if (!(best > stopDist))
                return best;
        }
    }
    return best;
}
RE_HOOK(0x00403876, AiMove_AvoidTerrain);

// ---------------------------------------------------------------------------------------------
// Small helpers between the aiming and the path code

// 0x00403bb9: counts objects whose AI mode (object flags bits 6-7, 3 - mode) is 1.
void __cdecl Ai_CountMode1(GameObj* obj)
{
    if (3 - ((obj->flags & OBJF_MODE_MASK) >> 6) == SIDE_ENEMY)
        g_AiMode1Count = g_AiMode1Count + 1;
}
RE_HOOK(0x00403BB9, Ai_CountMode1);

// ---------------------------------------------------------------------------------------------
// Mode 1: path

// 0x00403c9b: start following path definition `def` at `speed`; `startFrac` is the start
// position as a fraction of the length (beyond the end: from the start). With `reset` the
// variance and offset state starts over too. The last three are the bits of floats.
u8 __cdecl AiMove_StartPath(AiRec* ai, PathActor* def, f32 speed, f32 startFrac, u32 liftDist, u32 liftRoll, u32 tangentSmooth,
                              u8 reset)
{
    AiPath* p = &ai->move.path;
    ai->moveMode = AIMOVE_PATH;
    p->def = def;
    p->Next = NULL;
    p->nPoints = def->numPoints;
    p->points = Path_Points(def);
    p->pointsEnd = Path_Points(def) + def->numPoints;
    p->angles.z = 0.0f;
    p->angles.y = 0.0f;
    p->angles.x = 0.0f;
    p->laps = 0;
    p->groundUp.z = 0.0f;
    p->groundUp.x = 0.0f;
    p->groundUp.y = 1.0f;
    p->speed = speed;
    p->targetSpeed = speed;
    p->paramRate = speed / def->length;
    p->waitTime = 0.0f;
    p->waitFlag = 0;
    p->waitCounter = 0;
    p->param = startFrac * p->paramRate;
    if (p->param > k_mvOne)
        p->param = 0.0f;
    if (def->numEvents != 0)
        p->eventParam = Path_Events(def)->param;
    else
        p->eventParam = 10.0f;
    p->EventIdx = 0;
    memcpy(&p->tangentSmooth, &tangentSmooth, sizeof(u32));
    p->groundHeight = 0.0f;
    ObjFrame* frame = Obj_GetFrame(ai->MyID);
    Camera_SplineLookAt(p, &def->head.position.x, (f32*)frame, &p->angles.x, p->param);
    if (reset != 0) {
        p->maxVariance = 0.0f;
        p->varianceOverride = 0.0f;
        p->variance = 0.0f;
        p->varianceRate = 0.0f;
        p->varianceTime = 2.0f;
        p->bobStep = 0.05f;
        p->rollStep = 0.022f;
        p->bob = 0.5f;
        p->bobGoal = 0.5f;
        p->bobTimer = 0.0f;
        p->roll = 0.0f;
        p->rollGoal = 0.0f;
        p->rollTimer = 0.0f;
        p->bobDelta = 0.0f;
        p->rollDelta = 0.0f;
        hal_QuatFromAxisIndex(&p->turn, 2, 0.0f);
        p->prevVel.x = 0.0f;
        p->prevVel.y = 0.0f;
        p->prevVel.z = 0.0f;
        p->turnLimit = 360.0f;
        p->bankScale = 0.0f;
        memcpy(&p->liftDist, &liftDist, sizeof(u32));
        memcpy(&p->liftRoll, &liftRoll, sizeof(u32));
        p->splinePos = frame->pos;
        p->offsetLen = 0.0f;
    }
    p->pitchRate = 0.0f;
    p->pitch = 0.0f;
    return 1;
}
RE_HOOK(0x00403C9B, AiMove_StartPath);

// 0x00403c70 / 0x00403f93: AiMove_StartPath with and without the reset. Return 1.
u8 __cdecl AiMove_StartPathA(AiRec* ai, void* def, f32 speed, f32 startFrac, u32 liftDist, u32 liftRoll, u32 tangentSmooth)
{
    return AiMove_StartPath(ai, def, speed, startFrac, liftDist, liftRoll, tangentSmooth, 1);
}
RE_HOOK(0x00403C70, AiMove_StartPathA);

u8 __cdecl AiMove_StartPathB(AiRec* ai, PathActor* def, f32 speed, f32 startFrac, u32 liftDist, u32 liftRoll, u32 tangentSmooth)
{
    return AiMove_StartPath(ai, def, speed, startFrac, liftDist, liftRoll, tangentSmooth, 0);
}
RE_HOOK(0x00403F93, AiMove_StartPathB);

// 0x00403fbe: path variance. Returns 1 in path mode.
u8 __cdecl AiMove_SetVariance(AiRec* ai, f32 MaxVariance, f32 b, f32 TurnLimit)
{
    if (ai->moveMode != AIMOVE_PATH)
        return 0;
    if (!(MaxVariance >= k_mvZero))
        Assert_Fail("MaxVariance >= 0.0f", k_mvFile, 0xc5);
    if (!(TurnLimit >= k_mvZero) || TurnLimit > k_mvFullTurn)
        Assert_Fail("(TurnLimit >= 0.0f) && (TurnLimit <= 360.0f)", k_mvFile, 0xc6);
    AiPath* p = &ai->move.path;
    p->maxVariance = MaxVariance * k_mvQuarter;
    p->bankScale = b;
    p->turnLimit = TurnLimit;
    return 1;
}
RE_HOOK(0x00403FBE, AiMove_SetVariance);

// 0x0040406b: offset from the path towards `offset` (world space; its sideways/vertical
// direction in the object's frame gives the angle). Ignored while an offset is active. The
// roll gets sin(2 * angle) * 45 degrees.
void __cdecl AiMove_RandomOffset(AiRec* ai, HalVec3* offset)
{
    if (ai->moveMode != AIMOVE_PATH)
        return;
    AiPath* p = &ai->move.path;
    if (!Mv_IsZero(p->offsetLen))
        return;
    ObjFrame* frame = Obj_GetFrame(ai->MyID);
    HalMatrix m, inv;
    HalVec3 local;
    Frame_ToMatrix(&m, frame, 1.0f);
    hal_MtxInverse(&inv, &m);
    hal_MtxRotateVector(&inv, offset, &local);
    if (Mv_IsZero(local.x) && Mv_IsZero(local.y))
        return;
    hal_VecNormalize(&local);
    f32 a = Math_Atan2(local.x, local.y);
    f32 roll = (f32)(crt_sin((double)(a * k_mvTwo)) * k_mvOffsetRoll);
    p->offsetAngle = a * k_mvRadToDeg;
    p->offsetLen = hal_VecLength(offset);
    p->offsetT = 0.0f;
    p->offsetRate = 0.5f;
    p->angles.z = p->angles.z + roll;
}
RE_HOOK(0x0040406B, AiMove_RandomOffset);

static void Mv_SetPoints(AiPath* p)
{
    p->nPoints = p->def->numPoints;
    p->points = Path_Points(p->def);
    p->pointsEnd = Path_Points(p->def) + p->nPoints;
}

// Turn the frame (fwd, then up) by q.
static void Mv_RotateFrame(HalQuat* q, ObjFrame* f)
{
    HalVec3 v;
    hal_QuatRotateVector(q, &f->fwd, &v);
    f->fwd = v;
    hal_QuatRotateVector(q, &f->up, &v);
    f->up = v;
}

// The path's wait condition (AiMove_SetPathParams, choice type 7). Returns 1 while it holds.
static u8 Mv_PathWait(AiRec* ai, AiPath* p, f32 dt)
{
    if (Mv_IsZero(p->waitTime) && p->waitFlag == 0 && p->waitCounter == 0)
        return 0;
    if (p->waitTime > k_mvZero) {
        p->waitTime = p->waitTime - dt;
        if (p->waitTime > k_mvZero)
            return 1;
        p->waitTime = 0.0f;
    }
    if (p->waitFlag != 0 && g_ScriptFlags[p->waitFlag] != p->waitFlagValue)
        return 1;
    if (p->waitCounter != 0 && g_GameCounters[p->waitCounter] < p->waitCount)
        return 1;
    if ((ai->moveFlags & MOVEF_NOTE_WAITED) != 0) {
        AiPathEventMsg m;
        p->waitCounter = 0;
        p->waitFlag = 0;
        m.kind = NOTE_WALK;
        msg_SendToList(ai->MyID, MSG_NOTE, &m);
    }
    return 0;
}

// The end of the path is reached: the def's end-reached counter and flag, then the next path
// (AiMove_PickBranch). The spline parameter carries over at the new length. Returns 0 when no
// path follows (ai->ownsObject is set).
static u8 Mv_PathEnd(AiRec* ai, AiPath* sp)
{
    PathActor* l3dsp = sp->def;
    sp->laps = sp->laps + 1;
    if (l3dsp->EndReached_ModCount != 0) {
        if (l3dsp->EndReached_ModCount <= 0 || l3dsp->EndReached_ModCount > MAX_GAME_COUNTERS)
            Assert_Fail("l3dsp->EndReached_ModCount > 0 && l3dsp->EndReached_ModCount <= MAX_GAME_COUNTERS",
                        k_mvFile, 0x374);
        g_GameCounters[l3dsp->EndReached_ModCount] = g_GameCounters[l3dsp->EndReached_ModCount] + l3dsp->endDelta;
    }
    if (l3dsp->EndReached_SetFlag != 0) {
        if (l3dsp->EndReached_SetFlag <= 0 || l3dsp->EndReached_SetFlag > MAX_GAME_FLAGS)
            Assert_Fail("l3dsp->EndReached_SetFlag > 0 && l3dsp->EndReached_SetFlag <= MAX_GAME_FLAGS", k_mvFile,
                        0x379);
        if (l3dsp->EndReached_SetFlag_to != 0 && l3dsp->EndReached_SetFlag_to != 1)
            Assert_Fail("l3dsp->EndReached_SetFlag_to == 0 || l3dsp->EndReached_SetFlag_to == 1", k_mvFile, 0x37a);
        g_ScriptFlags[l3dsp->EndReached_SetFlag] = (u8)l3dsp->EndReached_SetFlag_to;
    }
    if (AiMove_PickBranch(ai, sp) == 0) {
        ai->ownsObject = 1;
        return 0;
    }
    sp->param = ((sp->param - k_mvOne) / sp->paramRate) * (sp->speed / sp->Next->length);
    sp->paramRate = sp->speed / sp->Next->length;
    sp->def = sp->Next;
    sp->Next = NULL;
    Mv_SetPoints(sp);
    f32 roll = sp->angles.z;
    Camera_SplineLookAt(sp, &sp->def->head.position.x, &sp->splinePos.x, &sp->angles.x, sp->param);
    sp->angles.z = roll;
    sp->EventIdx = 0;
    if (sp->def->numEvents != 0)
        sp->eventParam = Path_Events(sp->def)->param;
    else
        sp->eventParam = 10.0f;
    return 1;
}

// Follow the ground normal (moveFlags 0x10): groundUp turns to the normal at 30 degrees per
// second (snaps under 1e-4 degrees), then the frame turns its up onto groundUp at once.
static void Mv_FollowGround(AiPath* p, ObjFrame* f, HalVec3* normal, f32 dt)
{
    HalVec3 v;
    HalQuat q;
    f32 a = Math_Acos(hal_VecDot(&p->groundUp, normal)) * k_mvRadToDeg;
    if (a > k_mvTiny) {
        f32 limit = k_mvFps * dt;
        if (a > limit)
            a = limit;
        hal_VecCross(&v, &p->groundUp, normal);
        hal_QuatFromAxisAngle(&q, &v, a);
        hal_QuatRotateVector(&q, &p->groundUp, &v);
        p->groundUp = v;
    } else {
        p->groundUp = *normal;
    }
    a = Math_Acos(hal_VecDot(&p->groundUp, &f->up)) * k_mvRadToDeg;
    if (a > k_mvTiny) {
        hal_VecCross(&v, &f->up, &p->groundUp);
        hal_QuatFromAxisAngle(&q, &v, a);
        Mv_RotateFrame(&q, f);
    }
}

// 0x00405788: path variance on top of the spline: a vertical bob of amplitude `variance`
// (cos(bob * pi) / 4), rolled by `roll` around forward, then the frame turns towards the new
// velocity (at most turnLimit degrees: slerp from the last turn). Both phases ease (1 - cos)
// to random goals; their steps are per frame (bobStep * speed / 4, rollStep), not per second: at 144 Hz the craft bobs
// almost five times as fast as at 30 Hz. RE_ENHANCEMENTS scales the steps to the speed at 30 Hz.
// The first argument is not used.
void __cdecl AiMove_PathSpline(AiRec* ai, AiPath* p, ObjBody* body, f32 dt)
{
    (void)ai;
    if (Mv_IsZero(p->maxVariance) && Mv_IsZero(p->varianceOverride) && Mv_IsZero(p->variance)) {
        hal_QuatFromAxisIndex(&p->turn, 2, 0.0f);
        p->prevVel.x = 0.0f;
        p->prevVel.y = 0.0f;
        p->prevVel.z = 0.0f;
        return;
    }

    const f32 frames = Frame_Steps(dt);

    // Amplitude towards its goal.
    f32 goal = Mv_IsZero(p->varianceOverride) ? p->maxVariance : p->varianceOverride;
    if (!Mv_IsEq(p->variance, goal)) {
        if (Mv_IsZero(p->varianceRate)) {
            if (Mv_IsZero(p->varianceTime))
                p->varianceRate = 100000.0f;
            else
                p->varianceRate = (f32)(crt_fabs((double)(goal - p->variance)) / p->varianceTime);
        }
        if (!(p->variance >= goal)) {
            p->variance = p->varianceRate * dt + p->variance;
            if (!(goal - k_mvAligned >= p->variance)) {
                p->variance = goal;
                p->varianceRate = 0.0f;
            }
        } else {
            p->variance = p->variance - p->varianceRate * dt;
            if (goal + k_mvAligned > p->variance) {
                p->variance = goal;
                p->varianceRate = 0.0f;
            }
        }
    }

    // Bob phase: every 120 s (or at the goal) a new goal 0.1..0.5 away, alternating direction.
    p->bobTimer = p->bobTimer - dt;
    if (!(p->bobTimer > k_mvZero)) {
        p->bobTimer = 120.0f;
        f32 step = Mv_RandomAbove(0.1f, 0.4f);
        if (p->bobDelta > k_mvZero) {
            p->bobGoal = p->bobGoal - step;
            if (!(p->bobGoal >= k_mvZero))
                p->bobGoal = 0.0f;
        } else {
            p->bobGoal = p->bobGoal + step;
            if (p->bobGoal > k_mvOne)
                p->bobGoal = 1.0f;
        }
        p->bobT = 0.0f;
        p->bobFrom = p->bob;
        p->bobDelta = p->bobGoal - p->bobFrom;
    }
    if (!Mv_IsEq(p->bob, p->bobGoal)) {
        p->bobT = p->speed / k_mvSpeedDiv * p->bobStep * frames + p->bobT;
        if (p->bobT >= k_mvOne) {
            p->bob = p->bobGoal;
            p->bobTimer = 0.0f;
        } else {
            p->bob = (f32)((k_mvOneD - crt_cos((double)(p->bobT * k_mvPi))) / k_mvTwoD * p->bobDelta +
                           (double)p->bobFrom);
        }
    } else {
        p->bobTimer = 0.0f;
    }

    // Roll phase: a new goal 10..180 degrees (x speed / 4) the other way round, the short way.
    p->rollTimer = p->rollTimer - dt;
    if (!(p->rollTimer > k_mvZero)) {
        p->rollTimer = 120.0f;
        f32 d;
        if (!(p->rollDelta >= k_mvZero))
            d = Mv_RandomAbove(10.0f, 170.0f);
        else
            d = -Mv_RandomAbove(10.0f, 170.0f);
        d = p->speed / k_mvSpeedDiv * d;
        p->rollGoal = (f32)crt_fmod((double)(p->roll + d + k_mvFullTurn), 360.0);
        p->rollT = 0.0f;
        p->rollFrom = p->roll;
        d = (f32)crt_fabs((double)(p->rollGoal - p->rollFrom));
        if (d > k_mvHalfTurn)
            d = k_mvFullTurn - d;
        f32 end = (f32)crt_fmod((double)(p->rollFrom + d), 360.0);
        if (p->rollGoal - k_mvOne > end || p->rollGoal + k_mvOne < end)
            d = d * k_mvMinusOne;
        p->rollDelta = d;
    }
    if (!Mv_IsEq(p->roll, p->rollGoal)) {
        p->rollT = p->rollT + p->rollStep * frames;
        if (p->rollT >= k_mvOne) {
            p->roll = p->rollGoal;
            p->rollTimer = 0.0f;
        } else {
            p->roll = (f32)((k_mvOneD - crt_cos((double)(p->rollT * k_mvPi))) / k_mvTwoD * p->rollDelta +
                            (double)p->rollFrom);
        }
    } else {
        p->rollTimer = 0.0f;
    }
    p->roll = (f32)crt_fmod((double)p->roll, 360.0);

    // The bob, faded out as the banked roll nears 90 degrees.
    HalVec3 bob, d;
    HalQuat q;
    bob.x = 0.0f;
    bob.y = (f32)(crt_cos((double)(p->bob * k_mvPi)) * p->variance * k_mvQuarterD);
    f32 bank = p->speed / k_mvSpeedDiv * p->bankScale * p->angles.z;
    if (!(bank >= k_mvRightAngle))
        bob.y = (f32)(crt_cos((double)(bank * k_mvDegToRad)) * (double)bob.y);
    else
        bob.y = 0.0f;
    bob.y = p->speed / k_mvSpeedDiv * bob.y;
    bob.z = 0.0f;
    hal_QuatFromUnitAxisAngle(&q, &body->frame.fwd, -p->roll);
    hal_QuatRotateVector(&q, &bob, &d);
    body->frame.pos.x = body->frame.pos.x + d.x;
    body->frame.pos.y = body->frame.pos.y + d.y;
    body->frame.pos.z = body->frame.pos.z + d.z;

    // Turn towards the velocity including the bob.
    HalVec3 vel, dv;
    vel.x = body->vel.x + d.x;
    vel.y = body->vel.y + d.y;
    vel.z = body->vel.z + d.z;
    dv.x = vel.x - p->prevVel.x;
    dv.y = vel.y - p->prevVel.y;
    dv.z = vel.z - p->prevVel.z;
    p->prevVel = vel;
    if (hal_VecLength(&vel) > k_mvEps && hal_VecLength(&dv) > k_mvEps) {
        HalVec3 axis;
        HalQuat t, s;
        hal_VecNormalize(&vel);
        hal_VecNormalize(&dv);
        hal_VecCross(&axis, &dv, &body->frame.fwd);
        f32 a = Math_Acos(hal_VecDot(&vel, &body->frame.fwd)) * k_mvRadToDeg;
        a = p->speed / k_mvSpeedDiv * a;
        hal_QuatFromUnitAxisAngle(&t, &axis, -a);
        if (a > p->turnLimit) {
            hal_QuatSlerp(&p->turn, &t, p->turnLimit / a, &s);
            t = s;
        }
        p->turn = t;
        Mv_RotateFrame(&t, &body->frame);
        Frame_Orthonormalize(&body->frame);
    }
}
RE_HOOK(0x00405788, AiMove_PathSpline);

// 0x0040421d: mode 1, follow the path spline. Order: the wait condition (holds the object at
// its spline position), the speed blend, the spline parameter (end: Mv_PathEnd), the frame from
// the spline (velocity = spline movement / dt; moveFlags 8 levels the pitch), one path event per
// frame, the lift and RandomOffset offsets (an offset that ends below the ground sends a MSG_HIT
// type 7), the variance (not while holding), the pitch blend, then a path event 0x4e message
// or the ground (moveFlags 4: groundHeight / 4 above it; 0x10: follow its normal).
// Returns 1 after a path event 0x4e, else 0.
u8 __cdecl AiMove_UpdatePath(AiRec* ai, f32 dt)
{
    AiPath* sp = &ai->move.path;
    ObjBody* body = (ObjBody*)Obj_GetFrame(ai->MyID);
    ObjFrame* f = &body->frame;
    HalVec3 prev = sp->splinePos;
    HalVec3 v, d;
    HalQuat q;
    u8 eventFired = 0;

    u8 holding = Mv_PathWait(ai, sp, dt);
    if (!holding) {
        if (!Mv_IsEq(sp->speed, sp->targetSpeed)) {
            sp->blendT = sp->blendRate * dt + sp->blendT;
            if (sp->blendT >= k_mvOne)
                sp->speed = sp->targetSpeed;
            else
                sp->speed = (f32)(crt_sin((double)(sp->blendT * k_mvPi / k_mvTwo)) * sp->blendDelta +
                                 (double)sp->blendFrom);
            sp->paramRate = sp->speed / sp->def->length;
            if ((ai->moveFlags & MOVEF_NOTE_SPEED) != 0) {
                AiPathEventMsg m;
                m.kind = NOTE_CLIP_SPEED;
                memcpy(&m.a0, &sp->speed, sizeof(u32));
                msg_SendToList(ai->MyID, MSG_NOTE, &m);
            }
        }
        sp->param = sp->paramRate * dt + sp->param;
        if (sp->param > k_mvOne && Mv_PathEnd(ai, sp) == 0)
            return 0;
    }

    Camera_SplineLookAtEx(sp, &sp->def->head.position.x, &sp->splinePos.x, &sp->angles.x, sp->tangentSmooth, 1.0f,
                          sp->param);
    body->vel.x = (sp->splinePos.x - prev.x) / dt;
    body->vel.y = (sp->splinePos.y - prev.y) / dt;
    body->vel.z = (sp->splinePos.z - prev.z) / dt;
    HalMatrix m;
    hal_MtxSetRotZ(&m, sp->angles.z);
    hal_MtxRotateX(&m, sp->angles.x);
    hal_MtxRotateY(&m, sp->angles.y);
    f->up.x = m.m[1];
    f->up.y = m.m[4];
    f->up.z = m.m[7];
    f->fwd.x = m.m[2];
    f->fwd.y = m.m[5];
    f->fwd.z = m.m[8];

    if ((ai->moveFlags & MOVEF_LEVEL) != 0) {
        // Remove the pitch: turn about the side axis onto the horizontal.
        HalVec3 side, level;
        v.x = 0.0f;
        v.y = 1.0f;
        v.z = 0.0f;
        hal_VecCross(&side, &f->up, &f->fwd);
        hal_VecCross(&level, &v, &side);
        hal_VecNormalize(&level);
        hal_VecCross(&v, &side, &level);
        hal_VecNormalize(&v);
        f32 a = Math_Asin(hal_VecDot(&f->fwd, &v)) * k_mvRadToDeg;
        hal_QuatFromUnitAxisAngle(&q, &side, a);
        hal_QuatRotateVector(&q, &f->up, &v);
        f->up = v;
        hal_QuatRotateVector(&q, &f->fwd, &v);
        f->fwd = v;
    }

    if (sp->param >= sp->eventParam) {
        // The link table's entry is checked at EventIdx but looked up through the event's link.
        const ActorLink* links = ActorLinks_First(&sp->def->links);
        if (links[sp->EventIdx].Cat != L3D_CAT_TYPE_SPHERE)
            Assert_Fail("link[sp->EventIdx].ObjectCategory == L3D_CAT_TYPE_SPHERE", k_mvFile, 0x3d5);
        const ActorLink* link = &links[Path_Events(sp->def)[sp->EventIdx].link];
        eventFired = AiMove_PathEvents(ai, g_LevelActors->zones[link->actor]);
        sp->EventIdx = sp->EventIdx + 1;
        if (sp->EventIdx < sp->def->numEvents)
            sp->eventParam = Path_Events(sp->def)[sp->EventIdx].param;
        else
            sp->eventParam = 10.0f;
    }

    if (sp->liftDist > k_mvZero) {
        v.x = 0.0f;
        v.y = sp->liftDist * k_mvQuarter;
        v.z = 0.0f;
        hal_QuatFromUnitAxisAngle(&q, &f->fwd, -sp->liftRoll);
        hal_QuatRotateVector(&q, &v, &d);
        f->pos.x = sp->splinePos.x + d.x;
        f->pos.y = sp->splinePos.y + d.y;
        f->pos.z = sp->splinePos.z + d.z;
    } else {
        f->pos = sp->splinePos;
    }

    if (sp->offsetLen > k_mvZero) {
        sp->offsetT = dt * sp->offsetRate + sp->offsetT;
        if (sp->offsetT < k_mvOne) {
            v.z = 0.0f;
            v.x = 0.0f;
            v.y = (f32)((k_mvOneD - (crt_cos((double)(sp->offsetT * k_mvTwo * k_mvPi)) + k_mvOneD) / k_mvTwoD) *
                        -(double)sp->offsetLen);
            hal_QuatFromUnitAxisAngle(&q, &f->fwd, sp->offsetAngle);
            hal_QuatRotateVector(&q, &v, &v);   // in place, as the original
            f->pos.x = f->pos.x + v.x;
            f->pos.y = f->pos.y + v.y;
            f->pos.z = f->pos.z + v.z;
            f32 h = World_GetHeight(f->pos.x, f->pos.z, g_HeightCache, NULL);
            if (h < f->pos.y) {
                ObjHitMsg hit;
                hit.sourceId = -1;
                hit.shooterId = NODE_NIL;
                hit.type = SHOT_NONE;
                hit.damage = 0xffff;
                hit.pos = NULL;
                msg_SendToList(ai->MyID, MSG_HIT, &hit);
            }
        } else {
            sp->offsetLen = 0.0f;
        }
    }

    if (!holding)
        AiMove_PathSpline(ai, sp, body, dt);

    if (!Mv_IsZero(sp->pitch) || !Mv_IsZero(sp->pitchRate)) {
        if (sp->pitchRate > k_mvZero) {
            sp->pitch = sp->pitchRate * dt + sp->pitch;
            if (sp->pitch > k_mvOne) {
                sp->pitch = 1.0f;
                sp->pitchRate = 0.0f;
            }
        } else if (!(sp->pitchRate >= k_mvZero)) {
            sp->pitch = sp->pitchRate * dt + sp->pitch;
            if (!(sp->pitch >= k_mvZero)) {
                sp->pitch = 0.0f;
                sp->pitchRate = 0.0f;
            }
        }
        // acos(cos(pitch * pi)) / 2: pitch * 90 degrees about the side axis.
        hal_VecCross(&v, &f->up, &f->fwd);
        f32 a = Math_Acos((f32)crt_cos((double)(sp->pitch * k_mvPi)));
        if (sp->def->reversed == 0)
            hal_QuatFromUnitAxisAngle(&q, &v, a * k_mvRadToDeg / k_mvTwo);
        else
            hal_QuatFromUnitAxisAngle(&q, &v, -a * k_mvRadToDeg / k_mvTwo);
        Mv_RotateFrame(&q, f);
    }

    if (eventFired) {
        msg_SendToList(ai->MyID, MSG_NOTE, &g_AiPathEventMsg);
        return 1;
    }
    if ((ai->moveFlags & MOVEF_GROUND) != 0) {
        if ((ai->moveFlags & MOVEF_GROUND_TILT) == 0) {
            f->pos.y = World_GetHeight(f->pos.x, f->pos.z, g_HeightCache, NULL) - sp->groundHeight * k_mvQuarter;
        } else {
            WorldHit hit;
            f->pos.y = World_GetHeightEx(f->pos.x, f->pos.z, g_HeightCache, &hit) - sp->groundHeight * k_mvQuarter;
            Mv_FollowGround(sp, f, &hit.normal, dt);
        }
    } else if ((ai->moveFlags & MOVEF_GROUND_TILT) != 0) {
        WorldHit hit;
        World_GetHeightEx(f->pos.x, f->pos.z, g_HeightCache, &hit);
        Mv_FollowGround(sp, f, &hit.normal, dt);
    }
    return 0;
}
RE_HOOK(0x0040421D, AiMove_UpdatePath);

// 0x00404198: per-frame update of the current movement mode.
void __cdecl AiMove_Update(AiRec* ai, f32 dt)
{
    switch (ai->moveMode) {
    case AIMOVE_PATH: AiMove_UpdatePath(ai, dt); break;
    case AIMOVE_ROAM: AiMove_UpdateRoam(ai, dt); break;
    case AIMOVE_ROAM_BOX: AiMove_UpdateRoamBox(ai, dt); break;
    case AIMOVE_CHASE: AiMove_UpdateFollow(ai, dt); break;
    }
}
RE_HOOK(0x00404198, AiMove_Update);

// Branch: the def named first in the choice's list becomes spline->Next (laps restart).
static void AiMove_Branch(AiPath* spline, const AiPathChoice* choice, s32 random, s32 line)
{
    char name[64];
    char* names = (char*)spline->def + choice->names;
    if (random)
        Ai_GetRandomChoice(names, name);
    else
        Ai_GetChoice(names, 0, name);
    spline->Next = Actor_Find(name);
    if (spline->Next == NULL)
        Assert_Fail("spline->Next != NULL", k_mvFile, line);
    spline->laps = 0;
}

// 0x00405339: at the end of a path, pick the next one from the def's choices (first that
// applies; none: the same path again). Types: 1 repeat while laps <= opt1; 2 branch when
// mission flag opt1 is opt2 (0/1); 3 branch when counter opt1 (> 0) >= opt2; 4 branch to a
// random entry; 5 branch; 6 opt1 == 1 sets ai->applyFlags, returns 0 (no new path); 7 branch,
// waitTime = opt1, and a reversed def turns the roll by 180.
u8 __cdecl AiMove_PickBranch(AiRec* ai, AiPath* spline)
{
    const AiPathChoice* choice = spline->def->choices;
    for (s32 i = 0; i < PATH_CHOICES; i++, choice++) {
        switch (choice->type) {
        case PATHCHOICE_LAPS:
            if (spline->laps <= (s32)choice->opt1) {
                spline->Next = spline->def;
                return 1;
            }
            break;
        case PATHCHOICE_FLAG: {
            if (!(choice->opt1 >= k_mvZero) || choice->opt1 > k_mvMaxFlag)
                Assert_Fail("choice->opt1 >= 0 && choice->opt1 <= LAST_GAME_SYSTEM_FLAG", k_mvFile, 0x102);
            if (!Mv_IsEq(choice->opt2, k_mvZero) && !Mv_IsEq(choice->opt2, k_mvOne))
                Assert_Fail("choice->opt2 == 0 || choice->opt2 == 1", k_mvFile, 0x103);
            u32 set = AiMove_TestFlag(ai, (s32)choice->opt1);
            if (set == (u32)(s32)choice->opt2) {
                AiMove_Branch(spline, choice, 0, 0x109);
                return 1;
            }
            break;
        }
        case PATHCHOICE_COUNTER:
            if (!(choice->opt1 >= k_mvZero) || choice->opt1 > k_mvMaxCounter)
                Assert_Fail("choice->opt1 >= 0 && choice->opt1 <= MAX_GAME_COUNTERS", k_mvFile, 0x110);
            if ((s32)choice->opt1 > 0 && g_GameCounters[(s32)choice->opt1] >= (s32)choice->opt2) {
                AiMove_Branch(spline, choice, 0, 0x115);
                return 1;
            }
            break;
        case PATHCHOICE_RANDOM:
            AiMove_Branch(spline, choice, 1, 0x11e);
            return 1;
        case PATHCHOICE_ALWAYS:
            AiMove_Branch(spline, choice, 0, 0x125);
            return 1;
        case PATHCHOICE_END:
            if ((s32)choice->opt1 == 1)
                ai->applyFlags = 1;
            return 0;
        case PATHCHOICE_TURN: {
            AiMove_Branch(spline, choice, 0, 0x134);
            memcpy(&spline->waitTime, &choice->opt1, sizeof(u32));
            if (spline->Next->reversed == 1)
                spline->angles.z = spline->angles.z + k_mvHalfTurn;
            return 1;
        }
        default:
            spline->Next = spline->def;
            return 1;
        }
    }
    spline->Next = spline->def;
    return 1;
}
RE_HOOK(0x00405339, AiMove_PickBranch);

// 0x0040572e: path event condition: flag 0 is always true, 1..0x80 are mission flags,
// higher ones go to Ai_ReturnFalse.
u8 __cdecl AiMove_TestFlag(void* ai, s32 flag)
{
    if (flag < 0)
        Assert_Fail("flag >= 0", k_mvFile, 0xdf);
    if (flag == 0)
        return 1;
    if (flag <= MAX_GAME_FLAGS)
        return g_ScriptFlags[flag] != 0;
    return Ai_ReturnFalse(ai, flag);
}
RE_HOOK(0x0040572E, AiMove_TestFlag);

// 0x00406104: a path event is reached. It fires only when its game flag is set and its counter is
// high enough. Then it sets a flag, adds to a counter and acts on its type (PathEventType): a note
// (MSG 9), a new speed or variance, leave (ai->leftByPath; with leaveOutcome also applyFlags), new target
// classes, damage scale and target actor (then MSG 9 kind 4), MSG 9 kind 1 with the flag / counter
// that is still missing, pitch up or back down over some time, or a record for g_AiPathEventMsg
// (kind 7). Returns 1 only for the last: AiMove_UpdatePath then sends that message.
u8 __cdecl AiMove_PathEvents(AiRec* ai, void* node)
{
    const PathEventActor* ev = node;
    AiPath* p = &ai->move.path;
    AiPathEventMsg m;
    if (ev->needFlag != 0 && AiMove_TestFlag(ai, ev->needFlag) == 0)
        return 0;
    if (ev->needCounter != 0 && g_GameCounters[ev->needCounter] < ev->needCount)
        return 0;
    if (ev->flag != 0)
        g_ScriptFlags[ev->flag] = (u8)ev->flagTo;
    if (ev->counter != 0)
        g_GameCounters[ev->counter] = g_GameCounters[ev->counter] + ev->delta;
    switch (ev->head.BaseType) {
    case PATHEV_NOTE:
        m.kind = NOTE_USER;
        m.a0 = ev->note.a0;
        m.a1 = ev->note.a1;
        memcpy(&m.b8, ev->note.b8, sizeof(ev->note.b8));
        m.a3 = ev->note.a3;
        m.a4 = ev->note.a4;
        m.a5 = ev->note.a5;
        msg_SendToList(ai->MyID, MSG_NOTE, &m);
        break;
    case PATHEV_SPEED:
        if ((ai->moveFlags & MOVEF_NO_CHANGES) != 0)
            break;
        if (ev->change.relative != 0)
            p->targetSpeed = p->speed * ev->change.value;
        else
            p->targetSpeed = ev->change.value;
        if (!(p->targetSpeed > k_mvZero))
            p->targetSpeed = 0.1f;
        p->blendFrom = p->speed;
        p->blendDelta = p->targetSpeed - p->speed;
        if (!Mv_IsZero(p->blendDelta)) {
            p->blendT = 0.0f;
            if (!(ev->change.time > k_mvZero)) {
                p->speed = p->targetSpeed;
                p->paramRate = p->speed / p->def->length;
            } else {
                p->blendRate = k_mvOne / ev->change.time;
            }
        }
        break;
    case PATHEV_VARIANCE:
        if ((ai->moveFlags & MOVEF_NO_CHANGES) != 0)
            break;
        if (ev->change.relative != 0)
            p->maxVariance = ev->change.value * k_mvQuarter * p->maxVariance;
        else
            p->maxVariance = ev->change.value * k_mvQuarter;
        p->varianceTime = ev->change.time;
        break;
    case PATHEV_LEAVE:
        if (ev->leaveOutcome != 0)
            ai->applyFlags = 1;
        ai->leftByPath = 1;
        break;
    case PATHEV_TARGET: {
        ai->target.mode1 = (s8)ev->target.mode1;
        ai->target.mode2 = (s8)ev->target.mode2;
        Ai_SetDamageScale(ai, ev->target.damageScale);
        char* name = (char*)node + ev->target.actorName;
        if (*name == '\0' || *name == '-')
            ai->target.actorName = NULL;
        else
            ai->target.actorName = name;
        ai->target.timer = 0.0f;
        m.kind = NOTE_WEAPON;
        m.a0 = ev->target.weapon;
        m.a1 = ev->target.damageScale;
        msg_SendToList(ai->MyID, MSG_NOTE, &m);
        break;
    }
    case PATHEV_WAIT: {
        if ((ai->moveFlags & MOVEF_NO_CHANGES) != 0)
            break;
        m.kind = NOTE_PATH_WAIT;
        m.a0 = ev->wait.time;
        if (ev->wait.flag == 0 || (u32)g_ScriptFlags[ev->wait.flag] != ev->wait.flagTo) {
            m.b9 = (u8)ev->wait.flag;
            m.b10 = (u8)ev->wait.flagTo;
        } else {
            m.b9 = 0;
            m.b10 = 0;
        }
        if (ev->wait.counter == 0 || g_GameCounters[ev->wait.counter] < ev->wait.count) {
            m.b8 = (u8)ev->wait.counter;
            m.a1 = (u32)ev->wait.count;
        } else {
            m.b8 = 0;
            m.a1 = 0;
        }
        f32 a0;
        memcpy(&a0, &m.a0, sizeof(a0));
        if (!Mv_IsZero(a0) || m.b8 != 0 || m.b9 != 0)
            msg_SendToList(ai->MyID, MSG_NOTE, &m);
        break;
    }
    case PATHEV_PITCH:
        if (ev->pitch.up != 0) {
            if (!(ev->pitch.Time > k_mvZero))
                Assert_Fail("nupf->Time > 0.0f", k_mvFile, 0x2f4);
            p->pitchRate = k_mvOne / ev->pitch.Time;
            p->pitch = 0.0f;
        } else {
            if (!(ev->pitch.Time > k_mvZero))
                Assert_Fail("nupf->Time > 0.0f", k_mvFile, 0x2fa);
            p->pitchRate = k_mvMinusOne / ev->pitch.Time;
            p->pitch = 1.0f;
        }
        break;
    case PATHEV_RECORD:
        g_AiPathEventMsg.kind = NOTE_FOLLOW;
        g_AiPathEventMsg.record = (u8*)node + ev->recordOfs;
        return 1;
    }
    return 0;
}
RE_HOOK(0x00406104, AiMove_PathEvents);

// 0x0040667c: returns 1 in path mode.
u8 __cdecl AiMove_SetPathParams(AiRec* ai, u32 a, u8 b, u8 c, u8 d, u32 e)
{
    if (ai->moveMode != AIMOVE_PATH)
        return 0;
    AiPath* p = &ai->move.path;
    memcpy(&p->waitTime, &a, sizeof(u32));
    p->waitFlag = b;
    p->waitFlagValue = c;
    p->waitCounter = d;
    p->waitCount = (s32)e;
    return 1;
}
RE_HOOK(0x0040667C, AiMove_SetPathParams);

// 0x004066dc
void __cdecl AiMove_SetFlags(AiRec* ai, u16 set, u16 clear)
{
    ai->moveFlags = ai->moveFlags | set;
    ai->moveFlags = ai->moveFlags & (u16)~(u32)clear;
}
RE_HOOK(0x004066DC, AiMove_SetFlags);

// 0x0040671a
void __cdecl AiMove_ResetBlend(AiRec* ai)
{
    if (ai->moveMode == AIMOVE_PATH) {
        ai->move.path.pitchRate = 0.0f;
        ai->move.path.pitch = 1.0f;
    }
}
RE_HOOK(0x0040671A, AiMove_ResetBlend);

// 0x00406749: new path speed (`relative`: a factor of the current one), at least minSpeed,
// reached over blendTime seconds (at once when blendTime <= 0).
void __cdecl AiMove_SetSpeed(AiRec* ai, f32 speed, f32 minSpeed, f32 blendTime, u8 relative)
{
    if (ai->moveMode != AIMOVE_PATH)
        return;
    AiPath* p = &ai->move.path;
    if (relative == 1)
        p->targetSpeed = p->speed * speed;
    else
        p->targetSpeed = speed;
    if (!(p->targetSpeed >= minSpeed))
        p->targetSpeed = minSpeed;
    p->blendFrom = p->speed;
    p->blendDelta = p->targetSpeed - p->speed;
    if (Mv_IsZero(p->blendDelta))
        return;
    p->blendT = 0.0f;
    if (blendTime > k_mvZero) {
        p->blendRate = k_mvOne / blendTime;
    } else {
        p->speed = p->targetSpeed;
        p->paramRate = p->speed / p->def->length;
    }
}
RE_HOOK(0x00406749, AiMove_SetSpeed);

// 0x00406830: path speed (mode 1), follow speed (mode 4), else 0.
f32 __cdecl AiMove_GetSpeed(AiRec* ai)
{
    switch (ai->moveMode) {
    case AIMOVE_PATH: return ai->move.path.speed;
    case AIMOVE_CHASE: return *(f32*)&ai->move.raw[0x20];
    default: return 0.0f;
    }
}
RE_HOOK(0x00406830, AiMove_GetSpeed);

// 0x00406874
void __cdecl AiMove_Stop(AiRec* ai)
{
    ai->moveMode = AIMOVE_NONE;
}
RE_HOOK(0x00406874, AiMove_Stop);

// 0x00406883: sets AiPath.groundHeight (x0.25 height above the ground) and returns the old value (0 outside path mode).
f32 __cdecl AiMove_SetVar40(AiRec* ai, f32 value)
{
    f32 old = 0.0f;
    if (ai->moveMode == AIMOVE_PATH) {
        old = ai->move.path.groundHeight;
        ai->move.path.groundHeight = value;
    }
    return old;
}
RE_HOOK(0x00406883, AiMove_SetVar40);

// ---------------------------------------------------------------------------------------------
// Modes 2 and 3: roam inside a sphere or a box around an area actor. The object flies along
// its forward vector at roam.speed and turns towards roam.goal; it turns back when it leaves
// the area and, inside, picks a new random heading every wanderPeriod seconds.

static void AiMove_StartRoamMode(AiRec* ai, u8 mode, AreaActor* area, f32 speed, f32 turnRate)
{
    ai->moveMode = mode;
    AiRoam* r = &ai->move.roam;
    r->goal = Obj_GetFrame(ai->MyID)->fwd;
    r->curTurnRate = turnRate;
    r->turnRate = turnRate;
    r->speed = speed;
    r->area = area;
    r->aligned = 0;
    r->turning = 0;
    r->wanderTimer = 0.0f;
    r->wanderPeriodVar = 0.0f;
    r->wanderPeriod = 0.0f;
    r->wanderAngleVar = 0.0f;
    r->wanderAngle = 0.0f;
    r->wanderTurnRate = 0.0f;
}

static u8 AiMove_SetRoamMode(AiRec* ai, u8 mode, f32 period, f32 periodVar, f32 angle, f32 angleVar, f32 turnRate)
{
    if (ai->moveMode != mode)
        return 0;
    AiRoam* r = &ai->move.roam;
    r->wanderTimer = 0.0f;
    r->wanderPeriod = period;
    r->wanderPeriodVar = periodVar;
    r->wanderAngle = angle;
    r->wanderAngleVar = angleVar;
    r->wanderTurnRate = turnRate;
    return 1;
}

// 0x004068b7 (sphere) / 0x00406ed8 (box). Return 1.
u8 __cdecl AiMove_StartRoam(AiRec* ai, void* area, f32 speed, f32 turnRate)
{
    AiMove_StartRoamMode(ai, 2, area, speed, turnRate);
    return 1;
}
RE_HOOK(0x004068B7, AiMove_StartRoam);

u8 __cdecl AiMove_StartRoamBox(AiRec* ai, void* area, f32 speed, f32 turnRate)
{
    AiMove_StartRoamMode(ai, 3, area, speed, turnRate);
    return 1;
}
RE_HOOK(0x00406ED8, AiMove_StartRoamBox);

// 0x0040696b (sphere) / 0x00406f8c (box): random wander inside the area; 1 in that mode.
u8 __cdecl AiMove_SetRoam(AiRec* ai, f32 period, f32 periodVar, f32 angle, f32 angleVar, f32 turnRate)
{
    return AiMove_SetRoamMode(ai, 2, period, periodVar, angle, angleVar, turnRate);
}
RE_HOOK(0x0040696B, AiMove_SetRoam);

u8 __cdecl AiMove_SetRoamBox(AiRec* ai, f32 period, f32 periodVar, f32 angle, f32 angleVar, f32 turnRate)
{
    return AiMove_SetRoamMode(ai, 3, period, periodVar, angle, angleVar, turnRate);
}
RE_HOOK(0x00406F8C, AiMove_SetRoamBox);

// Inside the area: count down the wander timer and pick a new random heading.
static void AiMove_RoamWander(AiRoam* r, ObjFrame* frame, f32 dt)
{
    if (!Mv_IsZero(r->wanderPeriod)) {
        r->wanderTimer = r->wanderTimer - dt;
        if (r->turning == 0 && !(r->wanderTimer > k_mvZero)) {
            r->wanderTimer = Mv_RandomAbove(r->wanderPeriod, r->wanderPeriodVar);
            f32 a = Mv_RandomAbove(r->wanderAngle, r->wanderAngleVar);
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &frame->up, (crt_rand() & 1) == 0 ? -a : a);
            hal_QuatRotateVector(&q, &frame->fwd, &r->goal);
            r->turning = 1;
            r->curTurnRate = r->wanderTurnRate;
        }
    }
    r->aligned = 0;
}

// Outside: turn so that the forward vector points back in (mirror it about `axis` by
// rotating `angle` degrees about the axis that takes `dir` onto the forward vector).
static void AiMove_RoamReaim(AiRoam* r, ObjFrame* frame, HalVec3* dir, f32 angle)
{
    HalVec3 axis;
    HalQuat q;
    hal_VecCross(&axis, dir, &frame->fwd);
    hal_QuatFromAxisAngle(&q, &axis, k_mvHalfTurn - angle);
    hal_QuatRotateVector(&q, &frame->fwd, &r->goal);
    r->turning = 1;
    r->aligned = 0;
    r->curTurnRate = r->turnRate;
}

// First turn after leaving: the forward vector turned half way round `axis`, reversed.
static void AiMove_RoamTurnBack(AiRoam* r, ObjFrame* frame, HalVec3* axis)
{
    HalVec3 v;
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, axis, 180.0f);
    hal_QuatRotateVector(&q, &frame->fwd, &v);
    r->goal.x = -v.x;
    r->goal.y = -v.y;
    r->goal.z = -v.z;
    r->turning = 1;
    r->aligned = 0;
    r->curTurnRate = r->turnRate;
}

// Turn the frame towards the goal by at most curTurnRate per 1/30 s, then move. On the
// ground (moveFlags 4) only the heading counts and the height follows the terrain.
static void AiMove_RoamSteer(AiRec* ai, AiRoam* r, ObjBody* body, f32 dt)
{
    ObjFrame* frame = &body->frame;
    f32 maxStep = r->curTurnRate * k_mvFps * dt;
    if ((ai->moveFlags & MOVEF_GROUND) != 0) {
        r->goal.y = 0.0f;
        hal_VecNormalize(&r->goal);
    }
    if (r->turning != 0) {
        f32 angle = Math_Acos(hal_VecDot(&r->goal, &frame->fwd)) * k_mvRadToDeg;
        if (!(angle > k_mvAligned)) {
            frame->fwd = r->goal;
            r->turning = 0;
            r->aligned = 1;
        } else {
            HalVec3 axis, v;
            HalQuat q;
            hal_VecCross(&axis, &frame->fwd, &r->goal);
            if (angle > maxStep)
                angle = maxStep;
            hal_QuatFromAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &frame->fwd, &v);
            frame->fwd = v;
            hal_QuatRotateVector(&q, &frame->up, &v);
            frame->up = v;
            Frame_Orthonormalize(frame);
        }
    }
    body->vel.x = frame->fwd.x * r->speed;
    body->vel.y = frame->fwd.y * r->speed;
    body->vel.z = frame->fwd.z * r->speed;
    frame->pos.x = body->vel.x * dt + frame->pos.x;
    frame->pos.y = body->vel.y * dt + frame->pos.y;
    frame->pos.z = body->vel.z * dt + frame->pos.z;
    if ((ai->moveFlags & MOVEF_GROUND) != 0)
        frame->pos.y = World_GetHeight(frame->pos.x, frame->pos.z, g_HeightCache, NULL);
}

// 0x004069c9: mode 2, the sphere of the area actor. Leaving it (by the
// position one second ahead) turns the object back; it may only re-aim after it has lined up
// with the last goal and the turn back needed is under 112.5 degrees. Turning ends a
// quarter unit outside.
void __cdecl AiMove_UpdateRoam(AiRec* ai, f32 dt)
{
    AiRoam* r = &ai->move.roam;
    ObjBody* body = (ObjBody*)Obj_GetFrame(ai->MyID);
    ObjFrame* frame = &body->frame;
    const f32 ahead = 1.0f;
    const f32* centre = &r->area->pos.x;
    const f32 radius = r->area->radius;
    HalVec3 off, dir;
    off.x = (body->vel.x * ahead + frame->pos.x) - centre[0];
    off.y = (body->vel.y * ahead + frame->pos.y) - centre[1];
    off.z = (body->vel.z * ahead + frame->pos.z) - centre[2];
    f32 len = hal_VecLength(&off);
    if (Mv_IsZero(len))
        len = 1.0f;
    dir.x = off.x / len;
    dir.y = off.y / len;
    dir.z = off.z / len;
    f32 angle = Math_Acos(hal_VecDot(&dir, &frame->fwd)) * k_mvRadToDeg;
    len = hal_VecLength(&off);
    if (!(len >= radius)) {
        AiMove_RoamWander(r, frame, dt);
    } else if (r->turning == 0) {
        if (r->aligned == 0)
            AiMove_RoamTurnBack(r, frame, &dir);
        else if (!(angle >= k_mvReaimAngle))
            AiMove_RoamReaim(r, frame, &dir, angle);
    } else if (!(radius + k_mvQuarter > len)) {
        r->turning = 0;
        r->aligned = 0;
    }
    AiMove_RoamSteer(ai, r, body, dt);
}
RE_HOOK(0x004069C9, AiMove_UpdateRoam);

enum { BOXSIDE_X0 = 1, BOXSIDE_X1 = 2, BOXSIDE_Z0 = 4, BOXSIDE_Z1 = 8 };    // sides of the box that it is beyond

// 0x00406fea: mode 3, the box of the area actor (x and z only). Leaving a side
// turns the object back about that side's inward normal (corners: the diagonal).
void __cdecl AiMove_UpdateRoamBox(AiRec* ai, f32 dt)
{
    AiRoam* r = &ai->move.roam;
    ObjBody* body = (ObjBody*)Obj_GetFrame(ai->MyID);
    ObjFrame* frame = &body->frame;
    const f32 ahead = 1.0f;
    const f32* corner = &r->area->pos.x;
    const f32* size = &r->area->size.x;
    HalVec3 off, dir, normal;
    off.x = (body->vel.x * ahead + frame->pos.x) - corner[0];
    off.y = (body->vel.y * ahead + frame->pos.y) - corner[1];
    off.z = (body->vel.z * ahead + frame->pos.z) - corner[2];
    dir.x = frame->pos.x - (size[0] / k_mvTwo + corner[0]);
    dir.y = frame->pos.y - (size[1] / k_mvTwo + corner[1]);
    dir.z = frame->pos.z - (size[2] / k_mvTwo + corner[2]);
    hal_VecNormalize(&dir);
    u32 out = 0;
    if (!(off.x >= k_mvZero))
        out = BOXSIDE_X0;
    else if (off.x > size[0])
        out = BOXSIDE_X1;
    if (!(off.z >= k_mvZero))
        out |= BOXSIDE_Z0;
    else if (off.z > size[2])
        out |= BOXSIDE_Z1;
    if (out == 0) {
        AiMove_RoamWander(r, frame, dt);
        AiMove_RoamSteer(ai, r, body, dt);
        return;
    }
    normal.x = 0.0f;
    normal.y = 0.0f;
    normal.z = 0.0f;
    switch (out) {
    case BOXSIDE_X0: normal.x = 1.0f; normal.z = 0.0f; break;
    case BOXSIDE_X1: normal.x = -1.0f; normal.z = 0.0f; break;
    case BOXSIDE_Z0: normal.x = 0.0f; normal.z = 1.0f; break;
    case BOXSIDE_X0 | BOXSIDE_Z0: normal.z = 0.70710677f; normal.x = 0.70710677f; break;
    case BOXSIDE_X1 | BOXSIDE_Z0: normal.x = -0.70710677f; normal.z = 0.70710677f; break;
    case BOXSIDE_Z1: normal.x = 0.0f; normal.z = -1.0f; break;
    case BOXSIDE_X0 | BOXSIDE_Z1: normal.x = 0.70710677f; normal.z = -0.70710677f; break;
    case BOXSIDE_X1 | BOXSIDE_Z1: normal.z = -0.70710677f; normal.x = -0.70710677f; break;
    }
    f32 angle = Math_Acos(hal_VecDot(&dir, &frame->fwd)) * k_mvRadToDeg;
    if (r->turning == 0) {
        if (r->aligned == 0)
            AiMove_RoamTurnBack(r, frame, &normal);
        else if (!(angle >= k_mvReaimAngle))
            AiMove_RoamReaim(r, frame, &dir, angle);
    } else if (!(off.x >= k_mvBoxSlack) || !(size[0] + k_mvQuarter >= off.x) || !(off.z >= k_mvBoxSlack) ||
               !(size[2] + k_mvQuarter >= off.z)) {
        AiMove_RoamReaim(r, frame, &dir, angle);
    }
    AiMove_RoamSteer(ai, r, body, dt);
}
RE_HOOK(0x00406FEA, AiMove_UpdateRoamBox);

// ---------------------------------------------------------------------------------------------
// Mode 4: chase the player, steering round obstacles (AiChase, AiSense)

#define k_mvGridMax       RE_GLOBAL(0x005BF388, f32)  // 255.0: grid byte for a full probe range
#define k_mvThree         RE_GLOBAL(0x005BF38C, f32)  // 3.0
#define k_mvHalf          RE_GLOBAL(0x005BF390, f32)  // 0.5
#define k_mvTen           RE_GLOBAL(0x005BF374, f32)  // 10.0
#define k_mvTenth         RE_GLOBAL(0x005BF378, f32)  // 0.1
#define k_mvFive          RE_GLOBAL(0x005BF37C, f32)  // 5.0
#define k_mvSlowTime      RE_GLOBAL(0x005BF380, f32)  // 1.8
#define k_mvDodgeSpeed    RE_GLOBAL(0x005BF384, f32)  // 0.4
#define k_mvNear          RE_GLOBAL(0x005BF394, f32)  // 18.0
#define k_mvCloseDiv      RE_GLOBAL(0x005BF398, f32)  // 0.075
#define k_mvLevelEps      RE_GLOBAL(0x005BF39C, f32)  // 1e-6
#define k_mvRamDamage     RE_GLOBAL(0x005BF3A0, f32)  // 66.666664
#define k_mvYawFar        RE_GLOBAL(0x005BF3A4, f32)  // -2/3
#define k_mvYawFarR       RE_GLOBAL(0x005BF3A8, f32)  // 2/3
#define k_mvYawNear       RE_GLOBAL(0x005BF3AC, f32)  // -1/3
#define k_mvYawNearR      RE_GLOBAL(0x005BF3B0, f32)  // 1/3
#define k_mvHalfPi        RE_GLOBAL(0x005BF3B4, f32)  // 1.5707964

RE_FUNC(0x004D9D30, ObjBody*, __cdecl, Player_GetFrame, (s32 player));    // &g_Players[p] + 8
RE_FUNC(0x004D9D43, ObjBody*, __cdecl, Player_GetFrame2, (s32 player));   // the same

static inline u8 Mv_Ftol8(f32 x)
{
    return (u8)(s32)x;
}

// Grid byte average of two cells: (a + b) / 2.
static inline u8 Mv_GridAvg(u8 a, u8 b)
{
    return Mv_Ftol8((f32)((s32)a + (s32)b) / k_mvTwo);
}

// Free distances around a probe that hit something at `dist`, from the hit normal in the
// object's space: up/down (pitch + / - column) from asin(n.z), left/right (yaw - / + row) from
// asin(n.x). Corners scale one by the other: min(a / dist * b, range).
typedef struct MvFree {
    f32 up, down, left, right, range, toByte;
} MvFree;

static void Mv_FreeAround(MvFree* fr, HalVec3* n, f32 dist, AiSense* s)
{
    fr->range = s->range;
    fr->toByte = k_mvGridMax / fr->range;
    f32 k = Math_Asin(n->z) / k_mvHalfPi;
    fr->up = (k_mvOne - k) * dist + dist;
    if (!(fr->up >= k_mvZero))
        fr->up = 0.0f;
    if (fr->up > fr->range)
        fr->up = fr->range;
    fr->down = dist - (k_mvOne - k) * dist;
    if (!(fr->down >= k_mvZero))
        fr->down = 0.0f;
    if (fr->down > fr->range)
        fr->down = fr->range;
    k = Math_Asin(n->x) / k_mvHalfPi;
    fr->left = (fr->range - dist) * k + dist;
    fr->right = dist - (fr->range - dist) * k;
}

static inline u8 Mv_FreeByte(const MvFree* fr, f32 v)
{
    return Mv_Ftol8(v * fr->toByte);
}

static inline u8 Mv_FreeCorner(const MvFree* fr, f32 a, f32 dist, f32 b)
{
    f32 c = a / dist * b;
    if (c > fr->range)
        c = fr->range;
    return Mv_Ftol8(c * fr->toByte);
}

// 0x00409a08: a level probe (0 ahead, 1 at -2/3, 2 at +2/3 of the yaw spread) hit something:
// fill the cells around it from the hit normal (object space); cells between two probes take
// the average of both when the other one is known.
void __cdecl AiMove_SenseHit(s32 probe, HalVec3* n, f32 dist, AiSense* s)
{
    MvFree fr;
    Mv_FreeAround(&fr, n, dist, s);
    switch (probe) {
    case 0:
        s->grid[3][0] = Mv_FreeByte(&fr, fr.up);
        s->grid[3][2] = Mv_FreeByte(&fr, fr.down);
        s->grid[2][1] = s->grid[1][1] == 0xff ? Mv_FreeByte(&fr, fr.left) : Mv_GridAvg(s->grid[1][1], s->grid[3][1]);
        s->grid[4][1] = s->grid[5][1] == 0xff ? Mv_FreeByte(&fr, fr.right) : Mv_GridAvg(s->grid[5][1], s->grid[3][1]);
        s->grid[2][0] = Mv_FreeCorner(&fr, fr.left, dist, fr.up);
        s->grid[4][0] = Mv_FreeCorner(&fr, fr.right, dist, fr.up);
        s->grid[2][2] = Mv_FreeCorner(&fr, fr.left, dist, fr.down);
        s->grid[4][2] = Mv_FreeCorner(&fr, fr.right, dist, fr.down);
        break;
    case 1:
        s->grid[1][0] = Mv_FreeByte(&fr, fr.up);
        s->grid[1][2] = Mv_FreeByte(&fr, fr.down);
        s->grid[2][1] = s->grid[3][1] == 0xff ? Mv_FreeByte(&fr, fr.right) : Mv_GridAvg(s->grid[3][1], s->grid[1][1]);
        s->grid[0][1] = Mv_FreeByte(&fr, fr.left);
        s->grid[2][0] = s->grid[2][0] == 0xff ? Mv_FreeCorner(&fr, fr.right, dist, fr.up)
                                              : Mv_GridAvg(s->grid[1][0], s->grid[3][0]);
        s->grid[2][2] = s->grid[2][2] == 0xff ? Mv_FreeCorner(&fr, fr.right, dist, fr.down)
                                              : Mv_GridAvg(s->grid[1][2], s->grid[3][2]);
        s->grid[0][0] = Mv_FreeCorner(&fr, fr.left, dist, fr.up);
        s->grid[0][2] = Mv_FreeCorner(&fr, fr.left, dist, fr.down);
        break;
    case 2:
        s->grid[5][0] = Mv_FreeByte(&fr, fr.up);
        s->grid[5][2] = Mv_FreeByte(&fr, fr.down);
        s->grid[4][1] = s->grid[3][1] == 0xff ? Mv_FreeByte(&fr, fr.left) : Mv_GridAvg(s->grid[3][1], s->grid[5][1]);
        s->grid[6][1] = Mv_FreeByte(&fr, fr.right);
        s->grid[4][0] = s->grid[4][0] == 0xff ? Mv_FreeCorner(&fr, fr.left, dist, fr.up)
                                              : Mv_GridAvg(s->grid[5][0], s->grid[3][0]);
        s->grid[4][2] = s->grid[4][2] == 0xff ? Mv_FreeCorner(&fr, fr.left, dist, fr.down)
                                              : Mv_GridAvg(s->grid[5][2], s->grid[3][2]);
        s->grid[6][0] = Mv_FreeCorner(&fr, fr.right, dist, fr.up);
        s->grid[6][2] = Mv_FreeCorner(&fr, fr.right, dist, fr.down);
        break;
    }
}
RE_HOOK(0x00409A08, AiMove_SenseHit);

// 0x00409ff0: the same for a probe pitched down (the level one was clear): fills the level
// column around it ("down" is computed and not used).
void __cdecl AiMove_SenseHitLow(s32 probe, HalVec3* n, f32 dist, AiSense* s)
{
    MvFree fr;
    Mv_FreeAround(&fr, n, dist, s);
    switch (probe) {
    case 0:
        s->grid[3][1] = Mv_FreeByte(&fr, fr.up);
        s->grid[2][2] = Mv_FreeByte(&fr, fr.left);
        s->grid[4][2] = Mv_FreeByte(&fr, fr.right);
        s->grid[2][1] = Mv_FreeCorner(&fr, fr.left, dist, fr.up);
        s->grid[4][1] = Mv_FreeCorner(&fr, fr.right, dist, fr.up);
        break;
    case 1:
        s->grid[1][1] = Mv_FreeByte(&fr, fr.up);
        if (s->grid[3][1] == 0xff) {
            s->grid[2][2] = Mv_FreeByte(&fr, fr.right);
            s->grid[2][1] = Mv_FreeCorner(&fr, fr.right, dist, fr.up);
        } else {
            s->grid[2][1] = Mv_GridAvg(s->grid[3][1], s->grid[1][1]);
            s->grid[2][2] = Mv_GridAvg(s->grid[3][2], s->grid[1][2]);
        }
        s->grid[0][2] = Mv_FreeByte(&fr, fr.left);
        s->grid[0][1] = Mv_FreeCorner(&fr, fr.left, dist, fr.up);
        break;
    case 2:
        s->grid[5][1] = Mv_FreeByte(&fr, fr.up);
        if (s->grid[3][1] == 0xff) {
            s->grid[4][2] = Mv_FreeByte(&fr, fr.left);
            s->grid[4][1] = Mv_FreeCorner(&fr, fr.left, dist, fr.up);
        } else {
            s->grid[4][1] = Mv_GridAvg(s->grid[3][1], s->grid[5][1]);
            s->grid[4][2] = Mv_GridAvg(s->grid[3][2], s->grid[5][2]);
        }
        s->grid[6][2] = Mv_FreeByte(&fr, fr.right);
        s->grid[6][1] = Mv_FreeCorner(&fr, fr.right, dist, fr.up);
        break;
    }
}
RE_HOOK(0x00409FF0, AiMove_SenseHitLow);

// One terrain probe (AiMove_AvoidTerrain flags 1) along dir: grid byte of the free distance.
// The original pushes the flags byte in a register whose upper bytes are left over; only bit 0
// is set.
static u8 Mv_TerrainProbe(AiRec* ai, ObjBody* b, HalVec3* dir, u16* outId, f32* dist, HalVec3* n, u8* hits)
{
    AiSense* s = &ai->move.chase.sense;
    f32 d = AiMove_AvoidTerrain(&b->frame.pos.x, &dir->x, ai->MyID, outId, s->range, 0.0f, dist, &n->x, AIPROBE_GROUND, hits);
    return Mv_Ftol8(d * (k_mvGridMax / s->range));
}

// One object probe (flags 2) along dir over the free distance of grid cell *cell: a hit
// shortens the cell. Returns the hit flags.
static u8 Mv_ObjectProbe(AiRec* ai, ObjBody* b, HalVec3* dir, u16* outId, u8* cell)
{
    AiSense* s = &ai->move.chase.sense;
    u8 hits;
    f32 d = AiMove_AvoidTerrain(&b->frame.pos.x, &dir->x, ai->MyID, outId, (f32)*cell * (s->range / k_mvGridMax),
                                0.0f, NULL, NULL, AIPROBE_OBJECTS, &hits);
    if ((hits & AIPROBE_OBJECTS) != 0)
        *cell = Mv_Ftol8(k_mvGridMax / s->range * d);
    return hits;
}

// 0x00408f2a (was AiMove_Fly): fill the sense grid. Unless moveFlags 0x40: terrain probes
// ahead and at -+2/3 yaw; a hit fills the cells round it (AiMove_SenseHit), a clear one is
// probed again pitched down (AiMove_SenseHitLow on a hit). Unless moveFlags 0x80: object probes
// ahead (its hit is chase.blockerId), pitched up and down and at -+1/3 yaw shorten their cells.
// dt is not used.
void __cdecl AiMove_Sense(AiRec* ai, f32 dt)
{
    (void)dt;
    AiChase* c = &ai->move.chase;
    AiSense* s = &c->sense;
    ObjBody b;
    HalMatrix m, inv;
    HalVec3 dir, side;
    HalVec3 normals[3];
    f32 dists[3];
    u8 hits[3];
    u16 hitId;
    HalQuat qLeft, qRight, qDown, q;
    u8 haveSide = 0;

    b = *(ObjBody*)Obj_GetFrame(ai->MyID);    // rep movs, 12 dwords
    Frame_ToMatrix(&m, &b.frame, 1.0f);
    hal_MtxInverse(&inv, &m);
    memset(s->grid, 0xff, sizeof(s->grid));

    if ((ai->moveFlags & MOVEF_BLIND_GROUND) == 0) {
        s->grid[3][1] = Mv_TerrainProbe(ai, &b, &b.frame.fwd, &hitId, &dists[0], &normals[0], &hits[0]);
        hal_QuatFromUnitAxisAngle(&qLeft, &b.frame.up, k_mvYawFar * s->yawSpread);
        hal_QuatRotateVector(&qLeft, &b.frame.fwd, &dir);
        s->grid[1][1] = Mv_TerrainProbe(ai, &b, &dir, &hitId, &dists[1], &normals[1], &hits[1]);
        hal_QuatFromUnitAxisAngle(&qRight, &b.frame.up, k_mvYawFarR * s->yawSpread);
        hal_QuatRotateVector(&qRight, &b.frame.fwd, &dir);
        s->grid[5][1] = Mv_TerrainProbe(ai, &b, &dir, &hitId, &dists[2], &normals[2], &hits[2]);

        for (s32 i = 0; i < 3; i++) {
            if ((hits[i] & AIPROBE_GROUND) != 0) {
                hal_MtxRotateVector(&inv, &normals[i], &normals[i]);
                AiMove_SenseHit(i, &normals[i], dists[i], s);
                continue;
            }
            if (!haveSide) {
                haveSide = 1;
                hal_VecCross(&side, &b.frame.up, &b.frame.fwd);
                hal_QuatFromUnitAxisAngle(&qDown, &side, -s->pitchSpread);
            }
            if (i == 0) {
                hal_QuatRotateVector(&qDown, &b.frame.fwd, &dir);
                s->grid[3][2] = Mv_TerrainProbe(ai, &b, &dir, &hitId, &dists[0], &normals[0], &hits[0]);
            } else if (i == 1) {
                hal_QuatMul(&qLeft, &qDown, &q);
                hal_QuatRotateVector(&q, &b.frame.fwd, &dir);
                s->grid[1][2] = Mv_TerrainProbe(ai, &b, &dir, &hitId, &dists[1], &normals[1], &hits[1]);
            } else {
                hal_QuatMul(&qRight, &qDown, &q);
                hal_QuatRotateVector(&q, &b.frame.fwd, &dir);
                s->grid[5][2] = Mv_TerrainProbe(ai, &b, &dir, &hitId, &dists[2], &normals[2], &hits[2]);
            }
            if ((hits[i] & AIPROBE_GROUND) != 0) {
                hal_MtxRotateVector(&inv, &normals[i], &normals[i]);
                AiMove_SenseHitLow(i, &normals[i], dists[i], s);
            }
        }
    }

    if ((ai->moveFlags & MOVEF_BLIND_OBJECTS) == 0) {
        if (!haveSide)
            hal_VecCross(&side, &b.frame.up, &b.frame.fwd);
        if ((Mv_ObjectProbe(ai, &b, &b.frame.fwd, &hitId, &s->grid[3][1]) & AIPROBE_OBJECTS) != 0)
            c->blockerId = hitId;
        else
            c->blockerId = NODE_NIL;
        hal_QuatFromUnitAxisAngle(&q, &side, s->pitchSpread);
        hal_QuatRotateVector(&q, &b.frame.fwd, &dir);
        Mv_ObjectProbe(ai, &b, &dir, &hitId, &s->grid[3][0]);
        hal_QuatFromUnitAxisAngle(&q, &side, -s->pitchSpread);
        hal_QuatRotateVector(&q, &b.frame.fwd, &dir);
        Mv_ObjectProbe(ai, &b, &dir, &hitId, &s->grid[3][2]);
        hal_QuatFromUnitAxisAngle(&q, &b.frame.up, k_mvYawNear * s->yawSpread);
        hal_QuatRotateVector(&q, &b.frame.fwd, &dir);
        Mv_ObjectProbe(ai, &b, &dir, &hitId, &s->grid[2][1]);
        hal_QuatFromUnitAxisAngle(&q, &b.frame.up, k_mvYawNearR * s->yawSpread);
        hal_QuatRotateVector(&q, &b.frame.fwd, &dir);
        Mv_ObjectProbe(ai, &b, &dir, &hitId, &s->grid[4][1]);
    }
}
RE_HOOK(0x00408F2A, AiMove_Sense);

// x > best, a tie decided by a coin (rand & 1).
static inline int Mv_Better(f32 x, f32 best)
{
    return x > best || (Mv_IsEq(x, best) && (crt_rand() & 1) != 0);
}

// 0x0040a37c (was AiMove_Attack): only when the cell ahead is known and closer than minClear:
// choose a way round. Per pitch column, rows are searched outward from the centre on both sides
// for the first one clear of minClear and for the freest one. Preference: a first clear row in
// the level, then the up column; else the freest rows there; only if those are not clear either,
// the down column. Returns the direction code: 8 straight on, 0..7 the eight neighbours (0 up,
// 1 up right, 2 right, 3 down right, 4 down, 5 down left, 6 left, 7 up left; "up" is the
// pitch + column, "right" the yaw + rows). outPitch/outYaw: degrees. dt is not used.
s32 __cdecl AiMove_PickDirection(AiRec* ai, f32 dt, f32* outPitch, f32* outYaw)
{
    (void)dt;
    AiSense* s = &ai->move.chase.sense;
    s32 row = 0;
    s32 pitchSign = 0;
    f32 pitch = 0.0f;
    f32 yaw = 0.0f;
    s32 code = 8;

    f32 ahead;
    if (s->grid[3][1] != 0xff && !((ahead = (f32)s->grid[3][1] / k_mvGridMax * s->range) >= s->minClear)) {
        s32 firstL[3], firstR[3], bestL[3], bestR[3];
        f32 firstLV[3], firstRV[3], bestLV[3], bestRV[3];
        for (s32 j = 0; j < 3; j++) {
            bestR[j] = 3;
            bestL[j] = 3;
            firstR[j] = -1;
            firstL[j] = -1;
        }
        firstRV[1] = firstLV[1] = bestRV[1] = bestLV[1] = ahead;
        firstRV[0] = firstLV[0] = bestRV[0] = bestLV[0] = (f32)s->grid[3][0] / k_mvGridMax * s->range;
        firstRV[2] = firstLV[2] = bestRV[2] = bestLV[2] = (f32)s->grid[3][2] / k_mvGridMax * s->range;
        for (s32 r = 2; r >= 0; r--) {
            for (s32 j = 0; j < 3; j++) {
                f32 v = (f32)s->grid[r][j] / k_mvGridMax * s->range;
                if (v > s->minClear && firstL[j] == -1) {
                    firstL[j] = r;
                    firstLV[j] = v;
                }
                if (v > bestLV[j]) {
                    bestLV[j] = v;
                    bestL[j] = r;
                }
                v = (f32)s->grid[6 - r][j] / k_mvGridMax * s->range;
                if (v > s->minClear && firstR[j] == -1) {
                    firstR[j] = 6 - r;
                    firstRV[j] = v;
                }
                if (v > bestRV[j]) {
                    bestRV[j] = v;
                    bestR[j] = 6 - r;
                }
            }
        }

        f32 best = -1.0f;
        if (firstL[1] != -1 || firstR[1] != -1 || firstL[0] != -1 || firstR[0] != -1) {
            if (firstL[1] != -1 && firstLV[1] > best) {
                row = firstL[1];
                best = firstLV[1];
                pitchSign = 0;
            }
            if (firstR[1] != -1 && Mv_Better(firstRV[1], best)) {
                row = firstR[1];
                best = firstRV[1];
                pitchSign = 0;
            }
            if (firstL[0] != -1 && Mv_Better(firstLV[0], best)) {
                row = firstL[0];
                best = firstLV[0];
                pitchSign = 1;
            }
            if (firstR[0] != -1 && Mv_Better(firstRV[0], best)) {
                row = firstR[0];
                best = firstRV[0];
                pitchSign = 1;
            }
        } else {
            if (bestLV[1] > best) {
                row = bestL[1];
                best = bestLV[1];
                pitchSign = 0;
            }
            if (Mv_Better(bestRV[1], best)) {
                row = bestR[1];
                best = bestRV[1];
                pitchSign = 0;
            }
            if (Mv_Better(bestLV[0], best)) {
                row = bestL[0];
                best = bestLV[0];
                pitchSign = 1;
            }
            if (Mv_Better(bestRV[0], best)) {
                row = bestR[0];
                best = bestRV[0];
                pitchSign = 1;
            }
            if (!(best >= s->minClear)) {
                if (firstL[2] != -1 && firstLV[2] > best) {
                    row = firstL[2];
                    best = firstLV[2];
                    pitchSign = -1;
                }
                if (firstR[2] != -1 && Mv_Better(firstRV[2], best)) {
                    row = firstR[2];
                    best = firstRV[2];
                    pitchSign = -1;
                }
                if (!(best >= s->minClear)) {
                    if (Mv_Better(bestLV[2], best)) {
                        row = bestL[2];
                        best = bestLV[2];
                        pitchSign = -1;
                    }
                    if (Mv_Better(bestRV[2], best)) {
                        row = bestR[2];
                        best = bestRV[2];
                        pitchSign = -1;
                    }
                }
            }
        }

        yaw = s->yawSpread / k_mvThree * (f32)(row - 3);
        pitch = (f32)pitchSign * s->pitchSpread;
        if (Mv_IsZero(pitch)) {
            if (Mv_IsZero(yaw))
                code = 8;
            else if (!(yaw >= k_mvZero))
                code = 6;
            else
                code = 2;
        } else if (pitch > k_mvZero) {
            if (Mv_IsZero(yaw))
                code = 0;
            else if (!(yaw >= k_mvZero))
                code = 7;
            else
                code = 1;
        } else {
            if (Mv_IsZero(yaw))
                code = 4;
            else if (!(yaw >= k_mvZero))
                code = 5;
            else
                code = 3;
        }
    }
    *outPitch = pitch;
    *outYaw = yaw;
    return code;
}
RE_HOOK(0x0040A37C, AiMove_PickDirection);

// 0x00407690 : start mode 4. `areaName` names an area actor (a box or a
// sphere) the AI must stay
// in; none: its current position (no area). Speeds are per second; maxTurn is clamped to
// 10..180 degrees per second; skillLevel 0..9 sets skill = 1 - level / 10. Returns 1.
u8 __cdecl AiMove_StartFollow(AiRec* ai, char* areaName, f32 cruiseSpeed, f32 maxTurn, s32 skillLevel)
{
    AiChase* c = &ai->move.chase;
    AiSense* s = &c->sense;
    ai->moveMode = AIMOVE_CHASE;
    AreaActor* area = NULL;
    if (*areaName != '\0')
        area = Actor_Find(areaName);
    if (area != NULL && area->shape == L3D_CAT_TYPE_BOX) {
        c->areaType = CHASEAREA_BOX;
        c->areaPos = area->pos;
        c->areaSize = area->size;
        c->areaCentre.x = area->size.x / k_mvTwo + area->pos.x;
        c->areaCentre.y = area->size.y / k_mvTwo + area->pos.y;
        c->areaCentre.z = area->size.z / k_mvTwo + area->pos.z;
    } else if (area != NULL && area->shape == L3D_CAT_TYPE_SPHERE) {
        c->areaType = CHASEAREA_SPHERE;
        c->areaPos = area->pos;
        c->areaSize.x = area->radius;
        c->areaCentre.x = c->areaPos.x;
        c->areaCentre.y = c->areaPos.y - c->areaSize.x / k_mvTwo;
        c->areaCentre.z = c->areaPos.z;
    } else {
        c->areaCentre = Obj_GetFrame(ai->MyID)->pos;
        c->areaPos = c->areaCentre;
        c->areaType = CHASEAREA_NONE;
    }
    c->idleTarget.frame.pos = c->areaCentre;
    c->idleTarget.frame.fwd.x = 0.0f;
    c->idleTarget.frame.fwd.y = 0.0f;
    c->idleTarget.frame.fwd.z = 1.0f;
    c->idleTarget.frame.up.x = 0.0f;
    c->idleTarget.frame.up.y = 1.0f;
    c->idleTarget.frame.up.z = 0.0f;
    c->idleTarget.vel.x = 0.0f;
    c->idleTarget.vel.y = 0.0f;
    c->idleTarget.vel.z = 0.0f;
    c->escaping = 0;
    c->cruiseSpeed = cruiseSpeed;
    c->speed = cruiseSpeed;
    c->speedGoal = cruiseSpeed;
    c->escapeSpeed = 0.0f;
    c->chaseSpeed = 0.0f;
    if (!(maxTurn >= k_mvTen))
        maxTurn = 10.0f;
    if (maxTurn > k_mvHalfTurn)
        maxTurn = 180.0f;
    c->maxTurn = maxTurn;
    c->turnRate = maxTurn;
    c->skill = k_mvOne - (f32)skillLevel / k_mvTen;
    if (!(c->skill >= k_mvTenth))
        c->skill = 0.1f;
    c->behindTurn = (f32)skillLevel / k_mvTen + k_mvOne;
    c->straightTime = 0.0f;
    c->lastGoalDist = 10000000.0f;
    c->targetDist = 10000000.0f;
    c->returning = 0;
    s->yawSpread = 11.25f;
    s->pitchSpread = 22.5f;
    s->range = c->skill * k_mvFive;
    if (!(s->range >= k_mvSlowTime))
        s->range = 1.0f;   // 1.0, below the 1.8 it is compared with
    s->minClear = c->skill * k_mvTwo;
    if (!(s->minClear >= k_mvOne))
        s->minClear = 0.4f;
    c->closeTimer = 0.0f;
    memset(s->grid, 0xff, sizeof(s->grid));
    return 1;
}
RE_HOOK(0x00407690, AiMove_StartFollow);

// Start a dodge towards direction (pitch, yaw) from the frame: a point speed * k * skill ahead.
static void Mv_ChaseDodge(AiChase* c, ObjBody* f, s8 dir, f32 pitch, f32 yaw, f32 k)
{
    HalVec3 side, v;
    HalQuat qp, qy, q;
    c->escaping = 1;
    c->lastDir = dir;
    c->escapeDir = dir;
    c->sameDirCount = 1;
    c->newDirCount = 0;
    c->escapeClear = (f32)c->sense.grid[3][1] * (c->sense.range / k_mvGridMax);
    if (!(c->escapeClear >= c->sense.minClear))
        c->escapeSpeed = c->speed / k_mvThree;
    c->escapeTimer = 0.2f;
    c->escapeTime = 0.0f;
    c->escapePitch = pitch;
    c->escapeYaw = yaw;
    hal_VecCross(&side, &f->frame.up, &f->frame.fwd);
    hal_QuatFromUnitAxisAngle(&qp, &side, pitch);
    hal_QuatFromUnitAxisAngle(&qy, &f->frame.up, yaw);
    hal_QuatMul(&qy, &qp, &q);
    hal_QuatRotateVector(&q, &f->frame.fwd, &v);
    c->escapePoint.x = v.x * c->speed * k * c->skill + f->frame.pos.x;
    c->escapePoint.y = v.y * c->speed * k * c->skill + f->frame.pos.y;
    c->escapePoint.z = v.z * c->speed * k * c->skill + f->frame.pos.z;
    c->goal = c->escapePoint;
    c->escapeHold = c->sense.range / c->speed;
}

// The area: outside it (box: any axis outside [pos, pos + size]; sphere: radius), fly back to
// its centre until 4 units inside (half size, at least 0.5).
static void Mv_ChaseArea(AiChase* c, ObjBody* f)
{
    if (c->areaType == CHASEAREA_BOX) {
        if (c->returning == 1) {
            f32 hx = c->areaSize.x / k_mvTwo - k_mvSpeedDiv;
            if (!(hx > k_mvZero))
                hx = 0.5f;
            f32 hy = c->areaSize.y / k_mvTwo - k_mvSpeedDiv;
            if (!(hy > k_mvZero))
                hy = 0.5f;
            f32 hz = c->areaSize.z / k_mvTwo - k_mvSpeedDiv;
            if (!(hz > k_mvZero))
                hz = 0.5f;
            if (c->areaCentre.x - hx < f->frame.pos.x && c->areaCentre.x + hx > f->frame.pos.x &&
                c->areaCentre.y - hy < f->frame.pos.y && c->areaCentre.y + hy > f->frame.pos.y &&
                c->areaCentre.z - hz < f->frame.pos.z && c->areaCentre.z + hz > f->frame.pos.z)
                c->returning = 0;
            else
                c->goal = c->areaCentre;
        } else if (!(f->frame.pos.x >= c->areaPos.x) || !(c->areaPos.x + c->areaSize.x >= f->frame.pos.x) ||
                   !(f->frame.pos.y >= c->areaPos.y) || !(c->areaPos.y + c->areaSize.y >= f->frame.pos.y) ||
                   !(f->frame.pos.z >= c->areaPos.z) || !(c->areaPos.z + c->areaSize.z >= f->frame.pos.z)) {
            c->returning = 1;
            c->goal = c->areaCentre;
        }
    } else if (c->areaType == CHASEAREA_SPHERE) {
        HalVec3 d;
        d.x = f->frame.pos.x - c->areaPos.x;
        d.y = f->frame.pos.y - c->areaPos.y;
        d.z = f->frame.pos.z - c->areaPos.z;
        f32 dist = hal_VecLength(&d);
        if (c->returning == 1) {
            f32 r = c->areaSize.x - k_mvSpeedDiv;
            if (!(r > k_mvZero))
                r = 0.5f;
            if (dist >= r)
                c->goal = c->areaCentre;
            else
                c->returning = 0;
        } else if (dist >= c->areaSize.x) {
            c->returning = 1;
            c->goal = c->areaCentre;
        }
    }
}


// The chase speed wanted near the target (haveTarget, target ahead): within `near` of it its
// speed, at most cruise + 1; beyond 18 units cruise + 1. Without a viewport-0 camera in mode 4
// or more (or flag 0x10), approaching closes in harder on a timer (closeTimer, 2 + skill s).
static void Mv_ChaseSpeedNear(AiChase* c, ObjBody* target)
{
    f32 near = c->sense.range + k_mvTenth;
    Camera* cam = Viewport_Camera(0);
    u8 watched = (cam->slot >= 4 || (cam->flags & CAMF_NO_SNAP) != 0) ? 1 : 0;
    if (watched) {
        if (!(near >= k_mvThree))
            near = 3.0f;
        if (c->targetDist > near) {
            if (c->targetDist >= k_mvNear)
                c->chaseSpeed = c->cruiseSpeed + k_mvOne;
            else
                c->chaseSpeed = 0.0f;
        } else {
            c->chaseSpeed = hal_VecLength(&target->vel);
            if (!(c->cruiseSpeed + k_mvOne >= c->chaseSpeed))
                c->chaseSpeed = c->cruiseSpeed + k_mvOne;
        }
        return;
    }
    f32 lim = c->closeTimer > k_mvZero ? k_mvSpeedDiv + c->skill : 3.0f;
    if (!(near >= lim))
        near = lim;
    if (c->targetDist > near) {
        if (c->targetDist >= k_mvNear)
            c->chaseSpeed = c->cruiseSpeed + k_mvOne;
        else if (Mv_IsZero(c->closeTimer))
            c->chaseSpeed = 0.0f;
        else
            c->closeTimer = 0.0f;
    } else {
        c->chaseSpeed = hal_VecLength(&target->vel);
        if (c->closeTimer > k_mvZero)
            c->chaseSpeed = c->chaseSpeed - c->chaseSpeed / k_mvCloseDiv;
        else
            c->closeTimer = k_mvTwo + c->skill;
        if (!(c->cruiseSpeed + k_mvOne >= c->chaseSpeed))
            c->chaseSpeed = c->cruiseSpeed + k_mvOne;
    }
}

// Blend speed towards speedGoal over speedTime (accelerating takes skill s, slowing down
// slowTime * skill / 2).
static void Mv_ChaseSpeedGoal(AiChase* c, f32 goal, f32 slowTime)
{
    c->speedGoal = goal;
    if (!(goal >= k_mvOne))
        c->speedGoal = 1.0f;
    if (c->speedGoal > c->speed)
        c->speedTime = k_mvTwo * c->skill / k_mvTwo;
    else
        c->speedTime = slowTime * c->skill / k_mvTwo;
    c->speedRate = (c->speedGoal - c->speed) / c->speedTime;
}

static void Mv_ChaseSpeed(AiChase* c, f32 dt)
{
    if (!Mv_IsEq(c->speed, c->speedGoal)) {
        c->speedTime = c->speedTime - dt;
        if (c->speedTime > k_mvZero)
            c->speed = c->speedRate * dt + c->speed;
        else
            c->speed = c->speedGoal;
        return;
    }
    f32 want;
    if (Mv_IsZero(c->chaseSpeed) && Mv_IsZero(c->escapeSpeed))
        want = 0.0f;
    else if (Mv_IsZero(c->chaseSpeed) && !Mv_IsZero(c->escapeSpeed))
        want = c->escapeSpeed;
    else if (!Mv_IsZero(c->chaseSpeed) && Mv_IsZero(c->escapeSpeed))
        want = c->chaseSpeed;
    else
        want = c->escapeSpeed > c->chaseSpeed ? c->escapeSpeed : c->chaseSpeed;
    if (!Mv_IsZero(want))
        Mv_ChaseSpeedGoal(c, want, k_mvOne);
    else if (!Mv_IsEq(c->speedGoal, c->cruiseSpeed))
        Mv_ChaseSpeedGoal(c, c->cruiseSpeed, k_mvSlowTime);
    else
        c->speed = c->speedGoal;
}

// Rotate the frame's forward and up vectors by q.
static void Mv_ChaseRotate(HalQuat* q, ObjBody* f, u8 fwdToo)
{
    HalVec3 v;
    if (fwdToo) {
        hal_QuatRotateVector(q, &f->frame.fwd, &v);
        f->frame.fwd = v;
    }
    hal_QuatRotateVector(q, &f->frame.up, &v);
    f->frame.up = v;
}

// MSG 9 kind 6 to itself: crashed (into the ground or the object ahead).
static void Mv_ChaseCrash(AiRec* ai)
{
    AiPathEventMsg m;
    m.a0 = 0xffffffff;
    m.kind = NOTE_RELAY_HIT;
    msg_SendToList(ai->MyID, MSG_NOTE, &m);
}

// 0x00407aa4: mode 4. Chase the player (the idle target when the player object has flag 0x10),
// dodging what the sense grid shows ahead (AiMove_PickDirection), staying above the ground and
// inside the area, matching the target's speed when close, turning at turnRate (behind the
// target: * behindTurn) and levelling the wings. Under the ground: MSG 9 kind 6 to itself;
// flying into the object ahead (blockerId, grid cell 0) also hurts that object
// (66.67 * (3 - its model's +0x48 value)).
void __cdecl AiMove_UpdateFollow(AiRec* ai, f32 dt)
{
    AiChase* c = &ai->move.chase;
    AiSense* s = &c->sense;
    ObjBody* f = (ObjBody*)Obj_GetFrame(ai->MyID);
    ObjBody* target;
    u8 haveTarget;
    f32 pitch, yaw;

    if ((Obj_Get(Player_GetObjId(0))->flags & OBJF_AI_IGNORE) == 0) {
        c->targetPos = Player_GetFrame(0)->frame.pos;
        target = Player_GetFrame2(0);
        haveTarget = 1;
    } else {
        target = &c->idleTarget;
        c->targetPos = c->idleTarget.frame.pos;
        haveTarget = 0;
    }

    AiMove_Sense(ai, dt);
    s32 dir = AiMove_PickDirection(ai, dt, &pitch, &yaw);
    f32 k = k_mvDodgeSpeed * c->skill;
    c->turnRate = c->maxTurn;
    if (dir >= 0 && dir <= 7) {
        u8 dodge = 0;
        if (c->escaping == 0) {
            dodge = 1;
        } else {
            c->escapeTime = c->escapeTime + dt;
            f32 clear = (f32)s->grid[3][1] * (s->range / k_mvGridMax);
            if (dir == c->escapeDir) {
                c->sameDirCount++;
                c->escapeTimer = c->escapeTimer - dt;
                if (c->escapeTimer > k_mvZero) {
                    c->newDirCount = 0;
                    c->lastDir = c->escapeDir;
                } else {
                    c->escapeTimer = 0.2f;
                    if (clear > c->escapeClear) {
                        k = k_mvDodgeSpeed * c->skill;
                    } else {
                        k = k_mvOne * c->skill;
                        c->turnRate = 100.0f;
                    }
                    dodge = 1;
                }
            } else if (dir == c->lastDir) {
                c->newDirCount++;
                if (c->newDirCount >= 20 || !(clear >= k_mvOne))
                    dodge = 1;
            } else {
                c->lastDir = (s8)dir;
                c->newDirCount = 1;
            }
        }
        if (dodge)
            Mv_ChaseDodge(c, f, (s8)dir, pitch, yaw, k);
    } else {
        if (c->escaping != 0) {
            c->escapeHold = c->escapeHold - dt;
            if (c->escapeHold > k_mvZero) {
                c->escapePoint.x = f->frame.fwd.x * c->speed * k * c->skill + f->frame.pos.x;
                c->escapePoint.y = f->frame.fwd.y * c->speed * k * c->skill + f->frame.pos.y;
                c->escapePoint.z = f->frame.fwd.z * c->speed * k * c->skill + f->frame.pos.z;
                c->goal = c->escapePoint;
            } else {
                c->escaping = 0;
            }
        } else {
            c->goal = c->targetPos;
        }
        c->escapeSpeed = 0.0f;
    }

    // Ground (y grows downwards): within 0.5 of it, climb to 10 above.
    f32 ground = World_GetHeight(f->frame.pos.x, f->frame.pos.z, g_HeightCache, NULL);
    if (f->frame.pos.y + k_mvHalf >= ground) {
        c->goal.x = f->frame.pos.x;
        c->goal.y = ground - k_mvTen;
        c->goal.z = f->frame.pos.z;
        c->turnRate = 100.0f;
    }
    Mv_ChaseArea(c, f);

    HalVec3 d;
    d.x = c->targetPos.x - f->frame.pos.x;
    d.y = c->targetPos.y - f->frame.pos.y;
    d.z = c->targetPos.z - f->frame.pos.z;
    if (c->closeTimer > k_mvZero) {
        c->closeTimer = c->closeTimer - dt;
        if (!(c->closeTimer >= k_mvZero))
            c->closeTimer = 0.0f;
    }
    f32 turnK;
    if (haveTarget) {
        c->targetDist = hal_VecLength(&d);
        if (!(hal_VecDot(&d, &f->frame.fwd) >= k_mvZero)) {
            turnK = c->behindTurn;
            c->chaseSpeed = 0.0f;
        } else {
            turnK = 1.0f;
            Mv_ChaseSpeedNear(c, target);
        }
    } else {
        turnK = 1.0f;
        c->targetDist = 1000000.0f;
        c->chaseSpeed = 0.0f;
    }
    Mv_ChaseSpeed(c, dt);

    // Turn towards the goal; flying straight while the goal gets farther, wobble by up to
    // turnRate * dt.
    HalQuat q;
    d.x = c->goal.x - f->frame.pos.x;
    d.y = c->goal.y - f->frame.pos.y;
    d.z = c->goal.z - f->frame.pos.z;
    f32 dist = hal_VecLength(&d);
    if (!Mv_IsZero(dist)) {
        hal_VecNormalize(&d);
        f32 ang = Math_Acos(hal_VecDot(&d, &f->frame.fwd)) * k_mvRadToDeg;
        if (!Mv_IsZero(ang)) {
            if (!(c->turnRate * turnK * dt >= ang))
                ang = c->turnRate * turnK * dt;
            HalVec3 axis;
            hal_VecCross(&axis, &f->frame.fwd, &d);
            hal_QuatFromAxisAngle(&q, &axis, ang);
            Mv_ChaseRotate(&q, f, 1);
            Frame_OrthonormalizeSnap(&f->frame);
            c->straightTime = 0.0f;
            c->lastGoalDist = dist;
        } else {
            c->straightTime = c->straightTime + dt;
            if (dist > c->lastGoalDist && c->straightTime > k_mvHalf) {
                f32 r = (f32)(crt_rand() & 0x7f) - k_mvRandHalf;
                hal_QuatFromUnitAxisAngle(&q, &f->frame.up, r / (k_mvRandHalf / (c->turnRate * dt)));
                Mv_ChaseRotate(&q, f, 1);
                Frame_OrthonormalizeSnap(&f->frame);
            }
            c->lastGoalDist = dist;
        }
    }

    f->vel.x = f->frame.fwd.x * c->speed;
    f->vel.y = f->frame.fwd.y * c->speed;
    f->vel.z = f->frame.fwd.z * c->speed;
    f->frame.pos.x = f->vel.x * dt + f->frame.pos.x;
    f->frame.pos.y = f->vel.y * dt + f->frame.pos.y;
    f->frame.pos.z = f->vel.z * dt + f->frame.pos.z;

    // Level the wings by up to turnRate * dt.
    HalVec3 worldUp = {0.0f, 1.0f, 0.0f};
    HalVec3 right, level;
    hal_VecCross(&right, &f->frame.up, &f->frame.fwd);
    hal_VecCross(&level, &worldUp, &f->frame.fwd);
    f32 len = hal_VecLength(&level);
    if (len > k_mvLevelEps) {
        level.x = level.x / len;
        level.y = level.y / len;
        level.z = level.z / len;
        HalVec3 n;
        hal_VecCross(&n, &f->frame.fwd, &level);
        hal_VecNormalize(&n);
        f32 roll = -Math_Asin(hal_VecDot(&right, &n)) * k_mvRadToDeg;
        if ((double)(c->turnRate * dt) < crt_fabs((double)roll))
            roll = c->turnRate * dt * (!(roll >= k_mvZero) ? -1.0f : 1.0f);
        hal_QuatFromUnitAxisAngle(&q, &f->frame.fwd, roll);
        Mv_ChaseRotate(&q, f, 0);
    }

    if (!(ground > f->frame.pos.y)) {
        Mv_ChaseCrash(ai);
        return;
    }
    if (s->grid[3][1] != 0 || c->blockerId == NODE_NIL)
        return;
    GameObj* hit = Obj_Get(c->blockerId);
    ModelInst* inst = (ModelInst*)hit->inst;
    if (inst != NULL) {
        f32 v = k_mvThree - inst->def->radiusSq;
        if (v > k_mvZero) {
            ObjHitMsg m;
            m.sourceId = -1;
            m.shooterId = NODE_NIL;
            m.type = SHOT_LASER;
            m.damage = (u16)(s32)(k_mvRamDamage * v);
            m.pos = NULL;
            msg_SendToList(c->blockerId, MSG_HIT, &m);
        }
    }
    Mv_ChaseCrash(ai);
}
RE_HOOK(0x00407AA4, AiMove_UpdateFollow);
