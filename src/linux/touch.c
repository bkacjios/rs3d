// Android: a gamepad on the screen, for playing without a real one. To the game it is a pad like any other (SDL's virtual
// joystick, sdl/input.c), so the pilot's bindings hold, and the names on the buttons are what these say.
// It is there outside the shell's menus while no real pad is connected, unless the joystick page turned it off. That page
// shows it too, while it waits for a new button or axis (touch_Wait).
#ifdef __ANDROID__
#include "linux.h"

#include <SDL3/SDL_system.h>
#include <jni.h>
#include <math.h>
#include <stdlib.h>

#include "gsys/input.h"
#include "linux/touch.h"
#include "main/actions.h"
#include "main/game.h"
#include "main/game_flags.h"
#include "pc/option_pages.h"
#include "re/globals.h"

typedef struct Control {
    float x, y, r;                 // in hundredths of the screen's height; x < 0: from the right edge
    int button, axis;              // SDL_GAMEPAD_*, or -1
    u16 bit;                       // the button in the pilot's bindings (gsys/input.h), 0: a fixed name
    const char* name;              // of the button itself
    int key;                       // for the joystick page: TOUCH_KEY_*
} Control;

#define BUTTON(b) SDL_GAMEPAD_BUTTON_##b, -1
#define TRIGGER(a) -1, SDL_GAMEPAD_AXIS_##a##_TRIGGER
// The joystick page, while it waits for a button, shows them with their own names; the missions with what they do.
static const Control s_pads[] = {
    {-19, 63, 11,   BUTTON(WEST), PAD_X, "X"},
    {-42, 73, 8,    BUTTON(EAST), PAD_B, "B"},
    {-41, 52, 8,    BUTTON(SOUTH), PAD_A, "A"},
    {-16, 38, 8.5f, TRIGGER(RIGHT), PAD_RT, "RT"},
    {-36, 32, 7.5f, TRIGGER(LEFT), PAD_LT, "LT"},
    {-23, 87, 7.5f, BUTTON(RIGHT_SHOULDER), PAD_RB, "RB"},
    {-60, 86, 6.5f, BUTTON(LEFT_SHOULDER), PAD_LB, "LB"},
    {-44, 91, 6.5f, BUTTON(NORTH), PAD_Y, "Y"},
    {13,  11, 6.5f, BUTTON(DPAD_RIGHT), PAD_RIGHT, "D-PAD\nRIGHT"},
    {28,  11, 6.5f, BUTTON(DPAD_LEFT), PAD_LEFT, "D-PAD\nLEFT"},
    {43,  11, 6.5f, BUTTON(DPAD_UP), PAD_UP, "D-PAD\nUP"},
    {58,  11, 6.5f, BUTTON(DPAD_DOWN), PAD_DOWN, "D-PAD\nDOWN"},
    {-10, 11, 6,    BUTTON(START), 0, "||"},                                      // missions
    {13,  32, 6.5f, -1, -1, 0, "CANCEL", TOUCH_KEY_CANCEL},                       // the joystick page
    {28,  32, 6.5f, -1, -1, 0, "NONE", TOUCH_KEY_NONE},
    {-19, 63, 11,   BUTTON(SOUTH), 0, "OK"},                                      // the game's other menus
    {-42, 75, 9,    BUTTON(EAST), 0, "BACK"},
};
enum { PADS = SDL_arraysize(s_pads), PAUSE = 12, CANCEL, NONE, OK, BACK, IMAGE_STICK = 2 * PADS, IMAGE_KNOB };
_Static_assert(IMAGE_KNOB < TOUCH_MAX_IMAGES && PADS + 2 <= TOUCH_MAX_QUADS, "room for them");
static const Control s_stick = {25, 66, 17, -1, -1, 0, "stick"}, s_knob = {0, 0, 7.5f, -1, -1, 0, "knob"};

