// AI record helpers (src/ai/ai.c, 0x00401000..0x004034bb): health, mode, object links and
// '|'-separated choice lists. Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/sim.md.
#include "ai/ai.h"
#include <string.h>
#include "craft/craft.h"
#include "craft/craft_fn.h"
#include "craft/craft_fire.h"
#include "main/extern.h"
#include "main/sim.h"
#include "weapons/weapons.h"   // hal_SphereInView
#include "Objects/objects.h"   // Actor_Find



static const char k_aiFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai.c";

// Health is either a per-difficulty table (healthIsValue == 0) or a plain value.
static s32* Ai_HealthSlot(AiRec* ai)
{
    if (ai->healthIsValue == 0)
        return &ai->healthTable[g_Difficulty];
    return &ai->health;
}

s32 __cdecl Ai_GetHealth(AiRec* ai)
{
    return *Ai_HealthSlot(ai);
}
RE_HOOK(0x0040108C, Ai_GetHealth);

s32 __cdecl Ai_SubHealth(AiRec* ai, s32 damage)
{
    s32* slot = Ai_HealthSlot(ai);
    *slot = *slot - damage;
    return *slot;
}
RE_HOOK(0x004010BD, Ai_SubHealth);

s32 __cdecl Ai_GetDamageTaken(AiRec* ai)
{
    return ai->maxHealth - *Ai_HealthSlot(ai);
}
RE_HOOK(0x0040112A, Ai_GetDamageTaken);

// Health in percent of maxHealth.
f32 __cdecl Ai_GetHealthFraction(AiRec* ai)
{
    long double h = (long double)*Ai_HealthSlot(ai);
    return (f32)((h / (long double)ai->maxHealth) * (long double)k_percent);
}
RE_HOOK(0x00401171, Ai_GetHealthFraction);

// ---------------------------------------------------------------------------------------------
// Level record (the actor data the object was created from, "l3dParam"). The AI writes back
// into it so that a respawned object continues where this one stopped:
// (ObjActor: hdr.objId, hdr.pos, hdr.euler and healthLeft).
#define AI_HEALTH_UNSET  ((s32)0x80000000)

// 0x00401000: health from the per-difficulty table. With a level record (healthIsValue == 0)
// the AI keeps a pointer to the table, and maxHealth is the health saved in the record (first
// time: the table value). Returns the table value for the current difficulty.
s32 __cdecl Ai_InitHealth(AiRec* ai, s32* healthTable, void* l3dParam)
{
    ObjActor* actor = l3dParam;
    if (ai->healthIsValue == 0) {
        ai->healthTable = healthTable;
        if (actor->healthLeft == AI_HEALTH_UNSET)
            actor->healthLeft = healthTable[g_Difficulty];
        ai->maxHealth = actor->healthLeft;
    } else {
        ai->health = healthTable[g_Difficulty];
        ai->maxHealth = healthTable[g_Difficulty];
    }
    return healthTable[g_Difficulty];
}
RE_HOOK(0x00401000, Ai_InitHealth);

// Mode 0..3; the object flags keep 3 - mode in bits 6-7.
void __cdecl Ai_SetMode(AiRec* ai, s16 mode)
{
    ai->mode = mode;
    GameObj* obj = Obj_Get(ai->MyID);
    obj->flags = obj->flags & (u16)~OBJF_MODE_MASK;
    obj->flags = obj->flags | (u16)((3 - mode) * 0x40);
}
RE_HOOK(0x00401954, Ai_SetMode);

s32 __cdecl Ai_GetMode(AiRec* ai)
{
    return ai->mode;
}
RE_HOOK(0x004019AF, Ai_GetMode);

s32 __cdecl Obj_GetAiMode(u16 id)
{
    GameObj* obj = Obj_Get(id);
    if (obj->ai == NULL)
        return 3 - ((obj->flags & OBJF_MODE_MASK) >> 6);
    return obj->ai->mode;
}
RE_HOOK(0x004034BB, Obj_GetAiMode);

void __cdecl AiLink_Clear(AiLink* link)
{
    if (link->active == 1 && link->id != NODE_NIL) {
        if (List_First(link->Group, NULL) != NODE_NIL)
            Node_Remove(link->node, Obj_Get(link->node));
        link->id = NODE_NIL;
        link->node = NODE_NIL;
        link->active = 0;
    }
}
RE_HOOK(0x0040208F, AiLink_Clear);

s32 __cdecl AiLink_Set(AiLink* link, u16 id)
{
    if (id != NODE_NIL) {
        GameObj* obj = Obj_Get(id);
        link->node = List_Insert(link->Group, obj);
        if (link->node != NODE_NIL) {
            link->id = id;
            link->active = 1;
            return 1;
        }
        link->id = NODE_NIL;
        link->active = 0;
    }
    return 0;
}
RE_HOOK(0x00402109, AiLink_Set);

void __cdecl Ai_ClearTarget(AiRec* ai)
{
    AiLink_Clear(&ai->target);
}
RE_HOOK(0x0040262E, Ai_ClearTarget);

// list[0] holds the entry count, then entries separated by '|'. Copies entry `index` to out
// and returns index + 1, or 0 when it is the last entry or does not exist.
s32 __cdecl Ai_GetChoice(char* list, s32 index, char* out)
{
    s32 n = 0;
    char* p = list;
    do {
        char* q = p + 1;
        if (*q == '\0')
            return 0;
        if (*q == '|') {
            q = p + 2;
            n++;
        } else if (p[2] == '\0') {
            n++;
        }
        p = q;
    } while (n != index);
    for (; *p != '\0' && *p != '|'; p++)
        *out++ = *p;
    *out = '\0';
    return (*p == '\0') ? 0 : index + 1;
}
RE_HOOK(0x00401610, Ai_GetChoice);

