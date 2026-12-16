// The 35 passcodes. The game only has their checksums (g_CheatCodeCrc, 005eb300): CRC-32, reflected polynomial
// 0xedb88320, start value 0xfac5fac5, no final xor, over 10 characters; shorter codes are filled up with '-'.
// The index in the table is the bit in GameInfo.progressFlags and the word after it (g_ProgressWords).
//
// Every spelling below gives the checksum, so the game accepts it. Where it comes from:
//   P  published PC code
//   F  found by trying words and names against the checksum; another spelling could give the same checksum
// Effects are read from the code that tests the bit (1.2); they were not tried in the game.
// S = in g_CheatSavableList: kept in the saved settings.
#pragma once

#define CHEAT_WORD(c) ((c) >> 5)
#define CHEAT_BIT(c)  (1u << ((c) & 0x1f))

typedef enum CheatId {
    //                             checksum    code          effect
    CHEAT_LEVELS_STORY     = 0,  // 00a9376c  P WIMPAMI     levels 0..15 selectable
    CHEAT_CAR              = 1,  // 805f0f41  P KOELSCH___  V-wing becomes the car "rmobil" (with three '_', not '-')
    CHEAT_FALCON           = 2,  // b68659f0  P WOOKIEPELT  Millennium Falcon selectable
    CHEAT_TIE              = 3,  // 4aa10c79  P GOODGUYTIE  TIE interceptor selectable
    CHEAT_NABOO_KEY        = 4,  // 0ce22bcb  F FELLOWSHIP  reported as a wrong code. 1.0: the checksum of the next code goes
                                 //                         to AddCraft_LoadKoelsch, which is empty. 1.2: no effect
    CHEAT_TEAM_PICTURE     = 5,  // 2e1079ff  F RENEHEAD    plays the ending once, with the picture "team"
    CHEAT_LOW_HEALTH       = 6,  // a80db204  F FORCEWIZ    the craft start with less health (X-wing: 40 instead of 150)
    // 7..18 change the face on the title screen ("the_head1".. "the_head12", normally "the_head0"); one at a time
    CHEAT_HEAD_FIRST       = 7,
    CHEAT_HEAD_1           = 7,  // 91eecddd  F MARIOHEAD
    CHEAT_HEAD_2           = 8,  // 1e671117  F JENSHEAD
    CHEAT_HEAD_3           = 9,  // 50526652  F HOLGIHEAD
    CHEAT_HEAD_4           = 10, // 72450975  F BASTIOHEAD
    CHEAT_HEAD_5           = 11, // fe0aa95f  P CREDITS     published as "plays the credits"; that is cheat 21 here
    CHEAT_HEAD_6           = 12, // ca01c401  F CHIPPIE
    CHEAT_HEAD_7           = 13, // 99bf247d  F DIRKHEAD
    CHEAT_HEAD_8           = 14, // 262ffc1d  F TOBIHEAD
    CHEAT_HEAD_9_ATST      = 15, // e7d7da0a  P CHICKEN     also: play as an AT-ST (not on levels 10, 15 and 17)
    CHEAT_HEAD_10          = 16, // 2924c00c  F BLAMEUSALL
    CHEAT_HEAD_11          = 17, // d4b04d32  F RUDIHEAD
    CHEAT_HEAD_12          = 18, // 64474b16  F THOMASHEAD
    CHEAT_HEAD_LAST        = 18,
    CHEAT_CONCERT_HALL     = 19, // fd3049da  P MAESTRO     S  music player in the high score menu
    CHEAT_MOVIES           = 20, // 06b3b920  P DIRECTOR    S  cutscene viewer in the high score menu
    CHEAT_CREDITS          = 21, // e21f2fa8  F JULIANHEAD  plays the credits
    CHEAT_INFINITE_LIVES   = 22, // 72cbe48c  P IAMDOLLY    a death costs no life
    CHEAT_UNUSED_23        = 23, // 92213e97  F WEASELEYE   nothing reads it
    CHEAT_ALL_POWERUPS     = 24, // b12b1cf9  P TOUGHGUY    all weapon and shield upgrades when a pilot is created or loaded
    CHEAT_LEAVE_FRONTEND   = 25, // 384d3aeb  F FLOHEAD     the title screen leaves the front end instead of going to level select
    CHEAT_LEVELS_TO_16     = 26, // a9f611f6  ?             levels 0..16 selectable
    CHEAT_LEVELS_TO_17     = 27, // 47db24f6  ?             levels 0..17 selectable
    CHEAT_LEVELS_ALL       = 28, // 3e6cc9de  P OOMPAWAMPA  levels 0..18 selectable
    CHEAT_SPEEDER_TURN     = 29, // 2d3f7565  F DIZZYSNOW   snowspeeder turns twice as hard with one air brake while the throttle axis is forward
    CHEAT_LOW_RESOLUTIONS  = 30, // c8c76235  P USEDAFORCE  S  allows the video modes below 640x480 (HARLAND1 fits too)
    CHEAT_STICK_SCALE      = 31, // 425dadd1  F WOLVERINE   other stick response: one axis * 1.5, the other * 0.7
    CHEAT_UNUSED_32        = 32, // 65d300e9  F BARRYALLEN  nothing reads it
    CHEAT_FF_ENGINE        = 33, // 38547007  P GUNDARK     S  force feedback: engine rumble; explosions felt further away
    CHEAT_FF_THROTTLE      = 34, // 646a2b91  P LEIAWRKOUT  S  force feedback: kicks on throttle changes; explosions as 33
    NUM_CHEATS             = 35
} CheatId;
