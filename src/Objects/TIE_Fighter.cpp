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

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004AFCA0: engine loop (+0x86 = running, +0x84 = 0x2000, emitter at +0x40)
void __cdecl Tie_StartLoopSfx_7(void* vars)
{
    VarAt<u8>(vars, 0x86) = 1;
    VarAt<u16>(vars, 0x84) = 0x2000;
    Obj_StartLoopSfx(vars, 0x40, 21.0f, 0.6f, 0xf, 7, 0x7f, 0x28);
}
RE_HOOK(0x004AFCA0, Tie_StartLoopSfx_7);

// 0x004AFCE4: same state, other sound (0x51)
void __cdecl Tie_StartLoopSfx_51(void* vars)
{
    VarAt<u8>(vars, 0x86) = 1;
    VarAt<u16>(vars, 0x84) = 0x2000;
    Obj_StartLoopSfx(vars, 0x40, 12.0f, 0.6f, 0xf, 0x51, 0x7f, 0x3c);
}
RE_HOOK(0x004AFCE4, Tie_StartLoopSfx_51);

// Vars (round 5): +0x84 u16 engine loop volume / death spin, +0x86 loop running, +0x87 state (2 falling, 3/4 down),
// +0x8a u16 variant, +0xa8 timer, +0xba / +0xbb bomb flags.
#define g_TieTargetWord RE_GLOBAL(0x0070406C, u32)   // a game-wide dword copied into the shot message
static const f32 kTieSpread[3] = {1.0f, 1.0f, 1.0f};

// Message 10 of the Tie's laser bolts: +2 = the target the shooter has, +0xc / +0x10 are raw dwords.
struct TieShotMsg {
    u16 type;
    u16 target;
    u8 pad[8];
    u32 word;       // +0x0c copy of g_TieTargetWord
    u32 damage;     // +0x10 actor field +0xe0 (by difficulty), raw
    u8 pad2[0x10];
};

// 0x004AFE18: AI reset
void __cdecl Tie_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    u8* a = VarAt<u8*>(vars, 0x34);
    VarAt<u8>(vars, 0x87) = 0;
    VarAt<u8>(vars, 0xba) = 0;
    VarAt<u16>(vars, 0x88) = 0;
    Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(a + 0x6c), a);
    Ai_InitWander(VarAt<void*>(vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0xc0), *(f32*)(a + g_Difficulty * 4 + 0xc4),
                  *(f32*)(a + g_Difficulty * 4 + 0xc8), *(f32*)(a + g_Difficulty * 4 + 0xcc));
    Ai_SetMode(VarAt<AiRec*>(vars, 0x38), *(s16*)(a + 0xb4));
    extern s32 __cdecl Tie_AimGun(GameObj * obj, s32 which);
    Ai_SetupGun(VarAt<void*>(vars, 0x38), *(s32*)(a + 0xd0), *(s32*)(a + 0xd4), *(s32*)(a + 0xd8), *(s32*)(a + 0xdc),
                reinterpret_cast<void*>(Tie_AimGun), 0, 10.0f, 15.0f, 0);
}
RE_HOOK(0x004AFE18, Tie_OnAiReset);

static void Tie_SendShotMsg(void* vars, u16 shot, TieShotMsg* msg)
{
    (void)vars;
    msg_SendToList(shot, 10, msg);
}

