#pragma once
/* Mirror of types/31_craft.h. */
#include "main/object.h"
#include "musyx/types.h"     // SND_EMITTER

/* craft, AI and weapon records. Parsed by Ghidra after 30_object.h.
 * Offsets marked [I] are inferred from one or two uses only. */

/* Player craft record. Lives inside PlayerState at +4 (g_Players 0x704d40, stride 0x2a0),
 * so CraftVars of player 0 starts at 0x704d44. Every craft Control/Update gets a pointer to it. */
typedef struct CraftVars {
    ModelInst *inst;        /* +0x000 craft model instance */
    ObjBody    body;        /* +0x004 pos, fwd, up, vel (Player_GetFrame returns &body.frame) */
    u16  zones[0x40];       /* +0x034 trigger-zone actor ids, 0xffff-terminated (L3d_CheckZone;
                               Player_GetZoneList). Length [I]: the room up to +0xb4 */
    u16  craftType;         /* +0x0b4 CRAFT_* (types 3/4 fly with plain Euler angles near the ground) */
    u16  objId;             /* +0x0b6 craft GameObj id */
    s32  player;            /* +0x0b8 player / viewport index */
    void *shadow;           /* +0x0bc Shadow* */
    f32  health;            /* +0x0c0 shields; a crash takes 20 (Craft_Fly) */
    f32  maxHealth;         /* +0x0c4 Craft_RegenShields refills health toward this */
    f32  crashGrace;        /* +0x0c8 while > 0 a crash costs no shields; counts down once below 1 */
    f32  yaw;               /* +0x0cc heading, degrees. yaw/pitch/roll are kept but not wrapped */
    f32  pitch;             /* +0x0d0 elevation, degrees */
    f32  roll;              /* +0x0d4 degrees */
    f32  yawRate;           /* +0x0d8 per frame (degrees per second until Craft_Fly multiplies by dt) */
    f32  pitchRate;         /* +0x0dc */
    f32  rollRate;          /* +0x0e0 */
    f32  flipPitchRate;     /* +0x0e4 +-6: pitch rate while CRAFTST_FLIPPING */
    f32  speed;             /* +0x0e8 current speed */
    f32  targetSpeed;       /* +0x0ec throttle target */
    f32  accelStep;         /* +0x0f0 speed change per second when accelerating */
    f32  decelStep;         /* +0x0f4 speed change per second when braking */
    f32  turnScale;         /* +0x0f8 stick multiplier; > 1 boosts the yaw rate with action 0x10 */
    f32  bankTurnGain;      /* +0x0fc roll from the turn input, and the bank target */
    f32  altitude;          /* +0x100 -pos.y (the world y axis points down) */
    f32  unk_104;           /* +0x104 15 on every craft; not read */
    f32  hoverHeight;       /* +0x108 ground craft: altitude kept above the ground ahead */
    f32  unk_10c;           /* +0x10c 1 on the speeder and the walker; not read */
    f32  rollGain;          /* +0x110 */
    f32  pitchGain;         /* +0x114 */
    f32  yawGain;           /* +0x118 */
    f32  unk_11c;           /* +0x11c only ever set to 0 */
    f32  bankLimit;         /* +0x120 max bank angle, degrees */
    f32  pitchLimit;        /* +0x124 max pitch angle, degrees */
    f32  deadzoneX;         /* +0x128 dead zone of the turn axis (also used for +y of the pitch axis) */
    f32  deadzoneY;         /* +0x12c dead zone of the pitch axis (-y side) */
    f32  pitchRecoverRate;  /* +0x130 auto pitch recovery gain */
    f32  levelRate;         /* +0x134 auto-level gain */
    f32  hitRollKick;       /* +0x138 Craft_OnHit: roll impulse per unit of hit strength */
    f32  rollImpulse;       /* +0x13c added to roll each frame, decays by rollImpulseDecay */
    f32  rollImpulseDecay;  /* +0x140; while dying: roll spin, degrees per second (+-60, grows to +-180) */
    f32  unk_144;           /* +0x144 40 or 60; probably the limit of rollImpulse; not read */
    f32  hitPitchKick;      /* +0x148 Craft_OnHit: pitch impulse per unit of hit strength */
    f32  pitchImpulse;      /* +0x14c added to pitch each frame, decays by pitchImpulseDecay */
    f32  pitchImpulseDecay; /* +0x150 */
    f32  unk_154;           /* +0x154 40 or 50; probably the limit of pitchImpulse; not read */
    u16  gunIndex;          /* +0x158 gun that fires next (toggled per shot; 0 on fire mode change) */
    u16  unk_15a;
    s32  fireMode;          /* +0x15c laser mode 0..3, cycled by action 0xf; V-wing: 1 shifts the laser start */
    f32  refireTimer;       /* +0x160 counts down; lasers fire at <= 0, then += refireDelay */
    f32  refireDelay;       /* +0x164 seconds between laser shots, per craft */
    f32  refireDelayMulti;  /* +0x168 the same for the fire modes with several guns at once */
    f32  damageScale;       /* +0x16c 7th Weapon_Fire argument of the lasers: 1.0, 2.0 with cheat bit 0x400 */
    f32  unk_170;           /* +0x170 only ever set to 0 */
    f32  unk_174;           /* +0x174 the value of refireDelay on most craft; not read */
    u32  secondaryType;     /* +0x178 secondary weapon type of slot 0 (Secondary_SetupFromProfile) */
    f32  unk_17c;           /* +0x17c only ever set to 0 */
    u16  statusFlags;       /* +0x180 CraftStatus bits */
    u8   unk_182[2];
    f32  invulnTimer;       /* +0x184 Craft_UpdateInvulnerable: status becomes CRAFTST_PLAYER at 0 */
    f32  unk_188;           /* +0x188 only ever set to 0 */
    f32  explodeTimer;      /* +0x18c dying: Craft_Explode when it runs out (6 s from Craft_Die) */
    f32  boostTimer;        /* +0x190 V-wing afterburner: 12 s on ACT_SPECIAL, counts down */
    u8   unk_194[4];        /* +0x194 u32: 4 on the speeder and the walker; not read */
    HalVec3 knockback;      /* +0x198 push applied (and cleared) by Craft_ApplyKnockback */
    HalVec3 groundNormal[2];/* +0x1a4 smoothed ground normals under a ground craft (Craft_LimitAltitude) */
    u8   groundNormalValid; /* +0x1bc */
    u8   unk_1bd[3];
    s32  ffEffect;          /* +0x1c0 gsys force effect handle, -1 none (Craft_PlayForceEffect) */
    s32  ffEffectType;      /* +0x1c4 its table index */
    s32  cameraMode;        /* +0x1c8 camera mode to return to (Camera_SetMode); Craft_Reset sets 2 */
    u16  attachedList;      /* +0x1cc object list of attached objects (Craft_FreeAttached) */
    u8   unk_1ce[0x3a];
    SND_EMITTER scrapeEmitter; /* +0x208 of the ground-scrape loop */
    u8   scrapeEmitterActive; /* +0x24c */
    u8   unk_24d[3];
    HalMatrix orient;       /* +0x250 world matrix; orient.t (+0x274) is the position */
    f32  eulerCopy[3];      /* +0x280 yaw/pitch/roll copied by Craft_UpdateMatrix */
    u8   unk_28c[2];
    u16  cockpitId;         /* +0x28e cockpit object (Cockpit_Handler); Ywing_Update hides it for 2 s on a cockpit secondary shot */
    u32  craftSel;          /* +0x290 player's craft type 0..8 (GameLoop_CreatePlayerCraft; Player_GetCraftType). The AT-ST
                               walker set-up (Camera_SetupAtstPlayer) writes 0 */
    u32  timer;             /* +0x294 0 and 30 at a level's start and when the game pauses; not read */
    u32  timer2;            /* +0x298 */
} CraftVars;

