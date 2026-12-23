// Demo / attract playback state (function map: controller.c).
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "gsys/base.h"
#include "main/game.h"
#include "gsys/input.h"

#define g_GameInfo             RE_GLOBAL(0x00704220, GameInfo)
#define g_HudVariant            RE_GLOBAL(0x00704FE0, u16)   // low half of a u32
#define g_OpkgType             RE_GLOBAL(0x00704FF4, u16)   // low half of a u32
#define g_DemoSavedCheatFlags  RE_GLOBAL(0x0064AEC0, u32)
#define g_DemoSavedVolume      RE_ARRAY(0x0064AEC4, u8)
#define g_DemoSavedFlags       RE_GLOBAL(0x0064AEC8, u32)
typedef struct DemoRecord {
    f32 dt;
    u16 buttons;
    s16 x, y;
    u16 pad;
} DemoRecord;
RE_VAR(0x0064AECC, DemoRecord *, g_DemoData);
RE_VAR_DEF(0x0064AECC, 0x4, DemoRecord *, g_DemoData);
#define g_DemoSavedControlScheme      RE_GLOBAL(0x0064AED0, u8)
#define g_DemoFrame            RE_GLOBAL(0x0064AEDC, s32)
#define g_JoystickStates       RE_ARRAY(0x007048C0, GsysJoystickState)
#define g_LoopEvents           RE_GLOBAL(0x00704D38, u32)
#define g_MissionResult        RE_GLOBAL(0x00704944, u8)
#define g_MouseState           RE_GLOBAL(0x007041F0, GsysMouseState)
#define g_KeyboardState        RE_GLOBAL(0x00704980, GsysKeyboardState)
RE_VAR(0x005F8048, char*[6], g_DemoNames);  // six demo names (c1_l1 ...)

RE_FUNC(0x0043BD11, void, __cdecl, Volume_Apply, ());      // re-applies GameInfo.volume
RE_FUNC(0x0059DCA0, void, __cdecl, crt_srand, (u32 seed));  // game's own srand
RE_FUNC(0x0059DCF0, void, __cdecl, Assert_Fail, (const char* expr, const char* file, int line));
RE_FUNC(0x0059E470, int, __cdecl, CRT_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (char* name));

// 004661a0: when a demo or attract run is active, remember the flags and turn on the extra detail of the
// N64 memory expansion (GAMEF_HIGH_RES), the HUD and the object packages "1...".
void __cdecl Demo_UseHighRes()
{
    if ((g_GameInfo.flags & GAMEF_DEMO) || (g_GameInfo.flags & 0x40)) {
        g_DemoSavedFlags = g_GameInfo.flags;
        g_GameInfo.flags |= GAMEF_HIGH_RES;
        g_HudVariant = 1;
        g_OpkgType = 1;
    }
}
RE_HOOK(0x004661A0, Demo_UseHighRes);

// 00466549: time step of the current demo record; `fallback` after 900 records.
f32 __cdecl Demo_GetFrameTime(f32 fallback)
{
    if (g_DemoFrame < 900)
        fallback = g_DemoData[g_DemoFrame].dt;
    return fallback;
}
RE_HOOK(0x00466549, Demo_GetFrameTime);

// 0046620c: undoes Demo_SaveSettings.
void __cdecl Demo_RestoreSettings()
{
    g_GameInfo.cheatFlags = g_DemoSavedCheatFlags;
    g_GameInfo.flags = g_DemoSavedFlags;
    g_GameInfo.controlScheme = g_DemoSavedControlScheme;
    g_GameInfo.volume[0] = g_DemoSavedVolume[0];
    g_GameInfo.volume[1] = g_DemoSavedVolume[1];
    g_GameInfo.volume[2] = g_DemoSavedVolume[2];
    Volume_Apply();
}
RE_HOOK(0x0046620C, Demo_RestoreSettings);

