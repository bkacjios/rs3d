// Object type Train (original src/Objects/Train.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x004B2916: one-shot positional sound 0x23
__attribute__((noinline)) void __cdecl Train_PlaySfx_23(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x23, 0x7D, 0x50);
}
RE_HOOK(0x004B2916, Train_PlaySfx_23);

// 0x004B293E: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl Train_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x2a, 0x6E, 0x50);
}
RE_HOOK(0x004B293E, Train_PlaySfx_2a);

// 0x004B2966: one-shot positional sound 0x35
__attribute__((noinline)) void __cdecl Train_PlaySfx_35(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 18.0f, 0.3f, 0x35, 0x78, 0x50);
}
RE_HOOK(0x004B2966, Train_PlaySfx_35);

// 0x004B4312: signed XZ angle
__attribute__((noinline)) f32 __cdecl Train_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004B4312, Train_SignedAngleXZ);

// 0x004B43B7: signed pitch angle
__attribute__((noinline)) f32 __cdecl Train_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004B43B7, Train_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004B0BB9: one-shot sound 1 at the train (vars starts with the frame); only when the byte at +0x86 is set.
// Afterwards the voice of the emitter at vars+0x40 (the loop emitter), if it has one, is set to volume 0x7f.
__attribute__((noinline)) void __cdecl Train_PlaySfx_0(void* vars)
{
    if (VarAt(u8, vars, 0x86) != 0) {
        Obj_PlaySfx3D(((HalVec3*)(vars)), 24.0f, 0.8f, 1, 0x7f, 0x50);
        sndFXVolume(sndCheckEmitter(((u8*)(vars)) + 0x40), 0x7f);
    }
}
RE_HOOK(0x004B0BB9, Train_PlaySfx_0);

// 0x004B49D4: three hit flash timers (+0x10[i], ramp +0x1c[i]) in the block pointed to by ai+0x1a8
__attribute__((noinline)) void __cdecl Train_UpdateTimers(void* vars, f32 dt)
{
    u8* t = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    for (int i = 0; i < 3; i++)
        Obj_StepFlashTimer(&((f32*)(t + 0x10))[i], &((f32*)(t + 0x1c))[i], dt);
}
RE_HOOK(0x004B49D4, Train_UpdateTimers);

// 0x004B29CA: engine loop kept in the block at ai+0x1a8 (+0xb1 = running, +0xb2 = volume 0x78, emitter at +0x6c);
// started for variants 0 and 3 of vars +0xb2
__attribute__((noinline)) void __cdecl Train_StartLoopSfx_45(void* vars)
{
    u8* p = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    switch (VarAt(u8, vars, 0xb2)) {
    case 0:
    case 3:
        p[0xb1] = 1;
        p[0xb2] = 0x78;
        Obj_StartLoopSfxAt(p + 0x6c, vars, 10.0f, 0.6f, 0xf, 0x45, 0x78, 0);
        break;
    }
}
RE_HOOK(0x004B29CA, Train_StartLoopSfx_45);

// 0x004B441A: second loop in the same block (+0xb0 = running, emitter at +0x28)
__attribute__((noinline)) void __cdecl Train_StartLoopSfx_27(void* vars)
{
    u8* p = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    if (p[0xb0] == 0) {
        p[0xb0] = 1;
        Obj_StartLoopSfxAt(p + 0x28, vars, 8.0f, 0.1f, 7, 0x27, 0x6e, 0x28);
    }
}
RE_HOOK(0x004B441A, Train_StartLoopSfx_27);

// 0x004B298E / 0x004B2A79: stop the two loops kept in the block at ai+0x1a8 (flag +0xb0 / emitter +0x28, flag +0xb1 /
// emitter +0x6c)
__attribute__((noinline)) void __cdecl Train_StopLoopSfx_A(void* vars)
{
    Obj_StopLoopSfx(VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8), 0xb0, 0x28);
}
RE_HOOK(0x004B298E, Train_StopLoopSfx_A);
__attribute__((noinline)) void __cdecl Train_StopLoopSfx_B(void* vars)
{
    Obj_StopLoopSfx(VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8), 0xb1, 0x6c);
}
RE_HOOK(0x004B2A79, Train_StopLoopSfx_B);

// 0x004B5915: wheel roll bob. The phase/rate pair lives in the block at ai+0x1a8 ([0] phase -1..1, [1] rate); the
// train's height gets sin(pi * phase) * actor amplitude (+0xa0) * 0.25 added.
__attribute__((noinline)) void __cdecl Train_UpdateWheelRoll(void* vars, f32 dt)
{
    f32* p = VarAt(f32*, VarAt(u8*, vars, 0x38), 0x1a8);
    p[0] = dt * p[1] + p[0];
    if (p[0] > 1.0f)
        p[0] = p[0] - 2.0f;
    double y = VarAt(f32, vars, 4);
    f32 amp = *((f32*)(VarAt(u8*, vars, 0x34) + 0xa0));
    VarAt(f32, vars, 4) = ((f32)(crt_sin(((double)(p[0])) * 3.1415927410125732) * amp * 0.25 + y));
}
RE_HOOK(0x004B5915, Train_UpdateWheelRoll);

// 0x004B5910: empty (level reset hook of a type without static state)
__attribute__((noinline)) void __cdecl Train_Nop() {}
RE_HOOK(0x004B5910, Train_Nop);

// 0x004B2E96 / 0x004B323A: AI gun callbacks, forward to Train_AimGun_D with gun index 0 / 1
__attribute__((noinline)) s32 __cdecl Train_AimGun_D(GameObj* obj, s32 burst, s32 which);
__attribute__((noinline)) s32 __cdecl Train_AimGunCallback0(GameObj* obj, s32 burst) { return Train_AimGun_D(obj, burst, 0); }
RE_HOOK(0x004B2E96, Train_AimGunCallback0);
__attribute__((noinline)) s32 __cdecl Train_AimGunCallback1(GameObj* obj, s32 burst) { return Train_AimGun_D(obj, burst, 1); }
RE_HOOK(0x004B323A, Train_AimGunCallback1);

static const char kTrainFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
#define g_TrainSpeechTimeA RE_GLOBAL(0x0064C3FC, f32)   // time of the last "train hit" line (types 0..2)
#define g_TrainSpeechTimeB RE_GLOBAL(0x0064C3F8, f32)   // same for types 3 / 4
#define g_Train_MissionTime RE_GLOBAL(0x00704268, f32)

// 0x004B59A0: hit message. The player shooting the train (types 0..2: any non-fire hit type; 3/4: any hit) plays a
// comment at most every 10 seconds (separate clocks for the two groups).
__attribute__((noinline)) void __cdecl Train_OnHit(void* vars, ObjHitMsg* msg)
{
    if (msg->sourceId == -1)
        return;
    s32 id = -1;
    f32* clock = NULL;
    switch (VarAt(u8, vars, 0xb2)) {
    case 0:
    case 1:
    case 2:
        if (msg->type != 0xc && Player_GetObjId(0) == msg->unk_02) {
            id = 0x15d;
            clock = &g_TrainSpeechTimeA;
        }
        break;
    case 3:
    case 4:
        if (Player_GetObjId(0) == msg->unk_02) {
            id = (crt_rand() & 1) != 0 ? 0xaa : 0xc4;
            clock = &g_TrainSpeechTimeB;
        }
        break;
    default: return;
    }
    if (id != -1 && !(g_Train_MissionTime - *clock < 10.0f)) {
        *clock = g_Train_MissionTime;
        Speech_Queue(id, 's', 0.0f, 2);
    }
}
RE_HOOK(0x004B59A0, Train_OnHit);

// 0x004B4E00: cars (+0xca ids, +0xea alive flags, count +0xfa) of a type 0/3 train blow up one after another from the
// last one backwards once the train is flagged (+0xfd): a car whose AI health is gone is told (message 9, kind 10).
__attribute__((noinline)) void __cdecl Train_ChainExplosion(void* vars)
{
    u8 type = VarAt(u8, vars, 0xb2);
    if ((type == 0 || type == 3) && VarAt(u8, vars, 0xfd) == 1) {
        for (s32 i = VarAt(s16, vars, 0xfa) - 1; i >= 0; i--) {
            if (VarAt(u8, vars, 0xea + i) == 1) {
                AiRec* ai = ((AiRec*)(Obj_Get(VarAt(u16, vars, 0xca + i * 2))->unk_10));
                if (Ai_GetHealth(ai) > 0)
                    return;
                u8 msg[0x20];
                msg[0x18] = 10;
                VarAt(u8, vars, 0xea + i) = 0;
                msg_SendToList(VarAt(u16, vars, 0xca + i * 2), 9, msg);
            }
        }
    }
}
RE_HOOK(0x004B4E00, Train_ChainExplosion);

