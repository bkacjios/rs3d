// Object type Atst (original src/Objects/ATST.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004944CA: one-shot positional sound 0x21
void __cdecl Atst_PlaySfx_21_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004944CA, Atst_PlaySfx_21_A);

// 0x004944F2: stops the looping sound emitter
void __cdecl Atst_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xf8, 0xb4);
}
RE_HOOK(0x004944F2, Atst_StopLoopSfx);

// 0x00494667: one-shot positional sound 5
void __cdecl Atst_PlaySfx_5(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 18.0f, 0.6f, 5, 0x78, 0x32);
}
RE_HOOK(0x00494667, Atst_PlaySfx_5);

// 0x0049468F: one-shot positional sound 6
void __cdecl Atst_PlaySfx_6(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 16.0f, 0.5f, 6, 0x78, 0x32);
}
RE_HOOK(0x0049468F, Atst_PlaySfx_6);

// 0x00494D61: signed XZ angle
f32 __cdecl Atst_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x00494D61, Atst_SignedAngleXZ);

// 0x00494E06: signed pitch angle
f32 __cdecl Atst_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x00494E06, Atst_SignedAnglePitch);

// 0x004952AF: one-shot positional sound 0x21
void __cdecl Atst_PlaySfx_21_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004952AF, Atst_PlaySfx_21_B);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x00494804: asks the AI to pick a target using the actor's two sight modes (actor +0xac / +0xb0); a hit sets the
// attack state flag.
void __cdecl Atst_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt<u8*>(vars, 0x34);
    if (Ai_SelectTarget(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0xac), *(s32*)(actor + 0xb0), dt) != 0)
        VarAt<u8>(vars, 0xfa) = 1;
}
RE_HOOK(0x00494804, Atst_SelectTarget);

// 0x004952D7: hit flash timer (+0x64) and its ramp (+0x68)
void __cdecl Atst_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt<f32>(vars, 0x64), &VarAt<f32>(vars, 0x68), dt);
}
RE_HOOK(0x004952D7, Atst_UpdateTimers);

// 0x00494854: formation following; returns 1 when the group code moved the walker (AL)
u8 __cdecl Atst_UpdateFollowLeader(void* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(VarAt<void*>(vars, 0x38)) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt<f32>(vars, 0x5c), VarAt<f32>(vars, 0x58));
        if (AiGroup_UpdateFollow(VarAt<void*>(vars, 0x38)) == 1)
            followed = 1;
        memcpy(vars, saved, sizeof saved);
    }
    return followed;
}
RE_HOOK(0x00494854, Atst_UpdateFollowLeader);

// 0x004946B7: AI gun callback. which 0: locator "a", re-arms the aim, +0x6c = gun height above the body, +0x64 = 0.
// Otherwise locator "b": when the actor's difficulty value (+0xd8[difficulty]) is nonzero the walker turns toward
// the leader and wobbles. Fires weapon type 3 with the aim speed as delay. Always returns 0.
s32 __cdecl Atst_AimGun(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {0.5f, 0.5f, 0.9f};
    void* vars = obj->mem;
    ObjFrame gun;
    if (which == 0) {
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a"), 0, &gun, nullptr, 0);
        Ai_SetGunTarget(VarAt<void*>(vars, 0x38), 1.0f / 15.0f, 0);
        VarAt<f32>(vars, 0x6c) = gun.pos.y - VarAt<f32>(vars, 4);
        VarAt<u32>(vars, 0x64) = 0;
    } else {
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("b"), 0, &gun, nullptr, 0);
        f32 turn = *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xd8);
        if (turn != 0.0f) {
            Ai_TurnToLeader(VarAt<void*>(vars, 0x38), &gun, 10.0f, turn);
            Ai_Wobble(VarAt<void*>(vars, 0x38), &gun, 0);
        }
    }
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt<void*>(vars, 0x38), 3, &gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 20.0f, 0.4f, 0xd, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x004946B7, Atst_AimGun);

// 0x00494E69: starts the walking loop once (+0xf8 = running, emitter at +0xb4)
void __cdecl Atst_StartLoopSfx_49(void* vars)
{
    if (VarAt<u8>(vars, 0xf8) == 0) {
        VarAt<u8>(vars, 0xf8) = 1;
        Obj_StartLoopSfx(vars, 0xb4, 8.0f, 0.5f, 7, 0x49, 0x6e, 0x28);
    }
}
RE_HOOK(0x00494E69, Atst_StartLoopSfx_49);

