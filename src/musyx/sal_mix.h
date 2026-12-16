// audio: the mix kernels of the live mixer and the bus helpers (src/musyx/sal_mix.c). `params` is the
// SalMixParams block that salMix (src/musyx/sal.c) builds on its stack. The kernels are hand-written
// assembler in the original and ported as such.
#pragma once
#include <stdint.h>

void __cdecl salMixVoiceMMX(void* params);
void __cdecl salMixVoiceQ0(void* params);
void __cdecl salMixVoiceQ1(void* params);
void __cdecl salMixVoiceQ2(void* params);
void __cdecl salMixVoiceQ3(void* params);
void __cdecl salBusInitMMX(uint32_t n);
void __fastcall salOutMMX(int16_t* out, uint32_t n);
void __cdecl salOutFloat(int16_t* out, uint32_t n);
