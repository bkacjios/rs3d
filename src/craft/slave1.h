// Slave I, a craft the original does not have (RE_SLAVE1). It is a variant of the Naboo starfighter: it keeps craft
// number 8 and with it the fighter's flight, weapons, cockpit and sounds, and has its own model, wings and cameras.
#pragma once
#include "gsys/base.h"

struct CameraDef;   // main/camera.h

extern bool g_Slave1Selected;   // craft 8 is Slave I. Set by the hangar; means nothing for other crafts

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