// What a button does, by the pilot's bindings; the first one that fits.
static const struct { u8 action, speeder; const char* name; } s_actions[] = {
    {ACT_FIRE, 0, "FIRE"}, {ACT_SECONDARY, 0, "SECOND"}, {ACT_BOOST, 0, "BOOST"}, {ACT_AIRBRAKE_L, 1, "LEFT\nBRAKE"},
    {ACT_AIRBRAKE_R, 1, "RIGHT\nBRAKE"}, {ACT_BRAKE, 0, "BRAKE"}, {ACT_VIEW, 0, "ROLL"}, {ACT_FIRE_MODE, 0, "LINK"},
    {ACT_SPECIAL, 0, "SPECIAL"}, {ACT_NEXT_VIEW, 0, "CYCLE\nVIEW"}, {ACT_REAR_VIEW, 0, "DROP\nVIEW"}, {ACT_LOOK, 0, "ROTATE\nVIEW"},
    {ACT_VIEW_SLOT_5, 0, "COCKPIT"}, {ACT_VIEW_SLOT_1, 0, "CLOSE"}, {ACT_VIEW_SLOT_2, 0, "BEHIND"},
    {ACT_VIEW_LEFT, 0, "LOOK\nLEFT"}, {ACT_VIEW_RIGHT, 0, "LOOK\nRIGHT"}, {ACT_VIEW_FRONT, 0, "LOOK\nFRONT"},
    {ACT_VIEW_SLOT_9, 0, "LOOK\nBACK"}, {ACT_LOOK_YAW_PLUS, 0, "PAN"}, {ACT_LOOK_YAW_MINUS, 0, "PAN"},
    {ACT_LOOK_PITCH_MINUS, 0, "PAN"}, {ACT_LOOK_PITCH_PLUS, 0, "PAN"},
};

static const char* Action(const Control* c)      // NULL: nothing
{
    const int speeder = g_GameInfo.craft == CRAFT_SPEEDER;
    for (size_t i = 0; i < SDL_arraysize(s_actions); i++)
        if (g_Settings.bindings[0][s_actions[i].action] == c->bit && (speeder || !s_actions[i].speeder))
            return s_actions[i].name;
    if (c->axis >= 0 && !speeder && g_Settings.axes[0][2] == 3)                   // both are the z axis
        return c->bit == PAD_RT ? "THRUST" : "BRAKE";
    return NULL;
}

typedef enum { NOTHING, STICK, LOOK, PRESS } Use;
typedef struct Finger {
    SDL_FingerID id;
    Use use;
    float x, y, x0, y0;            // now, and where it went down
    const Control* on;             // PRESS
} Finger;

volatile int touch_inShell, touch_inMission;
volatile unsigned touch_menuFrame;
static Finger s_fingers[10];
static SDL_Mutex* s_lock;          // the fingers: the window's thread changes them, the renderer's draws them
static SDL_JoystickID s_id;
static SDL_Joystick* s_pad;
static volatile int s_waiting;     // the joystick page: 1 for a button, 2 for an axis
static volatile int s_key;
static float s_width = 200;        // of the screen, in hundredths of its height

