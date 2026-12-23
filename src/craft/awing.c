// A-wing handler (funcmap awing.c, 0x0040bbc0..0x0040d61e).
// Only Awing_Control is decompiled so far; Init/Update/Fire/Handler and the animation helpers
// still run in the original.
#include "craft/craft.h"
#include "craft/craft_fire.h"
#include "craft/craft_anim.h"
#include "craft/craft_tuning.h"
#include "main/sim.h"
#include "main/frame_step.h"

// Per-craft vars handed to the A-wing callbacks (original names from the asserts: flap_l_tn ...).
// Node pairs are (anim info, model node).
typedef struct AwingVars AwingVars;
struct AwingVars {
    s32 player;            // +0x00
    void* flapInfo[2];     // +0x04 inner flaps, left/right
    void* flapNode[2];     // +0x0c flap_l_tn, flap_r_tn
    void* engInfo[2];      // +0x14 engine pods "rot_b"/"rot_a"
    void* engNode[2];      // +0x1c eng_l_tn, eng_r_tn
    void* gunInfo[2];      // +0x24 gun nodes "l_gn_trn"/"r_gn_trn"
    void* gunNode[2];      // +0x2c gun_l_tn, gun_r_tn
    s16 aimId;             // +0x34 -1 at init [I]
    u8 unk_36[2];
    f32 gunPitch;          // +0x38 gun pod pitch, degrees; follows gunPitchTarget at 21 deg/s
    f32 gunPitchTarget;    // +0x3c pitch toward the auto-aim target (0 without one)
    f32 gunYaw[2];         // +0x40 cockpit view: left gun turns by -yaw*0.8 when in -18..0,
                           //       right gun when in 0..18 [I]
    u8 secGun;             // +0x48 secondary launcher, toggled per shot
    u8 unk_49[3];
};

#define g_AimLists RE_ARRAY(0x005E8A00, u16)   // object classes auto-aim looks at: 0x1f, 5, 6, 7, 0xffff
RE_FUNC(0x00466142, void, __cdecl, Object_GetCenter, (void* inst, HalVec3* out));

// 0x0040c5d6: auto-aim. Looks from maxDist/10 behind the craft at every live object of the aim
// lists between that distance and maxDist*1.1 whose lead point (distance / shotSpeed seconds
// ahead on its velocity; none for speed 0) lies inside the cone (dot with fwd > minDot) and on
// the asked side of the hull. The current target is kept as soon as it passes; otherwise the
// one with the least distance * (1 + (1 - dot) * 180) wins.
u16 __cdecl Craft_FindAimTarget(ObjBody* body, HalVec3* aimPos, u16 currentId, f32 maxDist, f32 minDot,
                                f32 shotSpeed, u8 side)
{
    f32 back = maxDist * 0.1f;
    HalVec3 eye;
    eye.x = body->frame.pos.x - body->frame.fwd.x * back;
    eye.y = body->frame.pos.y - body->frame.fwd.y * back;
    eye.z = body->frame.pos.z - body->frame.fwd.z * back;
    maxDist = maxDist * 1.1f;
    u16 best = NODE_NIL;
    f32 bestScore = 0.0f;
    for (s32 k = 0; g_AimLists[k] != 0xffff; k++) {
        ObjListIter it;
        for (u16 id = List_First(g_ObjListIds[g_AimLists[k]], &it); id != NODE_NIL; id = List_Next(&it)) {
            GameObj* obj = Obj_Get(id);
            if (obj->flags & OBJF_NO_TARGET)
                continue;
            HalVec3 c;
            if (obj->inst)
                Object_GetCenter(obj->inst, &c);
            else
                c = ((ObjFrame*)obj->frame)->pos;
            HalVec3 d;
            d.x = c.x - eye.x;
            d.y = c.y - eye.y;
            d.z = c.z - eye.z;
            f32 dist = hal_VecLength(&d);
            if (!(dist < maxDist) || !(dist > back))
                continue;
            d.x = d.x / dist;
            d.y = d.y / dist;
            d.z = d.z / dist;
            HalVec3 lead;
            if (!(shotSpeed == 0.0f || shotSpeed != shotSpeed)) {
                f32 t = dist / shotSpeed;
                ObjBody* ob = (ObjBody*)obj->frame;
                lead.x = ob->vel.x * t + c.x;
                lead.y = ob->vel.y * t + c.y;
                lead.z = ob->vel.z * t + c.z;
                d.x = lead.x - eye.x;
                d.y = lead.y - eye.y;
                d.z = lead.z - eye.z;
                hal_VecNormalize(&d);
            } else {
                lead = c;
            }
            f32 dot = hal_VecDot(&d, &body->frame.fwd);
            if (!(dot > minDot))
                continue;
            switch (side) {
            case 1:
                if (hal_VecDot(&body->frame.up, &d) > 0.0f)
                    continue;
                break;
            case 2:
                if (!(hal_VecDot(&body->frame.up, &d) >= 0.0f))
                    continue;
                break;
            }
            if (id == currentId) {
                *aimPos = lead;
                return currentId;
            }
            dist = ((1.0f - dot) * 180.0f + 1.0f) * dist;
            if (best != NODE_NIL && bestScore < dist)
                continue;
            best = id;
            bestScore = dist;
            *aimPos = lead;
        }
    }
    return best;
}
RE_HOOK(0x0040C5D6, Craft_FindAimTarget);

