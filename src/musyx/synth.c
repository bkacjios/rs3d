// lib/musyx/synth: voice control, volume groups, and the simple SoundMacro commands
// (mcmd*, 0058f8af-00590316 and 00592e45-00593788). Macro commands receive the voice in ECX
// and a pointer to the command in EDX (__fastcall) and return 1 when the voice was freed or the
// macro must yield, else 0 (macHandle keeps interpreting).
#include "audio/lib.h"

#define g_sndActive          RE_GLOBAL(0x006E1940, u8)
#define g_voiceAllocDisabled RE_GLOBAL(0x006E1924, u8)
#define g_sndMonoOutput      RE_GLOBAL(0x007D1660, u8)
#define g_synthFlags         RE_ARRAY(0x007D1F60, u8)
#define g_synthVolGroups     ((SYNTH_VOLGROUP*)0x007D7E80)

RE_FUNC(0x0058E3C4, u32, __fastcall, macStart,
        (u32 macroIdPrioMax, u16 allocId, u8 key, u8 vol, u8 pan, u8 midi, u8 midiSet, u16 step, u8 trackId,
         u8 newVid, u8 vGroup));                                                              // ret 0x24
RE_FUNC(0x0058AE85, void, __cdecl, s3dRemoveAllEmitters, (void));

// ---------------------------------------------------------------- global control

// 00592e45: stop all sequences, remove all emitters, kill all voices (locked)
void __cdecl sndSilence(void)
{
    if (!g_sndActive) return;
    hwDisableIrq();
    seqStopAll();
    s3dRemoveAllEmitters();
    synthKillAllVoices(0);
    hwEnableIrq();
}
RE_HOOK(0x00592E45, sndSilence);

// 00592e70: deactivate the macro of a voice (the voice itself is not freed)
void __fastcall macMakeInactive(SYNTH_VOICE* v)
{
    vidRemoveVoiceReferences(v);
    v->vid = 0xffffffff;
    v->macStart = NULL;
    v->flags &= 0xfffffffc;
    v->prio = 0;
    v->age = 0;
}
RE_HOOK(0x00592E70, macMakeInactive);

// 00592eb5: deactivate and hw-stop every voice of a vid chain; -1 if there was none
s32 __fastcall synthKillVoicesByVid(u32 vid)
{
    s32 r = -1;
    if (!g_sndActive) return r;
    u32 id = vidGetInternalId(vid);
    while (id != 0xffffffff) {
        SYNTH_VOICE* v = &g_synthVoice[id & 0xff];
        if (v->vid == id) {
            if (v->macStart) macMakeInactive(v);
            hwKeyOffFast((u8)id);
            r = 0;
        }
        id = v->childVid;
    }
    return r;
}
RE_HOOK(0x00592EB5, synthKillVoicesByVid);

// 00592f51: kill all voices (musicOnly: keep sound effects) and stop every hw voice
void __fastcall synthKillAllVoices(u8 musicOnly)
{
    for (s32 i = 0; i < (s32)g_synthNumVoices; i++) {
        SYNTH_VOICE* v = &g_synthVoice[i];
        if (v->macStart == NULL) {
            hwKeyOffFast((u8)i);
        } else if (!musicOnly || v->isFX == 0) {
            macMakeInactive(v);
            v->macStart = NULL;
            v->flags &= 0xfffffffc;
            v->prio = 0;
            v->age = 0;
            hwKeyOffFast((u8)i);
        }
    }
}
RE_HOOK(0x00592F51, synthKillAllVoices);

// 00593044 / 00593060: 16 global flag bytes (set by SENDFLAG macro commands)
u8 __fastcall synth_GetChannelByte(u8 idx) { return g_synthFlags[idx & 0xf]; }
RE_HOOK(0x00593044, synth_GetChannelByte);
void __fastcall synth_SetChannelByte(u8 idx, u8 value) { g_synthFlags[idx & 0xf] = value; }
RE_HOOK(0x00593060, synth_SetChannelByte);

// 00593084: when set the mixer forces pan centre and no surround
void __fastcall sndOutputMode(u8 mono) { g_sndMonoOutput = mono; }
RE_HOOK(0x00593084, sndOutputMode);

// ---------------------------------------------------------------- volume groups

