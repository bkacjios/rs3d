// lib/musyx/seq: sequencer (SNG song player), 00594668-00596985.
// 8 slots (g_seqInstance); every slot has 64 tracks (list of pattern starts), 64 pattern players,
// and note lists. The per-update driver seqHandle runs once per mixed chunk; the handlers it calls
// work on the slot in g_seqCur. Public sndSeq* entry points take the mixer lock; seq* do not.
// Ids: a seqId names a slot via seqAllocId; bit 31 marks the id of a crossfade that has not started
// its second song yet (pendingFade of the slot of the first song).
// Convention: __fastcall (ECX, EDX, rest on the stack, callee pops), handlers are cdecl.
#include "musyx/lib.h"

#define g_sndActive         RE_GLOBAL(0x006E1940, u8)
RE_VAR(0x007C3BC4, SEQ_NOTE *, g_seqNoteFreeList);
RE_VAR_DEF(0x007C3BC4, 0x4, SEQ_NOTE *, g_seqNoteFreeList);
RE_VAR(0x007C3BE0, SEQ_INSTANCE[8], g_seqInstance);
RE_VAR_DEF(0x007C3BE0, 0x77c0, SEQ_INSTANCE[8], g_seqInstance);
#define g_seqCurFadingOut   RE_GLOBAL(0x007CB3A0, u8)
#define g_seqCurSlot        RE_GLOBAL(0x007CB3A4, u32)
RE_VAR(0x007CB3C0, SEQ_NOTE[256], g_seqNotePool);
RE_VAR_DEF(0x007CB3C0, 0x1800, SEQ_NOTE[256], g_seqNotePool);
RE_VAR(0x007CCBC0, SEQ_INSTANCE *, g_seqCur);
RE_VAR_DEF(0x007CCBC0, 0x4, SEQ_INSTANCE *, g_seqCur);
#define g_seqNextId         RE_GLOBAL(0x006E1944, u32)
#define g_hwChunkFrames     RE_GLOBAL(0x007CCBCC, u32)
#define g_synthOutputRate   RE_GLOBAL(0x007DE90C, u32)

RE_FUNC(0x00593097, void, __fastcall, synthVolume, (u8 vol, u16 timeMs, u8 group, u8 endAction, u32 seqId));  // ret 0xc
RE_FUNC(0x00593758, void, __fastcall, synthSetVolGroupType, (u8 group, u8 type));
RE_FUNC(0x00592EB5, s32, __fastcall, synthKillVoicesByVid, (u32 vid));
RE_FUNC(0x00593477, u8, __fastcall, synthIsFadeOutActive, (u8 group));
RE_FUNC(0x0058EA44, s32, __fastcall, synthStartSound,
        (u32 idPrioMax, u8 key, u8 vol, u8 pan, u8 midi, u8 midiSet, u16 step, u16 trackId, u8 vGroup,
         s16 prioOffset));                                                                  // ret 0x20
u32 __fastcall sndSeqPlayEx(u16 sgid, u16 sid, void* arrfile, void* para, u8 irq_call);   // ret 0xc
u32 __fastcall sndSeqPlay(u16 sgid, u16 sid, void* arrfile, void* para);                 // ret 8
void __fastcall seqSetProgram(SEQ_INSTANCE* seq, u8 prog, u8 channel);                   // ret 4

#define LOCKED(call)                    \
    do {                                \
        if (g_sndActive) {              \
            hwDisableIrq();             \
            call;                       \
            hwEnableIrq();              \
        }                               \
    } while (0)

// 005946b1: seqId -> slot index (bit 31 kept), -1 if unknown
u32 __fastcall seqGetPrivateId(u32 seqId)
{
    for (u32 i = 0; i < 8; i++)
        if (g_seqInstance[i].isFree == 0 && g_seqInstance[i].seqId == (seqId & 0x7fffffff))
            return i | (seqId & 0x80000000);
    return 0xffffffff;
}
RE_HOOK(0x005946B1, seqGetPrivateId);

// 00594668: number of times the song looped
u16 __fastcall sndSeqGetLoopCnt(u32 seqId)
{
    if (!g_sndActive) return 0;
    u32 s = seqGetPrivateId(seqId);
    if (s == 0xffffffff || (s & 0x80000000)) return 0;
    return g_seqInstance[s].loopCount;
}
RE_HOOK(0x00594668, sndSeqGetLoopCnt);

// 0059471a
u8 __fastcall sndSeqCheck(u32 seqId)
{
    return g_sndActive && seqGetPrivateId(seqId) != 0xffffffff;
}
RE_HOOK(0x0059471A, sndSeqCheck);

// 0059482b: return the active and released note lists to the free pool
void __fastcall seqFreeNoteLists(SEQ_INSTANCE* seq)
{
    SEQ_NOTE* n = seq->activeNotes;
    if (n) {
        while (n->next) n = n->next;
        if (g_seqNoteFreeList) {
            n->next = g_seqNoteFreeList;
            g_seqNoteFreeList->prev = n;
        }
        g_seqNoteFreeList = seq->activeNotes;
        seq->activeNotes = NULL;
    }
    n = seq->releasedNotes;
    if (n) {
        while (n->next) n = n->next;
        if (g_seqNoteFreeList) {
            n->next = g_seqNoteFreeList;
            g_seqNoteFreeList->prev = n;
        }
        g_seqNoteFreeList = seq->releasedNotes;
        seq->releasedNotes = NULL;
    }
}
RE_HOOK(0x0059482B, seqFreeNoteLists);

