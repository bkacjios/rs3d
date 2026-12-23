// lib/musyx/vid + voice: public voice-id lists, voice allocation, legato (0058d82c-0058e15e),
// and the hand-written pitch helpers of the hw layer (00598b60-00598c7e).
// A "vid" is a public handle: a node in a list sorted by vid whose `root` is the internal id
// (macroId<<16 | key<<8 | voice index) of the first voice of a chain (childVid/parentVid links).
// Convention: __fastcall (ECX, EDX, rest on the stack, callee pops).
#include <math.h>
#include "musyx/lib.h"

#define g_synthVolGroups     ((SYNTH_VOLGROUP*)RE_ADDR(0x007D7E80))
RE_VAR(0x006E1480, VID_LIST *, g_vidRoot);
RE_VAR_DEF(0x006E1480, 0x4, VID_LIST *, g_vidRoot);
RE_VAR(0x006E14A4, VID_LIST *, g_vidFreeList);
RE_VAR_DEF(0x006E14A4, 0x4, VID_LIST *, g_vidFreeList);
#define g_vidCurrentId     RE_GLOBAL(0x006E14AC, u32)
#define g_voiceAllocDisabled RE_GLOBAL(0x006E1924, u8)
#define g_synthMaxSFXVoices  RE_GLOBAL(0x007CCBC8, u8)
#define g_synthMaxMusicVoices RE_GLOBAL(0x007DE910, u8)
#define g_hwOutputRate     RE_GLOBAL(0x006E1B74, u32)
#define g_hwSemitoneUpTab    RE_ARRAY(0x0063F510, u32)   // 2^(i/12) in 1.20
#define g_hwSemitoneDownTab  RE_ARRAY(0x0063F710, u32)   // 2^(-i/12)
#define g_hwBendUpTab        RE_ARRAY(0x0063F910, u32)   // 2^(i/768), 0x301 entries
#define g_hwBendDownTab      RE_ARRAY(0x00640514, u32)   // 2^(-i/768)

// 0058da64: post-increment of the counter, skipping -1
u32 __cdecl vidGetNext(void)
{
    u32 id;
    do id = g_vidCurrentId++; while (id == 0xffffffff);
    return id;
}
RE_HOOK(0x0058DA64, vidGetNext);

// 0058dabb: search the sorted list
VID_LIST* __fastcall vidFind(u32 vid)
{
    for (VID_LIST* n = g_vidRoot; n; n = n->next) {
        if (n->vid == vid) return n;
        if (vid < n->vid) return NULL;
    }
    return NULL;
}
RE_HOOK(0x0058DABB, vidFind);

// 0058da8c: public vid -> internal id of the root voice, or -1
u32 __fastcall vidGetInternalId(u32 vid)
{
    if (vid == 0xffffffff) return 0xffffffff;
    VID_LIST* n = vidFind(vid);
    return n ? n->root : 0xffffffff;
}
RE_HOOK(0x0058DA8C, vidGetInternalId);

// 0058d82c: unlink a voice from its vid chain; the public node goes to the next voice of the
// chain, or back to the free list when the chain is empty.
void __fastcall vidRemoveVoiceReferences(SYNTH_VOICE* sv)
{
    if (sv->vid == 0xffffffff) return;
    if (sv->parentVid == 0xffffffff) {
        VID_LIST* n = sv->vidList;
        if (sv->childVid == 0xffffffff) {
            if (n->prev == NULL) g_vidRoot = n->next;
            else n->prev->next = n->next;
            if (n->next != NULL) n->next->prev = n->prev;
            n->next = g_vidFreeList;
            if (g_vidFreeList != NULL) g_vidFreeList->prev = n;
            n->prev = NULL;
            g_vidFreeList = n;
        } else {
            n->root = sv->childVid;
            g_synthVoice[sv->childVid & 0xff].parentVid = 0xffffffff;
            g_synthVoice[sv->childVid & 0xff].vidList = n;
        }
    } else {
        g_synthVoice[sv->parentVid & 0xff].childVid = sv->childVid;
        if (sv->childVid != 0xffffffff) g_synthVoice[sv->childVid & 0xff].parentVid = sv->parentVid;
    }
}
RE_HOOK(0x0058D82C, vidRemoveVoiceReferences);

