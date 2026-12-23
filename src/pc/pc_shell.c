// High-score table persistence (.\PlayerProfiles\highscores.dat).
// Decompiled from ROGUE SQUADRON.EXE v1.0. File assignment unconfirmed: the
// function map says ?pc/?pc_shell.c (med).
#include "re/hook.h"

#include <stdint.h>
#include <stdio.h>

#pragma pack(push, 1)
typedef struct HighScoreEntry HighScoreEntry;
struct HighScoreEntry {
    char name[20];       // upper case; not terminated when 20 chars long
    uint8_t mission;     // mission whose medal improvement made this entry
    uint8_t pad0;
    uint16_t medals;     // bits 0-4 bronze, 5-9 silver, 10-14 gold
    uint8_t ownerId;     // profile owner id, 0 = built-in entry
    uint8_t pad1;
};
#pragma pack(pop)
_Static_assert(sizeof(HighScoreEntry) == 26, "highscores.dat record is 26 bytes");

enum { kNumHighScores = 10 };

// Original game functions and globals still used here.
// The game links its own static CRT: FILE* must come from its fopen.
RE_FUNC(0x0059EBF0, FILE*, __cdecl, game_fopen, (const char* path, const char* mode));
RE_FUNC(0x0059E9A0, int, __cdecl, game_fclose, (FILE* f));
RE_FUNC(0x005A14C0, size_t, __cdecl, game_fread, (void* buf, size_t size, size_t n, FILE* f));
RE_FUNC(0x0059E740, size_t, __cdecl, game_fwrite, (const void* buf, size_t size, size_t n, FILE* f));
RE_FUNC(0x00587A50, void, __cdecl, HAL_Log, (const char* fmt, ...));
RE_FUNC(0x0043B49D, HighScoreEntry*, __cdecl, HighScores_GetTable, ());

// ".\PlayerProfiles\highscores.dat"
RE_VAR(0x00602CE0, const char*, g_highScoresPath);

// Writes the table. True on success. Every record is attempted even after a
// failed write, as in the original.
bool __cdecl HighScores_Save()
{
    re_Log("HighScores_Save");
    HighScoreEntry* table = HighScores_GetTable();
    bool failed = false;

    FILE* f = game_fopen(g_highScoresPath, "wb");
    if (f == NULL) {
        failed = true;
    } else {
        for (int i = 0; i < kNumHighScores; i++) {
            if (game_fwrite(&table[i], 1, sizeof(HighScoreEntry), f) == 0)
                failed = true;
        }
        game_fclose(f);
    }

    if (failed)
        HAL_Log("HighScores: Couldn't WRITE file %s.  Disk full or file is READ-ONLY.\n",
                g_highScoresPath);
    else
        HAL_Log("HighScores: SAVED file  %s\n", g_highScoresPath);
    return !failed;
}
RE_HOOK(0x004DBA0B, HighScores_Save);

// Reads the table. False if the file is missing or short; the caller then
// installs the default table and saves it.
bool __cdecl HighScores_Load()
{
    re_Log("HighScores_Load");
    HighScoreEntry* table = HighScores_GetTable();
    bool failed = false;

    FILE* f = game_fopen(g_highScoresPath, "rb");
    if (f == NULL) {
        failed = true;
    } else {
        for (int i = 0; i < kNumHighScores; i++) {
            if (game_fread(&table[i], 1, sizeof(HighScoreEntry), f) == 0)
                failed = true;
        }
        game_fclose(f);
    }

    if (failed)
        HAL_Log("HighScores: Couldn't READ file %s\n", g_highScoresPath);
    else
        HAL_Log("HighScores: LOADED file  %s\n", g_highScoresPath);
    return !failed;
}
RE_HOOK(0x004DBAD0, HighScores_Load);

RE_VAR_DATA(0x00602CE0, 0x4, const char*, g_highScoresPath,
".\\PlayerProfiles\\highscores.dat");
