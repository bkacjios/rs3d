// Player flight model (src/craft/cockpit.c, 0x0040e09d..0x00415750). Decompiled from
// ROGUE SQUADRON.EXE v1.0 and checked instruction by instruction against the disassembly.
// See docs/sim.md "Flight model" for the overview and the constants.
//
// Conventions of this code:
//  - The world y axis points down: altitude = -pos.y.
//  - Angles are degrees. CraftVars yaw/pitch/roll (+0xcc) and their rates (+0xd8) follow the
//    Mtx_FromEuler order (heading, elevation, roll).
//  - The orientation matrix is Player_Craft(cv->player)->orient (rows m[0..8]); its columns are
//    right (m0,m3,m6), up (m1,m4,m7) and forward (m2,m5,m8).
#include <math.h>
#include "craft/craft_fn.h"
#include "main/viewport.h"
#include "main/sfx.h"
#include "ai/ai.h"   // Obj_SetFlag10 / Obj_ClearFlag10
#include "craft/cockpit_view.h"
#include "world/level_actors.h"
#include "main/camera.h"
#include "main/frame_step.h"
#include "world/world_map.h"
#include "world/level_actors.h"
#include "main/actions.h"
#include "main/game.h"
#include "main/renderfx.h"
#include "sdl/gyro.h"
#include "craft/tie_variants.h"
#include "craft/slave1.h"

// Constant table at 0x5bf458 (float unless noted)
static const f32 k_radToDeg = 57.29578f;      // 5bf48c
static const f32 k_radToDeg2 = 57.295776f;    // 5bf4f4 (a second, slightly different literal)

// ---------------------------------------------------------------------------------------------
// 0x0040ebe8: shields recharge for the craft types 0, 1, 5 and 8, at maxHealth/180 per second,
// unless the craft is destroyed, the difficulty is 3, or regeneration is off.
void __cdecl Craft_RegenShields(CraftVars* cv, f32 dt)
{
    if (!(cv->health > 0.0f))
        return;
    if (g_Difficulty == 3)
        return;
    if (cv->health == cv->maxHealth)
        return;
    if (g_RegenEnabled == 0)
        return;
    switch (cv->craftType) {
#ifdef RE_V10
    case CRAFT_XWING: case CRAFT_YWING: case CRAFT_FALCON:
#else
    case CRAFT_XWING: case CRAFT_YWING: case CRAFT_FALCON: case CRAFT_NABOO:
#endif
        cv->health = (cv->maxHealth / 180.0f) * dt + cv->health;
        if (cv->health > cv->maxHealth)
            cv->health = cv->maxHealth;
        break;
    }
}
RE_HOOK(0x0040EBE8, Craft_RegenShields);

// ---------------------------------------------------------------------------------------------
// 0x00410f71: outside the level box the craft gets CRAFTST_OUT_OF_BOUNDS and turns back toward
// the level centre (yaw rate = remaining angle per second), unless it is steeper than 10 degrees
// or already within ~5 degrees of the centre heading.
void __cdecl Craft_SteerInBounds(CraftVars* cv, f32 dt)
{
    HalVec3* pos = &cv->body.frame.pos;
    f32 outside = 0.0f;
    if (pos->x < g_LevelMinX)
        outside = g_LevelMinX - pos->x;
    if (pos->x > g_LevelMaxX)
        outside = pos->x - g_LevelMaxX;
    if (pos->z < g_LevelMinZ)
        outside = g_LevelMinZ - pos->z;
    if (pos->z > g_LevelMaxZ)
        outside = pos->z - g_LevelMaxZ;

    HalMatrix* m = &Player_Craft(cv->player)->orient;
    HalVec3 a = { m->m[0], m->m[3], m->m[6] };   // right
    HalVec3 b = { 0.0f, -1.0f, 0.0f };
    f32 bank = (f32)fabs(Math_Asin(hal_VecDot(&a, &b)) * k_radToDeg);

    if (outside > 0.0f) {
        cv->statusFlags |= CRAFTST_OUT_OF_BOUNDS;
        a.x = g_LevelCentre.x - pos->x;
        a.y = g_LevelCentre.y - pos->y;
        a.z = g_LevelCentre.z - pos->z;
        a.y = 0.0f;
        Vec_SafeNormalize(&a);                   // horizontal direction to the centre
        b = cv->body.frame.fwd;
        b.y = 0.0f;
        Vec_SafeNormalize(&b);                   // horizontal heading
        f32 cosToCentre = hal_VecDot(&b, &a);
        f32 side = a.x * b.z - a.z * b.x;
        if (cosToCentre < 0.9961946f && bank < 10.0f) {
            f32 angle = 90.0f - Math_Asin(cosToCentre) * k_radToDeg;
            if (side < 0.0f)
                cv->yawRate = angle * dt;
            else
                cv->yawRate = -(angle * dt);
        }
    } else {
        cv->statusFlags &= ~CRAFTST_OUT_OF_BOUNDS;
    }
}
RE_HOOK(0x00410F71, Craft_SteerInBounds);

#ifdef RE_ENHANCEMENTS
// The ships the original does not have hang up to 0.17 below their centre, its own 0.02 to 0.1. The original goes by the centre
// near the ground: such a ship would be half under water before the spray starts, or before it is pushed out.
static bool Craft_IsAdded(const CraftVars* cv)
{
#ifdef RE_SLAVE1
    if (cv->craftType == CRAFT_NABOO && g_Slave1Selected)
        return true;
#endif
    return cv->craftType == CRAFT_TIE && tie_Variant() != tie_VariantInfo(TIEV_INTERCEPTOR);
}

// How far the hull reaches below the centre as it is turned now: a rounded box.
static f32 Craft_HullBelow(const CraftVars* cv)
{
    const ModelDef* def = cv->inst->def;
    const f32* m = Player_Craft(cv->player)->orient.m;
    const f32 x = m[3], y = m[4], z = m[5];         // the world's down (+y) in the ship's axes
    const f32 hx = (def->boxMax.x - def->boxMin.x) * 0.5f * x, hy = (def->boxMax.y - def->boxMin.y) * 0.5f * y,
              hz = (def->boxMax.z - def->boxMin.z) * 0.5f * z;
    const f32 mid = (def->boxMax.x + def->boxMin.x) * 0.5f * x + (def->boxMax.y + def->boxMin.y) * 0.5f * y +
                    (def->boxMax.z + def->boxMin.z) * 0.5f * z;
    return (mid + __builtin_sqrtf(hx * hx + hy * hy + hz * hz)) * 0.0125f;      // the scale of Craft_UpdateMatrix
}

// Lifts the ship until its hull is out of the ground or the water, smoothly when it is deep in.
static void Craft_LiftHull(CraftVars* cv, f32 dt)
{
    if (cv->statusFlags & (CRAFTST_DYING | CRAFTST_CRASHED | CRAFTST_EXPLODED))
        return;
    HalVec3* pos = &cv->body.frame.pos;
    f32 deep = pos->y + Craft_HullBelow(cv) + 0.005f - World_GetHeight(pos->x, pos->z, g_HeightCache, 0);
    if (deep > 6.0f * dt)
        deep = 6.0f * dt;
    if (deep > 0.0f)
        pos->y -= deep;
}
#endif

// ---------------------------------------------------------------------------------------------
// 0x004113b5: altitude limits and ground following. *pitch, *yaw and *roll are Craft_Fly's
// copies of the angles from before this frame's rates were applied.
//  - Scrape effects and sound when the ground is close below the craft.
//  - Flying craft: a soft ceiling (g_CraftMinY) and floor (g_CraftMaxY), each 2.5 units deep,
//    bend the forward vector toward level and scale the pitch.
//  - Ground craft (types 3, 4): hover hoverHeight above the ground 10 frames ahead; the smoothed
//    ground normals under the craft give the target pitch and roll.
void __cdecl Craft_LimitAltitude(CraftVars* cv, f32 dt, f32* pitch, f32* yaw, f32* roll,
                                 u8* autoPitch, u8* autoLevel)
{
    HalVec3 zero = { 0.0f, 0.0f, 0.0f };
    const f32 frames = Frame_Steps(dt);
    WorldHit ground[2];                          // under the craft, and 10 frames ahead

    Craft_UpdateScrapeSound(cv);
    f32 clearance = World_GetHeight(cv->body.frame.pos.x, cv->body.frame.pos.z, g_HeightCache, 0)
                    - cv->body.frame.pos.y;

    // Surface impact effect parameters per craft type
    f32 sfxSize = 0.4f;
    f32 scrapeHeight = 0.2f;
    f32 sfxScale = 0.7f;
    switch (cv->craftType) {
    case CRAFT_XWING:
    case CRAFT_YWING:
        break;
    case CRAFT_AWING:
        sfxSize = 0.2f;
        break;
    case CRAFT_VWING:
        scrapeHeight = 0.3f;
        break;
    case CRAFT_SPEEDER:                                      // snowspeeder: its own effect, low to the ground
        scrapeHeight = 0.25f;
        sfxSize = -0.2f;
        sfxScale = 0.2f;
        if (clearance < scrapeHeight) {
            if (Viewport_Camera(0)->mode != CAMMODE_COCKPIT)
                Sfx_SpawnSurfaceImpact(cv->objId, &cv->body.frame.pos, sfxSize, 4.0f, -85.0f,
                                       0.05f, 0.2f, &zero, sfxScale);
            Craft_PlayScrapeSound(cv);
        } else {
            Craft_StopScrapeSound(cv);
        }
        scrapeHeight = -10.0f;                   // never true below
        break;
    case CRAFT_FALCON:
        scrapeHeight = 0.4f;
        sfxSize = 1.0f;
        sfxScale = 1.8f;
        break;
    case CRAFT_TIE:
        sfxSize = 0.2f;
        sfxScale = 0.5f;
        break;
    case CRAFT_T16:
        sfxSize = 0.5f;
        scrapeHeight = 0.4f;
        sfxScale = 1.0f;
        break;
#ifndef RE_V10
    case CRAFT_NABOO:
        sfxSize = 0.2f;
        sfxScale = 0.2f;
        break;
#endif
    }
#ifdef RE_ENHANCEMENTS
    if (Craft_IsAdded(cv)) {
        // As the X-wing: from its belly (0.04 below the centre), as wide as the ship.
        const f32 below = Craft_HullBelow(cv) - 0.04f;
        const f32* m = Player_Craft(cv->player)->orient.m;
        const ModelDef* def = cv->inst->def;
        const f32 drop = below > 0.0f ? below : 0.0f;
        HalVec3 offset = {m[3] * drop, m[4] * drop, m[5] * drop};   // straight down, in the ship's axes
        ObjBody at = cv->body;
        at.frame.pos.y += drop;
        sfxSize = (def->boxMax.x - def->boxMin.x) * 0.0125f;
        if (clearance - drop < scrapeHeight) {
            if (Viewport_Camera(0)->mode != CAMMODE_COCKPIT)
                Sfx_SpawnSurfaceImpact(cv->objId, &at.frame.pos, sfxSize, 10.0f, 60.0f, 0.2f, 0.5f, &offset, 0.3f + sfxSize);
            Craft_PlayScrapeSound(cv);
        } else {
            Craft_StopScrapeSound(cv);
        }
    } else
#endif
    if (clearance < scrapeHeight) {
        if (Viewport_Camera(0)->mode != CAMMODE_COCKPIT)
            Sfx_SpawnSurfaceImpact(cv->objId, &cv->body.frame.pos, sfxSize, 10.0f, 60.0f, 0.2f,
                                   0.5f, &zero, sfxScale);
        Craft_PlayScrapeSound(cv);
    } else {
        Craft_StopScrapeSound(cv);
    }

    f32 ceiling;                                 // highest allowed altitude
    f32 floorAlt;                                // lowest allowed altitude (flying craft)
    f32 groundAhead = 0.0f;                      // -height of the ground one frame ahead
    if (cv->craftType < CRAFT_VWING || cv->craftType > CRAFT_SPEEDER) {
        floorAlt = -g_CraftMaxY;
        ceiling = -g_CraftMinY;
        cv->altitude = -cv->body.frame.pos.y;
    } else {
        f32 step = cv->speed * dt;
        f32 x = cv->body.frame.fwd.x * step + cv->body.frame.pos.x;
        f32 z = cv->body.frame.fwd.z * step + cv->body.frame.pos.z;   // (y is computed and unused)
        groundAhead = -World_GetHeightEx(x, z, g_HeightCache, &ground[0]);
        floorAlt = -g_CraftMaxY;
        ceiling = cv->hoverHeight + groundAhead;
        if (-g_CraftMinY < ceiling)
            ceiling = -g_CraftMinY;
        cv->altitude = -cv->body.frame.pos.y;
        step = cv->speed * Frame_StepTime(dt) * 10.0f;
        x = cv->body.frame.fwd.x * step + cv->body.frame.pos.x;
        z = cv->body.frame.fwd.z * step + cv->body.frame.pos.z;
        World_GetHeightEx(x, z, g_HeightCache, &ground[1]);
    }

    f32 t;
    HalVec3 oldFwd, axis;
    HalQuat q;
    if (!(ceiling - 2.5f > cv->altitude)) {
        // Within 2.5 of the ceiling: t falls from 1 to 0 at the ceiling.
        if (cv->altitude < ceiling)
            t = 1.0f - (cv->altitude - (ceiling - 2.5f)) / 2.5f;
        else
            t = 0.0f;
        if (cv->body.frame.fwd.y < 0.0f && cv->speed > 0.0f) {    // climbing
            oldFwd = cv->body.frame.fwd;
            cv->body.frame.fwd.y = cv->body.frame.fwd.y * Frame_Factor(t, frames);
            hal_VecNormalize(&cv->body.frame.fwd);
            hal_VecCross(&axis, &oldFwd, &cv->body.frame.fwd);
            f32 angle = Math_Acos(hal_VecDot(&oldFwd, &cv->body.frame.fwd)) * k_radToDeg2;
            hal_QuatFromAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &oldFwd, &cv->body.frame.fwd);
            oldFwd = cv->body.frame.up;
            hal_QuatRotateVector(&q, &oldFwd, &cv->body.frame.up);
            *pitch = *pitch * Frame_Factor(t, frames);
            if (cv->pitchRate < 0.0f)
                cv->pitchRate = cv->pitchRate * t;
        }
        if (t == 0.0f)
            cv->body.frame.pos.y = (cv->altitude - ceiling) * (1.0f - Frame_Factor(0.5f, frames)) + cv->body.frame.pos.y;
    } else if (cv->craftType == CRAFT_SPEEDER || cv->craftType == CRAFT_VWING) {
        // Ground craft: follow the ground ahead.
        f32 above = -groundAhead - cv->body.frame.pos.y;
        f32 far, near;
        if (cv->craftType == CRAFT_SPEEDER) {
            far = 0.5f;
            near = 0.25f;
        } else {
            far = 0.7f;
            near = 0.35f;
        }
        if (!(above > far)) {
            if (above > near)
                t = (far - above) / (far - near);
            else
                t = 1.0f;

            if (cv->groundNormalValid == 0) {
                cv->groundNormal[0] = ground[0].normal;
                cv->groundNormal[1] = ground[1].normal;
                cv->groundNormalValid = 1;
            } else {
                // Move each component toward the new sample by at most dt/2.
                for (u32 i = 0; i < 2; i++) {
                    f32* cur = &cv->groundNormal[i].x;
                    f32* target = &ground[i].normal.x;
                    for (int k = 0; k < 3; k++) {
                        if (cur[k] < target[k]) {
                            cur[k] = dt * 0.5f + cur[k];
                            if (cur[k] > target[k])
                                cur[k] = target[k];
                        } else if (cur[k] > target[k]) {
                            cur[k] = cur[k] - dt * 0.5f;
                            if (cur[k] < target[k])
                                cur[k] = target[k];
                        }
                    }
                    hal_VecNormalize(&cv->groundNormal[i]);
                }
            }

            // Slope along and across the heading, 60/40 from under the craft and ahead.
            HalVec3 dir;
            dir.x = (f32)crt_sin((double)(*yaw * -0.017453292f));
            dir.y = 0.0f;
            dir.z = (f32)crt_cos((double)(*yaw * -0.017453292f));
            f32 pitchNear = -Math_Asin(hal_VecDot(&cv->groundNormal[0], &dir)) * k_radToDeg2;
            f32 pitchFar = -Math_Asin(hal_VecDot(&cv->groundNormal[1], &dir)) * k_radToDeg2;
            f32 tmp = dir.z;
            dir.z = -dir.x;
            dir.x = tmp;
            f32 rollNear = -Math_Asin(hal_VecDot(&cv->groundNormal[0], &dir)) * k_radToDeg2;
            f32 rollFar = -Math_Asin(hal_VecDot(&cv->groundNormal[1], &dir)) * k_radToDeg2;
            f32 groundPitch = 0.6f * pitchNear + 0.4f * pitchFar;
            f32 groundRoll = -(0.6f * rollNear + 0.4f * rollFar);

            if (cv->pitchRate > 0.0f)
                cv->pitchRate = 0.0f;

            if (g_CtrlAxes[0][0] < -0.2f) {
                g_GroundPitchBlend = 0.0f;       // stick pulled: the player pitches freely
            } else {
                if (g_GroundPitchBlend != t) {
                    if (g_GroundPitchBlend < t) {
                        g_GroundPitchBlend = 1.25f * dt + g_GroundPitchBlend;
                        if (g_GroundPitchBlend > t)
                            g_GroundPitchBlend = t;
                    } else {
                        g_GroundPitchBlend = g_GroundPitchBlend - 1.25f * dt;
                        if (g_GroundPitchBlend < t)
                            g_GroundPitchBlend = t;
                    }
                }
                *autoPitch = 0;
                f32 keep = Frame_Factor(1.0f - g_GroundPitchBlend, frames);
                *pitch = keep * *pitch + groundPitch * (1.0f - keep);
            }

            if (fabs(g_CtrlAxes[0][1]) > 0.2f) {
                g_GroundRollBlend = 0.0f;
            } else {
                if (g_GroundRollBlend != t) {
                    if (g_GroundRollBlend < t) {
                        g_GroundRollBlend = 1.0f * dt + g_GroundRollBlend;
                        if (g_GroundRollBlend > t)
                            g_GroundRollBlend = t;
                    } else {
                        g_GroundRollBlend = g_GroundRollBlend - 1.0f * dt;
                        if (g_GroundRollBlend < t)
                            g_GroundRollBlend = t;
                    }
                }
                *autoLevel = 0;
                f32 keep = Frame_Factor(1.0f - g_GroundRollBlend, frames);
                *roll = keep * *roll + groundRoll * (1.0f - keep);
            }

            if (t == 1.0f)
                cv->body.frame.pos.y = cv->body.frame.pos.y - (near - above) * (1.0f - Frame_Factor(0.5f, frames));
        }
    } else if (floorAlt - 2.5f > cv->altitude) {
        // Within 2.5 of the floor: same bend for a descending craft.
        if (cv->altitude < floorAlt)
            t = 1.0f - (floorAlt - cv->altitude) / 2.5f;
        else
            t = 0.0f;
        if (cv->body.frame.fwd.y > 0.0f && cv->speed > 0.0f) {
            oldFwd = cv->body.frame.fwd;
            cv->body.frame.fwd.y = cv->body.frame.fwd.y * Frame_Factor(t, frames);
            hal_VecNormalize(&cv->body.frame.fwd);
            hal_VecCross(&axis, &oldFwd, &cv->body.frame.fwd);
            f32 angle = Math_Acos(hal_VecDot(&oldFwd, &cv->body.frame.fwd)) * k_radToDeg2;
            hal_QuatFromAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &oldFwd, &cv->body.frame.fwd);
            oldFwd = cv->body.frame.up;
            hal_QuatRotateVector(&q, &oldFwd, &cv->body.frame.up);
            *pitch = *pitch * Frame_Factor(t, frames);
            if (cv->pitchRate > 0.0f)
                cv->pitchRate = cv->pitchRate * t;
        }
        if (t == 0.0f)
            cv->body.frame.pos.y = cv->body.frame.pos.y - (cv->altitude - floorAlt) * (1.0f - Frame_Factor(0.5f, frames));
    }

    Player_Craft(cv->player)->orient.t = cv->body.frame.pos;
}
RE_HOOK(0x004113B5, Craft_LimitAltitude);

