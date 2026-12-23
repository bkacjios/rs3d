// src/pc/pc_shell_fett.c: the PC shell around the Fett front end: start-up defaults, the
// backdrop tiles, the front-end frame loop, ApplicationRun. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include <string.h>
#include "gsys/base.h"
#include "gsys/gsys.h"
#include "gsys/input.h"
#include "main/game.h"
#include "frontend/cheats.h"
#include "hal/hal.h"
#include "Libs/insane/source/clami/script.h"
#include "dx_glue/menu_scale.h"   // RE_ENHANCEMENTS: menus at the chosen resolution
#include "pc/option_pages.h"

// ---- globals ---------------------------------------------------------------
RE_VAR(0x005F8898, AppDescriptor, g_AppDescriptor);
RE_VAR(0x00703580, AppDescriptor, g_ShellDescriptor);   // frontend/main_frontend.c
#define g_GameInfo        RE_GLOBAL(0x00704220, GameInfo)
#define g_Settings        RE_GLOBAL(0x007035E0, ProfileSettings)
#define g_CurrentPlayer   RE_GLOBAL(0x0070396C, s8)
RE_VAR(0x00704CD8, VideoDeviceList *, g_VideoDeviceList);
RE_VAR_DEF(0x00704CD8, 0x4, VideoDeviceList *, g_VideoDeviceList);
#define g_InputDevices    RE_GLOBAL(0x00704280, GsysInputDevices)
#ifdef RE_ENHANCEMENTS
#include <windows.h>
#include "dx_glue/windowed.h"
u32* __cdecl Resolution_Table(void);   // pc_profile.c
bool __cdecl Profile_LoadCurrent(void);
u32 __cdecl Resolution_Nearest(u32 id);
RE_FUNC(0x00587FF0, u8, __cdecl, gsys_IsQuitRequested, (void));
#define g_Resolutions     ((u32(*)[3])Resolution_Table())
#else
#define g_Resolutions     ((u32(*)[3])RE_ADDR(0x00603520))                // {width, height, id}, ends with width 0
#endif
#define g_ResolutionMask  RE_GLOBAL(0x007035CC, u16)             // bit id set = mode usable
#ifdef RE_ENHANCEMENTS
static u8 s_resolutionUsable[129];      // by row: the list is longer than g_ResolutionMask
#define RES_USABLE(row)      (s_resolutionUsable[row] && Shell_IsAllowedResolution(g_Resolutions[row][2]))
#define RES_SET_USABLE(row)  (s_resolutionUsable[row] = 1)
#else
#define RES_USABLE(row)      (g_ResolutionMask & (1 << g_Resolutions[row][2]))
#define RES_SET_USABLE(row)  (g_ResolutionMask |= (u16)(1 << g_Resolutions[row][2]))
#endif
#define g_VideoModeCount  RE_GLOBAL(0x00703DBC, u32)
#define g_DefaultVolume   RE_ARRAY(0x006034D8, u32)              // 3 volumes used without a pilot (stride 4)
#define g_LevelResGroup   RE_GLOBAL(0x007051F0, s32)
#define g_GameThreadId    RE_GLOBAL(0x00704FF0, u32)
#define g_LoopMode        RE_GLOBAL(0x00704D28, u32)
#define g_MissionResult   RE_GLOBAL(0x00704944, u8)
#define g_ContinueMode    RE_GLOBAL(0x00704961, u8)              // 1 = continue the current game
#define g_FrontendFlag60  RE_GLOBAL(0x00704960, u8)
#define g_OptFrontendIntro RE_GLOBAL(0x005F8878, u8)             // low byte of an s32 option
typedef void (__cdecl* ServiceFn)(void);
RE_VAR(0x00708638, void* *, g_gameSvc);  // table of service functions
#define g_gameSvc_ServiceFn RE_VIEW(ServiceFn *, g_gameSvc)
RE_VAR(0x00708608, void* *, g_fettShell);
#define g_fettShell_ServiceFn RE_VIEW(ServiceFn *, g_fettShell)
#define g_VideoBlitDepth  RE_GLOBAL(0x007085D8, s32)
#define g_SpriteActive    RE_GLOBAL(0x00609A10, u8)