s32 __cdecl Ai_GetRandomChoice(char* list, char* out)
{
    if (*list == '\0') {
        *out = '\0';
        return 0;
    }
    return Ai_GetChoice(list, crt_rand() % (s32)*list, out);
}
RE_HOOK(0x004016D0, Ai_GetRandomChoice);

// 0x00401711: condition hook for mission flags above 0x80 (AiMove_TestFlag); always false.
u8 __cdecl Ai_ReturnFalse(void* ai, s32 flag)
{
    (void)ai;
    (void)flag;
    return 0;
}
RE_HOOK(0x00401711, Ai_ReturnFalse);

// 0x00401718: the AI's object goes away. `destroyed` is 0 when it only leaves (out of range):
// then the level record is put back on the map (optionally at the object's current position)
// so it can be created again. Group counters: groupCount is decremented either way,
// groupCount2 (kills) is incremented when destroyed. Objects created from a level record also
// apply its game flags (ai->applyFlags). Returns 1.
u8 __cdecl Ai_OnDestroyed(AiRec* ai, u8 destroyed, void* l3dParam, u8 savePos, s32* flags)
{
    ObjActor* actor = l3dParam;
    if (ai->healthIsValue == 0) {
        if (l3dParam == NULL)
            Assert_Fail("l3dParam != NULL", k_aiFile, 0x193);
        actor->hdr.objId = NODE_NIL;
        if (destroyed == 0 && ai->ownsObject == 0 && ai->leftByPath == 0) {
            if (savePos == 1)
                actor->hdr.pos = Obj_GetFrame(ai->MyID)->pos;
            Map_AllocNode(l3dParam, (ObjFrame*)&actor->hdr.pos);
        }
    } else {
        if (actor->hdr.objId == ai->MyID)
            actor->hdr.objId = NODE_NIL;
        if (destroyed == 0 && ai->ownsObject == 0 && ai->leftByPath == 0) {
            if (ai->groupCount != NULL)
                *ai->groupCount = *ai->groupCount - 1;
        } else {
            if (ai->groupCount != NULL)
                *ai->groupCount = *ai->groupCount - 1;
            if (ai->groupCount2 != NULL)
                *ai->groupCount2 = *ai->groupCount2 + 1;
        }
    }
    if (ai->applyFlags != 0 && flags != NULL)
        Actor_ApplyFlags(flags[0], flags[1], flags[2], flags[3], flags[4], flags[5]);
    return 1;
}
RE_HOOK(0x00401718, Ai_OnDestroyed);

// 0x004018df: store the object's position and Euler angles in its level record.
void __cdecl Ai_SaveState(AiRec* ai, void* l3dParam)
{
    if (ai->healthIsValue == 0) {
        LevelActor* actor = l3dParam;
        ObjFrame* frame = Obj_GetFrame(ai->MyID);
        f32 euler[3];
        Frame_GetEuler(frame, euler);
        actor->pos = frame->pos;
        memcpy(&actor->euler, euler, sizeof(euler));
    }
}
RE_HOOK(0x004018DF, Ai_SaveState);

// ---------------------------------------------------------------------------------------------
// Range and view tests (0x004011bf..0x004015a7). `frame` is a position followed by a forward
// vector. The angle helpers return degrees. The tests return their result in AL.
#define k_aiOne      RE_GLOBAL(0x005BF2C4, f32)   // 1.0
#define k_aiZero     RE_GLOBAL(0x005BF2C8, f32)   // 0.0
#define k_aiRadToDeg RE_GLOBAL(0x005BF2CC, f32)   // 57.29578

static inline f32 Ai_Cos(f32* frame, HalVec3* delta)
{
    f32 dot = hal_VecDot(&((ObjFrame*)frame)->fwd, delta);
    f32 fwdLen = hal_VecLength(&((ObjFrame*)frame)->fwd);
    return dot / (hal_VecLength(delta) * fwdLen);
}

// 0x004011bf: target inside the infinite vertical cylinder of `radius` and in front within
// cosLimit. Within 1 unit (squared xz) any target not behind (cos >= 0) passes.
u8 __cdecl Ai_InRangeXZ(f32* frame, f32 radius, f32 cosLimit, f32* target)
{
    HalVec3 d;
    d.x = target[0] - frame[0];
    d.y = target[1] - frame[1];
    d.z = target[2] - frame[2];
    f32 d2 = d.x * d.x + d.z * d.z;
    if (!(radius * radius >= d2))
        return 0;
    f32 c = Ai_Cos(frame, &d);
    if (!(d2 >= k_aiOne) && c >= k_aiZero)
        return 1;
    if (!(c >= cosLimit))
        return 0;
    return 1;
}
RE_HOOK(0x004011BF, Ai_InRangeXZ);

// 0x0040127f: Ai_InRangeXZ without the close-range case; *outDist = |target - pos|.
u8 __cdecl Ai_InRangeXZEx(f32* frame, f32 radius, f32 cosLimit, f32* target, f32* outDist)
{
    HalVec3 d;
    d.x = target[0] - frame[0];
    d.y = target[1] - frame[1];
    d.z = target[2] - frame[2];
    if (!(radius * radius >= d.x * d.x + d.z * d.z))
        return 0;
    if (!(Ai_Cos(frame, &d) >= cosLimit))
        return 0;
    *outDist = hal_VecLength(&d);
    return 1;
}
RE_HOOK(0x0040127F, Ai_InRangeXZEx);

