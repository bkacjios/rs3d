// simulation: helpers shared by the per-craft Control/Update functions (src/craft/<craft>.cpp).
#pragma once
#include "simulation/craft_fn.h"

// Control actions (Ctrl_IsActionDown). [I] marks names guessed from one use.
enum CraftAction {
    ACT_LOOK = 3,          // [I]
    ACT_BRAKE = 9,
    ACT_BOOST = 0xc,
    ACT_VIEW = 0x10,       // [I] also "roll"/hard-bank with CTRLF_ROLL_BUTTON
    ACT_SPECIAL = 0x11,    // craft special: X-wing S-foils, Y-wing/Falcon/V-wing alternate modes
};
typedef enum CraftAction CraftAction;

// ---- callees: simulation craft helpers still original, and other areas -------------------------
// Analog throttle: moves *speed toward the stick throttle; a nonzero low byte of holdReset
// re-arms the 2 s hold that keeps the craft from slowing down right after a boost.
RE_FUNC(0x00419FB3, void, __cdecl, Craft_ThrottleFromStick, (f32* speed, f32* camDist, s32 holdReset, f32 dt));
RE_FUNC(0x0041A148, s32, __cdecl, Craft_GetBoostState, (void));           // <0 brake, 0, >0 boost
RE_FUNC(0x00424410, u8, __cdecl, Craft_IsBoosting, (u8 player));
// 0x0041a183 (naboo.c): engine force feedback; kick: throttle kicks, boosting: full rumble.
void __cdecl Craft_UpdateEngineEffects(f32 target, f32 speed, f32 scale, u8 kick, u8 boosting);
RE_FUNC(0x0041EEB3, void, __cdecl, Craft_SetSFoil, (s32 player, s32 mode, f32 time));
RE_FUNC(0x0041EEE1, s8, __cdecl, Craft_GetSFoil, (s32 player));
RE_FUNC(0x0041EEF7, f32, __cdecl, Craft_GetSFoilTime, (s32 player));
RE_FUNC(0x0046888A, u8, __cdecl, Ctrl_IsAxisActive, (s32 device, s32 axis));
RE_FUNC(0x0046841C, f32, __cdecl, Ctrl_GetActionHeldTime, (s32 unused, s32 action));
RE_FUNC(0x0046127B, void, __cdecl, Camera_UpdateCraft,
        (s32 player, f32 camDist, f32 camHeight, HalMatrix* orient, f32 zoom, f32 dt));
// MusyX one-shot 2D effect (audio), __fastcall: fxId in CX, vol in DL, pan on the stack.
RE_FUNC(0x0058EE59, u32, __fastcall, sndFXStart, (u16 fxId, u8 vol, u8 pan));

// Speed follows the throttle target by at most accelStep up / decelStep down per frame.
// The original inlines this after every Craft_UpdateEngineEffects call; it stores the target
// itself when the step would overshoot, in both halves.
static inline void Craft_StepSpeed(CraftVars* cv, f32 target)
{
    f32 step = cv->accelStep;
    if (target - cv->speed > step)
        cv->speed = cv->speed + step;
    else
        cv->speed = target;
    step = cv->decelStep;
    if (-step > target - cv->speed)
        cv->speed = cv->speed - step;
    else
        cv->speed = target;
}

// Model node of a moving part: its local matrix is at +0x1c.
static inline HalMatrix* Node_Matrix(void* node)
{
    return ((HalMatrix*)(((u8*)(node)) + 0x1c));
}

// One-shot sound at the craft: 2D when the camera is in the cockpit (mode 3), else a 3D
// emitter at the craft (maxDis 20, no emitter handle kept).
static inline void Craft_PlayFoilSound(CraftVars* cv, s32 player, u16 fx2d, u16 fx3d)
{
    if (Viewport_Camera(player)[2] == 3)
        sndFXStart(fx2d, 0x78, 0x40);
    else
        sndAddEmitter(NULL, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.0f, 0, fx3d, 0x5a, 0);
}

// Constants of the "scaled" throttle shared by the Falcon, T-16 and TIE Interceptor Control functions
// (each craft inlines the same code with its own literals).
typedef struct ScaledThrottle ScaledThrottle;
struct ScaledThrottle {
    f32 camDist;           // chase distance (also the camera height)
    f32 step;              // brake step and cruise-creep step per frame
    f32 camStep;           // camDist change on brake
    f32 minSpeed;          // x scale
    f32 holdGain;          // target += boost hold time (s) * holdGain
    f32 cruise;            // creep back up to this when no throttle input (x scale)
    f32 maxSpeed;          // x scale
    f32 zoomRange;         // camera zoom = (speed - min) / (zoomRange * scale) + 1
    bool engineGlow;       // [I] drive the boost effect state (Craft_SetSFoil mode 1); not the Interceptor
};

// Body of Falcon_Control / T16_Control / Interceptor_Control. *scale is reset to 1 after the speed update.
static inline void Craft_ControlScaled(CraftVars* cv, s32 player, f32* scale, f32 dt, const ScaledThrottle* k)
{
    if (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) {
        f32 target = cv->targetSpeed;
        f32 camDist = k->camDist;
        if (!Ctrl_IsActionDown(player, ACT_BRAKE) && !Ctrl_IsActionDown(player, ACT_BOOST))
            Craft_ThrottleFromStick(&target, &camDist, 0, dt);
        if (Ctrl_IsActionDown(player, ACT_BRAKE) && !Ctrl_IsActionDown(player, ACT_BOOST)) {
            target = target - k->step;
            camDist = camDist - k->camStep;
        }
        if (target < k->minSpeed * *scale)
            target = k->minSpeed * *scale;
        target = Ctrl_GetActionHeldTime(player, ACT_BOOST) / 1.0f * k->holdGain + target;
        Ctrl_GetActionHeldTime(player, ACT_BOOST);   // read again into a local the original never uses
        if (!k->engineGlow) {
        } else if ((Craft_GetBoostState() > 0 && !Ctrl_IsActionDown(player, ACT_BRAKE)) ||
                   Ctrl_IsActionDown(player, ACT_BOOST)) {
            if (Craft_GetSFoil(0) == 0)
                Craft_SetSFoil(0, 1, 0.0f);
        } else if (Craft_GetSFoil(0) == 1 && Craft_GetSFoilTime(0) == 0.0f) {
            Craft_SetSFoil(0, 1, 0.5f);
        }
        // cruise creep; note the unscaled speed test against the scaled clamp
        if (!Ctrl_IsAxisActive(0, 2) && !Ctrl_IsAxisActive(1, 2) &&
            !Ctrl_IsActionDown(player, ACT_BRAKE) && !Ctrl_IsActionDown(player, ACT_BOOST) &&
            cv->speed < k->cruise) {
            target = target + k->step;
            if (target > k->cruise * *scale)
                target = k->cruise * *scale;
        }
        if (camDist < 0.0f)
            camDist = 0.0f;
        if (cv->speed >= k->maxSpeed * *scale)
            camDist = 0.0f;
        if (target > k->maxSpeed * *scale)
            target = k->maxSpeed * *scale;
        Craft_UpdateEngineEffects(target, cv->speed, *scale, 1, 0);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target);
        *scale = 1.0f;
    }
    Craft_Fly(cv, dt);
    f32 zoom = (cv->speed - k->minSpeed * *scale) / (k->zoomRange * *scale) + 1.0f;
    Camera_UpdateCraft(player, k->camDist, k->camDist, &Player_Craft(player)->orient, zoom, dt);
}
