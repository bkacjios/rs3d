// frontend/main_frontend.c: front-end helpers (cheat session flags, craft availability per level,
// attract demo cycling, next-state table). Frontend_Run itself (0043c230) stays original for now.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\main_frontend.c.
#include "frontend/common.h"
#include "craft/slave1.h"
#include <stdio.h>
#include "dx_glue/menu_scale.h"   // RE_ENHANCEMENTS: menus at the chosen resolution

#define g_SavedCheatFlags RE_GLOBAL(0x00704948, u32)
#define g_HighestLevel    RE_GLOBAL(0x0070495F, u8)
#define g_LevelDefaultCraft RE_ARRAY(0x005F8498, u32)    // [19] craft a level normally uses

RE_FUNC(0x00584570, u8, __cdecl, gsys_GetMemoryModel, (void));
RE_FUNC(0x0048CD2A, const char*, __cdecl, TextRes_GetString, (s32 index));

// Cheat flag bits that a pilot's unlocks may set (not the session toggles): 0xfffc00
// 0043bf08: remember them when the frontend is entered
void __cdecl Cheat_SaveSessionFlags(void)
{
    g_SavedCheatFlags = g_GameInfo.cheatFlags & 0xfffc00;
}
RE_HOOK(0x0043BF08, Cheat_SaveSessionFlags);

// 0043bf1c: keep only the flags that were already set at Cheat_SaveSessionFlags time
void __cdecl Cheat_RestoreSessionFlags(void)
{
    g_GameInfo.cheatFlags = (g_GameInfo.cheatFlags & 0xfffc00 & g_SavedCheatFlags) |
                            (g_GameInfo.cheatFlags & 0xff0003ff);
}
RE_HOOK(0x0043BF1C, Cheat_RestoreSessionFlags);

// 0043bf5a: finishing certain missions unlocks a craft / feature (4 -> 0x2000, 9 -> 0x800)
void __cdecl Cheat_NoteUnlock(s8 which)
{
    if (which == 4)
        g_GameInfo.cheatFlags |= 0x2000;
    if (which == 9)
        g_GameInfo.cheatFlags |= 0x800;
}
RE_HOOK(0x0043BF5A, Cheat_NoteUnlock);

// 0043bf96: text announcing the cheat flags set since Cheat_SaveSessionFlags ("<head> <what>").
// Returns the shared buffer, or NULL when nothing new. Only the last flag's text survives.
char* __cdecl Cheat_GetUnlockMessage(s8 which)
{
    char* buf = (char*)RE_ADDR(0x00647C50);
    u32 added = g_GameInfo.cheatFlags & 0xfffc00 & ~g_SavedCheatFlags;
    bool special = (which == 4 || which == 9);
    const char* head = TextRes_GetString(0xd6 - (special ? 0 : 1));
    if (added & 0x400)   sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x4d));
    if (added & 0x800)   sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x50));
    if (added & 0x1000)  sprintf(buf, "%s %s", head, TextRes_GetString(0x51));
    if (added & 0x2000)  sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x53));
    if (added & 0x4000)  sprintf(buf, "%s %s", head, TextRes_GetString(0x55));
    if (added & 0x8000)  sprintf(buf, "%s %s", head, TextRes_GetString(0x56));
    if (added & 0x10000) sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x52));
    if (added & 0x20000) sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x4c));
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
// counter (GameInfo+0x25) counts 0..4 sets. The return value is the number of the demo to play
// (or the set number when a set just wrapped).
u32 __cdecl Demo_NextIndex(void)
{
    u32 r = (u32)(g_GameInfo.demoIndex + 1) / 6;
    g_GameInfo.demoIndex = (u8)((g_GameInfo.demoIndex + 1) % 6);
    if (g_GameInfo.demoIndex == 5) {
        r = g_GameInfo.unk_25;
        if (g_GameInfo.unk_25 < 4) {
            g_GameInfo.unk_25++;
            g_GameInfo.demoIndex = 0;
        } else {
            g_GameInfo.unk_25 = 0;
        }
    }
    return r;
}
RE_HOOK(0x0043C1D9, Demo_NextIndex);

