// The structures of the opening crawl (scroller.c).
#pragma once
#include "frontend/hangar.h"

enum { SCROLLER_MAX_OBJ = 2, SCROLLER_NUM_TEMP_VERTS = 0x200 };

// A printed letter: a mesh of one quad
typedef struct ScrollerLetter {
    ShadowPrimList mesh;        // +0x00
    ShadowPoly quad;            // +0x10
} ScrollerLetter;
RE_LAYOUT32(ScrollerLetter, 0x38);

// A line of the text; its letters are the object's meshes
typedef struct ScrollerLine {
    HalObject obj;              // +0x00
    HalVec3 *Verts;             // +0x44 four per letter, NULL = empty line
} ScrollerLine;
RE_LAYOUT32(ScrollerLine, 0x48);

// The models of the scene "frontend/starwars": the title and the logo
typedef struct ScrollerModel {
    const char *name;           // +0x00 "+name" or "-name" of the actor and the model
    ModelInst *Inst;            // +0x04
    StaticActor *actor;         // +0x08
    HalVec3 pos;                // +0x0c
    HalVec3 rot;                // +0x18 degrees
    HalVec3 scale;              // +0x24
} ScrollerModel;
RE_LAYOUT32(ScrollerModel, 0x30);

// A craft that flies by at the end
typedef struct ScrollerCraft {
    ModelInst *inst;            // +0x00
    f32 routePos;               // +0x04 0..1, starts at -0.05 * number
    SND_EMITTER sound;          // +0x08
    u8  volume;                 // +0x4c
    u8  pad_4d[3];
    HalVec3 pos;                // +0x50
    HalVec3 rot;                // +0x5c degrees
    HalVec3 prevPos;            // +0x68 for the sound
    HalSpline route;            // +0x74
    HalVec3 origin;             // +0x80 the route's keys count from here
    struct CraftGlow *CraftFX;  // +0x8c
} ScrollerCraft;
RE_LAYOUT32(ScrollerCraft, 0x90);
