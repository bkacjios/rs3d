// AI movement controller (src/ai/ai_movement.c, 0x00403509..0x00408f2a): path following
// (mode 1), roaming inside a sphere (mode 2) or a box (mode 3) around an area actor, and
// following another object (mode 4). The state lives in AiRec.move (include/simulation/craft.h).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/sim.md.
#include "simulation/ai.h"
#include <string.h>
#include "simulation/craft.h"
#include "simulation/craft_fn.h"
#include "simulation/craft_fire.h"
#include "simulation/extern.h"
#include "simulation/sim.h"
#include "missions/objects.h"   // Actor_Find, g_GameCounters

#define g_AiMoveCache     RE_ARRAY(0x007064A4, u8)    // World_GetHeight cache
#define g_AiGameFlags     RE_ARRAY(0x0070547F, u8)    // mission flags [1..0x80]
#define g_AiObjList0e     RE_GLOBAL(0x007071BC, u16)  // g_ObjLists[0xe]
#define k_mvPercent       RE_GLOBAL(0x005BF2C0, f32)  // 100.0
#define g_AiObjLists      RE_ARRAY(0x007071A0, u16)   // g_ObjLists
#define g_AiProbeLists    RE_ARRAY(0x005E8050, u8)    // {list, sphere test} pairs, 0xff ends: 0,1 1,1 5,1 6,0 7,1 8,0 9,1
#define g_AiPathEventMsg  RE_GLOBAL(0x00645A18, AiPathEventMsg)  // path event 0x4e, sent by AiMove_UpdatePath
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
#define g_AiMode1Count    RE_GLOBAL(0x007041DC, u16)  // Ai_CountMode1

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
// classes (path event 0x20), 7 path event 0x4e (a0 = record; sent from g_AiPathEventMsg).
typedef struct AiPathEventMsg {
    u32  a0;                // +0x00
    u32  a1;                // +0x04
    u8   b8, b9, b10, b11;  // +0x08
    u32  a3, a4, a5;        // +0x0c
    u8   kind;              // +0x18
    u8   pad_19[3];
} AiPathEventMsg;

// fabs((rand(0..127) - 64) / (64 / range)) + base: a random value in base .. base + range.
static f32 Mv_RandomAbove(f32 base, f32 range)
{
    return (f32)(crt_fabs((double)(((f32)(crt_rand() & 0x7f) - k_mvRandHalf) / (k_mvRandHalf / range))) +
                 (double)base);
}

// ---------------------------------------------------------------------------------------------
// Aiming helpers

