// lib/musyx/sal: "engine 0", the older software mixer (00598cd9-00599d44). Nothing reaches it in this build: hwdInit
// always selects engine 1 (sal.c), and the cases for engine 0 in hw.c are the only callers.
//
// The original is assembler (x87, arguments in registers between the functions of this file). This is the same arithmetic
// in C. The functions that take register arguments there (EnvStart, EnvUpdate, MixVoice*, Out*, Reverb, Declick) are only
// called from this file, so they are static and have no RE_HOOK: a C function cannot take their place at those addresses.
//
// Model: up to 64 voices of s16 samples, 4.12 pitch, float ADSR envelope; two float stereo buses (aux, through the
// reverb, and dry); output 16-bit stereo or 8-bit mono / stereo.
//
// Rounding: values the original keeps on the FPU stack are double here (the game runs with 53 bit precision); what it
// stores as f32 in between is cast to float, and the additions are in its order.
//
// Original quirks kept (details at the code): salFpu_CalcVolPan interpolates the volume with a denormal weight; the 8-bit
// stereo converters forget the + 0x80 bias of the mono ones; salFpu_MixVoiceAdd restarts a loop in the last frame of a
// block without the key / tail test; a voice that ends in MixVoiceStore's two faster paths clears one frame too many; the
// reverb state is never initialised.
#include "re/hook.h"
#include "musyx/sal_fpu.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { ENV_ATTACK, ENV_DECAY, ENV_SUSTAIN, ENV_RELEASE };
enum { VOICE_INTERPOLATE = 1, VOICE_DRY_ONLY = 2 };

typedef struct SalFpuVoice SalFpuVoice;
struct SalFpuVoice {                // SAL_FPU_VOICE, 64 of them
    const int16_t* start;           // +0x00 sample data
    uint32_t length;                // +0x04 in samples
    const int16_t* loopStart;       // +0x08
    uint32_t loopLength;            // +0x0c in samples, 0 = no loop
    int32_t  tail;                  // +0x10 samples to play past the loop end after the key-off; 0 = go on looping, -1 = in the tail
    uint16_t pitch;                 // +0x14 4.12 samples per output frame
    uint8_t  active;                // +0x16
    uint8_t  flags;                 // +0x17 VOICE_*
    const int16_t* cur;             // +0x18 current position
    int32_t  remain;                // +0x1c samples left to the loop end / sample end
    uint32_t frac;                  // +0x20 position fraction, the 12 bits on top (the carry is the next sample)
    float    fracF;                 // +0x24 the same fraction, 0..1
    float    gainL;                 // +0x28
    float    gainR;                 // +0x2c
    float    env;                   // +0x30 envelope level at the start of the block
    float    envDelta;              // +0x34 level change per output frame
    float    envTarget;             // +0x38 level at the end of the block
    int16_t  attackMs;              // +0x3c
    int16_t  decayMs;               // +0x3e
    float    sustain;               // +0x40
    int16_t  releaseMs;             // +0x44
    uint8_t  envState;              // +0x46 ENV_*
    uint8_t  keyOn;                 // +0x47
    float    envTimeMs;             // +0x48 time left in the phase
    float    lastL;                 // +0x4c last output, for the declick
    float    lastR;                 // +0x50
};
_Static_assert(sizeof(void*) != 4 || sizeof(SalFpuVoice) == 0x54, "SalFpuVoice");

typedef struct SalFpuTapGain SalFpuTapGain;
struct SalFpuTapGain { float l, r; };
typedef struct SalFpuTapDelay SalFpuTapDelay;
struct SalFpuTapDelay { uint32_t frames, pad; };

