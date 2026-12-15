// A-wing handler (funcmap awing.c, 0x0040bbc0..0x0040d61e).
// Only Awing_Control is decompiled so far; Init/Update/Fire/Handler and the animation helpers
// still run in the original.
#include "simulation/craft.h"
#include "simulation/craft_fn.h"
#include "simulation/sim.h"

// Per-craft vars handed to the A-wing callbacks. The flap pairs are (model node, anim info).
struct AwingVars {
    s32 player;            // +0x00
    void* flapInfo[2];     // +0x04 inner flaps, left/right
    void* flapNode[2];     // +0x0c
    void* flapInfo2[2];    // +0x14 outer flaps
    void* flapNode2[2];    // +0x1c
};

enum {
    ACT_LOOK = 3,          // [I]
    ACT_BRAKE = 9,
    ACT_BOOST = 0xc,
    ACT_VIEW = 0x10,       // [I]
};

RE_FUNC(0x00419FB3, void, __cdecl, Craft_ThrottleFromStick, (f32* speed, f32* camDist, s32 unused, f32 dt));
RE_FUNC(0x0041A148, s32, __cdecl, Craft_GetBoostState, (void));
RE_FUNC(0x0041A183, void, __cdecl, Craft_UpdateEngineEffects, (f32 target, f32 speed, f32 scale, s32 a, s32 b));
RE_FUNC(0x0041EEB3, void, __cdecl, Craft_SetSFoil, (s32 player, s32 mode, f32 time));
RE_FUNC(0x0041EEE1, s8, __cdecl, Craft_GetSFoil, (s32 player));
RE_FUNC(0x0041EEF7, f32, __cdecl, Craft_GetSFoilTime, (s32 player));
RE_FUNC(0x0046888A, u8, __cdecl, Ctrl_IsAxisActive, (s32 device, s32 axis));
RE_FUNC(0x0046127B, void, __cdecl, Camera_UpdateCraft,
        (s32 player, f32 camDist, f32 camHeight, HalMatrix* orient, f32 zoom, f32 dt));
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
        Awing_AnimFlap(vars->flapNode2[0], vars->flapInfo2[0], g_CtrlAxes[cv->player][1] * -31.5f * 0.5f);
        Awing_AnimFlap(vars->flapNode[1], vars->flapInfo[1], g_CtrlAxes[cv->player][1] * -20.25f * 0.5f);
        Awing_AnimFlap(vars->flapNode2[1], vars->flapInfo2[1], g_CtrlAxes[cv->player][1] * -31.5f * 0.5f);
    }
}
RE_HOOK(0x0040BFD1, Awing_Control);
