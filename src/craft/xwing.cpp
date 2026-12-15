// X-wing handler (funcmap xwing.c, 0x0042445a..0x00425a7f).
#include "simulation/craft_fire.h"
#include "simulation/craft_tuning.h"
#include "simulation/sim.h"

// Per-craft vars of the X-wing callbacks.
struct XwingVars {
    s32 player;            // +0x00
    f32 foilT;             // +0x04 S-foil travel: 0 = open (attack), 1 = closed (cruise)
    s32 foilsClosed;       // +0x08 set when the travel reaches 1, cleared when it reaches 0
    void* foilNode[2];     // +0x0c wing nodes, rotated by -/+ (1 - foilT) * 10 degrees of roll
    f32 speedScale;        // +0x14 1.0 open .. 1.5 closed; scales the throttle limits and the zoom
    u8 blockedSaid;        // +0x18 "S-foils closed" warning given for this trigger press
    u8 secGun;             // +0x19 secondary launcher, toggled per shot
    s16 aimId;             // +0x1a auto-aim target object, -1 none
    HalVec3 aimPos;        // +0x1c
};

// 0x006461c8: 1.0 after the S-foils opened, until the next analog throttle update (passed to
// Craft_ThrottleFromStick as holdReset, through __ftol).
#define g_XwingFoilsOpened RE_GLOBAL(0x006461C8, f32)

// 0x004247e1: throttle (scaled by the S-foil state), S-foil toggle on ACT_SPECIAL, Craft_Fly,
// chase camera. Brake and hard bank (ACT_VIEW) both take 0.1875 off the target per frame; the
// boost hold time adds to it. Limits: 2.25 .. 3.75 x speedScale; with the S-foils moving the
// target is pinned at the maximum. Cruise creep goes up to 2.625 x speedScale.
void __cdecl Xwing_Control(XwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);

    if (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) {
        f32 target = cv->targetSpeed;
        f32 camDist = 0.28125f;
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            vars->foilsClosed == 0) {
            Craft_ThrottleFromStick(&target, &camDist, (s32)g_XwingFoilsOpened, dt);
            g_XwingFoilsOpened = 0.0f;
        }
        if (Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target - 0.1875f;
            camDist = camDist - 0.375f;
        }
        if (!Ctrl_IsActionDown(vars->player, ACT_VIEW) || (g_PlayerCtrlFlags[vars->player] & CTRLF_ALT_MODE)) {
            cv->bankLimit = 60.0f;
        } else {
            // hard bank: steeper bank, slows down like the brake
            cv->bankLimit = 85.0f;
            target = target - 0.1875f;
            camDist = camDist - 0.375f;
        }
        if (target < 2.25f * vars->speedScale)
            target = 2.25f * vars->speedScale;
        target = Ctrl_GetActionHeldTime(vars->player, ACT_BOOST) / 1.0f * 0.1875f + target;
        // The original reads the boost hold time a second time into a clamped local it never uses.
        Ctrl_GetActionHeldTime(vars->player, ACT_BOOST);

        if (((Craft_GetBoostState() > 0 && !Ctrl_IsActionDown(vars->player, ACT_BRAKE)) ||
             Ctrl_IsActionDown(vars->player, ACT_BOOST)) &&
            Craft_IsBoosting((u8)vars->player)) {
            if (Craft_GetSFoil(0) == 0)
                Craft_SetSFoil(0, 1, 0.0f);
        } else if (Craft_GetSFoil(0) == 1 && Craft_GetSFoilTime(0) == 0.0f) {
            Craft_SetSFoil(0, 1, 0.5f);
        }
        if (!Ctrl_IsAxisActive(0, 2) && !Ctrl_IsAxisActive(1, 2) &&
            !Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            cv->speed < 2.625f) {
            target = target + 0.1875f;
            if (target > 2.625f * vars->speedScale)
                target = 2.625f * vars->speedScale;
        }
        if (vars->foilT != 0.0f)
            target = 3.75f * vars->speedScale;
        if (target > 3.75f * vars->speedScale)
            target = 3.75f * vars->speedScale;
        if (camDist < 0.0f)
            camDist = 0.0f;
        if (cv->speed >= 3.75f * vars->speedScale)
            camDist = 0.0f;
        Craft_UpdateEngineEffects(target, cv->speed, vars->speedScale, vars->foilsClosed == 0,
                                  vars->foilT > 0.0f);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target);

        // S-foils: ACT_SPECIAL starts the travel from either end; it runs over 1 s.
        if (vars->foilsClosed == 0) {
            if (vars->foilT == 0.0f) {
                if (Ctrl_IsActionDown(vars->player, ACT_SPECIAL)) {
                    Craft_PlayFoilSound(cv, vars->player, 0x4d, 0x20);
                    vars->foilT = vars->foilT + dt;
                    sndAddEmitter(nullptr, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.4f, 0, 0x25, 0x7a, 0);
                    FF_PlayEffect(3, -1, -1, -1, 2);
                    Craft_SetSFoil(0, 2, 1.5f);
                }
            } else {
                vars->foilT = vars->foilT + dt;
                if (vars->foilT > 1.0f) {
                    vars->foilT = 1.0f;
                    vars->foilsClosed = 1;
                    cv->turnScale = 1.2800001f;
                }
            }
        } else if (vars->foilT == 1.0f) {
            // brake also opens the S-foils
            if (Ctrl_IsActionDown(vars->player, ACT_SPECIAL) || Ctrl_IsActionDown(vars->player, ACT_BRAKE)) {
                Craft_PlayFoilSound(cv, vars->player, 0x37, 0x1f);
                vars->foilT = vars->foilT - dt;
                FF_PlayEffect(4, -1, -1, -1, 2);
            }
        } else {
            vars->foilT = vars->foilT - dt;
            if (vars->foilT < 0.0f) {
                vars->foilT = 0.0f;
                vars->foilsClosed = 0;
                cv->turnScale = 1.6f;
                g_XwingFoilsOpened = 1.0f;
            }
        }
        vars->speedScale = vars->foilT * 0.5f + 1.0f;
        f32 angle = (1.0f - vars->foilT) * 10.0f;
        Mtx_SetEulerRot(Node_Matrix(vars->foilNode[0]), 0.0f, 0.0f, -angle);
        Mtx_SetEulerRot(Node_Matrix(vars->foilNode[1]), 0.0f, 0.0f, angle);
    }
    Craft_Fly(cv, dt);
    // The original computes a speed-based zoom here and overwrites it with speedScale.
    Camera_UpdateCraft(vars->player, 0.28125f, 0.28125f, &Player_Craft(vars->player)->orient,
                       vars->speedScale, dt);
}
RE_HOOK(0x004247E1, Xwing_Control);

