// Y-wing handler (funcmap ywing.c, 0x00425a80..).
#include "simulation/craft_fire.h"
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

RE_FUNC(0x00425A80, void, __cdecl, Ywing_Init, (void* vars, s32 player, u16 status));
RE_FUNC(0x0042650D, void, __cdecl, Ywing_Update, (void* vars, f32 dt));

// The Y-wing always carries the ion cannon in secondary slot 1 (type 1, 255 shots).
static void __cdecl Ywing_SetupIonCannon(void)
{
    Secondary_Setup(1, 1, 0xff, 0);
}

// 0x0042685f: player Ywing object (vars 0x18 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Ywing_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0x18, "ywing", "yv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\ywing.c", 541, 551,
        reinterpret_cast<void*>(0x005EA790), 0.15f, 0.3f, 3, FREE_CIFR_FIRST,
        Ywing_Init, reinterpret_cast<void (__cdecl*)(void*, f32)>(Ywing_Control), Ywing_Update, Ywing_SetupIonCannon,
    };
    return Craft_HandleMsg(obj, msg, data, d);
}
RE_HOOK(0x0042685F, Ywing_Handler);

// 0x00426055: one laser from locator "a" (sub gun & 1); cockpit offsets at 0x5ea798.
void __cdecl Ywing_FireLasers(YwingVars* vars, u32 gun, f32* outPos)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    Craft_GunLocator(cv, "a", gun & 1, &shot);
    if (Craft_InCockpit(vars->player))
        Craft_LocalToWorld(&shot.pos, reinterpret_cast<const u8*>(0x005EA798) + (gun & 1) * 0xc, cv);
    Weapon_Fire(0, cv->objId, &shot, reinterpret_cast<const void*>(0x005EA760), 1, 12.5f);
    FF_PlayEffect(8, -1, -1, -1, 0);
    Craft_StoreShotPos(outPos, &shot);
}
RE_HOOK(0x00426055, Ywing_FireLasers);
