// RE_SDL: the part of DirectInput that gsys/gsys_input_di.c uses, over SDL. Force feedback is SDL's rumble instead
// (sdl/rumble.c), on every stick opened here.
// Native Linux build: all of it. The keyboard and the mouse come from the window's events (linux/window.c), joysticks and
// pads from SDL.
// Windows: joysticks and pads only (sdl_JoystickInput); the keyboard and the mouse stay with DirectInput. DirectInput
// misses what is only XInput, such as the pads of Steam Input, Steam's game mode included.
// A pad that SDL knows, the Steam Deck's for one, always looks as an Xbox pad does to DirectInput (gsys/input.h, PAD_A ...),
// whatever its driver numbers its axes and buttons.
#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "re/hook.h"
typedef uint8_t u8;
typedef uint32_t u32;
typedef int32_t s32;
typedef int64_t s64;
#else
#include "linux/linux.h"
#endif

#include <SDL3/SDL.h>

#include "gsys/input.h"
#include "sdl/input.h"
#ifdef __ANDROID__
#include "linux/touch.h"
#else
#define touch_IsVirtual(id) 0
#endif

#ifndef _WIN32
// The data formats only have to be told apart from each other; the game passes their addresses on.
const char c_dfDIMouse[1], c_dfDIKeyboard[1], c_dfDIJoystick[1];
#endif

enum { DI_OK_ = 0, DI_FAIL = (s32)0x80004005 };
typedef enum { MOUSE, KEYBOARD, JOYSTICK } Kind;

typedef struct Device {
    void** vtbl;
    LONG refs;
    Kind kind;
    SDL_Joystick* joystick;
    SDL_Gamepad* pad;              // or NULL: `joystick` as it is
    s32 min[6], max[6], dead[6];   // of each axis; dead zone in 1/10000
} Device;

static s32 __stdcall QueryInterface(Device* d, const void* iid, void** out)   // IDirectInputDevice2
{
    (void)iid;
    InterlockedIncrement(&d->refs);
    *out = d;
    return DI_OK_;
}

static s32 __stdcall AddRef(Device* d) { return InterlockedIncrement(&d->refs); }

enum { RUMBLE_DEVICES = 8 };
static Device* s_sticks[RUMBLE_DEVICES];   // the joysticks and pads open

void sdl_RumbleAll(unsigned short low, unsigned short high, unsigned ms)
{
    for (int i = 0; i < RUMBLE_DEVICES; i++)
        if (s_sticks[i])
            SDL_RumbleJoystick(s_sticks[i]->joystick, low, high, ms);
}

static s32 __stdcall Release(Device* d)
{
    const LONG n = InterlockedDecrement(&d->refs);
    if (n == 0) {
        for (int i = 0; i < RUMBLE_DEVICES; i++)
            if (s_sticks[i] == d) {
                SDL_RumbleJoystick(d->joystick, 0, 0, 0);
                s_sticks[i] = NULL;
            }
        if (d->pad)
            SDL_CloseGamepad(d->pad);                        // `joystick` belongs to it
        else if (d->joystick)
            SDL_CloseJoystick(d->joystick);
        free(d);
    }
    return n;
}

static const u8 s_padButtons[10] = {
    SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST,
#ifdef RE_S30   // by their place, as an Xbox pad's. SDL takes the S30's X (top) and Y (left) for those of an Xbox pad
    SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_WEST,
#else
    SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
#endif
    SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START,
    SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK,
};

static int Axes(const Device* d)
{
    if (d->pad)
        return 5;
    const int n = SDL_GetNumJoystickAxes(d->joystick);
    return n < 0 ? 0 : n > 6 ? 6 : n;
}