#define g_salFpuVolTab       RE_ARRAY(0x00641118, float)            // [128] volume curve (+ one more entry)
#define g_salFpuSurroundGain RE_GLOBAL(0x00641318, float)           // 0.7079
#define g_salFpuPanTab       RE_ARRAY(0x0064131C, float)            // [3] {0, 0.7079, 1.0}
#define g_salFpuPanScale     RE_GLOBAL(0x00641328, float)           // 2^-22
#define g_salFpuPitchScale   RE_GLOBAL(0x00641340, float)           // 1/4096
#define g_salFpuMagicRound   RE_GLOBAL(0x00641354, float)           // 1.5 * 2^23
#define g_salFpuDeclickDecay RE_GLOBAL(0x00641358, float)           // 0.98
#define g_salFpuRvTaps       RE_GLOBAL(0x006E19C0, uint32_t)        // reverb: number of taps
RE_VAR(0x006E19C4, float *, g_salFpuReverbBuf);  // delay ring (L, R pairs)
#define g_salFpuRvPos        RE_GLOBAL(0x006E19C8, uint32_t)
#define g_salFpuRvMask       RE_GLOBAL(0x006E19CC, uint32_t)
#define g_salFpuRvInL        RE_GLOBAL(0x006E19D0, float)           // taps back into the ring
#define g_salFpuRvInR        RE_GLOBAL(0x006E19D4, float)
#define g_salFpuRvDryL       RE_GLOBAL(0x006E19D8, float)           // bus to output
#define g_salFpuRvDryR       RE_GLOBAL(0x006E19DC, float)
#define g_salFpuRvWetL       RE_GLOBAL(0x006E19E0, float)           // taps to output
#define g_salFpuRvWetR       RE_GLOBAL(0x006E19E4, float)
#define g_salFpuRvTapGain    RE_ARRAY(0x006E19E8, SalFpuTapGain)    // [16]
#define g_salFpuRvTapDelay   RE_ARRAY(0x006E1A68, SalFpuTapDelay)   // [16] distance from the tap before
#define g_salFpuDeclickL     RE_GLOBAL(0x006E1B68, float)
#define g_salFpuDeclickR     RE_GLOBAL(0x006E1B6C, float)
#define g_salFpuNumVoices    RE_GLOBAL(0x006E1B70, uint32_t)
#define g_hwOutputRate       RE_GLOBAL(0x006E1B74, int32_t)         // shared with engine 1
#define g_salFpuFormat       RE_GLOBAL(0x006E1B78, uint32_t)        // 8 / 9 = 8-bit mono / stereo, else 16-bit; bit 1 swaps L and R
#define g_salFpuTickMs       RE_GLOBAL(0x006E1B7C, float)           // ms per Mix call
RE_VAR(0x006E1B80, float *, g_salFpuAuxBus);
RE_VAR_DEF(0x006E1B80, 0x4, float *, g_salFpuAuxBus);
RE_VAR(0x006E1B84, float *, g_salFpuDryBus);
RE_VAR_DEF(0x006E1B84, 0x4, float *, g_salFpuDryBus);
#define g_salFpuPrevL        RE_GLOBAL(0x006E1B88, float)           // the bus's last frame before MixVoiceAdd
#define g_salFpuPrevR        RE_GLOBAL(0x006E1B8C, float)
#define g_salFpuFlags        RE_GLOBAL(0x006E1B90, uint8_t)         // bit 0: interpolation allowed
#define g_salFpuReverbOn     RE_GLOBAL(0x006E1B91, uint8_t)         // bit 0: aux bus and reverb in use (never set)

static inline int32_t Clamp16(int32_t v) { return v > 0x7fff ? 0x7fff : v < -0x8000 ? -0x8000 : v; }

// float to s32 as the FPU does it (fistp): out of range gives the smallest s32, also for large positive values.
static inline int32_t RoundToInt(double x)
{
    return x >= -2147483648.5 && x < 2147483647.5 ? (int32_t)llrint(x) : INT32_MIN;
}

// ---------------------------------------------------------------- gains

// The 3 point pan law {0, 0.7079, 1}, linear in between.
static inline double PanLaw(uint32_t pan)
{
    const float* t = &g_salFpuPanTab[pan >> 22];
    return ((double)t[1] - t[0]) * ((double)(pan & 0x3fffff) * g_salFpuPanScale) + t[0];
}