/* Hit record filled by World_GetHeightEx, World_LineOfSight, Craft_SweepObjects and Model_RayTest.
   0x28 bytes. */
typedef struct WorldHit {
    HalVec3 pos;            /* +0x00 contact point */
    HalVec3 normal;         /* +0x0c surface normal. Model_RayTest's points into the model (along the ray) */
    f32  frac;            /* +0x18 hit fraction t of the ray's delta (pos = origin + delta * t) */
    f32  dist;              /* +0x1c [I] distance along the sweep; the nearest hit wins */
    f32  impact;            /* +0x20 [I] object hits: < 0.7 is a glancing contact; damage = (5 - impact) * 8.
                               Model_RayTest stores the volume of the sphere or shape hit here */
    const struct ModelNodeName* part;   /* +0x24 Model_RayTest: named node of the shape hit (NULL: none or sphere) */
} WorldHit;

typedef enum CraftStatus {
    CRAFTST_PLAYER      = 0x001,  /* player controlled */
    CRAFTST_OUT_OF_BOUNDS = 0x002, /* outside the level box: Craft_SteerInBounds turns back, input ignored */
    CRAFTST_DYING       = 0x008,  /* [I] states 8/0x10/0x20/0x40 = destroyed variants */
    CRAFTST_CRASHED     = 0x010,
    CRAFTST_EXPLODED    = 0x020,
    CRAFTST_INVULN      = 0x040,
    CRAFTST_NO_SHADOW   = 0x080,
    CRAFTST_HIDDEN      = 0x100,
    CRAFTST_FLIPPING    = 0x200   /* rolling back upright after flying upside down */
} CraftStatus;

