// frontend/queue.c: menu input polling (keyboard / joystick / mouse folded into one key mask) and
// the speech queue used by the briefing screens. Original source path
// D:\Scoundrel\Code\RoguePC\src\frontend\queue.c.
#include "frontend/common.h"
#include <math.h>

// Menu key bits returned by Input_ReadDevices / found in g_MenuKeys
//   0x000001 select (space)      0x004000 cancel (esc / right mouse)    0x008000 confirm (enter / left mouse)
//   0x100000 up                  0x200000 down                          0x400000 right   0x800000 left
// (keyboard Down/Up map to 0x100000/0x200000 respectively, joystick and mouse up/down the other way round)

typedef u32 (__stdcall* TimeGetTimeFn)(void);
#define game_timeGetTime RE_GLOBAL(0x005BF29C, TimeGetTimeFn)   // WINMM import slot of the EXE

#define g_JoystickStates RE_ARRAY(0x007048C0, GsysJoystickState)
#define g_SelectedJoystick RE_GLOBAL(0x0064AED4, u8)
#define g_LoopMode       RE_GLOBAL(0x00704D28, s32)
#define g_KeyboardState  RE_GLOBAL(0x00704980, GsysKeyboardState)
#define g_MouseState     RE_GLOBAL(0x007041F0, GsysMouseState)
#define g_MouseMoveTimeX RE_GLOBAL(0x00647D18, u32)
#define g_MouseMoveTimeY RE_GLOBAL(0x00647D1C, u32)

typedef struct JoyButtonMap { u32 menuKey; u32 buttonMask; } JoyButtonMap;       // 8 entries at 005f13d0
#define g_JoyButtonMap RE_ARRAY(0x005F13D0, JoyButtonMap)

RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x0046893F, u16, __cdecl, Ctrl_GetPovButtons, (void));
RE_FUNC(0x0048B312, void, __cdecl, Speech_SetGainScale, (f32 scale));
RE_FUNC(0x0048B2A0, void, __cdecl, Speech_StopHandle, (u8 handle));
RE_FUNC(0x0048B10D, u8, __cdecl, Speech_PlaySample, (s32 id, u8 volume));
RE_FUNC(0x0048B2D5, u8, __cdecl, Speech_IsPlaying, (u8 handle));

// 0043e3d0
void __cdecl Input_ClearMenuKeys(void)
{
    for (u8 i = 0; i < 4; i++) {
        g_MenuKeys[i] = 0;
        g_MenuKeysPrev[i] = 0;
    }
}
RE_HOOK(0x0043E3D0, Input_ClearMenuKeys);

#ifdef RE_ENHANCEMENTS
// The menus still know the bits of the N64 pad: Start 0x1000, D-pad up 0x800, down 0x400, left 0x200, right 0x100.
// In the pause menu Start goes back to the game, as Escape does. Up is up, not down as with the original's flight stick.
static u32 PadKeys(const GsysJoystickState* joy)
{
    u32 keys = 0;
    const u32 pov = Ctrl_GetPovButtons();
    for (u32 i = 0; i < 8; i++)
        if (joy->buttons & ~PAD_RSTICK & g_JoyButtonMap[i].buttonMask)
            keys |= g_JoyButtonMap[i].menuKey;
    if (joy->buttons & PAD_START) keys |= g_LoopMode == 5 ? 0x4000 : 0x1000;
    if (pov == PAD_UP) keys |= 0x800;
    if (pov == PAD_DOWN) keys |= 0x400;
    if (pov == PAD_LEFT) keys |= 0x200;
    if (pov == PAD_RIGHT) keys |= 0x100;
    if (joy->x < -512) keys |= 0x800000;
    if (joy->x > 512) keys |= 0x400000;
    if (joy->y < -512) keys |= 0x200000;
    if (joy->y > 512) keys |= 0x100000;
    return keys;
}
#endif