// 00598cd9: volume and pan (16.16, 0..0x7f0000) to two float gains. pan 0x800000 is the surround setting: both sides
// equal, in antiphase.
void __cdecl salFpu_CalcVolPan(float* gainL, float* gainR, uint32_t vol, uint32_t pan)
{
    if (vol >= 0x7f0000) vol = 0x7f0000;

    // Original bug: the weight between the two table entries is an integer, but it is loaded as a float. That makes it a
    // denormal, next to 0, so in effect the volume is not interpolated.
    uint32_t weightBits = vol & 0xffff;
    float weight;
    memcpy(&weight, &weightBits, sizeof weight);
    const float* t = &g_salFpuVolTab[vol >> 16];
    double v = (double)weight / 0x10000 * ((double)t[1] - t[0]) + t[0];

    if (pan == 0x800000) {
        v *= g_salFpuSurroundGain;
        *gainL = (float)v;
        *gainR = (float)(0.0 - v);
    } else {
        *gainL = (float)(PanLaw(pan) * v);
        *gainR = (float)(v * PanLaw(0x7f0000 - pan));
    }
}
RE_HOOK(0x00598CD9, salFpu_CalcVolPan);

// ---------------------------------------------------------------- envelope

static inline int32_t PhaseMs(int16_t ms) { return ms != 0 ? ms : 1; }

// 00598f60 (voice in eax): starts the envelope at level 0.
static void salFpu_EnvStart(SalFpuVoice* v)
{
    v->keyOn = 1;
    v->envState = ENV_ATTACK;
    v->env = 0;
    v->envTarget = 0;
    int32_t ms = PhaseMs(v->attackMs);
    v->envTimeMs = (float)ms;
    v->envDelta = (float)(1000.0 / ((double)ms * g_hwOutputRate));
}
// RE_NOHOOK(0x00598F60, salFpu_EnvStart)

// Enters a phase of `ms` in which the level changes by `change`.
static inline void StartPhase(SalFpuVoice* v, double change, int16_t phaseMs)
{
    int32_t ms = PhaseMs(phaseMs);
    v->envTimeMs = (float)ms;
    v->envDelta = (float)(change / ((double)ms * g_hwOutputRate / 1000.0));
}

// The ramp of this block would pass `level`: stop it there.
static inline void EndRampAt(SalFpuVoice* v, float level, int32_t numSamples)
{
    v->envTarget = level;
    v->envDelta = (float)(((double)level - v->env) / numSamples);
}

// 00598fa4 (voice in eax, numSamples in ebx): the envelope of one block. Each phase lasts its time in ms, counted down by
// the block length; the level moves by envDelta per frame, to envTarget at the end of the block. The voice goes off at the
// end of the release.
static void salFpu_EnvUpdate(SalFpuVoice* v, int32_t numSamples)
{
    if (v->keyOn == 0 && v->envState != ENV_RELEASE) {
        v->envState = ENV_RELEASE;
        StartPhase(v, 0.0 - v->envTarget, v->releaseMs);
    } else if (v->envState != ENV_SUSTAIN) {
        double left = (double)v->envTimeMs - g_salFpuTickMs;
        v->envTimeMs = (float)left;
        if (!(left > 0)) {
            if (v->envState == ENV_ATTACK) {
                v->envState = ENV_DECAY;
                v->envTarget = 1.0f;
                StartPhase(v, (double)v->sustain - 1.0, v->decayMs);
            } else if (v->envState == ENV_DECAY) {
                v->envState = ENV_SUSTAIN;
                v->env = v->sustain;
                v->envTarget = v->sustain;
                v->envDelta = 0;
            } else {
                v->active = 0;
            }
        }
    }

    v->env = v->envTarget;
    if (v->envState != ENV_ATTACK && v->envState != ENV_DECAY && v->envState != ENV_RELEASE) return;
    double target = (double)v->envDelta * numSamples + v->env;
    v->envTarget = (float)target;
    if (v->envState == ENV_ATTACK) {
        if (!(1.0 >= target)) EndRampAt(v, 1.0f, numSamples);
    } else if (v->envState == ENV_DECAY) {
        if (signbit(v->envDelta) ? v->sustain > target : !(v->sustain >= target)) EndRampAt(v, v->sustain, numSamples);
    } else {
        if (0.0 > target) EndRampAt(v, 0.0f, numSamples);
    }
}
// RE_NOHOOK(0x00598FA4, salFpu_EnvUpdate)

