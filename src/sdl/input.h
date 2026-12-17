// RE_SDL: joysticks and pads over SDL, as DirectInput shows them (sdl/input.c).
#pragma once

// An IDirectInput with EnumDevices and CreateDevice for joysticks and pads, as many times as asked for.
void* sdl_JoystickInput(void);
