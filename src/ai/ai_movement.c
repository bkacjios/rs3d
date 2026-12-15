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

#define g_AiMoveCache     RE_ARRAY(0x007064A4, u8)    // World_GetHeight cache
#define g_AiGameFlags     RE_ARRAY(0x0070547F, u8)    // mission flags [1..0x80]
#define g_AiObjList0e     RE_GLOBAL(0x007071BC, u16)  // g_ObjLists[0xe]
#define k_mvPercent       RE_GLOBAL(0x005BF2C0, f32)  // 100.0
#define g_AiObjLists      RE_ARRAY(0x007071A0, u16)   // g_ObjLists
#define g_AiProbeLists    RE_ARRAY(0x005E8050, u8)    // {list, sphere test} pairs, 0xff ends: 0,1 1,1 5,1 6,0 7,1 8,0 9,1
#define g_AiMode1Count    RE_GLOBAL(0x007041DC, u16)  // Ai_CountMode1

#define k_mvOne           RE_GLOBAL(0x005BF2F8, f32)  // 1.0
#define k_mvZero          RE_GLOBAL(0x005BF2FC, f32)  // 0.0
#define k_mvFullTurn      RE_GLOBAL(0x005BF300, f32)  // 360.0
#define k_mvQuarter       RE_GLOBAL(0x005BF304, f32)  // 0.25
#define k_mvTwo           RE_GLOBAL(0x005BF308, f32)  // 2.0
#define k_mvOffsetRoll    RE_GLOBAL(0x005BF310, double) // 45.0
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

// 0x00403c00: passes a contact on as a MSG_HIT of type 7 (no projectile, no position) to the
// objects of the record's list. Only kind 1 records (whose data starts with the damage).
// missions binds this as Ai_ForwardHit in missions/objects.h; the record is not typed yet.
s32 __cdecl Ai_ForwardHit(GameObj* obj, u8* rec)
{
    (void)obj;
    if (*(s32*)(rec + 4) != 1)
        return 0;
    ObjHitMsg msg;
    msg.sourceId = -1;
    msg.type = 7;
    msg.damage = **(u16**)(rec + 8);
    msg.pos = NULL;
    msg_SendToList(*(u16*)(rec + 2), MSG_HIT, &msg);
    return 1;
}
RE_HOOK(0x00403C00, Ai_ForwardHit);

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
    p->unk_28 = 0;
    p->nPoints = *(s32*)(def + 0x1c);
    p->points = *(HalVec3**)(def + 0x20);
    p->pointsEnd = *(HalVec3**)(def + 0x20) + *(s32*)(def + 0x1c);
    p->angles.z = 0.0f;
    p->angles.y = 0.0f;
    p->angles.x = 0.0f;
    p->unk_34 = 0.0f;
    p->unk_20 = 0.0f;
    p->unk_18 = 0.0f;
    p->unk_1c = 1.0f;
    p->speed = speed;
    p->targetSpeed = speed;
    p->paramRate = speed / *(f32*)(def + 0x24);
    p->unk_104 = 0;
    p->unk_fc = 0;
    p->unk_fe = 0;
    p->param = startFrac * p->paramRate;
    if (p->param > k_mvOne)
        p->param = 0.0f;
    if (*(s32*)(def + 0x28) != 0)
        p->unk_40 = **(f32**)(def + 0x2c);
    else
        p->unk_40 = 10.0f;
    p->unk_3c = 0.0f;
    p->unk_44 = unk44;
    p->unk_38 = 0.0f;
    ObjFrame* frame = Obj_GetFrame(ai->objId);
    Camera_SplineLookAt(p, (f32*)(def + 0x10), (f32*)frame, &p->angles.x, p->param);
    if (reset != 0) {
        p->maxVariance = 0.0f;
        p->unk_64[0] = 0.0f;
        p->unk_64[1] = 0.0f;
        p->unk_64[2] = 0.0f;
        p->unk_70 = 2.0f;
        p->unk_74 = 0.05f;
        p->unk_78 = 0.022f;
        p->unk_80 = 0.5f;
        p->unk_84 = 0.5f;
        p->unk_88[0] = 0.0f;
        p->unk_88[4] = 0.0f;
        p->unk_88[5] = 0.0f;
        p->unk_88[6] = 0.0f;
        p->unk_88[2] = 0.0f;
        p->unk_a8 = 0.0f;
        hal_QuatFromAxisIndex(&p->unk_bc, 2, 0.0f);
        p->unk_ac[1] = 0.0f;
        p->unk_ac[2] = 0.0f;
        p->unk_ac[3] = 0.0f;
        p->turnLimit = 360.0f;
        p->varianceB = 0.0f;
        p->unk_dc = unkDc;
        p->unk_e0 = unkE0;
        p->startPos = frame->pos;
        p->offsetLen = 0.0f;
    }
    p->blend2 = 0.0f;
    p->blend2Scale = 0.0f;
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
    p->varianceB = b;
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
    p->unk_ec = 0.0f;
    p->unk_f0 = 0.5f;
    p->angles.z = p->angles.z + roll;
}
RE_HOOK(0x0040406B, AiMove_RandomOffset);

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

// 0x0040667c: returns 1 in path mode.
u8 __cdecl AiMove_SetPathParams(AiRec* ai, u32 a, u8 b, u8 c, u8 d, u32 e)
{
    if (ai->moveMode != 1)
        return 0;
    AiPath* p = &ai->move.path;
    p->unk_104 = a;
    p->unk_fc = b;
    p->unk_fd = c;
    p->unk_fe = d;
    p->unk_100 = e;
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
        ai->move.path.blend2 = 0.0f;
        ai->move.path.blend2Scale = 1.0f;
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

// 0x00406883: sets AiPath.unk_38 and returns the old value (0 outside path mode).
f32 __cdecl AiMove_SetVar40(AiRec* ai, f32 value)
{
    f32 old = 0.0f;
    if (ai->moveMode == 1) {
        old = ai->move.path.unk_38;
        ai->move.path.unk_38 = value;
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