// 00593097: fade a volume group (0..0x1f) or a class of groups: 0xff types 0/1, 0xfe type 1, 0xfd type 0,
// 0xfc types 2/3, 0xfb type 3, 0xfa type 2. endAction/seqId apply to a single group only.
static void StartFade(SYNTH_VOLGROUP* g, u8 vol, u16 timeMs, u32 time)
{
    g->target = (s32)vol << 16;
    g->time = (s32)time;
    g->step = (g->target - g->volume) / (s32)timeMs;
    g->seqId = 0xffffffff;
}
void __fastcall synthVolume(u8 vol, u16 timeMs, u8 group, u8 endAction, u32 seqId)
{
    if (timeMs == 0) timeMs = 1;
    u32 time = (u32)timeMs << 8;
    int lo = -1, hi = -1;           // type range for class selectors
    switch (group) {
    case 0xfa: lo = hi = 2; break;
    case 0xfb: lo = hi = 3; break;
    case 0xfc: lo = 2; hi = 3; break;
    case 0xfd: lo = hi = 0; break;
    case 0xfe: lo = hi = 1; break;
    case 0xff: lo = 0; hi = 1; break;
    default: {
        SYNTH_VOLGROUP* g = &g_synthVolGroups[group];
        g->target = (s32)vol << 16;
        g->time = (s32)time;
        g->step = (g->target - g->volume) / (s32)timeMs;
        g->endAction = endAction;
        g->seqId = seqId;
        return;
    }
    }
    for (u32 i = 0; i < 0x20; i++)
        if (g_synthVolGroups[i].type >= lo && g_synthVolGroups[i].type <= hi)
            StartFade(&g_synthVolGroups[i], vol, timeMs, time);
}
RE_HOOK(0x00593097, synthVolume);

// 005933da: locked, no end action
void __fastcall sndVolume(u8 vol, u16 timeMs, u8 group)
{
    if (!g_sndActive) return;
    hwDisableIrq();
    synthVolume(vol, timeMs, group, 0, 0);
    hwEnableIrq();
}
RE_HOOK(0x005933DA, sndVolume);

// 00593414: fade the master groups 0x15 (music) and 0x16 (sfx)
void __fastcall sndMasterVolume(u8 vol, u16 timeMs, u8 music, u8 fx)
{
    if (!g_sndActive) return;
    hwDisableIrq();
    if (music) synthVolume(vol, timeMs, 0x15, 0, 0);
    if (fx) synthVolume(vol, timeMs, 0x16, 0, 0);
    hwEnableIrq();
}
RE_HOOK(0x00593414, sndMasterVolume);

// 00593477: group in use, fade running, and fading down
u8 __fastcall synthIsFadeOutActive(u8 group)
{
    SYNTH_VOLGROUP* g = &g_synthVolGroups[group];
    return !(g->type == 4 || g->time == 0 || g->step >= 0);
}
RE_HOOK(0x00593477, synthIsFadeOutActive);

// 005934c9: fade the second (multiplicative) volume; 0xfd type 0, 0xfe type 1, 0xff all
void __fastcall synthVolume2(u8 vol, u16 timeMs, u8 group)
{
    if (timeMs == 0) timeMs = 1;
    u32 time = (u32)timeMs << 8;
    u32 first, last;
    if (group == 0xfd || group == 0xfe || group == 0xff) { first = 0; last = 0x20; }
    else { first = group; last = (u32)group + 1; }
    for (u32 i = first; i < last; i++) {
        SYNTH_VOLGROUP* g = &g_synthVolGroups[i];
        if (group == 0xfd && g->type != 0) continue;
        if (group == 0xfe && g->type != 1) continue;
        g->target2 = (s32)vol << 16;
        g->time2 = (s32)time;
        g->step2 = (g->target2 - g->volume2) / (s32)timeMs;
    }
}
RE_HOOK(0x005934C9, synthVolume2);

// 00593722
void __fastcall sndVolume2(u8 vol, u16 timeMs, u8 group)
{
    if (!g_sndActive) return;
    hwDisableIrq();
    synthVolume2(vol, timeMs, group);
    hwEnableIrq();
}
RE_HOOK(0x00593722, sndVolume2);

// 00593758: group type used by the class selectors of synthVolume
void __fastcall synthSetVolGroupType(u8 group, u8 type)
{
    if (g_sndActive) g_synthVolGroups[group].type = type;
}
RE_HOOK(0x00593758, synthSetVolGroupType);