// 0x0040c8fc
u16 __cdecl Craft_FindAimTargetW(ObjBody* body, HalVec3* aimPos, u16 currentId, f32 maxDist, f32 minDot,
                                 f32 shotSpeed)
{
    return Craft_FindAimTarget(body, aimPos, currentId, maxDist, minDot, shotSpeed, 0);
}
RE_HOOK(0x0040C8FC, Craft_FindAimTargetW);

// 0x0040c476: rest rotation, then the flap's yaw.
void __cdecl Awing_AnimFlap(void* node, NodeAnimInfo* info, f32 yawDeg)
{
    HalMatrix* m = NodeAnim_Matrix(node);
    NodeAnim_Begin(m, info);
    NodeAnim_Rest(m, info);
    hal_MtxRotateY(m, yawDeg);
    NodeAnim_End(m, info);
}
RE_HOOK(0x0040C476, Awing_AnimFlap);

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
        const f32 frames = Frame_Steps(dt);
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST))
            Craft_ThrottleFromStick(&target, &camDist, 0, dt);
        if (Ctrl_IsActionDown(vars->player, ACT_BRAKE)) {
            target = target - 0.09375f * frames;
            camDist = camDist - 0.375f;
        }
        if (target < 2.25f)
            target = 2.25f;
        if (Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target + 0.09375f * frames;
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
            target = target + 0.09375f * frames;
            if (target > 3.0f)
                target = 3.0f;
        }
        if (target > 5.625f)
            target = 5.625f;
        Craft_UpdateEngineEffects(target, cv->speed, 1.0f, 1, 0);
        cv->targetSpeed = target;
        f32 step = cv->accelStep * frames;
        if (target - cv->speed > step)
            cv->speed = cv->speed + step;
        else
            cv->speed = target;
        step = cv->decelStep * frames;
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
        Awing_AnimFlap(vars->engNode[0], vars->engInfo[0], g_CtrlAxes[cv->player][1] * -31.5f * 0.5f);
        Awing_AnimFlap(vars->flapNode[1], vars->flapInfo[1], g_CtrlAxes[cv->player][1] * -20.25f * 0.5f);
        Awing_AnimFlap(vars->engNode[1], vars->engInfo[1], g_CtrlAxes[cv->player][1] * -31.5f * 0.5f);
    }
}
RE_HOOK(0x0040BFD1, Awing_Control);

void __cdecl Awing_Update(AwingVars* vars, f32 dt);

void __cdecl Awing_Init(AwingVars* av, s32 player, u16 status);

