// lib/musyx/inp: MIDI controller store ("input") and controller routing, 0058b9be-0058c6e9.
// Controller values are 7-bit bytes in per-set tables (g_inpMidiCtrl[set][channel][ctrl]); sound
// effects (set 0xff) use one 0x86-byte row per voice (g_inpFXCtrl). inpGetMidiCtrl widens to 14 bit.
// Each synth voice routes up to 4 controllers per destination (volume, pan, ...) through CTRL_DEST.
// Convention: __fastcall (ECX, EDX, rest on the stack, callee pops).
#include "re/hook.h"
#include "musyx/types.h"

#define g_sndRandSeed        RE_GLOBAL(0x0063EC04, u32)
#define g_sndSinTab          RE_ARRAY(0x0063EC08, s16)
#define g_synthTempo         RE_ARRAY(0x006E18E8, u32)
#define g_inpFXCtrl          ((u8(*)[0x86])RE_ADDR(0x007CEC40))
#define g_inpMidiLastNote    ((u8(*)[16])RE_ADDR(0x007D0DC0))
#define g_inpFXPortaFlag     RE_ARRAY(0x007D1680, u8)
#define g_inpMidiPortaFlag   ((u8(*)[16])RE_ADDR(0x007D16C0))
#define g_inpMidiCtrl        ((u8(*)[16][0x86])RE_ADDR(0x007DA3C0))
#define g_inpFXLastNote      RE_ARRAY(0x007DE6C0, u8)

// 0058b9be: LCG, seed *= 0xA8351D63.
u32 __cdecl sndRand(void)
{
    g_sndRandSeed = g_sndRandSeed * 0xA8351D63u;
    return g_sndRandSeed >> 6;
}
RE_HOOK(0x0058B9BE, sndRand);

// 0058b9db: angle 0..0xfff = full circle, quarter-wave table.
s16 __fastcall sndSin(u16 angle)
{
    u32 a = angle & 0xfff;
    if (a < 0x400) return g_sndSinTab[a];
    if (a < 0x800) return g_sndSinTab[0x3ff - (a & 0x3ff)];
    if (a < 0xc00) return (s16)-g_sndSinTab[a & 0x3ff];
    return (s16)-g_sndSinTab[0x3ff - (a & 0x3ff)];
}
RE_HOOK(0x0058B9DB, sndSin);

// 0058ba8f: tempo slot per MIDI set (set 0xff -> slot 8); 384 ticks per beat.
void __fastcall synthSetBpm(u32 bpm, u8 set)
{
    u32 slot = set == 0xff ? 8 : set;
    g_synthTempo[slot] = (bpm * 0x600) / 0xf0;
}
RE_HOOK(0x0058BA8F, synthSetBpm);

// 0058bad4
u32 __fastcall synthGetTicksPerSecond(SYNTH_VOICE* sv)
{
    u32 slot = sv->midiSet == 0xff ? 8 : sv->midiSet;
    return g_synthTempo[slot];
}
RE_HOOK(0x0058BAD4, synthGetTicksPerSecond);

// 0058bb0f
void __fastcall inpSetMidiCtrl(u8 ctrl, u8 channel, u8 set, u8 value)
{
    if (set == 0xff) g_inpFXCtrl[channel][ctrl] = value & 0x7f;
    else g_inpMidiCtrl[set][channel][ctrl] = value & 0x7f;
}
RE_HOOK(0x0058BB0F, inpSetMidiCtrl);

// 0058bb97
void __fastcall inpSetMidiLastNote(u8 channel, u8 set, u8 key)
{
    if (set == 0xff) g_inpFXLastNote[channel] = key;
    else g_inpMidiLastNote[set][channel] = key;
}
RE_HOOK(0x0058BB97, inpSetMidiLastNote);

// 0058bbeb: 0xff = none
u8 __fastcall inpGetMidiLastNote(u8 channel, u8 set)
{
    return set == 0xff ? g_inpFXLastNote[channel] : g_inpMidiLastNote[set][channel];
}
RE_HOOK(0x0058BBEB, inpGetMidiLastNote);

// 0058bc36: per-channel legato/portamento retrigger flag [?]
void __fastcall inpSetMidiPortaFlag(u8 channel, u8 set, u8 value)
{
    if (set == 0xff) g_inpFXPortaFlag[channel] = value;
    else g_inpMidiPortaFlag[set][channel] = value;
}
RE_HOOK(0x0058BC36, inpSetMidiPortaFlag);

// 0058bc8a
u8 __fastcall inpGetMidiPortaFlag(u8 channel, u8 set)
{
    return set == 0xff ? g_inpFXPortaFlag[channel] : g_inpMidiPortaFlag[set][channel];
}
RE_HOOK(0x0058BC8A, inpGetMidiPortaFlag);

// 0058bcd5: zero all 0x86 controllers, then the defaults (volume 127, pan 64, ...).
void __fastcall inpResetMidiCtrl(u8 channel, u8 set)
{
    u8* row = set == 0xff ? g_inpFXCtrl[channel] : g_inpMidiCtrl[set][channel];
    for (u32 i = 0; i < 0x86; i++) row[i] = 0;
    inpSetMidiCtrl(0x07, channel, set, 0x7f);
    inpSetMidiCtrl(0x0a, channel, set, 0x40);
    inpSetMidiCtrl(0x80, channel, set, 0x40);   // pitch bend (LSB/MSB pair 0x80/0x81)
    inpSetMidiCtrl(0x81, channel, set, 0x00);
    inpSetMidiCtrl(0x40, channel, set, 0x00);
    inpSetMidiCtrl(0x41, channel, set, 0x00);
    inpSetMidiCtrl(0x5b, channel, set, 0x00);
    inpSetMidiCtrl(0x83, channel, set, 0x00);
    inpSetMidiCtrl(0x84, channel, set, 0x40);   // doppler
    inpSetMidiCtrl(0x85, channel, set, 0x00);
    inpSetMidiLastNote(channel, set, 0xff);
    inpSetMidiPortaFlag(channel, set, 0);
}
RE_HOOK(0x0058BCD5, inpResetMidiCtrl);

