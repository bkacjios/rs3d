// V-wing handler (funcmap vwing.c, 0x0041f990..).
#include "craft/craft_fire.h"
#include "main/viewport.h"
#include "craft/craft_anim.h"
#include "craft/craft_tuning.h"
#include "main/sim.h"
#include "main/game.h"

typedef struct VwingVars VwingVars;
struct VwingVars {
    s32 player;            // +0x00
    void* flapInfo[2];     // +0x04
    void* flapNode[2];     // +0x0c flap_l_tn, flap_r_tn
    f32 spin;              // +0x14 gatling mode: barrel angle, degrees (800/s, wraps at 360)
    f32 heat;              // +0x18 gatling heat: +100/s while firing, -20/s otherwise
    u8 overheated;         // +0x1c set above 100 heat; cleared below 30
    u8 waitRelease;        // +0x1d trigger held through an overheat: no fire until released
    u8 shotCount;          // +0x1e gatling shots; every 6th shot is a tracer (FireLasers flag)
    u8 unk_1f;
    s16 aimId;             // +0x20 auto-aim target object, -1 none
    u8 unk_22[2];
    HalVec3 aimPos;        // +0x24
};

// 0x006461a0: 1.0 after the afterburner ran out, until the next analog throttle update
// (Craft_ThrottleFromStick holdReset, through __ftol).
#define g_VwingBurnerEnded RE_GLOBAL(0x006461A0, f32)

// 0x00420473: rest rotation, then the flap's pitch.
void __cdecl Vwing_AnimFlap(void* node, NodeAnimInfo* info, f32 pitchDeg)
{
    HalMatrix* m = NodeAnim_Matrix(node);
    NodeAnim_Begin(m, info);
    NodeAnim_Rest(m, info);
    hal_MtxRotateX(m, pitchDeg);
    NodeAnim_End(m, info);
}
RE_HOOK(0x00420473, Vwing_AnimFlap);

// Speech line, with the original's quirk: only the low byte of the -1 mask is cleared, so the
// line is `base` on level 15 and base - 0xe4 everywhere else.
static s32 Vwing_LevelLine(s32 base)
{
    return (g_GameInfo.level != LEVEL_CALAMARI ? (s32)0xFFFFFF1C : 0) + base;
}

