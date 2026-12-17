// Object type Convoy (original src/Objects/Convoy.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x0049ACAE: signed XZ angle
f32 __cdecl Convoy_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x0049ACAE, Convoy_SignedAngleXZ);

// 0x0049AD53: signed pitch angle
f32 __cdecl Convoy_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x0049AD53, Convoy_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x0049AE85: two hit flash timers, vars +0xdc[i] with ramps +0xe4[i], reached through the pointer at ai+0x1a8.
// (the Ghidra name UpdateTimers is right, the 0x38 member is the AI)
__attribute__((noinline)) void __cdecl Convoy_UpdateTimers(void* vars, f32 dt)
{
    u8* t = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    for (int i = 0; i < 2; i++)
        Obj_StepFlashTimer(&((f32*)(t + 0xdc))[i], &((f32*)(t + 0xe4))[i], dt);
}
RE_HOOK(0x0049AE85, Convoy_UpdateTimers);

// 0x0049A571: formation following of the two cars (pitch +0x6c[i], yaw +0x64[i]); each car that follows its leader
// updates its own gun (index i).
__attribute__((noinline)) void __cdecl Convoy_UpdateFollowLeader(void* vars, f32 dt)
{
    for (int i = 0; i < 2; i++) {
        if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1) {
            u8 saved[0x30];
            memcpy(saved, vars, sizeof saved);
            Obj_TiltFrameForFollow(vars, saved, VarAt(f32, vars, 0x6c + i * 4), VarAt(f32, vars, 0x64 + i * 4));
            if (AiGroup_UpdateFollow(VarAt(void*, vars, 0x38)) == 1) {
                switch (i) {
                case 0: Ai_UpdateGun(VarAt(void*, vars, 0x38), dt, 0, 0); break;
                case 1: Ai_UpdateGun(VarAt(void*, vars, 0x38), dt, 0, 1); break;
                }
            }
            memcpy(vars, saved, sizeof saved);
        }
    }
}
RE_HOOK(0x0049A571, Convoy_UpdateFollowLeader);

// 0x00499F77: engine loop (+0xce = running, +0xcc = 0x2000, emitter at +0x88); three variants by +0xcf
__attribute__((noinline)) void __cdecl Convoy_StartLoopSfx_4c(void* vars)
{
    VarAt(u8, vars, 0xce) = 1;
    VarAt(u16, vars, 0xcc) = 0x2000;
    switch (VarAt(u8, vars, 0xcf)) {
    case 0: Obj_StartLoopSfx(vars, 0x88, 5.0f, 0.4f, 0xf, 0x4c, 0x50, 0); break;
    case 1: Obj_StartLoopSfx(vars, 0x88, 5.0f, 0.1f, 0xf, 0x4c, 0x50, 0); break;
    case 2: Obj_StartLoopSfx(vars, 0x88, 8.0f, 0.6f, 0xf, 0x4c, 0x78, 0); break;
    }
}
RE_HOOK(0x00499F77, Convoy_StartLoopSfx_4c);

// 0x0049ADB6: second loop, state and emitter live in the block at ai+0x1a8 (flag +0x46, 0x2000 at +0x44, emitter at
// +0); for variants 0..2 of +0xcf (all identical)
__attribute__((noinline)) void __cdecl Convoy_StartLoopSfx_4b(void* vars)
{
    u8* p = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    if (p[0x46] == 0) {
        p[0x46] = 1;
        VarAt(u16, p, 0x44) = 0x2000;
        switch (VarAt(u8, vars, 0xcf)) {
        case 0:
        case 1:
        case 2: Obj_StartLoopSfxAt(p, vars, 8.0f, 0.1f, 7, 0x4b, 0x7f, 0x28); break;
        }
    }
}
RE_HOOK(0x0049ADB6, Convoy_StartLoopSfx_4b);

// 0x00499F44: stops the loop kept in the block at ai+0x1a8 (flag +0x46, emitter at +0)
__attribute__((noinline)) void __cdecl Convoy_StopLoopSfx_A(void* vars)
{
    u8* p = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    Obj_StopLoopSfx(p, 0x46, 0);
}
RE_HOOK(0x00499F44, Convoy_StopLoopSfx_A);

// 0x0049A040: stops the engine loop (flag +0xce, emitter +0x88)
__attribute__((noinline)) void __cdecl Convoy_StopLoopSfx_B(void* vars) { Obj_StopLoopSfx(vars, 0xce, 0x88); }
RE_HOOK(0x0049A040, Convoy_StopLoopSfx_B);