// 0x004AFF2D: AI gun callback by variant (+0x8a): 0/2/3 one gun "a_b" (two locators by `which`, the first also re-arms the AI
// target), 1 both barrels of a pair ("a_b" or "c_d"), 4 the heavy gun (weapon 0, no message).
s32 __cdecl Tie_AimGun(GameObj* obj, s32 which)
{
    void* vars = obj->mem;
    void* ai = VarAt<void*>(vars, 0x38);
    ModelInst* inst = VarAt<ModelInst*>(vars, 0x30);
    TieShotMsg msg;
    memset(&msg, 0, sizeof msg);
    msg.type = 0;
    msg.target = Ai_GetTargetId(ai);
    msg.word = g_TieTargetWord;
    ObjFrame f1, f2;
    HalMatrix m;
    switch (VarAt<s16>(vars, 0x8a)) {
    case 0:
    case 2:
    case 3:
        if (which == 0) {
            Ai_SetGunTarget(ai, 1.0f / 30.0f, 0);
            Model_GetLocator(inst, const_cast<char*>("a_b"), 0, &f1, nullptr, 0);
        } else {
            Model_GetLocator(inst, const_cast<char*>("a_b"), 1, &f1, nullptr, 0);
        }
        msg.damage = *(u32*)(VarAt<u8*>(vars, 0x34) + 0xe0 + g_Difficulty * 4);
        if (AiMove_GunAimSpeed(ai, &f1, 0, nullptr) == 1) {
            Tie_SendShotMsg(vars, Ai_FireWeapon(ai, 4, &f1, kTieSpread, 1, 10.0f, -1.0f), &msg);
            Tie_PlaySfx_b(static_cast<HalVec3*>(vars));
        }
        break;
    case 1:
        if (which == 0) {
            Ai_SetGunTarget(ai, 1.0f / 6.0f, 0);
            Model_GetLocator(inst, const_cast<char*>("a_b"), 0, &f1, &m, 0);
            Model_GetLocator(inst, const_cast<char*>("a_b"), 1, &f2, &m, 1);
        } else {
            Model_GetLocator(inst, const_cast<char*>("c_d"), 0, &f1, &m, 0);
            Model_GetLocator(inst, const_cast<char*>("c_d"), 1, &f2, &m, 1);
        }
        msg.damage = *(u32*)(VarAt<u8*>(vars, 0x34) + 0xe0 + g_Difficulty * 4);
        if (AiMove_GunAimSpeed(ai, &f1, 0, nullptr) == 1) {
            Tie_SendShotMsg(vars, Ai_FireWeapon(ai, 4, &f1, kTieSpread, 1, 10.0f, -1.0f), &msg);
            Tie_SendShotMsg(vars, Ai_FireWeapon(ai, 4, &f2, kTieSpread, 1, 10.0f, -1.0f), &msg);
            Tie_PlaySfx_b(static_cast<HalVec3*>(vars));
        }
        break;
    case 4:
        if (which == 0) {
            Ai_SetGunTarget(ai, 1.0f / 15.0f, 0);
            Model_GetLocator(inst, const_cast<char*>("a_b"), 0, &f1, nullptr, 0);
        } else {
            Model_GetLocator(inst, const_cast<char*>("a_b"), 1, &f1, nullptr, 0);
        }
        if (AiMove_GunAimSpeed(ai, &f1, 0, nullptr) == 1) {
            Ai_FireWeapon(ai, 0, &f1, kTieSpread, 1, 10.0f, -1.0f);
            Tie_PlaySfx_31(static_cast<HalVec3*>(vars));
        }
        break;
    }
    return 0;
}
RE_HOOK(0x004AFF2D, Tie_AimGun);