void touch_Attach(void)
{
    if (s_id)
        return;
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
    d.name = "Touch screen";
    s_lock = SDL_CreateMutex();
    s_id = SDL_AttachVirtualJoystick(&d);
    s_pad = s_id ? SDL_OpenJoystick(s_id) : NULL;
    if (!s_pad) {
        re_Log("touch: no pad: %s", SDL_GetError());
        return;
    }
    SDL_SetJoystickVirtualAxis(s_pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    SDL_SetJoystickVirtualAxis(s_pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
}

int touch_IsVirtual(SDL_JoystickID id) { return id == s_id; }

static int RealPad(void)
{
    static Uint64 looked;
    static int real;
    const Uint64 now = SDL_GetTicks();
    if (looked && now - looked < 500)
        return real;
    looked = now;
    int n = 0, found = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    for (int i = 0; i < n; i++)
        found |= ids[i] != s_id;
    SDL_free(ids);
    return real = found;
}

static int s_enabled = -1;         // -1: not read yet

int touch_Enabled(void)
{
    DWORD v = 1;
    if (s_enabled < 0)
        s_enabled = !option_Load("ScreenControls", REG_DWORD, &v, sizeof v) || v != 0;
    return s_enabled;
}

void touch_Enable(int on)
{
    const DWORD v = on != 0;
    s_enabled = on != 0;
    option_Save("ScreenControls", REG_DWORD, &v, sizeof v);
}

void touch_Wait(int what)
{
    s_waiting = what;
    s_key = 0;
}

int touch_Key(void)
{
    const int key = s_key;
    s_key = 0;
    return key;
}

typedef enum { OFF, FLIGHT, MENU, PAGE_BUTTON, PAGE_AXIS } Mode;

static Mode Now(void)
{
    if (!s_pad || (touch_inShell && !s_waiting) || !touch_Enabled() || RealPad())
        return OFF;
    if (touch_inShell)
        return s_waiting == 2 ? PAGE_AXIS : PAGE_BUTTON;
    // g_InFrontend is for cutscenes. None of the three: black, the start or loading
    if (!g_InFrontend && !touch_inMission && GetTickCount() - touch_menuFrame > 500)
        return OFF;
    return !g_InFrontend && touch_inMission && (g_LoopMode == LOOPMODE_PLAY || g_LoopMode == LOOPMODE_DEATH) ? FLIGHT : MENU;
}

static const char* Name(Mode mode, int i)        // NULL: it is not there
{
    const Control* c = &s_pads[i];
    switch (mode) {
    case FLIGHT: return c->bit ? Action(c) : i == PAUSE ? c->name : NULL;
    case MENU: return i == OK || i == BACK ? c->name : NULL;
    case PAGE_BUTTON: return c->bit || c->key ? c->name : NULL;
    case PAGE_AXIS: return c->axis >= 0 || c->key || i == OK ? c->name : NULL;    // OK takes the axis moved last
    default: return NULL;
    }
}

static float Left(const Control* c) { return c->x < 0 ? s_width + c->x : c->x; }

static const Control* At(float x, float y)
{
    const Mode mode = Now();
    const Control* best = NULL;
    float least = 1.25f;                         // a little beside it counts too
    for (int i = 0; i < PADS; i++) {
        const Control* c = &s_pads[i];
        const float d = hypotf(x - Left(c), y - c->y) / c->r;
        if (d < least && Name(mode, i)) {
            least = d;
            best = c;
        }
    }
    return best;
}

static Sint16 Axis(float v) { return (Sint16)(SDL_clamp(v, -1.0f, 1.0f) * 32767); }

static void Send(void)
{
    float stick[2] = {0, 0}, look[2] = {0, 0};
    Uint32 buttons = 0, axes = 0;
    for (int i = 0; i < 10; i++) {
        const Finger* f = &s_fingers[i];
        if (f->use == STICK || f->use == LOOK) {
            float* a = f->use == STICK ? stick : look;
            a[0] = (f->x - f->x0) / s_stick.r;
            a[1] = (f->y - f->y0) / s_stick.r;
        } else if (f->use == PRESS && f->on) {
            if (f->on->button >= 0)
                buttons |= 1u << f->on->button;
            else if (f->on->axis >= 0)
                axes |= 1u << f->on->axis;
        }
    }
    SDL_SetJoystickVirtualAxis(s_pad, SDL_GAMEPAD_AXIS_LEFTX, Axis(stick[0]));
    SDL_SetJoystickVirtualAxis(s_pad, SDL_GAMEPAD_AXIS_LEFTY, Axis(stick[1]));
    SDL_SetJoystickVirtualAxis(s_pad, SDL_GAMEPAD_AXIS_RIGHTX, Axis(look[0]));
    SDL_SetJoystickVirtualAxis(s_pad, SDL_GAMEPAD_AXIS_RIGHTY, Axis(look[1]));
    for (int a = SDL_GAMEPAD_AXIS_LEFT_TRIGGER; a <= SDL_GAMEPAD_AXIS_RIGHT_TRIGGER; a++)
        SDL_SetJoystickVirtualAxis(s_pad, a, axes & 1u << a ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
    for (int b = 0; b <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT; b++)
        SDL_SetJoystickVirtualButton(s_pad, b, (buttons & 1u << b) != 0);
}

int touch_Event(const SDL_Event* e)
{
    if (e->type == SDL_EVENT_MOUSE_MOTION)       // SDL makes a mouse of the first finger: the shell's
        return e->motion.which == SDL_TOUCH_MOUSEID && Now();
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        return e->button.which == SDL_TOUCH_MOUSEID && Now();
    if (e->type < SDL_EVENT_FINGER_DOWN || e->type > SDL_EVENT_FINGER_CANCELED || !s_pad)
        return 0;
    Finger* f = NULL;
    for (int i = 0; i < 10 && !f; i++)
        if (s_fingers[i].use != NOTHING && s_fingers[i].id == e->tfinger.fingerID)
            f = &s_fingers[i];
    const float x = e->tfinger.x * s_width, y = e->tfinger.y * 100;
    SDL_LockMutex(s_lock);
    if (e->type == SDL_EVENT_FINGER_DOWN && !f && Now()) {
        for (int i = 0; i < 10 && !f; i++)
            if (s_fingers[i].use == NOTHING)
                f = &s_fingers[i];
        if (f) {
            int stick = 0;
            for (int i = 0; i < 10; i++)
                stick |= s_fingers[i].use == STICK;
            const Control* on = At(x, y);
            if (on && on->key)
                s_key = on->key;
            *f = (Finger){e->tfinger.fingerID, on || x > s_width * 0.6f ? PRESS : x < s_width * 0.42f && !stick ? STICK : LOOK, x, y, x, y, on};
        }
    } else if (f && e->type == SDL_EVENT_FINGER_MOTION) {
        f->x = x;
        f->y = y;
        if (f->use == PRESS)                     // a thumb slides from one button to the next
            f->on = At(x, y);
    } else if (f && e->type != SDL_EVENT_FINGER_DOWN) {
        f->use = NOTHING;
    }
    SDL_UnlockMutex(s_lock);
    Send();
    return 1;
}

// ---- drawing ----

static TouchQuad Quad(const Control* c, float x, float y, int image, const char* name, int h)
{
    const int size = (int)(c->r * 2 * (float)h / 100 + 0.5f);
    return (TouchQuad){(int)(x * (float)h / 100) - size / 2, (int)(y * (float)h / 100) - size / 2, size, image, name};
}

int touch_Quads(int w, int h, TouchQuad* out)
{
    int count = 0;
    s_width = 100.0f * (float)w / (float)h;
    const Mode mode = Now();
    if (!mode)
        return 0;
    SDL_LockMutex(s_lock);
    float x = s_stick.x, y = s_stick.y, dx = 0, dy = 0;
    for (int i = 0; i < 10; i++)
        if (s_fingers[i].use == STICK) {
            x = s_fingers[i].x0;
            y = s_fingers[i].y0;
            dx = s_fingers[i].x - x;
            dy = s_fingers[i].y - y;
            const float far = hypotf(dx, dy) / s_stick.r;
            if (far > 1) {
                dx /= far;
                dy /= far;
            }
        }
    out[count++] = Quad(&s_stick, x, y, IMAGE_STICK, s_stick.name, h);
    out[count++] = Quad(&s_knob, x + dx, y + dy, IMAGE_KNOB, s_knob.name, h);
    for (int i = 0; i < PADS; i++) {
        const Control* c = &s_pads[i];
        const char* name = Name(mode, i);
        if (!name)
            continue;
        int down = 0;
        for (int k = 0; k < 10; k++)
            down |= s_fingers[k].use == PRESS && s_fingers[k].on == c;
        out[count++] = Quad(c, Left(c), c->y, 2 * i + down, name, h);
    }
    SDL_UnlockMutex(s_lock);
    return count;
}

const void* touch_Image(const TouchQuad* q)
{
    const int size = q->size;
    int* pixels = calloc((size_t)size * (size_t)size, sizeof *pixels);
    JNIEnv* env = SDL_GetAndroidJNIEnv();
    if (!pixels || !env || (*env)->PushLocalFrame(env, 8) != 0)
        return pixels;
    const jobject app = SDL_GetAndroidActivity();
    const jmethodID draw = app ? (*env)->GetMethodID(env, (*env)->GetObjectClass(env, app), "drawControl", "(Ljava/lang/String;IZ)[I") : NULL;
    const jintArray drawn = draw ? (*env)->CallObjectMethod(env, app, draw, (*env)->NewStringUTF(env, q->name), (jint)size,
                                                            (jboolean)(q->image < IMAGE_STICK && q->image & 1)) : NULL;
    if (drawn && !(*env)->ExceptionCheck(env))
        (*env)->GetIntArrayRegion(env, drawn, 0, size * size, pixels);     // 0xAARRGGBB
    (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
    return pixels;
}
#endif
