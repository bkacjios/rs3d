// src/?pc/?pc_shell.c: pilot roster, profile files and settings plumbing.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (0x004da1db..0x004db8c4).
//
// Profile files live in .\PlayerProfiles\Player_NN.sav with a backup copy in
// .\PlayerProfiles\Backup\Player_NN.bak. File I/O goes through the
// game's own static CRT (RE_FUNC), never ours.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/gsys.h"
#include "main/game.h"
#include "frontend/cheats.h"
#include "gsys/input.h"
#include "Libs/insane/source/clami/script.h"

#include <string.h>

// ---- game CRT / helpers ------------------------------------------------
typedef struct GameFile GameFile;
#if defined(_WIN64)
#define GAME_FILENO(f) _fileno((FILE*)(f))   // the prelude has stdio.h
#elif defined(RE_STANDALONE)
int __cdecl _fileno(GameFile* f);
#define GAME_FILENO(f) _fileno(f)
#else
#define GAME_FILENO(f) (*(int*)((u8*)(f) + 0x10))   // MSVC FILE._file
#endif
RE_FUNC(0x0059EBF0, GameFile*, __cdecl, game_fopen, (const char* path, const char* mode));
RE_FUNC(0x0059E9A0, int, __cdecl, game_fclose, (GameFile* f));
RE_FUNC(0x005A14C0, u32, __cdecl, game_fread, (void* buf, u32 size, u32 n, GameFile* f));
RE_FUNC(0x0059E740, u32, __cdecl, game_fwrite, (const void* buf, u32 size, u32 n, GameFile* f));
RE_FUNC(0x0059E470, int, __cdecl, game_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x005A1DF0, int, __cdecl, game_mkdir, (const char* path));
RE_FUNC(0x005A1DA0, int, __cdecl, game_remove, (const char* path));
RE_FUNC(0x005A1E40, u32, __cdecl, game_filelength, (int fd));
RE_FUNC(0x00587A50, void, __cdecl, gsys_LogPrintf, (const char* fmt, ...));
RE_FUNC(0x004D9F40, u8, __cdecl, PcRegistry_ReadValue, (u8* buf, const char* name, u32 size));
RE_FUNC(0x004DA085, u8, __cdecl, PcRegistry_WriteValue, (u8* buf, const char* name, u32 size));
RE_FUNC(0x00429642, u8, __cdecl, Cheat_IsSavable, (u8 cheat));
RE_FUNC(0x0043B2F2, void, __cdecl, Save_UnpackMedals, (ProfileProgress* p, u8* medals19));
RE_FUNC(0x0043AD75, void, __cdecl, Save_NewGame, (const char* pilotName, u8 slot));
RE_FUNC(0x0043BD11, void, __cdecl, Settings_ApplyAudio, ());
RE_FUNC(0x005861E0, u8, __fastcall, gsys_FFSetDisabled, (u8 disabled));
RE_FUNC(0x004668B5, void, __cdecl, Ctrl_SetBindings,
        (s32 player, u16* joyButtons, u16* mouseButtons, u16* keys1, u16* keys2, u16* keys3,
         u16* joyAxes, u16* mouseAxes, u8* joyOptions, u8* mouseOptions));

// ---- globals -----------------------------------------------------------
#define g_SettingsLoaded  RE_GLOBAL(0x00652FAC, u8)    // current pilot's profile already loaded
#define g_RescanRoster    RE_GLOBAL(0x00603598, u8)    // 1 = Roster_Scan must rebuild the list
#ifdef RE_ENHANCEMENTS
#include <windows.h>
// The sizes the system reports for the monitor, smallest first, and always 640x480 and the size of the desktop. The four
// original sizes keep their ids, the others have width << 16 | height: a pilot's choice does not depend on the list. One
// that is not reported on this monitor becomes the next smaller one.
// The original's sizes below 640x480 (ids 0 to 4) are in the list too, reported or not, but can only be chosen with the
// passcode USEDAFORCE (pc_shell_fett.c). Without 320x400, which needs pixels twice as wide as high.
enum { MAX_RESOLUTIONS = 128 };
static u32 s_resolutions[MAX_RESOLUTIONS + 1][3];
static u32 s_resolutionCount;

static void Resolution_Add(u32 w, u32 h)
{
    if (w < h || w > 0x7fff || s_resolutionCount == MAX_RESOLUTIONS)
        return;
    u32 at = 0;
    while (at < s_resolutionCount && (s_resolutions[at][0] < w || (s_resolutions[at][0] == w && s_resolutions[at][1] < h)))
        at++;
    if (s_resolutions[at][0] == w && s_resolutions[at][1] == h)
        return;
    memmove(s_resolutions[at + 1], s_resolutions[at], (s_resolutionCount - at) * sizeof s_resolutions[0]);
    s_resolutionCount++;
    s_resolutions[at][0] = w;
    s_resolutions[at][1] = h;
    s_resolutions[at][2] = w << 16 | h;
    const u32* old = (const u32*)RE_ADDR(0x00603520);   // the original's rows {w, h, id}
    for (; old[0] != 0; old += 3)
        if (old[0] == w && old[1] == h)
            s_resolutions[at][2] = old[2];
}

