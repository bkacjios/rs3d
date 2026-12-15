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

// 0x004C2927: AI reset (also called at spawn: `params` is the MSG_CREATE_ALT block when the yacht is a clone, then
// the clone's difficulty table gives the hit points). +0x50 = max hits, +0x54 = hits left (<1: state 2 = already dead),
// bob phases +0x58 / +0x5c with random rates +0x60 / +0x64, bob amount +0x68; the initial forward / up vectors are
// saved at +0x6c / +0x78 for Yacht_UpdateBob.
void __cdecl Yacht_OnAiReset(GameObj* obj, s32 arg2, SpawnAltParams* params)
{
    (void)arg2;
    void* vars = obj->mem;
    u8* a = VarAt<u8*>(vars, 0x34);
    Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(VarAt<u8*>(vars, 0x34) + 0x6c), VarAt<void*>(vars, 0x34));
    Ai_SetMode(VarAt<AiRec*>(vars, 0x38), *(s16*)(VarAt<u8*>(vars, 0x34) + 0xa4));
    if ((obj->flags & 0x20) == 0) {
        VarAt<u32>(vars, 0x50) = *(u32*)(a + 0x58);
        if (VarAt<s32>(vars, 0x50) == 0) {
            VarAt<u32>(vars, 0x50) = *(u32*)(a + 0xc8 + g_Difficulty * 4);
            if (VarAt<s32>(vars, 0x50) == 0)
                VarAt<u32>(vars, 0x50) = 1;
        }
        VarAt<u32>(vars, 0x54) = *(u32*)(a + 0xc8 + g_Difficulty * 4);
    } else {
        VarAt<u32>(vars, 0x50) = *(u32*)(static_cast<u8*>(params->clone) + 0xc8 + g_Difficulty * 4);
        if (VarAt<s32>(vars, 0x50) == 0)
            VarAt<u32>(vars, 0x50) = 1;
        VarAt<u32>(vars, 0x54) = VarAt<u32>(vars, 0x50);
    }
    VarAt<u8>(vars, 0xc9) = VarAt<s32>(vars, 0x54) < 1 ? 2 : 0;
    VarAt<u32>(vars, 0x58) = 0;
    VarAt<f32>(vars, 0x60) = static_cast<f32>(crt_fabs(static_cast<f32>((crt_rand() & 0x7f) - 64.0f) / 320.0f));
    VarAt<u32>(vars, 0x5c) = 0;
    VarAt<f32>(vars, 0x64) = static_cast<f32>(crt_fabs(static_cast<f32>((crt_rand() & 0x7f) - 64.0f) / 320.0f));
    VarAt<u32>(vars, 0x68) = 0;
    for (int i = 0; i < 6; i++)
        VarAt<u32>(vars, 0x6c + i * 4) = VarAt<u32>(vars, 0xc + i * 4);
    VarAt<u8>(vars, 0xc8) = 0;
}
RE_HOOK(0x004C2927, Yacht_OnAiReset);

// 0x004C2BD8: gentle bob: two phases (+0x58, +0x5c; -1..1, rate +0x60 / +0x64) tilt the saved orientation (+0x6c fwd,
// +0x78 up) about X and Z by sin(pi * phase) * amount (+0x68, ramping up to 1 at 0.5/s).
void __cdecl Yacht_UpdateBob(void* vars, f32 dt)
{
    VarAt<f32>(vars, 0x58) = dt * VarAt<f32>(vars, 0x60) + VarAt<f32>(vars, 0x58);
    if (1.0f < VarAt<f32>(vars, 0x58))
        VarAt<f32>(vars, 0x58) = VarAt<f32>(vars, 0x58) - 2.0f;
    VarAt<f32>(vars, 0x5c) = dt * VarAt<f32>(vars, 0x60) + VarAt<f32>(vars, 0x5c);
    if (1.0f < VarAt<f32>(vars, 0x5c))
        VarAt<f32>(vars, 0x5c) = VarAt<f32>(vars, 0x5c) - 2.0f;
    VarAt<f32>(vars, 0x68) = dt * 0.5f + VarAt<f32>(vars, 0x68);
    if (1.0f < VarAt<f32>(vars, 0x68))
        VarAt<u32>(vars, 0x68) = 0x3f800000;
    HalQuat qx, qz, q;
    hal_QuatFromAxisIndex(&qx, 0, static_cast<f32>(crt_sin(VarAt<f32>(vars, 0x58) * 3.1415927f) * VarAt<f32>(vars, 0x68)));
    hal_QuatFromAxisIndex(&qz, 2, static_cast<f32>(crt_sin(VarAt<f32>(vars, 0x5c) * 3.1415927f) * VarAt<f32>(vars, 0x68)));
    hal_QuatMul(&qz, &qx, &q);
    HalVec3 out;
    hal_QuatRotateVector(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x6c), &out);
    VarAt<f32>(vars, 0xc) = out.x;
    VarAt<f32>(vars, 0x10) = out.y;
    VarAt<f32>(vars, 0x14) = out.z;
    hal_QuatRotateVector(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x78), &out);
    VarAt<f32>(vars, 0x18) = out.x;
    VarAt<f32>(vars, 0x1c) = out.y;
    VarAt<f32>(vars, 0x20) = out.z;
}
RE_HOOK(0x004C2BD8, Yacht_UpdateBob);
