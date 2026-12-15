// src/main/GameLoop.c and data.c (platform): mode handlers and resource helpers
// of the game thread. Decompiled from ROGUE SQUADRON.EXE v1.0.
// GameLoop_Init / Run / Shutdown and main_GameStateLoop are still original.
#include "re/hook.h"
#include "platform/base.h"
#include "platform/gsys.h"
#include "platform/input.h"
#include "platform/game.h"

#define g_DeferredCalls  RE_ARRAY(0x0064AF20, u8)      // 48 x 16 bytes
#define g_MissionResult  RE_GLOBAL(0x00704944, u8)
#define g_LoopSubState   RE_GLOBAL(0x00704D20, u8)
#define g_LoopFlags      RE_GLOBAL(0x00704D24, u32)
#define g_LoopEvents     RE_GLOBAL(0x00704D38, u32)
#define g_LoopTimer      RE_GLOBAL(0x00704D30, f32)
#define g_GameThreadId   RE_GLOBAL(0x00704FF0, u32)
#define g_dataArchive    RE_GLOBAL(0x007051F0, void*)  // archive group of the game's data
#define g_Unk704fe0      RE_GLOBAL(0x00704FE0, u16)
#define g_OpkgType       RE_GLOBAL(0x00704FF4, u16)
#define g_OptOpkgType    RE_GLOBAL(0x005F8880, s32)
#define g_JoystickStates RE_ARRAY(0x007048C0, GsysJoystickState)
#define g_KeyboardState  RE_GLOBAL(0x00704980, GsysKeyboardState)
#define g_MouseState     RE_GLOBAL(0x007041F0, GsysMouseState)

u8 __fastcall gsys_SetInputBuffer(u8 kind, void* buffer);   // gsys/gsys_input.cpp