u32* __cdecl Resolution_Table(void)
{
    if (s_resolutionCount == 0) {
        for (const u32* old = (const u32*)RE_ADDR(0x00603520); old[0] != 0 && old[2] <= 4; old += 3)
            Resolution_Add(old[0], old[1]);
        Resolution_Add(640, 480);
        Resolution_Add((u32)GetSystemMetrics(SM_CXSCREEN), (u32)GetSystemMetrics(SM_CYSCREEN));
        DEVMODEA dm;
        memset(&dm, 0, sizeof dm);
        dm.dmSize = sizeof dm;
        for (DWORD i = 0; EnumDisplaySettingsA(NULL, i, &dm); i++)
            if (dm.dmPelsWidth >= 640 && dm.dmPelsHeight >= 480)
                Resolution_Add(dm.dmPelsWidth, dm.dmPelsHeight);
        re_Log("%u resolutions\n", s_resolutionCount);
    }
    return s_resolutions[0];
}
#define g_Resolutions     (Resolution_Table())

// id if it is in the list, else the id of the largest entry that is no larger, from 640x480 on.
u32 __cdecl Resolution_Nearest(u32 id)
{
    u32 w = id >> 16, h = id & 0xffff;
    for (const u32* old = (const u32*)RE_ADDR(0x00603520); old[0] != 0; old += 3)
        if (old[2] == id) {
            w = old[0];
            h = old[1];
        }
    const u32* t = Resolution_Table();
    u32 best = 5;                        // 640x480
    for (; t[0] != 0; t += 3) {
        if (t[2] == id)
            return id;
        if (t[2] > 4 && t[0] <= w && t[1] <= h)
            best = t[2];
    }
    return best;
}
#else
#define g_Resolutions     RE_ARRAY(0x00603520, u32)   // rows of {w, h, id}, w == 0 ends
#endif
RE_VAR(0x00708638, void **, g_gameSvc);
RE_VAR(0x0064C724, void *, g_lngmMap);
#define g_FFJoystick0     RE_GLOBAL(0x0070438A, u8)    // g_InputDevices.joysticks[0].forceFeedback
RE_VAR(0x00703580, AppDescriptor, g_ShellDescriptor);   // frontend/main_frontend.c
#define g_ShellVsync g_ShellDescriptor.hal.vsync
#define g_AudioBits       g_ShellDescriptor.sound.qualityFlags
#define g_AudioRate       g_ShellDescriptor.sound.sampleRate
#define g_VideoWidth      g_ShellDescriptor.video.width
#define g_VideoHeight     g_ShellDescriptor.video.height
#define g_PathBuf         RE_ARRAY(0x00652F40, char)   // scratch for Roster_DeleteFiles
#define g_SavePathBuf     RE_ARRAY(0x00652F08, char)
#define g_BackupPathBuf   RE_ARRAY(0x00652F78, char)
#define g_CopyBuf         RE_ARRAY(0x00652ED0, u8)     // 50 byte chunk buffer of File_Move

static const char kPlayerFmt[] = ".\\PlayerProfiles\\Player_%.2d.sav";
static const char kBackupFmt[] = ".\\PlayerProfiles\\Backup\\Player_%.2d.bak";
#ifdef RE_ENHANCEMENTS
static const char kCodesFmt[] = ".\\PlayerProfiles\\Player_%.2d.codes";
#endif
static const char kProfilesDir[] = ".\\PlayerProfiles";
static const char kBackupDir[] = ".\\PlayerProfiles\\Backup";
static const char kCurrentPlayerKey[] = "CurrentPlayer";

// Fett database: +0x18 reads a value, +0x1c writes one (both cdecl, 5 args).
typedef void (__cdecl* FettGetFn)(s32 table, s32 a, s32 b, s32 c, void* out);
typedef void (__cdecl* FettSetFn)(s32 table, s32 a, s32 b, s32 c, s32 value);
static inline FettGetFn FettGet() { return (FettGetFn)g_gameSvc[6]; }
static inline FettSetFn FettSet() { return (FettSetFn)g_gameSvc[7]; }

// 004da1db: copies the video and hal descriptor fields of src into dst.
// Hooked in pc_shell_fett.c (Shell_CopyDisplayConfig; the descriptor is passed by value).

#ifdef RE_ENHANCEMENTS
// Force feedback of the joystick in use (the original looks at the first one), also when that is plugged in later.
void Settings_ApplyForceFeedback(void)
{
    if (g_CurrentPlayer < 0)
        return;
    gsys_FFSetDisabled(g_SelectedJoystick >= 4 || g_InputDevices.joysticks[g_SelectedJoystick].forceFeedback == 0 ||
                       g_Settings.deviceOptions[0][5] == 0);
}
#endif

