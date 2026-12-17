// Object type Atpt (original src/Objects/ATPT.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"
#ifndef g_CurrentLevel
#define g_CurrentLevel RE_GLOBAL(0x00704264, u32)
#endif

// 0x00491FDD: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Atpt_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x00491FDD, Atpt_PlaySfx_21);

// 0x00492005: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl Atpt_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x00492005, Atpt_PlaySfx_2a);

// 0x00492155: one-shot positional sound 0x62
__attribute__((noinline)) void __cdecl Atpt_PlaySfx_62(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 12.0f, 0.3f, 0x62, 0x78, 0x28);
}
RE_HOOK(0x00492155, Atpt_PlaySfx_62);

// 0x0049217D: one-shot positional sound 99
__attribute__((noinline)) void __cdecl Atpt_PlaySfx_63(HalVec3* pos)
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
__attribute__((noinline)) void __cdecl Atpt_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt(u8*, vars, 0x34);
    if (Ai_SelectTarget(VarAt(void*, vars, 0x38), *(s32*)(actor + 0xac), *(s32*)(actor + 0xb0), dt) != 0)
        VarAt(u16, vars, 0x6c) = 1;
}
RE_HOOK(0x004922BB, Atpt_SelectTarget);

// 0x00492914: hit flash timer (+0x5c) and its ramp (+0x60)
__attribute__((noinline)) void __cdecl Atpt_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt(f32, vars, 0x5c), &VarAt(f32, vars, 0x60), dt);
}
RE_HOOK(0x00492914, Atpt_UpdateTimers);

// 0x0049230A: formation following (pitch +0x68, yaw +0x64); returns 1 when the group code moved the walker
__attribute__((noinline)) u8 __cdecl Atpt_UpdateFollowLeader(void* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt(f32, vars, 0x68), VarAt(f32, vars, 0x64));
        if (AiGroup_UpdateFollow(VarAt(void*, vars, 0x38)) == 1)
            followed = 1;
        memcpy(vars, saved, sizeof saved);
    }
    return followed;
}
RE_HOOK(0x0049230A, Atpt_UpdateFollowLeader);

// Parameter block of message 10 sent to a freshly fired walker shell (see ATAT.c).
typedef struct PtShotInit PtShotInit;
struct PtShotInit {
    u16 field_00;
    u16 leader;
    u8  pad_04[8];
    f32 field_0c;
    f32 field_10;
};

// 0x004921A5: AI gun callback. Locator "a_b" with sub index `which`; which 0 re-arms the aim and clears +0x5c.
// Fires weapon type 4. Always returns 0.
__attribute__((noinline)) s32 __cdecl Atpt_AimGun(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {2.0f, 2.0f, 2.0f};
    void* vars = obj->mem;
    ObjFrame gun;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), which, &gun, NULL, 0);
    if (which == 0) {
        Ai_SetGunTarget(VarAt(void*, vars, 0x38), 1.0f / 15.0f, 0);
        VarAt(u32, vars, 0x5c) = 0;
    }
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 0, NULL) == 1) {
        PtShotInit init;
        init.field_00 = 0;
        init.leader = AiGroup_GetLeader(VarAt(void*, vars, 0x38));
        init.field_0c = 5.0f;
        init.field_10 = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xd8);
        u16 shot = Ai_FireWeapon(VarAt(void*, vars, 0x38), 4, &gun, kSpread, 1, 10.0f, -1.0f);
        msg_SendToList(shot, 10, &init);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 20.0f, 0.4f, 0xd, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x004921A5, Atpt_AimGun);

// 0x0049202D: walk cycle clock for clip +0x84 (0..2; others do nothing): phase +0x70, length +0xa0, wrap +0x9c,
// event cursor s16 +0x78, next event time +0x74. Events alternate sounds 0x62 / 0x63.
__attribute__((noinline)) void __cdecl Atpt_AdvanceAnim(void* vars, f32 dt, u8 hold)
{
    const f32* times;
    const s8* actions;
    switch (VarAt(s16, vars, 0x84)) {
    case 0: times = ((const f32*)(RE_ADDR(0x005FCCE0))); actions = ((const s8*)(RE_ADDR(0x005FCCF4))); break;
    case 1: times = ((const f32*)(RE_ADDR(0x005FCCF8))); actions = ((const s8*)(RE_ADDR(0x005FCD08))); break;
    case 2: times = ((const f32*)(RE_ADDR(0x005FCD10))); actions = ((const s8*)(RE_ADDR(0x0064C3B0))); break;
    default: return;
    }
    Obj_AdvanceAnim(s16, vars, dt, hold, 0x70, 0xa0, 0x9c, 0x78, 0x74, times, actions, Atpt_PlaySfx_62, Atpt_PlaySfx_63);
}
RE_HOOK(0x0049202D, Atpt_AdvanceAnim);