// The turn axis forward x delta, normalized unless it is zero.
static inline void Ai_TurnAxis(f32* frame, HalVec3* delta, HalVec3* out)
{
    HalVec3 axis;
    hal_VecCross(&axis, &((ObjFrame*)frame)->fwd, delta);
    if (hal_VecLength(&axis) != k_aiZero)
        hal_VecNormalize(&axis);
    *out = axis;
}

// 0x00401322: as Ai_InRangeXZEx, but the direction is normalized first and *outAxis gets the
// turn axis towards the target. `unused` is never read.
u8 __cdecl Ai_InViewCone(f32* frame, f32 radius, f32 cosLimit, f32* target, f32 unused, HalVec3* outAxis)
{
    (void)unused;
    HalVec3 d;
    d.x = target[0] - frame[0];
    d.y = target[1] - frame[1];
    d.z = target[2] - frame[2];
    if (!(radius * radius >= d.x * d.x + d.z * d.z))
        return 0;
    hal_VecNormalize(&d);
    f32 c = Ai_Cos(frame, &d);
    if (!(c >= cosLimit))
        return 0;
    (void)(Math_Acos(c) * k_aiRadToDeg);   // computed and dropped
    Ai_TurnAxis(frame, &d, outAxis);
    return 1;
}
RE_HOOK(0x00401322, Ai_InViewCone);

// 0x0040141c: angle in degrees between the forward vector and the target; *outAxis = turn axis.
f32 __cdecl Ai_AngleTo(f32* frame, f32* target, HalVec3* outAxis)
{
    HalVec3 d;
    d.x = target[0] - frame[0];
    d.y = target[1] - frame[1];
    d.z = target[2] - frame[2];
    f32 angle = Math_Acos(Ai_Cos(frame, &d)) * k_aiRadToDeg;
    Ai_TurnAxis(frame, &d, outAxis);
    return angle;
}
RE_HOOK(0x0040141C, Ai_AngleTo);

// 0x004014db: Ai_AngleTo that also stores the distance in *outDist.
f32 __cdecl Ai_AngleToEx(f32* frame, f32* target, HalVec3* outAxis, f32* outDist)
{
    HalVec3 d;
    d.x = target[0] - frame[0];
    d.y = target[1] - frame[1];
    d.z = target[2] - frame[2];
    *outDist = hal_VecLength(&d);
    f32 angle = Math_Acos(Ai_Cos(frame, &d)) * k_aiRadToDeg;
    Ai_TurnAxis(frame, &d, outAxis);
    return angle;
}
RE_HOOK(0x004014DB, Ai_AngleToEx);

// 0x004015a7: is the sphere inside the view of any active viewport (one in this build)?

u8 __cdecl Ai_IsVisible(HalVec3* center, f32 radius)
{
    for (s32 i = 0; i < 1; i++) {
        Viewport* vp = &g_Viewports[i];
        f32 depth;
        if (vp->active != 0 && (u8)hal_SphereInView(&vp->view, NULL, center, radius, &depth) != 0)
            return 1;
    }
    return 0;
}
RE_HOOK(0x004015A7, Ai_IsVisible);

// ---------------------------------------------------------------------------------------------
// Movement helpers (0x004019be, 0x00402b49, 0x00402c27).
#define k_aiDegToRad  RE_GLOBAL(0x005BF2D0, f32)   // 0.017453292
#define k_aiQuarter   RE_GLOBAL(0x005BF2D4, f32)   // 0.25
#define k_aiThirtieth RE_GLOBAL(0x005BF2D8, f32)   // 1/30
#define k_aiMinTurn   RE_GLOBAL(0x005BF2E8, double) // 0.1 degrees
#define k_aiHalfRange RE_GLOBAL(0x005BF2E4, f32)   // 64.0: (rand & 0x7f) - 64 is -64..63
#define k_aiWobbleDeg RE_GLOBAL(0x005BF2F0, f32)   // 0.35433072 = 45 / 127
#define g_AiWobblePitch RE_GLOBAL(0x00645A14, f32) // shared by every AI: last random angles
#define g_AiWobbleRoll  RE_GLOBAL(0x00645A10, f32)

// 0x004019be: wander parameters. The cones are stored as cosines, the rates quartered; the timer
// gets a random start delay of 0..29 frames at 30 Hz.
void __cdecl Ai_InitWander(void* ai, f32 coneA, f32 rateA, f32 coneB, f32 rateB)
{
    AiTarget* t = &((AiRec*)ai)->target;
    t->cosLimit = (f32)crt_cos((double)(coneA * k_aiDegToRad));
    t->range = rateA * k_aiQuarter;
    t->playerCosLimit = (f32)crt_cos((double)(coneB * k_aiDegToRad));
    t->playerRange = rateB * k_aiQuarter;
    s32 r = crt_rand() % 30;
    t->timer = (f32)r * k_aiThirtieth;
    t->enabled = 1;
    t->idleOnly = 0;
    t->playerLock = 0;
}
RE_HOOK(0x004019BE, Ai_InitWander);

// 0x00402b49: steer towards the target's position (limited by AiMove_SteerToward to
// maxDist) and turn the frame's axes by the angle, clamped to +-rate degrees.
// Turns under 0.1 degrees are skipped.
void __cdecl Ai_TurnToLeader(void* ai, ObjFrame* frame, f32 maxDist, f32 rate)
{
    f32 leaderBuf[12];   // frame + velocity (0x30 bytes, Ai_GetTargetFrame copies all of it)
    f32* leader = Ai_GetTargetFrame(ai, leaderBuf);
    HalVec3 axis;
    AiMove_SteerToward(frame, leader, maxDist, &axis.x);
    f32 target[3] = { axis.x, axis.y, axis.z };
    f32 angle = Ai_AngleTo((f32*)frame, target, &axis);
    if (!(crt_fabs((double)angle) > k_aiMinTurn))
        return;
    if (angle > rate)
        angle = rate;
    else if (-rate > angle)
        angle = -rate;
    HalQuat q;
    hal_QuatFromAxisAngle(&q, &axis, angle);
    HalVec3* a1 = &frame->fwd;
    HalVec3* a2 = &frame->up;
    hal_QuatRotateVector(&q, a1, a1);
    hal_QuatRotateVector(&q, a2, a2);
}
RE_HOOK(0x00402B49, Ai_TurnToLeader);

