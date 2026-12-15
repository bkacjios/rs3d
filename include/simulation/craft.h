#pragma once
/* Mirror of types/31_simulation_craft.h. */
#include "simulation/object.h"

/* simulation craft, AI and weapon records. Parsed by Ghidra after 30_simulation_object.h.
 * Offsets marked [I] are inferred from one or two uses only. */

/* Player craft record. Lives inside PlayerState at +4 (g_Players 0x704d40, stride 0x2a0),
 * so CraftVars of player 0 starts at 0x704d44. Every craft Control/Update gets a pointer to it. */
typedef struct CraftVars {
    ModelInst *inst;        /* +0x000 craft model instance */
    ObjBody    body;        /* +0x004 frame + velocity (Player_GetFrame returns &body.frame) */
    u8   unk_034[0x80];
    u16  craftType;         /* +0x0b4 0 xwing .. (see docs/sim.md) */
    u16  objId;             /* +0x0b6 craft GameObj id */
    s32  player;            /* +0x0b8 player / viewport index */
    void *shadow;           /* +0x0bc Shadow* */
    u8   unk_0c0[0xc];
    f32  euler[3];          /* +0x0cc pitch, yaw, roll in degrees */
    f32  pitchRate;         /* +0x0d8 */
    f32  yawRate;           /* +0x0dc */
    f32  rollRate;          /* +0x0e0 */
    u8   unk_0e4[4];
    f32  speed;             /* +0x0e8 current speed */
    f32  targetSpeed;       /* +0x0ec throttle target */
    f32  accelStep;         /* +0x0f0 speed change per second when accelerating */
    f32  decelStep;         /* +0x0f4 speed change per second when braking */
    f32  turnPitch;         /* +0x0f8 [I] */
    f32  turnYaw;           /* +0x0fc [I] */
    u8   unk_100[0x10];
    f32  turnFactor110;     /* +0x110 [I] */
    f32  turnFactor114;     /* +0x114 [I] */
    f32  turnFactor118;     /* +0x118 [I] */
    u8   unk_11c[4];
    f32  bankLimit;         /* +0x120 max bank angle, degrees */
    u8   unk_124[4];
    f32  deadzoneX;         /* +0x128 stick dead zone */
    f32  deadzoneY;         /* +0x12c */
    u8   unk_130[0xc];
    f32  rollImpulse;       /* +0x13c */
    f32  rollImpulse2;      /* +0x140 */
    u8   unk_144[8];
    f32  rollDecay;         /* +0x14c */
    u8   unk_150[0x28];
    void *weapon;           /* +0x178 [I] */
    u8   unk_17c[4];
    u16  statusFlags;       /* +0x180 CraftStatus bits */
    u8   unk_182[0x4a];
    u16  attachedList;      /* +0x1cc object list of attached objects (Craft_FreeAttached) */
    u8   unk_1ce[0x3a];
    u8   engineEmitter[0x44]; /* +0x208 SND_EMITTER */
    u8   engineEmitterActive; /* +0x24c */
    u8   unk_24d[3];
    HalMatrix orient;       /* +0x250 world matrix; orient.t (+0x274) is the position */
    u8   unk_280[0x1c];
} CraftVars;

typedef enum CraftStatus {
    CRAFTST_PLAYER      = 0x001,  /* player controlled */
    CRAFTST_DYING       = 0x008,  /* [I] states 8/0x10/0x20/0x40 = destroyed variants */
    CRAFTST_CRASHED     = 0x010,
    CRAFTST_EXPLODED    = 0x020,
    CRAFTST_INVULN      = 0x040,
    CRAFTST_NO_SHADOW   = 0x080,
    CRAFTST_HIDDEN      = 0x100
} CraftStatus;

/* Secondary weapon slot, 2 x 0x278 bytes at 0x707ae0. */
typedef struct SecondarySlot {
    u8   type;              /* +0x000 1..8 */
    u8   active;            /* +0x001 */
    u8   ammo;              /* +0x002 */
    u8   initialAmmo;       /* +0x003 */
    u8   unk_004[0x20];
    f32  unk_024;           /* +0x024 */
    u8   unk_028[0x250];
} SecondarySlot;

/* Link to another object kept in a one-entry object list (AiLink_Set / AiLink_Clear). */
typedef struct AiLink {
    u8   unk_00[0x1a];
    u16  id;                /* +0x1a linked object id, 0xffff none */
    u16  list;              /* +0x1c list id */
    u16  node;              /* +0x1e node in list */
    u8   active;            /* +0x20 */
} AiLink;

/* AI record (GameObj.unk_10). Movement controller at the start, target link at +0x114,
 * guns at +0x138 and +0x164, health at +0x190. */
typedef struct AiRec {
    u8   unk_000[0x110];
    u16  moveFlags;         /* +0x110 AiMove_SetFlags */
    u8   moveMode;          /* +0x112 0 none, 1 path, 2 heading, 3 orbit, 4 follow */
    u8   unk_113[0x7d];
    s32  health;            /* +0x190 value, or s32* per-difficulty table when !healthIsValue */
    s32  maxHealth;         /* +0x194 */
    u16  objId;             /* +0x198 */
    s16  mode;              /* +0x19a 0..3, mirrored in GameObj.flags bits 6-7 as 3-mode */
    s32 *groupCount;        /* +0x19c decremented on death [I] */
    s32 *groupCount2;       /* +0x1a0 [I] */
    u8   ownsObject;        /* +0x1a4 Ai_DeleteIfOwned */
    u8   unk_1a5;
    u8   unk_1a6;
    u8   healthIsValue;     /* +0x1a7 */
} AiRec;

static_assert(sizeof(CraftVars) == 0x29c, "CraftVars size");
static_assert(sizeof(SecondarySlot) == 0x278, "SecondarySlot size");