// 004da20b: pushes the current pilot's ProfileSettings to the game globals and controller.
void __cdecl Settings_Apply()
{
    if (g_CurrentPlayer < 0)
        return;
    ProfileSettings* s = &g_Settings;

    // force feedback is disabled unless the device has it and the pilot enabled it
#ifdef RE_ENHANCEMENTS
    Settings_ApplyForceFeedback();
#else
    if (g_FFJoystick0 == 0)
        gsys_FFSetDisabled(1);
    else
        gsys_FFSetDisabled(s->deviceOptions[0][5] == 0);
#endif

    g_GameInfo.volume[0] = (u8)s->volume[0];
    g_GameInfo.volume[1] = (u8)s->volume[1];
    g_GameInfo.volume[2] = (u8)s->volume[2];
    Settings_ApplyAudio();

    if (s->vsync == 0) g_ShellVsync &= ~1u; else g_ShellVsync |= 1u;

#ifdef RE_ENHANCEMENTS
    s->resolutionId = Resolution_Nearest(s->resolutionId);
#endif
    int i = 0;
    while (g_Resolutions[i * 3 + 0] != 0) {
        if (s->resolutionId == g_Resolutions[i * 3 + 2]) {
            g_VideoWidth = (u16)g_Resolutions[i * 3 + 0];
            g_VideoHeight = (u16)g_Resolutions[i * 3 + 1];
            break;
        }
        i++;
    }
    if (g_Resolutions[i * 3 + 0] == 0) {   // not found (the original reads one row past the table)
        g_VideoWidth = 0x280;
        g_VideoHeight = 0x1e0;
    }

    if (s->generalOption[0] == 0) g_GameInfo.cheatFlags &= ~CTRLF_AUTO_PITCH; else g_GameInfo.cheatFlags |= CTRLF_AUTO_PITCH;
    if (s->generalOption[1] == 0) g_GameInfo.cheatFlags &= ~CTRLF_AUTO_LEVEL; else g_GameInfo.cheatFlags |= CTRLF_AUTO_LEVEL;
    if (s->generalOption[2] == 0) g_GameInfo.cheatFlags &= ~CTRLF_CROSSHAIRS; else g_GameInfo.cheatFlags |= CTRLF_CROSSHAIRS;
    if (s->generalOption[3] == 0) g_GameInfo.cheatFlags &= ~CTRLF_DISPLAYS; else g_GameInfo.cheatFlags |= CTRLF_DISPLAYS;
    // option 4 is inverted
    if (s->generalOption[4] == 0) g_GameInfo.flags |= GAMEF_NO_SUBTITLES; else g_GameInfo.flags &= ~GAMEF_NO_SUBTITLES;

    s->passcodeMask[0] = g_GameInfo.progressFlags;
    s->passcodeMask[1] = g_GameInfo.progressFlags2;
    s->passcode30 = (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_LOW_RESOLUTIONS)) != 0;

    if (g_OptSoundLevel < 0 && s->audioLowCost == 0)
        g_AudioBits |= 1;
    if (g_OptSoundFreq < 0)
        g_AudioRate = (s->audioQuality == 0) ? 0x2b11 : 0x5622;

    Ctrl_SetBindings(0, s->bindings[0], s->bindings[1], s->bindings[2], s->bindings[3],
                     s->bindings[4], s->axes[0], s->axes[1], (u8*)s->deviceOptions[0],
                     (u8*)s->deviceOptions[1]);
}
RE_HOOK(0x004DA20B, Settings_Apply);

// 004da4d6: reads the game globals back into the settings.
void __cdecl Shell_SettingsStore()
{
    g_Settings.volume[0] = g_GameInfo.volume[0];
    g_Settings.volume[1] = g_GameInfo.volume[1];
    g_Settings.volume[2] = g_GameInfo.volume[2];
    g_Settings.generalOption[0] = (g_GameInfo.cheatFlags & CTRLF_AUTO_PITCH) != 0;
    g_Settings.generalOption[1] = (g_GameInfo.cheatFlags & CTRLF_AUTO_LEVEL) != 0;
    g_Settings.generalOption[2] = (g_GameInfo.cheatFlags & CTRLF_CROSSHAIRS) != 0;
    g_Settings.generalOption[3] = (g_GameInfo.cheatFlags & CTRLF_DISPLAYS) != 0;
    g_Settings.generalOption[4] = (g_GameInfo.flags & GAMEF_NO_SUBTITLES) == 0;
}
RE_HOOK(0x004DA4D6, Shell_SettingsStore);

// 004da7fc: first PLAYERnn file number (0..10) not used by another roster entry.
void __cdecl Roster_AssignFileNumber(s32 index)
{
    for (int n = 0; n <= 10; n++) {
        int j = 0;
        while (j < g_PlayerCount && (j == index || g_Roster[j].fileNumber != n))
            j++;
        if (j == g_PlayerCount) {
            g_Roster[index].fileNumber = n;
            return;
        }
    }
}
RE_HOOK(0x004DA7FC, Roster_AssignFileNumber);