// 0x00402c27: random jitter of amplitude guns[0].cone * 45/127 degrees about (axis2 x axis1) and
// axis2. The two angles are globals: with (u8)mode != 0 the last angles (of any AI) are reused.
void __cdecl Ai_Wobble(void* ai, ObjFrame* frame, s32 mode)
{
    s8 amount = (s8)((AiRec*)ai)->guns[0].cone;
    if (amount == 0)
        return;
    HalVec3* a1 = &frame->fwd;
    HalVec3* a2 = &frame->up;
    HalVec3 side;
    hal_VecCross(&side, a2, a1);
    if ((u8)mode == 0) {
        f32 amp = (f32)amount * k_aiWobbleDeg;
        s32 r = crt_rand() & 0x7f;
        g_AiWobblePitch = (f32)(((long double)r - k_aiHalfRange) / ((long double)k_aiHalfRange / amp));
        r = crt_rand() & 0x7f;
        g_AiWobbleRoll = (f32)(((long double)r - k_aiHalfRange) / ((long double)k_aiHalfRange / amp));
    }
    HalQuat qa, qb, q;
    hal_QuatFromUnitAxisAngle(&qa, &side, g_AiWobblePitch);
    hal_QuatFromUnitAxisAngle(&qb, a2, g_AiWobbleRoll);
    hal_QuatMul(&qb, &qa, &q);
    hal_QuatRotateVector(&q, a1, a1);
    hal_QuatRotateVector(&q, a2, a2);
}
RE_HOOK(0x00402C27, Ai_Wobble);

// ---------------------------------------------------------------------------------------------
// Target queries (0x00402d26..0x004034bb). Ai_CollectTargets: the objects of one list that a
// ray hits (model test), nearest first, the ray cut short by the terrain. Ai_FindBestTarget:
// the objects of several lists inside a cone and a distance band, best first.

// 0x00403127
void __cdecl Ai_SwapTargets(f32* keys, u16* ids, s32 i, s32 j)
{
    f32 k = keys[i];
    keys[i] = keys[j];
    keys[j] = k;
    u16 id = ids[i];
    ids[i] = ids[j];
    ids[j] = id;
}
RE_HOOK(0x00403127, Ai_SwapTargets);

// 0x00403042: quicksort of keys[lo..hi] (and ids with them), smallest first. The pivot is the
// middle element; a NaN key counts as smaller.
void __cdecl Ai_SortTargets(f32* keys, u16* ids, s32 lo, s32 hi)
{
    if (lo >= hi)
        return;
    Ai_SwapTargets(keys, ids, lo, (lo + hi) / 2);
    s32 last = lo;
    for (s32 i = lo + 1; i <= hi; i++) {
        if (!(keys[i] >= keys[lo]))
            Ai_SwapTargets(keys, ids, ++last, i);
    }
    Ai_SwapTargets(keys, ids, lo, last);
    Ai_SortTargets(keys, ids, lo, last - 1);
    Ai_SortTargets(keys, ids, last + 1, hi);
}
RE_HOOK(0x00403042, Ai_SortTargets);

// Next object of q->iter that the ray hits; its hit distance goes to q->hitDist.
static u16 Ai_NextRayHit(AiRayQuery* q, u16 id)
{
    for (; id != NODE_NIL; id = List_Next(&q->iter)) {
        GameObj* obj = Obj_Get(id);
        WorldHit hit;
        if (Model_RayTest(obj->inst, &q->origin, &q->delta, &hit) != 0) {
            q->hitDist = hit.frac;
            return id;
        }
    }
    q->done = 1;
    return NODE_NIL;
}

// 0x00402e41: start a ray query from ray (pos, then direction at +0xc) over q->range along
// the direction; the terrain shortens it (q->range becomes the terrain hit distance). Returns
// the first object of `list` the ray hits, or 0xffff.
u16 __cdecl Ai_FindVisibleTarget(f32* ray, u16 list, AiRayQuery* q)
{
    q->done = 0;
    memcpy(&q->origin, ray, sizeof(HalVec3));
    q->hitDist = 0.0f;
    q->count = 0;
    q->delta.x = ray[3] * q->range;
    q->delta.y = ray[4] * q->range;
    q->delta.z = ray[5] * q->range;
    WorldHit hit;
    if (World_LineOfSight(&q->origin, &q->delta, g_HeightCache, &hit) != 0) {
        q->delta.x = hit.pos.x - q->origin.x;
        q->delta.y = hit.pos.y - q->origin.y;
        q->delta.z = hit.pos.z - q->origin.z;
        q->range = hit.dist;
    }
    return Ai_NextRayHit(q, List_First(list, &q->iter));
}
RE_HOOK(0x00402E41, Ai_FindVisibleTarget);

// 0x00402f9d: next object the ray hits, or 0xffff (also once the query is done).
u16 __cdecl Ai_FindTargetInList(AiRayQuery* q)
{
    if (q->done != 0)
        return NODE_NIL;
    return Ai_NextRayHit(q, List_Next(&q->iter));
}
RE_HOOK(0x00402F9D, Ai_FindTargetInList);

