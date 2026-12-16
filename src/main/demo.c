// Demo / attract playback state (platform; funcmap files these under controller.c).
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "platform/base.h"
#include "platform/game.h"
#include "platform/input.h"

#define g_GameInfo             RE_GLOBAL(0x00704220, GameInfo)
#define g_Unk704fe0            RE_GLOBAL(0x00704FE0, u16)   // low half of a u32
#define g_OpkgType             RE_GLOBAL(0x00704FF4, u16)   // low half of a u32
#define g_DemoSavedCheatFlags  RE_GLOBAL(0x0064AEC0, u32)
#define g_DemoSavedVolume      RE_ARRAY(0x0064AEC4, u8)
#define g_DemoSavedFlags       RE_GLOBAL(0x0064AEC8, u32)
#define g_DemoData             RE_GLOBAL(0x0064AECC, f32*)  // 12-byte records {dt, ...}
#define g_DemoSavedInfo05      RE_GLOBAL(0x0064AED0, u8)
#define g_DemoFrame            RE_GLOBAL(0x0064AEDC, s32)
#define g_JoystickStates       RE_ARRAY(0x007048C0, GsysJoystickState)
#define g_LoopEvents           RE_GLOBAL(0x00704D38, u32)
#define g_MissionResult        RE_GLOBAL(0x00704944, u8)
#define g_MouseState           RE_GLOBAL(0x007041F0, GsysMouseState)
#define g_KeyboardState        RE_GLOBAL(0x00704980, GsysKeyboardState)
#define g_DemoNames            RE_ARRAY(0x005F8048, char*)   // six demo names (c1_l1 ...)

RE_FUNC(0x0043BD11, void, __cdecl, Volume_Apply, ());      // re-applies GameInfo.volume
RE_FUNC(0x0059DCA0, void, __cdecl, crt_srand, (u32 seed));  // game's own srand
RE_FUNC(0x0059DCF0, void, __cdecl, Assert_Fail, (const char* expr, const char* file, int line));
RE_FUNC(0x0059E470, int, __cdecl, CRT_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (char* name));

// 004661a0: when a demo or attract run is active, remember the flags, set
// flag bit 0 (stop request) and two request words to 1.
void __cdecl Demo_RequestStop()
{
    if ((g_GameInfo.flags & 0x20) || (g_GameInfo.flags & 0x40)) {
        g_DemoSavedFlags = g_GameInfo.flags;
        g_GameInfo.flags |= 1;
        g_Unk704fe0 = 1;
        g_OpkgType = 1;
    }
}
RE_HOOK(0x004661A0, Demo_RequestStop);

// 00466549: time step of the current demo record; `fallback` after 900 records.
f32 __cdecl Demo_GetFrameTime(f32 fallback)
{
    if (g_DemoFrame < 900)
        fallback = g_DemoData[g_DemoFrame * 3];
    return fallback;
}
RE_HOOK(0x00466549, Demo_GetFrameTime);

// 0046620c: undoes Demo_SaveSettings.
void __cdecl Demo_RestoreSettings()
{
    g_GameInfo.cheatFlags = g_DemoSavedCheatFlags;
    g_GameInfo.flags = g_DemoSavedFlags;
    g_GameInfo.unk_05 = g_DemoSavedInfo05;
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
    g_GameInfo.cheatFlags = 0x237;
    if (oldCheats & 0x2000000)
        g_GameInfo.cheatFlags = 0x2000237;
    g_GameInfo.flags = 0x11;
    g_GameInfo.volume[0] = 0x7f;
    g_GameInfo.volume[1] = 0x7f;
    g_GameInfo.volume[2] = 0x7f;
    Volume_Apply();
    crt_srand(1);
    g_DemoFrame = 0;
    g_JoystickStates[0].x = 0;
    g_JoystickStates[0].y = 0;
    g_JoystickStates[0].buttons = 0;
    u8* d = ((u8*)(g_DemoData));
    *((u16*)(d + 6)) = 0;
    *((u16*)(d + 8)) = 0;
    *((u16*)(d + 4)) = 0;
    g_DemoData[0] = 0.033333335f;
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
    g_GameInfo.flags |= 0x20;
}
RE_HOOK(0x0046625A, Demo_Start);

// 004663c8: feeds the next recorded frame of the demo into joystick state `pad` (the demo
// replaces the device). Frame 840, or a button press on a real device, ends the demo with
// mission result 5 (4 when no button/key was pressed: normal end). After 900 frames the
// stick is neutral.
void __cdecl Demo_ReadFrame(s32 pad, u8* demo)
{
    GsysJoystickState* js = &g_JoystickStates[pad];
    if (g_DemoFrame == 0x348 || (js->buttons != 0 && js->valid == 1)) {
        g_LoopEvents |= 1;
        if (js->buttons != 0 || g_MouseState.buttons != 0 || g_KeyboardState.charCount != 0)
            g_MissionResult = 5;
        else
            g_MissionResult = 4;
    }
    if (g_DemoFrame < 900) {
        u8* rec = demo + g_DemoFrame * 0xc;
        js->x = *(s16*)(rec + 6);
        js->y = *(s16*)(rec + 8);
        js->buttons = *(u16*)(rec + 4);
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