// 0x004B56A5: wreck model by train type (3/4: "r_tr_dst", others "tr_destro"), matrix from the frame at scale +0x88
__attribute__((noinline)) void __cdecl Train_SwapModel(void* vars)
{
    Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
    u8 type = VarAt(u8, vars, 0xb2);
    VarAt(ModelInst*, vars, 0x30) = Model_CreateInst((type == 3 || type == 4) ? "r_tr_dst" : "tr_destro");
    if (VarAt(ModelInst*, vars, 0x30) == NULL)
        Assert_Fail("train->inst", kTrainFile, 0x605);
    Obj_Get(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198))->inst = VarAt(ModelInst*, vars, 0x30);
    Frame_ToMatrix(((HalMatrix*)(VarAt(u8*, vars, 0x30) + 0x28)), ((ObjFrame*)(vars)), VarAt(f32, vars, 0x88));
}
RE_HOOK(0x004B56A5, Train_SwapModel);

// Per train type (vars +0xb2) gun parameters, 0x30 bytes at 0x5FF9B0: three spread vectors and the shot speeds of guns 0..2
// (gun 2 is the heavy one).
typedef struct TrainGunTable TrainGunTable;
struct TrainGunTable {
    f32 spread[3][3];
    f32 speed[3];
};
_Static_assert(sizeof(TrainGunTable) == 0x30, "TrainGunTable");
#define g_TrainGuns RE_ARRAY(0x005FF9B0, TrainGunTable)

__attribute__((noinline)) s32 __cdecl Train_AimGun_A(GameObj* obj, s32 sub);
__attribute__((noinline)) s32 __cdecl Train_AimGun_B(GameObj* obj, s32 sub);
__attribute__((noinline)) s32 __cdecl Train_AimGun_C(GameObj* obj);
__attribute__((noinline)) s32 __cdecl Train_AimGun_E(GameObj* obj);
RE_FUNC(0x00402672, void, __cdecl, AiGun_Setup, (void* gun, f32 period, f32 pause, f32 shots, f32 variance, void* callback,
                                                   f32 e, f32 f, f32 coneDeg));
#define kTrainCannonSpeed 50.0f

// 0x004B2421: AI reset. `user` is the train's block at ai+0x1a8 (move speed +0xc, tracking speed +8, flash timers
// +0x10[3] = 1.0, ramps +0x1c[3] = 0, heavy gun record at +0xb4). Types 0 (locomotive: guns A and B plus the heavy gun C)
// and 1 (carriage: callbacks 0 and 1 plus heavy gun E) arm their guns; types 0 and 3 start the speech clock again.
__attribute__((noinline)) void __cdecl Train_OnAiReset(GameObj* obj, u8* user)
{
    void* vars = obj->mem;
    u8* a = VarAt(u8*, vars, 0x34);
    VarAt(u16, vars, 0xb4) = 0;
    for (s32 i = 0; i < 3; i++) {
        VarAt(u32, vars, 0x8c + i * 4) = 0;
        VarAt(u32, vars, 0x98 + i * 4) = 0;
        *(u32*)(user + 0x10 + i * 4) = 0x3f800000;
        *(u32*)(user + 0x1c + i * 4) = 0;
    }
    VarAt(u16, vars, 0xb6) = 0;
    user[0xb3] = 0;
    *(u32*)(user + 0xc) = *(u32*)(VarAt(u8*, vars, 0x34) + 0x90);
    if (*(f32*)(user + 0xc) <= 0.0f)
        Assert_Fail("user->MoveSpeed > 0.0f", kTrainFile, 0x12c);
    VarAt(u8, vars, 0xc6) = 0;
    VarAt(u8, vars, 0xb1) = 0;
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)), VarAt(u8*, vars, 0x34));
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xa4));
    u8 type = VarAt(u8, vars, 0xb2);
    if (type == 0) {
        *(u32*)(user + 8) = *(u32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xd8);
        if (*(f32*)(user + 8) <= 0.0f)
            Assert_Fail("user->TrackingSpeed > 0.0f", kTrainFile, 0x139);
        a = VarAt(u8*, vars, 0x34);
        Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0xd0), *(f32*)(a + g_Difficulty * 4 + 0xd4),
                      *(f32*)(a + g_Difficulty * 4 + 0xdc), *(f32*)(a + g_Difficulty * 4 + 0xe0));
        a = VarAt(u8*, vars, 0x34);
        Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0xe4), *(s32*)(a + 0xe8), *(s32*)(a + 0xec), *(s32*)(a + 0xf0),
                    ((void*)(Train_AimGun_A)), 0, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[0], 15.0f, 0);
        Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0xe4), *(s32*)(a + 0xe8), *(s32*)(a + 0xec), *(s32*)(a + 0xf0),
                    ((void*)(Train_AimGun_B)), 1, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[1], 15.0f, 0);
        AiGun_Setup(user + 0xb4, *(f32*)(a + 0x108), *(f32*)(a + 0x10c), *(f32*)(a + 0x110), *(f32*)(a + 0x114),
                    ((void*)(Train_AimGun_C)), g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[2], kTrainCannonSpeed, 0.0f);
        VarAt(u8, vars, 0xfc) = 3;
        VarAt(u8, vars, 0xfd) = 0;
        g_TrainSpeechTimeA = 0.0f;
    } else if (type == 1) {
        *(u32*)(user + 8) = *(u32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xd8);
        if (*(f32*)(user + 8) <= 0.0f)
            Assert_Fail("user->TrackingSpeed > 0.0f", kTrainFile, 0x149);
        a = VarAt(u8*, vars, 0x34);
        Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0xd0), *(f32*)(a + g_Difficulty * 4 + 0xd4),
                      *(f32*)(a + g_Difficulty * 4 + 0xdc), *(f32*)(a + g_Difficulty * 4 + 0xe0));
        a = VarAt(u8*, vars, 0x34);
        Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0xe4), *(s32*)(a + 0xe8), *(s32*)(a + 0xec), *(s32*)(a + 0xf0),
                    ((void*)(Train_AimGunCallback0)), 0, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[0], 15.0f, 0);
        Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0xe4), *(s32*)(a + 0xe8), *(s32*)(a + 0xec), *(s32*)(a + 0xf0),
                    ((void*)(Train_AimGunCallback1)), 1, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[1], 15.0f, 0);
        AiGun_Setup(user + 0xb4, *(f32*)(a + 0x108), *(f32*)(a + 0x10c), *(f32*)(a + 0x110), *(f32*)(a + 0x114),
                    ((void*)(Train_AimGun_E)), g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[2], kTrainCannonSpeed, 0.0f);
    } else if (type == 3) {
        VarAt(u8, vars, 0xfc) = 3;
        VarAt(u8, vars, 0xfd) = 0;
        g_TrainSpeechTimeB = 0.0f;
    }
}
RE_HOOK(0x004B2421, Train_OnAiReset);

// 0x004B2AB5: gun 0 callback (type 0): locator "a" (burst index = sub locator). The first shot of a burst (sub != 3)
// restarts the gun timer; sub 0 also resets the flash timer +0x10 of the user block. Fires weapon 2 at the locator.
__attribute__((noinline)) s32 __cdecl Train_AimGun_A(GameObj* obj, s32 sub)
{
    void* vars = obj->mem;
    u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    ObjFrame gun;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a")), sub, &gun, NULL, 0);
    if (sub != 3) {
        Ai_SetGunTarget(VarAt(void*, vars, 0x38), 0.033333335f, 0);
        if (sub == 0)
            *(u32*)(user + 0x10) = 0;
    }
    f32 turn = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xf4);
    if (turn != 0.0f)
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gun, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[0], turn);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gun, g_TrainGuns[VarAt(u8, vars, 0xb2)].spread[0], 0,
                      g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[0], delay);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 15.0f, 0.31f, 0x1d, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B2AB5, Train_AimGun_A);