// ---------------------------------------------------------------------------------------------
// 0x00412571: player matrix = orientation (with the position) times a uniform model scale,
// written to the model instance; the angles are copied for other code.
void __cdecl Craft_UpdateMatrix(CraftVars* cv)
{
    HalMatrix scale;
    HalMatrix* m = &Player_Craft(cv->player)->orient;
    m->t = cv->body.frame.pos;
    if (cv->craftType == CRAFT_FALCON)
        hal_MtxSetScale(&scale, 0.021875f, 0.021875f, 0.021875f);   // Falcon
    else
        hal_MtxSetScale(&scale, 0.0125f, 0.0125f, 0.0125f);
    hal_MtxMul(m, &scale, ModelInst_Matrix(cv->inst));
    CraftVars* p = Player_Craft(cv->player);
    p->eulerCopy[0] = cv->yaw;
    p->eulerCopy[1] = cv->pitch;
    p->eulerCopy[2] = cv->roll;
}
RE_HOOK(0x00412571, Craft_UpdateMatrix);

#ifdef RE_ENHANCEMENTS
// Degrees the original still turns the craft for an impulse: it takes `decay` off, then adds the rest, every frame.
static f32 Craft_ImpulseLeft(f32 impulse, f32 decay)
{
    f32 sum = 0.0f;
    if (decay > 0.0f)
        for (impulse -= decay; impulse > 0.0f; impulse -= decay)
            sum += impulse;
    return sum;
}

// Decays a hit impulse by `frames` steps and returns the turn for this frame. In total a hit turns the craft as far as
// in the original, at any frame rate.
static f32 Craft_TakeImpulse(f32* impulse, f32 decay, f32 frames)
{
    f32 sign = *impulse < 0.0f ? -1.0f : 1.0f;
    f32 was = *impulse * sign;
    f32 now = was - decay * frames;
    if (now < 0.0f)
        now = 0.0f;
    *impulse = now * sign;
    return (Craft_ImpulseLeft(was, decay) - Craft_ImpulseLeft(now, decay)) * sign;
}
#endif

