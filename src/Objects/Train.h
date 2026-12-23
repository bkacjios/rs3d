// The Imperial and rebel train cars (Train.c): actor record, variables and the block kept behind the AI record.
#pragma once
#include "Objects/objects.h"
#include "main/renderfx.h"   // Shadow
#include "musyx/types.h"     // SND_EMITTER

typedef enum TrainType { TRAIN_ENGINE, TRAIN_DEFENSE, TRAIN_CONTAINER, TRAIN_REBEL_ENGINE, TRAIN_REBEL_CARGO } TrainType;
typedef enum TrainState { TRAIN_NEW, TRAIN_RUNNING, TRAIN_BLOWING_UP, TRAIN_WRECK_MOVING, TRAIN_WRECK_FALLING } TrainState;

// Actor record (types 0x2f, 0x30, 0x31, 0x34, 0x35). The part from +0xc8 depends on the type.
typedef struct TrainActor {
    LevelActor hdr;
    HalVec3 scale;          // +0x28
    u16     zones[0x1c];    // +0x34 L3d_CheckZone
    s32     health;         // +0x6c
    ActorEvent destroyed;   // +0x70
    s32     removeWhenFar;  // +0x88
    s32     pathName;       // +0x8c offset from the start of the record; "-" = no path
    f32     moveSpeed;      // +0x90
    u32     pathLiftDist;        // +0x94 AiMove_StartPathA
    u32     pathLiftRoll;        // +0x98
    f32     pathStart;      // +0x9c
    f32     rollHeight;     // +0xa0 Train_UpdateWheelRoll
    s32     side;           // +0xa4
    s32     inRadarList;    // +0xa8
    ActorEvent gunsLost;    // +0xac
    s32     gunHealth;      // +0xc4 ByDifficulty
    union {
        struct {            // TRAIN_ENGINE, TRAIN_DEFENSE
            s32 targetMode1, targetMode2;                           // +0xc8 Ai_SelectTarget
            f32 cone;           // +0xd0 Ai_InitWander              ByDifficulty: all to +0x104
            f32 range;          // +0xd4
            f32 trackSpeed;     // +0xd8
            f32 playerCone;     // +0xdc
            f32 playerRange;    // +0xe0
            s32 gunPeriod, gunPause, gunShots, gunVariance;         // +0xe4 Ai_SetupGun
            f32 aimTurn;        // +0xf4 Ai_TurnToLeader; 0 = the shots go straight
            f32 rearRange;      // +0xf8 the mounts that look back turn
            f32 rearCone;       // +0xfc
            f32 rearFireRange;  // +0x100 ... and fire
            f32 rearFireCone;   // +0x104
            f32 heavyPeriod, heavyPause, heavyShots, heavyVariance; // +0x108 AiGun_Setup
            s32 unk_118;
            s32 hitFlag;        // +0x11c the engine cannot be hurt before this flag is set (0 = none) ...
            s32 hitCounter;     // +0x120 ... and this counter has reached hitCount
            s32 hitCount;       // +0x124
            s32 heavyFlag;      // +0x128 the same for the engine's heavy gun
            s32 heavyCounter;   // +0x12c
            s32 heavyCount;     // +0x130
        };
        struct {            // TRAIN_REBEL_ENGINE
            s32 hitFlag, hitCounter, hitCount;                      // +0xc8
        } rebel;
    };
} TrainActor;
RE_CHECK_LAYOUT(sizeof(TrainActor) == 0x134, "TrainActor");

enum { TRAIN_MAX_CARS = 16 };

// The block behind the AI record (AiRec.vars)
typedef struct TrainAi {
    f32 rollPhase;              // +0x00 -1..1
    f32 rollRate;               // +0x04
    f32 TrackingSpeed;          // +0x08
    f32 MoveSpeed;              // +0x0c
    f32 flash[3];               // +0x10 one per mount, 0..1 after a shot
    f32 recoil[3];              // +0x1c
    SND_EMITTER turnSound;      // +0x28 a mount turns
    SND_EMITTER engineSound;    // +0x6c
    u8  turnSoundOn;            // +0xb0
    u8  engineSoundOn;          // +0xb1
    u8  engineVolume;           // +0xb2
    u8  heavyStarted;           // +0xb3 the hatch is open and the heavy gun fires
    AiGun heavyGun;             // +0xb4
} TrainAi;
RE_LAYOUT32(TrainAi, 0xe0);

typedef struct TRAIN_OBJECT_VARS {
    ObjBody body;
    ModelInst  *inst;       // +0x30
    TrainActor *l3dParam;   // +0x34
    AiRec      *ai;         // +0x38
    ModelNode  *base[3];    // +0x3c the gun mounts: turns about y ...
    ModelNode  *barrel[3];  // +0x48 ... tilts about x ...
    ModelNode  *muzzle[3];  // +0x54 ... slides back
    void *baseInfo[3];        // +0x60 Obj_NodeMatrixBegin
    void *barrelInfo[3];      // +0x6c
    void *muzzleInfo[3];      // +0x78
    f32 radius;                 // +0x84
    f32 scale;                  // +0x88
    f32 yaw[3];                 // +0x8c
    f32 pitch[3];               // +0x98
    Shadow *shadow;         // +0xa4
    u16 objNode;                // +0xa8 its places in the object lists
    u16 sideNode;               // +0xaa
    u16 groupNode;              // +0xac
    u16 radarNode;              // +0xae 0xffff = none
    s8  farTicks;               // +0xb0
    u8  gunsLost;               // +0xb1
    u8  type;                   // +0xb2 TrainType
    s8  explosionsLeft;         // +0xb3
    s16 state;                  // +0xb4 TrainState
    s16 heavyBarrel;            // +0xb6 the next one to fire
    f32 fallSpeed;              // +0xb8
    f32 spin;                   // +0xbc
    f32 explosionTimer;         // +0xc0
    u8  spinAxis;               // +0xc4
    u8  smokeStarted;           // +0xc5
    u8  wreckWanted;            // +0xc6
    u8  hatchTicks;             // +0xc7
    u16 HatchAnimID;            // +0xc8
    u16 LinkID[TRAIN_MAX_CARS]; // +0xca objects
    u8  carAlive[TRAIN_MAX_CARS];   // +0xea
    s16 numCars;                // +0xfa
    s8  linkDelay;              // +0xfc
    u8  linked;                 // +0xfd
} TRAIN_OBJECT_VARS;
RE_LAYOUT32(TRAIN_OBJECT_VARS, 0x100);