RE_FUNC(0x0048BA54, u8,   __cdecl,   Speech_IsIdle, ());
RE_FUNC(0x0047EF53, void, __cdecl,   Fade_Request, (u32* color, u32 arg));
RE_FUNC(0x0059DCF0, void, __cdecl,   Assert_Fail, (const char* expr, const char* file, int line));
RE_FUNC(0x0059DCA0, void, __cdecl,   crt_srand, (u32 seed));
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00586E60, int,  __stdcall, gsys_LoadResource, (u32 thread, u16* asyncStatus, int group, char* name, u16 flags));
RE_FUNC(0x005872D0, u8,   __stdcall, gsys_UnloadResource, (u32 thread, int slot));
RE_FUNC(0x005873F0, u32,  __stdcall, gsys_GetResourceLength, (int group, char* name));
RE_FUNC(0x00587500, u8,   __stdcall, gsys_GetData, (u32 thread, u16* asyncStatus, int slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x00432D40, void, __cdecl,   Fonts_Init, ());          // 00432d40 (frontend)
RE_FUNC(0x0043AC40, void, __cdecl,   LoadSave_Init, ());       // 0043ac40
RE_FUNC(0x00475368, void, __cdecl,   Radar_Init, ());          // 00475368
RE_FUNC(0x004DBF00, void, __cdecl,   PC_StartShell, ());

// 00469f15: stores a deferred call {fn, arg} in the first free of 48 slots
// (slot byte +0xe = used, +0xd = 0, +0xc = 1). False when the table is full.
u8 __cdecl GameLoop_AddDeferredCall(void* fn, void* arg)
{
    int i = 0;
    while (i < 0x30 && g_DeferredCalls[i * 0x10 + 0xe] != 0)
        i++;
    if (i != 0x30) {
        u8* slot = g_DeferredCalls + i * 0x10;
        slot[0xe] = 1;
        slot[0xd] = 0;
        slot[0xc] = 1;
        *reinterpret_cast<void**>(slot) = fn;
        *reinterpret_cast<void**>(slot + 4) = arg;
    }
    return i != 0x30;
}
RE_HOOK(0x00469F15, GameLoop_AddDeferredCall);

// 0046afc8: loop mode with nothing to do.
void __cdecl GameLoop_ModeNop() {}
RE_HOOK(0x0046AFC8, GameLoop_ModeNop);

// 0046af45 (mode 4, mission lost): once speech is idle, report result 2 and trigger loop event 0.
void __cdecl GameLoop_ModeEndingLose()
{
    if (g_LoopSubState == 0 && Speech_IsIdle()) {
        g_MissionResult = 2;
        g_LoopEvents |= 1;
        g_LoopSubState++;
    }
}
RE_HOOK(0x0046AF45, GameLoop_ModeEndingLose);

// 0046af8a (mode 3, mission won): same with result 1.
void __cdecl GameLoop_ModeEndingWin()
{
    if (g_LoopSubState == 0 && Speech_IsIdle()) {
        g_MissionResult = 1;
        g_LoopEvents |= 1;
        g_LoopSubState++;
    }
}
RE_HOOK(0x0046AF8A, GameLoop_ModeEndingWin);

// 0046afcd (mode 6): fades out; when the timer drops below 0.5 s the fade
// request is sent once; at 0 the loop gets flag 0x40 (exit).
void __cdecl GameLoop_ModeQuitFade(f32 dt)
{
    u32 black = 0xff000000;
    if (g_LoopTimer > 0.5f && g_LoopTimer - dt <= 0.5f)
        Fade_Request(&black, 0x40000000);
    g_LoopTimer -= dt;
    if (g_LoopTimer < 0.0f)
        g_LoopFlags |= 0x40;
}
RE_HOOK(0x0046AFCD, GameLoop_ModeQuitFade);

// 00469060: loads a resource of the data archive synchronously into a fresh
// gsys block of the file's size. memFlags are gsys_malloc flags.
void* __cdecl Data_LoadResourceEx(char* name, u16 memFlags)
{
    u32 size = gsys_GetResourceLength((int)g_dataArchive, name);
    void* dest = gsys_malloc(size, memFlags);
    if (dest == nullptr)
        Assert_Fail(reinterpret_cast<const char*>(0x005F832C),    // "resBuf != NULL"
                    reinterpret_cast<const char*>(0x005F8300), 0x24);
    int slot = gsys_LoadResource(g_GameThreadId, nullptr, (int)g_dataArchive, name, 0);
    if (gsys_GetData(g_GameThreadId, nullptr, slot, 0, size, dest) != 0)
        Assert_Fail(reinterpret_cast<const char*>(0x005F8368),    // "res != FALSE"
                    reinterpret_cast<const char*>(0x005F833C), 0x2d);
    gsys_UnloadResource(g_GameThreadId, slot);
    return dest;
}
RE_HOOK(0x00469060, Data_LoadResourceEx);

// 00469116
void* __cdecl Data_Load(char* name) { return Data_LoadResourceEx(name, 0); }
RE_HOOK(0x00469116, Data_Load);

// 0046cc00: entry point of the game thread.
void __stdcall App_GameThreadMain(GsysThread* self)
{
    g_GameThreadId = self->id;
    gsys_SetInputBuffer(GSYS_INPUT_JOYSTICK, g_JoystickStates);
    gsys_SetInputBuffer(GSYS_INPUT_KEYBOARD, &g_KeyboardState);
    gsys_SetInputBuffer(GSYS_INPUT_MOUSE, &g_MouseState);
    Fonts_Init();
    crt_srand(1);
    LoadSave_Init();
    Radar_Init();
    g_Unk704fe0 = 0;
    g_OpkgType = (u16)g_OptOpkgType;
    PC_StartShell();
}
RE_HOOK(0x0046CC00, App_GameThreadMain);

// ---- loop event handlers (platform, round 2) ------------------------------------
// The loop-event table (0x5f8620) maps event bits of g_LoopEvents to these handlers;
// a handler returns nonzero to clear its bit.
#define g_LoopMode        RE_GLOBAL(0x00704D28, u32)
#define g_PauseKeepMenu   RE_GLOBAL(0x00704D2C, u8)
#define g_PauseActive     RE_GLOBAL(0x007051F5, u8)
#define g_PauseRequested  RE_GLOBAL(0x007051F6, u8)
#define g_PlayerDying     RE_GLOBAL(0x00704FED, u8)
#define g_MusicDucked     RE_GLOBAL(0x007041CE, u8)
#define g_PlayerActive    RE_ARRAY(0x00704D40, u8)      // PlayerState array, stride 0x2a0

RE_FUNC(0x0046833E, s32,  __cdecl,    Ctrl_IsActionDown_, (s32 player, s32 action));
RE_FUNC(0x0046861E, void, __cdecl,    Ctrl_LatchAction_, (s32 player, s32 action));
RE_FUNC(0x00468688, void, __cdecl,    Ctrl_UnlatchAction_, (s32 player, s32 action));
RE_FUNC(0x00593722, void, __fastcall, sndVolume2, (u8 volume, u32 timeMs, u32 channel));
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (u8 volume, u32 timeMs, u32 channel));
RE_FUNC(0x00489961, void, __cdecl,    SongMgr_FadeOutAll, (f32 seconds));
RE_FUNC(0x0048BAEE, void, __cdecl,    Speech_BeginHold, ());
RE_FUNC(0x0048BB04, void, __cdecl,    Speech_EndHold, ());
RE_FUNC(0x00573D40, void, __cdecl,    hal_IsRenderReady, ());
RE_FUNC(0x00584E20, void, __fastcall, gsys_FFStopAll, (u32 keepMenu));

