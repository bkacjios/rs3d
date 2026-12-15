// Object type RadarDish (original src/Objects/RadarDish.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004A5BC0: one-shot positional sound 0x26
void __cdecl RadarDish_PlaySfx_26(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x26, 0x7F, 0x50);
}
RE_HOOK(0x004A5BC0, RadarDish_PlaySfx_26);

// 0x004A5BE8: one-shot positional sound 0x2a
void __cdecl RadarDish_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x7F, 0x50);
}
RE_HOOK(0x004A5BE8, RadarDish_PlaySfx_2a);

// 0x004A5C10: stops the looping sound emitter
void __cdecl RadarDish_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xb0, 0x6c);
}
RE_HOOK(0x004A5C10, RadarDish_StopLoopSfx);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A4CC9: rotation of the dish. +0x4c is the angular step, +0x48 the angle fraction and +0x50 the acceleration
// factor. While spinning up (step > 0) and past half a turn the factor decays by 0.98 (floor 1.0); the step grows by
// the factor and the angle follows it; the spin stops when the factor reached 1.0 or the angle passed one full turn.
// While stopped (step <= 0) the angle shrinks by 0.9 per call and restarts the cycle (step 0.05, factor 1.1) below 0.05.
void __cdecl RadarDish_UpdateSpin(void* vars)
{
    f32& angle = VarAt<f32>(vars, 0x48);
    f32& step = VarAt<f32>(vars, 0x4c);
    f32& accel = VarAt<f32>(vars, 0x50);
    if (step > 0.0f) {
        if (angle > 0.5f) {
            accel = accel * 0.98f;
            if (accel < 1.0f)
                accel = 1.0f;
        }
        step = step * accel;
        angle = 1.0f * step;
        if (accel == 1.0f || !(angle < 1.0f))
            step = 0.0f;
    } else {
        angle = angle * 0.9f;
        if (angle < 0.05f) {
            step = 0.05f;
            accel = 1.1f;
        }
    }
}
RE_HOOK(0x004A4CC9, RadarDish_UpdateSpin);
