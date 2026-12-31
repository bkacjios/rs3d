// src/main/GameLoop.c and data.c: mode handlers and resource helpers
// of the game thread. Decompiled from ROGUE SQUADRON.EXE v1.0.
// GameLoop_Init / Run / Shutdown and main_GameStateLoop are still original.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/gsys.h"
#include "gsys/input.h"
#include "main/game.h"
#include "frontend/cheats.h"
#include "main/camera.h"
#include "main/object.h"
#include "dx_glue/windowed.h"
#include "main/actions.h"
#ifdef RE_ENHANCEMENTS
#include "craft/tie_variants.h"
#endif
#if defined(RE_ENHANCEMENTS) && defined(RE_MODERN_RENDERER)
void L3d_DrawFarScenery(void* draw);   // world/l3d.c
void L3d_FreeFarScenery(void);
#endif
#ifdef RE_EDITOR
#include "editor/editor.h"
#include "editor/hangar_gpu.h"
#endif
#ifdef __ANDROID__
#include "linux/touch.h"
#endif

#define g_LoopSubState   RE_GLOBAL(0x00704D20, u8)
#define g_LoopTimer      RE_GLOBAL(0x00704D30, f32)
#define g_HudVariant      RE_GLOBAL(0x00704FE0, u16)
#define g_OpkgType       RE_GLOBAL(0x00704FF4, u16)

u8 __fastcall gsys_SetInputBuffer(u8 kind, void* buffer);   // gsys/gsys_input.c

