// main/SongMgr.c: music manager (song table, music boxes, crossfades, song stack).
// Original source path D:\Scoundrel\Code\RoguePC\src\main\SongMgr.c.
//
// Model: the manager always plays one song ("current"). Level music boxes (trigger volumes) and
// jingles ask for a different song; SongMgr_SelectNext decides what plays next ("pending") from a
// small state machine, SongMgr_StartNext performs the switch (plain start, resume of a paused
// song from the 8-entry cache, or a MusyX crossfade). Everything is driven by SongMgr_Update,
// once per frame.
#include "re/hook.h"
#include "main/gsys_decl.h"
#include "main/songmgr.h"
#include "world/level_actors.h"
#include "main/game_flags.h"

#include <stdint.h>
#include <string.h>

typedef SongMgrRequest Req;

typedef struct SongCacheEntry SongCacheEntry;
struct SongCacheEntry {         // g_smCache[8] @ 0064be18: songs paused/muted by a crossfade
    uint32_t key;               // groupId << 16 | songId, -1 = free
    uint32_t seqId;
    uint32_t age;               // StartNext calls since cached
    uint8_t  muted;
    uint8_t  pad0d[3];
};
_Static_assert(sizeof(SongCacheEntry) == 0x10, "SongCacheEntry");

// Music-box parameter block (built by the level loader and by SongMgr_Update's first call).
typedef struct MusicBoxParams MusicBoxParams;
struct MusicBoxParams {
    float    enterDelay;        // +0x00 seconds before the box song starts (0: use loop counting)
    float    choiceDelay;       // +0x04
    uint32_t loops;             // +0x08 loops of the current song before switching (0 = random 1..maxLoops)
    uint32_t maxLoops;          // +0x0c
    uint8_t  pad10[0x10];
    uint16_t enterSong;         // +0x20 0 stop, 1 saved song, n >= 2: g_songTable[n - 2]
    uint16_t fallbackSong;      // +0x22
    uint16_t choiceSong;        // +0x24
    uint16_t unk26;             // +0x26 always 1; not read
    uint16_t fadeIn;            // +0x28 ms
    uint16_t fadeOut;           // +0x2a ms
    uint8_t  pad2c[2];
    uint8_t  pushCurrent;       // +0x2e 1: entering (push the saved song), 0: leaving (pop)
    uint8_t  stopOld;           // +0x2f
    uint8_t  unk30;             // +0x30 1 for entering, 0 for leaving; not read
    uint8_t  interruptLoops;    // +0x31
    uint8_t  startMuted;        // +0x32
    uint8_t  condFlagIndex;     // +0x33 index into the game flag bytes at 0070547f (0 = none)
    uint8_t  condFlagValue;     // +0x34
    uint8_t  condCounterIndex;  // +0x35 index into the script counters at 0070525c (0 = none)
    uint8_t  pad36[2];
    int32_t  condCounterValue;  // +0x38 < 0: fails while counter >= -v; >= 0: fails while counter < v
};
_Static_assert(sizeof(MusicBoxParams) == 0x3C, "MusicBoxParams");

typedef struct CrossFade CrossFade;
enum {  // CrossFade.flags
    CROSSF_PAUSE_OLD = 0x01,    // the old song is paused at the end (else stopped)
    CROSSF_RESUME    = 0x02,    // goes on with the paused seqId2
    CROSSF_WAIT      = 0x04,    // starts when the old song's controller 104 says so (seqCrossFade)
    CROSSF_MUTE_OLD  = 0x40     // the old song plays on muted
};
struct CrossFade {              // SND_CROSSFADE (argument of sndSeqCrossFade)
    uint32_t seqId1;
    uint16_t time1, pad06;
    uint32_t seqId2;            // CROSSF_RESUME: resume this paused sequence
    uint16_t time2, pad0e;
    void*    songData2;
    uint16_t groupId2, songId2;
    uint8_t  volume2, pad19[3];
    uint32_t trackMute2[2];
    uint16_t speed2;
    uint8_t  flags;             // CROSSF_*
    uint8_t  pad27;
};
RE_LAYOUT32(CrossFade, 0x28);

#define g_songTable     RE_ARRAY(0x005FB4D0, SongTableEntry)
#define g_levelSongId   RE_ARRAY(0x005FB600, uint8_t)
#define g_jingleSongs   RE_ARRAY(0x005FB618, int16_t)          // [8]

