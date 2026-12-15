// Object type Atpt (original src/Objects/ATPT.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x00491FDD: one-shot positional sound 0x21
void __cdecl Atpt_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x00491FDD, Atpt_PlaySfx_21);

// 0x00492005: one-shot positional sound 0x2a
void __cdecl Atpt_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x00492005, Atpt_PlaySfx_2a);

// 0x00492155: one-shot positional sound 0x62
void __cdecl Atpt_PlaySfx_62(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 12.0f, 0.3f, 0x62, 0x78, 0x28);
}
RE_HOOK(0x00492155, Atpt_PlaySfx_62);

// 0x0049217D: one-shot positional sound 99
void __cdecl Atpt_PlaySfx_63(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 12.0f, 0.3f, 99, 0x78, 0x28);
}
RE_HOOK(0x0049217D, Atpt_PlaySfx_63);

// 0x0049280C: signed XZ angle
f32 __cdecl Atpt_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x0049280C, Atpt_SignedAngleXZ);

// 0x004928B1: signed pitch angle
f32 __cdecl Atpt_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004928B1, Atpt_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004922BB: like Atst_SelectTarget; a hit sets the 16 bit attack state (+0x6c) to 1
void __cdecl Atpt_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt<u8*>(vars, 0x34);
    if (Ai_SelectTarget(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0xac), *(s32*)(actor + 0xb0), dt) != 0)
        VarAt<u16>(vars, 0x6c) = 1;
}
RE_HOOK(0x004922BB, Atpt_SelectTarget);

// 0x00492914: hit flash timer (+0x5c) and its ramp (+0x60)
void __cdecl Atpt_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt<f32>(vars, 0x5c), &VarAt<f32>(vars, 0x60), dt);
}
RE_HOOK(0x00492914, Atpt_UpdateTimers);

// 0x0049230A: formation following (pitch +0x68, yaw +0x64); returns 1 when the group code moved the walker
u8 __cdecl Atpt_UpdateFollowLeader(void* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(VarAt<void*>(vars, 0x38)) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt<f32>(vars, 0x68), VarAt<f32>(vars, 0x64));
        if (AiGroup_UpdateFollow(VarAt<void*>(vars, 0x38)) == 1)
            followed = 1;
        memcpy(vars, saved, sizeof saved);
    }
    return followed;
}
RE_HOOK(0x0049230A, Atpt_UpdateFollowLeader);

// Parameter block of message 10 sent to a freshly fired walker shell (see ATAT.cpp).
struct PtShotInit {
    u16 field_00;
    u16 leader;
    u8  pad_04[8];
    f32 field_0c;
    f32 field_10;
};

// 0x004921A5: AI gun callback. Locator "a_b" with sub index `which`; which 0 re-arms the aim and clears +0x5c.
// Fires weapon type 4. Always returns 0.
s32 __cdecl Atpt_AimGun(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {2.0f, 2.0f, 2.0f};
    void* vars = obj->mem;
    ObjFrame gun;
    Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("a_b"), which, &gun, nullptr, 0);
    if (which == 0) {
        Ai_SetGunTarget(VarAt<void*>(vars, 0x38), 1.0f / 15.0f, 0);
        VarAt<u32>(vars, 0x5c) = 0;
    }
    if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 0, nullptr) == 1) {
        PtShotInit init;
        init.field_00 = 0;
        init.leader = AiGroup_GetLeader(VarAt<void*>(vars, 0x38));
        init.field_0c = 5.0f;
        init.field_10 = *(f32*)(VarAt<u8*>(vars, 0x34) + g_Difficulty * 4 + 0xd8);
        u16 shot = Ai_FireWeapon(VarAt<void*>(vars, 0x38), 4, &gun, kSpread, 1, 10.0f, -1.0f);
        msg_SendToList(shot, 10, &init);
        Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 20.0f, 0.4f, 0xd, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x004921A5, Atpt_AimGun);

