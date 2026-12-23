// Things that stay where they are or wander about: turrets (GunTurret.c), radar dish (RadarDish.c), troopers
// (StormTrooper.c), probe droids (ProbeDroid.c), buildings (Destroyable.c), power generators and shields (Shield.c).
#pragma once
#include "Objects/objects.h"
#include "main/renderfx.h"   // Shadow, SfxGlow
#include "musyx/types.h"     // SND_EMITTER

// ---- turrets ----
typedef enum TurretKind { TURRET_GUN, TURRET_ARTILLERY, TURRET_MEGA, TURRET_REBEL, TURRET_TWIN } TurretKind;
typedef enum TurretState { TURRET_NEW, TURRET_ACTIVE, TURRET_EXPLODING, TURRET_WRECK } TurretState;
typedef struct TurretShells {
    s32 ammo;                   // ByDifficulty
    s32 alternate;              // one barrel after the other instead of both
    s32 homing;                 // the shells are told whom to follow
    s32 life;                   // in 1/30 s; ByDifficulty
    f32 height;                 // fires while the target is below a quarter of this
} TurretShells;
typedef struct TurretActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    s32 side;                   // +0x8c
    s32 inRadarList;            // +0x90
    s32 targetMode;             // +0x94 Ai_SelectTarget
    f32 cone;                   // +0x98 Ai_InitWander; ByDifficulty: all to +0xa8
    f32 trackSpeed;             // +0x9c
    f32 range;                  // +0xa0
    f32 playerCone;             // +0xa4
    f32 playerRange;            // +0xa8
    s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xac Ai_SetupGun
    s32 gun_bc;                 // +0xbc ByDifficulty
    union {
        TurretShells artillery;                             // +0xc0 TURRET_ARTILLERY
        struct { s32 hasShells; TurretShells shells; } twin;    // +0xc0 TURRET_TWIN
    };
} TurretActor;
RE_CHECK_LAYOUT(sizeof(TurretActor) == 0xd8, "TurretActor");
typedef struct GTURRET_OBJECT_VARS {
    ObjBody body;
    ModelInst   *inst;      // +0x30
    TurretActor *actor;     // +0x34
    AiRec       *ai;        // +0x38
    ModelNode *tnode_Body;  // +0x3c turns
    ModelNode *tnode_Guns;  // +0x40 tilt
    ModelNode *tnode_Barrels; // +0x44 recoil
    void *turretInfo;       // +0x48 Obj_NodeMatrixBegin
    void *gunsInfo;         // +0x4c
    void *barrelsInfo;      // +0x50
    f32 scale;                  // +0x54
    f32 radius;                 // +0x58
    f32 yaw;                    // +0x5c degrees, half a turn off: the model faces -z
    f32 pitch;                  // +0x60
    u16 objNode;                // +0x64 its places in the object lists
    u16 targetNode;             // +0x66
    u16 sideNode;               // +0x68
    u16 radarNode;              // +0x6a 0xffff = none
    s32 farTicks;               // +0x6c
    s16 kind;                   // +0x70 TurretKind
    s16 state;                  // +0x72 TurretState
    u16 barrel;                 // +0x74 the one that fires next
    f32 TrackingSpeed;          // +0x78
    f32 flash;                  // +0x7c 0..1 after a shot
    f32 recoil;                 // +0x80
    f32 blastTimer;             // +0x84 until the next small explosion
    s32 blastsLeft;             // +0x88
    SND_EMITTER turnSound;      // +0x8c
    u16 turnPitch;              // +0xd0
    u8  turnSoundOn;            // +0xd2
} GTURRET_OBJECT_VARS;
RE_LAYOUT32(GTURRET_OBJECT_VARS, 0xd4);