// 00593788: 1 when no hw voice is active
u8 __cdecl sndIsIdle(void)
{
    u8 busy = 0;
    if (g_sndActive) {
        g_voiceAllocDisabled = 1;
        if (hwVoiceInStartup() == 0) {
            for (s32 i = 0; i < (s32)g_synthNumVoices; i++) busy |= hwIsActive((u8)i);
        } else {
            busy = 1;
        }
        g_voiceAllocDisabled = 0;
    }
    return 1 - (busy != 0);
}
RE_HOOK(0x00593788, sndIsIdle);

// ---------------------------------------------------------------- time helpers

// 0058f8af: ms -> internal time (1/256 ms)
void __fastcall macMsToTime(u32* t) { *t <<= 8; }
RE_HOOK(0x0058F8AF, macMsToTime);

// 0058f8c7: ticks -> internal time using the voice's tempo (in/out in *t)
void __fastcall macTicksToTime(u32* t, SYNTH_VOICE* sv) { *t = (*t * 32000 / synthGetTicksPerSecond(sv)) << 3; }
RE_HOOK(0x0058F8C7, macTicksToTime);

// ---------------------------------------------------------------- macro commands

static inline u32 Byte1(u32 w) { return w >> 8 & 0xff; }

// 0058f8fc: WAIT. w0 byte1 bit0 wait for key-off, byte2 bit0 random time, byte3 bit0 wait for sample end;
// w1 bit8 = ms (else ticks), w1>>16 = time (0xffff = forever).
u8 __fastcall mcmdWait(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    if (!(cmd->w0 >> 8 & 1)) {
        sv->flags &= ~4u;
    } else {
        if ((sv->flags & 0x30) == 0) return 0;
        sv->flags |= 4;
    }
    if (!(cmd->w0 >> 24 & 1)) {
        sv->flags &= ~0x80000u;
    } else {
        if (!(sv->flags & 0x20) && !hwIsActive((u8)sv->vid)) return 0;
        sv->flags |= 0x80000;
    }
    if (!(cmd->w0 >> 16 & 1)) sv->waitTime = cmd->w1 >> 16;
    else sv->waitTime = (sndRand() & 0xffff) % (cmd->w1 >> 16);
    if (sv->waitTime != 0xffff) {
        if (!(cmd->w1 >> 8 & 1)) macTicksToTime(&sv->waitTime, sv);
        else macMsToTime(&sv->waitTime);
    }
    return sv->waitTime != 0;
}
RE_HOOK(0x0058F8FC, mcmdWait);

// 0058fa54: WAIT in ms (sets the ms flag inside the command data)
u8 __fastcall mcmdWaitMs(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    *((u8*)&cmd->w1 + 1) = 1;
    return mcmdWait(sv, cmd);
}
RE_HOOK(0x0058FA54, mcmdWaitMs);

// 0058fa76: END, frees the voice
u8 __fastcall mcmdEnd(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    (void)cmd;
    sv->macStart = NULL;
    sv->prio = 0;
    vidRemoveVoiceReferences(sv);
    sv->vid = 0xffffffff;
    return 1;
}
RE_HOOK(0x0058FA76, mcmdEnd);

// 0058faaa: STOP. With byte1 set and a GOTO return saved, return there; else END.
u8 __fastcall mcmdStop(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    if (Byte1(cmd->w0) == 0 || sv->retMacStart == NULL) return mcmdEnd(sv, cmd);
    sv->macStart = sv->retMacStart;
    sv->macPC = sv->retMacPC;
    return 0;
}
RE_HOOK(0x0058FAAA, mcmdStop);

// jump to macro (w0>>16) at step (w1 & 0xffff)
static void JumpToMacro(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    MAC_CMD* m = dataGetMacro((u16)(cmd->w0 >> 16));
    if (m) {
        sv->macStart = m;
        sv->macPC = m + (u16)cmd->w1;
    }
}

// 0058fafb / 0058fb5a / 0058fbb9 / 0058fc3c: SPLIT on key / velocity / modulation / random
u8 __fastcall mcmdSplitKey(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    if (Byte1(cmd->w0) <= sv->curNote) JumpToMacro(sv, cmd);
    return 0;
}
RE_HOOK(0x0058FAFB, mcmdSplitKey);
u8 __fastcall mcmdSplitVel(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    if (Byte1(cmd->w0) <= sv->volume >> 16) JumpToMacro(sv, cmd);
    return 0;
}
RE_HOOK(0x0058FB5A, mcmdSplitVel);
u8 __fastcall mcmdSplitMod(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    if (sv->midiChan != 0xff && Byte1(cmd->w0) <= ((s32)inpGetModulation(sv) >> 7 & 0xff)) JumpToMacro(sv, cmd);
    return 0;
}
RE_HOOK(0x0058FBB9, mcmdSplitMod);
u8 __fastcall mcmdSplitRnd(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    if (sv->midiChan != 0xff && Byte1(cmd->w0) <= (sndRand() & 0xff)) JumpToMacro(sv, cmd);
    return 0;
}
RE_HOOK(0x0058FC3C, mcmdSplitRnd);

