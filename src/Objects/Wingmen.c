// Object type Wingman (original src/Objects/Wingmen.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x004B6DE6: one-shot positional sound 0x1b
__attribute__((noinline)) void __cdecl Wingman_PlaySfx_1b(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.4f, 0x1b, 0x7E, 0x5A);
}
RE_HOOK(0x004B6DE6, Wingman_PlaySfx_1b);

// 0x004B6E0E: one-shot positional sound 0x3e
__attribute__((noinline)) void __cdecl Wingman_PlaySfx_3e(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.4f, 0x3e, 0x7E, 0x5A);
}
RE_HOOK(0x004B6E0E, Wingman_PlaySfx_3e);

// 0x004B88D8: one-shot positional sound 0xc
void __cdecl Wingman_PlaySfx_c(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.2f, 0xc, 0x73, 0x28);
}
RE_HOOK(0x004B88D8, Wingman_PlaySfx_c);

// 0x004B8900: one-shot positional sound 0x22
void __cdecl Wingman_PlaySfx_22(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x22, 0x7E, 0x32);
}
RE_HOOK(0x004B8900, Wingman_PlaySfx_22);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004B8B10: stops the engine loop (+0xf0 = running, emitter at +0xa0) unless the wingman is flagged (+0x5d), and only
// when the emitter is still looping
__attribute__((noinline)) void __cdecl Wingman_StopLoopSfx(void* vars)
{
    if (VarAt(u8, vars, 0x5d) == 0 && VarAt(u8, vars, 0xf0) != 0 &&
        snd3d_IsEmitterLooping(((u8*)(vars)) + 0xa0) != 0) {
        VarAt(u8, vars, 0xf0) = 0;
        sndRemoveEmitter(((u8*)(vars)) + 0xa0);
    }
}
RE_HOOK(0x004B8B10, Wingman_StopLoopSfx);

// 0x004B781D: constant 1 (callback slot that always agrees)
s32 __cdecl Wingman_ReturnTrue() { return 1; }
RE_HOOK(0x004B781D, Wingman_ReturnTrue);

// ---- round 5 ------------------------------------------------------------------------------------------------------
// Vars: +0x53 weapon kind, +0x5c state (0 flying, 2 falling, 3 down, 4 gone), +0x5d wingman type (0..7 selects the gun
// callback), +0x5e barrel cursor, +0xf0 loop sound running.

static const f32 kWingGunRange = 16.0f;   // table at 0x006002E8, 16.0 for all eight types
static const f32 kWingSpread[8][3] = {{2, 2, 4}, {1, 1, 2}, {2, 2, 4}, {2, 2, 4}, {2, 2, 4}, {2, 2, 4}, {2, 2, 4}, {2, 2, 4}};

// 0x004B6FFB: fires the wingman's weapon from `frame` after turning toward the leader (actor +0xe0). Returns 1 when the
// aim allowed a shot. Weapon kind (arg4): 2 / 5 missiles (types 10 / 0xd), 3 a missile that is told its leader, 4 type 8
// (no ammo), others lasers (type 12 for kind 1, else 0). Each kind plays its own sound.
u8 __cdecl Wingman_PlaySfx_46_47(void* vars, ObjFrame* frame, s32 arg3, s32 kind)
{
    (void)arg3;
    u8 fired = 0;
    void* ai = VarAt(void*, vars, 0x38);
    f32 rate = *(f32*)(VarAt(u8*, vars, 0x34) + 0xe0 + g_Difficulty * 4);
    if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
        Ai_TurnToLeader(ai, frame, kWingGunRange, rate);
    f32 delay;
    if (AiMove_GunAimSpeed(ai, frame, 0, &delay) == 1) {
        fired = 1;
        HalVec3* pos = ((HalVec3*)(vars));
        switch (kind) {
        case 2:
            Ai_FireWeapon(ai, 10, frame, NULL, 0, 6.0f, delay);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x46, 0x78, 0);
            break;
        case 3: {
            ShellInit init;
            init.type = 0;
            init.leader = AiGroup_GetLeader(ai);
            init.life = 0.0f;
            init.p8 = 10.0f;
            init.pC = 6.0f;
            init.minusOne = -1.0f;
            init.mode = 0;
            u16 shot = Ai_FireWeapon(ai, 10, frame, NULL, 1, 6.0f, 0.0f);
            if (shot != 0xffff)
                msg_SendToList(shot, 10, &init);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x46, 0x78, 0);
            break;
        }
        case 4:
            Ai_FireWeapon(ai, 8, frame, NULL, 0, 0.0f, 0.0f);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x47, 0x78, 0);
            break;
        case 5:
            Ai_FireWeapon(ai, 0xd, frame, NULL, 1, 6.0f, delay);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x46, 0x78, 0);
            break;
        default:
            Ai_FireWeapon(ai, kind != 1 ? 0 : 12, frame, kWingSpread[VarAt(u8, vars, 0x5d)], 1, kWingGunRange, delay);
            break;
        }
    }
    return fired;
}
RE_HOOK(0x004B6FFB, Wingman_PlaySfx_46_47);

// Locator + fire shared by the callbacks; `sfx` plays when it fired.
static u8 Wingman_FireFrom(void* vars, const char* locator, s32 sub)
{
    ObjFrame frame;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)(locator)), sub, &frame, NULL, 0);
    return Wingman_PlaySfx_46_47(vars, &frame, 0, VarAt(u8, vars, 0x53));
}
static void Wingman_ShotSfx(void* vars, u16 id, u8 maxVol, u8 minVol)
{
    Obj_PlaySfx3D(((HalVec3*)(vars)), 20.0f, 0.2f, id, maxVol, minVol);
}