// 0x00402d26: up to 8 ray hits in q->ids / q->dists, nearest first. Returns the count.
s32 __cdecl Ai_CollectTargets(f32* ray, u16 list, AiRayQuery* q)
{
    u16 id = Ai_FindVisibleTarget(ray, list, q);
    while (q->count < 8 && id != NODE_NIL) {
        q->dists[q->count] = q->hitDist;
        q->ids[q->count] = id;
        q->count++;
        id = Ai_FindTargetInList(q);
    }
    if (q->count > 2) {
        Ai_SortTargets(q->dists, q->ids, 0, q->count - 1);
    } else if (q->count == 2 && q->dists[0] > q->dists[1]) {
        f32 d = q->dists[0];
        u16 i = q->ids[0];
        q->dists[0] = q->dists[1];
        q->ids[0] = q->ids[1];
        q->dists[1] = d;
        q->ids[1] = i;
    }
    return q->count;
}
RE_HOOK(0x00402D26, Ai_CollectTargets);

// 0x0040318d: objects of the lists q->lists (0xff-terminated g_ObjListIds indices) inside the
// cone q->coneDeg around q->dir and between minRange and maxRange of q->pos, except
// q->ignoreId (and, with skipFlag100, objects with flag 0x100). The position is the model
// centre, else the frame. Up to 32 in q->ids sorted by distance + (1 - cos) * 100. Returns
// the count; q->ids[0] is 0xffff when there is none.
s32 __cdecl Ai_FindBestTarget(AiConeQuery* q)
{
    f32 keys[32];
    s32 n = 0;
    f32 cosLimit = (f32)crt_cos((double)(q->coneDeg * k_aiDegToRad));
    q->ids[0] = NODE_NIL;
    for (s32 i = 0; q->lists[i] != 0xff; i++) {
        ObjListIter it;
        for (u16 id = List_First(g_ObjListIds[q->lists[i]], &it); id != NODE_NIL; id = List_Next(&it)) {
            if (id == q->ignoreId)
                continue;
            GameObj* obj = Obj_Get(id);
            if (q->skipFlag100 != 0 && (obj->flags & OBJF_NO_TARGET) != 0)
                continue;
            HalVec3 d;
            f32* p;
            if (obj->inst != NULL) {
                Object_GetCenter(obj->inst, &d);
                p = &d.x;
            } else if (obj->frame != NULL) {
                p = (f32*)obj->frame;
            } else {
                continue;
            }
            d.x = p[0] - q->pos.x;
            d.y = p[1] - q->pos.y;
            d.z = p[2] - q->pos.z;
            f32 d2 = d.x * d.x + d.y * d.y + d.z * d.z;
            if (!(q->maxRange * q->maxRange >= d2))
                continue;
            if (q->minRange * q->minRange > d2)
                continue;
            f32 dot = hal_VecDot(&q->dir, &d);
            f32 c = dot / hal_VecLength(&d);
            if (!(c >= cosLimit))
                continue;
            q->ids[n] = id;
            keys[n] = (f32)(crt_sqrt((double)d2) + (double)((k_aiOne - c) * k_percent));
            n++;
            if (n == 32)
                goto sort;
        }
    }
sort:
    if (n > 2) {
        Ai_SortTargets(keys, q->ids, 0, n - 1);
    } else if (n == 2 && keys[0] > keys[1]) {
        f32 k = keys[0];
        u16 id = q->ids[0];
        keys[0] = keys[1];
        q->ids[0] = q->ids[1];
        keys[1] = k;
        q->ids[1] = id;
    }
    return n;
}
RE_HOOK(0x0040318D, Ai_FindBestTarget);

// x87 `fcomp 0.0; test ah,0x40`: NaN counts as zero.
static inline bool X87IsZeroAi(f32 x)
{
    return !(x < 0.0f || x > 0.0f);
}

// ---- target selection ------------------------------------------------------------------------

// Percent chances per difficulty (g_Difficulty) for an AI with mode 1 to consider the player:
// the plain roll when another target was found, and the "player first" roll that also uses the
// player cone/range and drops the target found so far once the player is in range.
#define g_AiPlayerPickChance  RE_ARRAY(0x005E8030, s32)   // 20, 40, 60, 80
#define g_AiPlayerFirstChance RE_ARRAY(0x005E8040, s32)   // 0, 20, 40, 60

// Nearest object (by Ai_InRangeXZEx distance) of the given lists inside the AI's cone and range.
// Each list is walked until its end or the first object with flag 0x10.
static u16 Ai_FindNearest(AiRec* ai, const u16* lists, s32 count, bool idleOnly, f32* bestDist)
{
    AiTarget* t = &ai->target;
    u16 best = NODE_NIL;
    *bestDist = 0.0f;
    for (s32 i = 0; i < count; i++) {
        ObjListIter it;
        u16 TargetID = List_First(g_ObjListIds[lists[i]], &it);
        if (TargetID == ai->MyID)
            Assert_Fail("TargetID != AI->Common.MyID", k_aiFile, 0x2d3);
        while (TargetID != NODE_NIL && !(Obj_Get(TargetID)->flags & OBJF_AI_IGNORE)) {
            if (!idleOnly || Obj_GetAiMode(TargetID) == SIDE_FRIEND) {
                f32 dist;
                f32* tf = (f32*)Obj_GetFrame(TargetID);
                if (Ai_InRangeXZEx((f32*)Obj_GetFrame(ai->MyID), t->range, t->cosLimit, tf, &dist) == 1 &&
                    (best == NODE_NIL || !(dist >= *bestDist))) {   // x87: NaN counts as nearer
                    *bestDist = dist;
                    best = TargetID;
                }
            }
            TargetID = List_Next(&it);
        }
    }
    return best;
}

