// lib/musyx/sal: the per-voice mixing kernels of the live mixer ("engine 1"), the MMX bus
// initialisation and the final bus -> s16 output conversion (0059ae19-0059ae89, 0059b9c9-0059cdd5).
//
// The original kernels are assembler: MMX instructions (salMixVoiceMMX and the loop of salBusInitMMX) and hand-arranged
// x87 code (Q0..Q3), each unrolled to four output samples with the loop wrap out of line. This is the same arithmetic in C.
//
// What a kernel does (salMix builds the parameter block `p`):
//
//     for each group of 4 output samples (p->numSamples / 4 groups, numSamples is a multiple of 4):
//         for each of the 4 samples:
//             x = interpolate(p->sample, pos)          // 4-tap, 64 phases (MMX, Q0, Q1) or s[pos + 1] (Q2, Q3)
//             pos += step (16.16 in posInt:posFrac, step = stepInt:stepFrac)
//             if (pos >= p->wrapAt) pos -= p->wrapAt - p->wrapTo          // loop / end-of-sample fixup
//             bus_k[i] += x * gain_k                                      // k = R, L, surround, aux
//         gain_k += step_k                                                // ramp, once per group
//     p->posInt / p->posFrac = pos; p->lastOut = x * gain of the last sample, per bus
//
// Kernel   Interpolation   Buses                  Arithmetic
// MMX      4-tap, Q15      R, L, surround, aux    s16 buses, saturating
// Q0       4-tap float     R, L, surround, aux    f32 buses
// Q1       4-tap float     R, L                   f32 buses
// Q2       nearest         R, L, surround, aux    f32 buses
// Q3       nearest         R, L                   f32 buses
//
// Rounding: the x87 kernels keep the sample and the gains on the FPU stack for the whole call; only the buses and
// lastOut are f32. The locals are double for that reason (the game runs with 53 bit precision), and the order of the
// additions is the original's.
//
// Original quirks kept:
//  - The 4-tap kernels read s[pos .. pos + 3] without wrapping at wrapAt (streams carry 4 guard
//    samples), the nearest kernels read s[pos + 1].
//  - MMX kernel: the gain registers of a bus are the qwords at +0 and +4 of its 4 x s32 gain
//    group (the second one overlaps the first), so the four samples of a group use the gains
//    of lanes 0, 1, 1, 2 and lane 3 is never read; the step is added to the three loaded lanes.
//  - salOutFloat takes the sign of a saturated LEFT sample from the RIGHT bus.
//  - Q1 and Q3 do not write lastOut[2], lastOut[3] (salMix zeroes them).
//  - The loops test at the end: fewer than 4 samples run 2^32 groups (no caller does that).
#include "re/hook.h"
#include "musyx/sal_mix.h"

#include <math.h>
#include <stdint.h>

RE_VAR(0x007C1624, void *, g_salBusRight);
RE_VAR_DEF(0x007C1624, 0x4, void *, g_salBusRight);
RE_VAR(0x007C1628, void *, g_salBusLeft);
RE_VAR_DEF(0x007C1628, 0x4, void *, g_salBusLeft);
RE_VAR(0x007C162C, void*[2], g_salBusSurround);  // [2], double buffered
RE_VAR(0x007C1634, void*[64], g_salBusAux);  // [64] ring
#define g_salSurroundToggle RE_GLOBAL(0x007C1738, uint8_t)
#define g_salAuxRingIdx   RE_GLOBAL(0x007C1739, uint8_t)
#define g_salDeclick      RE_ARRAY(0x007C1750, int32_t)    // [4]; s32 in MMX mode
#define g_salClipBits     RE_GLOBAL(0x00641978, int32_t)   // 32767.0f, compared as an integer bit pattern
#define g_salInterpTabQ15 RE_ARRAY(0x00641574, int16_t)    // [64][4]: the 4 taps of each phase, Q15
#define g_salInterpTabF   RE_ARRAY(0x007BF220, float)      // [64][4]: the same * 2^-15

enum { BUS_R, BUS_L, BUS_S, BUS_A };

static inline int16_t Sat16(int32_t v) { return v > 0x7fff ? 0x7fff : v < -0x8000 ? -0x8000 : (int16_t)v; }

typedef struct SamplePos SamplePos;
struct SamplePos { uint32_t i, frac; };     // sample index, 32-bit fraction

