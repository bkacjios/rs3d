// Native Linux build: the part of DirectInput that gsys/gsys_input_di.c uses. The keyboard and the mouse come from the
// window's events (window.c), joysticks and pads from SDL. No force feedback.
#include "linux.h"

#include <SDL3/SDL.h>

// The data formats only have to be told apart from each other; the game passes their addresses on.
const char c_dfDIMouse[1], c_dfDIKeyboard[1], c_dfDIJoystick[1];

enum { DI_OK_ = 0, DI_FAIL = (s32)0x80004005 };
typedef enum { MOUSE, KEYBOARD, JOYSTICK } Kind;

typedef struct Device {
    void** vtbl;
    LONG refs;
    Kind kind;
    SDL_Joystick* joystick;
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

static s32 __stdcall Release(Device* d)
{
    const LONG n = InterlockedDecrement(&d->refs);
    if (n == 0) {
        if (d->joystick)
            SDL_CloseJoystick(d->joystick);
        free(d);
    }
    return n;
}

static int Axes(const Device* d)
{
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
        caps[4] = (u32)SDL_GetNumJoystickButtons(d->joystick);
        caps[5] = (u32)SDL_GetNumJoystickHats(d->joystick);
    }
    return DI_OK_;
}

static s32 __stdcall GetDeviceInfo(Device* d, u8* info)      // DIDEVICEINSTANCEA
{
    const u32 size = *(u32*)info;
    memset(info, 0, size);
    *(u32*)info = size;
    u32 type = d->kind == MOUSE ? 0x202 : 0x403;             // traditional mouse, enhanced keyboard
    const char* name = d->kind == MOUSE ? "Mouse" : "Keyboard";
    if (d->kind == JOYSTICK) {
        const SDL_JoystickType t = SDL_GetJoystickType(d->joystick);
        type = t == SDL_JOYSTICK_TYPE_GAMEPAD ? 0x404 : t == SDL_JOYSTICK_TYPE_WHEEL ? 0x604 :
               t == SDL_JOYSTICK_TYPE_FLIGHT_STICK ? 0x304 : 0x204;
        name = SDL_GetJoystickName(d->joystick);
    }
    *(u32*)(info + 0x24) = type;
    snprintf((char*)info + 0x28, 260, "%s", name ? name : "Joystick");
    snprintf((char*)info + 0x12c, 260, "%s", name ? name : "Joystick");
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
static s32 __stdcall Ok1(Device* d, u32 a) { (void)d, (void)a; return DI_OK_; }    // SetDataFormat
static s32 __stdcall Ok2(Device* d, u32 a, u32 b) { (void)d, (void)a, (void)b; return DI_OK_; }   // SetCooperativeLevel
static s32 __stdcall EnumObjects(Device* d, u32 callback, u32 ref, u32 flags)
{
    (void)d, (void)callback, (void)ref, (void)flags;
    return DI_FAIL;                // only asked for to set up force feedback
}

static s32 __stdcall Poll(Device* d)
{
    (void)d;
    SDL_UpdateJoysticks();
    return DI_OK_;
}

static s32 AxisValue(const Device* d, int i)
{
    const s32 v = i < Axes(d) ? SDL_GetJoystickAxis(d->joystick, i) : 0;       // -32768..32767
    const s32 dead = (s32)((s64)32768 * d->dead[i] / 10000), mid = (d->min[i] + d->max[i]) / 2;
    if (v > dead)
        return mid + (s32)((s64)(v - dead) * (d->max[i] - mid) / (32767 - dead));
    if (v < -dead)
        return mid - (s32)((s64)(-v - dead) * (mid - d->min[i]) / (32768 - dead));
    return mid;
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
        struct { s32 x, y, z; u8 buttons[4]; }* m = out;
        linux_TakeMouse(&m->x, &m->y, &m->z);
        for (int i = 0; i < 4; i++)
            m->buttons[i] = linux_mouseButtons[i];
    } else if (d->kind == KEYBOARD) {
        for (u32 i = 0; i < 256 && i < size; i++)
            ((u8*)out)[i] = linux_keys[i];
    } else {
        struct { s32 axis[6], slider[2]; u32 pov[4]; u8 buttons[32]; }* j = out;
        if (!SDL_JoystickConnected(d->joystick))
            return DI_FAIL;
        for (int i = 0; i < 6; i++)
            j->axis[i] = AxisValue(d, i);
        for (int i = 0; i < 4; i++)
            j->pov[i] = i < SDL_GetNumJoystickHats(d->joystick) ? HatAngle(SDL_GetJoystickHat(d->joystick, i)) : 0xffffffffu;
        for (int i = 0; i < 32 && i < SDL_GetNumJoystickButtons(d->joystick); i++)
            j->buttons[i] = SDL_GetJoystickButton(d->joystick, i) ? 0x80 : 0;
    }
    return DI_OK_;
}

static void* s_deviceVtbl[27] = {
    [0] = QueryInterface, [1] = AddRef, [2] = Release, [3] = GetCapabilities, [6] = SetProperty, [7] = Ok0, [8] = Ok0,
    [9] = GetDeviceState, [11] = Ok1, [13] = Ok2, [15] = GetDeviceInfo, [19] = EnumObjects, [25] = Poll,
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
        d->joystick = SDL_OpenJoystick(guid[0]);
        if (!d->joystick) {
            free(d);
            return DI_FAIL;
        }
    }
    *out = d;
    return DI_OK_;
}

static s32 __stdcall EnumDevices(Input* di, u32 type, s32(__stdcall* callback)(u8* instance, void* ref), void* ref, u32 flags)
{
    (void)di, (void)type, (void)flags;
    int n = 0;
    SDL_JoystickID* ids = SDL_GetJoysticks(&n);
    for (int i = 0; i < n; i++) {
        u8 instance[0x23c] = {0};  // DIDEVICEINSTANCEA; SDL's number stands in for the GUID
        *(u32*)instance = sizeof instance;
        *(u32*)(instance + 4) = ids[i];
        if (!callback(instance, ref))
            break;
    }
    SDL_free(ids);
    return DI_OK_;
}

static s32 __stdcall ReleaseInput(Input* di) { (void)di; return 0; }

s32 WINAPI DirectInputCreateA(void* instance, u32 version, void** out, void* outer)
{
    (void)instance, (void)version, (void)outer;
    static void* vtbl[8] = {[2] = ReleaseInput, [3] = CreateDevice, [4] = EnumDevices};
    static Input input = {vtbl};
    if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK))
        re_Log("input: no joysticks: %s", SDL_GetError());
    *out = &input;
    return DI_OK_;
}