#define g_ShellLeave        RE_GLOBAL(0x00703529, u8)
#define g_ShellQuitToggle   RE_GLOBAL(0x0070352A, u8)
#define g_ShellExit         RE_GLOBAL(0x00703564, u8)
#define g_ShellWidth        RE_GLOBAL(0x00703544, s32)
#define g_ShellHeight       RE_GLOBAL(0x00703548, s32)
#define g_ShellTileW        RE_GLOBAL(0x0070354C, s32)
#define g_ShellTileH        RE_GLOBAL(0x00703550, s32)
#define g_ShellTileCount    RE_GLOBAL(0x00703554, s32)
#define g_ShellLayerW       RE_GLOBAL(0x00703558, s32)           // 20, copied into the layer
#define g_ShellLayerH       RE_GLOBAL(0x0070355C, s32)
#define g_ShellBytesPerPixel RE_GLOBAL(0x00703560, s32)
#define g_ShellResult       RE_GLOBAL(0x00605464, u16)
#define g_ShellFirstStart   RE_GLOBAL(0x00605468, u8)
#define g_ShellQuitState    RE_GLOBAL(0x00653004, u8)            // 1 title, 3 quit confirmed
#define g_ShellRestart      RE_GLOBAL(0x00653008, u8)
#define g_ShellTilesCreated RE_GLOBAL(0x006530B4, u8)
#define g_LecUseRogueVideo    RE_GLOBAL(0x00658830, u8)          // low bytes of s32 flags
#define g_LecUseRogueMemory   RE_GLOBAL(0x00658834, u8)
#define g_LecUseRogueMouse    RE_GLOBAL(0x00658838, u8)
#define g_LecUseRogueKeyboard RE_GLOBAL(0x0065883C, u8)
#define g_LecUseRogueJoystick RE_GLOBAL(0x00658840, u8)

// One backdrop tile of the shell: material id and a dirty byte (Shell_RestoreSurfaces clears it).
typedef struct ShellTileRef {
    u32 material;   // +0x00
    u8  dirty;      // +0x04
    u8  pad[3];
} ShellTileRef;
RE_VAR(0x00703540, ShellTileRef *, g_ShellTiles);

// The shell's 2D layer at 0x653028 (the view's bitmap list): a grid of tile materials.
RE_VAR(0x00653028, HalBitmap, g_ShellLayer);          // the view's 2D layer: g_ShellTileCount tiles
RE_VAR(0x0070861C, void* *, g_videoSvc);
#define g_videoSvc_ServiceFn RE_VIEW(ServiceFn *, g_videoSvc)
RE_VAR_DEF(0x00653028, 0x30, HalBitmap, g_ShellLayer);
RE_VAR(0x00653058, HalView, g_ShellView);
RE_VAR_DEF(0x00653058, 0x5c, HalView, g_ShellView);

