// Object type Train (original src/Objects/Train.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Train.h"
#include "main/viewport.h"
#include "Objects/Flyers.h"   // TieVars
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

// 0x004B0BB9: one-shot sound 1 at a TIE (called from the TIE code); only while its engine loop runs
// (engineOn). Afterwards the voice of that loop (engine), if it has one, is set to volume 0x7f.
__attribute__((noinline)) void __cdecl Train_PlaySfx_0(TieVars* vars)
{
    if (vars->engineOn != 0) {
        Obj_PlaySfx3D(&vars->body.frame.pos, 24.0f, 0.8f, 1, 0x7f, 0x50);
        sndFXVolume(sndCheckEmitter(&vars->engine), 0x7f);
    }
}
RE_HOOK(0x004B0BB9, Train_PlaySfx_0);

// 0x004B49D4: the three hit flash timers (flash) and recoils of the guns, kept in TrainAi
__attribute__((noinline)) void __cdecl Train_UpdateTimers(TrainVars* vars, f32 dt)
{
    TrainAi* t = vars->ai->vars;
    for (int i = 0; i < 3; i++)
        Obj_StepFlashTimer(&t->flash[i], &t->recoil[i], dt);
}
RE_HOOK(0x004B49D4, Train_UpdateTimers);

// 0x004B29CA: starts the engine loop (engineSound of TrainAi) at the volume 0x78, for the two engine types only
__attribute__((noinline)) void __cdecl Train_StartLoopSfx_45(TrainVars* vars)
{
    TrainAi* p = vars->ai->vars;
    switch (vars->type) {
    case 0:
    case 3:
        p->engineSoundOn = 1;
        p->engineVolume = 0x78;
        Obj_StartLoopSfxAt(&p->engineSound, vars, 10.0f, 0.6f, 0xf, 0x45, 0x78, 0);
        break;
    }
}
RE_HOOK(0x004B29CA, Train_StartLoopSfx_45);

// 0x004B441A: starts the loop of the turning gun mounts (turnSound of TrainAi), unless it runs
__attribute__((noinline)) void __cdecl Train_StartLoopSfx_27(TrainVars* vars)
{
    TrainAi* p = vars->ai->vars;
    if (p->turnSoundOn == 0) {
        p->turnSoundOn = 1;
        Obj_StartLoopSfxAt(&p->turnSound, vars, 8.0f, 0.1f, 7, 0x27, 0x6e, 0x28);
    }
}
RE_HOOK(0x004B441A, Train_StartLoopSfx_27);

// 0x004B298E / 0x004B2A79: stop the two loops of TrainAi (turnSound, engineSound)
__attribute__((noinline)) void __cdecl Train_StopLoopSfx_A(TrainVars* vars)
{
    TrainAi* p = vars->ai->vars;
    Obj_StopLoopSfxOf(&p->turnSoundOn, &p->turnSound);
}
RE_HOOK(0x004B298E, Train_StopLoopSfx_A);
__attribute__((noinline)) void __cdecl Train_StopLoopSfx_B(TrainVars* vars)
{
    TrainAi* p = vars->ai->vars;
    Obj_StopLoopSfxOf(&p->engineSoundOn, &p->engineSound);
}
RE_HOOK(0x004B2A79, Train_StopLoopSfx_B);