static s32 __stdcall GetCapabilities(Device* d, u32* caps)   // DIDEVCAPS
{
    const u32 size = caps[0];
    memset(caps, 0, size);
    caps[0] = size;
    caps[1] = 1;                   // attached
    if (d->kind == MOUSE) {
        caps[2] = 0x202;
        caps[3] = 3;
        caps[4] = 4;
    } else if (d->kind == KEYBOARD) {
        caps[2] = 0x403;
        caps[4] = 256;
    } else {
        caps[2] = 4;
        caps[3] = (u32)Axes(d);
        caps[4] = d->pad ? 12 : (u32)SDL_GetNumJoystickButtons(d->joystick);   // a pad: 10, then both triggers
        caps[5] = d->pad ? 1 : (u32)SDL_GetNumJoystickHats(d->joystick);
    }
    return DI_OK_;
}

static s32 __stdcall GetDeviceInfo(Device* d, DiDeviceInstance* info)
{
    const u32 size = info->size;
    memset(info, 0, size);
    info->size = size;
    u32 type = d->kind == MOUSE ? 0x202 : 0x403;             // traditional mouse, enhanced keyboard
    const char* name = d->kind == MOUSE ? "Mouse" : "Keyboard";
    if (d->kind == JOYSTICK) {
        const SDL_JoystickType t = SDL_GetJoystickType(d->joystick);
        type = d->pad || t == SDL_JOYSTICK_TYPE_GAMEPAD ? 0x404 : t == SDL_JOYSTICK_TYPE_WHEEL ? 0x604 :
               t == SDL_JOYSTICK_TYPE_FLIGHT_STICK ? 0x304 : 0x204;
        name = SDL_GetJoystickName(d->joystick);
    }
    info->devType = type;
    snprintf(info->instanceName, sizeof info->instanceName, "%s", name ? name : "Joystick");
    snprintf(info->productName, sizeof info->productName, "%s", name ? name : "Joystick");
    return DI_OK_;
}

static s32 __stdcall SetProperty(Device* d, uintptr_t property, const u32* p)   // p: size, header size, object, how, values
{
    const u32 axis = p[2] / 4;
    if (property == 9 || p[3] != 1)                          // centring spring
        return DI_OK_;
    if (d->kind != JOYSTICK || axis >= (u32)(Axes(d) < 2 ? 2 : Axes(d)))
        return DI_FAIL;
    if (property == 4) {
        d->min[axis] = (s32)p[4];
        d->max[axis] = (s32)p[5];
    } else if (property == 5) {
        d->dead[axis] = (s32)p[4];
    }
    return DI_OK_;
}

static s32 __stdcall Ok0(Device* d) { (void)d; return DI_OK_; }                    // Acquire, Unacquire
static s32 __stdcall Ok1(Device* d, const void* a) { (void)d, (void)a; return DI_OK_; }    // SetDataFormat
static s32 __stdcall Ok2(Device* d, void* a, u32 b) { (void)d, (void)a, (void)b; return DI_OK_; }   // SetCooperativeLevel
static s32 __stdcall DevEnumObjects(Device* d, const void* callback, void* ref, u32 flags)
{
    (void)d, (void)callback, (void)ref, (void)flags;
    return DI_FAIL;                // only asked for to set up force feedback
}

static s32 __stdcall Poll(Device* d)
{
    (void)d;
    SDL_UpdateGamepads();          // and all joysticks
    sdl_FFUpdate();
    return DI_OK_;
}

