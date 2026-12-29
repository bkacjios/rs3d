// lib/musyx/fx: sound-effect API (start, key-off, per-voice controllers), 0058ed9e-0058f878.
// sndFX* are the public, locked entry points; synthFX* do the work without the lock.
// A public vid names a chain of voices (vidGetInternalId -> root, then childVid links); the
// controller setters write the voice's MIDI-like controller row (set orgMidiSet while the voice
// has not started yet, i.e. flag 2 STARTPENDING, else midiSet).
// Convention: __fastcall (ECX, EDX, rest on the stack, callee pops).
#include "musyx/lib.h"


RE_FUNC(0x00593758, void, __fastcall, synthSetVolGroupType, (u8 group, u8 type));
RE_FUNC(0x0058EA44, s32, __fastcall, synthStartSound,
        (u32 idPrioMax, u8 key, u8 vol, u8 pan, u8 midi, u8 midiSet, u16 step, u16 trackId, u8 vGroup,
         s16 prioOffset));                                                                  // ret 0x20

// Set controller `ctrl` (and optionally the second byte of a 14-bit pair) on every live voice of
// the vid chain. Returns 0 if at least one voice was set, -1 otherwise.
static u32 SetCtrlChain(u32 vid, u8 ctrl, u8 value, int pair14, u16 value14)
{
    u32 result = 0xffffffff;
    u32 id = vidGetInternalId(vid);
    while (id != 0xffffffff) {
        SYNTH_VOICE* v = &g_synthVoice[id & 0xff];
        if (v->vid != id) break;
        u8 set = (v->flags & 2) ? v->orgMidiSet : v->midiSet;
        if (pair14) {
            inpSetMidiCtrl(ctrl, (u8)id, set, (u8)(value14 >> 7));
            inpSetMidiCtrl(ctrl + 1, (u8)id, set, value14 & 0x7f);
        } else {
            inpSetMidiCtrl(ctrl, (u8)id, set, value);
            if (ctrl == 1) inpSetMidiCtrl(0x21, (u8)id, set, 0);   // modulation: clear the LSB too
        }
        result = 0;
        id = v->childVid;
    }
    return result;
}

#define FX_LOCKED(name, addr, call)                  \
    {                                                 \
        u32 r = 0xffffffff;                           \
        if (g_sndActive) {                            \
            hwDisableIrq();                           \
            r = call;                                 \
            hwEnableIrq();                            \
        }                                             \
        return r;                                     \
    }

// 0058ed9e: vol/pan 0xff -> defaults of the FX table entry; key bit 7 marks an FX voice.
u32 __fastcall synthFXStart(u16 fxId, u8 vol, u8 pan)
{
    u32 r = 0xffffffff;
    FX_TAB* fx = dataGetFX(fxId);
    if (fx) {
        if (vol == 0xff) vol = fx->volume;
        if (pan == 0xff) pan = fx->panning;
        r = synthStartSound((u32)fx->macro << 16 | (u32)fx->priority << 8 | fx->maxVoices, fx->key | 0x80, vol, pan,
                            0xff, 0xff, 0, 0xff, fx->vGroup, 0);
    }
    return r;
}
RE_HOOK(0x0058ED9E, synthFXStart);

#if defined(RE_ENHANCEMENTS) || defined(RE_SLAVE1)
// Not original: at least n of them may play at once.
void sndFXAtLeastVoices(u16 fxId, u8 n)
{
    if (!g_sndActive) return;
    hwDisableIrq();
    FX_TAB* fx = dataGetFX(fxId);
    if (fx && fx->maxVoices < n) fx->maxVoices = n;
    hwEnableIrq();
}
#endif

u32 __fastcall sndFXStart(u16 fxId, u8 vol, u8 pan) FX_LOCKED(sndFXStart, 0x0058EE59, synthFXStart(fxId, vol, pan))
RE_HOOK(0x0058EE59, sndFXStart);

// 0058ee9c: the vid if still alive, else -1
u32 __fastcall sndFXCheck(u32 vid)
{
    return vidGetInternalId(vid) == 0xffffffff ? 0xffffffff : vid;
}
RE_HOOK(0x0058EE9C, sndFXCheck);

// 0058eebc: vGroup 0xfe -> default group 0x1f
void __fastcall sndFXAssignVolGroup2FX(u16 fxId, u8 vGroup)
{
    if (!g_sndActive) return;
    hwDisableIrq();
    FX_TAB* fx = dataGetFX(fxId);
    if (fx) {
        if (vGroup == 0xfe) fx->vGroup = 0x1f;
        else {
            fx->vGroup = vGroup;
            synthSetVolGroupType(vGroup, 3);
        }
    }
    hwEnableIrq();
}
RE_HOOK(0x0058EEBC, sndFXAssignVolGroup2FX);

