// Things that follow a path on or above the ground: assault boat and waveskimmer (AttackCraft.c), the convoy
// (Convoy.c), the generic vehicle (GenericVehicle.c) and the tank droid (Tankdroid.c).
#pragma once
#include "Objects/objects.h"
#include "main/renderfx.h"   // Shadow, SfxGlow
#include "musyx/types.h"     // SND_EMITTER

// Actor record of the attack craft and the convoy
typedef struct CraftActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    ActorPath path;             // +0x8c
    f32 path_a0;                // +0xa0 AiMove_SetVar40
    f32 hoverHeight;            // +0xa4
    s32 side;                   // +0xa8
    s32 inRadarList;            // +0xac
    s32 targetMode1, targetMode2;   // +0xb0 Ai_SelectTarget
    f32 cone;                   // +0xb8 Ai_InitWander; ByDifficulty: all to +0xc8
    f32 range;                  // +0xbc
    f32 trackSpeed;             // +0xc0
    f32 playerCone;             // +0xc4
    f32 playerRange;            // +0xc8
    s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xcc Ai_SetupGun
    f32 aimTurn;                // +0xdc Ai_TurnToLeader; 0 = the shots go straight; ByDifficulty
} CraftActor;
RE_CHECK_LAYOUT(sizeof(CraftActor) == 0xe0, "CraftActor");

// ---- assault boat, waveskimmer ----
typedef enum AttackCraftKind { ATTACK_BOAT, ATTACK_SKIMMER } AttackCraftKind;
typedef enum AttackCraftState { ATTACK_NEW, ATTACK_MOVING, ATTACK_DYING } AttackCraftState;
typedef struct AttackCraftVars {
    ObjBody body;
    ModelInst  *inst;       // +0x30
    CraftActor *actor;      // +0x34
    AiRec      *ai;         // +0x38
    ModelNode  *swivel[2];  // +0x3c per gun, NULL = the model has none
    ModelNode  *barrel[2];  // +0x44
    ModelNode  *slide[2];   // +0x4c moves with the recoil only
    void *swivelInfo[2];    // +0x54 Obj_NodeMatrixBegin
    void *barrelInfo[2];    // +0x5c
    void *slideInfo[2];     // +0x64
    f32 radius;                 // +0x6c
    f32 scale;                  // +0x70
    f32 yaw[2];                 // +0x74 of the guns, degrees
    f32 pitch[2];               // +0x7c
    f32 hoverPhase;             // +0x84
    f32 hoverRate;              // +0x88
    Shadow *shadow;         // +0x8c
    u16 objNode;                // +0x90 its places in the object lists
    u16 targetNode;             // +0x92
    u16 sideNode;               // +0x94
    u16 radarNode;              // +0x96 0xffff = none
    s8  farTicks;               // +0x98
    u8  kind;                   // +0x99 AttackCraftKind
    u8  state;                  // +0x9a AttackCraftState
    u8  unk_9b;
    f32 TrackingSpeed;          // +0x9c
    f32 MoveSpeed;              // +0xa0
    f32 flash[2];               // +0xa4 0..1 after a shot
    f32 recoil[2];              // +0xac
    SND_EMITTER engine;         // +0xb4
    u8  engineOn;               // +0xf8
    u8  engineVolume;           // +0xf9
    f32 wakeTimer;              // +0xfc
    SfxGlow glows;              // +0x100
} AttackCraftVars;
RE_LAYOUT32(AttackCraftVars, 0x138);

// ---- convoy ----
typedef enum ConvoyKind { CONVOY_TRANSPORT, CONVOY_CARGO, CONVOY_COMBAT } ConvoyKind;
typedef enum ConvoyState { CONVOY_NEW, CONVOY_MOVING, CONVOY_DYING } ConvoyState;
typedef struct CONVOY_OBJECT_VARS {
    ObjBody body;
    ModelInst  *inst;       // +0x30
    CraftActor *actor;      // +0x34
    AiRec      *ai;         // +0x38 its vars: ConvoyAi
    ModelNode  *swivel[2];  // +0x3c per gun, NULL = the model has none
    ModelNode  *barrel[2];  // +0x44
    void *swivelInfo[2];    // +0x4c Obj_NodeMatrixBegin
    void *barrelInfo[2];    // +0x54
    f32 radius;                 // +0x5c
    f32 scale;                  // +0x60
    f32 yaw[2];                 // +0x64 of the guns, degrees
    f32 pitch[2];               // +0x6c
    u16 objNode;                // +0x74 its places in the object lists
    u16 targetNode;             // +0x76
    u16 sideNode;               // +0x78
    u16 radarNode;              // +0x7a 0xffff = none
    Shadow *shadow;         // +0x7c
    f32 hoverPhase;             // +0x80
    f32 hoverRate;              // +0x84
    SND_EMITTER engine;         // +0x88
    u16 enginePitch;            // +0xcc
    u8  engineOn;               // +0xce
    u8  kind;                   // +0xcf ConvoyKind
    s8  farTicks;               // +0xd0
    u8  state;                  // +0xd1 ConvoyState
    u16 unk_d2;
    f32 TrackingSpeed;          // +0xd4
    f32 MoveSpeed;              // +0xd8
    f32 flash[2];               // +0xdc 0..1 after a shot
    f32 recoil[2];              // +0xe4
} CONVOY_OBJECT_VARS;
RE_LAYOUT32(CONVOY_OBJECT_VARS, 0xec);
typedef struct ConvoyAi {
    SND_EMITTER turnSound;
    u16 turnPitch;              // +0x44
    u8  turnSoundOn;            // +0x46
    SfxGlow glows;              // +0x48
} ConvoyAi;
RE_LAYOUT32(ConvoyAi, 0x80);