// 0x004987AB: one-shot sound 0x21 by car type (+0x99): 0 or 1, other values are silent
__attribute__((noinline)) void __cdecl Convoy_PlaySfx_21(void* vars)
{
    HalVec3* pos = ((HalVec3*)(vars));
    switch (VarAt(u8, vars, 0x99)) {
    case 0: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7d, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7d, 0x50); break;
    }
}
RE_HOOK(0x004987AB, Convoy_PlaySfx_21);

// 0x00499E1A: one-shot by variant (+0xcf): 0 and 1 play 0x21, 2 plays 0x22
__attribute__((noinline)) void __cdecl Convoy_PlaySfx_21_22(void* vars)
{
    HalVec3* pos = ((HalVec3*)(vars));
    switch (VarAt(u8, vars, 0xcf)) {
    case 0: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7d, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7d, 0x50); break;
    case 2: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x22, 0x7d, 0x50); break;
    }
}
RE_HOOK(0x00499E1A, Convoy_PlaySfx_21_22);

// 0x00499EAF: one-shot sound 0x2a for variants 0..2 (+0xcf, identical)
__attribute__((noinline)) void __cdecl Convoy_PlaySfx_2a(void* vars)
{
    HalVec3* pos = ((HalVec3*)(vars));
    switch (VarAt(u8, vars, 0xcf)) {
    case 0:
    case 1:
    case 2: Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x78, 0x50); break;
    }
}
RE_HOOK(0x00499EAF, Convoy_PlaySfx_2a);

// 0x0049B336: hover bob (phase +0x80, rate +0x84, amplitude actor +0xa4)
__attribute__((noinline)) void __cdecl Convoy_UpdateSpin(void* vars, f32 dt) { Obj_UpdateHoverSpin(vars, dt, 0x80, 0x84, 0xa4); }
RE_HOOK(0x0049B336, Convoy_UpdateSpin);

// 0x00498820: level reset hook, clears the type's static state word
#define g_ConvoyLevelState RE_GLOBAL(0x0064C3F0, u32)
void __cdecl Convoy_ResetLevel() { g_ConvoyLevelState = 0; }
RE_HOOK(0x00498820, Convoy_ResetLevel);

// Per car type (vars +0xcf) fire parameters of the Convoy guns: spread vector and an extra argument (always 10)
typedef struct ConvoyGunTable ConvoyGunTable;
struct ConvoyGunTable {
    f32 spread[3];
    f32 arg;
};
#define g_ConvoyGuns RE_ARRAY(0x005FDBA0, ConvoyGunTable)

// Shared body of the Convoy gun callbacks A/B/D: fires `weaponType` from locator "a"; the sound differs.
static s32 Convoy_AimGunCommon(GameObj* obj, s32 weaponType, f32 maxDis, f32 comp, u8 maxVol)
{
    void* vars = obj->mem;
    ObjFrame gun;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a")), 0, &gun, NULL, 0);
    u8 car = VarAt(u8, vars, 0xcf);
    f32 turn = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xdc);
    if (turn != 0.0f)
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gun, g_ConvoyGuns[car].arg, turn);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 0, &delay) == 1) {
        VarAt(u32, vars, 0xdc) = 0;
        Ai_FireWeapon(VarAt(void*, vars, 0x38), weaponType, &gun, g_ConvoyGuns[car].spread, 1, g_ConvoyGuns[car].arg, delay);
        Obj_PlaySfx3D(((HalVec3*)(vars)), maxDis, comp, 0x48, maxVol, 0x28);
    }
    return 0;
}

// 0x0049A06D / 0x0049A199 / 0x0049A445: AI gun callbacks (weapon types 0, 2, 0). The pointer to the second per-car
// block read first by the original is unused.
s32 __cdecl Convoy_AimGun_A(GameObj* obj, s32 which) { (void)which; return Convoy_AimGunCommon(obj, 0, 18.0f, 0.5f, 0x6e); }
RE_HOOK(0x0049A06D, Convoy_AimGun_A);
s32 __cdecl Convoy_AimGun_B(GameObj* obj, s32 which) { (void)which; return Convoy_AimGunCommon(obj, 2, 18.0f, 0.4f, 0x6e); }
RE_HOOK(0x0049A199, Convoy_AimGun_B);
s32 __cdecl Convoy_AimGun_D(GameObj* obj, s32 which) { (void)which; return Convoy_AimGunCommon(obj, 0, 19.0f, 0.5f, 0x78); }
RE_HOOK(0x0049A445, Convoy_AimGun_D);