// 0058ef1f: pedal (ctrl 0x40), locked
u32 __fastcall sndFXPedal(u32 vid, u8 value) FX_LOCKED(sndFXPedal, 0x0058EF1F, SetCtrlChain(vid, 0x40, value, 0, 0))
RE_HOOK(0x0058EF1F, sndFXPedal);

// 0058f005 / 0058f0cc: pan (ctrl 10)
u32 __fastcall synthFXSetPanning(u32 vid, u8 pan) { return SetCtrlChain(vid, 10, pan, 0, 0); }
RE_HOOK(0x0058F005, synthFXSetPanning);
u32 __fastcall sndFXPanning(u32 vid, u8 pan) FX_LOCKED(sndFXPanning, 0x0058F0CC, synthFXSetPanning(vid, pan))
RE_HOOK(0x0058F0CC, sndFXPanning);

// 0058f109 / 0058f1d0: surround pan (ctrl 0x83)
u32 __fastcall synthFXSetSurPanning(u32 vid, u8 span) { return SetCtrlChain(vid, 0x83, span, 0, 0); }
RE_HOOK(0x0058F109, synthFXSetSurPanning);
u32 __fastcall sndFXSurroundPanning(u32 vid, u8 span) FX_LOCKED(sndFXSurroundPanning, 0x0058F1D0, synthFXSetSurPanning(vid, span))
RE_HOOK(0x0058F1D0, sndFXSurroundPanning);

// 0058f20d / 0058f338: doppler, 14 bit in ctrl 0x84/0x85
u32 __fastcall synthFXSetDoppler(u32 vid, u16 doppler) { return SetCtrlChain(vid, 0x84, 0, 1, doppler); }
RE_HOOK(0x0058F20D, synthFXSetDoppler);
u32 __fastcall sndFXDoppler(u32 vid, u16 doppler) FX_LOCKED(sndFXDoppler, 0x0058F338, synthFXSetDoppler(vid, doppler))
RE_HOOK(0x0058F338, sndFXDoppler);

// 0058f375 / 0058f4a0: pitch bend, 14 bit in ctrl 0x80/0x81
u32 __fastcall synthFXSetPitchBend(u32 vid, u16 pb) { return SetCtrlChain(vid, 0x80, 0, 1, pb); }
RE_HOOK(0x0058F375, synthFXSetPitchBend);
u32 __fastcall sndFXPitchBend(u32 vid, u16 pb) FX_LOCKED(sndFXPitchBend, 0x0058F4A0, synthFXSetPitchBend(vid, pb))
RE_HOOK(0x0058F4A0, sndFXPitchBend);

// 0058f4dd: modulation (ctrl 1, LSB 0x21 cleared), locked
u32 __fastcall sndFXModulation(u32 vid, u8 mod) FX_LOCKED(sndFXModulation, 0x0058F4DD, SetCtrlChain(vid, 1, mod, 0, 0))
RE_HOOK(0x0058F4DD, sndFXModulation);

// 0058f5ff / 0058f6c6: volume (ctrl 7)
u32 __fastcall synthFXSetVolume(u32 vid, u8 vol) { return SetCtrlChain(vid, 7, vol, 0, 0); }
RE_HOOK(0x0058F5FF, synthFXSetVolume);
u32 __fastcall sndFXVolume(u32 vid, u8 vol) FX_LOCKED(sndFXVolume, 0x0058F6C6, synthFXSetVolume(vid, vol))
RE_HOOK(0x0058F6C6, sndFXVolume);

// 0058f703: reverb (ctrl 0x5b), locked
u32 __fastcall sndFXReverb(u32 vid, u8 reverb) FX_LOCKED(sndFXReverb, 0x0058F703, SetCtrlChain(vid, 0x5b, reverb, 0, 0))
RE_HOOK(0x0058F703, sndFXReverb);

// 0058f7e9: set the key-off flag on every voice of the chain (a stale link is skipped, the chain
// walk continues through childVid)
u32 __fastcall synthFXKeyOff(u32 vid)
{
    u32 r = 0xffffffff;
    if (!g_sndActive) return r;
    u32 id = vidGetInternalId(vid);
    while (id != 0xffffffff) {
        SYNTH_VOICE* v = &g_synthVoice[id & 0xff];
        if (v->vid == id) {
            v->flags |= 8;
            r = 0;
        }
        id = v->childVid;
    }
    return r;
}
RE_HOOK(0x0058F7E9, synthFXKeyOff);
u32 __fastcall sndFXKeyOff(u32 vid) FX_LOCKED(sndFXKeyOff, 0x0058F878, synthFXKeyOff(vid))
RE_HOOK(0x0058F878, sndFXKeyOff);