// 004da5bb: restores the default bindings/options of all five input sets through the Fett
// database, then picks a free file number for the current pilot.
#ifdef RE_V10
u32 __cdecl Shell_IsFastMachine(void);   // pc_shell_fett.c
#endif
void __cdecl Settings_ResetDefaults()
{
    s32 v;
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 0x22; j++) {
            FettGet()(SETCAT_DEFAULTS, SETCAT_BINDINGS, i, j, &v);
            FettSet()(SETCAT_BINDINGS, i, j, 0, v);
        }
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 5; j++) {
            FettGet()(SETCAT_DEFAULTS, SETCAT_AXES, i, j, &v);
            FettSet()(SETCAT_AXES, i, j, 0, v);
        }
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 6; j++) {
            FettGet()(SETCAT_DEFAULTS, SETCAT_DEVICES, i, j, &v);
            FettSet()(SETCAT_DEVICES, i, j, 0, v);
        }
    for (int i = 0; i < 5; i++)
        FettSet()(SETCAT_GENERAL, i, 0, 0, (s32)g_OptGeneral[i]);
#ifndef RE_V10
    if ((intptr_t)g_lngmMap > 0)   // quirk: signed compare of the pointer in the original
        FettSet()(SETCAT_GENERAL, 4, 0, 0, 1);
#endif
    FettGet()(SETCAT_DEFAULTS, SETCAT_GENERAL, 6, 0, NULL);   // quirk: null output pointer
    for (int i = 0; i < 5; i++)
        FettSet()(SETCAT_VIDEO, i, 0, 0, (s32)g_OptVideo[i]);
    for (int i = 0; i < 5; i++)
        FettSet()(SETCAT_AUDIO, i, 0, 0, (s32)g_OptAudio[i]);
    Roster_AssignFileNumber(g_CurrentPlayer);
#ifdef RE_V10
    if (Shell_IsFastMachine())                  // the same test, written out here in 1.0
        g_VsyncSetting = 0;         // g_Settings.vsync
#endif
}
RE_HOOK(0x004DA5BB, Settings_ResetDefaults);

#if defined(RE_EDITOR) || defined(RE_ENHANCEMENTS)
// The level editor's pilot (editor/editor.c), and RE_LEVEL's (main/GameLoop.c): the defaults that Settings_ResetDefaults gives a new pilot, written straight
// into g_Settings (Game_SetSetting's categories 0..5) and applied, without a roster entry or file. No pilot is current
// (g_CurrentPlayer -1), so nothing is ever saved over the real pilots.
void Settings_EditorDefaults(void)
{
    ProfileSettings* st = &g_Settings;
    s32 v;
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 0x22; j++) {
            FettGet()(SETCAT_DEFAULTS, SETCAT_BINDINGS, i, j, &v);
            st->bindings[i][j] = (u16)v;
        }
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 5; j++) {
            FettGet()(SETCAT_DEFAULTS, SETCAT_AXES, i, j, &v);
            st->axes[i][j] = (u16)v;
        }
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 6; j++) {
            FettGet()(SETCAT_DEFAULTS, SETCAT_DEVICES, i, j, &v);
            st->deviceOptions[i][j] = (u16)v;
        }
    for (int i = 0; i < 5; i++)
        st->generalOption[i] = g_OptGeneral[i];
    for (int i = 0; i < 5; i++)
        (&st->resolutionId)[i] = g_OptVideo[i];
    for (int i = 0; i < 5; i++)
        ((u32*)st)[i] = g_OptAudio[i];
    const s8 current = g_CurrentPlayer;
    g_CurrentPlayer = 0;                    // Settings_Apply does nothing without a pilot
    Settings_Apply();
    g_CurrentPlayer = current < 0 ? current : -1;
}
#endif

// 004dac3a: number of the 19 missions whose medal equals `medal` (progress by value).
s32 __cdecl Roster_CountMedals(ProfileProgress progress, s32 medal)
{
    u8 medals[20];
    Save_UnpackMedals(&progress, medals);
    s32 n = 0;
    for (int i = 0; i < 0x13; i++)
        if (medals[i] == (u8)medal)
            n++;
    return n;
}
RE_HOOK(0x004DAC3A, Roster_CountMedals);

// 004daaa2: GAME GetSetting category 6.
void __cdecl Roster_Query(s32 what, s32 index, s32 field, u32* out)
{
    switch (what) {
    case ROSTERCMD_COUNT: *out = g_PlayerCount; break;
    case ROSTERCMD_SELECT: *out = (u32)(s32)g_CurrentPlayer; break;
    case ROSTERCMD_NAME:
        switch (field) {
        case 0: *out = (u32)Clami_ValueOfPointer(&g_Roster[index]); break;
        case 1: *out = g_Roster[index].progress.missionsCompleted; break;
        case 2: *out = g_Roster[index].progress.rank; break;
        case 3: *out = Roster_CountMedals(g_Roster[index].progress, 3); break;
        case 4: *out = Roster_CountMedals(g_Roster[index].progress, 2); break;
        case 5: *out = Roster_CountMedals(g_Roster[index].progress, 1); break;
        case 6: *out = g_Roster[index].fromBackup; break;
        }
        break;
    case ROSTERCMD_PROGRESS:   // copies the current pilot's progress out
        memcpy(out, &g_Roster[(u8)g_CurrentPlayer].progress, sizeof(ProfileProgress));
        break;
    }
}
RE_HOOK(0x004DAAA2, Roster_Query);