// 0x00401a6a: once a second (while target.enabled), pick the AI's target and link it in
// ai->target. A named actor (target.actorName) wins if it exists. Otherwise the nearest object
// in range of class mode1 (target.mode1 unless 6), then of class mode2; class 6 clears the
// target. Mode-1 AIs may then pick the player instead (difficulty rolls). Returns 1 when a
// target is linked.
//   class: 0 player list, 1/2/3 one list per side (GROUND, AIR, BUILDING of the other side),
//   4 all three and MARKED, 5 OBJLIST_x_MARKED; 7-10 = 0-3 limited to targets with AI mode 0 (7 = player list
//   as 0; 8-10 also skip the player roll, like 0).
u8 __cdecl Ai_SelectTarget(void* aiRec, s32 mode1, s32 mode2, f32 dt)
{
    AiRec* ai = (AiRec*)aiRec;
    AiTarget* t = &ai->target;
    AiLink* link = t;
    if (t->enabled == 0)
        return 0;
    t->timer = t->timer - dt;
    if (t->timer > 0.0f)
        return 0;
    t->timer = 1.0f;

    if (t->actorName != NULL) {
        LevelActor* actor = Actor_Find(t->actorName);
        if (actor != NULL) {
            u16 id = actor->objId;
            if (id != NODE_NIL && !(Obj_Get(id)->flags & OBJF_AI_IGNORE)) {
                AiLink_Clear(link);
                if ((u8)AiLink_Set(link, id) == 1)
                    return 1;
            }
        }
    }

    if (t->mode1 != AITARGET_NONE)
        mode1 = t->mode1;
    if (t->mode2 != AITARGET_NONE)
        mode2 = t->mode2;

    const bool side1 = ai->mode == SIDE_ENEMY;
    u16 lists[4];
    s32 count;
    bool noPlayerRoll, idleOnly;
    u16 best;
    f32 bestDist;
    for (;;) {
        count = 1;
        noPlayerRoll = false;
        idleOnly = false;
        switch (mode1) {
        case AITARGET_IDLE_PLAYER:
            idleOnly = true;
            // fall through
        case AITARGET_PLAYER:
            lists[0] = OBJLIST_PLAYER;
            noPlayerRoll = true;
            break;
        case AITARGET_IDLE_GROUND:
            noPlayerRoll = true;
            idleOnly = true;
            // fall through
        case AITARGET_GROUND:
            lists[0] = side1 ? OBJLIST_FRIEND_GROUND : OBJLIST_ENEMY_GROUND;
            break;
        case AITARGET_IDLE_AIR:
            noPlayerRoll = true;
            idleOnly = true;
            // fall through
        case AITARGET_AIR:
            lists[0] = side1 ? OBJLIST_FRIEND_AIR : OBJLIST_ENEMY_AIR;
            break;
        case AITARGET_IDLE_BUILDING:
            noPlayerRoll = true;
            idleOnly = true;
            // fall through
        case AITARGET_BUILDING:
            lists[0] = side1 ? OBJLIST_FRIEND_BUILDING : OBJLIST_ENEMY_BUILDING;
            break;
        case AITARGET_ANY:
            if (side1) {
                lists[0] = OBJLIST_FRIEND_MARKED;
                lists[1] = OBJLIST_FRIEND_AIR;
                lists[2] = OBJLIST_FRIEND_GROUND;
                lists[3] = OBJLIST_FRIEND_BUILDING;
            } else {
                lists[0] = OBJLIST_ENEMY_MARKED;
                lists[1] = OBJLIST_ENEMY_AIR;
                lists[2] = OBJLIST_ENEMY_GROUND;
                lists[3] = OBJLIST_ENEMY_BUILDING;
            }
            count = 4;
            break;
        case AITARGET_MARKED:
            lists[0] = side1 ? OBJLIST_FRIEND_MARKED : OBJLIST_ENEMY_MARKED;
            break;
        case AITARGET_NONE:
            AiLink_Clear(link);
            return 0;
        default:
            break;   // (lists[0] left as it is: uninitialised on the first pass)
        }
        best = Ai_FindNearest(ai, lists, count, idleOnly, &bestDist);
        if (best != NODE_NIL || mode2 == 6)
            break;
        mode1 = mode2;
        mode2 = 6;
    }

    if (!noPlayerRoll && ai->mode == SIDE_ENEMY) {
        bool roll = false;
        if (best == NODE_NIL)
            roll = true;
        else if (crt_rand() % 100 < g_AiPlayerPickChance[g_Difficulty])
            roll = true;
        bool playerFirst = false;
        f32 range, cosLimit;
        if (crt_rand() % 100 < g_AiPlayerFirstChance[g_Difficulty]) {
            roll = true;
            playerFirst = true;
            range = t->playerRange;
            cosLimit = t->playerCosLimit;
        } else {
            range = t->range;
            cosLimit = t->cosLimit;
        }
        if (roll) {
            ObjListIter it;
            u16 id = List_First(g_ObjListIds[OBJLIST_PLAYER], &it);
            while (id != NODE_NIL && !(Obj_Get(id)->flags & OBJF_AI_IGNORE)) {
                f32 dist;
                f32* tf = (f32*)Obj_GetFrame(id);
                if (Ai_InRangeXZEx((f32*)Obj_GetFrame(ai->MyID), range, cosLimit, tf, &dist) == 1) {
                    if (playerFirst) {
                        playerFirst = false;
                        best = NODE_NIL;
                    }
                    if (best == NODE_NIL || !(dist >= bestDist)) {
                        bestDist = dist;
                        best = id;
                        idleOnly = true;
                    }
                }
                id = List_Next(&it);
            }
        }
    }

    if (best == Player_GetObjId(0) || t->playerLock == 1) {
        t->playerLock = t->playerLock == 0 ? 1 : 0;
        t->timer = 5.0f;
    }
    t->idleOnly = idleOnly;
    AiLink_Clear(link);
    if (best == NODE_NIL)
        return 0;
    return (u8)AiLink_Set(link, best);
}
RE_HOOK(0x00401A6A, Ai_SelectTarget);