// ---------------------------------------------------------------- voice control

// 0059910c: state = sustain, keyOn = 0: the release starts at the next envelope update.
void __cdecl salFpu_VoiceBreak(void* voice)
{
    SalFpuVoice* v = voice;
    v->envState = ENV_SUSTAIN;
    v->keyOn = 0;
}
RE_HOOK(0x0059910C, salFpu_VoiceBreak);

// 0059911b: the voice goes to the dry bus only. No callers.
void __cdecl salFpu_VoiceSetNoAux(void* voice)
{
    ((SalFpuVoice*)voice)->flags |= VOICE_DRY_ONLY;
}
RE_HOOK(0x0059911B, salFpu_VoiceSetNoAux);

// 00599126: stores the configuration, marks the voices inactive (always 64, not numVoices) and clears the declick.
void __cdecl salFpu_Init(void* voices, uint32_t numVoices, uint32_t rate, uint32_t format, uint8_t flags, void* auxBus, void* dryBus)
{
    g_hwOutputRate = (int32_t)rate;
    g_salFpuFormat = format;
    g_salFpuFlags = flags;
    g_salFpuAuxBus = auxBus;
    g_salFpuDryBus = dryBus;
    g_salFpuNumVoices = numVoices;
    SalFpuVoice* v = voices;
    for (int i = 0; i < 64; ++i) v[i].active = 0;
    g_salFpuDeclickL = 0;
    g_salFpuDeclickR = 0;
}
RE_HOOK(0x00599126, salFpu_Init);

// 00599189: engine-0 shutdown, nothing to do. The original is a single `ret` directly followed by other code, so it
// cannot take a hook (5 bytes); hwdExit calls this one.
void __cdecl salFpu_Exit(void)
{
}
// RE_NOHOOK(0x00599189, salFpu_Exit)

// 0059918a: starts a voice from the beginning of its sample. `flags` bit 0 asks for interpolation.
void __cdecl salFpu_VoiceStart(void* voice, uint8_t flags)
{
    SalFpuVoice* v = voice;
    v->flags = flags & g_salFpuFlags & VOICE_INTERPOLATE;
    if (!(g_salFpuReverbOn & 1)) v->flags |= VOICE_DRY_ONLY;
    v->cur = v->start;
    if (v->loopLength != 0) {
        // run to the loop end; what follows it is the tail, unless that is shorter than 10 samples
        uint32_t loopOffset = (uint32_t)((uintptr_t)v->loopStart - (uintptr_t)v->start) >> 1;
        uint32_t loopEnd = v->loopLength + loopOffset;
        uint32_t tail = v->length - loopEnd;
        v->remain = (int32_t)loopEnd;
        v->tail = tail >= 10 ? (int32_t)tail : 0;
    } else {
        v->tail = 0;
        v->remain = (int32_t)v->length;
    }
    v->frac = 0;
    v->fracF = 0;
    v->lastL = 0;
    v->lastR = 0;
    v->active = 1;
    salFpu_EnvStart(v);
}
RE_HOOK(0x0059918A, salFpu_VoiceStart);

// 0059920f: switches a voice off; what it was putting out fades away in the declick.
void __cdecl salFpu_VoiceStop(void* voice)
{
    SalFpuVoice* v = voice;
    v->active = 0;
    g_salFpuDeclickL = (float)((double)v->lastL + g_salFpuDeclickL);
    g_salFpuDeclickR = (float)((double)v->lastR + g_salFpuDeclickR);
}
RE_HOOK(0x0059920F, salFpu_VoiceStop);

// 0059923e
void __cdecl salFpu_VoiceKeyOff(void* voice)
{
    ((SalFpuVoice*)voice)->keyOn = 0;
}
RE_HOOK(0x0059923E, salFpu_VoiceKeyOff);

// ---------------------------------------------------------------- voice mixers

// MixVoiceStore and MixVoiceAdd are one and the same code in the original but for the points marked `add`; each has three
// paths: interpolating below pitch 1.0 (MixSlow), interpolating from 1.0 up, and not interpolating (both MixStep).

