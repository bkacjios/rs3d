// Naboo starfighter handler (funcmap naboo.c, 0x00418d00..).
#include "craft/craft_fire.h"
#include "craft/craft_anim.h"
#include "craft/craft_tuning.h"
#include "main/sim.h"
#include "main/game.h"
#include "craft/slave1.h"   // RE_SLAVE1: a variant of this craft

typedef struct NabooVars NabooVars;
struct NabooVars {
    s32 player;            // +0x00
    u8 secGun;             // +0x04 secondary launcher, toggled per shot
    u8 unk_05;
    s16 aimId;             // +0x06 auto-aim target object, -1 none
    HalVec3 aimPos;        // +0x08
    void* flapInfo[2];     // +0x14 tail flaps (anim info), left/right
    void* flapNode[2];     // +0x1c flap_l_tn, flap_r_tn
};

// 0x0041941f: the flap's pitch, then the rest rotation.
void __cdecl Naboo_AnimFlap(void* node, NodeAnimInfo* info, f32 pitchDeg)
{
    HalMatrix* m = NodeAnim_Matrix(node);
    NodeAnim_Begin(m, info);
    hal_MtxRotateX(m, pitchDeg);
    NodeAnim_Rest(m, info);
    NodeAnim_End(m, info);
}
RE_HOOK(0x0041941F, Naboo_AnimFlap);

// 0x00419012: throttle 1.6875 .. 6.0 (steps 0.3, cruise creep to 3.0, 0.3 per second of boost
// held), hard bank on ACT_VIEW like the X-wing, Craft_Fly, chase camera, tail flaps follow the
// turn axis (+-45 degrees). No boost effect state (Craft_SetSFoil) for this craft.
void __cdecl Naboo_Control(NabooVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);

    if (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) {
        f32 target = cv->targetSpeed;
        const f32 frames = Frame_Steps(dt);
        f32 camDist = 0.375f;
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST))
            Craft_ThrottleFromStick(&target, &camDist, 0, dt);
        if (Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target - 0.3f * frames;
            camDist = camDist - 0.375f;
        }
        if (!Ctrl_IsActionDown(vars->player, ACT_VIEW) || (g_PlayerCtrlFlags[vars->player] & CTRLF_ALT_MODE)) {
            cv->bankLimit = 60.0f;
        } else {
            cv->bankLimit = 85.0f;
            target = target - 0.3f * frames;
            camDist = camDist - 0.375f;
        }
        if (target < 1.6875f)
            target = 1.6875f;
        target = Ctrl_GetActionHeldTime(vars->player, ACT_BOOST) / 1.0f * 0.3f * frames + target;
        Ctrl_GetActionHeldTime(vars->player, ACT_BOOST);   // result unused in the original
        if (!Ctrl_IsAxisActive(0, 2) && !Ctrl_IsAxisActive(1, 2) &&
            !Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            cv->speed < 3.0f) {
            target = target + 0.3f * frames;
            if (target > 3.0f)
                target = 3.0f;
        }
        if (target > 6.0f)
            target = 6.0f;
        if (camDist < 0.0f)
            camDist = 0.0f;
        if (cv->speed >= 6.0f)
            camDist = 0.0f;
        Craft_UpdateEngineEffects(target, cv->speed, 1.0f, 1, 0);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target, dt);
    }
    Craft_Fly(cv, dt);
    f32 zoom = (cv->speed - 1.6875f) / 4.3125f + 1.0f;
    Camera_UpdateCraft(vars->player, 0.375f, 0.375f, &Player_Craft(vars->player)->orient, zoom, dt);
    Naboo_AnimFlap(vars->flapNode[0], vars->flapInfo[0], g_CtrlAxes[cv->player][1] * 45.0f);
    Naboo_AnimFlap(vars->flapNode[1], vars->flapInfo[1], g_CtrlAxes[cv->player][1] * -45.0f);
}
RE_HOOK(0x00419012, Naboo_Control);

