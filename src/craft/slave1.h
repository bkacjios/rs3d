// Slave I, a craft the original does not have (RE_SLAVE1). It is a variant of the Naboo starfighter: it keeps craft
// number 8 and with it the fighter's guns and cockpit, and has its own model, wings, cameras and flight (Slave1_Init in naboo.c), the V-wing's
// cluster missiles, the Imperial shuttle's engine sound, and what the pilot says when hit from the TIEs, as there is no R2 on board.
#pragma once
#include "gsys/base.h"

struct CameraDef;   // main/camera.h

extern bool g_Slave1Selected;   // craft 8 is Slave I. Set by the hangar; means nothing for other crafts

// Its engine: volumes 0..127, in flight and in cutscenes, and in the hangar. The shuttle's sample is nearly twice as loud as the fighters'.
enum { SLAVE1_ENGINE_VOL = 85, SLAVE1_ENGINE_VOL_HANGAR = 75 };
enum { ENGINE_SOUND_SLAVE1 = 0x200 };     // in EngineSoundParams.craftType, with CRAFT_NABOO
// It plays beside those of the shuttles, not in place of one or silenced by one.
void Slave1_AddEngine(void* emitter, void* pos, void* vel, u8 volume);

#define SLAVE1_MODEL "slave1"
// Its package is part of the EXE (assets/slave1). Null if `file` is not "slave1_HMT" or "slave1_HOB".
const void* Slave1_File(const char* file, u32* size);

// Copies the pictures of the pilot (pilot_frnt, pilot_sd) from the X-wing's .HMT file to Slave I's, which only has stand-ins.
// Both as read from the archive, before their offsets are made pointers.
void Slave1_TakePilot(u8* hmt, const u8* xwing);

// Wing angles in degrees, 0 = level in flight, positive = trailing edge up.
void Slave1_SetWings(void* inst, f32 left, f32 right);
// The wings as elevons, by the stick: both for pitch, against each other for roll.
void Slave1_FlyWings(void* inst, s32 player, bool controlled, f32 dt);

// How far the engines burn, 0..1.
void Slave1_SetThrust(void* inst, f32 thrust);

// The Naboo fighter's 16 cameras, moved for a craft that is tall in place of long.
struct CameraDef* Slave1_Cameras(const struct CameraDef* naboo);