// Craft selection mask of the hangar: bit n = craft n selectable (0 xwing .. 6 tie? 7, 8 extra),
// 0x100 = replay of a finished level. Cheats add craft; some levels restrict the set.
static u32 CraftMaskLevelRestrictions(u32 m, u32 level)
{
    if (level == 10) m &= 0xffffffe7u;
#ifdef RE_V10
    if (level == 0x11) m &= 1;
#else
    if (level == 0x11) m &= 0x101;
#endif
    if (level == 8) m &= 3;
    if (level == 3 || level == 6 || level == 0xb || level == 0x12) m &= 0x10;
    if (level == 0x10) m &= 0x80;
    return m;
}

// 0043cec8
u32 __cdecl Level_GetCraftMask(u32 level)
{
    u32 m = 1u << (g_LevelDefaultCraft[level] & 0x1f);
    if (g_HighestLevel > 4 && level < g_HighestLevel && (m & 0xd)) m |= 4;
    if (g_HighestLevel > 9 && level < g_HighestLevel && (m & 0xd)) m |= 8;
    if (g_HighestLevel > 0xe && level < g_HighestLevel && (m & 0xd)) m |= 1;
    if (g_GameInfo.cheatFlags & 0x100000) m |= 0x7f;
    if ((g_ProgressWords[0] & 4) || (g_GameInfo.cheatFlags & 0x40000)) m |= 0x20;
    if ((g_ProgressWords[0] & 8) || (g_GameInfo.cheatFlags & 0x80000)) m |= 0x40;
#ifndef RE_V10
    if (level < g_HighestLevel) m |= 0x100;
#endif
    return CraftMaskLevelRestrictions(m, level);
}
RE_HOOK(0x0043CEC8, Level_GetCraftMask);

// 0043d04a: same without the progress based craft (used when the level is not yet reached)
u32 __cdecl Level_GetCraftMaskBasic(s32 level)
{
    u32 m = 1u << (g_LevelDefaultCraft[level] & 0x1f);
    if (m & 0xd) m |= 0xd;
    if (g_GameInfo.cheatFlags & 0x100000) m |= 0x7f;
    if ((g_ProgressWords[0] & 4) || (g_GameInfo.cheatFlags & 0x40000)) m |= 0x20;
    if ((g_ProgressWords[0] & 8) || (g_GameInfo.cheatFlags & 0x80000)) m |= 0x40;
#ifndef RE_V10
    if (m & 1) m |= 0x100;
#endif
    return CraftMaskLevelRestrictions(m, (u32)level);
}
RE_HOOK(0x0043D04A, Level_GetCraftMaskBasic);

// 0043d15c: first level of each chapter -> chapter number, else 0xff
u32 __cdecl Frontend_LevelToChapter(u8 level)
{
    switch (level) {
        case 0: return 0;
        case 5: return 1;
        case 10: return 2;
        case 15: return 3;
    }
    return 0xff;
}
RE_HOOK(0x0043D15C, Frontend_LevelToChapter);

// 0043d1bd: Frontend_Run state to enter after the state `lastState` finished with `result`
// (result 8 after state 0 -> 1). The extra tests read dwords at 0070423c + index*4 (cheatFlags and
// the GameInfo words after it), which is only meaningful for index 0.
u32 __cdecl Frontend_NextState(s8 result, s8 lastState, u32 index)
{
    s8 next = -1;
    switch (lastState) {
        case 0: next = 5; break;
        case 1: next = 4; break;
        case 2: next = 2; break;
        case 3: next = 7; break;
        case 4: next = 6; break;
        case 5: next = 8; break;
        case 6: next = -1; break;
        case 7: next = -1; break;
        case 8: next = 8; break;
    }
    if (result == 8 && lastState == 0)
        next = 1;
    const u32* flags = (const u32*)RE_ADDR(0x0070423C);
    u32 f = flags[index & 0xff];
    if (next == 2 && (f & 0x1000)) next = 3;
    if (next == 5 && (f & 0x4000)) next = 8;
    if (next == 7 && (f & 0x8000)) next = 9;
    return (u32)(u8)next;
}
RE_HOOK(0x0043D1BD, Frontend_NextState);

