// lib/musyx/mac: SoundMacro commands (macCmd_*) and the per-update synth tick, 005903xx-00591484.
// Each command is __fastcall(voice in ECX, command in EDX) and returns 1 when macHandle must stop
// interpreting this voice for now (a wait is running), else 0. Command words: w0 byte0 opcode,
// bytes 1-3 parameters; w1 more parameters (bit 8 = time in ms, w1>>16 = time).
#include <stdint.h>
#include "musyx/lib.h"

RE_VAR(0x006E1488, MUSYX_SAMPLE_INFO, g_macSampleInfo);
RE_VAR_DEF(0x006E1488, 0x1c, MUSYX_SAMPLE_INFO, g_macSampleInfo);
#define g_hwChunkFrames     RE_GLOBAL(0x007CCBCC, u32)
#define g_synthOutputRate   RE_GLOBAL(0x007DE90C, u32)

u32 __cdecl sndRand(void);
void __cdecl synthHandleVoices(void);

// 00590857 ... helpers ---------------------------------------------------------------------

// 0059039a: ADDNOTE: key = (byte3 ? original key : current key) + byte1; detune = byte2
u8 __fastcall macCmd_AddNote(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    u32 oldPitch = v->curPitch;   // pushed as the (unused) third argument of macSetPitchAndWait
    if ((cmd->w0 >> 24) == 0) v->curNote = (u16)(v->curNote + (cmd->w0 >> 8 & 0xff));
    else v->curNote = (u16)(v->orgNote + (cmd->w0 >> 8 & 0xff));
    v->curPitch = hwCalcPitchFromKey((u8)v->curNote, v->sampleInfo) & 0xffff;
    v->detune = (s8)(cmd->w0 >> 16);
    v->curPitch += macGetDetuneOffset(v);
    return macSetPitchAndWait(v, cmd, oldPitch);
}
RE_HOOK(0x0059039A, macCmd_AddNote);

// 0059045b: LASTNOTE: key = last note of the channel + byte1
u8 __fastcall macCmd_LastNote(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    u32 oldPitch = v->curPitch;   // pushed as the (unused) third argument of macSetPitchAndWait
    v->curNote = (u16)(v->lastNote + (cmd->w0 >> 8 & 0xff));
    v->curPitch = hwCalcPitchFromKey((u8)v->curNote, v->sampleInfo) & 0xffff;
    v->detune = (s8)(cmd->w0 >> 16);
    v->curPitch += macGetDetuneOffset(v);
    return macSetPitchAndWait(v, cmd, oldPitch);
}
RE_HOOK(0x0059045B, macCmd_LastNote);

// 0059064f: portamento start pitch from the last note and a sample's rate/key
void __fastcall macStartSample_CalcBasePitch(SYNTH_VOICE* v, u32 rateKey)
{
    v->portStartPitch = hwCalcPitchFromKey(v->lastNote, rateKey) << 16;
}
RE_HOOK(0x0059064F, macStartSample_CalcBasePitch);

// 005904ed: STARTSAMPLE: sample id = w0 bytes 1-2, w1 = start offset (byte3 set: scaled by (127-vol)/127),
// clamped to the sample length. Sets up the hw voice (default ADSR unless SETADSR was used).
u8 __fastcall macCmd_StartSample(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    if (dataGetSample((u16)(cmd->w0 >> 8), &g_macSampleInfo) != 0) return 0;
    if ((cmd->w0 >> 24) == 0) g_macSampleInfo.startOffset = cmd->w1;
    else g_macSampleInfo.startOffset = ((0x7f - (v->volume >> 16)) * cmd->w1) / 0x7f;
    if (g_macSampleInfo.numSamples <= g_macSampleInfo.startOffset)
        g_macSampleInfo.startOffset = g_macSampleInfo.numSamples - 1;
    hwInitSamplePlayback((u8)v->vid, &g_macSampleInfo, (v->flags & 0x200) == 0);
    macStartSample_CalcBasePitch(v, g_macSampleInfo.rateKey);
    v->sampleInfo = g_macSampleInfo.rateKey;
    v->sampleAddr = g_macSampleInfo.addr;
    v->flags |= 0x20;
    if (v->flags & 0x100) return 0;
    u32 oldPitch = v->curPitch;
    v->curPitch = hwCalcPitchFromKey((u8)v->curNote, v->sampleInfo) & 0xffff;
    v->curPitch += macGetDetuneOffset(v);
    return macSetPitchAndWait(v, cmd, oldPitch);
}
RE_HOOK(0x005904ED, macCmd_StartSample);

// 00590686: STOPSAMPLE
u8 __fastcall macCmd_StopSample(SYNTH_VOICE* v, MAC_CMD* cmd) { (void)cmd; hwFastRelease((u8)v->vid, 1); return 0; }
RE_HOOK(0x00590686, macCmd_StopSample);

