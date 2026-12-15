// Snowspeeder handler (funcmap speeder.c, 0x0041a4b0..).
#include "simulation/craft_fire.h"
#include "simulation/craft_tuning.h"
#include "simulation/sim.h"

struct SpeederVars {
    s32 player;            // +0x00
    f32 brakeT[2];         // +0x04 left/right air brake travel, 0 .. 0.5 s
    void* flapNode[4];     // +0x0c air brakes left/right, then the two tail flaps
    void* flapInfo[4];     // +0x1c
    u8 towing;             // +0x2c the tow cable is out (hooked or flying back)
    u8 slow;               // +0x2d the cable is hooked on a walker leg: every speed limit is halved
    u8 wrapSaid;           // +0x2e "keep going" line given for this tow
    u8 cablesLeft;         // +0x2f tow cable shots left, 0xff unlimited (the default)
    // +0x30..+0xf0: tow cable state handed to TowCable_Update; starts with the anchor point on
    // the leg (TowCable_FindNearestLeg) and has the anchor velocity at +0x54.
    HalVec3 anchor;        // +0x30
    u8 tow_3c[0x18];
    HalVec3 anchorVel;     // +0x54
    u8 tow_60[0x90];
    u16 legId;             // +0xf0 walker the cable is (or would be) hooked on, 0xffff none
    u16 pad_f2;
    u32 legCorner;         // +0xf4 TowCable_FindNearestLeg [I]
    f32 wrapTime;          // +0xf8 time spent after the third lap
    HalVec3 attachPos;     // +0xfc craft position when the cable hooked
    u8 cableFlags[2];      // +0x108 TowCable_Attach / TowCable_CheckWrap
    u8 laps;               // +0x10a laps around the legs
    u8 pad_10b;
    u16 aimId;             // +0x10c auto-aim target, 0xffff none
    u16 pad_10e;
    HalVec3 aimPos;        // +0x110
    u8 secondaryLatch;     // +0x11c the secondary button was down last frame
    u8 pad_11d[3];
};
static_assert(sizeof(SpeederVars) == 0x120, "SpeederVars size");

enum {
    ACT_AIRBRAKE_L = 10,   // [I] left air brake: hard turn
    ACT_AIRBRAKE_R = 11,
};

RE_FUNC(0x0041B57B, void, __cdecl, Speeder_AnimFlap, (void* mtx, void* info, f32 angle));

// Every flap node hands its local matrix (+0x1c) to Speeder_AnimFlap.
static inline void Speeder_Flap(SpeederVars* vars, int i, f32 angle)
{
    Speeder_AnimFlap(Node_Matrix(vars->flapNode[i]), vars->flapInfo[i], angle);
}

// Open one air brake further (clamped to 0.5 s of travel) / close it.
static inline void Speeder_BrakeOpen(SpeederVars* vars, int side, f32 dt)
{
    vars->brakeT[side] = vars->brakeT[side] + dt;
    if (vars->brakeT[side] > 0.5f)
        vars->brakeT[side] = 0.5f;
}
static inline void Speeder_BrakeClose(SpeederVars* vars, int side, f32 dt)
{
    vars->brakeT[side] = vars->brakeT[side] - dt;
    if (vars->brakeT[side] < 0.0f)
        vars->brakeT[side] = 0.0f;
}