// ---------------------------------------------------------------------------------------------
// 0x0040ecce: one frame of player flight.
//  1. Stick (with dead zones, squared response) gives yaw, pitch and roll rates; banking turns
//     add a pitch pull ("bank pull") in the third-person views.
//  2. Assists: auto pitch levelling, auto roll levelling, bank limit, pitch limit.
//  3. Craft_SteerInBounds, Craft_LimitAltitude, Craft_Collide (damage, crash, death).
//  4. The rates rotate the orientation matrix (about a horizontal bank axis, the craft's own
//     axes, or plain Euler angles for craft types 3 and 4); the craft moves speed*dt along fwd.
// Rates are degrees per second until step 1 ends, then degrees per frame.
void __cdecl Craft_Fly(CraftVars* cv, f32 dt)
{
    u8 autoLevel = 0;            // roll back to level this frame
    u8 rightDown = 0;            // dot(right column, (0,-1,0)) > 0
    ObjBody* body = &cv->body;
    f32 bankPull = 0.0f;         // pitch rate taken off while banked (third-person turns)
    f32 bankTarget = 0.0f;
    f32 rollStep = 0.0f;

    if (g_LoopMode == LOOPMODE_CUTSCENE)
        return;

    if (cv->crashGrace > 0.0f && cv->crashGrace < 1.0f) {
        cv->crashGrace = cv->crashGrace - dt;
        if (cv->crashGrace < 0.0f)
            cv->crashGrace = 0.0f;
    }

    const s32 p = cv->player;

    // Dead zones. Quirk: the pitch axis subtracts deadzoneX on its positive side.
    f32 turnIn, pitchIn;
    if (cv->deadzoneX < fabs(g_CtrlAxes[p][1])) {
        f32 dz = (g_CtrlAxes[p][1] > 0.0f) ? cv->deadzoneX : -cv->deadzoneX;
        turnIn = g_CtrlAxes[p][1] - dz;
    } else {
        turnIn = 0.0f;
    }
    if (cv->deadzoneY < fabs(g_CtrlAxes[p][0])) {
        f32 dz = (g_CtrlAxes[p][0] > 0.0f) ? cv->deadzoneX : -cv->deadzoneY;
        pitchIn = g_CtrlAxes[p][0] - dz;
    } else {
        pitchIn = 0.0f;
    }
    if (Viewport_Camera(p)->mode == CAMMODE_COCKPIT || Viewport_Camera(p)->mode == CAMMODE_CHASE_2) {   // cockpit views
        turnIn = turnIn * 0.85f;
        pitchIn = pitchIn * 0.85f;
    }
    if (!(g_PlayerCtrlFlags[p] & CTRLF_LINEAR_STICK) && (cv->craftType < CRAFT_VWING || cv->craftType > CRAFT_SPEEDER)) {
        turnIn = (f32)(fabs(turnIn) * (double)turnIn);
        pitchIn = (f32)(fabs(pitchIn) * (double)pitchIn);
    }

    f32 turnHeld = turnIn, pitchHeld = pitchIn;    // for the levelling, which waits for a centred stick
#ifdef RE_GYRO
    // The motion sensor turns the craft by degrees: into the same units as the stick, and no faster than the stick pushed all the way.
    int gyro = 0;
    {
        const f32 view = Viewport_Camera(p)->mode == CAMMODE_COCKPIT || Viewport_Camera(p)->mode == CAMMODE_CHASE_2 ? 0.85f : 1.0f;
        f32 fullTurn = (1.0f - cv->deadzoneX) * view, fullPitch = fullTurn;
        if (!(g_PlayerCtrlFlags[p] & CTRLF_LINEAR_STICK) && (cv->craftType < CRAFT_VWING || cv->craftType > CRAFT_SPEEDER)) {
            fullTurn *= fullTurn;
            fullPitch *= fullPitch;
        }
        const f32 turnUnit = cv->yawGain * cv->turnScale * cv->turnScale;                     // degrees a second for 1
        const f32 pitchUnit = -cv->pitchGain * cv->turnScale * cv->turnScale;
        f32 turn, pitch;
        gyro_Steer(dt, (f32)fabs(turnUnit) * fullTurn, (f32)fabs(pitchUnit) * fullPitch, &turn, &pitch);
        if (g_PlayerCtrlFlags[p] & CTRLF_INVERT_PITCH)
            pitch = -pitch;
        if ((turn != 0.0f || pitch != 0.0f) && turnUnit != 0.0f && pitchUnit != 0.0f) {
            gyro = 1;
            turn /= turnUnit;
            pitch /= -pitchUnit;      // the world's y points down: more is nose down
            turnIn += turn;
            pitchIn += pitch;
            turnIn = turnIn > fullTurn ? fullTurn : turnIn < -fullTurn ? -fullTurn : turnIn;
            pitchIn = pitchIn > fullPitch ? fullPitch : pitchIn < -fullPitch ? -fullPitch : pitchIn;
            // hands are never quite still: only a clear movement counts as steering for the levelling
            if (fabs(turn) > 0.1f * fullTurn || fabs(pitch) > 0.1f * fullPitch) {
                turnHeld = turnIn;
                pitchHeld = pitchIn;
            }
        }
    }
#endif

    HalMatrix* m = &Player_Craft(p)->orient;
    Craft_TickWarningTimer(cv, dt);

    if (g_PlayerDying != 0 && (Viewport_Camera(p)->flags & CAMF_FREE_LOOK))
        return;
    if (Player_Craft(p)->statusFlags & CRAFTST_DYING) {
        Craft_UpdateDying(cv, dt);
        return;
    }
    if (Player_Craft(p)->statusFlags & CRAFTST_CRASHED) {
        Craft_UpdateCrashed(cv, dt);
        return;
    }
    if (Player_Craft(p)->statusFlags & CRAFTST_EXPLODED) {
        Craft_Nop(cv, dt);
        return;
    }
    if (Player_Craft(p)->statusFlags & CRAFTST_INVULN)
        Craft_UpdateInvulnerable(cv, dt);
    Craft_RegenShields(cv, dt);

    // Roll button (action 0x10) held in a mode where it rolls. Ctrl_IsActionDown is called
    // again at every test, as in the original.
#define rollHeld() (Ctrl_IsActionDown(p, ACT_VIEW) != 0 && \
                    ((g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE) || g_PlayerDying != 0))

    f32 yaw0 = cv->yaw;
    f32 pitch0 = cv->pitch;
    f32 roll0 = cv->roll;
    f32 yawRate = 0.0f;
    f32 rollRate = 0.0f;
    f32 pitchRate = 0.0f;
    f32 scaledTurn = 0.0f;
    f32 bank;
    HalVec3 a, b, levelLeft, levelUp, fwd, right;

    a.x = m->m[0]; a.y = m->m[3]; a.z = m->m[6];
    b.x = 0.0f; b.y = -1.0f; b.z = 0.0f;
    if (hal_VecDot(&a, &b) > 0.0f)
        rightDown = 1;

    // Roll from the turn axis (with the roll button: a plain roll, stronger on types 0 and 5)
    scaledTurn = turnIn * cv->turnScale;
    if (!(g_PlayerCtrlFlags[p] & CTRLF_ROLL_BUTTON) || !rollHeld()) {
        rollRate = rollRate - (-scaledTurn * cv->rollGain * cv->bankTurnGain);
    } else {
        rollRate = scaledTurn * cv->rollGain * cv->bankTurnGain;
        if (cv->craftType == CRAFT_XWING || cv->craftType == CRAFT_FALCON)
            rollRate = rollRate * 1.2f;
    }

    // Yaw from the turn axis
    if (!(g_PlayerCtrlFlags[p] & CTRLF_ROLL_BUTTON) || !rollHeld()) {
        scaledTurn = turnIn * cv->turnScale;
        yawRate = yawRate - scaledTurn * cv->yawGain * cv->turnScale;
        switch (cv->craftType) {
#ifdef RE_V10
        case CRAFT_XWING: case CRAFT_YWING: case CRAFT_AWING: case CRAFT_FALCON: case CRAFT_TIE: case CRAFT_T16: {
#else
        case CRAFT_XWING: case CRAFT_YWING: case CRAFT_AWING: case CRAFT_FALCON: case CRAFT_TIE: case CRAFT_T16:
        case CRAFT_NABOO: {
#endif
            // Bank angle: right column against the up of a level frame with the same heading
            levelUp.x = 0.0f; levelUp.y = 1.0f; levelUp.z = 0.0f;
            fwd.x = m->m[2]; fwd.y = m->m[5]; fwd.z = m->m[8];
            hal_VecCross(&levelLeft, &levelUp, &fwd);
            hal_VecNormalize(&levelLeft);
            hal_VecCross(&levelUp, &fwd, &levelLeft);
            hal_VecNormalize(&levelUp);
            right.x = m->m[0]; right.y = m->m[3]; right.z = m->m[6];
            bank = (-Math_Asin(hal_VecDot(&right, &levelUp)) * 180.0f) / 3.1415927f;
            if ((g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE) && cv->bankLimit <= fabs(bank))
                yawRate = yawRate * 0.5f;
            double yawStep = fabs(yawRate) * (double)dt;
            double turnPull = fabs(turnIn) * 2.5;
            bankPull = (f32)((fabs(bank) / cv->bankLimit) * turnPull * yawStep);
            break;
        }
        }
        // Turning toward the low wing: half the yaw, 1.5x the roll
        if (yawRate < 0.0f) {
            if (rightDown) {
                yawRate = yawRate * 0.5f;
                rollRate = rollRate * 1.5f;
            }
        } else if (!rightDown) {
            yawRate = yawRate * 0.5f;
            rollRate = rollRate * 1.5f;
        }
    }

    if (!(g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE) && Viewport_Camera(p)->mode != CAMMODE_COCKPIT &&
        Viewport_Camera(p)->mode != CAMMODE_CHASE_2)
        bankPull = 0.0f;
    if ((rightDown && turnIn > 0.0f) || (!rightDown && turnIn < 0.0f))
        bankPull = 0.0f;
    if (Ctrl_IsActionDown(p, ACT_VIEW) && !(g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE) && cv->turnScale > 1.0f)
        yawRate = yawRate * cv->turnScale;

    f32 pitchDelta = -(pitchIn * cv->turnScale) * (cv->pitchGain * cv->turnScale);
    if (g_PlayerCtrlFlags[p] & CTRLF_INVERT_PITCH)
        pitchDelta = -pitchDelta;
    pitchRate = pitchRate + pitchDelta;

    const f32 frames = Frame_Steps(dt);
#ifdef RE_ENHANCEMENTS
    const f32 rollKick = Craft_TakeImpulse(&cv->rollImpulse, cv->rollImpulseDecay, frames);
    const f32 pitchKick = Craft_TakeImpulse(&cv->pitchImpulse, cv->pitchImpulseDecay, frames);
#else
    // Impulses (hits): added to the angles, decaying toward zero
    cv->roll = cv->roll + cv->rollImpulse;
    if (cv->rollImpulse > 0.0f) {
        cv->rollImpulse = cv->rollImpulse - cv->rollImpulseDecay;
        if (cv->rollImpulse < 0.0f)
            cv->rollImpulse = 0.0f;
    } else {
        cv->rollImpulse = cv->rollImpulse + cv->rollImpulseDecay;
        if (cv->rollImpulse > 0.0f)
            cv->rollImpulse = 0.0f;
    }
    cv->pitch = cv->pitch + cv->pitchImpulse;
    if (cv->pitchImpulse > 0.0f) {
        cv->pitchImpulse = cv->pitchImpulse - cv->pitchImpulseDecay;
        if (cv->pitchImpulse < 0.0f)
            cv->pitchImpulse = 0.0f;
    } else {
        cv->pitchImpulse = cv->pitchImpulse + cv->pitchImpulseDecay;
        if (cv->pitchImpulse > 0.0f)
            cv->pitchImpulse = 0.0f;
    }
    const f32 rollKick = cv->rollImpulse;
    const f32 pitchKick = cv->pitchImpulse;
#endif

    if (!(Player_Craft(p)->statusFlags & CRAFTST_OUT_OF_BOUNDS)) {
        cv->yawRate = yawRate;
        cv->pitchRate = pitchRate;
        cv->rollRate = rollRate;
    }
    cv->yawRate = cv->yawRate * dt;
    cv->pitchRate = cv->pitchRate * dt;
    cv->rollRate = cv->rollRate * dt;

    // |pitch| in degrees from the horizontal
    a.x = m->m[2]; a.y = m->m[5]; a.z = m->m[8];
    a.y = 0.0f;
    Vec_SafeNormalize(&a);
    b.x = m->m[2]; b.y = m->m[5]; b.z = m->m[8];
    f32 pitchDeg = 90.0f - Math_Asin(hal_VecDot(&a, &b)) * k_radToDeg;

    // Auto pitch levelling: stick centred and steeper than 60 degrees (nose down, or level 10)
    if (!(g_PlayerCtrlFlags[p] & CTRLF_AUTO_PITCH)) {
        g_AutoPitchActive = 0;
    } else if (pitchHeld == 0.0f && turnHeld == 0.0f && !rollHeld()) {
        if (fabs(pitchDeg) > 60.0) {
            if (m->m[5] < 0.0f)
                g_AutoPitchActive = 1;
            else if (g_GameInfo.level == LEVEL_TALORAAN)
                g_AutoPitchActive = 1;
        }
        if (fabs(pitchDeg) < 0.5)
            g_AutoPitchActive = 0;
    } else {
        g_AutoPitchActive = 0;
    }

    // Auto roll levelling
    if ((g_PlayerCtrlFlags[p] & CTRLF_AUTO_LEVEL) && pitchHeld == 0.0f && turnHeld == 0.0f) {
        if (!(g_PlayerCtrlFlags[p] & CTRLF_ROLL_BUTTON) || !rollHeld())
            autoLevel = 1;
        else
            autoLevel = 0;
    }
    if (!(g_PlayerCtrlFlags[p] & CTRLF_ROLL_BUTTON)) {
        if (pitchHeld == 0.0f && turnHeld == 0.0f)
            autoLevel = 1;
        else
            autoLevel = 0;
    }
    if (fabs(pitchDeg) >= 75.0)
        autoLevel = 0;
    if (fabs(pitchDeg) >= 60.0)
        cv->yawRate = 0.0f;
    if (fabs(pitchDeg) >= 45.0)
        bankPull = (f32)((1.0 - (fabs(pitchDeg) - 45.0) / 45.0) * (double)bankPull);
    cv->pitchRate = cv->pitchRate - bankPull;

    Craft_SteerInBounds(cv, dt);
    Craft_LimitAltitude(cv, dt, &pitch0, &yaw0, &roll0, &g_AutoPitchActive, &autoLevel);

    if (Player_Craft(p)->statusFlags & CRAFTST_OUT_OF_BOUNDS) {
        g_AutoPitchActive = 1;
        autoLevel = 1;
    } else if (Ctrl_IsActionDown(p, ACT_LOOK)) {                    // action 3 freezes the rates
        cv->yawRate = 0.0f;
        cv->pitchRate = 0.0f;
        cv->rollRate = 0.0f;
    }
    cv->pitchRate = cv->pitchRate + pitchKick;
    cv->rollRate = cv->rollRate + rollKick;

    levelUp.x = 0.0f; levelUp.y = 1.0f; levelUp.z = 0.0f;
    fwd.x = m->m[2]; fwd.y = m->m[5]; fwd.z = m->m[8];
    hal_VecCross(&levelLeft, &levelUp, &fwd);
    hal_VecNormalize(&levelLeft);
    hal_VecCross(&levelUp, &fwd, &levelLeft);
    hal_VecNormalize(&levelUp);
    right.x = m->m[0]; right.y = m->m[3]; right.z = m->m[6];
    bank = (-Math_Asin(hal_VecDot(&right, &levelUp)) * 180.0f) / 3.1415927f;

    Craft_ApplyKnockback(cv, dt);

    // Collision
    HalVec3 oldFwd = body->frame.fwd;
    u8 groundHit;                // [I] set by Craft_Collide (solid ground rather than water/object)
    u8 hit = Craft_Collide(cv, dt, &pitch0, &yaw0, &roll0, &groundHit);
    if (hit == 1) {
        g_AutoPitchActive = 0;
        if (!(g_PlayerCtrlFlags[p] & CTRLF_NO_CRASH) && !(Player_Craft(p)->statusFlags & (CRAFTST_DYING | CRAFTST_CRASHED | CRAFTST_EXPLODED | CRAFTST_INVULN))) {
            f32 damage = Craft_InCrashGrace(cv) ? 0.0f : 20.0f;
            cv->health = cv->health - damage;
            if (cv->health > 0.0f) {
                if (!groundHit) {
                    Craft_PlayCrashSound(cv, 1);
                    FF_PlayEffect(0xe, -1, -1, -1, 0);
                } else {
                    // rumble strength from how much the heading changed
                    f32 d = hal_VecDot(&oldFwd, &body->frame.fwd);
                    FF_PlayEffect(0xd, (s32)(100.0f - 15.0f * d), -1, -1, 0);
                    Craft_PlayCrashSound(cv, 0);
                }
            } else {
                if (!groundHit) {
                    Craft_Explode(cv, (s8)groundHit);
                    Craft_SayHitComment(cv);
                } else {
                    Craft_Die(cv);
                }
                Trails_KillPlayer(0);
            }
        }
    } else if (hit == 2) {
        g_AutoPitchActive = 0;
        Craft_PlayWindSound(cv);
        if (!(g_PlayerCtrlFlags[p] & CTRLF_NO_CRASH) && !(Player_Craft(p)->statusFlags & (CRAFTST_DYING | CRAFTST_CRASHED | CRAFTST_EXPLODED | CRAFTST_INVULN))) {
            if (!groundHit) {
                Craft_PlayCrashSound(cv, 1);
            } else {
                Craft_PlayCrashSound(cv, 0);
                Craft_CreateCrashShadow(cv);
            }
            Craft_Explode(cv, (s8)groundHit);
            Craft_SayHitComment(cv);
            Trails_KillPlayer(0);
            Frame_Orthonormalize(&body->frame);
        }
    }

    // Upside down: measure the bank from the other side
    if (body->frame.up.y < 0.0f)
        bank = (rightDown ? 180.0f : -180.0f) - bank;
    f32 levelRoll = -bank * cv->levelRate * dt;
    if (autoLevel && fabs(bank) > 0.1f)
        cv->rollRate = levelRoll;
    if (Player_Craft(p)->statusFlags & CRAFTST_OUT_OF_BOUNDS)
        cv->rollRate = levelRoll;

    if (g_AutoPitchActive) {
        a.x = m->m[2]; a.y = m->m[5]; a.z = m->m[8];
        a.y = 0.0f;
        Vec_SafeNormalize(&a);
        b.x = m->m[2]; b.y = m->m[5]; b.z = m->m[8];
        pitchDeg = 90.0f - Math_Asin(hal_VecDot(&a, &b)) * k_radToDeg;
        if (body->frame.fwd.y < 0.0f)
            cv->pitchRate = pitchDeg * cv->pitchRecoverRate * dt;
        else
            cv->pitchRate = -pitchDeg * cv->pitchRecoverRate * dt;
    }

    // Roll-button mode: bank toward a target proportional to the turn input
    bankTarget = bank + cv->rollRate;
    if (!rollHeld() && (g_PlayerCtrlFlags[p] & CTRLF_ROLL_BUTTON) &&
        !(Player_Craft(p)->statusFlags & CRAFTST_OUT_OF_BOUNDS) && !Ctrl_IsActionDown(p, ACT_LOOK) &&
        fabs(m->m[5]) < 0.4f) {
        // Quirk: the comparison sits inside fabs, so this only tests g_CtrlAxes[p][0] < 0.5.
        if (fabs((double)(g_CtrlAxes[p][0] < 0.5f)) != 0.0) {
            bankTarget = -turnIn * cv->bankLimit * cv->bankTurnGain;
            if (turnIn != 0.0f) {
                rollStep = (f32)(fabs(bankTarget - bank) * (double)dt);
                if (rollStep < fabs(cv->rollRate))
                    cv->rollRate = rollStep;
                cv->rollRate = (f32)fabs(cv->rollRate);
                // (both branches of the original test the same thing)
                if (bankTarget > 0.0f) {
                    if (bank > bankTarget)
                        cv->rollRate = -cv->rollRate;
                } else if (bank > bankTarget) {
                    cv->rollRate = -cv->rollRate;
                }
            }
        }
    }

    // Bank limit
    if ((!(g_PlayerCtrlFlags[p] & CTRLF_ROLL_BUTTON) ||
         (!(Player_Craft(p)->statusFlags & CRAFTST_OUT_OF_BOUNDS) && !rollHeld() && !autoLevel)) &&
        cv->bankLimit <= fabs(bankTarget) &&
        ((rightDown && turnIn < 0.0f) || (!rightDown && turnIn > 0.0f)) &&
        (!(g_PlayerCtrlFlags[p] & CTRLF_ROLL_BUTTON) || fabs(m->m[5]) < 0.3f)) {
        if (rightDown)
            cv->rollRate = (f32)(((double)cv->bankLimit - fabs(bank)) * (double)dt);
        else
            cv->rollRate = (f32)(-((double)cv->bankLimit - fabs(bank)) * (double)dt);
    }

#ifdef RE_GYRO
    if (!gyro)     // which turns more slowly than that, to aim
#endif
    {
        if (fabs(cv->yawRate) < 0.1f * frames)
            cv->yawRate = 0.0f;
        if (fabs(cv->pitchRate) < 0.1f * frames)
            cv->pitchRate = 0.0f;
    }
    if (fabs(cv->rollRate) < 0.1f * frames)
        cv->rollRate = 0.0f;

    // The original calls fmod(angle, 180.0) after each sum and discards the result.
    cv->yaw = yaw0 + cv->yawRate;
    cv->pitch = pitch0 + cv->pitchRate;
    cv->roll = roll0 + cv->rollRate;

    // Pitch limit
    a.x = m->m[2]; a.y = m->m[5]; a.z = m->m[8];
    b.x = 0.0f; b.y = -1.0f; b.z = 0.0f;
    f32 climb = Math_Asin(hal_VecDot(&a, &b)) * k_radToDeg;
    if (climb > cv->pitchLimit && cv->pitchRate < 0.0f) {
        cv->pitchRate = 0.0f;
        cv->pitch = pitch0;
    }
    if (-cv->pitchLimit > climb && cv->pitchRate > 0.0f) {
        cv->pitchRate = 0.0f;
        cv->pitch = pitch0;
    }

    // Apply the rates to the orientation matrix
    HalMatrix rot, copy;
    HalQuat q;
    switch (cv->craftType) {
#ifndef RE_V10
    case CRAFT_NABOO:
#endif
    case CRAFT_XWING: case CRAFT_YWING: case CRAFT_AWING: case CRAFT_FALCON: case CRAFT_TIE: case CRAFT_T16:
        if (!(g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE) && Viewport_Camera(p)->mode != CAMMODE_COCKPIT &&
            Viewport_Camera(p)->mode != CAMMODE_CHASE_2) {
            // Pitch about a horizontal axis (perpendicular to the heading); near vertical
            // flight it blends into the craft's right axis.
            HalVec3 axis;
            axis.x = m->m[8];
            axis.y = 0.0f;
            axis.z = -m->m[2];
            f32 horiz = axis.x * axis.x + axis.z * axis.z;
            if (horiz >= 0.25f) {
                if (m->m[4] < 0.0f) {                 // upside down: start the flip
                    axis.x = -axis.x;
                    axis.y = -axis.y;
                    axis.z = -axis.z;
                    if (!(Player_Craft(p)->statusFlags & CRAFTST_OUT_OF_BOUNDS) &&
                        !(Player_Craft(p)->statusFlags & CRAFTST_FLIPPING)) {
                        cv->statusFlags |= CRAFTST_FLIPPING;
                        cv->flipPitchRate = (body->frame.fwd.y < 0.0f) ? -6.0f : 6.0f;
                    }
                }
            } else if (horiz > 0.15f) {
                f32 t = (horiz - 0.15f) / 0.099999994f;
                if (m->m[4] < 0.0f) {
                    axis.x = -axis.x;
                    axis.y = -axis.y;
                    axis.z = -axis.z;
                }
                axis.x = t * axis.x + (1.0f - t) * m->m[0];
                axis.y = t * axis.y + (1.0f - t) * m->m[3];
                axis.z = t * axis.z + (1.0f - t) * m->m[6];
            } else {
                axis.x = m->m[0];
                axis.y = m->m[3];
                axis.z = m->m[6];
            }

            if (Player_Craft(p)->statusFlags & CRAFTST_FLIPPING) {
                if (!autoLevel) {
                    // Roll the frame upright by at most 180 degrees per second
                    HalVec3 side, flatSide, rollAxis, v;
                    HalQuat fq;
                    hal_VecCross(&side, &body->frame.up, &body->frame.fwd);
                    flatSide.x = side.x;
                    flatSide.y = 0.0f;
                    flatSide.z = side.z;
                    hal_VecNormalize(&flatSide);
                    f32 angle = Math_Acos(hal_VecDot(&side, &flatSide)) * k_radToDeg2;
                    hal_VecCross(&rollAxis, &side, &flatSide);
                    f32 maxStep = 180.0f * dt;
                    hal_QuatFromAxisAngle(&fq, &rollAxis, (maxStep <= angle) ? maxStep : angle);
                    v = body->frame.fwd;
                    hal_QuatRotateVector(&fq, &v, &body->frame.fwd);
                    v = body->frame.up;
                    hal_QuatRotateVector(&fq, &v, &body->frame.up);
                    v = body->vel;
                    hal_QuatRotateVector(&fq, &v, &body->vel);
                    Frame_ToMatrix(m, &body->frame, 1.0f);
                    cv->rollRate = 0.0f;
                }
                cv->yawRate = 0.0f;
                cv->pitchRate = cv->flipPitchRate;
                if (body->frame.up.y > 0.0f)
                    cv->statusFlags &= ~CRAFTST_FLIPPING;
            }

            hal_MtxSetRotZ(&rot, -cv->rollRate);
            copy = *m;
            hal_MtxMul(&copy, &rot, m);
            hal_QuatFromAxisAngle(&q, &axis, -cv->pitchRate);
            hal_MtxMulQuat(m, &q);
            hal_QuatFromAxisIndex(&q, 1, -cv->yawRate);
            hal_MtxMulQuat(m, &q);
        } else {
            Mtx_FromEuler(&rot, cv->yawRate, cv->pitchRate, cv->rollRate);
            hal_MtxMul(m, &rot, m);
        }
        break;
    case CRAFT_VWING: case CRAFT_SPEEDER:
        Mtx_FromEuler(m, cv->yaw, cv->pitch, 0.0f);
        break;
    default:
        Mtx_FromEuler(&rot, cv->yawRate, cv->pitchRate, cv->rollRate);
        hal_MtxMul(m, &rot, m);
        break;
    }
    if (cv->craftType > CRAFT_AWING && cv->craftType < CRAFT_FALCON) {             // ground craft: roll on top
        Mtx_FromEuler(&rot, 0.0f, 0.0f, cv->roll);
        hal_MtxMul(m, &rot, m);
    }

    // Move
    fwd.x = m->m[2]; fwd.y = m->m[5]; fwd.z = m->m[8];
    Vec_SafeNormalize(&fwd);
    body->vel.x = cv->speed * fwd.x;
    body->vel.y = cv->speed * fwd.y;
    body->vel.z = cv->speed * fwd.z;
    body->frame.fwd = fwd;
    L3d_CheckZone(body, dt, cv->zones);
    Vec_AddScaled(&body->frame.pos, &body->frame.pos, dt, &body->vel);
#ifdef RE_ENHANCEMENTS
    if (Craft_IsAdded(cv))
        Craft_LiftHull(cv, dt);
#endif
    body->frame.up.x = m->m[1];
    body->frame.up.y = m->m[4];
    body->frame.up.z = m->m[7];
    Craft_UpdateMatrix(cv);
}
RE_HOOK(0x0040ECCE, Craft_Fly);