// 0043e5a7: current menu key mask from all devices (the player argument is ignored).
// The mouse acts as a d-pad: a movement over 30 counts steps once, then repeats after 500 ms.
u32 __cdecl Input_ReadDevices(u8 /*player*/)
{
    u32 keys = 0;
    const GsysJoystickState* joy = &g_JoystickStates[g_SelectedJoystick];
#ifdef RE_ENHANCEMENTS
    if (joy->valid == 1 && pad_IsSelected())
        keys = PadKeys(joy);
    else
#endif
    if ((*joy).valid == 1) {
        for (u32 i = 0; i < 8; i++)
            if ((*joy).buttons & g_JoyButtonMap[i].buttonMask)
                keys |= g_JoyButtonMap[i].menuKey;
        if ((double)(int)(*joy).x < -256.0) keys |= 0x800000;
        if (256.0 < (double)(int)(*joy).x) keys |= 0x400000;
        if ((double)(int)(*joy).y < -256.0) keys |= 0x100000;
        if (256.0 < (double)(int)(*joy).y) keys |= 0x200000;
    }
    const GsysKeyboardState* kb = &g_KeyboardState;
    if ((*kb).valid == 1) {
        if ((*kb).keys[0x1c] || (*kb).keys[0x9c]) keys |= 0x8000;   // enter, keypad enter
        if ((*kb).keys[0x01]) keys |= 0x4000;                    // escape
        if ((*kb).keys[0x39]) keys |= 1;                         // space
        if ((*kb).keys[0xcb]) keys |= 0x800000;                  // left
        if ((*kb).keys[0xcd]) keys |= 0x400000;                  // right
        if ((*kb).keys[0xd0]) keys |= 0x100000;                  // down
        if ((*kb).keys[0xc8]) keys |= 0x200000;                  // up
    }
    const GsysMouseState* mouse = &g_MouseState;
    if ((*mouse).valid == 1) {
        if ((*mouse).buttons & 1) keys |= 0x8000;
        if ((*mouse).buttons & 2) keys |= 0x4000;
        if (g_MouseMoveTimeX != 0 && fabs((double)(game_timeGetTime() - g_MouseMoveTimeX)) > 500.0)
            g_MouseMoveTimeX = 0;
        if (g_MouseMoveTimeY != 0 && fabs((double)(game_timeGetTime() - g_MouseMoveTimeY)) > 500.0)
            g_MouseMoveTimeY = 0;
        if (fabs((double)(*mouse).dx) > 30.0 && g_MouseMoveTimeX == 0) {
            g_MouseMoveTimeX = game_timeGetTime();
            if ((*mouse).dx < -30)
                keys |= 0x800000;
            else if ((*mouse).dx > 30)
                keys |= 0x400000;
        }
        if (fabs((double)(*mouse).dy) > 30.0 && g_MouseMoveTimeY == 0) {
            g_MouseMoveTimeY = game_timeGetTime();
            if ((*mouse).dy < -30)
                keys |= 0x100000;
            if ((*mouse).dy > 30)
                keys |= 0x200000;
        }
    }
    return keys;
}
RE_HOOK(0x0043E5A7, Input_ReadDevices);

// 0043e4d2
u32 __cdecl Input_ReadPlayer(u8 player)
{
    return g_InputLocked == 0 ? Input_ReadDevices(player) : 0;
}
RE_HOOK(0x0043E4D2, Input_ReadPlayer);

// 0043e424: once per frame; g_MenuKeys gets only the newly pressed keys (edge), g_MenuKeysPrev the held ones.
void __cdecl Input_PollMenu(void)
{
    for (u32 i = 0; i < 4; i++) {
        u32 now = Input_ReadPlayer((u8)i);
        g_MenuKeys[i] = now & ~g_MenuKeysPrev[i];
        g_MenuKeysPrev[i] = now;
    }
}
RE_HOOK(0x0043E424, Input_PollMenu);

// 0043e4be
u32 __cdecl Input_GetMenuKeys(u32 player)
{
    return g_MenuKeys[player & 0xff];
}
RE_HOOK(0x0043E4BE, Input_GetMenuKeys);

// 0043e500
void __cdecl Input_ClearMenuBits(u32 player, u32 bits)
{
    g_MenuKeys[player & 0xff] &= ~bits;
}
RE_HOOK(0x0043E500, Input_ClearMenuBits);

// 0043e52a: wait until no confirm/cancel/direction key is held (low 16 bits only).
void __cdecl Input_WaitRelease(u8 player)
{
    while ((Input_ReadPlayer(player) & 0xffff) != 0)
        gsys_PollInput();
}
RE_HOOK(0x0043E52A, Input_WaitRelease);

