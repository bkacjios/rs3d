// Android: a gamepad on the screen, for playing without a real one. To the game it is a pad like any other (SDL's virtual
// joystick, sdl/input.c), so the pilot's bindings hold; the names on the buttons are those of the default ones (pc/pad.c).
// It is there outside the shell's menus while no real pad is connected, unless the joystick page turned it off.
#ifdef __ANDROID__
#include "linux.h"

#include <SDL3/SDL_system.h>
#include <jni.h>
#include <math.h>
#include <stdlib.h>

#include "linux/touch.h"
#include "main/game.h"
#include "main/game_flags.h"
#include "pc/option_pages.h"
#include "re/globals.h"

typedef struct Control {
    const char* name;              // what tools/android/java/.../GameActivity.java draws
    float x, y, r;                 // in hundredths of the screen's height; x < 0: from the right edge
    int button, axis;              // SDL_GAMEPAD_*, or -1
} Control;

#define BUTTON(b) SDL_GAMEPAD_BUTTON_##b, -1
#define TRIGGER(a) -1, SDL_GAMEPAD_AXIS_##a##_TRIGGER
static const Control s_flight[] = {
    {"FIRE",    -19, 63, 11,   BUTTON(WEST)},
    {"SECOND",  -42, 73, 8,    BUTTON(EAST)},
    {"BOOST",   -41, 52, 8,    BUTTON(SOUTH)},
    {"THRUST",  -16, 38, 8.5f, TRIGGER(RIGHT)},
    {"BRAKE",   -36, 32, 7.5f, TRIGGER(LEFT)},
    {"ROLL",    -23, 87, 7.5f, BUTTON(RIGHT_SHOULDER)},
    {"LINK",    -60, 86, 6.5f, BUTTON(LEFT_SHOULDER)},
    {"SPECIAL", -44, 91, 6.5f, BUTTON(NORTH)},
    {"||",      -10, 11, 6,    BUTTON(START)},
    {"COCKPIT", 13,  11, 6.5f, BUTTON(DPAD_RIGHT)},
    {"CLOSE",   28,  11, 6.5f, BUTTON(DPAD_LEFT)},
    {"BEHIND",  43,  11, 6.5f, BUTTON(DPAD_UP)},
};
static const Control s_menu[] = {
    {"OK",      -19, 63, 11,   BUTTON(SOUTH)},
    {"BACK",    -42, 75, 9,    BUTTON(EAST)},
};
enum { FLIGHT = SDL_arraysize(s_flight), MENU = SDL_arraysize(s_menu), IMAGE_STICK = 2 * (FLIGHT + MENU), IMAGE_KNOB };
_Static_assert(IMAGE_KNOB < TOUCH_MAX_IMAGES && FLIGHT + 2 <= TOUCH_MAX_QUADS, "room for them");
static const Control s_stick = {"stick", 25, 66, 17, -1, -1}, s_knob = {"knob", 0, 0, 7.5f, -1, -1};

typedef enum { NOTHING, STICK, LOOK, PRESS } Use;
typedef struct Finger {
    SDL_FingerID id;
    Use use;
    float x, y, x0, y0;            // now, and where it went down
    const Control* on;             // PRESS
} Finger;

volatile int touch_inShell;
static Finger s_fingers[10];
static SDL_Mutex* s_lock;          // the fingers: the window's thread changes them, the renderer's draws them
static SDL_JoystickID s_id;
static SDL_Joystick* s_pad;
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

static const Control* Layout(int* count)         // NULL: not now
{
    *count = 0;
    if (!s_pad || touch_inShell || !touch_Enabled() || RealPad())
        return NULL;
    const int flying = !g_InFrontend && (g_LoopMode == LOOPMODE_PLAY || g_LoopMode == LOOPMODE_DEATH);
    *count = flying ? FLIGHT : MENU;
    return flying ? s_flight : s_menu;
}

static float Left(const Control* c) { return c->x < 0 ? s_width + c->x : c->x; }