// 0x0049451F: walk cycle clock for clip +0x7e (0..2; others do nothing): phase +0xac, length +0x98, wrap +0x94,
// event cursor s8 +0xfb, next event time +0xb0. Events alternate sounds 5 / 6.
void __cdecl Atst_AdvanceAnim(void* vars, f32 dt, u8 hold)
{
    const f32* times;
    const s8* actions;
    switch (VarAt<s16>(vars, 0x7e)) {
    case 0: times = reinterpret_cast<const f32*>(0x005FD278); actions = reinterpret_cast<const s8*>(0x005FD28C); break;
    case 1: times = reinterpret_cast<const f32*>(0x005FD290); actions = reinterpret_cast<const s8*>(0x005FD298); break;
    case 2: times = reinterpret_cast<const f32*>(0x005FD2A0); actions = reinterpret_cast<const s8*>(0x005FD2B0); break;
    default: return;
    }
    Obj_AdvanceAnim<s8>(vars, dt, hold, 0xac, 0x98, 0x94, 0xfb, 0xb0, times, actions, Atst_PlaySfx_5, Atst_PlaySfx_6);
}
RE_HOOK(0x0049451F, Atst_AdvanceAnim);

static const char kAtstFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";

// 0x0049536C: starts the clip requested in +0xab (1: clip 2, 2: clip 1 and cursor +0x94 cleared, 3: clip 0; other
// values do nothing but the old animation is already freed). The clip length factors +0x98 / +0x9c are rescaled with the
// model scale (+0x54), the animation is rebuilt from the clip table at +0x80 and advanced once.
void __cdecl Atst_SwitchAnim(void* vars)
{
    asys_DisableTrack(VarAt<s32>(vars, 0x90));
    asys_Free(VarAt<s32>(vars, 0x8c));
    switch (VarAt<u8>(vars, 0xab)) {
    case 1:
        VarAt<s16>(vars, 0x7e) = 2;
        VarAt<f32>(vars, 0x98) = 1.0f / (VarAt<f32>(vars, 0x98) * VarAt<f32>(vars, 0x9c));
        VarAt<f32>(vars, 0x9c) = 0.35576921701431274f / VarAt<f32>(vars, 0x54);
        break;
    case 2:
        VarAt<u32>(vars, 0x94) = 0;
        VarAt<s16>(vars, 0x7e) = 1;
        VarAt<f32>(vars, 0x98) = 1.0f / (VarAt<f32>(vars, 0x98) * VarAt<f32>(vars, 0x9c));
        VarAt<f32>(vars, 0x9c) = 1.6818181276321411f / VarAt<f32>(vars, 0x54);
        break;
    case 3:
        VarAt<s16>(vars, 0x7e) = 0;
        VarAt<f32>(vars, 0x98) = 1.0f / (VarAt<f32>(vars, 0x98) * VarAt<f32>(vars, 0x9c));
        VarAt<f32>(vars, 0x9c) = 0.5f / VarAt<f32>(vars, 0x54);
        break;
    default:
        return;
    }
    VarAt<f32>(vars, 0x98) = 1.0f / (VarAt<f32>(vars, 0x98) * VarAt<f32>(vars, 0x9c));
    VarAt<s32>(vars, 0x8c) = asys_Create(VarAt<void*>(VarAt<u8*>(vars, 0x30), 0x18),
                                         VarAt<void*>(vars, 0x80 + VarAt<s16>(vars, 0x7e) * 4));
    if (VarAt<s32>(vars, 0x8c) == 0)
        Assert_Fail("atst->AnimationObjectHandle != 0", kAtstFile, 0x2f1);
    VarAt<s32>(vars, 0x90) = asys_EnableTrack(VarAt<s32>(vars, 0x8c), 0);
    if (VarAt<s32>(vars, 0x90) == 0)
        Assert_Fail("atst->AnimationHandle != 0", kAtstFile, 0x2f3);
    asys_SetLength(VarAt<s32>(vars, 0x8c), VarAt<f32>(vars, 0x98));
    Atst_AdvanceAnim(vars, 10.0f, 1);
    VarAt<u8>(vars, 0xab) = 0;
}
RE_HOOK(0x0049536C, Atst_SwitchAnim);