// 0x004B2C02: gun 1 callback (type 0): locator "b"; at sub 0 restarts the gun-1 timer and the flash timer +0x14.
__attribute__((noinline)) s32 __cdecl Train_AimGun_B(GameObj* obj, s32 sub)
{
    void* vars = obj->mem;
    u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    ObjFrame gun;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("b")), sub, &gun, NULL, 0);
    if (sub == 0) {
        Ai_SetGunTarget(VarAt(void*, vars, 0x38), 0.033333335f, 1);
        *(u32*)(user + 0x14) = 0;
    }
    f32 turn = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xf4);
    if (turn != 0.0f)
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gun, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[1], turn);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 1, &delay) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gun, g_TrainGuns[VarAt(u8, vars, 0xb2)].spread[1], 0,
                      g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[1], delay);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 15.0f, 0.3f, 0xd, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B2C02, Train_AimGun_B);

// 0x004B2D49: heavy gun of the locomotive: locator "c" cycles through five positions (+0xb6), the shot (weapon 0xb) is
// told by message 10 who to hit (the shell init: leader = AI target).
__attribute__((noinline)) s32 __cdecl Train_AimGun_C(GameObj* obj)
{
    void* vars = obj->mem;
    u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    ObjFrame gun;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("c")), VarAt(s16, vars, 0xb6), &gun, NULL, 0);
    VarAt(u16, vars, 0xb6) = (u16)((VarAt(s16, vars, 0xb6) + 1) % 5);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, (s32)(user + 0xb4), &delay) == 1) {
        ShellInit init;
        init.type = 0;
        init.leader = Ai_GetTargetId(VarAt(void*, vars, 0x38));
        init.life = 0.033333335f;
        init.p8 = 5.0f;
        init.pC = 6.0f;
        init.minusOne = 10.0f;   // (the field is -1.0 for the other users of this block)
        init.mode = 1;
        u16 shot = Ai_FireWeapon(VarAt(void*, vars, 0x38), 0xb, &gun, NULL, 0, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[2],
                                 delay);
        if (shot != 0xffff)
            msg_SendToList(shot, 10, &init);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 15.0f, 0.3f, 0x30, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B2D49, Train_AimGun_C);

// 0x004B2EAD: twin gun of type 1 cars, `which` 0 (front, locators "a" 0/1) or 1 (back, locators "b" / "a"; the AI is
// asked with the forward vector flipped for the rear one). Both barrels fire (weapon 2) when both aim checks pass.
__attribute__((noinline)) s32 __cdecl Train_AimGun_D(GameObj* obj, s32 burst, s32 which)
{
    (void)burst;
    void* vars = obj->mem;
    u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    ObjFrame gunA, gunB;
    HalMatrix m;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)(which == 0 ? "a" : "b")), 0, &gunA, &m, 0);
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)(which == 0 ? "a" : "b")), 1, &gunB, &m, 1);
    f32 turn = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xf4);
    if (turn != 0.0f) {
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gunA, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[which], turn);
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gunB, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[which], turn);
    }
    f32 delayA, delayB;
    bool ok;
    if (which == 0) {
        ok = AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunA, 0, &delayA) == 1 &&
             AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunB, 0, &delayB) == 1;
    } else {
        HalVec3 saved = *((HalVec3*)(((u8*)(vars)) + 0xc));
        VarAt(f32, vars, 0xc) = VarAt(f32, vars, 0xc) * -1.0f;
        VarAt(f32, vars, 0x10) = VarAt(f32, vars, 0x10) * -1.0f;
        VarAt(f32, vars, 0x14) = VarAt(f32, vars, 0x14) * -1.0f;
        ok = AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunA, 1, &delayA) == 1 &&
             AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gunB, 1, &delayB) == 1;
        *((HalVec3*)(((u8*)(vars)) + 0xc)) = saved;
    }
    if (ok) {
        *(u32*)(user + 0x10 + which * 4) = 0;
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunA, g_TrainGuns[VarAt(u8, vars, 0xb2)].spread[which], 0,
                      g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[which], delayA);
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunB, g_TrainGuns[VarAt(u8, vars, 0xb2)].spread[which], 0,
                      g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[which], delayB);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 15.0f, 0.3f, 0xd, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B2EAD, Train_AimGun_D);

// 0x004B3251: heavy gun of type 1 cars: locator "c" (sub = +0xb6, toggling 0/1 each call). The AI is asked with the
// forward vector flipped; weapon 0xb fires when the check passes. The firing sound is played in both cases... only on a hit.
__attribute__((noinline)) s32 __cdecl Train_AimGun_E(GameObj* obj)
{
    void* vars = obj->mem;
    u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    HalVec3 saved = *((HalVec3*)(((u8*)(vars)) + 0xc));
    VarAt(f32, vars, 0xc) = VarAt(f32, vars, 0xc) * -1.0f;
    VarAt(f32, vars, 0x10) = VarAt(f32, vars, 0x10) * -1.0f;
    VarAt(f32, vars, 0x14) = VarAt(f32, vars, 0x14) * -1.0f;
    ObjFrame gun;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("c")), VarAt(s16, vars, 0xb6), &gun, NULL, 0);
    f32 turn = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xf4);
    if (turn != 0.0f)
        Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gun, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[2], turn);
    f32 delay;
    u8 aimed = AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, (s32)(user + 0xb4), &delay);
    *((HalVec3*)(((u8*)(vars)) + 0xc)) = saved;
    VarAt(u16, vars, 0xb6) = VarAt(u16, vars, 0xb6) ^ 1;
    if (aimed == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 0xb, &gun, NULL, 0, g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[2], delay);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 15.0f, 0.3f, 0x30, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B3251, Train_AimGun_E);

void __cdecl TexAnim_Play(u16 idx, f32 fps, u16 flags);   // src/main/tex_anim.c
void __cdecl TexAnim_SetSpeed(u16 idx, f32 fps);
RE_FUNC(0x004027BC, void, __cdecl, AiGun_Update, (void* ai, void* gun, f32 dt, s32 unused));

// 0x004B33F5: formation following (types 0 and 1 and anything above 4; types 2..4 do nothing). For every gun (two for type 0,
// else three) the train's frame is tilted by the gun's pitch +0x98[i] / yaw +0x8c[i] and the AI asked whether the target is
// in range (gun 0: player range, gun 1: the cone from the actor; type 1 asks backwards); if so the gun timer runs. Then,
// for type 0 only and only once the actor's trigger flag (+0x128) / counter (+0x12c, +0x130) allow it, the train switches
// to its attack behaviour once (wander cone 180, texture animation +0xc8 runs at 5000 fps and is stopped again three
// calls later) and the heavy gun timer (user block +0xb4) runs.
__attribute__((noinline)) void __cdecl Train_UpdateFollow(void* vars, f32 dt)
{
    u8 type = VarAt(u8, vars, 0xb2);
    if (type >= 2 && type <= 4)
        return;
    u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    for (s32 i = 0; i < (type != 0) + 2; i++) {
        if (Ai_HasTarget(VarAt(void*, vars, 0x38)) != 1)
            continue;
        u8 saved[0x30];
        u8 inRange = 0;
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt(f32, vars, 0x98 + i * 4), VarAt(f32, vars, 0x8c + i * 4));
        u8* a = VarAt(u8*, vars, 0x34);
        switch (VarAt(u8, vars, 0xb2)) {
        case 0:
            if (i == 0)
                inRange = Ai_TargetInPlayerRange(VarAt(void*, vars, 0x38));
            else if (i == 1)
                inRange = Ai_TargetInCone(VarAt(void*, vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0x104),
                                          *(f32*)(a + g_Difficulty * 4 + 0x100));
            break;
        case 1:
            if (i == 0) {
                inRange = Ai_TargetInPlayerRange(VarAt(void*, vars, 0x38));
            } else {
                HalVec3 fwd = *((HalVec3*)(((u8*)(vars)) + 0xc));
                VarAt(f32, vars, 0xc) = VarAt(f32, vars, 0xc) * -1.0f;
                VarAt(f32, vars, 0x10) = VarAt(f32, vars, 0x10) * -1.0f;
                VarAt(f32, vars, 0x14) = VarAt(f32, vars, 0x14) * -1.0f;
                inRange = Ai_TargetInCone(VarAt(void*, vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0x104),
                                          *(f32*)(a + g_Difficulty * 4 + 0x100));
                *((HalVec3*)(((u8*)(vars)) + 0xc)) = fwd;
            }
            break;
        default:
            continue;   // (the frame is left tilted: original quirk, only reachable for types above 4)
        }
        if (inRange == 1) {
            switch (i) {
            case 0: Ai_UpdateGun(VarAt(void*, vars, 0x38), dt, 0, 0); break;
            case 1: Ai_UpdateGun(VarAt(void*, vars, 0x38), dt, 0, 1); break;
            case 2: AiGun_Update(VarAt(void*, vars, 0x38), user + 0xb4, dt, 0); break;
            }
        }
        memcpy(vars, saved, sizeof saved);
    }
    if (VarAt(u8, vars, 0xb2) != 0)
        return;
    u8* a = VarAt(u8*, vars, 0x34);
    if (*(s32*)(a + 0x128) != 0 && g_GameFlags[*(s32*)(a + 0x128)] == 0)
        return;
    if (*(s32*)(a + 0x12c) != 0 && g_GameCounters[*(s32*)(a + 0x12c)] < *(s32*)(a + 0x130))
        return;
    if (user[0xb3] == 0) {
        user[0xb3] = 1;
        Ai_InitWander(VarAt(void*, vars, 0x38), 180.0f, *(f32*)(a + g_Difficulty * 4 + 0xd4),
                      *(f32*)(a + g_Difficulty * 4 + 0xdc), *(f32*)(a + g_Difficulty * 4 + 0xe0));
        TexAnim_Play(VarAt(u16, vars, 0xc8), 5000.0f, 0);
        VarAt(u8, vars, 0xc7) = 0;
    }
    switch (VarAt(u8, vars, 0xc7)) {
    case 3:
        TexAnim_SetSpeed(VarAt(u16, vars, 0xc8), 0.0f);
        VarAt(u8, vars, 0xc7) = VarAt(u8, vars, 0xc7) + 1;
        break;
    case 4:
        break;
    default:
        VarAt(u8, vars, 0xc7) = VarAt(u8, vars, 0xc7) + 1;
        break;
    }
    AiGun_Update(VarAt(void*, vars, 0x38), user + 0xb4, dt, 0);
}
RE_HOOK(0x004B33F5, Train_UpdateFollow);

