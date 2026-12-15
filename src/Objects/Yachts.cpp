// Object type Yacht (original src/Objects/Yachts.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004C2AFD: one-shot positional sound 0x23
void __cdecl Yacht_PlaySfx_23(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x23, 0x7D, 0x50);
}
RE_HOOK(0x004C2AFD, Yacht_PlaySfx_23);

// 0x004C2B25: one-shot positional sound 0x4f
void __cdecl Yacht_PlaySfx_4f(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 18.0f, 0.3f, 0x4f, 0x78, 0x28);
}
RE_HOOK(0x004C2B25, Yacht_PlaySfx_4f);

// 0x004C2B4D: one-shot positional sound 0x35
void __cdecl Yacht_PlaySfx_35(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.3f, 0x35, 0x7D, 0x50);
}
RE_HOOK(0x004C2B4D, Yacht_PlaySfx_35);

// 0x004C2B75: one-shot positional sound 0x44
void __cdecl Yacht_PlaySfx_44(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x44, 0x7E, 0x5A);
}
RE_HOOK(0x004C2B75, Yacht_PlaySfx_44);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004C2B9D: engine loop (+0xc8 = running, emitter at +0x84)
void __cdecl Yacht_StartLoopSfx_36(void* vars)
{
    VarAt<u8>(vars, 0xc8) = 1;
    Obj_StartLoopSfx(vars, 0x84, 10.0f, 0.1f, 0xf, 0x36, 0x6e, 0x28);
}
RE_HOOK(0x004C2B9D, Yacht_StartLoopSfx_36);
