// Object type Destroyable (original src/Objects/Destroyable.c, actor handler 0x0049B430).
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x0049C36E: one-shot positional sound `fxId` at the object (vars starts with the frame)
void __cdecl Destroyable_PlaySfx(void* vars, u16 fxId)
{
    Obj_PlaySfx3D(static_cast<HalVec3*>(vars), 24.0f, 0.8f, fxId, 0x7f, 0x50);
}
RE_HOOK(0x0049C36E, Destroyable_PlaySfx);