// 0x004B6E36: gun callback A (types 0): barrels "a","a","b","b" (subs 0,1,0,1) in turn, or "scnd" alternating for kinds 2/3.
s32 __cdecl Wingman_GunCallback_A(GameObj* obj)
{
    void* vars = obj->mem;
    const char* name = NULL;
    s32 sub = 0;
    u8 kind = VarAt(u8, vars, 0x53);
    if (kind < 2 || (kind > 3 && kind != 5)) {
        switch (VarAt(u8, vars, 0x5e)) {
        case 0: name = "a"; sub = 0; break;
        case 1: name = "a"; sub = 1; break;
        case 2: name = "b"; sub = 0; break;
        case 3: name = "b"; sub = 1; break;
        }
        VarAt(u8, vars, 0x5e) = (VarAt(u8, vars, 0x5e) + 1) & 3;
        if (Wingman_FireFrom(vars, name, sub) == 1) {
            if (VarAt(u8, vars, 0x53) == 1)
                Wingman_ShotSfx(vars, 0x34, 0x78, 0x3c);
            else
                Wingman_ShotSfx(vars, 2, 0x5a, 0x28);
        }
    } else {
        VarAt(u8, vars, 0x5e) = (VarAt(u8, vars, 0x5e) & 1) ^ 1;
        Wingman_FireFrom(vars, "scnd", VarAt(u8, vars, 0x5e));
    }
    return 0;
}
RE_HOOK(0x004B6E36, Wingman_GunCallback_A);

// 0x004B727E: gun callback for type 1 wingmen (which = 0 re-arms the AI target)
s32 __cdecl Wingman_AimGun(GameObj* obj, s32 which)
{
    void* vars = obj->mem;
    u8 kind = VarAt(u8, vars, 0x53);
    if (kind == 1) {
        const char* name = NULL;
        if (VarAt(u8, vars, 0x5e) == 0)
            name = "scnd";
        if (Wingman_FireFrom(vars, name, 0) == 1)
            Wingman_ShotSfx(vars, 0x34, 0x78, 0x3c);
    } else if (kind == 4) {
        Wingman_FireFrom(vars, "zb", 0);
    } else {
        const char* name = NULL;
        s32 sub = 0;
        u8 c = VarAt(u8, vars, 0x5e);
        if (c == 0) {
            name = "a";
            sub = 0;
        } else if (c == 1) {
            name = "a";
            sub = 1;
        }
        VarAt(u8, vars, 0x5e) = VarAt(u8, vars, 0x5e) ^ 1;
        u8 fired = Wingman_FireFrom(vars, name, sub);
        if (which == 0)
            Ai_SetGunTarget(VarAt(void*, vars, 0x38), 1.0f / 30.0f, 0);
        if (fired == 1)
            Wingman_ShotSfx(vars, 2, 0x5a, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B727E, Wingman_AimGun);

// 0x004B7488: callback B: barrels "a" / "b" in turn
s32 __cdecl Wingman_GunCallback_B(GameObj* obj)
{
    void* vars = obj->mem;
    const char* name = NULL;
    u8 c = VarAt(u8, vars, 0x5e);
    if (c == 0)
        name = "a";
    else if (c == 1)
        name = "b";
    VarAt(u8, vars, 0x5e) = VarAt(u8, vars, 0x5e) ^ 1;
    if (Wingman_FireFrom(vars, name, 0) == 1)
        Wingman_ShotSfx(vars, 2, 0x5a, 0x28);
    return 0;
}
RE_HOOK(0x004B7488, Wingman_GunCallback_B);

// 0x004B7567: callback C: "a_b" sub 0 / 1 in turn
s32 __cdecl Wingman_GunCallback_C(GameObj* obj)
{
    void* vars = obj->mem;
    const char* name = NULL;
    s32 sub = 0;
    u8 c = VarAt(u8, vars, 0x5e);
    if (c == 0) {
        name = "a_b";
        sub = 0;
    } else if (c == 1) {
        name = "a_b";
        sub = 1;
    }
    VarAt(u8, vars, 0x5e) = VarAt(u8, vars, 0x5e) ^ 1;
    if (Wingman_FireFrom(vars, name, sub) == 1)
        Wingman_ShotSfx(vars, 2, 0x5a, 0x28);
    return 0;
}
RE_HOOK(0x004B7567, Wingman_GunCallback_C);

// 0x004B7646: callback D: both barrels "ab" (sub 0 and 1) fire together
s32 __cdecl Wingman_GunCallback_D(GameObj* obj)
{
    void* vars = obj->mem;
    u8 fired = Wingman_FireFrom(vars, "ab", 0);
    fired = fired | Wingman_FireFrom(vars, "ab", 1);
    if (fired == 1)
        Wingman_ShotSfx(vars, 2, 0x5a, 0x28);
    return 0;
}
RE_HOOK(0x004B7646, Wingman_GunCallback_D);

// 0x004B7714: callback E: pair "a_b" or "c_d" (alternating), both subs fire
s32 __cdecl Wingman_GunCallback_E(GameObj* obj)
{
    void* vars = obj->mem;
    const char* name = NULL;
    u8 c = VarAt(u8, vars, 0x5e);
    if (c == 0)
        name = "a_b";
    else if (c == 1)
        name = "c_d";
    VarAt(u8, vars, 0x5e) = VarAt(u8, vars, 0x5e) ^ 1;
    u8 fired = Wingman_FireFrom(vars, name, 0);
    fired = fired | Wingman_FireFrom(vars, name, 1);
    if (fired == 1)
        Wingman_ShotSfx(vars, 0x2f, 0x6e, 0x3c);
    return 0;
}
RE_HOOK(0x004B7714, Wingman_GunCallback_E);

// 0x004B7827: callback F: "a_b" sub 0 / 1 in turn, sound 0x31
s32 __cdecl Wingman_GunCallback_F(GameObj* obj)
{
    void* vars = obj->mem;
    const char* name = NULL;
    s32 sub = 0;
    u8 c = VarAt(u8, vars, 0x5e);
    if (c == 0) {
        name = "a_b";
        sub = 0;
    } else if (c == 1) {
        name = "a_b";
        sub = 1;
    }
    VarAt(u8, vars, 0x5e) = VarAt(u8, vars, 0x5e) ^ 1;
    if (Wingman_FireFrom(vars, name, sub) == 1)
        Wingman_ShotSfx(vars, 0x31, 0x64, 0x32);
    return 0;
}
RE_HOOK(0x004B7827, Wingman_GunCallback_F);

// 0x004B6ABE: registers the gun callback of the wingman type (+0x5d) with the AI
__attribute__((noinline)) void __cdecl Wingman_SetupGun(void* vars)
{
    u8* a = VarAt(u8*, vars, 0x34);
    VarAt(u8, vars, 0x5e) = 0;
    VarAt(u8, vars, 0x5f) = 0;
    u8 type = VarAt(u8, vars, 0x5d);
    void* cb;
    switch (type) {
    case 0: cb = ((void*)(Wingman_GunCallback_A)); break;
    case 1: cb = ((void*)(Wingman_AimGun)); break;
    case 2: cb = ((void*)(Wingman_GunCallback_B)); break;
    case 3: cb = ((void*)(Wingman_GunCallback_C)); break;
    case 4: cb = ((void*)(Wingman_GunCallback_D)); break;
    case 5: cb = ((void*)(Wingman_GunCallback_E)); break;
    case 6: cb = ((void*)(Wingman_ReturnTrue)); break;
    case 7: cb = ((void*)(Wingman_GunCallback_F)); break;
    default: return;
    }
    Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0xd0), *(s32*)(a + 0xd4), *(s32*)(a + 0xd8), *(s32*)(a + 0xdc), cb, 0,
                0x41800000, 15.0f, 0);
}
RE_HOOK(0x004B6ABE, Wingman_SetupGun);