// ---- target link checks (0x0040217a..0x0040262e) ----------------------------------------------

// Linked target id, or 0xffff (unlinking it) when the link is not set up or the target is dead.
static u16 Ai_LiveTarget(AiTarget* t)
{
    if (t->enabled == 0 || t->active == 0 || t->Group == NODE_NIL || t->node == NODE_NIL || t->id == NODE_NIL)
        return NODE_NIL;
    u16 id = List_First(t->Group, NULL);
    if (id == NODE_NIL || (Obj_Get(id)->flags & OBJF_AI_IGNORE)) {
        AiLink_Clear(t);
        return NODE_NIL;
    }
    return id;
}

// 0x0040217a
u8 __cdecl Ai_HasTarget(void* aiRec)
{
    return Ai_LiveTarget(&((AiRec*)aiRec)->target) != NODE_NIL ? 1 : 0;
}
RE_HOOK(0x0040217A, Ai_HasTarget);

// 0x00402230
u8 __cdecl Ai_TargetInPlayerRange(void* aiRec)
{
    AiRec* ai = (AiRec*)aiRec;
    AiTarget* t = &ai->target;
    u16 id = Ai_LiveTarget(t);
    if (id == NODE_NIL)
        return 0;
    f32* tf = (f32*)Obj_GetFrame(id);
    return Ai_InRangeXZ((f32*)Obj_GetFrame(ai->MyID), t->playerRange, t->playerCosLimit, tf) == 1 ? 1 : 0;
}
RE_HOOK(0x00402230, Ai_TargetInPlayerRange);

// 0x0040232f
u8 __cdecl Ai_TargetInRange(void* aiRec)
{
    AiRec* ai = (AiRec*)aiRec;
    AiTarget* t = &ai->target;
    u16 id = Ai_LiveTarget(t);
    if (id == NODE_NIL)
        return 0;
    f32* tf = (f32*)Obj_GetFrame(id);
    return Ai_InRangeXZ((f32*)Obj_GetFrame(ai->MyID), t->range, t->cosLimit, tf) == 1 ? 1 : 0;
}
RE_HOOK(0x0040232F, Ai_TargetInRange);

// 0x0040242d: range is scaled by 0.25 (5bf2d4), the cone is in degrees.
u8 __cdecl Ai_TargetInCone(void* aiRec, f32 range, f32 coneDeg)
{
    AiRec* ai = (AiRec*)aiRec;
    u16 id = Ai_LiveTarget(&ai->target);
    if (id == NODE_NIL)
        return 0;
    f32* tf = (f32*)Obj_GetFrame(id);
    f32 cosLimit = (f32)crt_cos((double)(coneDeg * 0.017453292f));
    return Ai_InRangeXZ((f32*)Obj_GetFrame(ai->MyID), range * 0.25f, cosLimit, tf) == 1 ? 1 : 0;
}
RE_HOOK(0x0040242D, Ai_TargetInCone);

// 0x00402549
f32* __cdecl Ai_GetTargetFrame(void* aiRec, f32* out)
{
    u16 grp = ((AiRec*)aiRec)->target.Group;
    if (grp == NODE_NIL)
        Assert_Fail("grp != NODE_NIL", k_aiFile, 0x3c6);
    GameObj* obj = Obj_Get(List_First(grp, NULL));
    if (out == NULL || obj->inst == NULL)
        return (f32*)obj->frame;
    hal_MemCopy(out, obj->frame, 0x30);
    Object_GetCenter(obj->inst, (HalVec3*)out);
    return out;
}
RE_HOOK(0x00402549, Ai_GetTargetFrame);

// 0x004025e1
u16 __cdecl Ai_GetTargetId(void* aiRec)
{
    u16 grp = ((AiRec*)aiRec)->target.Group;
    if (grp == NODE_NIL)
        Assert_Fail("grp != NODE_NIL", k_aiFile, 0x3df);
    return List_First(grp, NULL);
}
RE_HOOK(0x004025E1, Ai_GetTargetId);

// ---- guns and firing -------------------------------------------------------------------------

// 0x00402644 / 0x0040265a: object flag 0x10 (skipped by target selection and the link checks).
void __cdecl Obj_SetFlag10(GameObj* obj)
{
    obj->flags |= OBJF_AI_IGNORE;
}
RE_HOOK(0x00402644, Obj_SetFlag10);

void __cdecl Obj_ClearFlag10(GameObj* obj)
{
    obj->flags &= ~OBJF_AI_IGNORE;
}
RE_HOOK(0x0040265A, Obj_ClearFlag10);

// 0x00402b28
f32 __cdecl Ai_GetDamageScale(void* ai)
{
    return ((AiRec*)ai)->guns[0].damageScale;
}
RE_HOOK(0x00402B28, Ai_GetDamageScale);

// 0x00402b36
u8 __cdecl Ai_SetDamageScale(void* ai, u32 rawFloat)
{
    memcpy(&((AiRec*)ai)->guns[0].damageScale, &rawFloat, sizeof(rawFloat));
    return 1;
}
RE_HOOK(0x00402B36, Ai_SetDamageScale);