// 005906ab: KEYOFF (flag 0x80, handled next tick)
u8 __fastcall macCmd_KeyOff(SYNTH_VOICE* v, MAC_CMD* cmd) { (void)cmd; v->flags |= 0x80; return 0; }
RE_HOOK(0x005906AB, macCmd_KeyOff);

// 005906cc: VIBRATO: byte1 s8 semitones (negative = start at half period), byte2 cents,
// byte3 & 3 -> flag 0x4000 (controlled by the mod wheel); w1 >> 16 period; flag 0x2000 when running
u8 __fastcall macCmd_Vibrato(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    if ((cmd->w0 >> 24 & 3) == 0) v->flags &= 0xffffbfff;
    else v->flags |= 0x4000;
    u32 period = cmd->w1 >> 16;
    if (!(cmd->w1 >> 8 & 1)) macTicksToTime(&period, v);
    else macMsToTime(&period);
    if (period == 0) {
        v->flags &= 0xffffdfff;
    } else {
        v->flags |= 0x2000;
        v->vibPeriod = period;
        s8 keys = (s8)(cmd->w0 >> 8);
        v->vibCentRange = (u8)(cmd->w0 >> 16);
        if (keys < 0) {
            v->vibKeyRange = (s8)-keys;
            v->vibTime = v->vibPeriod >> 1;
        } else {
            v->vibKeyRange = keys;
            v->vibTime = 0;
        }
    }
    return 0;
}
RE_HOOK(0x005906CC, macCmd_Vibrato);

// 005907d7: opcode 0x50: LFO[byte1] period = w0 >> 16 ms
u8 __fastcall macCmd_SetupLfo(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    u8 idx = (u8)(cmd->w0 >> 8);
    u32 period = cmd->w0 >> 16;
    macMsToTime(&period);
    // original indexes by the byte without bounds check (2 LFOs)
    SYNTH_LFO* l = (SYNTH_LFO*)((u8*)v->lfo + idx * 0xc);
    if (l->period != 0) l->time = 0;
    l->period = period;
    return 0;
}
RE_HOOK(0x005907D7, macCmd_SetupLfo);

// 00590857: SETPITCH: absolute frequency (w0 bytes 1-2, Hz) -> pitch ratio; flag 0x100 (fixed pitch)
u8 __fastcall macCmd_SetPitch(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    v->flags |= 0x100;
    v->curPitch = salFpu_FreqToPitch(cmd->w0 >> 8 & 0xffff) << 16;
    return 0;
}
RE_HOOK(0x00590857, macCmd_SetPitch);

// 0059089d: SETADSR: curve table (w0 >> 8) holds the four ADSR words
u8 __fastcall macCmd_SetAdsr(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    u16* t = dataGetCurve((u16)(cmd->w0 >> 8));
    if (t) {
        u16 adsr[4] = { t[0], t[1], t[2], t[3] };
        hwSetADSR((u8)v->vid, adsr);
        v->flags |= 0x200;
    }
    return 0;
}
RE_HOOK(0x0059089D, macCmd_SetAdsr);

// 00590913: PITCHSWEEP1/2 (idx 0/1): count byte1, step frequency w0 >> 16, then WAIT with w1 as interval
u8 __fastcall macCmd_PitchSweep(SYNTH_VOICE* v, MAC_CMD* cmd, s32 idx)
{
    v->sweepCur[idx] = 0;
    v->sweepCnt[idx] = (u8)(cmd->w0 >> 8);
    v->sweepReload[idx] = v->sweepCnt[idx];
    v->sweepAdd[idx] = (s32)(salFpu_FreqToPitch(cmd->w0 >> 16) << 16);
    cmd->w0 = 0;
    return mcmdWait(v, cmd);
}
RE_HOOK(0x00590913, macCmd_PitchSweep);

// 005909a4: PANNING: start pan byte1, time w0 >> 16 ms, width (s8)w1; flag 0x8000
u8 __fastcall macCmd_Panning(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    v->flags |= 0x8000;
    v->panTime = cmd->w0 >> 16;
    u32 ms = v->panTime;
    macMsToTime(&v->panTime);
    s32 width = (s8)cmd->w1;
    v->pan = (cmd->w0 >> 8 & 0xff) << 16;
    v->panTarget = (u32)(width * 0x10000) + v->pan;
    if (v->panTime == 0) v->panStep = width << 16;
    else v->panStep = (s32)((u32)(width << 16) / ms);
    return 0;
}
RE_HOOK(0x005909A4, macCmd_Panning);