// 0x004B6930: AI reset. No health: state 4 (+0x5c) and +0x84 = 1. Otherwise the wander/mode are set up and the two
// rotor nodes "wngrot_a" / "wngrot_b" are looked up (actor +0x8c == 0); the bank timer starts at 10 / 1.0 when
// actor +0xb4 is set.
__attribute__((noinline)) void __cdecl Wingman_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    u8* a = VarAt(u8*, vars, 0x34);
    memset(((u8*)(vars)) + 0x68, 0, 0x30);
    if (Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(a + 0x6c)), a) < 1) {
        VarAt(u8, vars, 0x5c) = 4;
        VarAt(u8, vars, 0x84) = 1;
    } else {
        Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0xc0), *(f32*)(a + g_Difficulty * 4 + 0xc4),
                      *(f32*)(a + g_Difficulty * 4 + 0xc8), *(f32*)(a + g_Difficulty * 4 + 0xcc));
        Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(a + 0xac));
        VarAt(u8, vars, 0x5c) = 0;
    }
    VarAt(u8, vars, 0x53) = 0;
    VarAt(u8, vars, 0xf4) = 0;
    if (*(s32*)(a + 0x8c) == 0) {
        if (*(s32*)(a + 0xb4) == 0) {
            VarAt(f32, vars, 0xe4) = 0.0f;
            VarAt(f32, vars, 0xe8) = 0.0f;
        } else {
            VarAt(f32, vars, 0xe4) = 10.0f;
            VarAt(f32, vars, 0xe8) = 1.0f;
        }
        VarAt(f32, vars, 0xec) = 0.0f;
        VarAt(void*, vars, 0x98) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "wngrot_a", NULL);
        VarAt(void*, vars, 0x9c) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "wngrot_b", NULL);
        VarAt(u8, vars, 0xf0) = 0;
    }
}
RE_HOOK(0x004B6930, Wingman_OnAiReset);