// ---------------------------------------------------------------------------------------------
// Small helpers

// 0x0040e4ce
void __cdecl Craft_StopScrapeSound(CraftVars* cv)
{
    if (cv->scrapeEmitterActive != 0) {
        cv->scrapeEmitterActive = 0;
        sndRemoveEmitter(&cv->scrapeEmitter);
    }
}
RE_HOOK(0x0040E4CE, Craft_StopScrapeSound);

// 0x0040e706: cooldown of the warning speech (Craft_SayWarning)
void __cdecl Craft_TickWarningTimer(CraftVars* cv, f32 dt)
{
    (void)cv;
    if (g_WarningTimer > 0.0f)
        g_WarningTimer = g_WarningTimer - dt;
}
RE_HOOK(0x0040E706, Craft_TickWarningTimer);

// 0x00410ee7: one-shot crash sound at the craft (sound 0x3e when heavy, else 0xc)
void __cdecl Craft_PlayCrashSound(CraftVars* cv, s8 heavy)
{
    if ((u8)heavy == 0)
        sndAddEmitter(0, &cv->body.frame.pos, &cv->body.vel, 24.0f, 0.2f, 0, 0xc, 0x73, 0x28);
    else
        sndAddEmitter(0, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.2f, 0, 0x3e, 0x7a, 0x28);
}
RE_HOOK(0x00410EE7, Craft_PlayCrashSound);

// 0x00410f46
void __cdecl Craft_PlayWindSound(CraftVars* cv)
{
    sndAddEmitter(0, &cv->body.frame.pos, &cv->body.vel, 24.0f, 0.5f, 0, 0x22, 0x7e, 0x32);
}
RE_HOOK(0x00410F46, Craft_PlayWindSound);

// 0x004111d3: one of three pilot lines after a crash (0x1fe.. on level 15, else 0x116..)
void __cdecl Craft_SayHitComment(CraftVars* cv)
{
    (void)cv;
    u16 flags = SPEECH_F_INTERRUPT | SPEECH_F_LOCK;
    u32 pick = (u32)crt_rand() & 3;
    if (pick > 2)
        pick = 2;
    if (g_HitCommentUrgent != 0) {
        flags &= ~SPEECH_F_INTERRUPT;
        g_HitCommentUrgent = 0;
    }
    s32 base = (g_GameInfo.level != LEVEL_CALAMARI) ? 0x116 : 0x1fe;
    Speech_Queue(base + (s32)pick, 0x73, 0.0f, flags);
}
RE_HOOK(0x004111D3, Craft_SayHitComment);

// 0x00411244: moves the craft by the knockback velocity (then clears it) and drives the
// force-feedback effect 0xf: 100/80/60 by push strength, fading by 10 per frame afterwards.
void __cdecl Craft_ApplyKnockback(CraftVars* cv, f32 dt)
{
    cv->body.frame.pos.x = cv->knockback.x * dt + cv->body.frame.pos.x;
    cv->body.frame.pos.y = cv->knockback.y * dt + cv->body.frame.pos.y;
    cv->body.frame.pos.z = cv->knockback.z * dt + cv->body.frame.pos.z;
    if (cv->knockback.x == 0.0f && cv->knockback.y == 0.0f && cv->knockback.z == 0.0f) {
        if (g_KnockbackRumble != 0) {
            FF_PlayEffect(0xf, g_KnockbackRumble, -1, -1, 0);
            g_KnockbackRumble = g_KnockbackRumble - 10;
            if (g_KnockbackRumble == 0)
                FF_StopEffect(0xf);
        }
    } else {
        f32 len = hal_VecLength(&cv->knockback);
        g_KnockbackRumble = 40;
        if (len < 0.4)
            FF_PlayEffect(0xf, 100, -1, -1, 0);
        else if (len < 0.8)
            FF_PlayEffect(0xf, 0x50, -1, -1, 0);
        else
            FF_PlayEffect(0xf, 0x3c, -1, -1, 0);
    }
    cv->knockback.z = 0.0f;
    cv->knockback.y = 0.0f;
    cv->knockback.x = 0.0f;
}
RE_HOOK(0x00411244, Craft_ApplyKnockback);

// 0x00412441: starts the looping scrape sound (0x7f on surface type 1, else 0x7e)
void __cdecl Craft_PlayScrapeSound(CraftVars* cv)
{
    if (cv->scrapeEmitterActive != 0 || g_LoopMode != LOOPMODE_PLAY)
        return;
    if (!(Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER))
        return;
    cv->scrapeEmitterActive = 1;
    s32 surface = World_GetSurfaceType(cv->body.frame.pos.x, cv->body.frame.pos.z, g_HeightCache);
    if (surface == SURFACE_WATER)
        sndAddEmitter(&cv->scrapeEmitter, &cv->body.frame.pos, &cv->body.vel, 18.0f, 0.6f, 0xf, 0x7f,
                      0x7d, 0x50);
    else
        sndAddEmitter(&cv->scrapeEmitter, &cv->body.frame.pos, &cv->body.vel, 18.0f, 0.6f, 0xf, 0x7e,
                      0x7d, 0x50);
}
RE_HOOK(0x00412441, Craft_PlayScrapeSound);

// 0x00412514: moves the scrape emitter. Quirk: passes the forward vector as the velocity.
void __cdecl Craft_UpdateScrapeSound(CraftVars* cv)
{
    if (cv->scrapeEmitterActive == 0 || g_LoopMode != LOOPMODE_PLAY)
        return;
    if (!(Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER))
        return;
    snd3d_SetEmitter(&cv->scrapeEmitter, &cv->body.frame.pos, &cv->body.frame.fwd, 0x7d);
}
RE_HOOK(0x00412514, Craft_UpdateScrapeSound);

// 0x0041356e: state CRAFTST_EXPLODED does nothing
void __cdecl Craft_Nop(CraftVars* cv, f32 dt)
{
    (void)cv;
    (void)dt;
}
RE_HOOK(0x0041356E, Craft_Nop);

// 0x004135c5
void __cdecl Craft_UpdateInvulnerable(CraftVars* cv, f32 dt)
{
    cv->invulnTimer = cv->invulnTimer - dt;
    if (cv->invulnTimer <= 0.0f)
        cv->statusFlags = CRAFTST_PLAYER;
}
RE_HOOK(0x004135C5, Craft_UpdateInvulnerable);

// 0x0040e438 / 0x0040e75a
f32 __cdecl Cockpit_GetHideTimer(void)
{
    return g_CockpitHideTimer;
}
RE_HOOK(0x0040E438, Cockpit_GetHideTimer);

f32 __cdecl Craft_GetMinHeight(void)
{
    return g_CraftMinY;
}
RE_HOOK(0x0040E75A, Craft_GetMinHeight);

#ifdef RE_ENHANCEMENTS
// Probe point `i` of a model without locators for them: the middle of that side of its box (zt, zb, zl, zr, zf).
static void Collide_BoxPoint(CraftVars* cv, u32 i, ObjFrame* out)
{
    const ModelDef* def = cv->inst->def;
    HalVec3 p = {(def->boxMin.x + def->boxMax.x) * 0.5f, (def->boxMin.y + def->boxMax.y) * 0.5f, (def->boxMin.z + def->boxMax.z) * 0.5f};
    switch (i) {
    case 1: p.y = def->boxMin.y; break;         // y goes down
    case 2: p.y = def->boxMax.y; break;
    case 3: p.x = def->boxMin.x; break;
    case 4: p.x = def->boxMax.x; break;
    default: p.z = def->boxMax.z; break;
    }
    *out = cv->body.frame;
    hal_MtxTransformPoint(ModelInst_Matrix(cv->inst), &p, &out->pos);
}
#endif

