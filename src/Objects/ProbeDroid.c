// Object type ProbeDroid (original src/Objects/ProbeDroid.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x004A4214: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x004A4214, ProbeDroid_PlaySfx_2a);

// 0x004A423C: one-shot positional sound 0x24
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_24(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x24, 0x7D, 0x28);
}
RE_HOOK(0x004A423C, ProbeDroid_PlaySfx_24);

// 0x004A4264: one-shot positional sound 0x73
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_73(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.4f, 0x73, 0x7D, 0x28);
}
RE_HOOK(0x004A4264, ProbeDroid_PlaySfx_73);

// 0x004A428C: one-shot positional sound 0x4f
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_4f(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x4f, 0x7D, 0x50);
}
RE_HOOK(0x004A428C, ProbeDroid_PlaySfx_4f);

// 0x004A4679: one-shot positional sound 0x1d
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_1d(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x1d, 0x73, 0x00);
}
RE_HOOK(0x004A4679, ProbeDroid_PlaySfx_1d);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A46A1: target selection (actor modes +0x98 / +0x9c); passes "target found" on in AL
__attribute__((noinline)) u8 __cdecl ProbeDroid_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt(u8*, vars, 0x34);
    return Ai_SelectTarget(VarAt(void*, vars, 0x38), *(s32*)(actor + 0x98), *(s32*)(actor + 0x9c), dt);
}
RE_HOOK(0x004A46A1, ProbeDroid_SelectTarget);

// 0x004A41E3: hover loop, emitter at +0x98 (no running flag)
__attribute__((noinline)) void __cdecl ProbeDroid_StartLoopSfx_1e(void* vars)
{
    Obj_StartLoopSfx(vars, 0x98, 15.0f, 0.8f, 0xf, 0x1e, 0x6e, 0);
}
RE_HOOK(0x004A41E3, ProbeDroid_StartLoopSfx_1e);

// 0x004A42B4: periodic hum: every 5 s (timer at +0xdc) the sound is played when the first player is within 10 units
__attribute__((noinline)) void __cdecl ProbeDroid_PlaySfx_1c(void* vars, f32 dt)
{
    f32* timer = &VarAt(f32, vars, 0xdc);
    (*timer) = (*timer) - dt;
    if ((*timer) <= 0.0f) {
        (*timer) = 5.0f;
        u16 player = List_First(g_ObjLists[1], NULL);
        if (player != 0xffff) {
            ObjFrame* pf = Obj_GetFrame(player);
            HalVec3* me = ((HalVec3*)(vars));
            HalVec3 d = {pf->pos.x - me->x, pf->pos.y - me->y, pf->pos.z - me->z};
            if (hal_VecLength(&d) <= 10.0f)
                Obj_PlaySfx3D(me, 10.0f, 0.2f, 0x1c, 0x78, 0x50);
        }
    }
}
RE_HOOK(0x004A42B4, ProbeDroid_PlaySfx_1c);

// Original functions used below.
void RadarDish_StepSpin(void* vars, f32 frames);   // RadarDish.c (the probe's spin uses the same fields)

// Idle timer (+0x58): 1 + |((rand & 0x7f) - 64) / 32|, in seconds, with the move timer (+0x54) cleared.
static void ProbeDroid_RestartIdle(void* vars)
{
    VarAt(u32, vars, 0x54) = 0;
    VarAt(f32, vars, 0x58) = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 32.0f) + 1.0));
}

// 0x004A4394: AI reset (state +0xe2 = 0 idle)
__attribute__((noinline)) void __cdecl ProbeDroid_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt(u16, vars, 0xe2) = 0;
    ProbeDroid_RestartIdle(vars);
    u8* actor = VarAt(u8*, vars, 0x34);
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(actor + 0x6c)), actor);
    Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(actor + g_Difficulty * 4 + 0xa0), *(f32*)(actor + g_Difficulty * 4 + 0xa4),
                  *(f32*)(actor + g_Difficulty * 4 + 0xa8), *(f32*)(actor + g_Difficulty * 4 + 0xac));
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(actor + 0x90));
    extern s32 __cdecl ProbeDroid_FollowLeader(GameObj * obj);
    Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(actor + 0xb0), *(s32*)(actor + 0xb4), *(s32*)(actor + 0xb8),
                *(s32*)(actor + 0xbc), ((void*)(ProbeDroid_FollowLeader)), 0, 10.0f, 15.0f,
                *(s32*)(actor + g_Difficulty * 4 + 0xc0));
    Ai_SetVar14c(VarAt(void*, vars, 0x38), *(u32*)(actor + 0xc4));
}
RE_HOOK(0x004A4394, ProbeDroid_OnAiReset);