// 0x004B8928: rotor tilt. +0xec is the rate (>0 opens, <0 closes), +0xe8 the phase 0..1 and +0xe4 the angle in degrees
// = (1 - (cos(pi * phase) + 1) / 2) * 10; the nodes at +0x98 / +0x9c turn about Z by +angle / -angle. Keeps the loop
// sound's emitter in step while it runs.
__attribute__((noinline)) void __cdecl Wingman_UpdateBank(void* vars, f32 dt)
{
    f32* rate = &VarAt(f32, vars, 0xec);
    f32* phase = &VarAt(f32, vars, 0xe8);
    f32* angle = &VarAt(f32, vars, 0xe4);
    if ((*rate) <= 0.0f) {
        if ((*rate) < 0.0f) {
            (*phase) = (*rate) * dt + (*phase);
            if ((*phase) < 0.0f) {
                (*phase) = 0.0f;
                (*rate) = 0.0f;
            }
            (*angle) = ((f32)((1.0 - (crt_cos((*phase) * 3.1415927410125732) + 1.0) / 2.0) * 10.0));
        }
    } else {
        (*phase) = (*rate) * dt + (*phase);
        if (1.0f < (*phase)) {
            (*phase) = 1.0f;
            (*rate) = 0.0f;
        }
        (*angle) = ((f32)((1.0 - (crt_cos((*phase) * 3.1415927410125732) + 1.0) / 2.0) * 10.0));
    }
    hal_MtxSetRotZ(((HalMatrix*)(VarAt(u8*, vars, 0x98) + 0x1c)), (*angle));
    hal_MtxSetRotZ(((HalMatrix*)(VarAt(u8*, vars, 0x9c) + 0x1c)), -(*angle));
    if (VarAt(u8, vars, 0xf0) != 0) {
        VarAt(u8, vars, 0xf0) = snd3d_IsEmitterLooping(((u8*)(vars)) + 0xa0);
        if (VarAt(u8, vars, 0xf0) != 0)
            snd3d_SetEmitter(((u8*)(vars)) + 0xa0, ((HalVec3*)(vars)),
                             ((HalVec3*)(((u8*)(vars)) + 0x24)), VarAt(u8, vars, 0xf1));
    }
}
RE_HOOK(0x004B8928, Wingman_UpdateBank);

// 0x004B83D4: movement of a wingman by state (+0x5c). State 2 (shot down): gains 1.2/s downward speed, rolls the
// nose down toward vertical (the angle between forward and world up above 67.5 degrees is turned by at most 0.6 degrees
// per frame plus a 2 degree roll about Z), falls with the velocity (+0x24) and crashes (state 3) when the ground
// (height at +0x58 under the model) is reached: the wreck stays for +0x60 = 0.5 s timers, the loop emitter object
// (+0x50) and the shadow block (+0x3c) are freed. Other states: slides along the velocity for 3 seconds (+0x54) over
// the ground, tilting to the ground normal by at most 5 degrees, with a crash sound every 0.5 s while falling, then
// state 4. Always ends by refreshing the model matrix.
__attribute__((noinline)) s32 __cdecl Wingman_UpdateMove(void* vars, f32 dt)
{
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    f32* pos = ((f32*)(vars));
    HalVec3* fwd = ((HalVec3*)(((u8*)(vars)) + 0xc));
    HalVec3* upAxis = ((HalVec3*)(((u8*)(vars)) + 0x18));
    WorldHit hit;
    const f32 frames = Frame_Steps(dt);
    if (VarAt(u8, vars, 0x5c) == 2) {
        VarAt(f32, vars, 0x28) = 1.2f * dt + VarAt(f32, vars, 0x28);
        f32 angle = Math_Acos(hal_VecDot(&up, fwd)) * 57.29578f;
        if (67.5f < angle) {
            HalVec3 axis;
            hal_VecCross(&axis, fwd, &up);
            if (0.0001f < hal_VecLength(&axis)) {
                HalQuat roll, turn, both;
                hal_QuatFromAxisIndex(&roll, 2, 2.0f * frames);
                hal_QuatFromAxisAngle(&turn, &axis, angle <= 0.6f * frames ? angle : 0.6f * frames);
                hal_QuatMul(&turn, &roll, &both);
                hal_QuatRotateVector(&both, fwd, fwd);
                hal_QuatRotateVector(&both, upAxis, upAxis);
            }
        }
        pos[0] = pos[9] * dt + pos[0];
        pos[1] = pos[10] * dt + pos[1];
        pos[2] = pos[11] * dt + pos[2];
        Ai_FindTargetNear(VarAt(void*, vars, 0x38), dt, 10);
        Frame_Orthonormalize(((ObjFrame*)(vars)));
        f32 ground = World_GetHeight(pos[0], pos[2], g_HeightCache, &hit);
        if (ground <= pos[1] - VarAt(f32, vars, 0x58)) {
            VarAt(f32, vars, 0x64) = ground;
            pos[1] = ground - VarAt(f32, vars, 0x58);
            VarAt(u32, vars, 0x54) = 0;
            VarAt(u8, vars, 0x5c) = 3;
            Wingman_PlaySfx_c(((HalVec3*)(vars)));
            VarAt(f32, vars, 0x60) = 0.5f;
            if (VarAt(s16, vars, 0x50) != -1) {
                Obj_Delete(VarAt(u16, vars, 0x50));
                VarAt(u16, vars, 0x50) = 0xffff;
            }
            if (VarAt(void*, vars, 0x3c) != NULL) {
                gsys_free(VarAt(void*, vars, 0x3c));
                VarAt(void*, vars, 0x3c) = NULL;
            }
        }
    } else {
        VarAt(f32, vars, 0x54) = VarAt(f32, vars, 0x54) + dt;
        if (3.0f <= VarAt(f32, vars, 0x54)) {
            Ai_SaveState(VarAt(void*, vars, 0x38), VarAt(void*, vars, 0x34));
            VarAt(u8, vars, 0x5c) = 4;
            Wingman_PlaySfx_22(((HalVec3*)(vars)));
        } else {
            pos[0] = VarAt(f32, vars, 0x24) * dt + pos[0];
            pos[2] = VarAt(f32, vars, 0x2c) * dt + pos[2];
            pos[1] = World_GetHeight(pos[0], pos[2], g_HeightCache, &hit) - VarAt(f32, vars, 0x58);
            if (VarAt(f32, vars, 0x64) <= pos[1]) {
                pos[9] = pos[9] * Frame_Factor(0.96f, frames);
                pos[11] = pos[11] * Frame_Factor(0.96f, frames);
            } else {
                if (VarAt(f32, vars, 0x54) < 2.0f) {
                    HalQuat q;
                    hal_QuatFromUnitAxisAngle(&q, upAxis, 2.0f * frames);
                    hal_QuatRotateVector(&q, fwd, fwd);
                    hal_QuatRotateVector(&q, upAxis, upAxis);
                    Frame_Orthonormalize(((ObjFrame*)(vars)));
                }
                VarAt(f32, vars, 0x64) = pos[1];
                pos[9] = pos[9] * Frame_Factor(0.9f, frames);
                pos[11] = pos[11] * Frame_Factor(0.9f, frames);
            }
            f32 angle = Math_Acos(hal_VecDot(&hit.normal, upAxis)) * 57.29578f;
            if (2.0f < angle) {
                HalVec3 axis;
                hal_VecCross(&axis, upAxis, &hit.normal);
                if (0.0001f < hal_VecLength(&axis)) {
                    HalQuat q;
                    hal_QuatFromAxisAngle(&q, &axis, angle <= 5.0f * frames ? angle : 5.0f * frames);
                    hal_QuatRotateVector(&q, fwd, fwd);
                    hal_QuatRotateVector(&q, upAxis, upAxis);
                    Frame_Orthonormalize(((ObjFrame*)(vars)));
                }
            }
            VarAt(f32, vars, 0x60) = VarAt(f32, vars, 0x60) - dt;
            if (VarAt(f32, vars, 0x60) <= 0.0f) {
                VarAt(f32, vars, 0x60) = 0.5f;
                Wingman_PlaySfx_c(((HalVec3*)(vars)));
            }
            if (Ai_FindTargetNear(VarAt(void*, vars, 0x38), dt, 10) == 1)
                VarAt(u32, vars, 0x54) = 0;
        }
    }
    Frame_ToMatrix(((HalMatrix*)(VarAt(u8*, vars, 0x30) + 0x28)), ((ObjFrame*)(vars)), VarAt(f32, vars, 0x44));
    return 0;
}
RE_HOOK(0x004B83D4, Wingman_UpdateMove);

