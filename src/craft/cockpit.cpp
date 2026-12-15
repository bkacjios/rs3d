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
#include "simulation/craft_fn.h"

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
    case 0: case 1: case 5: case 8:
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
    WorldHit ground[2];                          // under the craft, and 10 frames ahead

    Craft_UpdateScrapeSound(cv);
    f32 clearance = World_GetHeight(cv->body.frame.pos.x, cv->body.frame.pos.z, g_HeightCache, 0)
                    - cv->body.frame.pos.y;

    // Surface impact effect parameters per craft type
    f32 sfxSize = 0.4f;
    f32 scrapeHeight = 0.2f;
    f32 sfxScale = 0.7f;
    switch (cv->craftType) {
    case 0:
    case 1:
        break;
    case 2:
        sfxSize = 0.2f;
        break;
    case 3:
        scrapeHeight = 0.3f;
        break;
    case 4:                                      // snowspeeder: its own effect, low to the ground
        scrapeHeight = 0.25f;
        sfxSize = -0.2f;
        sfxScale = 0.2f;
        if (clearance < scrapeHeight) {
            if (Viewport_Camera(0)[2] != 3)
                Sfx_SpawnSurfaceImpact(cv->objId, &cv->body.frame.pos, sfxSize, 4.0f, -85.0f,
                                       0.05f, 0.2f, &zero, sfxScale);
            Craft_PlayScrapeSound(cv);
        } else {
            Craft_StopScrapeSound(cv);
        }
        scrapeHeight = -10.0f;                   // never true below
        break;
    case 5:
        scrapeHeight = 0.4f;
        sfxSize = 1.0f;
        sfxScale = 1.8f;
        break;
    case 6:
        sfxSize = 0.2f;
        sfxScale = 0.5f;
        break;
    case 7:
        sfxSize = 0.5f;
        scrapeHeight = 0.4f;
        sfxScale = 1.0f;
        break;
    case 8:
        sfxSize = 0.2f;
        sfxScale = 0.2f;
        break;
    }
    if (clearance < scrapeHeight) {
        if (Viewport_Camera(0)[2] != 3)
            Sfx_SpawnSurfaceImpact(cv->objId, &cv->body.frame.pos, sfxSize, 10.0f, 60.0f, 0.2f,
                                   0.5f, &zero, sfxScale);
        Craft_PlayScrapeSound(cv);
    } else {
        Craft_StopScrapeSound(cv);
    }

    f32 ceiling;                                 // highest allowed altitude
    f32 floorAlt;                                // lowest allowed altitude (flying craft)
    f32 groundAhead = 0.0f;                      // -height of the ground one frame ahead
    if (cv->craftType < 3 || cv->craftType > 4) {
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
        step = cv->speed * dt * 10.0f;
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
            cv->body.frame.fwd.y = cv->body.frame.fwd.y * t;
            hal_VecNormalize(&cv->body.frame.fwd);
            hal_VecCross(&axis, &oldFwd, &cv->body.frame.fwd);
            f32 angle = Math_Acos(hal_VecDot(&oldFwd, &cv->body.frame.fwd)) * k_radToDeg2;
            hal_QuatFromAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &oldFwd, &cv->body.frame.fwd);
            oldFwd = cv->body.frame.up;
            hal_QuatRotateVector(&q, &oldFwd, &cv->body.frame.up);
            *pitch = *pitch * t;
            if (cv->pitchRate < 0.0f)
                cv->pitchRate = cv->pitchRate * t;
        }
        if (t == 0.0f)
            cv->body.frame.pos.y = (cv->altitude - ceiling) * 0.5f + cv->body.frame.pos.y;
    } else if (cv->craftType == 4 || cv->craftType == 3) {
        // Ground craft: follow the ground ahead.
        f32 above = -groundAhead - cv->body.frame.pos.y;
        f32 far, near;
        if (cv->craftType == 4) {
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
                *pitch = (1.0f - g_GroundPitchBlend) * *pitch + groundPitch * g_GroundPitchBlend;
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
                *roll = (1.0f - g_GroundRollBlend) * *roll + groundRoll * g_GroundRollBlend;
            }

            if (t == 1.0f)
                cv->body.frame.pos.y = cv->body.frame.pos.y - (near - above) * 0.5f;
        }
    } else if (floorAlt - 2.5f > cv->altitude) {
        // Within 2.5 of the floor: same bend for a descending craft.
        if (cv->altitude < floorAlt)
            t = 1.0f - (floorAlt - cv->altitude) / 2.5f;
        else
            t = 0.0f;
        if (cv->body.frame.fwd.y > 0.0f && cv->speed > 0.0f) {
            oldFwd = cv->body.frame.fwd;
            cv->body.frame.fwd.y = cv->body.frame.fwd.y * t;
            hal_VecNormalize(&cv->body.frame.fwd);
            hal_VecCross(&axis, &oldFwd, &cv->body.frame.fwd);
            f32 angle = Math_Acos(hal_VecDot(&oldFwd, &cv->body.frame.fwd)) * k_radToDeg2;
            hal_QuatFromAxisAngle(&q, &axis, angle);
            hal_QuatRotateVector(&q, &oldFwd, &cv->body.frame.fwd);
            oldFwd = cv->body.frame.up;
            hal_QuatRotateVector(&q, &oldFwd, &cv->body.frame.up);
            *pitch = *pitch * t;
            if (cv->pitchRate > 0.0f)
                cv->pitchRate = cv->pitchRate * t;
        }
        if (t == 0.0f)
            cv->body.frame.pos.y = cv->body.frame.pos.y - (cv->altitude - floorAlt) * 0.5f;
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
    if (cv->craftType == 5)
        hal_MtxSetScale(&scale, 0.021875f, 0.021875f, 0.021875f);   // Falcon
    else
        hal_MtxSetScale(&scale, 0.0125f, 0.0125f, 0.0125f);
    hal_MtxMul(m, &scale, reinterpret_cast<HalMatrix*>(reinterpret_cast<u8*>(cv->inst) + 0x28));
    CraftVars* p = Player_Craft(cv->player);
    p->eulerCopy[0] = cv->yaw;
    p->eulerCopy[1] = cv->pitch;
    p->eulerCopy[2] = cv->roll;
}
RE_HOOK(0x00412571, Craft_UpdateMatrix);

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

    if (g_LoopMode == 7)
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
    if (Viewport_Camera(p)[2] == 3 || Viewport_Camera(p)[2] == 2) {   // cockpit views
        turnIn = turnIn * 0.85f;
        pitchIn = pitchIn * 0.85f;
    }
    if (!(g_PlayerCtrlFlags[p] & CTRLF_LINEAR_STICK) && (cv->craftType < 3 || cv->craftType > 4)) {
        turnIn = (f32)(fabs(turnIn) * (double)turnIn);
        pitchIn = (f32)(fabs(pitchIn) * (double)pitchIn);
    }

    HalMatrix* m = &Player_Craft(p)->orient;
    Craft_TickWarningTimer(cv, dt);

    if (g_PlayerDying != 0 && (Viewport_Camera(p)[0] & 0x80))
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
    auto rollHeld = [&]() -> bool {
        return Ctrl_IsActionDown(p, 0x10) != 0 &&
               ((g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE) || g_PlayerDying != 0);
    };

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
        if (cv->craftType == 0 || cv->craftType == 5)
            rollRate = rollRate * 1.2f;
    }

    // Yaw from the turn axis
    if (!(g_PlayerCtrlFlags[p] & CTRLF_ROLL_BUTTON) || !rollHeld()) {
        scaledTurn = turnIn * cv->turnScale;
        yawRate = yawRate - scaledTurn * cv->yawGain * cv->turnScale;
        switch (cv->craftType) {
        case 0: case 1: case 2: case 5: case 6: case 7: case 8: {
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

    if (!(g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE) && Viewport_Camera(p)[2] != 3 &&
        Viewport_Camera(p)[2] != 2)
        bankPull = 0.0f;
    if ((rightDown && turnIn > 0.0f) || (!rightDown && turnIn < 0.0f))
        bankPull = 0.0f;
    if (Ctrl_IsActionDown(p, 0x10) && !(g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE) && cv->turnScale > 1.0f)
        yawRate = yawRate * cv->turnScale;

    f32 pitchDelta = -(pitchIn * cv->turnScale) * (cv->pitchGain * cv->turnScale);
    if (g_PlayerCtrlFlags[p] & CTRLF_INVERT_PITCH)
        pitchDelta = -pitchDelta;
    pitchRate = pitchRate + pitchDelta;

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
    } else if (pitchIn == 0.0f && turnIn == 0.0f && !rollHeld()) {
        if (fabs(pitchDeg) > 60.0) {
            if (m->m[5] < 0.0f)
                g_AutoPitchActive = 1;
            else if (g_GameLevel == 10)
                g_AutoPitchActive = 1;
        }
        if (fabs(pitchDeg) < 0.5)
            g_AutoPitchActive = 0;
    } else {
        g_AutoPitchActive = 0;
    }

    // Auto roll levelling
    if ((g_PlayerCtrlFlags[p] & CTRLF_AUTO_LEVEL) && pitchIn == 0.0f && turnIn == 0.0f) {
        if (!(g_PlayerCtrlFlags[p] & CTRLF_ROLL_BUTTON) || !rollHeld())
            autoLevel = 1;
        else
            autoLevel = 0;
    }
    if (!(g_PlayerCtrlFlags[p] & CTRLF_ROLL_BUTTON)) {
        if (pitchIn == 0.0f && turnIn == 0.0f)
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
    } else if (Ctrl_IsActionDown(p, 3)) {                    // action 3 freezes the rates
        cv->yawRate = 0.0f;
        cv->pitchRate = 0.0f;
        cv->rollRate = 0.0f;
    }
    cv->pitchRate = cv->pitchRate + cv->pitchImpulse;
    cv->rollRate = cv->rollRate + cv->rollImpulse;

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
        if (!(g_PlayerCtrlFlags[p] & CTRLF_NO_CRASH) && !(Player_Craft(p)->statusFlags & 0x78)) {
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
        if (!(g_PlayerCtrlFlags[p] & CTRLF_NO_CRASH) && !(Player_Craft(p)->statusFlags & 0x78)) {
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
        !(Player_Craft(p)->statusFlags & CRAFTST_OUT_OF_BOUNDS) && !Ctrl_IsActionDown(p, 3) &&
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

    if (fabs(cv->yawRate) < 0.1f)
        cv->yawRate = 0.0f;
    if (fabs(cv->pitchRate) < 0.1f)
        cv->pitchRate = 0.0f;
    if (fabs(cv->rollRate) < 0.1f)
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
    case 0: case 1: case 2: case 5: case 6: case 7: case 8:
        if (!(g_PlayerCtrlFlags[p] & CTRLF_ALT_MODE) && Viewport_Camera(p)[2] != 3 &&
            Viewport_Camera(p)[2] != 2) {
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
                f32 t = (horiz - 0.15f) / 0.1f;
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
    case 3: case 4:
        Mtx_FromEuler(m, cv->yaw, cv->pitch, 0.0f);
        break;
    default:
        Mtx_FromEuler(&rot, cv->yawRate, cv->pitchRate, cv->rollRate);
        hal_MtxMul(m, &rot, m);
        break;
    }
    if (cv->craftType > 2 && cv->craftType < 5) {             // ground craft: roll on top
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
        sndRemoveEmitter(cv->scrapeEmitter);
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
    u16 flags = 0x30;
    u32 pick = (u32)crt_rand() & 3;
    if (pick > 2)
        pick = 2;
    if (g_HitCommentUrgent != 0) {
        flags &= ~0x10;
        g_HitCommentUrgent = 0;
    }
    s32 base = (g_GameLevel != 15) ? 0x116 : 0x1fe;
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
    if (cv->scrapeEmitterActive != 0 || g_LoopMode != 0)
        return;
    if (!(Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER))
        return;
    cv->scrapeEmitterActive = 1;
    s32 surface = World_GetSurfaceType(cv->body.frame.pos.x, cv->body.frame.pos.z, g_HeightCache);
    if (surface == 1)
        sndAddEmitter(cv->scrapeEmitter, &cv->body.frame.pos, &cv->body.vel, 18.0f, 0.6f, 0xf, 0x7f,
                      0x7d, 0x50);
    else
        sndAddEmitter(cv->scrapeEmitter, &cv->body.frame.pos, &cv->body.vel, 18.0f, 0.6f, 0xf, 0x7e,
                      0x7d, 0x50);
}
RE_HOOK(0x00412441, Craft_PlayScrapeSound);

// 0x00412514: moves the scrape emitter. Quirk: passes the forward vector as the velocity.
void __cdecl Craft_UpdateScrapeSound(CraftVars* cv)
{
    if (cv->scrapeEmitterActive == 0 || g_LoopMode != 0)
        return;
    if (!(Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER))
        return;
    snd3d_SetEmitter(cv->scrapeEmitter, &cv->body.frame.pos, &cv->body.frame.fwd, 0x7d);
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
f32 __cdecl Craft_GetHeightLimit(void)
{
    return g_HeightLimit;
}
RE_HOOK(0x0040E438, Craft_GetHeightLimit);

f32 __cdecl Craft_GetMinHeight(void)
{
    return g_CraftMinY;
}
RE_HOOK(0x0040E75A, Craft_GetMinHeight);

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
    struct CollideHit {
        u8 kind;        // 0 object, 1 ground
        u8 point;       // probe point index
        u16 target;     // object id
        WorldHit info;
    };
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
    u16 id = 0xffff;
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
                Model_GetLocator(cv->inst, g_CollideLocators[i], 0, &pts[i].frame, 0, 0);

            if (Viewport_Camera(0)[2] == 3) {
                // Cockpit view: the zf probe moves along the craft's up axis
                f32 r, u, f;
                switch (cv->craftType) {
                case 0:
                    f = 0.0f; r = f; u = -8.2f;
                    break;
                case 3:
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
                    if (id != 0xffff)
                        break;
                }
                if (g_CollideClasses[j] != 0xffff) {
                    hits[count].target = id;
                    hits[count].info = objInfo;
                    hits[count].kind = 0;
                    hits[count].point = (u8)i;
                    count++;
                }
            }
            for (i = 0; i < 6; i++) {
                if (World_LineOfSight(&pts[i].frame.pos, &delta, g_HeightCache, &hits[count].info)) {
                    hits[count].kind = 1;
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
                if (h->kind == 1)
                    goto groundBump;
                hal_MtxSetRotX(&rot, -180.0f * dt);
                *pitch = 180.0f * dt + *pitch;
                if (cv->pitchRate < 0.0f)
                    cv->pitchRate = 0.0f;
                break;
            case 2:                                          // zb
                if (h->kind == 1)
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
                    if (h->kind == 0) {
                        if (h->info.impact < 0.7f)
                            goto steep;
                    } else if (h->kind != 1) {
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
                    if (h->kind == 1)
                        goto groundBump;
                    hal_MtxSetRotX(&rot, -180.0f * dt);
                    *pitch = 180.0f * dt + *pitch;
                    if (cv->pitchRate < 0.0f)
                        cv->pitchRate = 0.0f;
                    break;
                }
                if (h->kind == 1)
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
        if (*groundHit == 0) {
            struct { u16 objId; u8 handled; } query;
            query.objId = Player_GetObjId(0);
            query.handled = 0;
            msg_SendToList(h->target, 6, &query);
            if (query.handled == 0) {
                f32 damage = (5.0f - h->info.impact) * 8.0f;
                if (damage < 6.0f)
                    damage = 6.0f;
                else if (damage > 40.0f)
                    damage = 40.0f;
                ObjHitMsg hit;
                hit.sourceId = -1;
                hit.unk_02 = 0xffff;
                hit.unk_04 = 0;
                hit.damage = (result == 2) ? 500 : (u16)(s32)damage;
                hit.pos = 0;
                msg_SendToList(h->target, 5, &hit);
            }
        }
        // Quirk: can never be true, so the "landed upside down" crash is dead code.
        if (cv->craftType == 4 && cv->craftType == 3) {
            if (hal_VecDot(&cv->body.frame.up, &g_WorldUp) < 0.035f)
                result = 2;
        }
    }
    Frame_ToMatrix(&Player_Craft(cv->player)->orient, &cv->body.frame, 1.0f);
    return result;
}
RE_HOOK(0x00415750, Craft_Collide);