// Per car type (vars +0xcf, stride 0x50) tables of the two turret guns: aim offset of the target (x,y,z per gun), yaw
// and pitch limits, and the recoil slide of the barrel.
typedef struct ConvoyTurretTable ConvoyTurretTable;
struct ConvoyTurretTable {
    f32 aimOfs[2][3];
    f32 yawMax[2];
    f32 yawMin[2];
    f32 pitchMax[2];
    f32 pitchMin[2];
    f32 recoil[2];
    f32 pad[4];
};
#define g_ConvoyTurrets RE_ARRAY(0x005FDBF0, ConvoyTurretTable)
static const char kConvoyFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Convoy.c";

s32 __cdecl Convoy_AimGun_C(GameObj* obj, s32 which);

// 0x00499AE0: AI reset. Clears both turrets (yaw +0x64[i], pitch +0x6c[i], speed scale +0xdc[i] = 1.0, recoil +0xe4[i]),
// +0xd8 = move speed, +0xd4 = tracking speed by difficulty (both must be positive), then arms the guns by car type
// (+0xcf): 0 -> A, 1 -> B, 2 -> D on gun 0 plus C on gun 1.
__attribute__((noinline)) void __cdecl Convoy_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    u8* a = VarAt(u8*, vars, 0x34);
    VarAt(u8, vars, 0xd1) = 0;
    for (int i = 0; i < 2; i++) {
        VarAt(u32, vars, 0x64 + i * 4) = 0;
        VarAt(u32, vars, 0x6c + i * 4) = 0;
        VarAt(u32, vars, 0xdc + i * 4) = 0x3f800000;
        VarAt(u32, vars, 0xe4 + i * 4) = 0;
    }
    VarAt(u16, vars, 0xd2) = 0;
    VarAt(u32, vars, 0xd8) = *(u32*)(VarAt(u8*, vars, 0x34) + 0x90);
    if (VarAt(f32, vars, 0xd8) <= 0.0f)
        Assert_Fail("convoy->MoveSpeed > 0.0f", kConvoyFile, 0xfc);
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)), VarAt(void*, vars, 0x34));
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xa8));
    VarAt(u32, vars, 0xd4) = *(u32*)(VarAt(u8*, vars, 0x34) + 0xc0 + g_Difficulty * 4);
    if (VarAt(f32, vars, 0xd4) <= 0.0f)
        Assert_Fail("convoy->TrackingSpeed > 0.0f", kConvoyFile, 0x102);
    a = VarAt(u8*, vars, 0x34);
    Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(a + 0xb8 + g_Difficulty * 4), *(f32*)(a + 0xbc + g_Difficulty * 4),
                  *(f32*)(a + 0xc4 + g_Difficulty * 4), *(f32*)(a + 0xc8 + g_Difficulty * 4));
    u8 car = VarAt(u8, vars, 0xcf);
    void* ai = VarAt(void*, vars, 0x38);
    u8* act = VarAt(u8*, vars, 0x34);
    s32 g0 = *(s32*)(act + 0xcc), g1 = *(s32*)(act + 0xd0), g2 = *(s32*)(act + 0xd4), g3 = *(s32*)(act + 0xd8);
    if (car == 0) {
        Ai_SetupGun(ai, g0, g1, g2, g3, ((void*)(Convoy_AimGun_A)), 0, g_ConvoyGuns[car].arg, 15.0f, 0);
    } else if (car == 1) {
        Ai_SetupGun(ai, g0, g1, g2, g3, ((void*)(Convoy_AimGun_B)), 0, g_ConvoyGuns[car].arg, 15.0f, 0);
    } else if (car == 2) {
        Ai_SetupGun(ai, g0, g1, g2, g3, ((void*)(Convoy_AimGun_D)), 0, g_ConvoyGuns[car].arg, 15.0f, 0);
        Ai_SetupGun(ai, g0, g1, g2, g3, ((void*)(Convoy_AimGun_C)), 1, g_ConvoyGuns[3].arg, 15.0f, 0);
    }
}
RE_HOOK(0x00499AE0, Convoy_OnAiReset);

// 0x0049A2C5: twin gun callback (type 2 cars, gun 1): locators "a_b" 0 and 1; both barrels turn toward the leader at
// the actor's turn rate (+0xdc by difficulty) and fire together (weapon 0) when the aim check passes.
s32 __cdecl Convoy_AimGun_C(GameObj* obj, s32 which)
{
    (void)which;
    void* vars = obj->mem;
    ObjFrame gunA, gunB;
    HalMatrix m;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 0, &gunA, &m, 0);
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 1, &gunB, &m, 1);
    f32 turn = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xdc);
    if (turn != 0.0f) {
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gunA, g_ConvoyGuns[3].arg, turn);
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gunB, g_ConvoyGuns[3].arg, turn);
    }
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunA, 1, &delay) == 1) {
        VarAt(u32, vars, 0xe0) = 0;
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 0, &gunA, g_ConvoyGuns[3].spread, 1, g_ConvoyGuns[3].arg, delay);
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 0, &gunB, g_ConvoyGuns[3].spread, 0, g_ConvoyGuns[3].arg, delay);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 18.0f, 0.3f, 0x1d, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x0049A2C5, Convoy_AimGun_C);

