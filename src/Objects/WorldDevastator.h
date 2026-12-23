// The World Devastator (WorldDevastator.c): the hull, its turrets, shield generator, water vortices and debris.
#pragma once
#include "Objects/objects.h"
#include "main/renderfx.h"   // ParticleForce, ParticleEmitter
#include "musyx/types.h"     // SND_EMITTER

enum { DEV_SECTIONS = 4, MAX_CHILD_OBJECTS = 0x20 };
typedef enum DevState { DEV_NEW, DEV_FLYING, DEV_FALLING, DEV_LANDED, DEV_DONE } DevState;

// Actor record of the hull (type 0x37)
typedef struct DevActor {
    LevelActor hdr;
    HalVec3 scale;          // +0x28
    u16     zones[0x1c];    // +0x34 L3d_CheckZone
    s32     health;         // +0x6c of each section
    ActorEvent destroyed;   // +0x70
    s32     removeWhenFar;  // +0x88
    s32     pathName;       // +0x8c offset from the start of the record; "-" = no path
    f32     moveSpeed;      // +0x90
    u32     pathLiftDist;        // +0x94 AiMove_StartPathA
    u32     pathLiftRoll;        // +0x98
    f32     pathStart;      // +0x9c
    f32     path_a0;        // +0xa0 AiMove_SetVar40
    f32     hoverHeight;    // +0xa4
    f32     hoverRate;      // +0xa8
    f32     tiltAngle;      // +0xac how far the hull tilts when sections are gone
    f32     DamageTiltTime; // +0xb0
    s32     side;           // +0xb4
    s32     inRadarList;    // +0xb8
    s32     genHealth;      // +0xbc shield generator
    ActorEvent genDestroyed;    // +0xc0
    f32     pullRange;      // +0xd8 Devastator_UpdateVacuumPull; ByDifficulty: all three
    f32     pullCone;       // +0xdc degrees
    f32     pullForce;      // +0xe0
    s32     turretNames[5]; // +0xe4 offsets from the start of the record: actors of the turrets tpt, sdh, btg, btm, spt
} DevActor;
RE_CHECK_LAYOUT(sizeof(DevActor) == 0xf8, "DevActor");

// Actor record of a turret
typedef struct DevTurretActor {
    LevelActor hdr;
    u8      unk_28[0x38];
    s32     health;         // +0x60
    ActorEvent destroyed;   // +0x64
    s32     targetMode1, targetMode2;   // +0x7c Ai_SelectTarget
    f32     cone;           // +0x84 Ai_InitWander; ByDifficulty: all to +0x94
    f32     trackSpeed;     // +0x88
    f32     range;          // +0x8c
    f32     playerCone;     // +0x90
    f32     playerRange;    // +0x94
    s32     gunPeriod, gunPause, gunShots, gunVariance;     // +0x98 Ai_SetupGun
    s32     shots;          // +0xa8 the heavy turret has only so many; ByDifficulty
    s32     homing;         // +0xac its shells look for the target
    s32     shellLife;      // +0xb0 1/30 s; ByDifficulty
    f32     maxHeight;      // +0xb4 no shot at a target above a quarter of this
    f32     shell_b8;       // +0xb8 handed to the shell
    s32     fireFlag;       // +0xbc no shot before this flag is set (0 = none) ...
    s32     fireCounter;    // +0xc0 ... and this counter has reached fireCount
    s32     fireCount;      // +0xc4
} DevTurretActor;
RE_CHECK_LAYOUT(sizeof(DevTurretActor) == 0xc8, "DevTurretActor");

// The hull
typedef struct DevVars {
    ObjBody body;
    ModelInst *inst;        // +0x30
    DevActor  *actor;       // +0x34
    AiRec     *ai;          // +0x38
    f32 radius;                 // +0x3c
    f32 scale;                  // +0x40
    f32 scaleY;                 // +0x44 the wreck sags ...
    f32 restScaleY;             // +0x48 ... to this
    u16 objNode;                // +0x4c its places in the object lists
    u16 sideNode;               // +0x4e
    u16 groupNode;              // +0x50
    u16 radarNode;              // +0x52 0xffff = none
    f32 hoverPhase;             // +0x54
    f32 hoverRate;              // +0x58
    f32 tilt;                   // +0x5c degrees
    f32 tiltPhase;              // +0x60
    f32 tiltRate;               // +0x64
    f32 tiltAngle;              // +0x68
    f32 tiltBlend;              // +0x6c 0..1 from tiltFrom to tiltTo
    HalQuat tiltFrom;           // +0x70
    HalQuat tiltTo;             // +0x80
    HalVec3 tiltAxis;           // +0x90
    u8  unk_9c[0xc];
    HalVec3 corner[DEV_SECTIONS];   // +0xa8 relative to the hull
    u8  firstGone;              // +0xd8 the first section that broke off (bit)
    u8  breaksUp;               // +0xd9
    u8  unk_da[2];
    f32 pullCone;               // +0xdc cosine
    f32 pullRange;              // +0xe0
    f32 pullForce;              // +0xe4
    s32 sectionHealth[DEV_SECTIONS];    // +0xe8
    u8  shielded;               // +0xf8 until the generator is destroyed
    u8  sectionsGone;           // +0xf9 bits
    s16 numGone;                // +0xfa
    u16 VortexIDs[DEV_SECTIONS]; // +0xfc objects, 0xffff = none
    u16 oldVortex[DEV_SECTIONS];    // +0x104 vortices that still fade
    u16 shieldGlow[DEV_SECTIONS];   // +0x10c
    u16 section[DEV_SECTIONS];  // +0x114
    u16 piece[DEV_SECTIONS];    // +0x11c sections that fly off
    s32 farTicks;               // +0x124
    SND_EMITTER engineSound;    // +0x128
    SND_EMITTER vacuumSound;    // +0x16c
    u8  engineSoundOn;          // +0x1b0
    u8  vacuumSoundOn;          // +0x1b1
    s16 state;                  // +0x1b2 DevState
    s16 NumChildren;            // +0x1b4
    u16 turrets[MAX_CHILD_OBJECTS];   // +0x1b6
    u16 GeneratorID;            // +0x1f6
    ObjBody flown;              // +0x1f8 the body without tilt and hover
    ParticleForce smokeForce[4];    // +0x228
    f32 smokeTimer;             // +0x2b8
    SfxGlow glows;              // +0x2bc Sfx_AttachCraftGlows
} DevVars;
RE_LAYOUT32(DevVars, 0x2f4);