// 005948fa: kill the voices of all notes
void __fastcall seqKillNotes(SEQ_INSTANCE* seq)
{
    for (SEQ_NOTE* n = seq->activeNotes; n; n = n->next) synthKillVoicesByVid(n->vid);
    for (SEQ_NOTE* n = seq->releasedNotes; n; n = n->next) synthKillVoicesByVid(n->vid);
}
RE_HOOK(0x005948FA, seqKillNotes);

static void StopNotes(SEQ_INSTANCE* s)
{
    if (s->playing && !s->isFree) {
        s->playing = 0;
        seqKillNotes(s);
        seqFreeNoteLists(s);
    }
}

// 00594746: stop processing and kill the notes; a pending id sets the "start paused" flag
void __fastcall seqPause(u32 seqId)
{
    u32 s = seqGetPrivateId(seqId);
    if (s == 0xffffffff) return;
    if (!(s & 0x80000000)) {
        StopNotes(&g_seqInstance[s]);
    } else {
        SEQ_INSTANCE* p = &g_seqInstance[s & 0x7fffffff];
        if (p->playing && !p->isFree) p->pendingFade.flags |= 8;
    }
}
RE_HOOK(0x00594746, seqPause);

void __fastcall sndSeqPause(u32 seqId) { LOCKED(seqPause(seqId)); }
RE_HOOK(0x00594959, sndSeqPause);

// 00594981: stop and free the slot; a pending id cancels the crossfade's result
void __fastcall seqStop(u32 seqId)
{
    u32 s = seqGetPrivateId(seqId);
    if (s == 0xffffffff) return;
    if (!(s & 0x80000000)) {
        StopNotes(&g_seqInstance[s]);
        g_seqInstance[s].isFree = 1;
    } else {
        SEQ_INSTANCE* p = &g_seqInstance[s & 0x7fffffff];
        if (p->playing && !p->isFree) p->pendingFadeResult = NULL;
    }
}
RE_HOOK(0x00594981, seqStop);

void __fastcall sndSeqStop(u32 seqId) { LOCKED(seqStop(seqId)); }
RE_HOOK(0x00594A6A, sndSeqStop);

// 00594a92
void __cdecl seqStopAll(void)
{
    for (u32 i = 0; i < 8; i++) seqStop(g_seqInstance[i].seqId);
}
RE_HOOK(0x00594A92, seqStopAll);

// 00594ac8: loop flag stored inverted (noLoop)
u8 __fastcall sndSeqLoop(u32 seqId, u8 loop)
{
    if (!g_sndActive) return 0;
    u32 s = seqGetPrivateId(seqId);
    if (s == 0xffffffff || (s & 0x80000000)) return 0;
    g_seqInstance[s].noLoop = 1 - (loop != 0);
    return 1;
}
RE_HOOK(0x00594AC8, sndSeqLoop);

// 00594b24: tempo scale 8.8
void __fastcall seqSpeed(u32 seqId, u16 speed)
{
    u32 s = seqGetPrivateId(seqId);
    if (s == 0xffffffff) return;
    if (!(s & 0x80000000)) g_seqInstance[s].speed = speed;
    else {
        SEQ_INSTANCE* p = &g_seqInstance[s & 0x7fffffff];
        p->pendingFade.flags |= 0x20;
        p->pendingFade.speed2 = speed;
    }
}
RE_HOOK(0x00594B24, seqSpeed);
void __fastcall sndSeqSpeed(u32 seqId, u16 speed) { LOCKED(seqSpeed(seqId, speed)); }
RE_HOOK(0x00594BA8, sndSeqSpeed);

// 00594bd8: resume a paused sequence
void __fastcall seqContinue(u32 seqId)
{
    u32 s = seqGetPrivateId(seqId);
    if (s == 0xffffffff) return;
    if (!(s & 0x80000000)) g_seqInstance[s].playing = 1;
    else g_seqInstance[s & 0x7fffffff].pendingFade.flags &= 0xf7;
}
RE_HOOK(0x00594BD8, seqContinue);
void __fastcall sndSeqContinue(u32 seqId) { LOCKED(seqContinue(seqId)); }
RE_HOOK(0x00594C3E, sndSeqContinue);

// 00594c66: 64-bit track enable mask (bit set = track plays)
void __fastcall seqMute(u32 seqId, u32 mask0, u32 mask1)
{
    u32 s = seqGetPrivateId(seqId);
    if (s == 0xffffffff) return;
    if (!(s & 0x80000000)) {
        g_seqInstance[s].trackEnable[0] = mask0;
        g_seqInstance[s].trackEnable[1] = mask1;
    } else {
        SEQ_INSTANCE* p = &g_seqInstance[s & 0x7fffffff];
        p->pendingFade.flags |= 0x10;
        p->pendingFade.trackMute2[0] = mask0;
        p->pendingFade.trackMute2[1] = mask1;
    }
}
RE_HOOK(0x00594C66, seqMute);
void __fastcall sndSeqMute(u32 seqId, u32 mask0, u32 mask1) { LOCKED(seqMute(seqId, mask0, mask1)); }
RE_HOOK(0x00594D10, sndSeqMute);

