// Object type Tie (original src/Objects/TIE_Fighter.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Flyers.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x004AFD28: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Tie_PlaySfx_21_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x21, 0x7F, 0x50);
}
RE_HOOK(0x004AFD28, Tie_PlaySfx_21_A);

// 0x004AFD50: one-shot positional sound 0x73
__attribute__((noinline)) void __cdecl Tie_PlaySfx_73_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.8f, 0x73, 0x7F, 0x50);
}
RE_HOOK(0x004AFD50, Tie_PlaySfx_73_A);

// 0x004AFD78: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Tie_PlaySfx_21_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x21, 0x7F, 0x50);
}
RE_HOOK(0x004AFD78, Tie_PlaySfx_21_B);

// 0x004AFDA0: one-shot positional sound 0x73
__attribute__((noinline)) void __cdecl Tie_PlaySfx_73_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.8f, 0x73, 0x7F, 0x50);
}
RE_HOOK(0x004AFDA0, Tie_PlaySfx_73_B);

// 0x004AFDC8: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl Tie_PlaySfx_2a_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x5A);
}
RE_HOOK(0x004AFDC8, Tie_PlaySfx_2a_A);

// 0x004AFDF0: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl Tie_PlaySfx_2a_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 12.0f, 0.5f, 0x2a, 0x6E, 0x50);
}
RE_HOOK(0x004AFDF0, Tie_PlaySfx_2a_B);

// 0x004B031C: one-shot positional sound 0xb
__attribute__((noinline)) void __cdecl Tie_PlaySfx_b(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 10.0f, 0.4f, 0xb, 0x6E, 0x3C);
}
RE_HOOK(0x004B031C, Tie_PlaySfx_b);

// 0x004B0344: one-shot positional sound 0x31
__attribute__((noinline)) void __cdecl Tie_PlaySfx_31(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 15.0f, 0.2f, 0x31, 0x6E, 0x3C);
}
RE_HOOK(0x004B0344, Tie_PlaySfx_31);

// 0x004B071F: one-shot positional sound 0x30
__attribute__((noinline)) void __cdecl Tie_PlaySfx_30(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.8f, 0x30, 0x6E, 0x3C);
}
RE_HOOK(0x004B071F, Tie_PlaySfx_30);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004AFCA0: starts the engine loop (engine) at the pitch 0x2000
__attribute__((noinline)) void __cdecl Tie_StartLoopSfx_7(TIE_OBJECT_VARS* vars)
{
    vars->engineOn = 1;
    vars->enginePitch = 0x2000;
    Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 21.0f, 0.6f, 0xf, 7, 0x7f, 0x28);
}
RE_HOOK(0x004AFCA0, Tie_StartLoopSfx_7);

// 0x004AFCE4: same state, other sound (0x51)
__attribute__((noinline)) void __cdecl Tie_StartLoopSfx_51(TIE_OBJECT_VARS* vars)
{
    vars->engineOn = 1;
    vars->enginePitch = 0x2000;
    Obj_StartLoopSfxAt(&vars->engine, &vars->body.frame.pos, 12.0f, 0.6f, 0xf, 0x51, 0x7f, 0x3c);
}
RE_HOOK(0x004AFCE4, Tie_StartLoopSfx_51);

static const f32 kTieSpread[3] = {1.0f, 1.0f, 1.0f};

// Message 10 of the Tie's laser bolts: target = what the shooter aims at, word and damage are raw dwords.
typedef struct TieShotMsg TieShotMsg;
struct TieShotMsg {
    u16 type;
    u16 target;
    u8 pad[8];
    u32 word;       // +0x0c copy of g_ScriptValue, raw
    u32 damage;     // +0x10 the actor's shotTurn by difficulty, raw
    u8 pad2[0x10];
};