// 004662c5: backs up cheat flags and volumes, then forces the demo setup:
// cheats 0x237 (keeping 0x2000000), flags 0x11, volume 0x7f, seed 1; rewinds
// the demo to frame 0 with a first step of 1/30 s.
void __cdecl Demo_SaveSettings()
{
    u32 oldCheats = g_GameInfo.cheatFlags;
    g_DemoSavedCheatFlags = oldCheats;
    g_DemoSavedVolume[0] = g_GameInfo.volume[0];
    g_DemoSavedVolume[1] = g_GameInfo.volume[1];
    g_DemoSavedVolume[2] = g_GameInfo.volume[2];
    g_GameInfo.cheatFlags = CTRLF_ALT_MODE | CTRLF_AUTO_PITCH | CTRLF_AUTO_LEVEL | CTRLF_DISPLAYS | CTRLF_COCKPIT |
                            CTRLF_LOOK_CENTRE;
    if (oldCheats & 0x2000000)
        g_GameInfo.cheatFlags = CTRLF_ALT_MODE | CTRLF_AUTO_PITCH | CTRLF_AUTO_LEVEL | CTRLF_DISPLAYS | CTRLF_COCKPIT |
                                CTRLF_LOOK_CENTRE | CTRLF_ROLL_BUTTON;
    g_GameInfo.flags = GAMEF_HIGH_RES | GAMEF_NO_SUBTITLES;
    g_GameInfo.volume[0] = 0x7f;
    g_GameInfo.volume[1] = 0x7f;
    g_GameInfo.volume[2] = 0x7f;
    Volume_Apply();
    crt_srand(1);
    g_DemoFrame = 0;
    g_JoystickStates[0].x = 0;
    g_JoystickStates[0].y = 0;
    g_JoystickStates[0].buttons = 0;
    g_DemoData[0].x = 0;
    g_DemoData[0].y = 0;
    g_DemoData[0].buttons = 0;
    g_DemoData[0].dt = 0.033333335f;
}
RE_HOOK(0x004662C5, Demo_SaveSettings);

// 0046625a: loads the recorded input of level `index` ("demo/<level>_DEM": 900 records of 12
// bytes {f32 dt; u16 buttons; s16 x; s16 y; u16 pad}), backs up and forces the settings of a
// demo run and sets the playback flag (GameInfo.flags 0x20).
void __cdecl Demo_Start(s32 index)
{
    char name[32];
    CRT_sprintf(name, "demo/%s_DEM", g_DemoNames[index]);
    g_DemoData = Data_Load(name);
    if (g_DemoData == NULL)
        Assert_Fail("current_demo_data != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\controller.c", 0x1ed);
    Demo_SaveSettings();
    g_GameInfo.flags |= GAMEF_DEMO;
}
RE_HOOK(0x0046625A, Demo_Start);

// 004663c8: feeds the next recorded frame of the demo into joystick state `pad` (the demo
// replaces the device). Frame 840, or a button press on a real device, ends the demo with
// mission result 5 (4 when no button/key was pressed: normal end). After 900 frames the
// stick is neutral.
void __cdecl Demo_ReadFrame(s32 pad, DemoRecord* demo)
{
    GsysJoystickState* js = &g_JoystickStates[pad];
    if (g_DemoFrame == 0x348 || (js->buttons != 0 && js->valid == 1)) {
        g_LoopEvents |= LOOPEV_QUIT;
        if (js->buttons != 0 || g_MouseState.buttons != 0 || g_KeyboardState.charCount != 0)
            g_MissionResult = 5;
        else
            g_MissionResult = 4;
    }
    if (g_DemoFrame < 900) {
        DemoRecord* rec = &demo[g_DemoFrame];
        js->x = rec->x;
        js->y = rec->y;
        js->buttons = rec->buttons;
        g_DemoFrame++;
    } else {
        js->x = 0;
        js->y = 0;
        js->buttons = 0;
    }
    js->valid = 1;
    js->z = 0;
    js->rx = 0;
    js->ry = 0;
    js->rz = 0;
    js->pov[0] = -1;
    js->axisMask = 3;
}
RE_HOOK(0x004663C8, Demo_ReadFrame);

RE_VAR_DATA(0x005F8048, 0x18, char*[6], g_DemoNames,
{
    "c1_l1", "c2_l1", "c2_l3", "c3_l1", "c3_l2", "c5_l2",
});
