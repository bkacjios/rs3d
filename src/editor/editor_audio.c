// RE_EDITOR: songs and speech for the Project window, through the game's own code.
//  - Speech: an entry of the "speech" bank (docs/audio.md 6) decoded whole by the game's GSM decoder (musyx/gsm.c),
//    pumped as the speech player pumps it, into one buffer the editor's little player then plays.
//  - Songs: a *_SNG file played by the game's MusyX sequencer, which runs while the level is edited. The song's group
//    is the proj_SND song group whose MIDI setups name the song (found as sndSeqPlayEx finds it); it is pushed when the
//    level has not pushed it already. It is never popped: popping would also remove objects the level's groups share,
//    and the next level start sets the sound system up again. Its tracks play on a volume group of their own, so the
//    preview is heard while edit mode keeps the level's music silent.
#ifdef RE_EDITOR
#include <stdlib.h>
#include <string.h>
#include "re/hook.h"
#include "musyx/types.h"
#include "editor/editor.h"

RE_FUNC(0x005BC4C9, void, __fastcall, Gsm_Init, (GSM_DEC* d, u8* src, s16* outRing, u32 outRingLen));
RE_FUNC(0x005BC5C7, void, __fastcall, Gsm_Pump, (GSM_DEC* d));
RE_FUNC(0x00596DB2, u8, __fastcall, sndPushGroup, (void* proj, u16 groupId, void* samp, void* sdir, void* pool));
RE_FUNC(0x00597258, u32, __fastcall, sndSeqPlay, (u16 groupId, u16 songId, void* data, void* para));
RE_FUNC(0x00594A6A, void, __fastcall, sndSeqStop, (u32 seqId));
RE_FUNC(0x0059471A, u8, __fastcall, sndSeqCheck, (u32 seqId));
RE_FUNC(0x00593722, void, __fastcall, sndVolume2, (u8 vol, u16 timeMs, u8 group));

#define g_sndActive       RE_GLOBAL(0x006E1940, u8)
RE_VAR(0x007C3B80, u8*[16], g_groupStack);
#define g_groupStackDepth RE_GLOBAL(0x007C3BC0, s16)
RE_VAR(0x0064AE70, void *, g_sndSamp);
RE_VAR(0x00707A8C, void *, g_sndProj);
#define g_sndProj_bytes RE_VIEW(u8 *, g_sndProj)
RE_VAR(0x00707A90, void *, g_sndPool);
RE_VAR(0x00707ABC, void *, g_sndSdir);

typedef struct SongName { s32 songId; const char* name; } SongName;   // audio.c AudioSongName
RE_VAR(0x005F4E50, SongName[97], g_songNameTable);

#define PREVIEW_VOLGROUP 0x1f       // the last of MusyX's 32 (0x15/0x16 masters, 0x17-0x1e the 8 sequences)

static u32 BE32(const u8* p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }

int edaudio_SpeechCount(const u8* bank, u32 size)
{
    if (size < 4)
        return 0;
    const u32 n = BE32(bank);
    return n <= (size - 4) / 4 ? (int)n : 0;
}

// The entry's samples into out (room for max), its rate in *rate; the number of samples, 0 when it cannot be read.
// out NULL: only the number (frames * 160) and the rate.
u32 edaudio_SpeechPcm(const u8* bank, u32 size, int entry, s16* out, u32 max, u32* rate)
{
    if (entry < 0 || entry >= edaudio_SpeechCount(bank, size))
        return 0;
    const u32 e = BE32(bank + 4 + 4 * (u32)entry), off = e & 0xffffff;
    if (off + 12 > size || BE32(bank + off) != 0x4d4f5254)     // 'MORT'
        return 0;
    const u32 frames = (u32)bank[off + 4] << 8 | bank[off + 5];
    const u32 words = BE32(bank + off + 8) & 0xffffff;
    *rate = (e >> 24) ? 16000 : 8000;
    if (!out)
        return frames * 160;
    if (max < frames * 160 || off + words * 4 > size)
        return 0;
    // the decoder reads its 1 KB chunks past the stream's end: a copy with room after it; the ring has room for every
    // frame (nothing is played from it)
    const u32 len = frames * 160 + 320;
    u8* src = (u8*)calloc(1, words * 4 + 0x1000);
    s16* ring = (s16*)malloc(len * sizeof(s16));
    static GSM_DEC dec;
    u32 got = 0;
    if (src && ring) {
        memcpy(src, bank + off, words * 4);
        Gsm_Init(&dec, src, ring, len);
        for (int guard = 0; guard < 100000; guard++) {
            Gsm_Pump(&dec);
            if (dec.bytesLoaded != 0 && dec.framesLeft == 0 && dec.writePos >= frames * 160)
                break;
        }
        if (dec.writePos >= frames * 160) {
            memcpy(out, ring, frames * 160 * sizeof(s16));
            got = frames * 160;
        }
    }
    free(src);
    free(ring);
    return got;
}