// 0043e9a0: ids is a -1 terminated list (max 8) of speech sample ids; gap = seconds between samples.
SpeechQueue* __cdecl SpeechQueue_Create(s16* ids, f32 gap, u8 volume)
{
    SpeechQueue* q = (SpeechQueue*)gsys_malloc(sizeof(SpeechQueue), 0);
    FE_ASSERT(q != NULL, "q", "queue.c", 0x1c);
    q->gap = gap;
    q->volume = volume;
    q->gapTimer = 0.0f;
    q->current = 0;
    q->handle = 0;
    q->playing = 0;
    q->fadingOut = 0;
    q->fade = 0.0f;
    Speech_SetGainScale(1.0f);
    u16 n = 0;
    while (ids[n] != -1) {
        ((u16*)q->ids)[n] = (u16)ids[n];   // n == 8 spills into 'count', set right below (as the original)
        n++;
        FE_ASSERT(!(8 < n), "i <= SPEECH_MAX_QUEUE_LENGTH", "queue.c", 0x2d);
    }
    q->count = n;
    return q;
}
RE_HOOK(0x0043E9A0, SpeechQueue_Create);

// 0043ea9e: per frame; returns 1 when the queue is finished (the queue is freed except when a
// fade-out finishes: then the caller still owns it). A queue can be put into fade-out by setting
// fadingOut = 1: the gain falls to 0 over one second and the sample is stopped.
u8 __cdecl SpeechQueue_Update(SpeechQueue* q, f32 dt)
{
    if (q == NULL)
        return 1;
    if (q->fadingOut == 1) {
        if (q->handle == 0) {
            gsys_free(q);
            return 1;
        }
        q->fade += dt;
        if (q->fade > 1.0f)
            q->fade = 1.0f;
        Speech_SetGainScale(1.0f - q->fade);
        if (q->fade == 1.0f) {
            Speech_StopHandle(q->handle);
            return 1;
        }
        return 0;
    }
    if (q->playing == 0) {
        if (q->current == q->count) {
            gsys_free(q);
            return 1;
        }
        q->handle = Speech_PlaySample(q->ids[q->current], q->volume);
        q->playing = 1;
        q->current++;
    } else if (q->handle == 0) {
        q->gapTimer += dt;
        if (q->gap < q->gapTimer) {
            q->gapTimer = 0.0f;
            q->playing = 0;
        }
    } else if (Speech_IsPlaying(q->handle) == 0) {
        q->handle = 0;
    }
    return 0;
}
RE_HOOK(0x0043EA9E, SpeechQueue_Update);

// 0043e41d: menu input is always available (PC build)
u8 __cdecl Input_GetEnabled(void)
{
    return 1;
}
RE_HOOK(0x0043E41D, Input_GetEnabled);

// 0043e932 / 0043e969: x / y of the selected joystick's first axis pair, scaled by 1/1024. The
// argument is ignored (overwritten with g_SelectedJoystick); the result is left in st0 and no
// caller reads it.
#define JOY_AXIS(sel, n) (*((s16*)(RE_ADDR(0x007048C4) + (u32)(sel) * 0x1c + (n) * 2)))
f32 __cdecl Input_ReadAxisXImpl(u8 player)
{
    (void)player;
    return (f32)JOY_AXIS(g_SelectedJoystick, 0) / 1024.0;
}
RE_HOOK(0x0043E932, Input_ReadAxisXImpl);

f32 __cdecl Input_ReadAxisYImpl(u8 player)
{
    (void)player;
    return (f32)JOY_AXIS(g_SelectedJoystick, 1) / 1024.0;
}
RE_HOOK(0x0043E969, Input_ReadAxisYImpl);

// 0043e54b / 0043e579: stick axes for menus; 0 while input is locked
f32 __cdecl Input_ReadAxisX(u8 player)
{
    return g_InputLocked ? 0.0f : Input_ReadAxisXImpl(player);
}
RE_HOOK(0x0043E54B, Input_ReadAxisX);

f32 __cdecl Input_ReadAxisY(u8 player)
{
    return g_InputLocked ? 0.0f : Input_ReadAxisYImpl(player);
}
RE_HOOK(0x0043E579, Input_ReadAxisY);