// 0x004B036C: state 2 (shot down): falls with the velocity, ends (3, or 4 over a surface other than type 0) near a
// target / on the ground, tumbles about the axis +0x98 at +0xa4; the loop volume word (+0x84) grows with time.
void __cdecl Tie_UpdateDying(void* vars, f32 dt)
{
    if (VarAt<u8>(vars, 0x87) != 2)
        return;
    VarAt<f32>(vars, 0) = VarAt<f32>(vars, 0x24) * dt + VarAt<f32>(vars, 0);
    VarAt<f32>(vars, 4) = VarAt<f32>(vars, 0x28) * dt + VarAt<f32>(vars, 4);
    VarAt<f32>(vars, 8) = VarAt<f32>(vars, 0x2c) * dt + VarAt<f32>(vars, 8);
    if (Ai_FindTargetNear(VarAt<void*>(vars, 0x38), dt, 100) == 1)
        VarAt<u8>(vars, 0x87) = 3;
    VarAt<f32>(vars, 0x28) = 2.2f * dt + VarAt<f32>(vars, 0x28);
    f32 ground = World_GetHeight(VarAt<f32>(vars, 0), VarAt<f32>(vars, 8), g_HeightCache, nullptr);
    if (ground < VarAt<f32>(vars, 4)) {
        VarAt<f32>(vars, 4) = ground;
        VarAt<u8>(vars, 0x87) =
            static_cast<u8>((World_GetSurfaceType(VarAt<f32>(vars, 0), VarAt<f32>(vars, 8), g_HeightCache) != 0) + 3);
    }
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x98), -VarAt<f32>(vars, 0xa4));
    HalVec3 out;
    hal_QuatRotateVector(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0xc), &out);
    VarAt<f32>(vars, 0xc) = out.x;
    VarAt<f32>(vars, 0x10) = out.y;
    VarAt<f32>(vars, 0x14) = out.z;
    hal_QuatRotateVector(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x18), &out);
    VarAt<f32>(vars, 0x18) = out.x;
    VarAt<f32>(vars, 0x1c) = out.y;
    VarAt<f32>(vars, 0x20) = out.z;
    VarAt<s16>(vars, 0x84) = static_cast<s16>(VarAt<s16>(vars, 0x84) + static_cast<s16>(static_cast<s32>(dt * 2497.56103515625f)));
    if (VarAt<u16>(vars, 0x84) > 0x3fff)
        VarAt<u16>(vars, 0x84) = 0x3fff;
}
RE_HOOK(0x004B036C, Tie_UpdateDying);

// 0x004B0520: gun update; plus the bomb run: while +0xba is set a bomb (weapon 9) drops every +0xac seconds from locator
// "c" as long as the actor's bomb count (+0xe4 by difficulty) lasts (and +0xb8 bombs per run); bombs carry the actor's
// damage scale (+0xb0) and a message (type 6, value +0xb4).
void __cdecl Tie_UpdateGuns(void* vars, f32 dt)
{
    void* ai = VarAt<void*>(vars, 0x38);
    if (Ai_TargetInPlayerRange(ai) == 1)
        Ai_UpdateGun(ai, dt, 0, 0);
    if (VarAt<u8>(vars, 0xba) == 0)
        return;
    VarAt<f32>(vars, 0xa8) = VarAt<f32>(vars, 0xa8) - dt;
    if (!(VarAt<f32>(vars, 0xa8) <= 0.0f))
        return;
    s32* bombs = reinterpret_cast<s32*>(VarAt<u8*>(vars, 0x34) + 0xe4 + g_Difficulty * 4);
    if (*bombs < 1) {
        VarAt<u8>(vars, 0xba) = 0;
        return;
    }
    *bombs = *bombs - 1;
    VarAt<f32>(vars, 0xa8) = VarAt<f32>(vars, 0xac);
    ObjBody bomb;
    Model_GetLocator(VarAt<ModelInst*>(vars, 0x30), const_cast<char*>("c"), 0, &bomb.frame, nullptr, 0);
    if (VarAt<u8>(vars, 0xbb) == 1) {
        bomb.vel.x = 0.0f;
        bomb.vel.y = 4.0f;
        bomb.vel.z = 0.0f;
    } else {
        bomb.vel.x = VarAt<f32>(vars, 0x24);
        bomb.vel.y = VarAt<f32>(vars, 0x28) + 4.0f;
        bomb.vel.z = VarAt<f32>(vars, 0x2c);
    }
    f32 savedScale = Ai_GetDamageScale(ai);
    Ai_SetDamageScale(ai, *(u32*)&VarAt<f32>(vars, 0xb0));
    u16 shot = Ai_FireWeapon(ai, 9, &bomb.frame, nullptr, 0, 0.0f, -1.0f);
    Ai_SetDamageScale(ai, *(u32*)&savedScale);
    u8 msg[0x20];
    memset(msg, 0, sizeof msg);
    *(u16*)msg = 6;
    *(u32*)(msg + 0x18) = VarAt<u32>(vars, 0xb4);
    msg_SendToList(shot, 10, msg);
    Tie_PlaySfx_30(static_cast<HalVec3*>(vars));
    VarAt<s16>(vars, 0xb8) = VarAt<s16>(vars, 0xb8) - 1;
    if (VarAt<s16>(vars, 0xb8) < 1)
        VarAt<u8>(vars, 0xba) = 0;
}
RE_HOOK(0x004B0520, Tie_UpdateGuns);

