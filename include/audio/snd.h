// audio: public MusyX 3D-sound entry points used by game code (simulation/missions). All MSVC __fastcall: em/vid in ECX,
// pos/vol in EDX, the rest on the stack (callee pops). Verified against the disassembly.
// simulation (include/simulation/craft_fn.h) and missions (include/missions/objects.h) still carry private copies of these bindings:
// switch to this header and delete the copies (a TU must not see both: duplicate definitions).
#pragma once
#include "re/hook.h"
#include "simulation/extern.h"   // HalVec3

// em may be null (one-shot). Returns the voice id or -1.
RE_FUNC(0x0058A6E3, u32, __fastcall, sndAddEmitter, (void* em, HalVec3* pos, HalVec3* dir, f32 maxDis, f32 comp,
                                                     u32 flags, u16 fxId, u8 maxVol, u8 minVol));          // ret 0x1c
// As sndAddEmitter with an explicit voice-limit group id.
RE_FUNC(0x0058AD55, u32, __fastcall, sndAddEmitterEx, (void* em, HalVec3* pos, HalVec3* dir, f32 maxDis, f32 comp,
                                                       u32 flags, u16 fxId, u32 groupId, u8 maxVol, u8 minVol)); // ret 0x20
RE_FUNC(0x0058A6B8, u8, __fastcall, snd3d_IsEmitterLooping, (void* em));
RE_FUNC(0x0058AE40, u32, __fastcall, sndCheckEmitter, (void* em));   // voice id if the emitter has an active voice, else -1
RE_FUNC(0x0058F6C6, u32, __fastcall, sndFXVolume, (u32 vid, u8 vol));
