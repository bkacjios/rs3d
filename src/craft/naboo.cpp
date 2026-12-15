// Naboo starfighter handler (funcmap naboo.c, 0x00418d00..).
#include "simulation/craft_fire.h"
#include "simulation/sim.h"

struct NabooVars {
    s32 player;            // +0x00
    u8 unk_04[2];
    s16 aimId;             // +0x06 auto-aim target object, -1 none
    HalVec3 aimPos;        // +0x08
    void* flapInfo[2];     // +0x14 tail flaps (anim info), left/right
    void* flapNode[2];     // +0x1c
};

RE_FUNC(0x0041941F, void, __cdecl, Naboo_AnimFlap, (void* node, void* info, f32 angle));

// 0x00419012: throttle 1.6875 .. 6.0 (steps 0.3, cruise creep to 3.0, 0.3 per second of boost
// held), hard bank on ACT_VIEW like the X-wing, Craft_Fly, chase camera, tail flaps follow the
// turn axis (+-45 degrees). No boost effect state (Craft_SetSFoil) for this craft.
void __cdecl Naboo_Control(NabooVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);

    if (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) {
        f32 target = cv->targetSpeed;
        f32 camDist = 0.375f;
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST))
            Craft_ThrottleFromStick(&target, &camDist, 0, dt);
        if (Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target - 0.3f;
            camDist = camDist - 0.375f;
        }
        if (!Ctrl_IsActionDown(vars->player, ACT_VIEW) || (g_PlayerCtrlFlags[vars->player] & CTRLF_ALT_MODE)) {
            cv->bankLimit = 60.0f;
        } else {
            cv->bankLimit = 85.0f;
            target = target - 0.3f;
            camDist = camDist - 0.375f;
        }
        if (target < 1.6875f)
            target = 1.6875f;
        target = Ctrl_GetActionHeldTime(vars->player, ACT_BOOST) / 1.0f * 0.3f + target;
        Ctrl_GetActionHeldTime(vars->player, ACT_BOOST);   // result unused in the original
        if (!Ctrl_IsAxisActive(0, 2) && !Ctrl_IsAxisActive(1, 2) &&
            !Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            cv->speed < 3.0f) {
            target = target + 0.3f;
            if (target > 3.0f)
                target = 3.0f;
        }
        if (target > 6.0f)
            target = 6.0f;
        if (camDist < 0.0f)
            camDist = 0.0f;
        if (cv->speed >= 6.0f)
            camDist = 0.0f;
        Craft_UpdateEngineEffects(target, cv->speed, 1.0f, 1, 0);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target);
    }
    Craft_Fly(cv, dt);
    f32 zoom = (cv->speed - 1.6875f) / 4.3125f + 1.0f;
    Camera_UpdateCraft(vars->player, 0.375f, 0.375f, &Player_Craft(vars->player)->orient, zoom, dt);
    Naboo_AnimFlap(vars->flapNode[0], vars->flapInfo[0], g_CtrlAxes[cv->player][1] * 45.0f);
    Naboo_AnimFlap(vars->flapNode[1], vars->flapInfo[1], g_CtrlAxes[cv->player][1] * -45.0f);
}
RE_HOOK(0x00419012, Naboo_Control);

RE_FUNC(0x00418D00, void, __cdecl, Naboo_Init, (void* vars, s32 player, u16 status));
RE_FUNC(0x00419755, void, __cdecl, Naboo_Update, (void* vars, f32 dt));

// 0x00419a46: player Naboo object (vars 0x24 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Naboo_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0x24, "koelsch", "nv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\naboo.c", 524, 533,
        reinterpret_cast<void*>(0x005E9A68), 0.15f, 0.25f, 8, FREE_ATTACHED_FIRST_WEAPONS_EARLY,
        Naboo_Init, reinterpret_cast<void (__cdecl*)(void*, f32)>(Naboo_Control), Naboo_Update, nullptr,
    };
    return Craft_HandleMsg(obj, msg, data, d);
}
RE_HOOK(0x00419A46, Naboo_Handler);

// 0x0041957f: one laser (weapon type 2) from locator "a_b" (sub gun & 1); cockpit offsets at
// 0x5e9a70; auto-aim 0.8 in the cockpit, 0.4 outside. *outPos if given.
void __cdecl Naboo_FireLasers(NabooVars* vars, u32 gun, f32* outPos)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    Craft_GunLocator(cv, "a_b", gun & 1, &shot);
    if (Craft_InCockpit(vars->player))
        Craft_LocalToWorld(&shot.pos, reinterpret_cast<const u8*>(0x005E9A70) + (gun & 1) * 0xc, cv);
    if (vars->aimId != -1)
        Laser_TurnToward(&shot, &vars->aimPos, Craft_InCockpit(vars->player) ? 0.8f : 0.4f);
    Weapon_Fire(2, cv->objId, &shot, reinterpret_cast<const void*>(0x005E9A18), 1, 15.0f);
    FF_PlayEffect(8, -1, -1, -1, 0);
    if (outPos != nullptr)
        Craft_StoreShotPos(outPos, &shot);
}
RE_HOOK(0x0041957F, Naboo_FireLasers);