// Per-player copies of the S-foil state read by Craft_IsBoosting.
#define g_XwingFoilsClosed RE_ARRAY(0x006461A8, s32)
#define g_XwingFoilT       RE_ARRAY(0x006461B8, f32)

void __cdecl Xwing_FireLasers(XwingVars* vars, u32 gun, f32* outPos);

// 0x00425170: lasers only with the S-foils open (closed: one "S-foils" speech warning per trigger
// press once they are 95% closed). Modes: 0 one gun at a time (sound 2 at the shot), 1 pairs
// (unk_168, sound 3), 2 all four (unk_168 * 1.5, sound 4); action 0xf cycles them. The
// secondary alternates two launchers. Auto-aim reaches 16 in the cockpit, 9 outside.
void __cdecl Xwing_Update(XwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    if (Craft_IsPlayerControlled(cv)) {
        g_XwingFoilsClosed[vars->player] = vars->foilsClosed;
        g_XwingFoilT[vars->player] = vars->foilT;
        if (cv->refireTimer > 0.0f) {
            cv->refireTimer -= dt;
        } else if (Ctrl_IsActionDown(vars->player, ACT_FIRE)) {
            if (vars->foilsClosed == 1) {
                if (!vars->blockedSaid) {
                    vars->blockedSaid = 1;
                    if (vars->foilT > 0.95f)
                        Craft_SayOnce((g_GameLevel != 0xf ? (s32)0xFFFFFEA8 : 0) + 0x28c, 9);
                }
            } else if (cv->fireMode == 1) {
                cv->refireTimer += cv->unk_168;
                Xwing_FireLasers(vars, cv->gunIndex, nullptr);
                Xwing_FireLasers(vars, cv->gunIndex + 1, nullptr);
                cv->gunIndex ^= 2;
                sndAddEmitter(nullptr, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.2f, 0, 3, 0x5a, 0x28);
            } else if (cv->fireMode == 2) {
                cv->refireTimer = (f32)(cv->refireTimer + cv->unk_168 * 1.5);
                Xwing_FireLasers(vars, 0, nullptr);
                Xwing_FireLasers(vars, 1, nullptr);
                Xwing_FireLasers(vars, 2, nullptr);
                Xwing_FireLasers(vars, 3, nullptr);
                sndAddEmitter(nullptr, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.2f, 0, 4, 0x5a, 0x28);
            } else {
                HalVec3 shot;
                cv->refireTimer += cv->refireDelay;
                Xwing_FireLasers(vars, cv->gunIndex, &shot.x);
                cv->gunIndex = (cv->gunIndex + 1) & 3;
                sndAddEmitter(nullptr, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
            }
        } else {
            vars->blockedSaid = 0;
        }
        u16 target;
        if (Secondary_Update(0, dt, &cv->body, cv->inst, Ctrl_IsActionDown(vars->player, ACT_SECONDARY), &target,
                               cv->objId)) {
            Secondary_Fire(0, cv->objId, &cv->body, cv->inst, cv->secondaryType, vars->secGun, target);
            vars->secGun ^= 1;
            FF_PlayEffect(9, -1, -1, -1, 0);
        }
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE)) {
            if (++cv->fireMode >= 3)
                cv->fireMode = 0;
            cv->gunIndex = 0;
        }
    }
    f32 range = Craft_InCockpit(vars->player) ? 16.0f : 9.0f;
    vars->aimId = (s16)Craft_FindAimTargetW(&cv->body, &vars->aimPos, (u16)vars->aimId, range, 0.992f, 12.5f);
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x00425170, Xwing_Update);

void __cdecl Xwing_Init(XwingVars* vars, s32 player, u16 status);

