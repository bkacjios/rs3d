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


// 0x004A955E: AI gun callback of the Imperial shuttle kind 0 (also used by kind 1/2's first guns): fires only while the
// opening animation value (+0x60) is >= 90. The barrel locator alternates by +0x5c: "a_c"/"b_d" pairs, `which` 0 aims
// (re-arms the AI target), 1 flips the barrel.
s32 __cdecl Shuttle_AimGun_A(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {0.4f, 0.4f, 0.8f};
    void* vars = obj->mem;
    if (VarAt<f32>(vars, 0x60) >= 90.0f) {
        ObjFrame gun;
        const char* name;
        if (VarAt<s16>(vars, 0x5c) == 0)
            name = "a_c";
        else
            name = "b_d";
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>(name), which == 0 ? 0 : 1, &gun, nullptr, 0);
        if (which == 0)
            Ai_SetGunTarget(VarAt<void*>(vars, 0x38), 1.0f / 6.0f, 0);
        else
            VarAt<u16>(vars, 0x5c) ^= 1;
        f32 rate = *(f32*)(VarAt<u8*>(vars, 0x34) + 0xe0 + g_Difficulty * 4);
        if (rate != 0.0f)
            Ai_TurnToLeader(VarAt<void*>(vars, 0x38), &gun, 10.0f, rate);
        f32 delay;
        if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 0, &delay) == 1) {
            Ai_FireWeapon(VarAt<void*>(vars, 0x38), 2, &gun, kSpread, 1, 10.0f, delay);
            Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 18.0f, 0.3f, 0x48, 0x6e, 0x28);
        }
    }
    return 0;
}
RE_HOOK(0x004A955E, Shuttle_AimGun_A);

// 0x004A971F: second kind of shuttle gun callback: needs the opening value >= 70, locators "a_b" / "c_d" by +0x5c; the turn rate
// comes from actor +0xe0 for kind 1 and +0x100 otherwise.
s32 __cdecl Shuttle_AimGun_B(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {1.0f, 1.0f, 1.0f};
    void* vars = obj->mem;
    if (VarAt<f32>(vars, 0x60) >= 70.0f) {
        ObjFrame gun;
        const char* name = VarAt<s16>(vars, 0x5c) == 0 ? "a_b" : "c_d";
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>(name), which == 0 ? 0 : 1, &gun, nullptr, 0);
        if (which == 0)
            Ai_SetGunTarget(VarAt<void*>(vars, 0x38), 1.0f / 6.0f, 0);
        else
            VarAt<u16>(vars, 0x5c) ^= 1;
        f32 rate;
        if (VarAt<u8>(vars, 0xc5) == 1)
            rate = *(f32*)(VarAt<u8*>(vars, 0x34) + 0xe0 + g_Difficulty * 4);
        else
            rate = *(f32*)(VarAt<u8*>(vars, 0x34) + 0x100 + g_Difficulty * 4);
        if (rate != 0.0f)
            Ai_TurnToLeader(VarAt<void*>(vars, 0x38), &gun, 10.0f, rate);
        f32 delay;
        if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 0, &delay) == 1) {
            Ai_FireWeapon(VarAt<void*>(vars, 0x38), 2, &gun, kSpread, 1, 10.0f, delay);
            Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 18.0f, 0.3f, 0x48, 0x6e, 0x28);
        }
    }
    return 0;
}
RE_HOOK(0x004A971F, Shuttle_AimGun_B);

// 0x004A990E: heavy gun of the kind 2 shuttle ("scnd" locator, sub index +0x5c which flips every call). Fires a shell
// (weapon 0xb) and tells it who leads the group.
s32 __cdecl Shuttle_AimGun_C(GameObj* obj)
{
    static const f32 kSpread[3] = {1.0f, 1.0f, 1.0f};
    void* vars = obj->mem;
    if (VarAt<f32>(vars, 0x60) >= 70.0f) {
        ObjFrame gun;
        Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("scnd"), VarAt<s16>(vars, 0x5c), &gun, nullptr, 0);
        VarAt<u16>(vars, 0x5c) ^= 1;
        f32 rate = *(f32*)(VarAt<u8*>(vars, 0x34) + 0x100 + g_Difficulty * 4);
        if (rate != 0.0f)
            Ai_TurnToLeader(VarAt<void*>(vars, 0x38), &gun, 5.0f, rate);
        f32 delay;
        if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 1, &delay) == 1) {
            u16 shell = Ai_FireWeapon(VarAt<void*>(vars, 0x38), 0xb, &gun, kSpread, 0, 5.0f, delay);
            ShellInit init;
            init.type = 0;
            init.p8 = 0.0f;
            init.life = 0.0f;
            init.pC = 0.0f;
            init.minusOne = -1.0f;
            init.mode = 1;
            init.leader = AiGroup_GetLeader(VarAt<void*>(vars, 0x38));
            msg_SendToList(shell, 10, &init);
            Obj_PlaySfx3D(reinterpret_cast<HalVec3*>(vars), 18.0f, 0.3f, 0x30, 0x78, 0x50);
        }
    }
    return 0;
}
RE_HOOK(0x004A990E, Shuttle_AimGun_C);