void __cdecl Naboo_Update(NabooVars* vars, f32 dt);

void __cdecl Naboo_Init(NabooVars* nv, s32 player, u16 status);

// 0x00419a46: player Naboo object (vars 0x24 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Naboo_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        sizeof(NabooVars), "koelsch", "nv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\naboo.c", 524, 533,
        ((void*)(RE_ADDR(0x005E9A68))), 0.15f, 0.25f, 8, FREE_ATTACHED_FIRST_WEAPONS_EARLY,
        ((void (__cdecl*)(void*, s32, u16))(Naboo_Init)), ((void (__cdecl*)(void*, f32))(Naboo_Control)), ((void (__cdecl*)(void*, f32))(Naboo_Update)), NULL,
    };
    return Craft_HandleMsg(obj, msg, data, &d);
}
RE_HOOK(0x00419A46, Naboo_Handler);

// 0x0041957f: one laser (weapon type 2) from locator "a_b" (sub gun & 1); cockpit offsets at
// 0x5e9a70; auto-aim 0.8 in the cockpit, 0.4 outside. *outPos if given.
void __cdecl Naboo_FireLasers(NabooVars* vars, u32 gun, f32* outPos)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    Craft_GunLocator(cv, "a_b", gun & 1, &shot);
#ifdef RE_SLAVE1
    if (Craft_InCockpit(vars->player) && !g_Slave1Selected)   // Slave I fires from its guns in every view
#else
    if (Craft_InCockpit(vars->player))
#endif
        Craft_LocalToWorld(&shot.pos, ((const u8*)(RE_ADDR(0x005E9A70))) + (gun & 1) * 0xc, cv);
    if (vars->aimId != -1)
        Laser_TurnToward(&shot, &vars->aimPos, Craft_InCockpit(vars->player) ? 0.8f : 0.4f);
    Weapon_Fire(SHOT_LASER_GREEN, cv->objId, &shot, ((const void*)(RE_ADDR(0x005E9A18))), 1, 15.0f, cv->damageScale);
    FF_PlayEffect(8, -1, -1, -1, 0);
    if (outPos != NULL)
        Craft_StoreShotPos(outPos, &shot);
}
RE_HOOK(0x0041957F, Naboo_FireLasers);

// 0x00419755: fire mode 0 alternates guns (refireDelay), mode 1 fires both (refireDelayMulti); each volley
// plays laser sound 0x71 at the shot. Action 0xf toggles the mode. The secondary alternates
// its two launchers. Auto-aim range is 8 in and out of the cockpit (the original tests the
// camera mode and picks 8.0 both ways).
void __cdecl Naboo_Update(NabooVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    if (Craft_IsPlayerControlled(cv)) {
        if (Craft_LaserTrigger(cv, vars->player, dt)) {
            if (cv->fireMode == 1) {
                cv->refireTimer += cv->refireDelayMulti;
                Naboo_FireLasers(vars, cv->gunIndex, NULL);
                Naboo_FireLasers(vars, cv->gunIndex + 1, NULL);
                sndAddEmitter(NULL, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.2f, 0, 0x71, 0x5a, 0x28);
            } else {
                HalVec3 shot;
                cv->refireTimer += cv->refireDelay;
                Naboo_FireLasers(vars, cv->gunIndex, &shot.x);
                cv->gunIndex ^= 1;
                sndAddEmitter(NULL, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 0x71, 0x5a, 0x28);
            }
        }
        u16 target;
        if (Secondary_Update(0, dt, &cv->body, cv->inst, Ctrl_IsActionDown(vars->player, ACT_SECONDARY), &target,
                               cv->objId)) {
            Secondary_Fire(0, cv->objId, &cv->body, cv->inst, cv->secondaryType, vars->secGun, target);
            vars->secGun ^= 1;
            FF_PlayEffect(9, -1, -1, -1, 0);
        }
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE)) {
            cv->fireMode ^= 1;
            cv->gunIndex = 0;
        }
    }
    vars->aimId = (s16)Craft_FindAimTargetW(&cv->body, &vars->aimPos, (u16)vars->aimId, 8.0f, 0.992f, 15.0f);
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x00419755, Naboo_Update);
static const CraftTuning kNabooTuning = {
    .speed = 3.0f,
    .accelStep = 0.1f,
    .decelStep = 0.1f,
    .turnScale = 1.6f,
    .bankTurnGain = 3.0f,
    .unk_104 = 15.0f,
    .hoverHeight = 10.0f,
    .rollGain = -40.0f,
    .pitchGain = -45.0f,
    .yawGain = 40.0f,
    .bankLimit = 60.0f,
    .pitchLimit = 180.0f,
    .pitchRecoverRate = 0.75f,
    .levelRate = 2.0f,
    .hitRollKick = 20.0f,
    .rollImpulseDecay = 10.0f,
    .unk_144 = 60.0f,
    .hitPitchKick = 10.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 40.0f,
    .deadzoneX = 0.1f,
    .deadzoneY = 0.1f,
    .refireTimer = 0.0f,
    .refireDelay = 0.08f,
    .refireDelayMulti = 0.32f,
    .unk_170 = 0.0f,
    .unk_174 = 0.08f,
};

