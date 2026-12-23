// frontend/medals.c: medal requirements. "medal_info" holds 19 levels x 3 medals (bronze, silver,
// gold) x 12 bytes. A medal is earned when all five conditions of its record hold.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\medals.c.
#include "frontend/common.h"
#include <math.h>

RE_VAR(0x00647CF4, u8 *, RawRequirements);
RE_VAR_DEF(0x00647CF4, 0x4, u8 *, RawRequirements);
#define g_MedalReqTemp RE_GLOBAL(0x00647CE8, MedalRequirement)

// 0043e0f0
void __cdecl Medal_LoadRequirements(void)
{
    RawRequirements = (u8*)Data_Load("medal_info");
    FE_ASSERT(RawRequirements != NULL, "RawRequirements", "medals.c", 0x35);
}
RE_HOOK(0x0043E0F0, Medal_LoadRequirements);

// Record of the file "medal_info": three per level.
typedef struct MedalRecord {
    f32 time;               // +0x00 minutes
    u16 score;              // +0x04
    u8  percent;            // +0x06
    u8  unk_07;
    u8  lives;              // +0x08
    u8  unk_09;
    u8  other;              // +0x0a
    u8  unk_0b;
} MedalRecord;
RE_LAYOUT(MedalRecord, 0xc);

// 0043e124: The result is a shared static copy (g_MedalReqTemp), valid until the next call.
MedalRequirement* __cdecl Medal_GetRequirement(u8 level, u8 medal_type)
{
    FE_ASSERT(medal_type != 0 && medal_type <= 3, "medal_type >= 1 && medal_type <= 3", "medals.c", 0x41);
    FE_ASSERT(level < MAX_LEVELS, "level < MAX_LEVELS", "medals.c", 0x42);
    const MedalRecord* rec = (const MedalRecord*)RawRequirements + ((u32)level * 3 - 1 + medal_type);
    g_MedalReqTemp.maxTime = (u32)(s32)(rec->time * 60.0f);   // minutes -> seconds
    g_MedalReqTemp.minScore = rec->score;
    g_MedalReqTemp.minPercent = rec->percent;
    g_MedalReqTemp.minLives = rec->lives;
    g_MedalReqTemp.minOther = rec->other;
    return &g_MedalReqTemp;
}
RE_HOOK(0x0043E124, Medal_GetRequirement);

// 0043e1ed
u8 __cdecl Medal_GetPercentDestroyed(MissionStats* s)
{
    if (s->totalTargets == 0)
        return 0;
    u8 pct = (u8)((s->destroyed * 100) / s->totalTargets);   // truncated before the clamp
    if (pct > 100)
        pct = 100;
    return pct;
}
RE_HOOK(0x0043E1ED, Medal_GetPercentDestroyed);

// 0043e29f: bitmask of satisfied conditions (0x1f = all). Bit 0 time (<= limit), 1 score,
// 2 percent destroyed, 3 lives, 4 other.
u8 __cdecl Medal_CheckRequirements(MedalRequirement* r, MissionStats* s)
{
    u8 pct = Medal_GetPercentDestroyed(s);
    u8 met = 0x1f;
    if (r->maxTime < s->time)
        met = 0x1e;
    if (s->score < r->minScore)
        met &= 0xfd;
    if (pct < r->minPercent)
        met &= 0xfb;
    if (s->lives < r->minLives)
        met &= 0xf7;
    if (s->other < r->minOther)
        met &= 0xef;
    return met;
}
RE_HOOK(0x0043E29F, Medal_CheckRequirements);

// 0043e22d: best medal (3 gold .. 1 bronze, 0 none). Level 0x10 (the bonus mission) is graded by
// its own result byte instead.
u8 __cdecl Medal_Earned(s8 level, MissionStats* s)
{
    if (level == LEVEL_BONUS_1)
        return s->lives;
    s32 medal;
    for (medal = MEDAL_GOLD; medal > 0; medal--) {
        MedalRequirement* r = Medal_GetRequirement((u8)level, (u8)medal);
        if (Medal_CheckRequirements(r, s) == 0x1f)
            break;
    }
    return (u8)medal;
}
RE_HOOK(0x0043E22D, Medal_Earned);

// 0043e346: rank (0..15) from the medals of the 19 missions: bronze 1, silver 2, gold 4, summed,
// divided by 4.
u8 __cdecl Medals_ComputeRank(u8* medals)
{
    u8 sum = 0;
    for (u8 i = 0; i < MAX_LEVELS; i++)
        if (medals[i] != 0)
            sum += (u8)(1u << (medals[i] - 1));
    sum >>= 2;
    return sum > 0xf ? 0xf : sum;
}
RE_HOOK(0x0043E346, Medals_ComputeRank);