static const char kAtptFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";

// 0x004929A9: starts the clip requested in +0xb3 (1: clip 2, 2: clip 1 and cursor +0x9c cleared, 3: clip 0; other values
// do nothing but the old animation is already freed); same scheme as Atst_SwitchAnim with the clip table at +0x88.
__attribute__((noinline)) void __cdecl Atpt_SwitchAnim(void* vars)
{
    asys_DisableTrack(VarAt(s32, vars, 0x98));
    asys_Free(VarAt(s32, vars, 0x94));
    switch (VarAt(u8, vars, 0xb3)) {
    case 1:
        VarAt(s16, vars, 0x84) = 2;
        VarAt(f32, vars, 0xa0) = 1.0f / (VarAt(f32, vars, 0xa0) * VarAt(f32, vars, 0xa4));
        VarAt(f32, vars, 0xa4) = 0.14399999380111694f / VarAt(f32, vars, 0x54);
        break;
    case 2:
        VarAt(u32, vars, 0x9c) = 0;
        VarAt(s16, vars, 0x84) = 1;
        VarAt(f32, vars, 0xa0) = 1.0f / (VarAt(f32, vars, 0xa0) * VarAt(f32, vars, 0xa4));
        VarAt(f32, vars, 0xa4) = 0.07499999552965164f / VarAt(f32, vars, 0x54);
        break;
    case 3:
        VarAt(s16, vars, 0x84) = 0;
        VarAt(f32, vars, 0xa0) = 1.0f / (VarAt(f32, vars, 0xa0) * VarAt(f32, vars, 0xa4));
        VarAt(f32, vars, 0xa4) = 0.05999999865889549f / VarAt(f32, vars, 0x54);
        break;
    default:
        return;
    }
    VarAt(f32, vars, 0xa0) = 1.0f / (VarAt(f32, vars, 0xa0) * VarAt(f32, vars, 0xa4));
    VarAt(s32, vars, 0x94) = asys_Create(VarAt(void*, VarAt(u8*, vars, 0x30), 0x18),
                                         VarAt(void*, vars, 0x88 + VarAt(s16, vars, 0x84) * 4));
    if (VarAt(s32, vars, 0x94) == 0)
        Assert_Fail("atpt->AnimationObjectHandle != 0", kAtptFile, 0x278);
    VarAt(s32, vars, 0x98) = asys_EnableTrack(VarAt(s32, vars, 0x94), 0);
    if (VarAt(s32, vars, 0x98) == 0)
        Assert_Fail("atpt->AnimationHandle != 0", kAtptFile, 0x27a);
    asys_SetLength(VarAt(s32, vars, 0x94), VarAt(f32, vars, 0xa0));
    Atpt_AdvanceAnim(vars, 10.0f, 1);
    VarAt(u8, vars, 0xb3) = 0;
}
RE_HOOK(0x004929A9, Atpt_SwitchAnim);

// 0x004906C0: level reset hook, clears the type's static state word
#define g_AtptLevelState RE_GLOBAL(0x0064C3AC, u32)
void __cdecl Atpt_ResetLevel() { g_AtptLevelState = 0; }
RE_HOOK(0x004906C0, Atpt_ResetLevel);

// ---- round 4 ---------------------------------------------------------------------------------------------------