// 004dafd6: deletes the profile and its backup.
void __cdecl Roster_DeleteFiles(s32 index)
{
    game_sprintf(g_PathBuf, kPlayerFmt, g_Roster[index].fileNumber);
    game_remove(g_PathBuf);
    game_sprintf(g_PathBuf, kBackupFmt, g_Roster[index].fileNumber);
    game_remove(g_PathBuf);
#ifdef RE_ENHANCEMENTS
    char path[48];
    game_sprintf(path, kCodesFmt, g_Roster[index].fileNumber);
    game_remove(path);
#endif
}
RE_HOOK(0x004DAFD6, Roster_DeleteFiles);

// 004db1df: copies `from` to `to` in 50 byte chunks, then removes `from`
// (turns the old save into the backup).
void __cdecl File_Move(const char* from, const char* to)
{
    GameFile* in = game_fopen(from, "rb");
    if (!in)
        return;
    GameFile* out = game_fopen(to, "wb");
    if (!out) {
        game_fclose(in);
        return;
    }
    u32 left = game_filelength(GAME_FILENO(in));
    while (left > 0x32) {
        game_fread(g_CopyBuf, 1, 0x32, in);
        game_fwrite(g_CopyBuf, 1, 0x32, out);
        left -= 0x32;
    }
    if (left != 0) {
        game_fread(g_CopyBuf, 1, left, in);
        game_fwrite(g_CopyBuf, 1, left, out);
    }
    game_fclose(in);
    game_fclose(out);
    game_remove(from);
}
RE_HOOK(0x004DB1DF, File_Move);

#ifdef RE_ENHANCEMENTS
int pc_gammaWorks;                          // pc_shell_fett.c: the renderer can set the gamma
#endif

#define RUMBLE_MARK(s) ((s)->deviceOptions[4][5])    // the game has no use for this option

#ifdef RE_ENHANCEMENTS
// ---- the passcodes of mods ----
// The pilot's file has a bit for each passcode, but the number of a mod's changes with the mods that are there. So these are kept
// beside it, one text a line. Those whose mod is not there now stay in the file for when it is back.
enum { MOD_CODES = (1u << (CHEAT_MOD_FIRST & 0x1f)) - 1u };     // of passcodeMask[1], all but the mods'
_Static_assert(CHEAT_MOD_FIRST > 32 && CHEAT_LIMIT == 64, "passcodeMask[1]");
static char s_absentCodes[32][12];      // of the pilot in g_Settings
static u32 s_numAbsent;

static bool Codes_Path(char* out, const char* profile)      // of a .sav or its backup
{
    const char* number = strstr(profile, "Player_");
    if (number == NULL)
        return false;
    game_sprintf(out, kCodesFmt, (number[7] - '0') * 10 + number[8] - '0');
    return true;
}

static void Codes_Load(const char* profile)
{
    char path[48], text[1024];
    g_Settings.passcodeMask[1] &= MOD_CODES;
    s_numAbsent = 0;
    GameFile* f = Codes_Path(path, profile) ? game_fopen(path, "rb") : NULL;
    if (f == NULL)
        return;
    const u32 n = game_fread(text, 1, sizeof text - 1, f);
    game_fclose(f);
    text[n] = 0;
    for (char* line = text; *line; ) {
        char* end = line + strcspn(line, "\r\n");
        char* next = end + strspn(end, "\r\n");
        *end = 0;
        if (line[0] && strlen(line) <= 10) {
            char typed[24];
            game_sprintf(typed, "%s----------", line);
            typed[10] = 0;
            const u8 cheat = Cheat_FindCode(typed);
            if (cheat < CHEAT_LIMIT)
                g_Settings.passcodeMask[cheat >> 5] |= 1u << (cheat & 0x1f);
            else if (s_numAbsent < 32)
                strcpy(s_absentCodes[s_numAbsent++], line);
        }
        line = next;
    }
}

static void Codes_Save(const char* profile)
{
    char path[48];
    if (!Codes_Path(path, profile))
        return;
    GameFile* f = NULL;
    for (u32 i = 0; i < CHEAT_LIMIT - CHEAT_MOD_FIRST + s_numAbsent; i++) {
        const char* code;
        if (i < CHEAT_LIMIT - CHEAT_MOD_FIRST)
            code = g_Settings.passcodeMask[1] >> ((CHEAT_MOD_FIRST & 0x1f) + i) & 1 ? Cheat_OwnText(CHEAT_MOD_FIRST + i) : "";
        else
            code = s_absentCodes[i - (CHEAT_LIMIT - CHEAT_MOD_FIRST)];
        if (!code[0])
            continue;
        if (f == NULL && (f = game_fopen(path, "wb")) == NULL)
            return;
        game_fwrite(code, 1, (u32)strlen(code), f);
        game_fwrite("\r\n", 1, 2, f);
    }
    if (f)
        game_fclose(f);
    else
        game_remove(path);
}
#endif

