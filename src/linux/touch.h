// Android: a gamepad on the screen (touch.c).
#pragma once
#include <SDL3/SDL.h>

extern volatile int touch_inMission;             // its frame loop runs (main/GameLoop.c)
extern volatile unsigned touch_menuFrame;        // GetTickCount of the last frame of the hangar, level select, results... (main_frontend.c)
extern volatile int touch_inShell;               // the menus of the shell, which take taps as a mouse (pc/pc_shell_fett.c)

int  touch_Enabled(void);                        // the joystick page's choice (pc/option_pages.c)
void touch_Enable(int on);
void touch_Wait(int what);                       // the joystick page waits for 1 a button, 2 an axis, 0 nothing
enum { TOUCH_KEY_CANCEL = 1, TOUCH_KEY_NONE = 2 };
int  touch_Key(void);                            // which of these was touched since the last time; 0: none
void touch_Attach(void);                         // adds the pad to SDL's
int  touch_IsVirtual(SDL_JoystickID id);
int  touch_Event(const SDL_Event* e);            // window thread; 1: the event is ours

// What there is to draw over a picture of w x h, back to front.
typedef struct TouchQuad { int x, y, size, image; const char* name; } TouchQuad;   // image: its place in a cache
enum { TOUCH_MAX_QUADS = 24, TOUCH_MAX_IMAGES = 48 };
int  touch_Quads(int w, int h, TouchQuad* out);
const void* touch_Image(const TouchQuad* q);     // size x size BGRA8, for free()
