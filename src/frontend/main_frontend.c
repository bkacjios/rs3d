// frontend/main_frontend.c: front-end helpers (cheat session flags, craft availability per level,
// attract demo cycling, next-state table). Frontend_Run itself (0043c230) stays original for now.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\main_frontend.c.
#include "frontend/common.h"
#include "vr/vr.h"
#include "craft/slave1.h"
#include <stdio.h>
#include "dx_glue/menu_scale.h"   // RE_ENHANCEMENTS: menus at the chosen resolution
#ifdef RE_ENHANCEMENTS
#include "craft/mod_ships.h"
#endif


RE_FUNC(0x00584570, u8, __cdecl, gsys_GetMemoryModel, (void));
RE_FUNC(0x0048CD2A, const char*, __cdecl, TextRes_GetString, (s32 index));

// Cheat flag bits that a pilot's unlocks may set (not the session toggles): 0xfffc00
// 0043bf08: remember them when the frontend is entered
void __cdecl Cheat_SaveSessionFlags(void)
{
    g_SavedCheatFlags = g_GameInfo.cheatFlags & CTRLF_PILOT;
}
RE_HOOK(0x0043BF08, Cheat_SaveSessionFlags);

// 0043bf1c: keep only the flags that were already set at Cheat_SaveSessionFlags time
void __cdecl Cheat_RestoreSessionFlags(void)
{
    g_GameInfo.cheatFlags = (g_GameInfo.cheatFlags & CTRLF_PILOT & g_SavedCheatFlags) |
                            (g_GameInfo.cheatFlags & ~CTRLF_PILOT);
}
RE_HOOK(0x0043BF1C, Cheat_RestoreSessionFlags);

// 0043bf5a: finishing certain missions unlocks a craft / feature (4 -> 0x2000, 9 -> 0x800)
void __cdecl Cheat_NoteUnlock(s8 which)
{
    if (which == 4)
        g_GameInfo.cheatFlags |= CTRLF_ADV_TORPEDOES;
    if (which == 9)
        g_GameInfo.cheatFlags |= CTRLF_ADV_MISSILES;
}
RE_HOOK(0x0043BF5A, Cheat_NoteUnlock);

// 0043bf96: text announcing the cheat flags set since Cheat_SaveSessionFlags ("<head> <what>").
// Returns the shared buffer, or NULL when nothing new. Only the last flag's text survives.
char* __cdecl Cheat_GetUnlockMessage(s8 which)
{
    char* buf = (char*)RE_ADDR(0x00647C50);
    u32 added = g_GameInfo.cheatFlags & CTRLF_PILOT & ~g_SavedCheatFlags;
    bool special = (which == 4 || which == 9);
    const char* head = TextRes_GetString(0xd6 - (special ? 0 : 1));
    if (added & CTRLF_ADV_BLASTERS)      sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x4d));
    if (added & CTRLF_ADV_MISSILES)      sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x50));
    if (added & CTRLF_SEEKER_MISSILES)   sprintf(buf, "%s %s", head, TextRes_GetString(0x51));
    if (added & CTRLF_ADV_TORPEDOES)     sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x53));
    if (added & CTRLF_SEEKER_TORPEDOES)  sprintf(buf, "%s %s", head, TextRes_GetString(0x55));
    if (added & CTRLF_SEEKER_CLUSTER)    sprintf(buf, "%s %s", head, TextRes_GetString(0x56));
    if (added & CTRLF_ADV_BOMBS)         sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x52));
    if (added & CTRLF_ADV_SHIELD)        sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x4c));
    return added ? buf : NULL;
}
RE_HOOK(0x0043BF96, Cheat_GetUnlockMessage);

// 0043c1c2
bool __cdecl Frontend_IsLowMemory(void)
{
    return gsys_GetMemoryModel() == 1;
}
RE_HOOK(0x0043C1C2, Frontend_IsLowMemory);

// 0043c1d9: attract-mode demo sequencing. demoIndex counts 0..4 (5 demos of a set), the set
// counter (GameInfo.demoSet) counts 0..4 sets. The return value is the number of the demo to play
// (or the set number when a set just wrapped).
u32 __cdecl Demo_NextIndex(void)
{
    u32 r = (u32)(g_GameInfo.demoIndex + 1) / 6;
    g_GameInfo.demoIndex = (u8)((g_GameInfo.demoIndex + 1) % 6);
    if (g_GameInfo.demoIndex == 5) {
        r = g_GameInfo.demoSet;
        if (g_GameInfo.demoSet < 4) {
            g_GameInfo.demoSet++;
            g_GameInfo.demoIndex = 0;
        } else {
            g_GameInfo.demoSet = 0;
        }
    }
    return r;
}
RE_HOOK(0x0043C1D9, Demo_NextIndex);