// 0x0049202D: walk cycle clock for clip +0x84 (0..2; others do nothing): phase +0x70, length +0xa0, wrap +0x9c,
// event cursor s16 +0x78, next event time +0x74. Events alternate sounds 0x62 / 0x63.
void __cdecl Atpt_AdvanceAnim(void* vars, f32 dt, u8 hold)
{
    const f32* times;
    const s8* actions;
    switch (VarAt<s16>(vars, 0x84)) {
    case 0: times = reinterpret_cast<const f32*>(0x005FCCE0); actions = reinterpret_cast<const s8*>(0x005FCCF4); break;
    case 1: times = reinterpret_cast<const f32*>(0x005FCCF8); actions = reinterpret_cast<const s8*>(0x005FCD08); break;
    case 2: times = reinterpret_cast<const f32*>(0x005FCD10); actions = reinterpret_cast<const s8*>(0x0064C3B0); break;
    default: return;
    }
    Obj_AdvanceAnim<s16>(vars, dt, hold, 0x70, 0xa0, 0x9c, 0x78, 0x74, times, actions, Atpt_PlaySfx_62, Atpt_PlaySfx_63);
}
RE_HOOK(0x0049202D, Atpt_AdvanceAnim);

static const char kAtptFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";

// 0x004929A9: starts the clip requested in +0xb3 (1: clip 2, 2: clip 1 and cursor +0x9c cleared, 3: clip 0; other values
// do nothing but the old animation is already freed); same scheme as Atst_SwitchAnim with the clip table at +0x88.
void __cdecl Atpt_SwitchAnim(void* vars)
{
    asys_DisableTrack(VarAt<s32>(vars, 0x98));
    asys_Free(VarAt<s32>(vars, 0x94));
    switch (VarAt<u8>(vars, 0xb3)) {
    case 1:
        VarAt<s16>(vars, 0x84) = 2;
        VarAt<f32>(vars, 0xa0) = 1.0f / (VarAt<f32>(vars, 0xa0) * VarAt<f32>(vars, 0xa4));
        VarAt<f32>(vars, 0xa4) = 0.14399999380111694f / VarAt<f32>(vars, 0x54);
        break;
    case 2:
        VarAt<u32>(vars, 0x9c) = 0;
        VarAt<s16>(vars, 0x84) = 1;
        VarAt<f32>(vars, 0xa0) = 1.0f / (VarAt<f32>(vars, 0xa0) * VarAt<f32>(vars, 0xa4));
        VarAt<f32>(vars, 0xa4) = 0.07499999552965164f / VarAt<f32>(vars, 0x54);
        break;
    case 3:
        VarAt<s16>(vars, 0x84) = 0;
        VarAt<f32>(vars, 0xa0) = 1.0f / (VarAt<f32>(vars, 0xa0) * VarAt<f32>(vars, 0xa4));
        VarAt<f32>(vars, 0xa4) = 0.05999999865889549f / VarAt<f32>(vars, 0x54);
        break;
    default:
        return;
    }
    VarAt<f32>(vars, 0xa0) = 1.0f / (VarAt<f32>(vars, 0xa0) * VarAt<f32>(vars, 0xa4));
    VarAt<s32>(vars, 0x94) = asys_Create(VarAt<void*>(VarAt<u8*>(vars, 0x30), 0x18),
                                         VarAt<void*>(vars, 0x88 + VarAt<s16>(vars, 0x84) * 4));
    if (VarAt<s32>(vars, 0x94) == 0)
        Assert_Fail("atpt->AnimationObjectHandle != 0", kAtptFile, 0x278);
    VarAt<s32>(vars, 0x98) = asys_EnableTrack(VarAt<s32>(vars, 0x94), 0);
    if (VarAt<s32>(vars, 0x98) == 0)
        Assert_Fail("atpt->AnimationHandle != 0", kAtptFile, 0x27a);
    asys_SetLength(VarAt<s32>(vars, 0x94), VarAt<f32>(vars, 0xa0));
    Atpt_AdvanceAnim(vars, 10.0f, 1);
    VarAt<u8>(vars, 0xb3) = 0;
}
RE_HOOK(0x004929A9, Atpt_SwitchAnim);

// 0x004906C0: level reset hook, clears the type's static state word
#define g_AtptLevelState RE_GLOBAL(0x0064C3AC, u32)
void __cdecl Atpt_ResetLevel() { g_AtptLevelState = 0; }
RE_HOOK(0x004906C0, Atpt_ResetLevel);