// ---- radar dish ----
typedef enum DishState { DISH_ALIVE = 1, DISH_DYING } DishState;
typedef struct DishActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    s32 side;                   // +0x8c
    s32 inRadarList;            // +0x90
    f32 trackSpeed;             // +0x94
    s32 spins;                  // +0x98 instead of looking for targets
    s32 targetMode;             // +0x9c Ai_SelectTarget
    f32 cone;                   // +0xa0 Ai_InitWander
    f32 range;                  // +0xa4
} DishActor;
RE_CHECK_LAYOUT(sizeof(DishActor) == 0xa8, "DishActor");
typedef struct RDISH_OBJECT_VARS {
    ObjBody body;
    ModelInst *inst;        // +0x30
    DishActor *actor;       // +0x34
    AiRec     *ai;          // +0x38
    ModelNode *tnode_Dish;  // +0x3c turns
    ModelNode *tnode_Antenna; // +0x40 tilts
    void *dishInfo;         // +0x44 Obj_NodeMatrixBegin
    void *antennaInfo;      // +0x48
    f32 radius;                 // +0x4c
    f32 scale;                  // +0x50
    f32 yaw;                    // +0x54 degrees
    f32 pitch;                  // +0x58
    f32 dishHeight;             // +0x5c
    f32 TrackingSpeed;          // +0x60
    u16 objNode;                // +0x64 its places in the object lists
    u16 targetNode;             // +0x66
    u16 sideNode;               // +0x68
    u16 radarNode;              // +0x6a 0xffff = none
    SND_EMITTER turnSound;      // +0x6c
    u8  turnSoundOn;            // +0xb0
    u8  state;                  // +0xb1 DishState
    s16 farTicks;               // +0xb2
    SfxGlow glows;              // +0xb4
} RDISH_OBJECT_VARS;
RE_LAYOUT32(RDISH_OBJECT_VARS, 0xec);

// ---- troopers ----
typedef enum TrooperKind { TROOPER_STORM, TROOPER_REBEL, TROOPER_CIVILIAN, TROOPER_WORKER } TrooperKind;
typedef enum TrooperState { TROOPER_NEW, TROOPER_WALKING, TROOPER_DYING, TROOPER_STOPPING, TROOPER_SHOOTING } TrooperState;
typedef struct TrooperActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    ActorPath path;             // +0x8c
    s32 side;                   // +0xa0
    s32 inRadarList;            // +0xa4
    s32 targetMode;             // +0xa8 Ai_SelectTarget
    f32 cone;                   // +0xac Ai_InitWander; ByDifficulty
    f32 range;                  // +0xb0
    f32 playerCone;             // +0xb4
    f32 playerRange;            // +0xb8
} TrooperActor;
RE_CHECK_LAYOUT(sizeof(TrooperActor) == 0xbc, "TrooperActor");
typedef struct TrooperVars {
    ObjBody body;
    ModelInst    *inst;     // +0x30
    TrooperActor *actor;    // +0x34
    AiRec        *ai;       // +0x38
    Shadow       *shadow;   // +0x3c
    f32 radius;                 // +0x40
    f32 scale;                  // +0x44
    f32 yaw;                    // +0x48 of the gun, degrees
    f32 pitch;                  // +0x4c
    u16 objNode;                // +0x50 its places in the object lists
    u16 targetNode;             // +0x52
    u16 sideNode;               // +0x54
    u16 radarNode;              // +0x56 0xffff = none
    f32 MoveSpeed;              // +0x58
    f32 trackSpeed;             // +0x5c
    s16 kind;                   // +0x60 TrooperKind
    s16 animFrame;              // +0x62
    s16 state;                  // +0x64 TrooperState
    u8  hasShot;                // +0x66
    s8  farTicks;               // +0x67
    f32 dustTimer;              // +0x68
} TrooperVars;
RE_LAYOUT32(TrooperVars, 0x6c);

