// Object type Tie (original src/Objects/TIE_Fighter.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004AFD28: one-shot positional sound 0x21
void __cdecl Tie_PlaySfx_21_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x21, 0x7F, 0x50);
}
RE_HOOK(0x004AFD28, Tie_PlaySfx_21_A);

// 0x004AFD50: one-shot positional sound 0x73
void __cdecl Tie_PlaySfx_73_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.8f, 0x73, 0x7F, 0x50);
}
RE_HOOK(0x004AFD50, Tie_PlaySfx_73_A);

// 0x004AFD78: one-shot positional sound 0x21
void __cdecl Tie_PlaySfx_21_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x21, 0x7F, 0x50);
}
RE_HOOK(0x004AFD78, Tie_PlaySfx_21_B);

// 0x004AFDA0: one-shot positional sound 0x73
void __cdecl Tie_PlaySfx_73_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.8f, 0x73, 0x7F, 0x50);
}
RE_HOOK(0x004AFDA0, Tie_PlaySfx_73_B);

// 0x004AFDC8: one-shot positional sound 0x2a
void __cdecl Tie_PlaySfx_2a_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x5A);
}
RE_HOOK(0x004AFDC8, Tie_PlaySfx_2a_A);

// 0x004AFDF0: one-shot positional sound 0x2a
void __cdecl Tie_PlaySfx_2a_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 12.0f, 0.5f, 0x2a, 0x6E, 0x50);
}
RE_HOOK(0x004AFDF0, Tie_PlaySfx_2a_B);

// 0x004B031C: one-shot positional sound 0xb
void __cdecl Tie_PlaySfx_b(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 10.0f, 0.4f, 0xb, 0x6E, 0x3C);
}
RE_HOOK(0x004B031C, Tie_PlaySfx_b);

// 0x004B0344: one-shot positional sound 0x31
void __cdecl Tie_PlaySfx_31(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 15.0f, 0.2f, 0x31, 0x6E, 0x3C);
}
RE_HOOK(0x004B0344, Tie_PlaySfx_31);

// 0x004B071F: one-shot positional sound 0x30
void __cdecl Tie_PlaySfx_30(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.8f, 0x30, 0x6E, 0x3C);
}
RE_HOOK(0x004B071F, Tie_PlaySfx_30);