// 0x004B5915: wheel roll bob. rollPhase of TrainAi runs -1..1 at rollRate; the train's height gets
// sin(pi * phase) * the actor's rollHeight * 0.25 added.
__attribute__((noinline)) void __cdecl Train_UpdateWheelRoll(TrainVars* vars, f32 dt)
{
    TrainAi* p = vars->ai->vars;
    p->rollPhase = dt * p->rollRate + p->rollPhase;
    if (p->rollPhase > 1.0f)
        p->rollPhase = p->rollPhase - 2.0f;
    double y = vars->body.frame.pos.y;
    f32 amp = vars->actor->rollHeight;
    vars->body.frame.pos.y = ((f32)(crt_sin(((double)(p->rollPhase)) * 3.1415927410125732) * amp * 0.25 + y));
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
__attribute__((noinline)) void __cdecl Train_OnHit(TrainVars* vars, ObjHitMsg* msg)
{
    if (msg->sourceId == -1)
        return;
    s32 id = -1;
    f32* clock = NULL;
    switch (vars->type) {
    case 0:
    case 1:
    case 2:
        if (msg->type != 0xc && Player_GetObjId(0) == msg->shooterId) {
            id = 0x15d;
            clock = &g_TrainSpeechTimeA;
        }
        break;
    case 3:
    case 4:
        if (Player_GetObjId(0) == msg->shooterId) {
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

// 0x004B4E00: the cars of a train blow up one after another from the last one backwards once the engine (of either type) has
// found them (linked): a car whose AI health is gone is told (message 9, NOTE_WRECK).
__attribute__((noinline)) void __cdecl Train_ChainExplosion(TrainVars* vars)
{
    u8 type = vars->type;
    if ((type == TRAIN_ENGINE || type == TRAIN_REBEL_ENGINE) && vars->linked == 1) {
        for (s32 i = vars->numCars - 1; i >= 0; i--) {
            if (vars->carAlive[i] == 1) {
                AiRec* ai = Obj_Get(vars->cars[i])->ai;
                if (Ai_GetHealth(ai) > 0)
                    return;
                ActorNote note;
                note.kind = NOTE_WRECK;
                vars->carAlive[i] = 0;
                msg_SendToList(vars->cars[i], 9, &note);
            }
        }
    }
}
RE_HOOK(0x004B4E00, Train_ChainExplosion);

// 0x004B56A5: wreck model by train type (rebel types: "r_tr_dst", others "tr_destro"), matrix from the frame at the train's scale
__attribute__((noinline)) void __cdecl Train_SwapModel(TrainVars* vars)
{
    Model_FreeInst(vars->inst);
    u8 type = vars->type;
    vars->inst = Model_CreateInst((type == TRAIN_REBEL_ENGINE || type == TRAIN_REBEL_CARGO) ? "r_tr_dst" : "tr_destro");
    if (vars->inst == NULL)
        Assert_Fail("train->inst", kTrainFile, 0x605);
    Obj_Get(vars->ai->objId)->inst = vars->inst;
    Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame, vars->scale);
}
RE_HOOK(0x004B56A5, Train_SwapModel);

// Per train type: gun parameters, 0x30 bytes at 0x5FF9B0: three spread vectors and the shot speeds of guns 0..2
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

// 0x004B2421: AI reset. `user` is the train's TrainAi. TRAIN_ENGINE (guns A and B plus the heavy gun C) and TRAIN_DEFENSE
// (callbacks 0 and 1 plus heavy gun E) arm their guns; the two engine types start the speech clock again.
__attribute__((noinline)) void __cdecl Train_OnAiReset(GameObj* obj, TrainAi* user)
{
    TrainVars* vars = obj->mem;
    TrainActor* a = vars->actor;
    vars->state = 0;
    for (s32 i = 0; i < 3; i++) {
        vars->yaw[i] = 0.0f;
        vars->pitch[i] = 0.0f;
        user->flash[i] = 1.0f;
        user->recoil[i] = 0.0f;
    }
    vars->heavyBarrel = 0;
    user->heavyStarted = 0;
    user->moveSpeed = vars->actor->moveSpeed;
    if (user->moveSpeed <= 0.0f)
        Assert_Fail("user->MoveSpeed > 0.0f", kTrainFile, 0x12c);
    vars->wreckWanted = 0;
    vars->gunsLost = 0;
    Ai_InitHealth(vars->ai, &vars->actor->health, vars->actor);
    Ai_SetMode(vars->ai, (s16)vars->actor->side);
    u8 type = vars->type;
    if (type == TRAIN_ENGINE) {
        user->trackSpeed = ByDifficulty(vars->actor->trackSpeed);
        if (user->trackSpeed <= 0.0f)
            Assert_Fail("user->TrackingSpeed > 0.0f", kTrainFile, 0x139);
        a = vars->actor;
        Ai_InitWander(vars->ai, ByDifficulty(a->cone), ByDifficulty(a->range),
                      ByDifficulty(a->playerCone), ByDifficulty(a->playerRange));
        a = vars->actor;
        Ai_SetupGun(vars->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance,
                    ((void*)(Train_AimGun_A)), 0, g_TrainGuns[vars->type].speed[0], 15.0f, 0);
        Ai_SetupGun(vars->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance,
                    ((void*)(Train_AimGun_B)), 1, g_TrainGuns[vars->type].speed[1], 15.0f, 0);
        AiGun_Setup(&user->heavyGun, a->heavyPeriod, a->heavyPause, a->heavyShots, a->heavyVariance,
                    ((void*)(Train_AimGun_C)), g_TrainGuns[vars->type].speed[2], kTrainCannonSpeed, 0.0f);
        vars->linkDelay = 3;
        vars->linked = 0;
        g_TrainSpeechTimeA = 0.0f;
    } else if (type == TRAIN_DEFENSE) {
        user->trackSpeed = ByDifficulty(vars->actor->trackSpeed);
        if (user->trackSpeed <= 0.0f)
            Assert_Fail("user->TrackingSpeed > 0.0f", kTrainFile, 0x149);
        a = vars->actor;
        Ai_InitWander(vars->ai, ByDifficulty(a->cone), ByDifficulty(a->range),
                      ByDifficulty(a->playerCone), ByDifficulty(a->playerRange));
        a = vars->actor;
        Ai_SetupGun(vars->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance,
                    ((void*)(Train_AimGunCallback0)), 0, g_TrainGuns[vars->type].speed[0], 15.0f, 0);
        Ai_SetupGun(vars->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance,
                    ((void*)(Train_AimGunCallback1)), 1, g_TrainGuns[vars->type].speed[1], 15.0f, 0);
        AiGun_Setup(&user->heavyGun, a->heavyPeriod, a->heavyPause, a->heavyShots, a->heavyVariance,
                    ((void*)(Train_AimGun_E)), g_TrainGuns[vars->type].speed[2], kTrainCannonSpeed, 0.0f);
    } else if (type == TRAIN_REBEL_ENGINE) {
        vars->linkDelay = 3;
        vars->linked = 0;
        g_TrainSpeechTimeB = 0.0f;
    }
}
RE_HOOK(0x004B2421, Train_OnAiReset);

// 0x004B2AB5: gun 0 callback (TRAIN_ENGINE): locator "a" (burst index = sub locator). The first shots of a burst (sub != 3)
// restart the gun timer; sub 0 also restarts the flash timer. Fires weapon 2 at the locator.
__attribute__((noinline)) s32 __cdecl Train_AimGun_A(GameObj* obj, s32 sub)
{
    TrainVars* vars = obj->mem;
    TrainAi* user = vars->ai->vars;
    ObjFrame gun;
    Model_GetLocator(vars->inst, "a", sub, &gun, NULL, 0);
    if (sub != 3) {
        Ai_SetGunTarget(vars->ai, 0.033333335f, 0);
        if (sub == 0)
            user->flash[0] = 0.0f;
    }
    f32 turn = ByDifficulty(vars->actor->aimTurn);
    if (turn != 0.0f)
        Ai_TurnToLeader(vars->ai, &gun, g_TrainGuns[vars->type].speed[0], turn);
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, &gun, 0, &delay) == 1) {
        Ai_FireWeapon(vars->ai, 2, &gun, g_TrainGuns[vars->type].spread[0], 0,
                      g_TrainGuns[vars->type].speed[0], delay);
        Obj_PlaySfx3D(&vars->body.frame.pos, 15.0f, 0.31f, 0x1d, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B2AB5, Train_AimGun_A);

// 0x004B2C02: gun 1 callback (TRAIN_ENGINE): locator "b"; at sub 0 restarts the gun-1 timer and its flash timer.
__attribute__((noinline)) s32 __cdecl Train_AimGun_B(GameObj* obj, s32 sub)
{
    TrainVars* vars = obj->mem;
    TrainAi* user = vars->ai->vars;
    ObjFrame gun;
    Model_GetLocator(vars->inst, "b", sub, &gun, NULL, 0);
    if (sub == 0) {
        Ai_SetGunTarget(vars->ai, 0.033333335f, 1);
        user->flash[1] = 0.0f;
    }
    f32 turn = ByDifficulty(vars->actor->aimTurn);
    if (turn != 0.0f)
        Ai_TurnToLeader(vars->ai, &gun, g_TrainGuns[vars->type].speed[1], turn);
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, &gun, 1, &delay) == 1) {
        Ai_FireWeapon(vars->ai, 2, &gun, g_TrainGuns[vars->type].spread[1], 0,
                      g_TrainGuns[vars->type].speed[1], delay);
        Obj_PlaySfx3D(&vars->body.frame.pos, 15.0f, 0.3f, 0xd, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B2C02, Train_AimGun_B);

// 0x004B2D49: heavy gun of the locomotive: locator "c" cycles through five positions (heavyBarrel), the shot (weapon 0xb) is
// told by message 10 who to hit (the shell init: leader = AI target).
__attribute__((noinline)) s32 __cdecl Train_AimGun_C(GameObj* obj)
{
    TrainVars* vars = obj->mem;
    TrainAi* user = vars->ai->vars;
    ObjFrame gun;
    Model_GetLocator(vars->inst, "c", vars->heavyBarrel, &gun, NULL, 0);
    vars->heavyBarrel = (u16)((vars->heavyBarrel + 1) % 5);
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, &gun, (intptr_t)&user->heavyGun, &delay) == 1) {
        ShellInit init;
        init.type = 0;
        init.leader = Ai_GetTargetId(vars->ai);
        init.life = 0.033333335f;
        init.p8 = 5.0f;
        init.pC = 6.0f;
        init.minusOne = 10.0f;   // (the field is -1.0 for the other users of this block)
        init.mode = 1;
        u16 shot = Ai_FireWeapon(vars->ai, 0xb, &gun, NULL, 0, g_TrainGuns[vars->type].speed[2],
                                 delay);
        if (shot != 0xffff)
            msg_SendToList(shot, 10, &init);
        Obj_PlaySfx3D(&vars->body.frame.pos, 15.0f, 0.3f, 0x30, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B2D49, Train_AimGun_C);

// 0x004B2EAD: twin gun of type 1 cars, `which` 0 (front, locators "a" 0/1) or 1 (back, locators "b" / "a"; the AI is
// asked with the forward vector flipped for the rear one). Both barrels fire (weapon 2) when both aim checks pass.
__attribute__((noinline)) s32 __cdecl Train_AimGun_D(GameObj* obj, s32 burst, s32 which)
{
    (void)burst;
    TrainVars* vars = obj->mem;
    TrainAi* user = vars->ai->vars;
    ObjFrame gunA, gunB;
    HalMatrix m;
    Model_GetLocator(vars->inst, ((char*)(which == 0 ? "a" : "b")), 0, &gunA, &m, 0);
    Model_GetLocator(vars->inst, ((char*)(which == 0 ? "a" : "b")), 1, &gunB, &m, 1);
    f32 turn = ByDifficulty(vars->actor->aimTurn);
    if (turn != 0.0f) {
        Ai_TurnToLeader(vars->ai, &gunA, g_TrainGuns[vars->type].speed[which], turn);
        Ai_TurnToLeader(vars->ai, &gunB, g_TrainGuns[vars->type].speed[which], turn);
    }
    f32 delayA, delayB;
    bool ok;
    if (which == 0) {
        ok = AiMove_GunAimSpeed(vars->ai, &gunA, 0, &delayA) == 1 &&
             AiMove_GunAimSpeed(vars->ai, &gunB, 0, &delayB) == 1;
    } else {
        HalVec3 saved = vars->body.frame.fwd;
        vars->body.frame.fwd.x = vars->body.frame.fwd.x * -1.0f;
        vars->body.frame.fwd.y = vars->body.frame.fwd.y * -1.0f;
        vars->body.frame.fwd.z = vars->body.frame.fwd.z * -1.0f;
        ok = AiMove_GunAimSpeed(vars->ai, &gunA, 1, &delayA) == 1 &&
             AiMove_GunAimSpeed(vars->ai, &gunB, 1, &delayB) == 1;
        vars->body.frame.fwd = saved;
    }
    if (ok) {
        user->flash[which] = 0.0f;
        Ai_FireWeapon(vars->ai, 2, &gunA, g_TrainGuns[vars->type].spread[which], 0,
                      g_TrainGuns[vars->type].speed[which], delayA);
        Ai_FireWeapon(vars->ai, 2, &gunB, g_TrainGuns[vars->type].spread[which], 0,
                      g_TrainGuns[vars->type].speed[which], delayB);
        Obj_PlaySfx3D(&vars->body.frame.pos, 15.0f, 0.3f, 0xd, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B2EAD, Train_AimGun_D);

// 0x004B3251: heavy gun of TRAIN_DEFENSE cars: locator "c" (heavyBarrel, toggling 0/1 each call). The AI is asked with the
// forward vector flipped; weapon 0xb fires, with its sound, when the check passes.
__attribute__((noinline)) s32 __cdecl Train_AimGun_E(GameObj* obj)
{
    TrainVars* vars = obj->mem;
    TrainAi* user = vars->ai->vars;
    HalVec3 saved = vars->body.frame.fwd;
    vars->body.frame.fwd.x = vars->body.frame.fwd.x * -1.0f;
    vars->body.frame.fwd.y = vars->body.frame.fwd.y * -1.0f;
    vars->body.frame.fwd.z = vars->body.frame.fwd.z * -1.0f;
    ObjFrame gun;
    Model_GetLocator(vars->inst, "c", vars->heavyBarrel, &gun, NULL, 0);
    f32 turn = ByDifficulty(vars->actor->aimTurn);
    if (turn != 0.0f)
        Ai_TurnToLeader(vars->ai, &gun, g_TrainGuns[vars->type].speed[2], turn);
    f32 delay;
    u8 aimed = AiMove_GunAimSpeed(vars->ai, &gun, (intptr_t)&user->heavyGun, &delay);
    vars->body.frame.fwd = saved;
    vars->heavyBarrel = (u16)vars->heavyBarrel ^ 1;
    if (aimed == 1) {
        Ai_FireWeapon(vars->ai, 0xb, &gun, NULL, 0, g_TrainGuns[vars->type].speed[2], delay);
        Obj_PlaySfx3D(&vars->body.frame.pos, 15.0f, 0.3f, 0x30, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B3251, Train_AimGun_E);

void __cdecl TexAnim_Play(u16 idx, f32 fps, u16 flags);   // src/main/tex_anim.c
void __cdecl TexAnim_SetSpeed(u16 idx, f32 fps);
RE_FUNC(0x004027BC, void, __cdecl, AiGun_Update, (void* ai, void* gun, f32 dt, s32 unused));

// 0x004B33F5: formation following (types 0 and 1 and anything above 4; types 2..4 do nothing). For every gun (two for
// TRAIN_ENGINE, else three) the train's frame is tilted by the gun's pitch / yaw and the AI asked whether the target is in range
// (gun 0: player range, the others: the actor's rearFireCone / rearFireRange; TRAIN_DEFENSE asks backwards); if so the gun timer
// runs. Then, for TRAIN_ENGINE only and only once the actor's heavyFlag / heavyCounter (at heavyCount) allow it, the train
// switches to its attack behaviour once (wander cone 180, the texture animation hatchAnim runs at 5000 fps and is stopped again
// three calls later) and the timer of the heavy gun runs.
__attribute__((noinline)) void __cdecl Train_UpdateFollow(TrainVars* vars, f32 dt)
{
    u8 type = vars->type;
    if (type >= 2 && type <= 4)
        return;
    TrainAi* user = vars->ai->vars;
    for (s32 i = 0; i < (type != TRAIN_ENGINE) + 2; i++) {
        if (Ai_HasTarget(vars->ai) != 1)
            continue;
        u8 saved[0x30];
        u8 inRange = 0;
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, vars->pitch[i], vars->yaw[i]);
        TrainActor* a = vars->actor;
        switch (vars->type) {
        case 0:
            if (i == 0)
                inRange = Ai_TargetInPlayerRange(vars->ai);
            else if (i == 1)
                inRange = Ai_TargetInCone(vars->ai, ByDifficulty(a->rearFireCone),
                                          ByDifficulty(a->rearFireRange));
            break;
        case 1:
            if (i == 0) {
                inRange = Ai_TargetInPlayerRange(vars->ai);
            } else {
                HalVec3 fwd = vars->body.frame.fwd;
                vars->body.frame.fwd.x = vars->body.frame.fwd.x * -1.0f;
                vars->body.frame.fwd.y = vars->body.frame.fwd.y * -1.0f;
                vars->body.frame.fwd.z = vars->body.frame.fwd.z * -1.0f;
                inRange = Ai_TargetInCone(vars->ai, ByDifficulty(a->rearFireCone),
                                          ByDifficulty(a->rearFireRange));
                vars->body.frame.fwd = fwd;
            }
            break;
        default:
            continue;   // (the frame is left tilted: original quirk, only reachable for types above 4)
        }
        if (inRange == 1) {
            switch (i) {
            case 0: Ai_UpdateGun(vars->ai, dt, 0, 0); break;
            case 1: Ai_UpdateGun(vars->ai, dt, 0, 1); break;
            case 2: AiGun_Update(vars->ai, &user->heavyGun, dt, 0); break;
            }
        }
        memcpy(vars, saved, sizeof saved);
    }
    if (vars->type != TRAIN_ENGINE)
        return;
    TrainActor* a = vars->actor;
    if (a->heavyFlag != 0 && g_GameFlags[a->heavyFlag] == 0)
        return;
    if (a->heavyCounter != 0 && g_GameCounters[a->heavyCounter] < a->heavyCount)
        return;
    if (user->heavyStarted == 0) {
        user->heavyStarted = 1;
        Ai_InitWander(vars->ai, 180.0f, ByDifficulty(a->range),
                      ByDifficulty(a->playerCone), ByDifficulty(a->playerRange));
        TexAnim_Play(vars->hatchAnim, 5000.0f, 0);
        vars->hatchTicks = 0;
    }
    switch (vars->hatchTicks) {
    case 3:
        TexAnim_SetSpeed(vars->hatchAnim, 0.0f);
        vars->hatchTicks = vars->hatchTicks + 1;
        break;
    case 4:
        break;
    default:
        vars->hatchTicks = vars->hatchTicks + 1;
        break;
    }
    AiGun_Update(vars->ai, &user->heavyGun, dt, 0);
}
RE_HOOK(0x004B33F5, Train_UpdateFollow);

// Per train type: aiming table of the gun mounts (0x90 bytes at 0x5FFAC4): aim offset relative to the target
// (times the train's scale), added angle, and yaw / pitch limits, three entries each (one per gun).
typedef struct TrainAimTable TrainAimTable;
struct TrainAimTable {
    f32 aim[3][3];      // +0x00
    f32 tilt[3];        // +0x24 nonzero = the mount may turn all the way round
    f32 yawMax[3];      // +0x30
    f32 yawMin[3];      // +0x3c
    f32 pitchMax[3];    // +0x48
    f32 pitchMin[3];    // +0x54
    f32 recoil[3];      // +0x60 how far the barrels slide back, per unit of TrainAi.recoil
    f32 unused[9];      // +0x6c
};
_Static_assert(sizeof(TrainAimTable) == 0x90, "TrainAimTable");
#define g_TrainAim RE_ARRAY(0x005FFAC4, TrainAimTable)

// The gun mount has no target: its yaw and pitch turn back to straight ahead.
static void Train_RelaxMount(TrainVars* vars, s32 i, f32 dt, const TrainAi* user)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FF910)));   // (0, 0, 1)
    HalMatrix m;
    HalVec3 cur, axis, target;
    hal_MtxSetRotX(&m, vars->pitch[i]);
    hal_MtxRotateY(&m, vars->yaw[i]);
    hal_MtxTransformPoint(&m, kForward, &cur);
    f32 angle = Math_Acos(hal_VecDot(kForward, &cur)) * 57.29578f;
    if (!(angle > 0.001f)) {
        Train_StopLoopSfx_A(vars);
        return;
    }
    if (angle > 10.0f)
        Train_StartLoopSfx_27(vars);
    if (dt * 30.0f * user->trackSpeed < angle)
        angle = dt * 30.0f * user->trackSpeed;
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
    vars->yaw[i] = angle;
    vars->pitch[i] = Train_SignedAnglePitch(kForward, &axis);
}

// 0x004B4473: TRAIN_ENGINE: the two gun mounts track the target; the yaw is not
// used (stays 0), only the pitch follows, limited by the table. The mount sound starts when it turns more than 10 degrees.
__attribute__((noinline)) void __cdecl Train_UpdateMove_B(TrainVars* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FF910)));
    TrainAi* user = vars->ai->vars;
    for (s32 i = 0; i < (vars->type != TRAIN_ENGINE) + 2; i++) {
        HalMatrix m, inv;
        Frame_ToMatrix(&m, &vars->body.frame, 1.0f);
        hal_MtxInverse(&inv, &m);
        if (Ai_HasTarget(vars->ai) == 1 && Ai_TargetInRange(vars->ai) == 1) {
            const TrainAimTable* t = &g_TrainAim[vars->type];
            u8 targetBuf[0x30];
            f32* tf = Ai_GetTargetFrame(vars->ai, ((f32*)(targetBuf)));
            HalVec3 local, dir, cur, axis;
            hal_MtxTransformPoint(&inv, ((HalVec3*)(tf)), &local);
            local.x = 0.0f;
            local.y = t->aim[i][1] * vars->scale + local.y;
            local.z = t->aim[i][2] * vars->scale + local.z;
            hal_VecNormalizeTo(&dir, &local);
            hal_MtxSetRotX(&m, vars->pitch[i]);
            hal_MtxRotateY(&m, vars->yaw[i]);
            hal_MtxTransformPoint(&m, kForward, &cur);
            f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
            if (!(angle > 0.001f)) {
                Train_StopLoopSfx_A(vars);
                continue;
            }
            u8 moving = 0;
            if (angle > 10.0f)
                moving = 1;
            if (dt * 30.0f * user->trackSpeed < angle)
                angle = dt * 30.0f * user->trackSpeed;
            hal_VecCross(&axis, &cur, &dir);
            hal_VecNormalize(&axis);
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &cur, &dir);
            vars->yaw[i] = 0.0f;
            vars->pitch[i] = Train_SignedAnglePitch(kForward, &dir);
            f32* pitch = &vars->pitch[i];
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
__attribute__((noinline)) void __cdecl Train_UpdateMove_A(TrainVars* vars, f32 dt)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FF910)));
    TrainAi* user = vars->ai->vars;
    u8 type0 = vars->type;
    if (type0 >= 2 && type0 <= 4)
        return;
    if (vars->type == TRAIN_ENGINE) {
        Train_UpdateMove_B(vars, dt);
        return;
    }
    for (s32 i = 0; i < 3; i++) {
        HalMatrix m, inv;
        Frame_ToMatrix(&m, &vars->body.frame, 1.0f);
        hal_MtxInverse(&inv, &m);
        u8 hasTarget;
        if (vars->type != TRAIN_DEFENSE)
            return;
        if (i == 0) {
            hasTarget = Ai_HasTarget(vars->ai) == 1 && Ai_TargetInRange(vars->ai) == 1;
        } else if (i > 0 && i <= 2) {
            HalVec3 fwd = vars->body.frame.fwd;
            vars->body.frame.fwd.x = vars->body.frame.fwd.x * -1.0f;
            vars->body.frame.fwd.y = vars->body.frame.fwd.y * -1.0f;
            vars->body.frame.fwd.z = vars->body.frame.fwd.z * -1.0f;
            TrainActor* a = vars->actor;
            hasTarget = Ai_HasTarget(vars->ai) == 1 &&
                        Ai_TargetInCone(vars->ai, ByDifficulty(a->rearCone),
                                        ByDifficulty(a->rearRange)) == 1;
            vars->body.frame.fwd = fwd;
        } else {
            continue;
        }
        if (hasTarget != 1) {
            Train_RelaxMount(vars, i, dt, user);
            continue;
        }
        const TrainAimTable* t = &g_TrainAim[vars->type];
        u8 targetBuf[0x30];
        f32* tf = Ai_GetTargetFrame(vars->ai, ((f32*)(targetBuf)));
        HalVec3 local, dir, cur, axis, target;
        hal_MtxTransformPoint(&inv, ((HalVec3*)(tf)), &local);
        local.x = t->aim[i][0] * vars->scale + local.x;
        local.y = t->aim[i][1] * vars->scale + local.y;
        local.z = t->aim[i][2] * vars->scale + local.z;
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, vars->pitch[i] + t->tilt[i]);
        hal_MtxRotateY(&m, vars->yaw[i]);
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Train_StopLoopSfx_A(vars);
            continue;
        }
        u8 moving = 0;
        if (angle > 10.0f)
            moving = 1;
        if (dt * 30.0f * user->trackSpeed < angle)
            angle = dt * 30.0f * user->trackSpeed;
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
        f32* yaw = &vars->yaw[i];
        f32* pitch = &vars->pitch[i];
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