static inline void PutFrame(float* bus, double l, double r, bool add)
{
    if (add) {
        r += bus[1];
        l += bus[0];
    }
    bus[1] = (float)r;
    bus[0] = (float)l;
}

// The voice ended: MixVoiceStore has to fill the rest of the bus.
static inline void Silence(float* bus, uint32_t frames)
{
    for (; frames != 0; --frames, bus += 2) bus[0] = bus[1] = 0;
}

static inline void SavePosition(SalFpuVoice* v, const int16_t* cur, int32_t remain, uint32_t frac, double fracF, double env)
{
    v->cur = cur;
    v->remain = remain;
    v->frac = frac;
    v->fracF = (float)fracF;
    v->env = (float)env;
}

// Below pitch 1.0 every source sample gives one or more output frames: scale both ends of the segment between two source
// samples by envelope and gain, then step along it. Returns the end of what was written, or NULL when the voice ended and
// its last output is not to be saved (MixVoiceStore, after clearing the rest of the bus).
static inline __attribute__((always_inline)) float* MixSlow(SalFpuVoice* v, uint32_t frames, float* bus, bool add)
{
    const int16_t* cur = v->cur;
    int32_t remain = v->remain;
    uint32_t frac = v->frac, step = (uint32_t)v->pitch << 20;
    double ratio = (double)v->pitch * g_salFpuPitchScale;
    float stepF = (float)ratio;
    float envStep = (float)(v->envDelta / ratio);           // level change per source sample
    double env = v->env, fracF = v->fracF;
    double x = cur[0] * env;
    double left = x * v->gainL, right = x * v->gainR;

    for (;;) {
        x = cur[1] * env;
        env += envStep;
        double nextR = x * v->gainR, nextL = x * v->gainL;
        double slopeL = nextL - left, slopeR = nextR - right;
        bool carry;
        do {
            PutFrame(bus, slopeL * fracF + left, slopeR * fracF + right, add);
            bus += 2;
            fracF += stepF;
            frac += step;
            carry = frac < step;
        } while (--frames != 0 && !carry);

        if (frames == 0) {
            if (carry) {
                fracF -= 1.0;
                cur++;
                if (--remain == 0) {
                    if (v->loopLength == 0) {
                        v->active = 0;
                        return bus;
                    }
                    // Original bug: MixVoiceAdd always restarts the loop here. The same code as below follows there too, but
                    // nothing jumps to it.
                    if (!add && v->keyOn == 0 && v->tail != 0) {
                        if (v->tail < 0) {
                            v->active = 0;
                            return bus;
                        }
                        remain = v->tail;
                        v->tail = -1;
                    } else {
                        remain = (int32_t)v->loopLength;
                        cur = v->loopStart;
                    }
                }
            }
            SavePosition(v, cur, remain, frac, fracF, env);
            return bus;
        }

        // the next source sample
        fracF -= 1.0;
        right = (float)nextR;
        left = (float)nextL;
        cur++;
        if (--remain != 0) continue;
        if (v->keyOn == 0 && v->tail != 0 && v->tail != -1) {
            remain = v->tail;
            v->tail = -1;
            continue;
        }
        if ((v->keyOn != 0 || v->tail == 0) && v->loopLength != 0) {
            cur = v->loopStart;
            remain = (int32_t)v->loopLength;
            continue;
        }
        v->active = 0;
        if (add) return bus;
        Silence(bus, frames);
        return NULL;
    }
}