// 0x004255c7: player Xwing object (vars 0x28 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Xwing_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0x28, "xwing", "xv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c", 668, 677,
        reinterpret_cast<void*>(0x005EA5C8), 0.25f, 0.25f, 2, FREE_CIFR_FIRST_WEAPONS_EARLY,
        reinterpret_cast<void (__cdecl*)(void*, s32, u16)>(Xwing_Init), reinterpret_cast<void (__cdecl*)(void*, f32)>(Xwing_Control), reinterpret_cast<void (__cdecl*)(void*, f32)>(Xwing_Update), nullptr,
    };
    return Craft_HandleMsg(obj, msg, data, d);
}
RE_HOOK(0x004255C7, Xwing_Handler);

// 0x00424f84: one laser from gun 0..3 (locator "a" for guns 0/1, "b" for 2/3, sub = gun & 1).
// Cockpit view: the cockpit gun offsets (table 0x5ea5d0). With an aim target the shot turns
// toward it by 0.8 (cockpit) or 0.4 of the angle. The start position goes to *outPos if given.
void __cdecl Xwing_FireLasers(XwingVars* vars, u32 gun, f32* outPos)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    Craft_GunLocator(cv, (gun & 2) == 0 ? "a" : "b", gun & 1, &shot);
    if (Craft_InCockpit(vars->player))
        Craft_LocalToWorld(&shot.pos, reinterpret_cast<const u8*>(0x005EA5D0) + gun * 0xc, cv);
    if (vars->aimId != -1)
        Laser_TurnToward(&shot, &vars->aimPos, Craft_InCockpit(vars->player) ? 0.8f : 0.4f);
    Weapon_Fire(0, cv->objId, &shot, reinterpret_cast<const void*>(0x005EA538), 1, 12.5f, cv->damageScale);
    FF_PlayEffect(8, -1, -1, -1, 0);
    if (outPos != nullptr)
        Craft_StoreShotPos(outPos, &shot);
}
RE_HOOK(0x00424F84, Xwing_FireLasers);
static const CraftTuning kXwingTuning = {
    .speed = 2.625f,
    .accelStep = 0.0625f,
    .decelStep = 0.0625f,
    .turnScale = 1.6f,
    .bankTurnGain = 1.75f,
    .unk_104 = 15.0f,
    .hoverHeight = 10.0f,
    .rollGain = -30.0f,
    .pitchGain = -30.0f,
    .yawGain = 40.0f,
    .bankLimit = 60.0f,
    .pitchLimit = 180.0f,
    .pitchRecoverRate = 0.75f,
    .levelRate = 2.0f,
    .hitRollKick = 20.0f,
    .rollImpulseDecay = 10.0f,
    .unk_144 = 60.0f,
    .hitPitchKick = 10.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 40.0f,
    .deadzoneX = 0.1f,
    .deadzoneY = 0.1f,
    .refireTimer = 0.0f,
    .refireDelay = 0.1f,
    .unk_168 = 0.5f,
    .unk_170 = 0.0f,
    .unk_174 = 0.1f,
};


// 0x0042445a: X-wing setup: tuning, shields 150, S-foils open, wing nodes at +-10 degrees,
// throttle 2.25 .. 3.75 (cruise 2.625).
void __cdecl Xwing_Init(XwingVars* vars, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&vars->player, player, status, 0, 150);
    Craft_ApplyTuning(cv, kXwingTuning);
    Ctrl_SetActionHeldTime(vars->player, ACT_BOOST, 0);
    vars->foilT = 0.0f;
    vars->foilsClosed = 0;
    g_XwingFoilsClosed[vars->player] = vars->foilsClosed;
    g_XwingFoilT[vars->player] = vars->foilT;
    vars->speedScale = 1.0f;
    vars->foilNode[0] = Craft_FindNode(cv, "wngrot_a", nullptr, "xv->wing_a != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c", 175);
    vars->foilNode[1] = Craft_FindNode(cv, "wngrot_b", nullptr, "xv->wing_b != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c", 177);
    Mtx_SetEulerRot(Node_Matrix(vars->foilNode[0]), 0.0f, 0.0f, -10.0f);
    Mtx_SetEulerRot(Node_Matrix(vars->foilNode[1]), 0.0f, 0.0f, 10.0f);
    vars->secGun = 0;
    vars->aimId = -1;
    vars->blockedSaid = 0;
    Craft_InitSpeed(2.25f, 2.625f, 3.75f, 0.375f, 0.1875f, 0.1875f, cv);
}
RE_HOOK(0x0042445A, Xwing_Init);

// ---------------------------------------------------------------------------------------------
// Secondary weapon state machine (0x004218b4, annotated earlier as Craft_UpdateEngine)

RE_FUNC(0x004D9D56, u32, __cdecl, Player_GetUnk290, (s32 player));   // g_Players[p] cv+0x290 [I]
// Best lock-on candidate ahead of body (curTarget is kept when still valid); *outPos its aim
// point, *outClass its target class (< 4 and >= 4 play different lock sounds). 0xffff: none.
u16 __cdecl Secondary_FindTarget(ObjBody* body, u16 curTarget, HalVec3* outPos, SecondarySlot* slot,
                                 u8* outClass, f32 dt);
u8 __cdecl Secondary_GetLaunchPoint(HalVec3* out, ObjBody* body, ModelInst* inst);
RE_FUNC(0x00466142, void, __cdecl, Object_GetCenter, (void* inst, HalVec3* out));
RE_FUNC(0x0058F4A0, u32, __fastcall, sndFXPitchBend, (u32 vid, u16 pitch));

