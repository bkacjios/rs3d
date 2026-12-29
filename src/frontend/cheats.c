// frontend/cheats.c: passcodes. A typed code is hashed (CRC32 variant) and looked up in a table of
// 35 hashes; the table index is the bit set in GameInfo.progressFlags (two u32 words).
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\cheats.c.
#include "frontend/common.h"
#include "frontend/cheats.h"
#ifdef RE_ENHANCEMENTS
#include "craft/mod_ships.h"
#include <stdio.h>
#endif

#define g_CheatCodeCrc      RE_ARRAY(0x005EB300, u32)   // [35]
#define g_CheatSavableList  RE_ARRAY(0x005EB390, s8)    // -1 terminated

enum { CHEAT_CODE_LEN = 10 };

// 0042959e: 256-entry table, reflected polynomial 0xedb88320. The caller frees it.
u32* __cdecl Crc32_BuildTable(void)
{
    u32* code_table = (u32*)gsys_malloc(0x400, 0);
    FE_ASSERT(code_table != NULL, "code_table != NULL", "cheats.c", 0x116);
    for (u32 i = 0; i < 0x100; i++) {
        u32 c = i;
        for (u32 bit = 0; bit < 8; bit++)
            c = (c & 1) ? (c >> 1) ^ 0xedb88320u : c >> 1;
        code_table[i] = c;
    }
    return code_table;
}
RE_HOOK(0x0042959E, Crc32_BuildTable);

// 00429549: start value 0xfac5fac5, no final xor; chars are sign-extended (only the low byte used).
u32 __cdecl Crc32_Update(u32* table, const char* data, u32 len)
{
    u32 crc = 0xfac5fac5u;
    for (u32 i = 0; i < len; i++)
        crc = table[(crc ^ (u32)(int)data[i]) & 0xff] ^ (crc >> 8);
    return crc;
}
RE_HOOK(0x00429549, Crc32_Update);

// 00429642: the cheats that are written to the profile are listed in a -1 terminated table.
//
// RE_ENHANCEMENTS: all of them are, as the pilot can take each off the list again. Not those that start something: the
// credits and FLOHEAD stay on until taken off, and saved, the title screen would lead to the credits, or past the level
// select, at every start; the team picture turns itself off; CHICKEN puts the player in the AT-ST. Cheat 4 is no code of
// its own.
u8 __cdecl Cheat_IsSavable(u8 cheat)
{
#ifdef RE_ENHANCEMENTS
#ifndef RE_SLAVE1
    if (cheat == CHEAT_SLAVE1)
        return 0;
#endif
    if (cheat >= CHEAT_MOD_FIRST)
        return Cheat_OwnText(cheat)[0] != 0;
    return cheat < NUM_CHEATS && cheat != CHEAT_NABOO_KEY && cheat != CHEAT_TEAM_PICTURE && cheat != CHEAT_CREDITS &&
           cheat != CHEAT_LEAVE_FRONTEND && cheat != CHEAT_HEAD_9_ATST;
#endif
    for (u8 i = 0;; i++) {
        if (g_CheatSavableList[i] == -1)
            return 0;
        if (g_CheatSavableList[i] == (s8)cheat)
            return 1;
    }
}
RE_HOOK(0x00429642, Cheat_IsSavable);

// 00429494
s32 __cdecl Cheat_CountEnabled(void)
{
    s32 n = 0;
    for (u32 i = 0; i < CHEAT_LIMIT; i++)
        if (g_ProgressWords[i >> 5] & (1u << (i & 0x1f)))
            n++;
    return n;
}
RE_HOOK(0x00429494, Cheat_CountEnabled);

#ifdef RE_ENHANCEMENTS
// The code of a cheat that the original does not have.
const char* Cheat_OwnText(unsigned cheat)
{
    static const char codes[NUM_CHEATS - CHEAT_OWN_FIRST][CHEAT_CODE_LEN + 1] = {"EYEBALL", "BOMBSAWAY", "CLOUDCITY", "YOURFATHER",
#ifdef RE_SLAVE1
        "BOBAFETT",
#else
        "",
#endif
        "BULLSEYE", "EVENODDS",
    };
    return cheat < NUM_CHEATS ? codes[cheat - CHEAT_OWN_FIRST] : cheat >= CHEAT_MOD_FIRST ? modship_Code(cheat - CHEAT_MOD_FIRST) : "";
}
#endif