// WDEV_GUN_OBJECT_VARS.kind: by the name of the model, which is also that of the locators on the hull. Index in g_DevKinds.
enum DevTurretKind { DEVTURRET_TPT, DEVTURRET_BTG, DEVTURRET_SDH, DEVTURRET_SPT, DEVTURRET_BTM };
// ActorNote.child.what of the NOTE_CHILD_GONE that the devastator gets
enum DevChildKind { DEVCHILD_TURRET, DEVCHILD_GENERATOR, DEVCHILD_VORTEX };

typedef struct WDEV_GUN_OBJECT_VARS {
    ObjBody body;
    ModelInst      *inst;       // +0x30
    DevTurretActor *actor;      // +0x34
    AiRec          *ai;         // +0x38
    ModelNode *node[3];     // +0x3c DevastatorKind.names
    void      *nodeInfo[3]; // +0x48 Obj_NodeMatrixBegin
    HalMatrix onHull;           // +0x54
    f32 scale;                  // +0x84
    f32 radius;                 // +0x88
    f32 yaw;                    // +0x8c
    f32 pitch;                  // +0x90
    f32 TrackingSpeed;          // +0x94 degrees per second
    f32 flash;                  // +0x98 0..1 after a shot
    f32 recoil;                 // +0x9c
    s32 shotsLeft;              // +0xa0
    s16 kind;                   // +0xa4 g_DevKinds
    u16 hull;                   // +0xa6 object
    u16 objNode;                // +0xa8
    u16 groupNode;              // +0xaa
    s16 dying;                  // +0xac
    s16 barrel;                 // +0xae the next one to fire
    f32 explosionTimer;         // +0xb0
    s16 explosionsLeft;         // +0xb4
} WDEV_GUN_OBJECT_VARS;
RE_LAYOUT32(WDEV_GUN_OBJECT_VARS, 0xb8);

typedef struct WDEV_SHLD_GEN_OBJECT_VARS {
    ObjBody body;
    ModelInst *inst;        // +0x30
    AiRec     *ai;          // +0x34
    f32 radius;                 // +0x38
    f32 scale;                  // +0x3c
    HalMatrix onHull;           // +0x40
    u16 hull;                   // +0x70 object
    u8  unk_72[6];
    u16 objNode;                // +0x78
    u16 groupNode;              // +0x7a
    s16 destroyed;              // +0x7c
    SND_EMITTER sound;          // +0x80
    u8  soundOn;                // +0xc4
} WDEV_SHLD_GEN_OBJECT_VARS;
RE_LAYOUT32(WDEV_SHLD_GEN_OBJECT_VARS, 0xc8);

typedef struct DevVortexVars {
    ObjBody body;
    ModelInst *inst;        // +0x30
    f32 modelScale;             // +0x34
    HalVec3 scale;              // +0x38
    f32 radius;                 // +0x44
    f32 spin;                   // +0x48 degrees
    u16 hull;                   // +0x4c object
    u16 objNode;                // +0x4e
    u16 groupNode;              // +0x50
    s16 locator;                // +0x52
    SND_EMITTER sound;          // +0x54
    u8  soundOn;                // +0x98
    u8  fading;                 // +0x99
    u16 spray;                  // +0x9a Sfx_AttachWaterSpray
    ModelInst *hullInst;    // +0x9c in the front end, where the hull is no object
} DevVortexVars;
RE_LAYOUT32(DevVortexVars, 0xa0);

typedef struct DevDebrisVars {
    ObjBody body;
    ModelInst *inst;        // +0x30
    f32 scale;                  // +0x34
    f32 growth;                 // +0x38 per second
    HalVec3 axis;               // +0x3c
    f32 spin;                   // +0x48
} DevDebrisVars;
RE_LAYOUT32(DevDebrisVars, 0x4c);

// What a particle emitter hands to its child objects (Particle_*, flag 0x40)
typedef struct ParticleChildMsg {
    ParticleEmitter *emitter;
    Particle        *particle;
    f32              age;           // MSG_DRAW
    struct DrawMsgArgs *draw;   // MSG_DRAW
} ParticleChildMsg;
