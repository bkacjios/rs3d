// X-wing handler (funcmap xwing.c, 0x0042445a..0x00425a7f).
#ifdef RE_EDITOR
#include "editor/editor.h"
#include "main/viewport.h"
#endif
#include "craft/craft_fire.h"
#include "craft/craft_tuning.h"
#include "main/sim.h"
#include "main/game.h"
#ifdef RE_ENHANCEMENTS
#include "pc/option_pages.h"
#include "frontend/cheats.h"
#endif

// Per-craft vars of the X-wing callbacks.
typedef struct XwingVars XwingVars;
struct XwingVars {
    s32 player;            // +0x00
    f32 foilT;             // +0x04 S-foil travel: 0 = open (attack), 1 = closed (cruise)
    s32 foilsClosed;       // +0x08 set when the travel reaches 1, cleared when it reaches 0
    void* foilNode[2];     // +0x0c wing nodes, rotated by -/+ (1 - foilT) * 10 degrees of roll (wing_a, wing_b)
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
        const f32 frames = Frame_Steps(dt);
        f32 camDist = 0.28125f;
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST) &&
            vars->foilsClosed == 0) {
            Craft_ThrottleFromStick(&target, &camDist, (s32)g_XwingFoilsOpened, dt);
            g_XwingFoilsOpened = 0.0f;
        }
        if (Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target - 0.1875f * frames;
            camDist = camDist - 0.375f;
        }
        if (!Ctrl_IsActionDown(vars->player, ACT_VIEW) || (g_PlayerCtrlFlags[vars->player] & CTRLF_ALT_MODE)) {
            cv->bankLimit = 60.0f;
        } else {
            // hard bank: steeper bank, slows down like the brake
            cv->bankLimit = 85.0f;
            target = target - 0.1875f * frames;
            camDist = camDist - 0.375f;
        }
        if (target < 2.25f * vars->speedScale)
            target = 2.25f * vars->speedScale;
        target = Ctrl_GetActionHeldTime(vars->player, ACT_BOOST) / 1.0f * 0.1875f * frames + target;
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
            target = target + 0.1875f * frames;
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
        Craft_StepSpeed(cv, target, dt);

        // S-foils: ACT_SPECIAL starts the travel from either end; it runs over 1 s.
        if (vars->foilsClosed == 0) {
            if (vars->foilT == 0.0f) {
                if (Ctrl_IsActionDown(vars->player, ACT_SPECIAL)) {
                    Craft_PlayFoilSound(cv, vars->player, 0x4d, 0x20);
                    vars->foilT = vars->foilT + dt;
                    sndAddEmitter(NULL, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.4f, 0, 0x25, 0x7a, 0);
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
// (refireDelayMulti, sound 3), 2 all four (refireDelayMulti * 1.5, sound 4); action 0xf cycles them. The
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
                        Craft_SayOnce((g_GameInfo.level != LEVEL_CALAMARI ? (s32)0xFFFFFEA8 : 0) + 0x28c, SPEECH_F_SUBTITLE | SPEECH_F_IFEMPTY);
                }
            } else if (cv->fireMode == 1) {
                cv->refireTimer += cv->refireDelayMulti;
                Xwing_FireLasers(vars, cv->gunIndex, NULL);
                Xwing_FireLasers(vars, cv->gunIndex + 1, NULL);
                cv->gunIndex ^= 2;
                sndAddEmitter(NULL, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.2f, 0, 3, 0x5a, 0x28);
            } else if (cv->fireMode == 2) {
                cv->refireTimer = (f32)(cv->refireTimer + cv->refireDelayMulti * 1.5);
                Xwing_FireLasers(vars, 0, NULL);
                Xwing_FireLasers(vars, 1, NULL);
                Xwing_FireLasers(vars, 2, NULL);
                Xwing_FireLasers(vars, 3, NULL);
                sndAddEmitter(NULL, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.2f, 0, 4, 0x5a, 0x28);
            } else {
                HalVec3 shot;
                cv->refireTimer += cv->refireDelay;
                Xwing_FireLasers(vars, cv->gunIndex, &shot.x);
                cv->gunIndex = (cv->gunIndex + 1) & 3;
                sndAddEmitter(NULL, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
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

void __cdecl Xwing_Init(XwingVars* xv, s32 player, u16 status);

// 0x004255c7: player Xwing object (vars 0x28 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Xwing_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        sizeof(XwingVars), "xwing", "xv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c", 668, 677,
        ((void*)(RE_ADDR(0x005EA5C8))), 0.25f, 0.25f, 2, FREE_CIFR_FIRST_WEAPONS_EARLY,
        ((void (__cdecl*)(void*, s32, u16))(Xwing_Init)), ((void (__cdecl*)(void*, f32))(Xwing_Control)), ((void (__cdecl*)(void*, f32))(Xwing_Update)), NULL,
    };
    return Craft_HandleMsg(obj, msg, data, &d);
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
        Craft_LocalToWorld(&shot.pos, ((const u8*)(RE_ADDR(0x005EA5D0))) + gun * 0xc, cv);
    if (vars->aimId != -1)
        Laser_TurnToward(&shot, &vars->aimPos, Craft_InCockpit(vars->player) ? 0.8f : 0.4f);
    Weapon_Fire(SHOT_LASER, cv->objId, &shot, ((const void*)(RE_ADDR(0x005EA538))), 1, 12.5f, cv->damageScale);
    FF_PlayEffect(8, -1, -1, -1, 0);
    if (outPos != NULL)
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
    .refireDelayMulti = 0.5f,
    .unk_170 = 0.0f,
    .unk_174 = 0.1f,
};


// 0x0042445a: X-wing setup: tuning, shields 150, S-foils open, wing nodes at +-10 degrees,
// throttle 2.25 .. 3.75 (cruise 2.625).
void __cdecl Xwing_Init(XwingVars* xv, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&xv->player, player, status, CRAFT_XWING, 150);
    Craft_ApplyTuning(cv, &kXwingTuning, true);
    Ctrl_SetActionHeldTime(xv->player, ACT_BOOST, 0);
    xv->foilT = 0.0f;
    xv->foilsClosed = 0;
    g_XwingFoilsClosed[xv->player] = xv->foilsClosed;
    g_XwingFoilT[xv->player] = xv->foilT;
    xv->speedScale = 1.0f;
    xv->foilNode[0] = Craft_FindNode(cv, "wngrot_a", NULL, "xv->wing_a != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c", 175);
    xv->foilNode[1] = Craft_FindNode(cv, "wngrot_b", NULL, "xv->wing_b != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\xwing.c", 177);
    Mtx_SetEulerRot(Node_Matrix(xv->foilNode[0]), 0.0f, 0.0f, -10.0f);
    Mtx_SetEulerRot(Node_Matrix(xv->foilNode[1]), 0.0f, 0.0f, 10.0f);
    xv->secGun = 0;
    xv->aimId = -1;
    xv->blockedSaid = 0;
    Craft_InitSpeed(2.25f, 2.625f, 3.75f, 0.375f, 0.1875f, 0.1875f, cv);
}
RE_HOOK(0x0042445A, Xwing_Init);

// ---------------------------------------------------------------------------------------------
// Secondary weapon state machine (0x004218b4, annotated earlier as Craft_UpdateEngine)