// 0x004AFE18: AI reset
__attribute__((noinline)) void __cdecl Tie_OnAiReset(GameObj* obj)
{
    TIE_OBJECT_VARS* vars = obj->data;
    TieActor* a = vars->actor;
    vars->state = TIE_NEW;
    vars->bombing = 0;
    vars->unk_88 = 0;
    Ai_InitHealth(vars->ai, &a->base.health, a);
    Ai_InitWander(vars->ai, ByDifficulty(a->cone), ByDifficulty(a->range),
                  ByDifficulty(a->playerCone), ByDifficulty(a->playerRange));
    Ai_SetMode(vars->ai, (s16)a->side);
    extern s32 __cdecl Tie_AimGun(GameObj * obj, s32 which);
    Ai_SetupGun(vars->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance,
                (void*)Tie_AimGun, 0, 10.0f, 15.0f, 0);
}
RE_HOOK(0x004AFE18, Tie_OnAiReset);

static void Tie_SendShotMsg(TIE_OBJECT_VARS* vars, u16 shot, TieShotMsg* msg)
{
    (void)vars;
    msg_SendToList(shot, MSG_MODIFY_SHOT, &msg);
}

// 0x004AFF2D: AI gun callback by kind: fighter, bomber and defender fire one gun "a_b" (two locators by `which`, the first also
// re-arms the AI target), the interceptor both barrels of a pair ("a_b" or "c_d"), TIE_TCC its heavy gun (weapon 0, no message).
__attribute__((noinline)) s32 __cdecl Tie_AimGun(GameObj* obj, s32 which)
{
    TIE_OBJECT_VARS* vars = obj->data;
    void* ai = vars->ai;
    ModelInst* inst = vars->inst;
    TieShotMsg msg;
    memset(&msg, 0, sizeof msg);
    msg.type = SHOTMOD_TARGET;
    msg.target = Ai_GetTargetId(ai);
    msg.word = *(u32*)&g_ScriptValue;
    ObjFrame f1, f2;
    HalMatrix m;
    switch (vars->kind) {
    case TIE_FIGHTER:
    case TIE_BOMBER:
    case TIE_DEFENDER:
        if (which == 0) {
            Ai_SetGunTarget(ai, 1.0f / 30.0f, 0);
            Model_GetLocator(inst, "a_b", 0, &f1, NULL, 0);
        } else {
            Model_GetLocator(inst, "a_b", 1, &f1, NULL, 0);
        }
        msg.damage = ByDifficulty(vars->actor->shotTurn);
        if (AiMove_GunAimSpeed(ai, &f1, 0, NULL) == 1) {
            Tie_SendShotMsg(vars, Ai_FireWeapon(ai, SHOT_LASER_TIE, &f1, kTieSpread, 1, 10.0f, -1.0f), &msg);
            Tie_PlaySfx_b(&vars->body.frame.pos);
        }
        break;
    case TIE_INTERCEPTOR:
        if (which == 0) {
            Ai_SetGunTarget(ai, 1.0f / 6.0f, 0);
            Model_GetLocator(inst, "a_b", 0, &f1, &m, 0);
            Model_GetLocator(inst, "a_b", 1, &f2, &m, 1);
        } else {
            Model_GetLocator(inst, "c_d", 0, &f1, &m, 0);
            Model_GetLocator(inst, "c_d", 1, &f2, &m, 1);
        }
        msg.damage = ByDifficulty(vars->actor->shotTurn);
        if (AiMove_GunAimSpeed(ai, &f1, 0, NULL) == 1) {
            Tie_SendShotMsg(vars, Ai_FireWeapon(ai, SHOT_LASER_TIE, &f1, kTieSpread, 1, 10.0f, -1.0f), &msg);
            Tie_SendShotMsg(vars, Ai_FireWeapon(ai, SHOT_LASER_TIE, &f2, kTieSpread, 1, 10.0f, -1.0f), &msg);
            Tie_PlaySfx_b(&vars->body.frame.pos);
        }
        break;
    case TIE_TCC:
        if (which == 0) {
            Ai_SetGunTarget(ai, 1.0f / 15.0f, 0);
            Model_GetLocator(inst, "a_b", 0, &f1, NULL, 0);
        } else {
            Model_GetLocator(inst, "a_b", 1, &f1, NULL, 0);
        }
        if (AiMove_GunAimSpeed(ai, &f1, 0, NULL) == 1) {
            Ai_FireWeapon(ai, SHOT_LASER, &f1, kTieSpread, 1, 10.0f, -1.0f);
            Tie_PlaySfx_31(&vars->body.frame.pos);
        }
        break;
    }
    return 0;
}
RE_HOOK(0x004AFF2D, Tie_AimGun);