// ---- probe droids ----
typedef enum ProbeState { PROBE_IDLE, PROBE_FLYING, PROBE_FALLING, PROBE_RISING, PROBE_ON_LAND, PROBE_IN_WATER } ProbeState;
typedef struct ProbeActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    s32 areaName;               // +0x8c offset from the start of the record; "-" = where it is
    s32 side;                   // +0x90
    s32 inRadarList;            // +0x94
    s32 targetMode1, targetMode2;   // +0x98 Ai_SelectTarget
    f32 cone;                   // +0xa0 Ai_InitWander; ByDifficulty: all to +0xac
    f32 range;                  // +0xa4
    f32 playerCone;             // +0xa8
    f32 playerRange;            // +0xac
    s32 gunPeriod, gunPause, gunShots, gunVariance;     // +0xb0 Ai_SetupGun
    s32 gun_c0;                 // +0xc0 ByDifficulty
    u32 aiVar14c;               // +0xc4 Ai_SetVar14c
} ProbeActor;
RE_CHECK_LAYOUT(sizeof(ProbeActor) == 0xc8, "ProbeActor");
typedef struct ProbeVars {
    ObjBody body;
    ModelInst  *inst;       // +0x30
    ProbeActor *actor;      // +0x34
    AiRec      *ai;         // +0x38
    Shadow     *shadow;     // +0x3c
    f32 scale;                  // +0x40
    f32 radius;                 // +0x44
    f32 bob;                    // +0x48 0..1 its height
    f32 bobStep;                // +0x4c
    f32 bobAccel;               // +0x50
    f32 idleTime;               // +0x54
    f32 idleLimit;              // +0x58 PROBE_RISING: the time left
    HalVec3 home;               // +0x5c
    f32 wanderRange;            // +0x68
    HalVec3 target;             // +0x6c dying: the heading of its shadow (ProbeDroid_KeepShadowHeading)
    f32 speed;                  // +0x78
    HalVec3 tumbleAxis;         // +0x7c
    f32 tumbleRate;             // +0x88
    u16 objNode;                // +0x8c its places in the object lists
    u16 sideNode;               // +0x8e
    u16 radarNode;              // +0x90 0xffff = none
    u16 targetNode;             // +0x92
    s32 farTicks;               // +0x94
    SND_EMITTER hover;          // +0x98
    f32 humTimer;               // +0xdc
    u8  hoverOn;                // +0xe0
    u8  blast;                  // +0xe1 0 = no debris, 2 = with a flash as well
    s16 state;                  // +0xe2 ProbeState
    SfxGlow glows;              // +0xe4
} ProbeVars;
RE_LAYOUT32(ProbeVars, 0x11c);
void RadarDish_StepSpin(ProbeVars* vars, f32 frames);       // RadarDish.c

// ---- buildings and other things that only blow up ----
typedef struct DestroyableActor {
    ObjActor base;
    s32 side;                   // +0x88
    s32 inRadarList;            // +0x8c
    u32 wreck;                  // +0x90 1..3 buildings, 4 fuel tank, 5 none, else the model itself
    HalVec3 wreckSize;          // +0x94 in quarters; 0 = the model's
    s32 playerProof;            // +0xa0 the player's shots do no harm
    s32 noTarget;               // +0xa4 not in the lists of targets
} DestroyableActor;
RE_CHECK_LAYOUT(sizeof(DestroyableActor) == 0xa8, "DestroyableActor");
typedef struct DestroyableVars {
    ObjBody body;
    ModelInst        *inst; // +0x30
    DestroyableActor *actor;    // +0x34
    f32 radius;                 // +0x38
    u16 objNode;                // +0x3c its places in the object lists
    u16 targetNode;             // +0x3e 0xffff = none
    u16 sideNode;               // +0x40
    u16 radarNode;              // +0x42 0xffff = none
    u8  farTicks;               // +0x44
    u8  isWreck;                // +0x45
    u8  hasGlows;               // +0x46
    SfxGlow glows;              // +0x48
} DestroyableVars;
RE_LAYOUT32(DestroyableVars, 0x80);