// ---- original functions ----------------------------------------------------------
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x00584580, void, __fastcall, gsys_GetCpuInfo, (u32* out));
RE_FUNC(0x00586B90, s32, __stdcall, gsys_RegisterResource, (const char* name));
RE_FUNC(0x00586D40, u8, __stdcall, gsys_UnregisterResource, (s32 group));
RE_FUNC(0x00587A50, void, __cdecl, gsys_LogPrintf, (const char* fmt, ...));
RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x005861B0, u8, __fastcall, gsys_GetInputDeviceInfo, (GsysInputDevices* out));
RE_FUNC(0x0059E470, int, __cdecl, CRT_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059EC10, char*, __cdecl, CRT_strcpy, (char* dst, const char* src));
RE_FUNC(0x005A1F40, void, __cdecl, CRT_exit, (s32 code));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x005697E0, u32, __fastcall, hal_MaterialFree, (u16 mat));
RE_FUNC(0x00568550, void, __fastcall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x0056EAD0, u8, __stdcall, hal_SetGamma, (f32 gamma));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x0056A210, u32, __cdecl, hal_BeginFrame, (void));
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (HalView* view));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
RE_FUNC(0x0056EAC0, u8, __cdecl, hal_TakeModeChanged, (void));
RE_FUNC(0x0056EEF0, u32, __cdecl, hal_ShutdownCommon, (void));
RE_FUNC(0x004E7867, u8, __cdecl, Video_Lock, (void));          // takes no argument in this build
RE_FUNC(0x004E78AC, void, __cdecl, Video_Unlock, (void));
RE_FUNC(0x004E831C, void, __cdecl, Video_SetUseBuffer, (u8 on));
RE_FUNC(0x004E6F13, void, __cdecl, Sprite_TimerProc, (void));  // ignores its arguments
RE_FUNC(0x004E758A, void, __cdecl, Sprite_ClearAll, (void));
RE_FUNC(0x004EB162, s32, __cdecl, gra_BlitRawScreen, (void));
RE_FUNC(0x00475037, void, __cdecl, Debug_ScreenshotKey, (void));
RE_FUNC(0x004E95BE, s32, __cdecl, MouseMod_Poll, (void));
RE_FUNC(0x004E89C5, s32, __cdecl, KbdMod_Update, (void));
RE_FUNC(0x004E83D2, s32, __cdecl, JoyMod_Update, (void));
RE_FUNC(0x004EAC08, u8, __cdecl, Fett_Begin, (void));
RE_FUNC(0x004EAC5E, void, __cdecl, Fett_Shutdown, (void));
RE_FUNC(0x004EA9F0, void, __cdecl, Fett_Initialize, (s32 argc, char** argv));
RE_FUNC(0x004EBDCA, s32, __cdecl, Fett_GotoView, (const char* viewFile, const char* target, u32 flags));
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x0048AF00, u8, __cdecl, Speech_Init, (u8 packageId, u8 volume));
RE_FUNC(0x0048B3CC, void, __cdecl, Speech_SetVolume, (u8 volume));
RE_FUNC(0x0048B44B, void, __cdecl, Speech_Queue, (s32 speechId, u8 volume, f32 delay, u16 flags));
RE_FUNC(0x0048B717, void, __cdecl, Speech_Update, (f32 dt));
RE_FUNC(0x0045D440, void, __cdecl, Audio_Shutdown, (void));
RE_FUNC(0x0045D2B0, void, __cdecl, Audio_LoadSoundBanks, (void));
RE_FUNC(0x0045D488, s32, __cdecl, Audio_PushGroup, (u16 groupId));
RE_FUNC(0x0045D4B4, s32, __cdecl, Audio_LoadSong, (u32 archive, s32 songId));
RE_FUNC(0x0045D6C0, void*, __cdecl, Audio_GetSongData, (s32 songId));
RE_FUNC(0x0045D624, void, __cdecl, Audio_FreeSong, (s32 songId));
RE_FUNC(0x004DE0E0, u8, __cdecl, Cifr_LoadEffectSet, (u32 set));
RE_FUNC(0x0058EE59, u32, __fastcall, sndFXStart, (u16 fxId, u8 vol, u8 pan));
RE_FUNC(0x00593414, void, __fastcall, sndMasterVolume, (u8 vol, u16 timeMs, u8 music, u8 fx));
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (u8 vol, u16 timeMs, u8 group));
RE_FUNC(0x00597258, u32, __fastcall, sndSeqPlay, (u16 sgid, u16 sid, void* arrfile, void* para));
RE_FUNC(0x00594EE1, void, __fastcall, sndSeqVolume, (u8 vol, u16 timeMs, u32 seqId, u8 endAction));
RE_FUNC(0x0059471A, u8, __fastcall, sndSeqCheck, (u32 seqId));
RE_FUNC(0x0046CC75, void, __cdecl, main_GameStateLoop, (void));
RE_FUNC(0x004EA1E6, void, __cdecl, LecMain_LogMemory, (const char* where));
RE_FUNC(0x004EA2F0, void, __cdecl, LecMain_AddSleepEntries, (void* entries));
RE_FUNC(0x004EA42C, void, __cdecl, LecMain, (s32 argc, char** argv));
RE_FUNC(0x004EA707, void, __cdecl, LecMain_Shutdown, (void));
RE_FUNC(0x004EA726, void, __cdecl, LecMain_Restart, (s32 argc, char** argv, s32 runFett));
RE_FUNC(0x0043BD11, void, __cdecl, Settings_ApplyAudio, (void));
RE_FUNC(0x004DA20B, void, __cdecl, Settings_Apply, (void));
RE_FUNC(0x004DB2DF, void, __cdecl, Roster_Scan, (void));
RE_FUNC(0x004DAAA2, void, __cdecl, Roster_Query, (s32 what, s32 index, s32 field, u32* out));
RE_FUNC(0x004DB037, void, __cdecl, Roster_SaveCurrentPlayer, (void));
RE_FUNC(0x004DBAD0, u8, __cdecl, HighScores_Load, (void));
RE_FUNC(0x0043B403, void, __cdecl, HighScores_InitDefaults, (void));
RE_FUNC(0x004DBA0B, void, __cdecl, HighScores_Save, (void));
RE_FUNC(0x00468E90, void, __cdecl, Ctrl_FlagForceFeedbackSticks, (void));
RE_FUNC(0x00468F07, void, __cdecl, Ctrl_SelectRegistryJoystick, (void));

// ---- small shell helpers ---------------------------------------------------------------

// 004da1db: copies the display settings (video block words +0x10..0x18 and the two hal words at
// +0x2c/+0x30) of an application descriptor, passed by value, into `dst`.
RE_LAYOUT32(AppDescriptor, 0x4c);   // passed by value
void __cdecl Shell_CopyDisplayConfig(AppDescriptor* dst, AppDescriptor src)
{
    dst->hal.flags = src.hal.flags;
    dst->hal.vsync = src.hal.vsync;
    AppVideoMode* v = &dst->video;
    ((u32*)v)[0] = ((u32*)&src.video)[0];
    ((u32*)v)[1] = ((u32*)&src.video)[1];
    *(u16*)((u8*)v + 8) = *(u16*)((u8*)&src.video + 8);
}
RE_HOOK(0x004DA1DB, Shell_CopyDisplayConfig);

