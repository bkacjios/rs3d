// Things that fly: the TIE fighters (TIE_Fighter.c), the shuttles (Shuttle.c), the wingmen (Wingmen.c) and the
// yachts (Yachts.c).
#pragma once
#include "Objects/objects.h"
#include "main/renderfx.h"   // Shadow, SfxGlow
#include "musyx/types.h"     // SND_EMITTER

// ---- TIE fighters ----
typedef enum TieKind { TIE_FIGHTER, TIE_INTERCEPTOR, TIE_BOMBER, TIE_DEFENDER, TIE_TCC } TieKind;
typedef enum TieState { TIE_NEW, TIE_FLYING, TIE_FALLING, TIE_ON_LAND, TIE_IN_WATER, TIE_VANISH } TieState;
typedef struct TieActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    ActorFlightPath path;       // +0x8c the speed ByDifficulty
    s32 followFlag40;           // +0xa4 AiMove_SetFlags while it follows somebody
    s32 followFlag80;           // +0xa8
    s32 follow_ac;              // +0xac AiMove_StartFollow
    f32 follow_b0;              // +0xb0
    s32 side;                   // +0xb4
    s32 inRadarList;            // +0xb8
    s32 targetMode;             // +0xbc Ai_SelectTarget
    f32 cone;                   // +0xc0 Ai_InitWander; ByDifficulty: all to +0xcc
    f32 range;                  // +0xc4
    f32 playerCone;             // +0xc8
    f32 playerRange;            // +0xcc
    s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xd0 Ai_SetupGun
    u32 shotTurn;               // +0xe0 handed to its shots; ByDifficulty
    s32 bombs;                  // +0xe4 ByDifficulty
} TieActor;
RE_CHECK_LAYOUT(sizeof(TieActor) == 0xe8, "TieActor");
typedef struct TIE_OBJECT_VARS {
    ObjBody body;
    ModelInst *inst;        // +0x30
    TieActor  *actor;       // +0x34
    AiRec     *ai;          // +0x38
    Shadow    *shadow;      // +0x3c
    SND_EMITTER engine;         // +0x40
    u16 enginePitch;            // +0x84
    u8  engineOn;               // +0x86
    u8  state;                  // +0x87 TieState
    u16 unk_88;
    s16 kind;                   // +0x8a TieKind
    f32 radius;                 // +0x8c
    u16 objNode;                // +0x90 its places in the object lists
    u16 targetNode;             // +0x92
    u16 sideNode;               // +0x94
    u16 radarNode;              // +0x96 0xffff = none
    HalVec3 tumbleAxis;         // +0x98
    f32 tumbleRate;             // +0xa4
    f32 bombTimer;              // +0xa8
    f32 bombPeriod;             // +0xac
    f32 bombDamage;             // +0xb0 Ai_SetDamageScale
    u32 bombValue;              // +0xb4 handed to the bombs
    s16 bombsLeft;              // +0xb8 of this run
    u8  bombing;                // +0xba
    u8  bombsFall;              // +0xbb 1 = with the bomber's speed, 0 = dropped ahead
    u8  trailing;               // +0xbc shot down with a smoke or fire trail
    s8  farTicks;               // +0xbd
} TIE_OBJECT_VARS;
RE_LAYOUT32(TIE_OBJECT_VARS, 0xc0);
// Message 10 to a bomb, right after it is dropped
typedef struct BombInit {
    u16 type;                   // 6
    u8  unk_02[0x16];
    u32 value;                  // +0x18 the bomber's bombValue
    u32 unk_1c;
} BombInit;