// Craft selection mask of the hangar: CRAFTBIT_. Replaying a finished level adds the Naboo starfighter,
// cheats add craft, some levels restrict the set.
static u32 CraftMaskLevelRestrictions(u32 m, u32 level)
{
    if (level == LEVEL_TALORAAN) m &= ~(CRAFTBIT_VWING | CRAFTBIT_SPEEDER);
#ifdef RE_V10
    if (level == LEVEL_BONUS_2) m &= CRAFTBIT_XWING;
#else
    if (level == LEVEL_BONUS_2) m &= CRAFTBIT_XWING | CRAFTBIT_NABOO;
#endif
    if (level == LEVEL_KESSEL_1) m &= CRAFTBIT_XWING | CRAFTBIT_YWING;
    if (level == LEVEL_CORELLIA || level == LEVEL_CONSTRUCTION_YARDS || level == LEVEL_FEST || level == LEVEL_BONUS_3) m &= CRAFTBIT_SPEEDER;
    if (level == LEVEL_BONUS_1) m &= CRAFTBIT_T16;
    return m;
}

#ifdef RE_ENHANCEMENTS
u32 __cdecl Level_GetCraftMask(u32 level);

// Each has a passcode of its own; a mod's ship may have none. The bomber is there when the Y-wing can be chosen; Slave I may go where the Naboo starfighter may, the others where
// the interceptor may, whether those are unlocked or not.
u32 tie_ShipsFor(u32 level)
{
    static const struct { u8 cheat, variant; u16 like; } ships[] = {
        {CHEAT_TIE_FIGHTER, TIEV_FIGHTER, CRAFTBIT_TIE},
        {CHEAT_TIE_BOMBER, TIEV_BOMBER, CRAFTBIT_YWING},
        {CHEAT_CLOUD_CAR, TIEV_CLOUD_CAR, CRAFTBIT_TIE},
#ifdef RE_SLAVE1
        {CHEAT_SLAVE1, SHIP_ID_SLAVE1, CRAFTBIT_NABOO},
#endif
    };
    const u32 crafts = CraftMaskLevelRestrictions(CRAFTBIT_TIE | CRAFTBIT_NABOO, level) |
                       (Level_GetCraftMask(level) & ~(u32)(CRAFTBIT_TIE | CRAFTBIT_NABOO));
    u32 m = 0;
    for (u32 i = 0; i < sizeof ships / sizeof ships[0]; i++)
        if ((g_ProgressWords[CHEAT_WORD(ships[i].cheat)] & CHEAT_BIT(ships[i].cheat)) && (crafts & ships[i].like))
            m |= 1u << ships[i].variant;
    m |= modship_Here(crafts);
    return m;
}
#endif

// 0043cec8
u32 __cdecl Level_GetCraftMask(u32 level)
{
    u32 m = 1u << (g_LevelDefaultCraft[level] & 0x1f);
    if (g_HighestLevel > 4 && level < g_HighestLevel && (m & CRAFTBIT_XAV_WING)) m |= CRAFTBIT_AWING;
    if (g_HighestLevel > 9 && level < g_HighestLevel && (m & CRAFTBIT_XAV_WING)) m |= CRAFTBIT_VWING;
    if (g_HighestLevel > 0xe && level < g_HighestLevel && (m & CRAFTBIT_XAV_WING)) m |= CRAFTBIT_XWING;
    if (g_GameInfo.cheatFlags & CTRLF_ALL_CRAFT) m |= CRAFTBIT_STANDARD;
    if ((g_ProgressWords[0] & CHEAT_BIT(CHEAT_FALCON)) || (g_GameInfo.cheatFlags & CTRLF_FALCON)) m |= CRAFTBIT_FALCON;
    if ((g_ProgressWords[0] & CHEAT_BIT(CHEAT_TIE)) || (g_GameInfo.cheatFlags & CTRLF_TIE)) m |= CRAFTBIT_TIE;
#ifndef RE_V10
    if (level < g_HighestLevel) m |= CRAFTBIT_NABOO;
#endif
    return CraftMaskLevelRestrictions(m, level);
}
RE_HOOK(0x0043CEC8, Level_GetCraftMask);