// ---- song manager state (addresses are the original globals) ----
#define g_smCrossfading     RE_GLOBAL(0x0064BD18, uint8_t)   // crossfade or fade-out in progress; target is g_smNext
#define g_smCacheCount      RE_GLOBAL(0x0064BD1C, uint8_t)
#define g_smChoiceChanged   RE_GLOBAL(0x0064BD20, uint8_t)   // box choice condition flipped
#define g_smStarted         RE_GLOBAL(0x0064BD24, uint8_t)   // level default song started
#define g_smOverride        RE_GLOBAL(0x0064BD28, Req)       // song forced by a script / box
#define g_smBoxEnterDelay   RE_GLOBAL(0x0064BD50, float)
#define g_smBoxChoiceDelay  RE_GLOBAL(0x0064BD54, float)
#define g_smBoxLoops        RE_GLOBAL(0x0064BD68, uint32_t)
#define g_smBoxMaxLoops     RE_GLOBAL(0x0064BD6C, uint32_t)
#define g_smBoxFallbackSong RE_GLOBAL(0x0064BD70, uint16_t)
#define g_smBoxChoiceSong   RE_GLOBAL(0x0064BD72, uint16_t)
#define g_smBoxUnk26        RE_GLOBAL(0x0064BD74, uint16_t)
#define g_smBoxUnk30        RE_GLOBAL(0x0064BD76, uint8_t)
#define g_smBoxInterruptLoops RE_GLOBAL(0x0064BD77, uint8_t)
#define g_smBoxIsEnter      RE_GLOBAL(0x0064BD78, uint8_t)   // 1 entering (pushCurrent), 0 leaving
#define g_smBoxCondFlagIdx  RE_GLOBAL(0x0064BD79, uint8_t)
#define g_smBoxCondFlagVal  RE_GLOBAL(0x0064BD7A, uint8_t)
#define g_smBoxCondCounterIdx RE_GLOBAL(0x0064BD7B, uint8_t)
#define g_smBoxCondCounterVal RE_GLOBAL(0x0064BD7C, int32_t)
#define g_smDelayTimer      RE_GLOBAL(0x0064BD80, float)     // seconds elapsed while g_smDelayActive
#define g_smCondCounterIdx  RE_GLOBAL(0x0064BD84, uint8_t)   // active choice condition (copied from the box)
#define sm_CurrentSong         RE_GLOBAL(0x0064BD88, Req)    // playing song
#define g_smSelectRequest   RE_GLOBAL(0x0064BDAC, uint8_t)   // SelectNext must run (set by jingles, timers, ...)
#define g_smNext            RE_GLOBAL(0x0064BDB0, Req)       // song being started (crossfade target)
#define g_smCondFlagVal     RE_GLOBAL(0x0064BDD4, uint8_t)
#define g_smLoopTarget      RE_GLOBAL(0x0064BDD8, int32_t)   // loop count to reach before switching
#define g_smCondFlagIdx     RE_GLOBAL(0x0064BDDC, uint8_t)
#define g_smJinglePending   RE_GLOBAL(0x0064BDE0, uint8_t)
#define g_smChoiceEnabled   RE_GLOBAL(0x0064BDE4, uint8_t)   // the active box has a choice condition
#define g_smInitial         RE_GLOBAL(0x0064BDE8, Req)       // level start song
#define g_smJingleStarting  RE_GLOBAL(0x0064BE0C, uint8_t)   // crossfading into a jingle
#define g_smChoiceActive    RE_GLOBAL(0x0064BE10, uint8_t)   // choice condition currently true
#define g_smCache           RE_ARRAY(0x0064BE18, SongCacheEntry)
#define g_smOverrideActive  RE_GLOBAL(0x0064BE98, uint8_t)
#define g_smCondCounterVal  RE_GLOBAL(0x0064BE9C, int32_t)
#define g_smLoopCounting    RE_GLOBAL(0x0064BEA0, uint8_t)
#define g_smUnk64bea4       RE_GLOBAL(0x0064BEA4, uint8_t)   // cleared by SongMgr_Reset, never read
#define g_smChoicePrev      RE_GLOBAL(0x0064BEA8, uint8_t)
#define g_smUnk64beac       RE_GLOBAL(0x0064BEAC, uint8_t)   // cleared by SongMgr_Reset, never read
#define g_smSaved           RE_GLOBAL(0x0064BEB0, Req)       // song to return to after a box/jingle
#define g_smJingleEnded     RE_GLOBAL(0x0064BED4, uint8_t)
#define g_smJinglePlaying   RE_GLOBAL(0x0064BED8, uint8_t)
#define g_smUnk64bedc       RE_GLOBAL(0x0064BEDC, uint8_t)   // cleared by SongMgr_Reset, never read
#define g_smJingle          RE_GLOBAL(0x0064BEE0, Req)       // pending jingle request
#define g_smDelayTarget     RE_GLOBAL(0x0064BF04, float)
#define g_smInitBoxEnterDelay RE_GLOBAL(0x0064BF08, float)   // copy of the initial song's box params
#define g_smInitBoxLoops    RE_GLOBAL(0x0064BF20, uint32_t)
#define g_smInitBoxMaxLoops RE_GLOBAL(0x0064BF24, uint32_t)
#define g_smInitBoxFallback RE_GLOBAL(0x0064BF28, uint16_t)
#define g_smInitBoxChoice   RE_GLOBAL(0x0064BF2A, uint16_t)  // default choice song of boxes that give none
#define g_smInitBoxUnk26    RE_GLOBAL(0x0064BF2C, uint16_t)
#define g_smInitBoxUnk30    RE_GLOBAL(0x0064BF2E, uint8_t)
#define g_smInitBoxInterrupt RE_GLOBAL(0x0064BF2F, uint8_t)
#define g_smLoopBase        RE_GLOBAL(0x0064BF38, uint32_t)  // loop count when counting began, -1 = not yet read
#define g_smPlaying         RE_GLOBAL(0x0064BF3C, uint8_t)   // some song has been started
#define g_smStack           RE_ARRAY(0x0064BF40, SongMgrStackEntry)
#define sm_StackPtr        RE_GLOBAL(0x0064C020, uint8_t)
#define g_smStopping        RE_GLOBAL(0x0064C024, uint8_t)   // fading out to silence (songIndex 0)
#define g_smPending         RE_GLOBAL(0x0064C028, Req)       // result of SongMgr_SelectNext
#define g_smBoxEntering     RE_GLOBAL(0x0064C04C, uint8_t)   // a box was just entered/left
#define g_smBoxSong         RE_GLOBAL(0x0064C050, Req)       // song requested by the current music box
#define g_smDelayActive     RE_GLOBAL(0x0064C074, uint8_t)

// MusyX (not decompiled here)
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (uint8_t vol, uint16_t timeMs, uint8_t group));
RE_FUNC(0x00594668, uint16_t, __fastcall, sndSeqGetLoopCnt, (uint32_t seqId));
RE_FUNC(0x0059471A, uint8_t, __fastcall, sndSeqCheck, (uint32_t seqId));
RE_FUNC(0x00594A6A, void, __fastcall, sndSeqStop, (uint32_t seqId));
RE_FUNC(0x00594AC8, uint8_t, __fastcall, sndSeqLoop, (uint32_t seqId, uint8_t loop));
RE_FUNC(0x00594C3E, void, __fastcall, sndSeqContinue, (uint32_t seqId));
RE_FUNC(0x00594D10, void, __fastcall, sndSeqMute, (uint32_t seqId, uint32_t mask0, uint32_t mask1));
RE_FUNC(0x00594EE1, void, __fastcall, sndSeqVolume, (uint8_t vol, uint16_t timeMs, uint32_t seqId, uint8_t endAction));
RE_FUNC(0x0059538D, void, __fastcall, sndSeqCrossFade, (CrossFade* cf, uint32_t* newSeqId));
RE_FUNC(0x005953BF, uint8_t, __fastcall, sndSeqCrossFadeDone, (uint32_t* seqId));
RE_FUNC(0x00597258, uint32_t, __fastcall, sndSeqPlay, (uint16_t groupId, uint16_t songId, void* data, void* para));
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));
RE_FUNC(0x004CBA48, void*, __cdecl, Actor_Find, (const void* name));
RE_FUNC(0x0045D6C0, void*, __cdecl, Audio_GetSongData, (int songId));