// 0x0040d1a7: player Awing object (vars 0x4c bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Awing_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        sizeof(AwingVars), "awing", "av != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 740, 749,
        ((void*)(RE_ADDR(0x005E89F8))), 0.125f, 0.125f, 0, FREE_ATTACHED_FIRST,
        ((void (__cdecl*)(void*, s32, u16))(Awing_Init)), ((void (__cdecl*)(void*, f32))(Awing_Control)), ((void (__cdecl*)(void*, f32))(Awing_Update)), NULL,
    };
    return Craft_HandleMsg(obj, msg, data, &d);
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
        Craft_LocalToWorld(&shot.pos, ((const u8*)(RE_ADDR(0x005E8A10))) + (gun & 1) * 0xc, cv);
        f32 yaw = vars->gunYaw[gun & 1];
        bool turn = (gun & 1) == 0 ? (yaw < 0.0f && yaw > -18.0f) : (yaw > 0.0f && yaw < 18.0f);
        if (turn) {
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &shot.up, -yaw * 0.8f);
            HalVec3 v = shot.fwd;
            hal_QuatRotateVector(&q, &v, &shot.fwd);
        }
    }
    Weapon_Fire(SHOT_LASER, cv->objId, &shot, ((const void*)(RE_ADDR(0x005E8988))), 1, 15.0f, cv->damageScale);
    FF_PlayEffect(8, -1, -1, -1, 0);
    Craft_StoreShotPos(outPos, &shot);
}
RE_HOOK(0x0040C924, Awing_FireLasers);
static const CraftTuning kAwingTuning = {
    .speed = 3.0f,
    .accelStep = 0.046875f,
    .decelStep = 0.03125f,
    .turnScale = 1.6f,
    .bankTurnGain = 1.8f,
    .unk_104 = 15.0f,
    .hoverHeight = 10.0f,
    .rollGain = -40.0f,
    .pitchGain = -38.23f,
    .yawGain = 40.0f,
    .bankLimit = 65.0f,
    .pitchLimit = 180.0f,
    .pitchRecoverRate = 0.75f,
    .levelRate = 2.0f,
    .hitRollKick = 20.0f,
    .rollImpulseDecay = 10.0f,
    .unk_144 = 60.0f,
    .hitPitchKick = 10.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 50.0f,
    .deadzoneX = 0.1f,
    .deadzoneY = 0.1f,
    .refireTimer = 0.0f,
    .refireDelay = 0.1f,
    .refireDelayMulti = 0.4f,
    .unk_170 = 0.0f,
    .unk_174 = 0.1f,
};