// 0058d978: allocate a public node (kept sorted by vid) for this voice; returns the new public vid
// or -1 when the node pool is empty.
u32 __fastcall vidMakeRoot(SYNTH_VOICE* sv)
{
    u32 id = vidGetNext();
    VID_LIST* prev = NULL;
    VID_LIST* cur;
    VID_LIST* node;
    for (cur = g_vidRoot; (node = g_vidFreeList, cur != NULL && cur->vid <= id); cur = cur->next) {
        if (cur->vid == id) id = vidGetNext();
        prev = cur;
    }
    if (g_vidFreeList == NULL) return 0xffffffff;
    g_vidFreeList = g_vidFreeList->next;
    if (g_vidFreeList != NULL) g_vidFreeList->prev = NULL;
    if (prev == NULL) g_vidRoot = node;
    else prev->next = node;
    node->prev = prev;
    node->next = cur;
    if (cur != NULL) cur->prev = node;
    node->vid = id;
    node->root = sv->vid;
    sv->vidList = node;
    return id;
}
RE_HOOK(0x0058D978, vidMakeRoot);

// 0058db01: pick a voice for a new sound, or -1. Enforces the per-sound limit (maxVoices) and the
// music / sfx pool limits, stealing the lowest priority, then the lowest age.
s32 __fastcall voiceAllocate(u8 prio, u8 maxVoices, s16 allocId, u8 isFX)
{
    if (g_voiceAllocDisabled) return -1;
    u32 poolMax = isFX ? g_synthMaxSFXVoices : g_synthMaxMusicVoices;
    if (maxVoices < g_synthNumVoices || poolMax < g_synthNumVoices) {
        s32 sameSound = 0, samePool = 0;
        s32 stealSound = -1, stealPool = -1;
        for (s32 i = 0; i < (s32)g_synthNumVoices; i++) {
            SYNTH_VOICE* v = &g_synthVoice[i];
            if (v->blocked || v->macStart == NULL) continue;
            if (v->isFX == isFX) {
                samePool++;
                if (!(v->flags & 1)) {
                    if (stealPool == -1) stealPool = i;
                    else if (v->prio == g_synthVoice[stealPool].prio) {
                        if (v->age < g_synthVoice[stealPool].age) stealPool = i;
                    } else if (v->prio < g_synthVoice[stealPool].prio) stealPool = i;
                }
            }
            if ((s32)v->allocId == (s32)allocId) {
                sameSound++;
                if (!(v->flags & 1)) {
                    if (stealSound == -1) stealSound = i;
                    else if (v->prio == g_synthVoice[stealSound].prio) {
                        if (v->age < g_synthVoice[stealSound].age) stealSound = i;
                    } else if (v->prio < g_synthVoice[stealSound].prio) stealSound = i;
                }
            }
        }
        if ((s32)maxVoices <= sameSound)
            return (stealSound == -1 || prio < g_synthVoice[stealSound].prio) ? -1 : stealSound;
        if ((s32)poolMax <= samePool)
            return (stealPool == -1 || prio < g_synthVoice[stealPool].prio) ? -1 : stealPool;
    }
    s32 best = -1;
    for (s32 i = 0; i < (s32)g_synthNumVoices; i++) {
        SYNTH_VOICE* v = &g_synthVoice[i];
        if ((v->flags & 1) || v->blocked) continue;
        if (best == -1) best = i;
        else if (v->prio < g_synthVoice[best].prio) best = i;
        else if (g_synthVoice[best].prio == v->prio && v->age < g_synthVoice[best].age) best = i;
    }
    if (best != -1 && g_synthVoice[best].prio <= prio) return best;
    return -1;
}
RE_HOOK(0x0058DB01, voiceAllocate);