// 0058be30: 14-bit controller value. ctrl < 0x40: MSB|LSB(ctrl+0x20); 0x80/0x81: pitch-bend pair;
// 0x40-0x45: switches (0 / 0x3fff); 0x60-0x65: 0; else value << 7.
u16 __fastcall inpGetMidiCtrl(u8 ctrl, u8 channel, u8 set)
{
    const u8* row = set == 0xff ? g_inpFXCtrl[channel] : g_inpMidiCtrl[set][channel];
    if (ctrl < 0x40) return (u16)(row[ctrl & 0x1f] << 7 | row[(ctrl & 0x1f) + 0x20]);
    if (ctrl == 0x80 || ctrl == 0x81) return (u16)(row[ctrl & 0xfe] << 7 | row[(ctrl & 0xfe) + 1]);
    if (ctrl < 0x46) return row[ctrl] > 0x3f ? 0x3fff : 0;
    if (ctrl < 0x60 || ctrl > 0x65) return (u16)(row[ctrl] << 7);
    return 0;
}
RE_HOOK(0x0058BE30, inpGetMidiCtrl);

static const u8 kDestCtrl[9] = { 7, 10, 0x83, 0x80, 0x84, 1, 0x40, 0x41, 0x5b };

// 0058c191: default routing, one source per destination, scale 1.0.
void __fastcall inpInit(SYNTH_VOICE* sv)
{
    for (int i = 0; i < 9; i++) {
        sv->ctrlDest[i].source[0].midiCtrl = kDestCtrl[i];
        sv->ctrlDest[i].source[0].combine = 0;
        sv->ctrlDest[i].source[0].scale = 0x100;
        sv->ctrlDest[i].numSource = 1;
    }
}
RE_HOOK(0x0058C191, inpInit);

static inline s32 Clamp14s(s32 v) { return v < -0x2000 ? -0x2000 : (v > 0x1fff ? 0x1fff : v); }
static inline u32 Clamp14u(u32 v) { return v > 0x3fff ? 0x3fff : v; }

// 0058c332: combine up to 4 sources (set / add / multiply) with 8.8 scales. Bipolar controllers
// (pitch bend, modulation, pan, LFOs, surround pan, doppler) are centred on 0x2000.
u16 __fastcall inpGetExCtrlValue(SYNTH_VOICE* sv, CTRL_DEST* dest)
{
    u32 result = 0;
    for (u32 i = 0; i < dest->numSource; i++) {
        u8 ctrl = dest->source[i].midiCtrl;
        s32 scale = dest->source[i].scale;
        u8 mode = dest->source[i].combine;
        if (ctrl == 0x80 || ctrl == 0x01 || ctrl == 0x0a || ctrl == 0xa0 || ctrl == 0xa1 || ctrl == 0x83 ||
            ctrl == 0x84) {
            s32 acc = (s32)result - 0x2000;
            s32 in;
            if (ctrl == 0xa0) in = (s32)sv->lfo[0].value << 1;
            else if (ctrl == 0xa1) in = (s32)sv->lfo[1].value << 1;
            else in = (s32)inpGetMidiCtrl(ctrl, sv->midiChan, sv->midiSet) - 0x2000;
            in = Clamp14s((s32)((u32)in * (u32)scale) >> 8);
            if (mode == 0) acc = in;
            else if (mode == 1) acc = Clamp14s(acc + in);
            else if (mode == 2) acc = Clamp14s((acc * in) >> 13);
            result = (u32)(acc + 0x2000);
        } else {
            s32 in = (s32)((u32)inpGetMidiCtrl(ctrl, sv->midiChan, sv->midiSet) * (u32)scale) >> 8;
            if (in > 0x3fff) in = 0x3fff;
            if (mode == 0) result = (u32)in;
            else if (mode == 1) result = Clamp14u(result + (u32)in);
            else if (mode == 2) result = Clamp14u((result * (u32)in) >> 14);
        }
    }
    return (u16)result;
}
RE_HOOK(0x0058C332, inpGetExCtrlValue);

// (the RE_HOOK lines are literal so that tools/progress.py counts them)
#define INP_GETTER(name, idx) \
    u16 __fastcall name(SYNTH_VOICE* sv) { return inpGetExCtrlValue(sv, &sv->ctrlDest[idx]); }

INP_GETTER(inpGetVolume, 0)
RE_HOOK(0x0058C316, inpGetVolume);
INP_GETTER(inpGetPanning, 1)
RE_HOOK(0x0058C625, inpGetPanning);
INP_GETTER(inpGetSurPanning, 2)
RE_HOOK(0x0058C641, inpGetSurPanning);
INP_GETTER(inpGetPitchBend, 3)
RE_HOOK(0x0058C65D, inpGetPitchBend);
INP_GETTER(inpGetDoppler, 4)
RE_HOOK(0x0058C679, inpGetDoppler);
INP_GETTER(inpGetModulation, 5)
RE_HOOK(0x0058C695, inpGetModulation);
INP_GETTER(inpGetPedal, 6)
RE_HOOK(0x0058C6B1, inpGetPedal);
INP_GETTER(inpGetPortamento, 7)
RE_HOOK(0x0058C6CD, inpGetPortamento);
INP_GETTER(inpGetReverb, 8)
RE_HOOK(0x0058C6E9, inpGetReverb);