// 0x0041a9c4: speeder throttle and air brakes. Speeds: min 1.875, cruise 2.625, max 3.5625
// (all halved in slow mode). Holding one air brake drops the target to a third of the way from
// min to cruise and, when the craft banks the matching way, turns with yaw gain 60 (120 with the
// GameInfo bit). The brake key opens both. The tail flaps follow the turn axis as 1 - cos.
void __cdecl Speeder_Control(SpeederVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    s32 yawMul = 1;
    f32 camDist = 0.046875f;

    if (!(Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER)) {
        for (int i = 0; i < 4; i++)
            Speeder_Flap(vars, i, 0.0f);
    } else {
        const f32 minSpeed = vars->slow ? 0.9375f : 1.875f;
        const f32 cruise = vars->slow ? 1.3125f : 2.625f;
        const f32 maxSpeed = vars->slow ? 1.78125f : 3.5625f;
        f32 target = cv->targetSpeed;
        // right wing raised: the right axis of the craft points up (world y points down)
        HalMatrix* m = &Player_Craft(cv->player)->orient;
        HalVec3 right = {m->m[0], m->m[3], m->m[6]};
        HalVec3 up = {0.0f, -1.0f, 0.0f};
        bool rightWingUp = hal_VecDot(&right, &up) > 0.0f;
        cv->yawGain = 35.0f;

        if (Craft_GetBoostState() > 0 &&
            (!Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) || !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R)) &&
            !Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            if (!Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R))
                Craft_ThrottleFromStick(&target, &camDist, 0, dt);
            else if (g_GameInfoFlags3 & 0x20000000)
                yawMul = 2;
        }
        if (Craft_GetBoostState() < 0 && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) &&
            !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R) && !Ctrl_IsActionDown(vars->player, ACT_BRAKE) &&
            !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            // analog brake: both air brakes open
            Craft_ThrottleFromStick(&target, &camDist, 0, dt);
            Speeder_BrakeOpen(vars, 0, dt);
            Speeder_BrakeOpen(vars, 1, dt);
        } else if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE)) {
            if (!Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R)) {
                Speeder_BrakeClose(vars, 0, dt);
                cv->yawGain = 35.0f;
                Speeder_BrakeClose(vars, 1, dt);
            } else {
                if (!Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L)) {
                    Speeder_BrakeClose(vars, 0, dt);
                    cv->yawGain = 35.0f;
                } else {
                    target = (cruise - minSpeed) / 3.0f + minSpeed;
                    camDist = camDist - 0.09375f;
                    Speeder_BrakeOpen(vars, 0, dt);
                    if (rightWingUp && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R))
                        cv->yawGain = (f32)yawMul * 60.0f;
                }
                if (!Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R)) {
                    Speeder_BrakeClose(vars, 1, dt);
                } else {
                    target = (cruise - minSpeed) / 3.0f + minSpeed;
                    camDist = camDist - 0.09375f;
                    Speeder_BrakeOpen(vars, 1, dt);
                    if (!rightWingUp && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L))
                        cv->yawGain = (f32)yawMul * 60.0f;
                }
                if (Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) && Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R))
                    target = minSpeed;
            }
        } else {
            target = minSpeed;
            camDist = camDist - 0.09375f;
            Speeder_BrakeOpen(vars, 0, dt);
            camDist = camDist - 0.09375f;
            Speeder_BrakeOpen(vars, 1, dt);
        }
        Speeder_Flap(vars, 0, vars->brakeT[0] / 0.5f * -90.0f);
        Speeder_Flap(vars, 1, vars->brakeT[1] / 0.5f * -90.0f);

        if (!Ctrl_IsActionDown(vars->player, ACT_LOOK)) {
            f32 turn = g_CtrlAxes[vars->player][1];
            if (turn >= 0.0f) {
                turn = (f32)(1.0 - crt_cos((double)(turn * 1.5707964f)));
                Speeder_Flap(vars, 2, 0.0f);
                Speeder_Flap(vars, 3, turn * 45.0f);
            } else {
                double c = crt_cos((double)(-turn * 1.5707964f));
                Speeder_Flap(vars, 2, (f32)((1.0 - c) * 45.0));
                Speeder_Flap(vars, 3, 0.0f);
            }
        } else {
            Speeder_Flap(vars, 2, 0.0f);
            Speeder_Flap(vars, 3, 0.0f);
        }

        if (Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = maxSpeed;
            camDist = camDist + 0.1875f;
        }
        if (Craft_GetBoostState() >= 0 && !Ctrl_IsActionDown(vars->player, ACT_BRAKE) &&
            !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_R) && !Ctrl_IsActionDown(vars->player, ACT_AIRBRAKE_L) &&
            !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            if (cv->speed < cruise)
                target = cruise;
        }
        if (target < minSpeed)
            target = minSpeed;
        if (target > maxSpeed)
            target = maxSpeed;
        Craft_UpdateEngineEffects(target, cv->speed, 1.0f, 1, 0);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target);
    }
    Craft_Fly(cv, dt);
    Camera_UpdateCraft(vars->player, 0.046875f, 0.046875f, &Player_Craft(vars->player)->orient,
                       vars->slow ? 0.75f : 1.0f, dt);
}
RE_HOOK(0x0041A9C4, Speeder_Control);