// 004db751: reads a ProfileFile into g_Roster[index] and g_Settings.
// Returns 0 on success, 1 on failure (missing, short read, version != 1.15).
u8 __cdecl Profile_Load(s32 index, const char* path)
{
    u32 version = 0;
    u8 failed = 0;
    GameFile* f = game_fopen(path, "rb");
    if (!f) {
        failed = 1;
    } else {
        if (game_fread(&version, 1, 4, f) == 0) {
            failed = 1;
        } else if (version == 0x1000f) {
            RosterEntry* r = &g_Roster[index];
            if (game_fread(r->name, 1, 0x14, f) == 0) failed = 1;
            if (game_fread(&r->rosterOrder, 1, 4, f) == 0) failed = 1;
            if (game_fread(&r->progress, 1, 0x44, f) == 0) failed = 1;
            if (game_fread(&g_Settings, 1, 0x388, f) == 0) failed = 1;
        } else {
            failed = 1;
        }
        game_fclose(f);
    }
    if (failed == 0) {
        gsys_LogPrintf("LoadPlayer: Found valid data in settings file \"%s\".  Version %d.%d\n",
                       path, version >> 16, version & 0xffff);
#ifdef RE_ENHANCEMENTS
        Codes_Load(path);
        pad_UpdateUntouched(&g_Settings);
#ifdef RE_SDL
        // Pads used to be taken for ones that cannot rumble, so pilots were saved with force feedback off without anybody's
        // choice. Those have no mark (Profile_Save) and get it on, as the defaults have it.
        if (RUMBLE_MARK(&g_Settings) == 0)
            g_Settings.deviceOptions[0][5] = 1;
#endif
        // A pilot saved where the gamma could not be set (-1: the video page hides its slider) gets the default, as the
        // start of the shell gives one, where it can now (the modern renderers, modern_SetGamma).
        if (pc_gammaWorks && g_Settings.gammaX10 == -1)
            g_Settings.gammaX10 = 13;
#endif
    } else if (version != 0) {
        gsys_LogPrintf("LoadPlayer: Nonexistant or Invalid RoguePC settings file \"%s\", using defaults.\n", path);
        gsys_LogPrintf("    Found version %d.%d, expecting version %d.%d.\n",
                       version >> 16, version & 0xffff, 1, 0xf);
    }
    return failed;
}
RE_HOOK(0x004DB751, Profile_Load);

// 004db8c4: writes a ProfileFile. Quirk: stores rosterOrder = index first.
// Returns 0 on success, 1 on failure.
u8 __cdecl Profile_Save(s32 index, const char* path)
{
    u32 version = 0x1000f;
    u8 failed = 0;
    GameFile* f = game_fopen(path, "wb");
    if (!f) {
        failed = 1;
    } else {
        RosterEntry* r = &g_Roster[index];
        if (game_fwrite(&version, 1, 4, f) == 0) failed = 1;
        if (game_fwrite(r->name, 1, 0x14, f) == 0) failed = 1;
        r->rosterOrder = index;
        if (game_fwrite(&r->rosterOrder, 1, 4, f) == 0) failed = 1;
        if (game_fwrite(&r->progress, 1, 0x44, f) == 0) failed = 1;
#if defined(RE_SDL) && defined(RE_ENHANCEMENTS)
        RUMBLE_MARK(&g_Settings) = 1;
#endif
#ifdef RE_ENHANCEMENTS
        const u32 codes = g_Settings.passcodeMask[1];
        g_Settings.passcodeMask[1] &= MOD_CODES;
#endif
        if (game_fwrite(&g_Settings, 1, 0x388, f) == 0) failed = 1;
        game_fclose(f);
#ifdef RE_ENHANCEMENTS
        g_Settings.passcodeMask[1] = codes;
        Codes_Save(path);
#endif
    }
    if (failed == 0)
        gsys_LogPrintf("SavePlayer: Saved player %d, file \"%s\", version %d.%d.\n",
                       index, path, version >> 16, version & 0xffff);
    else
        gsys_LogPrintf("SavePlayer: Couldn't write file \"%s\".  Disk full or file is READ-ONLY.\n", path);
    return failed;
}
RE_HOOK(0x004DB8C4, Profile_Save);

