// Object type Train (original src/Objects/Train.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004B2916: one-shot positional sound 0x23
void __cdecl Train_PlaySfx_23(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x23, 0x7D, 0x50);
}
RE_HOOK(0x004B2916, Train_PlaySfx_23);

// 0x004B293E: one-shot positional sound 0x2a
void __cdecl Train_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x2a, 0x6E, 0x50);
}
RE_HOOK(0x004B293E, Train_PlaySfx_2a);

// 0x004B2966: one-shot positional sound 0x35
void __cdecl Train_PlaySfx_35(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 18.0f, 0.3f, 0x35, 0x78, 0x50);
}
RE_HOOK(0x004B2966, Train_PlaySfx_35);

// 0x004B4312: signed XZ angle
f32 __cdecl Train_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004B4312, Train_SignedAngleXZ);

// 0x004B43B7: signed pitch angle
f32 __cdecl Train_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004B43B7, Train_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004B0BB9: one-shot sound 1 at the train (vars starts with the frame); only when the byte at +0x86 is set.
// Afterwards the voice of the emitter at vars+0x40 (the loop emitter), if it has one, is set to volume 0x7f.
void __cdecl Train_PlaySfx_0(void* vars)
{
    if (VarAt(u8, vars, 0x86) != 0) {
        Obj_PlaySfx3D(((HalVec3*)(vars)), 24.0f, 0.8f, 1, 0x7f, 0x50);
        sndFXVolume(sndCheckEmitter(((u8*)(vars)) + 0x40), 0x7f);
    }
}
RE_HOOK(0x004B0BB9, Train_PlaySfx_0);

// 0x004B49D4: three hit flash timers (+0x10[i], ramp +0x1c[i]) in the block pointed to by ai+0x1a8
void __cdecl Train_UpdateTimers(void* vars, f32 dt)
{
    u8* t = VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8);
    for (int i = 0; i < 3; i++)
        Obj_StepFlashTimer(&((f32*)(t + 0x10))[i], &((f32*)(t + 0x1c))[i], dt);
}
RE_HOOK(0x004B49D4, Train_UpdateTimers);

// 0x004B29CA: engine loop kept in the block at ai+0x1a8 (+0xb1 = running, +0xb2 = volume 0x78, emitter at +0x6c);
// started for variants 0 and 3 of vars +0xb2
void __cdecl Train_StartLoopSfx_45(void* vars)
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
void __cdecl Train_StartLoopSfx_27(void* vars)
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
void __cdecl Train_StopLoopSfx_A(void* vars)
{
    Obj_StopLoopSfx(VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8), 0xb0, 0x28);
}
RE_HOOK(0x004B298E, Train_StopLoopSfx_A);
void __cdecl Train_StopLoopSfx_B(void* vars)
{
    Obj_StopLoopSfx(VarAt(u8*, VarAt(u8*, vars, 0x38), 0x1a8), 0xb1, 0x6c);
}
RE_HOOK(0x004B2A79, Train_StopLoopSfx_B);

// 0x004B5915: wheel roll bob. The phase/rate pair lives in the block at ai+0x1a8 ([0] phase -1..1, [1] rate); the
// train's height gets sin(pi * phase) * actor amplitude (+0xa0) * 0.25 added.
void __cdecl Train_UpdateWheelRoll(void* vars, f32 dt)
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
void __cdecl Train_Nop() {}
RE_HOOK(0x004B5910, Train_Nop);

// 0x004B2E96 / 0x004B323A: AI gun callbacks, forward to Train_AimGun_D with gun index 0 / 1
s32 __cdecl Train_AimGun_D(GameObj* obj, s32 burst, s32 which);
s32 __cdecl Train_AimGunCallback0(GameObj* obj, s32 burst) { return Train_AimGun_D(obj, burst, 0); }
RE_HOOK(0x004B2E96, Train_AimGunCallback0);
s32 __cdecl Train_AimGunCallback1(GameObj* obj, s32 burst) { return Train_AimGun_D(obj, burst, 1); }
RE_HOOK(0x004B323A, Train_AimGunCallback1);

static const char kTrainFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Train.c";
#define g_TrainSpeechTimeA RE_GLOBAL(0x0064C3FC, f32)   // time of the last "train hit" line (types 0..2)
#define g_TrainSpeechTimeB RE_GLOBAL(0x0064C3F8, f32)   // same for types 3 / 4
#define g_Train_MissionTime RE_GLOBAL(0x00704268, f32)

// 0x004B59A0: hit message. The player shooting the train (types 0..2: any non-fire hit type; 3/4: any hit) plays a
// comment at most every 10 seconds (separate clocks for the two groups).
void __cdecl Train_OnHit(void* vars, ObjHitMsg* msg)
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
void __cdecl Train_ChainExplosion(void* vars)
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
void __cdecl Train_SwapModel(void* vars)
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