// 0x00418d00: Naboo starfighter setup: tuning, shields 150, tail flap nodes, throttle 1.6875 .. 6.0.
void __cdecl Naboo_Init(NabooVars* nv, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&nv->player, player, status, CRAFT_NABOO, 150);
    Craft_ApplyTuning(cv, &kNabooTuning, true);
    Ctrl_SetActionHeldTime(nv->player, ACT_BOOST, 0);
    nv->secGun = 0;
    nv->aimId = -1;
    nv->flapNode[0] = Craft_FindNode(cv, "f_trns_l", &nv->flapInfo[0], "nv->flap_l_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\naboo.c", 156);
    nv->flapNode[1] = Craft_FindNode(cv, "f_trns_r", &nv->flapInfo[1], "nv->flap_r_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\naboo.c", 158);
    Craft_InitSpeed(1.6875f, 3.0f, 6.0f, 0.375f, 0.3f, 0.3f, cv);
}
RE_HOOK(0x00418D00, Naboo_Init);

#ifdef RE_SLAVE1
// The word that RE_IMAGE_PTR makes this pointer of (static data).
static u32 Slave1_ImageWord(const void* p)
{
#if UINTPTR_MAX > 0xffffffffu
    return (u32)((const u8*)p - (const u8*)re_image);
#else
    return (u32)(uintptr_t)p;
#endif
}

// A heavy ship: flies like the TIE Advanced (interceptor.c), a little slower in everything, not like the fighter.
static const ScaledThrottle kSlave1Throttle = {0.375f, 0.2f, 0.375f, 2.0f, 0.4f, 3.0f, 4.125f, 2.0f, false};

static void __cdecl Slave1_Init(NabooVars* vars, s32 player, u16 status)
{
    const ScaledThrottle* k = &kSlave1Throttle;
    Naboo_Init(vars, player, status);
    CraftVars* cv = Player_Craft(player);
    cv->speed = cv->targetSpeed = k->cruise;
    cv->accelStep = 0.12f;
    cv->decelStep = 0.075f;
    cv->turnScale = 1.4f;
    cv->bankTurnGain = 2.0f;
    cv->rollGain = -35.0f;
    Craft_InitSpeed(k->minSpeed, k->cruise, k->maxSpeed, k->camDist, k->step, k->holdGain, cv);
}

static void __cdecl Slave1_Control(NabooVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    f32 scale = 1.0f;
    Craft_ControlScaled(cv, vars->player, &scale, dt, &kSlave1Throttle);
    Slave1_FlyWings(cv->inst, cv->player, (cv->statusFlags & CRAFTST_PLAYER) != 0, dt);
}

