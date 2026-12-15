// A-wing handler (funcmap awing.c, 0x0040bbc0..0x0040d61e).
// Only Awing_Control is decompiled so far; Init/Update/Fire/Handler and the animation helpers
// still run in the original.
#include "simulation/craft.h"
#include "simulation/craft_fire.h"
#include "simulation/craft_tuning.h"
#include "simulation/sim.h"

// Per-craft vars handed to the A-wing callbacks (original names from the asserts: flap_l_tn ...).
// Node pairs are (anim info, model node).
struct AwingVars {
    s32 player;            // +0x00
    void* flapInfo[2];     // +0x04 inner flaps, left/right
    void* flapNode[2];     // +0x0c
    void* engInfo[2];      // +0x14 engine pods "rot_b"/"rot_a" (eng_l_tn, eng_r_tn)
    void* engNode[2];      // +0x1c
    void* gunInfo[2];      // +0x24 gun nodes "l_gn_trn"/"r_gn_trn"
    void* gunNode[2];      // +0x2c
    s16 aimId;             // +0x34 -1 at init [I]
    u8 unk_36[2];
    f32 gunPitch;          // +0x38 gun pod pitch, degrees; follows gunPitchTarget at 21 deg/s
    f32 gunPitchTarget;    // +0x3c pitch toward the auto-aim target (0 without one)
    f32 gunYaw[2];         // +0x40 cockpit view: left gun turns by -yaw*0.8 when in -18..0,
                           //       right gun when in 0..18 [I]
    u8 secGun;             // +0x48 secondary launcher, toggled per shot
    u8 unk_49[3];
};

RE_FUNC(0x0040C476, void, __cdecl, Awing_AnimFlap, (void* node, void* info, f32 angle));

// 0x0040bfd1: throttle, Craft_Fly, chase camera and flap animation.
// Throttle: brake/boost step the target by 0.09375 per frame; the target stays in 2.25..5.625;
// with neither held and no analog throttle the craft creeps back up to cruise speed 3.0.
// Speed follows the target by at most accelStep / decelStep per frame.
void __cdecl Awing_Control(AwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    f32 camDist = 0.28125f;
    f32 target;

    if (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) {
        target = cv->targetSpeed;
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST))
            Craft_ThrottleFromStick(&target, &camDist, 0, dt);
        if (Ctrl_IsActionDown(vars->player, ACT_BRAKE)) {
            target = target - 0.09375f;
            camDist = camDist - 0.375f;
        }
        if (target < 2.25f)
            target = 2.25f;
        if (Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target + 0.09375f;
            camDist = camDist + 0.375f;
        }
        // S-foils (the A-wing's open/closed engine state) follow boosting
        if ((Craft_GetBoostState() > 0 && !Ctrl_IsActionDown(vars->player, ACT_BRAKE)) ||
            Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            if (Craft_GetSFoil(0) == 0)
                Craft_SetSFoil(0, 1, 0.0f);
        } else if (Craft_GetSFoil(0) == 1 && Craft_GetSFoilTime(0) == 0.0f) {
            Craft_SetSFoil(0, 1, 0.5f);
        }
        if (!Ctrl_IsAxisActive(0, 2) && !Ctrl_IsAxisActive(1, 2) &&
            !Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            cv->speed < 3.0f) {
            target = target + 0.09375f;
            if (target > 3.0f)
                target = 3.0f;
        }
        if (target > 5.625f)
            target = 5.625f;
        Craft_UpdateEngineEffects(target, cv->speed, 1.0f, 1, 0);
        cv->targetSpeed = target;
        f32 step = cv->accelStep;
        if (target - cv->speed > step)
            cv->speed = cv->speed + step;
        else
            cv->speed = target;
        step = cv->decelStep;
        if (-step > target - cv->speed)
            cv->speed = cv->speed - step;
        else
            cv->speed = target;
    }
    Craft_Fly(cv, dt);
    f32 zoom = (cv->speed - 2.25f) / 3.375f + 1.5f;
    camDist = 0.28125f;
    Camera_UpdateCraft(vars->player, camDist, 0.28125f, &Player_Craft(vars->player)->orient, zoom, dt);

    if (!Ctrl_IsActionDown(vars->player, ACT_LOOK) &&
        (!Ctrl_IsActionDown(vars->player, ACT_VIEW) ||
         (!(g_PlayerCtrlFlags[vars->player] & CTRLF_ALT_MODE) && !g_PlayerDying))) {
        f32* axes = g_CtrlAxes[cv->player];
        Awing_AnimFlap(vars->flapNode[0], vars->flapInfo[0], axes[1] * -20.25f * 0.5f);
        Awing_AnimFlap(vars->engNode[0], vars->engInfo[0], g_CtrlAxes[cv->player][1] * -31.5f * 0.5f);
        Awing_AnimFlap(vars->flapNode[1], vars->flapInfo[1], g_CtrlAxes[cv->player][1] * -20.25f * 0.5f);
        Awing_AnimFlap(vars->engNode[1], vars->engInfo[1], g_CtrlAxes[cv->player][1] * -31.5f * 0.5f);
    }
}
RE_HOOK(0x0040BFD1, Awing_Control);

