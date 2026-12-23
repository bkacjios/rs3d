// The structures of the cutscene player (cutscene.c).
#pragma once
#include "main/object.h"
#include "main/renderfx.h"
#include "musyx/types.h"

// ---- the script file "cuts/id<level>_<type>" --------------------------------------------------

// An event: what happens when the frame count reaches `frame` (kinds: Cutscene_ProcessEvent)
typedef struct CsEvent {
    u32 kind;       // +0x00
    u32 frame;      // +0x04
    u32 arg[4];     // +0x08 depends on the kind
} CsEvent;

// The tracks of one camera, as indices into CsScript.keys
typedef struct CsCamera {
    u32 pos[3];     // +0x00
    u32 axis[3];    // +0x0c rotation axis
    u32 angle;      // +0x18
    u32 fov;        // +0x1c
} CsCamera;

typedef union CsValue {
    s32 track;      // CSOBJ_ANIMATED: index into CsScript.keys
    f32 value;      // otherwise the value itself
} CsValue;

enum { CSOBJ_PARENT = 0x3f,     // object it is attached to; all bits set = none
       CSOBJ_ANIMATED = 0x40,
       CSOBJ_MODEL = 0x80 };    // has a model; the others only move what is attached to them
typedef struct CsObject {
    char    model[0x1f];    // +0x00 path of the model
    u8      flags;          // +0x1f CSOBJ_*
    CsValue pos[3];         // +0x20
    CsValue scale;          // +0x2c
    CsValue axis[3];        // +0x30 rotation axis
    CsValue angle;          // +0x3c
    CsValue pivot[3];       // +0x40
} CsObject;

typedef struct CsKey {
    f32 value;      // +0x00
    f32 slope;      // +0x04 change per unit of time
    f32 time;       // +0x08 0..1
} CsKey;

typedef struct CsScript {
    u8       unk_00[0x44];
    u32      numFrames;     // +0x44
    u8       unk_48[2];
    u16      numObjects;    // +0x4a
    u8       unk_4c[2];
    u16      numEvents;     // +0x4e
    f32      seconds;       // +0x50 length
    f32      fps;           // +0x54 frames per second
    CsEvent  events[200];   // +0x58
    CsCamera cameras[6];    // +0x1318
    CsObject objects[60];   // +0x13d8
    u32      unk_25a8;
    CsKey    keys[1];       // +0x25ac the keys of all tracks
} CsScript;
RE_CHECK_LAYOUT(sizeof(CsEvent) == 0x18 && sizeof(CsCamera) == 0x20 && sizeof(CsObject) == 0x4c && sizeof(CsKey) == 0xc, "script records");
RE_CHECK_LAYOUT(offsetof(CsScript, cameras) == 0x1318 && offsetof(CsScript, objects) == 0x13d8 && offsetof(CsScript, keys) == 0x25ac, "CsScript");

// ---- tables of the player ---------------------------------------------------------------------

// What the player knows about a model by its name (005ecf88); the list ends with the name "***"
enum { CSCRAFT_GLOW = 1, CSCRAFT_SOUND = 2, CSCRAFT_SHADOW = 4, CSCRAFT_UNCACHE = 8, CSCRAFT_SINGLE = 0x10 };
typedef struct CsCraftInfo {
    char package[0x20];     // +0x00 model package, "" = the path in the script
    char name[0x10];        // +0x20
    f32  lodDist[3];        // +0x30
    char animFile[0x18];    // +0x3c "" = none
    f32  scale;             // +0x54
    u32  flags;             // +0x58 CSCRAFT_*, 0x20 / 0x40 options for loading the package
} CsCraftInfo;
RE_CHECK_LAYOUT(sizeof(CsCraftInfo) == 0x5c, "CsCraftInfo");

// Shadow of a type of craft (005edb08)
typedef struct CsShadowInfo {
    u16 material;           // +0x00
    f32 width;              // +0x04
    f32 length;             // +0x08
    f32 offsetX;            // +0x0c
    f32 offsetZ;            // +0x10
} CsShadowInfo;
RE_CHECK_LAYOUT(sizeof(CsShadowInfo) == 0x14, "CsShadowInfo");

// ---- the running cutscene ---------------------------------------------------------------------

// An object of the script while it plays
typedef struct CsSlot {
    u8        hidden;       // +0x00
    u8        nameEnd;      // +0x01 index of the last character of the model's name without its number
    u8        craft;        // +0x02 index into the CsCraftInfo table
    u8        flags;        // +0x03 CSCRAFT_*
    ModelNode node;         // +0x04 stands for an object without a model
    ModelInst *Instance;    // +0x50
    ModelInst *SimpleInstance; // +0x54 the same when CSCRAFT_SINGLE, else NULL
    s32       anim;         // +0x58 0xffff = none
    s32       animTrack;    // +0x5c
    struct CraftGlow *CraftFX;  // +0x60
    f32       scale;        // +0x64
    f32       animSpeed;    // +0x68
    Shadow   *shadow;       // +0x6c
    HalVec3   pos;          // +0x70 in the world
    HalVec3   prevPos;      // +0x7c
    HalMatrix world;        // +0x88
    u16       emitters;     // +0xb8 list of particle emitters, 0xffff = none
    SND_EMITTER sound;      // +0xbc
    u8        volume;       // +0x100
    u8        unk_101[3];
    SfxGlow   glows;        // +0x104 Sfx_AttachCraftGlows; type SFXGLOW_NONE = none
} CsSlot;
RE_LAYOUT32(CsSlot, 0x13c);

// One of the 64 effect records at 006468b8 (0x30 bytes). state: 0 free, 1 random explosions,
// 2 debris, 3 delayed flash + explosions, 4 missile; `life` counts down to free the record.
typedef struct CsMissile {
    u16 state;
    u16 sub;            // state 1: spawn period (1 in n frames); state 4: 0 init, 1 flying, 2 exploded
    f32 pos[3];
    f32 spread[3];      // state 1: random offset range per axis (state 3: [0] is a timer)
    f32 scaleBase;
    f32 scaleSpread;
    f32 life;
    f32 t;              // elapsed time in the current stage
    u8* inst;           // state 4: "i_missile" ModelInst
} CsMissile;
RE_LAYOUT32(CsMissile, 0x30);

// Wings that open or close (006465b0, 16 of them)
typedef struct CsWingRot {
    f32 from, to;           // +0x00 angles
    f32 start, end;         // +0x08 times
    u16 slot;               // +0x10
    u8  active;             // +0x12
} CsWingRot;
RE_CHECK_LAYOUT(sizeof(CsWingRot) == 0x14, "CsWingRot");

typedef ModelNodeInfo CsNodeInfo;

// A model without its other nodes (CSCRAFT_SINGLE): its object follows the root node
static inline HalObject* Cs_SingleObject(ModelInst* inst) { return (HalObject*)&inst->nodes[1]; }

// Start of the variables of a building in a level that is played as a cutscene
typedef struct CsBuildingVars {
    HalVec3 pos;            // +0x00
    u8      unk_0c[0x24];
    ModelInst *inst;        // +0x30
    struct StaticActor *actor;      // +0x34
} CsBuildingVars;