// 0058fcb2: GOTO, saving one return address
u8 __fastcall mcmdGoto(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    MAC_CMD* m = dataGetMacro((u16)(cmd->w0 >> 16));
    if (!m) return mcmdEnd(sv, cmd);
    sv->retMacStart = sv->macStart;
    sv->retMacPC = sv->macPC;
    sv->macStart = m;
    sv->macPC = m + (u16)cmd->w1;
    return 0;
}
RE_HOOK(0x0058FCB2, mcmdGoto);

// 0058fd1b / 0058fd61: TRAP_KEYOFF / UNTRAP_KEYOFF
u8 __fastcall mcmdTrapKeyOff(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    MAC_CMD* m = dataGetMacro((u16)(cmd->w0 >> 16));
    if (m) {
        sv->trapMacStart = m;
        sv->trapMacPC = m + (u16)cmd->w1;
    }
    return 0;
}
RE_HOOK(0x0058FD1B, mcmdTrapKeyOff);
u8 __fastcall mcmdUntrapKeyOff(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    (void)cmd;
    sv->trapMacPC = NULL;
    sv->trapMacStart = NULL;
    return 0;
}
RE_HOOK(0x0058FD61, mcmdUntrapKeyOff);

// 0058fd87: LOOP. w1>>16 count (w0 byte2 bit0: random), w1 & 0xffff target step; byte1 bit0 = stop looping after key-off.
u8 __fastcall mcmdLoop(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    if (sv->loopCnt == 0) {
        if (!(cmd->w0 >> 16 & 1)) sv->loopCnt = (u16)(cmd->w1 >> 16);
        else sv->loopCnt = (u16)((sndRand() & 0xffff) % (cmd->w1 >> 16));
        if (sv->loopCnt != 0xffff) {
            sv->loopCnt++;
            goto count;
        }
    } else {
    count:
        sv->loopCnt--;
        if (sv->loopCnt == 0) return 0;
    }
    if (!(cmd->w0 >> 8 & 1) || (sv->flags & 0x4000000) || !(sv->flags & 8)) sv->macPC = sv->macStart + (u16)cmd->w1;
    else sv->loopCnt = 0;
    return 0;
}
RE_HOOK(0x0058FD87, mcmdLoop);

// 0058fe88: PLAYMACRO. Child voice with key orgNote + (s8)byte1, macro w0>>16, step w1 & 0xffff;
// inherits volume, pan, midi channel/set and volume group.
u8 __fastcall mcmdPlayMacro(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    s32 k = (s32)sv->orgNote + (s8)(cmd->w0 >> 8);
    u8 key = k < 0 ? 0 : (k > 0x7f ? 0x7f : (u8)k);
    if (sv->isFX) key |= 0x80;
    u32 child = macStart((cmd->w0 & 0xffff0000) | ((cmd->w1 >> 16 & 0xff) << 8) | (cmd->w1 >> 8 & 0xff), sv->allocId,
                         key, (u8)(sv->volume >> 16), (u8)(sv->pan >> 16), sv->midiChan, sv->midiSet,
                         (u16)cmd->w1, sv->trackId, 0, sv->vGroup);
    sv->childVid = child;
    g_synthVoice[sv->childVid & 0xff].parentVid = sv->vid;     // child may be -1: original writes voice[0xff]
    return 0;
}
RE_HOOK(0x0058FE88, mcmdPlayMacro);

// 00590033: key-off one voice by internal id
u32 __fastcall synthKeyOffVoice(u32 id)
{
    if (!g_sndActive || id == 0xffffffff || g_synthVoice[id & 0xff].vid != id) return 0xffffffff;
    g_synthVoice[id & 0xff].flags |= 8;
    return 0;
}
RE_HOOK(0x00590033, synthKeyOffVoice);