// 0043d04a: same without the progress based craft (used when the level is not yet reached)
u32 __cdecl Level_GetCraftMaskBasic(s32 level)
{
    u32 m = 1u << (g_LevelDefaultCraft[level] & 0x1f);
    if (m & CRAFTBIT_XAV_WING) m |= CRAFTBIT_XAV_WING;
    if (g_GameInfo.cheatFlags & CTRLF_ALL_CRAFT) m |= CRAFTBIT_STANDARD;
    if ((g_ProgressWords[0] & CHEAT_BIT(CHEAT_FALCON)) || (g_GameInfo.cheatFlags & CTRLF_FALCON)) m |= CRAFTBIT_FALCON;
    if ((g_ProgressWords[0] & CHEAT_BIT(CHEAT_TIE)) || (g_GameInfo.cheatFlags & CTRLF_TIE)) m |= CRAFTBIT_TIE;
#ifndef RE_V10
    if (m & CRAFTBIT_XWING) m |= CRAFTBIT_NABOO;
#endif
    return CraftMaskLevelRestrictions(m, (u32)level);
}
RE_HOOK(0x0043D04A, Level_GetCraftMaskBasic);

// 0043d15c: first level of each chapter -> chapter number, else 0xff
u32 __cdecl Frontend_LevelToChapter(u8 level)
{
    switch (level) {
        case LEVEL_MOS_EISLEY: return 0;
        case LEVEL_JADE_MOON: return 1;
        case LEVEL_TALORAAN: return 2;
        case LEVEL_CALAMARI: return 3;
    }
    return 0xff;
}
RE_HOOK(0x0043D15C, Frontend_LevelToChapter);

// 0043d1bd: type of the craft's secondary weapon, 0xff for none: 1 ion cannon, 2 missiles, 3 seeker missiles, 4 bombs,
// 5 proton torpedoes, 6 tow cable, 7 cluster missiles, 8 seeker torpedoes, 9 seeker cluster missiles. The X-wing has the
// ion cannon on level 8. The bits 0x1000, 0x4000 and 0x8000 of cheatFlags give the seeker version. The words read are
// 0070423c + player*4, which is only meaningful for player 0.
u32 __cdecl Craft_GetSecondaryWeapon(s8 level, s8 craft, u32 player)
{
    s8 weapon = -1;
    switch (craft) {
        case CRAFT_XWING: weapon = SECONDARY_TORPEDO; break;
        case CRAFT_YWING: weapon = SECONDARY_BOMB; break;
        case CRAFT_AWING: weapon = SECONDARY_MISSILE; break;
        case CRAFT_VWING: weapon = SECONDARY_CLUSTER; break;
        case CRAFT_SPEEDER: weapon = SECONDARY_TOW_CABLE; break;
        case CRAFT_FALCON: weapon = SECONDARY_HOMING_TORPEDO; break;
#ifdef RE_ENHANCEMENTS
        case CRAFT_TIE: weapon = tie_Variant()->secondary; break;
#else
        case CRAFT_TIE: weapon = -1; break;
#endif
        case CRAFT_T16: weapon = -1; break;
#ifdef RE_SLAVE1
        case CRAFT_NABOO: weapon = g_Slave1Selected ? SECONDARY_CLUSTER : SECONDARY_HOMING_TORPEDO; break;
#else
        case CRAFT_NABOO: weapon = SECONDARY_HOMING_TORPEDO; break;
#endif
    }
    if (level == LEVEL_KESSEL_1 && craft == CRAFT_XWING)
        weapon = SECONDARY_CHARGED;
    const u32* flags = (const u32*)RE_ADDR(0x0070423C);
    u32 f = flags[player & 0xff];
    if (weapon == SECONDARY_MISSILE && (f & CTRLF_SEEKER_MISSILES)) weapon = SECONDARY_HOMING_MISSILE;
    if (weapon == SECONDARY_TORPEDO && (f & CTRLF_SEEKER_TORPEDOES)) weapon = SECONDARY_HOMING_TORPEDO;
    if (weapon == SECONDARY_CLUSTER && (f & CTRLF_SEEKER_CLUSTER)) weapon = SECONDARY_HOMING_CLUSTER;
    return (u32)(u8)weapon;
}
RE_HOOK(0x0043D1BD, Craft_GetSecondaryWeapon);

// 0043d2e0: index of the last pilot whose biography can be read (the sixth comes with level 5)
u32 __cdecl Frontend_GetLastBiography(u8 level)
{
    return level < 5 ? 4 : 5;
}
RE_HOOK(0x0043D2E0, Frontend_GetLastBiography);

// ---------------------------------------------------------------------------------------------
// Screen state machine
// ---------------------------------------------------------------------------------------------