// ---- shuttles ----
typedef enum ShuttleKind { SHUTTLE_IMPERIAL, SHUTTLE_HLS, SHUTTLE_M, SHUTTLE_RAPTOR } ShuttleKind;
typedef enum ShuttleState { SHUTTLE_PARKED, SHUTTLE_FLYING, SHUTTLE_FALLING, SHUTTLE_CRASHED, SHUTTLE_VANISH } ShuttleState;
typedef struct ShuttleActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    ActorPath path;             // +0x8c
    s32 followFlag40;           // +0xa0 AiMove_SetFlags while it follows somebody
    s32 followFlag80;           // +0xa4
    s32 follow_a8;              // +0xa8 AiMove_StartFollow
    f32 follow_ac;              // +0xac
    s32 wingsOpen;              // +0xb0 at the start
    s32 resetBlend;             // +0xb4
    s32 pathFlag;               // +0xb8
    s32 side;                   // +0xbc
    s32 inRadarList;            // +0xc0
    s32 targetMode;             // +0xc4 Ai_SelectTarget
    union {
        struct {                            // SHUTTLE_IMPERIAL, SHUTTLE_HLS
            f32 cone, range;                // +0xc8 Ai_InitWander (ByDifficulty)
            s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xd0 Ai_SetupGun
            f32 aimTurn;                    // +0xe0 Ai_TurnToLeader (ByDifficulty)
        } light;
        struct {                            // SHUTTLE_M
            s32 targetMode2;                // +0xc8
            f32 cone, range;                // +0xcc
            s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xd4
            u32 unk_e4;
            f32 shellRange;                 // +0xe8 Ai_TargetInCone (ByDifficulty)
            f32 shellCone;                  // +0xec
            s32 shellPeriod, shellPause, shellShots, shellVariance;     // +0xf0
            f32 aimTurn;                    // +0x100
        } heavy;
    };
} ShuttleActor;
RE_CHECK_LAYOUT(sizeof(ShuttleActor) == 0x104, "ShuttleActor");
typedef struct SHUTTLE_OBJECT_VARS {
    ObjBody body;
    ModelInst    *inst;     // +0x30
    ShuttleActor *actor;    // +0x34
    AiRec        *ai;       // +0x38
    ModelNode *tnode_Wing1; // +0x3c
    ModelNode *tnode_Wing2; // +0x40
    void *wing1Info;        // +0x44 Obj_NodeMatrixBegin
    void *wing2Info;        // +0x48
    f32 radius;                 // +0x4c
    f32 scale;                  // +0x50
    u16 objNode;                // +0x54 its places in the object lists
    u16 targetNode;             // +0x56
    u16 sideNode;               // +0x58
    u16 radarNode;              // +0x5a 0xffff = none
    s16 barrel;                 // +0x5c the gun that fires next
    s16 state;                  // +0x5e ShuttleState
    f32 wingAngle;              // +0x60 0 closed, 110 open
    f32 wingPhase;              // +0x64 0..1
    f32 wingRate;               // +0x68 below 0 they close
    s32 farTicks;               // +0x6c
    HalVec3 tumbleAxis;         // +0x70
    f32 tumbleRate;             // +0x7c
    SND_EMITTER engine;         // +0x80
    u8  engineOn;               // +0xc4
    u8  kind;                   // +0xc5 ShuttleKind
    SfxGlow glows;              // +0xc8
} SHUTTLE_OBJECT_VARS;
RE_LAYOUT32(SHUTTLE_OBJECT_VARS, 0x100);

