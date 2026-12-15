// lib/musyx/start: start a sound. synthStartSound (0058ea44) dispatches on the top bits of the sound id:
// 0 = SoundMacro, 0x4000 = keymap (key -> sound), 0x8000 = layer (several sounds at once, chained).
// macStart (0058e3c4) allocates a voice and points it at the macro. __fastcall: ECX = id|prio|maxVoices
// (macroId << 16 | prio << 8 | max voices), EDX = alloc id (or key for synthStartSound).
#include <stdint.h>
#include "audio/lib.h"

void* __fastcall dataGetKeymap(u16 id);
void* __fastcall dataGetLayer(u16 id, u16* count);

// 0058e3c4: stack args are key (bit7 = started as sound effect), vol, pan, midi, midiSet, step, trackId,
// newVid, vGroup. Returns the internal vid, or the public vid when newVid is set, or -1.
u32 __fastcall macStart(u32 macroIdPrioMax, u16 allocId, u8 key, u8 vol, u8 pan, u8 midi, u8 midiSet, u16 step,
                        u8 trackId, u8 newVid, u8 vGroup)
{
    u8 prio = (u8)(macroIdPrioMax >> 8);
    u8 maxVoices = (u8)macroIdPrioMax;
    u16 id = (u16)(macroIdPrioMax >> 16);
    MAC_CMD* macro = dataGetMacro(id);
    if (macro == NULL) return 0xffffffff;
    s32 vi = voiceAllocate(prio, maxVoices, (s16)allocId, (key & 0x80) != 0);
    if (vi == -1) return 0xffffffff;
    SYNTH_VOICE* sv = &g_synthVoice[vi];
    vidRemoveVoiceReferences(sv);
    sv->flags = (sv->flags & 0x10) | 2;
    if (hwIsActive((u8)vi)) sv->flags |= 1;
    sv->waitTime = 0;
    if (key & 0x80) {
        sv->isFX = 1;
        key &= 0x7f;
        inpResetMidiCtrl((u8)vi, 0xff);
        sv->orgMidiChan = (u8)vi;
        sv->orgMidiSet = 0xff;
    } else {
        sv->isFX = 0;
        sv->orgMidiChan = midi;
        sv->orgMidiSet = midiSet;
    }
    sv->prio = prio;
    sv->macroId = id;
    sv->allocId = allocId;
    sv->age = 0xea600000;
    sv->ageSpeed = 0x10;
    sv->macStart = macro;
    sv->macPC = macro + step;
    sv->orgNote = key;
    sv->curNote = key;
    sv->detune = 0;
    sv->orgVol = vol;
    sv->orgPan = pan;
    sv->orgTrackId = trackId;
    sv->retMacStart = NULL;
    sv->childVid = 0xffffffff;
    sv->parentVid = 0xffffffff;
    sv->orgVGroup = vGroup;
    sv->vid = (u32)id << 16 | (u32)key << 8 | (u32)vi;
    if (newVid) return vidMakeRoot(sv);
    return sv->vid;
}
RE_HOOK(0x0058E3C4, macStart);

static s32 Clamp(s32 v, s32 hi) { return v > hi ? hi : (v < 0 ? 0 : v); }

// 0058e6f4: start every layer entry whose key range contains the key. The voices are chained
// (child/parent vid) under one public vid, which is returned (-1 when nothing started).
// ECX = layer id | prio | max voices, EDX = alloc id.
s32 __fastcall synthStartLayer(u32 layerPrioMax, u16 allocId, u8 key, u8 vol, u8 pan, u8 midi, u8 midiSet,
                               u16 step, u16 trackId, u8 vGroup)
{
    u32 root = 0xffffffff;
    u32 last = 0;
    u16 count;
    LAYER_ENTRY* e = dataGetLayer((u16)(layerPrioMax >> 16), &count);
    if (e == NULL) return (s32)root;
    for (s32 i = 0; i < (s32)count; i++, e++) {
        if (e->id == 0xffff) continue;
        s32 k = key & 0x7f;
        if (e->keyLow > k || e->keyHigh < k) continue;
        u8 newKey = (u8)Clamp(k + e->transpose, 0x7f);
        s32 leg = synthTryLegato(newKey, midi, midiSet);
        if (leg != -1) return leg;
        s32 epan;
        if (e->pan & 0x80) epan = 0x80;
        else epan = Clamp((s32)e->pan - 0x40 + pan, 0x7f);
        u8 evol = (u8)(((u32)vol * e->volume) / 0x7f);
        s32 eprio = Clamp((s32)((layerPrioMax >> 8) & 0xff) + *(s16*)e->pad_06, 0xff);
        u32 sub = (layerPrioMax & 0xff) | (u32)eprio << 8 | (u32)e->id << 16;
        if (e->id & 0xc000) continue;
        u32 v = macStart(sub, allocId, newKey | (key & 0x80), evol, (u8)epan, midi, midiSet, step, (u8)trackId, 0,
                         vGroup);
        if (root == 0xffffffff) {
            if (v != 0xffffffff) {
                root = vidMakeRoot(&g_synthVoice[v & 0xff]);
                last = v;
            }
        } else if (v != 0xffffffff) {
            g_synthVoice[last & 0xff].childVid = v;
            g_synthVoice[v & 0xff].parentVid = last;
            last = v;
        }
    }
    return (s32)root;
}
RE_HOOK(0x0058E6F4, synthStartLayer);

// 0058ea44: ECX = id | prio | max voices, EDX = key (bit7 = effect); prioOffset is added to the priority
s32 __fastcall synthStartSound(u32 idPrioMax, u8 key, u8 vol, u8 pan, u8 midi, u8 midiSet, u16 step, u16 trackId,
                               u8 vGroup, s16 prioOffset)
{
    u16 id = (u16)(idPrioMax >> 16);
    s32 prio = Clamp((s32)((idPrioMax >> 8) & 0xff) + prioOffset, 0xff);
    idPrioMax = (idPrioMax & 0xffff00ff) | (u32)prio << 8;
    switch (id & 0xc000) {
    case 0: {
        s32 leg = synthTryLegato(key, midi, midiSet);
        if (leg != -1) return leg;
        return (s32)macStart(idPrioMax, id, key, vol, pan, midi, midiSet, step, (u8)trackId, 1, vGroup);
    }
    case 0x4000: {
        KEYMAP_ENTRY* km = dataGetKeymap(id);
        if (km == NULL) return -1;
        u8 k = key & 0x7f;
        if (km[k].id == 0xffff) return -1;
        if (km[key].pan & 0x80) pan = 0x80;
        else pan = (u8)Clamp((s32)km[key].pan - 0x40 + pan, 0x7f);
        u8 newKey = (u8)Clamp(k + km[k].transpose, 0x7f);
        prio = Clamp(prio + *(s16*)km[k].pad_04, 0xff);
        idPrioMax = (idPrioMax & 0xff) | (u32)prio << 8 | (u32)km[k].id << 16;
        if (km[k].id & 0xc000)
            return synthStartLayer(idPrioMax, id, newKey | (key & 0x80), vol, pan, midi, midiSet, step, trackId,
                                   vGroup);
        s32 leg = synthTryLegato(newKey, midi, midiSet);
        if (leg != -1) return leg;
        return (s32)macStart(idPrioMax, id, newKey | (key & 0x80), vol, pan, midi, midiSet, step, (u8)trackId, 1,
                             vGroup);
    }
    case 0x8000:
        return synthStartLayer(idPrioMax, id, key, vol, pan, midi, midiSet, step, trackId, vGroup);
    default:
        return -1;
    }
}
RE_HOOK(0x0058EA44, synthStartSound);