enum { SFX_SECONDARY_EMPTY = 0x67, SFX_LOCK_SMALL = 0x68, SFX_LOCK_BIG = 0x69, SFX_CHARGE = 0x3a };

// Trigger edge in the default mode: a press after the button was up. Keeps slot->released.
static bool Secondary_Pressed(SecondarySlot* s, u8 held)
{
    if (!held) {
        s->released = 1;
        return false;
    }
    if (s->released && held) {
        s->released = 0;
        return true;
    }
    return false;
}

static void Secondary_PlayEmpty()
{
    sndFXStart(SFX_SECONDARY_EMPTY, 0x5a, 0x40);
}

// Lock-on (types 3, 8): state 1 arms for 0.5 s, state 2 searches and locks a target
// (0.8 s on the same candidate), state 3 cools down, state 4 waits for the button to go up.
static bool Secondary_UpdateLockOn(SecondarySlot* s, u8 held, bool offline, f32 dt, ObjBody* body,
                                   u16* outTarget, u16 objId)
{
    bool fire = false;
    switch (s->state) {
    case 0:
        if (held) {
            if (s->ammo != 0 && !offline) {
                s->state = 1;
                s->gauge = 0;
                s->timer = 0.5f;
                s->released = 0;
                s->holdTime = 0.0f;
            } else {
                Secondary_PlayEmpty();
                s->state = 4;
            }
        }
        break;
    case 1:
        if (!offline) {
            s->holdTime += dt;
            s->timer -= dt;
            if (!(s->timer > 0.0f)) {
                s->gauge = 190;
                s->state = 2;
                s->lockTarget = 0xffff;
                s->locked = 0;
                s->lockRef = 0xffff;
                break;
            }
            s->gauge = (u8)(190 - (u8)(s32)(190.0f * s->timer / 0.5f));
            if (!s->fireOnRelease) {
                if (!held) {
                    s->released = 1;
                    break;
                }
                if (!(s->released && held))
                    break;
                s->released = 0;
                // A quick tap fires straight away, without a lock.
                if (s->holdTime < 0.42f) {
                    fire = true;
                    s->quickShot = 1;
                }
            } else {
                if (held)
                    break;
                s->released = 1;
            }
        }
        s->state = 3;
        s->timer = 0.5f - s->timer;
        break;
    case 2: {
        if (offline) {
            if (s->locked)
                List_Free(s->lockRef);
            s->locked = 0;
            s->lockTarget = 0xffff;
            s->state = 3;
            s->timer = 0.5f;
            break;
        }
        HalVec3 pos;
        u8 cls;
        u16 found = Secondary_FindTarget(body, s->lockTarget, &pos, s, &cls, dt);
        if (!s->locked) {
            if (found == 0xffff || found != s->lockTarget) {
                s->lockTimer = 0.8f;
                s->lockTarget = found;
            } else {
                s->lockTimer -= dt;
                if (s->lockTimer < 0.0f) {
                    s->locked = 1;
                    s->targetPos = pos;
                    s->lockTimer = 2.5f;
                    s->lockRef = Obj_MakeRef(objId, s->lockTarget);
                    sndFXStart(cls < 4 ? SFX_LOCK_SMALL : SFX_LOCK_BIG, 0x6e, 0xff);
                }
            }
        } else {
            bool keep = false;
            if (found == s->lockTarget) {
                s->targetPos = pos;
                s->lockTimer = 2.5f;
                if (Ref_GetId(s->lockRef) != 0xffff)
                    keep = true;
                else
                    s->lockTimer = 0.8f;
            } else {
                // Out of sight: keep the lock for up to 2.5 s while the object lives.
                s->lockTimer -= dt;
                if (!(s->lockTimer < 0.0f)) {
                    if (Ref_GetId(s->lockRef) != 0xffff) {
                        GameObj* obj = Obj_Get(s->lockTarget);
                        if (obj) {
                            if (obj->inst)
                                Object_GetCenter(obj->inst, &s->targetPos);
                            else
                                s->targetPos = *reinterpret_cast<HalVec3*>(obj->frame);
                        }
                        keep = true;
                    } else {
                        s->lockTimer = 0.8f;
                    }
                }
            }
            if (!keep) {
                s->locked = 0;
                s->lockTarget = 0xffff;
                List_Free(s->lockRef);
            }
        }
        if (!s->fireOnRelease) {
            if (!Secondary_Pressed(s, held))
                break;
        } else if (held) {
            break;
        }
        if (s->locked) {
            fire = true;
            *outTarget = s->lockTarget;
            List_Free(s->lockRef);
        }
        s->locked = 0;
        s->lockTarget = 0xffff;
        s->state = 3;
        s->timer = 0.5f;
        break;
    }
    case 3:
        s->timer -= dt;
        if (!(s->timer > 0.0f)) {
            s->gauge = 0;
            s->state = 0;
            break;
        }
        s->gauge = (u8)(s32)(190.0f * s->timer / 0.5f);
        if (!offline) {
            if (!s->fireOnRelease) {
                if (!Secondary_Pressed(s, held))
                    break;
            } else if (!held) {
                break;
            }
            if (s->ammo != 0) {
                s->state = 1;
                s->timer = 0.5f;
            }
        }
        break;
    case 4:
        if (!held)
            s->state = 0;
        break;
    }
    return fire;
}

