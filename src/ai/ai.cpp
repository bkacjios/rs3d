// AI record helpers (src/ai/ai.c, 0x00401000..0x004034bb): health, mode, object links and
// '|'-separated choice lists. Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/sim.md.
#include "simulation/craft.h"
#include "simulation/extern.h"
#include "simulation/sim.h"

RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));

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