// 0x00402a26
u16 __cdecl Ai_FireWeapon(void* aiRec, s32 type, ObjFrame* frame, const f32* spread, s32 flags, f32 speed,
                          f32 delay)
{
    AiRec* ai = (AiRec*)aiRec;
    u16 shot = (u16)Weapon_Fire(type, ai->MyID, frame, spread, (u8)flags, speed, Ai_GetDamageScale(ai));
    if (delay >= 0.0f) {   // x87: skipped for NaN too
        LaserModifyMsg m = {};
        m.kind = SHOTMOD_RANGE;
        m.value = delay;
        m.mode = delay == 0.0f ? 2 : 1;
        msg_SendToList(shot, MSG_MODIFY_SHOT, &m);
    }
    return shot;
}
RE_HOOK(0x00402A26, Ai_FireWeapon);

// 0x00402ac6: gun burst delay, only for an armed gun with a callback.
static void __cdecl AiGun_SetTarget(AiGun* gun, f32 delay)
{
    if (gun->callback != NULL && gun->armed != 0)
        gun->delay = delay;
}
RE_HOOK(0x00402AC6, AiGun_SetTarget);

// 0x00402ae9
void __cdecl Ai_SetGunTarget(void* ai, f32 delay, s32 which)
{
    AiGun_SetTarget(&((AiRec*)ai)->guns[which == 0 ? 0 : 1], delay);
}
RE_HOOK(0x00402AE9, Ai_SetGunTarget);

// ---- gun timers (0x00402672..0x00402a26) --------------------------------------------------------

static inline f32 Ai_BitsToF32(s32 bits)
{
    f32 f;
    memcpy(&f, &bits, 4);
    return f;
}

typedef s32(__cdecl* AiGunCallback)(GameObj* obj, s32 burst);

// 0x00402672
static void __cdecl AiGun_Setup(AiGun* gun, f32 period, f32 pause, f32 shots, f32 variance, void* callback,
                                f32 e, f32 f, f32 coneDeg)
{
    gun->period = period;
    gun->pause = pause;
    gun->shots = (s16)(s32)shots;
    if (gun->shots == 0)
        gun->shots++;
    gun->variance = variance;
    gun->callback = callback;
    gun->timer = 0.0f;
    gun->armed = 1;
    gun->shot = 0;
    gun->delay = 0.0f;
    gun->burst = 0;
    gun->damageScale = 1.0f;
    gun->rangeX100 = (s16)(s32)(f * 100.0f);
    gun->unk_26 = (s16)(s32)(e * 100.0f);
    if (coneDeg > 45.0f)
        coneDeg = 45.0f;
    gun->cone = (u8)(s32)(coneDeg * 2.8222222f);
    gun->blocked = 0;
    gun->fireRange = 0.0f;
}
RE_HOOK(0x00402672, AiGun_Setup);

// 0x00402761: the float arguments arrive as bit patterns (see ai.h).
void __cdecl Ai_SetupGun(void* ai, s32 period, s32 pause, s32 shots, s32 variance, void* callback, s32 which,
                         f32 e, f32 f, s32 coneDeg)
{
    AiGun* gun = &((AiRec*)ai)->guns[which == 0 ? 0 : 1];
    AiGun_Setup(gun, Ai_BitsToF32(period), Ai_BitsToF32(pause), Ai_BitsToF32(shots), Ai_BitsToF32(variance),
                callback, e, f, Ai_BitsToF32(coneDeg));
}
RE_HOOK(0x00402761, Ai_SetupGun);

// 0x004027bc: per-frame gun timer. When the shot timer runs out the callback fires (burst 0);
// after `shots` shots the gun pauses (`pause` seconds, unarmed) or starts over. While a burst
// delay runs, every expiry calls the callback with an increasing burst number. A callback
// returning nonzero detaches it (the gun stops). `unused` is never read.
static void __cdecl AiGun_Update(AiRec* ai, AiGun* gun, f32 dt, s32 unused)
{
    (void)unused;
    if (gun->callback == NULL)
        return;
    AiGunCallback cb;
    gun->timer = gun->timer - dt;
    if (gun->timer > 0.0f && !(gun->delay > 0.0f))
        return;

    if (gun->delay > 0.0f) {
        gun->delay = gun->delay - dt;
        if (!(gun->delay > 0.0f) && gun->armed != 0) {
            gun->delay = 0.0f;
            gun->burst++;
            cb = (AiGunCallback)gun->callback;
            if (cb(Obj_Get(ai->MyID), gun->burst) != 0)
                gun->callback = NULL;
        }
        return;
    }

    if (gun->armed == 0) {
        // End of the pause: re-arm, the next update fires.
        gun->timer = 0.0f;
        gun->armed = 1;
        gun->shot = 0;
        gun->delay = 0.0f;
        gun->burst = 0;
        return;
    }

    gun->delay = 0.0f;
    gun->burst = 0;
    cb = (AiGunCallback)gun->callback;
    if (cb(Obj_Get(ai->MyID), 0) != 0)
        gun->callback = NULL;
    gun->shot++;
    if (gun->shot >= gun->shots) {
        if (!X87IsZeroAi(gun->pause)) {
            gun->armed = 0;
            gun->timer = gun->pause;
            return;
        }
        gun->shot = 0;
    }
    gun->timer = gun->period / (f32)gun->shots;
    if (!X87IsZeroAi(gun->variance)) {
        double t = gun->timer;
        s32 r = crt_rand() & 0x7f;
        gun->timer = (f32)(crt_fabs((double)(((f32)r - 64.0f) / (64.0f / gun->variance))) + t);
    }
}
RE_HOOK(0x004027BC, AiGun_Update);

// 0x004029df
void __cdecl Ai_UpdateGun(void* ai, f32 dt, s32 unused, s32 which)
{
    AiRec* rec = (AiRec*)ai;
    AiGun_Update(rec, &rec->guns[which == 0 ? 0 : 1], dt, unused);
}
RE_HOOK(0x004029DF, Ai_UpdateGun);