// 0x004B036C: TIE_FALLING (shot down): falls with the velocity until it is near a target (TIE_ON_LAND) or reaches the ground
// (TIE_ON_LAND, or TIE_IN_WATER over a surface other than type 0). Tumbles about tumbleAxis at tumbleRate; enginePitch grows with
// time, up to 0x3fff.
__attribute__((noinline)) void __cdecl Tie_UpdateDying(TIE_OBJECT_VARS* vars, f32 dt)
{
    if (vars->state != TIE_FALLING)
        return;
    vars->body.frame.pos.x = vars->body.vel.x * dt + vars->body.frame.pos.x;
    vars->body.frame.pos.y = vars->body.vel.y * dt + vars->body.frame.pos.y;
    vars->body.frame.pos.z = vars->body.vel.z * dt + vars->body.frame.pos.z;
    if (Ai_FindTargetNear(vars->ai, dt, 100) == 1)
        vars->state = TIE_ON_LAND;
    vars->body.vel.y = 2.2f * dt + vars->body.vel.y;
    f32 ground = World_GetHeight(vars->body.frame.pos.x, vars->body.frame.pos.z, g_HeightCache, NULL);
    if (ground < vars->body.frame.pos.y) {
        vars->body.frame.pos.y = ground;
        vars->state =
            ((u8)((World_GetSurfaceType(vars->body.frame.pos.x, vars->body.frame.pos.z, g_HeightCache) != SURFACE_LAND) + 3));
    }
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, &vars->tumbleAxis, -vars->tumbleRate);
    HalVec3 out;
    hal_QuatRotateVector(&q, &vars->body.frame.fwd, &out);
    vars->body.frame.fwd.x = out.x;
    vars->body.frame.fwd.y = out.y;
    vars->body.frame.fwd.z = out.z;
    hal_QuatRotateVector(&q, &vars->body.frame.up, &out);
    vars->body.frame.up.x = out.x;
    vars->body.frame.up.y = out.y;
    vars->body.frame.up.z = out.z;
    vars->enginePitch = ((s16)((s16)vars->enginePitch + ((s16)(((s32)(dt * 2497.56103515625f))))));
    if (vars->enginePitch > 0x3fff)
        vars->enginePitch = 0x3fff;
}
RE_HOOK(0x004B036C, Tie_UpdateDying);