// ---------------------------------------------------------------------------------------------
// 0x00415750: collision of the player craft for this frame's move (vel * dt).
// Probe points: the craft position (0) and the locators zt, zb, zl, zr, zf (1..5). Each point
// is swept against the objects of the classes in g_CollideClasses and against the ground; the
// nearest hit turns the craft away (up to 5 rounds, the move recomputed after each):
//   zl/zr: yaw away at 120 deg/s; zt/zb: pitch away at 180 deg/s;
//   centre/zf: a nearly head-on hit (|angle of up to the normal| < 15 deg, nose into the
//   surface) on the ground, or on an object with impact >= 0.7, is a fatal crash (2);
//   otherwise pitch away, and on the ground the centre point snaps to the contact.
// Afterwards the craft is pushed out of the ground below the move, and objects that were hit
// get message 6 (query) and, unless handled, a HIT for 6..40 damage (500 on a fatal crash).
// Returns 0 none, 1 hit, 2 crash. *pitch / *yaw are Craft_Fly's angle copies.
u8 __cdecl Craft_Collide(CraftVars* cv, f32 dt, f32* pitch, f32* yaw, f32* roll, u8* groundHit)
{
    enum { COLLIDE_OBJECT = 0, COLLIDE_GROUND = 1 };
    typedef struct CollideHit {
        u8 kind;        // COLLIDE_*
        u8 point;       // probe point index
        u16 target;     // object id
        WorldHit info;
    } CollideHit;
    (void)roll;
    u8 result = 0;
    ObjBody pts[6];
    CollideHit hits[12];
    WorldHit objInfo;
    WorldHit groundInfo;
    HalVec3 delta, tmp, dir, axis;
    HalMatrix rot, copy;
    HalQuat q;
    u32 best = 0;
    u32 count, i, j;
    u16 id = NODE_NIL;
    f32 upAngle, fwdAngle = 0.0f;
    CollideHit* h;

    if (dt == 0.0f)
        return 0;

    delta.x = cv->body.vel.x * dt;
    delta.y = cv->body.vel.y * dt;
    delta.z = cv->body.vel.z * dt;
    if (delta.x != 0.0f || delta.y != 0.0f || delta.z != 0.0f) {
        HalMatrix* m = &Player_Craft(cv->player)->orient;
        u32 round = 0;
        do {
            pts[0] = cv->body;
            for (i = 1; i < 6; i++)
#ifdef RE_ENHANCEMENTS
            {
                if (!Model_GetLocator(cv->inst, Collide_Locator(i), 0, &pts[i].frame, 0, 0))
                    Collide_BoxPoint(cv, i, &pts[i].frame);     // the cloud car has none
            }
#else
                Model_GetLocator(cv->inst, Collide_Locator(i), 0, &pts[i].frame, 0, 0);
#endif

            if (Viewport_Camera(0)->mode == CAMMODE_COCKPIT) {
                // Cockpit view: the zf probe moves along the craft's up axis
                f32 r, u, f;
                switch (cv->craftType) {
                case CRAFT_XWING:
                    f = 0.0f; r = f; u = -8.2f;
                    break;
                case CRAFT_VWING:
                    f = 0.0f; r = f; u = -1.0f;
                    break;
                default:
                    f = 0.0f; u = f; r = u;
                    break;
                }
                ObjFrame* zf = &pts[5].frame;
                hal_VecCross(&tmp, &zf->up, &zf->fwd);
                zf->pos.x = tmp.x * r + zf->up.x * u + zf->fwd.x * f + zf->pos.x;
                zf->pos.y = tmp.y * r + zf->up.y * u + zf->fwd.y * f + zf->pos.y;
                zf->pos.z = tmp.z * r + zf->up.z * u + zf->fwd.z * f + zf->pos.z;
            }

            count = 0;
            for (i = 0; i < 6; i++) {
                for (j = 0; g_CollideClasses[j] != 0xffff; j++) {
                    id = Craft_SweepObjects(&pts[i].frame, &delta, cv->objId, dt, &objInfo,
                                            g_ObjListIds[g_CollideClasses[j]]);
                    if (id != NODE_NIL)
                        break;
                }
                if (g_CollideClasses[j] != 0xffff) {
                    hits[count].target = id;
                    hits[count].info = objInfo;
                    hits[count].kind = COLLIDE_OBJECT;
                    hits[count].point = (u8)i;
                    count++;
                }
            }
            for (i = 0; i < 6; i++) {
                if (World_LineOfSight(&pts[i].frame.pos, &delta, g_HeightCache, &hits[count].info)) {
                    hits[count].kind = COLLIDE_GROUND;
                    hits[count].point = (u8)i;
                    count++;
                }
            }
            if (count == 0)
                break;

            best = 0;
            for (j = 1; j < count; j++) {
                if (hits[best].info.dist > hits[j].info.dist)
                    best = j;
            }
            h = &hits[best];

            switch (h->point) {
            case 3:                                          // zl
                hal_MtxSetRotY(&rot, 120.0f * dt);
                *yaw = *yaw - 120.0f * dt;
                if (cv->yawRate > 0.0f)
                    cv->yawRate = 0.0f;
                break;
            case 4:                                          // zr
                hal_MtxSetRotY(&rot, -120.0f * dt);
                *yaw = 120.0f * dt + *yaw;
                if (cv->yawRate < 0.0f)
                    cv->yawRate = 0.0f;
                break;
            case 1:                                          // zt
                if (h->kind == COLLIDE_GROUND)
                    goto groundBump;
                hal_MtxSetRotX(&rot, -180.0f * dt);
                *pitch = 180.0f * dt + *pitch;
                if (cv->pitchRate < 0.0f)
                    cv->pitchRate = 0.0f;
                break;
            case 2:                                          // zb
                if (h->kind == COLLIDE_GROUND)
                    goto groundBump;
                hal_MtxSetRotX(&rot, 180.0f * dt);
                *pitch = *pitch - 180.0f * dt;
                if (cv->pitchRate > 0.0f)
                    cv->pitchRate = 0.0f;
                break;
            case 0:                                          // centre
            case 5:                                          // zf
                upAngle = Math_Asin(hal_VecDot(&cv->body.frame.up, &h->info.normal)) * k_radToDeg2;
                fwdAngle = Math_Acos(hal_VecDot(&cv->body.frame.fwd, &h->info.normal)) * k_radToDeg2;
                if (fabs(upAngle) < 15.0) {
                    if (!(fwdAngle < 90.0f)) {
                        hal_MtxIdentity(&rot);
                        break;
                    }
                    if (h->kind == COLLIDE_OBJECT) {
                        if (h->info.impact < 0.7f)
                            goto steep;
                    } else if (h->kind != COLLIDE_GROUND) {
                        hal_MtxIdentity(&rot);
                        break;
                    }
                    // Fatal: stop at the contact point
                    cv->body.frame.pos = h->info.pos;
                    cv->body.vel.z = 0.0f;
                    cv->body.vel.y = 0.0f;
                    cv->body.vel.x = 0.0f;
                    cv->speed = 0.0f;
                    result = 2;
                    goto finish;
                }
            steep:
                if (fwdAngle > 90.0f) {
                    if (h->kind == COLLIDE_GROUND)
                        goto groundBump;
                    hal_MtxSetRotX(&rot, -180.0f * dt);
                    *pitch = 180.0f * dt + *pitch;
                    if (cv->pitchRate < 0.0f)
                        cv->pitchRate = 0.0f;
                    break;
                }
                if (h->kind == COLLIDE_GROUND)
                    goto groundBump;
                hal_MtxSetRotX(&rot, 180.0f * dt);
                *pitch = *pitch - 180.0f * dt;
                if (cv->pitchRate > 0.0f)
                    cv->pitchRate = 0.0f;
                break;
            groundBump:
                // Ground under a pitch probe: the centre point snaps to the contact and the
                // frame tilts toward the surface; then pitch up.
                if (h->point == 0) {
                    cv->body.frame.pos = h->info.pos;
                    if (fwdAngle < 90.0f) {
                        hal_VecCross(&tmp, &cv->body.frame.up, &h->info.normal);
                        hal_QuatFromAxisAngle(&q, &tmp, (90.0f - fwdAngle) * 1.25f);
                        tmp = cv->body.frame.fwd;
                        hal_QuatRotateVector(&q, &tmp, &cv->body.frame.fwd);
                        tmp = cv->body.frame.up;
                        hal_QuatRotateVector(&q, &tmp, &cv->body.frame.up);
                    }
                }
                hal_MtxSetRotX(&rot, 180.0f * dt);
                *pitch = *pitch - 180.0f * dt;
                if (cv->pitchRate > 0.0f)
                    cv->pitchRate = 0.0f;
                break;
            }

            copy = *m;
            hal_MtxMul(&copy, &rot, m);
            Frame_FromMatrix(&cv->body.frame, m);
            result = 1;
            cv->body.vel.x = cv->body.frame.fwd.x * cv->speed;
            delta.x = cv->body.vel.x * dt;
            cv->body.vel.y = cv->body.frame.fwd.y * cv->speed;
            delta.y = cv->body.vel.y * dt;
            cv->body.vel.z = cv->body.frame.fwd.z * cv->speed;
            delta.z = cv->body.vel.z * dt;
            round++;
        } while (round < 5);
    }

    // Push out of the ground below the end of the move
    {
        f32 ground = World_GetHeight(cv->body.frame.pos.x + delta.x, cv->body.frame.pos.z + delta.z,
                                     g_HeightCache, &groundInfo);
        if (Craft_GetMinHeight() > ground)
            ground = Craft_GetMinHeight();
        if (cv->body.frame.pos.y + delta.y > ground) {
            tmp.x = (cv->body.frame.pos.x + delta.x) - 0.02f * groundInfo.normal.x;
            tmp.y = ground - 0.02f * groundInfo.normal.y;
            tmp.z = (cv->body.frame.pos.z + delta.z) - 0.02f * groundInfo.normal.z;
            dir.x = tmp.x - cv->body.frame.pos.x;
            dir.y = tmp.y - cv->body.frame.pos.y;
            dir.z = tmp.z - cv->body.frame.pos.z;
            hal_VecNormalize(&dir);
            cv->body.frame.pos = tmp;
            // turn the forward vector onto the push direction
            fwdAngle = Math_Acos(hal_VecDot(&cv->body.frame.fwd, &dir)) * k_radToDeg2;
            hal_VecCross(&axis, &cv->body.frame.fwd, &dir);
            hal_QuatFromAxisAngle(&q, &axis, fwdAngle);
            tmp = cv->body.frame.fwd;
            hal_QuatRotateVector(&q, &tmp, &cv->body.frame.fwd);
            tmp = cv->body.frame.up;
            hal_QuatRotateVector(&q, &tmp, &cv->body.frame.up);
            cv->body.vel.x = cv->body.frame.fwd.x * cv->speed;
            cv->body.vel.y = cv->body.frame.fwd.y * cv->speed;
            cv->body.vel.z = cv->body.frame.fwd.z * cv->speed;
        }
    }

finish:
    if (result != 0) {
        h = &hits[best];
        *groundHit = h->kind;
        if (*groundHit == COLLIDE_OBJECT) {
            struct { u16 objId; u8 handled; } query;
            query.objId = Player_GetObjId(0);
            query.handled = 0;
            msg_SendToList(h->target, MSG_CONTACT, &query);
            if (query.handled == 0) {
                f32 damage = (5.0f - h->info.impact) * 8.0f;
                if (damage < 6.0f)
                    damage = 6.0f;
                else if (damage > 40.0f)
                    damage = 40.0f;
                ObjHitMsg hit;
                hit.sourceId = -1;
                hit.shooterId = NODE_NIL;
                hit.type = SHOT_LASER;
                hit.damage = (result == 2) ? 500 : (u16)(s32)damage;
                hit.pos = 0;
                msg_SendToList(h->target, MSG_HIT, &hit);
            }
        }
        // Quirk: can never be true, so the "landed upside down" crash is dead code.
        if (cv->craftType == CRAFT_SPEEDER && cv->craftType == CRAFT_VWING) {
            if (hal_VecDot(&cv->body.frame.up, &g_WorldUp) < 0.035f)
                result = 2;
        }
    }
    Frame_ToMatrix(&Player_Craft(cv->player)->orient, &cv->body.frame, 1.0f);
    return result;
}
RE_HOOK(0x00415750, Craft_Collide);

// 0x004165bc: the first object of `list` (other than selfId) whose model the sweep pt..pt+delta
// hits (Model_RayTest fills out), or 0xffff. Each candidate is first asked MSG 0xb; one that
// answers +2 >= 0x1000 is skipped (no answer leaves -1). dt is unused.
u16 __cdecl Craft_SweepObjects(ObjFrame* pt, HalVec3* delta, u16 selfId, f32 dt, WorldHit* out, u16 list)
{
    (void)dt;
    ObjListIter it;
    for (u16 id = List_First(list, &it); id != NODE_NIL; id = List_Next(&it)) {
        if (id == selfId)
            continue;
        GameObj* obj = Obj_Get(id);
        if (obj->inst == NULL)
            continue;
        struct {
            u16 unk_00;   // not set
            s16 answer;   // +2
            s32 health;   // not read
        } q;
        q.answer = -1;
        msg_SendToList(id, MSG_QUERY, &q);
        if (q.answer < SHOTCLASS_LASER && Model_RayTest(obj->inst, &pt->pos, delta, out) != 0)
            return id;
    }
    return NODE_NIL;
}
RE_HOOK(0x004165BC, Craft_SweepObjects);

// ============================================================================================
// Death and crash (cockpit.c 0x0041263f..0x004135c4)
// ============================================================================================

// Per-viewport fixed camera objects, stride 0x3e0 (the default chase camera of each player). [I]

void __cdecl Secondary_FreeAll(void);   // xwing.c
void __cdecl Speeder_NotifyCableCut(void);   // speeder.c
// Camera_StartExplodeView: main/camera.h (camera_util.c).
// Camera_StartDeathView: main/camera.h (camera_util.c).
void __cdecl FF_StopAll(void);   // src/gsys/cifr.c
void __cdecl Craft_FreeAttached(CraftVars* cv);
// Smoke trail object following objId; returns its id or 0xffff.
RE_FUNC(0x0047EFC0, u16, __cdecl, Craft_SpawnSmoke, (u16 objId, ObjBody* at, f32 a, f32 b, f32 c));
// effects. Argument lists from the call sites (the annotations differ):
RE_FUNC(0x004C300B, void, __cdecl, Explosion_Spawn, (ObjBody* pos, f32 scale));
RE_FUNC(0x00488456, void, __cdecl, Shadow_CreateObject, (ObjBody* at, f32 halfWidth, f32 halfLength, u32 type));

// rand() & 0x7f, centred: -64..63
static inline f32 RandCentred127()
{
    return (f32)(crt_rand() & 0x7f) - 64.0f;
}

// 0x0041263f: the craft hits the ground (or water) for good. Weapons and attached objects go,
// the craft becomes CRASHED|HIDDEN|NO_SHADOW, the camera switches to the explosion view, then
// either a water splash (inWater on water surface) or fire, two flashes and 2..4 explosions, and
// always 10..14 debris pieces.
void __cdecl Craft_Explode(CraftVars* cv, s8 inWater)
{
    u8 flashColor[4] = {0x9c, 0x52, 0x10, 0xff};
    u16 status = Player_Craft(cv->player)->statusFlags;
    if ((status & CRAFTST_CRASHED) || (status & CRAFTST_EXPLODED))
        return;
    Secondary_FreeAll();
    Speeder_NotifyCableCut();
    Craft_FreeAttached(cv);
    cv->attachedList = List_Create(NULL);
    Craft_ClampToGround(cv);
    g_LoopFlags |= LOOP_NO_HUD;
    cv->statusFlags &= ~(CRAFTST_PLAYER | CRAFTST_DYING);
    cv->statusFlags |= CRAFTST_HIDDEN | CRAFTST_NO_SHADOW | CRAFTST_CRASHED;
    cv->invulnTimer = 0.5f;
    cv->body.vel.y = 0.0f;
    Obj_SetFlag10(Obj_Get(cv->objId));
    cv->rollImpulseDecay = 0.0f;

    // Explosion view unless the player's own fixed camera is watching from elsewhere.
    Camera* cam = Viewport_Camera(cv->player);
    HalVec3 d;
    d.x = cv->body.frame.pos.x - cam->pos.x;
    d.y = cv->body.frame.pos.y - cam->pos.y;
    d.z = cv->body.frame.pos.z - cam->pos.z;
    f32 dist = hal_VecLength(&d);
    Camera* ownCamera = &g_TrackCameras[cv->player][1];
    if (Viewport_Camera(cv->player)->mode == CAMMODE_COCKPIT || (!(cam->flags & CAMF_NO_SNAP) && cam->mode == CAMMODE_CHASE_2 && dist < 0.75f)) {
        Camera_StartExplodeView(cv);
    } else if (cam != ownCamera) {
        if (!(cam->flags & CAMF_NO_SNAP))
            Camera_StartExplodeView(cv);
        else if (cam->type != CAM_HAND_OFF)
            Camera_StartExplodeView(cv);
        else if (cam->blendB != ownCamera)
            Camera_StartExplodeView(cv);
    }

    cv->health = 0.0f;
    FF_StopAll();
    FF_PlayEffect(0x12, -1, -1, 1200, 0);
    Craft_ClampToGround(cv);
    Craft_StopScrapeSound(cv);
    if (inWater == 1 && World_GetSurfaceType(cv->body.frame.pos.x, cv->body.frame.pos.z, g_HeightCache) == SURFACE_WATER) {
        Sfx_SpawnWaterSplash(&cv->body.frame.pos, 0.2f, 2.0f, 2.0f, 4.0f, 1.0f);
    } else {
        Sfx_SpawnSpriteDefault(&cv->body.frame.pos, cv->objId, 1.875f, 5.625f, 0.2f);
        Sfx_SpawnExplosionFlash(0x8002, &cv->body.frame.pos, NULL, NULL, 0.1875f, 1.875f, 1.0f, 0.6f);
        Sfx_SpawnExplosionFlash(0x8001, &cv->body.frame.pos, NULL, flashColor, 0.1875f, 1.875f, 1.0f, 0.4f);
        int n = crt_rand() % 3 + 2;
        for (int i = 0; i < n; i++)
            Explosion_Spawn(&cv->body, (f32)crt_fabs((double)(RandCentred127() / 21.333334f + 1.0f)));
    }
    int n = crt_rand() % 5 + 10;
    HalVec3 coneDir;   // passed to Sfx_RandomConeDir without being set, as in the original
    HalVec3 vel;
    for (int i = 0; i < n; i++) {
        Sfx_RandomConeDir(&coneDir, &vel, 2.0f, 0x3c, 0, 0);
        Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
        // arguments are evaluated right to left: scale, life, spin
        f32 scale = (f32)(crt_fabs((double)(RandCentred127() / 320.0f)) + 0.2);
        f32 life = (f32)(crt_fabs((double)(RandCentred127() / 128.0f)) + 0.5);
        f32 spin = (f32)(crt_fabs((double)(RandCentred127() / 12.8f)) + 12.0);
        Sfx_SpawnDebris(&cv->body.frame.pos, &vel, spin, life, scale);
    }
}
RE_HOOK(0x0041263F, Craft_Explode);

