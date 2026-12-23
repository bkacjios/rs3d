// Android: a gamepad on the screen (touch.c).
#pragma once
#include <SDL3/SDL.h>

extern volatile int touch_inShell;               // the menus of the shell, which take taps as a mouse (pc/pc_shell_fett.c)

int  touch_Enabled(void);                        // the joystick page's choice (pc/option_pages.c)
void touch_Enable(int on);
void touch_Attach(void);                         // adds the pad to SDL's
int  touch_IsVirtual(SDL_JoystickID id);
int  touch_Event(const SDL_Event* e);            // window thread; 1: the event is ours

// What there is to draw over a picture of w x h, back to front.
typedef struct TouchQuad { int x, y, size, image; } TouchQuad;
enum { TOUCH_MAX_QUADS = 20, TOUCH_MAX_IMAGES = 48 };
int  touch_Quads(int w, int h, TouchQuad* out);
const void* touch_Image(int image, int size);    // size x size BGRA8, for free()