// The original's tables have 32-bit pointers: the names, and in the first table the values, which are texts.
#if UINTPTR_MAX > 0xffffffffu
static void AddConstants(uintptr_t table, bool texts)
{
    const u32* from = (const u32*)table;
    ClamiConstant to[128];              // the tables have 68 and 121
    s32 n = 0;
    for (; from[n * 2] != 0; n++) {
        to[n].name = RE_IMAGE_PTR(from[n * 2]);
        to[n].value = texts ? Clami_ValueOfPointer(RE_IMAGE_PTR(from[n * 2 + 1])) : (s32)from[n * 2 + 1];
    }
    to[n].name = NULL;
    LecMain_AddSleepEntries(to);        // copies them
}
#else
#define AddConstants(table, texts) LecMain_AddSleepEntries((void*)(table))
#endif

// 004daa83: registers the two Sleep service entry tables of the shell (0x602ce8, 0x602f10).
void __cdecl Shell_RegisterText(void)
{
    AddConstants(RE_ADDR(0x00602CE8), true);
    AddConstants(RE_ADDR(0x00602F10), false);
}
RE_HOOK(0x004DAA83, Shell_RegisterText);

// 004dbbc5: sound test of the options screen (no callers in this build): channel 0 music
// volume, 1 effects volume (+ two test effects), 2 speech volume (+ a test phrase).
void __cdecl Shell_PlaySoundTest(s32 channel, u8 volume, s32 arg)
{
    if (channel == 0) {
        sndMasterVolume(volume, 0, 1, 0);
    } else if (channel == 1) {
        sndMasterVolume(volume, 0, 0, 1);
        if (arg != 0) {
            sndFXStart(0x23, 100, 0x40);
            sndFXStart(0x0c, 100, 0x40);
        }
    } else if (channel == 2) {
        Speech_SetVolume(volume);
        if (arg != 0)
            Speech_Queue(0x74, volume, 0.0f, 0x10);
    }
}
RE_HOOK(0x004DBBC5, Shell_PlaySoundTest);

#ifdef RE_ENHANCEMENTS
// Those below 640x480 need the passcode USEDAFORCE. The original looks at it only when the game starts, here it counts from the
// next visit of the video page. The current choice stays in the list without it: the page's script has to find it.
static bool Shell_IsAllowedResolution(u32 id)
{
    return id > 4 || (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_LOW_RESOLUTIONS)) != 0 || id == g_Settings.resolutionId;
}

u32 __cdecl Shell_CountResolutions(void)
{
    u32 n = 0;
    for (s32 r = 0; g_Resolutions[r][0] != 0; r++)
        n += RES_USABLE(r) ? 1 : 0;
    return n;
}

// The video page stores a new resolution only when the player leaves it. Its script asks for the id of the one just picked,
// last of all after a search through the list: once the questions stop, that is the choice.
static u32 s_pickedId, s_pickedTime;
static bool s_picked;
static void Shell_ApplyPickedResolution(void)
{
    if (!s_picked || GetTickCount() - s_pickedTime < 100)
        return;
    // Not with Game_SetSetting: that applies all of g_Settings, which does not have what the player has changed on the other
    // pages yet, so the volumes would go back to the saved ones.
    for (s32 r = 0; g_CurrentPlayer >= 0 && g_Resolutions[r][0] != 0; r++) {
        if (g_Resolutions[r][2] == s_pickedId && s_pickedId != g_Settings.resolutionId) {
            g_Settings.resolutionId = s_pickedId;
            RE_GLOBAL(0x00602CCC, u8) = 0;       // g_SettingsClean
            g_ShellDescriptor.video.width = (u16)g_Resolutions[r][0];
            g_ShellDescriptor.video.height = (u16)g_Resolutions[r][1];
            break;
        }
    }
    s_picked = false;
}

// The pilot's file is read only at the login, so the opening movies and the first menus would run in 640x480. At the start
// this takes the resolution of the last pilot from it. g_SettingsLoaded stays 0: the login loads the file as before.
static void Shell_UseLastPilotsResolution(void)
{
    static bool done;
    if (done || g_CurrentPlayer < 0)
        return;
    done = true;
    if (!Profile_LoadCurrent())
        return;
    u32 id = Resolution_Nearest(g_Settings.resolutionId);
    for (s32 r = 0; g_Resolutions[r][0] != 0; r++) {
        if (g_Resolutions[r][2] == id && RES_USABLE(r)) {
            g_AppDescriptor.video.width = (u16)g_Resolutions[r][0];
            g_AppDescriptor.video.height = (u16)g_Resolutions[r][1];
        }
    }
}
#endif

