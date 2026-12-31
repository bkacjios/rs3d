// helpers of the per-craft FireLasers functions (src/craft/<craft>.c).
#pragma once
#include "craft/craft_obj.h"
#include "main/actions.h"

// Projectile spawn (weapons.c, still original). params: 3 floats (scaled by the weapon code),
// flags 1 for the player's lasers [I], speed in units per second [I], damageScale multiplies
// the damage (ftol(damage * scale)): the lasers pass cv->damageScale. Returns the object id.
RE_FUNC(0x004C3D33, s32, __cdecl, Weapon_Fire,
        (s32 type, s16 ownerId, ObjFrame* frame, const void* params, u16 flags, f32 speed, f32 damageScale));
// pos += the craft-local offset `local` (x along up x fwd, y along up, z along fwd); `cv` is read
// as a frame 4 bytes before its body (fwd at +0x10, up at +0x1c). Used for the cockpit view,
// whose guns sit off the model's locators.
void __cdecl Craft_LocalToWorld(HalVec3* pos, const void* local, CraftVars* cv);   // cockpit.c
// __fastcall: q = rotation by deg around the unit axis
RE_FUNC(0x00568CE0, void, __fastcall, hal_QuatFromUnitAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));

// Gun locator of the craft model.
static inline void Craft_GunLocator(CraftVars* cv, const char* name, s32 sub, ObjFrame* out)
{
    Model_GetLocator(cv->inst, ((char*)(name)), sub, out, NULL, 0);
}

#ifdef RE_ENHANCEMENTS
extern bool g_ShotHelped;       // xwing.c: the shot being made is turned to a target already (Lead_Aim leaves it alone)
#endif

// Auto-aim: turn the shot (fwd and up) toward `target` by `gain` of the angle between them.
// The original computes acos(dot) * 57.29578 into a float, then multiplies by the gain.
static inline void Laser_TurnToward(ObjFrame* shot, const HalVec3* target, f32 gain)
{
    HalVec3 dir;
    dir.x = target->x - shot->pos.x;
    dir.y = target->y - shot->pos.y;
    dir.z = target->z - shot->pos.z;
    hal_VecNormalize(&dir);
    f32 angle = Math_Acos(hal_VecDot(&shot->fwd, &dir)) * 57.295776f;
    HalVec3 axis;
    hal_VecCross(&axis, &shot->fwd, &dir);
    HalQuat q;
    hal_QuatFromAxisAngle(&q, &axis, angle * gain);
    HalVec3 v = shot->fwd;
    hal_QuatRotateVector(&q, &v, &shot->fwd);
    v = shot->up;
    hal_QuatRotateVector(&q, &v, &shot->up);
#ifdef RE_ENHANCEMENTS
    g_ShotHelped = true;
#endif
}

static inline bool Craft_InCockpit(s32 player)
{
    return Viewport_Camera(player)->mode == CAMMODE_COCKPIT;
}

static inline void Craft_StoreShotPos(f32* out, const ObjFrame* shot)
{
    out[0] = shot->pos.x;
    out[1] = shot->pos.y;
    out[2] = shot->pos.z;
}

// ---- per-frame weapon update shared by the <craft>_Update functions ---------------------------
RE_VAR(0x00707AE0, SecondarySlot[2], g_Secondary);
// 0x004218b4 (xwing.c): secondary weapon state machine; nonzero when a shot goes off this frame.
u8 __cdecl Secondary_Update(s32 slot, f32 dt, ObjBody* body, ModelInst* inst, s32 held, u16* outTarget,
                            u16 objId);
#ifdef RE_ENHANCEMENTS
bool Secondary_CancelBomb(void);     // xwing.c: the fire mode button while the bomb sight is up
#endif
// 0x00423bf6 (xwing.c): launches the secondary weapon `type` from locator "scnd" sub `gun`.
void __cdecl Secondary_Fire(s32 slot, u16 objId, ObjBody* body, ModelInst* inst, s32 type, s32 gun, u16 target);
// 0x0040c5d6 (awing.c): auto-aim target ahead of the craft (OBJLIST_ATTACHED and the three enemy lists); returns its id
// or 0xffff and the lead-corrected aim point. side 1: only targets not above the hull plane,
// 2: only those not below it, 0: any.
u16 __cdecl Craft_FindAimTarget(ObjBody* body, HalVec3* aimPos, u16 currentId, f32 maxDist, f32 minDot,
                                f32 shotSpeed, u8 side);
// 0x0040c8fc: Craft_FindAimTarget with side 0.
u16 __cdecl Craft_FindAimTargetW(ObjBody* body, HalVec3* aimPos, u16 currentId, f32 maxDist, f32 minDot,
                                 f32 shotSpeed);

// Refire countdown: true when the fire button may shoot this frame. The original compares
// timer <= 0 with fcomp, so a NaN timer also fires.
static inline bool Craft_LaserTrigger(CraftVars* cv, s32 player, f32 dt)
{
    if (cv->refireTimer > 0.0f) {
        cv->refireTimer -= dt;
        return false;
    }
    return Ctrl_IsActionDown(player, ACT_FIRE) != 0;
}

// Secondary weapon (action 0xe): Secondary_Update locks the target and says when to fire.
static inline void Craft_UpdateSecondary(CraftVars* cv, s32 player, f32 dt)
{
    u16 target;
    if (Secondary_Update(0, dt, &cv->body, cv->inst, Ctrl_IsActionDown(player, ACT_SECONDARY), &target,
                           cv->objId)) {
        Secondary_Fire(0, cv->objId, &cv->body, cv->inst, cv->secondaryType, cv->gunIndex, target);
        FF_PlayEffect(9, -1, -1, -1, 0);
    }
}

static inline bool Craft_IsPlayerControlled(CraftVars* cv)
{
    return (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) != 0;
}

// Speech line once per cooldown; returns nonzero when it was queued.
// cockpit.c: pilot speech
u8 __cdecl Craft_SayOnce(s32 line, u16 prio);
void __cdecl Craft_SayWarning(s32 line, u16 prio);
void __cdecl Craft_ResetSayOnce(s32 line);
void __cdecl Craft_PlayForceEffect(CraftVars* cv, s32 effect);
void __cdecl Craft_StopForceEffects(void);
void __cdecl Craft_SetKnockback(u32 player, f32* v);
