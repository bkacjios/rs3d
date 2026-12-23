// RE_ENHANCEMENTS: steps that the original takes once per frame, at the speed they have at 30 frames per second. Not
// original code. Without RE_ENHANCEMENTS every step is the original's.
#pragma once
#include "re/hook.h"
#include "main/game_flags.h"

// The length of this frame in units of 1/30 s: multiply a step per frame by it. 1 during a demo: its recorded input
// belongs to the original's steps.
static inline f32 Frame_Steps(f32 dt)
{
#ifdef RE_ENHANCEMENTS
    if ((RE_GLOBAL(0x00704240, u32) & GAMEF_DEMO) == 0)   // GameInfo.flags: demo playback
        return 30.0f * dt;
#endif
    (void)dt;
    return 1.0f;
}

// The time of one step: 1/30 s, or this frame's in the original.
static inline f32 Frame_StepTime(f32 dt)
{
#ifdef RE_ENHANCEMENTS
    if ((RE_GLOBAL(0x00704240, u32) & GAMEF_DEMO) == 0)
        return 1.0f / 30.0f;
#endif
    return dt;
}

// The same for a factor per frame: factor ^ steps.
static inline f32 Frame_Factor(f32 factor, f32 steps)
{
#ifdef RE_ENHANCEMENTS
    return factor > 0.0f ? __builtin_powf(factor, steps) : 0.0f;   // rounding can leave a fade just below 0
#else
    (void)steps;
    return factor;
#endif
}

// The same for whole steps: how many fall into this frame, `elapsed` seconds (this frame included) after the first one.
static inline s32 Frame_WholeSteps(f32 elapsed, f32 dt)
{
#ifdef RE_ENHANCEMENTS
    if ((RE_GLOBAL(0x00704240, u32) & GAMEF_DEMO) == 0) {
        s32 now = (s32)(elapsed * 30.0f) + 1;
        f32 before = elapsed - dt;
        return before < 0.0f ? now : now - ((s32)(before * 30.0f) + 1);
    }
#endif
    (void)elapsed;
    (void)dt;
    return 1;
}

extern s32 g_FrameTicks;       // GameLoop.c: whole steps in this frame, for counters of frames; 1 except in missions
extern s32 g_ShadowFadeStep;   // shadows.c: alpha step of this frame; the original's 0x20 except in missions