static u32 CheatCrc(u32 cheat, u32* table)
{
#ifdef RE_ENHANCEMENTS
    if (cheat >= NUM_CHEATS) {
        const char* text = Cheat_OwnText(cheat);
        char typed[CHEAT_CODE_LEN + 1];
        if (!text[0])
            return 0;
        snprintf(typed, sizeof typed, "%s----------", text);
        return Crc32_Update(table, typed, CHEAT_CODE_LEN);
    }
    if (cheat >= CHEAT_OWN_FIRST) {
        static const u32 crcs[NUM_CHEATS - CHEAT_OWN_FIRST] = {0xa6286b18, 0x73c36926, 0x8be8bb94, 0x0cbf93d0,     // of Cheat_OwnText
#ifdef RE_SLAVE1
            0x7e9b2678,
#else
            0,
#endif
            0x8fbd1fd7, 0x2f9089b9,
        };
        return crcs[cheat - CHEAT_OWN_FIRST];
    }
#endif
#ifdef RE_FIXES
    if (cheat == CHEAT_CAR)
        return 0x7428b81b;   // "KOELSCH---"; the table has "KOELSCH___", which the passcode box cannot give
#endif
    return g_CheatCodeCrc[cheat];
}

// 004294eb: index of a code in the table, CHEAT_LIMIT when unknown.
u8 __cdecl Cheat_FindCode(const char* code)
{
    u32* table = Crc32_BuildTable();
    u32 crc = Crc32_Update(table, code, CHEAT_CODE_LEN);
    u32 i = 0;
    while (i < CHEAT_LIMIT && CheatCrc(i, table) != crc)
        i++;
    gsys_free(table);
    return (u8)i;
}
RE_HOOK(0x004294EB, Cheat_FindCode);

// 004291e0: mode 0 enables the cheat, 1 disables it, anything else only queries it.
// Cheats 7..18 are mutually exclusive (enabling one clears the others).
// *outSavable = 1 when the cheat is one of the savable ones.
// Returns 0 for an unknown code (or cheat 4), 1 if the cheat is now on, 2 if it is now off.
#ifdef RE_V10
s32 __cdecl AddCraft_LoadKoelsch(s32 a);   // add_craft.c
#endif
s8 __cdecl Cheat_Apply(const char* code, s8 mode, u8* outSavable)
{
    u32* table = Crc32_BuildTable();
    u32 crc = Crc32_Update(table, code, CHEAT_CODE_LEN);
#ifdef RE_V10
    // 1.0: after cheat 4 the next code was meant as the key of the Naboo starfighter (leaks the table)
    if (g_ProgressWords[0] & CHEAT_BIT(CHEAT_NABOO_KEY)) {
        g_ProgressWords[0] &= ~CHEAT_BIT(CHEAT_NABOO_KEY);
        g_NabooKey = (u32)AddCraft_LoadKoelsch((s32)crc);
        return 0;
    }
#endif
    bool found = false;
    bool enabled = false;
    u8 i;
    for (i = 0; i < CHEAT_LIMIT; i++) {
        if (CheatCrc(i, table) != crc)
            continue;
        u32* word = &g_ProgressWords[i >> 5];
        u32 bit = 1u << (i & 0x1f);
        if (mode == 0)
            (*word) |= bit;
        else if (mode == 1)
            (*word) &= ~bit;
        enabled = ((*word) & bit) != 0;
        found = true;
        if (enabled && i >= CHEAT_HEAD_FIRST && i <= CHEAT_HEAD_LAST) {
            for (u8 k = CHEAT_HEAD_FIRST; k <= CHEAT_HEAD_LAST; k++)
                g_ProgressWords[k >> 5] &= ~(1u << (k & 0x1f));
            g_ProgressWords[i >> 5] |= bit;
        }
        break;
    }
    gsys_free(table);
    *outSavable = 0;
    if (found && Cheat_IsSavable(i))
        *outSavable = 1;
    if (found && i == CHEAT_NABOO_KEY)
        found = false;
    return found ? (s8)(2 - (enabled ? 1 : 0)) : 0;
}
RE_HOOK(0x004291E0, Cheat_Apply);

// 004296a0: overall tier of the 16 main missions: 0 = a mission without medal, 1 = all bronze or
// better, 2 = all silver or better, 3 = all gold. Starts the special cutscene 3 (type 2).
void __cdecl Cheat_StartMedalCutscene(const u8* medals, u8 flag)
{
    g_MedalTier = 1;
    bool silver = true;
    bool gold = true;
    for (u8 i = 0; i < 0x10; i++) {
        if (medals[i] < 3)
            gold = false;
        if (medals[i] < 2)
            silver = false;
        if (medals[i] == 0)
            g_MedalTier = 0;
    }
    if (silver)
        g_MedalTier = 2;
    if (gold)
        g_MedalTier = 3;
    Cutscene_Play_Orig(3, 2, flag);
}
RE_HOOK(0x004296A0, Cheat_StartMedalCutscene);