// 0x004B0520: gun update; plus the bomb run: while `bombing` is set a bomb (weapon 9) drops from locator "c" every bombPeriod
// seconds, at most bombsLeft per run and as long as the actor's bombs (by difficulty) last. With bombsFall the bomb drops straight
// down, otherwise it keeps the velocity of the TIE. It does bombDamage and gets a message (type 6) with bombValue.
__attribute__((noinline)) void __cdecl Tie_UpdateGuns(TIE_OBJECT_VARS* vars, f32 dt)
{
    void* ai = vars->ai;
    if (Ai_TargetInPlayerRange(ai) == 1)
        Ai_UpdateGun(ai, dt, 0, 0);
    if (vars->bombing == 0)
        return;
    vars->bombTimer = vars->bombTimer - dt;
    if (vars->bombTimer > 0.0f)
        return;
    s32* bombs = &ByDifficulty(vars->actor->bombs);
    if (*bombs < 1) {
        vars->bombing = 0;
        return;
    }
    *bombs = *bombs - 1;
    vars->bombTimer = vars->bombPeriod;
    ObjBody bomb;
    Model_GetLocator(vars->inst, "c", 0, &bomb.frame, NULL, 0);
    if (vars->bombsFall == 1) {
        bomb.vel.x = 0.0f;
        bomb.vel.y = 4.0f;
        bomb.vel.z = 0.0f;
    } else {
        bomb.vel.x = vars->body.vel.x;
        bomb.vel.y = vars->body.vel.y + 4.0f;
        bomb.vel.z = vars->body.vel.z;
    }
    f32 savedScale = Ai_GetDamageScale(ai);
    Ai_SetDamageScale(ai, *(u32*)&vars->bombDamage);
    u16 shot = Ai_FireWeapon(ai, SHOT_AI_BOMB, &bomb.frame, NULL, 0, 0.0f, -1.0f);
    Ai_SetDamageScale(ai, *(u32*)&savedScale);
    BombInit msg = {0};
    msg.type = SHOTMOD_RADIUS;
    msg.value = vars->bombValue;
    msg_SendToList(shot, MSG_MODIFY_SHOT, &msg);
    Tie_PlaySfx_30(&vars->body.frame.pos);
    vars->bombsLeft = vars->bombsLeft - 1;
    if (vars->bombsLeft < 1)
        vars->bombing = 0;
}
RE_HOOK(0x004B0520, Tie_UpdateGuns);

RE_FUNC(0x004D9D30, ObjFrame*, __cdecl, Player_GetFrame, (s32 player));
void __cdecl Train_PlaySfx_0(TIE_OBJECT_VARS* vars);   // 0x004B0BB9 (lives in Train.c, called from Tie code)

// 0x004B0747: effects when a TIE is hit. Mode 0 (killed at close range by the player: arg4 == 0, shooter id3 is the player,
// closer than 3 and nearly head-on to shooter id2's forward vector): explosion, flash, TIE_VANISH, 3..4 debris pieces half the
// time. Mode 1 (damaged): TIE_FALLING with a smoke / fire trail (`trailing` is set); arg4 == 0xc: falling only.
// Then a random tumbleAxis / tumbleRate, and a sound unless the kind is TIE_TCC.
__attribute__((noinline)) void __cdecl Tie_SpawnEffects(TIE_OBJECT_VARS* vars, u16 id2, u16 id3, s32 arg4)
{
    s32 mode = 1;
    if (arg4 == SHOT_LASER && id3 == Player_GetObjId(0)) {
        ObjFrame* pf = Player_GetFrame(0);
        HalVec3 d = {pf->pos.x - vars->body.frame.pos.x, pf->pos.y - vars->body.frame.pos.y, pf->pos.z - vars->body.frame.pos.z};
        if (hal_VecLength(&d) < 3.0f) {
            ObjFrame* shooter = Obj_GetFrame(id2);
            if (hal_VecDot(&shooter->fwd, &vars->body.frame.fwd) < -0.9396926f)
                mode = 0;
        }
    }
    if (arg4 == SHOT_ION)
        mode = 2;
    if (mode == 0) {
        Explosion_Spawn(&vars->body.frame.pos, vars->radius * 4.0f);
        HalVec3 dir;
        Sfx_RandomDirFromCamera(NULL, &dir, 0.0f, 0, 5, 1);
        Sfx_SpawnExplosionFlash(1, &vars->body.frame.pos, &dir, NULL, 0.1f, 0.7f, 0.15f, 1.0f);
        vars->state = TIE_VANISH;
        if ((crt_rand() & 1) != 0) {
            s32 count = (crt_rand() & 1) + 3;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, vars->radius / 2.0f, 0x87, 0, 0);
                p.x = p.x + vars->body.frame.pos.x;
                p.y = p.y + vars->body.frame.pos.y;
                p.z = p.z + vars->body.frame.pos.z;
                Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(106.66666412353516f)) + 0.8999999761581421));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 16.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
        }
    } else if (mode == 1) {
        vars->state = TIE_FALLING;
        vars->trailing = 1;
        Obj_SpawnCrippleTrail(&vars->body, vars->ai->MyID);
    } else {
        vars->state = TIE_FALLING;
        vars->trailing = 1;
    }
    Obj_RandomTumble(&vars->tumbleAxis, &vars->tumbleRate, 6.400000095367432f, 8.0);
    if (vars->kind != TIE_TCC)
        Train_PlaySfx_0(vars);
}
RE_HOOK(0x004B0747, Tie_SpawnEffects);

