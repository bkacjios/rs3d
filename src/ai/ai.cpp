// AI record helpers (src/ai/ai.c, 0x00401000..0x004034bb): health, mode, object links and
// '|'-separated choice lists. Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/sim.md.
#include "simulation/craft.h"
#include "simulation/craft_fn.h"
#include "simulation/extern.h"
#include "simulation/sim.h"


#define g_Difficulty  RE_GLOBAL(0x00705508, u32)   // g_Unk705508 in platform's globals
#define k_percent     RE_GLOBAL(0x005BF2C0, f32)   // 100.0

// Health is either a per-difficulty table (healthIsValue == 0) or a plain value.
static s32* Ai_HealthSlot(AiRec* ai)
{
    if (ai->healthIsValue == 0)
        return &((s32*)(uintptr_t)ai->health)[g_Difficulty];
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

// Mode 0..3; the object flags keep 3 - mode in bits 6-7.
void __cdecl Ai_SetMode(AiRec* ai, s16 mode)
{
    ai->mode = mode;
    GameObj* obj = Obj_Get(ai->objId);
    obj->flags = obj->flags & 0xff3f;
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
    if (obj->unk_10 == 0)
        return 3 - ((obj->flags & 0xc0) >> 6);
    return ((AiRec*)(uintptr_t)obj->unk_10)->mode;
}
RE_HOOK(0x004034BB, Obj_GetAiMode);

void __cdecl AiLink_Clear(AiLink* link)
{
    if (link->active == 1 && link->id != 0xffff) {
        if (List_First(link->list, nullptr) != 0xffff)
            Node_Remove(link->node, Obj_Get(link->node));
        link->id = 0xffff;
        link->node = 0xffff;
        link->active = 0;
    }
}
RE_HOOK(0x0040208F, AiLink_Clear);

s32 __cdecl AiLink_Set(AiLink* link, u16 id)
{
    if (id != 0xffff) {
        GameObj* obj = Obj_Get(id);
        link->node = List_Insert(link->list, obj);
        if (link->node != 0xffff) {
            link->id = id;
            link->active = 1;
            return 1;
        }
        link->id = 0xffff;
        link->active = 0;
    }
    return 0;
}
RE_HOOK(0x00402109, AiLink_Set);

void __cdecl Ai_ClearTarget(AiRec* ai)
{
    AiLink_Clear((AiLink*)((u8*)ai + 0x114));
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

// ---------------------------------------------------------------------------------------------
// Range and view tests (0x004011bf..0x004015a7). `frame` is a position followed by a forward
// vector (frame + 3). The angle helpers return degrees. The tests return their result in AL.
#define k_aiOne      RE_GLOBAL(0x005BF2C4, f32)   // 1.0
#define k_aiZero     RE_GLOBAL(0x005BF2C8, f32)   // 0.0
#define k_aiRadToDeg RE_GLOBAL(0x005BF2CC, f32)   // 57.29578

static inline f32 Ai_Cos(f32* frame, HalVec3* delta)
{
    f32 dot = hal_VecDot((HalVec3*)(frame + 3), delta);
    f32 fwdLen = hal_VecLength((HalVec3*)(frame + 3));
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
    hal_VecCross(&axis, (HalVec3*)(frame + 3), delta);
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