// Bombs (type 4): armed only while the craft is upright (up.y > 0). State 1 arms (0.5 s), state 2
// is ready, state 3 cools down, state 4 waits for the button to go up. The launch point is
// tracked in states 1..3.
static bool Secondary_UpdateBomb(SecondarySlot* s, u8 held, bool offline, f32 dt, ObjBody* body,
                                 ModelInst* inst)
{
    bool fire = false;
    switch (s->state) {
    case 0:
        if (held) {
            if (s->ammo != 0 && !offline) {
                if (body->frame.up.y > 0.0f) {
                    s->state = 1;
                    s->gauge = 0;
                    s->timer = 0.5f;
                    s->released = 0;
                }
            } else {
                Secondary_PlayEmpty();
                s->state = 4;
            }
        }
        break;
    case 1:
        if (!offline) {
            s->timer -= dt;
            if (s->timer > 0.0f) {
                s->gauge = (u8)(200 - (u8)(s32)(200.0f * s->timer / 0.5f));
            } else {
                s->gauge = 200;
                s->state = 2;
            }
            s->launchPoint = Secondary_GetLaunchPoint(&s->targetPos, body, inst);
            if (!s->fireOnRelease) {
                if (!held) {
                    s->released = 1;
                } else if (s->released && held) {
                    s->released = 0;
                    fire = true;
                    goto cooldown;
                }
            } else if (!held) {
                fire = true;
                goto cooldown;
            }
            if (body->frame.up.y > 0.0f)
                break;
        }
    cooldown:
        s->state = 3;
        s->timer = 0.5f - s->timer;
        break;
    case 2:
        s->launchPoint = Secondary_GetLaunchPoint(&s->targetPos, body, inst);
        if (!offline) {
            if (!s->fireOnRelease) {
                if (!held) {
                    s->released = 1;
                } else if (s->released && held) {
                    s->released = 0;
                    fire = true;
                    goto cooldownFull;
                }
            } else if (!held) {
                fire = true;
                goto cooldownFull;
            }
            if (body->frame.up.y > 0.0f)
                break;
        }
    cooldownFull:
        s->state = 3;
        s->timer = 0.5f;
        break;
    case 3:
        s->timer -= dt;
        if (s->timer > 0.0f) {
            s->gauge = (u8)(s32)(200.0f * s->timer / 0.5f);
        } else {
            s->gauge = 0;
            s->state = held ? 4 : 0;
        }
        s->launchPoint = Secondary_GetLaunchPoint(&s->targetPos, body, inst);
        if (!offline && s->ammo != 0 && body->frame.up.y > 0.0f) {
            if (!s->fireOnRelease) {
                if (!Secondary_Pressed(s, held))
                    break;
            } else if (!held) {
                break;
            }
            s->state = 1;
            s->timer = 0.5f;
        }
        break;
    case 4:
        if (!held)
            s->state = 0;
        break;
    }
    return fire;
}

// 0x004218b4: one frame of the secondary weapon of slot (0, or 1 for the Y-wing's second
// launcher). held is the button (low byte). Returns 1 when a shot must be fired (the caller then
// calls Secondary_Fire; *outTarget is set for a locked shot) and spends one round of ammo.
// The weapon is offline while player 0's cv+0x290 word is 0 and player 0 is not boosting; then
// slot->power drains at 4/s, else it refills to 1. Both checks always look at player 0.
u8 __cdecl Secondary_Update(s32 slot, f32 dt, ObjBody* body, ModelInst* inst, s32 held, u16* outTarget,
                            u16 objId)
{
    SecondarySlot* s = &g_Secondary[(u8)slot];
    u8 down = (u8)held;
    bool fire = false;
    bool offline;
    s->cheat100 = (g_PlayerCtrlFlags[0] & 0x100) != 0;
    if (Player_GetUnk290(0) == 0 && !Craft_IsBoosting(0)) {
        if (s->power > 0.0f) {
            s->power = s->power - 4.0f * dt;
            if (s->power < 0.0f)
                s->power = 0.0f;
        }
        offline = true;
    } else {
        if (s->power < 1.0f) {
            s->power = 4.0f * dt + s->power;
            if (s->power > 1.0f)
                s->power = 1.0f;
        }
        offline = false;
    }

    switch (s->type) {
    case 1:
        // Charged shot: the charge sound rises in pitch over 2.7 s; releasing fires.
        switch (s->state) {
        case 0:
            if (down) {
                if (s->ammo != 0 && !offline) {
                    s->state = 1;
                    s->charge = 0.0f;
                    sndAddEmitter(s->emitter, &body->frame.pos, &body->vel, 18.0f, 0.2f, 7, SFX_CHARGE, 100, 60);
                    sndFXPitchBend(sndCheckEmitter(s->emitter), 0);
                    s->emitterActive = 1;
                } else {
                    Secondary_PlayEmpty();
                    s->state = 2;
                }
            }
            break;
        case 1: {
            s->charge += dt;
            f32 level = s->charge / 3.0f + 0.1f;
            if (level > 1.0f)
                level = 1.0f;
            if (!down || offline) {
                sndRemoveEmitter(s->emitter);
                s->emitterActive = 0;
                if (offline) {
                    s->state = 2;
                } else {
                    s->state = 0;
                    if (s->charge > 0.0f)
                        fire = true;
                }
            } else {
                snd3d_SetEmitter(s->emitter, &body->frame.pos, &body->vel, 100);
                u16 pitch = (u16)(s32)(16383.0f * level);
                sndFXPitchBend(sndCheckEmitter(s->emitter), pitch);
            }
            break;
        }
        case 2:
            if (!down)
                s->state = 0;
            break;
        }
        break;
    case 2: case 5: case 7: case 9:
        // Plain launcher: one shot per press.
        if (s->state == 0) {
            if (down) {
                if (s->ammo != 0 && !offline)
                    fire = true;
                else
                    Secondary_PlayEmpty();
                s->state = 1;
            }
        } else if (s->state == 1 && !down) {
            s->state = 0;
        }
        break;
    case 3: case 8:
        fire = Secondary_UpdateLockOn(s, down, offline, dt, body, outTarget, objId);
        break;
    case 4:
        fire = Secondary_UpdateBomb(s, down, offline, dt, body, inst);
        break;
    }

    if (s->ammo != 0xff && fire && s->ammo != 0)
        s->ammo--;
    return fire;
}
RE_HOOK(0x004218B4, Secondary_Update);

