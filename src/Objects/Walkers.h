// The Imperial walkers: AT-AT (ATAT.c), AT-ST (ATST.c) and AT-PT (ATPT.c).
#pragma once
#include "Objects/objects.h"
#include "main/camera.h"     // Viewport_ActiveCamera
#include "main/renderfx.h"   // Shadow
#include "musyx/types.h"     // SND_EMITTER

// The clips of the AT-ST and the AT-PT, and the requests that a script makes (played when the current clip ends)
typedef enum WalkerClip { WALKER_WALK, WALKER_START, WALKER_STOP } WalkerClip;
typedef enum WalkerRequest { WALKER_REQ_NONE, WALKER_REQ_STOP, WALKER_REQ_START, WALKER_REQ_WALK } WalkerRequest;

// ---- AT-ST ----
typedef enum AtstState { ATST_NEW, ATST_WALKING, ATST_WRECK, ATST_GONE } AtstState;
typedef struct AtstActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    ActorPath path;             // +0x8c
    s32 side;                   // +0xa0
    s32 inRadarList;            // +0xa4
    s32 wreck;                  // +0xa8 0 = the wreck model stays, 1 = a black spot, else nothing
    s32 targetMode1, targetMode2;   // +0xac Ai_SelectTarget
    f32 cone;                   // +0xb4 Ai_InitWander; ByDifficulty: all to +0xc4
    f32 range;                  // +0xb8
    f32 trackSpeed;             // +0xbc
    f32 playerCone;             // +0xc0
    f32 playerRange;            // +0xc4
    s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xc8 Ai_SetupGun
    f32 aimTurn;                // +0xd8 Ai_TurnToLeader; 0 = the shots go straight; ByDifficulty
} AtstActor;
RE_CHECK_LAYOUT(sizeof(AtstActor) == 0xdc, "AtstActor");

typedef struct AtstVars {
    ObjBody body;
    ModelInst *inst;        // +0x30
    AtstActor *actor;       // +0x34
    AiRec     *ai;          // +0x38
    ModelNode *head;        // +0x3c
    ModelNode *guns;        // +0x40
    void      *headInfo;    // +0x44 Obj_NodeMatrixBegin
    void      *gunsInfo;    // +0x48
    Shadow    *shadow;      // +0x4c
    f32 radius;                 // +0x50
    f32 scale;                  // +0x54
    f32 yaw;                    // +0x58 of the head, degrees
    f32 pitch;                  // +0x5c
    f32 trackSpeed;             // +0x60
    f32 flash;                  // +0x64 0..1 after a shot
    f32 recoil;                 // +0x68
    f32 gunHeight;              // +0x6c of the guns above the body
    u16 objNode;                // +0x70 its places in the object lists
    u16 targetNode;             // +0x72
    u16 unk_74;
    u16 sideNode;               // +0x76
    u16 radarNode;              // +0x78 0xffff = none
    u16 center;                 // +0x7a an object in the middle of the hull (Attach_CreateOffset)
    u8  unk_7c;
    s16 clip;                   // +0x7e WalkerClip
    void *clips[3];         // +0x80
    s32 anim;                   // +0x8c asys_Create
    s32 track;                  // +0x90 asys_EnableTrack
    f32 phase;                  // +0x94 0..1 of the clip
    f32 clipLength;             // +0x98 seconds
    f32 stride;                 // +0x9c clipLength = 1 / (speed * stride)
    u32 waitTime;               // +0xa0 AiMove_SetPathParams, when the walker has stopped
    u32 waitCount;              // +0xa4
    u8  waitCounter;            // +0xa8
    u8  waitFlag;               // +0xa9
    u8  waitFlagValue;          // +0xaa
    u8  request;                // +0xab WalkerRequest
    f32 soundPhase;             // +0xac Obj_AdvanceAnim
    f32 nextSound;              // +0xb0
    SND_EMITTER turnSound;      // +0xb4
    u8  turnSoundOn;            // +0xf8
    u8  farTicks;               // +0xf9
    u8  state;                  // +0xfa AtstState
    s8  soundIndex;             // +0xfb
} AtstVars;
RE_LAYOUT32(AtstVars, 0xfc);

// ---- AT-PT ----
typedef enum AtptState { ATPT_NEW, ATPT_WALKING, ATPT_DYING, ATPT_DEAD } AtptState;
typedef struct AtptActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    ActorPath path;             // +0x8c
    s32 side;                   // +0xa0
    s32 unk_a4;
    s32 inRadarList;            // +0xa8
    s32 targetMode1, targetMode2;   // +0xac Ai_SelectTarget
    f32 cone;                   // +0xb4 Ai_InitWander; ByDifficulty: all to +0xc4
    f32 range;                  // +0xb8
    f32 trackSpeed;             // +0xbc
    f32 playerCone;             // +0xc0
    f32 playerRange;            // +0xc4
    s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xc8 Ai_SetupGun
    f32 shotTurn;               // +0xd8 handed to its shots; ByDifficulty
} AtptActor;
RE_CHECK_LAYOUT(sizeof(AtptActor) == 0xdc, "AtptActor");