void __cdecl Speeder_Init(SpeederVars* vars, s32 player, u16 status);
void __cdecl Speeder_Update(SpeederVars* vars, f32 dt);
// Tow cable (speeder.c): one cable, owned by the speeder object.
RE_FUNC(0x0041D560, void*, __cdecl, TowCable_Create, (void));
RE_FUNC(0x0041E5F0, void, __cdecl, TowCable_Free, (void));
RE_FUNC(0x0041D6C0, void, __cdecl, TowCable_Update, (ObjFrame* hook, HalVec3* state, f32 dt));
RE_FUNC(0x0041E12E, void, __cdecl, TowCable_Draw, (void* drawArgs));
// Moves the cable from state 3 to 4 when `target` is the object
// it is wrapped around, and returns the old state. [I]
RE_FUNC(0x0041E319, s32, __cdecl, TowCable_CheckTarget, (void* target));

// 0x0064aea8: set by the camera code while it follows another object (the tow-cable view):
// the speeder then only runs its cable. [I]
#define g_CameraTracking RE_GLOBAL(0x0064AEA8, u8)
// 0x00646190: the speeder vars, also kept in a global
#define g_SpeederVars    RE_GLOBAL(0x00646190, SpeederVars*)

// Message 9 carries a record with an object class at +0x18 and the object at +4. [I]
static void Speeder_OnMsg9(u8* data)
{
    if ((s8)data[0x18] == 0xe)
        TowCable_CheckTarget(*reinterpret_cast<void**>(data + 4));
}

// 0x0041c0b8: player snowspeeder object (vars 0x120 bytes, also in g_SpeederVars). The common
// craft handler plus the tow cable; while g_CameraTracking is set only the cable is simulated.
s32 __cdecl Speeder_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0x120, "snowspeeder", "sv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\speeder.c", 911, 920,
        reinterpret_cast<void*>(0x00646198), 0.125f, 0.125f, 4, FREE_CIFR_FIRST,
        reinterpret_cast<void (__cdecl*)(void*, s32, u16)>(Speeder_Init), reinterpret_cast<void (__cdecl*)(void*, f32)>(Speeder_Control), reinterpret_cast<void (__cdecl*)(void*, f32)>(Speeder_Update), nullptr,
    };
    SpeederVars* vars = static_cast<SpeederVars*>(obj->mem);

    if (g_CameraTracking != 0) {
        CraftVars* cv;
        switch (msg) {
        case MSG_DESTROY:
            cv = Player_Craft(vars->player);
            Craft_FreeAttached(cv);
            gsys_free(cv->shadow);
            Model_FreeInst(cv->inst);
            Secondary_Free();
            Trails_Free(0);
            TowCable_Free();
            break;
        case MSG_UPDATE: {
            cv = Player_Craft(vars->player);
            ObjFrame hook;
            Model_GetLocator(cv->inst, const_cast<char*>("scnd"), 0, &hook, nullptr, 0);
            TowCable_Update(&hook, &vars->anchor, *data);
            Craft_UpdateTrails(0, *data);
            break;
        }
        case MSG_DRAW:
            cv = Player_Craft(vars->player);
            Model_ReleaseSphereSlot(cv->inst);
            TowCable_Draw(data);
            break;
        case 9:
            Speeder_OnMsg9(reinterpret_cast<u8*>(data));
            break;
        }
        return 1;
    }
    if (msg != MSG_DESTROY && (g_LoopFlags & 4))
        return 1;
    switch (msg) {
    case MSG_CREATE:
        vars = static_cast<SpeederVars*>(Craft_HandleCreate(obj, data, d));
        g_SpeederVars = vars;
        // Craft_HandleCreateTail with the cable created between the weapons and the trails
        {
            CraftVars* cv = Player_Craft((s32)data[0]);
            cv->secondaryType = Secondary_SetupFromProfile(0);
            TowCable_Create();
            Trails_Create(cv, 0, d.trailParams);
            List_Insert(g_ObjListIds[1], obj);
            List_Insert(g_ObjListIds[0xe], obj);
            cv->shadow = Shadow_Create(d.shadowW, d.shadowL, d.shadowType);
            u16 soundParams[2] = {obj->id, cv->craftType};
            Obj_Create(reinterpret_cast<void*>(EngineSound_Handler), soundParams, 1, 100);
            Obj_Create(reinterpret_cast<void*>(Glow_Handler), &obj->id, 1, 100);
        }
        break;
    case MSG_DESTROY:
        Craft_HandleDestroy(Player_Craft(vars->player), FREE_CIFR_FIRST);
        TowCable_Free();
        break;
    case MSG_DRAW: {
        CraftVars* cv = Player_Craft(vars->player);
        if (!(cv->statusFlags & CRAFTST_HIDDEN)) {
            Craft_HandleDraw(cv, reinterpret_cast<void**>(data));
            TowCable_Draw(data);
        } else {
            Model_ReleaseSphereSlot(cv->inst);
        }
        break;
    }
    case 9:
        Speeder_OnMsg9(reinterpret_cast<u8*>(data));
        break;
    default:
        return Craft_HandleMsg(obj, msg, data, d);
    }
    return 1;
}
RE_HOOK(0x0041C0B8, Speeder_Handler);

