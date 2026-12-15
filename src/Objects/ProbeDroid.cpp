// Object type ProbeDroid (original src/Objects/ProbeDroid.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004A4214: one-shot positional sound 0x2a
void __cdecl ProbeDroid_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x004A4214, ProbeDroid_PlaySfx_2a);

// 0x004A423C: one-shot positional sound 0x24
void __cdecl ProbeDroid_PlaySfx_24(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x24, 0x7D, 0x28);
}
RE_HOOK(0x004A423C, ProbeDroid_PlaySfx_24);

// 0x004A4264: one-shot positional sound 0x73
void __cdecl ProbeDroid_PlaySfx_73(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.4f, 0x73, 0x7D, 0x28);
}
RE_HOOK(0x004A4264, ProbeDroid_PlaySfx_73);

// 0x004A428C: one-shot positional sound 0x4f
void __cdecl ProbeDroid_PlaySfx_4f(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x4f, 0x7D, 0x50);
}
RE_HOOK(0x004A428C, ProbeDroid_PlaySfx_4f);

// 0x004A4679: one-shot positional sound 0x1d
void __cdecl ProbeDroid_PlaySfx_1d(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x1d, 0x73, 0x00);
}
RE_HOOK(0x004A4679, ProbeDroid_PlaySfx_1d);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A46A1: target selection (actor modes +0x98 / +0x9c); passes "target found" on in AL
u8 __cdecl ProbeDroid_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt<u8*>(vars, 0x34);
    return Ai_SelectTarget(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0x98), *(s32*)(actor + 0x9c), dt);
}
RE_HOOK(0x004A46A1, ProbeDroid_SelectTarget);

// 0x004A41E3: hover loop, emitter at +0x98 (no running flag)
void __cdecl ProbeDroid_StartLoopSfx_1e(void* vars)
{
    Obj_StartLoopSfx(vars, 0x98, 15.0f, 0.8f, 0xf, 0x1e, 0x6e, 0);
}
RE_HOOK(0x004A41E3, ProbeDroid_StartLoopSfx_1e);

// 0x004A42B4: periodic hum: every 5 s (timer at +0xdc) the sound is played when the first player is within 10 units
void __cdecl ProbeDroid_PlaySfx_1c(void* vars, f32 dt)
{
    f32& timer = VarAt<f32>(vars, 0xdc);
    timer = timer - dt;
    if (timer <= 0.0f) {
        timer = 5.0f;
        u16 player = List_First(g_ObjLists[1], nullptr);
        if (player != 0xffff) {
            ObjFrame* pf = Obj_GetFrame(player);
            HalVec3* me = static_cast<HalVec3*>(vars);
            HalVec3 d = {pf->pos.x - me->x, pf->pos.y - me->y, pf->pos.z - me->z};
            if (hal_VecLength(&d) <= 10.0f)
                Obj_PlaySfx3D(me, 10.0f, 0.2f, 0x1c, 0x78, 0x50);
        }
    }
}
RE_HOOK(0x004A42B4, ProbeDroid_PlaySfx_1c);

// Original functions used below.
RE_FUNC(0x0040AA5C, u8, __cdecl, Ai_FindTargetNear, (void* ai, f32 dt, s32 range));   // 1 = a target is within range
void __cdecl RadarDish_UpdateSpin(void* vars);   // RadarDish.cpp (the probe's spin uses the same fields)

// Idle timer (+0x58): 1 + |((rand & 0x7f) - 64) / 32|, in seconds, with the move timer (+0x54) cleared.
static void ProbeDroid_RestartIdle(void* vars)
{
    VarAt<u32>(vars, 0x54) = 0;
    VarAt<f32>(vars, 0x58) = static_cast<f32>(crt_fabs(static_cast<f32>((crt_rand() & 0x7f) - 64.0f) / 32.0f) + 1.0);
}