// 0x004A44F8: AI gun callback. The probe fires toward the group leader: the gun frame sits on the probe, forward = the
// direction to the leader, up = the world up made orthogonal to it.
s32 __cdecl ProbeDroid_FollowLeader(GameObj* obj)
{
    void* vars = obj->mem;
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    f32 leaderBuf[12];
    f32* leader = AiGroup_GetLeaderPos(VarAt(void*, vars, 0x38), leaderBuf);
    HalVec3* pos = ((HalVec3*)(vars));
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
    Ai_Wobble(VarAt(void*, vars, 0x38), &gun, 0);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 3, &gun, NULL, 1, 10.0f, delay);
        ProbeDroid_PlaySfx_1d(pos);
    }
    return 0;
}
RE_HOOK(0x004A44F8, ProbeDroid_FollowLeader);

// 0x004A46D3: gun update while the group follow succeeds (any nonzero result)
__attribute__((noinline)) void __cdecl ProbeDroid_UpdateGun(void* vars, f32 dt)
{
    if (AiGroup_UpdateFollow(VarAt(void*, vars, 0x38)) != 0)
        Ai_UpdateGun(VarAt(void*, vars, 0x38), dt, 0, 0);
}
RE_HOOK(0x004A46D3, ProbeDroid_UpdateGun);

// 0x004A4707: picks the next wander point: a random offset (each axis +-range, clamped to range - radius (+0x44)) around
// the home position (+0x5c..+0x64) into +0x6c, or the current position when the range (+0x68) is 0; then a random move
// speed factor (+0x78 = 0.25 + |..|/128) and the state 1 (+0xe2).
__attribute__((noinline)) void __cdecl ProbeDroid_PickWanderTarget(void* vars)
{
    f32 range = VarAt(f32, vars, 0x68);
    if (range <= 0.0f) {
        VarAt(f32, vars, 0x6c) = VarAt(f32, vars, 0);
        VarAt(f32, vars, 0x70) = VarAt(f32, vars, 4);
        VarAt(f32, vars, 0x74) = VarAt(f32, vars, 8);
    } else {
        HalVec3 off;
        off.x = (((f32)(crt_rand() & 0x7f)) - 64.0f) / (64.0f / VarAt(f32, vars, 0x68));
        off.y = (((f32)(crt_rand() & 0x7f)) - 64.0f) / (64.0f / VarAt(f32, vars, 0x68));
        off.z = (((f32)(crt_rand() & 0x7f)) - 64.0f) / (64.0f / VarAt(f32, vars, 0x68));
        if (VarAt(f32, vars, 0x68) - VarAt(f32, vars, 0x44) < hal_VecLength(&off)) {
            hal_VecNormalize(&off);
            off.x = (VarAt(f32, vars, 0x68) - VarAt(f32, vars, 0x44)) * off.x;
            off.y = (VarAt(f32, vars, 0x68) - VarAt(f32, vars, 0x44)) * off.y;
            off.z = (VarAt(f32, vars, 0x68) - VarAt(f32, vars, 0x44)) * off.z;
        }
        VarAt(f32, vars, 0x6c) = VarAt(f32, vars, 0x5c) + off.x;
        VarAt(f32, vars, 0x70) = VarAt(f32, vars, 0x60) + off.y;
        VarAt(f32, vars, 0x74) = VarAt(f32, vars, 0x64) + off.z;
    }
    VarAt(f32, vars, 0x78) = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 128.0f) + 0.25));
    VarAt(u16, vars, 0xe2) = 1;
}
RE_HOOK(0x004A4707, ProbeDroid_PickWanderTarget);

// Ends the flight: state 4 (+0xe2) and the shadow block (+0x3c) is freed.
static void ProbeDroid_Land(void* vars)
{
    if (VarAt(void*, vars, 0x3c) != NULL) {
        gsys_free(VarAt(void*, vars, 0x3c));
        VarAt(void*, vars, 0x3c) = NULL;
    }
}