// 0046b141, loop event 0: fade to black and quit.
s32 __cdecl GameLoop_OnQuitFade(s32 id, f32 dt)
{
    (void)id; (void)dt;
    for (int p = 0; p < 1; p++)
        Ctrl_UnlatchAction_(p, 0xd);
    if (g_LoopMode != 6) {
        g_LoopMode = 6;
        sndVolume(0, 1000, 0xff);
        g_LoopTimer = 1.1f;
    }
    return 1;
}
RE_HOOK(0x0046B141, GameLoop_OnQuitFade);

// 0046b1a4, loop event 4: pause.
s32 __cdecl GameLoop_OnPause(s32 id, f32 dt)
{
    (void)id; (void)dt;
    if (g_LoopMode == 0) {
        g_LoopMode = 5;
        g_LoopFlags |= 1;
        g_PauseKeepMenu = (g_LoopFlags & 0x100) == 0;   // evaluated after bit 0 was set
        g_LoopFlags |= 0x100;
        g_PauseActive = 1;
        g_PauseRequested = 1;
        gsys_FFStopAll(g_PauseKeepMenu);
        sndVolume2(0x32, 500, 0xfd);
        sndVolume2(0, 500, 0xfe);
        Speech_BeginHold();
        g_MusicDucked = 0;
        for (int p = 0; p < 1; p++) {
            u8* player = g_PlayerActive + p * 0x2a0;
            if (*player != 0 && Ctrl_IsActionDown_(p, 0) != 0 && g_PauseActive == 0 && g_PlayerDying == 0) {
                // (never true here: g_PauseActive was just set; kept as in the original)
                *(u32*)(player + 0x298) = 0;
                *(u32*)(player + 0x29c) = 0x1e;
                Ctrl_LatchAction_(p, 0xd);
            }
        }
    }
    return 1;
}
RE_HOOK(0x0046B1A4, GameLoop_OnPause);

// 0046b2c5, loop event 5: unpause.
s32 __cdecl GameLoop_OnUnpause(s32 id, f32 dt)
{
    (void)id; (void)dt;
    if (g_LoopMode == 5) {
        g_LoopMode = 0;
        u32 flags = g_LoopFlags & ~1u;
        if (g_PauseKeepMenu != 0)
            flags = g_LoopFlags & ~0x101u;   // clears the menu bit as well
        g_LoopFlags = flags;
        g_PauseActive = 0;
        g_PauseRequested = 0;
        sndVolume2(0x7f, 500, 0xfd);
        sndVolume2(0x7f, 500, 0xfe);
        Speech_EndHold();
        for (int p = 0; p < 1; p++) {
            u8* player = g_PlayerActive + p * 0x2a0;
            if (*player != 0 && g_PauseActive == 0 && g_PlayerDying == 0)
                Ctrl_UnlatchAction_(p, 0xd);
            hal_IsRenderReady();
        }
    }
    return 1;
}
RE_HOOK(0x0046B2C5, GameLoop_OnUnpause);

// 0046b4e0, loop event 8: while dying, fade the music and advance the death sub-state.
s32 __cdecl GameLoop_OnEvent8(s32 id, f32 dt)
{
    (void)id; (void)dt;
    if (g_LoopMode == 1) {
        SongMgr_FadeOutAll(0.75f);
        g_LoopSubState++;
    }
    return 1;
}
RE_HOOK(0x0046B4E0, GameLoop_OnEvent8);