// 00594d46: fade the default group of the sequence (end action 0 none, 1 stop, 2 pause, 3 mute)
// and every other track group to `vol`.
void __fastcall seqVolume(u8 vol, u16 timeMs, u32 seqId, u8 endAction)
{
    u32 s = seqGetPrivateId(seqId);
    if (s == 0xffffffff) return;
    if (!(s & 0x80000000)) {
        SEQ_INSTANCE* q = &g_seqInstance[s];
        synthVolume(vol, timeMs, q->defVolGroup, endAction, seqId);
        for (u32 t = 0; t < 0x40; t++)
            if (q->trackVolGroup[t] != q->defVolGroup) synthVolume(vol, timeMs, q->trackVolGroup[t], 0, 0);
    } else {
        SEQ_INSTANCE* p = &g_seqInstance[s & 0x7fffffff];
        switch (endAction & 0xf) {
        case 0: p->pendingFade.volume2 = vol; break;
        case 1: p->pendingFadeResult = NULL; break;
        case 2: p->pendingFade.flags |= 8; p->pendingFade.volume2 = vol; break;
        case 3: p->pendingFade.flags |= 0x80; p->pendingFade.volume2 = vol; break;
        }
    }
}
RE_HOOK(0x00594D46, seqVolume);
void __fastcall sndSeqVolume(u8 vol, u16 timeMs, u32 seqId, u8 endAction) { LOCKED(seqVolume(vol, timeMs, seqId, endAction)); }
RE_HOOK(0x00594EE1, sndSeqVolume);

// 00594f1b: default volume group of a sequence (0x17 + slot)
u8 __fastcall sndSeqGetVolGroup(u32 seqId)
{
    if (!g_sndActive) return 0;
    u32 s = seqGetPrivateId(seqId);
    return s == 0xffffffff ? 0 : g_seqInstance[s].defVolGroup;
}
RE_HOOK(0x00594F1B, sndSeqGetVolGroup);

// 00594f55: per-track volume group (marks the group type 2)
void __fastcall sndSeqAssignTrackVolGroup(u32 seqId, u8 track, u8 group)
{
    if (!g_sndActive) return;
    u32 s = seqGetPrivateId(seqId);
    if (s == 0xffffffff) return;
    g_seqInstance[s].trackVolGroup[track] = group;
    synthSetVolGroupType(group, 2);
}
RE_HOOK(0x00594F55, sndSeqAssignTrackVolGroup);

// 00594fa9: fade out song 1 (stop / pause / mute) and start or continue song 2 with a fade in.
// Flag 4 defers everything to the next CC104 sync event of song 1 (stored in its pendingFade).
// `unlocked` = called from inside the sequencer (lock already held).
void __fastcall seqCrossFade(SND_CROSSFADE* cf, u32* newSeqId, u8 unlocked)
{
    u32 s = seqGetPrivateId(cf->seqId1);
    if (s == 0xffffffff) return;
    if (cf->flags & 4) {
        SEQ_INSTANCE* q = &g_seqInstance[s];
        q->pendingFade = *cf;
        q->pendingFadeActive = 1;
        q->pendingFadeResult = newSeqId;
        q->pendingFade.flags &= 0xfb;
        *newSeqId = cf->seqId1 | 0x80000000;
        return;
    }
    u8 endAct = (cf->flags & 1) ? 2 : ((cf->flags & 0x40) ? 3 : 1);
    if (!unlocked) sndSeqVolume(0, cf->time1, cf->seqId1, endAct);
    else seqVolume(0, cf->time1, cf->seqId1, endAct);
    if (!newSeqId) return;
    if (!(cf->flags & 2)) {
        SND_PLAYPARA para;
        para.flags = 4;
        if (cf->flags & 8) para.flags = 0x14;
        if (cf->flags & 0x20) {
            para.flags |= 2;
            para.speed = cf->speed2;
        }
        if (cf->flags & 0x10) {
            para.flags |= 1;
            para.trackMute[0] = cf->trackMute2[0];
            para.trackMute[1] = cf->trackMute2[1];
        }
        para.volTime = cf->time2;
        para.volume = cf->volume2;
        para.numVolGroups = 0;
        if (!unlocked) {
            *newSeqId = sndSeqPlay(cf->groupId2, cf->songId2, cf->songData2, &para);
            if (*newSeqId != 0xffffffff && (cf->flags & 0x80)) sndSeqMute(*newSeqId, 0, 0);
        } else {
            *newSeqId = sndSeqPlayEx(cf->groupId2, cf->songId2, cf->songData2, &para, 1);
            if (*newSeqId != 0xffffffff && (cf->flags & 0x80)) seqMute(*newSeqId, 0, 0);
        }
    } else {
        if (seqGetPrivateId(cf->seqId2) == 0xffffffff) {
            *newSeqId = 0xffffffff;
            return;
        }
        if (!unlocked) {
            sndSeqContinue(cf->seqId2);
            sndSeqVolume(cf->volume2, cf->time2, cf->seqId2, 0);
            if (cf->flags & 0x10) sndSeqMute(cf->seqId2, cf->trackMute2[0], cf->trackMute2[1]);
            if (cf->flags & 0x20) sndSeqSpeed(cf->seqId2, cf->speed2);
        } else {
            seqContinue(cf->seqId2);
            seqVolume(cf->volume2, cf->time2, cf->seqId2, 0);
            if (cf->flags & 0x10) seqMute(cf->seqId2, cf->trackMute2[0], cf->trackMute2[1]);
            if (cf->flags & 0x20) seqSpeed(cf->seqId2, cf->speed2);
        }
        *newSeqId = cf->seqId2;
    }
}
RE_HOOK(0x00594FA9, seqCrossFade);
void __fastcall sndSeqCrossFade(SND_CROSSFADE* cf, u32* newSeqId) { LOCKED(seqCrossFade(cf, newSeqId, 0)); }
RE_HOOK(0x0059538D, sndSeqCrossFade);