// 0x00412b23: keep the craft 0.125 above the ground under it (y points down).
void __cdecl Craft_ClampToGround(CraftVars* cv)
{
    WorldHit hit;
    World_GetHeight(cv->body.frame.pos.x, cv->body.frame.pos.z, g_HeightCache, &hit);
    if (hit.pos.y <= cv->body.frame.pos.y)
        cv->body.frame.pos.y = hit.pos.y - 0.125f;
}
RE_HOOK(0x00412B23, Craft_ClampToGround);

// 0x00412b6d: shields gone in the air: the craft becomes DYING and spirals down (spin +-60 by
// chance), smoking, with the death camera; Craft_UpdateDying explodes it after 6 s or on contact.
void __cdecl Craft_Die(CraftVars* cv)
{
    u16 status = Player_Craft(cv->player)->statusFlags;
    if ((status & CRAFTST_DYING) || (status & CRAFTST_CRASHED) || (status & CRAFTST_EXPLODED))
        return;
    Secondary_FreeAll();
    Speeder_NotifyCableCut();
    g_LoopFlags |= LOOP_NO_HUD;
    cv->statusFlags &= ~CRAFTST_PLAYER;
    cv->statusFlags |= CRAFTST_DYING;
    if ((f32)(crt_rand() & 0x3f) / 64.0f < 0.5f)
        cv->rollImpulseDecay = -60.0f;
    else
        cv->rollImpulseDecay = 60.0f;
    cv->health = 0.0f;
    Craft_SayHitComment(cv);
    cv->explodeTimer = 6.0f;
    Camera_StartDeathView(cv);
    u16 smoke = Craft_SpawnSmoke(cv->objId, &cv->body, 1.0f, 20.0f, 3.0f);
    if (smoke != NODE_NIL)
        List_Insert(cv->attachedList, Obj_Get(smoke));
    Obj_SetFlag10(Obj_Get(cv->objId));
    FF_StopAll();
    FF_PlayEffect(0x11, -1, -1, -1, 0);
    Craft_StopScrapeSound(cv);
}
RE_HOOK(0x00412B6D, Craft_Die);

// 0x00412d2d: on land (surface type != 1, water), lay the wreck flat and leave a scorch shadow.
void __cdecl Craft_CreateCrashShadow(CraftVars* cv)
{
    if (World_GetSurfaceType(cv->body.frame.pos.x, cv->body.frame.pos.z, g_HeightCache) == SURFACE_WATER)
        return;
    cv->body.frame.fwd.y = 0.0f;
    hal_VecNormalize(&cv->body.frame.fwd);
    cv->body.frame.up.x = 0.0f;
    cv->body.frame.up.y = 1.0f;
    cv->body.frame.up.z = 0.0f;
    Frame_Orthonormalize(&cv->body.frame);
    Frame_ToMatrix(&Player_Craft(cv->player)->orient, &cv->body.frame, 1.0f);
    Shadow_CreateObject(&cv->body, 0.375f, 0.46875f, SHADOW_BURN);
}
RE_HOOK(0x00412D2D, Craft_CreateCrashShadow);

// 0x00412de0: DYING. The nose drops (fwd.y grows by 0.5/s, 0.25/s once pointing down, capped at
// 0.5), the craft rolls by the spin rate, speeds up 1% per frame, and explodes when the timer
// runs out or it touches anything. The spin rate grows by 2 per frame up to +-180.
void __cdecl Craft_UpdateDying(CraftVars* cv, f32 dt)
{
    HalMatrix* m = &Player_Craft(cv->player)->orient;
    ObjFrame* f = &cv->body.frame;
    if (f->fwd.y < 0.0f)
        f->fwd.y = 0.5f * dt + f->fwd.y;
    else
        f->fwd.y = 0.25f * dt + f->fwd.y;
    if (f->fwd.y > 0.5f)
        f->fwd.y = 0.5f;
    Vec_SafeNormalize(&f->fwd);
    HalQuat q;
    hal_QuatFromAxisAngle(&q, &f->fwd, cv->rollImpulseDecay * dt);
    hal_QuatRotateVector(&q, &f->up, &f->up);
    Vec_SafeNormalize(&f->up);
    Frame_Orthonormalize(f);
    Frame_ToMatrix(m, f, 1.0f);
    cv->body.vel.x = cv->speed * f->fwd.x;
    cv->body.vel.y = cv->speed * f->fwd.y;
    cv->body.vel.z = cv->speed * f->fwd.z;
    cv->speed = cv->speed * Frame_Factor(1.01f, Frame_Steps(dt));
    Vec_AddScaled(&f->pos, &f->pos, dt, &cv->body.vel);
    m->t = f->pos;
    HalVec3 pos;
    Mtx_ToEuler(m, &pos, &cv->yaw);
    Frame_FromMatrix(f, m);
    if (cv->explodeTimer > 0.0f) {
        cv->explodeTimer = cv->explodeTimer - dt;
        if (cv->explodeTimer < 0.0f) {
            cv->explodeTimer = 0.0f;
            Craft_Explode(cv, 0);
        }
    }
    Craft_ApplyKnockback(cv, dt);
    u8 groundHit;
    u8 hit = Craft_Collide(cv, dt, &cv->yaw, &cv->pitch, &cv->roll, &groundHit);
    if (hit == 1 || hit == 2) {
        if (groundHit == 0) {
            Craft_PlayCrashSound(cv, 1);
        } else {
            Craft_PlayCrashSound(cv, 0);
            Craft_CreateCrashShadow(cv);
        }
        Craft_Explode(cv, (s8)groundHit);
        if (hit == 2)
            Frame_Orthonormalize(f);
    } else if (cv->rollImpulseDecay > 0.0f) {
        cv->rollImpulseDecay = cv->rollImpulseDecay + 2.0f * Frame_Steps(dt);
        if (cv->rollImpulseDecay > 180.0f)
            cv->rollImpulseDecay = 180.0f;
    } else {
        cv->rollImpulseDecay = cv->rollImpulseDecay - 2.0f * Frame_Steps(dt);
        if (cv->rollImpulseDecay < -180.0f)
            cv->rollImpulseDecay = -180.0f;
    }
    Frame_Orthonormalize(f);
    Frame_ToMatrix(m, f, 1.0f);
    Craft_UpdateMatrix(cv);
}
RE_HOOK(0x00412DE0, Craft_UpdateDying);

// 0x004131b8: CRASHED. The wreck slides (x/z velocity x0.75 per frame) while invulnTimer runs,
// and a mode-4 camera's +0xd8 value eases back to 0 by 0.5 per frame. Then the craft is hidden
// and Craft_SettleOnGround ends the life.
void __cdecl Craft_UpdateCrashed(CraftVars* cv, f32 dt)
{
    s32 player = cv->player;
    cv->invulnTimer = cv->invulnTimer - dt;
    if (cv->invulnTimer <= 0.0f) {
        cv->statusFlags |= CRAFTST_HIDDEN;
        Craft_SettleOnGround(cv);
        return;
    }
    // quirk: only positive x or z velocity moves the wreck
    if (cv->body.vel.x > 0.0f || cv->body.vel.z > 0.0f) {
        cv->body.frame.pos.x = cv->body.vel.x * dt + cv->body.frame.pos.x;
        cv->body.frame.pos.z = cv->body.vel.z * dt + cv->body.frame.pos.z;
        Vec_Scale(&cv->body.vel, Frame_Factor(0.75f, Frame_Steps(dt)), &cv->body.vel);
        if (hal_VecLength(&cv->body.vel) < 0.025f) {
            cv->body.vel.x = 0.0f;
            cv->body.vel.y = 0.0f;
            cv->body.vel.z = 0.0f;
            cv->speed = 0.0f;
        }
    }
    Craft_ClampToGround(cv);
    Vec_SafeNormalize(&cv->body.frame.fwd);
    HalQuat q;
    hal_QuatFromAxisAngle(&q, &cv->body.frame.fwd, 0.0f);
    hal_QuatRotateVector(&q, &cv->body.frame.up, &cv->body.frame.up);
    Vec_SafeNormalize(&cv->body.frame.up);
    Frame_Orthonormalize(&cv->body.frame);
    Frame_ToMatrix(&Player_Craft(player)->orient, &cv->body.frame, 1.0f);
    Craft_UpdateMatrix(cv);
    Camera* cam = Viewport_Camera(cv->player);
    if (cam->mode == CAMMODE_ORBIT) {
        f32* v = &Viewport_Camera(cv->player)->orbitYawRate;
        if (*v >= 0.0f) {
            *v = *v - 0.5f * Frame_Steps(dt);
            if (*v < 0.0f)
                *v = 0.0f;
        } else {
            *v = *v + 0.5f * Frame_Steps(dt);
            if (*v > 0.0f)
                *v = 0.0f;
        }
    }
}
RE_HOOK(0x004131B8, Craft_UpdateCrashed);

// 0x004134bc: the wreck is done: EXPLODED for 20 s (the respawn delay), and in single-player
// the game loop gets event 2 (player lost a life) for this player.
void __cdecl Craft_SettleOnGround(CraftVars* cv)
{
    if (Player_Craft(cv->player)->statusFlags & CRAFTST_EXPLODED)
        return;
    cv->statusFlags &= ~(CRAFTST_DYING | CRAFTST_CRASHED | CRAFTST_PLAYER);
    cv->statusFlags |= CRAFTST_EXPLODED;
    cv->invulnTimer = 20.0f;
    cv->health = 0.0f;
    Frame_Orthonormalize(&cv->body.frame);
    Craft_ClampToGround(cv);
    if (g_LoopMode == LOOPMODE_PLAY) {
        g_CurPlayer = (u8)cv->player;
        g_LoopEvents |= LOOPEV_PLAYER_DIED;
    }
}
RE_HOOK(0x004134BC, Craft_SettleOnGround);

// 0x00413576: a crash costs no shields while crashGrace > 0; a fresh grace (exactly 1.0) starts
// counting down here.
u8 __cdecl Craft_InCrashGrace(CraftVars* cv)
{
    if (cv->crashGrace <= 0.0f)
        return 0;
    if (cv->crashGrace == 1.0f)
        cv->crashGrace = cv->crashGrace - 0.01f;
    return 1;
}
RE_HOOK(0x00413576, Craft_InCrashGrace);

// ---------------------------------------------------------------------------------------------
// Reset and hit handling (0x00413601..0x00413e8e)

#define g_PilotLines      RE_ARRAY(0x00645E80, s32)    // [14] say-once speech ids (Craft_SayOnce)
#define g_PilotLineSaid   RE_ARRAY(0x00645F58, u8)     // [14] 1 once the line was spoken
#define g_CraftFFParams   ((u8*)RE_ADDR(0x00645EB8))            // 0xc-byte gsys_FFPlayEffect params per effect
RE_FUNC(0x00584DF0, u8, __fastcall, gsys_FFIsEffectValid, (s32 id));
RE_FUNC(0x00584D50, u8, __fastcall, gsys_FFStopEffect, (s32 id));
RE_FUNC(0x00584C50, s32, __fastcall, gsys_FFPlayEffect, (u8 joystick, u16* params));

// 0x0040e38b: pos += right * local.x + up * local.y + fwd * local.z (right = up x fwd).
void __cdecl Craft_LocalToWorld(HalVec3* pos, const void* local, CraftVars* cv)
{
    const f32* l = (const f32*)local;
    HalVec3 right;
    hal_VecCross(&right, &cv->body.frame.up, &cv->body.frame.fwd);
    pos->x = right.x * l[0] + cv->body.frame.up.x * l[1] + cv->body.frame.fwd.x * l[2] + pos->x;
    pos->y = right.y * l[0] + cv->body.frame.up.y * l[1] + cv->body.frame.fwd.y * l[2] + pos->y;
    pos->z = right.z * l[0] + cv->body.frame.up.z * l[1] + cv->body.frame.fwd.z * l[2] + pos->z;
}
RE_HOOK(0x0040E38B, Craft_LocalToWorld);

// 0x0040e450: deletes every object attached to the craft, frees the list, stops the scrape loop.
void __cdecl Craft_FreeAttached(CraftVars* cv)
{
    if (cv->attachedList != NODE_NIL) {
        u16 id;
        while ((id = Ref_GetId(cv->attachedList)) != NODE_NIL)
            Obj_Delete(id);
        List_Free(cv->attachedList);
        cv->attachedList = NODE_NIL;
    }
    Craft_StopScrapeSound(cv);
}
RE_HOOK(0x0040E450, Craft_FreeAttached);

// 0x0040e4fc: plays craft force effect `effect` (params table 0x645eb8) on the player's
// joystick, replacing the current one unless that has a higher number and is still valid.
// Quirk: the validity test is given the player index, not the effect handle.
void __cdecl Craft_PlayForceEffect(CraftVars* cv, s32 effect)
{
    if ((g_GameInfo.flags & GAMEF_DEMO) || (g_GameInfo.flags & GAMEF_UNK_40))
        return;
    if (g_LoopMode != LOOPMODE_PLAY)
        return;
    if (cv->ffEffectType > effect && gsys_FFIsEffectValid(cv->player))
        return;
    if (cv->ffEffect != -1)
        gsys_FFStopEffect(cv->ffEffect);
    cv->ffEffect = gsys_FFPlayEffect((u8)cv->player, (u16*)(g_CraftFFParams + effect * 0xc));
    if (cv->ffEffect != -1)
        cv->ffEffectType = effect;
}
RE_HOOK(0x0040E4FC, Craft_PlayForceEffect);

// 0x0040e5a6
void __cdecl Craft_StopForceEffects(void)
{
    FF_StopAll();
}
RE_HOOK(0x0040E5A6, Craft_StopForceEffects);

// 0x0040e5b0: pilot line, unless it is the last one spoken or 0x28c (none); 5 s cooldown.
void __cdecl Craft_SayWarning(s32 line, u16 prio)
{
    if (line == g_LastPilotLine || line == 0x28c)
        return;
    Speech_Queue(line, 0x73, 0.0f, prio);
    g_WarningTimer = 5.0f;
    g_LastPilotLine = line;
}
RE_HOOK(0x0040E5B0, Craft_SayWarning);