// Originals called from the screen state machine (all cdecl unless noted; the screens are not decompiled yet).
RE_FUNC(0x00592E45, void, __cdecl, sndSilence, (void));
RE_FUNC(0x00593788, u8, __cdecl, sndIsIdle, (void));
RE_FUNC(0x00588070, void, __fastcall, gsys_ChangeMode, (void* video, void* hal, void* sound));
RE_FUNC(0x00586B90, int, __stdcall, gsys_RegisterResource, (const char* name));
RE_FUNC(0x00586D40, void, __stdcall, gsys_UnregisterResource, (int group));
RE_FUNC(0x00488860, void, __cdecl, SongMgr_Stub0, (int arg));
RE_FUNC(0x0048886A, void, __cdecl, SongMgr_Stub1, (void));
RE_FUNC(0x0045D2B0, void, __cdecl, Audio_LoadSoundBanks, (void));
RE_FUNC(0x0045D440, void, __cdecl, Audio_Shutdown, (void));
RE_FUNC(0x0048CCF2, void, __cdecl, TextRes_LoadGame, (const char* name));
RE_FUNC(0x0048CE2C, void, __cdecl, TextRes_Free, (void));
RE_FUNC(0x00428840, void, __cdecl, Fade_Init, (void));
RE_FUNC(0x0056E7C0, void, __cdecl, hal_BackendEndScene, (void));
RE_FUNC(0x004DBF00, void, __cdecl, PC_StartShell, (void));
RE_FUNC(0x004DC052, void, __cdecl, FettMain_ShutdownFett, (void));
RE_FUNC(0x004DC09A, u16, __cdecl, FettMain_FruteLoop, (u32 arg, u32 freeMask));
s32 __cdecl AddCraft_LoadKoelsch(s32 a);   // src/add_craft/add_craft.c
u32 __cdecl Frontend_DebugMenu(u8 kind, const char* title);
RE_FUNC(0x0044AEA0, void, __cdecl, Title_Run, (u8 arg0, u8 mode));
RE_FUNC(0x00457046, void, __cdecl, Tally_Run, (u8 arg0, void* stats, u8 level, u8 arg));
RE_FUNC(0x0043EC30, void, __cdecl, Scroller_Run, (u8 arg0, u8 chapter));
RE_FUNC(0x00459483, void, __cdecl, Credits_Run, (u8 arg0));
RE_FUNC(0x0045B1F2, void, __cdecl, Intro_Run, (void));
RE_FUNC(0x0045B880, void, __cdecl, Ending_Run, (u8 arg0));
RE_FUNC(0x004413D5, void, __cdecl, Hangar_Init, (u8 a, s8 level, u32 craftMask, u8 index));
RE_FUNC(0x00443070, u32, __cdecl, Hangar_Run, (u8 index));
RE_FUNC(0x004435E3, void, __cdecl, Hangar_Shutdown, (void));
#ifdef RE_SLAVE1
bool Hangar_Slave1Shown(void);   // select_craft.c
#endif
RE_FUNC(0x00447680, void, __cdecl, Bridge_Init, (u8 curLevel, u32 firstMask, u32 lastMask));
RE_FUNC(0x00447F9F, s32, __cdecl, Bridge_Run, (void));
RE_FUNC(0x0044828A, void, __cdecl, Bridge_Shutdown, (void));
RE_FUNC(0x00475037, void, __cdecl, Debug_ScreenshotKey, (void));

void __cdecl Save_ClearDirtyFlag(void);     // load_save.c
void __cdecl Save_ResetPakState(void);      // load_save.c
void __cdecl Input_ClearMenuKeys(void);     // queue.c

// The AppDescriptor is passed BY VALUE: 19 dwords on the stack in the original.
RE_FUNC(0x004DA1DB, void, __cdecl, Shell_CopyDisplayConfig, (AppDescriptor* dst, AppDescriptor src));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));

RE_VAR(0x005F8898, AppDescriptor, g_AppDescriptor);
RE_VAR(0x00647C98, AppDescriptor, g_SavedAppDescriptor);    // copy taken on entry, restored on exit
RE_VAR_DEF(0x00647C98, 0x4c, AppDescriptor, g_SavedAppDescriptor);
RE_VAR(0x00703580, AppDescriptor, g_ShellDescriptor);       // the shell loop's own
RE_VAR_DEF(0x00703580, 0x4c, AppDescriptor, g_ShellDescriptor);
#define g_Unk704963         RE_GLOBAL(0x00704963, u8)    // only ever set to 0
RE_VAR(0x00704CD8, VideoDeviceList *, g_VideoDeviceList);
#define g_DemoLevelTable    RE_ARRAY(0x005F1020, u8)         // level of each attract demo
typedef struct ScreenMode {
    u16 width, height;      // +0x00
    u16 borderTop, borderBottom;    // +0x04 AppHalConfig
    u8  soundEnabled;       // +0x08
    u8  voices;             // +0x09
    u8  channels;           // +0x0a
    u8  unk_0b[3];
} ScreenMode;
RE_LAYOUT(ScreenMode, 14);
#define g_ScreenModes       RE_ARRAY(0x005F0F40, ScreenMode) // [frontend state]

