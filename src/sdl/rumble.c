// RE_SDL: the game's force feedback (gsys/cifr.c's FF_*) as rumble through SDL, on the pads and joysticks it opened
// (sdl/input.c). The original plays the effects of an Immersion project (FORCE.IFR) with IFORCE2.dll on a DirectInput
// force feedback stick; each of its 19 effects here is a strength for each motor and a length instead.
//
// The effects playing are mixed (the stronger of each motor) and sent each time the game polls its sticks, for a
// moment longer than until the next poll: when the game stops polling, the rumble stops on its own.
#ifdef _WIN32
#include <windows.h>
#include "re/hook.h"
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;
typedef uint64_t u64;
typedef float f32;
#else
#include "linux/linux.h"
#endif

#include <SDL3/SDL.h>

#include "sdl/input.h"

#define g_FFDisabled RE_GLOBAL(0x007ACFA8, u8)   // gsys/cifr.c: force feedback off (the options, or no stick)

enum { EFFECTS = 19, RESEND_MS = 100, HOLD_MS = 250 };

// Per effect: the low (big, slow) and high (small, fast) motor, 0..1, and how long in ms; 0: until stopped.
typedef struct Profile { f32 low, high; u32 ms; } Profile;
static const Profile s_profiles[EFFECTS] = {
    {0.30f, 0.00f, 0},      //  0 GForce: the engine, FF_SetEffectLevel's level scales it
    {0.45f, 0.15f, 250},    //  1 Acceleration2 (slowing)
    {0.45f, 0.15f, 250},    //  2 Acceleration2 (boost)
    {0.25f, 0.25f, 200},    //  3 StartSpecial: S-foils, wings
    {0.25f, 0.25f, 200},    //  4 EndSpecial
    {0.30f, 0.20f, 250},    //  5 Special_Y
    {0.25f, 0.25f, 200},    //  6 StartSpecial_V
    {0.25f, 0.25f, 200},    //  7 EndSpecial_V
    {0.00f, 0.30f, 70},     //  8 PrimaryWeapon
    {0.55f, 0.35f, 220},    //  9 SecondaryWeapon
    {0.35f, 0.20f, 300},    // 10 ActivateTow
    {0.30f, 0.15f, 200},    // 11 ReleaseTow
    {0.60f, 0.50f, 180},    // 12 EnemyFire2: hit
    {0.80f, 0.40f, 300},    // 13 GndCollision
    {0.90f, 0.60f, 300},    // 14 ObjCollision
    {0.45f, 0.20f, 0},      // 15 DevSuck: knocked back, stopped when it ends
    {1.00f, 0.70f, 600},    // 16 Shockwave
    {0.70f, 0.50f, 0},      // 17 Crashing: until FF_StopAll
    {1.00f, 1.00f, 1000},   // 18 Exploding
};

static struct { u8 on; f32 scale; u64 end; } s_playing[EFFECTS];   // end 0: until stopped
static u16 s_sentLow, s_sentHigh;
static u64 s_sentAt;

u8 sdl_FFPlay(u32 id, s32 gain, s32 durationMs)
{
    if (id >= EFFECTS)
        return 0;
    const u32 ms = durationMs >= 0 ? (u32)durationMs : s_profiles[id].ms;
    s_playing[id].on = 1;
    s_playing[id].scale = gain >= 0 ? (gain > 100 ? 1.0f : (f32)gain / 100.0f) : 1.0f;
    s_playing[id].end = ms ? SDL_GetTicks() + ms : 0;
    s_sentAt = 0;   // now
    sdl_FFUpdate();
    return 1;
}

void sdl_FFStop(u32 id)
{
    if (id < EFFECTS && s_playing[id].on) {
        s_playing[id].on = 0;
        s_sentAt = 0;
        sdl_FFUpdate();
    }
}

void sdl_FFStopAll(void)
{
    for (int i = 0; i < EFFECTS; i++)
        s_playing[i].on = 0;
    s_sentAt = 0;
    sdl_FFUpdate();
}

// DirectInput's magnitude, 0..10000: the engine's 500..9500.
void sdl_FFLevel(u32 id, s32 level)
{
    if (id < EFFECTS)
        s_playing[id].scale = level <= 0 ? 0.0f : level >= 10000 ? 1.0f : (f32)level / 10000.0f;
}

void sdl_FFUpdate(void)
{
    const u64 now = SDL_GetTicks();
    f32 low = 0.0f, high = 0.0f;
    if (!g_FFDisabled)
        for (int i = 0; i < EFFECTS; i++) {
            if (!s_playing[i].on)
                continue;
            if (s_playing[i].end && now >= s_playing[i].end) {
                s_playing[i].on = 0;
                continue;
            }
            const f32 l = s_profiles[i].low * s_playing[i].scale, h = s_profiles[i].high * s_playing[i].scale;
            low = l > low ? l : low;
            high = h > high ? h : high;
        }
    const u16 lo = (u16)(low * 65535.0f), hi = (u16)(high * 65535.0f);
    if (lo == s_sentLow && hi == s_sentHigh && ((!lo && !hi) || now < s_sentAt + RESEND_MS))
        return;
    s_sentLow = lo;
    s_sentHigh = hi;
    s_sentAt = now;
    sdl_RumbleAll(lo, hi, HOLD_MS);
}