// 0x0040e5f2: a line of the say-once table is spoken once per mission (Craft_ResetSayOnce
// re-arms it); other lines always. Line 0x104 (level 15: 0x28c) is louder. 1 when spoken.
u8 __cdecl Craft_SayOnce(s32 line, u16 prio)
{
    if (line == 0x28c)
        return 0;
    for (s32 i = 0; i < 14; i++) {
        if (g_PilotLines[i] == line) {
            if (g_PilotLineSaid[i])
                return 0;
            g_PilotLineSaid[i] = 1;
            break;
        }
    }
    if (line == (g_GameInfo.level != LEVEL_CALAMARI ? 0x104 : 0x28c))
        Speech_Queue(line, 0x78, 0.0f, prio);
    else
        Speech_Queue(line, 0x73, 0.0f, prio);
    g_WarningTimer = 5.0f;
    g_LastPilotLine = line;
    return 1;
}
RE_HOOK(0x0040E5F2, Craft_SayOnce);

// 0x0040e6b7
void __cdecl Craft_ResetSayOnce(s32 line)
{
    if (line == 0x28c)
        return;
    for (s32 i = 0; i < 14; i++) {
        if (g_PilotLines[i] == line) {
            g_PilotLineSaid[i] = 0;
            break;
        }
    }
}
RE_HOOK(0x0040E6B7, Craft_ResetSayOnce);

// 0x0040e72d: sets the player's knockback vector.
void __cdecl Craft_SetKnockback(u32 player, f32* v)
{
    CraftVars* cv = Player_Craft((u8)player);
    cv->knockback.x = v[0];
    cv->knockback.y = v[1];
    cv->knockback.z = v[2];
}
RE_HOOK(0x0040E72D, Craft_SetKnockback);
// Camera_Setup: main/camera.h (camera.c).
RE_FUNC(0x004DE0E0, u8, __cdecl, Cifr_LoadEffectSet, (u32 set));
RE_FUNC(0x0046861E, s32, __cdecl, Ctrl_LatchAction, (s32 player, s32 action));
// CraftFx_* are in src/craft/craft_fx.c (declared in craft/craft_fn.h).
// effects; argument lists from the call sites.
RE_FUNC(0x0048AEEA, void, __cdecl, SongMgr_Stub2, (void));   // empty; the caller pushes (0, 0)

// 0x0041384e: the 14 say-once pilot lines become unsaid; their ids depend on the level
// (level 15 has its own pilot, whose lines are 0x206.. and 0x28c "none").
void __cdecl Craft_ResetGlobals(void)
{
    for (s32 i = 0; i < 14; i++)
        g_PilotLineSaid[i] = 0;
    // Each pair: level 15, other levels. 0x28c is "no line".
    static const s32 kLines[14][2] = {
        {0x28c, 0x104}, {0x28c, 0x272}, {0x28c, 0x134}, {0x206, 0x122}, {0x207, 0x123},
        {0x208, 0x124}, {0x20f, 0x12b}, {0x212, 0x12e}, {0x213, 0x12f}, {0x211, 0x12d},
        {0x214, 0x130}, {0x28c, 0x131}, {0x28c, 0x132}, {0x28c, 0x133},
    };
    for (s32 i = 0; i < 14; i++)
        g_PilotLines[i] = kLines[i][g_GameInfo.level != LEVEL_CALAMARI ? 1 : 0];
}
RE_HOOK(0x0041384E, Craft_ResetGlobals);

// 0x00413a19 (was Craft_ResetShields)
void __cdecl Craft_ClearKnockback(CraftVars* cv)
{
    cv->knockback.z = 0.0f;
    cv->knockback.y = 0.0f;
    cv->knockback.x = 0.0f;
}
RE_HOOK(0x00413A19, Craft_ClearKnockback);

// 0x00413a45 (was Craft_ResetCounters)
void __cdecl Craft_ClearGroundBlend(void)
{
    g_GroundPitchBlend = 0.0f;
    g_GroundRollBlend = 0.0f;
}
RE_HOOK(0x00413A45, Craft_ClearGroundBlend);

// 0x00413a5e: buttons held across the reset must be released before they act again. The original
// also loads cv->secondaryType into a dead local.
void __cdecl Craft_ResetControls(CraftVars* cv)
{
    Ctrl_LatchAction(cv->player, ACT_PAUSE);
    Ctrl_LatchAction(cv->player, ACT_REAR_VIEW);
    Ctrl_LatchAction(cv->player, ACT_NEXT_VIEW);
    Ctrl_LatchAction(cv->player, ACT_FIRE_MODE);
    Ctrl_LatchAction(cv->player, ACT_VIEW_TOGGLE);
}
RE_HOOK(0x00413A5E, Craft_ResetControls);

// 0x00413601: state shared by every <craft>_Init and respawn. A craft that is still invulnerable
// (respawn) keeps its fire mode and gets 2 s of invulnerability; otherwise fire mode and timers
// restart.
void __cdecl Craft_Reset(CraftVars* cv)
{
    g_WarningTimer = 0.0f;
    g_LastPilotLine = -1;
    g_RegenEnabled = 1;
    cv->body.vel.x = 0.0f;
    cv->body.vel.y = 0.0f;
    cv->body.vel.z = 0.0f;
    if (!(Player_Craft(cv->player)->statusFlags & CRAFTST_INVULN)) {
        cv->invulnTimer = 0.0f;
        cv->fireMode = 0;
        cv->cameraMode = 2;
        cv->attachedList = NODE_NIL;
    } else {
        cv->invulnTimer = 2.0f;
    }
    Craft_FreeAttached(cv);
    cv->attachedList = List_Create(NULL);
    // cheat bit 0x400 doubles this factor [I]
    cv->damageScale = (g_PlayerCtrlFlags[cv->player] & CTRLF_ADV_BLASTERS) ? 2.0f : 1.0f;
    cv->crashGrace = (g_SavedCheatFlags & CTRLF_ADV_SHIELD) ? 1.0f : 0.0f;
    cv->unk_188 = 0.0f;
    cv->explodeTimer = 0.0f;
    cv->unk_17c = 0.0f;
    Camera_Setup(cv->player, cv->craftType, &cv->body);
    Craft_ClearGroundBlend();
    Craft_ClearKnockback(cv);
    g_LoopFlags &= ~LOOP_NO_HUD;
    Craft_ResetControls(cv);
    Craft_ResetGlobals();
    // Ground craft (types 3, 4) never use the roll button.
    if (cv->craftType >= CRAFT_VWING && cv->craftType <= CRAFT_SPEEDER)
        g_PlayerCtrlFlags[cv->player] &= ~(u32)CTRLF_ROLL_BUTTON;
    else
        g_PlayerCtrlFlags[cv->player] |= CTRLF_ROLL_BUTTON;
    FF_StopAll();
    Cifr_LoadEffectSet(cv->craftType);
    CraftFx_ExplosionRumble(cv, NULL, 0, 0.0f, 0);
    g_AutoPitchActive = 0;
    cv->groundNormalValid = 0;
}
RE_HOOK(0x00413601, Craft_Reset);

// 0x00413ad6: MSG_HIT on a player craft. Ignored while dying, after the mission, with the
// no-crash cheat, or when the craft is dying/crashed/exploded/invulnerable (status & 0x78).
//  - Impact effect at the hit point (backed off 0.1): explosion for missiles and torpedoes,
//    burning wreck for 12, smoke puff otherwise; scaled per craft type.
//  - Damage, then force feedback 0xc at 35 + 65 * strength (strength = damage / 20, 0..1).
//  - Pitch and roll kicks away from the hit, cockpit shake.
//  - Message 9 (record byte +0x18 = 0xb) to OBJLIST_WINGMEN.
void __cdecl Craft_OnHit(CraftVars* cv, ObjHitMsg* hit)
{
    f32* at = hit->pos;
    if (g_PlayerDying || g_MissionOver)
        return;
    if ((g_PlayerCtrlFlags[cv->player] & CTRLF_NO_CRASH) ||
        (Player_Craft(cv->player)->statusFlags & (CRAFTST_DYING | CRAFTST_CRASHED | CRAFTST_EXPLODED | CRAFTST_INVULN)))
        return;

    if (at) {
        CraftFx_PlayHitSound(cv);
        f32 fxScale = 0.0f;   // the original leaves it unset for types > 8 (none exist)
        switch (cv->craftType) {
#ifdef RE_V10
        case CRAFT_XWING: case CRAFT_AWING:         fxScale = 0.2f; break;
#else
        case CRAFT_XWING: case CRAFT_AWING: case CRAFT_NABOO: fxScale = 0.2f; break;
#endif
        case CRAFT_VWING: case CRAFT_SPEEDER: case CRAFT_TIE: fxScale = 0.3f; break;
        case CRAFT_YWING: case CRAFT_T16:         fxScale = 0.55f; break;
        case CRAFT_FALCON:                 fxScale = 0.8f; break;
        }
        f32 fxPos[3];
        switch (hit->type) {
        case SHOT_MISSILE: case SHOT_AI_MISSILE: case SHOT_TORPEDO:
            Sfx_BacktrackPos(at, NULL, fxPos, -0.1f);
            Explosion_Spawn(((ObjBody*)(fxPos)), 0.6f * fxScale);
            break;
        case SHOT_ION:
            Sfx_BacktrackPos(at, NULL, fxPos, -0.1f);
            Sfx_SpawnBurningWreck((HalVec3*)fxPos, NODE_NIL, 0.5f * fxScale, 0);
            break;
        default:
            Sfx_BacktrackPos(at, NULL, fxPos, -0.1f);
            Sfx_SpawnSmokePuff((HalVec3*)fxPos, 0.04f * fxScale, 0.02f);
            break;
        }
    }

    CraftFx_ApplyDamage(cv, (f32)hit->damage);
    f32 strength = (f32)hit->damage / 20.0f;
    if (strength > 1.0f)
        strength = 1.0f;
    if (strength < 0.0f)
        strength = 0.0f;
    FF_PlayEffect(0xc, (s32)(strength * 65.0f + 35.0f), -1, -1, 0);

    if (at) {
        HalVec3 away;
        away.x = cv->body.frame.pos.x - at[0];
        away.y = cv->body.frame.pos.y - at[1];
        away.z = cv->body.frame.pos.z - at[2];
        // Nose kicks up when the hit and the craft's up vector are on the same side.
        f32 upY = cv->body.frame.up.y;
        if ((away.y > 0.0f && upY > 0.0f) || (away.y < 0.0f && upY < 0.0f))
            cv->pitchImpulse = cv->hitPitchKick * strength + cv->pitchImpulse;
        else
            cv->pitchImpulse = cv->pitchImpulse - cv->hitPitchKick * strength;
        Vec_SafeNormalize(&away);
        f32 ahead = hal_VecDot(&away, &cv->body.frame.fwd);
        if (ahead > 0.0f)
            cv->rollImpulse = cv->hitRollKick * strength + cv->rollImpulse;
        else
            cv->rollImpulse = cv->rollImpulse - cv->hitRollKick * strength;
        // The original also computes (s32)(ahead * 8 - 0.5) & 7 here and never uses it.
        Cockpit_HitShake(cv, &away, strength);
    }
    SongMgr_Stub2();
    // Uninitialised in the original except byte +0x18.
    u8 msg[0x1c] = {};
    msg[0x18] = NOTE_PLAYER_HIT;
    msg_SendToList(g_ObjListIds[OBJLIST_WINGMEN], MSG_NOTE, msg);
}
RE_HOOK(0x00413AD6, Craft_OnHit);

// ---------------------------------------------------------------------------------------------
// Start position (0x0040e765, 0x0040eaea)

#define g_LevelBoxMinX   world_hmap.boxMinX
#define g_LevelBoxMaxX   world_hmap.boxMaxX
#define g_LevelBoxMinZ   world_hmap.boxMinZ
#define g_LevelBoxMaxZ   world_hmap.boxMaxZ
RE_FUNC(0x004CBA48, StartActor*, __cdecl, Actor_Find, (const char* name));

// 0x0040eaea: the nearest enabled checkpoint (actor type 2) to pos, or null. A checkpoint is
// enabled when its game flag is set and its game counter has reached the minimum (either
// condition is skipped when its index is 0).
StartActor* __cdecl Craft_FindCheckpoint(f32* pos)
{
    f32 best = 1.0e7f;
    StartActor* found = NULL;
    for (u32 i = 0; i < g_LevelActors->numActors; i++) {
        if (g_LevelActors->actors[i]->BaseType != ACTORTYPE_CHECKPOINT)
            continue;
        StartActor* a = (StartActor*)g_LevelActors->actors[i];
        if (a->gate.flag != 0 && g_ScriptFlags[a->gate.flag] == 0)
            continue;
        if (a->gate.counter != 0 && g_GameCounters[a->gate.counter] < a->gate.counterMin)
            continue;
        HalVec3 d;
        d.x = pos[0] - a->pos.x;
        d.y = pos[1] - a->pos.y;
        d.z = pos[2] - a->pos.z;
        f32 dist = hal_VecLength(&d);
        if (dist < best) {
            best = dist;
            found = a;
        }
    }
    return found;
}
RE_HOOK(0x0040EAEA, Craft_FindCheckpoint);

// 0x0040e765: puts the craft at the checkpoint nearest respawnPos, else at the actor
// player_StartPosition, else 10 units above the ground in the middle of the level, facing +z.
// The two fresh-start cases also set the level box (inset by the actor's border, or 15) and
// the altitude band (the actor's, or -15..15). Clears flag 0x10 of the craft object.
void __cdecl Craft_PlaceAtStart(CraftVars* cv, f32* respawnPos)
{
    StartActor* start = NULL;
    StartActor* checkpoint = NULL;
    HalVec3 euler;
    if (respawnPos)
        checkpoint = Craft_FindCheckpoint(respawnPos);
    if (respawnPos == NULL || checkpoint == NULL) {
        start = Actor_Find("player_StartPosition");
        if (start) {
            cv->body.frame.pos.x = start->pos.x;
            cv->body.frame.pos.y = start->pos.y;
            cv->body.frame.pos.z = start->pos.z;
            euler = start->euler;
            g_LevelMinX = g_LevelBoxMinX + start->border;
            g_LevelMaxX = g_LevelBoxMaxX - start->border;
            g_LevelMinZ = g_LevelBoxMinZ + start->border;
            g_LevelMaxZ = g_LevelBoxMaxZ - start->border;
            // fcomp/C0: also taken when unordered
            if (!(start->flightMinY >= start->flightMaxY)) {
                g_CraftMinY = start->flightMinY;
                g_CraftMaxY = start->flightMaxY;
            } else {
                g_CraftMinY = -15.0f;
                g_CraftMaxY = 15.0f;
            }
        } else {
            cv->body.frame.pos.x = (g_LevelBoxMaxX - g_LevelBoxMinX) / 2.0f + g_LevelBoxMinX;
            cv->body.frame.pos.z = (g_LevelBoxMaxZ - g_LevelBoxMinZ) / 2.0f + g_LevelBoxMinZ;
            cv->body.frame.pos.y =
                World_GetHeight(cv->body.frame.pos.x, cv->body.frame.pos.z, g_HeightCache, NULL) - 10.0f;
            euler.x = 0.0f;
            euler.y = 0.0f;
            euler.z = 1.0f;   // sic: a direction, used as a 1 degree z rotation
            g_LevelMinX = g_LevelBoxMinX + 15.0f;
            g_LevelMaxX = g_LevelBoxMaxX - 15.0f;
            g_LevelMinZ = g_LevelBoxMinZ + 15.0f;
            g_LevelMaxZ = g_LevelBoxMaxZ - 15.0f;
            g_CraftMinY = -15.0f;
            g_CraftMaxY = 15.0f;
        }
    } else {
        cv->body.frame.pos.x = checkpoint->pos.x;
        cv->body.frame.pos.y = checkpoint->pos.y;
        cv->body.frame.pos.z = checkpoint->pos.z;
        euler = checkpoint->euler;
    }
    HalMatrix* m = &Player_Craft(cv->player)->orient;
    Mtx_FromEuler(m, 0.0f, 0.0f, 0.0f);
    hal_MtxRotateX(m, euler.x);
    hal_MtxRotateY(m, euler.y);
    hal_MtxRotateZ(m, euler.z);
    Player_Craft(cv->player)->orient.t.x = cv->body.frame.pos.x;
    Player_Craft(cv->player)->orient.t.y = cv->body.frame.pos.y;
    Player_Craft(cv->player)->orient.t.z = cv->body.frame.pos.z;
    Frame_FromMatrix(&cv->body.frame, m);
    Mtx_ToEuler(m, &euler, &cv->yaw);
    Obj_ClearFlag10(Obj_Get(cv->objId));
}
RE_HOOK(0x0040E765, Craft_PlaceAtStart);