// Per frontend state video/audio mode, from the table at 005f0f40 (14 bytes per state).
static void Frontend_ApplyScreenMode()
{
    const ScreenMode* e = &g_ScreenModes[g_FrontendState];
    AppDescriptor* d = &g_AppDescriptor;
    d->video.width = e->width;
    d->video.height = e->height;
    d->hal.borderTop = e->borderTop;
    d->hal.borderBottom = e->borderBottom;
    d->sound.enabled = e->soundEnabled;
    d->sound.voices = e->voices;
    d->sound.channels = e->channels;
    // wait for the vertical retrace: the pilot's setting, but never in the shell/title states with Glide
    u32* vsync = &d->hal.vsync;
#ifndef RE_V10
    bool forceOff = false;
    if (g_VsyncSetting != 0) {
        u8 device = d->hal.videoDevice;
        if (g_VideoDeviceList->driverType[device] == 1) {
            u32 st = g_FrontendState;
            if (st == 1 || (st > 2 && st < 0xe))
                forceOff = true;
        }
    }
    if (forceOff)
        *vsync &= ~1u;
    else
#endif
    if (g_VsyncSetting != 0)
        *vsync |= 1;
    else
        *vsync &= ~1u;
}

// Start the demo of the current attract index: level from the demo table, default craft of that level.
static void Frontend_StartDemo()
{
    g_GameInfo.level = g_DemoLevelTable[g_GameInfo.demoIndex];
    g_GameInfo.craft = (u8)g_LevelDefaultCraft[g_GameInfo.level];
    g_GameInfo.difficulty = 0;
#ifdef RE_SLAVE1
    g_Slave1Selected = false;
#endif
}

// 0043c97e: level select (the "bridge"). The player may pick levels up to the highest unlocked one
// (15 at most; cheats/progress bits extend it to the bonus levels 16, 17, 18). Returns false on back.
// `info` points at the level byte (GameInfo.level). The 2nd parameter is passed on to Bridge_Init.
bool __cdecl Frontend_SelectLevel(u8* info, u8 bridgeArg)
{
    u32 highest = g_HighestLevel;
    if (highest > 0xf)
        highest = 0xf;
    if (g_ProgressWords[0] & CHEAT_BIT(CHEAT_LEVELS_STORY))
        highest = 0xf;
    if ((g_GameInfo.cheatFlags & CTRLF_LEVEL_16) || (g_ProgressWords[0] & CHEAT_BIT(CHEAT_LEVELS_TO_16)))
        highest = 0x10;
    if ((g_GameInfo.cheatFlags & CTRLF_LEVEL_17) || (g_ProgressWords[0] & CHEAT_BIT(CHEAT_LEVELS_TO_17)))
        highest = 0x11;
    if ((g_GameInfo.cheatFlags & CTRLF_LEVEL_18) || (g_ProgressWords[0] & CHEAT_BIT(CHEAT_LEVELS_ALL)))
        highest = 0x12;
    u32 current = (*info > highest) ? highest : *info;
    Bridge_Init(bridgeArg, 1u << (current & 0x1f), (1u << ((highest + 1) & 0x1f)) - 1);
    s32 r;
    do {
        r = Bridge_Run();
        Debug_ScreenshotKey();
    } while (r == 0xffffff);
    Bridge_Shutdown();
    if (r != 0xfffffe) {
        *info = (u8)r;
        info[2] = 0;
    }
    return r != 0xfffffe;
}
RE_HOOK(0x0043C97E, Frontend_SelectLevel);

// 0043cab5: craft select (hangar) for level `index`. Returns false on back.
bool __cdecl Frontend_SelectCraft(GameInfo* info, u8 level, u32 index)
{
    u32 mask = Level_GetCraftMask(index);
    Hangar_Init(level, (s8)g_LevelDefaultCraft[index], mask, (u8)index);
    u32 r;
    do {
        r = Hangar_Run((u8)index);
        Debug_ScreenshotKey();
    } while (r == 0xffffff);
    Hangar_Shutdown();
    if (r != 0xfffffe)
        info->craft = (u8)r;
#ifdef RE_SLAVE1
    g_Slave1Selected = r == 8 && Hangar_Slave1Shown();
#endif
    return r != 0xfffffe;
}
RE_HOOK(0x0043CAB5, Frontend_SelectCraft);

