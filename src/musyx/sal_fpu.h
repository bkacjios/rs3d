// the entry points of the engine-0 (x87) mixer, src/musyx/sal_fpu.c. All cdecl; the voice is a SalFpuVoice.
#pragma once
#include <stdint.h>

void __cdecl salFpu_CalcVolPan(float* gainL, float* gainR, uint32_t vol, uint32_t pan);
void __cdecl salFpu_Mix(void* voices, uint32_t numSamples, void* out);
void __cdecl salFpu_VoiceBreak(void* voice);
void __cdecl salFpu_VoiceSetNoAux(void* voice);
void __cdecl salFpu_Init(void* voices, uint32_t numVoices, uint32_t rate, uint32_t format, uint8_t flags, void* auxBus,
                         void* dryBus);
void __cdecl salFpu_Exit(void);
void __cdecl salFpu_VoiceStart(void* voice, uint8_t flags);
void __cdecl salFpu_VoiceStop(void* voice);
void __cdecl salFpu_VoiceKeyOff(void* voice);