// 0043d2e0
u32 __cdecl Frontend_GetDifficulty(u8 level)
{
    return level < 5 ? 4 : 5;
}
RE_HOOK(0x0043D2E0, Frontend_GetDifficulty);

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

// AppDescriptor (0x4c bytes) passed BY VALUE to Shell_CopyDisplayConfig(dst, src): 19 dwords on the stack.
typedef struct AppDescriptorBytes { u32 w[19]; } AppDescriptorBytes;
RE_FUNC(0x004DA1DB, void, __cdecl, Shell_CopyDisplayConfig, (void* dst, AppDescriptorBytes src));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));

#define g_FrontendState     RE_GLOBAL(0x00647CE4, u16)
#define g_FrontendActive    RE_GLOBAL(0x007041E0, u8)
#define g_AppDescriptorLive ((u8*)RE_ADDR(0x005F8898))       // current AppDescriptor (0x4c bytes)
#define g_SavedAppDescriptor ((u8*)RE_ADDR(0x00647C98))      // copy taken on entry, restored on exit
#define g_ShellDescriptor   ((u8*)RE_ADDR(0x00703580))       // scratch AppDescriptor for the shell loop
#define g_FrontendFlag60    RE_GLOBAL(0x00704960, u8)
#define g_GameOverShown     RE_GLOBAL(0x00704962, u8)
#define g_Unk704963         RE_GLOBAL(0x00704963, u8)
#define g_ShellQuitState    RE_GLOBAL(0x00653004, u8)
#define g_ShellResult       RE_GLOBAL(0x00605464, u16)
#define g_MissionResult     RE_GLOBAL(0x00704944, u8)
#define g_Unk704254         RE_GLOBAL(0x00704254, u8)
#define g_Unk704258         RE_GLOBAL(0x00704258, u32)
#define g_VideoFeature      RE_GLOBAL(0x00703604, u32)       // g_Settings.videoFeature
#define g_VideoDeviceList   RE_GLOBAL(0x00704CD8, VideoDeviceList*)
#define g_DemoLevelTable    RE_ARRAY(0x005F1020, u8)         // level of each attract demo
#define g_FrontendResGroup  RE_GLOBAL(0x007051F0, int)
#define g_ScreenModes       RE_ARRAY(0x005F0F40, u8)         // [state * 14]: width, height, hal 08/0a (u16), sound enabled/voices/channels

// Per frontend state video/audio mode, from the table at 005f0f40 (14 bytes per state).
static void Frontend_ApplyScreenMode()
{
    const u8* e = &g_ScreenModes[(u32)g_FrontendState * 14];
    u8* d = g_AppDescriptorLive;
    *(u16*)(d + 0x12) = *(const u16*)(e + 0);     // video.width
    *(u16*)(d + 0x14) = *(const u16*)(e + 2);     // video.height
    *(u16*)(d + 0x34) = *(const u16*)(e + 4);     // hal.unk_08
    *(u16*)(d + 0x36) = *(const u16*)(e + 6);     // hal.unk_0a
    d[0x20] = e[8];                               // sound.enabled
    d[0x21] = e[9];                               // sound.voices
    d[0x22] = e[10];                              // sound.channels
    // hal flag bit 0 (hardware 3D): off for the shell/title states when the device driver type is 1
    u32* halFlags = (u32*)(d + 0x2c);
#ifndef RE_V10
    bool forceOff = false;
    if (g_VideoFeature != 0) {
        u8 device = d[0x38];
        if (g_VideoDeviceList->driverType[device] == 1) {
            u32 st = g_FrontendState;
            if (st == 1 || (st > 2 && st < 0xe))
                forceOff = true;
        }
    }
    if (forceOff)
        *halFlags &= ~1u;
    else
#endif
    if (g_VideoFeature != 0)
        *halFlags |= 1;
    else
        *halFlags &= ~1u;
}