// 00590a57: PIANOPAN: pan = clamp((key - centre key) * scale / 128 + centre pan, 0..127)
u8 __fastcall macCmd_PianoPan(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    s32 d = (s32)((u32)v->curNote * 0x10000 + (cmd->w0 >> 16 & 0xff) * (u32)-0x10000) * (s8)(cmd->w0 >> 8);
    s32 p = ((d + ((d >> 31) & 0x7f)) >> 7) + (s32)((cmd->w0 >> 24) * 0x10000);
    v->pan = p < 0 ? 0 : (p > 0x7f0000 ? 0x7f0000 : (u32)p);
    return 0;
}
RE_HOOK(0x00590A57, macCmd_PianoPan);

// 00590aec: map a 16.16 value through a u8[128] curve with linear interpolation (id 0 = identity)
u32 __fastcall mac_ApplyCurve(u32 value, u8 curveId)
{
    if (curveId == 0) return value;
    const u8* c = dataGetCurve(curveId);
    if (!c) return value;
    u32 i = value >> 16;
    if (i < 0x7f) return c[i] * 0x10000u + (u32)((u32)c[i + 1] - (u32)c[i]) * (value & 0xffff);
    return (u32)c[i] << 16;
}
RE_HOOK(0x00590AEC, mac_ApplyCurve);

// 00590d6d
u32 __fastcall mac_TimeToMs(u32 time) { return time >> 8; }
RE_HOOK(0x00590D6D, mac_TimeToMs);

// 00590b7c: SCALEVOLUME: vol = (w1 byte1 ? start volume : volume) * byte1 / 128 + byte2, max 127, then curve byte3
u8 __fastcall macCmd_ScaleVolume(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    u32 base = (cmd->w1 >> 8 & 0xff) == 0 ? v->volume : v->orgVolume;
    v->volume = (base * (cmd->w0 >> 8 & 0xff)) >> 7;
    v->volume += (cmd->w0 >> 16 & 0xff) * 0x10000;
    if (v->volume > 0x7f0000) v->volume = 0x7f0000;
    v->volume = mac_ApplyCurve(v->volume, (u8)(cmd->w0 >> 24));
    return 0;
}
RE_HOOK(0x00590B7C, macCmd_ScaleVolume);

// 00590c49: ENVELOPE: slide the volume to curve(vol*byte1/128 + byte2) over w1 >> 16 (ms if w1 bit 8, else ticks)
u8 __fastcall macCmd_Envelope(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    v->envTime = cmd->w1 >> 16;
    if (!(cmd->w1 >> 8 & 1)) macTicksToTime(&v->envTime, v);
    else macMsToTime(&v->envTime);
    u32 ms = mac_TimeToMs(v->envTime);
    if (ms == 0) ms = 1;
    u32 target = ((v->volume * (cmd->w0 >> 8 & 0xff)) >> 7) + (cmd->w0 >> 16 & 0xff) * 0x10000;
    if (target > 0x7f0000) target = 0x7f0000;
    v->envTarget = mac_ApplyCurve(target, (u8)(cmd->w0 >> 24));
    v->envStep = (s32)(v->envTarget - v->volume) / (s32)ms;
    v->flags |= 0x10000;
    return 0;
}
RE_HOOK(0x00590C49, macCmd_Envelope);

// 00590d7e: RNDNOTE: random key in [byte1 .. byte3] (w1 byte1: relative to the current key), detune byte2 or
// random -100..100 (w1 byte0). Rewrites the command as SETNOTE and runs it.
u8 __fastcall macCmd_RandomNote(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    u8 lo, hi;
    if ((cmd->w1 >> 8 & 0xff) == 0) {
        lo = (u8)(cmd->w0 >> 8);
        hi = (u8)(cmd->w0 >> 24);
        if (hi < lo) { u8 t = hi; hi = lo; lo = t; }
    } else {
        s16 a = (s16)(v->curNote - (cmd->w0 >> 8 & 0xff));
        s16 b = (s16)(v->curNote + (u8)(cmd->w0 >> 24));
        lo = a < 0 ? 0 : (a < 0x80 ? (u8)a : 0x7f);
        hi = b < 0 ? 0 : (b < 0x80 ? (u8)b : 0x7f);
    }
    u8 detune;
    if ((u8)cmd->w1 == 0) detune = (u8)(cmd->w0 >> 16);
    else detune = (u8)((sndRand() & 0xffff) % 0xc9) + 0x9c;
    s32 n = (s32)(hi - lo) + 1;
    s32 r = (s32)((int64_t)(uint64_t)(sndRand() & 0xffff) % (int64_t)n);
    cmd->w0 = (u32)detune << 16 | 0x19 | (u32)(lo + r) * 0x100;
    cmd->w1 = 0;
    mcmdSetNote(v, cmd);
    return 0;
}
RE_HOOK(0x00590D7E, macCmd_RandomNote);