/* Secondary weapon slot, 2 x 0x278 bytes at 0x707ae0 (g_Secondary), indexed by player.
 * Secondary_Setup fills it, Secondary_Update (0x4218b4) runs its state machine. */
/* 2D screen sprite (0x30 bytes) in the view's overlay list (HalView.bitmaps). Secondary_Setup
 * fills the texture fields; Craft_DrawHud sets position, size and colour each frame. */
typedef HalBitmap HudSprite;

/* SecondarySlot.type, CraftVars.secondaryType, GameInfo.secondaryWeapon. */
enum SecondaryType {
    SECONDARY_CHARGED        = 1,   /* hold to charge an ion blast */
    SECONDARY_MISSILE        = 2,
    SECONDARY_HOMING_MISSILE = 3,
    SECONDARY_BOMB           = 4,
    SECONDARY_TORPEDO        = 5,
    SECONDARY_TOW_CABLE      = 6,   /* the snowspeeder (Craft_GetSecondaryWeapon) */
    SECONDARY_CLUSTER        = 7,
    SECONDARY_HOMING_TORPEDO = 8,
    SECONDARY_HOMING_CLUSTER = 9,
    SECONDARY_NONE           = 0xff
};

/* SecondarySlot.state of the homing weapons and the bombs */
enum SecondaryLockState {
    SECLOCK_IDLE     = 0,
    SECLOCK_ARMING   = 1,           /* 0.5 s */
    SECLOCK_READY    = 2,           /* looks for a target; a bomb can drop */
    SECLOCK_COOLDOWN = 3,
    SECLOCK_WAIT     = 4            /* until the button is up */
};

/* SecondarySlot.state of the charged blast */
enum SecondaryChargeState {
    SECCHARGE_IDLE     = 0,
    SECCHARGE_CHARGING = 1,
    SECCHARGE_WAIT     = 2          /* until the button is up */
};