// 004dbc4c: the index-th usable resolution (counting from 0): "<w> x <h>" into `text` (when not
// NULL) and its id into *id (when not NULL). Usable = bit id set in g_ResolutionMask.
// Returns 0 even when there are fewer resolutions.
u32 __cdecl Shell_GetResolution(s32 index, char* text, u32* id)
{
    index++;
    for (s32 i = 0; g_Resolutions[i][0] != 0; i++) {
        if (RES_USABLE(i)) {
            index--;
            if (index == 0) {
                if (text != NULL)
                    CRT_sprintf(text, "%d x %d", g_Resolutions[i][0], g_Resolutions[i][1]);
                if (id != NULL)
                    *id = g_Resolutions[i][2];
#ifdef RE_ENHANCEMENTS
                if (text == NULL && id != NULL) {   // select_res of the video page, or its search for the current one
                    s_pickedId = g_Resolutions[i][2];
                    s_pickedTime = GetTickCount();
                    s_picked = true;
                }
#endif
                break;
            }
        }
    }
    return 0;
}
RE_HOOK(0x004DBC4C, Shell_GetResolution);

// 004dbea7: 1 for a machine of at least 200 MHz running the Glide driver.
u32 __cdecl Shell_IsFastMachine(void)
{
    u32 cpu[2];
    gsys_GetCpuInfo(cpu);
    if ((cpu[1] & 0xffff) >= 200 && g_VideoDeviceList->driverType[g_AppDescriptor.hal.videoDevice] == 1)
        return 1;
    return 0;
}
RE_HOOK(0x004DBEA7, Shell_IsFastMachine);

// 004dca03: empty module shutdown of the GAME service.
void __cdecl GameMod_Shutdown(void) {}
RE_HOOK(0x004DCA03, GameMod_Shutdown);

// 0046c2c4 / 0046c920: empty in this build.
void __cdecl hal_helper_SetDisplayMode(void) {}
RE_HOOK(0x0046C2C4, hal_helper_SetDisplayMode);
void __cdecl Main_Nop(void) {}
RE_HOOK(0x0046C920, Main_Nop);

// ---- shell start-up -----------------------------------------------------------------------

// Result of the video service's query function (VIDEO service [1]); only +0x10 is used here.
typedef struct VideoServiceInfo {
    u8  unk_00[0x10];
    u32 bitsPerPixel;   // +0x10 of the screen bitmap (InsaneBitmap)
} VideoServiceInfo;

// 004da876: before the Fett front end starts: scans the pilot roster, counts the usable video modes
// of the selected device (modes with the current depth whose size is in g_Resolutions; ids below 5
// only with passcode30), tests the gamma, sets the volumes and loads the high scores.
void __cdecl Shell_InitFettDefaults(void)
{
    Roster_Scan();
    g_ResolutionMask = 0;
    u8 device = g_AppDescriptor.hal.videoDevice;
    g_VideoModeCount = g_VideoDeviceList->numModes[device];
    s32 modes = g_VideoModeCount;
    for (s32 i = 0; i < modes; i++) {
        u16* mode = (u16*)((u8*)g_VideoDeviceList->modes[device] + i * 6);   // {u16 w, u16 h, u8 depth, ..}
        u32 depth = *((u8*)mode + 4);
        VideoServiceInfo* info = ((VideoServiceInfo * (__cdecl*)(void))(g_videoSvc_ServiceFn[1]))();
        if (depth == info->bitsPerPixel) {
            bool found = false;
            for (s32 r = 0; g_Resolutions[r][0] != 0; r++) {
                if (mode[0] == g_Resolutions[r][0] && mode[1] == g_Resolutions[r][1]) {
                    if ((s32)g_Resolutions[r][2] > 4 || g_Settings.passcode30 != 0)
                        RES_SET_USABLE(r);
                    else
                        g_VideoModeCount--;
                    found = true;
                    break;
                }
            }
            if (!found)
                g_VideoModeCount--;
        } else {
            g_VideoModeCount--;
        }
    }
#ifdef RE_ENHANCEMENTS
    // In a window or borderless no display mode is set: every reported size will do, not just the first 32 of the driver.
    if (windowed_Enabled()) {
        g_VideoModeCount = 0;
        for (s32 r = 0; g_Resolutions[r][0] != 0; r++) {
            RES_SET_USABLE(r);
            g_VideoModeCount++;
        }
    }
    Shell_UseLastPilotsResolution();
#endif
#ifdef RE_ENHANCEMENTS
    extern int pc_gammaWorks;               // pc_profile.c: for the pilots' files read later
    pc_gammaWorks = hal_SetGamma(1.3f) != 0;
    if (!pc_gammaWorks)
#else
    if (!hal_SetGamma(1.3f))
#endif
        g_Settings.gammaX10 = -1;
    else if (g_Settings.gammaX10 == -1)
        g_Settings.gammaX10 = 13;
    if (g_CurrentPlayer > -1) {
        g_GameInfo.volume[0] = (u8)g_Settings.volume[0];
        g_GameInfo.volume[1] = (u8)g_Settings.volume[1];
        g_GameInfo.volume[2] = (u8)g_Settings.volume[2];
    } else {
        g_GameInfo.volume[0] = (u8)g_DefaultVolume[0];
        g_GameInfo.volume[1] = (u8)g_DefaultVolume[1];
        g_GameInfo.volume[2] = (u8)g_DefaultVolume[2];
    }
    Settings_ApplyAudio();
#ifdef RE_V10
    if (Shell_IsFastMachine() && g_CurrentPlayer > -1)   // the same test, written out here in 1.0
        g_Settings.vsync = 0;
#endif
    if (!HighScores_Load()) {
        HighScores_InitDefaults();
        HighScores_Save();
    }
}
RE_HOOK(0x004DA876, Shell_InitFettDefaults);