// Per train type (vars +0xb2) aiming table of the gun mounts (0x90 bytes at 0x5FFAC4): aim offset relative to the target
// (scaled by vars +0x88), added angle, and yaw / pitch limits, three entries each (one per gun).
typedef struct TrainAimTable TrainAimTable;
struct TrainAimTable {
    f32 aim[3][3];      // +0x00
    f32 tilt[3];        // +0x24 nonzero = the mount may turn all the way round
    f32 yawMax[3];      // +0x30
    f32 yawMin[3];      // +0x3c
    f32 pitchMax[3];    // +0x48
    f32 pitchMin[3];    // +0x54
    f32 recoil[3];      // +0x60 how far the barrels slide back, per unit of recoil (user +0x1c)
    f32 unused[9];      // +0x6c
};
_Static_assert(sizeof(TrainAimTable) == 0x90, "TrainAimTable");
#define g_TrainAim RE_ARRAY(0x005FFAC4, TrainAimTable)

// The gun mount has no target: its yaw (+0x8c[i]) and pitch (+0x98[i]) turn back to straight ahead.
static void Train_RelaxMount(void* vars, s32 i, f32 dt, const u8* user)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FF910)));   // (0, 0, 1)
    HalMatrix m;
    HalVec3 cur, axis, target;
    hal_MtxSetRotX(&m, VarAt(f32, vars, 0x98 + i * 4));
    hal_MtxRotateY(&m, VarAt(f32, vars, 0x8c + i * 4));
    hal_MtxTransformPoint(&m, kForward, &cur);
    f32 angle = Math_Acos(hal_VecDot(kForward, &cur)) * 57.29578f;
    if (!(angle > 0.001f)) {
        Train_StopLoopSfx_A(vars);
        return;
    }
    if (angle > 10.0f)
        Train_StartLoopSfx_27(vars);
    if (dt * 30.0f * *(f32*)(user + 8) < angle)
        angle = dt * 30.0f * *(f32*)(user + 8);
    hal_VecCross(&axis, &cur, kForward);
    hal_VecNormalize(&axis);
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, &axis, angle);
    hal_QuatRotateVector(&q, &cur, &target);
    axis.x = target.x;
    axis.y = 0.0f;
    axis.z = target.z;
    angle = Train_SignedAngleXZ(kForward, &axis);
    hal_MtxSetRotY(&m, -angle);
    hal_MtxTransformPoint(&m, &target, &axis);
    axis.x = 0.0f;
    VarAt(f32, vars, 0x8c + i * 4) = angle;
    VarAt(f32, vars, 0x98 + i * 4) = Train_SignedAnglePitch(kForward, &axis);
}

// 0x004B4473: type 0 (locomotive): the two gun mounts (yaw +0x8c[i], pitch +0x98[i]) track the target; the yaw is not
// used (stays 0), only the pitch follows, limited by the table. The mount sound starts when it turns more than 10 degrees.
__attribute__((noinline)) void __cdecl Train_UpdateMove_B(void* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FF910)));
    u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    for (s32 i = 0; i < (VarAt(u8, vars, 0xb2) != 0) + 2; i++) {
        HalMatrix m, inv;
        Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
        hal_MtxInverse(&inv, &m);
        if (Ai_HasTarget(VarAt(void*, vars, 0x38)) == 1 && Ai_TargetInRange(VarAt(void*, vars, 0x38)) == 1) {
            const TrainAimTable* t = &g_TrainAim[VarAt(u8, vars, 0xb2)];
            u8 targetBuf[0x30];
            f32* tf = Ai_GetTargetFrame(VarAt(void*, vars, 0x38), ((f32*)(targetBuf)));
            HalVec3 local, dir, cur, axis;
            hal_MtxTransformPoint(&inv, ((HalVec3*)(tf)), &local);
            local.x = 0.0f;
            local.y = t->aim[i][1] * VarAt(f32, vars, 0x88) + local.y;
            local.z = t->aim[i][2] * VarAt(f32, vars, 0x88) + local.z;
            hal_VecNormalizeTo(&dir, &local);
            hal_MtxSetRotX(&m, VarAt(f32, vars, 0x98 + i * 4));
            hal_MtxRotateY(&m, VarAt(f32, vars, 0x8c + i * 4));
            hal_MtxTransformPoint(&m, kForward, &cur);
            f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
            if (!(angle > 0.001f)) {
                Train_StopLoopSfx_A(vars);
                continue;
            }
            u8 moving = 0;
            if (angle > 10.0f)
                moving = 1;
            if (dt * 30.0f * *(f32*)(user + 8) < angle)
                angle = dt * 30.0f * *(f32*)(user + 8);
            hal_VecCross(&axis, &cur, &dir);
            hal_VecNormalize(&axis);
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &cur, &dir);
            VarAt(u32, vars, 0x8c + i * 4) = 0;
            VarAt(f32, vars, 0x98 + i * 4) = Train_SignedAnglePitch(kForward, &dir);
            f32* pitch = &VarAt(f32, vars, 0x98 + i * 4);
            if (*pitch > t->pitchMax[i]) {
                *pitch = t->pitchMax[i];
                moving = 0;
            } else if (*pitch < t->pitchMin[i]) {
                *pitch = t->pitchMin[i];
                moving = 0;
            }
            if (moving)
                Train_StartLoopSfx_27(vars);
        } else {
            Train_RelaxMount(vars, i, dt, user);
        }
    }
}
RE_HOOK(0x004B4473, Train_UpdateMove_B);