// ---------------------------------------------------------------------------------------------
// 0x00423bf6: secondary weapon launch

// Per-type tables, indexed by SecondarySlot.upgraded (0 normal, 1 upgraded).
#define g_SecSpeedType2      RE_ARRAY(0x005EA3B0, f32)   // {9, 11}
#define g_SecDamageType2     RE_ARRAY(0x005EA3B8, f32)   // {1, 1.7}
#define g_SecSpeedType5      RE_ARRAY(0x005EA3C0, f32)   // {9, 11}
#define g_SecDamageType5     RE_ARRAY(0x005EA3C8, f32)   // {1, 1.7}
#define g_SecHomingA3        RE_ARRAY(0x005EA3D0, f32)   // {9, 11}  homing record +0x0c, type 3
#define g_SecHomingB3        RE_ARRAY(0x005EA3D8, f32)   // {10, 11} homing record +0x10, type 3
#define g_SecDamageType3     RE_ARRAY(0x005EA3E0, f32)   // {1, 1.7}
#define g_SecHomingA8        RE_ARRAY(0x005EA3E8, f32)   // {7.5, 9.5}
#define g_SecHomingB8        RE_ARRAY(0x005EA3F0, f32)   // {9, 10}
#define g_SecDamageType8     RE_ARRAY(0x005EA3F8, f32)   // {1.5, 2.2}
#define g_SecSpeedType7      RE_ARRAY(0x005EA400, f32)   // {9, 11}
#define g_SecDamageType7     RE_ARRAY(0x005EA408, f32)   // {1, 1.7}
#define g_SecDamageBomb      RE_ARRAY(0x005EA410, f32)   // {1, 1.7}
#define g_SecParamsOne       (reinterpret_cast<const void*>(0x005EA428))   // {1, 1, 1}
#define g_SecCockpitOffset   (reinterpret_cast<const void*>(0x005EA438))   // {0, -0.1, -1.2}

// Message 10 to a fresh projectile: homing setup.
struct HomingMsg {
    u16 unk_00;     // +0x00 0
    u16 target;     // +0x02 object to home on
    u32 unk_04;     // +0x04 0
    f32 unk_08;     // +0x08 10.0
    f32 turnA;      // +0x0c per-type table [I]
    f32 turnB;      // +0x10 per-type table [I]
    u8  unk_14;     // +0x14 0
    u8  pad[3];
};

static void Secondary_LaunchSound(ObjBody* body, u16 fx)
{
    sndAddEmitter(nullptr, &body->frame.pos, &body->vel, 18.0f, 0.2f, 0, fx, 0x78, 0);
}