typedef struct SecondarySlot {
    u8   type;              /* +0x000 SECONDARY_* (see docs/sim.md "Secondary weapons") */
    u8   state;             /* +0x001 per-type state (Secondary_Update) */
    u8   ammo;              /* +0x002 0xff = unlimited */
    u8   initialAmmo;       /* +0x003 restored on respawn */
    u8   upgraded;          /* +0x004 */
    u8   cheat100;          /* +0x005 copy of cheatFlags[0] bit 0x100 [I] */
    u8   fireOnRelease;     /* +0x006 g_LoopFlags bit 0x400: the release of the button fires */
    u8   released;          /* +0x007 the button was up since the last trigger */
    u8   gauge;             /* +0x008 HUD arming / lock gauge, 0..200 */
    u8   unk_009;
    u16  mid[10];           /* +0x00a ov_target... HUD textures */
    u8   unk_01e[2];
    f32  timer;             /* +0x020 arming / cooldown timer (0.5 s) */
    f32  power;             /* +0x024 0..1, rises at 4/s while the weapon is usable */
    HudSprite hudSprites[10]; /* +0x028 Craft_DrawHud: [0] [1] reticle (near, far), [2] bomb impact
                               point, [3..7] lock marker (centre + 4 arrows), [8] [9] lock reticle */
    u16  lockTarget;        /* +0x208 object being locked, 0xffff none */
    u8   unk_20a[2];
    f32  lockTimer;         /* +0x20c 0.8 s to lock, 2.5 s hold after the target is lost */
    u8   locked;            /* +0x210 */
    u8   quickShot;         /* +0x211 [I] released within 0.42 s: fired without a lock */
    u16  lockRef;           /* +0x212 Obj_MakeRef list that holds the target */
    f32  lockSwitchTime;    /* +0x214 time a closer candidate has been seen while the lock target is still valid; switches at 2 s */
    f32  holdTime;          /* +0x218 time the button has been held while arming */
    HalVec3 targetPos;      /* +0x21c locked target / bomb launch point */
    u8   launchPoint;       /* +0x228 Secondary_GetLaunchPoint result */
    u8   unk_229[3];
    f32  charge;            /* +0x22c type 1: charge time */
    SND_EMITTER emitter;    /* +0x230 of the type-1 charge sound */
    u8   emitterActive;     /* +0x274 */
    u8   unk_275[3];
} SecondarySlot;

/* AI gun timer (AiRec +0x138 gun 0, +0x164 gun 1; AiGun_Setup / AiGun_Update). */
typedef struct AiGun {
    f32  period;            /* +0x00 burst period: shot interval = period / shots */
    f32  pause;             /* +0x04 pause after a burst (0 = fire continuously) */
    f32  variance;          /* +0x08 random interval jitter: |rand(0..127) - 64| / (64 / variance) */
    f32  timer;             /* +0x0c time to the next shot */
    f32  delay;             /* +0x10 burst delay (Ai_SetGunTarget): callback(obj, n) per expiry */
    f32  damageScale;       /* +0x14 gun 0: the AI's damage scale (Ai_Get/SetDamageScale), 1.0 */
    void *callback;         /* +0x18 s32 (*)(GameObj *obj, s32 burst): nonzero stops the gun */
    s16  shots;             /* +0x1c shots per burst (at least 1) */
    s16  shot;              /* +0x1e */
    f32  fireRange;         /* +0x20 line-of-fire ray length, cut by the terrain (AiMove_GunAimSpeed) */
    s16  rangeX100;         /* +0x24 ftol(arg 8 * 100): line-of-fire range in 1/100 units */
    s16  unk_26;            /* +0x26 ftol(arg 7 * 100); not read */
    s8   burst;             /* +0x28 delay expiries since the last shot */
    u8   blocked;           /* +0x29 the terrain cut the line of fire */
    u8   cone;              /* +0x2a ftol(coneDeg * 2.8222), coneDeg <= 45 */
    u8   armed;             /* +0x2b 0 during the pause */
} AiGun;

/* AI target selection (AiRec +0x114, Ai_SelectTarget). Its tail (+0x1a..+0x20) links to an object kept in a one-entry list
 * (AiLink_Set / AiLink_Clear). */