static s32 RawAxis(const Device* d, int i)                   // -32768..32767
{
    static const u8 sticks[5] = {SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY, 0, SDL_GAMEPAD_AXIS_RIGHTX,
                                 SDL_GAMEPAD_AXIS_RIGHTY};
    if (i >= Axes(d))
        return 0;
    if (!d->pad)
        return SDL_GetJoystickAxis(d->joystick, i);
    if (i == 2)                                              // both triggers, each 0..32767
        return SDL_GetGamepadAxis(d->pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) -
               SDL_GetGamepadAxis(d->pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    return SDL_GetGamepadAxis(d->pad, sticks[i]);
}

static s32 AxisValue(const Device* d, int i)
{
    const s32 v = RawAxis(d, i);
    const s32 part = d->pad && i != 2 && d->dead[i] < 1200 ? 1200 : d->dead[i];   // thumb sticks do not centre as well
    const s32 dead = (s32)((s64)32768 * part / 10000), mid = (d->min[i] + d->max[i]) / 2;
    if (v > dead)
        return mid + (s32)((s64)(v - dead) * (d->max[i] - mid) / (32767 - dead));
    if (v < -dead)
        return mid - (s32)((s64)(-v - dead) * (mid - d->min[i]) / (32768 - dead));
    return mid;
}

static u8 PadHat(SDL_Gamepad* pad)
{
    return (u8)((SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP) ? SDL_HAT_UP : 0) |
                (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) ? SDL_HAT_RIGHT : 0) |
                (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) ? SDL_HAT_DOWN : 0) |
                (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) ? SDL_HAT_LEFT : 0));
}

static u32 HatAngle(u8 hat)        // hundredths of a degree, clockwise from up
{
    static const u32 angle[16] = {[SDL_HAT_UP] = 0, [SDL_HAT_RIGHTUP] = 4500, [SDL_HAT_RIGHT] = 9000, [SDL_HAT_RIGHTDOWN] = 13500,
                                  [SDL_HAT_DOWN] = 18000, [SDL_HAT_LEFTDOWN] = 22500, [SDL_HAT_LEFT] = 27000,
                                  [SDL_HAT_LEFTUP] = 31500};
    return hat == SDL_HAT_CENTERED ? 0xffffffffu : angle[hat & 15];
}