// 0043c230: the front-end state machine. Runs screens until a mission is chosen (state 0xe/0xf).
// States: see docs/frontend.md. startState/arg come from the main loop (arg is passed to Title_Run
// and Tally_Run: why the shell/tally is entered). Leaves the chosen craft's weapon in
// GameInfo.secondaryWeapon.
void __cdecl Frontend_Run(GameInfo* info, u8 startState, s32 arg)
{
    bool introPlayed = false;
    g_FrontendState = startState;
    g_FrontendActive = 1;
#ifdef RE_ENHANCEMENTS
    menuScale_LeaveMission(&g_AppDescriptor.video.width, &g_AppDescriptor.video.height);
#endif
    hal_MemCopy(&g_SavedAppDescriptor, &g_AppDescriptor, sizeof(AppDescriptor));
    Input_ClearMenuKeys();
    for (;;) {
        sndSilence();
        while (sndIsIdle() == 0) {
        }
        Frontend_ApplyScreenMode();
#ifdef RE_ENHANCEMENTS
        // the pilot's resolution, which the original uses for missions only
        menuScale_Wide(g_FrontendState <= 1);   // hangar and level select
        menuScale_Request(g_SavedAppDescriptor.video.width, g_SavedAppDescriptor.video.height);
#endif
        gsys_ChangeMode(&g_AppDescriptor.video, &g_AppDescriptor.hal, &g_AppDescriptor.sound);
        SongMgr_Stub0(1);
        g_LevelResGroup = gsys_RegisterResource("data");
#ifndef RE_V10
        gsys_RegisterResource("data2");
#endif
        Audio_LoadSoundBanks();
        TextRes_LoadGame("front_TXT");
        Save_ClearDirtyFlag();
        Fade_Init();

        switch (g_FrontendState) {
        case 0: {   // hangar: pick the craft, then the scroller (chapter intro) or the mission directly
#ifndef RE_V10
            g_NabooKey = AddCraft_LoadKoelsch(0);
#endif
            if (!Frontend_SelectCraft(info, 0, info->level)) {
                g_FrontendState = 1;
            } else {
                g_FrontendState = (Frontend_LevelToChapter(info->level) == 0xff) ? 0xe : 7;
            }
            break;
        }
        case 1: {   // shell: level select
            PC_StartShell();
            if (!Frontend_SelectLevel(&info->level, 0)) {
                g_FrontendState = 2;
                g_ShellQuitState = 2;
            } else if (info->level == LEVEL_BONUS_1) {
                g_GameInfo.craft = CRAFT_T16;
                g_FrontendState = (Frontend_LevelToChapter(info->level) == 0xff) ? 0xe : 7;
            } else {
                g_FrontendState = 0;
            }
            break;
        }
        case 2: {   // title menu through the Fett shell loop
#ifdef RE_N64
            // N64 0x800C58A0: there is no shell; the title menu is the main menu (state 3 below, the N64's state 2)
            goto title_menu;
#endif
            if (g_FrontendFlag60 != 0) {
                g_ShellQuitState = 1;
                g_FrontendFlag60 = 0;
            }
            if (g_GameOverShown == 1) {
                g_FrontendState = 0xc;
                break;
            }
            AppDescriptor saved;
            memcpy(&saved, &g_SavedAppDescriptor, sizeof(saved));
            Shell_CopyDisplayConfig(&g_ShellDescriptor, saved);
            g_FrontendState = FettMain_FruteLoop(10, 10);
            AppDescriptor shell;
            memcpy(&shell, &g_ShellDescriptor, sizeof(shell));
            Shell_CopyDisplayConfig(&g_SavedAppDescriptor, shell);
            if (g_GameInfo.flags & GAMEF_DEMO) {   // attract demo requested
                Frontend_StartDemo();
                g_FrontendFlag60 = 0;
                g_FrontendState = 0xf;
            }
            break;
        }
        case 3:     // title screen, entered from the shell with a reason in `arg`
#ifdef RE_N64
        title_menu:
#endif
            Title_Run(0, (u8)arg);
            g_HighScoreRank = 0;
            if (arg == 0xb) {
                g_FrontendState = 0xf;
            } else if (g_GameInfo.flags & GAMEF_DEMO) {
                Frontend_StartDemo();
                g_FrontendFlag60 = 0;
                g_FrontendState = 0xf;
            } else if (g_GameInfo.flags & GAMEF_ENDING) {
                g_GameInfo.flags &= ~GAMEF_ENDING;
                g_FrontendFlag60 = 0;
                g_FrontendState = 0xb;      // ending
            } else if (g_ProgressWords[0] & CHEAT_BIT(CHEAT_CREDITS)) {
                g_FrontendFlag60 = 0;
                g_FrontendState = 9;        // credits
            } else if (g_ProgressWords[0] & CHEAT_BIT(CHEAT_LEAVE_FRONTEND)) {
                g_FrontendFlag60 = 0;
                g_FrontendState = 0xf;
            } else {
                g_FrontendFlag60 = 0;
                g_GameOverShown = 0;
                g_Unk704963 = 0;
                g_FrontendState = 1;
            }
            arg = 0;
            break;
        case 4:     // mission results
            Tally_Run(0, &g_MissionSeconds, info->level, (u8)arg);
            g_FrontendState = 0xf;
            break;
        case 5:     // debug: difficulty
            info->difficulty = (u8)Frontend_DebugMenu(3, "CHOOSE DIFFICULTY:");
            g_FrontendState = 6;
            break;
        case 6:     // debug: controller style
            info->controlScheme = (u8)Frontend_DebugMenu(4, "CHOOSE CONTROLLER STYLE:");
            g_FrontendState = 0;
            break;
        case 7:     // chapter intro scroller
            Scroller_Run(0, (u8)Frontend_LevelToChapter(info->level));
            g_FrontendState = 0xe;
            break;
        case 8:     // debug: cutscene type
            info->cutsceneType = (u8)Frontend_DebugMenu(5, "CHOOSE CUTSCENE TYPE:");
            g_FrontendState = 0xe;
            break;
        case 9:     // credits
            Credits_Run(0);
            if (g_ShellResult == 9) {
                g_FrontendState = 2;
                g_ShellQuitState = 2;
            } else {
                g_FrontendState = 0xf;
            }
            break;
        case 10:    // intro movie
            Intro_Run();
            g_FrontendState = 0xf;
            introPlayed = true;
            break;
        case 0xb:   // ending
            Ending_Run(0);
            g_ProgressWords[0] &= ~CHEAT_BIT(CHEAT_TEAM_PICTURE);
            g_FrontendState = 0xc;
            if (g_GameInfo.flags & GAMEF_ALL_CUTSCENES)
                g_FrontendState = 0xf;
            break;
        case 0xc:   // title screen after a game over
            Title_Run(0, 6);
            g_HighScoreRank = 0;
            if (g_MissionResult == MISSION_RESULT_GAME_OVER) {
                g_GameOverShown = 0;
                PC_StartShell();
            }
            g_FrontendState = 2;
            g_ShellQuitState = 2;
            break;
        case 0xd:
            Title_Run(0, 0x12);
            g_FrontendState = 2;
            g_ShellQuitState = 2;
            break;
        default:
            FE_ASSERT(false, "FALSE", "main_frontend.c", 0x25e);
        }

        hal_BackendEndScene();
        Audio_Shutdown();
        TextRes_Free();
        gsys_UnregisterResource(g_LevelResGroup);
#ifndef RE_V10
        gsys_UnregisterResource(-1);
#endif
        Save_ResetPakState();
        SongMgr_Stub1();
        if (g_FrontendState == 0xe || g_FrontendState == 0xf) {
            if (!introPlayed)
                FettMain_ShutdownFett();
            break;
        }
    }
    info->secondaryWeapon = (u8)Craft_GetSecondaryWeapon((s8)info->level, (s8)info->craft, 0);
    hal_MemCopy(&g_AppDescriptor, &g_SavedAppDescriptor, sizeof(AppDescriptor));
#ifdef RE_ENHANCEMENTS
    menuScale_EnterMission(&g_AppDescriptor.video.width, &g_AppDescriptor.video.height);
#endif
    g_FrontendActive = 0;
}
RE_HOOK(0x0043C230, Frontend_Run);

