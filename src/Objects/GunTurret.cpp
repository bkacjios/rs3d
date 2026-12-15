// Object type Turret (original src/Objects/GunTurret.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x0049F2C8: one-shot positional sound 0x26
void __cdecl Turret_PlaySfx_26(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x26, 0x7F, 0x5A);
}
RE_HOOK(0x0049F2C8, Turret_PlaySfx_26);

// 0x0049F2F0: one-shot positional sound 0x2a
void __cdecl Turret_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7F, 0x50);
}
RE_HOOK(0x0049F2F0, Turret_PlaySfx_2a);

// 0x0049F318: stops the looping sound emitter
void __cdecl Turret_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xd2, 0x8c);
}
RE_HOOK(0x0049F318, Turret_StopLoopSfx);

// 0x004A02F4: signed XZ angle
f32 __cdecl Turret_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004A02F4, Turret_SignedAngleXZ);

// 0x004A0399: signed pitch angle
f32 __cdecl Turret_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004A0399, Turret_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x0049FEA5: target selection with the turret's sight mode (actor +0x94, second mode 6 = unchanged); the attack state
// (+0x72) is set to 1 whether or not a target was found.
void __cdecl Turret_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt<u8*>(vars, 0x34);
    Ai_SelectTarget(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0x94), 6, dt);
    VarAt<u16>(vars, 0x72) = 1;
}
RE_HOOK(0x0049FEA5, Turret_SelectTarget);

// 0x004A0588: hit flash timer (+0x7c) and its ramp (+0x80)
void __cdecl Turret_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt<f32>(vars, 0x7c), &VarAt<f32>(vars, 0x80), dt);
}
RE_HOOK(0x004A0588, Turret_UpdateTimers);

// 0x004A03FC: loop (+0xd2 = running, +0xd0 = 0x2000, emitter at +0x8c)
void __cdecl Turret_StartLoopSfx_27(void* vars)
{
    if (VarAt<u8>(vars, 0xd2) == 0) {
        VarAt<u8>(vars, 0xd2) = 1;
        VarAt<u16>(vars, 0xd0) = 0x2000;
        Obj_StartLoopSfx(vars, 0x8c, 8.0f, 0.1f, 7, 0x27, 0x64, 0x28);
    }
}
RE_HOOK(0x004A03FC, Turret_StartLoopSfx_27);

// 0x0049F4A4: AI gun callback for the second barrel: locator "a", wobble, and fire weapon type 0 when the aim allows.
// Always returns 0.
s32 __cdecl Turret_AimGun_B(GameObj* obj, s32 which)
{
    (void)which;
    static const f32 kSpread[3] = {2.0f, 2.0f, 4.0f};
    void* vars = obj->mem;
    ObjFrame gun;
    Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a"), 0, &gun, nullptr, 0);
    Ai_Wobble(VarAt<void*>(vars, 0x38), &gun, 0);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt<void*>(vars, 0x38), 0, &gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 15.0f, 0.5f, 0x16, 0x7f, 0x28);
    }
    return 0;
}
RE_HOOK(0x0049F4A4, Turret_AimGun_B);