// 0x0041fcae: throttle 2.25 .. 4.5 (brake 1.0 per frame, boost 0.45, creep 1.0 up to 3.0),
// yaw gain 50 (90 while braking, 30 during the afterburner), and the afterburner: ACT_SPECIAL
// sets cv->boostTimer to 12 s; the target is pinned at 6.0 while more than 6 s remain, then
// capped at 3.0.
void __cdecl Vwing_Control(VwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    f32 camDist = 0.375f;

    if (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) {
        f32 target = cv->targetSpeed;
        const f32 frames = Frame_Steps(dt);
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            cv->boostTimer == 0.0f) {
            Craft_ThrottleFromStick(&target, &camDist, (s32)g_VwingBurnerEnded, dt);
            g_VwingBurnerEnded = 0.0f;
        }
        {   // the craft's side axis against world up: the result is unused in the original too
            const f32* m = Player_Craft(cv->player)->orient.m;
            HalVec3 side = {m[0], m[3], m[6]};
            HalVec3 up = {0.0f, -1.0f, 0.0f};
            (void)hal_VecDot(&side, &up);
        }
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) || Ctrl_IsActionDown(vars->player, ACT_BOOST) ||
            cv->boostTimer != 0.0f) {
            cv->yawGain = 50.0f;
        } else {
            target = target - 1.0f * frames;
            camDist = camDist - 0.375f;
            cv->yawGain = 90.0f;
        }
        if (cv->boostTimer > 0.0f)
            cv->yawGain = 30.0f;
        if (target < 2.25f)
            target = 2.25f;
        if (Ctrl_IsActionDown(vars->player, ACT_BOOST) && !Ctrl_IsActionDown(vars->player, ACT_BRAKE) &&
            cv->boostTimer == 0.0f) {
            target = target + 0.45f * frames;
            camDist = camDist + 0.375f;
        }
        if (((Craft_GetBoostState() > 0 && !Ctrl_IsActionDown(vars->player, ACT_BRAKE)) ||
             Ctrl_IsActionDown(vars->player, ACT_BOOST)) &&
            cv->boostTimer == 0.0f) {
            if (Craft_GetSFoil(0) == 0)
                Craft_SetSFoil(0, 1, 0.0f);
        } else if (Craft_GetSFoil(0) == 1 && Craft_GetSFoilTime(0) == 0.0f) {
            Craft_SetSFoil(0, 1, 0.5f);
        }
        if (!Ctrl_IsAxisActive(0, 2) && !Ctrl_IsAxisActive(1, 2) &&
            !Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            cv->speed < 3.0f && cv->boostTimer == 0.0f) {
            target = target + 1.0f * frames;
            if (target > 3.0f)
                target = 3.0f;
        }
        if (target > 4.5f)
            target = 4.5f;

        if (cv->boostTimer <= 0.0f) {
            if (Ctrl_IsActionDown(vars->player, ACT_SPECIAL)) {
                cv->boostTimer = 12.0f;
                // two identical emitters one unit behind the craft, moving along the third
                // matrix column
                for (int i = 0; i < 2; i++) {
                    HalMatrix* m = &Player_Craft(vars->player)->orient;
                    HalVec3 v = {0.0f, 0.0f, -1.0f};
                    HalVec3 pos;
                    hal_MtxTransformPoint(m, &v, &pos);
                    v.x = m->m[2];
                    v.y = m->m[5];
                    v.z = m->m[8];
                    sndAddEmitter(NULL, &pos, &v, 20.0f, 0.0f, 0, 0x25, 0x78, 0);
                }
                Craft_SayOnce(Vwing_LevelLine(0x20f), SPEECH_F_SUBTITLE | SPEECH_F_IFEMPTY);
                FF_PlayEffect(6, -1, -1, -1, 2);
                Craft_SetSFoil(0, 2, 10.799999f);
            }
        } else {
            if (cv->boostTimer > 6.0f) {
                target = 6.0f;
            } else if (target > 3.0f) {
                target = 3.0f;
                FF_PlayEffect(7, -1, -1, -1, 2);
                g_VwingBurnerEnded = 1.0f;
            }
            cv->boostTimer = cv->boostTimer - dt;
            if (cv->boostTimer < 0.0f)
                cv->boostTimer = 0.0f;
            if (Ctrl_IsActionDown(vars->player, ACT_SPECIAL))
                Craft_SayOnce(Vwing_LevelLine(0x214), SPEECH_F_SUBTITLE | SPEECH_F_IFEMPTY);
        }
        Craft_UpdateEngineEffects(target, cv->speed, 1.0f, cv->boostTimer == 0.0f, target == 6.0f);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target, dt);
    }
    Craft_Fly(cv, dt);
    Camera_UpdateCraft(vars->player, 0.375f, 0.375f, &Player_Craft(vars->player)->orient, 1.0f, dt);
    Vwing_AnimFlap(vars->flapNode[0], vars->flapInfo[0], g_CtrlAxes[cv->player][1] * 45.0f);
    Vwing_AnimFlap(vars->flapNode[1], vars->flapInfo[1], g_CtrlAxes[cv->player][1] * -45.0f);
}
RE_HOOK(0x0041FCAE, Vwing_Control);

void __cdecl Vwing_Update(VwingVars* vars, f32 dt);

void __cdecl Vwing_Init(VwingVars* vv, s32 player, u16 status);

// 0x00420d83: player V-wing object (vars 0x30 bytes). The common craft handler, except that
// with g_GameInfo.progressFlags bit 2 the V-wing gets a bigger shadow and is drawn scaled by 1.4.
s32 __cdecl Vwing_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc normal = {
        sizeof(VwingVars), "vwing", "vv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c", 674, 683,
        ((void*)(RE_ADDR(0x005EA1F0))), 0.2f, 0.15f, 1, FREE_CIFR_FIRST,
        ((void (__cdecl*)(void*, s32, u16))(Vwing_Init)), ((void (__cdecl*)(void*, f32))(Vwing_Control)), ((void (__cdecl*)(void*, f32))(Vwing_Update)), NULL,
    };
    static const CraftDesc big = {
        sizeof(VwingVars), "vwing", "vv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c", 674, 683,
        ((void*)(RE_ADDR(0x005EA1F0))), 0.13f, 0.26f, 0xb, FREE_CIFR_FIRST,
        ((void (__cdecl*)(void*, s32, u16))(Vwing_Init)), ((void (__cdecl*)(void*, f32))(Vwing_Control)), ((void (__cdecl*)(void*, f32))(Vwing_Update)), NULL,
    };
    bool isBig = (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_CAR)) != 0;
    if (msg != MSG_DRAW || (g_LoopFlags & LOOP_CUTSCENE_CAM))
        return Craft_HandleMsg(obj, msg, data, isBig ? &big : &normal);

    CraftVars* cv = Player_Craft(*((s32*)(obj->data)));
    DrawMsgArgs* args = (DrawMsgArgs*)data;
    Model_ReleaseSphereSlot(cv->inst);
    if (cv->statusFlags & CRAFTST_HIDDEN)
        return 1;
    if (Viewport_Camera(cv->player)->mode != CAMMODE_COCKPIT) {
        if (isBig) {
            // scale the root node matrix (inst +0x28) in place
            HalMatrix scale;
            HalMatrix* root = ModelInst_Matrix(cv->inst);
            hal_MtxSetScale(&scale, 1.4f, 1.4f, 1.4f);
            hal_MtxMul(root, &scale, root);
        }
        Model_Draw(args->view, cv->inst, &cv->body.frame, 1.0f);
        if (!(cv->statusFlags & CRAFTST_NO_SHADOW))
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &cv->body.frame, cv->shadow);
    }
    Craft_DrawHud(0, args, &cv->body.frame);
    return 1;
}
RE_HOOK(0x00420D83, Vwing_Handler);