// 0x004B80F4: smoke trail of a crippled wingman: three emitters attached to the AI's object (id at ai+0x198) just behind
// the nose: dark smoke, light smoke and a short upward puff.
__attribute__((noinline)) void __cdecl Wingman_SpawnEffects(void* vars)
{
    u16 attachTo = VarAt(u16, VarAt(u8*, vars, 0x38), 0x198);
    f32 offset[3] = {0.0f, 0.05f, -0.2f};
    ObjEmitterParams p;
    // 1: big dark smoke
    Particle_InitParams(&p, vars, 0);
    p.frames = g_ParticleSprites + 0xc;
    p.numFrames = 2;
    p.colors = g_ParticleColors;
    p.numColors = 16;
    p.sizeStart = 0x55;
    p.sizeEnd = 0x100;
    p.unk58 = 1.0f;
    p.flags |= 2;
    p.vel[2] = -1.0f;
    p.vel[0] = -1.0f;
    p.vel[1] = -0.4f;
    p.spreadDir = 5;
    p.spreadSide = 5;
    p.spawnRadius = 0.1f;
    p.drag = 0.8f;
    p.meshFlags |= 0x9000000;
    p.rate = 20.0f;
    p.life = 1.2f;
    p.maxParticles = 0x50;
    Particle_AttachEmitter(Particle_CreateEmitter(&p), attachTo, offset, 0.0f);
    // 2: small smoke
    Particle_InitParams(&p, vars, 0);
    p.frames = g_ParticleSprites + 6;
    p.numFrames = 6;
    p.colors = g_ParticleColors;
    p.numColors = 16;
    p.sizeStart = 4;
    p.sizeEnd = 4;
    p.unk58 = 1.0f;
    p.flags = (p.flags & 0xfffe) | 2;
    p.vel[2] = -1.0f;
    p.vel[0] = -1.0f;
    p.vel[1] = -0.4f;
    p.spreadDir = 5;
    p.spreadSide = 5;
    p.spawnRadius = 0.1f;
    p.drag = 0.8f;
    p.rate = 20.0f;
    p.life = 1.2f;
    p.maxParticles = 0x50;
    Particle_AttachEmitter(Particle_CreateEmitter(&p), attachTo, offset, 0.0f);
    // 3: short upward puff
    Particle_InitParams(&p, vars, 0);
    p.frames = g_ParticleSprites;
    p.numFrames = 6;
    p.colors = g_ParticleColors;
    p.numColors = 16;
    p.sizeStart = 8;
    p.sizeEnd = 0x15;
    p.unk58 = 1.0f;
    p.flags = (p.flags & 0xfffe) | 2;
    p.vel[2] = 0.0f;
    p.vel[0] = 0.0f;
    p.vel[1] = 0.5f;
    p.spreadDir = 5;
    p.spreadSide = 5;
    p.spawnRadius = 0.1f;
    p.drag = 0.0f;
    p.rate = 20.0f;
    p.life = 0.5f;
    p.maxParticles = 0x14;
    Particle_AttachEmitter(Particle_CreateEmitter(&p), attachTo, offset, 0.0f);
}
RE_HOOK(0x004B80F4, Wingman_SpawnEffects);