// 004dbf00: starts the INSANE shell (LecShare services). First call: shell surface size from the
// application descriptor, every service uses the rogue implementation, input device info and the
// registry joystick, then LecMain(1, argv). Later calls restart it when g_ShellRestart is set.
void __cdecl PC_StartShell(void)
{
    s32 argc = 1;
    char* argv[10] = {0};
    if (g_ShellFirstStart) {
        g_ShellFirstStart = 0;
        g_ShellWidth = (s16)g_AppDescriptor.video.width;
        g_ShellHeight = (s16)g_AppDescriptor.video.height;
        g_ShellLayerW = 20;
        g_ShellLayerH = 20;
        g_ShellBytesPerPixel = ((s16)g_AppDescriptor.video.bpp + (((s16)g_AppDescriptor.video.bpp >> 31) & 7)) >> 3;   // bpp / 8
        g_LecUseRogueVideo = 1;
        g_LecUseRogueMemory = 1;
        g_LecUseRogueMouse = 1;
        g_LecUseRogueKeyboard = 1;
        g_LecUseRogueJoystick = 1;
        gsys_LogPrintf("===================================================\nSCOUNDREL PC ---> Version %.3f, (US_Build %d) <---\n\n", 1.0, 59);
        gsys_GetInputDeviceInfo(&g_InputDevices);
        Ctrl_FlagForceFeedbackSticks();
        Ctrl_SelectRegistryJoystick();
#ifdef RE_ENHANCEMENTS
        option_PickPad();               // the one picked on the joystick page, if it is there
#endif
        Shell_RegisterText();
        LecMain(argc, argv);
    } else if (g_ShellRestart) {
        LecMain_Restart(argc, argv, 0);
    }
    g_ShellRestart = 0;
}
RE_HOOK(0x004DBF00, PC_StartShell);

// 004dc052: tears the Fett front end down once (g_ShellRestart marks it as shut down).
void __cdecl FettMain_ShutdownFett(void)
{
    if (!g_ShellRestart) {
        LecMain_LogMemory("FettMain_ShutdownFett, before fett_module_terminate");
        Fett_Shutdown();
        LecMain_LogMemory("FettMain_ShutdownFett, after fett_module_terminate");
        LecMain_Shutdown();
        LecMain_LogMemory("FettMain_ShutdownFett, after fett_lecshare_cleanup");
        g_ShellRestart = 1;
    }
}
RE_HOOK(0x004DC052, FettMain_ShutdownFett);

// 004dd07c: entry of the application proper (GAME service [8]).
s32 __cdecl ApplicationRun(s32 argc, char** argv)
{
    LecMain_LogMemory("ApplicationRun, start");
    Shell_InitFettDefaults();
    LecMain_LogMemory("ApplicationRun, after InitFettDefaults");
    Fett_Initialize(argc, argv);
    LecMain_LogMemory("ApplicationRun, after fett_module_initialize, before game_start_part2");
    main_GameStateLoop();
    return 0;
}
RE_HOOK(0x004DD07C, ApplicationRun);

// ---- shell resources ----------------------------------------------------------------------

// 004dc91a: frees the backdrop tile materials and their id array.
void __cdecl Shell_FreeTiles(void)
{
    if (!g_ShellTilesCreated)
        return;
    g_ShellTilesCreated = 0;
    u16* ids = g_ShellLayer.tiles;
    for (s32 i = 0; i < g_ShellTileCount; i++)
        hal_MaterialFree(ids[i]);
    gsys_free(ids);
}
RE_HOOK(0x004DC91A, Shell_FreeTiles);

// 004dc4d8: releases what `mask` names (0x10 = everything): 8 speech, 4 audio banks and the two
// resource groups, 2 backdrop tiles.
void __cdecl Shell_FreeResources(u32 mask)
{
    u8 all = mask & 0x10;
    if (all || (mask & 8))
        Speech_Shutdown();
    if (all || (mask & 4)) {
        Audio_Shutdown();
        gsys_UnregisterResource(g_LevelResGroup);
#ifndef RE_V10
        gsys_UnregisterResource(-1);
#endif
    }
    if (all || (mask & 2))
        Shell_FreeTiles();
}
RE_HOOK(0x004DC4D8, Shell_FreeResources);