// 0058df10: reserve a voice for external use (streams), killing its macro. `prio` is the
// priority the caller is willing to steal at.
s32 __fastcall voiceBlock(u8 prio)
{
    s32 v = voiceAllocate(prio, 0xff, -1, 1);
    if (v != -1) {
        g_synthVoice[v].blocked = 1;
        vidRemoveVoiceReferences(&g_synthVoice[v]);
        g_synthVoice[v].vid = 0xffffffff;
        if (hwIsActive((u8)v)) hwBreak((u8)v);
        g_synthVoice[v].macStart = NULL;
        g_synthVoice[v].prio = 0;
    }
    return v;
}
RE_HOOK(0x0058DF10, voiceBlock);

// 0058dfae
void __fastcall voiceUnblock(s32 voice)
{
    if (voice == -1) return;
    if (hwIsActive((u8)voice)) hwBreak((u8)voice);
    g_synthVoice[voice].blocked = 0;
}
RE_HOOK(0x0058DFAE, voiceUnblock);

// 0058dfe8: while portamento (flag 0x800) runs, lerp portStartPitch -> curPitch over portDuration.
u32 __fastcall synthGetPortamentoPitch(SYNTH_VOICE* sv)
{
    if (!(sv->flags & 0x800) || sv->portTime >= sv->portDuration) return sv->curPitch;
    u32 t = (sv->portTime << 8) / (sv->portDuration >> 8);
    u32 pitch = t * (sv->curPitch >> 16) + (0x10000 - t) * (sv->portStartPitch >> 16);
    sv->portTime += g_synthDeltaTime;
    return pitch;
}
RE_HOOK(0x0058DFE8, synthGetPortamentoPitch);

// 0058e098: outVolume of the root voice of a public vid, 0 if the voice is gone or not yet started
u16 __fastcall synthGetVoiceVolume(u32 vid)
{
    u32 id = vidGetInternalId(vid);
    if (id == 0xffffffff || g_synthVoice[id & 0xff].vid != id || (g_synthVoice[id & 0xff].flags & 2)) return 0;
    return g_synthVoice[id & 0xff].outVolume;
}
RE_HOOK(0x0058E098, synthGetVoiceVolume);

// 0058e15e: retune every legato-capable voice of the channel to `key`, restart the portamento
// slide and relink them into one new vid chain. Returns the new public vid or -1.
// Quirk kept: the last-note update after the loop reads midiSet from g_synthVoice[numVoices]
// (one past the used voices) instead of using the midiSet argument.
s32 __fastcall synthLegatoRetune(u8 key, u8 midi, u8 midiSet)
{
    u32 newVid = 0xffffffff;
    u32 prevId = 0;
    u32 i;
    for (i = 0; i < g_synthNumVoices; i++) {
        SYNTH_VOICE* v = &g_synthVoice[i];
        if (v->midiChan == midi && v->midiSet == midiSet && (v->flags & 0x10) &&
            (!(v->flags & 8) || (v->flags & 0x4000000))) {
            if (!hwIsActive((u8)i)) continue;
            v->portStartPitch = synthGetPortamentoPitch(v);
            v->lastNote = (u8)v->curNote;
            v->curNote = key;
            v->portTime = 0;
            v->curPitch = hwCalcPitchFromKey((u8)v->curNote, v->sampleInfo) << 16;
            vidRemoveVoiceReferences(v);
            if (newVid == 0xffffffff) {
                v->childVid = 0xffffffff;
                v->parentVid = 0xffffffff;
                newVid = vidMakeRoot(v);
                prevId = v->vid;
            } else {
                g_synthVoice[prevId & 0xff].childVid = v->vid;
                v->parentVid = prevId;
                prevId = v->vid;
            }
        }
    }
#ifdef RE_STANDALONE
    // past the last of the 64 voices the original finds the volume groups there: the top byte of the second one's time2
    if (newVid != 0xffffffff)
        inpSetMidiLastNote(midi, i < 64 ? g_synthVoice[i].midiSet : (u8)((u32)g_synthVolGroups[1].time2 >> 24), key);
#else
    if (newVid != 0xffffffff) inpSetMidiLastNote(midi, g_synthVoice[i].midiSet, key);
#endif
    return (s32)newVid;
}
RE_HOOK(0x0058E15E, synthLegatoRetune);