// Types: 1 charged blast (projectile 0xc), 2 and 5 rockets (0xa, 0xd), 3 and 8 homing missiles
// (0xa, 0xd; a quick shot without a lock flies like type 5), 4 bomb (8, from locator "zb"),
// 7 and 9 projectile 0xe (9 also gets message 10). The cockpit-view adjustments look at
// player 0's camera and craft type.
void __cdecl Secondary_Fire(s32 slot, u16 objId, ObjBody* body, ModelInst* inst, s32 type, s32 gun, u16 target)
{
    SecondarySlot* s = &g_Secondary[(u8)slot];
    ObjBody shot;            // frame plus a velocity (read by the bomb)
    HalMatrix locMtx;
    HalVec3 v;
    CraftVars* p0 = Player_Craft(0);
    switch (type) {
    case 3:
    case 8:
        if (!s->quickShot) {
            Model_GetLocator(inst, const_cast<char*>("scnd"), gun, &shot.frame, &locMtx, 0);
            HomingMsg msg;
            u16 proj;
            if (type == 3) {
                proj = (u16)Weapon_Fire(10, objId, &shot.frame, g_SecParamsOne, 1, 4.0f, g_SecDamageType3[s->upgraded]);
                msg.turnA = g_SecHomingA3[s->upgraded];
                msg.turnB = g_SecHomingB3[s->upgraded];
            } else {
                proj = (u16)Weapon_Fire(0xd, objId, &shot.frame, g_SecParamsOne, 1, 4.0f, g_SecDamageType8[s->upgraded]);
                msg.turnA = g_SecHomingA8[s->upgraded];
                msg.turnB = g_SecHomingB8[s->upgraded];
            }
            msg.unk_00 = 0;
            msg.target = target;
            msg.unk_04 = 0;
            msg.unk_08 = 10.0f;
            msg.unk_14 = 0;
            msg_SendToList(proj, 10, &msg);
            Secondary_LaunchSound(body, 0x46);
            break;
        }
        s->quickShot = 0;
        // fall through: unguided, as type 5 (the type != 2 branch below)
    case 2:
    case 5:
        Model_GetLocator(inst, const_cast<char*>("scnd"), gun, &shot.frame, &locMtx, 0);
        if (Viewport_Camera(p0->player)[2] == 3) {
            // Cockpit view: aim the rocket a little down (and, on craft type 5, to the side).
            if (p0->craftType == 5) {
                hal_VecCross(&v, &shot.frame.fwd, &shot.frame.up);
                shot.frame.fwd.x = shot.frame.fwd.x - v.x * 0.05f;
                shot.frame.fwd.y = shot.frame.fwd.y - v.y * 0.05f;
                shot.frame.fwd.z = shot.frame.fwd.z - v.z * 0.05f;
                shot.frame.fwd.x = shot.frame.fwd.x - shot.frame.up.x * 0.01f;
                shot.frame.fwd.y = shot.frame.fwd.y - shot.frame.up.y * 0.01f;
                shot.frame.fwd.z = shot.frame.fwd.z - shot.frame.up.z * 0.01f;
            } else {
                shot.frame.fwd.x = shot.frame.fwd.x - shot.frame.up.x * 0.02f;
                shot.frame.fwd.y = shot.frame.fwd.y - shot.frame.up.y * 0.02f;
                shot.frame.fwd.z = shot.frame.fwd.z - shot.frame.up.z * 0.02f;
            }
        }
        if (type == 2)
            Weapon_Fire(10, objId, &shot.frame, g_SecParamsOne, 1, g_SecSpeedType2[s->upgraded], g_SecDamageType2[s->upgraded]);
        else
            Weapon_Fire(0xd, objId, &shot.frame, g_SecParamsOne, 1, g_SecSpeedType5[s->upgraded], g_SecDamageType5[s->upgraded]);
        Secondary_LaunchSound(body, 0x46);
        break;
    case 4:
        // Bomb: drops with the craft's velocity plus 4 * fwd and 2 down.
        Model_GetLocator(inst, const_cast<char*>("zb"), 0, &shot.frame, &locMtx, 0);
        shot.vel.x = body->frame.fwd.x * 4.0f + body->vel.x;
        shot.vel.y = body->frame.fwd.y * 4.0f + body->vel.y + 2.0f;
        shot.vel.z = body->frame.fwd.z * 4.0f + body->vel.z;
        Weapon_Fire(8, objId, &shot.frame, nullptr, 0, 0.0f, g_SecDamageBomb[s->upgraded]);
        Secondary_LaunchSound(body, 0x47);
        break;
    case 7:
    case 9: {
        Model_GetLocator(inst, const_cast<char*>("scnd"), gun, &shot.frame, &locMtx, 0);
        u16 proj = (u16)Weapon_Fire(0xe, objId, &shot.frame, g_SecParamsOne, 1, g_SecSpeedType7[s->upgraded],
                                    g_SecDamageType7[s->upgraded]);
        if (type == 9) {
            // Only the first word is set in the original; the rest is stack garbage.
            HomingMsg msg = {};
            msg.unk_00 = 0;
            msg_SendToList(proj, 10, &msg);
        }
        Secondary_LaunchSound(body, 0x46);
        break;
    }
    case 1: {
        // Charged blast: size and damage grow with the charge time (3 s to full).
        Model_GetLocator(inst, const_cast<char*>("scnd"), gun, &shot.frame, &locMtx, 0);
        if (Viewport_Camera(p0->player)[2] == 3 && p0->craftType == 1)
            Craft_LocalToWorld(&shot.frame.pos, g_SecCockpitOffset, p0);
        HalMatrix unused;
        Frame_ToMatrix(&unused, &shot.frame, 1.0f);   // result not used
        f32 level = s->charge / 3.0f;
        if (level > 1.0f)
            level = 1.0f;
        f32 size = (level < 0.25f || level != level) ? 0.25f : level;
        HalVec3 params;
        params.x = 3.0f * size;
        params.y = 3.0f * size;
        params.z = 5.0f * size;
        level = level + 0.1f;
        if (level > 1.0f)
            level = 1.0f;
        Weapon_Fire(0xc, objId, &shot.frame, &params, 1, 10.0f, 4.0f * level);
        sndAddEmitter(nullptr, &body->frame.pos, &body->vel, 20.0f, 0.2f, 0, 0x34, 0x78, 0x3c);
        break;
    }
    }
}
RE_HOOK(0x00423BF6, Secondary_Fire);