// 0058ffa7: SENDKEYOFF: key-off the voices whose id is macro(w0>>16) | (orgNote + byte1*0x100)... | index
u8 __fastcall mcmdSendKeyOff(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    u32 base = (sv->orgNote + (cmd->w0 >> 8 & 0xff) * 0x100) | (cmd->w0 & 0xffff0000);
    for (u32 i = 0; i < g_synthNumVoices; i++)
        if (g_synthVoice[i].vid == (base | i)) synthKeyOffVoice(base | i);
    return 0;
}
RE_HOOK(0x0058FFA7, mcmdSendKeyOff);

// 00590099: ADDAGECOUNT, age += (s16)(w0>>16) clamped to 0..0xffff
u8 __fastcall mcmdAddAgeCount(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    s32 a = (s32)(sv->age >> 16) + (s16)(cmd->w0 >> 16);
    sv->age = a < 0 ? 0 : (a < 0x10000 ? (u32)a << 16 : 0xffff0000);
    return 0;
}
RE_HOOK(0x00590099, mcmdAddAgeCount);

// 005900fc / 00590125
u8 __fastcall mcmdSetAgeCount(SYNTH_VOICE* sv, MAC_CMD* cmd) { sv->age = cmd->w0 & 0xffff0000; return 0; }
RE_HOOK(0x005900FC, mcmdSetAgeCount);
u8 __fastcall mcmdAgeCntSpeed(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    sv->ageSpeed = cmd->w1 == 0 ? 0 : (u16)((sv->age >> 8) / cmd->w1);
    return 0;
}
RE_HOOK(0x00590125, mcmdAgeCntSpeed);

// 00590166: prio += (s16)(w0>>16), clamped 0..255 (16-bit arithmetic)
u8 __fastcall mcmdAddPriority(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    s16 p = (s16)(sv->prio + (s16)(cmd->w0 >> 16));
    sv->prio = p < 0 ? 0 : (p < 0x100 ? (u8)p : 0xff);
    return 0;
}
RE_HOOK(0x00590166, mcmdAddPriority);

// 005901c5 / 005901e5 / 00590212
u8 __fastcall mcmdSetPriority(SYNTH_VOICE* sv, MAC_CMD* cmd) { sv->prio = (u8)(cmd->w0 >> 8); return 0; }
RE_HOOK(0x005901C5, mcmdSetPriority);
u8 __fastcall mcmdSendFlag(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    (void)sv;
    g_synthFlags[cmd->w0 >> 8 & 0xff] = (u8)(cmd->w0 >> 16);
    return 0;
}
RE_HOOK(0x005901E5, mcmdSendFlag);
u8 __fastcall mcmdPitchWheelRange(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    sv->pbUpRange = (u8)(cmd->w0 >> 16);
    sv->pbDownRange = (u8)(cmd->w0 >> 8);
    return 0;
}
RE_HOOK(0x00590212, mcmdPitchWheelRange);

// 00590240: shared tail of the note commands: curPitch <<= 16, then wait w1's time
u8 __fastcall macSetPitchAndWait(SYNTH_VOICE* sv, MAC_CMD* cmd, u32 ignored)
{
    (void)ignored;
    sv->curPitch <<= 16;
    cmd->w0 = 4;
    return mcmdWait(sv, cmd);
}
RE_HOOK(0x00590240, macSetPitchAndWait);

// 00590275: detune in cents -> pitch delta, interpolating towards the next/previous semitone
s32 __fastcall macGetDetuneOffset(SYNTH_VOICE* sv)
{
    if (sv->detune == 0) return 0;
    s32 d;
    if (sv->detune < 1) d = (s32)(sv->curPitch - (hwFreqDetuneDown((u16)sv->curPitch) & 0xffff)) * sv->detune;
    else d = (s32)((hwFreqDetuneUp((u16)sv->curPitch) & 0xffff) - sv->curPitch) * sv->detune;
    return d / 100;
}
RE_HOOK(0x00590275, macGetDetuneOffset);

// 00590316: SETNOTE: curNote = byte1, detune = (s8)byte2, pitch from the sample info, then wait
u8 __fastcall mcmdSetNote(SYNTH_VOICE* sv, MAC_CMD* cmd)
{
    sv->curNote = (u8)(cmd->w0 >> 8);
    sv->curPitch = hwCalcPitchFromKey((u8)sv->curNote, sv->sampleInfo) & 0xffff;
    sv->detune = (s8)(cmd->w0 >> 16);
    sv->curPitch += macGetDetuneOffset(sv);
    return macSetPitchAndWait(sv, cmd, 0);
}
RE_HOOK(0x00590316, mcmdSetNote);