// Advances the position by one output sample; past wrapAt it goes on at wrapTo.
static inline void StepPos(SamplePos* pos, const SalMixParams* p)
{
    uint32_t frac = pos->frac + p->stepFrac;
    uint32_t carry = frac < pos->frac;
    uint32_t i = pos->i + p->stepInt + carry;
    uint32_t past = i - p->wrapAt;
    pos->i = (int32_t)past >= 0 ? past + p->wrapTo : i;
    pos->frac = frac;
}

// ---------------------------------------------------------------- MMX kernel

// One 4-tap sample. The two pairs of taps are scaled and saturated apart, then added.
static inline int32_t Tap4Q15(SamplePos* pos, const SalMixParams* p)
{
    const int16_t* s = p->sample + pos->i;
    const int16_t* t = g_salInterpTabQ15 + (pos->frac >> 26) * 4;
    int32_t a = (int32_t)((uint32_t)(s[0] * t[0]) + (uint32_t)(s[1] * t[1]));
    int32_t b = (int32_t)((uint32_t)(s[2] * t[2]) + (uint32_t)(s[3] * t[3]));
    StepPos(pos, p);
    return Sat16(a >> 15) + Sat16(b >> 15);
}

// Scales 4 samples by the gains of one bus, ramps the gains, keeps the result in lastOut and adds it to the bus.
static inline void MixBusQ15(SalMixParams* p, int bus, void** busPtr, const int16_t x[4])
{
    int32_t* gain = p->i.gain[bus];
    const int32_t* step = p->i.step[bus];
    int32_t g[4] = {gain[0] >> 16, gain[1] >> 16, gain[1] >> 16, gain[2] >> 16};
    for (int k = 0; k < 3; ++k) gain[k] = (int32_t)((uint32_t)gain[k] + (uint32_t)step[k]);

    int16_t* out = (int16_t*)*busPtr;
    for (int k = 0; k < 4; ++k) {
        int16_t v = Sat16((x[k] * g[k]) >> 15);
        p->lastOutI[bus][k] = v;
        out[k] = Sat16(out[k] + v);
    }
    *busPtr = out + 4;
}

// 0059b9c9: the quality-0 kernel on a CPU with MMX. Four s16 buses.
void __cdecl salMixVoiceMMX(SalMixParams* p)
{
    SamplePos pos = {p->posInt, p->posFrac};
    uint32_t groups = p->numSamples >> 2;
    do {
        int16_t x[4];
        for (int k = 0; k < 4; ++k) x[k] = Sat16(Tap4Q15(&pos, p));
        MixBusQ15(p, BUS_R, &p->busRight, x);
        MixBusQ15(p, BUS_L, &p->busLeft, x);
        MixBusQ15(p, BUS_S, &p->busSurround, x);
        MixBusQ15(p, BUS_A, &p->busAux, x);
    } while (--groups);
    p->posFrac = pos.frac;
    p->posInt = pos.i;
}
RE_HOOK(0x0059B9C9, salMixVoiceMMX);

// ---------------------------------------------------------------- float kernels

static inline double Tap4F(SamplePos* pos, const SalMixParams* p)
{
    const int16_t* s = p->sample + pos->i;
    const float* t = g_salInterpTabF + (pos->frac >> 26) * 4;
    double x = ((double)s[3] * t[3] + (double)s[2] * t[2] + (double)s[0] * t[0]) + (double)s[1] * t[1];
    StepPos(pos, p);
    return x;
}

static inline double NearestF(SamplePos* pos, const SalMixParams* p)
{
    double x = p->sample[pos->i + 1];
    StepPos(pos, p);
    return x;
}

static inline void MixBusF(void** busPtr, double out)
{
    float* bus = (float*)*busPtr;
    *bus = (float)(out + *bus);
    *busPtr = bus + 1;
}

// The common body of Q0..Q3 (four separate, unrolled functions in the original).
static inline __attribute__((always_inline)) void MixVoiceF(SalMixParams* p, int tap4, int numBuses)
{
    double gain[4] = {0};
    for (int b = 0; b < numBuses; ++b) gain[b] = p->f.gain[b];

    SamplePos pos = {p->posInt, p->posFrac};
    uint32_t groups = p->numSamples >> 2;
    do {
        for (int k = 0; k < 4; ++k) {
            double x = tap4 ? Tap4F(&pos, p) : NearestF(&pos, p);
            for (int b = 0; b < numBuses; ++b) {
                double out = x * gain[b];
                if (k == 3) p->lastOutF[b] = (float)out;
                MixBusF(b == BUS_R ? &p->busRight : b == BUS_L ? &p->busLeft : b == BUS_S ? &p->busSurround : &p->busAux, out);
            }
        }
        for (int b = 0; b < numBuses; ++b) gain[b] += p->f.step[b];
    } while (--groups);
    p->posFrac = pos.frac;
    p->posInt = pos.i;
}