// 004dc5f0: builds the shell view (g_ShellView with its 2D layer g_ShellLayer) and one 16 bit texture per
// backdrop tile ("Tile<n>"). The tile material record is not cleared before use, only the name is set
// (as in the original).
void __cdecl Shell_CreateTiles(void)
{
    g_ShellLayer.prev = NULL;
    g_ShellLayer.next = g_ShellLayer.prev;
    g_ShellLayer.cols = (u16)g_ShellLayerW;
    g_ShellLayer.rows = (u16)g_ShellLayerH;
    g_ShellLayer.tiles = gsys_malloc(g_ShellTileCount * 2, 0);
    g_ShellLayer.positions = NULL;
    g_ShellLayer.flags = 0;
    // floor/ceil of an integral value in the original, so plain integer halves
    g_ShellLayer.x = -(f32)(g_ShellWidth / 2);
    g_ShellLayer.y = -(f32)(g_ShellHeight / 2);
    g_ShellLayer.fog = 0;
    g_ShellLayer.scaleY = 1.0f;
    g_ShellLayer.scaleX = g_ShellLayer.scaleY;
    g_ShellView.root = NULL;
    g_ShellView.lights = NULL;
    g_ShellView.bitmaps = &g_ShellLayer;
    g_ShellView.backBitmaps = NULL;
    g_ShellView.width = g_ShellWidth;
    g_ShellView.height = g_ShellHeight;
    g_ShellView.centerX = g_ShellView.width / 2;
    g_ShellView.centerY = g_ShellView.height / 2;
    g_ShellView.fovDeg = 45.0f;
    g_ShellView.zNear = 1.0f;
    g_ShellView.zFar = 2.0f;
    hal_MtxIdentity(&g_ShellView.matrix);

    for (s32 i = 0; i < g_ShellTileCount; i++) {
        HalMaterial* mat = gsys_malloc(sizeof(HalMaterial), 0);
        CRT_sprintf(mat->name, "Tile%d", i);
        HalTexInfo* tex = gsys_malloc(sizeof(HalTexInfo), 0);
        tex->name = mat->name;
        tex->width = (u16)g_ShellTileW;
        tex->height = (u16)g_ShellTileH;
        tex->mipCount = 1;
        tex->flags = HALTEX_RGBA16;
        tex->mip[0] = gsys_malloc(g_ShellBytesPerPixel * g_ShellTileW * g_ShellTileH, 0);
        u16 id = (u16)hal_MaterialCreateAuto(mat, tex, 1);
        if (id == 0xffff)
            CRT_exit(1);
        g_ShellLayer.tiles[i] = id;
        g_ShellTiles[i].material = id;
        gsys_free(tex->mip[0]);
        gsys_free(tex);
        gsys_free(mat);
    }
    g_ShellTilesCreated = 1;
}
RE_HOOK(0x004DC5F0, Shell_CreateTiles);

// 004dc54e: inverse of Shell_FreeResources: 2 tiles, 4 the "data"/"data2" resource groups and sound
// banks, 8 speech (package 0 at the speech volume).
void __cdecl Shell_LoadResources(u32 mask)
{
    u8 all = mask & 0x10;
    if (all || (mask & 2))
        Shell_CreateTiles();
    if (all || (mask & 4)) {
        g_LevelResGroup = gsys_RegisterResource("data");
#ifndef RE_V10
        gsys_RegisterResource("data2");
#endif
        Audio_LoadSoundBanks();
    }
    if (all || (mask & 8))
        Speech_Init(0, g_GameInfo.volume[2]);
}
RE_HOOK(0x004DC54E, Shell_LoadResources);

// 004dc896: after a lost device: clears the tiles' dirty flags and redraws the shell view once.
void __cdecl Shell_RestoreSurfaces(void)
{
    if (g_VideoBlitDepth != 0)
        return;
    if (Video_Lock()) {
        for (s32 i = 0; i < g_ShellTileCount; i++) {
            if (g_ShellTiles[i].dirty)
                g_ShellTiles[i].dirty = 0;
        }
        hal_IsRenderReady();
        hal_BeginFrame();
        hal_RenderView(&g_ShellView);
        hal_TerminateFrameDL();
        hal_EndFrame();
    }
    Video_Unlock();
}
RE_HOOK(0x004DC896, Shell_RestoreSurfaces);

// ---- front end frame loop -----------------------------------------------------------------

