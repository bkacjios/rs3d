// Bits of the game state words in main/game.h: GameInfo.flags and cheatFlags, g_LoopFlags, g_LoopEvents.
// The bits of GameInfo.progressFlags are the passcodes: frontend/cheats.h.
#pragma once

/* GameInfo.flags (704240). Bits 0, 4 and 7 are options of the front end's and the pause menu, saved with the settings. */
#define GAMEF_HIGH_RES       0x001u /* "high resolution" (N64 expansion pak); offered only while 704253 is set */
#define GAMEF_MUSIC_OFF      0x002u /* bits 1..3: volume[0..2] is 0, see Settings_ApplyAudio */
#define GAMEF_SFX_OFF        0x004u
#define GAMEF_SPEECH_OFF     0x008u
#define GAMEF_NO_SUBTITLES   0x010u
#define GAMEF_DEMO           0x020u /* recorded input is played back */
/* 0x040: ?, tested together with GAMEF_DEMO (fixed random seed, no force effects); nothing sets it */
#define GAMEF_MONO           0x080u /* mono sound */
#define GAMEF_NO_INTRO       0x100u /* no cutscene before the mission; only tested in the original */
#define GAMEF_ENDING         0x200u /* title menu: play the ending next */
#define GAMEF_ALL_CUTSCENES  0x400u /* title menu: play every mission's cutscenes */
#define GAMEF_CUTSCENE_ABORT 0x800u /* a key ended a cutscene of the demo or of GAMEF_ALL_CUTSCENES */

/* GameInfo.cheatFlags (70423c), g_PlayerCtrlFlags: player options, upgrades and unlocks. */
enum PlayerCtrlFlag {
    CTRLF_ALT_MODE      = 0x0000001, // menu "relative controls": roll on action 0x10 always, bank yaw on
    CTRLF_AUTO_PITCH    = 0x0000002, // menu "auto level": level the nose when the stick is centred and pitch > 60
    CTRLF_AUTO_LEVEL    = 0x0000004, // menu "auto roll": roll back to level when the stick is centred
    CTRLF_INVERT_PITCH  = 0x0000008,
    CTRLF_DISPLAYS      = 0x0000010, // menu "displays": radar and the rest of the HUD
    CTRLF_COCKPIT       = 0x0000020, // menu "cockpit": draw the cockpit in the cockpit view
    CTRLF_NO_FREE_CAMERA = 0x0000040, // menu "free camera: off": the outside views do not roll
    CTRLF_LINEAR_STICK  = 0x0000080, // no squared stick response
    CTRLF_CROSSHAIRS    = 0x0000100, // menu "crosshairs"
    CTRLF_LOOK_CENTRE   = 0x0000200, // the cockpit look springs back when released
    // upgrades (tech items, saved with the pilot)
    CTRLF_ADV_BLASTERS  = 0x0000400,
    CTRLF_ADV_MISSILES  = 0x0000800,
    CTRLF_SEEKER_MISSILES = 0x0001000,
    CTRLF_ADV_TORPEDOES = 0x0002000,
    CTRLF_SEEKER_TORPEDOES = 0x0004000,
    CTRLF_SEEKER_CLUSTER = 0x0008000,
    CTRLF_ADV_BOMBS     = 0x0010000,
    CTRLF_ADV_SHIELD    = 0x0020000,
    // unlocks by medals (Medals_UpdateCheatUnlocks), saved with the pilot
    CTRLF_FALCON        = 0x0040000, // missions 17-19 at bronze
    CTRLF_TIE           = 0x0080000, // missions 17-19 at silver
    CTRLF_ALL_CRAFT     = 0x0100000, // missions 17-19 at gold
    CTRLF_LEVEL_16      = 0x0200000, // missions 1-16 at bronze: levels 0..16 selectable
    CTRLF_LEVEL_17      = 0x0400000, // missions 1-16 at silver: levels 0..17
    CTRLF_LEVEL_18      = 0x0800000, // missions 1-16 at gold: levels 0..18
    CTRLF_NO_CRASH      = 0x1000000, // [I] collisions do not hurt (cheat)
    CTRLF_ROLL_BUTTON   = 0x2000000, // [I] action 0x10 turns the turn axis into roll
    // 0x4000000: ?, no use known
    CTRLF_SHOW_POSITION = 0x8000000, // debug: the player's position as text
    CTRLF_SHOW_AREAS    = 0x10000000, // debug: the area marks [I]

    CTRLF_UPGRADES      = 0x003fc00, // the eight upgrades
    CTRLF_PILOT         = 0x0fffc00, // upgrades and unlocks: the bits saved with the pilot
    CTRLF_SAVED_OPTIONS = CTRLF_AUTO_PITCH | CTRLF_AUTO_LEVEL | CTRLF_DISPLAYS | CTRLF_CROSSHAIRS, // saved settings
};
typedef enum PlayerCtrlFlag PlayerCtrlFlag;

/* Game loop flags (g_LoopFlags 704d24) */
typedef enum LoopFlag {
    LOOP_PAUSED                  = 0x001,
    LOOP_CUTSCENE_CAM            = 0x004,
    LOOP_FIXED_CAMERA            = 0x008,
    LOOP_EXIT                    = 0x040,
    LOOP_DISPLAYS_OFF            = 0x080, /* no HUD: the player's option (no CTRLF_DISPLAYS) */
    LOOP_NO_HUD                  = 0x100, /* no HUD for now: paused, cutscene, rear view, player down */
    LOOP_LEVEL10                 = 0x200, /* level 10: other radar palette */
    LOOP_FIRE_ON_RELEASE         = 0x400  /* the release of the button fires; nothing sets it */
} LoopFlag;

/* Requests to the game loop (g_LoopEvents 704d38): bit n runs handler n, see LoopEventEntry in game.h. */
#define LOOPEV_QUIT          0x001u /* fade out and leave the mission with g_MissionResult */
#define LOOPEV_PLAYER_DIED   0x002u
#define LOOPEV_LOST          0x004u
#define LOOPEV_WON           0x008u
#define LOOPEV_PAUSE         0x010u
#define LOOPEV_UNPAUSE       0x020u
#define LOOPEV_CUTSCENE      0x040u /* in-mission cutscene, camera g_CutsceneCameraName */
#define LOOPEV_RESPAWN       0x080u /* respawn, or the end of the cutscene */
/* 0x100: set when a jingle has ended (SongMgr.c); no handler, nothing reads it */

// Sets of craft (Level_GetCraftMask): bit n is craft n (GameInfo.craft).
#define CRAFTBIT_XWING    0x001u
#define CRAFTBIT_YWING    0x002u
#define CRAFTBIT_AWING    0x004u
#define CRAFTBIT_VWING    0x008u
#define CRAFTBIT_SPEEDER  0x010u
#define CRAFTBIT_FALCON   0x020u
#define CRAFTBIT_TIE      0x040u   // TIE Interceptor
#define CRAFTBIT_T16      0x080u   // T-16 Skyhopper
#define CRAFTBIT_NABOO    0x100u   // Naboo starfighter
#define CRAFTBIT_XAV_WING 0x00du   // X-wing, A-wing and V-wing
#define CRAFTBIT_STANDARD 0x07fu   // X-wing to TIE Interceptor