typedef struct AiTarget {
    f32  cosLimit;          /* +0x00 view cone (cosine) for Ai_InRangeXZEx */
    f32  range;             /* +0x04 */
    f32  playerCosLimit;    /* +0x08 cone and range of the "pick the player" roll */
    f32  playerRange;       /* +0x0c */
    f32  timer;             /* +0x10 re-select when it runs out: 1 s, 5 s after a player lock change */
    char *actorName;        /* +0x14 fixed target actor, or NULL */
    s8   mode1;             /* +0x18 target class (6 = use the caller's) */
    s8   mode2;             /* +0x19 fallback class (6 = use the caller's) */
    u16  id;                /* +0x1a linked object id, 0xffff none */
    u16  Group;             /* +0x1c */
    u16  node;              /* +0x1e */
    u8   active;            /* +0x20 */
    u8   enabled;           /* +0x21 */
    u8   idleOnly;          /* +0x22 classes 7-10 (only targets with AI mode 0); also set when the player roll picked the target */
    u8   playerLock;        /* +0x23 toggles each time the player is picked (or while set) */
} AiTarget;
typedef AiTarget AiLink;

/* AI movement, mode 1: follow a path spline (AiRec +0x08; AiMove_StartPath, src/ai/ai_movement.c).
 * The first three fields are the spline header that Camera_SplineLookAt reads. */
typedef struct AiPath {
    s32  nPoints;           /* +0x00 (AiRec +0x08) of the path */
    HalVec3 *points;        /* +0x04 of the path */
    HalVec3 *pointsEnd;     /* +0x08 points + nPoints */
    HalVec3 angles;         /* +0x0c Euler angles from the spline (x pitch, y yaw, z roll) */
    HalVec3 groundUp;       /* +0x18 ground normal followed with moveFlags 0x10, (0, 1, 0) at the start */
    struct PathActor *def;  /* +0x24 the path (world/level_actors.h) */
    struct PathActor *Next;            /* +0x28 path def to take at the end (AiMove_PickBranch) */
    f32  paramRate;         /* +0x2c speed / length: spline parameter per second */
    f32  param;             /* +0x30 0..1 along the spline */
    s32  laps;              /* +0x34 times round (choice type 1); 0 on a branch */
    f32  groundHeight;      /* +0x38 x0.25 above the ground with moveFlags 4 (AiMove_SetVar40) */
    s32  EventIdx;          /* +0x3c next path event (PathActor.events) */
    f32  eventParam;        /* +0x40 param of the next event, 10 when none is left */
    f32  tangentSmooth;     /* +0x44 Camera_SplineLookAtEx arg 5 (AiMove_StartPath arg 7) [I] */
    f32  speed;             /* +0x48 AiMove_GetSpeed */
    f32  blendFrom;         /* +0x4c AiMove_SetSpeed: speed blend start */
    f32  targetSpeed;       /* +0x50 */
    f32  blendDelta;        /* +0x54 targetSpeed - blendFrom */
    f32  blendT;            /* +0x58 0..1, eased with sin(t * pi / 2) */
    f32  blendRate;         /* +0x5c 1 / blend time */
    /* Variance (AiMove_PathSpline): a vertical bob of amplitude `variance` and a random roll of
     * the bob direction around the forward axis. */
    f32  maxVariance;       /* +0x60 AiMove_SetVariance (x0.25) */
    f32  varianceOverride;  /* +0x64 replaces maxVariance as the goal when nonzero */
    f32  variance;          /* +0x68 current amplitude, moves to the goal at varianceRate */
    f32  varianceRate;      /* +0x6c per second; 0 = derive from varianceTime */
    f32  varianceTime;      /* +0x70 2.0; 0 = jump (rate 100000) */
    f32  bobStep;           /* +0x74 0.05: bob phase step per frame (x speed / 4), not per second */
    f32  rollStep;          /* +0x78 0.022: roll phase step per frame */
    f32  bankScale;         /* +0x7c AiMove_SetVariance arg 2: bob fades out as speed/4 * this * roll -> 90 */
    f32  bob;               /* +0x80 0..1 bob phase (cos(bob * pi)) */
    f32  bobGoal;           /* +0x84 */
    f32  bobTimer;          /* +0x88 new goal when it runs out (120 s, or at the goal) */
    f32  bobT;              /* +0x8c 0..1 ease */
    f32  bobDelta;          /* +0x90 bobGoal - bobFrom */
    f32  bobFrom;           /* +0x94 */
    f32  roll;              /* +0x98 degrees 0..360: direction of the bob around forward */
    f32  rollGoal;          /* +0x9c */
    f32  rollTimer;         /* +0xa0 */
    f32  rollT;             /* +0xa4 */
    f32  rollDelta;         /* +0xa8 signed, at most 180 */
    f32  rollFrom;          /* +0xac */
    HalVec3 prevVel;        /* +0xb0 velocity plus bob of the last frame */
    HalQuat turn;           /* +0xbc last turn applied to the frame (identity at the start) */
    f32  turnLimit;         /* +0xcc degrees, 0..360 (AiMove_SetVariance): slerp limit of `turn` */
    HalVec3 splinePos;      /* +0xd0 position on the spline (before the offsets) */
    f32  liftDist;          /* +0xdc x0.25: offset along up, rolled by -liftRoll (AiMove_StartPath arg 5) */
    f32  liftRoll;          /* +0xe0 degrees (arg 6) */
    f32  offsetAngle;       /* +0xe4 AiMove_RandomOffset: degrees */
    f32  offsetLen;         /* +0xe8 0 = no offset */
    f32  offsetT;           /* +0xec 0..1, one full (1 - cos) swing */
    f32  offsetRate;        /* +0xf0 0.5 per second */
    f32  pitchRate;         /* +0xf4 path event 0x23: +-1 / time (AiMove_ResetBlend: 0) */
    f32  pitch;             /* +0xf8 0..1: pitch up by pitch * 90 degrees (down on a reversed def) */
    u8   waitFlag;          /* +0xfc AiMove_SetPathParams: hold while mission flag waitFlag != waitFlagValue */
    u8   waitFlagValue;     /* +0xfd */
    u8   waitCounter;       /* +0xfe hold while counter waitCounter < waitCount */
    u8   pad_ff;
    s32  waitCount;         /* +0x100 */
    f32  waitTime;          /* +0x104 hold this long (AiMove_SetPathParams arg 2, choice type 7) */
} AiPath;

