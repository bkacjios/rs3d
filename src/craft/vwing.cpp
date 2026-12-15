// V-wing handler (funcmap vwing.c, 0x0041f990..).
#include "simulation/craft_fire.h"
#include "simulation/craft_tuning.h"
#include "simulation/sim.h"

struct VwingVars {
    s32 player;            // +0x00
    void* flapInfo[2];     // +0x04
    void* flapNode[2];     // +0x0c
    u8 unk_14[4];
    s32 unk_18;
    u8 unk_1c;
    u8 unk_1d;
    u8 unk_1e[2];
    s16 aimId;             // +0x20 auto-aim target object, -1 none
    u8 unk_22[2];
    HalVec3 aimPos;        // +0x24
};

// 0x006461a0: 1.0 after the afterburner ran out, until the next analog throttle update
// (Craft_ThrottleFromStick holdReset, through __ftol).
#define g_VwingBurnerEnded RE_GLOBAL(0x006461A0, f32)

RE_FUNC(0x00420473, void, __cdecl, Vwing_AnimFlap, (void* node, void* info, f32 angle));
RE_FUNC(0x0040E5F2, s32, __cdecl, Craft_SayOnce, (s32 line, u16 prio));

// Speech line, with the original's quirk: only the low byte of the -1 mask is cleared, so the
// line is `base` on level 15 and base - 0xe4 everywhere else.
static s32 Vwing_LevelLine(s32 base)
{
    return (g_GameLevel != 0xf ? (s32)0xFFFFFF1C : 0) + base;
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
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            cv->boostTimer == 0.0f) {
            Craft_ThrottleFromStick(&target, &camDist, (s32)g_VwingBurnerEnded, dt);
            g_VwingBurnerEnded = 0.0f;
        }
        // The original takes hal_VecDot(first matrix column, (0,-1,0)) here and drops the result.
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) || Ctrl_IsActionDown(vars->player, ACT_BOOST) ||
            cv->boostTimer != 0.0f) {
            cv->yawGain = 50.0f;
        } else {
            target = target - 1.0f;
            camDist = camDist - 0.375f;
            cv->yawGain = 90.0f;
        }
        if (cv->boostTimer > 0.0f)
            cv->yawGain = 30.0f;
        if (target < 2.25f)
            target = 2.25f;
        if (Ctrl_IsActionDown(vars->player, ACT_BOOST) && !Ctrl_IsActionDown(vars->player, ACT_BRAKE) &&
            cv->boostTimer == 0.0f) {
            target = target + 0.45f;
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
            target = target + 1.0f;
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
                    sndAddEmitter(nullptr, &pos, &v, 20.0f, 0.0f, 0, 0x25, 0x78, 0);
                }
                Craft_SayOnce(Vwing_LevelLine(0x20f), 9);
                FF_PlayEffect(6, -1, -1, -1, 2);
                Craft_SetSFoil(0, 2, 10.8f);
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
                Craft_SayOnce(Vwing_LevelLine(0x214), 9);
        }
        Craft_UpdateEngineEffects(target, cv->speed, 1.0f, cv->boostTimer == 0.0f, target == 6.0f);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target);
    }
    Craft_Fly(cv, dt);
    Camera_UpdateCraft(vars->player, 0.375f, 0.375f, &Player_Craft(vars->player)->orient, 1.0f, dt);
    Vwing_AnimFlap(vars->flapNode[0], vars->flapInfo[0], g_CtrlAxes[cv->player][1] * 45.0f);
    Vwing_AnimFlap(vars->flapNode[1], vars->flapInfo[1], g_CtrlAxes[cv->player][1] * -45.0f);
}
RE_HOOK(0x0041FCAE, Vwing_Control);

RE_FUNC(0x0042085B, void, __cdecl, Vwing_Update, (void* vars, f32 dt));

void __cdecl Vwing_Init(VwingVars* vars, s32 player, u16 status);