// ---- wingmen ----
typedef enum WingmanKind { WINGMAN_X, WINGMAN_Y, WINGMAN_A, WINGMAN_V, WINGMAN_SPEEDER, WINGMAN_FALCON, WINGMAN_TIE, WINGMAN_T16 } WingmanKind;
typedef enum WingmanState { WINGMAN_NEW, WINGMAN_FLYING, WINGMAN_FALLING, WINGMAN_SLIDING, WINGMAN_DOWN } WingmanState;
// WINGMAN_OBJECT_VARS.weapon (NOTE_WEAPON), what its guns fire (Wingman_PlaySfx_46_47)
enum WingmanWeapon {
    WINGWPN_LASER, WINGWPN_ION, WINGWPN_MISSILE,
    WINGWPN_HOMING_MISSILE,     // a missile that gets the target
    WINGWPN_BOMB, WINGWPN_TORPEDO
};
// `what` of Wingman_PlaySpeech. 1 is not used.
enum WingmanSpeechLine {
    WINGSAY_CHATTER    = 0,     // after a hit: first, repeated and "damaged" lines
    WINGSAY_OPENING    = 2,     // once in a while after the start
    WINGSAY_SHOT_DOWN  = 3,
    WINGSAY_CRASHED    = 4,     // lies on the ground
    WINGSAY_PLAYER_HIT = 5      // the player's craft was hit: nothing is said
};
typedef struct WingmanActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    s32 kind;                   // +0x8c WingmanKind
    s32 pilot;                  // +0x90 whose voice
    ActorFlightPath path;       // +0x94
    s32 side;                   // +0xac
    s32 inRadarList;            // +0xb0
    s32 wingsOpen;              // +0xb4 at the start
    s32 targetMode1, targetMode2;   // +0xb8 Ai_SelectTarget
    f32 cone;                   // +0xc0 Ai_InitWander; ByDifficulty: all to +0xcc
    f32 range;                  // +0xc4
    f32 playerCone;             // +0xc8
    f32 playerRange;            // +0xcc
    s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xd0 Ai_SetupGun
    f32 aimTurn;                // +0xe0 Ai_TurnToLeader (ByDifficulty)
} WingmanActor;
RE_CHECK_LAYOUT(sizeof(WingmanActor) == 0xe4, "WingmanActor");
// Wingman_PlaySpeech
typedef struct WingmanSpeech {
    f32 chatterTime;            // of the last line
    f32 chatterPause;           // +0x04 until the next one
    u32 unk_08;
    u8  damagedSaid;            // +0x0c
    f32 openingTime;            // +0x10 when to say it, 0 = not chosen yet
    u8  openingSaid;            // +0x14
    f32 introTime;              // +0x18
    u8  introSaid;              // +0x1c
    u8  unk_20[0x10];
} WingmanSpeech;
RE_CHECK_LAYOUT(sizeof(WingmanSpeech) == 0x30, "WingmanSpeech");
typedef struct WINGMAN_OBJECT_VARS {
    ObjBody body;
    ModelInst    *inst;     // +0x30
    WingmanActor *actor;    // +0x34
    AiRec        *ai;       // +0x38
    Shadow       *shadow;   // +0x3c
    f32 radius;                 // +0x40
    f32 scale;                  // +0x44
    u16 objNode;                // +0x48 its places in the object lists
    u16 targetNode;             // +0x4a
    u16 sideNode;               // +0x4c
    u16 radarNode;              // +0x4e 0xffff = none
    u16 engineObj;              // +0x50 EngineSound_Handler, 0xffff = none
    s8  farTicks;               // +0x52
    u8  weapon;                 // +0x53 Wingman_PlaySfx_46_47
    f32 downTime;               // +0x54 since it hit the ground
    f32 height;                 // +0x58 of its middle above its bottom
    u8  state;                  // +0x5c WingmanState
    u8  kind;                   // +0x5d WingmanKind
    u8  barrel;                 // +0x5e the gun that fires next
    u8  unk_5f;
    f32 crashTimer;             // +0x60 until the next crash sound
    f32 groundY;                // +0x64
    WingmanSpeech speech;       // +0x68
    ModelNode *wing1;       // +0x98
    ModelNode *wing2;       // +0x9c
    SND_EMITTER sound;          // +0xa0 of the wings
    f32 wingAngle;              // +0xe4 0..10 degrees
    f32 wingPhase;              // +0xe8 0..1
    f32 wingRate;               // +0xec below 0 they close
    u8  soundOn;                // +0xf0
    u8  soundVolume;            // +0xf1
    u16 unk_f2;
    u8  dodging;                // +0xf4 a shot has just passed: the next hit does no harm
} WINGMAN_OBJECT_VARS;
RE_LAYOUT32(WINGMAN_OBJECT_VARS, 0xf8);

// ---- yachts ----
typedef enum YachtState { YACHT_NEW, YACHT_MOVING, YACHT_STOPPED, YACHT_DYING } YachtState;
typedef struct YachtActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    ActorPath path;             // +0x8c
    s32 resetBlend;             // +0xa0
    s32 side;                   // +0xa4
    s32 inRadarList;            // +0xa8
    s32 fireproof;              // +0xac
    ActorEvent burnt;           // +0xb0 the fire has taken all its hit points
    s32 hitPoints;              // +0xc8 ByDifficulty
} YachtActor;
RE_CHECK_LAYOUT(sizeof(YachtActor) == 0xcc, "YachtActor");
typedef struct YachtVars {
    ObjBody body;
    ModelInst  *inst;       // +0x30
    YachtActor *actor;      // +0x34
    AiRec      *ai;         // +0x38
    f32 radius;                 // +0x3c
    u16 objNode;                // +0x40 its places in the object lists
    u16 targetNode;             // +0x42
    u16 sideNode;               // +0x44
    u16 radarNode;              // +0x46 0xffff = none
    u32 unk_48;
    s32 farTicks;               // +0x4c
    s32 maxHitPoints;           // +0x50
    s32 hitPoints;              // +0x54
    f32 bobPhaseX;              // +0x58 -1..1
    f32 bobPhaseZ;              // +0x5c
    f32 bobRateX;               // +0x60 (used for both)
    f32 bobRateZ;               // +0x64
    f32 bobAmount;              // +0x68 0..1
    HalVec3 restFwd;            // +0x6c
    HalVec3 restUp;             // +0x78
    SND_EMITTER engine;         // +0x84
    u8  engineOn;               // +0xc8
    u8  state;                  // +0xc9 YachtState
    SfxGlow glows;              // +0xcc
} YachtVars;
RE_LAYOUT32(YachtVars, 0x104);