// ---------------------------------------------------------------------------------------------
// Cockpit model of the first-person view (0x0040d660..0x0040e38b), types in craft/cockpit_view.h.

#include "craft/craft_ctrl.h"
#include "main/game.h"
RE_VAR_DEF(0x00645A3C, 0x4, CockpitVars *, g_Cockpit);

RE_FUNC(0x0047A3AB, void, __cdecl, Hud_SetupFace, (void* face, ModelNamedObj* obj, s8 flag));
RE_FUNC(0x0047A664, void, __cdecl, Hud_SetText, (void* face, u16 material, u8* colour));
RE_FUNC(0x004D9D56, u32, __cdecl, Player_GetCraftType, (s32 player));
RE_VAR(0x00704CC4, u16 *, g_ParticleSprites);
u8 __cdecl Secondary_IsType4Active(void);   // xwing.c
RE_FUNC(0x004706D7, ModelInst*, __cdecl, Model_CreateInst, (const char* name));
void __cdecl Model_FreeInst(ModelInst* inst);   // src/main/object.c
void __cdecl Model_SetDrawFlags(ModelInst* inst, void* objList, u32 set, u32 clear);   // src/main/object.c
u8 __cdecl Secondary_GetAmmo(void);         // xwing.c
ModelNamedObj* __cdecl Model_FindNamed2C(ModelInst* inst, char* name);   // src/main/object.c

static const char k_cockpitFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\cockpit.c";

// 0x0040d660: sway the cockpit model away from a hit: x by 0.005 against the side of the hit
// (dir in front: -), y by 0.005 (+ when dir.y and the craft's up.y have the same sign). The caller
// pushes the hit strength, which is not read.
void __cdecl Cockpit_HitShake(CraftVars* cv, HalVec3* dir, f32 strength)
{
    (void)strength;
    CockpitVars* ckpt = (CockpitVars*)Obj_Get(Player_Craft(cv->player)->cockpitId)->data;
    if (ckpt == NULL)
        Assert_Fail("ckpt != NULL", k_cockpitFile, 0xad);
    if (hal_VecDot(dir, &cv->body.frame.fwd) > 0.0f)
        ckpt->sway.x -= 0.005f;
    else
        ckpt->sway.x += 0.005f;
    // x87: a NaN counts as below 0 in the second test.
    if ((dir->y > 0.0f && cv->body.frame.up.y > 0.0f) ||
        (!(dir->y >= 0.0f) && !(cv->body.frame.up.y >= 0.0f)))
        ckpt->sway.y += 0.005f;
    else
        ckpt->sway.y -= 0.005f;
}
RE_HOOK(0x0040D660, Cockpit_HitShake);

// Spring a sway component back toward 0 by 0.00125 per frame.
static void Cockpit_Settle(f32* v, f32 frames)
{
    if (*v > 0.0f) {
        *v -= 0.00125f * frames;
        if (!(*v >= 0.0f))
            *v = 0.0f;
    } else {
        *v += 0.00125f * frames;
        if (*v > 0.0f)
            *v = 0.0f;
    }
}

// 0x0040d762: the cockpit object. MSG_CREATE data: f32 player. MSG_UPDATE places the cockpit
// model at the craft (scaled, with the sway) and sets the cockpit camera's eye offset. MSG_DRAW
// draws it in the cockpit view while option bit 0x20 is set, the craft is shown and not hidden,
// and (in flight) the type-4 secondary view is not armed.
s32 __cdecl Cockpit_Handler(GameObj* obj, s16 msg, void* data)
{
    CockpitVars* ck = (CockpitVars*)obj->data;
    f32* dt = (f32*)data;
    switch ((u16)msg) {
    case MSG_CREATE:
        ck = (CockpitVars*)gsys_malloc(sizeof(CockpitVars), 0);
        obj->data = ck;
        if (ck == NULL)
            Assert_Fail("cv != NULL", k_cockpitFile, 0x17a);
        ck->player = (s32)*(f32*)data;
        ck->cockpit_inst = Model_CreateInst(g_CockpitModels[Player_GetCraftType(ck->player)]);
        if (ck->cockpit_inst == NULL)
            Assert_Fail("cv->cockpit_inst != NULL", k_cockpitFile, 0x180);
        hal_MtxIdentity(&ck->cockpit_inst->nodes[0].local);
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        Model_SetDrawFlags(ck->cockpit_inst, NULL, HALOBJ_CACHE | HALOBJ_NOFOG, 0);
        ck->sway.x = 0.0f;
        ck->sway.y = 0.0f;
        ck->sway.z = 0.0f;
        ck->hideTimer = 0.0f;
        g_CockpitHideTimer = ck->hideTimer;
        g_Cockpit = ck;
        hal_MtxIdentity(&ck->cockpit_inst->nodes[0].local);
        Cockpit_InitLights(ck, (u8)Player_GetCraftType(ck->player));
        break;

    case MSG_DESTROY:
        Model_FreeInst(ck->cockpit_inst); // ck itself is not freed
        break;

    case MSG_UPDATE: {
        s32 p = ck->player;
        CraftVars* cv = Player_Craft(p);
        g_CockpitHideTimer = ck->hideTimer;
        f32 scale = g_CockpitScales[Player_GetCraftType(p)];
        HalVec3 eye;
        Vec_Scale(&eye, scale, &g_CockpitOffsets[Player_GetCraftType(p)]);
        HalMatrix m = cv->orient;
        if (Player_GetCraftType(p) == CRAFT_FALCON) {   // Falcon: the cockpit sits off to the side
            HalVec3 side = {eye.x, 0.0f, 0.0f};
            HalVec3 at;
            hal_MtxTransformPoint(&m, &side, &at);
            m.t = at;
        }
        const f32 frames = Frame_Steps(*dt);
        f32 gain = -0.005f;
        if (cv->statusFlags & CRAFTST_PLAYER) {
            if (Ctrl_IsActionDown(p, ACT_VIEW) && !(g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE))
                gain *= 1.3f;
            if ((!Ctrl_IsActionDown(p, ACT_VIEW) ||
                 (!(g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE) && !g_PlayerDying)) &&
                !Ctrl_IsActionDown(p, ACT_LOOK) && crt_fabs(g_CtrlAxes[p][1]) > (double)0.1f) {
                if (!(crt_fabs(ck->sway.x) >= 0.024999999441206455)) {
                    ck->sway.x += g_CtrlAxes[p][1] * gain * frames;
                    if (crt_fabs(ck->sway.x) > 0.024999999441206455)
                        ck->sway.x = ck->sway.x > 0.0f ? 0.024999999f : -0.024999999f;
                }
                ck->sway.y += g_CtrlAxes[p][0] * 0.005f * frames;
                if (crt_fabs(ck->sway.y) > (double)0.015f)
                    ck->sway.y = ck->sway.y > 0.0f ? 0.015f : -0.015f;
            }
            ck->sway.z = g_CtrlAxes[p][0] * 0.005f;
            Cockpit_Settle(&ck->sway.x, frames);
            Cockpit_Settle(&ck->sway.y, frames);
            ck->hideTimer -= *dt;
            if (!(ck->hideTimer >= 0.0f))
                ck->hideTimer = 0.0f;
            g_CockpitHideTimer = ck->hideTimer;
        } else {
            ck->hideTimer = 0.0f;
            g_CockpitHideTimer = ck->hideTimer;
        }
        Camera* cam = Viewport_ActiveCamera(p);
        if (cam->mode != CAMMODE_COCKPIT)
            cam = &g_Cameras[p][0];
        cam->offset.x = eye.x;
        cam->offset.y = -eye.y + cam->offsetAlt.y;
        cam->offset.z = -eye.z + cam->offsetAlt.z;
        HalVec3 pos;
        hal_MtxTransformPoint(&m, &ck->sway, &pos);
        HalMatrix sc;
        hal_MtxSetScale(&sc, scale, scale, scale);
        hal_MtxMul(&m, &sc, &m);   // as in the original: out is the first input
        m.t = pos;
        ck->cockpit_inst->nodes[0].local = m;
        Cockpit_UpdateLights(ck, (u8)Player_GetCraftType(p), *dt);
        break;
    }

    case MSG_DRAW: {
        s32 p = ck->player;
        CraftVars* cv = Player_Craft(p);
        f32 t = ck->hideTimer;
        if (Viewport_ActiveCamera(p)->mode == CAMMODE_COCKPIT && (g_PlayerCtrlFlags[p] & CTRLF_COCKPIT) &&
            !(cv->statusFlags & CRAFTST_HIDDEN) && !(t < 0.0f || t > 0.0f) &&
            (!Secondary_IsType4Active() || !Secondary_GetAmmo() || !(cv->statusFlags & CRAFTST_PLAYER))) {
            g_CockpitClipFar = g_CockpitFarZ[Player_GetCraftType(p)];
            g_CockpitClipNear = g_CockpitNearZ[Player_GetCraftType(p)];
            // Link the model at the head of the draw list (DrawMsgArgs).
            HalNode** list = ((DrawMsgArgs*)data)->drawList[VPLIST_COCKPIT];
            ck->cockpit_inst->drawNext = *list;
            if (ck->cockpit_inst->drawNext != NULL)
                ((ModelNode*)ck->cockpit_inst->drawNext)->drawPrev = &ck->cockpit_inst->drawNext;
            *list = (HalNode*)&ck->cockpit_inst->drawNext;
        }
        break;
    }
    default:
        break;
    }
    return 1;
}
RE_HOOK(0x0040D762, Cockpit_Handler);

// 0x0040df80 (was Cockpit_UpdateGauges): find the warning-light meshes of the cockpit model.
// Quirk: lights that are missing are skipped, but Cockpit_UpdateLights reads the blink row by
// slot, so a missing light shifts the rows of the later ones.
void __cdecl Cockpit_InitLights(CockpitVars* ck, u8 craftType)
{
    CockpitLightDef* defs = g_CockpitLights[craftType];
    if (defs == NULL)
        return;
    ck->numLights = 0;
    for (u8 i = 0; defs[i].name != 0; i++) {
        ModelNamedObj* o = Cockpit_FindNamed(RE_IMAGE_PTR(defs[i].name));
        if (o == NULL)
            continue;
        Hud_SetupFace(ck->lights[ck->numLights], o, 1);
        ck->lightTimer[ck->numLights] = g_CockpitBlink[defs[ck->numLights].blink][0];
        ck->lightPhase[ck->numLights] = 0;
        ck->numLights++;
    }
}
RE_HOOK(0x0040DF80, Cockpit_InitLights);

// 0x0040e09d (was Cockpit_UpdateDisplay): blink the warning lights: phases off, fade in, on,
// fade out, each g_CockpitBlink[blink][phase] seconds. The alpha goes into byte 3 of the shared
// colour (red, green or white by the name's 6th letter).
void __cdecl Cockpit_UpdateLights(CockpitVars* ck, u8 craftType, f32 dt)
{
    CockpitLightDef* defs = g_CockpitLights[craftType];
    u8* colour = g_CockpitWhite;   // the original leaves it unset for other letters (none exist)
    if (defs == NULL)
        return;
    for (u8 i = 0; i < ck->numLights; i++) {
        ck->lightTimer[i] -= dt;
        if (!(ck->lightTimer[i] > 0.0f)) {
            ck->lightPhase[i] = (ck->lightPhase[i] + 1) & 3;
            ck->lightTimer[i] = g_CockpitBlink[defs[i].blink][ck->lightPhase[i]];
        }
        f32 f = ck->lightTimer[i] / g_CockpitBlink[defs[i].blink][ck->lightPhase[i]];
        u8 alpha = 0;
        switch (ck->lightPhase[i]) {
        case 0: alpha = 0; break;
        case 1: alpha = (u8)(s32)((1.0f - f) * 255.0f); break;
        case 2: alpha = 0xff; break;
        case 3: alpha = (u8)(s32)(f * 255.0f); break;
        }
        switch (((const char*)RE_IMAGE_PTR(defs[i].name))[5]) {
        case 'r': colour = g_CockpitRed; break;
        case 'g': colour = g_CockpitGreen; break;
        case 'w': colour = g_CockpitWhite; break;
        }
        colour[3] = alpha;
        if (ck->lightPhase[i] == 0)
            Hud_SetText(ck->lights[i], HAL_MATERR, colour);
        else
            Hud_SetText(ck->lights[i], g_ParticleSprites[0x12], colour);
    }
}
RE_HOOK(0x0040E09D, Cockpit_UpdateLights);

// 0x0040e33a: a named mesh of the cockpit model (Model_FindNamed2C).
ModelNamedObj* __cdecl Cockpit_FindNamed(char* name)
{
    return Model_FindNamed2C(g_Cockpit->cockpit_inst, name);
}
RE_HOOK(0x0040E33A, Cockpit_FindNamed);

// 0x0040e354: the cockpit model's matrix (radar).
void __cdecl Cockpit_GetMatrix(HalMatrix* out)
{
    *out = g_Cockpit->cockpit_inst->nodes[0].local;
}
RE_HOOK(0x0040E354, Cockpit_GetMatrix);

// 0x0040e371 (was Cockpit_GetParams): near and far plane of the cockpit pass (camera.c).
void __cdecl Cockpit_GetClipRange(f32* nearZ, f32* farZ)
{
    *nearZ = g_CockpitClipNear;
    *farZ = g_CockpitClipFar;
}
RE_HOOK(0x0040E371, Cockpit_GetClipRange);

RE_VAR_DATA(0x005E9080, 0x24, CockpitLightDef*[9], g_CockpitLights,
{
    (CockpitLightDef*)RE_ADDR(0x005E8E90), (CockpitLightDef*)RE_ADDR(0x005E8EC8),
    (CockpitLightDef*)RE_ADDR(0x005E8F00), (CockpitLightDef*)RE_ADDR(0x005E8F38),
    (CockpitLightDef*)RE_ADDR(0x005E8F70), (CockpitLightDef*)RE_ADDR(0x005E8FA0),
    (CockpitLightDef*)RE_ADDR(0x005E8FD0), (CockpitLightDef*)RE_ADDR(0x005E9000),
    (CockpitLightDef*)RE_ADDR(0x005E9038),
});