// From pitch 1.0 up, and without interpolation: one or more source samples per output frame. Returns as MixSlow.
static inline __attribute__((always_inline)) float* MixStep(SalFpuVoice* v, uint32_t frames, float* bus, bool add, bool interpolate)
{
    const int16_t* cur = v->cur;
    int32_t remain = v->remain;
    uint32_t frac = v->frac, step = (uint32_t)v->pitch << 20;
    int32_t stepInt = v->pitch >> 12;
    float stepF = (float)((double)(v->pitch & 0xfff) * g_salFpuPitchScale);
    double env = v->env, fracF = v->fracF;

    do {
        double x = cur[0];
        if (interpolate) x = (cur[1] - x) * fracF + x;
        x *= env;
        env += v->envDelta;
        PutFrame(bus, x * v->gainL, x * v->gainR, add);
        bus += 2;

        frac += step;
        int32_t advance = stepInt;
        fracF += stepF;
        if (frac < step) {
            fracF -= 1.0;
            advance++;
        }
        remain -= advance;
        if (remain > 0) {
            cur += advance;
        } else if (v->keyOn == 0 && v->tail != 0 && v->tail != -1) {
            // into the tail. Original bug: without a carry this still advances one sample more.
            remain += v->tail;
            v->tail = -1;
            cur += stepInt + 1;
        } else if ((v->keyOn != 0 || v->tail == 0) && v->loopLength != 0) {
            cur = v->loopStart - remain;                    // as far into the loop as the step went past its end
            remain += (int32_t)v->loopLength;
        } else {
            v->active = 0;
            // Original bug: the frame just written is not counted yet, so this clears one frame past the block.
            if (!add) Silence(bus, frames);
            // MixVoiceAdd keeps the old last output here only in the interpolating path
            return add && !interpolate ? bus : NULL;
        }
    } while (--frames != 0);
    SavePosition(v, cur, remain, frac, interpolate ? fracF : 0.0, env);
    return bus;
}

static inline __attribute__((always_inline)) float* MixVoice(SalFpuVoice* v, uint32_t frames, float* bus, bool add)
{
    if (!(v->flags & VOICE_INTERPOLATE)) return MixStep(v, frames, bus, add, false);
    if (v->pitch >= 0x1000) return MixStep(v, frames, bus, add, true);
    return MixSlow(v, frames, bus, add);
}

// 0059926d (voice in eax, frames in ebx, bus in edx): mixes the first voice of a bus, overwriting what is there.
static void salFpu_MixVoiceStore(SalFpuVoice* v, uint32_t frames, float* bus)
{
    const float* end = MixVoice(v, frames, bus, false);
    if (end == NULL) return;
    v->lastL = end[-2];
    v->lastR = end[-1];
}
// RE_NOHOOK(0x0059926D, salFpu_MixVoiceStore)

// 005995de (arguments as MixVoiceStore): mixes a further voice of a bus, adding to it. The voice's own last output is the
// bus after minus the bus before. Original bug: "before" is the last frame of the block even when the voice ended earlier.
static void salFpu_MixVoiceAdd(SalFpuVoice* v, uint32_t frames, float* bus)
{
    g_salFpuPrevL = bus[frames * 2 - 2];
    g_salFpuPrevR = bus[frames * 2 - 1];
    const float* end = MixVoice(v, frames, bus, true);
    if (end == NULL) return;
    v->lastL = (float)((double)end[-2] - g_salFpuPrevL);
    v->lastR = (float)((double)end[-1] - g_salFpuPrevR);
}
// RE_NOHOOK(0x005995DE, salFpu_MixVoiceAdd)

// ---------------------------------------------------------------- output formats

// In the original these take the bus in eax (the second one of the Sum variants in ecx), the output in edx and the number
// of frames in ebx. The Sum variants add the aux and the dry bus.

// Rounds by adding 1.5 * 2^23, which leaves the integer in the low mantissa bits.
static inline int16_t MagicRound16(double x)
{
    float magic = g_salFpuMagicRound, sum = (float)(x + magic);
    int32_t bits, magicBits;
    memcpy(&bits, &sum, sizeof bits);
    memcpy(&magicBits, &magic, sizeof magicBits);
    return (int16_t)Clamp16((int32_t)((uint32_t)bits - (uint32_t)magicBits));
}

// 00599987: 16-bit stereo. The right channel comes first unless format bit 1 is set.
static void salFpu_Out16Sum(const float* a, const float* b, int16_t* out, uint32_t frames)
{
    int left = g_salFpuFormat & 2 ? 0 : 1;
    do {
        out[left ^ 1] = MagicRound16((double)a[1] + b[1]);
        out[left] = MagicRound16((double)a[0] + b[0]);
        a += 2;
        b += 2;
        out += 2;
    } while (--frames);
}
// RE_NOHOOK(0x00599987, salFpu_Out16Sum)