// 004db037: writes the current pilot (backing up the previous file first). Only the
// savable cheats stay in the saved passcode mask.
void __cdecl Roster_SaveCurrentPlayer()
{
    u32 mask0 = g_GameInfo.progressFlags;
    u32 mask1 = g_GameInfo.progressFlags2;
    if (g_PlayerCount == 0 || g_CurrentPlayer < 0)
        return;
    if (g_SettingsClean != 0) {
        g_GameInfo.progressFlags = g_Settings.passcodeMask[0];
        g_GameInfo.progressFlags2 = g_Settings.passcodeMask[1];
        return;
    }
    int index = g_CurrentPlayer;
    s32 fileNo = g_Roster[index].fileNumber;
    g_Settings.passcodeMask[0] = 0;
    g_Settings.passcodeMask[1] = 0;
    for (int bit = 0; bit < CHEAT_LIMIT; bit++) {
        u32 word = (bit >> 5) ? mask1 : mask0;
        if ((word & (1u << (bit & 0x1f))) && Cheat_IsSavable((u8)bit))
            g_Settings.passcodeMask[bit >> 5] |= 1u << (bit & 0x1f);
    }
    game_mkdir(kProfilesDir);
    game_mkdir(kBackupDir);
    game_sprintf(g_SavePathBuf, kPlayerFmt, fileNo);
    game_sprintf(g_BackupPathBuf, kBackupFmt, fileNo);
    File_Move(g_SavePathBuf, g_BackupPathBuf);
    if (Profile_Save(index, g_SavePathBuf) == 0)
        g_SettingsClean = 1;
    g_Settings.passcodeMask[0] = mask0;
    g_Settings.passcodeMask[1] = mask1;
    g_GameInfo.progressFlags = mask0;
    g_GameInfo.progressFlags2 = mask1;
}
RE_HOOK(0x004DB037, Roster_SaveCurrentPlayer);

// 004db616: fills order[11] with file numbers in rosterOrder order (-1 empty), compacted.
void __cdecl Roster_Sort(s32* order)
{
    s32 count = g_PlayerCount;
    for (int i = 0; i < 11; i++)
        order[i] = -1;
    for (int i = 0; i < count; i++) {
        s32 pos = (s32)g_Roster[i].rosterOrder;
        while (pos < count && order[pos] != -1)
            pos++;
        if (pos == 11) {
            pos = (s32)g_Roster[i].rosterOrder;
            do {
                pos--;
                if (pos < 0) break;
            } while (order[pos] != -1);
        }
        order[pos] = g_Roster[i].fileNumber;
    }
    u32 out = 0;
    for (int i = 0; i < 11; i++) {
        if (order[i] != -1) {
            order[out] = order[i];
            out++;
            if ((s32)out < i)
                order[i] = -1;
        }
    }
}
RE_HOOK(0x004DB616, Roster_Sort);

// 004db2df: loads every profile of .\PlayerProfiles (falling back to the backups) when a rescan
// is requested, otherwise reloads the current pilot's settings.
void __cdecl Roster_Scan()
{
    char path[52];
    if (g_RescanRoster == 0) {
        if (g_PlayerCount != 0) {
            if (g_SettingsLoaded == 0 && g_CurrentPlayer >= 0) {
                int index = g_CurrentPlayer;
                game_sprintf(path, kPlayerFmt, g_Roster[index].fileNumber);
                if (Profile_Load(index, path) == 0) {
                    g_SettingsLoaded = 1;
                } else {
                    game_sprintf(path, kBackupFmt, g_Roster[index].fileNumber);
                    if (Profile_Load(index, path) == 0)
                        g_SettingsLoaded = 1;
                    else
                        Settings_ResetDefaults();
                }
            }
            if (g_SettingsLoaded != 0) {
                g_GameInfo.progressFlags = g_Settings.passcodeMask[0];
                g_GameInfo.progressFlags2 = g_Settings.passcodeMask[1];
            }
        }
        return;
    }

    g_RescanRoster = 0;
    s32 order[11];
    s32 n = 0;
    for (int file = 0; file < 11; file++) {
        game_sprintf(path, kPlayerFmt, file);
        if (Profile_Load(n, path) == 0) {
            g_Roster[n].fileNumber = file;
            n++;
        } else {
            game_sprintf(path, kBackupFmt, file);
            if (Profile_Load(n, path) == 0) {
                g_Roster[n].fileNumber = file;
                n++;
            }
        }
    }
    g_PlayerCount = n;
    Roster_Sort(order);
    n = 0;
    for (int i = 0; i < g_PlayerCount; i++) {
        s32 file = order[i];
        game_sprintf(path, kPlayerFmt, file);
        if (Profile_Load(n, path) == 0) {
            g_Roster[n].fileNumber = file;
            g_Roster[n].fromBackup = 0;
            n++;
        } else {
            game_sprintf(path, kBackupFmt, file);
            if (Profile_Load(n, path) == 0) {
                // restore the primary file from the backup
                game_sprintf(path, kPlayerFmt, file);
                g_Roster[n].fileNumber = file;
                g_Roster[n].fromBackup = 1;
                Profile_Save(n, path);
                n++;
            }
        }
    }
    g_PlayerCount = n;
    g_SettingsLoaded = 0;
    PcRegistry_ReadValue((u8*)&g_CurrentPlayer, kCurrentPlayerKey, 4);
    if (g_CurrentPlayer < 0)
        g_CurrentPlayer = -1;
    else if (g_PlayerCount <= g_CurrentPlayer)
        g_CurrentPlayer = (s8)(g_PlayerCount - 1);
}
RE_HOOK(0x004DB2DF, Roster_Scan);

