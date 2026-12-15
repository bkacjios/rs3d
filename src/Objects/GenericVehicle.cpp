// Object type Vehicle (original src/Objects/GenericVehicle.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x0049D404: stops the looping sound emitter
void __cdecl Vehicle_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xa4, 0x60);
}
RE_HOOK(0x0049D404, Vehicle_StopLoopSfx);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------
// The vehicle kind is the s16 at vars +0x3c.

// 0x0049D0E9: one-shot sound by kind 0..4 (anything else is silent)
void __cdecl Vehicle_PlaySfx_21_23_22_24(void* vars)
{
    HalVec3* pos = static_cast<HalVec3*>(vars);
    switch (VarAt<s16>(vars, 0x3c)) {
    case 0: Obj_PlaySfx3D(pos, 20.0f, 0.8f, 0x21, 0x7f, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x23, 0x7f, 0x50); break;
    case 2: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x22, 0x7f, 0x50); break;
    case 3: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x21, 0x7f, 0x50); break;
    case 4: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x24, 0x7f, 0x50); break;
    }
}
RE_HOOK(0x0049D0E9, Vehicle_PlaySfx_21_23_22_24);

// 0x0049D1DD: one-shot sound 0x2a by kind 0..4
void __cdecl Vehicle_PlaySfx_2a(void* vars)
{
    HalVec3* pos = static_cast<HalVec3*>(vars);
    switch (VarAt<s16>(vars, 0x3c)) {
    case 0: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7d, 0x50); break;
    case 2: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    case 3: Obj_PlaySfx3D(pos, 12.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    case 4: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    }
}
RE_HOOK(0x0049D1DD, Vehicle_PlaySfx_2a);

// 0x0049D2D1: engine loop by kind 0..3 (+0xa4 = running, +0xa5 = volume, emitter at +0x60)
void __cdecl Vehicle_StartLoopSfx_52_3d_6b_6c(void* vars)
{
    switch (VarAt<s16>(vars, 0x3c)) {
    case 0:
        VarAt<u8>(vars, 0xa4) = 1; VarAt<u8>(vars, 0xa5) = 0x78;
        Obj_StartLoopSfx(vars, 0x60, 9.0f, 0.6f, 0xf, 0x52, 0x78, 0);
        break;
    case 1:
        VarAt<u8>(vars, 0xa4) = 1; VarAt<u8>(vars, 0xa5) = 0x7d;
        Obj_StartLoopSfx(vars, 0x60, 18.0f, 0.8f, 0xf, 0x3d, 0x7d, 0);
        break;
    case 2:
        VarAt<u8>(vars, 0xa4) = 1; VarAt<u8>(vars, 0xa5) = 0x78;
        Obj_StartLoopSfx(vars, 0x60, 15.0f, 0.6f, 0xf, 0x6b, 0x78, 0);
        break;
    case 3:
        VarAt<u8>(vars, 0xa4) = 1; VarAt<u8>(vars, 0xa5) = 0x7c;
        Obj_StartLoopSfx(vars, 0x60, 15.0f, 0.6f, 0xf, 0x6c, 0x7c, 0);
        break;
    }
}
RE_HOOK(0x0049D2D1, Vehicle_StartLoopSfx_52_3d_6b_6c);

// 0x0049D42E: hover bob (phase +0x48, rate +0x4c, amplitude actor +0xa8)
void __cdecl Vehicle_UpdateSpin(void* vars, f32 dt) { Obj_UpdateHoverSpin(vars, dt, 0x48, 0x4c, 0xa8); }
RE_HOOK(0x0049D42E, Vehicle_UpdateSpin);

