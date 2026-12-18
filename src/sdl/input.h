// RE_SDL: joysticks and pads over SDL, as DirectInput shows them (sdl/input.c).
#pragma once

// An IDirectInput with EnumDevices and CreateDevice for joysticks and pads, as many times as asked for.
void* sdl_JoystickInput(void);
int sdl_JoysticksChanged(void);   // a joystick or pad plugged in or out since the game enumerated them

// Rumble on every pad and joystick the game opened: each motor 0..65535, for ms (sdl/input.c).
void sdl_RumbleAll(unsigned short low, unsigned short high, unsigned ms);

// The game's force feedback effects (gsys/cifr.c's FF_*) as rumble (sdl/rumble.c). Update mixes what plays and sends it:
// each time the game polls its sticks.
unsigned char sdl_FFPlay(unsigned id, int gain, int durationMs);
void sdl_FFStop(unsigned id);
void sdl_FFStopAll(void);
void sdl_FFLevel(unsigned id, int level);
void sdl_FFUpdate(void);