// The player's craft 8 when Slave I was picked in the hangar.
s32 __cdecl Slave1_Handler(GameObj* obj, s16 msg, f32* data)
{
    static TrailDef trails[2] = {{0, 0, TRAILF_BOOST, {}, 0.5f, 0.75f}, {0, 1, TRAILF_BOOST, {}, 0.5f, 0.75f}};
    static TrailParams trailParams = {2, {}, 0};
    trails[0].node = trails[1].node = Slave1_ImageWord("glwa");
    trailParams.defs = Slave1_ImageWord(trails);
    static const CraftDesc d = {
        sizeof(NabooVars), SLAVE1_MODEL, "nv != NULL", "slave1.c", 1, 2, &trailParams, 0.16f, 0.09f, 10,
        FREE_ATTACHED_FIRST_WEAPONS_EARLY, (void (__cdecl*)(void*, s32, u16))Slave1_Init,
        (void (__cdecl*)(void*, f32))Slave1_Control, (void (__cdecl*)(void*, f32))Naboo_Update, NULL,
    };
    return Craft_HandleMsg(obj, msg, data, &d);
}
#endif

// ---- analog throttle setup (funcmap naboo.c, provisional: shared by all craft) -------------
#define g_ThrottleCruise    RE_GLOBAL(0x00646150, f32)
#define g_ThrottleBoostRange RE_GLOBAL(0x00646154, f32)   // max - cruise
#define g_ThrottleMin       RE_GLOBAL(0x00646158, f32)
#define g_ThrottleAccel     RE_GLOBAL(0x0064615C, f32)    // cv->accelStep
#define g_ThrottleDeadLow   RE_GLOBAL(0x00646160, f32)    // 0.2 stick dead zone (brake side) [I]
#define g_ThrottleDecel     RE_GLOBAL(0x00646164, f32)    // cv->decelStep
#define g_ThrottleBrakeStep RE_GLOBAL(0x00646168, f32)
#define g_ThrottleBoostStep RE_GLOBAL(0x0064616C, f32)
#define g_ThrottleDeadHigh  RE_GLOBAL(0x00646170, f32)    // 0.2 (boost side) [I]
#define g_ThrottleBrakeRange RE_GLOBAL(0x00646174, f32)   // cruise - min
#define g_ThrottleCamStep   RE_GLOBAL(0x00646178, f32)
#define g_ThrottleMax       RE_GLOBAL(0x0064617C, f32)
#define g_ThrottleCraftType RE_GLOBAL(0x005E9BC4, u16)
#define g_ThrottleBoostUnits RE_GLOBAL(0x00708154, s32)   // 5500 / (max - cruise)
#define g_Throttle708158    RE_GLOBAL(0x00708158, u32)

// 0x00419f00: store the craft's throttle range for Craft_ThrottleFromStick.
void __cdecl Craft_InitSpeed(f32 minSpeed, f32 cruise, f32 maxSpeed, f32 camStep, f32 brakeStep, f32 boostStep,
                             CraftVars* cv)
{
    g_Throttle708158 = 0xffff0001;
    g_ThrottleDeadLow = 0.2f;
    g_ThrottleDeadHigh = 0.2f;
    g_ThrottleBrakeRange = cruise - minSpeed;
    g_ThrottleBoostRange = maxSpeed - cruise;
    g_ThrottleBoostUnits = (s32)(5500.0 / ((double)maxSpeed - (double)cruise));
    g_ThrottleMin = minSpeed;
    g_ThrottleCruise = cruise;
    g_ThrottleMax = maxSpeed;
    g_ThrottleCamStep = camStep;
    g_ThrottleBrakeStep = brakeStep;
    g_ThrottleBoostStep = boostStep;
    g_ThrottleCraftType = cv->craftType;
    g_ThrottleAccel = cv->accelStep;
    g_ThrottleDecel = cv->decelStep;
}
RE_HOOK(0x00419F00, Craft_InitSpeed);