// 00590f25 / 00590f49: opcodes 0x35 / 0x34 only set a flag
u8 __fastcall macCmd_PitchWheelUpdate(SYNTH_VOICE* v, MAC_CMD* cmd) { (void)cmd; v->flags |= 0x20000; return 0; }
RE_HOOK(0x00590F25, macCmd_PitchWheelUpdate);
u8 __fastcall macCmd_Op34(SYNTH_VOICE* v, MAC_CMD* cmd) { (void)cmd; v->flags |= 0x40000; return 0; }
RE_HOOK(0x00590F49, macCmd_Op34);

// 00590f6d: append {ctrl, combine, scale} to a controller route list (at most 4 sources). The
// SoundMacro controller numbers 0x81-0x85 are remapped to the library's internal ones.
void __fastcall mac_AddModSource(CTRL_DEST* list, MAC_CMD* cmd)
{
    if (list->numSource >= 4) return;
    u32 n = list->numSource++;
    u8 c = (u8)(cmd->w0 >> 8);
    switch (c) {
    case 0x81: c = 0x82; break;
    case 0x82: c = 0xa0; break;
    case 0x83: c = 0xa1; break;
    case 0x84: c = 0x83; break;
    case 0x85: c = 0x84; break;
    default: break;
    }
    list->source[n].midiCtrl = c;
    list->source[n].combine = (u8)cmd->w1;
    list->source[n].scale = (s16)(((s32)(s16)(cmd->w0 >> 16) << 8) / 100);
}
RE_HOOK(0x00590F6D, mac_AddModSource);

// controller route selection (opcodes 0x40-0x46): the first command since the flag was clear (or with w1
// byte0 == 0) restarts the list
static u8 SelectCtrl(SYNTH_VOICE* v, MAC_CMD* cmd, int dest, u32 flag)
{
    if (!(v->flags & flag) || (u8)cmd->w1 == 0) {
        v->flags |= flag;
        v->ctrlDest[dest].numSource = 0;
    }
    mac_AddModSource(&v->ctrlDest[dest], cmd);
    return 0;
}
u8 __fastcall macCmd_VolSelect(SYNTH_VOICE* v, MAC_CMD* cmd) { return SelectCtrl(v, cmd, 0, 0x100000); }
RE_HOOK(0x0059105F, macCmd_VolSelect);
u8 __fastcall macCmd_PanSelect(SYNTH_VOICE* v, MAC_CMD* cmd) { return SelectCtrl(v, cmd, 1, 0x200000); }
RE_HOOK(0x005910C2, macCmd_PanSelect);
u8 __fastcall macCmd_PitchWheelSelect(SYNTH_VOICE* v, MAC_CMD* cmd) { return SelectCtrl(v, cmd, 3, 0x400000); }
RE_HOOK(0x00591125, macCmd_PitchWheelSelect);
u8 __fastcall macCmd_ModWheelSelect(SYNTH_VOICE* v, MAC_CMD* cmd) { return SelectCtrl(v, cmd, 5, 0x800000); }
RE_HOOK(0x00591188, macCmd_ModWheelSelect);
u8 __fastcall macCmd_PedalSelect(SYNTH_VOICE* v, MAC_CMD* cmd) { return SelectCtrl(v, cmd, 6, 0x2000000); }
RE_HOOK(0x005911EB, macCmd_PedalSelect);
u8 __fastcall macCmd_PortamentoSelect(SYNTH_VOICE* v, MAC_CMD* cmd) { return SelectCtrl(v, cmd, 7, 0x2000000); }
RE_HOOK(0x0059124E, macCmd_PortamentoSelect);
u8 __fastcall macCmd_ReverbSelect(SYNTH_VOICE* v, MAC_CMD* cmd) { return SelectCtrl(v, cmd, 8, 0x1000000); }
RE_HOOK(0x005912B1, macCmd_ReverbSelect);

// 00591314: begin a portamento slide from the last note
void __fastcall mac_StartPortamento(SYNTH_VOICE* v)
{
    v->portTime = v->portType == 1 ? 0 : v->portDuration;
    v->portStartPitch = hwCalcPitchFromKey(v->lastNote, v->sampleInfo) << 16;
    if (v->midiChan != 0xff) inpSetMidiPortaFlag(v->midiChan, v->midiSet, 1);
}
RE_HOOK(0x00591314, mac_StartPortamento);