// The links of a car are the last part of its actor record, which has another size for each type.
static const ActorLinks* Train_GetLinks(const void* actor, u32 size) { return (const ActorLinks*)((const u8*)actor + size); }

// 0x004B4ACE: finds the cars of the train once, after the countdown linkDelay ran out: follows the chain of coach links
// of the train's actor record (a car may link on to the next one, the link format depends on the car kind), up to 16
// cars. Fills cars (the object ids), carAlive and numCars.
__attribute__((noinline)) void __cdecl Train_FindLinkedCars(TrainVars* vars)
{
    if (vars->linked != 0)
        return;
    vars->linkDelay = vars->linkDelay - 1;
    if (vars->linkDelay > 0)
        return;
    vars->linked = 1;
    const ActorLinks* links;
    s32 count = 1;
    if (vars->type == TRAIN_ENGINE) {
        links = Train_GetLinks(vars->actor, 0x134);
        if (links->count > 1)
            Assert_Fail("train->l3dParam->num_lnk_CoachLinks <= 1", kTrainFile, 0x503);
    } else {
        links = Train_GetLinks(vars->actor, 0xd4);
        if (links->count > 1)
            Assert_Fail("p->num_lnk_CoachLinks <= 1", kTrainFile, 0x50e);
    }
    if (links->count == 0) {
        vars->numCars = 0;
        return;
    }
    const ActorLink* lnk = ActorLinks_First(links);
    s32 i = 0;
    for (; i < TRAIN_MAX_CARS && count != 0; i++) {
        if (lnk->category != 0)
            Assert_Fail("lnk->Cat == L3D_CAT_TYPE_GEOMETRY", kTrainFile, 0x518);
        const LevelActor* rec = g_LevelActors->actors[lnk->actor];
        vars->cars[i] = rec->objId;
        if (vars->cars[i] == 0xffff)
            Assert_Fail("train->LinkID[i] != NODE_NIL", kTrainFile, 0x51b);
        vars->carAlive[i] = 1;
        u32 size;
        switch (rec->type) {
        case 0x2f: size = 0x134; break;
        case 0x30: size = 0x11c; break;
        case 0x31: size = 0xc8; break;
        case 0x34: size = 0xd4; break;
        case 0x35: size = 0xc8; break;
        default:
            Assert_Fail("0", kTrainFile, 0x543);
            continue;
        }
        links = Train_GetLinks(rec, size);
        count = links->count;
        lnk = ActorLinks_First(links);
    }
    vars->numCars = ((u16)(i));
}
RE_HOOK(0x004B4ACE, Train_FindLinkedCars);

