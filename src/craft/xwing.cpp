// X-wing handler (funcmap xwing.c, 0x0042445a..0x00425a7f).
#include "simulation/craft_fire.h"
#include "simulation/craft_tuning.h"
#include "simulation/sim.h"

// Per-craft vars of the X-wing callbacks.
struct XwingVars {
    s32 player;            // +0x00
    f32 foilT;             // +0x04 S-foil travel: 0 = open (attack), 1 = closed (cruise)
    s32 foilsClosed;       // +0x08 set when the travel reaches 1, cleared when it reaches 0
    void* foilNode[2];     // +0x0c wing nodes, rotated by -/+ (1 - foilT) * 10 degrees of roll
    f32 speedScale;        // +0x14 1.0 open .. 1.5 closed; scales the throttle limits and the zoom
    u8 blockedSaid;        // +0x18 "S-foils closed" warning given for this trigger press
    u8 secGun;             // +0x19 secondary launcher, toggled per shot
    s16 aimId;             // +0x1a auto-aim target object, -1 none
    HalVec3 aimPos;        // +0x1c
};

// 0x006461c8: 1.0 after the S-foils opened, until the next analog throttle update (passed to
// Craft_ThrottleFromStick as holdReset, through __ftol).
#define g_XwingFoilsOpened RE_GLOBAL(0x006461C8, f32)

// 0x004247e1: throttle (scaled by the S-foil state), S-foil toggle on ACT_SPECIAL, Craft_Fly,
// chase camera. Brake and hard bank (ACT_VIEW) both take 0.1875 off the target per frame; the
// boost hold time adds to it. Limits: 2.25 .. 3.75 x speedScale; with the S-foils moving the
// target is pinned at the maximum. Cruise creep goes up to 2.625 x speedScale.
void __cdecl Xwing_Control(XwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);

    if (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) {
        f32 target = cv->targetSpeed;
        f32 camDist = 0.28125f;
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            vars->foilsClosed == 0) {
            Craft_ThrottleFromStick(&target, &camDist, (s32)g_XwingFoilsOpened, dt);
            g_XwingFoilsOpened = 0.0f;
        }
        if (Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target - 0.1875f;
            camDist = camDist - 0.375f;
        }
        if (!Ctrl_IsActionDown(vars->player, ACT_VIEW) || (g_PlayerCtrlFlags[vars->player] & CTRLF_ALT_MODE)) {
            cv->bankLimit = 60.0f;
        } else {
            // hard bank: steeper bank, slows down like the brake
            cv->bankLimit = 85.0f;
            target = target - 0.1875f;
            camDist = camDist - 0.375f;
        }
        if (target < 2.25f * vars->speedScale)
            target = 2.25f * vars->speedScale;
        target = Ctrl_GetActionHeldTime(vars->player, ACT_BOOST) / 1.0f * 0.1875f + target;
        // The original reads the boost hold time a second time into a clamped local it never uses.
        Ctrl_GetActionHeldTime(vars->player, ACT_BOOST);

        if (((Craft_GetBoostState() > 0 && !Ctrl_IsActionDown(vars->player, ACT_BRAKE)) ||
             Ctrl_IsActionDown(vars->player, ACT_BOOST)) &&
            Craft_IsBoosting((u8)vars->player)) {
            if (Craft_GetSFoil(0) == 0)
                Craft_SetSFoil(0, 1, 0.0f);
        } else if (Craft_GetSFoil(0) == 1 && Craft_GetSFoilTime(0) == 0.0f) {
            Craft_SetSFoil(0, 1, 0.5f);
        }
        if (!Ctrl_IsAxisActive(0, 2) && !Ctrl_IsAxisActive(1, 2) &&
            !Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            cv->speed < 2.625f) {
            target = target + 0.1875f;
            if (target > 2.625f * vars->speedScale)
                target = 2.625f * vars->speedScale;
        }
        if (vars->foilT != 0.0f)
            target = 3.75f * vars->speedScale;
        if (target > 3.75f * vars->speedScale)
            target = 3.75f * vars->speedScale;
        if (camDist < 0.0f)
            camDist = 0.0f;
        if (cv->speed >= 3.75f * vars->speedScale)
            camDist = 0.0f;
        Craft_UpdateEngineEffects(target, cv->speed, vars->speedScale, vars->foilsClosed == 0,
                                  vars->foilT > 0.0f);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target);

        // S-foils: ACT_SPECIAL starts the travel from either end; it runs over 1 s.
        if (vars->foilsClosed == 0) {
            if (vars->foilT == 0.0f) {
                if (Ctrl_IsActionDown(vars->player, ACT_SPECIAL)) {
                    Craft_PlayFoilSound(cv, vars->player, 0x4d, 0x20);
                    vars->foilT = vars->foilT + dt;
                    sndAddEmitter(nullptr, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.4f, 0, 0x25, 0x7a, 0);
                    FF_PlayEffect(3, -1, -1, -1, 2);
                    Craft_SetSFoil(0, 2, 1.5f);
                }
            } else {
                vars->foilT = vars->foilT + dt;
                if (vars->foilT > 1.0f) {
                    vars->foilT = 1.0f;
                    vars->foilsClosed = 1;
                    cv->turnScale = 1.2800001f;
                }
            }
        } else if (vars->foilT == 1.0f) {
            // brake also opens the S-foils
            if (Ctrl_IsActionDown(vars->player, ACT_SPECIAL) || Ctrl_IsActionDown(vars->player, ACT_BRAKE)) {
                Craft_PlayFoilSound(cv, vars->player, 0x37, 0x1f);
                vars->foilT = vars->foilT - dt;
                FF_PlayEffect(4, -1, -1, -1, 2);
            }
        } else {
            vars->foilT = vars->foilT - dt;
            if (vars->foilT < 0.0f) {
                vars->foilT = 0.0f;
                vars->foilsClosed = 0;
                cv->turnScale = 1.6f;
                g_XwingFoilsOpened = 1.0f;
            }
        }
        vars->speedScale = vars->foilT * 0.5f + 1.0f;
        f32 angle = (1.0f - vars->foilT) * 10.0f;
        Mtx_SetEulerRot(Node_Matrix(vars->foilNode[0]), 0.0f, 0.0f, -angle);
        Mtx_SetEulerRot(Node_Matrix(vars->foilNode[1]), 0.0f, 0.0f, angle);
    }
    Craft_Fly(cv, dt);
    // The original computes a speed-based zoom here and overwrites it with speedScale.
    Camera_UpdateCraft(vars->player, 0.28125f, 0.28125f, &Player_Craft(vars->player)->orient,
                       vars->speedScale, dt);
}
RE_HOOK(0x004247E1, Xwing_Control);