// 0x004205d3: one laser from locator "a_b" (sub gun & 1); cockpit offsets at 0x5ea1f8. In roll
// mode (cv+0x15c == 1) [I] the shot is first moved 0.015 along its up axis turned by `roll`
// degrees around fwd, and outside the cockpit it then skips the auto-aim. Auto-aim gain: 0.8 in
// the cockpit (0.6 in roll mode), 0.4 outside.
void __cdecl Vwing_FireLasers(VwingVars* vars, u32 gun, f32 roll, u8 flags, f32* outPos)
{
    CraftVars* cv = Player_Craft(vars->player);
    s32 fireMode = Player_Craft(vars->player)->fireMode;
    ObjFrame shot;
    Craft_GunLocator(cv, "a_b", gun & 1, &shot);
    if (Craft_InCockpit(vars->player))
        Craft_LocalToWorld(&shot.pos, ((const u8*)(RE_ADDR(0x005EA1F8))) + (gun & 1) * 0xc, cv);
    bool aim = true;
    if (fireMode == 1) {
        HalQuat q;
        HalVec3 v;
        hal_QuatFromUnitAxisAngle(&q, &shot.fwd, roll);
        hal_QuatRotateVector(&q, &shot.up, &v);
        shot.pos.x = v.x * 0.015f + shot.pos.x;
        shot.pos.y = v.y * 0.015f + shot.pos.y;
        shot.pos.z = v.z * 0.015f + shot.pos.z;
        if (!Craft_InCockpit(vars->player))
            aim = false;
    }
    if (aim && vars->aimId != -1) {
        f32 gain;
        if (Craft_InCockpit(vars->player))
            gain = fireMode == 1 ? 0.6f : 0.8f;
        else
            gain = 0.4f;
        Laser_TurnToward(&shot, &vars->aimPos, gain);
    }
    Weapon_Fire(SHOT_LASER, cv->objId, &shot, ((const void*)(RE_ADDR(0x005EA1A0))), flags, 12.5f, cv->damageScale);
    FF_PlayEffect(8, -1, -1, -1, 0);
    Craft_StoreShotPos(outPos, &shot);
}
RE_HOOK(0x004205D3, Vwing_FireLasers);
static const CraftTuning kVwingTuning = {
    .speed = 3.0f,
    .accelStep = 0.15f,
    .decelStep = 0.33333334f,
    .turnScale = 1.6f,
    .bankTurnGain = 1.5f,
    .unk_104 = 15.0f,
    .hoverHeight = 20.0f,
    .rollGain = -40.0f,
    .pitchGain = -45.0f,
    .yawGain = 50.0f,
    .bankLimit = 45.0f,
    .pitchLimit = 75.0f,
    .pitchRecoverRate = 0.75f,
    .levelRate = 1.75f,
    .hitRollKick = 20.0f,
    .rollImpulseDecay = 10.0f,
    .unk_144 = 60.0f,
    .hitPitchKick = 10.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 50.0f,
    .deadzoneX = 0.25f,
    .deadzoneY = 0.25f,
    .refireTimer = 0.0f,
    .refireDelay = 0.2f,
    .refireDelayMulti = 0.05f,
    .unk_170 = 0.0f,
    .unk_174 = 0.2f,
};