// 0x004A9295: AI reset by kind (+0xc5): 0 uses gun A, 1 gun B, 2 gun B plus the heavy gun C on slot 1.
void __cdecl Shuttle_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt<u16>(vars, 0x5e) = 0;
    VarAt<u16>(vars, 0x5c) = 0;
    u8* a = VarAt<u8*>(vars, 0x34);
    Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(a + 0x6c), a);
    Ai_SetMode(VarAt<AiRec*>(vars, 0x38), *(s16*)(VarAt<u8*>(vars, 0x34) + 0xbc));
    u8 kind = VarAt<u8>(vars, 0xc5);
    void* ai = VarAt<void*>(vars, 0x38);
    if (kind == 0 || kind == 1) {
        Ai_InitWander(ai, *(f32*)(a + g_Difficulty * 4 + 0xc8), *(f32*)(a + g_Difficulty * 4 + 0xcc),
                      *(f32*)(a + g_Difficulty * 4 + 0xc8), *(f32*)(a + g_Difficulty * 4 + 0xcc));
        Ai_SetupGun(ai, *(s32*)(a + 0xd0), *(s32*)(a + 0xd4), *(s32*)(a + 0xd8), *(s32*)(a + 0xdc),
                    reinterpret_cast<void*>(kind == 0 ? Shuttle_AimGun_A : Shuttle_AimGun_B), 0, 10.0f, 15.0f, 0);
    } else if (kind == 2) {
        Ai_InitWander(ai, *(f32*)(a + g_Difficulty * 4 + 0xcc), *(f32*)(a + g_Difficulty * 4 + 0xd0),
                      *(f32*)(a + g_Difficulty * 4 + 0xcc), *(f32*)(a + g_Difficulty * 4 + 0xd0));
        Ai_SetupGun(ai, *(s32*)(a + 0xd4), *(s32*)(a + 0xd8), *(s32*)(a + 0xdc), *(s32*)(a + 0xe0),
                    reinterpret_cast<void*>(Shuttle_AimGun_B), 0, 10.0f, 15.0f, 0);
        Ai_SetupGun(ai, *(s32*)(a + 0xf0), *(s32*)(a + 0xf4), *(s32*)(a + 0xf8), *(s32*)(a + 0xfc),
                    reinterpret_cast<void*>(Shuttle_AimGun_C), 1, 5.0f, 50.0f, 0);
    }
}
RE_HOOK(0x004A9295, Shuttle_OnAiReset);

// 0x004A9C27: eased opening timer: +0x68 is the rate (positive opens, negative closes), +0x64 the phase 0..1 and
// +0x60 the opening angle = (1 - (cos(pi * phase) + 1) / 2) * 110 degrees. The rate clears when a limit is reached.
void __cdecl Shuttle_UpdateTimers(void* vars, f32 dt)
{
    f32& rate = VarAt<f32>(vars, 0x68);
    f32& phase = VarAt<f32>(vars, 0x64);
    if (rate <= 0.0f) {
        if (rate < 0.0f) {
            phase = rate * dt + phase;
            if (phase < 0.0f) {
                phase = 0.0f;
                rate = 0.0f;
            }
            VarAt<f32>(vars, 0x60) = static_cast<f32>((1.0 - (crt_cos(phase * 3.1415927410125732) + 1.0) / 2.0) * 110.0);
        }
    } else {
        phase = rate * dt + phase;
        if (1.0f < phase) {
            phase = 1.0f;
            rate = 0.0f;
        }
        VarAt<f32>(vars, 0x60) = static_cast<f32>((1.0 - (crt_cos(phase * 3.1415927410125732) + 1.0) / 2.0) * 110.0);
    }
}
RE_HOOK(0x004A9C27, Shuttle_UpdateTimers);

