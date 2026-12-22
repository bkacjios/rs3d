// frontend/cheats.c: passcodes. A typed code is hashed (CRC32 variant) and looked up in a table of
// 35 hashes; the table index is the bit set in GameInfo.progressFlags (two u32 words).
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\cheats.c.
#include "frontend/common.h"

#define g_CheatCodeCrc      RE_ARRAY(0x005EB300, u32)   // [35]
#define g_CheatSavableList  RE_ARRAY(0x005EB390, s8)    // -1 terminated
#define g_MedalTier         RE_GLOBAL(0x00647620, u8)

enum { CHEAT_CODE_LEN = 10 };

// The 35 passcodes. The game only has their checksums (g_CheatCodeCrc, 005eb300): CRC-32, reflected polynomial
// 0xedb88320, start value 0xfac5fac5, no final xor, over 10 characters; shorter codes are filled up with '-'.
// The index in the table is the bit in GameInfo.progressFlags and the word after it (g_ProgressWords).
//
// The passcode box takes only A-Z and space, and fills the rest with '-' (field.s, FIELD_ENABLE_passcode).
//
// Every code below gives the checksum, so the game accepts it. "source" says where the spelling comes from:
//   published  a known PC code
//   guessed    found by trying words and names against the checksum; the original spelling may be another one
//   made up    any letters that give the checksum; the original word is not known
//
// "saved" = in g_CheatSavableList: kept in the saved settings.
// Effects are read from the code that tests the bit (1.2); they were not tried in the game.

#define CHEAT_WORD(c) ((c) >> 5)
#define CHEAT_BIT(c)  (1u << ((c) & 0x1f))

typedef enum CheatId {
    //                              checksum  code        source     saved  effect
    CHEAT_LEVELS_STORY     = 0,  // 00a9376c  WIMPAMI     published         levels 0..15 selectable
    CHEAT_CAR              = 1,  // 805f0f41  KOELSCH___  published         V-wing becomes the car "rmobil". The original cannot be typed: it is filled up
                                 //                                         with '_' instead of '-'. RE_FIXES: KOELSCH (7428b81b)
    CHEAT_FALCON           = 2,  // b68659f0  WOOKIEPELT  published         Millennium Falcon selectable
    CHEAT_TIE              = 3,  // 4aa10c79  GOODGUYTIE  published         TIE interceptor selectable
    CHEAT_NABOO_KEY        = 4,  // 0ce22bcb  FELLOWSHIP  guessed           reported as a wrong code. 1.0: the checksum of the next code goes
                                 //                                         to AddCraft_LoadKoelsch, which is empty. 1.2: no effect
    CHEAT_TEAM_PICTURE     = 5,  // 2e1079ff  RENEHEAD    guessed           plays the ending once, with the picture "team"
    CHEAT_LOW_HEALTH       = 6,  // a80db204  FORCEWIZ    guessed           the craft start with less health (X-wing: 40 instead of 150)

    // 7..18 change the face on the title screen ("the_head1".. "the_head12", normally "the_head0"); one at a time
    CHEAT_HEAD_FIRST       = 7,
    CHEAT_HEAD_1           = 7,  // 91eecddd  MARIOHEAD   guessed
    CHEAT_HEAD_2           = 8,  // 1e671117  JENSHEAD    guessed
    CHEAT_HEAD_3           = 9,  // 50526652  HOLGIHEAD   guessed
    CHEAT_HEAD_4           = 10, // 72450975  BASTIOHEAD  guessed
    CHEAT_HEAD_5           = 11, // fe0aa95f  CREDITS     published         published as "plays the credits"; that is cheat 21 here
    CHEAT_HEAD_6           = 12, // ca01c401  CHIPPIE     published         C. Huelsbeck
    CHEAT_HEAD_7           = 13, // 99bf247d  DIRKHEAD    guessed
    CHEAT_HEAD_8           = 14, // 262ffc1d  TOBIHEAD    guessed
    CHEAT_HEAD_9_ATST      = 15, // e7d7da0a  CHICKEN     published         also: play as an AT-ST (not on levels 10, 15 and 17)
    CHEAT_HEAD_10          = 16, // 2924c00c  BLAMEUSALL  guessed
    CHEAT_HEAD_11          = 17, // d4b04d32  RUDIHEAD    guessed
    CHEAT_HEAD_12          = 18, // 64474b16  THOMASHEAD  guessed
    CHEAT_HEAD_LAST        = 18,

    CHEAT_CONCERT_HALL     = 19, // fd3049da  MAESTRO     published  saved  music player in the high score menu
    CHEAT_MOVIES           = 20, // 06b3b920  DIRECTOR    published  saved  cutscene viewer in the high score menu
    CHEAT_CREDITS          = 21, // e21f2fa8  JULIANHEAD  guessed           plays the credits
    CHEAT_INFINITE_LIVES   = 22, // 72cbe48c  IAMDOLLY    published         a death costs no life
    CHEAT_UNUSED_23        = 23, // 92213e97  WEASELEYE   guessed           nothing reads it
    CHEAT_ALL_POWERUPS     = 24, // b12b1cf9  TOUGHGUY    published         all weapon and shield upgrades when a pilot is created or loaded
    CHEAT_LEAVE_FRONTEND   = 25, // 384d3aeb  FLOHEAD     guessed           the title screen leaves the front end instead of going to level select
    CHEAT_LEVELS_TO_16     = 26, // a9f611f6  BANTHADUNG  guessed           levels 0..16 selectable
    CHEAT_LEVELS_TO_17     = 27, // 47db24f6  FXWYGOG     made up           levels 0..17 selectable
    CHEAT_LEVELS_ALL       = 28, // 3e6cc9de  OOMPAWAMPA  published         levels 0..18 selectable
    CHEAT_SPEEDER_TURN     = 29, // 2d3f7565  DIZZYSNOW   guessed           snowspeeder turns twice as hard with one air brake while the throttle axis is forward
    CHEAT_LOW_RESOLUTIONS  = 30, // c8c76235  USEDAFORCE  published  saved  allows the video modes below 640x480 (HARLAND1 fits too)
    CHEAT_STICK_SCALE      = 31, // 425dadd1  WOLVERINE   guessed           other stick response: one axis * 1.5, the other * 0.7
    CHEAT_UNUSED_32        = 32, // 65d300e9  BARRYALLEN  guessed           nothing reads it
    CHEAT_FF_ENGINE        = 33, // 38547007  GUNDARK     published  saved  force feedback: engine rumble; explosions felt further away
    CHEAT_FF_THROTTLE      = 34, // 646a2b91  LEIAWRKOUT  published  saved  force feedback: kicks on throttle changes; explosions as 33

    NUM_CHEATS             = 35
} CheatId;

