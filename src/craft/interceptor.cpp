// TIE Interceptor handler (funcmap interceptor.c, 0x00417d30..).
#include "simulation/craft_fire.h"
#include "simulation/sim.h"

struct InterceptorVars {
    s32 player;            // +0x00
    f32 speedScale;        // +0x04 reset to 1 each frame by Interceptor_Control
    s16 aimId;             // +0x08 auto-aim target object, -1 none
    u8 unk_0a[2];
    HalVec3 aimPos;        // +0x0c
};

// 0x00417fc2: the Falcon/T-16 throttle without the engine glow: speed 2.25 .. 4.5, cruise 3.375,
// steps 0.225, 0.45 per second of boost held, camera 0.375; the zoom range is 2.25.
void __cdecl Interceptor_Control(InterceptorVars* vars, f32 dt)
{
    static const ScaledThrottle k = {0.375f, 0.225f, 0.375f, 2.25f, 0.45f, 3.375f, 4.5f, 2.25f, false};
    Craft_ControlScaled(Player_Craft(vars->player), vars->player, &vars->speedScale, dt, k);
}
RE_HOOK(0x00417FC2, Interceptor_Control);

RE_FUNC(0x00417D30, void, __cdecl, Interceptor_Init, (void* vars, s32 player, u16 status));
RE_FUNC(0x0041853C, void, __cdecl, Interceptor_Update, (void* vars, f32 dt));

// 0x0041884f: player Interceptor object (vars 0x18 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Interceptor_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0x18, "tie_inter", "iv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\interceptor.c", 479, 488,
        reinterpret_cast<void*>(0x00646148), 0.125f, 0.125f, 7, FREE_ATTACHED_FIRST,
        Interceptor_Init, reinterpret_cast<void (__cdecl*)(void*, f32)>(Interceptor_Control), Interceptor_Update, nullptr,
    };
    return Craft_HandleMsg(obj, msg, data, d);
}
RE_HOOK(0x0041884F, Interceptor_Handler);

// 0x00418361: one laser (weapon type 2) from gun 0..3 (locator "a_b" for 0/1, "c_d" for 2/3).
// Only in the cockpit view: cockpit gun offsets (0x5e9948) and auto-aim (0.8).
void __cdecl Interceptor_FireLasers(InterceptorVars* vars, u32 gun)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    Craft_GunLocator(cv, (gun & 2) == 0 ? "a_b" : "c_d", gun & 1, &shot);
    if (Craft_InCockpit(vars->player)) {
        Craft_LocalToWorld(&shot.pos, reinterpret_cast<const u8*>(0x005E9948) + (gun & 3) * 0xc, cv);
        if (vars->aimId != -1)
            Laser_TurnToward(&shot, &vars->aimPos, 0.8f);
    }
    Weapon_Fire(2, cv->objId, &shot, reinterpret_cast<const void*>(0x005E9938), 1, 12.5f);
    FF_PlayEffect(8, -1, -1, -1, 0);
    sndAddEmitter(nullptr, &shot.pos, &cv->body.vel, 15.0f, 0.2f, 0, 0xb, 0x6e, 0x3c);
}
RE_HOOK(0x00418361, Interceptor_FireLasers);