// 0x00420d83: player V-wing object (vars 0x30 bytes). The common craft handler, except that
// with g_GameInfoFlags3 bit 2 the V-wing gets a bigger shadow and is drawn scaled by 1.4.
s32 __cdecl Vwing_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc normal = {
        0x30, "vwing", "vv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c", 674, 683,
        reinterpret_cast<void*>(0x005EA1F0), 0.2f, 0.15f, 1, FREE_CIFR_FIRST,
        reinterpret_cast<void (__cdecl*)(void*, s32, u16)>(Vwing_Init), reinterpret_cast<void (__cdecl*)(void*, f32)>(Vwing_Control), Vwing_Update, nullptr,
    };
    static const CraftDesc big = {
        0x30, "vwing", "vv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c", 674, 683,
        reinterpret_cast<void*>(0x005EA1F0), 0.13f, 0.26f, 0xb, FREE_CIFR_FIRST,
        reinterpret_cast<void (__cdecl*)(void*, s32, u16)>(Vwing_Init), reinterpret_cast<void (__cdecl*)(void*, f32)>(Vwing_Control), Vwing_Update, nullptr,
    };
    bool isBig = (g_GameInfoFlags3 & 2) != 0;
    if (msg != MSG_DRAW || (g_LoopFlags & 4))
        return Craft_HandleMsg(obj, msg, data, isBig ? big : normal);

    CraftVars* cv = Player_Craft(*static_cast<s32*>(obj->mem));
    void** args = reinterpret_cast<void**>(data);
    Model_ReleaseSphereSlot(cv->inst);
    if (cv->statusFlags & CRAFTST_HIDDEN)
        return 1;
    if (Viewport_Camera(cv->player)[2] != 3) {
        if (isBig) {
            // scale the root node matrix (inst +0x28) in place
            HalMatrix scale;
            HalMatrix* root = reinterpret_cast<HalMatrix*>(reinterpret_cast<u8*>(cv->inst) + 0x28);
            hal_MtxSetScale(&scale, 1.4f, 1.4f, 1.4f);
            hal_MtxMul(root, &scale, root);
        }
        Model_Draw(args[0], cv->inst, &cv->body.frame, 1.0f);
        if (!(cv->statusFlags & CRAFTST_NO_SHADOW))
            Shadow_Draw(args[2], args[0], &cv->body.frame, cv->shadow);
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
        Craft_LocalToWorld(&shot.pos, reinterpret_cast<const u8*>(0x005EA1F8) + (gun & 1) * 0xc, cv);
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
    Weapon_Fire(0, cv->objId, &shot, reinterpret_cast<const void*>(0x005EA1A0), flags, 12.5f);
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
    .unk_138 = 20.0f,
    .rollImpulseDecay = 10.0f,
    .unk_144 = 60.0f,
    .unk_148 = 10.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 50.0f,
    .deadzoneX = 0.25f,
    .deadzoneY = 0.25f,
    .refireTimer = 0.0f,
    .refireDelay = 0.2f,
    .unk_168 = 0.05f,
    .unk_170 = 0.0f,
    .unk_174 = 0.2f,
};

// 0x0041f990: V-wing setup: tuning, shields 150, afterburner off, flap nodes, throttle 2.25 .. 4.5.
void __cdecl Vwing_Init(VwingVars* vars, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&vars->player, player, status, 3, 150);
    Craft_ApplyTuning(cv, kVwingTuning);
    cv->boostTimer = 0.0f;
    vars->unk_18 = 0;
    vars->unk_1c = 0;
    vars->unk_1d = 0;
    vars->flapNode[0] = Craft_FindNode(cv, "f_trns_l", &vars->flapInfo[0], "vv->flap_l_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c", 147);
    vars->flapNode[1] = Craft_FindNode(cv, "f_trns_r", &vars->flapInfo[1], "vv->flap_r_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\vwing.c", 149);
    vars->aimId = -1;
    Craft_InitSpeed(2.25f, 3.0f, 4.5f, 0.375f, 1.0f, 0.45f, cv);
}
RE_HOOK(0x0041F990, Vwing_Init);
