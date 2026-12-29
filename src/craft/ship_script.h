// Not original: a mod's ship.lua (docs/mods.md, "Scripts"). Every script has a Lua of its own (LuaJIT's interpreter,
// third_party/luajit.cmake), so mods cannot reach each other, and there is nothing in it that reaches the computer: no files, no other
// programs, no compiled code. What it costs is limited too: memory, and the time of a call. A script that goes wrong is switched off
// until the game is started again, and the ship flies on without it.
//
// A script changes nothing of the game itself: it fills in a ShipPose, and the caller uses that (craft/mod_ships.c, editor/hangar_info.c).
// One thread at a time.
#pragma once
#include "re/prelude.h"

typedef struct ShipScript ShipScript;

typedef struct ShipState {      // what a script can ask about the ship
    float dt;                   // OnFly
    float t;                    // OnHangar
    float speed, speedMin, speedCruise, speedMax;
    float pitch, roll, shields;
    float scale, floor, bottom; // of the hangar
} ShipState;

enum { SHIP_PARTS_MAX = 16, SHIP_CAMERAS = 16 };
typedef struct ShipPose {
    unsigned numParts;
    struct { char name[9]; float x, y, z; } parts[SHIP_PARTS_MAX];  // degrees
    float thrust;               // less than 0: not said
    float tilt, turn, lift, hover, shadowW, shadowL;    // of the hangar
} ShipPose;
extern const ShipPose k_shipPose;       // where a script says nothing

typedef struct ShipCamera {
    unsigned set;               // 1 << i: at[i] is said
    float at[6];                // x, y and z of the camera, then of what it looks at
} ShipCamera;

enum ShipCall { SHIPCALL_FLY, SHIPCALL_ENGINES, SHIPCALL_HANGAR };

// error: what went wrong, and the script is off. Otherwise a line that it printed.
typedef void (*ShipScriptTell)(void* context, bool error, const char* text);
// The text of a ship.lua. NULL: it did not work. tell and context are kept.
ShipScript* shipscript_Load(const char* text, unsigned size, ShipScriptTell tell, void* context);
void shipscript_Free(ShipScript* s);
bool shipscript_Works(const ShipScript* s);     // s may be NULL: no
// A new object of the ship's class: a mission or the hangar begins.
void shipscript_Begin(ShipScript* s);
// pose is k_shipPose if there is no script that works.
void shipscript_Call(ShipScript* s, enum ShipCall call, const ShipState* state, ShipPose* pose);
const ShipCamera* shipscript_Cameras(const ShipScript* s);     // SHIP_CAMERAS of them