// 0x004B4EE8: while alive, builds the matrices of the gun nodes: each of the three mounts turns about Y (yaw) on
// the base node, tilts about X (pitch) on the barrel node and the muzzle node slides back with the recoil of TrainAi.
// The barrel slides instead when a mount has no muzzle node. Then the car matrix.
__attribute__((noinline)) void __cdecl Train_UpdateDrawFrames(TrainVars* vars)
{
    TrainAi* user = vars->ai->vars;
    if (Ai_GetHealth(vars->ai) > 0) {
        for (s32 i = 0; i < 3; i++) {
            const TrainAimTable* t = &g_TrainAim[vars->type];
            if (vars->base[i] != NULL) {
                HalMatrix* m = &vars->base[i]->local;
                u8* info = vars->baseInfo[i];
                Obj_NodeMatrixBegin(m, info);
                hal_MtxRotateY(m, vars->yaw[i]);
                Obj_NodeMatrixEnd(m, info);
            }
            if (vars->barrel[i] != NULL) {
                HalMatrix* m = &vars->barrel[i]->local;
                u8* info = vars->barrelInfo[i];
                Obj_NodeMatrixBegin(m, info);
                if (vars->muzzle[i] == NULL)
                    hal_MtxAddTranslation(m, 0.0f, 0.0f, -user->recoil[i] * t->recoil[i]);
                hal_MtxRotateX(m, vars->pitch[i]);
                Obj_NodeMatrixEnd(m, info);
            }
            if (vars->muzzle[i] != NULL) {
                HalMatrix* m = &vars->muzzle[i]->local;
                u8* info = vars->muzzleInfo[i];
                Obj_NodeMatrixBegin(m, info);
                hal_MtxAddTranslation(m, 0.0f, 0.0f, -user->recoil[i] * t->recoil[i]);
                Obj_NodeMatrixEnd(m, info);
            }
        }
    }
    Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame, vars->scale);
}
RE_HOOK(0x004B4EE8, Train_UpdateDrawFrames);

