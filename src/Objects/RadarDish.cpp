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