// Start the demo of the current attract index: level from the demo table, default craft of that level.
static void Frontend_StartDemo()
{
    g_GameInfo.level = g_DemoLevelTable[g_GameInfo.demoIndex];
    g_GameInfo.craft = (u8)g_LevelDefaultCraft[g_GameInfo.level];
    g_GameInfo.unk_02 = 0;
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
    if (g_ProgressWords[0] & 1)
        highest = 0xf;
    if ((g_GameInfo.cheatFlags & 0x200000) || (g_ProgressWords[0] & 0x4000000))
        highest = 0x10;
    if ((g_GameInfo.cheatFlags & 0x400000) || (g_ProgressWords[0] & 0x8000000))
        highest = 0x11;
    if ((g_GameInfo.cheatFlags & 0x800000) || (g_ProgressWords[0] & 0x10000000))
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
// and Tally_Run: why the shell/tally is entered). Leaves GameInfo.unk_03 = next state number.
void __cdecl Frontend_Run(GameInfo* info, u8 startState, s32 arg)
{
    bool introPlayed = false;
    g_FrontendState = startState;
    g_FrontendActive = 1;
#ifdef RE_ENHANCEMENTS
    menuScale_LeaveMission((u16*)(g_AppDescriptorLive + 0x12), (u16*)(g_AppDescriptorLive + 0x14));
#endif
    hal_MemCopy(g_SavedAppDescriptor, g_AppDescriptorLive, 0x4c);
    Input_ClearMenuKeys();
    for (;;) {
        sndSilence();
        while (sndIsIdle() == 0) {
        }
        Frontend_ApplyScreenMode();
#ifdef RE_ENHANCEMENTS
        // the pilot's resolution, which the original uses for missions only
        menuScale_Wide(g_FrontendState <= 1);   // hangar and level select
        menuScale_Request(*(u16*)(g_SavedAppDescriptor + 0x12), *(u16*)(g_SavedAppDescriptor + 0x14));
#endif
        gsys_ChangeMode(g_AppDescriptorLive + 0x10, g_AppDescriptorLive + 0x2c, g_AppDescriptorLive + 0x1c);
        SongMgr_Stub0(1);
        g_FrontendResGroup = gsys_RegisterResource("data");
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
            g_Unk704258 = AddCraft_LoadKoelsch(0);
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
            } else if (info->level == 0x10) {
                g_GameInfo.craft = 7;
                g_FrontendState = (Frontend_LevelToChapter(info->level) == 0xff) ? 0xe : 7;
            } else {
                g_FrontendState = 0;
            }
            break;
        }
        case 2: {   // title menu through the Fett shell loop
            if (g_FrontendFlag60 != 0) {
                g_ShellQuitState = 1;
                g_FrontendFlag60 = 0;
            }
            if (g_GameOverShown == 1) {
                g_FrontendState = 0xc;
                break;
            }
            AppDescriptorBytes saved;
            memcpy(&saved, g_SavedAppDescriptor, sizeof(saved));
            Shell_CopyDisplayConfig(g_ShellDescriptor, saved);
            g_FrontendState = FettMain_FruteLoop(10, 10);
            AppDescriptorBytes shell;
            memcpy(&shell, g_ShellDescriptor, sizeof(shell));
            Shell_CopyDisplayConfig(g_SavedAppDescriptor, shell);
            if (g_GameInfo.flags & 0x20) {      // attract demo requested
                Frontend_StartDemo();
                g_FrontendFlag60 = 0;
                g_FrontendState = 0xf;
            }
            break;
        }
        case 3:     // title screen, entered from the shell with a reason in `arg`
            Title_Run(0, (u8)arg);
            g_Unk704254 = 0;
            if (arg == 0xb) {
                g_FrontendState = 0xf;
            } else if (g_GameInfo.flags & 0x20) {
                Frontend_StartDemo();
                g_FrontendFlag60 = 0;
                g_FrontendState = 0xf;
            } else if (g_GameInfo.flags & 0x200) {
                g_GameInfo.flags &= ~0x200u;
                g_FrontendFlag60 = 0;
                g_FrontendState = 0xb;      // ending
            } else if (g_ProgressWords[0] & 0x200000) {
                g_FrontendFlag60 = 0;
                g_FrontendState = 9;        // credits
            } else if (g_ProgressWords[0] & 0x2000000) {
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
            Tally_Run(0, (void*)RE_ADDR(0x007041D0), info->level, (u8)arg);
            g_FrontendState = 0xf;
            break;
        case 5:     // debug: difficulty
            info->unk_02 = (u8)Frontend_DebugMenu(3, "CHOOSE DIFFICULTY:");
            g_FrontendState = 6;
            break;
        case 6:     // debug: controller style
            info->unk_05 = (u8)Frontend_DebugMenu(4, "CHOOSE CONTROLLER STYLE:");
            g_FrontendState = 0;
            break;
        case 7:     // chapter intro scroller
            Scroller_Run(0, (u8)Frontend_LevelToChapter(info->level));
            g_FrontendState = 0xe;
            break;
        case 8:     // debug: cutscene type
            info->unk_3d = (u8)Frontend_DebugMenu(5, "CHOOSE CUTSCENE TYPE:");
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
            g_ProgressWords[0] &= ~0x20u;
            g_FrontendState = 0xc;
            if (g_GameInfo.flags & 0x400)
                g_FrontendState = 0xf;
            break;
        case 0xc:   // title screen after a game over
            Title_Run(0, 6);
            g_Unk704254 = 0;
            if (g_MissionResult == 3) {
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
        gsys_UnregisterResource(g_FrontendResGroup);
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
    info->unk_03 = (u8)Frontend_NextState((s8)info->level, (s8)info->craft, 0);
    hal_MemCopy(g_AppDescriptorLive, g_SavedAppDescriptor, 0x4c);
#ifdef RE_ENHANCEMENTS
    menuScale_EnterMission((u16*)(g_AppDescriptorLive + 0x12), (u16*)(g_AppDescriptorLive + 0x14));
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
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (void* view));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
RE_FUNC(0x00568550, void, __fastcall, hal_MtxIdentity, (void* m));
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));
RE_FUNC(0x0059E470, int, __cdecl, crt_sprintf, (char* dst, const char* fmt, ...));
u32 __cdecl Input_GetMenuKeys(u32 player);
void __cdecl Input_PollMenu(void);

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

    hal_MtxIdentity((void*)RE_ADDR(0x005F1054));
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
        if (Input_GetMenuKeys(0) & 0x200800)
            sel = sel == 0 ? last : sel - 1;
        if (Input_GetMenuKeys(0) & 0x100400)
            sel = sel == last ? 0 : sel + 1;
        if (Input_GetMenuKeys(0) & 0x5000)
            break;
        hal_RenderView((void*)RE_ADDR(0x005F1028));
        hal_TerminateFrameDL();
        hal_EndFrame();
    }
    hal_BackendEndScene();
    return sel;
}
RE_HOOK(0x0043CB2D, Frontend_DebugMenu);