/* AI movement, modes 2 and 3: roam inside a sphere (2) or an axis-aligned box (3) around an
 * area actor (AiRec +0x08; AiMove_StartRoam / AiMove_StartRoamBox). */
typedef struct AiRoam {
    HalVec3 goal;           /* +0x00 wanted forward direction */
    f32  turnRate;          /* +0x0c degrees per frame at 30 fps, turning back inside */
    f32  curTurnRate;       /* +0x10 */
    f32  speed;             /* +0x14 */
    f32  wanderTimer;       /* +0x18 */
    f32  wanderAngle;       /* +0x1c degrees */
    f32  wanderAngleVar;    /* +0x20 */
    f32  wanderPeriod;      /* +0x24 seconds; 0 = fly straight */
    f32  wanderPeriodVar;   /* +0x28 */
    f32  wanderTurnRate;    /* +0x2c */
    struct AreaActor *area; /* +0x30 pos: the centre, or the corner of a box */
    u8   turning;           /* +0x34 */
    u8   aligned;           /* +0x35 reached the goal direction since the last re-aim */
    u8   pad_36[2];
} AiRoam;

/* AI movement, mode 4: chase the player and steer round obstacles (AiRec +0x08;
 * AiMove_StartChase / AiMove_UpdateChase, src/ai/ai_movement.c). Obstacle sensing: AiSense. */
typedef struct AiSense {
    f32  yawSpread;         /* +0x00 11.25: probes at 0, +-1/3, +-2/3 of 3 * this degrees (yaw) */
    f32  pitchSpread;       /* +0x04 22.5: probes pitched by +-this */
    f32  range;             /* +0x08 probe length: skill * 5, at least 1 */
    f32  minClear;          /* +0x0c clearance wanted: skill * 2, at least 0.4 */
    u8   grid[7][3];        /* +0x10 free distance * 255 / range per direction, 0xff = unknown.
                             * Row = yaw -1, -2/3, -1/3, 0, 1/3, 2/3, 1 (x 3 * yawSpread);
                             * column = pitch +, 0, - (x pitchSpread). */
    u8   pad_25[3];
} AiSense;