// Turns the shot toward the speeder's aim point. [I]
RE_FUNC(0x0041B90A, void, __cdecl, Speeder_AimDir, (SpeederVars* vars, ObjFrame* shot));

// 0x0041b6cf: both lasers (locator "ab", sub 0 and 1). Cockpit view: the cockpit offsets
// (0x5e9be0, 0x5e9bec) and Speeder_AimDir. The gun sound plays between the two muzzles.
void __cdecl Speeder_FireLasers(SpeederVars* vars, CraftVars* cv)
{
    ObjFrame shot;
    HalMatrix mtx;
    HalVec3 mid;
    const void* params = reinterpret_cast<const void*>(0x005E9BD0);
    if (Craft_InCockpit(cv->player)) {
        Model_GetLocator(cv->inst, const_cast<char*>("ab"), 0, &shot, &mtx, 0);
        Craft_LocalToWorld(&shot.pos, reinterpret_cast<const void*>(0x005E9BE0), cv);
        Speeder_AimDir(vars, &shot);
        Weapon_Fire(0, cv->objId, &shot, params, 1, 12.5f, cv->damageScale);
        mid = shot.pos;
        Model_GetLocator(cv->inst, const_cast<char*>("ab"), 1, &shot, &mtx, 1);
        Craft_LocalToWorld(&shot.pos, reinterpret_cast<const void*>(0x005E9BEC), cv);
        Speeder_AimDir(vars, &shot);
        Weapon_Fire(0, cv->objId, &shot, params, 1, 12.5f, cv->damageScale);
    } else {
        Model_GetLocator(cv->inst, const_cast<char*>("ab"), 0, &shot, &mtx, 0);
        Weapon_Fire(0, cv->objId, &shot, params, 1, 12.5f, cv->damageScale);
        mid = shot.pos;
        Model_GetLocator(cv->inst, const_cast<char*>("ab"), 1, &shot, &mtx, 1);
        Weapon_Fire(0, cv->objId, &shot, params, 1, 12.5f, cv->damageScale);
    }
    FF_PlayEffect(8, -1, -1, -1, 0);
    mid.x = (shot.pos.x + mid.x) * 0.5f;
    mid.y = (shot.pos.y + mid.y) * 0.5f;
    mid.z = (shot.pos.z + mid.z) * 0.5f;
    sndAddEmitter(nullptr, &mid, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
}
RE_HOOK(0x0041B6CF, Speeder_FireLasers);

static const CraftTuning kSpeederTuning = {
    .turnScale = 1.4f,
    .bankTurnGain = 1.8f,
    .unk_104 = 15.0f,
    .hoverHeight = 10.0f,
    .rollGain = -40.0f,
    .pitchGain = -40.0f,
    .yawGain = 35.0f,
    .bankLimit = 35.0f,
    .pitchLimit = 35.0f,
    .pitchRecoverRate = 0.75f,
    .levelRate = 3.0f,
    .hitRollKick = 20.0f,
    .rollImpulseDecay = 10.0f,
    .unk_144 = 60.0f,
    .hitPitchKick = 10.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 40.0f,
    .deadzoneX = 0.2f,
    .deadzoneY = 0.15f,
    .refireTimer = 0.0f,
    .refireDelay = 0.137f,
    .unk_168 = 0.0f,
    .unk_170 = 0.0f,
    .unk_174 = 0.0f,
};

RE_FUNC(0x0041D61F, void, __cdecl, TowCable_Reset, (void));
#define g_PlayerCheatFlags RE_ARRAY(0x0070423C, u32)   // GameInfo.cheatFlags, one per player

// Speeds of the two speeder modes; Init reads `slow` before it clears it.
static inline f32 Speeder_Pick(const SpeederVars* vars, f32 normal, f32 slow)
{
    return vars->slow ? slow : normal;
}

// 0x0041a4b0: snowspeeder setup: shields 150, speed 2.625 (accel/decel = max / 30), the air brake
// and tail flap nodes, tow cable reset, throttle 1.875 .. 3.5625.
void __cdecl Speeder_Init(SpeederVars* vars, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&vars->player, player, status, 4, 150);
    cv->speed = Speeder_Pick(vars, 2.625f, 1.3125f);
    cv->targetSpeed = Speeder_Pick(vars, 2.625f, 1.3125f);
    cv->accelStep = (f32)((double)Speeder_Pick(vars, 3.5625f, 1.78125f) / 10.0 / 3.0);
    cv->decelStep = (f32)((double)Speeder_Pick(vars, 3.5625f, 1.78125f) / 10.0 / 3.0);
    Craft_ApplyTuning(cv, kSpeederTuning, false);
    cv->unk_10c = 1.0f;
    g_PlayerCheatFlags[player] &= ~0x2000000u;
    vars->brakeT[0] = 0.0f;
    vars->brakeT[1] = 0.0f;
    const char* file = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\speeder.c";
    vars->flapNode[0] = Craft_FindNode(cv, "botrns_l", &vars->flapInfo[0], "sv->flap_a != NULL", file, 147);
    vars->flapNode[1] = Craft_FindNode(cv, "botrns_r", &vars->flapInfo[1], "sv->flap_b != NULL", file, 149);
    vars->flapNode[2] = Craft_FindNode(cv, "uptrns_l", &vars->flapInfo[2], "sv->flap_c != NULL", file, 151);
    vars->flapNode[3] = Craft_FindNode(cv, "uptrns_r", &vars->flapInfo[3], "sv->flap_d != NULL", file, 153);
    *reinterpret_cast<u32*>(cv->unk_194) = 4;
    TowCable_Reset();
    vars->towing = 0;
    vars->slow = 0;
    vars->secondaryLatch = 0;
    vars->cablesLeft = 0xff;
    g_CameraTracking = 0;
    vars->aimId = 0xffff;
    Craft_InitSpeed(Speeder_Pick(vars, 1.875f, 0.9375f), Speeder_Pick(vars, 2.625f, 1.3125f),
                    Speeder_Pick(vars, 3.5625f, 1.78125f), 0.09375f, Speeder_Pick(vars, 3.5625f, 1.78125f) / 10.0f,
                    Speeder_Pick(vars, 3.5625f, 1.78125f) / 10.0f, cv);
}
RE_HOOK(0x0041A4B0, Speeder_Init);