// 0x0049D057: init; move speed (+0x50) comes from the actor (+0x94) and must be positive
void __cdecl Vehicle_InitVars(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt<u16>(vars, 0x3e) = 0;
    VarAt<u32>(vars, 0x50) = *(u32*)(VarAt<u8*>(vars, 0x34) + 0x94);
    if (VarAt<f32>(vars, 0x50) <= 0.0f)
        Assert_Fail("genv->MoveSpeed > 0.0f", "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericVehicle.c", 0x93);
    Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(VarAt<u8*>(vars, 0x34) + 0x6c), VarAt<void*>(vars, 0x34));
    Ai_SetMode(VarAt<AiRec*>(vars, 0x38), *(s16*)(VarAt<u8*>(vars, 0x34) + 0xac));
}
RE_HOOK(0x0049D057, Vehicle_InitVars);

// 0x0049D510: effects when a vehicle dies; by death kind (+0x3c): 0 explosion + shockwave + 5..7 debris + shadow, 1 big
// (ring shockwave around the model centre with the model extents as its velocity, explosion, 15 pieces), 2..4 explosion.
void __cdecl Vehicle_SpawnEffects(void* vars)
{
    f32 extents[3];
    HalVec3 center;
    Sfx_GetObjectExtents(VarAt<u16>(VarAt<u8*>(vars, 0x38), 0x198), extents, nullptr);
    Object_GetCenter(VarAt<void*>(vars, 0x30), &center);
    f32 size = VarAt<f32>(vars, 0x40);
    switch (VarAt<u16>(vars, 0x3c)) {
    case 0: {
        Shockwave_Spawn(static_cast<HalVec3*>(vars));
        Explosion_Spawn(static_cast<HalVec3*>(vars), size * 1.2000000476837158f);
        s32 count = crt_rand() % 3 + 5;
        for (s32 i = 0; i < count; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, VarAt<f32>(vars, 0x40) / 4.0f, 0x46, 0, 0);
            p.x = p.x + VarAt<f32>(vars, 0);
            p.y = p.y + VarAt<f32>(vars, 4);
            p.z = p.z + VarAt<f32>(vars, 8);
            Sfx_RandomRange(&v.x, 1.0f, 2.0f);
            f32 scale = static_cast<f32>(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224);
            f32 life = static_cast<f32>(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.6000000238418579);
            f32 spin = static_cast<f32>(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0);
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
        Shadow_CreateObject(vars, 1.0f * VarAt<f32>(vars, 0x44), 1.5f * VarAt<f32>(vars, 0x44), 0xc);
        break;
    }
    case 1: {
        f32 frame[12];   // pos (model centre), forward and up of the vehicle, extents as velocity
        frame[0] = center.x;
        frame[1] = center.y;
        frame[2] = center.z;
        for (int i = 0; i < 6; i++)
            frame[3 + i] = VarAt<f32>(vars, 0xc + i * 4);
        frame[9] = extents[0];
        frame[10] = extents[1];
        frame[11] = extents[2];
        Sfx_SpawnShockwave(2, frame, nullptr, 0.8f, 1.2f, 0.6f);
        Explosion_Spawn(static_cast<HalVec3*>(vars), size * 5.0f);
        Shockwave_Spawn(static_cast<HalVec3*>(vars));
        for (s32 i = 0; i < 0xf; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, VarAt<f32>(vars, 0x40) / 4.0f, 0x32, 0, 0);
            p.x = p.x + VarAt<f32>(vars, 0);
            p.y = p.y + VarAt<f32>(vars, 4);
            p.z = p.z + VarAt<f32>(vars, 8);
            Sfx_RandomRange(&v.x, 1.5f, 4.0f);
            f32 scale = static_cast<f32>(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224);
            f32 life = static_cast<f32>(crt_fabs(Obj_RandSigned(25.600000381469727f)) + 2.5);
            f32 spin = static_cast<f32>(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0);
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
        Shadow_CreateObject(vars, 6.0f * VarAt<f32>(vars, 0x44), 10.0f * VarAt<f32>(vars, 0x44), 0xc);
        break;
    }
    case 2:
    case 3:
    case 4: Explosion_Spawn(static_cast<HalVec3*>(vars), size * 3.0f); break;
    }
}
RE_HOOK(0x0049D510, Vehicle_SpawnEffects);