// 0x004A4886: movement by state (+0xe2): 0 idle (spin only), 1 flying to the wander point (+0x6c): the velocity (+0x24)
// is the direction, the probe yaws toward it by at most 15 deg/s, speed factor +0x78; arriving (within 0.5) goes idle.
// 2 / 3 dying: tumbles about the axis +0x7c at +0x88 * 5 rad/s and falls (3 first rises for +0x58 seconds, then lands);
// a target in range (Ai_FindTargetNear) or the ground ends it with state 4 (5 on a surface type that is not 0).
__attribute__((noinline)) void __cdecl ProbeDroid_UpdateMove(void* vars, f32 dt)
{
    switch (VarAt(s16, vars, 0xe2)) {
    case 1: {
        HalVec3* pos = ((HalVec3*)(vars));
        HalVec3 to = {VarAt(f32, vars, 0x6c) - pos->x, VarAt(f32, vars, 0x70) - pos->y, VarAt(f32, vars, 0x74) - pos->z};
        hal_VecNormalizeTo(((HalVec3*)(((u8*)(vars)) + 0x24)), &to);
        if (hal_VecLength(&to) <= 0.5f) {
            VarAt(u16, vars, 0xe2) = 0;
            ProbeDroid_RestartIdle(vars);
            VarAt(u32, vars, 0x24) = 0;
            VarAt(u32, vars, 0x28) = 0;
            VarAt(u32, vars, 0x2c) = 0;
        } else {
            to.y = 0.0f;
            hal_VecNormalize(&to);
            HalVec3 fwd = {VarAt(f32, vars, 0xc), 0.0f, VarAt(f32, vars, 0x14)};
            hal_VecNormalize(&fwd);
            f32 turn = -Math_Asin(hal_VecDot(&fwd, &to)) * 57.29578f;
            if (15.0 * dt < crt_fabs(turn))
                turn = (0.0f <= turn ? 1.0f : -1.0f) * 15.0f * dt;
            if (crt_fabs(turn) > 9.999999747378752e-05) {
                HalQuat q;
                hal_QuatFromUnitAxisAngle(&q, ((HalVec3*)(((u8*)(vars)) + 0x18)), turn);
                hal_QuatRotateVector(&q, ((HalVec3*)(((u8*)(vars)) + 0xc)),
                                     ((HalVec3*)(((u8*)(vars)) + 0xc)));
                Frame_Orthonormalize(((ObjFrame*)(vars)));
            }
            VarAt(f32, vars, 0x24) = VarAt(f32, vars, 0x24) * VarAt(f32, vars, 0x78);
            VarAt(f32, vars, 0x28) = VarAt(f32, vars, 0x28) * VarAt(f32, vars, 0x78);
            VarAt(f32, vars, 0x2c) = VarAt(f32, vars, 0x2c) * VarAt(f32, vars, 0x78);
            VarAt(f32, vars, 0) = VarAt(f32, vars, 0x24) * dt + VarAt(f32, vars, 0);
            VarAt(f32, vars, 4) = VarAt(f32, vars, 0x28) * dt + VarAt(f32, vars, 4);
            VarAt(f32, vars, 8) = VarAt(f32, vars, 0x2c) * dt + VarAt(f32, vars, 8);
        }
    }
        // fall through: the spin runs in states 0 and 1
    case 0:
        RadarDish_StepSpin(vars, Frame_Steps(dt));
        break;
    case 2:
    case 3: {
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, ((HalVec3*)(((u8*)(vars)) + 0x7c)),
                                  VarAt(f32, vars, 0x88) * dt * 5.0f);
        hal_QuatRotateVector(&q, ((HalVec3*)(((u8*)(vars)) + 0xc)),
                             ((HalVec3*)(((u8*)(vars)) + 0xc)));
        hal_QuatRotateVector(&q, ((HalVec3*)(((u8*)(vars)) + 0x18)),
                             ((HalVec3*)(((u8*)(vars)) + 0x18)));
        bool end = false;
        if (VarAt(s16, vars, 0xe2) == 3) {
            VarAt(f32, vars, 0x28) = 1.2f * dt + VarAt(f32, vars, 0x28);
            VarAt(f32, vars, 0x58) = VarAt(f32, vars, 0x58) - dt;
            if (!(0.0f < VarAt(f32, vars, 0x58))) {
                VarAt(u8, vars, 0xe1) = 1;
                end = true;
            }
        } else {
            VarAt(f32, vars, 0x28) = 2.2f * dt + VarAt(f32, vars, 0x28);
        }
        if (!end) {
            VarAt(f32, vars, 4) = VarAt(f32, vars, 0x28) * dt + VarAt(f32, vars, 4);
            VarAt(f32, vars, 0) = VarAt(f32, vars, 0x24) * dt + VarAt(f32, vars, 0);
            VarAt(f32, vars, 8) = VarAt(f32, vars, 0x2c) * dt + VarAt(f32, vars, 8);
            if (Ai_FindTargetNear(VarAt(void*, vars, 0x38), dt, 10) == 1) {
                end = true;
            } else {
                f32 ground = World_GetHeight(VarAt(f32, vars, 0), VarAt(f32, vars, 8), g_HeightCache, NULL);
                if (!(ground < VarAt(f32, vars, 4)))   // y grows downward: landed once below the ground height
                    return;
                VarAt(u8, vars, 0xe1) = 2;
                VarAt(f32, vars, 4) = ground;
                VarAt(u16, vars, 0xe2) =
                    ((u16)((World_GetSurfaceType(VarAt(f32, vars, 0), VarAt(f32, vars, 8), g_HeightCache) != 0) + 4));
                ProbeDroid_Land(vars);
                return;
            }
        }
        VarAt(u16, vars, 0xe2) = 4;
        ProbeDroid_Land(vars);
        break;
    }
    default: break;
    }
}
RE_HOOK(0x004A4886, ProbeDroid_UpdateMove);