// The original converts to 64 bits (fistp) and clamps the two halves one after the other, the lower one as a signed number:
// values beyond 32 bits come out right, those from 2^31 to 2^32 on either side do not.
static inline int16_t Round16(float x)
{
    int64_t v = fabsf(x) < 9223372036854775808.0f ? llrintf(x) : INT64_MIN;
    int32_t high = (int32_t)(v >> 32), low = (int32_t)v;
    if (high < -1 || (high == -1 && low < -0x8000)) low = -0x8000;
    else if (high > 0 || low > 0x7fff) low = 0x7fff;
    return (int16_t)low;
}

// 00599a2f: 16-bit stereo, channel order as salFpu_Out16Sum.
static void salFpu_Out16(const float* bus, int16_t* out, uint32_t frames)
{
    int left = g_salFpuFormat & 2 ? 0 : 1;
    do {
        out[left ^ 1] = Round16(bus[1]);
        out[left] = Round16(bus[0]);
        bus += 2;
        out += 2;
    } while (--frames);
}
// RE_NOHOOK(0x00599A2F, salFpu_Out16)

static inline uint8_t High8(double x) { return (uint8_t)(Clamp16(RoundToInt(x)) >> 8); }

// 00599ad5: 8-bit mono, L + R.
static void salFpu_Out8Mono(const float* bus, uint8_t* out, uint32_t frames)
{
    do {
        *out++ = High8((double)bus[0] + bus[1]) + 0x80;
        bus += 2;
    } while (--frames);
}
// RE_NOHOOK(0x00599AD5, salFpu_Out8Mono)

// 00599b1a
static void salFpu_Out8MonoSum(const float* a, const float* b, uint8_t* out, uint32_t frames)
{
    do {
        *out++ = High8((double)a[0] + a[1] + b[0] + b[1]) + 0x80;
        a += 2;
        b += 2;
    } while (--frames);
}
// RE_NOHOOK(0x00599B1A, salFpu_Out8MonoSum)

// 00599b6d: 8-bit stereo, the left channel first unless format bit 1 is set (the other way round than 16-bit). Original bug:
// without the + 0x80 of the mono variants, so the samples are signed in an unsigned format.
static void salFpu_Out8Stereo(const float* bus, uint8_t* out, uint32_t frames)
{
    int left = g_salFpuFormat & 2 ? 1 : 0;
    do {
        out[left] = High8(bus[0]);
        out[left ^ 1] = High8(bus[1]);
        bus += 2;
        out += 2;
    } while (--frames);
}
// RE_NOHOOK(0x00599B6D, salFpu_Out8Stereo)

// 00599bf1: the same missing bias.
static void salFpu_Out8StereoSum(const float* a, const float* b, uint8_t* out, uint32_t frames)
{
    int left = g_salFpuFormat & 2 ? 1 : 0;
    do {
        out[left ^ 1] = High8((double)a[1] + b[1]);
        out[left] = High8((double)a[0] + b[0]);
        a += 2;
        b += 2;
        out += 2;
    } while (--frames);
}
// RE_NOHOOK(0x00599BF1, salFpu_Out8StereoSum)

// ---------------------------------------------------------------- bus effects