// 0x004A4394: AI reset (state +0xe2 = 0 idle)
void __cdecl ProbeDroid_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt<u16>(vars, 0xe2) = 0;
    ProbeDroid_RestartIdle(vars);
    u8* actor = VarAt<u8*>(vars, 0x34);
    Ai_InitHealth(VarAt<void*>(vars, 0x38), reinterpret_cast<s32*>(actor + 0x6c), actor);
    Ai_InitWander(VarAt<void*>(vars, 0x38), *(f32*)(actor + g_Difficulty * 4 + 0xa0), *(f32*)(actor + g_Difficulty * 4 + 0xa4),
                  *(f32*)(actor + g_Difficulty * 4 + 0xa8), *(f32*)(actor + g_Difficulty * 4 + 0xac));
    Ai_SetMode(VarAt<AiRec*>(vars, 0x38), *(s16*)(actor + 0x90));
    extern s32 __cdecl ProbeDroid_FollowLeader(GameObj * obj);
    Ai_SetupGun(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0xb0), *(s32*)(actor + 0xb4), *(s32*)(actor + 0xb8),
                *(s32*)(actor + 0xbc), reinterpret_cast<void*>(ProbeDroid_FollowLeader), 0, 10.0f, 15.0f,
                *(s32*)(actor + g_Difficulty * 4 + 0xc0));
    Ai_SetVar14c(VarAt<void*>(vars, 0x38), *(u32*)(actor + 0xc4));
}
RE_HOOK(0x004A4394, ProbeDroid_OnAiReset);

// 0x004A44F8: AI gun callback. The probe fires toward the group leader: the gun frame sits on the probe, forward = the
// direction to the leader, up = the world up made orthogonal to it.
s32 __cdecl ProbeDroid_FollowLeader(GameObj* obj)
{
    void* vars = obj->mem;
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    f32 leaderBuf[12];
    f32* leader = AiGroup_GetLeaderPos(VarAt<void*>(vars, 0x38), leaderBuf);
    HalVec3* pos = static_cast<HalVec3*>(vars);
    HalVec3 dir = {leader[0] - pos->x, leader[1] - pos->y, leader[2] - pos->z};
    HalVec3 side;
    hal_VecCross(&side, &up, &dir);
    hal_VecCross(&up, &dir, &side);
    hal_VecNormalize(&up);
    hal_VecNormalize(&side);
    hal_VecNormalize(&dir);
    ObjFrame gun;
    gun.fwd = dir;
    gun.up = up;
    gun.pos = *pos;
    Ai_Wobble(VarAt<void*>(vars, 0x38), &gun, 0);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt<void*>(vars, 0x38), &gun, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt<void*>(vars, 0x38), 3, &gun, nullptr, 1, 10.0f, delay);
        ProbeDroid_PlaySfx_1d(pos);
    }
    return 0;
}
RE_HOOK(0x004A44F8, ProbeDroid_FollowLeader);

// 0x004A46D3: gun update while the group follow succeeds (any nonzero result)
void __cdecl ProbeDroid_UpdateGun(void* vars, f32 dt)
{
    if (AiGroup_UpdateFollow(VarAt<void*>(vars, 0x38)) != 0)
        Ai_UpdateGun(VarAt<void*>(vars, 0x38), dt, 0, 0);
}
RE_HOOK(0x004A46D3, ProbeDroid_UpdateGun);