// 0x004B5453: a wrecked car falls: its nose turns to straight down (at most 5 degrees a step) while it spins about
// spinAxis by `spin` (which grows 10 per second), gravity accumulates in fallSpeed (0.6 per second) and the
// velocity moves the position. Returns 1 when the car is at or below the ground height (and snaps to it).
__attribute__((noinline)) u8 __cdecl Train_UpdateSlope(TrainVars* vars, f32 dt)
{
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    f32 angle = Math_Acos(hal_VecDot(&vars->body.frame.fwd, &up)) * 57.29578f;
    if (crt_fabs(angle) > 1.0) {
        HalVec3 axis, r;
        hal_VecCross(&axis, &vars->body.frame.fwd, &up);
        if (hal_VecLength(&axis) > 1e-05f) {
            HalQuat q, spin, both;
            if (angle < 0.0f)
                hal_QuatFromUnitAxisAngle(&q, &axis, angle < -5.0f ? -5.0f : angle);
            else if (angle > 0.0f)
                hal_QuatFromUnitAxisAngle(&q, &axis, angle > 5.0f ? 5.0f : angle);
            hal_QuatFromAxisIndex(&spin, vars->spinAxis, vars->spin);
            vars->spin = 10.0f * dt + vars->spin;
            hal_QuatMul(&spin, &q, &both);
            hal_QuatRotateVector(&both, &vars->body.frame.fwd, &r);
            vars->body.frame.fwd = r;
            hal_QuatRotateVector(&both, &vars->body.frame.up, &r);
            vars->body.frame.up = r;
            Frame_Orthonormalize(&vars->body.frame);
        }
    }
    vars->fallSpeed = 0.6f * dt + vars->fallSpeed;
    vars->body.vel.y = vars->body.vel.y + vars->fallSpeed;
    vars->body.frame.pos.x = vars->body.vel.x * dt + vars->body.frame.pos.x;
    vars->body.frame.pos.y = vars->body.vel.y * dt + vars->body.frame.pos.y;
    vars->body.frame.pos.z = vars->body.vel.z * dt + vars->body.frame.pos.z;
    f32 h = World_GetHeight(vars->body.frame.pos.x, vars->body.frame.pos.z, g_HeightCache, NULL);
    if (h > vars->body.frame.pos.y)
        return 0;
    vars->body.frame.pos.y = h;
    return 1;
}
RE_HOOK(0x004B5453, Train_UpdateSlope);