// 0x00491E4F: AI reset callback (same shape as Atst_OnAiReset). A dead walker gets state word +0x6c = 3. A live one:
// state 0, flash timer +0x5c = 1 / +0x60 = 0, +0x6e = 0, turn rate +0x58 = actor +0xbc[difficulty] * 10 (asserted > 0).
__attribute__((noinline)) void __cdecl Atpt_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    if (Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)),
                      VarAt(void*, vars, 0x34)) < 1) {
        VarAt(s16, vars, 0x6c) = 3;
        return;
    }
    u8* actor = VarAt(u8*, vars, 0x34);
    VarAt(s16, vars, 0x6c) = 0;
    VarAt(f32, vars, 0x5c) = 1.0f;
    VarAt(f32, vars, 0x60) = 0.0f;
    VarAt(s16, vars, 0x6e) = 0;
    VarAt(u32, vars, 0x58) = *(u32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xbc);
    VarAt(f32, vars, 0x58) = VarAt(f32, vars, 0x58) * 10.0f;
    if (VarAt(f32, vars, 0x58) <= 0.0f)
        Assert_Fail("atpt->TrackingSpeed > 0.0f", kAtptFile, 0xd4);
    u8* a2 = VarAt(u8*, vars, 0x34);
    Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(a2 + g_Difficulty * 4 + 0xb4), *(f32*)(a2 + g_Difficulty * 4 + 0xb8),
                  *(f32*)(a2 + g_Difficulty * 4 + 0xc0), *(f32*)(a2 + g_Difficulty * 4 + 0xc4));
    Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(actor + 0xc8), *(s32*)(actor + 0xcc), *(s32*)(actor + 0xd0),
                *(s32*)(actor + 0xd4), ((void*)(Atpt_AimGun)), 0, 10.0f, 15.0f, 0);
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xa0));
}
RE_HOOK(0x00491E4F, Atpt_OnAiReset);

// 0x004923B1: per-frame turning (see Atst_UpdateMove). +0x64 yaw, +0x68 pitch, both clamped to +-25 degrees, +0x58 turn
// rate. With a formation the walker steers (AiMove_SteerToward, 10 units) toward the leader and aims at the point
// offset by a model-scale dependent vector (the gun muzzle, relative to the body); at most rate*dt degrees per frame.
// Without a formation the tilt eases back to straight ahead at dt*30*rate.
__attribute__((noinline)) void __cdecl Atpt_UpdateMove(void* vars, f32 dt)
{
    static HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FCCC0)));   // (0, 0, 1)
    if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1 && AiGroup_UpdateFormation(VarAt(void*, vars, 0x38)) == 1) {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(VarAt(void*, vars, 0x38), leaderBuf);
        HalVec3 steer;
        AiMove_SteerToward(vars, leader, 10.0f, &steer.x);
        HalMatrix m, inv;
        Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local, dir, cur;
        hal_MtxTransformPoint(&inv, &steer, &local);
        local.x = -0.03391199931502342f * VarAt(f32, vars, 0x54) + local.x;
        local.y = 13.614700317382812f * VarAt(f32, vars, 0x54) + local.y;
        local.z = -6.708089828491211f * VarAt(f32, vars, 0x54) + local.z;
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, VarAt(f32, vars, 0x68));
        hal_MtxRotateY(&m, VarAt(f32, vars, 0x64));
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (!(angle > 0.001f))
            return;
        if (VarAt(f32, vars, 0x58) * dt < angle)
            angle = VarAt(f32, vars, 0x58) * dt;
        HalVec3 axis;
        hal_VecCross(&axis, &cur, &dir);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Atpt_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        VarAt(f32, vars, 0x64) = angle;
        VarAt(f32, vars, 0x68) = Atpt_SignedAnglePitch(kForward, &axis);
        if (VarAt(f32, vars, 0x64) > 25.0f)
            VarAt(f32, vars, 0x64) = 25.0f;
        else if (VarAt(f32, vars, 0x64) < -25.0f)
            VarAt(f32, vars, 0x64) = -25.0f;
        if (VarAt(f32, vars, 0x68) > 25.0f)
            VarAt(f32, vars, 0x68) = 25.0f;
        else if (VarAt(f32, vars, 0x68) < -25.0f)
            VarAt(f32, vars, 0x68) = -25.0f;
    } else {
        HalMatrix m;
        hal_MtxSetRotX(&m, VarAt(f32, vars, 0x68));
        hal_MtxRotateY(&m, VarAt(f32, vars, 0x64));
        HalVec3 cur, axis, dir;
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(kForward, &cur)) * 57.29578f;
        if (!(angle > 0.001f))
            return;
        if (dt * 30.0f * VarAt(f32, vars, 0x58) < angle)
            angle = dt * 30.0f * VarAt(f32, vars, 0x58);
        hal_VecCross(&axis, &cur, kForward);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Atpt_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        VarAt(f32, vars, 0x64) = angle;
        VarAt(f32, vars, 0x68) = Atpt_SignedAnglePitch(kForward, &axis);
    }
}
RE_HOOK(0x004923B1, Atpt_UpdateMove);