// 0043d4f4
__attribute__((noipa)) u32 __cdecl Frontend_ReturnZero(void)
{
    return 0;
}
RE_HOOK(0x0043D4F4, Frontend_ReturnZero);

RE_FUNC(0x0056F5C0, void, __fastcall, hal_DebugPrint, (const char* text));
RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x0056A210, u32, __cdecl, hal_BeginFrame, (void));
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (HalView* view));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
RE_FUNC(0x00568550, void, __fastcall, hal_MtxIdentity, (void* m));
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));
RE_FUNC(0x0059E470, int, __cdecl, crt_sprintf, (char* dst, const char* fmt, ...));
u32 __cdecl Input_GetMenuKeys(u32 player);
void __cdecl Input_PollMenu(void);

RE_VAR(0x005F1028, HalView, g_DebugMenuView);
RE_VAR_DATA(0x005F1028, 0x5c, HalView, g_DebugMenuView,
{
    .width = 0x140, .height = 0xf0, .centerX = 0xa0, .centerY = 0x78, .fovDeg = 45.0f, .zNear = 0.0390625f, .zFar = 93.75f,
});

// 0043cb2d: the debug text menu run before the real front end: a list of choices printed with hal_DebugPrint,
// up/down (0x200800 / 0x100400) move the cursor ('>'), select/back (0x5000) leaves. Returns the chosen index.
// kind: 1 levels (text 0..0x12), 2 cutscenes (text 0x18..), 3 difficulties (text 0x14..; the cursor starts at
// Frontend_ReturnZero(), kind 3 also prints the hard-wired difficulty note), 4 ALPHA..DELTA, 5 INTRO/EXTRO/SPECIAL.
// Quirk: the original passes the first game info byte to Frontend_ReturnZero, which takes no argument.
u32 __cdecl Frontend_DebugMenu(u8 kind, const char* title)
{
    const char* greek[4] = {"ALPHA", "BETA", "GAMMA", "DELTA"};
    const char* scenes[3] = {"INTRO", "EXTRO", "SPECIAL"};
    const char* items[0x13] = {0};
    char line[0x100];
    char note[0x100];
    u32 last = 0;
    u32 sel = 0;

    hal_MtxIdentity(&g_DebugMenuView.matrix);
    switch (kind) {
    case 1:
        last = 0x12;
        for (u32 i = 0; i <= last; i++)
            items[i] = TextRes_GetString(i);
        break;
    case 2:
        last = 8;
        for (u32 i = 0; i <= last; i++)
            items[i] = TextRes_GetString(i + 0x18);
        break;
    case 3:
        last = 3;
        for (u32 i = 0; i <= last; i++)
            items[i] = TextRes_GetString(i + 0x14);
        sel = Frontend_ReturnZero();
        break;
    case 4:
        last = 3;
        for (u32 i = 0; i <= last; i++)
            items[i] = greek[i];
        break;
    case 5:
        last = 2;
        for (u32 i = 0; i <= last; i++)
            items[i] = scenes[i];
        break;
    }

    for (;;) {
        crt_rand();
        gsys_PollInput();
        Input_PollMenu();
        hal_IsRenderReady();
        hal_BeginFrame();
        hal_DebugPrint("\nROGUE SQUADRON\n");
        hal_DebugPrint("Copyright (C) 1998");
        hal_DebugPrint("LucasArts Entertainment Co. LLC\n");
        hal_DebugPrint(title);
        for (u32 i = 0; i <= last; i++) {
            crt_sprintf(line, " %s", items[i]);
            if (i == sel)
                line[0] = '>';
            hal_DebugPrint(line);
        }
        if (kind == 3) {
            const char* now = TextRes_GetString(Frontend_ReturnZero() + 0x14);
            const char* name = TextRes_GetString(g_GameInfo.level);
            crt_sprintf(note, "\nNOTE: HARDWIRED DIFFICULTY FOR\n      %s\n      IS %s", name, now);
            hal_DebugPrint(note);
        }
        if (Input_GetMenuKeys(0) & MENUKEYS_UP)
            sel = sel == 0 ? last : sel - 1;
        if (Input_GetMenuKeys(0) & MENUKEYS_DOWN)
            sel = sel == last ? 0 : sel + 1;
        if (Input_GetMenuKeys(0) & (MENUKEY_START | MENUKEY_CANCEL))
            break;
        hal_RenderView(&g_DebugMenuView);
        hal_TerminateFrameDL();
        hal_EndFrame();
    }
    hal_BackendEndScene();
    return sel;
}
RE_HOOK(0x0043CB2D, Frontend_DebugMenu);