// 00599c87 (bus in eax, frames in edx): multi-tap stereo delay with feedback, in place. Nothing ever sets up its state or
// the flag that turns it on.
static void salFpu_Reverb(float* bus, uint32_t frames)
{
    float* ring = g_salFpuReverbBuf;
    uint32_t mask = g_salFpuRvMask, pos = g_salFpuRvPos;
    do {
        double tapL = 0, tapR = 0;
        const SalFpuTapGain* gain = g_salFpuRvTapGain;
        const SalFpuTapDelay* delay = g_salFpuRvTapDelay;
        uint32_t at = pos, taps = g_salFpuRvTaps;
        do {
            at = (at + delay++->frames) & mask;
            tapL += (double)ring[at * 2] * gain->l;
            tapR += (double)ring[at * 2 + 1] * gain->r;
            gain++;
        } while (--taps);

        double inL = bus[0], inR = bus[1];
        ring[pos * 2] = (float)rint(tapL * g_salFpuRvInL + inL);
        ring[pos * 2 + 1] = (float)rint(tapR * g_salFpuRvInR + inR);
        bus[1] = (float)(tapR * g_salFpuRvWetR + inR * g_salFpuRvDryR);
        bus[0] = (float)(tapL * g_salFpuRvWetL + inL * g_salFpuRvDryL);
        bus += 2;
        pos = (pos - 1) & mask;
    } while (--frames);
    g_salFpuRvPos = pos;
}
// RE_NOHOOK(0x00599C87, salFpu_Reverb)

// 00599d44 (bus in eax, frames in edx): adds the declick level to every frame; it falls by 2% per call.
static void salFpu_Declick(float* bus, uint32_t frames)
{
    uint32_t bitsL, bitsR;                  // tested as integers: -0.0 counts as something to add
    memcpy(&bitsL, &g_salFpuDeclickL, sizeof bitsL);
    memcpy(&bitsR, &g_salFpuDeclickR, sizeof bitsR);
    if ((bitsL | bitsR) == 0) return;

    double left = (double)g_salFpuDeclickL * g_salFpuDeclickDecay;
    double right = (double)g_salFpuDeclickR * g_salFpuDeclickDecay;
    do {
        bus[0] = (float)(bus[0] + left);
        bus[1] = (float)(bus[1] + right);
        bus += 2;
    } while (--frames);
    g_salFpuDeclickR = (float)rint(right);
    g_salFpuDeclickL = (float)rint(left);
}
// RE_NOHOOK(0x00599D44, salFpu_Declick)

// ---------------------------------------------------------------- per block

// 00598dc0: renders one block of numSamples frames into `out`.
void __cdecl salFpu_Mix(void* voices, uint32_t numSamples, void* out)
{
    g_salFpuTickMs = (float)((double)(int32_t)(numSamples * 1000) / g_hwOutputRate);

    bool auxUsed = false, dryUsed = false;      // the first voice of a bus stores, the others add
    SalFpuVoice* v = voices;
    uint32_t left = g_salFpuNumVoices;
    do {
        if (v->active == 1) {
            salFpu_EnvUpdate(v, (int32_t)numSamples);
            bool dry = v->flags & VOICE_DRY_ONLY;
            float* bus = dry ? g_salFpuDryBus : g_salFpuAuxBus;
            bool* used = dry ? &dryUsed : &auxUsed;
            if (*used) salFpu_MixVoiceAdd(v, numSamples, bus);
            else salFpu_MixVoiceStore(v, numSamples, bus);
            *used = true;
        }
        v++;
    } while (--left);

    bool reverb = g_salFpuReverbOn & 1;
    if (reverb && !auxUsed) memset(g_salFpuAuxBus, 0, numSamples * 2 * sizeof(float));
    if (!dryUsed) memset(g_salFpuDryBus, 0, numSamples * 2 * sizeof(float));
    if (reverb) salFpu_Declick(g_salFpuAuxBus, numSamples);
    salFpu_Declick(g_salFpuDryBus, numSamples);
    if (reverb) salFpu_Reverb(g_salFpuAuxBus, numSamples);

    const float* aux = g_salFpuAuxBus;
    const float* dry = g_salFpuDryBus;
    switch (g_salFpuFormat & 0xfd) {
    case 8:
        if (reverb) salFpu_Out8MonoSum(aux, dry, out, numSamples);
        else salFpu_Out8Mono(dry, out, numSamples);
        break;
    case 9:
        if (reverb) salFpu_Out8StereoSum(aux, dry, out, numSamples);
        else salFpu_Out8Stereo(dry, out, numSamples);
        break;
    default:
        if (reverb) salFpu_Out16Sum(aux, dry, out, numSamples);
        else salFpu_Out16(dry, out, numSamples);
        break;
    }
}
RE_HOOK(0x00598DC0, salFpu_Mix);