typedef struct AtptVars {
    ObjBody body;
    ModelInst *inst;        // +0x30
    AtptActor *actor;       // +0x34
    AiRec     *ai;          // +0x38
    ModelNode *guns;        // +0x3c
    ModelNode *barrels;     // +0x40
    void      *gunsInfo;    // +0x44 Obj_NodeMatrixBegin
    void      *barrelsInfo; // +0x48
    Shadow    *shadow;      // +0x4c
    f32 radius;                 // +0x50
    f32 scale;                  // +0x54
    f32 trackSpeed;             // +0x58
    f32 flash;                  // +0x5c 0..1 after a shot
    f32 recoil;                 // +0x60
    f32 yaw;                    // +0x64 of the guns, degrees
    f32 pitch;                  // +0x68
    s16 state;                  // +0x6c AtptState
    s16 unk_6e;
    f32 soundPhase;             // +0x70 Obj_AdvanceAnim
    f32 nextSound;              // +0x74
    s16 soundIndex;             // +0x78
    u16 objNode;                // +0x7a its places in the object lists
    u16 targetNode;             // +0x7c
    u16 unk_7e;
    u16 sideNode;               // +0x80
    u16 radarNode;              // +0x82 0xffff = none
    s16 clip;                   // +0x84 WalkerClip
    void *clips[3];         // +0x88
    s32 anim;                   // +0x94 asys_Create
    s32 track;                  // +0x98 asys_EnableTrack
    f32 phase;                  // +0x9c 0..1 of the clip
    f32 clipLength;             // +0xa0 seconds
    f32 stride;                 // +0xa4 clipLength = 1 / (speed * stride)
    u32 waitTime;               // +0xa8 AiMove_SetPathParams, when the walker has stopped
    u32 waitCount;              // +0xac
    u8  waitCounter;            // +0xb0
    u8  waitFlag;               // +0xb1
    u8  waitFlagValue;          // +0xb2
    u8  request;                // +0xb3 WalkerRequest
    s32 farTicks;               // +0xb4
} AtptVars;
RE_LAYOUT32(AtptVars, 0xb8);

// ---- AT-AT ----
typedef enum AtatState { ATAT_NEW, ATAT_WALKING, ATAT_FALLING, ATAT_DOWN, ATAT_HEADLESS, ATAT_BLOWN_UP } AtatState;
enum { ATAT_CLIP_WALK, ATAT_CLIP_DIE };
typedef struct AtatActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    ActorPath path;             // +0x8c
    s32 side;                   // +0xa0
    s32 inRadarList;            // +0xa4
    s32 targetMode1, targetMode2;   // +0xa8 Ai_SelectTarget
    f32 cone;                   // +0xb0 Ai_InitWander; ByDifficulty: all to +0xc0
    f32 range;                  // +0xb4
    f32 trackSpeed;             // +0xb8
    f32 playerCone;             // +0xbc
    f32 playerRange;            // +0xc0
    s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xc4 Ai_SetupGun
    s32 unk_d4;
    u32 aiVar14c;               // +0xd8 Ai_SetVar14c
    f32 downHealth;             // +0xdc of a fallen walker: below 1 what it loses, else what it keeps; 0 = it blows up
} AtatActor;
RE_CHECK_LAYOUT(sizeof(AtatActor) == 0xe0, "AtatActor");

typedef struct AtatVars {
    ObjBody body;
    ModelInst *inst;        // +0x30
    AtatActor *actor;       // +0x34
    AiRec     *ai;          // +0x38
    ModelNode *neck;        // +0x3c
    ModelNode *head;        // +0x40
    void      *neckInfo;    // +0x44 Obj_NodeMatrixBegin
    void      *headInfo;    // +0x48
    Shadow    *shadow;      // +0x4c
    f32 radius;                 // +0x50
    f32 scale;                  // +0x54
    f32 yaw;                    // +0x58 of the head, degrees
    f32 pitch;                  // +0x5c
    u16 objNode;                // +0x60 its places in the object lists
    u16 targetNode;             // +0x62
    u16 unk_64;
    u16 sideNode;               // +0x66
    u16 radarNode;              // +0x68 0xffff = none
    u16 walkerNode;             // +0x6a
    u8  scriptKill;             // +0x6c the script made it fall
    s8  fallStep;               // +0x6d sounds and dust of the fall
    u8  foot;                   // +0x6e
    u8  clip;                   // +0x6f ATAT_CLIP_*
    void *clips[2];         // +0x70
    s32 anim;                   // +0x78 asys_Create
    s32 track;                  // +0x7c asys_EnableTrack
    f32 phase;                  // +0x80 0..1 of the clip
    f32 clipLength;             // +0x84 seconds
    f32 stride;                 // +0x88 clipLength = 1 / (speed * stride)
    u32 unk_8c;
    s8  nextClip;               // +0x90 the die clip follows
    u8  killed;                 // +0x91 the mission has been told
    u8  destroyed;              // +0x92
    u8  turnSoundOn;            // +0x93
    SND_EMITTER turnSound;      // +0x94
    u32 unk_d8;
    f32 savedSpeed;             // +0xdc while it stands
    u16 bodyTarget;             // +0xe0 attached objects (Attach_CreateAtLocator), 0xffff = none
    u16 headTarget;             // +0xe2
    s16 farTicks;               // +0xe4
    u8  state;                  // +0xe6 AtatState
    s8  soundIndex;             // +0xe7
    u16 killReceiver;           // +0xe8 whom to tell that the walker is down ...
    u32 killArg;                // +0xec ... and with what
    f32 soundPhase;             // +0xf0 Obj_AdvanceAnim
    f32 nextSound;              // +0xf4
    f32 trackSpeed;             // +0xf8 blown up: seconds until the object goes
    f32 lodTimer;               // +0xfc when it ends, the normal LOD distances come back
} AtatVars;
RE_LAYOUT32(AtatVars, 0x100);
