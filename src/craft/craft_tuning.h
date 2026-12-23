// per-craft flight tuning set by every <craft>_Init (src/craft/<craft>.c). The original
// inlines one store per CraftVars field; the values are collected here in one table per craft.
#pragma once
#include "craft/craft_obj.h"

void __cdecl Craft_Reset(CraftVars* cv);   // 0x00413601, cockpit.c
RE_FUNC(0x00471C50, void*, __cdecl, Model_FindNode, (ModelInst* inst, const char* name, void** outInfo));
RE_FUNC(0x0046855C, void, __cdecl, Ctrl_SetActionHeldTime, (s32 unused, s32 action, s32 seconds));

// Analog throttle setup (naboo.c): speeds of the stick throttle and the brake/boost steps.
void __cdecl Craft_InitSpeed(f32 minSpeed, f32 cruise, f32 maxSpeed, f32 camStep, f32 brakeStep, f32 boostStep,
                             CraftVars* cv);

typedef struct CraftTuning CraftTuning;
struct CraftTuning {
    f32 speed;
    f32 accelStep;
    f32 decelStep;
    f32 turnScale;
    f32 bankTurnGain;
    f32 unk_104;
    f32 hoverHeight;
    f32 rollGain;
    f32 pitchGain;
    f32 yawGain;
    f32 bankLimit;
    f32 pitchLimit;
    f32 pitchRecoverRate;
    f32 levelRate;
    f32 hitRollKick;
    f32 rollImpulseDecay;
    f32 unk_144;
    f32 hitPitchKick;
    f32 pitchImpulseDecay;
    f32 unk_154;
    f32 deadzoneX;
    f32 deadzoneY;
    f32 refireTimer;
    f32 refireDelay;
    f32 refireDelayMulti;
    f32 unk_170;
    f32 unk_174;
};

// The tuning stores of <craft>_Init, then the rates and impulses every craft clears.
static inline void Craft_ApplyTuning(CraftVars* cv, const CraftTuning* t, bool setSpeed)
{
    if (setSpeed) {
        cv->speed = t->speed;
        cv->targetSpeed = t->speed;
        cv->accelStep = t->accelStep;
        cv->decelStep = t->decelStep;
    }
    cv->turnScale = t->turnScale;
    cv->bankTurnGain = t->bankTurnGain;
    cv->unk_104 = t->unk_104;
    cv->hoverHeight = t->hoverHeight;
    cv->rollGain = t->rollGain;
    cv->pitchGain = t->pitchGain;
    cv->yawGain = t->yawGain;
    cv->bankLimit = t->bankLimit;
    cv->pitchLimit = t->pitchLimit;
    cv->pitchRecoverRate = t->pitchRecoverRate;
    cv->levelRate = t->levelRate;
    cv->hitRollKick = t->hitRollKick;
    cv->rollImpulseDecay = t->rollImpulseDecay;
    cv->unk_144 = t->unk_144;
    cv->hitPitchKick = t->hitPitchKick;
    cv->pitchImpulseDecay = t->pitchImpulseDecay;
    cv->unk_154 = t->unk_154;
    cv->deadzoneX = t->deadzoneX;
    cv->deadzoneY = t->deadzoneY;
    cv->refireTimer = t->refireTimer;
    cv->refireDelay = t->refireDelay;
    cv->refireDelayMulti = t->refireDelayMulti;
    cv->unk_170 = t->unk_170;
    cv->unk_174 = t->unk_174;
    cv->rollImpulse = 0.0f;
    cv->pitchImpulse = 0.0f;
    cv->unk_11c = 0.0f;
    cv->yawRate = 0.0f;
    cv->pitchRate = 0.0f;
    cv->rollRate = 0.0f;
    cv->gunIndex = 0;
}

// Start of every <craft>_Init: status, player, craft type, Craft_Reset, shields. With
// g_GameInfo.progressFlags bit 0x40 [I] every craft gets 40 shields.
static inline CraftVars* Craft_InitBegin(s32* varsPlayer, s32 player, u16 status, u16 craftType, s32 shields)
{
    CraftVars* cv = Player_Craft(player);
    cv->statusFlags = status;
    *varsPlayer = player;
    cv->craftType = craftType;
    Craft_Reset(cv);
    cv->health = (f32)((g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_LOW_HEALTH)) ? 40 : shields);
    cv->maxHealth = cv->health;
    return cv;
}

// Model_FindNode with the original's assert.
static inline void* Craft_FindNode(CraftVars* cv, const char* name, void** info, const char* expr,
                                   const char* file, int line)
{
    void* node = Model_FindNode(cv->inst, name, info);
    if (node == NULL)
        Assert_Fail(expr, file, line);
    return node;
}
