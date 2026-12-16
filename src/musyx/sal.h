// audio: prototypes of the sal mixer control functions defined in src/musyx/sal.c (all __fastcall).
#pragma once
#include <stdint.h>

void     __fastcall salVoiceBreak(uint8_t voice);
uint8_t  __fastcall salIsActive(uint8_t voice);
void     __fastcall salSetupSample(uint8_t voice, void* info, uint8_t resetADSR);
void     __fastcall salSetPitch(uint8_t voice, uint16_t pitch4_12);
void     __fastcall salStart(uint8_t voice);
void     __fastcall salStop(uint8_t voice);
void     __fastcall salOff(uint8_t voice);
void     __fastcall salSetGains(uint8_t voice, int16_t right, int16_t left, int16_t surround, int16_t aux);
void     __fastcall salSetADSR(uint8_t voice, const uint16_t* adsr);
void     __fastcall salSetRelease(uint8_t voice, uint16_t releaseMs);
void     __fastcall salKeyOff(uint8_t voice);
uint32_t __fastcall salGetPos(uint8_t voice);
uint32_t __fastcall salMix(uint32_t numSamples, int16_t* out);
