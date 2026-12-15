// T-16 Skyhopper handler (funcmap t16.c, 0x0041c780..).
#include "simulation/craft_obj.h"
#include "simulation/sim.h"

struct T16Vars {
    s32 player;            // +0x00
    f32 speedScale;        // +0x04 reset to 1 each frame by T16_Control
};

// 0x0041ca09: same code as Falcon_Control with the T-16 literals: speed 1.875 .. 6.0, cruise 3.0,
// steps 0.3, 0.6 per second of boost held, camera 0.375.
void __cdecl T16_Control(T16Vars* vars, f32 dt)
{
    static const ScaledThrottle k = {0.375f, 0.3f, 0.375f, 1.875f, 0.6f, 3.0f, 6.0f, 4.125f, true};
    Craft_ControlScaled(Player_Craft(vars->player), vars->player, &vars->speedScale, dt, k);
}
RE_HOOK(0x0041CA09, T16_Control);

RE_FUNC(0x0041C780, void, __cdecl, T16_Init, (void* vars, s32 player, u16 status));
RE_FUNC(0x0041CF00, void, __cdecl, T16_Update, (void* vars, f32 dt));

// 0x0041d0a8: player T16 object (vars 0x8 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl T16_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0x8, "t16", "tv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\t16.c", 438, 447,
        reinterpret_cast<void*>(0x005E9E28), 0.25f, 0.25f, 6, FREE_CIFR_FIRST,
        T16_Init, reinterpret_cast<void (__cdecl*)(void*, f32)>(T16_Control), T16_Update, nullptr,
    };
    return Craft_HandleMsg(obj, msg, data, d);
}
RE_HOOK(0x0041D0A8, T16_Handler);