// ---- power generators ----
enum { PGEN_PLATES = 8 };
typedef enum PowerGenState { PGEN_INTACT, PGEN_COLLAPSING } PowerGenState;
typedef struct PowerGenActor {
    ObjActor base;
    s32 removeWhenFar;          // +0x88
    u32 side;                   // +0x8c
    s32 inRadarList;            // +0x90
    f32 spinSpeed;              // +0x94
} PowerGenActor;
RE_CHECK_LAYOUT(sizeof(PowerGenActor) == 0x98, "PowerGenActor");
typedef struct PowerGenVars {
    ObjBody body;
    ModelInst     *inst;    // +0x30
    ObjBody beamBody;           // +0x34
    ModelInst     *binst;   // +0x64
    PowerGenActor *actor;   // +0x68
    AiRec         *ai;      // +0x6c
    ModelNode *bottom;      // +0x70
    ModelNode *middle;      // +0x74
    ModelNode *top;         // +0x78
    ModelNode *plate[PGEN_PLATES];      // +0x7c
    void *bottomInfo;       // +0x9c Obj_NodeMatrixBegin
    void *middleInfo;       // +0xa0
    void *topInfo;          // +0xa4
    void *plateInfo[PGEN_PLATES];       // +0xa8
    HalVec3 beamSize;           // +0xc8
    s32 plateHealth[PGEN_PLATES];           // +0xd4
    u16 plateTarget[PGEN_PLATES];           // +0xf4 attached objects (Attach_CreateAtLocator), 0xffff = none
    u16 flying[2];              // +0x104 the middle and the bottom, once they have come off
    u16 landed[2];              // +0x108 the same objects when they are down
    HalVec3 landedAt[2];        // +0x10c
    u8  numLanded;              // +0x124
    u8  state;                  // +0x125 PowerGenState
    s16 platesGone;             // +0x126
    f32 radius;                 // +0x128
    f32 scale;                  // +0x12c
    f32 middleAngle;            // +0x130 degrees
    f32 bottomAngle;            // +0x134
    f32 plateAngle;             // +0x138
    f32 liftTime;               // +0x13c 0..1
    f32 lift;                   // +0x140 0..1 of the top
    u16 objNode;                // +0x144 its places in the object lists
    u16 targetNode;             // +0x146
    u16 sideNode;               // +0x148
    u16 radarNode;              // +0x14a 0xffff = none
    s32 farTicks;               // +0x14c
    SND_EMITTER hum;            // +0x150
    u8  unk_194[0x44];
    u8  humOn;                  // +0x1d8
    SfxGlow glows;              // +0x1dc
} PowerGenVars;
RE_LAYOUT32(PowerGenVars, 0x214);

// ---- shields ----
enum { RIPPLE_ACTIVE = 1, RIPPLE_POINT = 2, RIPPLE_BAND = 4 };
typedef struct ShieldRipple {
    u8  color[4];               // at the edge
    f32 delta[4];               // +0x04 the change to the middle; [3] grows and fades with the age
    f32 threshold;              // +0x14 0..65536 how far it reaches
    s16 dir[3];                 // +0x18 x 256
    u16 unk_1e;
    u16 flags;                  // +0x20 RIPPLE_*, 0 = free
    HalVec3 spin;               // +0x24 degrees per second
    f32 age;                    // +0x30 0..1
    f32 rate;                   // +0x34
    f32 fade;                   // +0x38
} ShieldRipple;
RE_CHECK_LAYOUT(sizeof(ShieldRipple) == 0x3c, "ShieldRipple");
enum { SHIELD_RIPPLES = 4 };
typedef struct ShieldFx {
    u32 ** colors;       // the colours of each vertex, NULL after each
    HalObject *mesh;        // +0x04
    ShieldRipple ripples[SHIELD_RIPPLES];   // +0x08
} ShieldFx;
RE_LAYOUT32(ShieldFx, 0xf8);
typedef enum ShieldState { SHIELD_UP, SHIELD_HIT, SHIELD_SINKING, SHIELD_FADING } ShieldState;
typedef struct ShieldActor {
    LevelActor hdr;
    HalVec3 scale;              // +0x28
    u8  unk_34[0x38];
    s32 removeWhenFar;          // +0x6c
    s32 modelH;                 // +0x70 the model is "shield_h", not "shield"
    s32 counter;                // +0x74 it goes down when this counter ...
    s32 counterValue;           // +0x78 ... has got here
    s32 flag;                   // +0x7c or this flag ...
    u32 flagValue;              // +0x80 ... is this
} ShieldActor;
RE_CHECK_LAYOUT(sizeof(ShieldActor) == 0x84, "ShieldActor");
// What Shield_FxHandler is created with
typedef struct ShieldFxParams {
    ObjBody body;
    HalVec3 scale;              // +0x30
    u16     parent;             // +0x3c the object that has the shield
    const char *model;      // +0x40
} ShieldFxParams;
RE_LAYOUT32(ShieldFxParams, 0x44);
typedef struct ShieldVars {
    ModelInst   *inst;
    ShieldActor *actor;     // +0x04
    ObjBody  body;              // +0x08
    ShieldFx fx;                // +0x38
    f32 timer;                  // +0x130 until the next ripple; SHIELD_SINKING: the height of the band
    u32 unk_134;
    f32 radius;                 // +0x138
    HalVec3 scale;              // +0x13c
    HalMatrix attach;           // +0x148 its place on the parent
    u16 parent;                 // +0x178
    s16 farTicks;               // +0x17a
    u8  state;                  // +0x17c ShieldState
} ShieldVars;
RE_LAYOUT32(ShieldVars, 0x180);