s32 __cdecl Model_DrawGrowing(void* view, ModelInst* inst, ObjFrame* frame, f32 scale, f32 grow);   // object.c
static const char kProbeDroidFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ProbeDroid.c";
typedef void(__cdecl* ProbeFreeGlowsFn)(u8* glow, ModelInst* inst);   // Sfx_FreeGlows takes the instance (the annotated prototype lists one)

// Random unit-ish vector for the tumble axis (+0x7c): components in [-1, 1), drawn again while the vector is zero.
static inline __attribute__((always_inline)) void ProbeDroid_RandomSpinAxis(void* vars)
{
    do {
        VarAt(f32, vars, 0x7c) = Obj_RandSigned(64.0f);
        VarAt(f32, vars, 0x80) = Obj_RandSigned(64.0f);
        VarAt(f32, vars, 0x84) = Obj_RandSigned(64.0f);
        f32 len = hal_VecLength((HalVec3*)((u8*)vars + 0x7c));
        if (len < 0.0f || len > 0.0f)
            break;
    } while (1);
    hal_VecNormalize((HalVec3*)((u8*)vars + 0x7c));
    VarAt(f32, vars, 0x88) = Obj_RandSigned(0.355555564f);
}

#ifdef RE_ENHANCEMENTS
// The shadow is laid out along the droid's forward axis (Shadow_ConformToTerrain), so in the original it turns, shrinks and
// flips on the ground while the shot droid tumbles. Here it keeps the heading the droid had when it was hit: forward x and z
// and the up axis's y (it only ever turned about the vertical) are kept in the wander target (+0x6c..+0x74), which only the
// living states 0 and 1 use.
static void ProbeDroid_KeepShadowHeading(void* vars)
{
    if (VarAt(s16, vars, 0xe2) > 1)
        return;
    VarAt(f32, vars, 0x6c) = VarAt(f32, vars, 0x0c);
    VarAt(f32, vars, 0x70) = VarAt(f32, vars, 0x1c);
    VarAt(f32, vars, 0x74) = VarAt(f32, vars, 0x14);
}

static ObjFrame* ProbeDroid_ShadowFrame(void* vars, ObjFrame* kept)
{
    const s16 state = VarAt(s16, vars, 0xe2);
    if (state != 2 && state != 3)
        return (ObjFrame*)vars;
    kept->pos = ((ObjFrame*)vars)->pos;
    kept->fwd = (HalVec3){VarAt(f32, vars, 0x6c), 0.0f, VarAt(f32, vars, 0x74)};
    kept->up = (HalVec3){0.0f, VarAt(f32, vars, 0x70), 0.0f};
    return kept;
}
#endif