// 0x004B5760: smoke from the wrecked train: three emitters of dark smoke fall from the car's object (ai->objId),
// one at the middle and one each 0.6 in front and behind.
__attribute__((noinline)) void __cdecl Train_SpawnEffects(TrainVars* vars)
{
    ObjEmitterParams p;
    f32 offset[3];
    Particle_InitParams(&p, vars, 0);
    p.frames = g_ParticleSprites + 0xc;
    p.numFrames = 2;
    p.colors = (u32*)g_ParticleColors;
    p.numColors = 16;
    p.sizeStart = 0x80;
    p.sizeEnd = 0x400;
    p.unk58 = 1.0f;
    p.flags |= PF_FOLLOW_ORIENT;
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
    u16 attachTo = vars->ai->objId;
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

// Per train type: node names of the three gun mounts (0x5FFAA0, stride 0x90, shared with TrainAimTable):
// base (turns about Y), barrel (tilts about X) and muzzle (recoil); a NULL name means the mount does not exist.
typedef struct TrainNodeNames TrainNodeNames;
struct TrainNodeNames {     // names: RE_IMAGE_PTR, 0 = none
    u32 base[3];
    u32 barrel[3];
    u32 muzzle[3];
    u8 rest[0x6c];
};
RE_LAYOUT(TrainNodeNames, 0x90);
#define g_TrainNodeNames RE_IMAGE(0x005FFAA0, TrainNodeNames)

// Per train type shadow set-up (0x1c bytes at 0x5FF920).
typedef struct TrainShadowInfo TrainShadowInfo;
struct TrainShadowInfo {
    f32 fadeHeight;     // +0x00 of the Shadow
    f32 heightShift;    // +0x04
    f32 halfLength;     // +0x08 (scaled by +0x88)
    f32 halfWidth;      // +0x0c
    f32 offsFwd;        // +0x10 (scaled)
    f32 maxAlpha;       // +0x14
    u16 type;           // +0x18
    u16 pad;
};
_Static_assert(sizeof(TrainShadowInfo) == 0x1c, "TrainShadowInfo");
#define g_TrainShadow RE_ARRAY(0x005FF920, TrainShadowInfo)

// 0x004B0C10: message handler of the train cars (actor types 0x2f engine, 0x30 defence car, 0x31 container, 0x34 / 0x35
// rebel engine / cargo car). The state of the guns and sounds is in TrainAi, the AI's vars.
s32 __cdecl Train_Handler(GameObj* obj, s16 msg, void* data)
{
    TrainVars* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        TrainActor* a = data;
        const char* modelName;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(TRAIN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kTrainFile, 0x696);
        vars->actor = a;
        switch (a->hdr.type) {
        default:
            Assert_Fail("0", kTrainFile, 0x69e);
            // fall through
        case 0x2f: vars->type = TRAIN_ENGINE; modelName = "tr_engine"; break;
        case 0x30: vars->type = TRAIN_DEFENSE; modelName = "tr_defense"; break;
        case 0x31: vars->type = TRAIN_CONTAINER; modelName = "tr_container"; break;
        case 0x34: vars->type = TRAIN_REBEL_ENGINE; modelName = "r_tr_engine"; break;
        case 0x35: vars->type = TRAIN_REBEL_CARGO; modelName = "r_tr_cargo"; break;
        }
        vars->inst = Model_CreateInst(modelName);
        if (vars->inst == NULL)
            Assert_Fail("train->inst != NULL", kTrainFile, 0x6b6);
        vars->inst->lodDist = (f32*)RE_ADDR(0x005FF908);
        if (vars->type == TRAIN_ENGINE) {
            vars->hatchAnim = TexAnim_Load("trn_eng_topmain", "imp_stuff/trainhatch");
            if (vars->hatchAnim == 0xffff)
                Assert_Fail("train->HatchAnimID != TEX_ANIM_ERROR", kTrainFile, 0x6bc);
        }
        vars->body.frame.pos.x = a->hdr.pos.x;
        vars->body.frame.pos.y = a->hdr.pos.y;
        vars->body.frame.pos.z = a->hdr.pos.z;
        Frame_SetRotation(&vars->body.frame, a->hdr.euler.x, a->hdr.euler.y, a->hdr.euler.z);
        vars->body.vel.z = 0.0f;
        vars->body.vel.y = 0.0f;
        vars->body.vel.x = 0.0f;
        f32 inv = 1.0f / vars->inst->def->radius;
        vars->scale = inv * a->scale.x;
        HalMatrix* mtx = &vars->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->scale.x, inv * a->scale.y, inv * a->scale.z);
        hal_MtxRotateX(mtx, a->hdr.euler.x);
        hal_MtxRotateY(mtx, a->hdr.euler.y);
        hal_MtxRotateZ(mtx, a->hdr.euler.z);
        hal_MtxAddTranslation(mtx, vars->body.frame.pos.x, vars->body.frame.pos.y, vars->body.frame.pos.z);
        vars->radius = vars->inst->def->sphereScale * vars->scale;
        obj->frame = &vars->body.frame;
        obj->inst = vars->inst;
        vars->farTicks = 0;
        for (s32 i = 0; i < 3; i++) {
            const TrainNodeNames* names = &g_TrainNodeNames[vars->type];
            if (names->base[i] != 0)
                vars->base[i] = Model_FindNode(vars->inst, RE_IMAGE_PTR(names->base[i]), &vars->baseInfo[i]);
            else
                vars->base[i] = NULL;
            if (names->barrel[i] != 0)
                vars->barrel[i] = Model_FindNode(vars->inst, RE_IMAGE_PTR(names->barrel[i]), &vars->barrelInfo[i]);
            else
                vars->barrel[i] = NULL;
            if (names->muzzle[i] != 0)
                vars->muzzle[i] = Model_FindNode(vars->inst, RE_IMAGE_PTR(names->muzzle[i]), &vars->muzzleInfo[i]);
            else
                vars->muzzle[i] = NULL;
        }
        vars->objNode = List_Insert(g_ObjLists[14], obj);
        s32 cls = a->side;
        vars->sideNode = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
        vars->groupNode = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (a->inRadarList != 0)
            vars->radarNode = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            vars->radarNode = 0xffff;
        AiSys_Create(&vars->ai, 0xe0, obj, (void*)Train_OnAiReset, NULL);
        TrainAi* user = vars->ai->vars;
        user->rollPhase = (f32)crt_fabs(Obj_RandSigned(320.0f));
        user->rollRate = 1.0f;
        user->turnSoundOn = 0;
        user->engineSoundOn = 0;
        const char* pathName = (const char*)a + a->pathName;
        if (pathName[0] != '-') {
            u8* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("Spline != NULL", kTrainFile, 0x701);
            TrainActor* act = vars->actor;
            AiMove_StartPathA(vars->ai, link, user->moveSpeed, act->pathStart,
                              act->pathLiftDist, act->pathLiftRoll, 0);
            AiMove_SetFlags(vars->ai, MOVEF_NOTE_SPEED | MOVEF_NOTE_WAITED, 0);
            Train_StartLoopSfx_45(vars);
        }
        const TrainShadowInfo* si = &g_TrainShadow[vars->type];
        vars->shadow = Shadow_Create(si->halfWidth * vars->scale, si->halfLength * vars->scale, si->type);
        vars->shadow->fadeHeight = si->fadeHeight;
        vars->shadow->offsFwd = si->offsFwd * vars->scale;
        vars->shadow->heightShift = si->heightShift;
        vars->shadow->maxAlpha = si->maxAlpha;
        break;
    }
    case MSG_DESTROY: {
        Train_StopLoopSfx_A(vars);
        Train_StopLoopSfx_B(vars);
        if (vars->shadow != NULL)
            gsys_free(vars->shadow);
        TrainActor* a = vars->actor;
        Ai_OnDestroyed(vars->ai, Ai_GetHealth(vars->ai) <= 0, a, 0, &a->destroyed.counter);
        AiSys_Destroy(&vars->ai);
        Model_FreeInst(vars->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        Train_UpdateTimers(vars, dt * 4.0f);
        switch (vars->state) {
        case 0:
            vars->state = 1;
            // fall through
        case 1:
            L3d_CheckZone(&vars->body, dt, vars->actor->zones);
            AiMove_Update(vars->ai, dt);
            Train_UpdateWheelRoll(vars, dt);
            Train_UpdateDrawFrames(vars);
            switch (vars->type) {
            case 0:
                Train_FindLinkedCars(vars);
                Train_ChainExplosion(vars);
                // fall through
            case 1:
                if (vars->gunsLost == 0) {           // the guns are still alive
                    TrainActor* a = vars->actor;
                    Ai_SelectTarget(vars->ai, a->targetMode1, a->targetMode2, dt);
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
            AiMove_Update(vars->ai, dt);
            Train_UpdateWheelRoll(vars, dt);
            Train_UpdateDrawFrames(vars);
            if (vars->smokeStarted == 0) {
                vars->smokeStarted = 1;
                Train_SpawnEffects(vars);
            } else {
                vars->explosionTimer = vars->explosionTimer - dt;
                if (!(vars->explosionTimer > 0.0f)) {
                    vars->explosionTimer = (f32)(crt_rand() % 4) * 0.03333333507180214f;
                    vars->explosionsLeft = vars->explosionsLeft - 1;
                    if (vars->explosionsLeft > 0) {
                        HalVec3 p;
                        p.x = Obj_RandSigned(640.0f) + vars->body.frame.pos.x;
                        p.y = vars->body.frame.pos.y - 0.6000000238418579f;
                        p.z = Obj_RandSigned(64.0f) + vars->body.frame.pos.z;
                        f32 size = (f32)(crt_fabs(Obj_RandSigned(64.0f)) + 1.0);
                        Explosion_Spawn(&p, size);
                        Train_PlaySfx_2a(&vars->body.frame.pos);
                    } else {
                        Explosion_Spawn(&vars->body.frame.pos, vars->radius * 3.0f);
                        Train_PlaySfx_23(&vars->body.frame.pos);
                        if (vars->type == TRAIN_ENGINE || vars->type == TRAIN_REBEL_ENGINE)
                            vars->wreckWanted = 1;
                        else
                            Train_SwapModel(vars);
                        if (vars->wreckWanted == 0)
                            vars->state = 3;
                        else
                            vars->state = 4;
                        vars->fallSpeed = 0.0f;
                        vars->spin = 0.0f;
                        vars->spinAxis = (crt_rand() & 1) ? 2 : 5;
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
                    Sfx_RandomConeDir(&p, &v, vars->radius / 2.0f, 0x5a, 0, 0);
                    p.x = p.x + vars->body.frame.pos.x;
                    p.y = p.y + vars->body.frame.pos.y;
                    p.z = p.z + vars->body.frame.pos.z;
                    Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                    f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
                    f32 life = ((f32)(crt_fabs(Obj_RandSigned(25.600000381469727f)) + 2.0));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(32.0f) * 5.0f) + 20.0));
                    Sfx_SpawnDebris(&p, &v, spin, life, scale);
                }
                Sfx_SpawnSmokeEmitter(&vars->body.frame.pos, (s16)0xffff, 2.0f, 1.5f, 1.2000000476837158f, 0.800000011920929f);
                ObjBody frame;
                f32 extents[3], center[3];
                hal_MemCopy(&frame, vars, 0x30);
                Sfx_GetObjectExtents(obj->id, extents, center);
                frame.frame.pos.x = frame.frame.pos.x + center[0];
                frame.frame.pos.y = frame.frame.pos.y + center[1];
                frame.frame.pos.z = frame.frame.pos.z + center[2];
                Sfx_SpawnShockwave(2, &frame, NULL, vars->radius * 0.699999988079071f, vars->radius * 1.100000023841858f, 0.5f);
                Explosion_Spawn(&vars->body.frame.pos, vars->radius * 3.5f);
                Train_PlaySfx_23(&vars->body.frame.pos);
                Obj_Delete(obj->id);
                return 1;
            }
            break;
        }
        case 3:                                             // wreck moving on: stops when the wreck is wanted
            AiMove_Update(vars->ai, dt);
            Train_UpdateWheelRoll(vars, dt);
            Train_UpdateDrawFrames(vars);
            if (vars->wreckWanted != 0)
                vars->state = 4;
            break;
        default: break;
        }
        if (vars->actor->removeWhenFar == 0 || L3d_IsNearViewer(&vars->body.frame.pos) != 0) {
            vars->farTicks = 0;
        } else {
            vars->farTicks = (u8)vars->farTicks + g_FrameTicks;
            if (vars->farTicks > 0x14) {             // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(vars->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        TrainAi* user = vars->ai->vars;
        if (user->turnSoundOn != 0)
            snd3d_SetEmitter(&user->turnSound, &vars->body.frame.pos, &vars->body.vel, 0x6e);
        if (user->engineSoundOn != 0)
            snd3d_SetEmitter(&user->engineSound, &vars->body.frame.pos, &vars->body.vel, user->engineVolume);
        Model_Draw(args->view, vars->inst, &vars->body.frame, vars->radius);
        if (vars->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &vars->body.frame, vars->shadow);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = vars->ai;
        Train_OnHit(vars, hit);
        if (hit->type == 0xc) {                             // fire: the guns take damage on their own counter
            if (hit->pos != NULL) {
                HalVec3 at;
                Sfx_BacktrackPos(hit->pos, NULL, (f32*)&at, 0.05000000074505806f);
                Fireball_Spawn(&at, 0.4000000059604645f);
            }
            Train_PlaySfx_35(&vars->body.frame.pos);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            s32* health = &ByDifficulty(vars->actor->gunHealth);
            if (vars->gunsLost == 0) {
                *health = *health - hit->damage;
                if (*health <= 0) {
                    vars->gunsLost = 1;
                    TrainActor* a = vars->actor;
                    Actor_ApplyEvent(&a->gunsLost);
                    for (s32 i = 0; i < 6; i++)
                        Sfx_SpawnBurningWreck(NULL, obj->id, 0.4000000059604645f, 1);
                }
            }
        } else if (hit->type == 0xb && hit->shooterId == obj->id) {
            // an explosion of this very car: ignored
        } else if (Ai_GetHealth(ai) > 0) {
            TrainActor* a = vars->actor;
            Sfx_SpawnImpactByType(data);
            Train_PlaySfx_2a(&vars->body.frame.pos);
            // the engine (type 0) and the reverse engine (type 3) are invulnerable until a mission flag / counter is met
            if (vars->type == TRAIN_ENGINE) {
                if (a->hitFlag != 0 && g_GameFlags[a->hitFlag] == 0)
                    goto hitDone;
                if (a->hitCounter != 0 && g_GameCounters[a->hitCounter] < a->hitCount)
                    goto hitDone;
            }
            if (vars->type == TRAIN_REBEL_ENGINE) {
                if (a->rebel.hitFlag != 0 && g_GameFlags[a->rebel.hitFlag] == 0)
                    goto hitDone;
                if (a->rebel.hitCounter != 0 && g_GameCounters[a->rebel.hitCounter] < a->rebel.hitCount)
                    goto hitDone;
            }
            Train_Nop();
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                vars->state = 2;
                vars->explosionsLeft = (crt_rand() % 8) + 10;
                vars->smokeStarted = 0;
                vars->explosionTimer = 0.0f;
                Node_Remove(vars->objNode, obj);
                if (vars->radarNode != 0xffff)
                    Node_Remove(vars->radarNode, obj);
                Actor_ApplyEvent(&a->destroyed);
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
    case 9: {   // a note
        ActorNote* note = data;
        switch ((s8)note->kind) {
        case NOTE_PATH_WAIT:                                             // new path parameters
            AiMove_SetPathParams(vars->ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
            break;
        case NOTE_SPEED:                                             // new speed: also told to the cars of the train
            if ((vars->type == TRAIN_ENGINE || vars->type == TRAIN_REBEL_ENGINE) && vars->linked != 0) {
                for (s32 i = 0; i < vars->numCars; i++) {
                    if (vars->carAlive[i] == 1)
                        msg_SendToList(vars->cars[i], 9, note);
                }
            }
            AiMove_SetSpeed(vars->ai, note->speed.speed, note->speed.minSpeed, note->speed.blendTime, note->speed.relative);
            break;
        case NOTE_WRECK:
            vars->wreckWanted = 1;
            break;
        case NOTE_SIDE:                                             // side change
            if (Ai_GetHealth(vars->ai) > 0) {
                u32 side = note->side;
                Node_Remove(vars->sideNode, obj);
                vars->sideNode = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(vars->groupNode, obj);
                vars->groupNode = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (vars->radarNode != 0xffff) {
                    Node_Remove(vars->radarNode, obj);
                    if (vars->actor->inRadarList != 0)
                        vars->radarNode = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(vars->ai, (s16)side);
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
