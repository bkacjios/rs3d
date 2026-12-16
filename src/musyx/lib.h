// audio: MusyX library state and cross-file prototypes for the DLL-side C sources (src/musyx/*.c).
// All functions are __fastcall unless noted; the definitions live in the .c file named in the comment.
#pragma once
#include "re/hook.h"
#include "musyx/types.h"

#define g_synthVoice      ((SYNTH_VOICE*)RE_ADDR(0x007D1F80))
#define g_synthNumVoices  RE_GLOBAL(0x007DA3A0, u8)
#define g_synthDeltaTime  RE_GLOBAL(0x006E14C8, u32)

// hw.c
u8   __fastcall hwIsActive(u8 v);
void __fastcall hwBreak(u8 v);
void __fastcall hwdSetRelease(u8 v, u16 releaseMs);
void __fastcall hwdBreak(u8 v);
void __fastcall hwdStop(u8 v);
void __fastcall hwdKeyOff(u8 v);
u8   __fastcall hwdIsActive(u8 v);
void __fastcall hwdSetVolume(u8 v, u32 vol, u32 pan, u32 span, u32 auxVol);
void __fastcall hwdSetPitch(u8 v, u16 pitch);
void __fastcall hwdStart(u8 v, u8 flags);
void __fastcall hwdSetADSR(u8 v, u16* adsr);
void __fastcall hwdSetupSample(u8 v, void* info, u8 resetADSR);
u32  __fastcall hwdGetPos(u8 v);
void __cdecl hwDisableIrq(void);
void __cdecl hwEnableIrq(void);
u32  __cdecl hwCalcPitchFromKey(u8 key, u32 sampleFreqInfo);   // voice.c

// inp.c
void __fastcall inpSetMidiCtrl(u8 ctrl, u8 channel, u8 set, u8 value);
void __fastcall inpSetMidiLastNote(u8 channel, u8 set, u8 key);
u8   __fastcall inpGetMidiLastNote(u8 channel, u8 set);
void __fastcall inpSetMidiPortaFlag(u8 channel, u8 set, u8 value);
u8   __fastcall inpGetMidiPortaFlag(u8 channel, u8 set);
void __fastcall inpResetMidiCtrl(u8 channel, u8 set);
u16  __fastcall inpGetMidiCtrl(u8 ctrl, u8 channel, u8 set);
u16  __fastcall inpGetVolume(SYNTH_VOICE* sv);
u16  __fastcall inpGetPanning(SYNTH_VOICE* sv);
u16  __fastcall inpGetSurPanning(SYNTH_VOICE* sv);
u16  __fastcall inpGetPitchBend(SYNTH_VOICE* sv);
u16  __fastcall inpGetDoppler(SYNTH_VOICE* sv);
u16  __fastcall inpGetModulation(SYNTH_VOICE* sv);
u16  __fastcall inpGetPedal(SYNTH_VOICE* sv);
u16  __fastcall inpGetPortamento(SYNTH_VOICE* sv);
u16  __fastcall inpGetReverb(SYNTH_VOICE* sv);
u32  __fastcall synthGetTicksPerSecond(SYNTH_VOICE* sv);

// voice.c
void __fastcall vidRemoveVoiceReferences(SYNTH_VOICE* sv);
u32  __fastcall vidMakeRoot(SYNTH_VOICE* sv);
u32  __cdecl    vidGetNext(void);
u32  __fastcall vidGetInternalId(u32 vid);
VID_LIST* __fastcall vidFind(u32 vid);
s32  __fastcall voiceAllocate(u8 prio, u8 maxVoices, s16 allocId, u8 isFX);
s32  __fastcall voiceBlock(u8 prio);
void __fastcall voiceUnblock(s32 voice);
u32  __fastcall synthGetPortamentoPitch(SYNTH_VOICE* sv);
s32  __fastcall synthTryLegato(u8 key, u8 midi, u8 midiSet);
s32  __fastcall synthLegatoRetune(u8 key, u8 midi, u8 midiSet);

// data.c
FX_TAB* __fastcall dataGetFX(u16 id);

// seq.c
u32  __fastcall seqGetPrivateId(u32 seqId);
void __fastcall seqVolume(u8 vol, u16 timeMs, u32 seqId, u8 endAction);
void __fastcall seqStop(u32 seqId);
void __fastcall seqPause(u32 seqId);
void __fastcall seqContinue(u32 seqId);
void __fastcall seqMute(u32 seqId, u32 trackMask0, u32 trackMask1);
void __fastcall seqSpeed(u32 seqId, u16 speed);
void __fastcall sndSeqVolume(u8 vol, u16 timeMs, u32 seqId, u8 endAction);
void __fastcall sndSeqMute(u32 seqId, u32 trackMask0, u32 trackMask1);
void __fastcall sndSeqSpeed(u32 seqId, u16 speed);
void __fastcall sndSeqContinue(u32 seqId);
// fx.c
u32  __fastcall sndFXCheck(u32 vid);
u32  __fastcall synthFXKeyOff(u32 vid);
void __fastcall synthSetBpm(u32 bpm, u8 set);

// data.c
void* __fastcall dataGetMacro(u16 id);
void __fastcall hwKeyOffFast(u8 v);
u8   __cdecl    hwVoiceInStartup(void);
void __cdecl    seqStopAll(void);
u32  __cdecl    sndRand(void);
u32  __fastcall synthKeyOffVoice(u32 internalVid);
void __fastcall synthKillAllVoices(u8 musicOnly);
u16  __fastcall inpGetModulation(SYNTH_VOICE* sv);
u32  __cdecl hwFreqDetuneUp(u16 freq);
u32  __cdecl hwFreqDetuneDown(u16 freq);
void __fastcall macMsToTime(u32* t);
u8   __fastcall mcmdWait(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdSetNote(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall macSetPitchAndWait(SYNTH_VOICE* sv, MAC_CMD* cmd, u32 ignored);   // ret 4: callers push a dummy
s32  __fastcall macGetDetuneOffset(SYNTH_VOICE* sv);
void __fastcall macTicksToTime(u32* t, SYNTH_VOICE* sv);
u32  __cdecl    salFpu_FreqToPitch(u32 freq);
void __fastcall hwInitSamplePlayback(u8 v, void* sampleInfo, u8 resetAdsr);
void __fastcall hwFastRelease(u8 v, u8 keyOff);
void __fastcall hwSetADSR(u8 v, u16* adsr);
void __fastcall inpSetMidiPortaFlag(u8 channel, u8 set, u8 value);
void* __fastcall dataGetCurve(u16 id);
s32  __fastcall dataGetSample(u16 id, void* out);
u32  __fastcall macStart(u32 macroIdPrioMax, u16 allocId, u8 key, u8 vol, u8 pan, u8 midi, u8 midiSet, u16 step,
                         u8 trackId, u8 newVid, u8 vGroup);   // ret 0x24
u8   __fastcall mcmdEnd(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdStop(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdSplitKey(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdSplitVel(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdSplitMod(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdSplitRnd(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdLoop(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdGoto(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdWaitMs(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdPlayMacro(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdSendKeyOff(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdTrapKeyOff(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdUntrapKeyOff(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdAddAgeCount(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdSetAgeCount(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdAgeCntSpeed(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdAddPriority(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdSetPriority(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdSendFlag(SYNTH_VOICE* sv, MAC_CMD* cmd);
u8   __fastcall mcmdPitchWheelRange(SYNTH_VOICE* sv, MAC_CMD* cmd);
void __fastcall inpInit(SYNTH_VOICE* sv);
