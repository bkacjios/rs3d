// Y-wing handler (funcmap ywing.c, 0x00425a80..).
#include "simulation/craft_ctrl.h"
#include "simulation/sim.h"

struct YwingVars {
    s32 player;            // +0x00
};

// 0x00425d50: throttle, Craft_Fly, chase camera. Unlike the A-wing the target has no cruise
// creep: brake -0.1125, boost +0.075 per frame, target kept in 1.6875..3.375.
void __cdecl Ywing_Control(YwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    f32 camDist = 0.28125f;

    if (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) {
        f32 target = cv->targetSpeed;
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST))
            Craft_ThrottleFromStick(&target, &camDist, 0, dt);
        if (Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target - 0.1125f;
            camDist = camDist - 0.375f;
        }
        if (target < 1.6875f)
            target = 1.6875f;
        if (Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target + 0.075f;
            camDist = camDist + 0.375f;
        }
        if ((Craft_GetBoostState() > 0 && !Ctrl_IsActionDown(vars->player, ACT_BRAKE)) ||
            Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            if (Craft_GetSFoil(0) == 0)
                Craft_SetSFoil(0, 1, 0.0f);
        } else if (Craft_GetSFoil(0) == 1 && Craft_GetSFoilTime(0) == 0.0f) {
            Craft_SetSFoil(0, 1, 0.5f);
        }
        if (target > 3.375f)
            target = 3.375f;
        Craft_UpdateEngineEffects(target, cv->speed, 1.0f, 1, 0);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target);
    }
    Craft_Fly(cv, dt);
    Camera_UpdateCraft(vars->player, 0.28125f, 0.28125f, &Player_Craft(vars->player)->orient, 1.0f, dt);
}
RE_HOOK(0x00425D50, Ywing_Control);