RE_FUNC(0x004D9D56, u32, __cdecl, Player_GetCraftType, (s32 player));   // g_Players[p] cv+0x290: craft type 0..8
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
    case SECLOCK_IDLE:
        if (held) {
            if (s->ammo != 0 && !offline) {
                s->state = SECLOCK_ARMING;
                s->gauge = 0;
                s->timer = 0.5f;
                s->released = 0;
                s->holdTime = 0.0f;
            } else {
                Secondary_PlayEmpty();
                s->state = SECLOCK_WAIT;
            }
        }
        break;
    case SECLOCK_ARMING:
        if (!offline) {
            s->holdTime += dt;
            s->timer -= dt;
            if (!(s->timer > 0.0f)) {
                s->gauge = 190;
                s->state = SECLOCK_READY;
                s->lockTarget = NODE_NIL;
                s->locked = 0;
                s->lockRef = NODE_NIL;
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
        s->state = SECLOCK_COOLDOWN;
        s->timer = 0.5f - s->timer;
        break;
    case SECLOCK_READY: {
        if (offline) {
            if (s->locked)
                List_Free(s->lockRef);
            s->locked = 0;
            s->lockTarget = NODE_NIL;
            s->state = SECLOCK_COOLDOWN;
            s->timer = 0.5f;
            break;
        }
        HalVec3 pos;
        u8 cls;
        u16 found = Secondary_FindTarget(body, s->lockTarget, &pos, s, &cls, dt);
        if (!s->locked) {
            if (found == NODE_NIL || found != s->lockTarget) {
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
                if (Ref_GetId(s->lockRef) != NODE_NIL)
                    keep = true;
                else
                    s->lockTimer = 0.8f;
            } else {
                // Out of sight: keep the lock for up to 2.5 s while the object lives.
                s->lockTimer -= dt;
                if (!(s->lockTimer < 0.0f)) {
                    if (Ref_GetId(s->lockRef) != NODE_NIL) {
                        GameObj* obj = Obj_Get(s->lockTarget);
                        if (obj) {
                            if (obj->inst)
                                Object_GetCenter(obj->inst, &s->targetPos);
                            else
                                s->targetPos = *((HalVec3*)(obj->frame));
                        }
                        keep = true;
                    } else {
                        s->lockTimer = 0.8f;
                    }
                }
            }
            if (!keep) {
                s->locked = 0;
                s->lockTarget = NODE_NIL;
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
        s->lockTarget = NODE_NIL;
        s->state = SECLOCK_COOLDOWN;
        s->timer = 0.5f;
        break;
    }
    case SECLOCK_COOLDOWN:
        s->timer -= dt;
        if (!(s->timer > 0.0f)) {
            s->gauge = 0;
            s->state = SECLOCK_IDLE;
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
                s->state = SECLOCK_ARMING;
                s->timer = 0.5f;
            }
        }
        break;
    case SECLOCK_WAIT:
        if (!held)
            s->state = SECLOCK_IDLE;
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
    case SECLOCK_IDLE:
        if (held) {
            if (s->ammo != 0 && !offline) {
                if (body->frame.up.y > 0.0f) {
                    s->state = SECLOCK_ARMING;
                    s->gauge = 0;
                    s->timer = 0.5f;
                    s->released = 0;
                }
            } else {
                Secondary_PlayEmpty();
                s->state = SECLOCK_WAIT;
            }
        }
        break;
    case SECLOCK_ARMING:
        if (!offline) {
            s->timer -= dt;
            if (s->timer > 0.0f) {
                s->gauge = (u8)(200 - (u8)(s32)(200.0f * s->timer / 0.5f));
            } else {
                s->gauge = 200;
                s->state = SECLOCK_READY;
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
        s->state = SECLOCK_COOLDOWN;
        s->timer = 0.5f - s->timer;
        break;
    case SECLOCK_READY:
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
        s->state = SECLOCK_COOLDOWN;
        s->timer = 0.5f;
        break;
    case SECLOCK_COOLDOWN:
        s->timer -= dt;
        if (s->timer > 0.0f) {
            s->gauge = (u8)(s32)(200.0f * s->timer / 0.5f);
        } else {
            s->gauge = 0;
            s->state = held ? SECLOCK_WAIT : SECLOCK_IDLE;
        }
        s->launchPoint = Secondary_GetLaunchPoint(&s->targetPos, body, inst);
        if (!offline && s->ammo != 0 && body->frame.up.y > 0.0f) {
            if (!s->fireOnRelease) {
                if (!Secondary_Pressed(s, held))
                    break;
            } else if (!held) {
                break;
            }
            s->state = SECLOCK_ARMING;
            s->timer = 0.5f;
        }
        break;
    case SECLOCK_WAIT:
        if (!held)
            s->state = SECLOCK_IDLE;
        break;
    }
    return fire;
}

// 0x004218b4: one frame of the secondary weapon of slot (0, or 1 for the Y-wing's second
// launcher). held is the button (low byte). Returns 1 when a shot must be fired (the caller then
// calls Secondary_Fire; *outTarget is set for a locked shot) and spends one round of ammo.
// The weapon is offline while player 0 flies the X-wing (craft type 0, cv+0x290) and is not boosting; then
// slot->power drains at 4/s, else it refills to 1. Both checks always look at player 0.
u8 __cdecl Secondary_Update(s32 slot, f32 dt, ObjBody* body, ModelInst* inst, s32 held, u16* outTarget,
                            u16 objId)
{
    SecondarySlot* s = &g_Secondary[(u8)slot];
    u8 down = (u8)held;
    bool fire = false;
    bool offline;
    s->cheat100 = (g_PlayerCtrlFlags[0] & CTRLF_CROSSHAIRS) != 0;
    if (Player_GetCraftType(0) == CRAFT_XWING && !Craft_IsBoosting(0)) {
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
    case SECONDARY_CHARGED:
        // Charged shot: the charge sound rises in pitch over 2.7 s; releasing fires.
        switch (s->state) {
        case SECCHARGE_IDLE:
            if (down) {
                if (s->ammo != 0 && !offline) {
                    s->state = SECCHARGE_CHARGING;
                    s->charge = 0.0f;
                    sndAddEmitter(&s->emitter, &body->frame.pos, &body->vel, 18.0f, 0.2f, 7, SFX_CHARGE, 100, 60);
                    sndFXPitchBend(sndCheckEmitter(&s->emitter), 0);
                    s->emitterActive = 1;
                } else {
                    Secondary_PlayEmpty();
                    s->state = SECCHARGE_WAIT;
                }
            }
            break;
        case SECCHARGE_CHARGING: {
            s->charge += dt;
            f32 level = s->charge / 3.0f + 0.1f;
            if (level > 1.0f)
                level = 1.0f;
            if (!down || offline) {
                sndRemoveEmitter(&s->emitter);
                s->emitterActive = 0;
                if (offline) {
                    s->state = SECCHARGE_WAIT;
                } else {
                    s->state = SECCHARGE_IDLE;
                    if (s->charge > 0.0f)
                        fire = true;
                }
            } else {
                snd3d_SetEmitter(&s->emitter, &body->frame.pos, &body->vel, 100);
                u16 pitch = (u16)(s32)(16383.0f * level);
                sndFXPitchBend(sndCheckEmitter(&s->emitter), pitch);
            }
            break;
        }
        case SECCHARGE_WAIT:
            if (!down)
                s->state = SECCHARGE_IDLE;
            break;
        }
        break;
    case SECONDARY_MISSILE: case SECONDARY_TORPEDO: case SECONDARY_CLUSTER: case SECONDARY_HOMING_CLUSTER:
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
    case SECONDARY_HOMING_MISSILE: case SECONDARY_HOMING_TORPEDO:
        fire = Secondary_UpdateLockOn(s, down, offline, dt, body, outTarget, objId);
        break;
    case SECONDARY_BOMB:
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
#define g_SecParamsOne       (((const void*)(RE_ADDR(0x005EA428))))   // {1, 1, 1}
#define g_SecCockpitOffset   (((const void*)(RE_ADDR(0x005EA438))))   // {0, -0.1, -1.2}

// Message 10 to a fresh projectile: homing setup (MissileModifyMsg of weapons/wpn_missile.c).
typedef struct HomingMsg HomingMsg;
struct HomingMsg {
    u16 kind;           // +0x00 0 = target
    u16 target;         // +0x02 object to home on
    u32 steerInterval;  // +0x04 0
    f32 maxActiveTime;  // +0x08 10.0
    f32 maxSpeed;       // +0x0c per-type table
    f32 turnRate;       // +0x10 per-type table
    u8  mode;           // +0x14 0: does not avoid the ground
    u8  pad[3];
};

static void Secondary_LaunchSound(ObjBody* body, u16 fx)
{
    sndAddEmitter(NULL, &body->frame.pos, &body->vel, 18.0f, 0.2f, 0, fx, 0x78, 0);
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
    case SECONDARY_HOMING_MISSILE:
    case SECONDARY_HOMING_TORPEDO:
        if (!s->quickShot) {
            Model_GetLocator(inst, ((char*)("scnd")), gun, &shot.frame, &locMtx, 0);
            HomingMsg msg;
            u16 proj;
            if (type == 3) {
                proj = (u16)Weapon_Fire(SHOT_MISSILE, objId, &shot.frame, g_SecParamsOne, 1, 4.0f, g_SecDamageType3[s->upgraded]);
                msg.maxSpeed = g_SecHomingA3[s->upgraded];
                msg.turnRate = g_SecHomingB3[s->upgraded];
            } else {
                proj = (u16)Weapon_Fire(SHOT_TORPEDO, objId, &shot.frame, g_SecParamsOne, 1, 4.0f, g_SecDamageType8[s->upgraded]);
                msg.maxSpeed = g_SecHomingA8[s->upgraded];
                msg.turnRate = g_SecHomingB8[s->upgraded];
            }
            msg.kind = SHOTMOD_TARGET;
            msg.target = target;
            msg.steerInterval = 0;
            msg.maxActiveTime = 10.0f;
            msg.mode = 0;
            msg_SendToList(proj, MSG_MODIFY_SHOT, &msg);
            Secondary_LaunchSound(body, 0x46);
            break;
        }
        s->quickShot = 0;
        // fall through: unguided, as type 5 (the type != 2 branch below)
    case SECONDARY_MISSILE:
    case SECONDARY_TORPEDO:
        Model_GetLocator(inst, ((char*)("scnd")), gun, &shot.frame, &locMtx, 0);
        if (Viewport_Camera(p0->player)->mode == CAMMODE_COCKPIT) {
            // Cockpit view: aim the rocket a little down (and, on craft type 5, to the side).
            if (p0->craftType == CRAFT_FALCON) {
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
            Weapon_Fire(SHOT_MISSILE, objId, &shot.frame, g_SecParamsOne, 1, g_SecSpeedType2[s->upgraded], g_SecDamageType2[s->upgraded]);
        else
            Weapon_Fire(SHOT_TORPEDO, objId, &shot.frame, g_SecParamsOne, 1, g_SecSpeedType5[s->upgraded], g_SecDamageType5[s->upgraded]);
        Secondary_LaunchSound(body, 0x46);
        break;
    case SECONDARY_BOMB:
        // Bomb: drops with the craft's velocity plus 4 * fwd and 2 down.
        Model_GetLocator(inst, ((char*)("zb")), 0, &shot.frame, &locMtx, 0);
        shot.vel.x = body->frame.fwd.x * 4.0f + body->vel.x;
        shot.vel.y = body->frame.fwd.y * 4.0f + body->vel.y + 2.0f;
        shot.vel.z = body->frame.fwd.z * 4.0f + body->vel.z;
        Weapon_Fire(SHOT_BOMB, objId, &shot.frame, NULL, 0, 0.0f, g_SecDamageBomb[s->upgraded]);
        Secondary_LaunchSound(body, 0x47);
        break;
    case SECONDARY_CLUSTER:
    case SECONDARY_HOMING_CLUSTER: {
        Model_GetLocator(inst, ((char*)("scnd")), gun, &shot.frame, &locMtx, 0);
        u16 proj = (u16)Weapon_Fire(SHOT_CLUSTER, objId, &shot.frame, g_SecParamsOne, 1, g_SecSpeedType7[s->upgraded],
                                    g_SecDamageType7[s->upgraded]);
        if (type == 9) {
            // Only the first word is set in the original; the rest is stack garbage (RE_FIXES: zero).
#ifdef RE_FIXES
            HomingMsg msg = {};
#else
            HomingMsg msg;
#endif
            msg.kind = SHOTMOD_TARGET;
            msg_SendToList(proj, MSG_MODIFY_SHOT, &msg);
        }
        Secondary_LaunchSound(body, 0x46);
        break;
    }
    case SECONDARY_CHARGED: {
        // Charged blast: size and damage grow with the charge time (3 s to full).
        Model_GetLocator(inst, ((char*)("scnd")), gun, &shot.frame, &locMtx, 0);
        if (Viewport_Camera(p0->player)->mode == CAMMODE_COCKPIT && p0->craftType == CRAFT_YWING)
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
        Weapon_Fire(SHOT_ION, objId, &shot.frame, &params, 1, 10.0f, 4.0f * level);
        sndAddEmitter(NULL, &body->frame.pos, &body->vel, 20.0f, 0.2f, 0, 0x34, 0x78, 0x3c);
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
#define k_bombDrop      RE_GLOBAL(0x005BF850, f32)   // 2.0; the compiler stored equal constants once: also k_lockSwitch
#define k_bombMaxTime   RE_GLOBAL(0x005BF854, f32)   // 5.0
#define k_bombGravity   RE_GLOBAL(0x005BF858, f32)   // 1.2 per slice
u8 __cdecl Secondary_GetLaunchPoint(HalVec3* out, ObjBody* body, ModelInst* inst)
{
    ObjFrame loc;
    HalMatrix mtx;
#ifdef RE_ENHANCEMENTS
    if (!Model_GetLocator(inst, (char*)RE_ADDR(0x005EA510), 0, &loc, &mtx, 0))     // "a", the Y-wing's guns
        Model_GetLocator(inst, "zb", 0, &loc, &mtx, 0);     // the TIE bomber has none: from where its bombs drop
#else
    Model_GetLocator(inst, (char*)RE_ADDR(0x005EA510), 0, &loc, &mtx, 0);
#endif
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
        if (World_LineOfSight(&p, &d, g_HeightCache, &hit) != 0) {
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

// ---- secondary-weapon HUD ------------------------------------------------------------------
u8 __cdecl TowCable_IsIdle(void);   // speeder.c
#define g_ViewportActive(vp) (g_Viewports[vp].active)
// Lock marker: offset of each sprite from the target point (* lock scale) and its pixel anchor.
static const f32 kLockMarkerOfs[5][2] = {{0.0f, 0.0f}, {-11.0f, 0.0f}, {11.0f, 0.0f}, {0.0f, -11.0f}, {0.0f, 11.0f}};   // 0x005ea360
static const u8 kLockMarkerAnchor[5][2] = {{20, 20}, {10, 14}, {22, 14}, {16, 11}, {16, 11}};   // 0x005ea350

// 0x00423a32: reticle colour: green; alpha 100, or while arming 100 * (1 - gauge / 190) (bomb
// sight: / 200). Without `on` the colour is left as it is. The alpha is then scaled by power.
void __cdecl Hud_SetColor(u8* rgba, u8 gauge, u8 on, u8 armed, u8 bomb, f32 power)
{
    if (on) {
        if (bomb) {
            rgba[0] = 0;
            rgba[1] = 0xff;
            rgba[2] = 0;
            rgba[3] = (u8)(s32)((1.0f - (f32)gauge / 200.0f) * 100.0f);
        } else if (armed) {
            rgba[0] = 0;
            rgba[1] = 0xff;
            rgba[2] = 0;
            rgba[3] = (u8)(s32)((1.0f - (f32)gauge / 190.0f) * 100.0f);
        } else {
            rgba[0] = 0;
            rgba[1] = 0xff;
            rgba[2] = 0;
            rgba[3] = 100;
        }
    }
    rgba[3] = (u8)(s32)((f32)rgba[3] * power);
}
RE_HOOK(0x00423A32, Hud_SetColor);

static inline void Hud_Push(HalView* v, HudSprite* spr)
{
    spr->next = v->bitmaps;
    if (spr->next)
        v->bitmaps->prev = spr;
    spr->prev = NULL;
    v->bitmaps = spr;
}

// cos / sin of half the field of view.
static inline f32 Hud_Cot(HalView* v)
{
    f32 half = v->fovDeg * 0.008726646f;
    double c = crt_cos(half);
    return (f32)(c / crt_sin(half));
}

static inline void Hud_Project(HalView* v, HalVec3* p, f32 cot)
{
    HalVec3 t;
    hal_MtxTransformPoint(&v->matrix, p, &t);
    p->x = t.x * cot / t.z * 0.75f;
    p->y = t.y * cot / t.z;
    p->z = t.z;
}

static inline void Hud_Place(HalView* v, HudSprite* spr, HalVec3* p, f32 anchor, f32 sx, f32 sy)
{
    spr->x = (f32)(v->width / 2) * p->x - anchor * sx;
    spr->y = (f32)(v->height / 2) * p->y - anchor * sy;
    spr->scaleX = (f32)v->width * 0.003125f;
    spr->scaleY = (f32)v->height * 0.004166667f;
}

// Points 2 and 6 ahead of the craft (cockpit view: of the cockpit camera, 0.2 higher on the
// speeder) for the near and far reticle.
static inline void Hud_ReticlePoints(HalVec3* pt, ObjFrame* frame, HalVec3* up)
{
    if (Viewport_Camera(0)->mode == CAMMODE_COCKPIT) {
#ifdef RE_FIXES
        HalVec3* eye = NULL;   // RE_FIXES: the original leaves it unset when no viewport is active
#else
        HalVec3* eye;
#endif
        for (u32 vp = 0; vp < MAX_VIEWPORTS; vp++) {
            if (g_ViewportActive(vp)) {
                eye = &Viewport_Camera(vp)->view.t;
                break;
            }
        }
        if (Player_GetCraftType(0) != CRAFT_SPEEDER) {
            pt[1].x = frame->fwd.x * 2.0f + eye->x;
            pt[0].x = pt[1].x;
            pt[1].y = frame->fwd.y * 2.0f + eye->y;
            pt[0].y = pt[1].y;
            pt[1].z = frame->fwd.z * 2.0f + eye->z;
            pt[0].z = pt[1].z;
        } else {
            pt[1].x = frame->fwd.x * 2.0f + eye->x;
            pt[0].x = pt[1].x;
            pt[1].y = frame->fwd.y * 2.0f + eye->y + 0.2f;
            pt[0].y = pt[1].y;
            pt[1].z = frame->fwd.z * 2.0f + eye->z;
            pt[0].z = pt[1].z;
        }
    } else if (up) {
        pt[0].x = up->x * 0.3f + frame->pos.x + frame->fwd.x * 2.0f;
        pt[0].y = up->y * 0.3f + frame->pos.y + frame->fwd.y * 2.0f;
        pt[0].z = up->z * 0.3f + frame->pos.z + frame->fwd.z * 2.0f;
        pt[1].x = frame->pos.x + up->x + frame->fwd.x * 6.0f;
        pt[1].y = frame->pos.y + up->y + frame->fwd.y * 6.0f;
        pt[1].z = frame->pos.z + up->z + frame->fwd.z * 6.0f;
    } else {
        pt[0].x = frame->fwd.x * 2.0f + frame->pos.x;
        pt[0].y = frame->fwd.y * 2.0f + frame->pos.y;
        pt[0].z = frame->fwd.z * 2.0f + frame->pos.z;
        pt[1].x = frame->fwd.x * 6.0f + frame->pos.x;
        pt[1].y = frame->fwd.y * 6.0f + frame->pos.y;
        pt[1].z = frame->fwd.z * 6.0f + frame->pos.z;
    }
}

#ifdef RE_ENHANCEMENTS
// ---- the lead marker (not in the original, CHEAT_TARGETING): where to aim at an enemy flyer ahead, so that a laser bolt meets it ----
#define LEAD_REACH 1.875f       // seconds a bolt of the player lives (Laser_Create)
#define LEAD_START 0.04f        // seconds of its way that a bolt is ahead when it appears (Laser_Create)
#define LEAD_HELP  0.0611f      // radians: a ship aimed this close to the lead has the whole help (Lead_Aim)
#define LEAD_NEAR  0.1222f      // from here on the bolts are turned to it in part
#define LEAD_GAIN  0.4f         // the whole help: this much of the angle, as the original's for the X-wing outside the cockpit
#define LEAD_SPREAD 0.03f       // radians: how far beside the lead it is turned to at most
#define LEAD_SEEN  1.0f         // the marker shows only on a flyer that a bolt meets within this time

// Its pictures, drawn here: a ring to aim at, and the top, right, bottom and left corner of a diamond around the flyer.
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
// They are as coarse, soft and see-through as the original's reticles, one texel for each of the screen's 240 lines.
#define LEAD_TEXELS 16
#define LEAD_CORNER 3.0f        // from the middle of a corner's picture to the corner
#define LEAD_ARM    2.25f       // how far its arms go aside
enum { LEAD_RING, LEAD_CORNERS, LEAD_PICTURES = LEAD_CORNERS + 4 };
static u16 s_leadTex[LEAD_PICTURES] = {HAL_MATERR, HAL_MATERR, HAL_MATERR, HAL_MATERR, HAL_MATERR};

// Distance in texels from (x, y), counted from the picture's middle, to the line that picture `n` shows.
static f32 Lead_LineDistance(u32 n, f32 x, f32 y)
{
    if (n == LEAD_RING)
        return (f32)__builtin_fabs(__builtin_sqrt((double)(x * x + y * y)) - 3.8);
    const f32 out = n == LEAD_CORNERS ? -y : n == LEAD_CORNERS + 1 ? x : n == LEAD_CORNERS + 2 ? y : -x;    // to the corner
    const f32 side = (f32)__builtin_fabs((double)((n - LEAD_CORNERS) & 1 ? y : x));
    const f32 down = LEAD_CORNER - out;
    f32 along = (side + down) * 0.5f;
    along = along < 0.0f ? 0.0f : along > LEAD_ARM ? LEAD_ARM : along;
    return (f32)__builtin_sqrt((double)((side - along) * (side - along) + (down - along) * (down - along)));
}

static void Lead_LoadPictures(void)
{
    for (u32 n = 0; n < LEAD_PICTURES; n++) {
        if (s_leadTex[n] != HAL_MATERR)
            continue;
        u8 texels[LEAD_TEXELS * LEAD_TEXELS];       // 4 bits of intensity, 4 of alpha
        for (u32 i = 0; i < sizeof texels; i++) {
            const f32 d = Lead_LineDistance(n, (f32)(i % LEAD_TEXELS) - 7.5f, (f32)(i / LEAD_TEXELS) - 7.5f);
            texels[i] = (u8)(0x11 * (u32)(d < 0.3f ? 15.0f : d > 1.2f ? 0.0f : (1.2f - d) / 0.9f * 15.0f));
        }
        HalMaterial mat = {.flags = HALMATF_TEXTURED, .scaleU = 0.2f, .scaleV = 1.0f, .unk_10 = 1, .name = "lead0"};   // as Texture_LoadResource
        mat.name[4] = (char)('0' + n);
        HalTexInfo tex = {.mip = {texels}, .name = mat.name, .width = LEAD_TEXELS, .height = LEAD_TEXELS, .mipCount = 1,
                          .flags = HALTEX_I4 | HALTEXF_ALPHA};
        s_leadTex[n] = (u16)hal_MaterialCreateAuto(&mat, &tex, 0);
    }
}

// Picture `n`, its middle at (x, y) from the middle of the screen, which is 320 x 240 here.
static void Lead_Picture(HalView* v, u32 n, f32 x, f32 y, const u8 rgb[3], f32 alpha)
{
    static HudSprite spr[LEAD_PICTURES];
    HudSprite* s = &spr[n];
    if (s_leadTex[n] == HAL_MATERR)
        return;
    s->cols = s->rows = 1;
    s->fog = 0.0f;
    s->flags = HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    s->tiles = &s_leadTex[n];
    const f32 ux = (f32)v->width / 320.0f, uy = (f32)v->height / 240.0f;
    s->x = (x - LEAD_TEXELS * 0.5f) * ux;
    s->y = (y - LEAD_TEXELS * 0.5f) * uy;
    s->scaleX = ux;
    s->scaleY = uy;
    s->rgba[0] = rgb[0];
    s->rgba[1] = rgb[1];
    s->rgba[2] = rgb[2];
    s->rgba[3] = (u8)(s32)(255.0f * alpha);
    Hud_Push(v, s);
}

// A red diamond around what is `radius` big at `at` in the world. Far off its corners meet; around something nearer they stand apart.
static void Lead_Diamond(HalView* v, const HalVec3* at, f32 radius, f32 cot, f32 alpha)
{
    static const u8 red[3] = {0xf0, 0x40, 0x30};
    const f32 least = LEAD_ARM * 2.0f;          // an arm is half a side
    HalVec3 p = *at;
    Hud_Project(v, &p, cot);
    if (!(p.z > 0.1f) || !(__builtin_fabs((double)p.x) < 1.1) || !(__builtin_fabs((double)p.y) < 1.1))
        return;
    f32 half = radius * cot / p.z * 120.0f * 1.5f;
    half = half > least ? half < 50.0f ? half : 50.0f : least;
    const f32 x = p.x * 160.0f, y = p.y * 120.0f, off = half - LEAD_CORNER;
    Lead_Picture(v, LEAD_CORNERS, x, y - off, red, alpha);
    Lead_Picture(v, LEAD_CORNERS + 1, x + off, y, red, alpha);
    Lead_Picture(v, LEAD_CORNERS + 2, x, y + off, red, alpha);
    Lead_Picture(v, LEAD_CORNERS + 3, x - off, y, red, alpha);
}

// Seconds until a bolt fired now meets something at `d` from the gun that flies on at `vel`; negative: never. The bolt does not
// take over the craft's own velocity (Laser_Create).
static f32 Lead_Time(const HalVec3* d, const HalVec3* vel, f32 bolt)
{
    const f32 a = bolt * bolt - (vel->x * vel->x + vel->y * vel->y + vel->z * vel->z);
    const f32 b = d->x * vel->x + d->y * vel->y + d->z * vel->z;
    const f32 c = d->x * d->x + d->y * d->y + d->z * d->z;
    if (!(a > 0.01f))      // as fast as the bolt
        return -1.0f;
    return (f32)((b + __builtin_sqrt((double)(b * b + a * c))) / a);
}

RE_FUNC(0x005694B0, void, __fastcall, hal_SplineEval, (const HalSpline* spline, HalVec3* out, f32 t));

// How far something moves in the next `t` seconds. Most flyers follow a path, whose keys are not evenly spaced: the speed jumps from
// one key to the next, and with it a guess from the speed. So this looks ahead on the path; past its end, and for the others, straight on.
static void Lead_Ahead(const GameObj* obj, const HalVec3* vel, f32 t, HalVec3* move)
{
    const AiRec* ai = obj->ai;
    if (ai && ai->moveMode == AIMOVE_PATH && ai->move.path.def && ai->move.path.paramRate > 0.0f) {
        const HalSpline* spline = (const HalSpline*)&ai->move.path;     // its first three fields
        const f32 rate = ai->move.path.paramRate, now = ai->move.path.param;
        const f32 then = now + rate * t, end = then < 0.99f ? then : 0.99f;
        if (now >= 0.0f && now < 0.98f) {
            HalVec3 a, b, c;
            hal_SplineEval(spline, &a, now * 0.999f + 0.001f);          // as Camera_SplineLookAtEx
            hal_SplineEval(spline, &b, end * 0.999f + 0.001f);
            hal_SplineEval(spline, &c, end > 0.005f ? (end - 0.005f) * 0.999f + 0.001f : 0.001f);
            const f32 rest = (then - end) / 0.005f;     // 0 but past the end
            move->x = b.x - a.x + (b.x - c.x) * rest;
            move->y = b.y - a.y + (b.y - c.y) * rest;
            move->z = b.z - a.z + (b.z - c.z) * rest;
            return;
        }
    }
    move->x = vel->x * t;
    move->y = vel->y * t;
    move->z = vel->z * t;
}

// Where flyer `id` is (from the gun), how far it moves until a bolt meets it, and the seconds until then;
// -1: no bolt does.
static f32 Lead_Meet(u16 id, const ObjFrame* frame, f32 bolt, HalVec3* d, HalVec3* move)
{
    GameObj* obj = Obj_Get(id);
    if ((obj->flags & OBJF_NO_TARGET) || !obj->inst || !obj->frame)
        return -1.0f;
    const HalVec3 vel = ((ObjBody*)obj->frame)->vel;
    if (!(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z > 0.25f))       // hangs in the air: no need to lead
        return -1.0f;
    Object_GetCenter(obj->inst, d);
    d->x -= frame->pos.x;
    d->y -= frame->pos.y;
    d->z -= frame->pos.z;
    f32 t = Lead_Time(d, &vel, bolt);
    for (int i = 0; i < 6 && t > 0.0f && t <= LEAD_REACH * 1.5f; i++) {
        Lead_Ahead(obj, &vel, t > LEAD_START ? t - LEAD_START : 0.0f, move);
        HalVec3 aim = {d->x + move->x, d->y + move->y, d->z + move->z};
        t = hal_VecLength(&aim) / bolt;
    }
    return t > 0.0f && t <= LEAD_REACH ? t : -1.0f;
}

// The flyer to mark or help with: a bolt meets it within `most` seconds, near the line of fire, nearer ones and the one marked already before others.
static u16 Lead_Find(const ObjFrame* frame, f32 bolt, u16 marked, f32 most)
{
    u16 best = NODE_NIL;
    f32 bestScore = 0.0f;
    ObjListIter it;
    for (u16 id = List_First(g_ObjListIds[OBJLIST_ENEMY_AIR], &it); id != NODE_NIL; id = List_Next(&it)) {
        HalVec3 d, move;
        const f32 t = Lead_Meet(id, frame, bolt, &d, &move);
        if (t < 0.0f || t > (id == marked ? most * 1.2f : most))
            continue;
        d.x += move.x;
        d.y += move.y;
        d.z += move.z;
        const f32 dist = hal_VecLength(&d);
        const f32 dot = (d.x * frame->fwd.x + d.y * frame->fwd.y + d.z * frame->fwd.z) / dist;
        if (!(dist > 0.5f) || !(dot > (id == marked ? 0.88f : 0.94f)))
            continue;
        const f32 score = ((1.0f - dot) * 60.0f + 1.0f) * dist * (id == marked ? 0.6f : 1.0f);
        if (best != NODE_NIL && bestScore <= score)
            continue;
        best = id;
        bestScore = score;
    }
    return best;
}

static u16 s_leadMarked = NODE_NIL;             // the flyer the marker is at

// Radians between the line of fire and `way`, for small angles.
static f32 Lead_Off(const ObjFrame* frame, HalVec3* way)
{
    const f32 dot = (way->x * frame->fwd.x + way->y * frame->fwd.y + way->z * frame->fwd.z) / hal_VecLength(way);
    return dot < 1.0f ? (f32)__builtin_sqrt((double)(2.0f - 2.0f * dot)) : 0.0f;
}

bool g_ShotHelped;

// Turns a laser bolt of the player that is about to leave the gun toward where it meets the flyer near its line, if the original has
// no help for it: that reaches half as far as the bolts, takes flyers to go straight on, and leaves out the TIE outside the cockpit.
void Lead_Aim(ObjFrame* shot, f32 bolt)
{
    const bool helped = g_ShotHelped;
    g_ShotHelped = false;
    if (helped)
        return;
    HalVec3 d, move;
    const u16 id = Lead_Find(shot, bolt, s_leadMarked, LEAD_REACH);
    if (id == NODE_NIL || Lead_Meet(id, shot, bolt, &d, &move) < 0.0f)
        return;
    HalVec3 way = {d.x + move.x, d.y + move.y, d.z + move.z};
    const f32 off = Lead_Off(shot, &way);
    if (!(off < LEAD_NEAR))
        return;
    static u32 seed = 1;                        // its own, so that the game's random numbers stay as they are
    f32 stray[3];
    do {                                        // a point in a ball
        for (int i = 0; i < 3; i++) {
            seed = seed * 1664525u + 1013904223u;
            stray[i] = (f32)(seed >> 16) / 32768.0f - 1.0f;
        }
    } while (stray[0] * stray[0] + stray[1] * stray[1] + stray[2] * stray[2] > 1.0f);
    const f32 wide = hal_VecLength(&way) * LEAD_SPREAD;
    const HalVec3 at = {shot->pos.x + way.x + stray[0] * wide, shot->pos.y + way.y + stray[1] * wide, shot->pos.z + way.z + stray[2] * wide};
    Laser_TurnToward(shot, &at, LEAD_GAIN * (off < LEAD_HELP ? 1.0f : (LEAD_NEAR - off) / (LEAD_NEAR - LEAD_HELP)));
    g_ShotHelped = false;
}

static f32 Lead_Toward(f32 v, f32 goal, f32 step)
{
    return v < goal ? (v + step < goal ? v + step : goal) : (v - step > goal ? v - step : goal);
}

// `sight`: the far reticle on the screen. The camera is not in the line of fire, so the reticle covers a point beside what the bolts
// hit further off; the marker is moved by as much: with the reticle on it they hit. It fades in and out, out before it goes to
// another flyer, and eases to a new lead.
static void Lead_Draw(HalView* v, const SecondarySlot* s, const ObjFrame* frame, const HalVec3* sight, f32 cot)
{
    static f32 shown, red, last;                // 0..1 each, and the time of the frame before
    static HalVec3 ahead, lead3, flyer;         // of the flyer; where the marker is; where the flyer is
    static f32 radius;                          // of the flyer
    u16 marked = s_leadMarked;
    if (!CHEAT_ON(CHEAT_TARGETING) || !option_LeadMarker())
        return;
    f32 dt = g_MissionTime - last;
    last = g_MissionTime;
    if (!(dt >= 0.0f && dt < 0.5f)) {           // another mission, or not drawn for a while
        marked = s_leadMarked = NODE_NIL;
        shown = 0.0f;
        dt = 0.0f;
    }
    const u32 craft = Player_GetCraftType(0);
    const f32 bolt = craft == CRAFT_AWING || craft == CRAFT_NABOO ? 15.0f : 12.5f;     // their Weapon_Fire
    const u16 best = s->power > 0.0f ? Lead_Find(frame, bolt, marked, LEAD_SEEN) : NODE_NIL;
    HalVec3 d, move;
    if (best != marked) {
        shown = Lead_Toward(shown, 0.0f, dt / 0.2f);
        if (!(shown > 0.0f)) {
            marked = s_leadMarked = best;
            red = 0.0f;
            if (best != NODE_NIL && Lead_Meet(best, frame, bolt, &d, &move) > 0.0f)
                ahead = move;
        }
    } else if (best != NODE_NIL) {
        shown = Lead_Toward(shown, 1.0f, dt / 0.35f);
    }
    if (marked == NODE_NIL)
        return;
    const f32 meet = best == marked ? Lead_Meet(marked, frame, bolt, &d, &move) : -1.0f;
    if (meet > 0.0f) {                          // else it fades out where it was
        const f32 ease = dt / (dt + 0.1f);
        ahead.x += (move.x - ahead.x) * ease;
        ahead.y += (move.y - ahead.y) * ease;
        ahead.z += (move.z - ahead.z) * ease;
        lead3.x = frame->pos.x + d.x + ahead.x;
        lead3.y = frame->pos.y + d.y + ahead.y;
        lead3.z = frame->pos.z + d.z + ahead.z;
        flyer.x = frame->pos.x + d.x;
        flyer.y = frame->pos.y + d.y;
        flyer.z = frame->pos.z + d.z;
        const ModelInst* inst = Obj_Get(marked)->inst;
        const HalVec3 *min = &inst->def->boxMin, *max = &inst->def->boxMax;     // in the model's own units
        const f32* m = inst->nodes[0].local.m;
        const f32 wide = max->x - min->x, high = max->y - min->y;
        radius = (wide > high ? wide : high) * 0.5f * (f32)__builtin_sqrt((double)(m[0] * m[0] + m[3] * m[3] + m[6] * m[6]));
    }
    HalVec3 lead = lead3, hit;
    HalVec3 way = {lead.x - frame->pos.x, lead.y - frame->pos.y, lead.z - frame->pos.z};
    const f32 reach = hal_VecLength(&way);
    hit.x = frame->pos.x + frame->fwd.x * reach;
    hit.y = frame->pos.y + frame->fwd.y * reach;
    hit.z = frame->pos.z + frame->fwd.z * reach;
    red = Lead_Toward(red, meet > 0.0f && Lead_Off(frame, &way) * (1.0f - LEAD_GAIN) * reach < 0.18f ? 1.0f : 0.0f, dt / 0.1f);
    if (shown > 0.0f)
        Lead_Diamond(v, &flyer, radius, cot, 0.65f * shown * s->power);
    Hud_Project(v, &lead, cot);
    Hud_Project(v, &hit, cot);
    if (!(shown > 0.0f) || !(lead.z > 0.1f) || !(hit.z > 0.1f))
        return;
    lead.x += sight->x - hit.x;
    lead.y += sight->y - hit.y;
    if (!(__builtin_fabs((double)lead.x) < 1.1) || !(__builtin_fabs((double)lead.y) < 1.1))
        return;
    const u8 rest = (u8)(s32)(255.0f - 215.0f * red);       // white; red: fire
    const u8 rgb[3] = {0xff, rest, rest};
    Lead_Picture(v, LEAD_RING, lead.x * 160.0f, lead.y * 120.0f, rgb, 0.65f * shown * s->power);
}
#endif

// 0x00422ac6: secondary-weapon HUD of player's slot, pushed on the view's overlay list.
// - With slot.cheat100 set: the two-ring reticle 2 and 6 ahead (raised 0.35 on the speeder,
//   0.7 on the T-16), coloured by Hud_SetColor. Hidden on the speeder while the tow cable is busy.
// - Types 3 and 8 (homing), while armed: the lock reticle (alpha gauge * power) and, with a
//   live lock, the lock marker on the target, scaled 3 * cot / depth (1 .. 5). A lock that goes
//   behind the camera (depth < 0.1) or off screen is dropped.
// - Type 4 (bombs), while armed with a launch point: a marker at the predicted impact point
//   (alpha = gauge), if it is between the near and far planes and on screen.
// Viewport 0's camera decides the cockpit view; quirk: the cockpit eye is read from the first
// active viewport, and stays unset if there is none.
void __cdecl Craft_DrawHud(u32 player, DrawMsgArgs* drawArgs, ObjFrame* frame)
{
    if (g_LoopFlags & LOOP_NO_HUD)
        return;
#ifdef RE_EDITOR
    if (editor_Editing())               // no reticle while the level is edited
        return;
#endif
    SecondarySlot* s = &g_Secondary[(u8)player];
    if (s->cheat100 && Player_GetCraftType(0) == CRAFT_SPEEDER && !TowCable_IsIdle())
        return;
    HalView* v = drawArgs->view;
    f32 sx = (f32)v->width / 640.0f;
    f32 sy = (f32)v->height / 480.0f;
    HalVec3 pt[2];
    if (s->cheat100) {
        HalVec3 up;
        if (Player_GetCraftType(0) == CRAFT_SPEEDER) {
            up.x = frame->up.x * 0.35f;
            up.y = frame->up.y * 0.35f;
            up.z = frame->up.z * 0.35f;
        } else if (Player_GetCraftType(0) == CRAFT_T16) {
            up.x = frame->up.x * 0.7f;
            up.y = frame->up.y * 0.7f;
            up.z = frame->up.z * 0.7f;
        } else {
            up.z = 0.0f;
            up.y = 0.0f;
            up.x = 0.0f;
        }
        Hud_ReticlePoints(pt, frame, &up);
        f32 cot = Hud_Cot(v);
        for (u32 i = 0; i < 2; i++)
            Hud_Project(v, &pt[i], cot);
        Hud_Place(v, &s->hudSprites[0], &pt[0], 32.0f, sx, sy);
        Hud_SetColor(s->hudSprites[0].rgba, s->gauge, s->cheat100, s->state != 0, s->type == SECONDARY_BOMB && s->state,
                     s->power);
        Hud_Push(v, &s->hudSprites[0]);
        Hud_Place(v, &s->hudSprites[1], &pt[1], 16.0f, sx, sy);
        Hud_SetColor(s->hudSprites[1].rgba, s->gauge, s->cheat100, s->state != 0, s->type == SECONDARY_BOMB && s->state,
                     s->power);
        Hud_Push(v, &s->hudSprites[1]);
#ifdef RE_ENHANCEMENTS
        Lead_Draw(v, s, frame, &pt[1], cot);
#endif
    }
    switch (s->type) {
    case SECONDARY_HOMING_MISSILE:
    case SECONDARY_HOMING_TORPEDO: {
        if (!s->state)
            return;
        Hud_ReticlePoints(pt, frame, NULL);
        f32 cot = Hud_Cot(v);
        for (u32 i = 0; i < 2; i++)
            Hud_Project(v, &pt[i], cot);
        Hud_Place(v, &s->hudSprites[8], &pt[0], 32.0f, sx, sy);
        s->hudSprites[8].rgba[3] = (u8)(s32)((f32)s->gauge * s->power);
        Hud_Push(v, &s->hudSprites[8]);
        Hud_Place(v, &s->hudSprites[9], &pt[1], 16.0f, sx, sy);
        s->hudSprites[9].rgba[3] = s->hudSprites[8].rgba[3];
        Hud_Push(v, &s->hudSprites[9]);
        if (s->locked && Ref_GetId(s->lockRef) != NODE_NIL) {
            HalVec3 p = s->targetPos;
            HalVec3 t;
            cot = Hud_Cot(v);
            hal_MtxTransformPoint(&v->matrix, &p, &t);
            if (!(t.z < 0.1f)) {
                p.x = t.x * cot / t.z * 0.75f;
                p.y = t.y * cot / t.z;
                p.z = t.z;
                if (!(__builtin_fabs((double)p.x) > (double)1.1f) && !(__builtin_fabs((double)p.y) > (double)1.1f)) {
                    f32 k = 3.0f * cot / p.z;
                    if (k < 1.0f || k != k)
                        k = 1.0f;
                    else if (k > 5.0f)
                        k = 5.0f;
                    f32 ky = (f32)v->height * k / 480.0f;
                    f32 kx = (f32)v->width / 640.0f * k;
                    for (u32 i = 0; i < 5; i++) {
                        HudSprite* spr = &s->hudSprites[3 + i];
                        spr->x = (f32)(v->width / 2) * p.x + kLockMarkerOfs[i][0] * kx -
                                 (f32)kLockMarkerAnchor[i][0] * sx;
                        spr->y = (f32)(v->height / 2) * p.y + kLockMarkerOfs[i][1] * ky -
                                 (f32)kLockMarkerAnchor[i][1] * sy;
                        spr->scaleX = (f32)v->width * 0.003125f;
                        spr->scaleY = (f32)v->height * 0.004166667f;
                        Hud_Push(v, spr);
                    }
                    return;
                }
            }
            List_Free(s->lockRef);
            s->locked = 0;
            s->lockTarget = NODE_NIL;
        }
        return;
    }
    case SECONDARY_BOMB: {
        if (!s->state || !s->launchPoint)
            return;
        f32 cot = Hud_Cot(v);
        HalVec3 p;
        hal_MtxTransformPoint(&v->matrix, &s->targetPos, &p);
        if (!(p.z > v->zNear) || !(p.z < v->zFar))
            return;
        p.x = p.x * cot / p.z * 0.75f;
        p.y = p.y * cot / p.z;
        if (!(__builtin_fabs((double)p.x) < (double)1.1f) || !(__builtin_fabs((double)p.y) < (double)1.1f))
            return;
        Hud_Place(v, &s->hudSprites[2], &p, 20.0f, sx, sy);
        s->hudSprites[2].rgba[3] = s->gauge;
        Hud_Push(v, &s->hudSprites[2]);
        return;
    }
    default:
        return;
    }
}
RE_HOOK(0x00422AC6, Craft_DrawHud);

RE_FUNC(0x005697E0, u32, __fastcall, hal_MaterialFree, (u16 mat));

// 0x00423b20: frees the HUD materials (slot 0's mid only; slot 1's are never freed), each
// homing slot's lock reference and the charge sound emitter.
void __cdecl Secondary_Free(void)
{
    for (u32 i = 0; i < 10; i++)
        hal_MaterialFree(g_Secondary[0].mid[i]);
#ifdef RE_ENHANCEMENTS
    for (u32 i = 0; i < LEAD_PICTURES; i++) {
        if (s_leadTex[i] != HAL_MATERR)
            hal_MaterialFree(s_leadTex[i]);
        s_leadTex[i] = HAL_MATERR;
    }
#endif
    for (u32 slot = 0; slot < 2; slot++) {
        SecondarySlot* s = &g_Secondary[slot];
        if ((s->type == SECONDARY_HOMING_MISSILE || s->type == SECONDARY_HOMING_TORPEDO) && s->locked)
            List_Free(s->lockRef);
        if (s->emitterActive)
            sndRemoveEmitter(&s->emitter);
    }
}
RE_HOOK(0x00423B20, Secondary_Free);

// ---- slot setup (weapons2.c 0x004212a0..0x004218b4, 0x0042437b..) --------------------------
RE_FUNC(0x0046C343, u16, __cdecl, Texture_LoadResource, (const char* resName, const char* texName, u16 flags));
#define Hud_TexName(i)       ((const char*)RE_IMAGE_PTR(RE_IMAGE(0x005EA388, u32)[i]))   // [10] "ov/ov_target" .. "ov/ov_mtrack"

RE_VAR_DEF(0x00707AE0, 0x4F0, SecondarySlot[2], g_Secondary);

static inline void Hud_InitSprite(HudSprite* spr, u16* tex)
{
    spr->cols = 1;
    spr->rows = 1;
    spr->fog = 0;
    spr->flags = HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    spr->tiles = tex;
}

// 0x004215a3: back to idle (lock dropped for types 3 and 8); power 0 while player 0 flies the
// X-wing with closed S-foils (Craft_IsBoosting false), else 1.
void __cdecl Secondary_ResetSlot(SecondarySlot* s)
{
    switch (s->type) {
    case SECONDARY_HOMING_MISSILE:
    case SECONDARY_HOMING_TORPEDO:
        s->state = 0;
        s->locked = 0;
        s->quickShot = 0;
        break;
    case SECONDARY_CHARGED:
    case SECONDARY_MISSILE:
    case SECONDARY_BOMB:
    case SECONDARY_TORPEDO:
        s->state = 0;
        break;
    }
    if (Player_GetCraftType(0) == CRAFT_XWING && !Craft_IsBoosting(0))
        s->power = 0.0f;
    else
        s->power = 1.0f;
}
RE_HOOK(0x004215A3, Secondary_ResetSlot);

// 0x004212a0: weapon type, ammo (0xff unlimited) and the HUD sprites ("ov/ov_*" textures:
// reticle and lock reticle yellow, lock marker red with alpha 0xbe). Returns the type.
u8 __cdecl Secondary_Setup(u32 slot, u8 type, u8 ammo, u8 upgraded)
{
    SecondarySlot* l = &g_Secondary[(u8)slot];
    l->type = type;
    l->ammo = ammo;
    l->initialAmmo = ammo;
    l->upgraded = upgraded;
    l->cheat100 = (g_GameInfo.cheatFlags & CTRLF_CROSSHAIRS) != 0;
    l->fireOnRelease = (g_LoopFlags & LOOP_FIRE_ON_RELEASE) != 0;
    for (u32 i = 0; i < 10; i++) {
        l->mid[i] = Texture_LoadResource(Hud_TexName(i), NULL, 0x2000);
        if (l->mid[i] == HAL_MATERR)
            Assert_Fail("l->mid[i]!=HAL_MATERR", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\weapons2.c", 0x1b0);
    }
#ifdef RE_ENHANCEMENTS
    Lead_LoadPictures();
#endif
    Hud_InitSprite(&l->hudSprites[0], &l->mid[0]);
    l->hudSprites[1] = l->hudSprites[0];
    l->hudSprites[1].tiles = &l->mid[1];
    l->hudSprites[8] = l->hudSprites[0];
    l->hudSprites[8].tiles = &l->mid[8];
    l->hudSprites[8].rgba[0] = 0xff;
    l->hudSprites[8].rgba[1] = 0xd2;
    l->hudSprites[8].rgba[2] = 0;
    l->hudSprites[9] = l->hudSprites[8];
    l->hudSprites[9].tiles = &l->mid[9];
    l->hudSprites[2].cols = 1;
    l->hudSprites[2].rows = 1;
    l->hudSprites[2].fog = 0;
    l->hudSprites[2].flags = HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    l->hudSprites[2].rgba[0] = 0xff;
    l->hudSprites[2].rgba[1] = 0xd2;
    l->hudSprites[2].rgba[2] = 0;
    l->hudSprites[2].tiles = &l->mid[2];
    for (u32 i = 0; i < 5; i++) {
        HudSprite* spr = &l->hudSprites[3 + i];
        spr->cols = 1;
        spr->rows = 1;
        spr->fog = 0;
        spr->flags = HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
        spr->rgba[0] = 0xff;
        spr->rgba[1] = 0;
        spr->rgba[2] = 0;
        spr->rgba[3] = 0xbe;
        spr->tiles = &l->mid[3 + i];
    }
    Secondary_ResetSlot(l);
    for (u32 i = 0; i < 2; i++)
        g_Secondary[i].emitterActive = 0;
    return l->type;
}
RE_HOOK(0x004212A0, Secondary_Setup);

// 0x0042165b: slot 0 takes the profile's weapon; upgraded by cheat bit 0x800 (types 2, 3),
// 0x10000 (type 4) or 0x2000 (types 5, 8). Other slots get the same type, never upgraded.
u8 __cdecl Secondary_SetupFromProfile(u8 slot)
{
    u8 upgraded;
    if (slot == 0) {
        switch (g_ProfileSecondary) {
        case SECONDARY_MISSILE:
        case SECONDARY_HOMING_MISSILE:
            upgraded = (g_GameInfo.cheatFlags & CTRLF_ADV_MISSILES) != 0;
            break;
        case SECONDARY_BOMB:
            upgraded = (g_GameInfo.cheatFlags & CTRLF_ADV_BOMBS) != 0;
            break;
        case SECONDARY_TORPEDO:
        case SECONDARY_HOMING_TORPEDO:
            upgraded = (g_GameInfo.cheatFlags & CTRLF_ADV_TORPEDOES) != 0;
            break;
        default:
            upgraded = 0;
            break;
        }
    } else {
        upgraded = 0;
    }
    return Secondary_Setup(slot, g_ProfileSecondary, g_ProfileSecAmmo, upgraded);
}
RE_HOOK(0x0042165B, Secondary_SetupFromProfile);

// 0x0042171b: drops locks, stops the charge sound and resets both slots.
void __cdecl Secondary_FreeAll(void)
{
    for (u8 slot = 0; slot < 2; slot++) {
        SecondarySlot* s = &g_Secondary[slot];
        if ((s->type == SECONDARY_HOMING_MISSILE || s->type == SECONDARY_HOMING_TORPEDO) && s->locked)
            List_Free(s->lockRef);
        if (s->emitterActive) {
            sndRemoveEmitter(&s->emitter);
            s->emitterActive = 0;
        }
        Secondary_ResetSlot(s);
    }
}
RE_HOOK(0x0042171B, Secondary_FreeAll);

// 0x00421821
void __cdecl Secondary_ResetAll(void)
{
    for (u8 slot = 0; slot < 2; slot++)
        Secondary_ResetSlot(&g_Secondary[slot]);
}
RE_HOOK(0x00421821, Secondary_ResetAll);

// 0x00421865
void __cdecl Secondary_RestoreAmmo(void)
{
    for (u8 slot = 0; slot < 2; slot++)
        g_Secondary[slot].ammo = g_Secondary[slot].initialAmmo;
}
RE_HOOK(0x00421865, Secondary_RestoreAmmo);

// 0x0042437b: slot 0's predicted bomb impact point while the bomb sight is up.
u8 __cdecl Secondary_GetBombTarget(HalVec3* out)
{
    SecondarySlot* s = &g_Secondary[0];
    if (s->type == SECONDARY_BOMB && s->state && s->launchPoint) {
        *out = s->targetPos;
        return 1;
    }
    return 0;
}
RE_HOOK(0x0042437B, Secondary_GetBombTarget);

#ifdef RE_ENHANCEMENTS
// Not in the original, where only a bomb or flying upside down ends it: puts the bomb sight away. False if it is not up.
bool Secondary_CancelBomb(void)
{
    SecondarySlot* s = &g_Secondary[0];
    if (s->type != SECONDARY_BOMB || (s->state != SECLOCK_ARMING && s->state != SECLOCK_READY))
        return false;
    s->timer = s->state == SECLOCK_ARMING ? 0.5f - s->timer : 0.5f;     // it fades as after a bomb
    s->state = SECLOCK_COOLDOWN;
    Secondary_PlayEmpty();
    return true;
}

// Is the bomb sight up, not put away or fading after a bomb? `known`: `at` is where a bomb dropped now lands.
bool Secondary_BombSight(HalVec3* at, bool* known)
{
    const SecondarySlot* s = &g_Secondary[0];
    if (s->type != SECONDARY_BOMB || (s->state != SECLOCK_ARMING && s->state != SECLOCK_READY))
        return false;
    *known = s->launchPoint != 0;
    *at = s->targetPos;
    return true;
}
#endif

// 0x004243c7: slot 0 is a bomb bay and armed.
u8 __cdecl Secondary_IsType4Active(void)
{
    return g_Secondary[0].type == SECONDARY_BOMB && g_Secondary[0].state;
}
RE_HOOK(0x004243C7, Secondary_IsType4Active);

// 0x004243fa
u8 __cdecl Secondary_GetAmmo(void)
{
    return g_Secondary[0].ammo;
}
RE_HOOK(0x004243FA, Secondary_GetAmmo);

// 0x00424410: 0 only while the player's X-wing S-foils are closed (state 1) and more than
// 95 % through the move; the X-wing then flies faster and its secondary is offline.
u8 __cdecl Craft_IsBoosting(u8 player)
{
    if (g_XwingFoilsClosed[player] == 1 && g_XwingFoilT[player] > 0.95f)
        return 0;
    return 1;
}
RE_HOOK(0x00424410, Craft_IsBoosting);

// 0x0042268f: lock-on search over the object lists named by g_LockLists (0x5ea418: lists 31, 5,
// 6, 7; the list index is the target class). A candidate is visible (flag 0x100 clear), 0..20
// away and within acos(0.985) (~10 deg) of the forward axis; the nearest wins (ties: the later
// one). While the current target is still a candidate, a different nearest one takes over only
// after slot->lockSwitchTime reaches 2 s. Returns the new target id (0xffff: none).
#define k_lockMinDist  RE_GLOBAL(0x005BF820, f32)   // 0.0
#define k_lockMaxDist  RE_GLOBAL(0x005BF848, f32)   // 20.0
#define k_lockMinDot   RE_GLOBAL(0x005BF84C, f32)   // 0.985
#define k_lockSwitch   RE_GLOBAL(0x005BF850, f32)   // 2.0 s; same constant as k_bombDrop
#define g_LockLists    RE_ARRAY(0x005EA418, s16)    // object list kinds, -1 terminated
u16 __cdecl Secondary_FindTarget(ObjBody* body, u16 curTarget, HalVec3* outPos, SecondarySlot* slot,
                                 u8* outClass, f32 dt)
{
    u16 best = NODE_NIL;
    bool curSeen = false;
    f32 bestDist = 0.0f;
    HalVec3 bestPos = {}, curPos = {};
    u8 bestClass = 0, curClass = 0;
    for (s32 cls = 0; g_LockLists[cls] != -1; cls++) {
        ObjListIter it;
        for (u16 id = List_First(g_ObjListIds[(u16)g_LockLists[cls]], &it); id != NODE_NIL; id = List_Next(&it)) {
            GameObj* obj = Obj_Get(id);
            if (obj->flags & OBJF_NO_TARGET)
                continue;
            HalVec3 c;
            if (obj->inst == NULL)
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
            if (best == NODE_NIL || bestDist >= dist) {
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
    if (best != NODE_NIL) {
        *outPos = bestPos;
        *outClass = bestClass;
    }
    return best;
}
RE_HOOK(0x0042268F, Secondary_FindTarget);
