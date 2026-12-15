// Object type Shuttle (original src/Objects/Shuttle.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004A9BB7: one-shot positional sound 0x50
void __cdecl Shuttle_PlaySfx_50_A(HalVec3* pos)
{
    if (*((const u8*)pos + 0xC5) == 3)   // original: no sound in this state (byte at vars+0xC5)
        return;
    Obj_PlaySfx3D(pos, 10.0f, 0.1f, 0x50, 0x78, 0x28);
}
RE_HOOK(0x004A9BB7, Shuttle_PlaySfx_50_A);

// 0x004A9BEF: one-shot positional sound 0x50
void __cdecl Shuttle_PlaySfx_50_B(HalVec3* pos)
{
    if (*((const u8*)pos + 0xC5) == 3)   // original: no sound in this state (byte at vars+0xC5)
        return;
    Obj_PlaySfx3D(pos, 10.0f, 0.1f, 0x50, 0x78, 0x28);
}
RE_HOOK(0x004A9BEF, Shuttle_PlaySfx_50_B);