#define g_WingMissionTime RE_GLOBAL(0x00704268, f32)   // seconds since the mission start
// Speech ids of the wingman types 0..6 (actor +0x90): first call, repeat call, "badly damaged".
static const s32 kWingSpeechFirst[7] = {0x1e4, 0x26, 0x257, 0x96, 0xbc, 0x1af, 0x3b};
static const s32 kWingSpeechRepeat[7] = {0x221, 0x23, 0x254, 0x93, 0xb5, 0x1ac, 0x3e};
static const s32 kWingSpeechHurt[7] = {0x1ee, 0x29, 0x25a, 0x99, 0xcb, 0x1b2, 0x41};
static const s32 kWingSpeechIntro[7] = {0x1e7, 0x24, 0x255, 0x94, 0xbb, 0x1ad, 0x3c};

// 0x004B7906: chatter of a wingman (not while a cutscene runs, and never type 7). `what` 0 = in-flight lines: the first
// call speaks, then one line every ~1e6 s (effectively never again); once the shield fraction is under 50 a "damaged"
// line plays. 2 = a delayed (5 s + 0..7 * 3.5 s) opening line for types 0 and 4. 3 = a random acknowledgement per type.
// 4 = one delayed (3 s + |noise|) intro line per wingman (+0x84 flag).
__attribute__((noinline)) void __cdecl Wingman_PlaySpeech(void* vars, s32 arg2, s32 what)
{
    (void)arg2;
    if (g_LoopMode != 0)
        return;
    s32 type = *(s32*)(VarAt(u8*, vars, 0x34) + 0x90);
    if (type == 7)
        return;
    f32* chatterTime = &VarAt(f32, vars, 0x68);
    f32 delay = 0.0f;
    s32 id = -1;
    switch (what) {
    case 0: {
        s32 hurt = -1;
        if (type >= 0 && type <= 6) {
            if (*chatterTime == 0.0f) {
                *chatterTime = g_WingMissionTime;
                VarAt(f32, vars, 0x6c) = 30.0f;
                id = kWingSpeechFirst[type];
            } else if (VarAt(f32, vars, 0x6c) <= g_WingMissionTime - *chatterTime) {
                *chatterTime = g_WingMissionTime;
                VarAt(f32, vars, 0x6c) = 1000000.0f;
                id = kWingSpeechRepeat[type];
            }
            if (VarAt(u8, vars, 0x74) == 0 && Ai_GetHealthFraction(VarAt(AiRec*, vars, 0x38)) <= 50.0f) {
                VarAt(u8, vars, 0x74) = 1;
                hurt = kWingSpeechHurt[type];
            }
        }
        if (id != -1)
            Speech_Queue(id, 's', delay, 0);
        if (hurt != -1)
            Speech_Queue(hurt, 's', delay, 0);
        break;
    }
    case 2:
        if (VarAt(u8, vars, 0x7c) == 0) {
            if (VarAt(f32, vars, 0x78) == 0.0f) {
                f32 base = g_WingMissionTime + 5.0f;
                s32 r = crt_rand() & 7;
                VarAt(f32, vars, 0x78) = ((f32)(r)) * 3.5f + base;
            }
            if (VarAt(f32, vars, 0x78) <= g_WingMissionTime) {
                VarAt(u8, vars, 0x7c) = 1;
                if (type == 0)
                    id = 0x1ea;
                else if (type == 4)
                    id = 0xcc;
                if (id != -1)
                    Speech_Queue(id, 's', delay, 9);
            }
        }
        break;
    case 3:
        switch (type) {
        case 0: id = crt_rand() % 6 + 0x1fd; break;
        case 1: id = crt_rand() % 5 + 0x1e; break;
        case 2: id = crt_rand() % 3 + 0x260; break;
        case 3: id = 0x9f; break;
        case 4: id = (crt_rand() & 3) + 0xd1; break;
        case 5: id = crt_rand() % 6 + 0x1b8; break;
        case 6: id = 0x47; break;
        }
        if (id != -1)
            Speech_Queue(id, 's', delay, 1);
        break;
    case 4:
        if (VarAt(u8, vars, 0x84) == 0) {
            if (VarAt(f32, vars, 0x80) == 0.0f) {
                double now = g_WingMissionTime;
                VarAt(f32, vars, 0x80) =
                    ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 32.0f) + now + 3.0));
            }
            if (VarAt(f32, vars, 0x80) <= g_WingMissionTime) {
                VarAt(u8, vars, 0x84) = 1;
                if (type >= 0 && type <= 6)
                    id = kWingSpeechIntro[type];
                if (id != -1)
                    Speech_Queue(id, 's', delay, 1);
            }
        }
        break;
    }
}
RE_HOOK(0x004B7906, Wingman_PlaySpeech);

static const char kWingFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Wingmen.c";