// 0x00490554: smoke/dust puff at the walker's feet: a short lived (1.5 s) downward drifting emitter, coloured by the
// surface under it (0x7040e0 over land, 0x704080 otherwise).
__attribute__((noinline)) void __cdecl Atpt_SpawnEffects(void* vars)
{
    ObjEmitterParams p;
    memset(&p, 0, sizeof p);
    const f32 sizeStartScale = 1.5f, sizeEndScale = 2.25f;
    p.radius = 5.0f;
    p.pos[0] = VarAt(f32, vars, 0);
    p.pos[1] = VarAt(f32, vars, 4);
    p.pos[2] = VarAt(f32, vars, 8);
    p.vel[0] = 0.0f; p.vel[1] = -2.0f; p.vel[2] = 0.0f;
    p.speedVar = 0.0f;
    p.dir[0] = 0.0f; p.dir[1] = 0.0f; p.dir[2] = 1.0f;
    p.side[0] = 1.0f; p.side[1] = 0.0f; p.side[2] = 0.0f;
    p.spawnRadius = 0.1f;
    p.spreadDir = 0;
    p.spreadSide = 0;
    p.rate = 16.0f;
    p.rateVar = 0.0f;
    p.rateDecay = 0.0f;
    p.life = 1.5f;
    p.lifeVar = 0.0f;
    p.drag = 0.8f;
    p.unk58 = 1.0f;
    p.unk5c = 0.0f;
    p.frames = g_ParticleSprites + 0xe;
    p.numFrames = 1;
    p.colors = World_GetSurfaceType(VarAt(f32, vars, 0), VarAt(f32, vars, 8), g_HeightCache) == 0
                   ? ((u32*)(RE_ADDR(0x007040E0)))
                   : ((u32*)(RE_ADDR(0x00704080)));
    p.numColors = 16;
    p.sizeStart = ((u16)(((s32)(256.0f * sizeStartScale))));
    p.sizeEnd = ((u16)(((s32)(256.0f * sizeEndScale))));
    p.maxParticles = 8;
    p.meshFlags = 0x9000000;
    p.flags = 1;
    Particle_CreateEmitter(&p);
}
RE_HOOK(0x00490554, Atpt_SpawnEffects);

// ---- round 9: the message handler ---------------------------------------------------------------------------------

void* AnimSystem_Load(char* name);   // src/main/misc.c
#define g_AtptSpeechTime RE_GLOBAL(0x0064C3AC, f32)     // same word as g_AtptLevelState: mission time before the next "hit" speech