// 0x0040bbc0: A-wing setup (MSG_CREATE and MSG_RESET): tuning, shields 75, flap/engine/gun
// nodes, throttle 2.25 .. 5.625 (cruise 3.0).
void __cdecl Awing_Init(AwingVars* av, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&av->player, player, status, CRAFT_AWING, 75);
    Craft_ApplyTuning(cv, &kAwingTuning, true);
    av->secGun = 0;
    av->flapNode[0] = Craft_FindNode(cv, "f_trns_l", &av->flapInfo[0], "av->flap_l_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 141);
    av->flapNode[1] = Craft_FindNode(cv, "f_trns_r", &av->flapInfo[1], "av->flap_r_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 143);
    av->engNode[0] = Craft_FindNode(cv, "rot_b", &av->engInfo[0], "av->eng_l_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 146);
    av->engNode[1] = Craft_FindNode(cv, "rot_a", &av->engInfo[1], "av->eng_r_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 148);
    av->gunNode[0] = Craft_FindNode(cv, "l_gn_trn", &av->gunInfo[0], "av->gun_l_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 151);
    av->gunNode[1] = Craft_FindNode(cv, "r_gn_trn", &av->gunInfo[1], "av->gun_r_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\awing.c", 153);
    av->aimId = -1;
    av->gunPitch = 0.0f;
    av->gunPitchTarget = 0.0f;
    Craft_InitSpeed(2.25f, 3.0f, 5.625f, 0.375f, 0.09375f, 0.09375f, cv);
}
RE_HOOK(0x0040BBC0, Awing_Init);

// 0x0040d047: rest rotation, then the gun pod's pitch.
void __cdecl Awing_AnimGun(void* node, NodeAnimInfo* info, f32 pitchDeg)
{
    HalMatrix* m = NodeAnim_Matrix(node);
    NodeAnim_Begin(m, info);
    NodeAnim_Rest(m, info);
    hal_MtxRotateX(m, pitchDeg);
    NodeAnim_End(m, info);
}
RE_HOOK(0x0040D047, Awing_AnimGun);

static const HalVec3 kAwingRight = {1.0f, 0.0f, 0.0f};   // 0x5e8a38
static const HalVec3 kAwingUp = {0.0f, -1.0f, 0.0f};     // 0x5e8a28

// Yaw of a gun at x offset `gunX` toward the target (craft space, y flattened), in degrees.
static f32 Awing_GunYaw(const HalVec3* local, f32 gunX)
{
    HalVec3 v = {local->x + gunX, 0.0f, local->z};
    hal_VecNormalize(&v);
    return Math_Asin(hal_VecDot(&v, ((HalVec3*)(&kAwingRight)))) * 57.295776f;
}

// 0x0040caf1: lasers (mode 0 alternates the guns, mode 1 fires both; sound 2 at each shot),
// secondary with two launchers (action 0xf toggles the laser mode), then the gun pods track the
// auto-aim target: yaw per gun into gunYaw[] (used by Awing_FireLasers), pitch smoothed.
void __cdecl Awing_Update(AwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    if (Craft_IsPlayerControlled(cv)) {
        if (Craft_LaserTrigger(cv, vars->player, dt)) {
            HalVec3 shot;
            if (cv->fireMode == 1) {
                cv->refireTimer += cv->refireDelayMulti;
                Awing_FireLasers(vars, cv->gunIndex, &shot.x);
                sndAddEmitter(NULL, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
                Awing_FireLasers(vars, cv->gunIndex + 1, &shot.x);
                sndAddEmitter(NULL, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
                cv->gunIndex ^= 2;
            } else {
                cv->refireTimer += cv->refireDelay;
                Awing_FireLasers(vars, cv->gunIndex, &shot.x);
                cv->gunIndex = (cv->gunIndex + 1) & 1;
                sndAddEmitter(NULL, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
            }
        }
        u16 target;
        if (Secondary_Update(0, dt, &cv->body, cv->inst, Ctrl_IsActionDown(vars->player, ACT_SECONDARY), &target,
                               cv->objId)) {
            Secondary_Fire(0, cv->objId, &cv->body, cv->inst, cv->secondaryType, vars->secGun, target);
            vars->secGun ^= 1;
            FF_PlayEffect(9, -1, -1, -1, 0);
        }
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE)) {
            cv->fireMode ^= 1;
            cv->gunIndex = 0;
        }
    }

    HalVec3 aimPos;
    u16 aim = Craft_FindAimTargetW(&cv->body, &aimPos, (u16)vars->aimId, 10.0f, 0.9659258f, 15.0f);
    bool aimed = false;
    if (aim != NODE_NIL) {
        vars->aimId = (s16)aim;
        HalMatrix m;
        Frame_ToMatrix(&m, ((ObjFrame*)(&cv->body)), 1.0f);
        if (Craft_InCockpit(vars->player)) {
            m.t.x += cv->body.frame.fwd.x * -0.75f;
            m.t.y += cv->body.frame.fwd.y * -0.75f;
            m.t.z += cv->body.frame.fwd.z * -0.75f;
        }
        HalMatrix inv;
        hal_MtxInverse(&inv, &m);
        HalVec3 local;
        hal_MtxTransformPoint(&inv, &aimPos, &local);
        if (hal_VecLength(&local) > 0.0f) {
            vars->gunYaw[0] = Awing_GunYaw(&local, -0.4f);
            vars->gunYaw[1] = Awing_GunYaw(&local, 0.4f);
            local.x = 0.0f;
            hal_VecNormalize(&local);
            vars->gunPitchTarget = Math_Asin(hal_VecDot(&local, ((HalVec3*)(&kAwingUp)))) * 57.295776f;
            aimed = true;
        }
    }
    if (!aimed) {
        vars->gunYaw[1] = 0.0f;
        vars->gunYaw[0] = 0.0f;
        vars->gunPitchTarget = 0.0f;
    }

    if (vars->gunPitch < vars->gunPitchTarget) {
        vars->gunPitch += 21.0f * dt;
        if (vars->gunPitch > vars->gunPitchTarget)
            vars->gunPitch = vars->gunPitchTarget;
    } else {
        vars->gunPitch -= 21.0f * dt;
        if (vars->gunPitch < vars->gunPitchTarget)
            vars->gunPitch = vars->gunPitchTarget;
    }
    Awing_AnimGun(vars->gunNode[0], vars->gunInfo[0], vars->gunPitch);
    Awing_AnimGun(vars->gunNode[1], vars->gunInfo[1], vars->gunPitch);
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x0040CAF1, Awing_Update);