// 0x0049A67E: turret tracking, once per gun i (0, 1): turns yaw +0x64[i] / pitch +0x6c[i] toward the leader (offset by
// the car's aim table), limited by the rate +0xd4 * 30 deg/s and the per-type yaw / pitch limits (hitting a limit stops
// the motor sound); with no target both return to zero.
__attribute__((noinline)) void __cdecl Convoy_UpdateMove(void* vars, f32 dt)
{
    HalVec3* const kFwd = ((HalVec3*)(RE_ADDR(0x005FDB38)));   // (0, 0, 1)
    u8 car = VarAt(u8, vars, 0xcf);
    for (s32 i = 0; i < 2; i++) {
        f32* yaw = &VarAt(f32, vars, 0x64 + i * 4);
        f32* pitch = &VarAt(f32, vars, 0x6c + i * 4);
        if (Ai_HasTarget(VarAt(void*, vars, 0x38)) == 1 && Ai_TargetInRange(VarAt(void*, vars, 0x38)) == 1) {
            u8 targetBuf[0x30];
            f32* target = Ai_GetTargetFrame(VarAt(void*, vars, 0x38), ((f32*)(targetBuf)));
            HalMatrix m, inv;
            Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
            hal_MtxInverse(&inv, &m);
            HalVec3 local, dir, cur;
            hal_MtxTransformPoint(&inv, ((HalVec3*)(target)), &local);
            const ConvoyTurretTable* t = &g_ConvoyTurrets[car];
            local.x = (*t).aimOfs[i][0] * VarAt(f32, vars, 0x60) + local.x;
            local.y = (*t).aimOfs[i][1] * VarAt(f32, vars, 0x60) + local.y;
            local.z = (*t).aimOfs[i][2] * VarAt(f32, vars, 0x60) + local.z;
            hal_VecNormalizeTo(&dir, &local);
            hal_MtxSetRotX(&m, *pitch);
            hal_MtxRotateY(&m, *yaw);
            hal_MtxTransformPoint(&m, kFwd, &cur);
            f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
            if (angle <= 0.001f) {
                Convoy_StopLoopSfx_A(vars);
                continue;
            }
            bool startSfx = false;
            if (angle > 10.0f)
                startSfx = true;
            if (dt * 30.0f * VarAt(f32, vars, 0xd4) < angle)
                angle = dt * 30.0f * VarAt(f32, vars, 0xd4);
            HalVec3 axis;
            hal_VecCross(&axis, &cur, &dir);
            hal_VecNormalize(&axis);
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &cur, &dir);
            axis.x = dir.x;
            axis.y = 0.0f;
            axis.z = dir.z;
            angle = Convoy_SignedAngleXZ(kFwd, &axis);
            hal_MtxSetRotY(&m, -angle);
            hal_MtxTransformPoint(&m, &dir, &axis);
            axis.x = 0.0f;
            *yaw = angle;
            *pitch = Convoy_SignedAnglePitch(kFwd, &axis);
            if (*yaw > (*t).yawMax[i]) {
                *yaw = (*t).yawMax[i];
                startSfx = false;
            } else if (*yaw < (*t).yawMin[i]) {
                *yaw = (*t).yawMin[i];
                startSfx = false;
            }
            if (*pitch > (*t).pitchMax[i]) {
                *pitch = (*t).pitchMax[i];
                startSfx = false;
            } else if (*pitch < (*t).pitchMin[i]) {
                *pitch = (*t).pitchMin[i];
                startSfx = false;
            }
            if (startSfx)
                Convoy_StartLoopSfx_4b(vars);
        } else {
            HalMatrix m;
            hal_MtxSetRotX(&m, *pitch);
            hal_MtxRotateY(&m, *yaw);
            HalVec3 cur, dir, axis;
            hal_MtxTransformPoint(&m, kFwd, &cur);
            f32 angle = Math_Acos(hal_VecDot(kFwd, &cur)) * 57.29578f;
            if (angle <= 0.001f) {
                Convoy_StopLoopSfx_A(vars);
                continue;
            }
            if (angle > 10.0f)
                Convoy_StartLoopSfx_4b(vars);
            if (dt * 30.0f * VarAt(f32, vars, 0xd4) < angle)
                angle = dt * 30.0f * VarAt(f32, vars, 0xd4);
            hal_VecCross(&axis, &cur, kFwd);
            hal_VecNormalize(&axis);
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &cur, &dir);
            axis.x = dir.x;
            axis.y = 0.0f;
            axis.z = dir.z;
            angle = Convoy_SignedAngleXZ(kFwd, &axis);
            hal_MtxSetRotY(&m, -angle);
            hal_MtxTransformPoint(&m, &dir, &axis);
            axis.x = 0.0f;
            *yaw = angle;
            *pitch = Convoy_SignedAnglePitch(kFwd, &axis);
        }
    }
}
RE_HOOK(0x0049A67E, Convoy_UpdateMove);