// 0x0042292c: predicted bomb impact point. Starts at the model's locator 0x5ea510 and steps a
// ballistic path in 0.1 s slices for at most 5 s: initial velocity = body velocity + 4 * forward,
// plus 2 downwards (y down), and gravity adds 1.2 to the vertical velocity per slice. Each slice is
// a World_LineOfSight segment; on a hit *out = contact point and 1 is returned, else 0.
#define k_bombFwdSpeed  RE_GLOBAL(0x005BF824, f32)   // 4.0
#define k_bombSlice     RE_GLOBAL(0x005BF840, f32)   // 0.1
#define k_bombDrop      RE_GLOBAL(0x005BF850, f32)   // 2.0
#define k_bombMaxTime   RE_GLOBAL(0x005BF854, f32)   // 5.0
#define k_bombGravity   RE_GLOBAL(0x005BF858, f32)   // 1.2 per slice
#define g_LosCache      RE_ARRAY(0x007064A4, u8)
u8 __cdecl Secondary_GetLaunchPoint(HalVec3* out, ObjBody* body, ModelInst* inst)
{
    ObjFrame loc;
    HalMatrix mtx;
    Model_GetLocator(inst, (char*)0x005EA510, 0, &loc, &mtx, 0);
    HalVec3 p = loc.pos;
    f32 vx = body->frame.fwd.x * k_bombFwdSpeed + body->vel.x;
    f32 vy = body->frame.fwd.y * k_bombFwdSpeed + body->vel.y + k_bombDrop;
    f32 vz = body->frame.fwd.z * k_bombFwdSpeed + body->vel.z;
    for (f32 t = 0.0f; t < k_bombMaxTime; t = t + k_bombSlice) {
        f32 nx = vx * k_bombSlice + p.x;
        f32 ny = vy * k_bombSlice + p.y;
        f32 nz = vz * k_bombSlice + p.z;
        vy = vy + k_bombGravity;
        HalVec3 d = { nx - p.x, ny - p.y, nz - p.z };
        WorldHit hit;
        if (World_LineOfSight(&p, &d, g_LosCache, &hit) != 0) {
            *out = hit.pos;
            return 1;
        }
        p.x = nx;
        p.y = ny;
        p.z = nz;
    }
    return 0;
}
RE_HOOK(0x0042292C, Secondary_GetLaunchPoint);

// 0x0042268f: lock-on search over the object lists named by g_LockLists (0x5ea418: lists 31, 5,
// 6, 7; the list index is the target class). A candidate is visible (flag 0x100 clear), 0..20
// away and within acos(0.985) (~10 deg) of the forward axis; the nearest wins (ties: the later
// one). While the current target is still a candidate, a different nearest one takes over only
// after slot->lockSwitchTime reaches 2 s. Returns the new target id (0xffff: none).
#define k_lockMinDist  RE_GLOBAL(0x005BF820, f32)   // 0.0
#define k_lockMaxDist  RE_GLOBAL(0x005BF848, f32)   // 20.0
#define k_lockMinDot   RE_GLOBAL(0x005BF84C, f32)   // 0.985
#define k_lockSwitch   RE_GLOBAL(0x005BF850, f32)   // 2.0
#define g_LockLists    RE_ARRAY(0x005EA418, s16)    // object list kinds, -1 terminated
#define g_ObjListIds   RE_ARRAY(0x007071A0, u16)
u16 __cdecl Secondary_FindTarget(ObjBody* body, u16 curTarget, HalVec3* outPos, SecondarySlot* slot,
                                 u8* outClass, f32 dt)
{
    u16 best = 0xffff;
    bool curSeen = false;
    f32 bestDist = 0.0f;
    HalVec3 bestPos = {}, curPos = {};
    u8 bestClass = 0, curClass = 0;
    for (s32 cls = 0; g_LockLists[cls] != -1; cls++) {
        ObjListIter it;
        for (u16 id = List_First(g_ObjListIds[(u16)g_LockLists[cls]], &it); id != 0xffff; id = List_Next(&it)) {
            GameObj* obj = Obj_Get(id);
            if (obj->flags & 0x100)
                continue;
            HalVec3 c;
            if (obj->inst == nullptr)
                c = *(HalVec3*)obj->frame;
            else
                Object_GetCenter(obj->inst, &c);
            HalVec3 d = { c.x - body->frame.pos.x, c.y - body->frame.pos.y, c.z - body->frame.pos.z };
            f32 dist = hal_VecLength(&d);
            if (!(dist > k_lockMinDist) || !(dist < k_lockMaxDist))
                continue;
            d.x = d.x / dist;
            d.y = d.y / dist;
            d.z = d.z / dist;
            if (!(hal_VecDot(&d, &body->frame.fwd) > k_lockMinDot))
                continue;
            if (id == curTarget) {
                curSeen = true;
                curPos = c;
                curClass = (u8)cls;
            }
            if (best == 0xffff || bestDist >= dist) {
                bestPos = c;
                bestClass = (u8)cls;
                bestDist = dist;
                best = id;
            }
        }
    }
    if (curSeen && best != curTarget) {
        slot->lockSwitchTime = slot->lockSwitchTime + dt;
        if (!(slot->lockSwitchTime >= k_lockSwitch)) {
            *outPos = curPos;   // keep the current target for now
            *outClass = curClass;
            return curTarget;
        }
    }
    slot->lockSwitchTime = 0.0f;
    if (best != 0xffff) {
        *outPos = bestPos;
        *outClass = bestClass;
    }
    return best;
}
RE_HOOK(0x0042268F, Secondary_FindTarget);
