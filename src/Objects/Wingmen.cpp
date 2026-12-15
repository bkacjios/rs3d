// Object type Wingman (original src/Objects/Wingmen.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004B6DE6: one-shot positional sound 0x1b
void __cdecl Wingman_PlaySfx_1b(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.4f, 0x1b, 0x7E, 0x5A);
}
RE_HOOK(0x004B6DE6, Wingman_PlaySfx_1b);

// 0x004B6E0E: one-shot positional sound 0x3e
void __cdecl Wingman_PlaySfx_3e(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.4f, 0x3e, 0x7E, 0x5A);
}
RE_HOOK(0x004B6E0E, Wingman_PlaySfx_3e);

// 0x004B88D8: one-shot positional sound 0xc
void __cdecl Wingman_PlaySfx_c(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.2f, 0xc, 0x73, 0x28);
}
RE_HOOK(0x004B88D8, Wingman_PlaySfx_c);

// 0x004B8900: one-shot positional sound 0x22
void __cdecl Wingman_PlaySfx_22(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x22, 0x7E, 0x32);
}
RE_HOOK(0x004B8900, Wingman_PlaySfx_22);