#ifdef __ANDROID__
#include <windows.h>
#include "linux/touch.h"
#endif
RE_FUNC(0x0056A0F0, u32, __fastcall, hal_GetFrameTiming, (HalFrameTiming* out));
RE_FUNC(0x0059E3D0, double, __cdecl, crt_fmod, (double x, double y));

// 0043d4fb: frame time from the flip time, rounded to a whole number of refresh periods (field
// +0x1c of the timing record), counted in g_RenderFrameCount and clamped to 1/60 .. 1/6 s
f32 __cdecl Frontend_GetFrameDelta(void)
{
    HalFrameTiming timing;
#ifdef __ANDROID__
    touch_menuFrame = GetTickCount();
#endif
    hal_GetFrameTiming(&timing);
    f32 t = timing.flipTime;
    g_RenderFrameCount++;
    f32 rem = (f32)crt_fmod((double)t, (double)timing.refreshPeriod);
    if (rem > 0.0f) {
        if ((double)rem / (double)timing.refreshPeriod < 0.5)
            t = (f32)((double)t - (double)rem);
        else
            t = (f32)(((double)t + (double)timing.refreshPeriod) - (double)rem);
    }
    if (t <= 0.0f)
        t = 0x1.1111122p-6f;   // 1/60
#ifdef RE_VR
    vr_FrameTime(&t);
#endif
    if (t > 0x1.555556p-3f)    // 1/6
        t = 0x1.555556p-3f;
    return t;
}
RE_HOOK(0x0043D4FB, Frontend_GetFrameDelta);