// ---------------------------------------------------------------------------------------------
// 0x0041ba07: speeder weapons and the tow cable

RE_FUNC(0x0048CE80, u16, __cdecl, TowCable_FindNearestLeg, (f32 maxDist, f32* outDist, HalVec3* outAnchor, u32* outCorner));
RE_FUNC(0x0041D634, void, __cdecl, TowCable_Attach, (ObjFrame* frame, f32* anchor, u8* flags));
RE_FUNC(0x0041E33C, u8, __cdecl, TowCable_IsIdle, (void));
RE_FUNC(0x0041E2C3, void, __cdecl, TowCable_Release, (void));
RE_FUNC(0x0041E2EE, void, __cdecl, TowCable_Wrap, (void));
RE_FUNC(0x0041D6B6, void*, __cdecl, TowCable_GetTarget, (void));
// Laps of the cable around the legs: nonzero while the tow holds. [I]
RE_FUNC(0x0041E377, u8, __cdecl, TowCable_CheckWrap, (ObjBody* body, u8* flags, HalVec3* anchor, f32 radius, u8* laps));
RE_FUNC(0x0040E5B0, void, __cdecl, Craft_SayWarning, (s32 line, u16 prio));
RE_FUNC(0x0040E6B7, void, __cdecl, Craft_ResetSayOnce, (s32 line));
RE_FUNC(0x00463AA8, void, __cdecl, Camera_TrackObject, (s32 vp, u16 target));
RE_FUNC(0x004638EB, void, __cdecl, Camera_UpdateTowView, (s32 vp, f32 dt));
RE_FUNC(0x0045DE4D, void, __cdecl, Camera_SetMode, (s32 vp, s32 mode, s32 arg));
RE_FUNC(0x00463A47, void, __cdecl, Camera_StartTowCutscene, (s32 vp));

