// The structures of the briefing bridge (select_level.c).
#pragma once
#include "main/object.h"

enum { FRONT_MAX_OBJ = 4 };      // models of the scene

// The models of the scene "frontend/bridge"
typedef struct BridgeModel {
    const char *name;           // +0x00 "+name" or "-name" of the actor and the model
    ModelInst *Inst;            // +0x04
    StaticActor *actor;         // +0x08
    HalVec3 pos;                // +0x0c
    HalVec3 *rot;               // +0x18 the actor's
    f32 scale;                  // +0x1c
} BridgeModel;
RE_LAYOUT32(BridgeModel, 0x20);

// A light cone of the level select: a node with one triangle
typedef struct BridgeIcon {
    HalNode   node;             // +0x00
    HalObject obj;              // +0x4c
    HalMesh   mesh;             // +0x90
    u32       polyFlags;        // +0xa0 the polygon of the mesh
    u32       polyOffsets;      // +0xa4
    u32       polyMaterial;     // +0xa8 0 (not textured)
    u16       index[3];         // +0xac
    u16       pad_b2;
    u8        colour[3][4];     // +0xb4 RGBA per corner
    HalVec3   pos[3];           // +0xc0
} BridgeIcon;
RE_LAYOUT32(BridgeIcon, 0xe4);