RE_FUNC(0x004D9D30, ObjFrame*, __cdecl, Player_GetFrame, (s32 player));
void __cdecl Train_PlaySfx_0(void* vars);   // 0x004B0BB9 (lives in Train.cpp, called from Tie code)

// 0x004B0747: effects when a Tie is hit. Mode 0 (killed at close range by the player: arg4 == 0, shooter id3 is the player,
// closer than 3 and nearly head-on to shooter id2's forward vector): explosion, flash, state 5 (vanish), 3..4 debris
// pieces half the time. Mode 1 (damaged): falling state 2 (+0xbc = 1) with a smoke / fire trail; arg4 == 0xc: falling only.
// Then random tumble axis (+0x98) / rate (+0xa4), and a sound unless the variant (+0x8a) is 4.
void __cdecl Tie_SpawnEffects(void* vars, u16 id2, u16 id3, s32 arg4)
{
    s32 mode = 1;
    if (arg4 == 0 && id3 == Player_GetObjId(0)) {
        ObjFrame* pf = Player_GetFrame(0);
        HalVec3 d = {pf->pos.x - VarAt<f32>(vars, 0), pf->pos.y - VarAt<f32>(vars, 4), pf->pos.z - VarAt<f32>(vars, 8)};
        if (hal_VecLength(&d) < 3.0f) {
            ObjFrame* shooter = Obj_GetFrame(id2);
            if (hal_VecDot(&shooter->fwd, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0xc)) < -0.9396926f)
                mode = 0;
        }
    }
    if (arg4 == 0xc)
        mode = 2;
    if (mode == 0) {
        Explosion_Spawn(static_cast<HalVec3*>(vars), VarAt<f32>(vars, 0x8c) * 4.0f);
        HalVec3 dir;
        Sfx_RandomDirFromCamera(nullptr, &dir, 0.0f, 0, 5, 1);
        Sfx_SpawnExplosionFlash(1, static_cast<HalVec3*>(vars), &dir, nullptr, 0.1f, 0.7f, 0.15f, 1.0f);
        VarAt<u8>(vars, 0x87) = 5;
        if ((crt_rand() & 1) != 0) {
            s32 count = (crt_rand() & 1) + 3;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, VarAt<f32>(vars, 0x8c) / 2.0f, 0x87, 0, 0);
                p.x = p.x + VarAt<f32>(vars, 0);
                p.y = p.y + VarAt<f32>(vars, 4);
                p.z = p.z + VarAt<f32>(vars, 8);
                Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                f32 scale = static_cast<f32>(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896);
                f32 life = static_cast<f32>(crt_fabs(Obj_RandSigned(106.66666412353516f)) + 0.8999999761581421);
                f32 spin = static_cast<f32>(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 16.0);
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
        }
    } else if (mode == 1) {
        VarAt<u8>(vars, 0x87) = 2;
        VarAt<u8>(vars, 0xbc) = 1;
        Obj_SpawnCrippleTrail(vars);
    } else {
        VarAt<u8>(vars, 0x87) = 2;
        VarAt<u8>(vars, 0xbc) = 1;
    }
    Obj_RandomTumble(vars, 0x98, 0xa4, 6.400000095367432f, 8.0);
    if (VarAt<s16>(vars, 0x8a) != 4)
        Train_PlaySfx_0(vars);
}
RE_HOOK(0x004B0747, Tie_SpawnEffects);
