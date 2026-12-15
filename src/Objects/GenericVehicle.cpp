// Object type Vehicle (original src/Objects/GenericVehicle.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x0049D404: stops the looping sound emitter
void __cdecl Vehicle_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xa4, 0x60);
}
RE_HOOK(0x0049D404, Vehicle_StopLoopSfx);