// 0x004A4707: picks the next wander point: a random offset (each axis +-range, clamped to range - radius (+0x44)) around
// the home position (+0x5c..+0x64) into +0x6c, or the current position when the range (+0x68) is 0; then a random move
// speed factor (+0x78 = 0.25 + |..|/128) and the state 1 (+0xe2).
void __cdecl ProbeDroid_PickWanderTarget(void* vars)
{
    f32 range = VarAt<f32>(vars, 0x68);
    if (range <= 0.0f) {
        VarAt<f32>(vars, 0x6c) = VarAt<f32>(vars, 0);
        VarAt<f32>(vars, 0x70) = VarAt<f32>(vars, 4);
        VarAt<f32>(vars, 0x74) = VarAt<f32>(vars, 8);
    } else {
        HalVec3 off;
        off.x = (static_cast<f32>(crt_rand() & 0x7f) - 64.0f) / (64.0f / VarAt<f32>(vars, 0x68));
        off.y = (static_cast<f32>(crt_rand() & 0x7f) - 64.0f) / (64.0f / VarAt<f32>(vars, 0x68));
        off.z = (static_cast<f32>(crt_rand() & 0x7f) - 64.0f) / (64.0f / VarAt<f32>(vars, 0x68));
        if (VarAt<f32>(vars, 0x68) - VarAt<f32>(vars, 0x44) < hal_VecLength(&off)) {
            hal_VecNormalize(&off);
            off.x = (VarAt<f32>(vars, 0x68) - VarAt<f32>(vars, 0x44)) * off.x;
            off.y = (VarAt<f32>(vars, 0x68) - VarAt<f32>(vars, 0x44)) * off.y;
            off.z = (VarAt<f32>(vars, 0x68) - VarAt<f32>(vars, 0x44)) * off.z;
        }
        VarAt<f32>(vars, 0x6c) = VarAt<f32>(vars, 0x5c) + off.x;
        VarAt<f32>(vars, 0x70) = VarAt<f32>(vars, 0x60) + off.y;
        VarAt<f32>(vars, 0x74) = VarAt<f32>(vars, 0x64) + off.z;
    }
    VarAt<f32>(vars, 0x78) = static_cast<f32>(crt_fabs(static_cast<f32>((crt_rand() & 0x7f) - 64.0f) / 128.0f) + 0.25);
    VarAt<u16>(vars, 0xe2) = 1;
}
RE_HOOK(0x004A4707, ProbeDroid_PickWanderTarget);

// Ends the flight: state 4 (+0xe2) and the shadow block (+0x3c) is freed.
static void ProbeDroid_Land(void* vars)
{
    if (VarAt<void*>(vars, 0x3c) != nullptr) {
        gsys_free(VarAt<void*>(vars, 0x3c));
        VarAt<void*>(vars, 0x3c) = nullptr;
    }
}