static const char kSrc[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\SongMgr.c";

// 0048a6d1: queue a one-shot jingle (volume 0x7f, 100 ms fades) that interrupts the music.
void __cdecl SongMgr_PlayJingleSong(int16_t groupId, uint16_t songId)
{
    g_smJingle.songIndex = 1;
    g_smJingle.groupId = groupId;
    g_smJingle.songId = songId;
    g_smJingle.volume = 0x7F;
    g_smJingle.startMuted = 0;
    g_smJingle.fadeOut = 100;
    g_smJingle.fadeIn = 100;
    g_smJingle.stopOld = 0;
    g_smJingle.muteOld = 0;
    g_smJingle.resumeCached = 0;
    g_smJinglePending = 1;
    g_smSelectRequest = 1;
}
RE_HOOK(0x0048A6D1, SongMgr_PlayJingleSong);

// 0048a737: jingle n in 0..7; group 0x1e for n == 3, else 0x1d.
void __cdecl SongMgr_PlayJingle(int n)
{
    if (n >= 0 && n < 8)
        SongMgr_PlayJingleSong(n == 3 ? 0x1E : 0x1D, g_jingleSongs[n]);
}
RE_HOOK(0x0048A737, SongMgr_PlayJingle);

// 0048a786
uint8_t __cdecl SongMgr_GetCurrentVolume()
{
    return sm_CurrentSong.volume;
}
RE_HOOK(0x0048A786, SongMgr_GetCurrentVolume);

// 0048aa5c: push the saved song on the 8-deep stack.
void __cdecl SongMgr_PushSong()
{
    if (sm_StackPtr >= SM_STACK_SIZE)
        gsys_AssertFail("sm_StackPtr < SM_STACK_SIZE", kSrc, 0x450);
    SongMgrStackEntry* e = &g_smStack[sm_StackPtr];
    e->seqId = g_smSaved.sid;
    e->groupId = g_smSaved.groupId;
    e->songId = g_smSaved.songId;
    e->volume = g_smSaved.volume;
    e->songIndex = g_smSaved.songIndex;
    sm_StackPtr++;
}
RE_HOOK(0x0048AA5C, SongMgr_PushSong);

// 0048ab06: pop the stack into the box song.
void __cdecl SongMgr_PopSong()
{
    if (sm_StackPtr == 0)
        gsys_AssertFail("sm_StackPtr != 0", kSrc, 0x462);
    sm_StackPtr--;
    const SongMgrStackEntry* e = &g_smStack[sm_StackPtr];
    g_smBoxSong.sid = e->seqId;
    g_smBoxSong.groupId = e->groupId;
    g_smBoxSong.songId = e->songId;
    g_smBoxSong.volume = e->volume;
    g_smBoxSong.songIndex = e->songIndex;
}
RE_HOOK(0x0048AB06, SongMgr_PopSong);

// 0048ad25: index in g_songTable. Original bug kept: the scan stops when EITHER the song id
// or the group id matches (the condition uses && where || was intended).
int __cdecl SongMgr_FindSongIndex(int16_t groupId, int16_t songId)
{
    int i = 0;
    while (g_songTable[i].songId != (uint16_t)songId && g_songTable[i].groupId != groupId)
        ++i;
    return i;
}
RE_HOOK(0x0048AD25, SongMgr_FindSongIndex);

// ============================================================================
// Cache of paused/muted songs (8 entries). A crossfade that does not stop the old song parks its
// sequence here so a later request for the same (group, song) can resume it.
// Quirk kept: SongMgr_CacheCurrent never increments g_smCacheCount (only ClearCacheEntry
// decrements it), so EvictOldest, which tests count == 8, rarely fires.
// ============================================================================

// 004896ea
SongCacheEntry* __cdecl SongMgr_FindCached(int16_t groupId, uint16_t songId)
{
    uint32_t key = ((uint32_t)(uint16_t)groupId << 16) | songId;
    for (int i = 0; i < 8; ++i)
        if (g_smCache[i].key == key) return &g_smCache[i];
    return NULL;
}
RE_HOOK(0x004896EA, SongMgr_FindCached);

// 0048973f
void __cdecl SongMgr_AgeCache()
{
    for (int i = 0; i < 8; ++i)
        if (g_smCache[i].key != 0xFFFFFFFF) ++g_smCache[i].age;
}
RE_HOOK(0x0048973F, SongMgr_AgeCache);

// 0048978b: with all 8 entries counted as used, stop the oldest cached sequence and free its entry.
void __cdecl SongMgr_EvictOldest()
{
    if (g_smCacheCount != 8) return;
    int oldest = 0;
    uint32_t oldestAge = 0;
    for (int i = 0; i < 8; ++i)
        if (oldestAge < g_smCache[i].age) {
            oldestAge = g_smCache[i].age;
            oldest = i;
        }
    sndSeqStop(g_smCache[oldest].seqId);
    g_smCache[oldest].key = 0xFFFFFFFF;
}
RE_HOOK(0x0048978B, SongMgr_EvictOldest);

// 00489810: park the current sequence (refresh an entry with the same key, else take a free one).
void __cdecl SongMgr_CacheCurrent(uint8_t muted)
{
    uint32_t key = ((uint32_t)(uint16_t)sm_CurrentSong.groupId << 16) | sm_CurrentSong.songId;
    int slot = -1;
    for (int i = 0; i < 8; ++i)
        if (g_smCache[i].key == key) { slot = i; break; }
    if (slot < 0)
        for (int i = 0; i < 8; ++i)
            if (g_smCache[i].key == 0xFFFFFFFF) { slot = i; break; }
    if (slot < 0) return;
    g_smCache[slot].key = key;
    g_smCache[slot].seqId = sm_CurrentSong.sid;
    g_smCache[slot].muted = muted;
    g_smCache[slot].age = 0;
}
RE_HOOK(0x00489810, SongMgr_CacheCurrent);

// 00489933
void __cdecl SongMgr_ClearCacheEntry(SongCacheEntry* e)
{
    e->key = 0xFFFFFFFF;
    e->seqId = 0;
    e->age = 0;
    --g_smCacheCount;
}
RE_HOOK(0x00489933, SongMgr_ClearCacheEntry);

// 00488b55: clear all state. `full` also forgets the current song and any crossfade.
void __cdecl SongMgr_Reset(uint8_t full)
{
    *(uint32_t*)&g_RadarNearDist = 0x3F38F5C3;          // float 0.7266; only the radar reads it
    g_smUnk64bea4 = 0;
    g_smUnk64bedc = 0;
    g_smUnk64beac = 0;
    if (full) {
        g_smPending.sid = 0xFFFFFFFF;
        sm_CurrentSong.sid = 0xFFFFFFFF;
        g_smCrossfading = 0;
    }
    g_smJinglePlaying = 0;
    g_smPlaying = 0;
    g_smSelectRequest = 0;
    g_smJingleEnded = 0;
    g_smJingleStarting = 0;
    g_smJinglePending = 0;
    g_smBoxEntering = 0;
    g_smOverrideActive = 0;
    g_smCacheCount = 0;
    g_smLoopCounting = 0;
    g_smDelayActive = 0;
    g_smDelayTimer = 0;
    g_smLoopTarget = 0;
    g_smChoiceEnabled = 0;
    g_smChoiceChanged = 0;
    g_smChoicePrev = 0;
    g_smChoiceActive = 0;
    for (int i = 0; i < 8; ++i) {
        g_smCache[i].key = 0xFFFFFFFF;
        g_smCache[i].age = 0;
    }
    sm_StackPtr = 0;
    g_smLoopBase = 0xFFFFFFFF;
}
RE_HOOK(0x00488B55, SongMgr_Reset);

// 00489104: index in g_songTable of the level's default song. No bounds check.
int __cdecl SongMgr_GetLevelSongIndex(int levelId)
{
    int i = 0;
    while (g_songTable[i].songId != (uint16_t)g_levelSongId[levelId]) ++i;
    return i;
}
RE_HOOK(0x00489104, SongMgr_GetLevelSongIndex);

// ============================================================================
// StartNext: perform the switch to g_smNext.
// ============================================================================

// Start g_smNext's song from scratch at its table volume.
static void StartNextSongFresh()
{
    SongMgr_EvictOldest();
    g_smNext.sid = sndSeqPlay((uint16_t)g_smNext.groupId, g_smNext.songId,
                                Audio_GetSongData(g_smNext.songId), NULL);
    sndVolume(g_smNext.volume, 0, 0xFD);
}

// 0048918e
void __cdecl SongMgr_StartNext()
{
    SongMgr_AgeCache();

    if (!g_smPlaying) {
        // Nothing playing yet.
        if (g_smNext.songIndex == 0) {
            sm_CurrentSong = g_smNext;
            sm_CurrentSong.sid = 0xFFFFFFFF;
        } else {
            SongCacheEntry* e = SongMgr_FindCached(g_smNext.groupId, g_smNext.songId);
            if (!e || !sndSeqCheck(e->seqId)) {
                if (e) SongMgr_ClearCacheEntry(e);
                StartNextSongFresh();
            } else {
                // Resume the parked sequence. (Quirk: g_smNext.sid is not updated here.)
                sndSeqContinue(e->seqId);
                sndSeqVolume(g_smNext.volume, g_smNext.fadeIn, e->seqId, 0);
                SongMgr_ClearCacheEntry(e);
            }
            sm_CurrentSong = g_smNext;
            g_smPlaying = 1;
        }
        return;
    }

    if (g_smNext.songIndex == 0) {
        // Fade the current song out to silence and stop it.
        g_smCrossfading = 1;
        g_smStopping = 1;
        g_smNext.sid = 0xFFFFFFFF;
        sndSeqVolume(0, g_smNext.fadeOut, sm_CurrentSong.sid, 1);
        return;
    }

    if (!sndSeqCheck(sm_CurrentSong.sid)) {
        // Current song already ended: plain start, no crossfade.
        SongCacheEntry* e = SongMgr_FindCached(g_smNext.groupId, g_smNext.songId);
        if (g_smNext.resumeCached == 1) {
            if (!e) {
                StartNextSongFresh();
            } else if (!sndSeqCheck(e->seqId)) {
                SongMgr_ClearCacheEntry(e);
                StartNextSongFresh();
            } else {
                if (e->muted == 1) sndSeqMute(e->seqId, 0xFFFFFFFF, 0xFFFFFFFF);
                sndSeqContinue(e->seqId);
                sndSeqVolume(g_smNext.volume, g_smNext.fadeIn, e->seqId, 0);
                g_smNext.sid = e->seqId;
                SongMgr_ClearCacheEntry(e);
            }
        } else {
            if (e) {
                if (sndSeqCheck(e->seqId)) sndSeqStop(e->seqId);
                SongMgr_ClearCacheEntry(e);
            }
            StartNextSongFresh();
        }
        sm_CurrentSong = g_smNext;
        g_smCrossfading = 0;
        g_smStopping = 0;
        return;
    }

    // Crossfade from the playing song to g_smNext.
    uint8_t flags;
    if (!g_smNext.stopOld) flags = g_smNext.muteOld ? CROSSF_MUTE_OLD : CROSSF_PAUSE_OLD;     // keep the old song: muted or paused
    else flags = 0;
    if (g_smNext.startMuted == 1) flags |= CROSSF_WAIT;

    CrossFade cf;
    memset(&cf, 0, sizeof cf);
    SongCacheEntry* e = SongMgr_FindCached(g_smNext.groupId, g_smNext.songId);
    bool useNewSong = true;
    if (g_smNext.resumeCached == 1) {
        if (e && sndSeqCheck(e->seqId)) {
            flags |= CROSSF_RESUME;
            cf.seqId2 = e->seqId;
            if (e->muted == 1) sndSeqMute(e->seqId, 0xFFFFFFFF, 0xFFFFFFFF);
            g_smNext.sid = e->seqId;
            SongMgr_ClearCacheEntry(e);
            useNewSong = false;
        } else if (e) {
            SongMgr_ClearCacheEntry(e);
        }
    } else if (e) {
        sndSeqStop(e->seqId);
        SongMgr_ClearCacheEntry(e);
    }
    if (useNewSong) {
        cf.songData2 = Audio_GetSongData(g_smNext.songId);
        cf.groupId2 = (uint16_t)g_smNext.groupId;
        cf.songId2 = g_smNext.songId;
        SongMgr_EvictOldest();
    }
    if (!g_smNext.stopOld) {
        SongMgr_EvictOldest();
        SongMgr_CacheCurrent(g_smNext.muteOld);
    }
    cf.seqId1 = sm_CurrentSong.sid;
    cf.time1 = g_smNext.fadeOut;
    cf.time2 = g_smNext.fadeIn;
    cf.volume2 = g_smNext.volume;
    g_smCrossfading = 1;
    g_smStopping = 0;
    cf.flags = flags;
    sndSeqCrossFade(&cf, &g_smNext.sid);
}
RE_HOOK(0x0048918E, SongMgr_StartNext);

// 00489141: replay the level's initial song. Returns 0 when the manager never started.
int __cdecl SongMgr_Restart()
{
    if (!g_smStarted) return 0;
    g_smNext = g_smInitial;
    g_smSaved = g_smInitial;
    SongMgr_StartNext();
    g_smInitial.sid = sm_CurrentSong.sid;
    return 1;
}
RE_HOOK(0x00489141, SongMgr_Restart);

// 00489961: stop every cached song and fade the playing one out over timeMs, then reset.
void __cdecl SongMgr_FadeOutAll(float seconds)
{
    for (int i = 0; i < 8; ++i)
        if (g_smCache[i].key != 0xFFFFFFFF) {
            g_smCache[i].key = 0xFFFFFFFF;
            sndSeqStop(g_smCache[i].seqId);
        }
    if (!g_smCrossfading) {
        sndSeqVolume(0, (uint16_t)(int)(seconds * 1000.0f), sm_CurrentSong.sid, 1);
    } else {
        sndSeqStop(sm_CurrentSong.sid);
        sndSeqVolume(0, (uint16_t)(int)(seconds * 1000.0f), g_smNext.sid, 1);
    }
    SongMgr_Reset(1);
}
RE_HOOK(0x00489961, SongMgr_FadeOutAll);

// ============================================================================
// Box choice condition, next-song selection, per-frame update.
// ============================================================================

// 00489da2: the active box's choice condition (a game flag byte equals a value, and/or a script
// counter is on the right side of a threshold).
uint8_t __cdecl SongMgr_CheckChoice()
{
    if (g_smChoiceEnabled != 1) return 0;
    if (g_smCondFlagIdx == 0 && g_smCondCounterIdx == 0) return 0;
    if (g_smCondFlagIdx != 0 && g_ScriptFlags[g_smCondFlagIdx] != g_smCondFlagVal) return 0;
    if (g_smCondCounterIdx != 0) {
        int32_t counter = g_GameCounters[g_smCondCounterIdx];
        if (g_smCondCounterVal < 0 && counter >= -g_smCondCounterVal) return 0;
        if (g_smCondCounterVal >= 0 && counter < g_smCondCounterVal) return 0;
    }
    return 1;
}
RE_HOOK(0x00489DA2, SongMgr_CheckChoice);

// 0048a49a: if the choice condition holds, make the box song the choice song (or the initial
// box's default choice when the box gives none, < 2). Returns 1 when the choice applies.
uint8_t __cdecl SongMgr_TryChoice()
{
    if (SongMgr_CheckChoice() != 1) return 0;
    g_smChoiceActive = 1;
    g_smChoicePrev = 1;
    uint32_t idx = g_smBoxChoiceSong;
    if (idx < 2) idx = g_smInitBoxChoice;
    if (idx == 1) {
        g_smBoxSong = sm_CurrentSong;   // keep playing the current song
    } else {
        g_smBoxSong.songIndex = (uint16_t)idx;
        g_smBoxSong.groupId = g_songTable[(int32_t)idx - 2].groupId;
        g_smBoxSong.songId = g_songTable[(int32_t)idx - 2].songId;
        g_smBoxSong.volume = g_songTable[(int32_t)idx - 2].volume;
        g_smBoxSong.resumeCached = 0;
        g_smBoxSong.stopOld = 0;
        g_smBoxSong.muteOld = 0;
        g_smBoxSong.startMuted = 0;
    }
    return 1;
}
RE_HOOK(0x0048A49A, SongMgr_TryChoice);

// 00489e58: apply the forced song g_smOverride (from SongMgr_QueueBoxSong/ForceBoxSong): drop the
// initial song's cached sequence, rewrite the song stack, and make it pending/saved/initial.
// The stack rewrite is a quirk: every entry gets the initial song's group, and when both initial
// ids are non-zero the override's ids and seqId -1.
void __cdecl SongMgr_ApplyOverride(uint8_t startNow)
{
    SongCacheEntry* c = SongMgr_FindCached(g_smInitial.groupId, g_smInitial.songId);
    if (c) {
        sndSeqStop(c->seqId);
        c->key = 0xFFFFFFFF;
    }
    for (int i = 0; i < 8; ++i) {
        g_smStack[i].groupId = g_smInitial.groupId;
        if (g_smInitial.groupId != 0) {
            g_smStack[i].songId = g_smInitial.songId;
            if (g_smInitial.songId != 0) {
                g_smStack[i].groupId = g_smOverride.groupId;
                g_smStack[i].songId = g_smOverride.songId;
                g_smStack[i].seqId = 0xFFFFFFFF;
            }
        }
    }
    g_smOverrideActive = 0;
    g_smPending = g_smOverride;
    g_smSaved = g_smOverride;
    g_smInitial = g_smOverride;
    g_smSelectRequest = startNow;
}
RE_HOOK(0x00489E58, SongMgr_ApplyOverride);

// Begin counting loops of the song before leaving the box song: loops == 1 means no waiting,
// 0 picks 1..maxLoops at random.
static void BeginLoopCount(int assertLine)
{
    if (g_smBoxLoops == 1) return;
    g_smLoopCounting = 1;
    g_smLoopBase = 0xFFFFFFFF;
    g_smLoopTarget = (int32_t)g_smBoxLoops;
    if (g_smBoxLoops == 0) {
        if (g_smBoxMaxLoops == 0) gsys_AssertFail("sm_BoxInfo.MaxLoops != 0", kSrc, assertLine);
        g_smLoopTarget = crt_rand() % (int)g_smBoxMaxLoops + 1;
    }
}

// 00489f71: decide what plays next (result in g_smPending). Cases, in priority order:
//   jingle requested; a box was entered/left (g_smBoxEntering); the choice condition flipped;
//   the loop count of the box song ran out (fall back); a jingle ended (back to saved/box song).
void __cdecl SongMgr_SelectNext()
{
    if (g_smJinglePending == 1) {
        if (!g_smJinglePlaying && !g_smJingleStarting) {
            g_smPending = g_smJingle;
            g_smJingleStarting = 1;
            g_smJinglePlaying = 0;
            g_smJingleEnded = 0;
            g_smLoopCounting = 0;
            g_smDelayActive = 0;
        }
        g_smJinglePending = 0;
    } else if (!g_smJinglePlaying && !g_smJingleStarting) {
        if (g_smBoxEntering == 1) {
            if (!g_smBoxIsEnter) {
                // Leaving a box.
                if (g_smChoiceActive != 1 || g_smBoxChoiceDelay <= 0.0f) {
                    g_smChoicePrev = 0;
                    g_smChoiceActive = 0;
                    g_smBoxEntering = 0;
                    if (!g_smDelayActive && !g_smLoopCounting) g_smPending = g_smBoxSong;
                } else {
                    g_smDelayActive = 1;
                    g_smLoopCounting = 0;
                    g_smDelayTarget = g_smBoxChoiceDelay;
                    g_smBoxChoiceDelay = 0.0f;
                    g_smDelayTimer = 0;
                    g_smBoxEntering = 0;
                    g_smChoicePrev = 0;
                    g_smChoiceActive = 0;
                }
                g_smChoiceEnabled = 0;
            } else {
                // Entering a box.
                g_smChoicePrev = 0;
                g_smChoiceActive = 0;
                g_smChoiceEnabled = 1;
                g_smCondFlagIdx = g_smBoxCondFlagIdx;
                g_smCondFlagVal = g_smBoxCondFlagVal;
                g_smCondCounterIdx = g_smBoxCondCounterIdx;
                g_smCondCounterVal = g_smBoxCondCounterVal;
                if (g_smBoxInterruptLoops == 1) {
                    g_smLoopCounting = 0;
                    g_smDelayActive = 0;
                }
                if (!SongMgr_TryChoice()) {
                    if (!g_smDelayActive && !g_smLoopCounting) {
                        g_smBoxEntering = 0;
                        if (g_smBoxEnterDelay == 0.0f) {
                            BeginLoopCount(0x35E);
                        } else {
                            g_smDelayTarget = g_smBoxEnterDelay;
                            g_smDelayActive = 1;
                        }
                        g_smPending = g_smBoxSong;
                    } else {
                        g_smPending = sm_CurrentSong;
                    }
                } else {
                    g_smBoxEntering = 0;
                    g_smPending = g_smBoxSong;
                }
            }
        } else if (!g_smJingleEnded) {
            if (g_smChoiceChanged == 1) {
                if (!g_smChoiceActive) {
                    g_smPending = g_smSaved;
                    if (g_smBoxEnterDelay == 0.0f) {
                        BeginLoopCount(0x3A5);
                    } else {
                        g_smDelayTarget = g_smBoxEnterDelay;
                        g_smDelayActive = 1;
                    }
                } else {
                    SongMgr_TryChoice();
                    g_smPending = g_smBoxSong;
                }
            } else if (g_smLoopBase == 0xFFFFFFFF) {
                g_smPending = g_smSaved;
            } else {
                // Loop count reached: switch to the box's fallback song (if it names one).
                g_smLoopBase = 0xFFFFFFFF;
                uint32_t idx = g_smBoxFallbackSong;
                if (idx > 1) {
                    Req r = sm_CurrentSong;
                    r.songIndex = (uint16_t)idx;
                    r.groupId = g_songTable[idx - 2].groupId;
                    r.songId = g_songTable[idx - 2].songId;
                    r.volume = g_songTable[idx - 2].volume;
                    r.stopOld = 1;
                    r.muteOld = 0;
                    r.resumeCached = 1;
                    r.startMuted = 0;
                    r.fadeOut = 0;
                    r.fadeIn = 0;
                    g_smPending = r;
                }
            }
            g_smChoiceChanged = 0;
        } else {
            // A jingle just ended: return to the box song (choice active) or the saved song.
            g_smJingleEnded = 0;
            g_smPending = g_smChoiceActive ? g_smBoxSong : g_smSaved;
            g_smPending.songIndex = 1;
            g_smPending.startMuted = 0;
            g_smPending.fadeOut = 100;
            g_smPending.fadeIn = 100;
            g_smPending.stopOld = 1;
            g_smPending.muteOld = 0;
            g_smPending.resumeCached = 1;
        }
    }
    if (g_smOverrideActive == 1 && g_smPending.groupId == g_smInitial.groupId &&
        g_smPending.songId == g_smInitial.songId)
        SongMgr_ApplyOverride(0);
}
RE_HOOK(0x00489F71, SongMgr_SelectNext);

// 00489b9f: timers (delay seconds, loop counting), jingle end detection and choice polling,
// then run SelectNext/StartNext when something asked for it.
void __cdecl SongMgr_UpdateLogic(float dt)
{
    if (g_smDelayActive == 1) {
        g_smDelayTimer += dt;
        if (g_smDelayTarget <= g_smDelayTimer) {
            g_smDelayActive = 0;
            g_smSelectRequest = 1;
            g_smChoiceActive = 0;
        }
    } else if (g_smLoopCounting == 1) {
        if (g_smLoopBase == 0xFFFFFFFF) {
            g_smLoopBase = sndSeqGetLoopCnt(sm_CurrentSong.sid);
            g_smLoopTarget += (int32_t)g_smLoopBase;
        }
        if (g_smLoopTarget <= (int)sndSeqGetLoopCnt(sm_CurrentSong.sid)) {
            g_smLoopCounting = 0;
            g_smSelectRequest = 1;
            g_smChoiceActive = 0;
        }
    }

    if (g_smJinglePlaying && !sndSeqCheck(sm_CurrentSong.sid)) {
        g_smJinglePlaying = 0;
        g_smJingleEnded = 1;
        g_smSelectRequest = 1;
        g_LoopEvents |= LOOPEV_JINGLE_END;
    }

    if (g_smChoiceEnabled == 1) {
        g_smChoicePrev = g_smChoiceActive;
        g_smChoiceActive = SongMgr_CheckChoice();
        if (g_smChoiceActive != g_smChoicePrev) {
            g_smChoiceChanged = 1;
            g_smSelectRequest = 1;
            g_smChoicePrev = g_smChoiceActive;
        }
    }

    if (g_smSelectRequest == 1) {
        SongMgr_SelectNext();
        if (!g_smCrossfading) {
            g_smSelectRequest = 0;
            if (sm_CurrentSong.groupId != g_smPending.groupId || sm_CurrentSong.songId != g_smPending.songId) {
                g_smNext = g_smPending;
                SongMgr_StartNext();
            }
        }
    } else if (g_smOverrideActive == 1 && sm_CurrentSong.groupId == g_smInitial.groupId &&
               sm_CurrentSong.songId == g_smInitial.songId) {
        SongMgr_ApplyOverride(1);
    }
}
RE_HOOK(0x00489B9F, SongMgr_UpdateLogic);

// 0048a571: start the level's default song from a box-params block; it becomes initial and saved.
void __cdecl SongMgr_PlayInitial(const MusicBoxParams* params)
{
    g_smInitial.sid = 0xFFFFFFFF;
    g_smInitial.songIndex = params->enterSong;
    if (params->enterSong < 2) {
        g_smInitial.groupId = -1;
        g_smInitial.songId = 0xFFFF;
        g_smInitial.volume = 0;
    } else {
        const SongTableEntry* t = &g_songTable[params->enterSong - 2];
        g_smInitial.groupId = t->groupId;
        g_smInitial.songId = t->songId;
        g_smInitial.volume = t->volume;
    }
    g_smInitial.stopOld = 0;
    g_smInitial.muteOld = 0;
    g_smInitial.resumeCached = 0;
    g_smInitial.startMuted = 0;
    g_smInitial.fadeOut = 0;
    g_smInitial.fadeIn = 0;
    g_smInitBoxEnterDelay = params->enterDelay;
    g_smInitBoxLoops = params->loops;
    g_smInitBoxMaxLoops = params->maxLoops;
    g_smInitBoxFallback = params->fallbackSong;
    g_smInitBoxChoice = params->choiceSong;
    g_smInitBoxUnk26 = params->unk26;
    g_smInitBoxUnk30 = params->unk30;
    g_smInitBoxInterrupt = params->interruptLoops;
    g_smNext = g_smInitial;
    SongMgr_StartNext();
    g_smInitial.sid = sm_CurrentSong.sid;
    g_smSaved = g_smInitial;
}
RE_HOOK(0x0048A571, SongMgr_PlayInitial);

// 00489a15: per-frame update.
void __cdecl SongMgr_Update(float dt)
{
    if (!g_smStarted) {
        // First frame of the level: start the level's default song.
        MusicBoxParams p;
        memset(&p, 0, sizeof p);
        p.enterSong = (uint16_t)(SongMgr_GetLevelSongIndex((int)g_CurrentLevelId) + 2);
        p.fallbackSong = 1;
        p.choiceSong = 1;
        p.unk26 = 1;
        p.fadeIn = 0;
        p.fadeOut = 0;
        p.pad2c[0] = 0xFF;      // the original stores 0xffff at +0x2c (unused)
        p.pad2c[1] = 0xFF;
        p.pushCurrent = 1;
        p.stopOld = 1;
        g_smStarted = 1;
        SongMgr_PlayInitial(&p);
    }
    if (g_smCrossfading == 1) {
        if (g_smStopping == 1) {
            // Fading out to silence: done when the sequence has ended.
            if (!sndSeqCheck(sm_CurrentSong.sid)) {
                g_smStopping = 0;
                g_smCrossfading = 0;
                sm_CurrentSong = g_smNext;
                g_smPlaying = 0;
                g_smDelayTimer = 0;
            }
        } else if (sndSeqCrossFadeDone(&g_smNext.sid)) {
            g_smStopping = 0;
            g_smCrossfading = 0;
            sm_CurrentSong = g_smNext;
            if (sm_CurrentSong.sid == 0xFFFFFFFF)
                gsys_AssertFail("sm_CurrentSong.sid != 0xffffffff", kSrc, 0x64F);
            g_smDelayTimer = 0;
            if (g_smJingleStarting) {
                // The jingle is now audible: play it once (no loop) and wait for it to end.
                g_smJingleStarting = 0;
                g_smJinglePlaying = 1;
                sndSeqLoop(sm_CurrentSong.sid, 0);
            }
        }
    } else {
        SongMgr_UpdateLogic(dt);
    }
}
RE_HOOK(0x00489A15, SongMgr_Update);

// 0048a790: the player entered (pushCurrent == 1) or left (0) a music box. Ignored in loop modes
// other than normal play. Returns nothing meaningful (EAX is garbage in the original).
uint32_t __cdecl SongMgr_EnterBox(const MusicBoxParams* box)
{
    if (g_LoopMode != LOOPMODE_PLAY) return 0;
    if (box->pushCurrent == 1) {
        SongMgr_PushSong();
        if (box->enterSong == 0) {
            g_smBoxSong.songIndex = 0;
            g_smBoxSong.songId = 0xFFFF;
            g_smBoxSong.groupId = -1;
        } else if (box->enterSong == 1) {
            g_smBoxSong.groupId = g_smSaved.groupId;
            g_smBoxSong.songId = g_smSaved.songId;
            g_smBoxSong.volume = g_smSaved.volume;
            g_smBoxSong.songIndex = 1;
        } else {
            const SongTableEntry* t = &g_songTable[box->enterSong - 2];
            g_smBoxSong.groupId = t->groupId;
            g_smBoxSong.songId = t->songId;
            g_smBoxSong.volume = t->volume;
            g_smBoxSong.songIndex = box->enterSong;
        }
    } else {
        SongMgr_PopSong();
        if (box->enterSong == 0) {
            g_smBoxSong.songIndex = 0;
            g_smBoxSong.songId = 0xFFFF;
            g_smBoxSong.groupId = -1;
        } else if (box->enterSong == 1) {
            g_smBoxSong.songIndex = 1;
        } else {
            const SongTableEntry* t = &g_songTable[box->enterSong - 2];
            g_smBoxSong.groupId = t->groupId;
            g_smBoxSong.songId = t->songId;
            g_smBoxSong.volume = t->volume;
            g_smBoxSong.songIndex = box->enterSong;
        }
    }
    g_smBoxSong.stopOld = box->stopOld;
    g_smBoxSong.muteOld = 0;
    g_smBoxSong.resumeCached = (g_smBoxSong.songIndex == 1) ? 1 : 0;
    g_smBoxSong.startMuted = box->startMuted;
    g_smBoxSong.fadeOut = box->fadeOut;
    g_smBoxSong.fadeIn = box->fadeIn;
    g_smBoxEntering = 1;
    g_smSaved = g_smBoxSong;
    g_smBoxIsEnter = box->pushCurrent;
    g_smBoxEnterDelay = box->enterDelay;
    g_smBoxChoiceDelay = box->choiceDelay;
    g_smBoxLoops = box->loops;
    g_smBoxMaxLoops = box->maxLoops;
    g_smBoxFallbackSong = box->fallbackSong;
    g_smBoxChoiceSong = box->choiceSong;
    g_smBoxUnk26 = box->unk26;
    g_smBoxUnk30 = box->unk30;
    g_smBoxCondFlagIdx = box->condFlagIndex;
    g_smBoxCondFlagVal = box->condFlagValue;
    g_smBoxCondCounterIdx = box->condCounterIndex;
    g_smBoxCondCounterVal = box->condCounterValue;
    g_smBoxInterruptLoops = box->interruptLoops;
    g_smSelectRequest = 1;
    return 0;
}
RE_HOOK(0x0048A790, SongMgr_EnterBox);

// 0048abb1 / 0048ad7a: look up a music-box object (type 0x10) by name and queue one of its four
// songs (which: 0 enter, 1 choice1, 2 fallback, 3 leave) as the override song. Fade times are
// the box's enterFadeIn and enterFadeOut x 1000.
static void QueueBoxSong(const void* boxName, int which, bool applyNow, int assertLine)
{
    SoundBoxActor* box = Actor_Find(boxName);
    if (!box) return;
    if ((int16_t)box->head.BaseType != L3DP_TYPE_MUSIC_Switch) gsys_AssertFail("box->BaseType == L3DP_TYPE_MUSIC_Switch", kSrc, assertLine);
    int32_t songIdx;
    switch (which) {
    case 0: songIdx = box->EnterMusic; break;
    case 1: songIdx = box->Choice1; break;
    case 2: songIdx = box->Fallback; break;
    case 3: songIdx = box->LeaveMusic; break;
    default: return;
    }
    songIdx -= 2;
    if (songIdx < 0) return;
    g_smOverrideActive = 1;
    g_smOverride.sid = 0xFFFFFFFF;
    g_smOverride.groupId = g_songTable[songIdx].groupId;
    g_smOverride.songId = g_songTable[songIdx].songId;
    g_smOverride.volume = g_songTable[songIdx].volume;
    g_smOverride.songIndex = (uint16_t)(SongMgr_FindSongIndex(g_smOverride.groupId, (int16_t)g_smOverride.songId) + 2);
    g_smOverride.stopOld = 0;
    g_smOverride.muteOld = 0;
    g_smOverride.resumeCached = 0;
    g_smOverride.startMuted = 0;
    g_smOverride.fadeOut = (uint16_t)(int)(box->enterFadeOut * 1000.0f);
    g_smOverride.fadeIn = (uint16_t)(int)(box->enterFadeIn * 1000.0f);
    if (applyNow) SongMgr_ApplyOverride(1);
}

void __cdecl SongMgr_QueueBoxSong(const void* boxName, int which)
{
    if (g_LoopMode == LOOPMODE_PLAY) QueueBoxSong(boxName, which, false, 0x7A1);
}
RE_HOOK(0x0048ABB1, SongMgr_QueueBoxSong);

void __cdecl SongMgr_ForceBoxSong(const void* boxName, int which)
{
    QueueBoxSong(boxName, which, true, 0x7D4);
}
RE_HOOK(0x0048AD7A, SongMgr_ForceBoxSong);

// ---- loading and shutdown ----
int __cdecl Audio_PushGroup(uint16_t groupId);                // main/audio.c
int __cdecl Audio_LoadSong(uint32_t thread, int songId);      // main/audio.c
void __cdecl Audio_FreeSong(int songId);                      // main/audio.c

static void AssertOk(const void* v, const char* expr, int line)
{
    if (!v) gsys_AssertFail(expr, kSrc, line);
}
static void LoadSongChecked(int songId, int line)
{
    if (!Audio_LoadSong(g_GameThreadId, songId))
        gsys_AssertFail("res != FALSE", kSrc, line);
}

// 0048882e: forget the 14 music box states.
void __cdecl SongMgr_ClearBoxStates()
{
    for (int i = 0; i < 14; ++i)
        g_ShadowMaterials[i] = -1;
}
RE_HOOK(0x0048882E, SongMgr_ClearBoxStates);

// 00488870: reset everything and load the jingle songs (plus level specific ones).
int __cdecl SongMgr_LoadJingles()
{
    SongMgr_Reset(1);
    g_smStarted = 0;
    g_smBoxEnterDelay = 0;
    g_smBoxMaxLoops = 0;
    g_smBoxLoops = g_smBoxMaxLoops;
    g_smBoxInterruptLoops = 0;
    g_smBoxUnk30 = g_smBoxInterruptLoops;
    g_smBoxChoiceDelay = 0;
    Audio_PushGroup(0x1D);
    LoadSongChecked(0x35, 0x594);
    LoadSongChecked(0x36, 0x596);
    LoadSongChecked(0x37, 0x598);
    LoadSongChecked(0x3C, 0x59A);
    // Per level extras (levels 3..18 map to cases through a byte table in the original).
    switch (g_CurrentLevelId) {
    case LEVEL_CORELLIA:
        LoadSongChecked(0x3A, 0x5A1);
        break;
    case LEVEL_KESSEL_1:
        LoadSongChecked(0x39, 0x5A5);
        break;
    case LEVEL_KESSEL_2:
        LoadSongChecked(0x3A, 0x5A9);
        LoadSongChecked(0x3B, 0x5AB);
        break;
    case LEVEL_BONUS_3:
        LoadSongChecked(0x3B, 0x5AF);
        break;
    default:
        break;
    }
    Audio_PushGroup(0x1E);
    LoadSongChecked(0x59, 0x5B8);
    return 1;
}
RE_HOOK(0x00488870, SongMgr_LoadJingles);

// 00488c9b: stop the playing songs, free every song and reset.
int __cdecl SongMgr_Shutdown()
{
    if (g_smCrossfading)
        sndSeqStop(g_smNext.sid);
    sndSeqStop(sm_CurrentSong.sid);
    Audio_FreeSong(-1);
    SongMgr_Reset(1);
    return 1;
}
RE_HOOK(0x00488C9B, SongMgr_Shutdown);

// 00488ce3: load every song the level's music boxes can request, plus the level default.
// Groups are pushed in ascending priority order (insertion sorted linked list, head node 0).
void __cdecl SongMgr_LoadLevelSongs()
{
    typedef struct Node { int16_t index; int16_t priority; int16_t groupId; int16_t next; } Node;
    int MaxSongs = 0;
    while ((uint16_t)g_songTable[MaxSongs].groupId != 0xFFFF) ++MaxSongs;
    if (MaxSongs == 0) gsys_AssertFail("MaxSongs != 0", kSrc, 0x4A0);
    uint8_t* List = (uint8_t*)gsys_malloc(MaxSongs, 0);
    AssertOk(List, "List != NULL", 0x4A2);
    memset(List, 0, MaxSongs);

    LevelActorTable* level = g_LevelActors;
    uint32_t areaCount = level->numAreas;
    for (uint32_t i = 0; i < areaCount; ++i) {
        const SoundBoxActor* box = (const SoundBoxActor*)level->areas[i];
        if (!(box->flags & AREAF_SPAWN)) continue;     // not a music box
        const struct { uint32_t song; const char* expr; int line; } fields[4] = {
            { box->EnterMusic, "box->EnterMusic < MaxSongs+2", 0x4AC }, { box->Choice1, "box->Choice1 < MaxSongs+2", 0x4AF },
            { box->Fallback, "box->Fallback < MaxSongs+2", 0x4B7 }, { box->LeaveMusic, "box->LeaveMusic < MaxSongs+2", 0x4BA } };
        for (int fi = 0; fi < 4; ++fi) {
            uint32_t v = fields[fi].song;
            if (!(v < (uint32_t)MaxSongs + 2)) gsys_AssertFail(fields[fi].expr, kSrc, fields[fi].line);
            if (v >= 2) List[v - 2] = 1;
        }
    }
    List[SongMgr_GetLevelSongIndex(g_CurrentLevelId)] = 1;

    int wanted = 0;
    for (int i = 0; i < MaxSongs; ++i)
        if (List[i]) ++wanted;
    if (wanted > 0) {
        Node* Push = (Node*)gsys_malloc(wanted * 8 + 8, 0);
        AssertOk(Push, "Push != NULL", 0x4CD);
        Push[0].priority = -1;
        Push[0].next = -1;
        for (int i = 0; i < wanted + 1; ++i) Push[i].index = (int16_t)i;
        int k = 1;
        for (int i = 0; i < MaxSongs; ++i) {
            if (!List[i]) continue;
            Node* node = &Push[k++];
            node->priority = g_songTable[i].priority;
            node->groupId = g_songTable[i].groupId;
            Node* cur = Push;
            while (cur->next != -1 && Push[cur->next].priority <= node->priority)
                cur = &Push[cur->next];
            node->next = cur->next;
            cur->next = node->index;
        }
        for (Node* cur = Push; cur->next != -1;) {
            cur = &Push[cur->next];
            Audio_PushGroup((uint16_t)cur->groupId);
        }
        for (int i = 0; i < MaxSongs; ++i)
            if (List[i])
                LoadSongChecked(g_songTable[i].songId, 0x4FB);
        gsys_free(Push);
    }
    gsys_free(List);
}
RE_HOOK(0x00488CE3, SongMgr_LoadLevelSongs);

// 00488cd7
uint8_t __cdecl SongMgr_LoadLevel()
{
    SongMgr_LoadLevelSongs();
    return 1;
}
RE_HOOK(0x00488CD7, SongMgr_LoadLevel);

// Empty original functions (debug leftovers of the PC build). Stub2 is called with two pushed arguments (cdecl).
void __cdecl SongMgr_Stub0(void) {}
RE_HOOK(0x00488860, SongMgr_Stub0);
void __cdecl SongMgr_Stub1(void) {}
RE_HOOK(0x0048886A, SongMgr_Stub1);
void __cdecl SongMgr_Stub2(void) {}
RE_HOOK(0x0048AEEA, SongMgr_Stub2);
