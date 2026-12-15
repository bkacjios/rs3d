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

// ---- GameLoop_Run (0046a3e4) -------------------------------------------------
#include <stddef.h>
#include "simulation/object.h"   // ObjFrame

#define g_LoopFlagsRun    g_LoopFlags
#define g_GameInfoFlags   RE_GLOBAL(0x00704240, u32)
#define g_DemoIndex       RE_GLOBAL(0x00704244, u8)
#define g_BlankFrames     RE_GLOBAL(0x00704CE0, s32)
#define g_MissionTime     RE_GLOBAL(0x00704268, f32)
#define g_MissionTime2    RE_GLOBAL(0x00704CDC, f32)
#define g_LevelTimers     RE_ARRAY(0x00704D00, f32)
#define g_LoopEventTable  RE_ARRAY(0x005F8620, LoopEventEntry)
#define g_FrameCount      RE_GLOBAL(0x00705504, u32)
#define g_RenderFrameCount RE_GLOBAL(0x00704FE4, u32)
#define g_DrawPlayerList  RE_GLOBAL(0x007051F8, u32)
#define g_WorldNodeId     RE_GLOBAL(0x00704260, u16)
#define g_ObjLists        RE_ARRAY(0x007071A0, u16)
#define g_Viewports       RE_ARRAY(0x00705000, u8)           // 300-byte records
#define g_MinFrameTime    RE_GLOBAL(0x005C0380, f32)
#define g_MaxFrameTime    RE_GLOBAL(0x005C0384, f32)
#define g_BorderRGB       RE_ARRAY(0x00703F88, u8)

RE_FUNC(0x0046625A, void, __cdecl,    Demo_Start, (s32 index));
RE_FUNC(0x00466549, f32,  __cdecl,    Demo_GetFrameTime, (f32 fallback));
RE_FUNC(0x0056A0F0, u32,  __fastcall, hal_GetFrameTiming, (void* out));
RE_FUNC(0x00586180, u8,   __cdecl,    gsys_PollInput, ());
RE_FUNC(0x00466AE7, void, __cdecl,    Ctrl_Update, (f32 dt));
RE_FUNC(0x0046AE36, void, __cdecl,    GameLoop_ModePlay, (f32 dt));
RE_FUNC(0x0046B04A, void, __cdecl,    GameLoop_ModeDeath, (f32 dt));
RE_FUNC(0x0040AB59, void, __cdecl,    Level_CallUpdate, (f32 dt));
RE_FUNC(0x0046D80A, s32,  __cdecl,    msg_SendToList, (u16 list, s16 msg, void* data));
RE_FUNC(0x004D92A3, void, __cdecl,    Water_Update, (f32 dt));
RE_FUNC(0x00469C51, s32,  __cdecl,    GameEvents_Update, (f32 dt));
RE_FUNC(0x0048B717, void, __cdecl,    Speech_Update, (f32 dt));
RE_FUNC(0x0048BE89, void, __cdecl,    Subtitles_Update, (f32 dt));
RE_FUNC(0x004618B5, void, __cdecl,    Camera_Control, ());          // takes no argument (caller pushes none)
RE_FUNC(0x004645A1, void, __cdecl,    Camera_Frame, (f32 dt));
RE_FUNC(0x0045D6FF, void, __cdecl,    Camera_UpdateListener, (f32 dt));
RE_FUNC(0x00489A15, void, __cdecl,    SongMgr_Update, (f32 dt));
RE_FUNC(0x004CBB8E, void, __cdecl,    L3d_UpdateTriggers, ());
RE_FUNC(0x0056A210, u32,  __cdecl,    hal_BeginFrame, ());
RE_FUNC(0x004644C2, void, __cdecl,    Camera_ResetDrawList, ());
RE_FUNC(0x0046F44C, void, __cdecl,    Frame_FromMatrix, (ObjFrame* out, void* m));
RE_FUNC(0x0056E960, u8,   __fastcall, hal_ClearObjectViewFlags, (void* obj));
RE_FUNC(0x0048BD5C, void, __cdecl,    Subtitles_Draw, (void* overlay));
RE_FUNC(0x0048C52A, void, __cdecl,    TexAnim_Tick, (f32 dt));
RE_FUNC(0x0048C9B0, void, __cdecl,    TexAnim_Update, (f32 dt));
RE_FUNC(0x004D9B71, void, __cdecl,    Water_Animate, (f32 dt));
RE_FUNC(0x0056EA70, u8,   __fastcall, hal_SetBorderColor, (u8 r, u8 g, u8 b));
RE_FUNC(0x0056DF70, u8,   __fastcall, hal_SetClearRectList, (void* list));
RE_FUNC(0x0056EA90, u8,   __fastcall, hal_SetBorderFlagA, (u8 on));
RE_FUNC(0x0056D110, u32,  __fastcall, hal_RenderView, (void* view));
RE_FUNC(0x00464604, void, __cdecl,    Camera_RenderViews, ());
RE_FUNC(0x0056E780, u32,  __cdecl,    hal_TerminateFrameDL, ());
RE_FUNC(0x0056E7E0, u8,   __cdecl,    hal_EndFrame, ());
RE_FUNC(0x00475082, void, __cdecl,    Debug_HandleKeys, ());
RE_FUNC(0x00474DED, s32,  __cdecl,    Particle_AdaptDetailLevel, (f32 dt));
RE_FUNC(0x004752AD, s32,  __cdecl,    Debug_SetDetail, (s32 level));
RE_FUNC(0x0056E7C0, void, __cdecl,    hal_BackendEndScene, ());

