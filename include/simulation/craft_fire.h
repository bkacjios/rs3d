// simulation: helpers of the per-craft FireLasers functions (src/craft/<craft>.cpp).
#pragma once
#include "simulation/craft_obj.h"

// Projectile spawn (weapons.c, still original). params: 3 floats (scaled by the weapon code),
// flags 1 for the player's lasers [I], speed in units per second [I]. Returns the object id.
RE_FUNC(0x004C3D33, s32, __cdecl, Weapon_Fire,
        (s32 type, s16 ownerId, ObjFrame* frame, const void* params, u16 flags, f32 speed));
// pos += the craft-local offset `local` (x along up x fwd, y along up, z along fwd); `cv` is read
// as a frame 4 bytes before its body (fwd at +0x10, up at +0x1c). Used for the cockpit view,
// whose guns sit off the model's locators.
RE_FUNC(0x0040E38B, void, __cdecl, Craft_LocalToWorld, (HalVec3* pos, const void* local, CraftVars* cv));
// renderer, __fastcall: q = rotation by deg around the unit axis
RE_FUNC(0x00568CE0, void, __fastcall, hal_QuatFromUnitAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));

// Gun locator of the craft model.
static inline void Craft_GunLocator(CraftVars* cv, const char* name, s32 sub, ObjFrame* out)
{
    Model_GetLocator(cv->inst, const_cast<char*>(name), sub, out, nullptr, 0);
}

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
}

static inline bool Craft_InCockpit(s32 player)
{
    return Viewport_Camera(player)[2] == 3;
}

static inline void Craft_StoreShotPos(f32* out, const ObjFrame* shot)
{
    out[0] = shot->pos.x;
    out[1] = shot->pos.y;
    out[2] = shot->pos.z;
}