// ---- songs ----

static u32 s_seq = 0xffffffff;

// The song id of sound/<name>_SNG, -1 none (audio.c's table).
static int SongIdOf(const char* name)
{
    for (int n = 0; g_songNameTable[n].songId != -1; n++)
        if (g_songNameTable[n].name && !strcmp(g_songNameTable[n].name, name))
            return g_songNameTable[n].songId;
    return -1;
}

// The proj_SND song group (type 0) with a MIDI setup for the song, -1 none.
static int SongGroupOf(int songId)
{
    u8* proj = g_sndProj_bytes;
    if (!proj)
        return -1;
    for (u8* g = proj; *(s32*)g != -1; g += *(s32*)g) {
        const MUSYX_GROUP_HEADER* h = (const MUSYX_GROUP_HEADER*)g;
        if (h->type != 0)
            continue;
        for (const MUSYX_MIDISETUP* m = (const MUSYX_MIDISETUP*)((u8*)&h->macroIdsOff + h->midiSetupOff); m->songId != 0xffff; m++)
            if (m->songId == songId)
                return h->groupId;
    }
    return -1;
}

void edaudio_SongStop(void)
{
    if (s_seq != 0xffffffff && g_sndActive)
        sndSeqStop(s_seq);
    s_seq = 0xffffffff;
}

int edaudio_SongPlaying(void)
{
    if (s_seq == 0xffffffff)
        return 0;
    if (!g_sndActive || !sndSeqCheck(s_seq)) {
        s_seq = 0xffffffff;
        return 0;
    }
    return 1;
}

// Plays sound/<name>_SNG (data: the file, kept by the caller while it plays). "" when it plays, else why not.
const char* edaudio_SongPlay(const char* name, void* data)
{
    edaudio_SongStop();
    if (!g_sndActive || !g_sndProj_bytes)
        return "The sound system is off.";
    const int id = SongIdOf(name);
    if (id < 0)
        return "The game has no song id for this file (it never plays it).";
    const int group = SongGroupOf(id);
    if (group < 0)
        return "No song group in proj_SND has this song.";
    int pushed = 0;
    for (int i = 0; i < g_groupStackDepth; i++)
        pushed |= ((const MUSYX_GROUP_HEADER*)g_groupStack[i])->groupId == group;
    if (!pushed) {
        if (g_groupStackDepth >= 16)
            return "MusyX has 16 groups pushed already.";
        if (!sndPushGroup(g_sndProj_bytes, (u16)group, g_sndSamp, g_sndSdir, g_sndPool))
            return "Its group could not be pushed.";
    }
    static u8 trackGroups[64 * 2];
    static u8 volGroups[1] = {PREVIEW_VOLGROUP};
    for (int t = 0; t < 64; t++) {
        trackGroups[t * 2] = (u8)t;
        trackGroups[t * 2 + 1] = PREVIEW_VOLGROUP;
    }
    SND_PLAYPARA para;
    memset(&para, 0, sizeof para);
    para.flags = 4 | 8;
    para.volume = 0x7f;
    para.volTime = 0;
    para.numTrackGroups = 64;
    para.trackGroups = trackGroups;
    para.numVolGroups = 1;
    para.volGroups = volGroups;
    s_seq = sndSeqPlay((u16)group, (u16)id, data, &para);
    if (s_seq == 0xffffffff)
        return "The sequencer would not start it (all 8 sequences busy?).";
    sndVolume2(0x7f, 0, PREVIEW_VOLGROUP);   // edit mode silences the music class; this one is heard
    return "";
}

#endif