// Message 9 record sent to the walker: kind at +0x18 (0xc hooked, 0xd released, 0xe tripped).
struct TowMsg {
    u16 objId;          // +0x00 kind 0xe: the speeder
    u16 pad;
    void* target;       // +0x04 kind 0xe: TowCable_GetTarget()
    u8 unk_08[0x10];
    u8 kind;            // +0x18
    u8 pad_19[3];
};

// Pilot lines (level 15 has its own pilot, see Craft_ResetGlobals)
static inline s32 Speeder_Line(s32 normal, s32 level15)
{
    return g_GameLevel != 15 ? normal : level15;
}

// Lasers on ACT_FIRE; the tow cable on ACT_SECONDARY:
//  - While no cable is out, the "tow cable ready" line plays when a walker leg is within 2.5.
//  - A press with a leg in reach and within 1.5 in height hooks the cable (one of cablesLeft,
//    message 9 kind 0xc to the walker, camera follows the walker). A press while towing, or
//    the cable slipping (TowCable_CheckWrap fails, or the height differs by more than 2.6),
//    releases it (kind 0xd).
//  - After the third lap, 0.5 s more trips the walker (kind 0xe, tow cutscene).
// Then the secondary state machine (button never held: it only keeps the gauges running), the
// auto-aim target and the wing-tip trails.
void __cdecl Speeder_Update(SpeederVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    TowMsg msg = {};    // only the fields named here are set in the original
    if (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) {
        if (!(cv->refireTimer > 0.0f)) {
            if (Ctrl_IsActionDown(vars->player, ACT_FIRE)) {
                cv->refireTimer = cv->refireTimer + cv->refireDelay;
                // The original also pushes refireDelay as an unread third argument.
                Speeder_FireLasers(vars, cv);
            }
        } else {
            cv->refireTimer = cv->refireTimer - dt;
        }
        ObjFrame hook;
        Model_GetLocator(cv->inst, const_cast<char*>("scnd"), 0, &hook, nullptr, 0);
        f32 dist;
        if (!vars->towing && !(g_WarningTimer > 0.0f)) {
            vars->legId = TowCable_FindNearestLeg(2.5f, &dist, &vars->anchor, &vars->legCorner);
            if (vars->legId != 0xffff)
                Craft_SayOnce(Speeder_Line(0x125, 0x209), 9);
            else
                Craft_ResetSayOnce(Speeder_Line(0x125, 0x209));
        }

        bool release = false;
        if (Ctrl_IsActionDown(vars->player, ACT_SECONDARY)) {
            if (!vars->secondaryLatch) {
                vars->secondaryLatch = 1;
                if (!vars->towing && TowCable_IsIdle()) {
                    if (vars->cablesLeft) {
                        vars->legId = TowCable_FindNearestLeg(2.5f, &dist, &vars->anchor, &vars->legCorner);
                        if (vars->legId != 0xffff) {
                            if (!(crt_fabs(vars->anchor.y - cv->body.frame.pos.y) > 1.5)) {
                                TowCable_Attach(&hook, nullptr, vars->cableFlags);
                                vars->towing = 1;
                                vars->slow = 1;
                                vars->wrapSaid = 0;
                                vars->wrapTime = 0.0f;
                                vars->laps = 0;
                                vars->attachPos = cv->body.frame.pos;
                                sndAddEmitter(nullptr, &vars->anchor, &vars->anchorVel, 20.0f, 0.2f, 0, 0x6a, 0x78, 0x3c);
                                FF_PlayEffect(9, -1, -1, -1, 2);
                                Camera_TrackObject(cv->player, vars->legId);
                                msg.kind = 0xc;
                                msg_SendToList(vars->legId, 9, &msg);
                                if (vars->cablesLeft != 0xff)
                                    vars->cablesLeft--;
                            } else {
                                vars->slow = 0;
                            }
                        } else {
                            vars->slow = 0;
                        }
                        // sic: the "empty" click also plays after a successful shot
                        sndFXStart(0x67, 0x5a, 0xff);
                    } else {
                        sndFXStart(0x67, 0x5a, 0xff);
                    }
                } else if (vars->towing) {
                    release = true;
                }
            }
        } else {
            vars->secondaryLatch = 0;
        }

        // The original jumps back here after a release caused by the cable slipping, so the
        // cable then gets a second TowCable_Update in the same frame.
        for (;;) {
            if (release) {
                if (vars->slow) {
                    msg.kind = 0xd;
                    msg_SendToList(vars->legId, 9, &msg);
                    FF_PlayEffect(10, -1, -1, -1, 2);
                }
                TowCable_Release();
                vars->towing = 0;
                vars->slow = 0;
                Camera_SetMode(cv->player, cv->cameraMode, 1);
                g_LoopFlags &= ~0x100u;
                release = false;
            }
            if (vars->towing)
                Camera_UpdateTowView(cv->player, dt);
            TowCable_Update(&hook, &vars->anchor, dt);
            if (!vars->slow)
                break;
            if (!TowCable_CheckWrap(&cv->body, vars->cableFlags, &vars->anchor, 3.2f, &vars->laps) ||
                crt_fabs(vars->attachPos.y - cv->body.frame.pos.y) > 2.6) {
                release = true;
                continue;
            }
            if (vars->laps >= 3)
                vars->wrapTime = vars->wrapTime + dt;
            if (vars->laps == 2 && !vars->wrapSaid) {
                vars->wrapSaid = 1;
                Craft_SayWarning(Speeder_Line(0x12a, 0x20e), 9);
            }
            if (vars->wrapTime > 0.5f) {
                msg.kind = 0xe;
                msg.objId = cv->objId;
                msg.target = TowCable_GetTarget();
                msg_SendToList(vars->legId, 9, &msg);
                TowCable_Wrap();
                vars->towing = 0;
                vars->slow = 0;
                // Both branches say the same line.
                if ((crt_rand() & 7) == 0)
                    Craft_SayWarning(Speeder_Line(0x128, 0x20c), 9);
                else
                    Craft_SayWarning(Speeder_Line(0x128, 0x20c), 9);
                FF_PlayEffect(10, -1, -1, -1, 2);
                Camera_StartTowCutscene(cv->player);
                g_LoopFlags &= ~0x100u;
            }
            break;
        }
    }
    u16 target;
    Secondary_Update(0, dt, &cv->body, cv->inst, 0, &target, cv->objId);
    target = Craft_FindAimTargetW(&cv->body, &vars->aimPos, vars->aimId, 10.0f, 0.987f, 12.5f);
    if (target != 0xffff)
        vars->aimId = target;
    else
        vars->aimId = 0xffff;
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x0041BA07, Speeder_Update);