enum { CHASEAREA_NONE = 0, CHASEAREA_BOX = 1, CHASEAREA_SPHERE = 2 };  /* AiChase.areaType: where it may chase */
typedef struct AiChase {
    HalVec3 targetPos;      /* +0x00 (AiRec +0x08) player position, idleTarget.pos without a player */
    HalVec3 goal;           /* +0x0c point steered at */
    f32  cruiseSpeed;       /* +0x18 AiMove_StartChase arg 3 */
    f32  maxTurn;           /* +0x1c degrees per second, 10..180 */
    f32  speed;             /* +0x20 */
    f32  turnRate;          /* +0x24 this frame: maxTurn, 100 near obstacles and the ground */
    f32  targetDist;        /* +0x28 */
    f32  escapeSpeed;       /* +0x2c speed / 3 while dodging a close obstacle */
    f32  chaseSpeed;        /* +0x30 */
    f32  skill;             /* +0x34 1 - arg5 / 10, at least 0.1 */
    f32  behindTurn;        /* +0x38 1 + arg5 / 10: turn factor with the target behind */
    f32  speedGoal;         /* +0x3c */
    f32  speedTime;         /* +0x40 */
    f32  speedRate;         /* +0x44 */
    AiSense sense;          /* +0x48 (AiRec +0x50) */
    HalVec3 escapePoint;    /* +0x70 */
    f32  escapeTime;        /* +0x7c */
    f32  escapePitch;       /* +0x80 */
    f32  escapeYaw;         /* +0x84 */
    f32  escapeClear;       /* +0x88 clearance ahead when the dodge started */
    f32  escapeTimer;       /* +0x8c re-check every 0.2 s */
    s16  sameDirCount;      /* +0x90 */
    s16  newDirCount;       /* +0x92 frames another direction was picked */
    s8   escapeDir;         /* +0x94 AiMove_PickDirection code 0..7 */
    s8   lastDir;           /* +0x95 */
    u8   escaping;          /* +0x96 */
    u8   pad_97;
    ObjBody idleTarget;     /* +0x98 chased when the player object is dead (flag 0x10); not written here */
    HalVec3 areaPos;        /* +0xc8 (AiRec +0xd0) area actor position (box corner / sphere centre) */
    HalVec3 areaCentre;     /* +0xd4 */
    HalVec3 areaSize;       /* +0xe0 box size, or x = sphere radius */
    s16  areaType;          /* +0xec CHASEAREA_* */
    s16  pad_ee;
    u16  blockerId;         /* +0xf0 object hit by the forward probe, 0xffff none */
    s16  returning;         /* +0xf2 outside the area: flying back to its centre */
    f32  straightTime;      /* +0xf4 time on target without turning */
    f32  lastGoalDist;      /* +0xf8 */
    f32  escapeHold;        /* +0xfc keep going straight after a dodge: range / speed seconds */
    f32  closeTimer;        /* +0x100 */
    u32  unk_104;
} AiChase;

/* AiRec.moveMode: what moves the object */
enum AiMoveMode {
    AIMOVE_NONE     = 0,
    AIMOVE_PATH     = 1,        /* along a path */
    AIMOVE_ROAM     = 2,        /* anywhere inside a sphere */
    AIMOVE_ROAM_BOX = 3,        /* anywhere inside a box */
    AIMOVE_CHASE    = 4         /* after the player (AiMove_UpdateFollow) */
};