// ---- engine force feedback ----------------------------------------------------------------
#define g_EngineRumbleOn    RE_GLOBAL(0x0064618C, u8)    // force effect 0 playing
#define g_EngineLastSpeed   RE_GLOBAL(0x00646184, f32)
#define g_EngineSpeedSteady RE_GLOBAL(0x00646188, u8)    // level already set at the end stop
#define g_EngineSetLevel    RE_GLOBAL(0x005E9BC8, u8)
RE_FUNC(0x004DE601, u8, __cdecl, FF_SetEffectLevel, (u32 effect, s32 level));
RE_FUNC(0x0059E600, double, __cdecl, crt_ceil, (double x));

// 0x0041a183: force feedback for the engine, after each throttle step. Effect 0 is the
// engine rumble (option bit 2), its level 1500 + boostUnits * (speed / scale - cruise), at
// least 500 (9500 with `boosting`), updated while the speed changes by more than 0.1 per call
// and once at a speed end stop. Option bit 4: a kick when the throttle target changes and
// `kick` is set: effect 2 when the step up exceeds 0.9 * accelStep, effect 1 when the step
// down exceeds 0.9 * decelStep (the speeder leans it 45 degrees with actions 10 / 11).
// g_Throttle708158 keeps the last target (whole units; 0xffff0001 after Craft_InitSpeed).
void __cdecl Craft_UpdateEngineEffects(f32 target, f32 speed, f32 scale, u8 kick, u8 boosting)
{
    f32 diff = target - speed;
    if (g_FFDisabled)
        return;
    if (!g_EngineRumbleOn && (g_GameInfo.progressFlags2 & CHEAT_BIT(CHEAT_FF_ENGINE))) {
        FF_PlayEffect(0, -1, -1, -1, 0);
        g_EngineRumbleOn = 1;
    } else if (g_EngineRumbleOn && !(g_GameInfo.progressFlags2 & CHEAT_BIT(CHEAT_FF_ENGINE))) {
        FF_StopEffect(0);
        g_EngineRumbleOn = 0;
    }
    if (g_Throttle708158 != 0xffff0001 && !((double)(s32)g_Throttle708158 == (double)target || target != target) && kick &&
        (g_GameInfo.progressFlags2 & CHEAT_BIT(CHEAT_FF_THROTTLE))) {
        if (!((double)g_ThrottleAccel * 0.9 > (double)diff)) {
            FF_PlayEffect(2, -1, 0, -1, 2);
        } else if (!(-(double)g_ThrottleDecel * 0.9 < (double)diff) ||
                   (g_ThrottleCraftType == CRAFT_YWING && !(-g_ThrottleAccel < diff))) {
            s32 dir = 180;
            if (g_ThrottleCraftType == CRAFT_SPEEDER && Ctrl_IsActionDown(0, ACT_AIRBRAKE_L))
                dir -= 45;
            if (g_ThrottleCraftType == CRAFT_SPEEDER && Ctrl_IsActionDown(0, ACT_AIRBRAKE_R))
                dir += 45;
            FF_PlayEffect(1, -1, dir, -1, 2);
        }
    } else if ((g_Throttle708158 == 0xffff0001 || !g_EngineRumbleOn) && (g_GameInfo.progressFlags2 & CHEAT_BIT(CHEAT_FF_ENGINE))) {
        FF_PlayEffect(0, -1, -1, -1, 0);
        g_EngineRumbleOn = 1;
    }
    if (g_GameInfo.progressFlags2 & CHEAT_BIT(CHEAT_FF_ENGINE)) {
        g_EngineSetLevel = __builtin_fabs((double)(g_EngineLastSpeed - speed)) > (double)0.1f;
        if (g_EngineSetLevel) {
            g_EngineSpeedSteady = 0;
        } else if (!g_EngineSpeedSteady) {
            f32 x = speed / scale;
            g_EngineSetLevel = (!(x < g_ThrottleMax) || x == g_ThrottleMin || x != x) ? 1 : 0;
            g_EngineSpeedSteady = g_EngineSetLevel;
        }
        if (g_EngineSetLevel) {
            f32 c = (f32)crt_ceil((double)((f32)g_ThrottleBoostUnits * (speed / scale - g_ThrottleCruise)));
            s32 level = (s32)(1500.0f + c);
            if (boosting)
                level = 9500;
            else if ((f32)level < 500.0f)
                level = 500;
            FF_SetEffectLevel(0, level);
            g_EngineLastSpeed = speed;
        }
    }
    g_Throttle708158 = (u32)(s32)target;
}
RE_HOOK(0x0041A183, Craft_UpdateEngineEffects);