// 0059139c: PORTAMENTO: byte1 0 = off (flag 0x1000), 1 = on (sets flags to exactly 0x1800: quirk, all
// other flags are lost), byte2 type, w1 >> 16 time
u8 __fastcall macCmd_Portamento(SYNTH_VOICE* v, MAC_CMD* cmd)
{
    v->portType = (u8)(cmd->w0 >> 16);
    u32 t = cmd->w1 >> 16;
    if (!(cmd->w1 >> 8 & 1)) macTicksToTime(&t, v);
    else macMsToTime(&t);
    v->portDuration = t;
    u8 mode = (u8)(cmd->w0 >> 8);
    if (mode == 0) {
        v->flags &= 0xfffff7ff;
        v->flags |= 0x1000;
        if (v->midiChan != 0xff) inpSetMidiPortaFlag(v->midiChan, v->midiSet, 0);
    } else if (mode == 1) {
        if (!(v->flags & 0x800)) mac_StartPortamento(v);
        v->flags = 0x1800;
    }
    return 0;
}
RE_HOOK(0x0059139C, macCmd_Portamento);

// 00591484: per-update synth tick: time delta of one mixed chunk in 1/256 ms
void __cdecl synthHandle(void)
{
    if (g_hwChunkFrames == 0) return;
    g_synthDeltaTime = (u32)((s32)(g_hwChunkFrames * 32000) / (s32)g_synthOutputRate) << 3;
    synthHandleVoices();
}
RE_HOOK(0x00591484, synthHandle);

// ---- macro interpreter ----

#define g_macCurCmd RE_GLOBAL(0x006E18E0, MAC_CMD)

// 0059257c: run one voice's macro. A voice that has just been (re)started (flags & 3) first waits out
// its start delay, then has its state reset. Commands are copied to g_macCurCmd and executed until one
// returns non-zero (a wait). Otherwise the running wait is counted down.
void __fastcall macHandle(SYNTH_VOICE* v)
{
    if (v->flags & 3) {
        if (v->flags & 1) {
            v->flags &= ~1u;
            hwBreak((u8)v->vid);
        }
        v->waitTime -= g_synthDeltaTime;
        if ((s32)v->waitTime > 0) return;
        v->waitTime = 0;
        if (v->flags & 0x40) {
            v->prio = 0;
            v->macStart = NULL;
            v->flags = 0;
            return;
        }
        inpInit(v);
        v->pan = (u32)v->orgPan << 16;
        v->volume = (u32)v->orgVol << 16;
        v->orgVolume = v->volume;
        v->midiChan = v->orgMidiChan;
        v->midiSet = v->orgMidiSet;
        v->trackId = v->orgTrackId;
        if (inpGetMidiLastNote(v->midiChan, v->midiSet) == 0xff) v->lastNote = (u8)v->orgNote;
        else v->lastNote = inpGetMidiLastNote(v->midiChan, v->midiSet);
        inpSetMidiLastNote(v->midiChan, v->midiSet, (u8)v->orgNote);
        v->vGroup = v->orgVGroup;
        v->portTime = 0;
        v->portDuration = 500;
        v->portType = 0;
        v->pbUpRange = 2;
        v->pbDownRange = 2;
        v->loopCnt = 0;
        v->sweepCnt[0] = 0;
        v->sweepCnt[1] = 0;
        v->sweepCur[0] = 0;
        v->sweepCur[1] = 0;
        v->lfo[0].period = 0;
        v->lfo[0].value = 0;
        v->lfo[1].period = 0;
        v->lfo[1].value = 0;
        v->trapMacStart = NULL;
        v->trapMacPC = NULL;
        v->sampleInfo = 0x4000ac44;
        v->curPitchWheel = 0x2000;
        v->outVolume = 0;
        v->flags &= 8;
    }
    if (v->trapMacPC != NULL && !(v->flags & 0x4000000) && (v->flags & 8)) {
        v->macPC = v->trapMacPC;
        v->macStart = v->trapMacStart;
        v->waitTime = 0;
        v->trapMacPC = NULL;
        v->trapMacStart = NULL;
    }
    if (v->waitTime == 0) {
        u8 stop;
        do {
            MAC_CMD* cmd = &g_macCurCmd;
            cmd->w0 = v->macPC->w0;
            cmd->w1 = v->macPC->w1;
            v->macPC++;
            switch (cmd->w0 & 0x7f) {
            case 0x00: stop = mcmdEnd(v, cmd); break;
            case 0x01: stop = mcmdStop(v, cmd); break;
            case 0x02: stop = mcmdSplitKey(v, cmd); break;
            case 0x03: stop = mcmdSplitVel(v, cmd); break;
            case 0x04: stop = mcmdWait(v, cmd); break;
            case 0x05: stop = mcmdLoop(v, cmd); break;
            case 0x06: stop = mcmdGoto(v, cmd); break;
            case 0x07: stop = mcmdWaitMs(v, cmd); break;
            case 0x08: stop = mcmdPlayMacro(v, cmd); break;
            case 0x09: stop = mcmdSendKeyOff(v, cmd); break;
            case 0x0a: stop = mcmdSplitMod(v, cmd); break;
            case 0x0b: stop = macCmd_PianoPan(v, cmd); break;
            case 0x0c: stop = macCmd_SetAdsr(v, cmd); break;
            case 0x0d: stop = macCmd_ScaleVolume(v, cmd); break;
            case 0x0e: stop = macCmd_Panning(v, cmd); break;
            case 0x0f: stop = macCmd_Envelope(v, cmd); break;
            case 0x10: stop = macCmd_StartSample(v, cmd); break;
            case 0x11: stop = macCmd_StopSample(v, cmd); break;
            case 0x12: stop = macCmd_KeyOff(v, cmd); break;
            case 0x13: stop = mcmdSplitRnd(v, cmd); break;
            case 0x17: stop = macCmd_RandomNote(v, cmd); break;
            case 0x18: stop = macCmd_AddNote(v, cmd); break;
            case 0x19: stop = mcmdSetNote(v, cmd); break;
            case 0x1a: stop = macCmd_LastNote(v, cmd); break;
            case 0x1b: stop = macCmd_Portamento(v, cmd); break;
            case 0x1c: stop = macCmd_Vibrato(v, cmd); break;
            case 0x1d: stop = macCmd_PitchSweep(v, cmd, 0); break;
            case 0x1e: stop = macCmd_PitchSweep(v, cmd, 1); break;
            case 0x1f: stop = macCmd_SetPitch(v, cmd); break;
            case 0x28: stop = mcmdTrapKeyOff(v, cmd); break;
            case 0x29: stop = mcmdUntrapKeyOff(v, cmd); break;
            case 0x30: stop = mcmdAddAgeCount(v, cmd); break;
            case 0x31: stop = mcmdSetAgeCount(v, cmd); break;
            case 0x32: stop = mcmdSendFlag(v, cmd); break;
            case 0x33: stop = mcmdPitchWheelRange(v, cmd); break;
            case 0x34: stop = macCmd_Op34(v, cmd); break;
            case 0x35: stop = macCmd_PitchWheelUpdate(v, cmd); break;
            case 0x36: stop = mcmdSetPriority(v, cmd); break;
            case 0x37: stop = mcmdAddPriority(v, cmd); break;
            case 0x38: stop = mcmdAgeCntSpeed(v, cmd); break;
            case 0x40: stop = macCmd_VolSelect(v, cmd); break;
            case 0x41: stop = macCmd_PanSelect(v, cmd); break;
            case 0x42: stop = macCmd_PitchWheelSelect(v, cmd); break;
            case 0x43: stop = macCmd_ModWheelSelect(v, cmd); break;
            case 0x44: stop = macCmd_PedalSelect(v, cmd); break;
            case 0x45: stop = macCmd_PortamentoSelect(v, cmd); break;
            case 0x46: stop = macCmd_ReverbSelect(v, cmd); break;
            case 0x50: stop = macCmd_SetupLfo(v, cmd); break;
            default: stop = 0; break;
            }
        } while (stop == 0);
    } else {
        if ((v->flags & 4) && !(v->flags & 0x4000000) && (v->flags & 8)) {
            v->flags &= ~4u;
            v->waitTime = 0;
        }
        if ((v->flags & 0x80000) && !hwIsActive((u8)v->vid)) {
            v->flags &= ~0x80000u;
            v->waitTime = 0;
        }
        if (v->waitTime != 0xffff) {
            v->waitTime -= g_synthDeltaTime;
            if ((s32)v->waitTime < 0) v->waitTime = 0;
        }
    }
}
RE_HOOK(0x0059257C, macHandle);