// 0042959e: 256-entry table, reflected polynomial 0xedb88320. The caller frees it.
u32* __cdecl Crc32_BuildTable(void)
{
    u32* table = (u32*)gsys_malloc(0x400, 0);
    FE_ASSERT(table != NULL, "code_table != NULL", "cheats.c", 0x116);
    for (u32 i = 0; i < 0x100; i++) {
        u32 c = i;
        for (u32 bit = 0; bit < 8; bit++)
            c = (c & 1) ? (c >> 1) ^ 0xedb88320u : c >> 1;
        table[i] = c;
    }
    return table;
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
    for (u32 i = 0; i < NUM_CHEATS; i++)
        if (g_ProgressWords[i >> 5] & (1u << (i & 0x1f)))
            n++;
    return n;
}
RE_HOOK(0x00429494, Cheat_CountEnabled);

static u32 CheatCrc(u32 cheat)
{
#ifdef RE_FIXES
    if (cheat == CHEAT_CAR)
        return 0x7428b81b;   // "KOELSCH---"; the table has "KOELSCH___", which the passcode box cannot give
#endif
    return g_CheatCodeCrc[cheat];
}

// 004294eb: index of a code in the table, NUM_CHEATS when unknown.
u8 __cdecl Cheat_FindCode(const char* code)
{
    u32* table = Crc32_BuildTable();
    u32 crc = Crc32_Update(table, code, CHEAT_CODE_LEN);
    u32 i = 0;
    while (i < NUM_CHEATS && CheatCrc(i) != crc)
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
        RE_GLOBAL(0x00704258, s32) = AddCraft_LoadKoelsch((s32)crc);
        return 0;
    }
#endif
    bool found = false;
    bool enabled = false;
    u8 i;
    for (i = 0; i < NUM_CHEATS; i++) {
        if (CheatCrc(i) != crc)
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