// 004dc09a: runs the Fett front end. `arg` selects the resources to load (Shell_LoadResources),
// `freeMask` those to release when leaving to start a mission (Shell_FreeResources). Picks the
// start view from the last mission result / continue mode, plays the menu music and loops
// Fett_Begin until g_ShellExit (quit: returns after a full shutdown, the value left in the
// register is whatever hal_ShutdownCommon returns) or g_ShellLeave without g_ShellQuitToggle
// (to a mission: returns g_ShellResult).
u16 __cdecl FettMain_FruteLoop(u32 arg, u32 freeMask)
{
    char viewName[0x40];
    s32 musicSeq = -1;
    f32 frameTime = 0.033333335f;   // 0x3d088889 = 1/30 for Speech_Update
    u8 firstFrame = 1;
    u8 anyInput = 0;

    Shell_LoadResources(arg);
    g_ShellLeave = 0;
    g_ShellQuitToggle = 0;
    g_ShellResult = 1;

    // The view to open depends on how the last mission ended.
    bool leave = false;     // true: skip the front end, go straight to the "turning off" path
    bool pickView = true;   // false: viewName was chosen below
    switch (g_MissionResult) {
    case 3:
        CRT_strcpy(viewName, "rogueLogin_P.slb");
        pickView = false;
        break;
    case 6:
        g_MissionResult = 0;
        PC_StartShell();
        CRT_strcpy(viewName, "rogueLogin_P.slb");
        pickView = false;
        break;
    case 4:
        g_MissionResult = 0;
        PC_StartShell();
        CRT_strcpy(viewName, "rogueTitle2_P.slb");
        pickView = false;
        break;
    case 5:
        g_MissionResult = 0;
        PC_StartShell();
        CRT_strcpy(viewName, "rogueLogin_P.slb");
        pickView = false;
        break;
    case 0:
    case 1:
        break;
    case 2:
        if (g_ContinueMode != 0)
            leave = true;
        break;
    default:
        leave = true;
        break;
    }

    if (!leave) {
        if (pickView) {
            if (g_LoopMode == 5)
                g_gameSvc_ServiceFn[1]();
            else if (g_ContinueMode != 0 && g_LoopMode == 6)
                g_ShellQuitState = 3;
            else if (g_ContinueMode == 0)
                g_ShellLeave = 0;
            switch (g_ShellQuitState) {
            case 1:  CRT_strcpy(viewName, "rogueTitle2_P.slb"); break;
            case 3:  CRT_strcpy(viewName, "config\\general_P.slb"); break;
            default: CRT_strcpy(viewName, "rogueLogin_P.slb"); break;
            }
            g_ShellQuitState = 0;
        }

        // menu music, unless the intro already started it
        if (g_FrontendFlag60 == 0 || g_OptFrontendIntro == 0) {
            Audio_PushGroup(0x1f);
            Audio_LoadSong(g_GameThreadId, 0x5c);
            sndVolume(0x7f, 0x32, 0xfe);
        }
        musicSeq = sndSeqPlay(0x1f, 0x5c, Audio_GetSongData(0x5c), NULL);
        sndVolume(0x78, 0xc8, 0xfd);
        g_fettShell_ServiceFn[3]();
        Fett_GotoView("rogue\\", viewName, 0);
        LecMain_LogMemory("FettMain_FruteLoop, before the main loop");

        while (!g_ShellExit) {
            gsys_PollInput();
            anyInput = MouseMod_Poll();
            anyInput = (KbdMod_Update() != 0 || anyInput != 0);
            anyInput = (JoyMod_Update() != 0 || anyInput != 0);   // not used further
            if (g_ShellLeave && !g_ShellQuitToggle)
                goto turnOff;
            if (firstFrame)
                Video_SetUseBuffer(1);
            g_ShellExit = Fett_Begin();
#ifdef RE_ENHANCEMENTS
            if (gsys_IsQuitRequested())   // the window was closed; the original's shell does not notice and goes on
                g_ShellExit = 1;
            Shell_ApplyPickedResolution();
            menuScale_ShellUpdate(g_ShellDescriptor.video.width, g_ShellDescriptor.video.height);
#endif
            if (g_SpriteActive)
                Sprite_TimerProc();
            if (firstFrame) {
                Video_SetUseBuffer(0);
                firstFrame = 0;
            }
            Speech_Update(frameTime);
            if (hal_TakeModeChanged())
                gra_BlitRawScreen();
            Debug_ScreenshotKey();
        }

        // quit: fade the music out and shut everything down
        sndSeqVolume(0, 0x384, musicSeq, 1);
        while (sndSeqCheck(musicSeq))
            ;
        LecMain_LogMemory("FettMain_FruteLoop, before final close stuff");
        Shell_FreeResources(0x10);
        FettMain_ShutdownFett();
        Cifr_LoadEffectSet(-1);
        return (u16)hal_ShutdownCommon();
    }

turnOff:
    // leaving for a mission (or no front end at all): stop the music, free what freeMask names
    LecMain_LogMemory("FettMain_FruteLoop, turning off fett temporarily");
    g_fettShell_ServiceFn[2]();
    sndSeqVolume(0, 0x320, musicSeq, 1);
    while (sndSeqCheck(musicSeq))
        ;
    Audio_FreeSong(musicSeq);
    Shell_FreeResources(freeMask);
    LecMain_LogMemory("FettMain_FruteLoop, before returning Next_N64 thing");
    if (!(g_GameInfo.flags & GAMEF_DEMO))
        Sprite_ClearAll();
    return g_ShellResult;
}
RE_HOOK(0x004DC09A, FettMain_FruteLoop);