void __cdecl Awing_Update(AwingVars* vars, f32 dt);

void __cdecl Awing_Init(AwingVars* vars, s32 player, u16 status);

// 0x0040d1a7: player Awing object (vars 0x4c bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Awing_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0x4c, "awing", "av != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 740, 749,
        reinterpret_cast<void*>(0x005E89F8), 0.125f, 0.125f, 0, FREE_ATTACHED_FIRST,
        reinterpret_cast<void (__cdecl*)(void*, s32, u16)>(Awing_Init), reinterpret_cast<void (__cdecl*)(void*, f32)>(Awing_Control), reinterpret_cast<void (__cdecl*)(void*, f32)>(Awing_Update), nullptr,
    };
    return Craft_HandleMsg(obj, msg, data, d);
}
RE_HOOK(0x0040D1A7, Awing_Handler);

// 0x0040c924: one laser from gun `gun & 1` (locator "a" left / "b" right). In the cockpit view
// the shot starts at the cockpit gun offset (table 0x5e8a10) and may be turned around its up
// axis by gunYaw. The start position goes to *outPos.
void __cdecl Awing_FireLasers(AwingVars* vars, u32 gun, f32* outPos)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    if ((gun & 1) == 0)
        Craft_GunLocator(cv, "a", 0, &shot);
    else
        Craft_GunLocator(cv, "b", 0, &shot);
    if (Craft_InCockpit(vars->player)) {
        Craft_LocalToWorld(&shot.pos, reinterpret_cast<const u8*>(0x005E8A10) + (gun & 1) * 0xc, cv);
        f32 yaw = vars->gunYaw[gun & 1];
        bool turn = (gun & 1) == 0 ? (yaw < 0.0f && yaw > -18.0f) : (yaw > 0.0f && yaw < 18.0f);
        if (turn) {
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &shot.up, -yaw * 0.8f);
            HalVec3 v = shot.fwd;
            hal_QuatRotateVector(&q, &v, &shot.fwd);
        }
    }
    Weapon_Fire(0, cv->objId, &shot, reinterpret_cast<const void*>(0x005E8988), 1, 15.0f, cv->damageScale);
    FF_PlayEffect(8, -1, -1, -1, 0);
    Craft_StoreShotPos(outPos, &shot);
}
RE_HOOK(0x0040C924, Awing_FireLasers);
static const CraftTuning kAwingTuning = {
    .speed = 3.0f,
    .accelStep = 0.046875f,
    .decelStep = 0.03125f,
    .turnScale = 1.6f,
    .bankTurnGain = 1.8f,
    .unk_104 = 15.0f,
    .hoverHeight = 10.0f,
    .rollGain = -40.0f,
    .pitchGain = -38.23f,
    .yawGain = 40.0f,
    .bankLimit = 65.0f,
    .pitchLimit = 180.0f,
    .pitchRecoverRate = 0.75f,
    .levelRate = 2.0f,
    .hitRollKick = 20.0f,
    .rollImpulseDecay = 10.0f,
    .unk_144 = 60.0f,
    .hitPitchKick = 10.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 50.0f,
    .deadzoneX = 0.1f,
    .deadzoneY = 0.1f,
    .refireTimer = 0.0f,
    .refireDelay = 0.1f,
    .unk_168 = 0.4f,
    .unk_170 = 0.0f,
    .unk_174 = 0.1f,
};