static const char kTieFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\TIE_Fighter.c";
RE_FUNC(0x0058F4A0, u32, __fastcall, sndFXPitchBend, (u32 voice, u16 pitch));

// Starts the follow-a-formation behaviour named by `name` (without the '+') and sets the AI's move flags from the actor
// record. Inlined twice in Tie_Handler (create and the follow command).
#define TIE_FOLLOW_FLAGS(vars, a)                                                           \
    u16 flags = 0;                                                                          \
    if ((a)->followFlag40 != 0)                                                           \
        flags |= MOVEF_BLIND_GROUND;                                                        \
    if ((a)->followFlag80 != 0)                                                           \
        flags |= MOVEF_BLIND_OBJECTS;                                                       \
    AiMove_SetFlags((vars)->ai, flags, ~flags)

// 0x004AE850: TIE fighter family (actor types 0x12 interceptor, 0x13 bomber, 0x29 TIE defender, 0x43 Victory-class-style
// "v_tcc_hi" model, everything else the plain fighter). obj->data is allocated by the caller (the size assert only fires when
// obj->flags & 1). radarNode is only used when the actor's inRadarList is set.
// Messages: 1 / 8 create (8: clone of another TIE, `data` = SpawnAltParams), 2 destroy, 3 update, 4 draw, 5 hit,
// 6 "a shot passed" (random sidestep away from the shooter whose id is in `data`), 7 forward hit, 9 AI commands
// (0 shot parameters of the bomber, 6 relay a hit to the list with this object's id, 7 follow, 8 side change). Always returns 1.
s32 __cdecl Tie_Handler(GameObj* obj, s16 msg, void* data)
{
    TIE_OBJECT_VARS* tie = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        TieActor* a = data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        s16 variant;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(TIE_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kTieFile, 0x2b4);
        if (obj->flags & OBJF_CLONE) {
            a = alt->l3dCloneParam;
            tie->actor = a;
        } else {
            tie->actor = a;
        }
        switch (a->base.hdr.BaseType) {
        case ACTORTYPE_TIE_BOMBER:
            variant = 2;
            tie->inst = Model_CreateInst("tie_bomber");
            break;
        case ACTORTYPE_TIE_INTERCEPTOR:
            variant = 1;
            tie->inst = Model_CreateInst("tie_inter");
            break;
        case ACTORTYPE_TIE_D:
            variant = 3;
            tie->inst = Model_CreateInst("tie_d");
            break;
        case ACTORTYPE_CLOUD_CAR:
            variant = 4;
            tie->inst = Model_CreateInst("v_tcc_hi");
            break;
        default:
            variant = 0;
            tie->inst = Model_CreateInst("tie_fighter");
            break;
        }
        if (tie->inst == NULL)
            Assert_Fail("tie->inst != NULL", kTieFile, 0x2d5);
        tie->inst->lodDist = (f32*)RE_ADDR(0x005FF7A0);
        if ((u16)msg == MSG_CREATE) {
            tie->body.frame.pos.x = a->base.hdr.pos.x;
            tie->body.frame.pos.y = a->base.hdr.pos.y;
            tie->body.frame.pos.z = a->base.hdr.pos.z;
            pathName = (const char*)a + a->path.name;
        } else if (((const LevelActor*)alt->AppearObj)->noHealth == 3) {      // appears at a point actor: its position and the generator's name
            tie->body.frame.pos = *alt->appearPos;
            pathName = alt->name;
        } else {
            pathName = (const char*)a + a->path.name;
            if (pathName != NULL && pathName[0] == '+') {
                tie->body.frame.pos = *alt->appearPos;
            } else {
                tie->body.frame.pos.x = 0.0f;
                tie->body.frame.pos.y = 0.0f;
                tie->body.frame.pos.z = 0.0f;
                pathName = "-";
            }
        }
        Frame_SetRotation(&tie->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        tie->body.vel.z = 0.0001f;                 // 1e-4: the velocity starts at (almost) zero
        tie->body.vel.y = 0.0001f;
        tie->body.vel.x = 0.0001f;
        Frame_ToMatrixScaled(&tie->inst->nodes[0].local, &tie->body.frame, &a->base.scale);
        obj->frame = &tie->body.frame;
        obj->inst = tie->inst;
        tie->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        s32 cls = a->side;
        tie->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(cls)], obj);
        tie->sideNode = List_Insert(g_ObjListIds[cls != SIDE_ENEMY ? OBJLIST_FRIEND_AIR : OBJLIST_ENEMY_AIR], obj);
        if (a->inRadarList != 0)
            tie->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
        else
            tie->radarNode = NODE_NIL;
        AiSys_Create(&tie->ai, 0, obj, (void*)Tie_OnAiReset, (u16)msg != MSG_CREATE ? (u8*)data : NULL);
        tie->kind = variant;
        tie->engineOn = 0;
        if (pathName[0] == '+') {                           // follow a formation
            TieActor* act = tie->actor;
            AiMove_StartFollow(tie->ai, (char*)pathName + 1, ByDifficulty(act->path.speed),
                               act->follow_b0, act->follow_ac);
            TIE_FOLLOW_FLAGS(tie, tie->actor);
        } else if (pathName[0] != '-') {                    // follow a spline
            u8* Spline = Actor_Find(pathName);
            if (Spline == NULL)
                Assert_Fail("Spline != NULL", kTieFile, 0x32f);
            TieActor* act = tie->actor;
            AiMove_StartPathA(tie->ai, Spline, ByDifficulty(act->path.speed), act->path.start,
                              act->path.liftDist, act->path.liftRoll, 0x40000000);
            AiMove_SetVariance(tie->ai, tie->actor->path.speedVariance, 2.0f, 10.0f);
        }
        if (pathName[0] != '-') {                          // engine loop for both follow modes
            if (variant != 4)
                Tie_StartLoopSfx_7(tie);
            else
                Tie_StartLoopSfx_51(tie);
        }
        switch (tie->kind) {
        case TIE_INTERCEPTOR: tie->shadow = Shadow_Create(0.22f, 0.35f, SHADOW_FLYER); break;
        case TIE_BOMBER: tie->shadow = Shadow_Create(0.35f, 0.23f, SHADOW_TIE_BOMBER); break;
        case TIE_DEFENDER: tie->shadow = Shadow_Create(0.22f, 0.35f, SHADOW_FLYER); break;
        case TIE_TCC: tie->shadow = NULL; break;
        default: tie->shadow = Shadow_Create(0.24f, 0.24f, SHADOW_FLYER); break;
        }
        if (tie->shadow != NULL) {
            tie->shadow->fadeHeight = 7.0f;
            tie->shadow->heightShift = 1.0f;
        }
        tie->farTicks = 0;
        tie->radius = tie->inst->def->sphereScale * tie->actor->base.scale.x;
        break;
    }
    case MSG_DESTROY: {
        TieActor* a = tie->actor;
        Ai_OnDestroyed(tie->ai, Ai_GetHealth(tie->ai) <= 0, a, 0, &a->base.destroyed.counter);
        if (tie->engineOn != 0)
            sndRemoveEmitter(&tie->engine);
        if (tie->shadow != NULL)
            gsys_free(tie->shadow);
        AiSys_Destroy(&tie->ai);
        Model_FreeInst(tie->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        L3d_CheckZone(&tie->body, dt, tie->actor->base.zones);
        switch (tie->state) {
        case TIE_NEW:
            tie->state = TIE_FLYING;
            // fall through
        case TIE_FLYING:
            AiMove_Update(tie->ai, dt);
            Ai_SelectTarget(tie->ai, tie->actor->targetMode, AITARGET_NONE, dt);
            Tie_UpdateGuns(tie, dt);
            break;
        case TIE_FALLING:
            Tie_UpdateDying(tie, dt);
            break;
        case TIE_ON_LAND:    // crashed on land: debris (if it was hit before), flash, bang
            if (tie->trailing != 0) {
                s32 count = crt_rand() % 2 + 3;
                for (s32 i = 0; i < count; i++) {
                    HalVec3 p, v;
                    Sfx_RandomConeDir(&p, &v, tie->radius / 2.0f, 0x5a, 0, 0);
                    p.x = p.x + tie->body.frame.pos.x;
                    p.y = p.y + tie->body.frame.pos.y;
                    p.z = p.z + tie->body.frame.pos.z;
                    Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                    f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.20000000298023224));
                    f32 life = ((f32)(crt_fabs(Obj_RandSigned(160.0f)) + 0.5));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 27.0));
                    Sfx_SpawnDebris(&p, &v, spin, life, scale);
                }
            }
            Sfx_SpawnFlashDefault(&tie->body.frame.pos, NULL, NULL, 1.0f, 1.0f);
            Explosion_Spawn(&tie->body.frame.pos, tie->radius * 4.0f);
            Shockwave_Spawn(&tie->body.frame.pos);
            if (tie->kind != TIE_TCC)
                Tie_PlaySfx_21_A(&tie->body.frame.pos);
            else
                Tie_PlaySfx_21_B(&tie->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        case TIE_IN_WATER: {                                           // crashed on water: debris, smoke, splash
            s32 count = crt_rand() % 3 + 5;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, tie->radius / 2.0f, 0x50, 0, 0);
                p.x = p.x + tie->body.frame.pos.x;
                p.y = p.y + tie->body.frame.pos.y;
                p.z = p.z + tie->body.frame.pos.z;
                Sfx_RandomRange(&v.x, 1.5f, 3.5f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(64.0f)) + 1.0));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
                Sfx_SpawnSmokePuff(&p, 0.1f, 0.4f);
            }
            Sfx_SpawnWaterSplash(&tie->body.frame.pos, 0.2f, 2.0f, 2.0f, 4.0f, 1.0f);
            Shockwave_Spawn(&tie->body.frame.pos);
            if (tie->kind != TIE_TCC)
                Tie_PlaySfx_73_A(&tie->body.frame.pos);
            else
                Tie_PlaySfx_73_B(&tie->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        }
        case TIE_VANISH:
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (tie->actor->removeWhenFar == 0 || L3d_IsNearViewer(&tie->body.frame.pos) != 0) {
            tie->farTicks = 0;
        } else {
            tie->farTicks = (u8)tie->farTicks + g_FrameTicks;
            if (tie->farTicks > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(tie->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        u8 state = tie->state;
        if (state == TIE_FALLING) {   // falling: the engine pitch drops with the spin
            Frame_ToMatrix(&tie->inst->nodes[0].local, &tie->body.frame, tie->actor->base.scale.x);
            if (tie->engineOn != 0) {
                snd3d_SetEmitter(&tie->engine, &tie->body.frame.pos, &tie->body.vel, 0x7f);
                u16 pitch = tie->enginePitch;
                sndFXPitchBend(sndCheckEmitter(&tie->engine), pitch);
            }
        } else if (state != TIE_ON_LAND) {
            Frame_ToMatrix(&tie->inst->nodes[0].local, &tie->body.frame, tie->actor->base.scale.x);
            if (tie->engineOn != 0)
                snd3d_SetEmitter(&tie->engine, &tie->body.frame.pos, &tie->body.vel, 0x7f);
        }
        Model_Draw(args->view, tie->inst, &tie->body.frame, tie->radius);
        if (tie->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &tie->body.frame, tie->shadow);
        break;
    }
    case MSG_CONTACT: {
        u16* other = (u16*)data;
        if (*other != NODE_NIL) {
            ObjFrame* of = Obj_GetFrame(*other);
            HalVec3 d;
            d.x = tie->body.frame.pos.x - of->pos.x;
            d.y = tie->body.frame.pos.y - of->pos.y;
            d.z = tie->body.frame.pos.z - of->pos.z;
            f32 len = hal_VecLength(&d);
            if (len > 0.0f) {
                d.x = d.x / len * 0.5f;
                d.y = d.y / len * 0.5f;
                d.z = d.z / len * 0.5f;
                AiMove_RandomOffset(tie->ai, &d);
            }
        }
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = tie->ai;
        if (Ai_GetHealth(ai) > 0) {
            Sfx_SpawnImpactByType((u8*)data);
            if (tie->kind != TIE_TCC)
                Tie_PlaySfx_2a_A(&tie->body.frame.pos);
            else
                Tie_PlaySfx_2a_B(&tie->body.frame.pos);
            if (Ai_GetMode(ai) == SIDE_ENEMY && g_InFrontend == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                Node_Remove(tie->objNode, obj);
                Node_Remove(tie->targetNode, obj);
                Node_Remove(tie->sideNode, obj);
                if (tie->radarNode != NODE_NIL)
                    Node_Remove(tie->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);           // (the node id is dropped)
                Tie_SpawnEffects(tie, (u16)hit->sourceId, hit->shooterId, hit->type);
                TieActor* a = tie->actor;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Obj_SetFlag10(obj);
            }
        }
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_FORWARD_HIT:
        Ai_ForwardHit(obj, data);
        return 1;
    case MSG_NOTE: {
        ActorNote* note = data;
        switch ((s8)note->kind) {
        case NOTE_USER:    // bomber shot parameters
            if (note->User.what == 0 && tie->kind == TIE_BOMBER) {
                f32 x = note->User.param3;
                tie->bombing = 1;
                tie->bombsFall = (x < 0.0f || x > 0.0f) ? 0 : 1;    // (the original tests x == 0 with the unordered case set)
                tie->bombTimer = 0.0f;
                tie->bombPeriod = note->User.Param2;
                tie->bombsLeft = (u16)(s32)note->User.param1;
                memcpy(&tie->bombDamage, &note->User.param4, 4);
                tie->bombValue = note->User.param5;
            }
            break;
        case NOTE_RELAY_HIT: {                                           // relay a fatal-looking hit (type 7) to the list with this object's id
            ObjHitMsg hit;
            hit.sourceId = note->hit.sourceId;
            hit.shooterId = NODE_NIL;
            hit.type = SHOT_NONE;
            hit.damage = note->hit.damage;
            hit.pos = NULL;
            msg_SendToList(obj->id, MSG_HIT, &hit);
            break;
        }
        case NOTE_FOLLOW: {                                           // follow a formation
            const char* name = note->follow;
            if (name[0] == '+') {
                TieActor* act = tie->actor;
                AiMove_StartFollow(tie->ai, (char*)name + 1, AiMove_GetSpeed(tie->ai),
                                   act->follow_b0, act->follow_ac);
                TIE_FOLLOW_FLAGS(tie, tie->actor);
            }
            break;
        }
        case NOTE_SIDE:                                             // side change
            if (Ai_GetHealth(tie->ai) > 0) {
                u32 side = note->side;
                Node_Remove(tie->targetNode, obj);
                tie->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(tie->sideNode, obj);
                tie->sideNode = List_Insert(g_ObjListIds[side != SIDE_ENEMY ? OBJLIST_FRIEND_GROUND : OBJLIST_ENEMY_GROUND], obj);
                if (tie->radarNode != NODE_NIL) {
                    Node_Remove(tie->radarNode, obj);
                    if (tie->actor->inRadarList != 0)
                        tie->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
                }
                Ai_SetMode(tie->ai, (s16)side);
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
RE_HOOK(0x004AE850, Tie_Handler);