// 0x004906CF: message handler of the Imperial all-terrain personnel transport walker (AT-PT).
// Vars: +0x34 actor, +0x38 AI, +0x3c/+0x40 gun and barrel nodes (infos +0x44/+0x48), +0x4c shadow, +0x50 draw radius,
// +0x54 scale, +0x6c state (0 new, 1 walking, 2 dying, 3 dead), +0x84 clip, +0x94/+0x98 animation + track handles,
// +0x7a/+0x7c/+0x80/+0x82 object list nodes, +0xb4 frames out of sight.
s32 __cdecl Atpt_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        u8* a = (u8*)data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        if (obj->flags & 1)
            Assert_Fail("sizeof(ATPT_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kAtptFile, 0x29c);
        if (!(obj->flags & 0x20)) {
            VarAt(u8*, vars, 0x34) = a;
            VarAt(u32, vars, 0) = *(u32*)(a + 0x10);
            VarAt(u32, vars, 4) = *(u32*)(a + 0x14);
            VarAt(u32, vars, 8) = *(u32*)(a + 0x18);
            pathName = (const char*)a + *(s32*)(a + 0x8c);
        } else {
            a = (u8*)alt->clone;
            VarAt(u8*, vars, 0x34) = a;
            if (((u8*)alt->appearObj)[2] == 3) {            // appears at a point actor: its position and the generator's name
                memcpy(vars, alt->appearPos, 12);
                pathName = alt->name;
            } else {
                VarAt(u32, vars, 0) = 0;
                VarAt(u32, vars, 4) = 0;
                VarAt(u32, vars, 8) = 0;
                pathName = "-";
            }
        }
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("atpt_imp");
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("atpt->inst != NULL", kAtptFile, 0x2bb);
        *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = RE_ADDR(0x005FCCB0);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        f32 inv = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(f32, vars, 0x54) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0x7a) = List_Insert(g_ObjLists[14], obj);
        s32 cls = *(s32*)(a + 0xa0);
        VarAt(u16, vars, 0x7c) = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
        VarAt(void*, vars, 0x3c) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "rohr_tra", (void**)((u8*)vars + 0x44));
        if (VarAt(void*, vars, 0x3c) == NULL)
            Assert_Fail("atpt->tnode_Guns != NULL", kAtptFile, 0x2d4);
        VarAt(void*, vars, 0x40) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "barrel_t", (void**)((u8*)vars + 0x48));
        if (VarAt(void*, vars, 0x40) == NULL)
            Assert_Fail("atpt->tnode_Barrels != NULL", kAtptFile, 0x2d6);
        VarAt(u16, vars, 0x80) = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (*(s32*)(a + 0xa8) != 0)
            VarAt(u16, vars, 0x82) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            VarAt(u16, vars, 0x82) = 0xffff;
        VarAt(f32, vars, 0x50) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(f32, vars, 0x54);
        VarAt(u32, vars, 0x64) = 0;
        VarAt(u32, vars, 0x68) = 0;
        VarAt(u32, vars, 0xb4) = 0;
        VarAt(void*, vars, 0x4c) = Shadow_Create(6.0f * VarAt(f32, vars, 0x54), 10.0f * VarAt(f32, vars, 0x54), 0xa);
        VarAt(u32, VarAt(u8*, vars, 0x4c), 0x14) = 0x3f800000;
        VarAt(f32, VarAt(u8*, vars, 0x4c), 4) = 0.0f * VarAt(f32, vars, 0x54);
        VarAt(u32, VarAt(u8*, vars, 0x4c), 0x10) = 0;
        VarAt(u32, VarAt(u8*, vars, 0x4c), 0x18) = 0x3f19999a;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)Atpt_OnAiReset, (u16)msg != 1 ? (u8*)data : NULL);
        if (pathName[0] != '-') {
            u8* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("Spline != NULL", kAtptFile, 0x2f6);
            u8* act = VarAt(u8*, vars, 0x34);
            AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), link, *(f32*)(act + 0x90), *(f32*)(act + 0x9c),
                              *(u32*)(act + 0x94), *(u32*)(act + 0x98), 0);
            AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 0x17, 0);
        }
        VarAt(s16, vars, 0x84) = 0;
        VarAt(f32, vars, 0xa4) = 0.05999999865889549f / VarAt(f32, vars, 0x54);
        VarAt(u32, vars, 0x70) = 0;
        VarAt(u32, vars, 0x74) = *(u32*)RE_ADDR(0x005FCCE0);         // first event time of the walk clip
        VarAt(u16, vars, 0x78) = 0;
        VarAt(u8, vars, 0xb3) = 0;
        VarAt(void*, vars, 0x88) = AnimSystem_Load("reb_stuff/atpt_walk");
        if (VarAt(void*, vars, 0x88) == NULL)
            Assert_Fail("atpt->AnimationData[ANIM_TYPE_WALK] != NULL", kAtptFile, 0x305);
        VarAt(void*, vars, 0x8c) = AnimSystem_Load("reb_stuff/atpt_start");
        if (VarAt(void*, vars, 0x8c) == NULL)
            Assert_Fail("atpt->AnimationData[ANIM_TYPE_START] != NULL", kAtptFile, 0x307);
        VarAt(void*, vars, 0x90) = AnimSystem_Load("reb_stuff/atpt_stop");
        if (VarAt(void*, vars, 0x90) == NULL)
            Assert_Fail("atpt->AnimationData[ANIM_TYPE_STOP] != NULL", kAtptFile, 0x309);
        VarAt(s32, vars, 0x94) = asys_Create(VarAt(void*, VarAt(u8*, vars, 0x30), 0x18),
                                             VarAt(void*, vars, 0x88 + VarAt(s16, vars, 0x84) * 4));
        if (VarAt(s32, vars, 0x94) == 0)
            Assert_Fail("atpt->AnimationObjectHandle != 0", kAtptFile, 0x30b);
        VarAt(s32, vars, 0x98) = asys_EnableTrack(VarAt(s32, vars, 0x94), 0);
        if (VarAt(s32, vars, 0x98) == 0)
            Assert_Fail("atpt->AnimationHandle != 0", kAtptFile, 0x30d);
        VarAt(f32, vars, 0x9c) = (f32)crt_fabs(Obj_RandSigned(64.0f));      // random start phase of the walk cycle
        f32 splineSpeed = *(f32*)(VarAt(u8*, vars, 0x34) + 0x90);
        if (splineSpeed == 0.0f || splineSpeed != splineSpeed)               // (the original's test also catches NaN)
            Assert_Fail("atpt->l3dParam->SplineSpeed != 0.0f", kAtptFile, 0x30f);
        VarAt(f32, vars, 0xa0) = 1.0f / (*(f32*)(VarAt(u8*, vars, 0x34) + 0x90) * VarAt(f32, vars, 0xa4));
        asys_SetLength(VarAt(s32, vars, 0x94), VarAt(f32, vars, 0xa0));
        asys_SetTime(VarAt(s32, vars, 0x94), 0.0f);
        break;
    }
    case MSG_DESTROY: {
        u8* a = VarAt(u8*, vars, 0x34);
        if (VarAt(void*, vars, 0x88) != NULL) {
            VarAt(u32, vars, 0x88) = 0;
            asys_DisableTrack(VarAt(s32, vars, 0x98));
            asys_Free(VarAt(s32, vars, 0x94));
        }
        gsys_free(VarAt(void*, vars, 0x4c));
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0, (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        Atpt_UpdateTimers(vars, dt * 4.0f);
        switch (VarAt(s16, vars, 0x6c)) {
        case 0:
            VarAt(s16, vars, 0x6c) = 1;
            // fall through
        case 1:
            switch (VarAt(s16, vars, 0x84)) {
            case 0:                                         // walk cycle: the clip wraps at 1.0
                L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
                AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
                VarAt(f32, vars, 0x9c) = dt / VarAt(f32, vars, 0xa0) + VarAt(f32, vars, 0x9c);
                // volatile: the original reloads the rounded f32; GCC would subtract from the unrounded x87 sum
                if (VarAt(volatile f32, vars, 0x9c) >= 1.0f) {
                    VarAt(f32, vars, 0x9c) = VarAt(volatile f32, vars, 0x9c) - 1.0f;
                    if (VarAt(s8, vars, 0xb3) != 0)
                        Atpt_SwitchAnim(vars);
                }
                Atpt_AdvanceAnim(vars, dt, 0);
                break;
            case 1:                                         // stop clip: when it ends switch back to the walk clip (3)
                L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
                AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
                VarAt(f32, vars, 0x9c) = dt / VarAt(f32, vars, 0xa0) + VarAt(f32, vars, 0x9c);
                // volatile: the original reloads the rounded f32; GCC would subtract from the unrounded x87 sum
                if (VarAt(volatile f32, vars, 0x9c) >= 1.0f) {
                    VarAt(f32, vars, 0x9c) = VarAt(volatile f32, vars, 0x9c) - 1.0f;
                    VarAt(u8, vars, 0xb3) = 3;
                    Atpt_SwitchAnim(vars);
                }
                Atpt_AdvanceAnim(vars, dt, 0);
                break;
            case 2:                                         // start clip: plays once, then the path parameters apply
                if (VarAt(f32, vars, 0x9c) < 1.0f) {
                    VarAt(f32, vars, 0x9c) = dt / VarAt(f32, vars, 0xa0) + VarAt(f32, vars, 0x9c);
                    if (VarAt(f32, vars, 0x9c) >= 1.0f) {
                        VarAt(f32, vars, 0x9c) = 1.0f;
                        AiMove_SetPathParams(VarAt(AiRec*, vars, 0x38), VarAt(u32, vars, 0xa8), VarAt(u8, vars, 0xb1),
                                             VarAt(u8, vars, 0xb2), VarAt(u8, vars, 0xb0), VarAt(u32, vars, 0xac));
                    } else {
                        L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
                        AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
                        Atpt_AdvanceAnim(vars, dt, 0);
                    }
                } else {
                    AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
                    if (VarAt(s8, vars, 0xb3) != 0)
                        Atpt_SwitchAnim(vars);
                }
                break;
            default: break;
            }
            asys_SetTime(VarAt(s32, vars, 0x94), VarAt(f32, vars, 0x9c) * VarAt(f32, vars, 0xa0));
            Atpt_SelectTarget(vars, dt);
            Atpt_UpdateMove(vars, dt);
            if (Atpt_UpdateFollowLeader(vars) == 1)
                Ai_UpdateGun(VarAt(AiRec*, vars, 0x38), dt, 0, 0);
            break;
        case 2: {                                           // dying: one big explosion, then the object is gone
            u8 color[4] = {0x9c, 0x52, 0x10, 0xff};
            f32 size = VarAt(f32, vars, 0x54) * 13.333000183105469f;
            HalVec3 center;
            Object_GetCenter(VarAt(ModelInst*, vars, 0x30), &center);
            Explosion_Spawn(&center, VarAt(f32, vars, 0x50) * 3.0f);
            Shockwave_Spawn((HalVec3*)vars);
            Atpt_PlaySfx_21((HalVec3*)vars);
            if (!1) {   // dead: a switch on the level behind an always true test skips the flashes on levels 3, 6, 9, 0xd
                switch (g_CurrentLevel) {
                case 3: case 6: case 9: case 0xd:
                    goto smoke;
                default:
                    break;
                }
            }
            Sfx_SpawnExplosionFlash(0x8002, &center, NULL, NULL, 0.75f * size, 1.2000000476837158f * size, 1.0f, 0.6f);
            Sfx_SpawnExplosionFlash(0x8003, &center, NULL, color, 0.6000000238418579f * size, 1.0f * size, 1.0f, 0.6f);
        smoke:
            Sfx_SpawnSmokeEmitter((HalVec3*)vars, (s16)0xffff, 1.600000023841858f, 1.600000023841858f * size, 1.4f, 1.0f);
            s32 count = crt_rand() % 3 + 4;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x50) / 2.0f, 0x3c, 0, 0);
                p.x = p.x + center.x;
                p.y = p.y + center.y;
                p.z = p.z + center.z;
                Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(128.0f)) + 1.399999976158142));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
            Shadow_CreateObject(vars, 14.40000057220459f * VarAt(f32, vars, 0x54), 20.0f * VarAt(f32, vars, 0x54), 0xc);
            VarAt(s16, vars, 0x6c) = 3;
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (*(s32*)(VarAt(u8*, vars, 0x34) + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(s32, vars, 0xb4) = 0;
        } else {
            VarAt(s32, vars, 0xb4) = VarAt(s32, vars, 0xb4) + g_FrameTicks;
            if (VarAt(s32, vars, 0xb4) > 0x14) {            // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        if (Model_IsVisible(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x50))) {
            if (VarAt(s16, vars, 0x6c) != 3) {
                // line of sight from the camera to a point just behind the walker: hidden walkers keep their animation frozen
                // (volatile: the original rounds the point to f32 before subtracting the camera position)
                volatile f32 x = VarAt(f32, vars, 0) - VarAt(f32, vars, 0xc) * VarAt(f32, vars, 0x54) * 0.30000001192092896f;
                volatile f32 y = VarAt(f32, vars, 4) - VarAt(f32, vars, 0x54) * 20.0f;
                volatile f32 z = VarAt(f32, vars, 8) - VarAt(f32, vars, 0x14) * VarAt(f32, vars, 0x54) * 0.30000001192092896f;
                HalVec3 from, delta;
                u8* cam = *(u8**)RE_ADDR(0x00705004);
                from.x = *(f32*)(cam + 0x4c);
                from.y = *(f32*)(cam + 0x50);
                from.z = *(f32*)(cam + 0x54);
                delta.x = x - from.x;
                delta.y = y - from.y;
                delta.z = z - from.z;
                if (World_LineOfSight(&from, &delta, g_HeightCache, NULL) == 0)
                    asys_Apply(VarAt(s32, vars, 0x94));
                // the guns pivot about their node origin (pitch +0x68 about X, yaw +0x64 about Y), the barrels recoil by +0x60
                HalMatrix* m = (HalMatrix*)(VarAt(u8*, vars, 0x3c) + 0x1c);
                u8* info = VarAt(u8*, vars, 0x44);
                hal_MtxAddTranslation(m, -VarAt(f32, info, 0x50), -VarAt(f32, info, 0x54), -VarAt(f32, info, 0x58));
                hal_MtxRotateX(m, VarAt(f32, vars, 0x68));
                hal_MtxRotateY(m, VarAt(f32, vars, 0x64));
                hal_MtxAddTranslation(m, VarAt(f32, info, 0x50), VarAt(f32, info, 0x54), VarAt(f32, info, 0x58));
                m = (HalMatrix*)(VarAt(u8*, vars, 0x40) + 0x1c);
                info = VarAt(u8*, vars, 0x48);
                Obj_NodeMatrixBegin(m, info);
                hal_MtxAddTranslation(m, 0.0f, 0.0f, VarAt(f32, vars, 0x60) * -2.0f);
                Obj_NodeMatrixEnd(m, info);
            }
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x54));
            Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x50));
        } else {
            Model_ReleaseSphereSlot(VarAt(ModelInst*, vars, 0x30));
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x54));
        }
        if (VarAt(void*, vars, 0x4c) != NULL)
            Shadow_Draw(args[2], args[0], (ObjFrame*)vars, VarAt(void*, vars, 0x4c));
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            Sfx_SpawnImpactByType((u8*)data);
            Atpt_PlaySfx_2a((HalVec3*)vars);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                VarAt(s16, vars, 0x6c) = 2;
                Node_Remove(VarAt(u16, vars, 0x7a), obj);
                Node_Remove(VarAt(u16, vars, 0x7c), obj);
                Node_Remove(VarAt(u16, vars, 0x80), obj);
                if (VarAt(u16, vars, 0x82) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x82), obj);
                List_Insert(g_ObjLists[10], obj);             // (the node id is dropped)
                u8* a = VarAt(u8*, vars, 0x34);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
            } else if (hit->unk_02 != 0xffff && Ai_GetMode(ai) == 0 && hit->unk_02 == (u16)Player_GetObjId(0)
                       && g_AtptSpeechTime < RE_GLOBAL(0x00704268, f32)) {
                // the player shot a friendly-side walker: a speech line, at most every 20 seconds
                g_AtptSpeechTime = RE_GLOBAL(0x00704268, f32) + 20.0f;
                if (g_CurrentLevel == 0xb)
                    Speech_Queue((crt_rand() & 1) ? 0x1f0 : 0x217, 0x73, 0.0f, 0);
                else
                    Speech_Queue(0x217, 0x73, 0.0f, 0);
            }
        }
        if ((u16)hit->sourceId != 0xffff)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 9: {
        u8* d = (u8*)data;
        switch ((s8)d[0x18]) {
        case 1:                                             // new path parameters, applied when the start clip ends
            VarAt(u8, vars, 0xb1) = d[9];
            VarAt(u8, vars, 0xb2) = d[0xa];
            VarAt(u8, vars, 0xb0) = d[8];
            VarAt(u32, vars, 0xac) = *(u32*)(d + 4);
            VarAt(u32, vars, 0xa8) = *(u32*)d;
            VarAt(u8, vars, 0xb3) = 1;
            break;
        case 2: {                                           // new walking speed
            f32 speed = *(f32*)d;
            if (speed == 0.0f || speed != speed)
                Assert_Fail("ev->Kind.Speed.Now != 0.0f", kAtptFile, 0x47e);
            VarAt(f32, vars, 0xa0) = 1.0f / (*(f32*)d * VarAt(f32, vars, 0xa4));
            asys_SetLength(VarAt(s32, vars, 0x94), VarAt(f32, vars, 0xa0));
            break;
        }
        case 3:
            VarAt(u8, vars, 0xb3) = 2;
            break;
        case 8:                                             // side change
            if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x7c), obj);
                VarAt(u16, vars, 0x7c) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x80), obj);
                VarAt(u16, vars, 0x80) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x82) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x82), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa8) != 0)
                        VarAt(u16, vars, 0x82) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(VarAt(AiRec*, vars, 0x38), (s16)side);
            }
            break;
        default: break;
        }
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    default: break;
    }
    return 1;
}
RE_HOOK(0x004906CF, Atpt_Handler);