// 005953bf: true if the id is -1 or no longer a pending (bit 31) id
u8 __fastcall sndSeqCrossFadeDone(u32* seqId)
{
    return *seqId == 0xffffffff ? 1 : 1 - ((*seqId & 0x80000000) != 0);
}
RE_HOOK(0x005953BF, sndSeqCrossFadeDone);

// ---------------------------------------------------------------- note lists (slot g_seqCur)

// 0059598d: take a note from the free list, link it into the active list
SEQ_NOTE* __cdecl seqNoteAlloc(void)
{
    SEQ_NOTE* n = g_seqNoteFreeList;
    if (n) {
        g_seqNoteFreeList = n->next;
        if (g_seqNoteFreeList) g_seqNoteFreeList->prev = NULL;
        n->prev = NULL;
        n->next = g_seqCur->activeNotes;
        if (n->next) g_seqCur->activeNotes->prev = n;
        g_seqCur->activeNotes = n;
    }
    return n;
}
RE_HOOK(0x0059598D, seqNoteAlloc);

static void PushFree(SEQ_NOTE* note)
{
    note->next = g_seqNoteFreeList;
    if (g_seqNoteFreeList) g_seqNoteFreeList->prev = note;
    note->prev = NULL;
    g_seqNoteFreeList = note;
}

// 00595a07: unlink from the active list, push on the free list
void __fastcall seqNoteFree(SEQ_NOTE* note)
{
    if (note->next) note->next->prev = note->prev;
    if (note->prev == NULL) g_seqCur->activeNotes = note->next;
    else note->prev->next = note->next;
    PushFree(note);
}
RE_HOOK(0x00595A07, seqNoteFree);

// 00595534: unlink from the released list, push on the free list
void __fastcall seqNoteReleasedToFree(SEQ_NOTE* note)
{
    if (note->next) note->next->prev = note->prev;
    if (note->prev == NULL) g_seqCur->releasedNotes = note->next;
    else note->prev->next = note->next;
    PushFree(note);
}
RE_HOOK(0x00595534, seqNoteReleasedToFree);

// 00595c1c: move a note from the active to the released list
void __fastcall seqNoteActiveToReleased(SEQ_NOTE* note)
{
    if (note->next) note->next->prev = note->prev;
    if (note->prev == NULL) g_seqCur->activeNotes = note->next;
    else note->prev->next = note->next;
    note->next = g_seqCur->releasedNotes;
    if (note->next) g_seqCur->releasedNotes->prev = note;
    note->prev = NULL;
    g_seqCur->releasedNotes = note;
}
RE_HOOK(0x00595C1C, seqNoteActiveToReleased);

// 005954ec: released notes whose voice is gone go back to the pool
void __cdecl seqFreeReleasedNotes(void)
{
    SEQ_NOTE* n = g_seqCur->releasedNotes;
    while (n) {
        SEQ_NOTE* next = n->next;
        if (sndFXCheck(n->vid) == 0xffffffff) seqNoteReleasedToFree(n);
        n = next;
    }
}
RE_HOOK(0x005954EC, seqFreeReleasedNotes);

// 00595a82 / 0059678d: controller 0x82 and CC7 on the current slot's channel set
void __fastcall seqSendCtrl82(u8 value, u8 channel) { inpSetMidiCtrl(0x82, channel, (u8)g_seqCurSlot, value); }
RE_HOOK(0x00595A82, seqSendCtrl82);
void __fastcall seqSetChannelVolume(u8 value, u8 channel) { inpSetMidiCtrl(7, channel, (u8)g_seqCurSlot, value); }
RE_HOOK(0x0059678D, seqSetChannelVolume);

// ---------------------------------------------------------------- per-update handlers

static inline u8 Clamp7(s32 v) { return v < 0x80 ? (u8)(v < 0 ? 0 : v) : 0x7f; }

