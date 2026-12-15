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