// 0x004A2FD0: probe droid (actor type with model "probe_droid"). Vars (see the ProbeDroid_* helpers): +0x30 ModelInst*,
// +0x34 actor record, +0x38 AiRec*, +0x3c shadow, +0x40 model scale, +0x44 radius, +0x48 hover phase / scale, +0x54 / +0x58
// idle timer / limit, +0x5c home, +0x68 wander range, +0x6c wander target, +0x78 speed factor, +0x7c / +0x88 tumble axis /
// rate, +0x8c / +0x8e / +0x90 / +0x92 list nodes (0xffff = none), +0x94 s32 frames out of sight, +0x98 sound emitter,
// +0xdc hum timer, +0xe0 loop sound running, +0xe1 landing kind (0 ground, 1 pad?, 2 surface), +0xe2 s16 state (0 idle,
// 1 flying, 2 / 3 dying, 4 crashed, 5 crashed in water), +0xe4 glows. Always returns 1.
// Messages: 1 create (only), 2 destroy, 3 update, 4 draw, 5 hit, 6 collision (data: u16 other object id, byte +2 is set
// to tell the sender it was handled).
s32 __cdecl ProbeDroid_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        vars = gsys_malloc(0x11c, 0);
        obj->mem = vars;
        if (vars == NULL)
            Assert_Fail("droid!=NULL", kProbeDroidFile, 0x223);
        VarAt(u8*, vars, 0x34) = a;
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("probe_droid");
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("droid->inst != NULL", kProbeDroidFile, 0x228);
        *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = RE_ADDR(0x005FE98C);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
        VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
        VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
        VarAt(u32, vars, 0x2c) = 0x38d1b717;
        VarAt(u32, vars, 0x28) = 0x38d1b717;
        VarAt(u32, vars, 0x24) = 0x38d1b717;
        VarAt(f32, vars, 0x40) = *(f32*)(a + 0x28);
        if (*(f32*)(a + 0x2c) > VarAt(f32, vars, 0x40))
            VarAt(f32, vars, 0x40) = *(f32*)(a + 0x2c);
        if (*(f32*)(a + 0x30) > VarAt(f32, vars, 0x40))
            VarAt(f32, vars, 0x40) = *(f32*)(a + 0x30);
        Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x40));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        s32 side = *(s32*)(a + 0x90);
        VarAt(u16, vars, 0x8e) = List_Insert(g_ObjLists[side != 1 ? 0 : 5], obj);
        if (*(s32*)(a + 0x94) != 0)
            VarAt(u16, vars, 0x90) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
        else
            VarAt(u16, vars, 0x90) = 0xffff;
        VarAt(u16, vars, 0x8c) = List_Insert(g_ObjLists[14], obj);
        VarAt(u16, vars, 0x92) = List_Insert(g_ObjLists[0x19 - (side != 1)], obj);
        VarAt(u32, vars, 0x48) = 0x3f800000;
        VarAt(u32, vars, 0x4c) = 0;
        VarAt(u32, vars, 0x94) = 0;
        VarAt(f32, vars, 0x44) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(f32, vars, 0x40);
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)ProbeDroid_OnAiReset, NULL);
        const char* pathName = (const char*)a + *(s32*)(a + 0x8c);
        u8* link = NULL;
        if (pathName[0] != '-')
            link = Actor_Find(pathName);
        if (link != NULL) {                              // wanders around the area of the linked actor
            VarAt(f32, vars, 0x5c) = *(f32*)(link + 0x10);
            VarAt(f32, vars, 0x60) = *(f32*)(link + 0x14);
            VarAt(f32, vars, 0x64) = *(f32*)(link + 0x18);
            VarAt(f32, vars, 0x68) = *(f32*)(link + 0x1c) - VarAt(f32, vars, 0x44);
            if (VarAt(f32, vars, 0x68) < 0.0f)
                VarAt(u32, vars, 0x68) = 0;
        } else {                                         // no (valid) link: around its own position
            VarAt(f32, vars, 0x5c) = VarAt(f32, vars, 0);
            VarAt(f32, vars, 0x60) = VarAt(f32, vars, 4);
            VarAt(f32, vars, 0x64) = VarAt(f32, vars, 8);
            VarAt(u32, vars, 0x68) = 0x3f800000;
        }
        VarAt(void*, vars, 0x3c) = Shadow_Create(0.2f, 0.2f, 10);
        VarAt(f32, VarAt(u8*, vars, 0x3c), 0x14) = 7.0f;
        VarAt(f32, VarAt(u8*, vars, 0x3c), 0x10) = 0.2f;
        ProbeDroid_StartLoopSfx_1e(vars);
        VarAt(u8, vars, 0xe0) = 1;
        VarAt(u32, vars, 0xdc) = 0;
        Sfx_AttachCraftGlows((u8*)vars + 0xe4, VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_DESTROY: {
        u8* a;
        if (VarAt(u8, vars, 0xe0) == 1)
            sndRemoveEmitter((u8*)vars + 0x98);
        if (VarAt(void*, vars, 0x3c) != NULL)
            gsys_free(VarAt(void*, vars, 0x3c));
        a = VarAt(u8*, vars, 0x34);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), VarAt(s16, vars, 0xe2) > 1, a, 0, (s32*)(a + 0x70));
        ((ProbeFreeGlowsFn)Sfx_FreeGlows)((u8*)vars + 0xe4, VarAt(ModelInst*, vars, 0x30));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
        switch (VarAt(s16, vars, 0xe2)) {
        case 0:
            VarAt(f32, vars, 0x54) = VarAt(f32, vars, 0x54) + dt;
            if (!(VarAt(f32, vars, 0x54) < VarAt(f32, vars, 0x58)))   // idle time over: pick a new wander point
                ProbeDroid_PickWanderTarget(vars);
            ProbeDroid_UpdateMove(vars, dt);
            ProbeDroid_SelectTarget(vars, dt);
            ProbeDroid_UpdateGun(vars, dt);
            break;
        case 1:
            ProbeDroid_UpdateMove(vars, dt);
            ProbeDroid_PlaySfx_1c(vars, dt);
            ProbeDroid_SelectTarget(vars, dt);
            ProbeDroid_UpdateGun(vars, dt);
            break;
        case 2:
        case 3:
            ProbeDroid_UpdateMove(vars, dt);
            break;
        case 4: {                                         // crashed on the ground
            if (VarAt(u8, vars, 0xe1) != 0) {
                s32 pieces = crt_rand() % 3 + 2;
                for (s32 i = 0; i < pieces; i++) {
                    HalVec3 pos, vel;
                    if (VarAt(u8, vars, 0xe1) == 2)
                        Sfx_RandomConeDir(&pos, &vel, VarAt(f32, vars, 0x44) / 2.0f, 0x1e, 0, 0);
                    else
                        Sfx_RandomConeDir(&pos, &vel, VarAt(f32, vars, 0x44) / 2.0f, 0x5a, 0, 0);
                    pos.x = pos.x + VarAt(f32, vars, 0);
                    pos.y = pos.y + VarAt(f32, vars, 4);
                    pos.z = pos.z + VarAt(f32, vars, 8);
                    Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
                    Sfx_SpawnDebris(&pos, &vel, 60.0f, 0.8f, 0.3f);
                }
                if (VarAt(u8, vars, 0xe1) == 2)
                    Sfx_SpawnFlashDefault((HalVec3*)vars, NULL, NULL, 0.5f, 1.0f);
            }
            Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x44) * 4.0f);
            Shockwave_Spawn((HalVec3*)vars);
            ProbeDroid_PlaySfx_24((HalVec3*)vars);
            Obj_Delete(obj->id);
            return 1;
        }
        case 5: {                                         // crashed into water
            s32 pieces = crt_rand() % 3 + 3;
            for (s32 i = 0; i < pieces; i++) {
                HalVec3 pos, vel;
                Sfx_RandomConeDir(&pos, &vel, VarAt(f32, vars, 0x44) / 2.0f, 0x50, 0, 0);
                pos.x = pos.x + VarAt(f32, vars, 0);
                pos.y = pos.y + VarAt(f32, vars, 4);
                pos.z = pos.z + VarAt(f32, vars, 8);
                Sfx_RandomRange(&vel.x, 1.0f, 2.5f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(80.0f)) + 0.5));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 20.0));
                Sfx_SpawnDebris(&pos, &vel, spin, life, scale);
                Sfx_SpawnSmokePuff(&pos, 0.05f, 0.2f);
            }
            Sfx_SpawnWaterSplash((HalVec3*)vars, 0.05f, 0.8f, 0.8f, 1.0f, 1.0f);
            Shockwave_Spawn((HalVec3*)vars);
            ProbeDroid_PlaySfx_73((HalVec3*)vars);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u32, vars, 0x94) = 0;
        } else {
            VarAt(s32, vars, 0x94) = VarAt(s32, vars, 0x94) + g_FrameTicks;
            if (VarAt(s32, vars, 0x94) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        if (VarAt(u8, vars, 0xe4) != 0xff)
            Sfx_AnimateGlows((u8*)vars + 0xe4, VarAt(ModelInst*, vars, 0x30), *(f32*)data);
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        HalVec3 saved;
        saved.x = VarAt(f32, vars, 0);
        saved.y = VarAt(f32, vars, 4);
        saved.z = VarAt(f32, vars, 8);
        VarAt(f32, vars, 4) = (VarAt(f32, vars, 0x48) - 0.5f) * -0.08f + VarAt(f32, vars, 4);   // bobbing
        if (Model_DrawGrowing(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, *(f32*)(VarAt(u8*, vars, 0x34) + 0x28), 0.02f) != 0 &&
            VarAt(u8, vars, 0xe4) != 0xff)
            Sfx_DrawGlows((u8*)vars + 0xe4, VarAt(ModelInst*, vars, 0x30), (u8*)data);
        VarAt(f32, vars, 0) = saved.x;
        VarAt(f32, vars, 4) = saved.y;
        VarAt(f32, vars, 8) = saved.z;
        if (VarAt(void*, vars, 0x3c) != NULL) {
#ifdef RE_ENHANCEMENTS
            ObjFrame kept;
            Shadow_Draw(args[2], args[0], ProbeDroid_ShadowFrame(vars, &kept), VarAt(void*, vars, 0x3c));
#else
            Shadow_Draw(args[2], args[0], (ObjFrame*)vars, VarAt(void*, vars, 0x3c));
#endif
        }
        if (VarAt(u8, vars, 0xe0) == 1)
            snd3d_SetEmitter((u8*)vars + 0x98, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x6e);
        break;
    }
    case 6: {
        u16* other = (u16*)data;
        if (VarAt(s16, vars, 0xe2) != 2 && *other != 0xffff) {
            ObjFrame* of = Obj_GetFrame(*other);
            VarAt(f32, vars, 0x24) = VarAt(f32, vars, 0) - of->pos.x;
            VarAt(f32, vars, 0x28) = VarAt(f32, vars, 4) - of->pos.y;
            VarAt(f32, vars, 0x2c) = VarAt(f32, vars, 8) - of->pos.z;
            hal_VecNormalize((HalVec3*)((u8*)vars + 0x24));
            VarAt(f32, vars, 0x24) = VarAt(f32, vars, 0x24) * 1.5f;
            VarAt(f32, vars, 0x28) = VarAt(f32, vars, 0x28) * 1.5f;
            VarAt(f32, vars, 0x2c) = VarAt(f32, vars, 0x2c) * 1.5f;
#ifdef RE_ENHANCEMENTS
            ProbeDroid_KeepShadowHeading(vars);
#endif
            VarAt(s16, vars, 0xe2) = 2;
            ProbeDroid_RandomSpinAxis(vars);
            Explosion_Spawn((HalVec3*)vars, 0.5f);
            ProbeDroid_PlaySfx_4f((HalVec3*)vars);
            u8* a = VarAt(u8*, vars, 0x34);
            if (*(s32*)(a + g_Difficulty * 4 + 0x6c) > 0) {
                *(s32*)(a + g_Difficulty * 4 + 0x6c) = 0;
                Node_Remove(VarAt(u16, vars, 0x8c), obj);
                Node_Remove(VarAt(u16, vars, 0x92), obj);
                Node_Remove(VarAt(u16, vars, 0x8e), obj);
                if (VarAt(u16, vars, 0x90) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x90), obj);
                List_Insert(g_ObjLists[10], obj);
                a = VarAt(u8*, vars, 0x34);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Obj_SetFlag10(obj);
            }
            ObjHitMsg hit;                                // a fatal hit (type 7, 50 damage) for the other object
            hit.sourceId = -1;
            hit.unk_02 = 0xffff;
            hit.type = 7;
            hit.damage = 0x32;
            hit.pos = NULL;
            msg_SendToList(*other, 5, &hit);
        }
        *((u8*)data + 2) = 1;
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) > 0) {
            Sfx_SpawnImpactByType((u8*)data);
            ProbeDroid_PlaySfx_2a((HalVec3*)vars);
            if (Ai_SubHealth(VarAt(AiRec*, vars, 0x38), hit->damage) <= 0) {
                if (hit->pos != NULL) {                   // knocked along the projectile's velocity
                    VarAt(f32, vars, 0x24) = hit->pos[3] * 1.5f;
                    VarAt(f32, vars, 0x28) = hit->pos[4] * 1.5f;
                    VarAt(f32, vars, 0x2c) = hit->pos[5] * 1.5f;
                }
#ifdef RE_ENHANCEMENTS
                ProbeDroid_KeepShadowHeading(vars);
#endif
                ProbeDroid_RandomSpinAxis(vars);
                if (VarAt(u8, vars, 0xe0) == 1) {
                    VarAt(u8, vars, 0xe0) = 0;
                    sndRemoveEmitter((u8*)vars + 0x98);
                }
                if (hit->type != 0xc) {
                    switch (crt_rand() & 3) {
                    case 0: {                             // blows up on the spot
                        HalVec3 dir;
                        VarAt(s16, vars, 0xe2) = 4;
                        VarAt(u8, vars, 0xe1) = (u8)(crt_rand() & 1);
                        Sfx_RandomDirFromCamera(NULL, &dir, 0.0f, 0, 5, 1);
                        Sfx_SpawnExplosionFlash(1, (HalVec3*)vars, &dir, NULL, 0.1f, 0.5f, 0.1f, 1.0f);
                        break;
                    }
                    case 1:                               // rises briefly, then falls
                        VarAt(s16, vars, 0xe2) = 3;
                        VarAt(f32, vars, 0x24) = VarAt(f32, vars, 0x24) * 1.5f;
                        VarAt(f32, vars, 0x28) = VarAt(f32, vars, 0x28) * 1.5f;
                        VarAt(f32, vars, 0x2c) = VarAt(f32, vars, 0x2c) * 1.5f;
                        VarAt(f32, vars, 0x58) = 0.5f;
                        Explosion_SpawnSmall((HalVec3*)vars);
                        ProbeDroid_PlaySfx_24((HalVec3*)vars);
                        break;
                    case 2:                               // falls smoking
                        VarAt(s16, vars, 0xe2) = 2;
                        Explosion_SpawnSmall((HalVec3*)vars);
                        ProbeDroid_PlaySfx_24((HalVec3*)vars);
                        Sfx_SpawnSmokeEmitter((HalVec3*)vars, obj->id, 1.5f, 0.7f, 1.2f, 1.0f);
                        break;
                    case 3:                               // falls burning
                        VarAt(s16, vars, 0xe2) = 2;
                        Explosion_SpawnSmall((HalVec3*)vars);
                        ProbeDroid_PlaySfx_24((HalVec3*)vars);
                        Sfx_SpawnFireEmitter((HalVec3*)vars, obj->id, 1.5f, 0.4f, 1.2f, 1.0f);
                        break;
                    default: break;
                    }
                } else {
                    VarAt(s16, vars, 0xe2) = 2;
                    ProbeDroid_PlaySfx_24((HalVec3*)vars);
                }
                Node_Remove(VarAt(u16, vars, 0x8c), obj);
                Node_Remove(VarAt(u16, vars, 0x92), obj);
                Node_Remove(VarAt(u16, vars, 0x8e), obj);
                if (VarAt(u16, vars, 0x90) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x90), obj);
                List_Insert(g_ObjLists[10], obj);
                u8* a = VarAt(u8*, vars, 0x34);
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
    default: break;
    }
    return 1;
}
RE_HOOK(0x004A2FD0, ProbeDroid_Handler);