#ifdef RE_ENHANCEMENTS
// Reads the current pilot's file into g_Settings and nothing else (pc_shell_fett.c, at the start).
bool __cdecl Profile_LoadCurrent(void)
{
    char path[52];
    game_sprintf(path, kPlayerFmt, g_Roster[g_CurrentPlayer].fileNumber);
    return Profile_Load(g_CurrentPlayer, path) == 0;
}
#endif

// 004daf0c: saves, loads src, copies its roster entry to dst (optionally with a new file number
// and name), saves as dst and reloads the previous pilot.
void __cdecl Roster_CopyPlayer(s32 dst, s32 src, u8 newFile, const char* name)
{
    Roster_SaveCurrentPlayer();
    s8 previous = g_CurrentPlayer;
    g_CurrentPlayer = (s8)src;
    g_SettingsLoaded = 0;
    Roster_Scan();
    memcpy(&g_Roster[dst], &g_Roster[src], sizeof(RosterEntry));
    g_CurrentPlayer = (s8)dst;
    if (newFile != 0)
        Roster_AssignFileNumber(dst);
    if (name != 0) {
        strcpy(g_Roster[dst].name, name);
        strcpy(g_Roster[dst].progress.pilotName, name);
    }
    g_SettingsClean = 0;
    Roster_SaveCurrentPlayer();
    g_SettingsLoaded = 0;
    g_CurrentPlayer = previous;
    Roster_Scan();
}
RE_HOOK(0x004DAF0C, Roster_CopyPlayer);

// 004dac97: GAME SetSetting category 6. 1 select pilot `arg`, 2 rename (flag 0), 3 delete the
// current pilot, 4 create with name `arg`, 5 clone `index` with name `arg`, 6 set current
// progress from the 0x44 byte block `arg`. Always rewrites the registry CurrentPlayer.
void __cdecl Roster_Command(s32 op, s32 index, s32 flag, s32 arg)
{
    s32 dst = g_PlayerCount;
    switch (op) {
    case ROSTERCMD_SELECT:
        Roster_SaveCurrentPlayer();
        if (g_CurrentPlayer != arg) {
            g_CurrentPlayer = (s8)arg;
            g_SettingsLoaded = 0;
            g_SettingsClean = 1;
        }
        break;
    case ROSTERCMD_NAME:
        if (flag == 0)
            strcpy(g_Roster[index].name, Clami_PointerOfValue(arg));
        g_SettingsClean = 0;
        break;
    case ROSTERCMD_DELETE:
        if (g_PlayerCount > 0) {
            Roster_DeleteFiles(g_CurrentPlayer);
            g_SettingsClean = 1;
            for (s32 i = g_CurrentPlayer; i < g_PlayerCount - 1; i++)
                Roster_CopyPlayer(i, i + 1, 0, 0);
            g_PlayerCount--;
            if (g_CurrentPlayer == g_PlayerCount)
                g_CurrentPlayer--;
        }
        break;
    case ROSTERCMD_CREATE:
        Roster_SaveCurrentPlayer();
        if (g_PlayerCount < MAX_SAVE_SLOT) {
            s32 slot = g_PlayerCount;
            s32 previous;
            s32 name;                   // the address as a script value
            g_PlayerCount++;
            FettGet()(SETCAT_ROSTER, ROSTERCMD_SELECT, 0, 0, &previous);
            FettSet()(SETCAT_ROSTER, ROSTERCMD_SELECT, 0, 0, slot);
            FettSet()(SETCAT_ROSTER, ROSTERCMD_NAME, slot, 0, arg);
            Settings_ResetDefaults();
            FettGet()(SETCAT_ROSTER, ROSTERCMD_NAME, slot, 0, &name);
            Save_NewGame(Clami_PointerOfValue(name), (u8)slot);
            FettSet()(SETCAT_ROSTER, ROSTERCMD_SELECT, 0, 0, previous);
        }
        break;
    case ROSTERCMD_CLONE:
        if (g_PlayerCount < MAX_SAVE_SLOT) {
            g_PlayerCount++;
            Roster_CopyPlayer(dst, index, 1, Clami_PointerOfValue(arg));
        }
        break;
    case ROSTERCMD_PROGRESS:
        memcpy(&g_Roster[(u8)g_CurrentPlayer].progress, Clami_PointerOfValue(arg), 0x44);
        g_SettingsClean = 0;
        break;
    }
    PcRegistry_WriteValue((u8*)&g_CurrentPlayer, kCurrentPlayerKey, 4);
}
RE_HOOK(0x004DAC97, Roster_Command);