// 0x0041f990: V-wing setup: tuning, shields 150, afterburner off, flap nodes, throttle 2.25 .. 4.5.
void __cdecl Vwing_Init(VwingVars* vv, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&vv->player, player, status, CRAFT_VWING, 150);
    Craft_ApplyTuning(cv, &kVwingTuning, true);
    cv->boostTimer = 0.0f;
    vv->heat = 0.0f;
    vv->overheated = 0;
    vv->waitRelease = 0;
    vv->flapNode[0] = Craft_FindNode(cv, "f_trns_l", &vv->flapInfo[0], "vv->flap_l_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c", 147);
    vv->flapNode[1] = Craft_FindNode(cv, "f_trns_r", &vv->flapInfo[1], "vv->flap_r_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c", 149);
    vv->aimId = -1;
    Craft_InitSpeed(2.25f, 3.0f, 4.5f, 0.375f, 1.0f, 0.45f, cv);
}
RE_HOOK(0x0041F990, Vwing_Init);


// V-wing speech lines: the low byte of the level mask gives base - 0xe4 outside level 15.
static inline s32 Vwing_Line(s32 base)
{
    return g_GameInfo.level != LEVEL_CALAMARI ? base - 0xe4 : base;
}

// 0x00420d39: the gatling cools by 20 heat per second.
void __cdecl Vwing_Cool(VwingVars* vars, f32 dt)
{
    if (vars->heat > 0.0f) {
        vars->heat -= 20.0f * dt;
        if (vars->heat < 0.0f)
            vars->heat = 0.0f;
    }
}
RE_HOOK(0x00420D39, Vwing_Cool);

// Overheat lockout shared by both fire modes: true when the guns may fire.
static bool Vwing_CanFire(VwingVars* vars, f32 dt, bool say)
{
    if (!(vars->heat < 30.0f) && vars->overheated) {
        Vwing_Cool(vars, dt);
        vars->waitRelease = 1;
        if (say)
            Craft_SayOnce(Vwing_Line(0x211), SPEECH_F_SUBTITLE);
        return false;
    }
    vars->overheated = 0;
    return !vars->waitRelease;
}

// 0x0042085b: mode 0 alternates the two guns (refireDelay, no heat); mode 1 is the gatling: both
// guns at +-spin (refireDelayMulti), heats up and locks out above 100 until cooled below 30. While the
// refire timer runs nothing else of the player block runs (secondary, mode key). Action 0xf
// toggles the mode and announces the gatling.
void __cdecl Vwing_Update(VwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    if (Craft_IsPlayerControlled(cv)) {
        if (cv->refireTimer > 0.0f) {
            cv->refireTimer -= dt;
            goto aim;
        }
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE)) {
            HalVec3 shot;
            if (cv->fireMode == 1) {
                if (Vwing_CanFire(vars, dt, true)) {
                    cv->refireTimer += cv->refireDelayMulti;
                    Vwing_FireLasers(vars, 0, vars->spin, vars->shotCount % 6 == 0, &shot.x);
                    vars->shotCount++;
                    Vwing_FireLasers(vars, 1, -vars->spin, vars->shotCount % 6 == 0, &shot.x);
                    vars->shotCount++;
                    vars->spin += 800.0f * dt;
                    if (vars->spin > 360.0f)
                        vars->spin -= 360.0f;
                    vars->heat += 100.0f * dt;
                    if (vars->heat > 100.0f) {
                        vars->overheated = 1;
                        Craft_SayOnce(Vwing_Line(0x212), SPEECH_F_SUBTITLE);
                        Craft_SayOnce(Vwing_Line(0x213), SPEECH_F_SUBTITLE);
                    }
                    sndAddEmitter(NULL, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
                }
            } else if (Vwing_CanFire(vars, dt, false)) {
                cv->refireTimer += cv->refireDelay;
                Vwing_FireLasers(vars, cv->gunIndex, 0.0f, 1, &shot.x);
                cv->gunIndex ^= 1;
                sndAddEmitter(NULL, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
            }
        } else {
            Vwing_Cool(vars, dt);
            vars->waitRelease = 0;
        }
        Craft_UpdateSecondary(cv, vars->player, dt);
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE)) {
            cv->fireMode ^= 1;
            cv->gunIndex = 0;
            vars->spin = 0.0f;
            vars->shotCount = 0;
            if (Player_Craft(vars->player)->fireMode == 1)
                Craft_SayWarning(Vwing_Line(0x210), SPEECH_F_SUBTITLE | SPEECH_F_IFEMPTY);
        }
    }
aim:
    vars->aimId = (s16)Craft_FindAimTargetW(&cv->body, &vars->aimPos, (u16)vars->aimId, 10.0f, 0.987f, 12.5f);
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x0042085B, Vwing_Update);