// 005955af: run the due pattern events of the 64 tracks. Returns nonzero while any pattern is active.
u8 __cdecl seqHandlePatterns(void)
{
    u8 active = 0;
    for (s32 t = 0; t < 0x40; t++) {
        SEQ_PATTERN_STATE* p = &g_seqCur->pattern[t];
        if (p->event) active = 1;
        while (p->event && p->event->tick <= p->tick + g_seqCur->tickLookahead) {
            u8 key = p->event->key, vel = p->event->velocity;
            u8 midi = p->channel;
            if (key == 0xff && vel == 0xff) {
                p->event = NULL;
                continue;
            }
            if ((key & 0x80) && vel == 0) {
                seqSetProgram(g_seqCur, key & 0x7f, midi);
            } else if ((key & 0x80) && vel == 1) {
                seqSendCtrl82(key & 0x7f, midi);
            } else if ((key & 0x80) && (vel & 0x80)) {
                if ((vel & 0x7f) == 0x68) {     // CC104: sync point for a deferred crossfade
                    if (g_seqCur->pendingFadeActive) {
                        seqCrossFade(&g_seqCur->pendingFade, g_seqCur->pendingFadeResult, 1);
                        g_seqCur->pendingFadeActive = 0;
                    }
                } else {
                    inpSetMidiCtrl(vel & 0x7f, midi, (u8)g_seqCurSlot, key & 0x7f);
                }
            } else {
                u8 track = p->track;
                u32 prog = g_seqCur->chanProgram[midi];
                if ((g_seqCur->trackEnable[track >> 5] & (1u << (track & 0x1f))) && prog != 0xffffffff) {
                    u8 k = Clamp7(key + p->transpose);
                    u8 v = Clamp7(vel + p->velocityAdd);
                    SEQ_NOTE* note = seqNoteAlloc();
                    if (note) {
                        u32 vid = synthStartSound(prog, k, v, 0x40, midi, (u8)g_seqCurSlot, 0, track,
                                                  g_seqCur->trackVolGroup[track],
                                                  (s16)-(u16)(g_seqCurFadingOut != 0));
                        if (vid == 0xffffffff) {
                            seqNoteFree(note);
                        } else {
                            note->vid = vid;
                            note->endTick = p->event->tick + p->event->duration;
                            note->frac = p->frac;
                            note->tick = p->tick;
                        }
                    }
                }
            }
            p->event++;
        }
    }
    return active;
}
RE_HOOK(0x005955AF, seqHandlePatterns);

// 00595aa7: add the tick step (16.16) to the 64 pattern clocks
void __cdecl seqAdvancePatternClocks(void)
{
    for (s32 i = 0; i < 0x40; i++) {
        SEQ_PATTERN_STATE* p = &g_seqCur->pattern[i];
        u32 f = p->frac + g_seqCur->tickStepFrac;
        p->frac = f & 0xffff;
        p->tick += ((s32)f >> 16) + g_seqCur->tickStepInt;
    }
}
RE_HOOK(0x00595AA7, seqAdvancePatternClocks);

// 00595b50: advance note clocks; when a note's duration is up send key-off and move it to the
// released list. Returns nonzero while notes were active.
u8 __cdecl seqHandleNoteOffs(void)
{
    if (!g_seqCur->activeNotes) return 0;
    SEQ_NOTE* n = g_seqCur->activeNotes;
    while (n) {
        SEQ_NOTE* next = n->next;
        if ((s32)(n->tick + g_seqCur->tickLookahead) < (s32)n->endTick) {
            u32 f = n->frac + g_seqCur->tickStepFrac;
            n->frac = f & 0xffff;
            n->tick += ((s32)f >> 16) + g_seqCur->tickStepInt;
        } else {
            synthFXKeyOff(n->vid);
            seqNoteActiveToReleased(n);
        }
        n = next;
    }
    return 1;
}
RE_HOOK(0x00595B50, seqHandleNoteOffs);

// 00595ca9 / 00595fcc: delta-coded pitch-wheel / mod-wheel streams -> ctrl 0x80/0x81 and 0x01/0x21.
// Stream: {delta time (1 byte, or 2 with bit 7), delta value (7 or 15 bit signed)}; 0x80 0x00 ends.
static void RunWheel(int mod)
{
    for (s32 t = 0; t < 0x40; t++) {
        SEQ_PATTERN_STATE* p = &g_seqCur->pattern[t];
        u8** stream = mod ? &p->modStream : &p->pitchStream;
        u32* wtick = mod ? &p->modTick : &p->pitchTick;
        u16* value = mod ? &p->modValue : &p->pitchValue;
        if (!*stream) continue;
        for (;;) {
            u8 b1 = (*stream)[0], b2 = (*stream)[1];
            if (b1 == 0x80 && b2 == 0) {
                *stream = NULL;
                break;
            }
            u16 dt;
            s32 len;
            if (!(b1 & 0x80)) { dt = b1; len = 1; }
            else { dt = (u16)((b1 & 0x7f) << 8 | b2); len = 2; }
            u32 nt = *wtick + (mod ? (u32)(s32)(s16)dt : (u32)dt);
            if (p->tick + g_seqCur->tickLookahead < nt) break;
            *stream += len;
            *wtick = nt;
            b1 = (*stream)[0];
            s16 delta;
            if (!(b1 & 0x80)) {
                delta = mod ? (s16)(s8)b1 : (s16)((s16)((s16)(s8)b1 << 9) >> 9);
                *stream += 1;
            } else {
                delta = (s16)((s16)(((b1 & 0x7f) << 8 | (*stream)[1]) << 1) >> 1);
                *stream += 2;
            }
            *value = (u16)(*value + delta);
            inpSetMidiCtrl(mod ? 1 : 0x80, p->channel, (u8)g_seqCurSlot, (u8)(*value >> 7));
            inpSetMidiCtrl(mod ? 0x21 : 0x81, p->channel, (u8)g_seqCurSlot, *value & 0x7f);
        }
    }
}
void __cdecl seqHandlePitchWheel(void) { RunWheel(0); }
RE_HOOK(0x00595CA9, seqHandlePitchWheel);
void __cdecl seqHandleModWheel(void) { RunWheel(1); }
RE_HOOK(0x00595FCC, seqHandleModWheel);