// 0x004AA13E: state 2 (falling wreck): moves by the velocity, ends (state 3) near a target or on the ground, gains 2.2/s
// downward speed and tumbles about the axis +0x70 at +0x7c.
void __cdecl Shuttle_UpdateDying(void* vars, f32 dt)
{
    if (VarAt<s16>(vars, 0x5e) != 2)
        return;
    VarAt<f32>(vars, 0) = VarAt<f32>(vars, 0x24) * dt + VarAt<f32>(vars, 0);
    VarAt<f32>(vars, 4) = VarAt<f32>(vars, 0x28) * dt + VarAt<f32>(vars, 4);
    VarAt<f32>(vars, 8) = VarAt<f32>(vars, 0x2c) * dt + VarAt<f32>(vars, 8);
    if (Ai_FindTargetNear(VarAt<void*>(vars, 0x38), dt, 100) == 1)
        VarAt<u16>(vars, 0x5e) = 3;
    VarAt<f32>(vars, 0x28) = 2.2f * dt + VarAt<f32>(vars, 0x28);
    f32 ground = World_GetHeight(VarAt<f32>(vars, 0), VarAt<f32>(vars, 8), g_HeightCache, nullptr);
    if (ground < VarAt<f32>(vars, 4)) {
        VarAt<f32>(vars, 4) = ground;
        VarAt<u16>(vars, 0x5e) = 3;
    }
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x70), -VarAt<f32>(vars, 0x7c));
    HalVec3 out;
    hal_QuatRotateVector(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0xc), &out);
    VarAt<f32>(vars, 0xc) = out.x;
    VarAt<f32>(vars, 0x10) = out.y;
    VarAt<f32>(vars, 0x14) = out.z;
    hal_QuatRotateVector(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x18), &out);
    VarAt<f32>(vars, 0x18) = out.x;
    VarAt<f32>(vars, 0x1c) = out.y;
    VarAt<f32>(vars, 0x20) = out.z;
}
RE_HOOK(0x004AA13E, Shuttle_UpdateDying);

// 0x004A9D3F: effects when the shuttle is hit (arg4 == 0xc: only the tumble): the kill (state 0) starts the tumble state
// +0x5e = 4, with an explosion, a ring shockwave (smaller when +0xc5 is set), smoke and 5..9 debris pieces; mode 1 (damaged)
// sets +0x5e = 2 and starts a smoke / fire trail. Both then pick a random tumble axis (+0x70) and rate (+0x7c).
void __cdecl Shuttle_SpawnEffects(void* vars, s32 arg2, s32 arg3, s32 arg4)
{
    (void)arg2;
    (void)arg3;
    s32 mode = 0;
    if (arg4 == 0xc)
        mode = 2;
    if (mode == 0) {
        f32 size = VarAt<f32>(vars, 0x4c);
        Explosion_Spawn(static_cast<HalVec3*>(vars), size * 4.0f);
        VarAt<u16>(vars, 0x5e) = 4;
        u8 frame[0x30];
        hal_MemCopy(frame, vars, 0x30);
        f32 velScale = VarAt<u8>(vars, 0xc5) == 0 ? 1.0f : 0.6f;
        *(f32*)(frame + 0x24) = size * velScale;
        *(f32*)(frame + 0x28) = size * velScale;
        *(f32*)(frame + 0x2c) = size * velScale;
        Sfx_SpawnShockwave(2, frame, nullptr, size * 0.8f, size * 1.2f, 0.5f);
        Sfx_SpawnSmokeEmitter(static_cast<HalVec3*>(vars), 0xffff, 1.0f, 0.7f, 1.2f, 0.5f);
        s32 count = crt_rand() % 5 + 5;
        for (s32 i = 0; i < count; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, VarAt<f32>(vars, 0x4c) / 2.0f, 0x87, 0, 0);
            p.x = p.x + VarAt<f32>(vars, 0);
            p.y = p.y + VarAt<f32>(vars, 4);
            p.z = p.z + VarAt<f32>(vars, 8);
            Sfx_RandomRange(&v.x, 3.0f, 4.0f);
            f32 scale = static_cast<f32>(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896);
            f32 life = static_cast<f32>(crt_fabs(Obj_RandSigned(128.0f)) + 1.0);
            f32 spin = static_cast<f32>(crt_fabs(Obj_RandSigned(32.0f) * 5.0f) + 40.0);
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
    } else if (mode == 1) {
        VarAt<u16>(vars, 0x5e) = 2;
        Obj_SpawnCrippleTrail(vars);
    } else {
        VarAt<u16>(vars, 0x5e) = 2;
    }
    Obj_RandomTumble(vars, 0x70, 0x7c, 16.0f, 4.0);
}
RE_HOOK(0x004A9D3F, Shuttle_SpawnEffects);
