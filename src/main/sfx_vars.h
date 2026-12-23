// Private: the variables and creation parameters of the visual effects (sfx_handlers.c). Include after sfx_local.h.
#pragma once
#include "main/renderfx.h"   // HalNodeObject

// MSG_DRAW as the effects use it (DrawMsgArgs)
// ---- ember ----
typedef struct SfxEmberParams {
    HalVec3 *pos;
    u32     *colour;
    u32     *splashColour;
    f32      size;
} SfxEmberParams;
typedef struct SfxEmber {
    ObjBody   body;
    HalSprite spr;              // +0x30
    u32       splashColour;     // +0x60
    u32       unk_64;
    f32       age;              // +0x68
} SfxEmber;
RE_LAYOUT32(SfxEmber, 0x6c);

// ---- smoke of a burning wreck ----
typedef struct SfxWreckSmokeParams { f32 surfaceScale; f32 size; u16 objId; } SfxWreckSmokeParams;
typedef struct SfxWreckSmoke {
    HalVec3   pos;              // +0x00
    f32       frame;            // +0x0c phase * 16
    HalNodeObject hal;          // +0x10
    HalSprite spr;              // +0xa0
    f32       phase;            // +0xd0
    f32       alpha;            // +0xd4
    f32       baseSize;         // +0xd8
    f32       size;             // +0xdc
    f32       growth;           // +0xe0
    f32       surfaceScale;     // +0xe4
    HalVec3   local;            // +0xe8 the point on the wreck
    u16       objId;            // +0xf4
    u16       ref;              // +0xf6
} SfxWreckSmoke;
RE_LAYOUT32(SfxWreckSmoke, 0xf8);

// ---- growing sprite ----
typedef struct SfxSpriteParams {
    HalVec3 *pos;
    f32 size, endSize;          // +0x04
    f32 rate;                   // +0x0c
    f32 speed;                  // +0x10
    f32 width, height;          // +0x14
    f32 pull;                   // +0x1c
    f32 fadeLen;                // +0x20
} SfxSpriteParams;
typedef struct SfxSprite {
    HalSprite spr;
    HalVec3   pos;              // +0x30
    f32       size;             // +0x3c
    f32       rate;             // +0x40
    f32       speed;            // +0x44
    f32       widthScale;       // +0x48
    f32       heightScale;      // +0x4c
    f32       pull;             // +0x50 toward the camera
    f32       growth;           // +0x54
    f32       width;            // +0x58
    f32       height;           // +0x5c
    f32       age;              // +0x60 0..1
    f32       fadeLen;          // +0x64
} SfxSprite;
RE_LAYOUT32(SfxSprite, 0x68);

// ---- wake ----
// Creation block of the wake / surface impact spray handler (0x00486107, 0x30 bytes).
typedef struct SfxWakeParams {
    HalVec3* pos;     // +0x00
    HalVec3* vel;     // +0x04 velocity of the object
    void* colA;       // +0x08
    void* colB;       // +0x0c
    f32 halfSize;     // +0x10
    f32 c;            // +0x14
    f32 a;            // +0x18
    f32 b;            // +0x1c
    f32 invLife;      // +0x20
    f32 scale;        // +0x24
    f32 k;            // +0x28 always 0.3
    u16 objId;        // +0x2c
    u16 pad;
} SfxWakeParams;
RE_LAYOUT32(SfxWakeParams, 0x30);
typedef struct WAKE_VARS {
    SfxFrame left;
    SfxFrame right;             // +0x30
    HalVec3  fwd;               // +0x60
    HalVec3  up;                // +0x6c
    ModelInst *inst;        // +0x78
    ModelInst *inst2;       // +0x7c
    HalVec3  scale;             // +0x80
    HalVec3  growth;            // +0x8c
    u8       tint[4];           // +0x98
    f32      radius;            // +0x9c
    f32      rate;              // +0xa0
    f32      age;               // +0xa4 0..1
} WAKE_VARS;
RE_LAYOUT32(WAKE_VARS, 0xa8);

// ---- shockwave ----
enum { SHOCKWAVE_RETURNS = 0x8000 };   // grows and shrinks again; nothing sets it
typedef struct SfxShockwaveParams {
    SfxFrame *frame;
    u32      *colour;       // NULL = white
    u32 type;                   // +0x08 | SHOCKWAVE_RETURNS
    f32 size, endSize;          // +0x0c
    f32 life;                   // +0x14
} SfxShockwaveParams;
typedef struct SfxShockwave {
    ModelInst *inst;
    SfxFrame frame;             // +0x04
    u8       tint[4];           // +0x34
    u32      type;              // +0x38
    f32      size;              // +0x3c
    f32      growth;            // +0x40
    f32      left;              // +0x44 1..0
    f32      rate;              // +0x48
    f32      spinSpeed;         // +0x4c
    f32      spin;              // +0x50
} SfxShockwave;
RE_LAYOUT32(SfxShockwave, 0x54);

// ---- debris chunk ----
typedef struct SfxDebrisParams {
    HalVec3 *pos;
    HalVec3 *vel;
    f32 smokeA, smokeB;         // +0x08 Craft_SpawnSmoke
    f32 scale;                  // +0x10
} SfxDebrisParams;
typedef struct SfxDebris {
    ObjBody body;
    ModelInst *inst;        // +0x30 NULL = only its smoke
    HalVec3 axis;               // +0x34
    f32     spin;               // +0x40 degrees per second
    f32     age;                // +0x44 since the last bounce
    f32     bounce;             // +0x48
    f32     gravity;            // +0x4c
    f32     drag;               // +0x50
    f32     life;               // +0x54
    f32     scale;              // +0x58
    u16     smoke;              // +0x5c emitter
} SfxDebris;
RE_LAYOUT32(SfxDebris, 0x60);