// 0x004B5AC0: wingman / allied fighter (kinds +0x5d: 0 x-wing "wmxwng", 1 y-wing, 2 a-wing, 3 v-wing, 4 speeder,
// 5 falcon, 6 "tie", 7 "t16"). Vars: +0x30 ModelInst*, +0x34 actor, +0x38 AiRec*, +0x3c shadow, +0x40 draw scale,
// +0x44 model scale, +0x48..+0x4e list nodes (0xffff = none), +0x50 engine sound object, +0x52 s8 frames out of sight,
// +0x53 / +0xf4 flags, +0x58 height of the "zb" locator above the ground, +0x5c state (0 new, 1 flying, 2 shot down,
// 3 crashed, 4 no health / scripted), +0x5d kind. Message 6 nudges the AI sideways away from the sender; message 9
// (id at +0x18): 0 speed-up sound, 1 path parameters, 4 flag, 8 change side, 0xb speech; message 0xb reports the
// type 0x27. Always returns 1.
s32 __cdecl Wingman_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        if (obj->flags & 1)
            Assert_Fail("sizeof(WINGMAN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kWingFile, 0x5ac);
        const char* model;
        switch (*(s32*)(a + 0x8c)) {
        case 1: model = "wmywng"; break;
        case 2: model = "wmawng"; break;
        case 3: model = "wmvwng"; break;
        case 4: model = "wmspdr"; break;
        case 5: model = "wmfalc"; break;
        case 6: model = "tie"; break;
        case 7: model = "t16"; break;
        default: model = "wmxwng"; break;
        }
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(model);
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("wman->inst != NULL", kWingFile, 0x5bb);
        VarAt(u8*, vars, 0x34) = a;
        VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
        VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
        VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(f32, vars, 0x2c) = 0.0f;
        VarAt(f32, vars, 0x28) = 0.0f;
        VarAt(f32, vars, 0x24) = 0.0f;
        u8* def = *(u8**)VarAt(ModelInst*, vars, 0x30);
        f32 inv = 1.0f / VarAt(f32, def, 0x34);
        VarAt(f32, vars, 0x44) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        // original: draw scale from the actor scale (not from +0x44)
        VarAt(f32, vars, 0x40) = VarAt(f32, def, 0x44) * *(f32*)(a + 0x28);
        // the original passes `msg != MSG_CREATE ? data : 0` as the init parameter, which is always 0 here
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)Wingman_OnAiReset,
                     ((u16)msg != MSG_CREATE) ? (u8*)data : NULL);
        VarAt(u8, vars, 0x5d) = (u8) * (s32*)(a + 0x8c);
        Wingman_SetupGun(vars);
        if (VarAt(u8, vars, 0x5c) != 4) {
            const char* pathName = (const char*)a + *(s32*)(a + 0x94);
            if (pathName[0] != '-') {
                u8* spline = Actor_Find(pathName);
                if (spline == NULL)
                    Assert_Fail("Spline != NULL", kWingFile, 0x5e6);
                AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), spline, *(f32*)(a + 0x98), *(f32*)(a + 0xa8),
                                  *(u32*)(a + 0xa0), *(u32*)(a + 0xa4), 0x3fc00000);
                AiMove_SetVariance(VarAt(AiRec*, vars, 0x38), *(f32*)(a + 0x9c), 2.0f, 10.0f);
                VarAt(u8, vars, 0x5c) = 1;
            }
            s32 cls = *(s32*)(a + 0xac);
            VarAt(u16, vars, 0x48) = List_Insert(g_ObjLists[0xe], obj);
            VarAt(u16, vars, 0x4a) = List_Insert(g_ObjLists[0x12], obj);
            VarAt(u16, vars, 0x4c) = List_Insert(g_ObjLists[cls == 1 ? 5 : 0], obj);
            List_Insert(g_ObjLists[0xf], obj);   // the id is not kept
            if (*(s32*)(a + 0xb0) != 0)
                VarAt(u16, vars, 0x4e) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
            else
                VarAt(u16, vars, 0x4e) = 0xffff;
            EngineSoundParams es;
            es.craftId = obj->id;
            es.craftType = VarAt(u8, vars, 0x5d) + 9;
            VarAt(u16, vars, 0x50) = Obj_Create((void*)EngineSound_Handler, &es, 1, 0x64);
        } else {
            List_Insert(g_ObjLists[0x12], obj);
            VarAt(u16, vars, 0x50) = 0xffff;
        }
        switch (VarAt(u8, vars, 0x5d)) {
        case 0: VarAt(void*, vars, 0x3c) = Shadow_Create(0.25f, 0.25f, 2); break;
        case 1: VarAt(void*, vars, 0x3c) = Shadow_Create(0.15f, 0.3f, 3); break;
        case 2: VarAt(void*, vars, 0x3c) = Shadow_Create(0.125f, 0.125f, 0); break;
        case 3: VarAt(void*, vars, 0x3c) = Shadow_Create(0.2f, 0.15f, 1); break;
        case 4: VarAt(void*, vars, 0x3c) = Shadow_Create(0.125f, 0.125f, 4); break;
        case 5: VarAt(void*, vars, 0x3c) = NULL; break;
        case 6: VarAt(void*, vars, 0x3c) = NULL; break;
        case 7: VarAt(void*, vars, 0x3c) = Shadow_Create(0.25f, 0.25f, 6); break;
        default: break;
        }
        VarAt(u8, vars, 0x52) = 0;
        break;
    }
    case MSG_DESTROY: {
        u8* a = VarAt(u8*, vars, 0x34);
        Wingman_StopLoopSfx(vars);
        if (VarAt(void*, vars, 0x3c) != NULL)
            gsys_free(VarAt(void*, vars, 0x3c));
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), 0, a, 0, (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        u8* a = VarAt(u8*, vars, 0x34);
        // removed by the script: a game flag that must be set / a counter that must reach its limit
        if ((*(s32*)(a + 0x60) != 0 && g_GameFlags[*(s32*)(a + 0x60)] == 0) ||
            (*(s32*)(a + 0x64) != 0 && g_GameCounters[*(s32*)(a + 0x64)] < *(s32*)(a + 0x68))) {
            Obj_Delete(obj->id);
            return 1;
        }
        L3d_CheckZone((ObjBody*)vars, dt, (u16*)(a + 0x34));
        switch (VarAt(u8, vars, 0x5c)) {
        case 1:
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            if (VarAt(u8, vars, 0x5d) == 0)
                Wingman_UpdateBank(vars, dt);
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars,
                           VarAt(f32, vars, 0x44));
            Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), *(s32*)(a + 0xb8), *(s32*)(a + 0xbc), dt);
            if (Ai_TargetInPlayerRange(VarAt(AiRec*, vars, 0x38)) == 1)
                Ai_UpdateGun(VarAt(AiRec*, vars, 0x38), dt, 0, 0);
            Wingman_PlaySpeech(vars, *(s32*)data, 2);
            break;
        case 2:
        case 3:
            Wingman_UpdateMove(vars, dt);
            break;
        case 4:
            Wingman_PlaySpeech(vars, *(s32*)data, 4);
            break;
        default: break;
        }
        if (*(s32*)(a + 0x88) != 0) {
            if (VarAt(u8, vars, 0x5c) == 1 || VarAt(u8, vars, 0x5c) == 4) {
                if (L3d_IsNearViewer((HalVec3*)vars) != 0) {
                    VarAt(u8, vars, 0x52) = 0;
                } else {
                    VarAt(u8, vars, 0x52) = VarAt(u8, vars, 0x52) + g_FrameTicks;
                    if (VarAt(s8, vars, 0x52) > 0x14) {
                        Obj_Delete(obj->id);
                        return 1;
                    }
                }
                Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
            }
        } else {
            VarAt(u8, vars, 0x52) = 0;
            Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        }
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x40));
        if (VarAt(void*, vars, 0x3c) != NULL)
            Shadow_Draw(args[2], args[0], (ObjFrame*)vars, VarAt(void*, vars, 0x3c));
        break;
    }
    case 6: {
        // data: u16 id of the other object; the AI gets a half-length push away from it
        u16* d = (u16*)data;
        if (*d != 0xffff) {
            ObjFrame* other = Obj_GetFrame(*d);
            HalVec3 away = {VarAt(f32, vars, 0) - other->pos.x, VarAt(f32, vars, 4) - other->pos.y,
                            VarAt(f32, vars, 8) - other->pos.z};
            f32 len = hal_VecLength(&away);
            if (len > 0.0f) {
                away.x = away.x / len * 0.5f;
                away.y = away.y / len * 0.5f;
                away.z = away.z / len * 0.5f;
                AiMove_RandomOffset(VarAt(AiRec*, vars, 0x38), &away);
            }
        }
        VarAt(u8, vars, 0xf4) = 1;
        Wingman_PlaySfx_3e((HalVec3*)vars);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            u8* a;
            Sfx_SpawnImpactByType((u8*)hit);
            if (VarAt(u8, vars, 0xf4) == 0)
                Wingman_PlaySfx_1b((HalVec3*)vars);
            VarAt(u8, vars, 0xf4) = 0;
            if (hit->sourceId != -1 && hit->unk_02 != (u16)Player_GetObjId(0))
                Wingman_PlaySpeech(vars, 0, 0);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                ObjFrame locator;
                a = VarAt(u8*, vars, 0x34);
                Model_GetLocator(VarAt(ModelInst*, vars, 0x30), "zb", 0, &locator, NULL, 0);
                VarAt(f32, vars, 0x58) = locator.pos.y - VarAt(f32, vars, 4);
                VarAt(u8, vars, 0x5c) = 2;
                Wingman_PlaySpeech(vars, 0, 3);
                Wingman_SpawnEffects(vars);
                Node_Remove(VarAt(u16, vars, 0x48), obj);
                Node_Remove(VarAt(u16, vars, 0x4a), obj);
                Node_Remove(VarAt(u16, vars, 0x4c), obj);
                if (VarAt(u16, vars, 0x4e) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x4e), obj);
                List_Insert(g_ObjLists[10], obj);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Obj_SetFlag10(obj);
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    case 9: {
        u8* d = (u8*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        switch ((s8)d[0x18]) {
        case 0:
            if (*(s32*)d == 2 && VarAt(u8, vars, 0x5d) == 0) {
                if ((s32) * (f32*)(d + 4) == 0) {
                    VarAt(f32, vars, 0xec) = -1.0f;
                    Obj_PlaySfx3D((HalVec3*)vars, 20.0f, 0.0f, 0x20, 0x5a, 0);
                } else {
                    VarAt(f32, vars, 0xec) = 1.0f;
                    Obj_PlaySfx3D((HalVec3*)vars, 20.0f, 0.0f, 0x1f, 0x5a, 0);
                }
            }
            break;
        case 1:
            AiMove_SetPathParams(ai, *(u32*)d, d[9], d[0xa], d[8], *(u32*)(d + 4));
            break;
        case 4:
            VarAt(u8, vars, 0x53) = d[0];
            break;
        case 8:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x4a), obj);
                VarAt(u16, vars, 0x4a) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x4c), obj);
                VarAt(u16, vars, 0x4c) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x4e) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x4e), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xb0) != 0)
                        VarAt(u16, vars, 0x4e) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(ai, (s16)side);
            }
            break;
        case 0xb:
            Wingman_PlaySpeech(vars, 0, 5);
            break;
        default: break;
        }
        break;
    }
    case 0xb:
        *(u16*)((u8*)data + 2) = 0x27;
        return 1;
    default: break;
    }
    return 1;
}
RE_HOOK(0x004B5AC0, Wingman_Handler);