s32 __cdecl Train_AimGun_A(GameObj* obj, s32 sub);
s32 __cdecl Train_AimGun_B(GameObj* obj, s32 sub);
s32 __cdecl Train_AimGun_C(GameObj* obj);
s32 __cdecl Train_AimGun_E(GameObj* obj);
RE_FUNC(0x00402672, void, __cdecl, AiGun_Setup, (void* gun, s32 period, s32 pause, s32 shots, s32 variance, void* callback,
                                                   f32 e, f32 f, s32 coneDeg));
#define kTrainCannonSpeed 50.0f

// 0x004B2421: AI reset. `user` is the train's block at ai+0x1a8 (move speed +0xc, tracking speed +8, flash timers
// +0x10[3] = 1.0, ramps +0x1c[3] = 0, heavy gun record at +0xb4). Types 0 (locomotive: guns A and B plus the heavy gun C)
// and 1 (carriage: callbacks 0 and 1 plus heavy gun E) arm their guns; types 0 and 3 start the speech clock again.
void __cdecl Train_OnAiReset(GameObj* obj, u8* user)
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
        AiGun_Setup(user + 0xb4, *(s32*)(a + 0x108), *(s32*)(a + 0x10c), *(s32*)(a + 0x110), *(s32*)(a + 0x114),
                    ((void*)(Train_AimGun_C)), g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[2], kTrainCannonSpeed, 0);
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
        AiGun_Setup(user + 0xb4, *(s32*)(a + 0x108), *(s32*)(a + 0x10c), *(s32*)(a + 0x110), *(s32*)(a + 0x114),
                    ((void*)(Train_AimGun_E)), g_TrainGuns[VarAt(u8, vars, 0xb2)].speed[2], kTrainCannonSpeed, 0);
    } else if (type == 3) {
        VarAt(u8, vars, 0xfc) = 3;
        VarAt(u8, vars, 0xfd) = 0;
        g_TrainSpeechTimeB = 0.0f;
    }
}
RE_HOOK(0x004B2421, Train_OnAiReset);

// 0x004B2AB5: gun 0 callback (type 0): locator "a" (burst index = sub locator). The first shot of a burst (sub != 3)
// restarts the gun timer; sub 0 also resets the flash timer +0x10 of the user block. Fires weapon 2 at the locator.
s32 __cdecl Train_AimGun_A(GameObj* obj, s32 sub)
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
s32 __cdecl Train_AimGun_B(GameObj* obj, s32 sub)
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
s32 __cdecl Train_AimGun_C(GameObj* obj)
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
s32 __cdecl Train_AimGun_D(GameObj* obj, s32 burst, s32 which)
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
s32 __cdecl Train_AimGun_E(GameObj* obj)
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

void __cdecl TexAnim_Play(u16 idx, f32 fps, u16 flags);   // renderer src/main/tex_anim.c
void __cdecl TexAnim_SetSpeed(u16 idx, f32 fps);
RE_FUNC(0x004027BC, void, __cdecl, AiGun_Update, (void* ai, void* gun, f32 dt, s32 unused));

// 0x004B33F5: formation following (types 0 and 1 and anything above 4; types 2..4 do nothing). For every gun (two for type 0,
// else three) the train's frame is tilted by the gun's pitch +0x98[i] / yaw +0x8c[i] and the AI asked whether the target is
// in range (gun 0: player range, gun 1: the cone from the actor; type 1 asks backwards); if so the gun timer runs. Then,
// for type 0 only and only once the actor's trigger flag (+0x128) / counter (+0x12c, +0x130) allow it, the train switches
// to its attack behaviour once (wander cone 180, texture animation +0xc8 runs at 5000 fps and is stopped again three
// calls later) and the heavy gun timer (user block +0xb4) runs.
void __cdecl Train_UpdateFollow(void* vars, f32 dt)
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
    HalVec3* const kForward = ((HalVec3*)(0x005FF910));   // (0, 0, 1)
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
    if (!(angle <= 10.0f))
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
void __cdecl Train_UpdateMove_B(void* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(0x005FF910));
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
            if (!(angle <= 10.0f))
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
            if (!(*pitch <= t->pitchMax[i])) {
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
void __cdecl Train_UpdateMove_A(void* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(0x005FF910));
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
        if (!(angle <= 10.0f))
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
            if (!(*yaw <= t->yawMax[i])) {
                *yaw = t->yawMax[i];
                moving = 0;
            } else if (*yaw < t->yawMin[i]) {
                *yaw = t->yawMin[i];
                moving = 0;
            }
            if (!(*pitch <= t->pitchMax[i])) {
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
void __cdecl Train_UpdateExplosions(void* vars)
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
RE_HOOK(0x004B4ACE, Train_UpdateExplosions);

// 0x004B4EE8: while alive, builds the matrices of the gun nodes: each of the three mounts turns about Y (+0x8c[i]) on
// the base node (+0x3c), tilts about X (+0x98[i]) on the barrel node (+0x48) and the muzzle node (+0x54) slides back
// with the recoil (user +0x1c[i]). Mount 0's barrel slides too when the muzzle node is missing. Then the car matrix.
void __cdecl Train_UpdateDrawFrames(void* vars)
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
u8 __cdecl Train_UpdateSlope(void* vars, f32 dt)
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
void __cdecl Train_SpawnEffects(void* vars)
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
