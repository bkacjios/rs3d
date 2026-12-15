// Millennium Falcon handler (funcmap falcon.c, 0x00416690..).
#include "simulation/craft_ctrl.h"
#include "simulation/sim.h"

struct FalconVars {
    s32 player;            // +0x00
    f32 speedScale;        // +0x04 throttle limit multiplier; Falcon_Control resets it to 1 each frame
};

// 0x0041692f: A-wing-like throttle (2.25 .. 5.625, cruise 3.0, steps 0.09375) scaled by
// speedScale, plus 0.1875 per second of boost held. The camera sits further back (0.65625).
void __cdecl Falcon_Control(FalconVars* vars, f32 dt)
{
    static const ScaledThrottle k = {0.65625f, 0.09375f, 0.65625f, 2.25f, 0.1875f, 3.0f, 5.625f, 3.375f, true};
    Craft_ControlScaled(Player_Craft(vars->player), vars->player, &vars->speedScale, dt, k);
}
RE_HOOK(0x0041692F, Falcon_Control);
