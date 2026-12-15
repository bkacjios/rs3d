// main/audio.c: game-side audio glue (MusyX data lifetime and song slots).
// Original source path D:\Scoundrel\Code\RoguePC\src\main\audio.c.
#include "re/hook.h"
#include "audio/gsys_decl.h"

#include <stdint.h>
#include <stdio.h>

typedef struct AudioSongSlot AudioSongSlot;
struct AudioSongSlot {          // g_songSlots[16] @ 0064adf0
    int32_t songId;             // -1 = free
    void*   data;               // _SNG file contents
};
typedef struct AudioSongName AudioSongName;
struct AudioSongName {          // g_songNameTable @ 005f4e50, terminated by songId -1
    int32_t     songId;
    const char* name;           // used with "sound/%s_SNG"
};

#define g_audioListener RE_ARRAY(0x0064AD58, uint8_t)          // SND_LISTENER, 0x88 bytes
#define g_songSlots     RE_ARRAY(0x0064ADF0, AudioSongSlot)
#define g_songNameTable RE_ARRAY(0x005F4E50, AudioSongName)
#define g_sndSamp       RE_GLOBAL(0x0064AE70, void*)
#define g_sndProj       RE_GLOBAL(0x00707A8C, void*)
#define g_sndPool       RE_GLOBAL(0x00707A90, void*)
#define g_sndSdir       RE_GLOBAL(0x00707ABC, void*)
#define g_audioDataStatic RE_GLOBAL(0x007041CF, uint8_t)       // data buffers not heap-owned

// MusyX (not yet decompiled).
RE_FUNC(0x0058B143, uint32_t, __fastcall, sndRemoveListener, (void* listener));
RE_FUNC(0x00592E45, void, __cdecl, sndSilence, (void));
RE_FUNC(0x00593788, uint8_t, __cdecl, sndIsIdle, (void));
RE_FUNC(0x00596DB2, uint8_t, __fastcall, sndPushGroup, (void* proj, uint16_t groupId, void* samp, void* sdir, void* pool));

static const char kSrc[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\audio.c";

// 0045d431
void __cdecl Audio_RemoveListener()
{
    sndRemoveListener(g_audioListener);
}
RE_HOOK(0x0045D431, Audio_RemoveListener);

// 0045d440: silence, wait until every voice is gone, free the project/pool/sdir data.
// The sample buffer (g_sndSamp) is intentionally not freed here (original behavior).
void __cdecl Audio_Shutdown()
{
    sndSilence();
    while (!sndIsIdle()) {}
    if (!g_audioDataStatic) {
        gsys_free(g_sndProj);
        gsys_free(g_sndPool);
        gsys_free(g_sndSdir);
    }
}
RE_HOOK(0x0045D440, Audio_Shutdown);

// 0045d488
int __cdecl Audio_PushGroup(uint16_t groupId)
{
    sndPushGroup(g_sndProj, groupId, g_sndSamp, g_sndSdir, g_sndPool);
    return 1;
}
RE_HOOK(0x0045D488, Audio_PushGroup);

// 0045d4b4: make song `songId` resident in one of 16 slots. `archive` is the gsys thread id
// (the parameter name in the original prototype is misleading). Returns 0 if all slots are
// taken or the id has no name entry.
int __cdecl Audio_LoadSong(uint32_t thread, int songId)
{
    for (int i = 0; i < 16; ++i)
        if (g_songSlots[i].songId == songId)
            return 1;

    for (int i = 0; i < 16; ++i) {
        if (g_songSlots[i].songId != -1)
            continue;
        for (int n = 0; g_songNameTable[n].songId != -1; ++n) {
            if (g_songNameTable[n].songId != songId)
                continue;
            char path[40];
            sprintf(path, "sound/%s_SNG", g_songNameTable[n].name);
            uint32_t size = gsys_GetResourceLength((int)(intptr_t)g_dataArchive, path);
            g_songSlots[i].data = gsys_malloc(size, 0);
            if (g_songSlots[i].data == NULL)
                gsys_AssertFail("song_tab[i].song_data != NULL", kSrc, 0x126);
            int res = gsys_LoadResource(thread, NULL, (int)(intptr_t)g_dataArchive, path, 0);
            gsys_GetData(thread, NULL, res, 0, size, g_songSlots[i].data);
            gsys_UnloadResource(thread, res);
            g_songSlots[i].songId = songId;
            return 1;
        }
        // Quirk: an unknown id falls through to the next free slot, then returns 0.
    }
    return 0;
}
RE_HOOK(0x0045D4B4, Audio_LoadSong);

// 0045d624: free one resident song, or all of them (songId == -1).
void __cdecl Audio_FreeSong(int songId)
{
    for (int i = 0; i < 16; ++i) {
        bool hit = (songId == -1) ? (g_songSlots[i].songId != -1) : (g_songSlots[i].songId == songId);
        if (hit) {
            gsys_free(g_songSlots[i].data);
            g_songSlots[i].songId = -1;
        }
    }
}
RE_HOOK(0x0045D624, Audio_FreeSong);

// 0045d6c0 (Ghidra FID mislabels it as CRT __get_fname)
void* __cdecl Audio_GetSongData(int songId)
{
    for (int i = 0; i < 16; ++i)
        if (g_songSlots[i].songId == songId)
            return g_songSlots[i].data;
    return NULL;
}
RE_HOOK(0x0045D6C0, Audio_GetSongData);
