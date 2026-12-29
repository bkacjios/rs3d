// The passcodes: the bits of GameInfo.progressFlags (0x704248) and of the word after it, g_ProgressWords[2].
//   g_ProgressWords[CHEAT_WORD(c)] & CHEAT_BIT(c)
#pragma once

// The 35 passcodes. The game only has their checksums (g_CheatCodeCrc in cheats.c, 005eb300): CRC-32, reflected polynomial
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
#define CHEAT_ON(c)   (((&g_GameInfo.progressFlags)[CHEAT_WORD(c)] & CHEAT_BIT(c)) != 0)     // needs main/game.h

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

#ifdef RE_ENHANCEMENTS
    // Not in the original. Their texts are in cheats.c. 35..38: a ship of craft/tie_variants.h each.
    CHEAT_TIE_FIGHTER      = 35, // EYEBALL     the ship of mods/tie_fighter
    CHEAT_TIE_BOMBER       = 36, // BOMBSAWAY   that of mods/tie_bomber
    CHEAT_CLOUD_CAR        = 37, // CLOUDCITY   that of mods/cloud_car
    CHEAT_TIE_ADVANCED     = 38, // YOURFATHER  the ship of mods/tie_advanced

    CHEAT_SLAVE1           = 39, // BOBAFETT    craft/slave1.h; no code without RE_SLAVE1, but the number stays taken

    CHEAT_TARGETING        = 40, // BULLSEYE    where to aim at a flyer, and help with it (craft/xwing.c, Lead_Draw and Lead_Aim)
    CHEAT_TOUGH_ENEMIES    = 41, // EVENODDS    enemies have the shields of the player's ship of their kind (Actor_Toughen)

    NUM_CHEATS             = 42,

    // The codes that mods bring (craft/mod_ships.h). Which number one has depends on the mods that are there, so the pilot's file has
    // them by their text (pc_profile.c, Player_NN.codes).
    CHEAT_MOD_FIRST        = 48,
    CHEAT_LIMIT            = 64  // no number is as high
#else
    NUM_CHEATS             = 35,
    CHEAT_LIMIT            = NUM_CHEATS
#endif
} CheatId;

#ifdef RE_ENHANCEMENTS
enum { CHEAT_OWN_FIRST = CHEAT_TIE_FIGHTER };       // from here on they are not the original's
const char* Cheat_OwnText(unsigned cheat);      // "" for a number that nothing has
unsigned char __cdecl Cheat_FindCode(const char* code);         // 10 characters, filled up with '-'; CHEAT_LIMIT: unknown
unsigned char __cdecl Cheat_IsSavable(unsigned char cheat);
#endif
