// main/audio.c: game-side audio glue (MusyX data lifetime and song slots).
// Original source path D:\Scoundrel\Code\RoguePC\src\main\audio.c.
#include "re/hook.h"
#include "main/gsys_decl.h"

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
RE_VAR(0x0064ADF0, AudioSongSlot[16], g_songSlots);
RE_VAR_DEF(0x0064ADF0, 0x80, AudioSongSlot[16], g_songSlots);
RE_VAR(0x005F4E50, AudioSongName[97], g_songNameTable);
RE_VAR(0x0064AE70, void *, g_sndSamp);
RE_VAR(0x00707A8C, void *, g_sndProj);
RE_VAR(0x00707A90, void *, g_sndPool);
RE_VAR(0x00707ABC, void *, g_sndSdir);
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
            uint32_t size = gsys_GetResourceLength(g_dataArchive, path);
            g_songSlots[i].data = gsys_malloc(size, 0);
            if (g_songSlots[i].data == NULL)
                gsys_AssertFail("song_tab[i].song_data != NULL", kSrc, 0x126);
            int res = gsys_LoadResource(thread, NULL, g_dataArchive, path, 0);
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

RE_VAR_DATA(0x005F4E50, 0x308, AudioSongName[97], g_songNameTable,
{
    {6, "c1l1_theme"}, {7, "c1l1_spc01"}, {8, "c1l1_spc02"}, {9, "c1l1_prob1"}, {10, "c1l1_prob2"},
    {11, "c1l2_theme"}, {12, "c1l2_spc01"}, {13, "c1l3_theme"}, {14, "c1l3_spc01"}, {15, "c1l4_theme"},
    {16, "c1l4_spc01"}, {17, "c1l5_theme"}, {18, "c1l5_spc01"}, {19, "c1l5_act01"}, {20, "c1l5_act02"},
    {21, "c2l1_theme"}, {22, "c2l1_spc01"}, {24, "c2l2_theme"}, {25, "c2l2_spc01"}, {26, "c2l3_theme"},
    {27, "c2l3_spc01"}, {28, "c2l5_theme"}, {30, "c3l1_theme"}, {31, "c3l2_theme"}, {32, "c3l4_theme"},
    {33, "c3l4_spc01"}, {34, "c3l5_theme"}, {35, "c3l5_spc01"}, {36, "c4l1_theme"}, {37, "c5l1_start"},
    {38, "c5l1_1"}, {39, "c5l1_2"}, {40, "c5l1_3"}, {41, "c5l2_theme"}, {42, "c5l2_spc01"}, {43, "c5l3_theme"},
    {47, "action01b"}, {46, "action01"}, {48, "action02"}, {49, "action04"}, {50, "action05"}, {51, "action06"},
    {52, "action07"}, {44, "silent01"}, {45, "silent02"}, {96, "addtl"}, {53, "jingle01"}, {54, "jingle02"},
    {55, "jingle03"}, {56, "jingle04"}, {57, "jingle05"}, {58, "jingle06"}, {59, "jingle07"}, {60, "jingle08"},
    {97, "empty"}, {61, "c1l1_cut1"}, {62, "c1l2_cut1"}, {63, "c1l3_cut1"}, {64, "c1l4_cut1"}, {65, "c1l5_cut1"},
    {66, "c2l1_cut1"}, {67, "c2l2_cut1"}, {68, "c2l3_cut1"}, {69, "c2l5_cut1"}, {70, "c2l6_cut1"}, {71, "c3l1_cut1"},
    {72, "c3l2_cut1"}, {73, "c3l3_cut1"}, {74, "c3l4_cut1"}, {75, "c3l5_cut1"}, {76, "c4l1_cut1"}, {77, "c5l1_cut1"},
    {78, "c5l2_cut1"}, {79, "c5l3_cut1"}, {80, "extr_cut1"}, {81, "cut_seq1"}, {82, "cut_seq2"}, {83, "cut_seq3"},
    {84, "cut_seq4"}, {85, "cut_seq5"}, {86, "cut_seq6"}, {87, "cut_seq7"}, {88, "cut_seq8"}, {89, "cut_jing1"},
    {90, "cut_jing2"}, {92, "roguetheme"}, {1, "roguetitle"}, {95, "imperial"}, {2, "title"}, {3, "hangar1"},
    {4, "hangar2"}, {5, "hangar3"}, {0, "logo1"}, {94, "credits"}, {93, "outro"}, {91, "kasan1"}, {-1, 0},
});