// ---- per-update voice processing ----

#define g_synthVolGroups     ((SYNTH_VOLGROUP*)RE_ADDR(0x007D7E80))
#define g_synthStudioVolume  RE_ARRAY(0x007CEC00, u8)
#define g_sndMonoOutput      RE_GLOBAL(0x007D1660, u8)

s16  __fastcall sndSin(u16 angle);
void __fastcall hwStart(u8 v, u8 studio);
void __fastcall hw_ClearAdsrState(u8 v);
void __cdecl    hwSetPriority(void);
void __fastcall hwSetPitch(u8 v, u16 pitch);
void __fastcall hwSetVolume(u8 v, u32 vol, u32 pan, u32 span, u32 reverb);
u32  __cdecl    hwFreqShiftUpSemis(u16 freq, s32 semis);
u32  __cdecl    hwFreqShiftDownSemis(u16 freq, s32 semis);
void __cdecl    hwFreqBendUp(u16 bend, u32* outLo, u32* outHi, u16 freq);
void __cdecl    hwFreqBendDown(u16 bend, u32* outLo, u32* outHi, u16 freq);

static s32 ClampPan(s32 v) { return v < 0 ? 0 : (v > 0x7f0000 ? 0x7f0000 : v); }

// 005914b1: for every voice: run its macro, LFOs, vibrato and pitch sweeps, controller flags (pedal,
// portamento), deferred start / key-off, age, pan and volume slides; then work out the final pitch
// (portamento, pitch wheel, vibrato, sweep, doppler) and volume/pan/surround/reverb (voice volume times
// two group volumes, the master group, the studio volume and the MIDI controllers) and hand them to the
// hardware layer. Finally step the 32 volume groups.
void __cdecl synthHandleVoices(void)
{
    for (s32 i = 0; i < (s32)g_synthNumVoices; i++) {
        SYNTH_VOICE* v = &g_synthVoice[i];
        if (v->macStart != NULL) macHandle(v);
        if (v->blocked) continue;

        for (s32 k = 0; k < 2; k++) {
            if (v->lfo[k].period != 0) {
                v->lfo[k].time += g_synthDeltaTime;
                v->lfo[k].value = sndSin((u16)(((v->lfo[k].time % v->lfo[k].period) << 4) / (v->lfo[k].period >> 8)));
            }
        }
        if (v->flags & 0x2000) {
            v->vibTime += g_synthDeltaTime;
            v->vibOffset = sndSin((u16)(((v->vibTime % v->vibPeriod) << 4) / (v->vibPeriod >> 8)));
        }
        for (s32 k = 0; k < 2; k++) {
            if (v->sweepCnt[k] != 0) {
                v->sweepReload[k]--;
                if (v->sweepReload[k] == 0) {
                    v->sweepReload[k] = v->sweepCnt[k];
                    v->sweepCur[k] = 0;
                } else {
                    v->sweepCur[k] += v->sweepAdd[k];
                }
            }
        }
        if (v->midiChan == 0xff) {
            v->flags &= 0xfbffffff;
        } else if (inpGetPedal(v) < 0x1f81) {
            v->flags &= 0xfbffffff;
        } else {
            v->flags |= 0x4000000;
        }
        if (!(v->flags & 0x1000) && !(v->flags & 0x10) && v->midiChan != 0xff) {
            if (inpGetPortamento(v) < 0x1f81) {
                v->flags &= 0xfffff7ff;
                inpSetMidiPortaFlag(v->midiChan, v->midiSet, 0);
            } else {
                if (!(v->flags & 0x800)) mac_StartPortamento(v);
                v->flags |= 0x800;
            }
        }
        if (v->flags & 0x20) {
            v->flags &= 0xffffffdf;
            v->flags |= 0x10;
            hwStart((u8)i, (u8)(i * 0x17c));
        }
        if ((v->flags & 0x80) && !(v->flags & 0x4000000)) {
            v->flags &= 0xffffff6f;
            hw_ClearAdsrState((u8)i);
        }
        if (v->flags & 0x40000) {
            v->flags &= 0xfffbffff;
            hwSetPriority();
        }
        if (v->age != 0) v->age -= (u32)v->ageSpeed * g_synthDeltaTime;
        if (v->flags & 0x8000) {
            v->pan = v->panTarget - (v->panTime >> 8) * v->panStep;
            if ((s32)v->pan < 0) v->pan = 0;
            if (v->pan > 0x7f0000) v->pan = 0x7f0000;
            v->panTime -= g_synthDeltaTime;
            if (v->panTime == 0) {
                v->flags &= 0xffff7fff;
                v->pan = v->panTarget;
            }
        }

        // pitch
        u32 pitch = synthGetPortamentoPitch(v);
        s32 wheel = 0x2000;
        s32 bend = 0;
        if (!(v->flags & 0x20010)) {
            wheel = v->curPitchWheel;
            bend = 1;
        } else if (v->midiChan != 0xff) {
            wheel = inpGetPitchBend(v);
            v->curPitchWheel = (u16)wheel;
            bend = 1;
        }
        if (bend && wheel != 0x2000) {
            s32 d = wheel - 0x2000;
            u32 lo, hi;
            if (d < 0) {
                s32 scaled = -d * v->pbUpRange;
                s32 frac = scaled & 0x7f;
                hwFreqBendDown((u16)(scaled >> 7), &lo, &hi, (u16)(pitch >> 16));
                pitch = lo - (((lo - hi) * (u32)frac) >> 7);
            } else {
                s32 scaled = d * v->pbDownRange;
                s32 frac = scaled & 0x7f;
                hwFreqBendUp((u16)(scaled >> 7), &lo, &hi, (u16)(pitch >> 16));
                pitch = lo + (((hi - lo) * (u32)frac) >> 7);
            }
            if ((s32)pitch < 0) pitch = 0;
            else if (pitch <= 0xffff) pitch <<= 16;
            else pitch = 0xffff0000;
        }
        if (v->flags & 0x2000) {
            u16 freq = (u16)(pitch >> 16);
            s32 prod;
            s32 n;
            if (v->vibOffset < 0) {
                n = (s32)(hwFreqShiftDownSemis(freq, v->vibKeyRange) & 0xffff);
                if (v->vibCentRange != 0) {
                    s32 det = (s32)(hwFreqDetuneDown((u16)n) & 0xffff);
                    n = n - (s32)(v->vibCentRange * (u32)(n - det)) / 100;
                }
                prod = v->vibOffset * (s32)((pitch >> 16) - (u32)n);
            } else {
                n = (s32)(hwFreqShiftUpSemis(freq, v->vibKeyRange) & 0xffff);
                if (v->vibCentRange != 0) {
                    s32 up = (s32)(hwFreqDetuneUp((u16)n) & 0xffff);
                    n = n + ((up - n) * (s32)v->vibCentRange) / 100;
                }
                prod = v->vibOffset * (n - (s32)(pitch >> 16));
            }
            s32 vib = prod >> 12;
            s32 depth;
            if ((v->flags & 0x4000) && v->midiChan != 0xff) depth = (s32)inpGetModulation(v) >> 7;
            else depth = 0x40;
            s32 sum = (s32)(pitch >> 16) + (vib >> 6) * depth;
            if (sum > 0x7fff) pitch = 0x7fff0000;
            else if (sum >= 0) pitch += (u32)((vib << 10) * depth);
            else pitch = 0;
        }
        pitch += (u32)(v->sweepCur[0] + v->sweepCur[1]);
        if (v->midiChan != 0xff) pitch = ((pitch >> 16) * inpGetDoppler(v)) >> 13;
        else pitch = pitch >> 16;
        hwSetPitch((u8)i, (u16)pitch);

        // volume
        if (v->flags & 0x10000) {
            v->volume = v->envTarget - (v->envTime >> 8) * (u32)v->envStep;
            if ((s32)v->volume < 0) v->volume = 0;
            if ((s32)v->volume > 0x7f0000) v->volume = 0x7f0000;
            v->envTime -= g_synthDeltaTime;
            if ((s32)v->envTime <= 0) {
                v->flags &= 0xfffeffff;
                v->volume = v->envTarget;
            }
        }
        s32 pan = (s32)v->pan;
        u8 midiChan = v->midiChan;
        s32 vol = (s32)v->volume;
        vol = (vol >> 7) * (g_synthVolGroups[v->vGroup].volume2 >> 16);
        vol = (vol >> 7) * (g_synthVolGroups[v->vGroup].volume >> 16);
        vol = (vol >> 7) * (g_synthVolGroups[(v->isFX != 0) + 0x15].volume >> 16);
        if (v->trackId != 0xff) vol = (vol >> 7) * g_synthStudioVolume[v->trackId];
        s32 span;
        if (midiChan != 0xff) {
            vol = (vol >> 7) * ((s32)inpGetVolume(v) >> 7);
            if (pan != 0x800000) pan = ClampPan(pan + (((s32)inpGetPanning(v) >> 7) - 0x40) * 0x10000);
            span = (s32)inpGetSurPanning(v) << 9;
            if (span > 0x7f0000) span = 0x7f0000;
        } else {
            span = 0;
        }
        if (g_sndMonoOutput) {
            pan = 0x400000;
            span = 0;
        }
        s32 reverb;
        if (midiChan != 0xff) {
            reverb = (((s32)inpGetReverb(v) >> 7) * vol) >> 7;
            if (reverb > 0x7f0000) reverb = 0x7f0000;
        } else {
            reverb = 0;
        }
        v->outVolume = (u16)(vol >> 8);
        hwSetVolume((u8)i, (u32)vol, (u32)pan, (u32)span, (u32)reverb);
    }

    for (s32 i = 0; i < 0x20; i++) {
        SYNTH_VOLGROUP* g = &g_synthVolGroups[i];
        if (g->time != 0) {
            g->volume = g->target - (g->time >> 8) * g->step;
            if (g->volume < 0) g->volume = 0;
            g->time -= (s32)g_synthDeltaTime;
            if (g->time <= 0) {
                g->volume = g->target;
                g->time = 0;
                if (g->endAction == 1) seqStop(g->seqId);
                else if (g->endAction == 2) seqPause(g->seqId);
                else if (g->endAction == 3) seqMute(g->seqId, 0, 0);
            }
        }
        if (g->time2 != 0) {
            g->volume2 = g->target2 - (g->time2 >> 8) * g->step2;
            if (g->volume2 < 0) g->volume2 = 0;
            g->time2 -= (s32)g_synthDeltaTime;
            if (g->time2 <= 0) {
                g->volume2 = g->target2;
                g->time2 = 0;
            }
        }
    }
}
RE_HOOK(0x005914B1, synthHandleVoices);