// 0x004B385E: type 1 (carriage): the three gun mounts track the target (mount 0 when the target is in range, mounts 1 and 2
// asked with the forward vector flipped and the actor's cone); like the locomotive but with yaw, an added angle per mount
// and yaw / pitch limits (a mount with a nonzero added angle can turn all the way round). Types 2..4 do nothing and
// type 0 forwards to UpdateMove_B.
__attribute__((noinline)) void __cdecl Train_UpdateMove_A(void* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FF910)));
    u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    u8 type0 = VarAt(u8, vars, 0xb2);
    if (type0 >= 2 && type0 <= 4)
        return;
    if (VarAt(u8, vars, 0xb2) == 0) {
        Train_UpdateMove_B(vars, dt);
        return;
    }
    for (s32 i = 0; i < 3; i++) {
        HalMatrix m, inv;
        Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
        hal_MtxInverse(&inv, &m);
        u8 hasTarget;
        if (VarAt(u8, vars, 0xb2) != 1)
            return;
        if (i == 0) {
            hasTarget = Ai_HasTarget(VarAt(void*, vars, 0x38)) == 1 && Ai_TargetInRange(VarAt(void*, vars, 0x38)) == 1;
        } else if (i > 0 && i <= 2) {
            HalVec3 fwd = *((HalVec3*)(((u8*)(vars)) + 0xc));
            VarAt(f32, vars, 0xc) = VarAt(f32, vars, 0xc) * -1.0f;
            VarAt(f32, vars, 0x10) = VarAt(f32, vars, 0x10) * -1.0f;
            VarAt(f32, vars, 0x14) = VarAt(f32, vars, 0x14) * -1.0f;
            u8* a = VarAt(u8*, vars, 0x34);
            hasTarget = Ai_HasTarget(VarAt(void*, vars, 0x38)) == 1 &&
                        Ai_TargetInCone(VarAt(void*, vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0xfc),
                                        *(f32*)(a + g_Difficulty * 4 + 0xf8)) == 1;
            *((HalVec3*)(((u8*)(vars)) + 0xc)) = fwd;
        } else {
            continue;
        }
        if (hasTarget != 1) {
            Train_RelaxMount(vars, i, dt, user);
            continue;
        }
        const TrainAimTable* t = &g_TrainAim[VarAt(u8, vars, 0xb2)];
        u8 targetBuf[0x30];
        f32* tf = Ai_GetTargetFrame(VarAt(void*, vars, 0x38), ((f32*)(targetBuf)));
        HalVec3 local, dir, cur, axis, target;
        hal_MtxTransformPoint(&inv, ((HalVec3*)(tf)), &local);
        local.x = t->aim[i][0] * VarAt(f32, vars, 0x88) + local.x;
        local.y = t->aim[i][1] * VarAt(f32, vars, 0x88) + local.y;
        local.z = t->aim[i][2] * VarAt(f32, vars, 0x88) + local.z;
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, VarAt(f32, vars, 0x98 + i * 4) + t->tilt[i]);
        hal_MtxRotateY(&m, VarAt(f32, vars, 0x8c + i * 4));
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Train_StopLoopSfx_A(vars);
            continue;
        }
        u8 moving = 0;
        if (angle > 10.0f)
            moving = 1;
        if (dt * 30.0f * *(f32*)(user + 8) < angle)
            angle = dt * 30.0f * *(f32*)(user + 8);
        hal_VecCross(&axis, &cur, &dir);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &target);
        axis.x = target.x;
        axis.y = 0.0f;
        axis.z = target.z;
        angle = Train_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle + t->tilt[i]);
        hal_MtxTransformPoint(&m, &target, &axis);
        axis.x = 0.0f;
        f32* yaw = &VarAt(f32, vars, 0x8c + i * 4);
        f32* pitch = &VarAt(f32, vars, 0x98 + i * 4);
        *yaw = angle + t->tilt[i];
        *pitch = Train_SignedAnglePitch(kForward, &axis) + t->tilt[i];
        if (t->tilt[i] == 0.0f) {
            if (*yaw > t->yawMax[i]) {
                *yaw = t->yawMax[i];
                moving = 0;
            } else if (*yaw < t->yawMin[i]) {
                *yaw = t->yawMin[i];
                moving = 0;
            }
            if (*pitch > t->pitchMax[i]) {
                *pitch = t->pitchMax[i];
                moving = 0;
            } else if (*pitch < t->pitchMin[i]) {
                *pitch = t->pitchMin[i];
                moving = 0;
            }
        } else {
            if (*yaw > 180.0f) {
                if (360.0f - *yaw > t->yawMax[i]) {
                    *yaw = 360.0f - t->yawMax[i];
                    moving = 0;
                }
            } else if (*yaw > t->yawMax[i]) {
                *yaw = t->yawMax[i];
                moving = 0;
            }
            if (*pitch > 180.0f) {
                if (360.0f - *pitch > t->pitchMax[i]) {
                    *pitch = 360.0f - t->pitchMax[i];
                    moving = 0;
                }
            } else if (-*pitch < t->pitchMin[i]) {
                *pitch = -t->pitchMin[i];
                moving = 0;
            }
        }
        if (moving)
            Train_StartLoopSfx_27(vars);
    }
}
RE_HOOK(0x004B385E, Train_UpdateMove_A);

// 0x004B4ACE: finds the cars of the train once, after the countdown (+0xfc) ran out: follows the chain of coach links
// of the train's actor record (a car may link on to the next one, the link format depends on the car kind), up to 16
// cars. Fills the actor ids (+0xca), the alive flags (+0xea) and the car count (+0xfa).
__attribute__((noinline)) void __cdecl Train_FindLinkedCars(void* vars)
{
    if (VarAt(u8, vars, 0xfd) != 0)
        return;
    VarAt(s8, vars, 0xfc) = VarAt(s8, vars, 0xfc) - 1;
    if (VarAt(s8, vars, 0xfc) > 0)
        return;
    VarAt(u8, vars, 0xfd) = 1;
    u8* p = VarAt(u8*, vars, 0x34);
    u8* lnk;
    s32 count = 1;
    if (VarAt(u8, vars, 0xb2) == 0) {
        if (VarAt(s32, p, 0x134) > 1)
            Assert_Fail("train->l3dParam->num_lnk_CoachLinks <= 1", kTrainFile, 0x503);
        if (VarAt(s32, p, 0x134) == 0) {
            VarAt(u16, vars, 0xfa) = 0;
            return;
        }
        lnk = p + 0x134 + VarAt(s32, p, 0x138);
    } else {
        if (VarAt(s32, p, 0xd4) > 1)
            Assert_Fail("p->num_lnk_CoachLinks <= 1", kTrainFile, 0x50e);
        if (VarAt(s32, p, 0xd4) == 0) {
            VarAt(u16, vars, 0xfa) = 0;
            return;
        }
        lnk = p + 0xd4 + VarAt(s32, p, 0xd8);
    }
    s32 i = 0;
    for (; i < 16 && count != 0; i++) {
        if (VarAt(u16, lnk, 0) != 0)
            Assert_Fail("lnk->Cat == L3D_CAT_TYPE_GEOMETRY", kTrainFile, 0x518);
        u8* rec = ((u8**)(VarAt(u8*, g_LevelActors, 4)))[VarAt(u16, lnk, 2)];
        VarAt(u16, vars, 0xca + i * 2) = VarAt(u16, rec, 6);
        if (VarAt(u16, vars, 0xca + i * 2) == 0xffff)
            Assert_Fail("train->LinkID[i] != NODE_NIL", kTrainFile, 0x51b);
        VarAt(u8, vars, 0xea + i) = 1;
        s32 ofs;
        switch (VarAt(u16, rec, 0)) {
        case 0x2f: ofs = 0x134; break;
        case 0x30: ofs = 0x11c; break;
        case 0x31: ofs = 0xc8; break;
        case 0x34: ofs = 0xd4; break;
        case 0x35: ofs = 0xc8; break;
        default:
            Assert_Fail("0", kTrainFile, 0x543);
            continue;
        }
        count = VarAt(s32, rec, ofs);
        lnk = rec + ofs + VarAt(s32, rec, ofs + 4);
    }
    VarAt(u16, vars, 0xfa) = ((u16)(i));
}
RE_HOOK(0x004B4ACE, Train_FindLinkedCars);

