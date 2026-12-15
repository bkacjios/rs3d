// main/SongMgr.c: music manager (song table, music boxes, crossfades, song stack).
// Original source path D:\Scoundrel\Code\RoguePC\src\main\SongMgr.c.
//
// Only the small state functions are decompiled so far; the update/crossfade logic
// (0048918e-00489f71) and the music box functions stay original.
#include "re/hook.h"
#include "audio/gsys_decl.h"
#include "audio/songmgr.h"

#include <stdint.h>

#define g_songTable     RE_ARRAY(0x005FB4D0, SongTableEntry)
#define g_jingleSongs   RE_ARRAY(0x005FB618, int16_t)          // [8]
#define g_smCurrent     RE_GLOBAL(0x0064BD88, SongMgrRequest)  // playing song
#define g_smJingle      RE_GLOBAL(0x0064BEE0, SongMgrRequest)  // pending jingle request
#define g_smSaved       RE_GLOBAL(0x0064BEB0, SongMgrRequest)  // song to return to after a box/jingle
#define g_smBoxSong     RE_GLOBAL(0x0064C050, SongMgrRequest)  // song requested by the current music box
#define g_smStack       RE_ARRAY(0x0064BF40, SongMgrStackEntry)
#define g_smStackPtr    RE_GLOBAL(0x0064C020, uint8_t)
#define g_smJinglePending   RE_GLOBAL(0x0064BDE0, uint8_t)    // [?] set with a jingle request
#define g_smInterruptFlag   RE_GLOBAL(0x0064BDAC, uint8_t)    // [?] set with a jingle request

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
    g_smInterruptFlag = 1;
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
    return g_smCurrent.volume;
}
RE_HOOK(0x0048A786, SongMgr_GetCurrentVolume);

// 0048aa5c: push the saved song on the 8-deep stack.
void __cdecl SongMgr_PushSong()
{
    if (g_smStackPtr > 7)
        gsys_AssertFail("sm_StackPtr < SM_STACK_SIZE", kSrc, 0x450);
    SongMgrStackEntry& e = g_smStack[g_smStackPtr];
    e.seqId = g_smSaved.seqId;
    e.groupId = g_smSaved.groupId;
    e.songId = g_smSaved.songId;
    e.volume = g_smSaved.volume;
    e.songIndex = g_smSaved.songIndex;
    g_smStackPtr++;
}
RE_HOOK(0x0048AA5C, SongMgr_PushSong);

// 0048ab06: pop the stack into the box song.
void __cdecl SongMgr_PopSong()
{
    if (g_smStackPtr == 0)
        gsys_AssertFail("sm_StackPtr != 0", kSrc, 0x462);
    g_smStackPtr--;
    const SongMgrStackEntry& e = g_smStack[g_smStackPtr];
    g_smBoxSong.seqId = e.seqId;
    g_smBoxSong.groupId = e.groupId;
    g_smBoxSong.songId = e.songId;
    g_smBoxSong.volume = e.volume;
    g_smBoxSong.songIndex = e.songIndex;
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