typedef struct SFX_DETACH_VARS {
    u16     ref;                // the owner
    ModelNode *node;        // +0x04
    ObjBody body;               // +0x08
    f32     gravity;            // +0x38
    f32     bounce;             // +0x3c
    f32     life;               // +0x40
    HalMatrix world;            // +0x44 of the node when it broke off, around its middle
    HalVec3 offset;             // +0x74
    HalVec3 axis;               // +0x80
    f32     spin;               // +0x8c
    f32     age;                // +0x90
} SFX_DETACH_VARS;
RE_LAYOUT32(SFX_DETACH_VARS, 0x94);
// MSG_PIECE_LANDED to the owner: the part is about to vanish
typedef struct SfxDetachedMsg { u16 id; u16 pad; f32 pos[3]; } SfxDetachedMsg;

// ---- water spray ----
// Creation block of Sfx_WaterSprayHandler (0x20 bytes).
enum {  // type
    SFX_SPRAY_ATTACHED = 0,     // moves with an object
    SFX_SPRAY_RING     = 1,
    SFX_SPRAY_SPLASH   = 2,
    SFX_SPRAY_COLUMN   = 3
};
typedef struct SfxSprayParams {
    f32* dims;       // +0x00 three floats (radius, a, radius)
    void* pos;       // +0x04
    void* dir;       // +0x08 Sfx_SpawnWaterColumn only
    f32 grow;        // +0x0c radius growth (r1 - r0)
    f32 invLife;     // +0x10
    u32 unk14;
    f32 extra;       // +0x18
    u16 parentObj;   // +0x1c 0xffff = none
    u16 type;        // +0x1e SFX_SPRAY_*
} SfxSprayParams;
RE_LAYOUT32(SfxSprayParams, 0x20);
typedef struct SfxSpray {
    SfxFrame frame;
    ModelInst *inst;        // +0x30
    HalVec3 size;               // +0x34
    u8      tint[4];            // +0x40
    f32     radius;             // +0x44
    f32     age;                // +0x48 0..1
    f32     arcHeight;          // +0x4c SFX_SPRAY_ATTACHED: the second swing's phase
    f32     arc;                // +0x50 radians; SFX_SPRAY_ATTACHED: the swing's phase
    f32     arcSpeed;           // +0x54 SFX_SPRAY_ATTACHED: the least height
    f32     strength;           // +0x58 0..1; splashes: their final radius
    f32     growth;             // +0x5c
    f32     rate;               // +0x60
    u16     objId;              // +0x64
    u16     ref;                // +0x66
    u8      type;               // +0x68 SFX_SPRAY_*
    u8      flag;               // +0x69 SFX_SPRAY_ATTACHED: above water; splashes: the flash is made
} SfxSpray;
RE_LAYOUT32(SfxSpray, 0x6c);

// ---- trail ribbon ----
// Creation block of Sfx_TrailHandler (message 1), 0x1c bytes.
typedef struct TRAIL_NEW_MSG {
    u16 parent;
    s16 count;
    u8 sub;          // locator sub index (CreateTrailAtNode)
    u8 pad5[3];
    s32 index;       // locator index; -1 = free offset
    f32 width;
    f32* offset;     // free offset (CreateTrail) or NULL
    void* colours;
    u8 parent_cant_die, flagB;
    u8 pad1a[2];
} TRAIL_NEW_MSG;
RE_LAYOUT32(TRAIL_NEW_MSG, 0x1c);
enum { SFX_TRAIL_SEGMENTS = 7, SFX_TRAIL_POINTS = 8 };
typedef struct SfxTrailPoint { s16 left[4], right[4]; } SfxTrailPoint;     // 1/256 units from the anchor
typedef struct SfxTrailQuad {   // polygon record with four colours
    u32 flags, offsets;
    u16 pad_08, material;
    u16 vtx[4];                 // +0x0c
    s16 uv[4][2];               // +0x14
    u8  rgba[4][4];             // +0x24
} SfxTrailQuad;
typedef struct SfxTrailBody {   // what is drawn
    HalNodeObject hal;
    HalMesh       mesh;                         // +0x90
    SfxTrailQuad  quads[SFX_TRAIL_SEGMENTS];    // +0xa0
} SfxTrailBody;
RE_LAYOUT32(SfxTrailBody, 0x20c);
RE_VAR(0x0064BA68, SfxTrailBody, g_sfxTrailTemplate);      // Sfx_Init
typedef struct SfxTrail {
    u16     watch_group;        // the parent; 0xffff = the trail may outlive it
    u16     objId;              // +0x02
    u16     numPoints;          // +0x04 taken so far
    u16     segments;           // +0x06 at most
    u8      moved;              // +0x08
    u8      dying;              // +0x09
    u8      fadeSpeed;          // +0x0a
    u8      sub;                // +0x0b
    s32     locator;            // +0x0c
    f32     width;              // +0x10
    f32     samples;            // +0x14 due
    f32     sampleRate;         // +0x18
    HalVec3 anchor;             // +0x1c
    HalVec3 offset;             // +0x28
    u8      colour[4];          // +0x34
    u8 *colours;            // +0x38 one per point, or NULL
    HalNodeObject hal;          // +0x3c
    HalMesh mesh;               // +0xcc
    SfxTrailQuad  quads[SFX_TRAIL_SEGMENTS];    // +0xdc
    SfxTrailPoint points[SFX_TRAIL_POINTS];     // +0x248 a ring
} SfxTrail;
RE_LAYOUT32(SfxTrail, 0x2c8);