#define g_StickThrottle     RE_GLOBAL(0x00706928, f32)   // g_CtrlAxes[0][2]

// 0x0041a148: the stick throttle beyond its dead zones: 1 boost, -1 brake, 0.
s32 __cdecl Craft_GetBoostState(void)
{
    if (g_StickThrottle > g_ThrottleDeadHigh)
        return 1;
    if (-g_ThrottleDeadLow > g_StickThrottle)
        return -1;
    return 0;
}
RE_HOOK(0x0041A148, Craft_GetBoostState);

#define g_ThrottleHoldTimer RE_GLOBAL(0x00646180, f32)   // > 0: slow down only by brakeStep / 2

// 0x00419fb3: move *speed toward the speed the stick throttle asks for: cruise in the dead zone,
// down to min at -0.95, up to max at 0.9. Speeding up goes by boostStep per call; slowing down
// snaps to the target, except for 2 s after a nonzero holdReset (X-wing foils opening, V-wing
// burner): then it goes by brakeStep / 2 and stops short when the gap is smaller than that.
// *camDist follows the stick by camStep (twice on craft type 4 while boosting).
void __cdecl Craft_ThrottleFromStick(f32* speed, f32* camDist, u8 holdReset, f32 dt)
{
    f32 target;
    if (Craft_GetBoostState() < 0) {
        f32 f = (g_StickThrottle + g_ThrottleDeadLow) / (-0.95f + g_ThrottleDeadLow);
        target = g_ThrottleCruise - f * g_ThrottleBrakeRange;
    } else if (Craft_GetBoostState() > 0) {
        f32 f = (g_StickThrottle - g_ThrottleDeadHigh) / (0.9f - g_ThrottleDeadHigh);
        target = f * g_ThrottleBoostRange + g_ThrottleCruise;
    } else {
        target = g_ThrottleCruise;
    }
    if (holdReset)
        g_ThrottleHoldTimer = 2.0f;
    else if (g_ThrottleHoldTimer > 0.0f)
        g_ThrottleHoldTimer -= dt;

    const f32 boostStep = g_ThrottleBoostStep * Frame_Steps(dt);
    const f32 brakeStep = g_ThrottleBrakeStep * Frame_Steps(dt);
    if (target > *speed || !(g_ThrottleHoldTimer > 0.0f)) {
        if (target - *speed > boostStep)
            *speed += boostStep;
        else
            *speed = target;
    } else if (g_ThrottleHoldTimer > 0.0f && !(brakeStep / 2.0f > *speed - target)) {
        *speed = *speed - brakeStep / 2.0f;
    }
    *camDist = g_StickThrottle * g_ThrottleCamStep + *camDist;
    if (g_ThrottleCraftType == CRAFT_SPEEDER && Craft_GetBoostState() > 0)
        *camDist = g_StickThrottle * g_ThrottleCamStep + *camDist;
}
RE_HOOK(0x00419FB3, Craft_ThrottleFromStick);