static s32 __stdcall GetDeviceState(Device* d, u32 size, void* out)
{
    memset(out, 0, size);
    if (d->kind == MOUSE) {
#ifndef _WIN32
        struct { s32 x, y, z; u8 buttons[4]; }* m = out;
        linux_TakeMouse(&m->x, &m->y, &m->z);
        for (int i = 0; i < 4; i++)
            m->buttons[i] = linux_mouseButtons[i];
#endif
    } else if (d->kind == KEYBOARD) {
#ifndef _WIN32
        for (u32 i = 0; i < 256 && i < size; i++)
            ((u8*)out)[i] = linux_keys[i];
#endif
    } else {
        struct { s32 axis[6], slider[2]; u32 pov[4]; u8 buttons[32]; }* j = out;
        if (!SDL_JoystickConnected(d->joystick))
            return DI_FAIL;
        for (int i = 0; i < 6; i++)
            j->axis[i] = AxisValue(d, i);
        if (d->pad) {
            for (int i = 0; i < 4; i++)
                j->pov[i] = i == 0 ? HatAngle(PadHat(d->pad)) : 0xffffffffu;
            for (int i = 0; i < 10; i++)
                j->buttons[i] = SDL_GetGamepadButton(d->pad, s_padButtons[i]) ? 0x80 : 0;
            // The triggers also as buttons 10 and 11 (PAD_LT, PAD_RT), pulled half way: the snowspeeder's air brakes.
            j->buttons[10] = SDL_GetGamepadAxis(d->pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 16384 ? 0x80 : 0;
            j->buttons[11] = SDL_GetGamepadAxis(d->pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16384 ? 0x80 : 0;
            return DI_OK_;
        }
        for (int i = 0; i < 4; i++)
            j->pov[i] = i < SDL_GetNumJoystickHats(d->joystick) ? HatAngle(SDL_GetJoystickHat(d->joystick, i)) : 0xffffffffu;
        for (int i = 0; i < 32 && i < SDL_GetNumJoystickButtons(d->joystick); i++)
            j->buttons[i] = SDL_GetJoystickButton(d->joystick, i) ? 0x80 : 0;
    }
    return DI_OK_;
}

static void* s_deviceVtbl[27] = {
    [0] = QueryInterface, [1] = AddRef, [2] = Release, [3] = GetCapabilities, [6] = SetProperty, [7] = Ok0, [8] = Ok0,
    [9] = GetDeviceState, [11] = Ok1, [13] = Ok2, [15] = GetDeviceInfo, [19] = DevEnumObjects, [25] = Poll,
};

// ---- IDirectInput ----

typedef struct Input { void** vtbl; } Input;

static s32 __stdcall CreateDevice(Input* di, const u32* guid, Device** out, void* outer)
{
    (void)di, (void)outer;
    Device* d = calloc(1, sizeof *d);
    d->vtbl = s_deviceVtbl;
    d->refs = 1;
    if (guid[0] == 0x6f1d2b60) {   // GUID_SysMouse
        d->kind = MOUSE;
    } else if (guid[0] == 0x6f1d2b61) {
        d->kind = KEYBOARD;
    } else {
        d->kind = JOYSTICK;
        d->pad = SDL_IsGamepad(guid[0]) ? SDL_OpenGamepad(guid[0]) : NULL;
        d->joystick = d->pad ? SDL_GetGamepadJoystick(d->pad) : SDL_OpenJoystick(guid[0]);
        if (!d->joystick) {
            free(d);
            return DI_FAIL;
        }
        for (int i = 0; i < RUMBLE_DEVICES; i++)
            if (!s_sticks[i]) {
                s_sticks[i] = d;
                break;
            }
    }
    *out = d;
    return DI_OK_;
}

// The joysticks the game last enumerated (sdl_JoysticksChanged).
static SDL_JoystickID s_seen[16];
static int s_seenCount = -1;

static s32 __stdcall EnumDevices(Input* di, u32 type, s32(__stdcall* callback)(u8* instance, void* ref), void* ref, u32 flags)
{
    (void)di, (void)type, (void)flags;
    int n = 0;
    SDL_JoystickID* ids = SDL_GetJoysticks(&n);
    s_seenCount = n < 16 ? n : 16;
    for (int i = 0; i < s_seenCount; i++)
        s_seen[i] = ids[i];
    for (int i = 0; i < 3 * n; i++) {                        // pads first: the game takes the first one; the screen's last
        const SDL_JoystickID id = ids[i % n];
        if (i / n != (touch_IsVirtual(id) ? 2 : SDL_IsGamepad(id) ? 0 : 1))
            continue;
        DiDeviceInstance instance = {0};  // SDL's number stands in for the GUID
        instance.size = sizeof instance;
        memcpy(instance.guidInstance, &ids[i % n], sizeof ids[0]);
        if (!callback((u8*)&instance, ref))
            break;
    }
    SDL_free(ids);
    return DI_OK_;
}

int sdl_JoysticksChanged(void)
{
    if (s_seenCount < 0)   // not enumerated yet
        return 0;
    SDL_UpdateJoysticks();   // SDL finds the ones plugged in or out
    int n = 0;
    SDL_JoystickID* ids = SDL_GetJoysticks(&n);
    int changed = (n < 16 ? n : 16) != s_seenCount;
    for (int i = 0; !changed && i < s_seenCount; i++)
        changed = ids[i] != s_seen[i];
    SDL_free(ids);
    return changed;
}

static s32 __stdcall ReleaseInput(Input* di) { (void)di; return 0; }

void* sdl_JoystickInput(void)
{
    static void* vtbl[8] = {[2] = ReleaseInput, [3] = CreateDevice, [4] = EnumDevices};
    static Input input = {vtbl};
#ifdef _WIN32
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");   // SDL has no window here; the game reads the focus itself
#endif
    if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD))
        re_Log("input: no joysticks: %s", SDL_GetError());
#ifdef __ANDROID__
    touch_Attach();
#endif
    return &input;
}

#ifndef _WIN32
s32 WINAPI DirectInputCreateA(void* instance, u32 version, void** out, void* outer)
{
    (void)instance, (void)version, (void)outer;
    *out = sdl_JoystickInput();
    return DI_OK_;
}
#endif
