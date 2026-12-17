// the mix kernels of the live mixer and the bus helpers (src/musyx/sal_mix.c).
#pragma once
#include <stdint.h>

// The parameter block of the kernels, built on salMix's stack (src/musyx/sal.c).
typedef struct SalMixParams SalMixParams;
struct SalMixParams {
    union {
        struct { float gain[4]; float step[4]; } f;             // float: gain R, L, surround, aux; step per 4 samples
        struct { int32_t gain[4][4]; int32_t step[4][4]; } i;   // MMX: [bus][lane], staggered per-sample gains, 1.31
    };
    int16_t* sample;
    void*    busRight;          // the bus pointers advance as samples are written
    void*    busLeft;
    void*    busSurround;
    void*    busAux;
    uint32_t wrapAt;            // loopStart+loopLength, or end+8 when not looping
    uint32_t wrapTo;            // loopStart, or end
    uint32_t stepInt;           // pitch >> 16
    uint32_t stepFrac;          // pitch << 16
    uint32_t posInt;
    uint32_t posFrac;
    uint32_t numSamples;        // multiple of 4
    union {                     // what the voice put out last, per bus R, L, surround, aux
        uint32_t lastOut[8];
        float    lastOutF[4];
        int16_t  lastOutI[4][4];    // MMX: the last 4 samples
    };
};
_Static_assert(sizeof(void*) != 4 || sizeof(SalMixParams) == 0xD0, "SalMixParams");

void __cdecl salMixVoiceMMX(SalMixParams* p);
void __cdecl salMixVoiceQ0(SalMixParams* p);
void __cdecl salMixVoiceQ1(SalMixParams* p);
void __cdecl salMixVoiceQ2(SalMixParams* p);
void __cdecl salMixVoiceQ3(SalMixParams* p);
void __cdecl salBusInitMMX(uint32_t n);
void __fastcall salOutMMX(int16_t* out, uint32_t n);
void __cdecl salOutFloat(int16_t* out, uint32_t n);
