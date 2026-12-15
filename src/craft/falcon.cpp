// Millennium Falcon handler (funcmap falcon.c, 0x00416690..).
#include "simulation/craft_obj.h"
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

RE_FUNC(0x00416690, void, __cdecl, Falcon_Init, (void* vars, s32 player, u16 status));
RE_FUNC(0x004176C6, void, __cdecl, Falcon_Update, (void* vars, f32 dt));

// 0x0041787f: player Falcon object (vars 0xc4 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Falcon_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0xc4, "falcon", "fv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\falcon.c", 621, 630,
        reinterpret_cast<void*>(0x00646140), 0.6125f, 0.6125f, 5, FREE_ATTACHED_FIRST,
        Falcon_Init, reinterpret_cast<void (__cdecl*)(void*, f32)>(Falcon_Control), Falcon_Update, nullptr,
    };
    return Craft_HandleMsg(obj, msg, data, d);
}
RE_HOOK(0x0041787F, Falcon_Handler);