// 0059c530: 4-tap interpolation, four buses.
void __cdecl salMixVoiceQ0(SalMixParams* p) { MixVoiceF(p, 1, 4); }
RE_HOOK(0x0059C530, salMixVoiceQ0);

// 0059cdd5: 4-tap interpolation, R and L only.
void __cdecl salMixVoiceQ1(SalMixParams* p) { MixVoiceF(p, 1, 2); }
RE_HOOK(0x0059CDD5, salMixVoiceQ1);

// 0059c8fd: no interpolation (s[pos + 1]), four buses.
void __cdecl salMixVoiceQ2(SalMixParams* p) { MixVoiceF(p, 0, 4); }
RE_HOOK(0x0059C8FD, salMixVoiceQ2);

// 0059cbe6: no interpolation, R and L only.
void __cdecl salMixVoiceQ3(SalMixParams* p) { MixVoiceF(p, 0, 2); }
RE_HOOK(0x0059CBE6, salMixVoiceQ3);

// ---------------------------------------------------------------- buses

// 0059bca4: start of a tick in MMX mode. The four declick accumulators (s32) are clamped to s16 and start the buses; the
// surround bus of the previous tick is folded in, + on the left and - on the right.
void __cdecl salBusInitMMX(uint32_t n)
{
    int16_t* aux = (int16_t*)g_salBusAux[g_salAuxRingIdx];
    int16_t* surround = (int16_t*)g_salBusSurround[g_salSurroundToggle];
    const int16_t* surroundPrev = (const int16_t*)g_salBusSurround[g_salSurroundToggle ^ 1];
    int16_t* right = (int16_t*)g_salBusRight;
    int16_t* left = (int16_t*)g_salBusLeft;

    int16_t dc[4];
    for (int b = 0; b < 4; ++b) dc[b] = Sat16(g_salDeclick[b]);

    uint32_t groups = n >> 2;
    do {
        for (int k = 0; k < 4; ++k) {
            int16_t s = *surroundPrev++;
            *right++ = Sat16(dc[BUS_R] - s);
            *left++ = Sat16(dc[BUS_L] + s);
            *surround++ = dc[BUS_S];
            *aux++ = dc[BUS_A];
        }
    } while (--groups);
}
RE_HOOK(0x0059BCA4, salBusInitMMX);

// 0059ae19  salOutMMX: the buses already hold s16 samples; interleave left and right.
void __fastcall salOutMMX(int16_t* out, uint32_t n)
{
    const int16_t* l = (const int16_t*)g_salBusLeft;
    const int16_t* r = (const int16_t*)g_salBusRight;
    for (; n != 0; --n) {
        *out++ = *l++;
        *out++ = *r++;
    }
}
RE_HOOK(0x0059AE19, salOutMMX);

// 0059ae89  salOutFloat: float buses -> interleaved s16 (left first). A sample whose magnitude
// bits compare above 32767.0f as integers (also inf and NaN) is clamped to 32767 / -32768.
// Original bug: when the LEFT sample is clamped, the sign is taken from the RIGHT sample.
// n == 0 runs 2^32 frames (do-while, `dec ecx; jne`).
void __cdecl salOutFloat(int16_t* out, uint32_t n)
{
    const float* l = (const float*)g_salBusLeft;
    const float* r = (const float*)g_salBusRight;
    do {
        int32_t lbits = *(const int32_t*)l, rbits = *(const int32_t*)r;
        if ((lbits & 0x7fffffff) > g_salClipBits) *out++ = rbits < 0 ? (int16_t)0x8000 : (int16_t)0x7fff;
        else *out++ = (int16_t)lrintf(*l);
        if ((rbits & 0x7fffffff) > g_salClipBits) *out++ = rbits < 0 ? (int16_t)0x8000 : (int16_t)0x7fff;
        else *out++ = (int16_t)lrintf(*r);
        l++; r++;
    } while (--n);
}
RE_HOOK(0x0059AE89, salOutFloat);