// 0x00403509: may the gun fire? Casts a ray from `gunFrame` (pos, fwd) over the gun's range
// (AiGun.rangeX100 / 100) through object list 0xe. `which` is gun 0, gun 1 or an AiGun*. The gun
// records whether the terrain cut the ray (AiGun.blocked) and the ray length (fireRange); *out gets
// the cut length, else 0. Returns 1 when nothing is hit or the first object hit (other than
// the AI itself) is fair game: for an AI in mode 1 one not in mode 1 (with target.idleOnly:
// one in mode 0), for the others one in mode 1.
u8 __cdecl AiMove_GunAimSpeed(void* aiv, ObjFrame* gunFrame, s32 which, f32* out)
{
    AiRec* ai = (AiRec*)aiv;
    AiGun* gun = which == 0 ? &ai->guns[0] : which == 1 ? &ai->guns[1] : (AiGun*)(uintptr_t)which;
    f32 range = (f32)gun->rangeX100 / k_mvPercent;
    AiRayQuery q;
    q.range = range;
    u8 blocked = 0;
    s32 n = Ai_CollectTargets((f32*)gunFrame, g_AiObjList0e, &q);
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
        if (q.ids[i] != ai->objId) {
            s32 mode = Obj_GetAiMode(q.ids[i]);
            if (ai->mode == 1)
                return ai->target.idleOnly == 0 ? mode != 1 : mode == 0;
            return mode == 1;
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
    if ((flags & 0xff & 1) != 0 && World_LineOfSight((HalVec3*)origin, &delta, g_AiMoveCache, &hit) != 0) {
        delta.x = hit.pos.x - origin[0];
        delta.y = hit.pos.y - origin[1];
        delta.z = hit.pos.z - origin[2];
        *outId = 0xffff;
        World_GetHeightEx(hit.pos.x, hit.pos.z, g_AiMoveCache, &hit);
        outNormal[0] = hit.normal.x;
        outNormal[1] = hit.normal.y;
        outNormal[2] = hit.normal.z;
        *outHits = *outHits | 1;
        if (outDist != NULL)
            *outDist = hit.dist;
        best = hit.dist;
        if (!(best > stopDist))
            return best;
    }
    if ((flags & 0xff & 2) == 0)
        return best;
    for (s32 i = 0; g_AiProbeLists[i * 2] != 0xff; i++) {
        ObjListIter it;
        u8 sphere = g_AiProbeLists[i * 2 + 1];
        for (u16 id = List_First(g_AiObjLists[g_AiProbeLists[i * 2]], &it); id != 0xffff && id != selfId;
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
            *outHits = *outHits | 2;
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
    if (3 - ((obj->flags & 0xc0) >> 6) == 1)
        g_AiMode1Count = g_AiMode1Count + 1;
}
RE_HOOK(0x00403BB9, Ai_CountMode1);

// ---------------------------------------------------------------------------------------------
// Mode 1: path

// 0x00403c9b: start following path definition `def` at `speed`; `startFrac` is the start
// position as a fraction of the length (beyond the end: from the start). With `reset` the
// variance and offset state starts over too.
void __cdecl AiMove_StartPath(AiRec* ai, u8* def, f32 speed, f32 startFrac, u32 unkDc, u32 unkE0, u32 unk44,
                              u8 reset)
{
    AiPath* p = &ai->move.path;
    ai->moveMode = 1;
    p->def = def;
    p->next = NULL;
    p->nPoints = *(s32*)(def + 0x1c);
    p->points = *(HalVec3**)(def + 0x20);
    p->pointsEnd = *(HalVec3**)(def + 0x20) + *(s32*)(def + 0x1c);
    p->angles.z = 0.0f;
    p->angles.y = 0.0f;
    p->angles.x = 0.0f;
    p->laps = 0;
    p->groundUp.z = 0.0f;
    p->groundUp.x = 0.0f;
    p->groundUp.y = 1.0f;
    p->speed = speed;
    p->targetSpeed = speed;
    p->paramRate = speed / *(f32*)(def + 0x24);
    p->waitTime = 0.0f;
    p->waitFlag = 0;
    p->waitCounter = 0;
    p->param = startFrac * p->paramRate;
    if (p->param > k_mvOne)
        p->param = 0.0f;
    if (*(s32*)(def + 0x28) != 0)
        p->eventParam = **(f32**)(def + 0x2c);
    else
        p->eventParam = 10.0f;
    p->eventIdx = 0;
    memcpy(&p->tangentSmooth, &unk44, sizeof(u32));
    p->groundHeight = 0.0f;
    ObjFrame* frame = Obj_GetFrame(ai->objId);
    Camera_SplineLookAt(p, (f32*)(def + 0x10), (f32*)frame, &p->angles.x, p->param);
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
        memcpy(&p->liftDist, &unkDc, sizeof(u32));
        memcpy(&p->liftRoll, &unkE0, sizeof(u32));
        p->splinePos = frame->pos;
        p->offsetLen = 0.0f;
    }
    p->pitchRate = 0.0f;
    p->pitch = 0.0f;
}
RE_HOOK(0x00403C9B, AiMove_StartPath);

// 0x00403c70 / 0x00403f93: AiMove_StartPath with and without the reset.
void __cdecl AiMove_StartPathA(AiRec* ai, u8* def, f32 speed, f32 startFrac, u32 unkDc, u32 unkE0, u32 unk44)
{
    AiMove_StartPath(ai, def, speed, startFrac, unkDc, unkE0, unk44, 1);
}
RE_HOOK(0x00403C70, AiMove_StartPathA);

void __cdecl AiMove_StartPathB(AiRec* ai, u8* def, f32 speed, f32 startFrac, u32 unkDc, u32 unkE0, u32 unk44)
{
    AiMove_StartPath(ai, def, speed, startFrac, unkDc, unkE0, unk44, 0);
}
RE_HOOK(0x00403F93, AiMove_StartPathB);

// 0x00403fbe: path variance. Returns 1 in path mode.
u8 __cdecl AiMove_SetVariance(AiRec* ai, f32 maxVariance, f32 b, f32 turnLimit)
{
    if (ai->moveMode != 1)
        return 0;
    if (!(maxVariance >= k_mvZero))
        Assert_Fail("MaxVariance >= 0.0f", k_mvFile, 0xc5);
    if (!(turnLimit >= k_mvZero) || turnLimit > k_mvFullTurn)
        Assert_Fail("(TurnLimit >= 0.0f) && (TurnLimit <= 360.0f)", k_mvFile, 0xc6);
    AiPath* p = &ai->move.path;
    p->maxVariance = maxVariance * k_mvQuarter;
    p->bankScale = b;
    p->turnLimit = turnLimit;
    return 1;
}
RE_HOOK(0x00403FBE, AiMove_SetVariance);

// 0x0040406b: offset from the path towards `offset` (world space; its sideways/vertical
// direction in the object's frame gives the angle). Ignored while an offset is active. The
// roll gets sin(2 * angle) * 45 degrees.
void __cdecl AiMove_RandomOffset(AiRec* ai, HalVec3* offset)
{
    if (ai->moveMode != 1)
        return;
    AiPath* p = &ai->move.path;
    if (!Mv_IsZero(p->offsetLen))
        return;
    ObjFrame* frame = Obj_GetFrame(ai->objId);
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

// Path definition (def) fields read by the path code.
#define Def_S32(d, o) (*(s32*)((u8*)(d) + (o)))
#define Def_F32(d, o) (*(f32*)((u8*)(d) + (o)))
#define Def_Length(d) Def_F32(d, 0x24)
#define Def_Events(d) (*(u8**)((u8*)(d) + 0x2c))   // 8-byte entries: f32 param, u16 link at +6

static void Mv_SetPoints(AiPath* p)
{
    p->nPoints = Def_S32(p->def, 0x1c);
    p->points = *(HalVec3**)((u8*)p->def + 0x20);
    p->pointsEnd = *(HalVec3**)((u8*)p->def + 0x20) + p->nPoints;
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
    if (p->waitFlag != 0 && g_AiGameFlags[p->waitFlag] != p->waitFlagValue)
        return 1;
    if (p->waitCounter != 0 && g_GameCounters[p->waitCounter] < p->waitCount)
        return 1;
    if ((ai->moveFlags & 2) != 0) {
        AiPathEventMsg m;
        p->waitCounter = 0;
        p->waitFlag = 0;
        m.kind = 3;
        msg_SendToList(ai->objId, 9, &m);
    }
    return 0;
}

// The end of the path is reached: the def's end-reached counter and flag, then the next path
// (AiMove_PickBranch). The spline parameter carries over at the new length. Returns 0 when no
// path follows (ai->ownsObject is set).
static u8 Mv_PathEnd(AiRec* ai, AiPath* p)
{
    void* def = p->def;
    p->laps = p->laps + 1;
    if (Def_S32(def, 0x40) != 0) {
        if (Def_S32(def, 0x40) <= 0 || Def_S32(def, 0x40) > 0x80)
            Assert_Fail("l3dsp->EndReached_ModCount > 0 && l3dsp->EndReached_ModCount <= MAX_GAME_COUNTERS",
                        k_mvFile, 0x374);
        g_GameCounters[Def_S32(def, 0x40)] = g_GameCounters[Def_S32(def, 0x40)] + Def_S32(def, 0x44);
    }
    if (Def_S32(def, 0x48) != 0) {
        if (Def_S32(def, 0x48) <= 0 || Def_S32(def, 0x48) > 0x80)
            Assert_Fail("l3dsp->EndReached_SetFlag > 0 && l3dsp->EndReached_SetFlag <= MAX_GAME_FLAGS", k_mvFile,
                        0x379);
        if (Def_S32(def, 0x4c) != 0 && Def_S32(def, 0x4c) != 1)
            Assert_Fail("l3dsp->EndReached_SetFlag_to == 0 || l3dsp->EndReached_SetFlag_to == 1", k_mvFile, 0x37a);
        g_AiGameFlags[Def_S32(def, 0x48)] = *((u8*)def + 0x4c);
    }
    if (AiMove_PickBranch(ai, p) == 0) {
        ai->ownsObject = 1;
        return 0;
    }
    p->param = ((p->param - k_mvOne) / p->paramRate) * (p->speed / Def_Length(p->next));
    p->paramRate = p->speed / Def_Length(p->next);
    p->def = p->next;
    p->next = NULL;
    Mv_SetPoints(p);
    f32 roll = p->angles.z;
    Camera_SplineLookAt(p, (f32*)((u8*)p->def + 0x10), &p->splinePos.x, &p->angles.x, p->param);
    p->angles.z = roll;
    p->eventIdx = 0;
    if (Def_S32(p->def, 0x28) != 0)
        p->eventParam = *(f32*)Def_Events(p->def);
    else
        p->eventParam = 10.0f;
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
// to random goals; their steps are per frame (bobStep * speed / 4, rollStep), not per second.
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
        p->bobT = p->speed / k_mvSpeedDiv * p->bobStep + p->bobT;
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
        p->rollT = p->rollT + p->rollStep;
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
    AiPath* p = &ai->move.path;
    ObjBody* body = (ObjBody*)Obj_GetFrame(ai->objId);
    ObjFrame* f = &body->frame;
    HalVec3 prev = p->splinePos;
    HalVec3 v, d;
    HalQuat q;
    u8 eventFired = 0;

    u8 holding = Mv_PathWait(ai, p, dt);
    if (!holding) {
        if (!Mv_IsEq(p->speed, p->targetSpeed)) {
            p->blendT = p->blendRate * dt + p->blendT;
            if (p->blendT >= k_mvOne)
                p->speed = p->targetSpeed;
            else
                p->speed = (f32)(crt_sin((double)(p->blendT * k_mvPi / k_mvTwo)) * p->blendDelta +
                                 (double)p->blendFrom);
            p->paramRate = p->speed / Def_Length(p->def);
            if ((ai->moveFlags & 1) != 0) {
                AiPathEventMsg m;
                m.kind = 2;
                memcpy(&m.a0, &p->speed, sizeof(u32));
                msg_SendToList(ai->objId, 9, &m);
            }
        }
        p->param = p->paramRate * dt + p->param;
        if (p->param > k_mvOne && Mv_PathEnd(ai, p) == 0)
            return 0;
    }

    Camera_SplineLookAtEx(p, (f32*)((u8*)p->def + 0x10), &p->splinePos.x, &p->angles.x, p->tangentSmooth, 1.0f,
                          p->param);
    body->vel.x = (p->splinePos.x - prev.x) / dt;
    body->vel.y = (p->splinePos.y - prev.y) / dt;
    body->vel.z = (p->splinePos.z - prev.z) / dt;
    HalMatrix m;
    hal_MtxSetRotZ(&m, p->angles.z);
    hal_MtxRotateX(&m, p->angles.x);
    hal_MtxRotateY(&m, p->angles.y);
    f->up.x = m.m[1];
    f->up.y = m.m[4];
    f->up.z = m.m[7];
    f->fwd.x = m.m[2];
    f->fwd.y = m.m[5];
    f->fwd.z = m.m[8];

    if ((ai->moveFlags & 8) != 0) {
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

    if (p->param >= p->eventParam) {
        // The link table's entry is checked at eventIdx but looked up through the event's link.
        u8* def = p->def;
        u8* links = def + 0xd4 + Def_S32(def, 0xd8);
        if (*(u16*)(links + p->eventIdx * 4) != 7)
            Assert_Fail("link[sp->EventIdx].ObjectCategory == L3D_CAT_TYPE_SPHERE", k_mvFile, 0x3d5);
        u16 link = *(u16*)(Def_Events(p->def) + p->eventIdx * 8 + 6);
        void** nodes = *(void***)((u8*)g_LevelActors + 0x3c);
        eventFired = AiMove_PathEvents(ai, nodes[*(u16*)(links + link * 4 + 2)]);
        p->eventIdx = p->eventIdx + 1;
        if (p->eventIdx < Def_S32(p->def, 0x28))
            p->eventParam = *(f32*)(Def_Events(p->def) + p->eventIdx * 8);
        else
            p->eventParam = 10.0f;
    }

    if (p->liftDist > k_mvZero) {
        v.x = 0.0f;
        v.y = p->liftDist * k_mvQuarter;
        v.z = 0.0f;
        hal_QuatFromUnitAxisAngle(&q, &f->fwd, -p->liftRoll);
        hal_QuatRotateVector(&q, &v, &d);
        f->pos.x = p->splinePos.x + d.x;
        f->pos.y = p->splinePos.y + d.y;
        f->pos.z = p->splinePos.z + d.z;
    } else {
        f->pos = p->splinePos;
    }

    if (p->offsetLen > k_mvZero) {
        p->offsetT = dt * p->offsetRate + p->offsetT;
        if (p->offsetT < k_mvOne) {
            v.z = 0.0f;
            v.x = 0.0f;
            v.y = (f32)((k_mvOneD - (crt_cos((double)(p->offsetT * k_mvTwo * k_mvPi)) + k_mvOneD) / k_mvTwoD) *
                        -(double)p->offsetLen);
            hal_QuatFromUnitAxisAngle(&q, &f->fwd, p->offsetAngle);
            hal_QuatRotateVector(&q, &v, &v);   // in place, as the original
            f->pos.x = f->pos.x + v.x;
            f->pos.y = f->pos.y + v.y;
            f->pos.z = f->pos.z + v.z;
            f32 h = World_GetHeight(f->pos.x, f->pos.z, g_AiMoveCache, NULL);
            if (h < f->pos.y) {
                ObjHitMsg hit;
                hit.sourceId = -1;
                hit.unk_02 = 0xffff;
                hit.type = 7;
                hit.damage = 0xffff;
                hit.pos = NULL;
                msg_SendToList(ai->objId, MSG_HIT, &hit);
            }
        } else {
            p->offsetLen = 0.0f;
        }
    }

    if (!holding)
        AiMove_PathSpline(ai, p, body, dt);

    if (!Mv_IsZero(p->pitch) || !Mv_IsZero(p->pitchRate)) {
        if (p->pitchRate > k_mvZero) {
            p->pitch = p->pitchRate * dt + p->pitch;
            if (p->pitch > k_mvOne) {
                p->pitch = 1.0f;
                p->pitchRate = 0.0f;
            }
        } else if (!(p->pitchRate >= k_mvZero)) {
            p->pitch = p->pitchRate * dt + p->pitch;
            if (!(p->pitch >= k_mvZero)) {
                p->pitch = 0.0f;
                p->pitchRate = 0.0f;
            }
        }
        // acos(cos(pitch * pi)) / 2: pitch * 90 degrees about the side axis.
        hal_VecCross(&v, &f->up, &f->fwd);
        f32 a = Math_Acos((f32)crt_cos((double)(p->pitch * k_mvPi)));
        if (Def_S32(p->def, 0x50) == 0)
            hal_QuatFromUnitAxisAngle(&q, &v, a * k_mvRadToDeg / k_mvTwo);
        else
            hal_QuatFromUnitAxisAngle(&q, &v, -a * k_mvRadToDeg / k_mvTwo);
        Mv_RotateFrame(&q, f);
    }

    if (eventFired) {
        msg_SendToList(ai->objId, 9, &g_AiPathEventMsg);
        return 1;
    }
    if ((ai->moveFlags & 4) != 0) {
        if ((ai->moveFlags & 0x10) == 0) {
            f->pos.y = World_GetHeight(f->pos.x, f->pos.z, g_AiMoveCache, NULL) - p->groundHeight * k_mvQuarter;
        } else {
            WorldHit hit;
            f->pos.y = World_GetHeightEx(f->pos.x, f->pos.z, g_AiMoveCache, &hit) - p->groundHeight * k_mvQuarter;
            Mv_FollowGround(p, f, &hit.normal, dt);
        }
    } else if ((ai->moveFlags & 0x10) != 0) {
        WorldHit hit;
        World_GetHeightEx(f->pos.x, f->pos.z, g_AiMoveCache, &hit);
        Mv_FollowGround(p, f, &hit.normal, dt);
    }
    return 0;
}
RE_HOOK(0x0040421D, AiMove_UpdatePath);

// 0x00404198: per-frame update of the current movement mode.
void __cdecl AiMove_Update(AiRec* ai, f32 dt)
{
    switch (ai->moveMode) {
    case 1: AiMove_UpdatePath(ai, dt); break;
    case 2: AiMove_UpdateRoam(ai, dt); break;
    case 3: AiMove_UpdateRoamBox(ai, dt); break;
    case 4: AiMove_UpdateFollow(ai, dt); break;
    }
}
RE_HOOK(0x00404198, AiMove_Update);

// Path definition branch choices: def+0x54, 8 entries of 16 bytes.
typedef struct AiPathChoice {
    s32  type;              // 0 / > 7: end; see AiMove_PickBranch
    f32  opt1;
    f32  opt2;
    s32  names;             // offset from the def of a '|'-separated actor name list
} AiPathChoice;

// Branch: the def named first in the choice's list becomes p->next (laps restart).
static void AiMove_Branch(AiPath* p, const AiPathChoice* c, s32 random, s32 line)
{
    char name[64];
    char* names = (char*)p->def + c->names;
    if (random)
        Ai_GetRandomChoice(names, name);
    else
        Ai_GetChoice(names, 0, name);
    p->next = Actor_Find(name);
    if (p->next == NULL)
        Assert_Fail("spline->Next != NULL", k_mvFile, line);
    p->laps = 0;
}

// 0x00405339: at the end of a path, pick the next one from the def's choices (first that
// applies; none: the same path again). Types: 1 repeat while laps <= opt1; 2 branch when
// mission flag opt1 is opt2 (0/1); 3 branch when counter opt1 (> 0) >= opt2; 4 branch to a
// random entry; 5 branch; 6 opt1 == 1 sets ai->unk_1a5, returns 0 (no new path); 7 branch,
// waitTime = opt1, and a reversed def (+0x50 == 1) turns the roll by 180.
u8 __cdecl AiMove_PickBranch(AiRec* ai, AiPath* p)
{
    const AiPathChoice* c = (const AiPathChoice*)((u8*)p->def + 0x54);
    for (s32 i = 0; i < 8; i++, c++) {
        switch (c->type) {
        case 1:
            if (p->laps <= (s32)c->opt1) {
                p->next = p->def;
                return 1;
            }
            break;
        case 2: {
            if (!(c->opt1 >= k_mvZero) || c->opt1 > k_mvMaxFlag)
                Assert_Fail("choice->opt1 >= 0 && choice->opt1 <= LAST_GAME_SYSTEM_FLAG", k_mvFile, 0x102);
            if (!Mv_IsEq(c->opt2, k_mvZero) && !Mv_IsEq(c->opt2, k_mvOne))
                Assert_Fail("choice->opt2 == 0 || choice->opt2 == 1", k_mvFile, 0x103);
            u32 set = AiMove_TestFlag(ai, (s32)c->opt1);
            if (set == (u32)(s32)c->opt2) {
                AiMove_Branch(p, c, 0, 0x109);
                return 1;
            }
            break;
        }
        case 3:
            if (!(c->opt1 >= k_mvZero) || c->opt1 > k_mvMaxCounter)
                Assert_Fail("choice->opt1 >= 0 && choice->opt1 <= MAX_GAME_COUNTERS", k_mvFile, 0x110);
            if ((s32)c->opt1 > 0 && g_GameCounters[(s32)c->opt1] >= (s32)c->opt2) {
                AiMove_Branch(p, c, 0, 0x115);
                return 1;
            }
            break;
        case 4:
            AiMove_Branch(p, c, 1, 0x11e);
            return 1;
        case 5:
            AiMove_Branch(p, c, 0, 0x125);
            return 1;
        case 6:
            if ((s32)c->opt1 == 1)
                ai->unk_1a5 = 1;
            return 0;
        case 7: {
            AiMove_Branch(p, c, 0, 0x134);
            memcpy(&p->waitTime, &c->opt1, sizeof(u32));
            if (*(s32*)((u8*)p->next + 0x50) == 1)
                p->angles.z = p->angles.z + k_mvHalfTurn;
            return 1;
        }
        default:
            p->next = p->def;
            return 1;
        }
    }
    p->next = p->def;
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
    if (flag <= 0x80)
        return g_AiGameFlags[flag] != 0;
    return Ai_ReturnFalse(ai, flag);
}
RE_HOOK(0x0040572E, AiMove_TestFlag);

// Path event node fields (an actor placed on the path).
#define Ev_U32(n, o) (*(u32*)((u8*)(n) + (o)))
#define Ev_S32(n, o) (*(s32*)((u8*)(n) + (o)))
#define Ev_F32(n, o) (*(f32*)((u8*)(n) + (o)))

// 0x00406104: a path event node is reached. It fires only when its mission flag (+0x28, 0 =
// none) is set and its counter (+0x2c) is at least +0x30. Then it sets flag +0x3c to +0x40,
// adds +0x38 to counter +0x34 and acts on its type (+0): 0x1a MSG 9 with +0x44..+0x58;
// 0x1b speed (+0x44, relative if +0x48, blend time +0x4c); 0x1c variance; 0x1d mark the
// record (ai->unk_1a6, unk_1a5 if +0x44); 0x20 new target classes, damage scale and target
// actor, then MSG 9 kind 4; 0x22 MSG 9 kind 1 with the flag/counter still missing; 0x23
// pitch up (+0x44) or back down over +0x48 s; 0x4e put the record at +0x44 into
// g_AiPathEventMsg (kind 7). Returns 1 only for 0x4e: AiMove_UpdatePath then sends that message.
u8 __cdecl AiMove_PathEvents(AiRec* ai, void* node)
{
    AiPath* p = &ai->move.path;
    AiPathEventMsg m;
    if (Ev_S32(node, 0x28) != 0 && AiMove_TestFlag(ai, Ev_S32(node, 0x28)) == 0)
        return 0;
    if (Ev_S32(node, 0x2c) != 0 && g_GameCounters[Ev_S32(node, 0x2c)] < Ev_S32(node, 0x30))
        return 0;
    if (Ev_S32(node, 0x3c) != 0)
        g_AiGameFlags[Ev_S32(node, 0x3c)] = *((u8*)node + 0x40);
    if (Ev_S32(node, 0x34) != 0)
        g_GameCounters[Ev_S32(node, 0x34)] = g_GameCounters[Ev_S32(node, 0x34)] + Ev_S32(node, 0x38);
    switch (*(u16*)node) {
    case 0x1a:
        m.kind = 0;
        m.a0 = Ev_U32(node, 0x44);
        m.a1 = Ev_U32(node, 0x48);
        memcpy(&m.b8, (u8*)node + 0x4c, 4);
        m.a3 = Ev_U32(node, 0x50);
        m.a4 = Ev_U32(node, 0x54);
        m.a5 = Ev_U32(node, 0x58);
        msg_SendToList(ai->objId, 9, &m);
        break;
    case 0x1b:
        if ((ai->moveFlags & 0x20) != 0)
            break;
        if (Ev_S32(node, 0x48) != 0)
            p->targetSpeed = p->speed * Ev_F32(node, 0x44);
        else
            p->targetSpeed = Ev_F32(node, 0x44);
        if (!(p->targetSpeed > k_mvZero))
            p->targetSpeed = 0.1f;
        p->blendFrom = p->speed;
        p->blendDelta = p->targetSpeed - p->speed;
        if (!Mv_IsZero(p->blendDelta)) {
            p->blendT = 0.0f;
            if (!(Ev_F32(node, 0x4c) > k_mvZero)) {
                p->speed = p->targetSpeed;
                p->paramRate = p->speed / *(f32*)((u8*)p->def + 0x24);
            } else {
                p->blendRate = k_mvOne / Ev_F32(node, 0x4c);
            }
        }
        break;
    case 0x1c:
        if ((ai->moveFlags & 0x20) != 0)
            break;
        if (Ev_S32(node, 0x48) != 0)
            p->maxVariance = Ev_F32(node, 0x44) * k_mvQuarter * p->maxVariance;
        else
            p->maxVariance = Ev_F32(node, 0x44) * k_mvQuarter;
        p->varianceTime = Ev_F32(node, 0x4c);
        break;
    case 0x1d:
        if (Ev_S32(node, 0x44) != 0)
            ai->unk_1a5 = 1;
        ai->unk_1a6 = 1;
        break;
    case 0x20: {
        ai->target.mode1 = *((s8*)node + 0x44);
        ai->target.mode2 = *((s8*)node + 0x48);
        Ai_SetDamageScale(ai, Ev_U32(node, 0x54));
        char* name = (char*)node + Ev_S32(node, 0x4c);
        if (*name == '\0' || *name == '-')
            ai->target.actorName = NULL;
        else
            ai->target.actorName = name;
        ai->target.timer = 0.0f;
        m.kind = 4;
        m.a0 = Ev_U32(node, 0x50);
        m.a1 = Ev_U32(node, 0x54);
        msg_SendToList(ai->objId, 9, &m);
        break;
    }
    case 0x22: {
        if ((ai->moveFlags & 0x20) != 0)
            break;
        m.kind = 1;
        m.a0 = Ev_U32(node, 0x44);
        if (Ev_S32(node, 0x48) == 0 || (u32)g_AiGameFlags[Ev_S32(node, 0x48)] != Ev_U32(node, 0x4c)) {
            m.b9 = *((u8*)node + 0x48);
            m.b10 = *((u8*)node + 0x4c);
        } else {
            m.b9 = 0;
            m.b10 = 0;
        }
        if (Ev_S32(node, 0x50) == 0 || g_GameCounters[Ev_S32(node, 0x50)] < Ev_S32(node, 0x54)) {
            m.b8 = *((u8*)node + 0x50);
            m.a1 = Ev_U32(node, 0x54);
        } else {
            m.b8 = 0;
            m.a1 = 0;
        }
        f32 a0;
        memcpy(&a0, &m.a0, sizeof(a0));
        if (!Mv_IsZero(a0) || m.b8 != 0 || m.b9 != 0)
            msg_SendToList(ai->objId, 9, &m);
        break;
    }
    case 0x23:
        if (Ev_S32(node, 0x44) != 0) {
            if (!(Ev_F32(node, 0x48) > k_mvZero))
                Assert_Fail("nupf->Time > 0.0f", k_mvFile, 0x2f4);
            p->pitchRate = k_mvOne / Ev_F32(node, 0x48);
            p->pitch = 0.0f;
        } else {
            if (!(Ev_F32(node, 0x48) > k_mvZero))
                Assert_Fail("nupf->Time > 0.0f", k_mvFile, 0x2fa);
            p->pitchRate = k_mvMinusOne / Ev_F32(node, 0x48);
            p->pitch = 1.0f;
        }
        break;
    case 0x4e:
        g_AiPathEventMsg.kind = 7;
        g_AiPathEventMsg.a0 = (u32)(uintptr_t)((u8*)node + Ev_S32(node, 0x44));
        return 1;
    }
    return 0;
}
RE_HOOK(0x00406104, AiMove_PathEvents);

// 0x0040667c: returns 1 in path mode.
u8 __cdecl AiMove_SetPathParams(AiRec* ai, u32 a, u8 b, u8 c, u8 d, u32 e)
{
    if (ai->moveMode != 1)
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
    if (ai->moveMode == 1) {
        ai->move.path.pitchRate = 0.0f;
        ai->move.path.pitch = 1.0f;
    }
}
RE_HOOK(0x0040671A, AiMove_ResetBlend);

// 0x00406749: new path speed (`relative`: a factor of the current one), at least minSpeed,
// reached over blendTime seconds (at once when blendTime <= 0).
void __cdecl AiMove_SetSpeed(AiRec* ai, f32 speed, f32 minSpeed, f32 blendTime, u8 relative)
{
    if (ai->moveMode != 1)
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
        p->paramRate = p->speed / *(f32*)((u8*)p->def + 0x24);
    }
}
RE_HOOK(0x00406749, AiMove_SetSpeed);

// 0x00406830: path speed (mode 1), follow speed (mode 4), else 0.
f32 __cdecl AiMove_GetSpeed(AiRec* ai)
{
    switch (ai->moveMode) {
    case 1: return ai->move.path.speed;
    case 4: return *(f32*)&ai->move.raw[0x20];
    default: return 0.0f;
    }
}
RE_HOOK(0x00406830, AiMove_GetSpeed);

// 0x00406874
void __cdecl AiMove_Stop(AiRec* ai)
{
    ai->moveMode = 0;
}
RE_HOOK(0x00406874, AiMove_Stop);

// 0x00406883: sets AiPath.groundHeight (x0.25 height above the ground) and returns the old value (0 outside path mode).
f32 __cdecl AiMove_SetVar40(AiRec* ai, f32 value)
{
    f32 old = 0.0f;
    if (ai->moveMode == 1) {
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

static void AiMove_StartRoamMode(AiRec* ai, u8 mode, u8* area, f32 speed, f32 turnRate)
{
    ai->moveMode = mode;
    AiRoam* r = &ai->move.roam;
    r->goal = Obj_GetFrame(ai->objId)->fwd;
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
u8 __cdecl AiMove_StartRoam(AiRec* ai, u8* area, f32 speed, f32 turnRate)
{
    AiMove_StartRoamMode(ai, 2, area, speed, turnRate);
    return 1;
}
RE_HOOK(0x004068B7, AiMove_StartRoam);

u8 __cdecl AiMove_StartRoamBox(AiRec* ai, u8* area, f32 speed, f32 turnRate)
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
    if ((ai->moveFlags & 4) != 0) {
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
    if ((ai->moveFlags & 4) != 0)
        frame->pos.y = World_GetHeight(frame->pos.x, frame->pos.z, g_AiMoveCache, NULL);
}

// 0x004069c9: mode 2, sphere of radius area+0x1c around area+0x10. Leaving it (by the
// position one second ahead) turns the object back; it may only re-aim after it has lined up
// with the last goal and the turn back needed is under 112.5 degrees. Turning ends a
// quarter unit outside.
void __cdecl AiMove_UpdateRoam(AiRec* ai, f32 dt)
{
    AiRoam* r = &ai->move.roam;
    ObjBody* body = (ObjBody*)Obj_GetFrame(ai->objId);
    ObjFrame* frame = &body->frame;
    const f32 ahead = 1.0f;
    const f32* centre = (const f32*)(r->area + 0x10);
    const f32 radius = *(const f32*)(r->area + 0x1c);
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

// 0x00406fea: mode 3, box from area+0x10 of size area+0x28 (x and z only). Leaving a side
// turns the object back about that side's inward normal (corners: the diagonal).
void __cdecl AiMove_UpdateRoamBox(AiRec* ai, f32 dt)
{
    AiRoam* r = &ai->move.roam;
    ObjBody* body = (ObjBody*)Obj_GetFrame(ai->objId);
    ObjFrame* frame = &body->frame;
    const f32 ahead = 1.0f;
    const f32* corner = (const f32*)(r->area + 0x10);
    const f32* size = (const f32*)(r->area + 0x28);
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
        out = 1;
    else if (off.x > size[0])
        out = 2;
    if (!(off.z >= k_mvZero))
        out |= 4;
    else if (off.z > size[2])
        out |= 8;
    if (out == 0) {
        AiMove_RoamWander(r, frame, dt);
        AiMove_RoamSteer(ai, r, body, dt);
        return;
    }
    normal.x = 0.0f;
    normal.y = 0.0f;
    normal.z = 0.0f;
    switch (out) {
    case 1: normal.x = 1.0f; normal.z = 0.0f; break;
    case 2: normal.x = -1.0f; normal.z = 0.0f; break;
    case 4: normal.x = 0.0f; normal.z = 1.0f; break;
    case 5: normal.z = 0.70710677f; normal.x = 0.70710677f; break;
    case 6: normal.x = -0.70710677f; normal.z = 0.70710677f; break;
    case 8: normal.x = 0.0f; normal.z = -1.0f; break;
    case 9: normal.x = 0.70710677f; normal.z = -0.70710677f; break;
    case 10: normal.z = -0.70710677f; normal.x = -0.70710677f; break;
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