// 005967b2: tick step (16.16 ticks per mixed chunk) = ticks/s * chunk seconds * speed; 384 ticks per beat
void __cdecl seqCalcTickStep(void)
{
    u32 step = ((g_seqCur->bpm * 0x600) / 0xf0) *
               (u32)((s32)(g_hwChunkFrames << 16) / (s32)g_synthOutputRate) * g_seqCur->speed;
    g_seqCur->tickStepFrac = step >> 8 & 0xffff;
    g_seqCur->tickStepInt = step >> 24;
    g_seqCur->tickLookahead = (s32)g_seqCur->tickStepInt >> 1;
}
RE_HOOK(0x005967B2, seqCalcTickStep);

// 00596845: apply the tempo table entries that are due
void __cdecl seqHandleTempo(void)
{
    while (g_seqCur->tempoCur->tick != 0xffffffff &&
           g_seqCur->tempoCur->tick <= g_seqCur->tempoTick + g_seqCur->tickLookahead) {
        g_seqCur->bpm = g_seqCur->tempoCur->bpm;
        synthSetBpm(g_seqCur->bpm, (u8)g_seqCurSlot);
        g_seqCur->tempoCur++;
    }
}
RE_HOOK(0x00596845, seqHandleTempo);

// 005968d4
void __cdecl seqAdvanceTempoClock(void)
{
    u32 f = g_seqCur->tempoFrac + g_seqCur->tickStepFrac;
    g_seqCur->tempoFrac = f & 0xffff;
    g_seqCur->tempoTick += (f >> 16) + g_seqCur->tickStepInt;
}
RE_HOOK(0x005968D4, seqAdvanceTempoClock);

// 0059693b: song loop: rewind the tempo table
void __fastcall seqRestartTempo(u32 time)
{
    g_seqCur->tempoCur = g_seqCur->tempoTable;
    g_seqCur->tempoTick = time;
    g_seqCur->tempoFrac = 0;
    seqHandleTempo();
    seqCalcTickStep();
}
RE_HOOK(0x0059693B, seqRestartTempo);

// 005962d3: walk the 12-byte track entries: start a pattern, loop (0xfffe) or end (0xffff).
// Returns nonzero while any track is running.
u8 __cdecl seqHandleTracks(void)
{
    bool firstLoop = true;
    u8 active = 0;
    for (s32 t = 0; t < 0x40; t++) {
        SEQ_TRACK_STATE* tr = &g_seqCur->track[t];
        if (!tr->cur) continue;
        active = 1;
        bool ended = false;
        while (tr->cur->tick <= tr->tick + g_seqCur->tickLookahead) {
            SNG_TRACK_ENTRY* e = tr->cur;
            SNG_HEADER* song = g_seqCur->song;
            if (e->pattern == 0xfffe) {
                if (g_seqCur->noLoop) { tr->cur = NULL; ended = true; break; }
                u16 index = (u16)((u8)e->transpose | (u8)e->velocityAdd << 8);
                tr->cur = tr->base + index;
                tr->tick = song->loopStartTick;
                tr->frac = 0;
                if (firstLoop) {
                    seqRestartTempo(song->loopStartTick);
                    g_seqCur->loopCount++;
                    firstLoop = false;
                }
            } else if (e->pattern == 0xffff) {
                tr->cur = NULL;
                ended = true;
                break;
            } else {
                u32 off = *(u32*)((u8*)song + song->patternTableOff + e->pattern * 4);
                SEQ_PATTERN_STATE* p = &g_seqCur->pattern[t];
                p->tick = 0;
                p->frac = 0;
                p->event = (SNG_EVENT*)((u8*)song + off + 0xc);
                u32 pw = *(u32*)((u8*)song + off + 4), mw = *(u32*)((u8*)song + off + 8);
                p->pitchStream = pw ? (u8*)song + pw : NULL;
                p->pitchTick = 0;
                p->pitchValue = 0x2000;
                p->modStream = mw ? (u8*)song + mw : NULL;
                p->modTick = 0;
                p->modValue = 0;
                p->channel = *((u8*)song + song->channelMapOff + t);
                p->velocityAdd = e->velocityAdd;
                p->transpose = e->transpose;
                p->track = (u8)t;
                if (e->program != 0xff) seqSetProgram(g_seqCur, e->program, p->channel);
                if (e->volume != 0xff) seqSetChannelVolume(e->volume, p->channel);
                tr->cur++;
            }
        }
        if (ended) continue;
        u32 f = tr->frac + g_seqCur->tickStepFrac;
        tr->frac = f & 0xffff;
        tr->tick += (f >> 16) + g_seqCur->tickStepInt;
    }
    return active;
}
RE_HOOK(0x005962D3, seqHandleTracks);