// 0x0040bbc0: A-wing setup (MSG_CREATE and MSG_RESET): tuning, shields 75, flap/engine/gun
// nodes, throttle 2.25 .. 5.625 (cruise 3.0).
void __cdecl Awing_Init(AwingVars* vars, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&vars->player, player, status, 2, 75);
    Craft_ApplyTuning(cv, kAwingTuning);
    vars->secGun = 0;
    vars->flapNode[0] = Craft_FindNode(cv, "f_trns_l", &vars->flapInfo[0], "av->flap_l_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 141);
    vars->flapNode[1] = Craft_FindNode(cv, "f_trns_r", &vars->flapInfo[1], "av->flap_r_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 143);
    vars->engNode[0] = Craft_FindNode(cv, "rot_b", &vars->engInfo[0], "av->eng_l_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 146);
    vars->engNode[1] = Craft_FindNode(cv, "rot_a", &vars->engInfo[1], "av->eng_r_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 148);
    vars->gunNode[0] = Craft_FindNode(cv, "l_gn_trn", &vars->gunInfo[0], "av->gun_l_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 151);
    vars->gunNode[1] = Craft_FindNode(cv, "r_gn_trn", &vars->gunInfo[1], "av->gun_r_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 153);
    vars->aimId = -1;
    vars->gunPitch = 0.0f;
    vars->gunPitchTarget = 0.0f;
    Craft_InitSpeed(2.25f, 3.0f, 5.625f, 0.375f, 0.09375f, 0.09375f, cv);
}
RE_HOOK(0x0040BBC0, Awing_Init);

RE_FUNC(0x0040D047, void, __cdecl, Awing_AnimGun, (void* node, void* info, f32 pitch));

static const HalVec3 kAwingRight = {1.0f, 0.0f, 0.0f};   // 0x5e8a38
static const HalVec3 kAwingUp = {0.0f, -1.0f, 0.0f};     // 0x5e8a28

// Yaw of a gun at x offset `gunX` toward the target (craft space, y flattened), in degrees.
static f32 Awing_GunYaw(const HalVec3& local, f32 gunX)
{
    HalVec3 v = {local.x + gunX, 0.0f, local.z};
    hal_VecNormalize(&v);
    return Math_Asin(hal_VecDot(&v, const_cast<HalVec3*>(&kAwingRight))) * 57.295776f;
}

// 0x0040caf1: lasers (mode 0 alternates the guns, mode 1 fires both; sound 2 at each shot),
// secondary with two launchers (action 0xf toggles the laser mode), then the gun pods track the
// auto-aim target: yaw per gun into gunYaw[] (used by Awing_FireLasers), pitch smoothed.
void __cdecl Awing_Update(AwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    if (Craft_IsPlayerControlled(cv)) {
        if (Craft_LaserTrigger(cv, vars->player, dt)) {
            HalVec3 shot;
            if (cv->fireMode == 1) {
                cv->refireTimer += cv->unk_168;
                Awing_FireLasers(vars, cv->gunIndex, &shot.x);
                sndAddEmitter(nullptr, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
                Awing_FireLasers(vars, cv->gunIndex + 1, &shot.x);
                sndAddEmitter(nullptr, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
                cv->gunIndex ^= 2;
            } else {
                cv->refireTimer += cv->refireDelay;
                Awing_FireLasers(vars, cv->gunIndex, &shot.x);
                cv->gunIndex = (cv->gunIndex + 1) & 1;
                sndAddEmitter(nullptr, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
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

    HalVec3 aimPos;
    u16 aim = Craft_FindAimTargetW(&cv->body, &aimPos, (u16)vars->aimId, 10.0f, 0.9659258f, 15.0f);
    bool aimed = false;
    if (aim != 0xffff) {
        vars->aimId = (s16)aim;
        HalMatrix m;
        Frame_ToMatrix(&m, reinterpret_cast<ObjFrame*>(&cv->body), 1.0f);
        if (Craft_InCockpit(vars->player)) {
            m.t.x += cv->body.frame.fwd.x * -0.75f;
            m.t.y += cv->body.frame.fwd.y * -0.75f;
            m.t.z += cv->body.frame.fwd.z * -0.75f;
        }
        HalMatrix inv;
        hal_MtxInverse(&inv, &m);
        HalVec3 local;
        hal_MtxTransformPoint(&inv, &aimPos, &local);
        if (hal_VecLength(&local) > 0.0f) {
            vars->gunYaw[0] = Awing_GunYaw(local, -0.4f);
            vars->gunYaw[1] = Awing_GunYaw(local, 0.4f);
            local.x = 0.0f;
            hal_VecNormalize(&local);
            vars->gunPitchTarget = Math_Asin(hal_VecDot(&local, const_cast<HalVec3*>(&kAwingUp))) * 57.295776f;
            aimed = true;
        }
    }
    if (!aimed) {
        vars->gunYaw[1] = 0.0f;
        vars->gunYaw[0] = 0.0f;
        vars->gunPitchTarget = 0.0f;
    }

    if (vars->gunPitch < vars->gunPitchTarget) {
        vars->gunPitch += 21.0f * dt;
        if (vars->gunPitch > vars->gunPitchTarget)
            vars->gunPitch = vars->gunPitchTarget;
    } else {
        vars->gunPitch -= 21.0f * dt;
        if (vars->gunPitch < vars->gunPitchTarget)
            vars->gunPitch = vars->gunPitchTarget;
    }
    Awing_AnimGun(vars->gunNode[0], vars->gunInfo[0], vars->gunPitch);
    Awing_AnimGun(vars->gunNode[1], vars->gunInfo[1], vars->gunPitch);
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x0040CAF1, Awing_Update);
