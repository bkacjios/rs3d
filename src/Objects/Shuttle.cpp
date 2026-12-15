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

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A9B34: engine loop (+0xc4 = running, emitter at +0x80); +0xc5 == 3 selects the heavier sound 0x53
void __cdecl Shuttle_StartLoopSfx_39(void* vars)
{
    VarAt<u8>(vars, 0xc4) = 1;
    if (VarAt<u8>(vars, 0xc5) != 3)
        Obj_StartLoopSfx(vars, 0x80, 14.0f, 0.4f, 0xf, 0x39, 0x78, 0x28);
    else
        Obj_StartLoopSfx(vars, 0x80, 18.0f, 0.6f, 0xf, 0x53, 0x7f, 0x28);
}
RE_HOOK(0x004A9B34, Shuttle_StartLoopSfx_39);

// 0x004A9A7A: one-shot 0x22; kind +0xc5 == 3 is louder and closer
void __cdecl Shuttle_PlaySfx_22(void* vars)
{
    HalVec3* pos = static_cast<HalVec3*>(vars);
    if (VarAt<u8>(vars, 0xc5) != 3)
        Obj_PlaySfx3D(pos, 24.0f, 0.3f, 0x22, 0x7d, 0x50);
    else
        Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x22, 0x7f, 0x50);
}
RE_HOOK(0x004A9A7A, Shuttle_PlaySfx_22);

// 0x004A9AD7: one-shot 0x4f by kind
void __cdecl Shuttle_PlaySfx_4f(void* vars)
{
    HalVec3* pos = static_cast<HalVec3*>(vars);
    if (VarAt<u8>(vars, 0xc5) != 3)
        Obj_PlaySfx3D(pos, 18.0f, 0.1f, 0x4f, 0x78, 0x50);
    else
        Obj_PlaySfx3D(pos, 20.0f, 0.3f, 0x4f, 0x78, 0x50);
}
RE_HOOK(0x004A9AD7, Shuttle_PlaySfx_4f);