// Per-player copies of the S-foil state read by Craft_IsBoosting.
#define g_XwingFoilsClosed RE_ARRAY(0x006461A8, s32)
#define g_XwingFoilT       RE_ARRAY(0x006461B8, f32)

void __cdecl Xwing_FireLasers(XwingVars* vars, u32 gun, f32* outPos);

// 0x00425170: lasers only with the S-foils open (closed: one "S-foils" speech warning per trigger
// press once they are 95% closed). Modes: 0 one gun at a time (sound 2 at the shot), 1 pairs
// (unk_168, sound 3), 2 all four (unk_168 * 1.5, sound 4); action 0xf cycles them. The
// secondary alternates two launchers. Auto-aim reaches 16 in the cockpit, 9 outside.
void __cdecl Xwing_Update(XwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    if (Craft_IsPlayerControlled(cv)) {
        g_XwingFoilsClosed[vars->player] = vars->foilsClosed;
        g_XwingFoilT[vars->player] = vars->foilT;
        if (cv->refireTimer > 0.0f) {
            cv->refireTimer -= dt;
        } else if (Ctrl_IsActionDown(vars->player, ACT_FIRE)) {
            if (vars->foilsClosed == 1) {
                if (!vars->blockedSaid) {
                    vars->blockedSaid = 1;
                    if (vars->foilT > 0.95f)
                        Craft_SayOnce((g_GameLevel != 0xf ? (s32)0xFFFFFEA8 : 0) + 0x28c, 9);
                }
            } else if (cv->fireMode == 1) {
                cv->refireTimer += cv->unk_168;
                Xwing_FireLasers(vars, cv->gunIndex, nullptr);
                Xwing_FireLasers(vars, cv->gunIndex + 1, nullptr);
                cv->gunIndex ^= 2;
                sndAddEmitter(nullptr, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.2f, 0, 3, 0x5a, 0x28);
            } else if (cv->fireMode == 2) {
                cv->refireTimer = (f32)(cv->refireTimer + cv->unk_168 * 1.5);
                Xwing_FireLasers(vars, 0, nullptr);
                Xwing_FireLasers(vars, 1, nullptr);
                Xwing_FireLasers(vars, 2, nullptr);
                Xwing_FireLasers(vars, 3, nullptr);
                sndAddEmitter(nullptr, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.2f, 0, 4, 0x5a, 0x28);
            } else {
                HalVec3 shot;
                cv->refireTimer += cv->refireDelay;
                Xwing_FireLasers(vars, cv->gunIndex, &shot.x);
                cv->gunIndex = (cv->gunIndex + 1) & 3;
                sndAddEmitter(nullptr, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
            }
        } else {
            vars->blockedSaid = 0;
        }
        u16 target;
        if (Craft_UpdateEngine(0, dt, &cv->body, cv->inst, Ctrl_IsActionDown(vars->player, ACT_SECONDARY), &target,
                               cv->objId)) {
            Secondary_Fire(0, cv->objId, &cv->body, cv->inst, cv->weapon, vars->secGun, target);
            vars->secGun ^= 1;
            FF_PlayEffect(9, -1, -1, -1, 0);
        }
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE)) {
            if (++cv->fireMode >= 3)
                cv->fireMode = 0;
            cv->gunIndex = 0;
        }
    }
    f32 range = Craft_InCockpit(vars->player) ? 16.0f : 9.0f;
    vars->aimId = (s16)Craft_FindAimTargetW(&cv->body, &vars->aimPos, (u16)vars->aimId, range, 0.992f, 12.5f);
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x00425170, Xwing_Update);