RE_FUNC(0x0048BA54, u8,   __cdecl,   Speech_IsIdle, ());
RE_FUNC(0x0047EF53, void, __cdecl,   Fade_Request, (u32* color, f32 rate));
RE_FUNC(0x0059DCA0, void, __cdecl,   crt_srand, (u32 seed));
RE_FUNC(0x00586E60, int,  __stdcall, gsys_LoadResource, (u32 thread, u16* asyncStatus, int group, char* name, u16 flags));
RE_FUNC(0x005872D0, u8,   __stdcall, gsys_UnloadResource, (u32 thread, int slot));
RE_FUNC(0x005873F0, u32,  __stdcall, gsys_GetResourceLength, (int group, char* name));
RE_FUNC(0x00587500, u8,   __stdcall, gsys_GetData, (u32 thread, u16* asyncStatus, int slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x00432D40, void, __cdecl,   Fonts_Init, ());          // 00432d40 (frontend)
RE_FUNC(0x0043AC40, void, __cdecl,   LoadSave_Init, ());       // 0043ac40
RE_FUNC(0x00475368, void, __cdecl,   Radar_Init, ());          // 00475368
RE_FUNC(0x004DBF00, void, __cdecl,   PC_StartShell, ());
RE_FUNC(0x0046C2C4, void, __cdecl,    App_SetDisplayMode, (s32 mode));          // body is a bare ret

RE_VAR(0x0064AF20, DeferredCall[48], g_DeferredCalls);

// 00469f15: stores a deferred call of kind 1 (a timer, `delay` in seconds) in the first free of 48 slots.
// False when the table is full.
u8 __cdecl GameLoop_AddDeferredCall(void* fn, f32 delay)
{
    int i = 0;
    while (i < 0x30 && g_DeferredCalls[i].active != 0)
        i++;
    if (i != 0x30) {
        DeferredCall* d = &g_DeferredCalls[i];
        d->active = 1;
        d->cancelled = 0;
        d->kind = 1;
        d->fn = fn;
        d->u.delay = delay;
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
        g_MissionResult = MISSION_RESULT_RESTART;
        g_LoopEvents |= LOOPEV_QUIT;
        g_LoopSubState++;
    }
}
RE_HOOK(0x0046AF45, GameLoop_ModeEndingLose);

// 0046af8a (mode 3, mission won): same with result 1.
void __cdecl GameLoop_ModeEndingWin()
{
    if (g_LoopSubState == 0 && Speech_IsIdle()) {
        g_MissionResult = MISSION_RESULT_SUCCESS;
        g_LoopEvents |= LOOPEV_QUIT;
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
        Fade_Request(&black, 2.0f);
    g_LoopTimer -= dt;
    if (g_LoopTimer < 0.0f)
        g_LoopFlags |= LOOP_EXIT;
}
RE_HOOK(0x0046AFCD, GameLoop_ModeQuitFade);

// 00469060: loads a resource of the data archive synchronously into a fresh
// gsys block of the file's size. memFlags are gsys_malloc flags.
void* __cdecl Data_LoadResourceEx(char* name, u16 memFlags)
{
    u32 size = gsys_GetResourceLength(g_LevelResGroup, name);
    void* resBuf = gsys_malloc(size, memFlags);
    if (resBuf == NULL)
        Assert_Fail("resBuf != NULL",
                    "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\data.c", 0x24);
    int slot = gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, name, 0);
    if (gsys_GetData(g_GameThreadId, NULL, slot, 0, size, resBuf) != 0)
        Assert_Fail("res == FALSE",
                    "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\data.c", 0x2d);
    gsys_UnloadResource(g_GameThreadId, slot);
    return resBuf;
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
    App_SetDisplayMode(1);
    LoadSave_Init();
    Radar_Init();
    g_HudVariant = 0;
    g_OpkgType = (u16)g_OptOpkgType;
    PC_StartShell();
}
RE_HOOK(0x0046CC00, App_GameThreadMain);

// ---- loop event handlers ------------------------------------
// The loop-event table (0x5f8620) maps event bits of g_LoopEvents to these handlers;
// a handler returns nonzero to clear its bit.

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
    for (int p = 0; p < MAX_PLAYERS; p++)
        Ctrl_UnlatchAction_(p, ACT_FIRE);
    if (g_LoopMode != LOOPMODE_QUIT_FADE) {
        g_LoopMode = LOOPMODE_QUIT_FADE;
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
    if (g_LoopMode == LOOPMODE_PLAY) {
        g_LoopMode = LOOPMODE_PAUSED;
        g_LoopFlags |= LOOP_PAUSED;
        g_PauseKeepMenu = (g_LoopFlags & LOOP_NO_HUD) == 0;   // evaluated after bit 0 was set
        g_LoopFlags |= LOOP_NO_HUD;
        g_PauseActive = 1;
        g_PauseRequested = 1;
        gsys_FFStopAll(g_PauseKeepMenu);
        sndVolume2(0x32, 500, 0xfd);
        sndVolume2(0, 500, 0xfe);
        Speech_BeginHold();
        g_MusicDucked = 0;
        for (int p = 0; p < MAX_PLAYERS; p++) {
            PlayerState* player = &g_Players[p];
            if (player->active != 0 && Ctrl_IsActionDown_(p, ACT_PAUSE) != 0 && g_PauseActive == 0 && g_PlayerDying == 0) {
                // (never true here: g_PauseActive was just set; kept as in the original)
                player->craftVars.timer = 0;
                player->craftVars.timer2 = 0x1e;
                Ctrl_LatchAction_(p, ACT_FIRE);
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
    if (g_LoopMode == LOOPMODE_PAUSED) {
        g_LoopMode = LOOPMODE_PLAY;
        u32 flags = g_LoopFlags & ~LOOP_PAUSED;
        if (g_PauseKeepMenu != 0)
            flags = g_LoopFlags & ~(LOOP_PAUSED | LOOP_NO_HUD);   // clears the menu bit as well
        g_LoopFlags = flags;
        g_PauseActive = 0;
        g_PauseRequested = 0;
        sndVolume2(0x7f, 500, 0xfd);
        sndVolume2(0x7f, 500, 0xfe);
        Speech_EndHold();
        for (int p = 0; p < MAX_PLAYERS; p++) {
            PlayerState* player = &g_Players[p];
            if (player->active != 0 && g_PauseActive == 0 && g_PlayerDying == 0)
                Ctrl_UnlatchAction_(p, ACT_FIRE);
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
    if (g_LoopMode == LOOPMODE_DEATH) {
        SongMgr_FadeOutAll(0.75f);
        g_LoopSubState++;
    }
    return 1;
}
RE_HOOK(0x0046B4E0, GameLoop_OnEvent8);

// ---- GameLoop_Run (0046a3e4) -------------------------------------------------
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "main/object.h"   // ObjFrame
#include "main/frame_step.h"
#include "world/world_map.h"
#include "vr/vr.h"
#ifdef RE_ENHANCEMENTS
#include "craft/mod_ships.h"
#endif

s32 g_FrameTicks = 1;

#define g_LoopFlagsRun    g_LoopFlags
#define g_BlankFrames     RE_GLOBAL(0x00704CE0, s32)
RE_VAR(0x005F8620, LoopEventEntry[10], g_LoopEventTable);
#define g_FrameCount      RE_GLOBAL(0x00705504, u32)
#define g_DrawPlayerList  RE_GLOBAL(0x007051F8, u32)
#define g_MinFrameTime    RE_GLOBAL(0x005C0380, f32)
#define g_MaxFrameTime    RE_GLOBAL(0x005C0384, f32)

RE_FUNC(0x0046625A, void, __cdecl,    Demo_Start, (s32 index));
RE_FUNC(0x00466549, f32,  __cdecl,    Demo_GetFrameTime, (f32 fallback));
RE_FUNC(0x0056A0F0, u32,  __fastcall, hal_GetFrameTiming, (void* out));
RE_FUNC(0x00586180, u8,   __cdecl,    gsys_PollInput, ());
RE_FUNC(0x00466AE7, void, __cdecl,    Ctrl_Update, (f32 dt));
RE_FUNC(0x00593DB0, u8,   __cdecl,    snd_GetBusyFlag, ());
RE_FUNC(0x004D9D7D, u16,  __cdecl,    Player_GetObjId, (u8 player));
RE_FUNC(0x0047EF36, void, __cdecl,    Hud_Reset, ());
RE_FUNC(0x0040AB33, void, __cdecl,    Level_CallStart, ());
RE_FUNC(0x00489141, void, __cdecl,    SongMgr_Restart, ());
RE_FUNC(0x004AAA7E, void, __cdecl,    Trooper_RespawnAll, ());
RE_FUNC(0x0048BA8D, void, __cdecl,    Speech_Disable, ());
RE_FUNC(0x0048BADB, void, __cdecl,    Speech_Enable, ());
RE_FUNC(0x0056F5C0, void, __fastcall, hal_DebugPrint, (char* text));
RE_FUNC(0x0059E470, int,  __cdecl,    CRT_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0040AB59, void, __cdecl,    Level_CallUpdate, (f32 dt));
RE_FUNC(0x0046D80A, s32,  __cdecl,    msg_SendToList, (u16 list, s16 msg, void* data));
RE_FUNC(0x004D92A3, void, __cdecl,    Water_Update, (f32 dt));
RE_FUNC(0x00469C51, s32,  __cdecl,    GameEvents_Update, (f32 dt));
RE_FUNC(0x0048B717, void, __cdecl,    Speech_Update, (f32 dt));
RE_FUNC(0x0048BE89, void, __cdecl,    Subtitles_Update, (f32 dt));
RE_FUNC(0x00489A15, void, __cdecl,    SongMgr_Update, (f32 dt));
RE_FUNC(0x004CBB8E, void, __cdecl,    L3d_UpdateTriggers, ());
RE_FUNC(0x0056A210, u32,  __cdecl,    hal_BeginFrame, ());
RE_FUNC(0x0046F44C, void, __cdecl,    Frame_FromMatrix, (ObjFrame* out, void* m));
RE_FUNC(0x0056E960, u8,   __fastcall, hal_ClearObjectViewFlags, (void* obj));
RE_FUNC(0x0048BD5C, void, __cdecl,    Subtitles_Draw, (void* overlay));
RE_FUNC(0x0048C52A, void, __cdecl,    TexAnim_Tick, (f32 dt));
RE_FUNC(0x0048C9B0, void, __cdecl,    TexAnim_Update, (f32 dt));
RE_FUNC(0x004D9B71, void, __cdecl,    Water_Animate, (f32 dt));
RE_FUNC(0x0056EA70, u8,   __fastcall, hal_SetBorderColor, (u8 r, u8 g, u8 b));
RE_FUNC(0x0056DF70, u8,   __fastcall, hal_SetClearRectList, (ClearRectList* list));
RE_FUNC(0x0056EA90, u8,   __fastcall, hal_SetBorderFlagA, (u8 on));
RE_FUNC(0x0056D110, u32,  __fastcall, hal_RenderView, (void* view));
RE_FUNC(0x0056E780, u32,  __cdecl,    hal_TerminateFrameDL, ());
RE_FUNC(0x0056E7E0, u8,   __cdecl,    hal_EndFrame, ());
RE_FUNC(0x00475082, void, __cdecl,    Debug_HandleKeys, ());
RE_FUNC(0x00474DED, s32,  __cdecl,    Particle_AdaptDetailLevel, (f32 dt));
RE_FUNC(0x004752AD, s32,  __cdecl,    Debug_SetDetail, (s32 level));
RE_FUNC(0x0056E7C0, void, __cdecl,    hal_BackendEndScene, ());


#define g_DebugPosText    RE_ARRAY(0x00705200, char)

// 0046ae36, loop mode 0 (play): a pressed pause action (action 0) requests the pause
// loop event and latches the button; optionally prints the player position.
void __cdecl GameLoop_ModePlay()
{
    for (int p = 0; p < MAX_PLAYERS; p++) {
        PlayerState* player = &g_Players[p];
        if (player->active != 0 && Ctrl_IsActionDown_(p, ACT_PAUSE) != 0 && g_PauseActive == 0 && g_PlayerDying == 0) {
            g_LoopEvents |= LOOPEV_PAUSE;
            g_PauseRequested = 1;
            player->craftVars.timer = 0;
            player->craftVars.timer2 = 0x1e;
            Ctrl_LatchAction_(p, ACT_FIRE);
        }
    }
    if (g_GameInfo.cheatFlags & CTRLF_SHOW_POSITION) {
        const HalVec3* pos = &g_Players[0].craftVars.orient.t;
        CRT_sprintf(g_DebugPosText, ((const char*)(RE_ADDR(0x005F87BC))), (double)pos->x, (double)pos->y, (double)pos->z);
        hal_DebugPrint(g_DebugPosText);
    }
}
RE_HOOK(0x0046AE36, GameLoop_ModePlay);

// 0046b04a, loop mode 1 (player died). g_LoopSubState: 0 waiting (1 s once the sound is
// idle, else 7 s), 1 send message 12 to the player object, 2 wait 1 s then restart the
// mission state (HUD, level, songs, troopers, speech) and go back to play mode.
void __cdecl GameLoop_ModeDeath(f32 dt)
{
    g_LoopTimer += dt;
    if (snd_GetBusyFlag() == 0 && g_LoopSubState == 0 && g_LoopTimer > 1.0f)
        g_LoopSubState = 1;
    if (g_LoopSubState == 0) {
        if (g_LoopTimer > 7.0f)
            g_LoopSubState = 1;
        return;
    }
    if (g_LoopSubState == 1) {
        msg_SendToList(Player_GetObjId(g_CurPlayer), MSG_RESET, NULL);
        g_LoopTimer = 0.0f;
        g_LoopSubState = 2;
    } else if (g_LoopSubState == 2) {
        if (!(g_LoopTimer < 1.0f)) {
            Hud_Reset();
            Level_CallStart();
            SongMgr_Restart();
            Trooper_RespawnAll();
            Speech_Disable();
            Speech_Enable();
            g_LoopMode = LOOPMODE_PLAY;
        }
    }
}
RE_HOOK(0x0046B04A, GameLoop_ModeDeath);

// Message 3 argument (update): the frame time.
typedef struct UpdateMsg { f32 dt; u32 zero; } UpdateMsg;

// Update-message targets in the original order (OBJLIST_*, indexes of g_ObjListIds).
static const u8 kUpdateLists[14] = {
    OBJLIST_SHOTS_A, OBJLIST_SHOTS_B, OBJLIST_PLAYER, OBJLIST_MISC,
    OBJLIST_ENEMY_AIR, OBJLIST_FRIEND_AIR, OBJLIST_ENEMY_BUILDING, OBJLIST_FRIEND_BUILDING,
    OBJLIST_ENEMY_GROUND, OBJLIST_FRIEND_GROUND, OBJLIST_ATTACHED, OBJLIST_LIGHTS, OBJLIST_ENGINE_SOUNDS,
    OBJLIST_SOUND_BOXES,
};
// Draw-message targets.
static const u8 kDrawLists[12] = {
    OBJLIST_SHOTS_A, OBJLIST_SHOTS_B, OBJLIST_PLAYER, OBJLIST_ENEMY_AIR,
    OBJLIST_FRIEND_AIR, OBJLIST_ENEMY_BUILDING, OBJLIST_FRIEND_BUILDING, OBJLIST_ENEMY_GROUND,
    OBJLIST_FRIEND_GROUND, OBJLIST_MISC, OBJLIST_DRAW_ONLY, OBJLIST_HUD,
};

// 0046a3e4: mission frame loop, runs until LOOP_EXIT. One iteration is one frame:
// timing, input, loop events, mode handler, object update messages (3), camera,
// song/speech, then building the draw lists (message 4) and rendering.
void __cdecl GameLoop_Run()
{
    DrawMsgArgs draw;
    UpdateMsg upd;
    struct { f32 f[10]; } timing;      // HalFrameTiming; sinceLastCall at +0x24

    draw.zero = 0;
    upd.zero = 0;
    g_BlankFrames = 3;
    if (g_GameInfo.flags & GAMEF_DEMO)
        Demo_Start(g_GameInfo.demoIndex);

#ifdef __ANDROID__
    touch_inMission = 1;
#endif
    while ((g_LoopFlags & LOOP_EXIT) == 0) {
        hal_GetFrameTiming(&timing);
        f32 since = timing.f[9];
        f32 dt = (since > g_MinFrameTime) ? since : 0.033333335f;   // at least 1/30 s
#ifdef RE_VR
        vr_FrameTime(&dt);
#endif
        if (dt > g_MaxFrameTime)
            dt = 0.1f;                                              // clamp long frames
        if (g_GameInfo.flags & GAMEF_DEMO)
            dt = Demo_GetFrameTime(dt);
        upd.dt = dt;

#ifdef RE_ENHANCEMENTS
        if (g_GameInfo.flags & GAMEF_DEMO)
            windowed_WaitFrame(dt);                  // the original plays a record per frame, however fast they come
        windowed_CaptureMouse(g_LoopMode != LOOPMODE_PAUSED && (g_GameInfo.flags & GAMEF_DEMO) == 0   // not while paused, nor in a demo
#ifdef RE_EDITOR
                              && !editor_Editing()
#endif
        );
        static f32 ticks;                            // the part of a whole step left over
        ticks += Frame_Steps(dt);
        g_FrameTicks = (s32)ticks;
        ticks -= (f32)g_FrameTicks;
        static f32 shadowFade;                       // the part of a whole alpha step left over
        shadowFade += 32.0f * Frame_Steps(dt);
        g_ShadowFadeStep = (s32)shadowFade;
        shadowFade -= (f32)g_ShadowFadeStep;
#endif
        gsys_PollInput();
        Ctrl_Update(dt);

        // Conditional loop events (pause, unpause, quit fade, ...).
        for (int i = 0; (u8)g_LoopEventTable[i].id != 0xff; i++) {
            u8 id = (u8)g_LoopEventTable[i].id;
            if ((g_LoopEvents & (1u << id)) != 0 && g_LoopEventTable[i].fn(id, dt) != 0)
                g_LoopEvents &= ~(1u << id);
        }

#ifdef RE_EDITOR
        if (!editor_Editing())              // the editor: the level stands still
#endif
        switch (g_LoopMode) {
        case LOOPMODE_PLAY: GameLoop_ModePlay(); break;
        case LOOPMODE_DEATH: GameLoop_ModeDeath(dt); break;
        case LOOPMODE_ENDING_WIN: GameLoop_ModeEndingWin(); break;    // 0046af8a
        case LOOPMODE_ENDING_LOSE: GameLoop_ModeEndingLose(); break;   // 0046af45
        case LOOPMODE_PAUSED: GameLoop_ModeNop(); break;
        case LOOPMODE_QUIT_FADE: GameLoop_ModeQuitFade(dt); break;
        }

        if ((g_LoopFlags & LOOP_PAUSED) == 0) {
            g_MissionTime += dt;
            g_MissionTime2 += dt;
            for (int i = 0; i < 8; i++)
                g_LevelTimers[i] += dt;
            if (g_LoopMode == LOOPMODE_PLAY)
                Level_CallUpdate(dt);
            for (int i = 0; i < 14; i++)
                msg_SendToList(g_ObjListIds[kUpdateLists[i]], MSG_UPDATE, &upd);
            Water_Update(dt);
            GameEvents_Update(dt);
        } else {
            Water_Update(0.0f);
        }
#ifdef RE_EDITOR
        if (!editor_Editing())              // no mission talk while the level is edited
#endif
        {
        Speech_Update(dt);
        Subtitles_Update(dt);
        }
        msg_SendToList(g_ObjListIds[OBJLIST_HUD], MSG_UPDATE, &upd);   // HUD list: updated while paused too
#ifdef RE_EDITOR
        if (editor_Editing()) {
            editor_AfterCamera();           // the editor's free camera; nothing spawns
        } else
#endif
        {
        Camera_Control();
        Camera_Frame(dt);
        }
        Camera_UpdateListener(dt);
        SongMgr_Update(dt);
#ifdef RE_EDITOR
        if (!editor_Editing())
#endif
        L3d_UpdateTriggers();
        g_FrameCount++;

        hal_IsRenderReady();
        hal_BeginFrame();
        Camera_ResetDrawList();

        // Build the draw lists of every active viewport (one in this build).
        for (int v = 0; v < MAX_VIEWPORTS; v++) {
            Viewport* vp = &g_Viewports[v];
            if (vp->active == 0)
                continue;
#ifdef RE_EDITOR
            if (edgpu_Shown())              // the hangar instead of the level
                continue;
#endif
            vr_ApplyHead(1);                // VR: the camera with the head's movement, until the views are drawn
            draw.view = &vp->view.hal;
            draw.drawList[0] = &vp->drawList[0];
            draw.drawList[1] = &vp->drawList[1];
            draw.drawList[2] = &vp->drawList[2];
            draw.drawList[3] = &vp->drawList[3];
            draw.clear = &vp->clear;
            vp->clear.count = 0;
            vp->clear.rects = vp->clearRects;
            Frame_FromMatrix(&draw.camera, &vp->camera->view);
            // The overlay node: empty, with the overlay object.
            HalNode* node = &vp->overlayNode;
            node->children = NULL;
            node->parent = NULL;
            node->prev = NULL;
            node->next = NULL;
            node->unk_14 = 0;
            node->objects = &vp->overlayObj;
            // No rotation, translation = camera position (inlined hal_MtxSetTranslation 005685b0).
            {
                HalMatrix* m = &node->local;
                m->m[0] = m->m[4] = m->m[8] = 1.0f;
                m->m[1] = m->m[2] = m->m[3] = m->m[5] = m->m[6] = m->m[7] = 0.0f;
                m->t.x = draw.camera.pos.x;
                m->t.y = draw.camera.pos.y;
                m->t.z = draw.camera.pos.z;
            }
            HalObject* obj = &vp->overlayObj;
            obj->source = NULL;
            obj->prev = NULL;
            obj->next = NULL;
            obj->flags = HALOBJ_SPRITES | HALOBJ_QUALITY_BOTH(4);
            obj->lights = NULL;
            obj->numNormals = 0;
            obj->numVerts = 0;
            obj->prims = NULL;
            hal_ClearObjectViewFlags(obj);
            draw.overlay = obj;

            for (int i = 0; i < 12; i++) {
#ifdef RE_EDITOR
                if (kDrawLists[i] == OBJLIST_HUD && editor_Editing())
                    continue;               // no HUD
#endif
                const int hud = kDrawLists[i] == OBJLIST_HUD;
                if (hud)
                    vr_ShipCamera(1);
                msg_SendToList(g_ObjListIds[kDrawLists[i]], MSG_DRAW, &draw);
                if (hud)
                    vr_ShipCamera(0);
            }
#ifdef RE_EDITOR
            editor_Draw(&draw);             // every actor's model where the editor has it
#endif
#if defined(RE_ENHANCEMENTS) && defined(RE_MODERN_RENDERER)
#ifdef RE_EDITOR
            if (!editor_Editing())          // it draws them all itself
#endif
            L3d_DrawFarScenery(&draw);      // Far view: the buildings beyond the spawn range (world/l3d.c)
#endif
            if (g_DrawPlayerList == 1 && world_node_id != NODE_NIL)
                msg_SendToList(world_node_id, MSG_DRAW, &draw);

            // Subtitles draw into the overlay list; then chain the sentinel node at its head.
#ifdef RE_EDITOR
            if (!editor_Editing())
#endif
            Subtitles_Draw(&vp->view.hal);
            HalNode* head = vp->view.hal.root;
            vp->overlayNode.next = head;
            if (head != NULL)
                head->prev = &vp->overlayNode;
            vp->overlayNode.prev = NULL;
            vp->view.hal.root = &vp->overlayNode;
        }

        if ((g_LoopFlags & LOOP_PAUSED) == 0) {
            TexAnim_Tick(dt);
            TexAnim_Update(dt);
        }
        Water_Animate(dt);

        if (g_BlankFrames > 0) {
            // First frames after a (re)start are rendered black.
            hal_SetBorderColor(0, 0, 0);
            for (int v = 0; v < MAX_VIEWPORTS; v++) {
                Viewport* vp = &g_Viewports[v];
                if (vp->active == 0)
                    continue;
                vp->drawList[0] = NULL;
                vp->drawList[1] = NULL;
                vp->drawList[2] = NULL;
                vp->drawList[3] = NULL;
                vp->clear.count = 0;
                vp->clear.rects = vp->clearRects;
                hal_SetClearRectList(NULL);
                hal_SetBorderFlagA(1);
                vp->view.hal.root = NULL;
                vp->view.hal.backBitmaps = NULL;
                vp->view.hal.bitmaps = NULL;
                hal_RenderView(&vp->view.hal);
            }
            g_BlankFrames--;
        } else {
            hal_SetBorderColor(g_WorldFogColor[0], g_WorldFogColor[1], g_WorldFogColor[2]);
#ifdef RE_EDITOR
            if (edgpu_Shown())
                edgpu_Render();
            else
#endif
            Camera_RenderViews();
        }

        vr_ApplyHead(0);
        g_RenderFrameCount++;
        hal_TerminateFrameDL();
        hal_EndFrame();
#ifdef RE_EDITOR
        if (editor_Enabled())
            editor_Frame(dt);
#endif
        Debug_HandleKeys();
        Particle_AdaptDetailLevel(dt);
        Debug_SetDetail(-1);
    }
#ifdef __ANDROID__
    touch_inMission = 0;
#endif
    hal_BackendEndScene();
}
RE_HOOK(0x0046A3E4, GameLoop_Run);

// ---- GameLoop_Init / GameLoop_Shutdown ------------------------------------------
RE_FUNC(0x0046D250, void, __cdecl,    Node_InitPool, ());
RE_FUNC(0x0046D9C8, void, __cdecl,    Obj_InitPool, ());
RE_FUNC(0x00466160, void, __cdecl,    ObjLists_Create_, ());
RE_FUNC(0x0046F820, void, __cdecl,    Model_InitSystem, ());
RE_FUNC(0x0056EA60, u8,   __fastcall, hal_EnableFog, (u8 on));
RE_FUNC(0x0048C380, void, __cdecl,    TexAnim_Init, (s32 count));
RE_FUNC(0x0048C8AA, void, __cdecl,    TextResource_ResetSlots, ());
RE_FUNC(0x0045D2B0, void, __cdecl,    Audio_LoadSoundBanks, ());
RE_FUNC(0x0045D0F0, s32,  __cdecl,    AnimSystem_Init, ());
RE_FUNC(0x0040AB80, void, __cdecl,    AiSys_Init, ());
RE_FUNC(0x00469C20, void, __cdecl,    GameEvents_Reset, ());
RE_FUNC(0x004731E0, void, __cdecl,    Particle_Init, ());
RE_FUNC(0x0048882E, void, __cdecl,    SongMgr_ClearBoxStates, ());
RE_FUNC(0x0056E9C0, u32,  __fastcall, hal_SetDefaultRenderMode, (u32 mode));
RE_FUNC(0x0048CCF2, void, __cdecl,    TextRes_LoadGame, (const char* name));
RE_FUNC(0x0048BB70, void, __cdecl,    Subtitles_Init, ());
RE_FUNC(0x0048BC6E, void, __cdecl,    Subtitles_SetPosition, (s32 x, s32 y));
RE_FUNC(0x0043AFED, void, __cdecl,    Save_ResetMission, ());
RE_FUNC(0x0043BF08, void, __cdecl,    Cheat_SaveSessionFlags, ());
RE_FUNC(0x00469B70, void, __cdecl,    GameLoop_ResetPlayerState, ());
RE_FUNC(0x00466A73, void, __cdecl,    Ctrl_ResetPlayerTimers_, ());
RE_FUNC(0x004C632F, void, __cdecl,    Weapons_Init, ());
RE_FUNC(0x0046CAF9, u32,  __cdecl,    Level_GetConst800, ());
RE_FUNC(0x004D7BE6, void, __cdecl,    World_Init, (u32 arg));
RE_FUNC(0x0046DB96, u16,  __cdecl,    Obj_Create, (void* handler, void* data, s32 type, s32 priority));
RE_FUNC(0x004D4FC6, void, __cdecl,    World_Handler, ());
void __cdecl GameLoop_CreatePlayerCraft(u32* crafts);
RE_FUNC(0x0047EECC, void, __cdecl,    Hud_Create, ());
RE_FUNC(0x0048AF00, void, __cdecl,    Speech_Init, (u32 arg, u32 volume));
RE_FUNC(0x0045D380, void, __cdecl,    Audio_UpdateListener, ());
RE_FUNC(0x00488870, void, __cdecl,    SongMgr_LoadJingles, ());
RE_FUNC(0x00488CD7, void, __cdecl,    SongMgr_LoadLevel, ());
RE_FUNC(0x004CBA48, void*, __cdecl,   Actor_Find, (const char* name));
RE_FUNC(0x0040AB20, void, __cdecl,    Level_CallInit, ());
RE_FUNC(0x004876F2, void, __cdecl,    SfxObj_InitEffects, ());
RE_FUNC(0x004CF997, void, __cdecl,    TileCache_Nop1, (u32 arg));
RE_FUNC(0x0048B0D8, void, __cdecl,    Speech_Shutdown, ());
RE_FUNC(0x0048BCEC, void, __cdecl,    Subtitles_Shutdown, ());
RE_FUNC(0x004C64C8, void, __cdecl,    Weapons_Shutdown, ());
RE_FUNC(0x004C0CAF, void, __cdecl,    Actor_ReturnTrue, ());
RE_FUNC(0x0048CE2C, void, __cdecl,    TextRes_Free, ());
RE_FUNC(0x0046DA88, void, __cdecl,    Obj_ShutdownPool, ());
RE_FUNC(0x0047331C, void, __cdecl,    Particle_Shutdown, ());
RE_FUNC(0x0045D431, void, __cdecl,    Audio_RemoveListener, ());
RE_FUNC(0x0045D440, void, __cdecl,    Audio_Shutdown, ());
RE_FUNC(0x0048C3EE, void, __cdecl,    TexAnim_Shutdown, ());
RE_FUNC(0x0046F942, void, __cdecl,    Model_FreeAll, ());
RE_FUNC(0x0046D342, void, __cdecl,    Node_ShutdownPool, ());
RE_FUNC(0x004CBA16, void, __cdecl,    L3d_Free, ());
RE_FUNC(0x004D8A11, void, __cdecl,    World_Shutdown, ());
RE_FUNC(0x00488C9B, void, __cdecl,    SongMgr_Shutdown, ());
RE_FUNC(0x0045D129, s32,  __cdecl,    AnimSystem_Shutdown, ());
RE_FUNC(0x0040AB46, void, __cdecl,    Level_CallEnd, ());
RE_FUNC(0x0040ABB2, void, __cdecl,    AiSys_Free, ());


// 0046b8ee: creates each active player's craft object and its cockpit object, loading the
// model packages first when the craft's model is not resident yet.
#ifdef RE_ENHANCEMENTS
s32 __cdecl ModNaboo_Handler(GameObj* obj, s16 msg, f32* data);     // naboo.c
#endif
RE_FUNC(0x004705EB, u8,   __cdecl, Model_Exists, (const char* name));
RE_FUNC(0x0046FA6C, void*, __cdecl, Model_LoadPackage, (const char* path, void* mask, u32 flags, u32 size));
RE_FUNC(0x0059EC10, char*, __cdecl, CRT_strcpy, (char* dst, const char* src));
RE_FUNC(0x0040D762, void, __cdecl, Cockpit_Handler, ());
RE_VAR(0x005F8670, const char*[10], g_CraftNames);
RE_VAR(0x005F8698, void*[9], g_CraftCreateFns);
RE_VAR(0x005E8D48, const char*[10], g_CockpitModels);
#define g_LevelBoxMinX     world_hmap.boxMinX
#define g_LevelBoxMaxX     world_hmap.boxMaxX
#define g_LevelBoxMinZ     world_hmap.boxMinZ
#define g_LevelBoxMaxZ     world_hmap.boxMaxZ
#define g_LevelCentre      RE_ARRAY(0x00705460, f32)

void __cdecl GameLoop_CreatePlayerCraft(u32* crafts)
{
    // Level centre, used by the world/camera code.
    g_LevelCentre[0] = (g_LevelBoxMaxX - g_LevelBoxMinX) / 2.0f + g_LevelBoxMinX;
    g_LevelCentre[1] = 0.0f;
    g_LevelCentre[2] = (g_LevelBoxMaxZ - g_LevelBoxMinZ) / 2.0f + g_LevelBoxMinZ;

    for (int p = 0; p < MAX_PLAYERS; p++) {
        PlayerState* player = &g_Players[p];
        if (player->active == 0)
            continue;
        u32 craftType = crafts[p];
        player->craftVars.craftSel = craftType;
        if (Camera_SetupAtstPlayer(p) != 0)
            return;

        char path[80];
#ifdef RE_ENHANCEMENTS
        const ModShip* mod = modship_Flown(craftType);
        if (mod != NULL) {
            if (!Model_Exists(mod->model))
                Model_LoadPackage(mod->package, NULL, 1, 0x10000);
        } else
#endif
        if (!Model_Exists(g_CraftNames[craftType])) {
            const char* dir = (craftType == CRAFT_TIE) ? "imp_stuff" : "pl_crafts";
            CRT_sprintf(path, "%s/%s", dir, g_CraftNames[craftType]);
            if (craftType == CRAFT_VWING && (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_CAR)))
                CRT_strcpy(path, "pl_crafts/rmobil");   // replaces the path (the car that stands in for the V-wing)
#ifndef RE_V10
            if (craftType == CRAFT_NABOO)
                CRT_sprintf(path, "%s", g_CraftNames[craftType]);
#endif
            Model_LoadPackage(path, craftType == CRAFT_NABOO ? ((void*)(uintptr_t)(g_NabooKey)) : NULL,
                              craftType != CRAFT_NABOO ? 1 : 0x8001, 0x10000);
        }

        f32 arg[8];
        arg[0] = (f32)p;
#ifdef RE_ENHANCEMENTS
        Obj_Create(mod != NULL && craftType == CRAFT_NABOO ? (void*)ModNaboo_Handler : g_CraftCreateFns[craftType], arg, OBJF_NO_MEM, 100);
#else
        Obj_Create(g_CraftCreateFns[craftType], arg, OBJF_NO_MEM, 100);
#endif

        if (!Model_Exists(g_CockpitModels[craftType])) {
            CRT_sprintf(path, "pl_crafts/%s", g_CockpitModels[craftType]);
#ifndef RE_V10
            if (craftType == CRAFT_NABOO)
                CRT_sprintf(path, "%s", g_CockpitModels[craftType]);
#endif
            Model_LoadPackage(path, NULL, 1, HALOBJ_NOFOG);
        }
        player->craftVars.cockpitId = Obj_Create(((void*)(Cockpit_Handler)), arg, OBJF_NO_MEM, 100);
    }
}
RE_HOOK(0x0046B8EE, GameLoop_CreatePlayerCraft);

#define g_Unk7051f4      RE_GLOBAL(0x007051F4, u8)     // only ever set to 0
#define g_OpkgFlag704ff6 RE_GLOBAL(0x00704FF6, u8)
#define g_Byte705500     RE_GLOBAL(0x00705500, u8)
#define g_Byte705130     RE_GLOBAL(0x00705130, u8)

// 00469fa0: start of a mission: subsystems, object lists, controls, camera, world,
// player craft, HUD, speech and music, then the level's own init.
void __cdecl GameLoop_Init()
{
    const u8 level = g_GameInfo.level;
    const u8 craft = g_GameInfo.craft;

    if ((g_GameInfo.flags & GAMEF_DEMO) || (g_GameInfo.flags & GAMEF_UNK_40))
        crt_srand(1);                               // deterministic RNG for demos / replays
    Node_InitPool();
    Obj_InitPool();
    ObjLists_Create_();
    Model_InitSystem();
    hal_EnableFog(1);
    TexAnim_Init(0x10);
    TextResource_ResetSlots();
    Audio_LoadSoundBanks();
    AnimSystem_Init();
    AiSys_Init();
    GameEvents_Reset();
    Particle_Init();
    SongMgr_ClearBoxStates();
    hal_SetDefaultRenderMode(1);
    TextRes_LoadGame(((const char*)(RE_ADDR(0x005F8708))));   // "game.TXT"
    Subtitles_Init();
    Subtitles_SetPosition(craft != CRAFT_SPEEDER ? 0x24 : 0, -10);
    g_Difficulty = g_GameInfo.difficulty;
    g_CurrentLevelId = level;
    g_LoopMode = LOOPMODE_PLAY;
    g_LoopFlags = 0;
    g_LoopEvents = 0;
    g_BlankFrames = 0;
    Save_ResetMission();
    Cheat_SaveSessionFlags();
    if (g_CurrentLevelId == LEVEL_TALORAAN)
        g_LoopFlags |= LOOP_LEVEL10;
    if (g_GameInfo.cheatFlags & CTRLF_DISPLAYS)
        g_LoopFlags &= ~LOOP_DISPLAYS_OFF;
    else
        g_LoopFlags |= LOOP_DISPLAYS_OFF;
    g_PauseActive = 0;
    g_Unk7051f4 = 0;
    g_PauseRequested = 0;
    g_PlayerDying = 0;
    g_OpkgFlag704ff6 = 0;
    g_Byte705500 = 0;
    g_Byte705130 = 0;
    g_FrameCount = 0;
    g_RenderFrameCount = g_FrameCount;
    memset(((void*)(RE_ADDR(0x00705260))), 0, 0x200);   // mission script counters
    memset(((void*)(RE_ADDR(0x00705480))), 0, 0x80);
    GameLoop_ResetPlayerState();
    Ctrl_ResetPlayerTimers_();

    int p;
    for (p = 0; p < MAX_PLAYERS; p++) {
        Ctrl_LatchAction_(p, ACT_PAUSE);
        Ctrl_LatchAction_(p, ACT_REAR_VIEW);
        Ctrl_LatchAction_(p, ACT_NEXT_VIEW);
        Ctrl_LatchAction_(p, ACT_FIRE_MODE);
#ifdef RE_ENHANCEMENTS
        if (!tie_HasBombs(craft))               // also the bomb button
#endif
        if (craft != CRAFT_YWING)
            Ctrl_LatchAction_(p, ACT_SPECIAL);
    }
    Ctrl_LatchAction_(p, ACT_VIEW_TOGGLE);                       // p == 1 here (as in the original)
    Camera_InitSlots();
    Camera_Init();

    for (int i = 0; i < MAX_VIEWPORTS; i++) {
        Viewport* vp = &g_Viewports[i];
        Camera* cam = &g_Cameras[i][0];
        if (vp->active != 0) {
            cam->flags &= (u16)~CAMF_ENABLED;
            cam->target_matrix = &g_Players[i].craftVars.orient;
            Camera_SetPosEuler(cam, (HalVec3*)RE_ADDR(0x0064AF10), (f32*)RE_ADDR(0x0064AF10));   // zeroes
            cam->type = CAMTYPE_EULER;
        }
    }
    Weapons_Init();
    World_Init(Level_GetConst800());
    world_node_id = Obj_Create(((void*)(World_Handler)), NULL, OBJF_NO_MEM, 100);
    if (world_node_id == NODE_NIL)
        Assert_Fail("world_node_id != NODE_NIL",
                    "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameLoop.c", 0x11e);

    u32 playerCrafts[1];
    for (int i = 0; i < MAX_PLAYERS; i++)
        playerCrafts[i] = craft;
    GameLoop_CreatePlayerCraft(playerCrafts);
    Hud_Create();
    Speech_Init(0, g_GameInfo.volume[2]);
    Audio_UpdateListener();
    SongMgr_LoadJingles();
    SongMgr_LoadLevel();
    sndVolume(0x7a, 1000, 0xfe);
    g_MissionTime = 0.0f;
    g_MissionTime2 = 0.0f;
    for (int i = 0; i < 8; i++)
        g_LevelTimers[i] = 0.0f;
    g_MissionSeconds = 0;
    g_PlayerShotCount = 0;
    g_PlayerHitCount = 0;
    g_AiMode1Count = 0;
    g_ScriptByte7041de = 0;
    g_TechPickups = 0;
    Hud_Reset();
    void* pl_param = Actor_Find(((const char*)(RE_ADDR(0x005F8760)))); // "player StartPosition"
    if (pl_param == NULL)
        Assert_Fail("pl_param != NULL",
                    "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameLoop.c", 0x150);
    Level_CallInit();
    SfxObj_InitEffects();
    if (g_CurrentLevelId != LEVEL_TALORAAN)
        TileCache_Nop1(0x1000);
}
RE_HOOK(0x00469FA0, GameLoop_Init);

// 0046adb5: end of a mission: store the mission time (seconds, truncated), fade the
// music and tear the subsystems down in roughly reverse order.
void __cdecl GameLoop_Shutdown()
{
    g_MissionSeconds = (u32)(s32)g_MissionTime;
    SongMgr_FadeOutAll(0.8f);
    Speech_Disable();
    Speech_Shutdown();
    Subtitles_Shutdown();
    Weapons_Shutdown();
    Actor_ReturnTrue();
    TextRes_Free();
    Obj_ShutdownPool();
    Particle_Shutdown();
    Audio_RemoveListener();
    Audio_Shutdown();
    TexAnim_Shutdown();
#if defined(RE_ENHANCEMENTS) && defined(RE_MODERN_RENDERER)
    L3d_FreeFarScenery();
#endif
    Model_FreeAll();
    Node_ShutdownPool();
    L3d_Free();
    World_Shutdown();
    SongMgr_Shutdown();
    AnimSystem_Shutdown();
    Level_CallEnd();
    AiSys_Free();
}
RE_HOOK(0x0046ADB5, GameLoop_Shutdown);

// ---- loop events 1-3, 6, 7 -----------------------------------------------------------
RE_FUNC(0x00421865, void, __cdecl,    Secondary_RestoreAmmo, ());
RE_FUNC(0x0048A6D1, void, __cdecl,    SongMgr_PlayJingleSong, (s32 song, s32 volume, s32 a, s32 b));
RE_FUNC(0x004D8A7F, void, __cdecl,    World_SetVar6507f4, (u32 floatBits));
RE_FUNC(0x0046CA85, s16,  __cdecl,    App_GetScreenHeight_, ());
RE_FUNC(0x0046CA7A, s16,  __cdecl,    App_GetScreenWidth_, ());
RE_FUNC(0x0056E2C0, u8,   __fastcall, hal_SetClearRect, (u32 unused, u16 x0, u16 y0, u16 x1, u16 y1, u8 r, u8 g, u8 b));
RE_FUNC(0x0056E320, u8,   __cdecl,    hal_ClearRectOff, ());
RE_FUNC(0x004CF99C, void, __cdecl,    TileCache_Nop2, ());
RE_FUNC(0x004712D5, void, __cdecl,    Model_Uncache, (void* inst));
RE_FUNC(0x0041E640, void, __cdecl,    Trails_KillAll, (s32 arg));
RE_FUNC(0x00421821, void, __cdecl,    Secondary_ResetAll, ());
RE_FUNC(0x0040E765, void, __cdecl,    Craft_PlaceAtStart, (void* craftVars, void* pos));
#define g_Player0Status     (g_Players[0].craftVars.statusFlags)   // CraftVars statusFlags: 8/0x10/0x20/0x40 = dying states
RE_VAR(0x0064AF08, const char *, cut_scene_camera_name);
RE_VAR_DEF(0x0064AF08, 0x4, const char *, cut_scene_camera_name);
RE_VAR(0x005F7834, const char*, g_CableCamName);
#define g_HudAlpha         RE_GLOBAL(0x00704CC0, u32)

// 0046b3ac, loop events 1-3 (1 player died, 2 mission lost, 3 mission won): pick the next
// loop mode. Only acts in play mode (0). Returns 1 when the event is consumed.
s32 __cdecl GameLoop_OnMissionEnd(s32 id, f32 dt)
{
    (void)dt;
    if (g_LoopMode != LOOPMODE_PLAY)
        return 0;
    if (id == 3) {
        g_LoopMode = LOOPMODE_ENDING_WIN;
    } else if (id == 2) {
        g_LoopMode = LOOPMODE_ENDING_LOSE;
    } else {
        if (g_GameInfo.flags & GAMEF_DEMO) {      // demo playback: leave the mission
            g_LoopEvents |= LOOPEV_QUIT;
            g_MissionResult = MISSION_RESULT_QUIT;
            return 1;
        }
        Secondary_RestoreAmmo();
        if (g_CurrentLevelId == LEVEL_BONUS_1) {
            g_LoopEvents |= LOOPEV_LOST;
            return 1;
        }
        if (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_INFINITE_LIVES))   // extra life cheat/bonus
            g_Lives[g_CurPlayer]++;
        g_Lives[g_CurPlayer]--;
        if (g_Lives[g_CurPlayer] == 0) {
            g_MissionResult = MISSION_RESULT_GAME_OVER;                  // game over
            g_LoopEvents |= LOOPEV_QUIT;
        } else {
            SongMgr_PlayJingleSong(0x1d, 0x37, 0, 1);
            g_LoopMode = LOOPMODE_DEATH;
        }
    }
    g_LoopSubState = 0;
    g_LoopTimer = 0.0f;
    return 1;
}
RE_HOOK(0x0046B3AC, GameLoop_OnMissionEnd);

// 0046b519, loop event 6: start the scripted cutscene camera (letterboxed view).
s32 __cdecl GameLoop_OnCutscene(s32 id, f32 dt)
{
    (void)id; (void)dt;
    if (g_LoopMode != LOOPMODE_CUTSCENE && g_LoopMode != LOOPMODE_PLAY)
        return 0;
    if (cut_scene_camera_name == NULL)
        Assert_Fail("cut_scene_camera_name != NULL",
                    "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameLoop.c", 0x553);
    if (cut_scene_camera_name != g_CableCamName) {
        const LevelActor* actor = Actor_Find(cut_scene_camera_name);
        g_FixedCamPos = actor->pos;
        g_LoopFlags |= LOOP_FIXED_CAMERA;
        L3d_UpdateTriggers();
    }
    Camera_StartCutscene(0, cut_scene_camera_name);
    HalView* view = &g_Viewports[0].view.hal;
    World_SetVar6507f4(0x3fb4b4b5);
    view->fovDeg = 46.041668f;                       // cinematic fov
    s32 height = (u16)App_GetScreenHeight_();
    s32 boxH = (height * 0x154) / 0x1e0;                                    // 16:9 style letterbox
    view->height = boxH;
    s32 y0 = ((u16)App_GetScreenHeight_() - boxH) / 2;
    hal_SetClearRect(0, 0, (u16)y0, (u16)App_GetScreenWidth_(), (u16)((u16)App_GetScreenHeight_() - 1 - y0), 0, 0, 0);
    Subtitles_SetPosition(0, -4);
    g_LoopFlags |= LOOP_CUTSCENE_CAM;
    g_LoopFlags |= LOOP_NO_HUD;
    g_HudAlpha = 0;
    g_LoopMode = LOOPMODE_CUTSCENE;
    g_LoopSubState = 0;
    g_LoopTimer = 0.0f;
    g_BlankFrames = 3;
    TileCache_Nop2();
    Model_Uncache(NULL);
    Trails_KillAll(0);
    return 1;
}
RE_HOOK(0x0046B519, GameLoop_OnCutscene);

// 0046b6b3, loop event 7: respawn after death / leave cutscene mode.
s32 __cdecl GameLoop_OnRespawn(s32 id, f32 dt)
{
    (void)id; (void)dt;
    if ((g_Player0Status & (CRAFTST_DYING | CRAFTST_CRASHED | CRAFTST_EXPLODED)) != 0) {
        g_Lives[g_CurPlayer]--;
        if (g_Lives[g_CurPlayer] == 0) {
            g_MissionResult = MISSION_RESULT_GAME_OVER;
            g_LoopEvents |= LOOPEV_QUIT;
            return 1;
        }
    }
    if ((g_LoopEvents & LOOPEV_LOST) || (g_LoopEvents & LOOPEV_WON)) {
        g_LoopMode = ((g_LoopEvents & LOOPEV_LOST) ? 1 : 0) + 3;
        g_LoopEvents &= ~LOOPEV_LOST;
        g_LoopEvents &= ~LOOPEV_WON;
        g_LoopSubState = 0;
        g_LoopTimer = 0.0f;
        return 1;
    }
    g_LoopFlags &= ~LOOP_FIXED_CAMERA;
    Secondary_ResetAll();
    Trails_KillAll(0);
    Craft_PlaceAtStart(&g_Players[0].craftVars, &g_Players[0].craftVars.body);
    Camera_OnRespawn(0);
    HalView* view = &g_Viewports[0].view.hal;
    World_SetVar6507f4(0x3f800000);
    view->height = (u16)App_GetScreenHeight_();
    view->fovDeg = 65.0f;
    hal_ClearRectOff();
    Subtitles_SetPosition(g_GameInfo.craft != CRAFT_SPEEDER ? 0x24 : 0, -10);
    g_LoopFlags &= ~LOOP_CUTSCENE_CAM;
    g_LoopFlags &= ~LOOP_NO_HUD;
    g_LoopMode = LOOPMODE_PLAY;
    g_LoopSubState = 0;
    g_LoopTimer = 0.0f;
    g_BlankFrames = 3;
    TileCache_Nop2();
    Model_Uncache(NULL);
    if ((g_Player0Status & (CRAFTST_DYING | CRAFTST_CRASHED | CRAFTST_EXPLODED | CRAFTST_INVULN)) != 0) {
        Secondary_RestoreAmmo();
        g_LoopMode = LOOPMODE_DEATH;
        g_LoopSubState = 1;
        g_LoopTimer = 0.0f;
        g_LoopEvents &= ~LOOPEV_PLAYER_DIED;
    }
    return 1;
}
RE_HOOK(0x0046B6B3, GameLoop_OnRespawn);

// ---- main_GameStateLoop (0046cc75) ---------------------------------------------------
// The top-level state machine of the game thread (called by the shell after the attract
// intro): front end -> cutscene -> mission (GameLoop_Init/Run/Shutdown) -> result handling.
// g_MissionResult codes: 0 died (retry), 1 success, 2 restart, 3 game over, 4 quit,
// 5 quit demo, 6 back to the front end.
RE_FUNC(0x0043C230, void, __cdecl,    Frontend_Run, (void* gameInfo, u8 screen, u8 arg));
RE_FUNC(0x0043C1C2, u8,   __cdecl,    Frontend_IsLowMemory, ());
RE_FUNC(0x0043BC6F, u8,   __cdecl,    Settings_GetSeenBit, (u8 bit));
RE_FUNC(0x0043BCAA, void, __cdecl,    Settings_SetSeenBit, (u8 bit));
RE_FUNC(0x00429778, void, __cdecl,    Cutscene_Play_, (u16 level, s8 type, u8 flag));
RE_FUNC(0x0046C920, void, __cdecl,    Main_Nop, ());
RE_FUNC(0x00588070, u8,   __fastcall, gsys_ChangeMode, (void* video, void* hal, void* sound));
RE_FUNC(0x00586B90, s32,  __stdcall,  gsys_RegisterResource, (const char* name));
RE_FUNC(0x00586D40, u8,   __stdcall,  gsys_UnregisterResource, (s32 group));
RE_FUNC(0x0043BF1C, void, __cdecl,    Cheat_RestoreSessionFlags, ());
RE_FUNC(0x0043AE82, void, __cdecl,    Save_ResetLives, ());
RE_FUNC(0x004296A0, void, __cdecl,    Cheat_StartMedalCutscene, (void* medals, s32 arg));
RE_FUNC(0x0046620C, void, __cdecl,    Demo_RestoreSettings_, ());
RE_FUNC(0x004661A0, void, __cdecl,    Demo_UseHighRes_, ());
RE_FUNC(0x0043C1D9, void, __cdecl,    Demo_NextIndex, ());
RE_VAR(0x005F8898, AppDescriptor, g_AppDescriptor);

#ifdef RE_EDITOR
// -editor: no front end; one level after the other as the editor asks (src/editor/editor.c), until it lets go.
// It runs inside the shell (ApplicationRun), whose cursor timer (Pcvidi.c vid_sprite_handler) still draws into the menu
// picture and shows it. The mode change replaces that picture (modern_SetMode): under the video mutex the timer takes,
// so that it does not draw into or show the old one meanwhile.
void Video_ModeHold(void);      // Pcvidi.c
void Video_ModeRelease(void);
static void GameLoop_Editor(void)
{
    editor_SetupPilot();
    for (;;) {
        const int level = editor_NextLevel();
        if (level < 0)
            return;
        g_GameInfo.level = (u8)level;
        g_GameInfo.craft = (u8)editor_Craft();
        g_GameInfo.flags |= GAMEF_NO_INTRO;  // no cut scene before the mission
        g_GameInfo.flags &= ~GAMEF_DEMO;     // no demo
        g_Lives[0] = 3;
        App_SetDisplayMode(0);
        Demo_UseHighRes_();
        Main_Nop();
        Video_ModeHold();
        gsys_ChangeMode(&g_AppDescriptor.video,
                        &g_AppDescriptor.hal,
                        &g_AppDescriptor.sound);
        Video_ModeRelease();
        editor_BeforeLoad();
        g_LevelResGroup = gsys_RegisterResource("data");
#ifndef RE_V10
        gsys_RegisterResource("data2");
#endif
        GameLoop_Init();
        editor_LevelLoaded();
        // edit mode: silent (music 0xfd, sound effects 0xfe, as the pause menu does it); Play: full volume
        sndVolume2(editor_Editing() ? 0 : 0x7f, 0, 0xfd);
        sndVolume2(editor_Editing() ? 0 : 0x7f, 0, 0xfe);
        GameLoop_Run();
        windowed_CaptureMouse(0);
        g_ShadowFadeStep = 0x20;
        g_FrameTicks = 1;
        editor_LevelUnloading();
        GameLoop_Shutdown();
        gsys_UnregisterResource(g_LevelResGroup);
#ifndef RE_V10
        gsys_UnregisterResource(-1);
#endif
    }
}
#endif

#ifdef RE_ENHANCEMENTS
#include "dx_glue/menu_scale.h"
// RE_LEVEL=<n>: straight into mission n (1 to 19, as the front end counts them), with a new pilot's default controls in
// memory (no pilot logs in, nothing is saved), past the front end and the opening. RE_LEVEL_INTRO=1 plays the mission's
// cutscene first. When the mission ends it starts again; quitting it from the pause menu ends the program.
void Settings_EditorDefaults(void);     // pc/pc_profile.c
static int DirectLevel(void)
{
    const char* env = getenv("RE_LEVEL");
    const int n = env ? atoi(env) : 0;
    if (n < 1 || n > 0x13)
        return 0;
    Settings_EditorDefaults();
    g_GameInfo.level = (u8)(n - 1);
    g_GameInfo.craft = n <= 0x10 ? ((u8*)g_LevelDefaultCraft)[(n - 1) * 4] : 0;
    g_ContinueMode = 0;
    g_GameInfo.flags &= ~GAMEF_DEMO;         // no demo
    if (getenv("RE_LEVEL_INTRO") && atoi(getenv("RE_LEVEL_INTRO")))
        g_GameInfo.flags &= ~GAMEF_NO_INTRO;
    else
        g_GameInfo.flags |= GAMEF_NO_INTRO;  // no cut scene before the mission
    g_Lives[0] = 3;
    menuScale_EnterMission(&g_AppDescriptor.video.width, &g_AppDescriptor.video.height);   // as Frontend_Run ends
    re_Log("RE_LEVEL: mission %d, craft %d\n", n, g_GameInfo.craft);
    return 1;
}

// RE_LEVEL_SELECT=1: the last pilot (the registry's CurrentPlayer) logs in as the title menu's start does, and the game
// opens at level select: with a pilot loaded the front end begins there by itself. Past the opening. Without a pilot,
// the normal start.
void __cdecl Roster_Scan(void);                 // pc/pc_profile.c
void __cdecl Settings_Apply(void);
void* __cdecl Save_GetSlot(u8 slot);            // frontend/load_save.c
void __cdecl Save_LoadSlot(u8 slot);
static int DirectLevelSelect(void)
{
    const char* env = getenv("RE_LEVEL_SELECT");
    if (!env || !atoi(env))
        return 0;
    Roster_Scan();                              // the pilots, and which was the last
    if (g_CurrentPlayer < 0) {
        re_Log("RE_LEVEL_SELECT: no pilot, the normal start\n");
        return 0;
    }
    Roster_Scan();                              // that pilot's settings
    Settings_Apply();
    Save_GetSlot((u8)g_CurrentPlayer);          // and progress (Game_StartMission)
    Save_LoadSlot((u8)g_CurrentPlayer);
    re_Log("RE_LEVEL_SELECT: pilot %d\n", g_CurrentPlayer);
    return 1;
}
#endif

void __cdecl main_GameStateLoop()
{
#ifdef RE_ENHANCEMENTS
    const int direct = DirectLevel();
    if (direct)
        goto mission;
    // RE_NO_INTRO=1: no intro movie and no opening logos, once at the start.
    int skipIntro = getenv("RE_NO_INTRO") && atoi(getenv("RE_NO_INTRO"));
    if (DirectLevelSelect()) {
        skipIntro = 1;
        g_FrontendFlag60 = 0;       // as the title menu would have it: the opening does not come back after a mission
    }
#else
    const int skipIntro = 0;
#endif
#ifdef RE_EDITOR
    if (editor_Enabled()) {
        GameLoop_Editor();
        // The editor let go (File > Quit): as the front end's Quit, the window goes and the program ends. Returning
        // alone left it waiting on a window no one closed.
        void __cdecl gsys_QuitApp(void);
        gsys_QuitApp();
        return;
    }
#endif
    for (;;) {
        // ---- top: back at the front end between missions ----
        g_GameInfo.flags &= ~GAMEF_DEMO;
        g_GameInfo.flags &= ~GAMEF_ENDING;
        g_GameInfo.flags &= ~GAMEF_ALL_CUTSCENES;
        g_GameInfo.progressFlags &= ~CHEAT_BIT(CHEAT_TEAM_PICTURE);
        App_SetDisplayMode(1);
        if (g_FrontendFlag60) {
            if (g_OptFrontendIntro && !skipIntro)
                Frontend_Run(&g_GameInfo, 0xa, 0);
            if (Frontend_IsLowMemory() && Settings_GetSeenBit(5) == 0) {
                App_SetDisplayMode(1);
                Frontend_Run(&g_GameInfo, 3, 0xb);
                Settings_SetSeenBit(5);
            }
        }
        if (!skipIntro && !g_ContinueMode && g_MissionResult != MISSION_RESULT_FRONTEND && g_MissionResult != MISSION_RESULT_QUIT_DEMO && g_MissionResult != MISSION_RESULT_GAME_OVER) {
            App_SetDisplayMode(2);
            Cutscene_Play_(0x13, 2, 0);
        }
#ifdef RE_ENHANCEMENTS
        skipIntro = 0;
#endif

    front_end:
        for (;;) {
            u8 arg = g_GameOverShown ? 4 : 0;
            App_SetDisplayMode(1);
            u8 screen = (g_ContinueMode == 1) ? 1 : 2;
            Frontend_Run(&g_GameInfo, screen, arg);

            if (g_GameInfo.flags & GAMEF_ALL_CUTSCENES) {
                // Attract mode: play every level's intro and outro cutscene.
                g_GameInfo.flags &= ~GAMEF_CUTSCENE_ABORT;
                App_SetDisplayMode(2);
                for (u8 b = 0; b <= 0xf; b++) {
                    g_GameInfo.craft = ((u8*)g_LevelDefaultCraft)[b * 4];
                    Cutscene_Play_(b, 0, 0);
                    if (g_GameInfo.flags & GAMEF_CUTSCENE_ABORT)
                        break;
                    g_GameInfo.craft = ((u8*)g_LevelDefaultCraft)[b * 4];
                    Cutscene_Play_(b, 1, 0);
                    if (g_GameInfo.flags & GAMEF_CUTSCENE_ABORT)
                        break;
                }
                g_GameInfo.flags &= ~GAMEF_CUTSCENE_ABORT;
                g_GameInfo.flags &= ~GAMEF_ALL_CUTSCENES;
                g_GameInfo.level = LEVEL_MOS_EISLEY;
                g_ContinueMode = 0;
                PC_StartShell();
                continue;                       // back to 46cd84
            }
#ifdef RE_ENHANCEMENTS
        mission:
#endif
            g_FirstAttempt = 1;

            for (;;) {
                if (!(g_GameInfo.flags & GAMEF_NO_INTRO)) {
                    App_SetDisplayMode(2);
                    Cutscene_Play_(g_GameInfo.level, 0, 0);
                    if ((g_GameInfo.flags & GAMEF_DEMO) && (g_GameInfo.flags & GAMEF_CUTSCENE_ABORT)) {
                        // Demo playback was aborted during the cutscene.
                        g_GameInfo.flags &= ~GAMEF_CUTSCENE_ABORT;
                        g_GameInfo.flags &= ~GAMEF_DEMO;
                        g_MissionResult = MISSION_RESULT_QUIT_DEMO;
                        g_ContinueMode = 0;
                        Demo_NextIndex();
                        goto front_end;
                    }
                }
                App_SetDisplayMode(0);
                Demo_UseHighRes_();
                Main_Nop();
                gsys_ChangeMode(&g_AppDescriptor.video,
                                &g_AppDescriptor.hal,
                                &g_AppDescriptor.sound);
                g_LevelResGroup = gsys_RegisterResource("data");
#ifndef RE_V10
                gsys_RegisterResource("data2");
#endif
                GameLoop_Init();
                GameLoop_Run();
#ifdef RE_ENHANCEMENTS
                windowed_CaptureMouse(0);
                g_ShadowFadeStep = 0x20;
                g_FrameTicks = 1;
#endif
                GameLoop_Shutdown();
                gsys_UnregisterResource(g_LevelResGroup);
#ifndef RE_V10
                gsys_UnregisterResource(-1);
#endif
#ifdef RE_ENHANCEMENTS
                if (direct) {                   // RE_LEVEL: again, or quit
                    if (g_MissionResult == MISSION_RESULT_QUIT || g_MissionResult == MISSION_RESULT_QUIT_DEMO || g_MissionResult == MISSION_RESULT_FRONTEND) {
                        void __cdecl gsys_QuitApp(void);
                        gsys_QuitApp();
                        return;
                    }
                    g_Lives[0] = 3;
                    continue;
                }
#endif
                if (g_MissionResult != MISSION_RESULT_QUIT && g_MissionResult != MISSION_RESULT_QUIT_DEMO && g_MissionResult != MISSION_RESULT_SUCCESS)
                    Cheat_RestoreSessionFlags();

                bool toGameOver = false;
                switch (g_MissionResult) {
                case MISSION_RESULT_FAILED_RETRY:     // died, no lives lost beyond the retry
                    g_Lives[0]--;
                    if (g_Lives[0] > 0) {
                        App_SetDisplayMode(1);
                        Frontend_Run(&g_GameInfo, 4, 2);
                        goto next_top;
                    }
                    toGameOver = true;
                    break;
                case MISSION_RESULT_SUCCESS: {   // mission complete
                    App_SetDisplayMode(2);
                    Cutscene_Play_(g_GameInfo.level, 1, 0);
                    u8 prevHighest = g_HighestLevel;
                    Save_ResetLives();
                    u32 next = (u32)g_GameInfo.level + 1;
                    g_HighestLevel = (next > g_HighestLevel) ? (u8)next : g_HighestLevel;
                    App_SetDisplayMode(1);
                    Frontend_Run(&g_GameInfo, 4, 0);
                    if (g_GameInfo.level >= LEVEL_BONUS_1)
                        goto next_top;
                    if ((g_GameInfo.level == LEVEL_CALAMARI && prevHighest <= LEVEL_CALAMARI) || g_FrontendFlag65) {
                        App_SetDisplayMode(2);
                        Cheat_StartMedalCutscene(g_LevelMedalTable, 0);
                        App_SetDisplayMode(1);
                        Frontend_Run(&g_GameInfo, 9, 0);
                        g_ContinueMode = 0;
                        g_GameOverShown = 1;
                        g_MissionResult = MISSION_RESULT_GAME_OVER;
                    } else {
                        g_GameInfo.level++;
                    }
                    goto next_top;
                }
                case MISSION_RESULT_RESTART:     // restart
                    g_FirstAttempt = 0;
                    g_Lives[0]--;
                    if (g_Lives[0] > 0) {
                        App_SetDisplayMode(1);
                        Frontend_Run(&g_GameInfo, 4, 1);
                        continue;               // straight back to the mission start (46cedf)
                    }
                    toGameOver = true;
                    break;
                case MISSION_RESULT_GAME_OVER:     // game over
                    toGameOver = true;
                    break;
                case MISSION_RESULT_QUIT:
                case MISSION_RESULT_QUIT_DEMO:     // quit / quit demo
                    Demo_RestoreSettings_();
                    g_ContinueMode = 0;
                    Demo_NextIndex();
                    goto next_top;
                case MISSION_RESULT_FRONTEND:     // back to the front end
                    g_ContinueMode = 0;
                    g_GameOverShown = 0;
                    goto next_top;
                default:
                    Assert_Fail("FALSE", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\main.c", 0x26f);
                    continue;                   // 46cedf
                }
                if (toGameOver) {
                    g_ContinueMode = 0;
                    g_MissionResult = MISSION_RESULT_GAME_OVER;
                    App_SetDisplayMode(1);
                    Frontend_Run(&g_GameInfo, 4, 3);
                    g_GameOverShown = 1;
                    goto next_top;
                }
            }
        }
    next_top:;
    }
}
RE_HOOK(0x0046CC75, main_GameStateLoop);

RE_VAR_DATA(0x005E8D48, 0x28, const char*[10], g_CockpitModels,
{
    "c_xwg", "c_ywg", "c_awg", "c_vwg", "c_spdr", "c_fal", "c_tie", "c_t16", "c_kolsch",
});

RE_VAR_DATA(0x005F7834, 0x4, const char*, g_CableCamName,
"__cable_cam");

RE_VAR_DATA(0x005F8620, 0x50, LoopEventEntry[10], g_LoopEventTable,
{
    {4, (void*)GameLoop_OnPause}, {5, (void*)GameLoop_OnUnpause}, {6, (void*)GameLoop_OnCutscene},
    {1, (void*)GameLoop_OnMissionEnd}, {2, (void*)GameLoop_OnMissionEnd}, {3, (void*)GameLoop_OnMissionEnd},
    {7, (void*)GameLoop_OnRespawn}, {0, (void*)GameLoop_OnQuitFade}, {8, (void*)GameLoop_OnEvent8}, {255, 0},
});

RE_VAR_DATA(0x005F8670, 0x28, const char*[10], g_CraftNames,
{
    "xwing", "ywing", "awing", "vwing", "snowspeeder", "falcon", "tieinter", "t16", "koelsch",
});

extern s32 __cdecl Xwing_Handler();
extern s32 __cdecl Ywing_Handler();
extern s32 __cdecl Awing_Handler();
extern s32 __cdecl Vwing_Handler();
extern s32 __cdecl Speeder_Handler();
extern s32 __cdecl Falcon_Handler();
extern s32 __cdecl Interceptor_Handler();
extern s32 __cdecl T16_Handler();
extern s32 __cdecl Naboo_Handler();
RE_VAR_DATA(0x005F8698, 0x24, void*[9], g_CraftCreateFns,
{
    (void*)Xwing_Handler, (void*)Ywing_Handler, (void*)Awing_Handler, (void*)Vwing_Handler, (void*)Speeder_Handler,
    (void*)Falcon_Handler, (void*)Interceptor_Handler, (void*)T16_Handler, (void*)Naboo_Handler,
});