// ---- generic vehicle ----
typedef enum VehicleState { VEHICLE_NEW, VEHICLE_MOVING, VEHICLE_DYING } VehicleState;
typedef struct GenVehicleActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    s32 kind;                   // +0x8c 0..4: sounds, shadow and death
    ActorPath path;             // +0x90
    f32 path_a4;                // +0xa4 AiMove_SetVar40
    f32 hoverHeight;            // +0xa8
    s32 side;                   // +0xac
    s32 inRadarList;            // +0xb0
} GenVehicleActor;
RE_CHECK_LAYOUT(sizeof(GenVehicleActor) == 0xb4, "GenVehicleActor");
typedef struct GENV_OBJECT_VARS {
    ObjBody body;
    ModelInst       *inst;  // +0x30
    GenVehicleActor *actor; // +0x34
    AiRec           *ai;    // +0x38
    s16 kind;                   // +0x3c
    s16 state;                  // +0x3e VehicleState
    f32 radius;                 // +0x40
    f32 scale;                  // +0x44
    f32 hoverPhase;             // +0x48
    f32 hoverRate;              // +0x4c
    f32 MoveSpeed;              // +0x50
    Shadow *shadow;         // +0x54
    u16 objNode;                // +0x58 its places in the object lists
    u16 targetNode;             // +0x5a
    u16 sideNode;               // +0x5c
    u16 radarNode;              // +0x5e 0xffff = none
    SND_EMITTER engine;         // +0x60
    u8  engineOn;               // +0xa4
    u8  engineVolume;           // +0xa5
    s16 farTicks;               // +0xa6
} GENV_OBJECT_VARS;
RE_LAYOUT32(GENV_OBJECT_VARS, 0xa8);

// ---- tank droid ----
typedef enum TankState { TANK_NEW, TANK_MOVING, TANK_DYING } TankState;
typedef struct TankDroidActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    ActorPath path;             // +0x8c the speed ByDifficulty
    s32 side;                   // +0xa0
    s32 inRadarList;            // +0xa4
    s32 targetMode1, targetMode2;   // +0xa8 Ai_SelectTarget
    f32 cone;                   // +0xb0 Ai_InitWander; ByDifficulty: all to +0xc0
    f32 range;                  // +0xb4
    f32 trackSpeed;             // +0xb8
    f32 playerCone;             // +0xbc
    f32 playerRange;            // +0xc0
    s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xc4 Ai_SetupGun
    f32 gunTurn;                // +0xd4 of the machine gun: Ai_TurnToLeader and its range; ByDifficulty
} TankDroidActor;
RE_CHECK_LAYOUT(sizeof(TankDroidActor) == 0xd8, "TankDroidActor");
typedef struct TDROID_OBJECT_VARS {
    ObjBody body;
    ModelInst      *inst;   // +0x30
    TankDroidActor *actor;  // +0x34
    AiRec          *ai;     // +0x38
    ModelNode *tnode_Guns;  // +0x3c
    ModelNode *tnode_Barrels; // +0x40
    void *turretInfo;       // +0x44 Obj_NodeMatrixBegin
    void *barrelInfo;       // +0x48
    f32 radius;                 // +0x4c
    f32 scale;                  // +0x50
    f32 yaw;                    // +0x54 of the turret, degrees
    f32 pitch;                  // +0x58
    f32 gunHeight;              // +0x5c
    u16 objNode;                // +0x60 its places in the object lists
    u16 targetNode;             // +0x62
    u16 sideNode;               // +0x64
    u16 radarNode;              // +0x66 0xffff = none
    SND_EMITTER turnSound;      // +0x68
    SND_EMITTER treadSound;     // +0xac
    u8  turnSoundOn;            // +0xf0
    u8  treadSoundOn;           // +0xf1
    s8  farTicks;               // +0xf2
    u8  state;                  // +0xf3 TankState
    f32 TrackingSpeed;          // +0xf4
    f32 flash;                  // +0xf8 0..1 after a shot
    f32 recoil;                 // +0xfc
} TDROID_OBJECT_VARS;
RE_LAYOUT32(TDROID_OBJECT_VARS, 0x100);
