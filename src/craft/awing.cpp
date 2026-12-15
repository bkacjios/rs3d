// A-wing handler (funcmap awing.c, 0x0040bbc0..0x0040d61e).
// Only Awing_Control is decompiled so far; Init/Update/Fire/Handler and the animation helpers
// still run in the original.
#include "simulation/craft.h"
#include "simulation/craft_fire.h"
#include "simulation/sim.h"

// Per-craft vars handed to the A-wing callbacks. The flap pairs are (model node, anim info).
struct AwingVars {
    s32 player;            // +0x00
    void* flapInfo[2];     // +0x04 inner flaps, left/right
    void* flapNode[2];     // +0x0c
    void* flapInfo2[2];    // +0x14 outer flaps
    void* flapNode2[2];    // +0x1c
    u8 unk_24[0x1c];
    f32 gunYaw[2];         // +0x40 cockpit view: left gun turns by -yaw*0.8 when in -18..0,
                           //       right gun when in 0..18 [I]
    u8 unk_48[4];
};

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

RE_FUNC(0x0040BBC0, void, __cdecl, Awing_Init, (void* vars, s32 player, u16 status));
RE_FUNC(0x0040CAF1, void, __cdecl, Awing_Update, (void* vars, f32 dt));

// 0x0040d1a7: player Awing object (vars 0x4c bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Awing_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0x4c, "awing", "av != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 740, 749,
        reinterpret_cast<void*>(0x005E89F8), 0.125f, 0.125f, 0, FREE_ATTACHED_FIRST,
        Awing_Init, reinterpret_cast<void (__cdecl*)(void*, f32)>(Awing_Control), Awing_Update, nullptr,
    };
    return Craft_HandleMsg(obj, msg, data, d);
}
RE_HOOK(0x0040D1A7, Awing_Handler);

// 0x0040c924: one laser from gun `gun & 1` (locator "a" left / "b" right). In the cockpit view
// the shot starts at the cockpit gun offset (table 0x5e8a10) and may be turned around its up
// axis by gunYaw. The start position goes to *outPos.
void __cdecl Awing_FireLasers(AwingVars* vars, u32 gun, f32* outPos)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    if ((gun & 1) == 0)
        Craft_GunLocator(cv, "a", 0, &shot);
    else
        Craft_GunLocator(cv, "b", 0, &shot);
    if (Craft_InCockpit(vars->player)) {
        Craft_LocalToWorld(&shot.pos, reinterpret_cast<const u8*>(0x005E8A10) + (gun & 1) * 0xc, cv);
        f32 yaw = vars->gunYaw[gun & 1];
        bool turn = (gun & 1) == 0 ? (yaw < 0.0f && yaw > -18.0f) : (yaw > 0.0f && yaw < 18.0f);
        if (turn) {
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &shot.up, -yaw * 0.8f);
            HalVec3 v = shot.fwd;
            hal_QuatRotateVector(&q, &v, &shot.fwd);
        }
    }
    Weapon_Fire(0, cv->objId, &shot, reinterpret_cast<const void*>(0x005E8988), 1, 15.0f);
    FF_PlayEffect(8, -1, -1, -1, 0);
    Craft_StoreShotPos(outPos, &shot);
}
RE_HOOK(0x0040C924, Awing_FireLasers);
