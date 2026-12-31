// Not original: what the script of a mod's ship (craft/ship_script.h) does to the ship in the game: its parts turn, its engines burn, the
// cameras stand elsewhere. All of it does nothing for a ship without a script.
#pragma once
#include "craft/craft.h"
#include "craft/mod_ships.h"
#include "craft/ship_script.h"

struct CameraDef;       // main/camera.h

// A mission begins with this ship: a new object of the script's class.
void scripted_Begin(const ModShip* m);
// OnFly, after the craft has moved.
void scripted_Fly(CraftVars* cv, f32 dt);
// OnEngines, for Glow_Draw. False: there is no script, the flames are the game's.
bool scripted_Engines(const char* model, ModelInst* inst, f32 speed);
// OnHangar. y: where the ship hangs. The model has been posed, and what else is to be done is in out.
void scripted_Hangar(const ModShip* m, ModelInst* inst, f32 t, f32 scale, f32 y, ShipPose* out);
// What a pose says, on a model: for the editor's hangar too. m NULL: nobody is told of parts that the model has not. rests: where the
// engines' vertices are at rest, {NULL} the first time; the caller frees them.
typedef struct EngineRest { s16* v; u32 count; } EngineRest;
void scripted_TurnParts(const ModShip* m, ModelInst* inst, const ShipPose* p);
void scripted_SetThrust(EngineRest rests[2], ModelInst* inst, f32 thrust);
// The craft's 16 cameras as the script moves them; the same ones if it does not.
const struct CameraDef* scripted_Cameras(const ModShip* m, const struct CameraDef* cameras);