void __cdecl Xwing_Init(XwingVars* vars, s32 player, u16 status);

// 0x004255c7: player Xwing object (vars 0x28 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Xwing_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0x28, "xwing", "xv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c", 668, 677,
        reinterpret_cast<void*>(0x005EA5C8), 0.25f, 0.25f, 2, FREE_CIFR_FIRST_WEAPONS_EARLY,
        reinterpret_cast<void (__cdecl*)(void*, s32, u16)>(Xwing_Init), reinterpret_cast<void (__cdecl*)(void*, f32)>(Xwing_Control), reinterpret_cast<void (__cdecl*)(void*, f32)>(Xwing_Update), nullptr,
    };
    return Craft_HandleMsg(obj, msg, data, d);
}
RE_HOOK(0x004255C7, Xwing_Handler);

// 0x00424f84: one laser from gun 0..3 (locator "a" for guns 0/1, "b" for 2/3, sub = gun & 1).
// Cockpit view: the cockpit gun offsets (table 0x5ea5d0). With an aim target the shot turns
// toward it by 0.8 (cockpit) or 0.4 of the angle. The start position goes to *outPos if given.
void __cdecl Xwing_FireLasers(XwingVars* vars, u32 gun, f32* outPos)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    Craft_GunLocator(cv, (gun & 2) == 0 ? "a" : "b", gun & 1, &shot);
    if (Craft_InCockpit(vars->player))
        Craft_LocalToWorld(&shot.pos, reinterpret_cast<const u8*>(0x005EA5D0) + gun * 0xc, cv);
    if (vars->aimId != -1)
        Laser_TurnToward(&shot, &vars->aimPos, Craft_InCockpit(vars->player) ? 0.8f : 0.4f);
    Weapon_Fire(0, cv->objId, &shot, reinterpret_cast<const void*>(0x005EA538), 1, 12.5f);
    FF_PlayEffect(8, -1, -1, -1, 0);
    if (outPos != nullptr)
        Craft_StoreShotPos(outPos, &shot);
}
RE_HOOK(0x00424F84, Xwing_FireLasers);
static const CraftTuning kXwingTuning = {
    .speed = 2.625f,
    .accelStep = 0.0625f,
    .decelStep = 0.0625f,
    .turnScale = 1.6f,
    .bankTurnGain = 1.75f,
    .unk_104 = 15.0f,
    .hoverHeight = 10.0f,
    .rollGain = -30.0f,
    .pitchGain = -30.0f,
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
    .refireDelay = 0.1f,
    .unk_168 = 0.5f,
    .unk_170 = 0.0f,
    .unk_174 = 0.1f,
};


// 0x0042445a: X-wing setup: tuning, shields 150, S-foils open, wing nodes at +-10 degrees,
// throttle 2.25 .. 3.75 (cruise 2.625).
void __cdecl Xwing_Init(XwingVars* vars, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&vars->player, player, status, 0, 150);
    Craft_ApplyTuning(cv, kXwingTuning);
    Ctrl_SetActionHeldTime(vars->player, ACT_BOOST, 0);
    vars->foilT = 0.0f;
    vars->foilsClosed = 0;
    g_XwingFoilsClosed[vars->player] = vars->foilsClosed;
    g_XwingFoilT[vars->player] = vars->foilT;
    vars->speedScale = 1.0f;
    vars->foilNode[0] = Craft_FindNode(cv, "wngrot_a", nullptr, "xv->wing_a != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c", 175);
    vars->foilNode[1] = Craft_FindNode(cv, "wngrot_b", nullptr, "xv->wing_b != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c", 177);
    Mtx_SetEulerRot(Node_Matrix(vars->foilNode[0]), 0.0f, 0.0f, -10.0f);
    Mtx_SetEulerRot(Node_Matrix(vars->foilNode[1]), 0.0f, 0.0f, 10.0f);
    vars->secGun = 0;
    vars->aimId = -1;
    vars->blockedSaid = 0;
    Craft_InitSpeed(2.25f, 2.625f, 3.75f, 0.375f, 0.1875f, 0.1875f, cv);
}
RE_HOOK(0x0042445A, Xwing_Init);