// 0x004B4EE8: while alive, builds the matrices of the gun nodes: each of the three mounts turns about Y (+0x8c[i]) on
// the base node (+0x3c), tilts about X (+0x98[i]) on the barrel node (+0x48) and the muzzle node (+0x54) slides back
// with the recoil (user +0x1c[i]). Mount 0's barrel slides too when the muzzle node is missing. Then the car matrix.
__attribute__((noinline)) void __cdecl Train_UpdateDrawFrames(void* vars)
{
    u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) > 0) {
        for (s32 i = 0; i < 3; i++) {
            const TrainAimTable* t = &g_TrainAim[VarAt(u8, vars, 0xb2)];
            if (VarAt(u8*, vars, 0x3c + i * 4) != NULL) {
                HalMatrix* m = ((HalMatrix*)(VarAt(u8*, vars, 0x3c + i * 4) + 0x1c));
                u8* info = VarAt(u8*, vars, 0x60 + i * 4);
                Obj_NodeMatrixBegin(m, info);
                hal_MtxRotateY(m, VarAt(f32, vars, 0x8c + i * 4));
                Obj_NodeMatrixEnd(m, info);
            }
            if (VarAt(u8*, vars, 0x48 + i * 4) != NULL) {
                HalMatrix* m = ((HalMatrix*)(VarAt(u8*, vars, 0x48 + i * 4) + 0x1c));
                u8* info = VarAt(u8*, vars, 0x6c + i * 4);
                Obj_NodeMatrixBegin(m, info);
                if (VarAt(u32, vars, 0x54 + i * 4) == 0)
                    hal_MtxAddTranslation(m, 0.0f, 0.0f, -VarAt(f32, user, 0x1c + i * 4) * t->recoil[i]);
                hal_MtxRotateX(m, VarAt(f32, vars, 0x98 + i * 4));
                Obj_NodeMatrixEnd(m, info);
            }
            if (VarAt(u8*, vars, 0x54 + i * 4) != NULL) {
                HalMatrix* m = ((HalMatrix*)(VarAt(u8*, vars, 0x54 + i * 4) + 0x1c));
                u8* info = VarAt(u8*, vars, 0x78 + i * 4);
                Obj_NodeMatrixBegin(m, info);
                hal_MtxAddTranslation(m, 0.0f, 0.0f, -VarAt(f32, user, 0x1c + i * 4) * t->recoil[i]);
                Obj_NodeMatrixEnd(m, info);
            }
        }
    }
    Frame_ToMatrix(((HalMatrix*)(VarAt(u8*, vars, 0x30) + 0x28)), ((ObjFrame*)(vars)), VarAt(f32, vars, 0x88));
}
RE_HOOK(0x004B4EE8, Train_UpdateDrawFrames);

// 0x004B5453: a wrecked car falls: the frame is eased up to straight (at most 5 degrees a step) while it spins about
// an axis (+0xc4) by +0xbc (which grows 10 per second), gravity accumulates in +0xb8 (0.6 per second) and the
// velocity (+0x24) moves the position. Returns 1 when the car is at or below the ground height (and snaps to it).
__attribute__((noinline)) u8 __cdecl Train_UpdateSlope(void* vars, f32 dt)
{
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    f32 angle = Math_Acos(hal_VecDot(((HalVec3*)(((u8*)(vars)) + 0xc)), &up)) * 57.29578f;
    if (crt_fabs(angle) > 1.0) {
        HalVec3 axis, r;
        hal_VecCross(&axis, ((HalVec3*)(((u8*)(vars)) + 0xc)), &up);
        if (hal_VecLength(&axis) > 1e-05f) {
            HalQuat q, spin, both;
            if (angle < 0.0f)
                hal_QuatFromUnitAxisAngle(&q, &axis, angle < -5.0f ? -5.0f : angle);
            else if (angle > 0.0f)
                hal_QuatFromUnitAxisAngle(&q, &axis, angle > 5.0f ? 5.0f : angle);
            hal_QuatFromAxisIndex(&spin, VarAt(u8, vars, 0xc4), VarAt(f32, vars, 0xbc));
            VarAt(f32, vars, 0xbc) = 10.0f * dt + VarAt(f32, vars, 0xbc);
            hal_QuatMul(&spin, &q, &both);
            hal_QuatRotateVector(&both, ((HalVec3*)(((u8*)(vars)) + 0xc)), &r);
            *((HalVec3*)(((u8*)(vars)) + 0xc)) = r;
            hal_QuatRotateVector(&both, ((HalVec3*)(((u8*)(vars)) + 0x18)), &r);
            *((HalVec3*)(((u8*)(vars)) + 0x18)) = r;
            Frame_Orthonormalize(((ObjFrame*)(vars)));
        }
    }
    VarAt(f32, vars, 0xb8) = 0.6f * dt + VarAt(f32, vars, 0xb8);
    VarAt(f32, vars, 0x28) = VarAt(f32, vars, 0x28) + VarAt(f32, vars, 0xb8);
    VarAt(f32, vars, 0x0) = VarAt(f32, vars, 0x24) * dt + VarAt(f32, vars, 0x0);
    VarAt(f32, vars, 0x4) = VarAt(f32, vars, 0x28) * dt + VarAt(f32, vars, 0x4);
    VarAt(f32, vars, 0x8) = VarAt(f32, vars, 0x2c) * dt + VarAt(f32, vars, 0x8);
    f32 h = World_GetHeight(VarAt(f32, vars, 0x0), VarAt(f32, vars, 0x8), g_HeightCache, NULL);
    if (h > VarAt(f32, vars, 0x4))
        return 0;
    VarAt(f32, vars, 0x4) = h;
    return 1;
}
RE_HOOK(0x004B5453, Train_UpdateSlope);

// 0x004B5760: smoke from the wrecked train: three emitters of dark smoke fall from the car's object (id at ai +0x198),
// one at the middle and one each 0.6 in front and behind.
__attribute__((noinline)) void __cdecl Train_SpawnEffects(void* vars)
{
    ObjEmitterParams p;
    f32 offset[3];
    Particle_InitParams(&p, vars, 0);
    p.frames = g_ParticleSprites + 0xc;
    p.numFrames = 2;
    p.colors = g_ParticleColors;
    p.numColors = 16;
    p.sizeStart = 0x80;
    p.sizeEnd = 0x400;
    p.unk58 = 1.0f;
    p.flags |= 2;
    p.vel[0] = 0.0f;
    p.vel[2] = 0.0f;
    p.vel[1] = -3.0f;
    p.spreadDir = 0;
    p.spreadSide = 0;
    p.spawnRadius = 0.1f;
    p.drag = 0.8f;
    p.meshFlags |= 0x9000000;
    p.rate = 4.0f;
    p.rateDecay = p.rate / 4.0f;
    u16 attachTo = VarAt(u16, VarAt(u8*, vars, 0x38), 0x198);
    offset[0] = 0.0f;
    offset[2] = 0.0f;
    offset[1] = -0.1f;
    Particle_AttachEmitter(Particle_CreateEmitter(&p), attachTo, offset, 0.3f);
    offset[0] = 0.0f;
    offset[2] = -0.6f;
    offset[1] = -0.1f;
    Particle_AttachEmitter(Particle_CreateEmitter(&p), attachTo, offset, 0.3f);
    offset[0] = 0.0f;
    offset[2] = 0.6f;
    offset[1] = -0.1f;
    Particle_AttachEmitter(Particle_CreateEmitter(&p), attachTo, offset, 0.3f);
}
RE_HOOK(0x004B5760, Train_SpawnEffects);

// ---- round 9: the message handler ---------------------------------------------------------------------------------

u16 __cdecl TexAnim_Load(char* materialName, char* resName);   // src/main/tex_anim.c

// Per train type (vars +0xb2) node names of the three gun mounts (0x5FFAA0, stride 0x90, shared with TrainAimTable):
// base (turns about Y), barrel (tilts about X) and muzzle (recoil); a NULL name means the mount does not exist.
typedef struct TrainNodeNames TrainNodeNames;
struct TrainNodeNames {
    const char* base[3];
    const char* barrel[3];
    const char* muzzle[3];
    u8 rest[0x6c];
};
_Static_assert(sizeof(TrainNodeNames) == 0x90, "TrainNodeNames");
#define g_TrainNodeNames RE_ARRAY(0x005FFAA0, TrainNodeNames)

// Per train type shadow set-up (0x1c bytes at 0x5FF920).
typedef struct TrainShadowInfo TrainShadowInfo;
struct TrainShadowInfo {
    u32 shadow14;       // +0x00 -> Shadow +0x14
    u32 shadow10;       // +0x04 -> Shadow +0x10
    f32 halfLength;     // +0x08 (scaled by +0x88)
    f32 halfWidth;      // +0x0c
    f32 shadow04;       // +0x10 -> Shadow +0x04 (scaled)
    u32 shadow18;       // +0x14 -> Shadow +0x18
    u16 type;           // +0x18
    u16 pad;
};
_Static_assert(sizeof(TrainShadowInfo) == 0x1c, "TrainShadowInfo");
#define g_TrainShadow RE_ARRAY(0x005FF920, TrainShadowInfo)