// 005953e5: per-update driver for the 8 slots; frees the slot when everything has ended
void __cdecl seqHandle(void)
{
    if (g_hwChunkFrames == 0) return;
    for (u32 i = 0; i < 8; i++) {
        if (!g_seqInstance[i].playing) continue;
        g_seqCur = &g_seqInstance[i];
        g_seqCurSlot = i;
        g_seqCurFadingOut = synthIsFadeOutActive(g_seqInstance[i].defVolGroup);
        seqHandleTempo();
        seqCalcTickStep();
        seqAdvanceTempoClock();
        u8 tracks = seqHandleTracks();
        u8 patterns = seqHandlePatterns();
        seqHandlePitchWheel();
        seqHandleModWheel();
        seqAdvancePatternClocks();
        u8 notes = seqHandleNoteOffs();
        seqFreeReleasedNotes();
        if (!tracks && !patterns && !notes) {
            g_seqInstance[i].playing = 0;
            g_seqInstance[i].isFree = 1;
        }
    }
}
RE_HOOK(0x005953E5, seqHandle);

// 005969d1: link the 256 notes of the pool into the free list
void __cdecl seqInitNotePool(void)
{
    SEQ_NOTE* prev = NULL;
    g_seqNoteFreeList = g_seqNotePool;
    for (s32 i = 0; i < 0x100; i++) {
        g_seqNotePool[i].prev = prev;
        if (prev) prev->next = &g_seqNotePool[i];
        prev = &g_seqNotePool[i];
    }
    prev->next = NULL;
}
RE_HOOK(0x005969D1, seqInitNotePool);

// 00596985
void __cdecl seqInit(void)
{
    for (u32 i = 0; i < 8; i++) {
        g_seqInstance[i].playing = 0;
        g_seqInstance[i].isFree = 1;
    }
    seqInitNotePool();
    g_seqNextId = 0;
}
RE_HOOK(0x00596985, seqInit);

// ---- starting songs ----

#define g_synthStudioVolume RE_ARRAY(0x007CEC00, u8)
RE_VAR(0x007C3B80, u8*[16], g_groupStack);
#define g_groupStackDepth   RE_GLOBAL(0x007C3BC0, s16)

// 005945ec: map[prog] = index of the page entry for that program, 0xff = none. The page ends at the
// entry whose program is 0xff.
void __fastcall seqBuildPageMap(u8* map, MUSYX_PAGE_ENTRY* page)
{
    for (u8 i = 0; i < 0x80; i++) map[i] = 0xff;
    u8 idx = 0;
    for (MUSYX_PAGE_ENTRY* e = page; e->program != 0xff; e++) map[e->program] = idx++;
}
RE_HOOK(0x005945EC, seqBuildPageMap);

// 0059441f: give a slot the next free 31-bit sequence id (ids still in use are skipped)
u32 __fastcall seqAllocId(u32 slot)
{
    for (;;) {
        u32 id = g_seqNextId;
        u32 next = (g_seqNextId + 1) & 0x7fffffff;
        for (u32 i = 0; i < 8; i++) {
            if (g_seqInstance[i].isFree == 0 && g_seqInstance[i].seqId == g_seqNextId) {
                id = 0xffffffff;
                break;
            }
        }
        g_seqNextId = next;
        if (id != 0xffffffff) {
            g_seqInstance[slot].seqId = id;
            return id;
        }
    }
}
RE_HOOK(0x0059441F, seqAllocId);

// 005944bc: channel program (drum page for channel 9) as objectId << 16 | priority << 8 | max voices
void __fastcall seqSetProgram(SEQ_INSTANCE* seq, u8 prog, u8 channel)
{
    if (channel == 9) {
        u8 i = seq->drumMap[prog];
        if (i != 0xff)
            seq->chanProgram[9] = (u32)seq->drumPage[i].objectId << 16 | (u32)seq->drumPage[i].priority << 8 |
                                  seq->drumPage[i].maxVoices;
    } else {
        u8 i = seq->normMap[prog];
        if (i != 0xff)
            seq->chanProgram[channel] = (u32)seq->normPage[i].objectId << 16 | (u32)seq->normPage[i].priority << 8 |
                                        seq->normPage[i].maxVoices;
    }
}
RE_HOOK(0x005944BC, seqSetProgram);