// Message 3 argument (update): the frame time.
struct UpdateMsg { f32 dt; u32 zero; };

// Message 4 argument (draw), built per viewport on the stack of GameLoop_Run.
struct DrawMsg {
    void*    list[6];     // +0x00 &vp->overlayHead, &vp->drawList[0..4]
    ObjFrame frame;       // +0x18 camera frame (Frame_FromMatrix of camera+0x28)
    u8       unused[12];  // +0x3c never written
    void*    node;        // +0x48 &vp->node2 (+0xe8 of the viewport)
    u32      zero;        // +0x4c
};
static_assert(offsetof(DrawMsg, node) == 0x48, "DrawMsg layout");

static inline void ViewportSet32(u8* vp, u32 off, u32 value) { *reinterpret_cast<u32*>(vp + off) = value; }

// Update-message targets in the original order (index into g_ObjLists).
static const u8 kUpdateLists[14] = {3, 4, 1, 0x0a, 5, 0, 6, 8, 7, 9, 0x1f, 0x1b, 0x1c, 0x1e};
// Draw-message targets.
static const u8 kDrawLists[12] = {3, 4, 1, 5, 0, 6, 8, 7, 9, 0x0a, 0x1a, 0x0b};

// 0046a3e4: mission frame loop, runs until LOOP_EXIT. One iteration is one frame:
// timing, input, loop events, mode handler, object update messages (3), camera,
// song/speech, then building the draw lists (message 4) and rendering.
void __cdecl GameLoop_Run()
{
    DrawMsg draw;
    UpdateMsg upd;
    struct { f32 f[10]; } timing;      // HalFrameTiming; sinceLastCall at +0x24

    draw.zero = 0;
    upd.zero = 0;
    g_BlankFrames = 3;
    if (g_GameInfoFlags & 0x20)
        Demo_Start(g_DemoIndex);

    while ((g_LoopFlags & LOOP_EXIT) == 0) {
        hal_GetFrameTiming(&timing);
        f32 since = timing.f[9];
        f32 dt = (since > g_MinFrameTime) ? since : 0.033333335f;   // at least 1/30 s
        if (dt > g_MaxFrameTime)
            dt = 0.1f;                                              // clamp long frames
        if (g_GameInfoFlags & 0x20)
            dt = Demo_GetFrameTime(dt);
        upd.dt = dt;

        gsys_PollInput();
        Ctrl_Update(dt);

        // Conditional loop events (pause, unpause, quit fade, ...).
        for (int i = 0; (u8)g_LoopEventTable[i].id != 0xff; i++) {
            u8 id = (u8)g_LoopEventTable[i].id;
            if ((g_LoopEvents & (1u << id)) != 0 && g_LoopEventTable[i].fn(id, dt) != 0)
                g_LoopEvents &= ~(1u << id);
        }

        switch (g_LoopMode) {
        case 0: GameLoop_ModePlay(dt); break;
        case 1: GameLoop_ModeDeath(dt); break;
        case 3: GameLoop_ModeEndingLose(); break;   // 0046af45
        case 4: GameLoop_ModeEndingWin(); break;    // 0046af8a
        case 5: GameLoop_ModeNop(); break;
        case 6: GameLoop_ModeQuitFade(dt); break;
        }

        if ((g_LoopFlags & LOOP_PAUSED) == 0) {
            g_MissionTime += dt;
            g_MissionTime2 += dt;
            for (int i = 0; i < 8; i++)
                g_LevelTimers[i] += dt;
            if (g_LoopMode == 0)
                Level_CallUpdate(dt);
            for (int i = 0; i < 14; i++)
                msg_SendToList(g_ObjLists[kUpdateLists[i]], 3, &upd);
            Water_Update(dt);
            GameEvents_Update(dt);
        } else {
            Water_Update(0.0f);
        }
        Speech_Update(dt);
        Subtitles_Update(dt);
        msg_SendToList(g_ObjLists[0x0b], 3, &upd);   // HUD list: updated while paused too
        Camera_Control();
        Camera_Frame(dt);
        Camera_UpdateListener(dt);
        SongMgr_Update(dt);
        L3d_UpdateTriggers();
        g_FrameCount++;

        hal_IsRenderReady();
        hal_BeginFrame();
        Camera_ResetDrawList();

        // Build the draw lists of every active viewport (one in this build).
        for (int v = 0; v < 1; v++) {
            u8* vp = g_Viewports + v * 300;
            if (vp[0] == 0)
                continue;
            draw.list[0] = vp + 0x08;
            draw.list[1] = vp + 0x64;
            draw.list[2] = vp + 0x68;
            draw.list[3] = vp + 0x6c;
            draw.list[4] = vp + 0x70;
            draw.list[5] = vp + 0x74;
            ViewportSet32(vp, 0x74, 0);                  // drawList[4]
            ViewportSet32(vp, 0x78, (u32)(vp + 0x7c));   // poolNext
            Frame_FromMatrix(&draw.frame, *reinterpret_cast<u8**>(vp + 4) + 0x28);
            // Overlay sentinel node (+0x9c): empty, chained to node2.
            ViewportSet32(vp, 0xa8, 0);
            ViewportSet32(vp, 0xa4, 0);
            ViewportSet32(vp, 0xa0, 0);
            ViewportSet32(vp, 0x9c, 0);
            ViewportSet32(vp, 0xb0, 0);
            ViewportSet32(vp, 0xac, (u32)(vp + 0xe8));
            // View matrix at +0xb8: identity rotation, translation = camera position
            // (inlined hal_MtxSetTranslation 005685b0).
            {
                f32* m = reinterpret_cast<f32*>(vp + 0xb8);
                m[0] = m[4] = m[8] = 1.0f;
                m[1] = m[2] = m[3] = m[5] = m[6] = m[7] = 0.0f;
                m[9] = draw.frame.pos.x;
                m[10] = draw.frame.pos.y;
                m[11] = draw.frame.pos.z;
            }
            // node2 (+0xe8): view node with a far distance of 524288.0 (0x49000000).
            ViewportSet32(vp, 0xf0, 0);
            ViewportSet32(vp, 0xec, 0);
            ViewportSet32(vp, 0xe8, 0);
            ViewportSet32(vp, 0xf4, 0x49000000);
            ViewportSet32(vp, 0xf8, 0);
            ViewportSet32(vp, 0x100, 0);
            ViewportSet32(vp, 0xfc, 0);
            ViewportSet32(vp, 0x108, 0);
            hal_ClearObjectViewFlags(vp + 0xe8);
            draw.node = vp + 0xe8;

            for (int i = 0; i < 12; i++)
                msg_SendToList(g_ObjLists[kDrawLists[i]], 4, &draw);
            if (g_DrawPlayerList == 1 && g_WorldNodeId != 0xffff)
                msg_SendToList(g_WorldNodeId, 4, &draw);

            // Subtitles draw into the overlay list; then chain the sentinel node at its head.
            Subtitles_Draw(vp + 0x08);
            u32 head = *reinterpret_cast<u32*>(vp + 0x08);
            ViewportSet32(vp, 0x9c, head);
            if (head != 0)
                *reinterpret_cast<u32*>(head + 4) = (u32)(vp + 0x9c);
            ViewportSet32(vp, 0xa0, 0);
            ViewportSet32(vp, 0x08, (u32)(vp + 0x9c));
        }

        if ((g_LoopFlags & LOOP_PAUSED) == 0) {
            TexAnim_Tick(dt);
            TexAnim_Update(dt);
        }
        Water_Animate(dt);

        if (g_BlankFrames > 0) {
            // First frames after a (re)start are rendered black.
            hal_SetBorderColor(0, 0, 0);
            for (int v = 0; v < 1; v++) {
                u8* vp = g_Viewports + v * 300;
                if (vp[0] == 0)
                    continue;
                ViewportSet32(vp, 0x64, 0);
                ViewportSet32(vp, 0x68, 0);
                ViewportSet32(vp, 0x6c, 0);
                ViewportSet32(vp, 0x70, 0);
                ViewportSet32(vp, 0x74, 0);
                ViewportSet32(vp, 0x78, (u32)(vp + 0x7c));
                hal_SetClearRectList(nullptr);
                hal_SetBorderFlagA(1);
                ViewportSet32(vp, 0x08, 0);
                ViewportSet32(vp, 0x14, 0);
                ViewportSet32(vp, 0x10, 0);
                hal_RenderView(vp + 0x08);
            }
            g_BlankFrames--;
        } else {
            hal_SetBorderColor(g_BorderRGB[0], g_BorderRGB[1], g_BorderRGB[2]);
            Camera_RenderViews();
        }

        g_RenderFrameCount++;
        hal_TerminateFrameDL();
        hal_EndFrame();
        Debug_HandleKeys();
        Particle_AdaptDetailLevel(dt);
        Debug_SetDetail(-1);
    }
    hal_BackendEndScene();
}
RE_HOOK(0x0046A3E4, GameLoop_Run);