// 0x004B0C10: message handler of the Imperial train cars (0x2f engine, 0x30 defence car, 0x31 container, 0x34 / 0x35
// rebel engine / cargo car). Vars: +0x34 actor, +0x38 AI (its user record, +0x1a8, holds the gun and sound state),
// +0x3c/+0x48/+0x54 base/barrel/muzzle nodes of three mounts (infos +0x60/+0x6c/+0x78), +0x84 draw radius, +0x88 scale,
// +0xa4 shadow, +0xa8/+0xaa/+0xac/+0xae object list nodes, +0xb0 frames out of sight, +0xb1 the guns are shot dead,
// +0xb2 type, +0xb3 explosions left, +0xb4 state (0 new, 1 running, 2 blowing up, 3 wreck moving, 4 wreck stopped),
// +0xc0 explosion timer, +0xc5 effects started, +0xc6 wreck wanted, +0xc8 hatch animation.
s32 __cdecl Train_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        const char* modelName;
        if (obj->flags & 1)
            Assert_Fail("sizeof(TRAIN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kTrainFile, 0x696);
        VarAt(u8*, vars, 0x34) = a;
        switch (*(u16*)a) {
        default:
            Assert_Fail("0", kTrainFile, 0x69e);
            // fall through
        case 0x2f: VarAt(u8, vars, 0xb2) = 0; modelName = "tr_engine"; break;
        case 0x30: VarAt(u8, vars, 0xb2) = 1; modelName = "tr_defense"; break;
        case 0x31: VarAt(u8, vars, 0xb2) = 2; modelName = "tr_container"; break;
        case 0x34: VarAt(u8, vars, 0xb2) = 3; modelName = "r_tr_engine"; break;
        case 0x35: VarAt(u8, vars, 0xb2) = 4; modelName = "r_tr_cargo"; break;
        }
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(modelName);
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("train->inst != NULL", kTrainFile, 0x6b6);
        *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = RE_ADDR(0x005FF908);
        if (VarAt(u8, vars, 0xb2) == 0) {
            VarAt(u16, vars, 0xc8) = TexAnim_Load("trn_eng_topmain", "imp_stuff/trainhatch");
            if (VarAt(u16, vars, 0xc8) == 0xffff)
                Assert_Fail("train->HatchAnimID != TEX_ANIM_ERROR", kTrainFile, 0x6bc);
        }
        VarAt(u32, vars, 0) = *(u32*)(a + 0x10);
        VarAt(u32, vars, 4) = *(u32*)(a + 0x14);
        VarAt(u32, vars, 8) = *(u32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        f32 inv = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(f32, vars, 0x88) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        VarAt(f32, vars, 0x84) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(f32, vars, 0x88);
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u8, vars, 0xb0) = 0;
        for (s32 i = 0; i < 3; i++) {
            const TrainNodeNames* names = &g_TrainNodeNames[VarAt(u8, vars, 0xb2)];
            if (names->base[i] != NULL)
                VarAt(void*, vars, 0x3c + i * 4) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), names->base[i], (void**)((u8*)vars + 0x60 + i * 4));
            else
                VarAt(u32, vars, 0x3c + i * 4) = 0;
            if (names->barrel[i] != NULL)
                VarAt(void*, vars, 0x48 + i * 4) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), names->barrel[i], (void**)((u8*)vars + 0x6c + i * 4));
            else
                VarAt(u32, vars, 0x48 + i * 4) = 0;
            if (names->muzzle[i] != NULL)
                VarAt(void*, vars, 0x54 + i * 4) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), names->muzzle[i], (void**)((u8*)vars + 0x78 + i * 4));
            else
                VarAt(u32, vars, 0x54 + i * 4) = 0;
        }
        VarAt(u16, vars, 0xa8) = List_Insert(g_ObjLists[14], obj);
        s32 cls = *(s32*)(a + 0xa4);
        VarAt(u16, vars, 0xaa) = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
        VarAt(u16, vars, 0xac) = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (*(s32*)(a + 0xa8) != 0)
            VarAt(u16, vars, 0xae) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            VarAt(u16, vars, 0xae) = 0xffff;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0xe0, obj, (void*)Train_OnAiReset, NULL);
        u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
        VarAt(f32, user, 0) = (f32)crt_fabs(Obj_RandSigned(320.0f));
        VarAt(u32, user, 4) = 0x3f800000;
        VarAt(u8, user, 0xb0) = 0;
        VarAt(u8, user, 0xb1) = 0;
        const char* pathName = (const char*)a + *(s32*)(a + 0x8c);
        if (pathName[0] != '-') {
            u8* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("Spline != NULL", kTrainFile, 0x701);
            u8* act = VarAt(u8*, vars, 0x34);
            AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), link, VarAt(f32, user, 0xc), *(f32*)(act + 0x9c),
                              *(u32*)(act + 0x94), *(u32*)(act + 0x98), 0);
            AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 3, 0);
            Train_StartLoopSfx_45(vars);
        }
        const TrainShadowInfo* si = &g_TrainShadow[VarAt(u8, vars, 0xb2)];
        VarAt(void*, vars, 0xa4) = Shadow_Create(si->halfWidth * VarAt(f32, vars, 0x88), si->halfLength * VarAt(f32, vars, 0x88), si->type);
        VarAt(u32, VarAt(u8*, vars, 0xa4), 0x14) = si->shadow14;
        VarAt(f32, VarAt(u8*, vars, 0xa4), 4) = si->shadow04 * VarAt(f32, vars, 0x88);
        VarAt(u32, VarAt(u8*, vars, 0xa4), 0x10) = si->shadow10;
        VarAt(u32, VarAt(u8*, vars, 0xa4), 0x18) = si->shadow18;
        break;
    }
    case MSG_DESTROY: {
        Train_StopLoopSfx_A(vars);
        Train_StopLoopSfx_B(vars);
        if (VarAt(void*, vars, 0xa4) != NULL)
            gsys_free(VarAt(void*, vars, 0xa4));
        u8* a = VarAt(u8*, vars, 0x34);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0, (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        Train_UpdateTimers(vars, dt * 4.0f);
        switch (VarAt(s16, vars, 0xb4)) {
        case 0:
            VarAt(s16, vars, 0xb4) = 1;
            // fall through
        case 1:
            L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            Train_UpdateWheelRoll(vars, dt);
            Train_UpdateDrawFrames(vars);
            switch (VarAt(u8, vars, 0xb2)) {
            case 0:
                Train_FindLinkedCars(vars);
                Train_ChainExplosion(vars);
                // fall through
            case 1:
                if (VarAt(u8, vars, 0xb1) == 0) {           // the guns are still alive
                    u8* a = VarAt(u8*, vars, 0x34);
                    Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), *(s32*)(a + 0xc8), *(s32*)(a + 0xcc), dt);
                    Train_UpdateMove_A(vars, dt);
                    Train_UpdateFollow(vars, dt);
                }
                break;
            case 3:
                Train_FindLinkedCars(vars);
                Train_ChainExplosion(vars);
                break;
            default: break;
            }
            break;
        case 2:                                             // blowing up: small explosions, then the big one
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            Train_UpdateWheelRoll(vars, dt);
            Train_UpdateDrawFrames(vars);
            if (VarAt(u8, vars, 0xc5) == 0) {
                VarAt(u8, vars, 0xc5) = 1;
                Train_SpawnEffects(vars);
            } else {
                VarAt(f32, vars, 0xc0) = VarAt(f32, vars, 0xc0) - dt;
                if (!(VarAt(f32, vars, 0xc0) > 0.0f)) {
                    VarAt(f32, vars, 0xc0) = (f32)(crt_rand() % 4) * 0.03333333507180214f;
                    VarAt(s8, vars, 0xb3) = VarAt(s8, vars, 0xb3) - 1;
                    if (VarAt(s8, vars, 0xb3) > 0) {
                        HalVec3 p;
                        p.x = Obj_RandSigned(640.0f) + VarAt(f32, vars, 0);
                        p.y = VarAt(f32, vars, 4) - 0.6000000238418579f;
                        p.z = Obj_RandSigned(64.0f) + VarAt(f32, vars, 8);
                        f32 size = (f32)(crt_fabs(Obj_RandSigned(64.0f)) + 1.0);
                        Explosion_Spawn(&p, size);
                        Train_PlaySfx_2a((HalVec3*)vars);
                    } else {
                        Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x84) * 3.0f);
                        Train_PlaySfx_23((HalVec3*)vars);
                        if (VarAt(u8, vars, 0xb2) == 0 || VarAt(u8, vars, 0xb2) == 3)
                            VarAt(u8, vars, 0xc6) = 1;
                        else
                            Train_SwapModel(vars);
                        if (VarAt(u8, vars, 0xc6) == 0)
                            VarAt(s16, vars, 0xb4) = 3;
                        else
                            VarAt(s16, vars, 0xb4) = 4;
                        VarAt(u32, vars, 0xb8) = 0;
                        VarAt(u32, vars, 0xbc) = 0;
                        VarAt(u8, vars, 0xc4) = (crt_rand() & 1) ? 2 : 5;
                    }
                }
            }
            break;
        case 4: {                                           // wreck: slides down the slope, then blows up for good
            u8 stopped = Train_UpdateSlope(vars, dt);
            Train_UpdateDrawFrames(vars);
            if (stopped == 1) {
                s32 count = crt_rand() % 5 + 5;
                HalVec3 p, v;
                for (s32 i = 0; i < count; i++) {
                    Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x84) / 2.0f, 0x5a, 0, 0);
                    p.x = p.x + VarAt(f32, vars, 0);
                    p.y = p.y + VarAt(f32, vars, 4);
                    p.z = p.z + VarAt(f32, vars, 8);
                    Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                    f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
                    f32 life = ((f32)(crt_fabs(Obj_RandSigned(25.600000381469727f)) + 2.0));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(32.0f) * 5.0f) + 20.0));
                    Sfx_SpawnDebris(&p, &v, spin, life, scale);
                }
                Sfx_SpawnSmokeEmitter((HalVec3*)vars, (s16)0xffff, 2.0f, 1.5f, 1.2000000476837158f, 0.800000011920929f);
                u8 frame[0x30];
                f32 extents[3], center[3];
                hal_MemCopy(frame, vars, 0x30);
                Sfx_GetObjectExtents(obj->id, extents, center);
                ((f32*)frame)[0] = ((f32*)frame)[0] + center[0];
                ((f32*)frame)[1] = ((f32*)frame)[1] + center[1];
                ((f32*)frame)[2] = ((f32*)frame)[2] + center[2];
                Sfx_SpawnShockwave(2, frame, NULL, VarAt(f32, vars, 0x84) * 0.699999988079071f, VarAt(f32, vars, 0x84) * 1.100000023841858f, 0.5f);
                Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x84) * 3.5f);
                Train_PlaySfx_23((HalVec3*)vars);
                Obj_Delete(obj->id);
                return 1;
            }
            break;
        }
        case 3:                                             // wreck moving on: stops when the wreck is wanted
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            Train_UpdateWheelRoll(vars, dt);
            Train_UpdateDrawFrames(vars);
            if (VarAt(u8, vars, 0xc6) != 0)
                VarAt(s16, vars, 0xb4) = 4;
            break;
        default: break;
        }
        if (*(s32*)(VarAt(u8*, vars, 0x34) + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u8, vars, 0xb0) = 0;
        } else {
            VarAt(u8, vars, 0xb0) = VarAt(u8, vars, 0xb0) + g_FrameTicks;
            if (VarAt(s8, vars, 0xb0) > 0x14) {             // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        u8* user = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
        if (VarAt(u8, user, 0xb0) != 0)
            snd3d_SetEmitter(user + 0x28, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x6e);
        if (VarAt(u8, user, 0xb1) != 0)
            snd3d_SetEmitter(user + 0x6c, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), VarAt(u8, user, 0xb2));
        Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x84));
        if (VarAt(void*, vars, 0xa4) != NULL)
            Shadow_Draw(args[2], args[0], (ObjFrame*)vars, VarAt(void*, vars, 0xa4));
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        Train_OnHit(vars, hit);
        if (hit->type == 0xc) {                             // fire: the guns take damage on their own counter
            if (hit->pos != NULL) {
                HalVec3 at;
                Sfx_BacktrackPos(hit->pos, NULL, (f32*)&at, 0.05000000074505806f);
                Fireball_Spawn(&at, 0.4000000059604645f);
            }
            Train_PlaySfx_35((HalVec3*)vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            s32* counters = (s32*)(VarAt(u8*, vars, 0x34) + 0xc4);
            if (VarAt(u8, vars, 0xb1) == 0) {
                counters[g_Difficulty] = counters[g_Difficulty] - hit->damage;
                if (counters[g_Difficulty] <= 0) {
                    VarAt(u8, vars, 0xb1) = 1;
                    u8* a = VarAt(u8*, vars, 0x34);
                    Actor_ApplyFlags(*(s32*)(a + 0xb4), *(s32*)(a + 0xb8), *(s32*)(a + 0xac), *(s32*)(a + 0xb0),
                                     *(s32*)(a + 0xbc), *(s32*)(a + 0xc0));
                    for (s32 i = 0; i < 6; i++)
                        Sfx_SpawnBurningWreck(NULL, obj->id, 0.4000000059604645f, 1);
                }
            }
        } else if (hit->type == 0xb && hit->unk_02 == obj->id) {
            // an explosion of this very car: ignored
        } else if (Ai_GetHealth(ai) > 0) {
            u8* a = VarAt(u8*, vars, 0x34);
            Sfx_SpawnImpactByType((u8*)data);
            Train_PlaySfx_2a((HalVec3*)vars);
            // the engine (type 0) and the reverse engine (type 3) are invulnerable until a mission flag / counter is met
            if (VarAt(u8, vars, 0xb2) == 0) {
                if (*(s32*)(a + 0x11c) != 0 && g_GameFlags[*(s32*)(a + 0x11c)] == 0)
                    goto hitDone;
                if (*(s32*)(a + 0x120) != 0 && g_GameCounters[*(s32*)(a + 0x120)] < *(s32*)(a + 0x124))
                    goto hitDone;
            }
            if (VarAt(u8, vars, 0xb2) == 3) {
                if (*(s32*)(a + 0xc8) != 0 && g_GameFlags[*(s32*)(a + 0xc8)] == 0)
                    goto hitDone;
                if (*(s32*)(a + 0xcc) != 0 && g_GameCounters[*(s32*)(a + 0xcc)] < *(s32*)(a + 0xd0))
                    goto hitDone;
            }
            Train_Nop();
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                VarAt(s16, vars, 0xb4) = 2;
                VarAt(s8, vars, 0xb3) = (crt_rand() % 8) + 10;
                VarAt(u8, vars, 0xc5) = 0;
                VarAt(u32, vars, 0xc0) = 0;
                Node_Remove(VarAt(u16, vars, 0xa8), obj);
                if (VarAt(u16, vars, 0xae) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0xae), obj);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                Train_StopLoopSfx_A(vars);
                Train_StopLoopSfx_B(vars);
            }
        }
    hitDone:
        if ((u16)hit->sourceId != 0xffff)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 9: {
        u8* d = (u8*)data;
        switch ((s8)d[0x18]) {
        case 1:                                             // new path parameters
            AiMove_SetPathParams(VarAt(AiRec*, vars, 0x38), *(u32*)d, d[9], d[0xa], d[8], *(u32*)(d + 4));
            break;
        case 5:                                             // new speed: also told to the cars of the train
            if ((VarAt(u8, vars, 0xb2) == 0 || VarAt(u8, vars, 0xb2) == 3) && VarAt(u8, vars, 0xfd) != 0) {
                for (s32 i = 0; i < VarAt(s16, vars, 0xfa); i++) {
                    if (VarAt(u8, vars, 0xea + i) == 1)
                        msg_SendToList(VarAt(u16, vars, 0xca + i * 2), 9, d);
                }
            }
            AiMove_SetSpeed(VarAt(AiRec*, vars, 0x38), *(f32*)(d + 4), *(f32*)(d + 8), *(f32*)(d + 0xc), d[0x10]);
            break;
        case 10:
            VarAt(u8, vars, 0xc6) = 1;
            break;
        case 8:                                             // side change
            if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0xaa), obj);
                VarAt(u16, vars, 0xaa) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0xac), obj);
                VarAt(u16, vars, 0xac) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0xae) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0xae), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa8) != 0)
                        VarAt(u16, vars, 0xae) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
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
RE_HOOK(0x004B0C10, Train_Handler);