// 00593de0: take a free slot of the 8, build the program maps, apply the play parameters, reset the 64
// tracks and tempo, then apply the MIDI setup (programs, volume, pan, reverb, chorus). Returns the new
// seq id or -1 when all slots are in use.
u32 __fastcall seqStartPlay(MUSYX_PAGE_ENTRY* normPage, MUSYX_PAGE_ENTRY* drumPage, MUSYX_MIDISETUP* setup,
                            SNG_HEADER* song, SND_PLAYPARA* para)
{
    u32 slot;
    for (slot = 0; slot < 8 && g_seqInstance[slot].isFree == 0; slot++) {
    }
    if (slot == 8) return 0xffffffff;
    SEQ_INSTANCE* s = &g_seqInstance[slot];
    s->pendingFadeActive = 0;
    s->normPage = normPage;
    s->drumPage = drumPage;
    s->song = song;
    seqBuildPageMap(s->normMap, s->normPage);
    seqBuildPageMap(s->drumMap, s->drumPage);
    u8 set = (u8)slot;
    s->defVolGroup = set + 0x17;
    for (s32 i = 0; i < 0x40; i++) s->trackVolGroup[i] = s->defVolGroup;
    if (para == NULL) {
        s->trackEnable[0] = 0xffffffff;
        s->trackEnable[1] = 0xffffffff;
        s->speed = 0x100;
    } else {
        if (para->flags & 1) {
            s->trackEnable[0] = para->trackMute[0];
            s->trackEnable[1] = para->trackMute[1];
        } else {
            s->trackEnable[0] = 0xffffffff;
            s->trackEnable[1] = 0xffffffff;
        }
        s->speed = (para->flags & 2) ? para->speed : 0x100;
        if (para->flags & 8) {
            for (s32 i = 0; i < para->numTrackGroups; i++) {
                s->trackVolGroup[para->trackGroups[i * 2]] = para->trackGroups[i * 2 + 1];
                synthSetVolGroupType(para->trackGroups[i * 2 + 1], 0);
            }
        }
        if (para->flags & 4) {
            synthVolume(para->volume, para->volTime, s->defVolGroup, 0, 0);
            for (s32 i = 0; i < para->numVolGroups; i++)
                synthVolume(para->volume, para->volTime, para->volGroups[i], 0, 0);
        }
    }
    s->bpm = song->initialTempo;
    synthSetBpm(s->bpm, set);
    s->tempoTable = (SNG_TEMPO_ENTRY*)((u8*)song + song->tempoTableOff);
    s->tempoCur = s->tempoTable;
    s->tempoFrac = 0;
    s->tempoTick = 0;
    s->noLoop = 0;
    u32 tableOff = song->trackTableOff;
    for (s32 i = 0; i < 0x40; i++) {
        g_synthStudioVolume[i] = 0x7f;
        s->track[i].frac = 0;
        s->track[i].tick = 0;
        s->pattern[i].event = NULL;
        s->pattern[i].pitchStream = NULL;
        s->pattern[i].modStream = NULL;
        u32 off = *(u32*)((u8*)song + i * 4 + tableOff);
        if (off == 0) {
            s->track[i].base = NULL;
            s->track[i].cur = NULL;
        } else {
            s->track[i].base = (SNG_TRACK_ENTRY*)((u8*)song + off);
            s->track[i].cur = s->track[i].base;
        }
    }
    s->activeNotes = NULL;
    s->releasedNotes = NULL;
    for (s32 i = 0; i < 0x10; i++) inpResetMidiCtrl((u8)i, set);
    for (s32 i = 0; i < 0x10; i++) s->chanProgram[i] = 0xffffffff;
    MUSYX_PAGE_ENTRY* page = s->normPage;
    u8* map = s->normMap;
    for (s32 pass = 0; pass < 2; pass++) {
        for (s32 i = 0; i < 0x80; i++) {
            u8 idx = map[i];
            if (idx != 0xff && page[idx].defaultChannel != 0xff)
                s->chanProgram[page[idx].defaultChannel] = (u32)page[idx].objectId << 16 |
                                                            (u32)page[idx].priority << 8 | page[idx].maxVoices;
        }
        page = s->drumPage;
        map = s->drumMap;
    }
    if (setup != NULL) {
        for (s32 i = 0; i < 0x10; i++) {
            seqSetProgram(s, setup->channel[i].program, (u8)i);
            inpSetMidiCtrl(7, (u8)i, set, setup->channel[i].volume);
            inpSetMidiCtrl(10, (u8)i, set, setup->channel[i].panning);
            inpSetMidiCtrl(0x5b, (u8)i, set, setup->channel[i].reverb);
            inpSetMidiCtrl(0x5d, (u8)i, set, setup->channel[i].chorus);
        }
    }
    s->loopCount = 0;
    if (para == NULL) s->playing = 1;
    else if (!(para->flags & 0x10)) s->playing = 1;
    u32 id = seqAllocId(slot);
    s->isFree = 0;
    return id;
}
RE_HOOK(0x00593DE0, seqStartPlay);

// 0059710b: find the song group sgid among the pushed groups, the MIDI setup of song sid inside it, and
// start it. Locks the mixer unless irq_call.
u32 __fastcall sndSeqPlayEx(u16 sgid, u16 sid, void* arrfile, void* para, u8 irq_call)
{
    if (!g_sndActive) return 0xffffffff;
    for (s32 i = 0; i < g_groupStackDepth; i++) {
        const MUSYX_GROUP_HEADER* g = (const MUSYX_GROUP_HEADER*)g_groupStack[i];
        u8* base = (u8*)&g->macroIdsOff;    // the offsets count from here
        if (g->groupId != sgid) continue;
        if (g->type == 0) {
            MUSYX_PAGE_ENTRY* norm = (MUSYX_PAGE_ENTRY*)(base + (s32)g->pageOrFxOff);
            MUSYX_PAGE_ENTRY* drum = (MUSYX_PAGE_ENTRY*)(base + (s32)g->drumPageOff);
            for (MUSYX_MIDISETUP* m = (MUSYX_MIDISETUP*)(base + (s32)g->midiSetupOff); m->songId != 0xffff; m++) {
                if (m->songId != sid) continue;
                u32 r;
                if (irq_call == 0) {
                    hwDisableIrq();
                    r = seqStartPlay(norm, drum, m, arrfile, para);
                    hwEnableIrq();
                } else {
                    r = seqStartPlay(norm, drum, m, arrfile, para);
                }
                return r;
            }
        }
        return 0xffffffff;
    }
    return 0xffffffff;
}
RE_HOOK(0x0059710B, sndSeqPlayEx);

// 00597258
u32 __fastcall sndSeqPlay(u16 sgid, u16 sid, void* arrfile, void* para) { return sndSeqPlayEx(sgid, sid, arrfile, para, 0); }
RE_HOOK(0x00597258, sndSeqPlay);