// 0x0049AFA0: rebuilds the two turret node matrices (nodes at +0x3c[i], their info at +0x4c[i]: yaw about Y) and the
// two barrel node matrices (nodes +0x44[i], info +0x54[i]: slide back along Z by recoil +0xe4[i] * table, then pitch
// about X), then the model root matrix from the frame.
__attribute__((noinline)) void __cdecl Convoy_UpdateDrawFrames(void* vars, f32 dt)
{
    (void)dt;   // the original's callers pass it, the function ignores it
    u8 car = VarAt(u8, vars, 0xcf);
    for (s32 i = 0; i < 2; i++) {
        if (VarAt(u8*, vars, 0x3c + i * 4) != NULL) {
            HalMatrix* m = ((HalMatrix*)(VarAt(u8*, vars, 0x3c + i * 4) + 0x1c));
            u8* info = VarAt(u8*, vars, 0x4c + i * 4);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateY(m, VarAt(f32, vars, 0x64 + i * 4));
            Obj_NodeMatrixEnd(m, info);
        }
        if (VarAt(u8*, vars, 0x44 + i * 4) != NULL) {
            HalMatrix* m = ((HalMatrix*)(VarAt(u8*, vars, 0x44 + i * 4) + 0x1c));
            u8* info = VarAt(u8*, vars, 0x54 + i * 4);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxAddTranslation(m, 0.0f, 0.0f, -VarAt(f32, vars, 0xe4 + i * 4) * g_ConvoyTurrets[car].recoil[i]);
            hal_MtxRotateX(m, VarAt(f32, vars, 0x6c + i * 4));
            Obj_NodeMatrixEnd(m, info);
        }
    }
    Frame_ToMatrix((HalMatrix*)(VarAt(u8*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x60));
}
RE_HOOK(0x0049AFA0, Convoy_UpdateDrawFrames);

// Per car type shadow description, 0x1c bytes at 0x5FDB48. The first four words are copied into the shadow block as is.
typedef struct ConvoyShadowInfo ConvoyShadowInfo;
struct ConvoyShadowInfo {
    u32 shadow14;    // +0x00 -> Shadow +0x14
    u32 shadow10;    // +0x04 -> Shadow +0x10
    f32 halfLength;  // +0x08
    f32 halfWidth;   // +0x0c
    f32 shadow04;    // +0x10 -> Shadow +0x04 (times the model scale)
    u32 shadow18;    // +0x14 -> Shadow +0x18
    u16 type;        // +0x18 material type for Shadow_Create
    u16 pad;
};
_Static_assert(sizeof(ConvoyShadowInfo) == 0x1c, "ConvoyShadowInfo");
#define g_ConvoyShadow RE_ARRAY(0x005FDB48, ConvoyShadowInfo)

// Per car type model node names, 0x50 bytes at 0x5FDBE0: gun swivel nodes (vars +0x3c, info +0x4c), barrel nodes (vars
// +0x44, info +0x54).
typedef struct ConvoyNodeNames ConvoyNodeNames;
struct ConvoyNodeNames {
    const char* swivel[2];
    const char* barrel[2];
    u8 pad[0x40];
};
_Static_assert(sizeof(ConvoyNodeNames) == 0x50, "ConvoyNodeNames");
#define g_ConvoyNodes RE_ARRAY(0x005FDBE0, ConvoyNodeNames)

#define g_ConvoyMissionTime RE_GLOBAL(0x00704268, f32)            // seconds since the mission start
#define g_ConvoyComplainTime RE_GLOBAL(0x0064C3F0, f32)           // g_ConvoyLevelState as a time: next allowed friendly fire complaint
typedef void(__cdecl* ConvoyFreeGlowsFn)(u8* glow, ModelInst* inst);   // Sfx_FreeGlows takes the instance (the annotated prototype lists one)

// 0x0049882F: convoy cars (actor types 0x2b rebel transport, 0x2d cargo, 0x2e combat ship). Vars (see the Convoy_* helpers):
// +0x30 ModelInst*, +0x34 actor record, +0x38 AiRec* (its +0x1a8 block holds a second sound loop (+0x46 running, emitter at
// +0) and the glows (+0x48)), +0x3c / +0x44 swivel / barrel nodes, +0x4c / +0x54 their info, +0x5c draw scale, +0x60 model
// scale, +0x64 / +0x6c gun yaw / pitch, +0x74 / +0x76 / +0x78 / +0x7a list nodes (0xffff = none), +0x7c shadow, +0x80 / +0x84
// hover spin, +0x88 sound emitter, +0xcc..+0xce engine loop, +0xcf car type (0 transport, 1 cargo, 2 combat), +0xd0 s8
// frames out of sight, +0xd1 state (0 new, 1 moving, 2 dying), +0xd8 move speed. obj->mem is the small object memory (no
// allocation). Always returns 1. Only message 1 creates (no clone message).
s32 __cdecl Convoy_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        const char* modelName = NULL;
        u8* block;
        if (obj->flags & 1)
            Assert_Fail("sizeof(CONVOY_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kConvoyFile, 0x3ce);
        VarAt(u8*, vars, 0x34) = a;
        switch (*(u16*)a) {
        case 0x2b:
            VarAt(u8, vars, 0xcf) = 0;
            modelName = "reb_transport";
            break;
        case 0x2d:
            VarAt(u8, vars, 0xcf) = 1;
            modelName = "cargo_v01";
            break;
        case 0x2e:
            VarAt(u8, vars, 0xcf) = 2;
            modelName = "r_combat";
            break;
        default:
            Assert_Fail("0", kConvoyFile, 0x3d6);
            break;
        }
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(modelName);
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("convoy->inst != NULL", kConvoyFile, 0x3e6);
        *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = RE_ADDR(0x005FDB30);
        VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
        VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
        VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        f32 inv = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        f32 scale = inv * *(f32*)(a + 0x28);               // (kept in a float so that the later products use the rounded value)
        VarAt(f32, vars, 0x60) = scale;
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        VarAt(f32, vars, 0x5c) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * scale;
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0x74) = List_Insert(g_ObjLists[14], obj);
        s32 cls = *(s32*)(a + 0xa8);
        VarAt(u16, vars, 0x76) = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
        VarAt(u8, vars, 0xd0) = 0;
        VarAt(f32, vars, 0x80) = Obj_RandSigned(64.0640640258789f);
        VarAt(u32, vars, 0x84) = 0x3f800000;
        for (s32 i = 0; i < 2; i++) {
            const ConvoyNodeNames* names = &g_ConvoyNodes[VarAt(u8, vars, 0xcf)];
            if (names->swivel[i] != NULL)
                VarAt(void*, vars, 0x3c + i * 4) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), names->swivel[i], (void**)((u8*)vars + 0x4c + i * 4));
            else
                VarAt(u32, vars, 0x3c + i * 4) = 0;
            names = &g_ConvoyNodes[VarAt(u8, vars, 0xcf)];
            if (names->barrel[i] != NULL)
                VarAt(void*, vars, 0x44 + i * 4) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), names->barrel[i], (void**)((u8*)vars + 0x54 + i * 4));
            else
                VarAt(u32, vars, 0x44 + i * 4) = 0;
        }
        VarAt(u16, vars, 0x78) = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (*(s32*)(a + 0xac) != 0)
            VarAt(u16, vars, 0x7a) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            VarAt(u16, vars, 0x7a) = 0xffff;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0x80, obj, (void*)Convoy_OnAiReset, NULL);
        block = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
        block[0x46] = 0;
        VarAt(u8, vars, 0xce) = 0;
        const char* pathName = (const char*)a + *(s32*)(a + 0x8c);
        if (pathName[0] != '-') {
            u8* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("Spline != NULL", kConvoyFile, 0x429);
            u8* act = VarAt(u8*, vars, 0x34);
            AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), link, VarAt(f32, vars, 0xd8), *(f32*)(act + 0x9c),
                              *(u32*)(act + 0x94), *(u32*)(act + 0x98), 0);
            AiMove_SetVar40(VarAt(AiRec*, vars, 0x38), *(f32*)(VarAt(u8*, vars, 0x34) + 0xa0));
            AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 0x17, 0);
            Convoy_StartLoopSfx_4c(vars);
        }
        {
            const ConvoyShadowInfo* si = &g_ConvoyShadow[VarAt(u8, vars, 0xcf)];
            VarAt(void*, vars, 0x7c) = Shadow_Create(si->halfWidth * scale, si->halfLength * scale, si->type);
            si = &g_ConvoyShadow[VarAt(u8, vars, 0xcf)];
            VarAt(u32, VarAt(u8*, vars, 0x7c), 0x14) = si->shadow14;
            VarAt(f32, VarAt(u8*, vars, 0x7c), 4) = si->shadow04 * scale;
            VarAt(u32, VarAt(u8*, vars, 0x7c), 0x10) = si->shadow10;
            VarAt(u32, VarAt(u8*, vars, 0x7c), 0x18) = si->shadow18;
        }
        Sfx_AttachCraftGlows(block + 0x48, VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_DESTROY: {
        u8* block = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
        u8* a;
        Convoy_StopLoopSfx_A(vars);
        Convoy_StopLoopSfx_B(vars);
        ((ConvoyFreeGlowsFn)Sfx_FreeGlows)(block + 0x48, VarAt(ModelInst*, vars, 0x30));
        if (VarAt(void*, vars, 0x7c) != NULL)
            gsys_free(VarAt(void*, vars, 0x7c));
        a = VarAt(u8*, vars, 0x34);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0, (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        u8* block = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
        Convoy_UpdateTimers(vars, dt * 4.0f);
        switch (VarAt(u8, vars, 0xd1)) {
        case 0:
            VarAt(u8, vars, 0xd1) = 1;
            // fall through
        case 1: {
            u8* a = VarAt(u8*, vars, 0x34);
            L3d_CheckZone((ObjBody*)vars, dt, (u16*)(a + 0x34));
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            Convoy_UpdateSpin(vars, dt);
            Convoy_UpdateDrawFrames(vars, dt);
            a = VarAt(u8*, vars, 0x34);
            Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), *(s32*)(a + 0xb0), *(s32*)(a + 0xb4), dt);
            Convoy_UpdateMove(vars, dt);
            Convoy_UpdateFollowLeader(vars, dt);
            break;
        }
        case 2: {
            Convoy_UpdateDrawFrames(vars, dt);
            u8 car = VarAt(u8, vars, 0xcf);
            if (car <= 1) {                               // transport / cargo ship: two fragments per round, front and back
                s32 pieces = (crt_rand() & 1) + 2;
                for (s32 i = 0; i < pieces; i++) {
                    HalVec3 pos, vel;
                    Sfx_RandomConeDir(&pos, &vel, VarAt(f32, vars, 0x5c) / 2.0f, 0x5a, 0, 0);
                    pos.x = ((VarAt(f32, vars, 0xc) * VarAt(f32, vars, 0x5c)) / 1.5f + VarAt(f32, vars, 0)) + pos.x;
                    pos.y = ((VarAt(f32, vars, 0x10) * VarAt(f32, vars, 0x5c)) / 1.5f + VarAt(f32, vars, 4)) + pos.y;
                    pos.z = ((VarAt(f32, vars, 0x14) * VarAt(f32, vars, 0x5c)) / 1.5f + VarAt(f32, vars, 8)) + pos.z;
                    Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
                    Sfx_SpawnDebris(&pos, &vel, 30.0f, 0.8f, 0.3f);
                    Sfx_RandomConeDir(&pos, &vel, VarAt(f32, vars, 0x5c) / 2.0f, 0x5a, 0, 0);
                    pos.x = (VarAt(f32, vars, 0) - ((VarAt(f32, vars, 0xc) * VarAt(f32, vars, 0x5c)) / 1.5f)) + pos.x;
                    pos.y = (VarAt(f32, vars, 4) - ((VarAt(f32, vars, 0x10) * VarAt(f32, vars, 0x5c)) / 1.5f)) + pos.y;
                    pos.z = (VarAt(f32, vars, 8) - ((VarAt(f32, vars, 0x14) * VarAt(f32, vars, 0x5c)) / 1.5f)) + pos.z;
                    Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
                    Sfx_SpawnDebris(&pos, &vel, 30.0f, 0.8f, 0.3f);
                }
                Sfx_SpawnSmokeEmitter((HalVec3*)vars, -1, 1.0f, 0.7f, 1.2f, 0.5f);
                ObjBody sw;
                memcpy(&sw, vars, 0x30);
                sw.vel.x = VarAt(f32, vars, 0x5c) * 0.4f;
                sw.vel.y = VarAt(f32, vars, 0x5c) * 0.4f;
                sw.vel.z = VarAt(f32, vars, 0x5c) * 0.9f;
                Sfx_SpawnShockwave(2, &sw, NULL, VarAt(f32, vars, 0x5c) * 1.0f, VarAt(f32, vars, 0x5c) * 1.5f, 0.35f);
                Shadow_CreateObject(vars, g_ConvoyShadow[VarAt(u8, vars, 0xcf)].halfWidth * VarAt(f32, vars, 0x60) * 4.0f,
                                    g_ConvoyShadow[VarAt(u8, vars, 0xcf)].halfLength * VarAt(f32, vars, 0x60) * 1.5f, 0xc);
            } else {                                      // combat ship
                s32 pieces = crt_rand() % 3 + 3;
                for (s32 i = 0; i < pieces; i++) {
                    HalVec3 pos, vel;
                    Sfx_RandomConeDir(&pos, &vel, VarAt(f32, vars, 0x5c) / 2.0f, 0x5a, 0, 0);
                    pos.x = pos.x + VarAt(f32, vars, 0);
                    pos.y = pos.y + VarAt(f32, vars, 4);
                    pos.z = pos.z + VarAt(f32, vars, 8);
                    Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
                    Sfx_SpawnDebris(&pos, &vel, 30.0f, 0.8f, 0.3f);
                }
                Sfx_SpawnSmokeEmitter((HalVec3*)vars, -1, 1.0f, 0.7f, 1.2f, 0.5f);
                ObjBody sw;
                memcpy(&sw, vars, 0x30);
                sw.vel.x = VarAt(f32, vars, 0x5c) * 0.8f;
                sw.vel.y = VarAt(f32, vars, 0x5c) * 0.4f;
                sw.vel.z = VarAt(f32, vars, 0x5c) * 0.8f;
                Sfx_SpawnShockwave(2, &sw, NULL, VarAt(f32, vars, 0x5c) * 1.0f, VarAt(f32, vars, 0x5c) * 1.5f, 0.35f);
                Shadow_CreateObject(vars, g_ConvoyShadow[VarAt(u8, vars, 0xcf)].halfWidth * VarAt(f32, vars, 0x60) * 2.5f,
                                    g_ConvoyShadow[VarAt(u8, vars, 0xcf)].halfLength * VarAt(f32, vars, 0x60) * 1.5f, 0xc);
            }
            Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x5c) * 5.0f);
            Convoy_PlaySfx_21_22(vars);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (L3d_IsNearViewer((HalVec3*)vars) != 0 || *(s32*)(VarAt(u8*, vars, 0x34) + 0x88) == 0) {
            VarAt(u8, vars, 0xd0) = 0;
        } else {
            VarAt(u8, vars, 0xd0) = VarAt(u8, vars, 0xd0) + g_FrameTicks;
            if (VarAt(s8, vars, 0xd0) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        if (block[0x48] != 0xff)
            Sfx_AnimateGlows(block + 0x48, VarAt(ModelInst*, vars, 0x30), *(f32*)data);
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        u8* block = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
        if (block[0x46] != 0)
            snd3d_SetEmitter(block, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x7f);
        if (VarAt(u8, vars, 0xce) != 0)
            snd3d_SetEmitter((u8*)vars + 0x88, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x7f);
        if (Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x5c)) != 0 && block[0x48] != 0xff)
            Sfx_DrawGlows(block + 0x48, VarAt(ModelInst*, vars, 0x30), (u8*)data);
        if (VarAt(void*, vars, 0x7c) != NULL)
            Shadow_Draw(args[2], args[0], (ObjFrame*)vars, VarAt(void*, vars, 0x7c));
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            Sfx_SpawnImpactByType((u8*)data);
            Convoy_PlaySfx_2a(vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                u8* a;
                VarAt(u8, vars, 0xd1) = 2;
                Node_Remove(VarAt(u16, vars, 0x74), obj);
                Node_Remove(VarAt(u16, vars, 0x76), obj);
                Node_Remove(VarAt(u16, vars, 0x78), obj);
                if (VarAt(u16, vars, 0x7a) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x7a), obj);
                List_Insert(g_ObjLists[10], obj);
                a = VarAt(u8*, vars, 0x34);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                Convoy_StopLoopSfx_A(vars);
                Convoy_StopLoopSfx_B(vars);
            } else if (hit->unk_02 != 0xffff && Ai_GetMode(ai) == 0 && hit->unk_02 == (Player_GetObjId(0) & 0xffff) &&
                       g_ConvoyComplainTime < g_ConvoyMissionTime) {   // the player hit a friendly: complain at most every 20 s
                g_ConvoyComplainTime = g_ConvoyMissionTime + 20.0f;
                Speech_Queue(0x217, 0x73, 0, 0);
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
        switch (d[0x18]) {
        case 1:
            AiMove_SetPathParams(ai, *(u32*)d, d[9], d[0xa], d[8], *(u32*)(d + 4));
            break;
        case 8:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x76), obj);
                VarAt(u16, vars, 0x76) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x78), obj);
                VarAt(u16, vars, 0x78) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x7a) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x7a), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xac) != 0)
                        VarAt(u16, vars, 0x7a) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(ai, (s16)side);
            }
            break;
        default: break;
        }
        break;
    }
    default: break;
    }
    return 1;
}
RE_HOOK(0x0049882F, Convoy_Handler);