// 0x004A4886: movement by state (+0xe2): 0 idle (spin only), 1 flying to the wander point (+0x6c): the velocity (+0x24)
// is the direction, the probe yaws toward it by at most 15 deg/s, speed factor +0x78; arriving (within 0.5) goes idle.
// 2 / 3 dying: tumbles about the axis +0x7c at +0x88 * 5 rad/s and falls (3 first rises for +0x58 seconds, then lands);
// a target in range (Ai_FindTargetNear) or the ground ends it with state 4 (5 on a surface type that is not 0).
void __cdecl ProbeDroid_UpdateMove(void* vars, f32 dt)
{
    switch (VarAt<s16>(vars, 0xe2)) {
    case 1: {
        HalVec3* pos = static_cast<HalVec3*>(vars);
        HalVec3 to = {VarAt<f32>(vars, 0x6c) - pos->x, VarAt<f32>(vars, 0x70) - pos->y, VarAt<f32>(vars, 0x74) - pos->z};
        hal_VecNormalizeTo(reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x24), &to);
        if (hal_VecLength(&to) <= 0.5f) {
            VarAt<u16>(vars, 0xe2) = 0;
            ProbeDroid_RestartIdle(vars);
            VarAt<u32>(vars, 0x24) = 0;
            VarAt<u32>(vars, 0x28) = 0;
            VarAt<u32>(vars, 0x2c) = 0;
        } else {
            to.y = 0.0f;
            hal_VecNormalize(&to);
            HalVec3 fwd = {VarAt<f32>(vars, 0xc), 0.0f, VarAt<f32>(vars, 0x14)};
            hal_VecNormalize(&fwd);
            f32 turn = -Math_Asin(hal_VecDot(&fwd, &to)) * 57.29578f;
            if (15.0 * dt < crt_fabs(turn))
                turn = (0.0f <= turn ? 1.0f : -1.0f) * 15.0f * dt;
            if (crt_fabs(turn) > 9.999999747378752e-05) {
                HalQuat q;
                hal_QuatFromUnitAxisAngle(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x18), turn);
                hal_QuatRotateVector(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0xc),
                                     reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0xc));
                Frame_Orthonormalize(static_cast<ObjFrame*>(vars));
            }
            VarAt<f32>(vars, 0x24) = VarAt<f32>(vars, 0x24) * VarAt<f32>(vars, 0x78);
            VarAt<f32>(vars, 0x28) = VarAt<f32>(vars, 0x28) * VarAt<f32>(vars, 0x78);
            VarAt<f32>(vars, 0x2c) = VarAt<f32>(vars, 0x2c) * VarAt<f32>(vars, 0x78);
            VarAt<f32>(vars, 0) = VarAt<f32>(vars, 0x24) * dt + VarAt<f32>(vars, 0);
            VarAt<f32>(vars, 4) = VarAt<f32>(vars, 0x28) * dt + VarAt<f32>(vars, 4);
            VarAt<f32>(vars, 8) = VarAt<f32>(vars, 0x2c) * dt + VarAt<f32>(vars, 8);
        }
    }
        // fall through: the spin runs in states 0 and 1
    case 0:
        RadarDish_UpdateSpin(vars);
        break;
    case 2:
    case 3: {
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x7c),
                                  VarAt<f32>(vars, 0x88) * dt * 5.0f);
        hal_QuatRotateVector(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0xc),
                             reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0xc));
        hal_QuatRotateVector(&q, reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x18),
                             reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + 0x18));
        bool end = false;
        if (VarAt<s16>(vars, 0xe2) == 3) {
            VarAt<f32>(vars, 0x28) = 1.2f * dt + VarAt<f32>(vars, 0x28);
            VarAt<f32>(vars, 0x58) = VarAt<f32>(vars, 0x58) - dt;
            if (!(0.0f < VarAt<f32>(vars, 0x58))) {
                VarAt<u8>(vars, 0xe1) = 1;
                end = true;
            }
        } else {
            VarAt<f32>(vars, 0x28) = 2.2f * dt + VarAt<f32>(vars, 0x28);
        }
        if (!end) {
            VarAt<f32>(vars, 4) = VarAt<f32>(vars, 0x28) * dt + VarAt<f32>(vars, 4);
            VarAt<f32>(vars, 0) = VarAt<f32>(vars, 0x24) * dt + VarAt<f32>(vars, 0);
            VarAt<f32>(vars, 8) = VarAt<f32>(vars, 0x2c) * dt + VarAt<f32>(vars, 8);
            if (Ai_FindTargetNear(VarAt<void*>(vars, 0x38), dt, 10) == 1) {
                end = true;
            } else {
                f32 ground = World_GetHeight(VarAt<f32>(vars, 0), VarAt<f32>(vars, 8), g_HeightCache, nullptr);
                if (!(ground < VarAt<f32>(vars, 4)))   // y grows downward: landed once below the ground height
                    return;
                VarAt<u8>(vars, 0xe1) = 2;
                VarAt<f32>(vars, 4) = ground;
                VarAt<u16>(vars, 0xe2) =
                    static_cast<u16>((World_GetSurfaceType(VarAt<f32>(vars, 0), VarAt<f32>(vars, 8), g_HeightCache) != 0) + 4);
                ProbeDroid_Land(vars);
                return;
            }
        }
        VarAt<u16>(vars, 0xe2) = 4;
        ProbeDroid_Land(vars);
        break;
    }
    default: break;
    }
}
RE_HOOK(0x004A4886, ProbeDroid_UpdateMove);
