// Snowspeeder handler (funcmap speeder.c, 0x0041a4b0..).
#include "simulation/craft_ctrl.h"
#include "simulation/sim.h"

struct SpeederVars {
    s32 player;            // +0x00
    f32 brakeT[2];         // +0x04 left/right air brake travel, 0 .. 0.5 s
    void* flapNode[4];     // +0x0c air brakes left/right, then the two tail flaps
    void* flapInfo[4];     // +0x1c
    u8 unk_2c;
    u8 slow;               // +0x2d [I] half-speed mode (towing?): every speed limit is halved
};

enum {
    ACT_AIRBRAKE_L = 10,   // [I] left air brake: hard turn
    ACT_AIRBRAKE_R = 11,
};

// GameInfo word at 0x704248 (cheatFlags[3]); bit 0x20000000 doubles the air-brake yaw gain
// while the boost state is up. [I]
#define g_GameInfoFlags3 RE_GLOBAL(0x00704248, u32)

RE_FUNC(0x0041B57B, void, __cdecl, Speeder_AnimFlap, (void* mtx, void* info, f32 angle));

// Every flap node hands its local matrix (+0x1c) to Speeder_AnimFlap.
static inline void Speeder_Flap(SpeederVars* vars, int i, f32 angle)
{
    Speeder_AnimFlap(Node_Matrix(vars->flapNode[i]), vars->flapInfo[i], angle);
}

// Open one air brake further (clamped to 0.5 s of travel) / close it.
static inline void Speeder_BrakeOpen(SpeederVars* vars, int side, f32 dt)
{
    vars->brakeT[side] = vars->brakeT[side] + dt;
    if (vars->brakeT[side] > 0.5f)
        vars->brakeT[side] = 0.5f;
}
static inline void Speeder_BrakeClose(SpeederVars* vars, int side, f32 dt)
{
    vars->brakeT[side] = vars->brakeT[side] - dt;
    if (vars->brakeT[side] < 0.0f)
        vars->brakeT[side] = 0.0f;
}

// 0x0041a9c4: speeder throttle and air brakes. Speeds: min 1.875, cruise 2.625, max 3.5625
// (all halved in slow mode). Holding one air brake drops the target to a third of the way from
// min to cruise and, when the craft banks the matching way, turns with yaw gain 60 (120 with the
// GameInfo bit). The brake key opens both. The tail flaps follow the turn axis as 1 - cos.
void __cdecl Speeder_Control(SpeederVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    s32 yawMul = 1;
    f32 camDist = 0.046875f;

    if (!(Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER)) {
        for (int i = 0; i < 4; i++)
            Speeder_Flap(vars, i, 0.0f);
    } else {
        const f32 minSpeed = vars->slow ? 0.9375f : 1.875f;
        const f32 cruise = vars->slow ? 1.3125f : 2.625f;
        const f32 maxSpeed = vars->slow ? 1.78125f : 3.5625f;
        f32 target = cv->targetSpeed;
        // right wing raised: the right axis of the craft points up (world y points down)
        HalMatrix* m = &Player_Craft(cv->player)->orient;
        HalVec3 right = {m->m[0], m->m[3], m->m[6]};
        HalVec3 up = {0.0f, -1.0f, 0.0f};
        bool rightWingUp = hal_VecDot(&right, &up) > 0.0f;
        cv->yawGain = 35.0f;

        if (Craft_GetBoostState() > 0 &&
            (!Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) || !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R)) &&
            !Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            if (!Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R))
                Craft_ThrottleFromStick(&target, &camDist, 0, dt);
            else if (g_GameInfoFlags3 & 0x20000000)
                yawMul = 2;
        }
        if (Craft_GetBoostState() < 0 && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) &&
            !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R) && !Ctrl_IsActionDown(vars->player, ACT_BRAKE) &&
            !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            // analog brake: both air brakes open
            Craft_ThrottleFromStick(&target, &camDist, 0, dt);
            Speeder_BrakeOpen(vars, 0, dt);
            Speeder_BrakeOpen(vars, 1, dt);
        } else if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE)) {
            if (!Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R)) {
                Speeder_BrakeClose(vars, 0, dt);
                cv->yawGain = 35.0f;
                Speeder_BrakeClose(vars, 1, dt);
            } else {
                if (!Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L)) {
                    Speeder_BrakeClose(vars, 0, dt);
                    cv->yawGain = 35.0f;
                } else {
                    target = (cruise - minSpeed) / 3.0f + minSpeed;
                    camDist = camDist - 0.09375f;
                    Speeder_BrakeOpen(vars, 0, dt);
                    if (rightWingUp && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R))
                        cv->yawGain = (f32)yawMul * 60.0f;
                }
                if (!Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R)) {
                    Speeder_BrakeClose(vars, 1, dt);
                } else {
                    target = (cruise - minSpeed) / 3.0f + minSpeed;
                    camDist = camDist - 0.09375f;
                    Speeder_BrakeOpen(vars, 1, dt);
                    if (!rightWingUp && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L))
                        cv->yawGain = (f32)yawMul * 60.0f;
                }
                if (Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) && Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R))
                    target = minSpeed;
            }
        } else {
            target = minSpeed;
            camDist = camDist - 0.09375f;
            Speeder_BrakeOpen(vars, 0, dt);
            camDist = camDist - 0.09375f;
            Speeder_BrakeOpen(vars, 1, dt);
        }
        Speeder_Flap(vars, 0, vars->brakeT[0] / 0.5f * -90.0f);
        Speeder_Flap(vars, 1, vars->brakeT[1] / 0.5f * -90.0f);

        if (!Ctrl_IsActionDown(vars->player, ACT_LOOK)) {
            f32 turn = g_CtrlAxes[vars->player][1];
            if (turn >= 0.0f) {
                turn = (f32)(1.0 - crt_cos((double)(turn * 1.5707964f)));
                Speeder_Flap(vars, 2, 0.0f);
                Speeder_Flap(vars, 3, turn * 45.0f);
            } else {
                double c = crt_cos((double)(-turn * 1.5707964f));
                Speeder_Flap(vars, 2, (f32)((1.0 - c) * 45.0));
                Speeder_Flap(vars, 3, 0.0f);
            }
        } else {
            Speeder_Flap(vars, 2, 0.0f);
            Speeder_Flap(vars, 3, 0.0f);
        }

        if (Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = maxSpeed;
            camDist = camDist + 0.1875f;
        }
        if (Craft_GetBoostState() >= 0 && !Ctrl_IsActionDown(vars->player, ACT_BRAKE) &&
            !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R) && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) &&
            !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            if (cv->speed < cruise)
                target = cruise;
        }
        if (target < minSpeed)
            target = minSpeed;
        if (target > maxSpeed)
            target = maxSpeed;
        Craft_UpdateEngineEffects(target, cv->speed, 1.0f, 1, 0);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target);
    }
    Craft_Fly(cv, dt);
    Camera_UpdateCraft(vars->player, 0.046875f, 0.046875f, &Player_Craft(vars->player)->orient,
                       vars->slow ? 0.75f : 1.0f, dt);
}
RE_HOOK(0x0041A9C4, Speeder_Control);