/* Target classes: AiTarget.mode1 / mode2 and the arguments of Ai_SelectTarget. Groups 1..5 are of the other side. */
enum AiTargetClass {
    AITARGET_PLAYER        = 0,
    AITARGET_GROUND        = 1,
    AITARGET_AIR           = 2,
    AITARGET_BUILDING      = 3,
    AITARGET_ANY           = 4, /* marked ones, air, ground and buildings */
    AITARGET_MARKED        = 5,
    AITARGET_NONE          = 6, /* AiTarget: use the caller's class */
    AITARGET_IDLE_PLAYER   = 7, /* 7..10: as 0..3, but only idle ones (Ai_FindNearest) */
    AITARGET_IDLE_GROUND   = 8,
    AITARGET_IDLE_AIR      = 9,
    AITARGET_IDLE_BUILDING = 10
};

/* AI record (GameObj.ai). Movement controller at the start, target link at +0x114,
 * guns at +0x138 and +0x164, health at +0x190. */
typedef struct AiRec {
    void *allocPage;        /* +0x000 AiVarsPage * (AiSys_AllocVars) */
    u8   allocCount;        /* +0x004 slots taken */
    u8   allocSlot;         /* +0x005 first slot */
    u8   pad_006[2];
    union {
        AiPath path;        /* +0x008 mode 1 */
        AiRoam roam;        /* +0x008 modes 2, 3 */
        AiChase chase;      /* +0x008 mode 4 */
        u8   raw[0x108];
    } move;
    u16  moveFlags;         /* +0x110 AiMove_SetFlags */
    u8   moveMode;          /* +0x112 AIMOVE_* */
    u8   unk_113;
    AiTarget target;        /* +0x114 Ai_SelectTarget */
    AiGun guns[2];          /* +0x138 */
    union {                 /* +0x190 */
        s32  health;        /* the value */
        s32 *healthTable;   /* or, when !healthIsValue, the values per difficulty */
    };
    s32  maxHealth;         /* +0x194 */
    u16  MyID;              /* +0x198 */
    s16  mode;              /* +0x19a 0..3, mirrored in GameObj.flags bits 6-7 as 3-mode */
    s32 *groupCount;        /* +0x19c decremented on death [I] */
    s32 *groupCount2;       /* +0x1a0 [I] */
    u8   ownsObject;        /* +0x1a4 Ai_DeleteIfOwned */
    u8   applyFlags;        /* +0x1a5 Ai_OnDestroyed also applies the game flags and counters it is given */
    u8   leftByPath;        /* +0x1a6 a path event took it away: not put back on the map, and it counts as destroyed */
    u8   healthIsValue;     /* +0x1a7 */
    void *vars;             /* +0x1a8 the object's own variables, right after the record (AiSys_Create) */
} AiRec;
/* AiRec.moveFlags (AiMove_SetFlags). Paths send the object message 9: kind 2 and 3 only on demand. */
enum {
    MOVEF_NOTE_SPEED  = 0x01,   /* path: kind 2 with the speed while it changes */
    MOVEF_NOTE_WAITED = 0x02,   /* path: kind 3 when a wait is over */
    MOVEF_GROUND      = 0x04,   /* the height follows the ground */
    MOVEF_LEVEL       = 0x08,   /* path: no pitch */
    MOVEF_GROUND_TILT = 0x10,   /* path: tilts with the ground normal */
    MOVEF_NO_CHANGES  = 0x20,   /* path: ignores the speed, variance and wait events */
    MOVEF_BLIND_GROUND = 0x40,  /* no terrain probes (sense grid) */
    MOVEF_BLIND_OBJECTS = 0x80  /* no object probes */
};

RE_LAYOUT32(CraftVars, 0x29c);
RE_LAYOUT32(SecondarySlot, 0x278);
RE_LAYOUT32(AiTarget, 0x24);
RE_LAYOUT32(AiGun, 0x2c);
RE_LAYOUT32(AiPath, 0x108);
RE_CHECK_LAYOUT(sizeof(AiChase) == 0x108 && sizeof(AiSense) == 0x28, "AiChase size");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(AiRec, moveFlags) == 0x110), "AiRec move");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(AiRec, target) == 0x114 && __builtin_offsetof(AiRec, health) == 0x190), "AiRec layout");
RE_LAYOUT32(WorldHit, 0x28);