// 0058e100: if the channel's portamento flag is set, retune the running voices instead of
// starting a new one; -1 when the caller must start a voice.
s32 __fastcall synthTryLegato(u8 key, u8 midi, u8 midiSet)
{
    if (midi == 0xff || inpGetMidiPortaFlag(midi, midiSet) == 0) return -1;
    s32 r = synthLegatoRetune(key & 0x7f, midi, midiSet);
    return r == -1 ? -1 : r;
}
RE_HOOK(0x0058E100, synthTryLegato);

// ---------------------------------------------------------------- hw pitch helpers (hand asm)

static inline u32 Mul20(u32 a, u32 b) { return (u32)(((uint64_t)a * b) >> 20); }

// 00599249: Hz in 12.20 -> 4.12 ratio at the output rate, rounded, clamped to 0x4000
static u32 FreqToPitch(u32 freq)
{
    u32 q = (u32)(((uint64_t)freq << 13) / g_hwOutputRate);
    q = (q + 1) >> 1;
    return q > 0x4000 ? 0x4000 : q;
}
u32 __cdecl salFpu_FreqToPitch(u32 freq) { return FreqToPitch(freq); }
RE_HOOK(0x00599249, salFpu_FreqToPitch);

// 00598b60: info = baseKey<<24 | rate Hz (0 -> key 64 at 22050 Hz); pitch of `key` as 4.12 ratio
u32 __cdecl hwCalcPitchFromKey(u8 key, u32 info)
{
    if (info == 0) info = 0x40005622;
    u8 base = info >> 24;
    u32 mul = key < base ? g_hwSemitoneDownTab[(u8)(base - key)] : g_hwSemitoneUpTab[(u8)(key - base)];
    return FreqToPitch(Mul20(info & 0xffffff, mul));
}
RE_HOOK(0x00598B60, hwCalcPitchFromKey);

// 00598bbb: freq * 0x10D390 >> 20 (about x1.0516; used for cent detune) [?]
u32 __cdecl hwFreqDetuneUp(u16 freq) { return Mul20(freq, 0x10d390); }
RE_HOOK(0x00598BBB, hwFreqDetuneUp);

// 00598bd2: freq * 2^(-1/12)
u32 __cdecl hwFreqDetuneDown(u16 freq) { return Mul20(freq, 0xf1a1c); }
RE_HOOK(0x00598BD2, hwFreqDetuneDown);

// 00598be9 / 00598c06
u32 __cdecl hwFreqShiftUpSemis(u16 freq, s32 semis) { return Mul20(freq, g_hwSemitoneUpTab[semis]); }
RE_HOOK(0x00598BE9, hwFreqShiftUpSemis);
u32 __cdecl hwFreqShiftDownSemis(u16 freq, s32 semis) { return Mul20(freq, g_hwSemitoneDownTab[semis]); }
RE_HOOK(0x00598C06, hwFreqShiftDownSemis);

// 00598c23 / 00598c7e: bend in 1/768 octave. *outLo = freq*2^(b/768), *outHi = freq*2^((b+1)/768)
// (1.20 table, shifted by the octave); the caller interpolates.
void __cdecl hwFreqBendUp(u16 bend768, u32* outLo, u32* outHi, u16 freq)
{
    u32 oct = bend768 / 0x300, i = bend768 % 0x300;
    *outLo = Mul20(freq, g_hwBendUpTab[i]) << (oct & 0x1f);
    *outHi = Mul20(freq, g_hwBendUpTab[i + 1]) << (oct & 0x1f);
}
RE_HOOK(0x00598C23, hwFreqBendUp);
void __cdecl hwFreqBendDown(u16 bend768, u32* outLo, u32* outHi, u16 freq)
{
    u32 oct = bend768 / 0x300, i = bend768 % 0x300;
    *outLo = Mul20(freq, g_hwBendDownTab[i]) >> (oct & 0x1f);
    *outHi = Mul20(freq, g_hwBendDownTab[i + 1]) >> (oct & 0x1f);
}
RE_HOOK(0x00598C7E, hwFreqBendDown);

// 00598b3f
f32 __cdecl snd_sqrtf(f32 x) { return sqrtf(x); }
RE_HOOK(0x00598B3F, snd_sqrtf);