RE_FUNC(0x0056A0F0, u32, __fastcall, hal_GetFrameTiming, (HalFrameTiming* out));
RE_FUNC(0x0059E3D0, double, __cdecl, crt_fmod, (double x, double y));
#define g_RenderFrameCount RE_GLOBAL(0x00704FE4, u32)

// 0043d4fb: frame time from the flip time, rounded to a whole number of refresh periods (field
// +0x1c of the timing record), counted in g_RenderFrameCount and clamped to 1/60 .. 1/6 s
f32 __cdecl Frontend_GetFrameDelta(void)
{
    HalFrameTiming timing;
    hal_GetFrameTiming(&timing);
    f32 t = timing.flipTime;
    g_RenderFrameCount++;
    f32 rem = (f32)crt_fmod((double)t, (double)timing.unk_1c);
    if (rem > 0.0f) {
        if ((double)rem / (double)timing.unk_1c < 0.5)
            t = (f32)((double)t - (double)rem);
        else
            t = (f32)(((double)t + (double)timing.unk_1c) - (double)rem);
    }
    if (t <= 0.0f)
        t = 0x1.1111122p-6f;   // 1/60
    if (t > 0x1.555556p-3f)    // 1/6
        t = 0x1.555556p-3f;
    return t;
}
RE_HOOK(0x0043D4FB, Frontend_GetFrameDelta);
