// T-16 Skyhopper handler (funcmap t16.c, 0x0041c780..).
#include "simulation/craft_fire.h"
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

// 0x0041ce38: one laser from locator "a_b" (sub gun & 1). The new laser gets message 10 with
// {1, ..., +0x18: 0.7} [I], then the gun sound.
void __cdecl T16_FireLasers(T16Vars* vars, u32 gun)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    Craft_GunLocator(cv, "a_b", gun & 1, &shot);
    s32 id = Weapon_Fire(0, cv->objId, &shot, reinterpret_cast<const void*>(0x005E9E30), 1, 12.5f);
    struct {
        u16 kind;          // 1
        u8 unk_02[0x16];   // left uninitialised by the original
        f32 value;         // +0x18 0.7
    } m;
    m.kind = 1;
    m.value = 0.7f;
    msg_SendToList((u16)id, 10, &m);
    FF_PlayEffect(8, -1, -1, -1, 0);
    sndAddEmitter(nullptr, &shot.pos, &cv->body.vel, 20.0f, 0.2f, 0, 0x31, 0x64, 0x32);
}
RE_HOOK(0x0041CE38, T16_FireLasers);