static const Control* At(float x, float y)
{
    int n;
    const Control* c = Layout(&n), * best = NULL;
    float least = 1.25f;                         // a little beside it counts too
    for (int i = 0; i < n; i++) {
        const float d = hypotf(x - Left(&c[i]), y - c[i].y) / c[i].r;
        if (d < least) {
            least = d;
            best = &c[i];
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
            else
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
    int n;
    if (e->type == SDL_EVENT_MOUSE_MOTION)       // SDL makes a mouse of the first finger: the shell's
        return e->motion.which == SDL_TOUCH_MOUSEID && Layout(&n);
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        return e->button.which == SDL_TOUCH_MOUSEID && Layout(&n);
    if (e->type < SDL_EVENT_FINGER_DOWN || e->type > SDL_EVENT_FINGER_CANCELED || !s_pad)
        return 0;
    Finger* f = NULL;
    for (int i = 0; i < 10 && !f; i++)
        if (s_fingers[i].use != NOTHING && s_fingers[i].id == e->tfinger.fingerID)
            f = &s_fingers[i];
    const float x = e->tfinger.x * s_width, y = e->tfinger.y * 100;
    SDL_LockMutex(s_lock);
    if (e->type == SDL_EVENT_FINGER_DOWN && !f && Layout(&n)) {
        for (int i = 0; i < 10 && !f; i++)
            if (s_fingers[i].use == NOTHING)
                f = &s_fingers[i];
        if (f) {
            int stick = 0;
            for (int i = 0; i < 10; i++)
                stick |= s_fingers[i].use == STICK;
            const Control* on = At(x, y);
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

static TouchQuad Quad(const Control* c, float x, float y, int image, int h)
{
    const int size = (int)(c->r * 2 * (float)h / 100 + 0.5f);
    return (TouchQuad){(int)(x * (float)h / 100) - size / 2, (int)(y * (float)h / 100) - size / 2, size, image};
}

int touch_Quads(int w, int h, TouchQuad* out)
{
    int n, count = 0;
    s_width = 100.0f * (float)w / (float)h;
    const Control* c = Layout(&n);
    if (!c)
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
    out[count++] = Quad(&s_stick, x, y, IMAGE_STICK, h);
    out[count++] = Quad(&s_knob, x + dx, y + dy, IMAGE_KNOB, h);
    for (int i = 0; i < n; i++) {
        int down = 0;
        for (int k = 0; k < 10; k++)
            down |= s_fingers[k].use == PRESS && s_fingers[k].on == &c[i];
        out[count++] = Quad(&c[i], Left(&c[i]), c[i].y, 2 * ((c == s_menu ? FLIGHT : 0) + i) + down, h);
    }
    SDL_UnlockMutex(s_lock);
    return count;
}

const void* touch_Image(int image, int size)
{
    const Control* c = image == IMAGE_STICK ? &s_stick : image == IMAGE_KNOB ? &s_knob :
                       image / 2 < FLIGHT ? &s_flight[image / 2] : &s_menu[image / 2 - FLIGHT];
    int* pixels = calloc((size_t)size * (size_t)size, sizeof *pixels);
    JNIEnv* env = SDL_GetAndroidJNIEnv();
    if (!pixels || !env || (*env)->PushLocalFrame(env, 8) != 0)
        return pixels;
    const jobject app = SDL_GetAndroidActivity();
    const jmethodID draw = app ? (*env)->GetMethodID(env, (*env)->GetObjectClass(env, app), "drawControl", "(Ljava/lang/String;IZ)[I") : NULL;
    const jintArray drawn = draw ? (*env)->CallObjectMethod(env, app, draw, (*env)->NewStringUTF(env, c->name), (jint)size,
                                                            (jboolean)(image < IMAGE_STICK && image & 1)) : NULL;
    if (drawn && !(*env)->ExceptionCheck(env))
        (*env)->GetIntArrayRegion(env, drawn, 0, size * size, pixels);     // 0xAARRGGBB
    (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
    return pixels;
}
#endif
