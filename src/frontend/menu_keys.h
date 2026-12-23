// Menu key bits: g_MenuKeys / g_MenuKeysPrev, Input_GetMenuKeys, Input_ReadPlayer (queue.c).
// The low 16 bits are the buttons of the N64 pad; the PC's devices give confirm, cancel, space and the direction bits.
#pragma once

#define MENUKEY_SPACE       0x000001u   // space bar (N64: C right)
#define MENUKEYS_C          0x00000fu   // the N64's four C buttons
#define MENUKEY_PAD_RIGHT   0x000100u   // 0x100..0x800: D-pad
#define MENUKEY_PAD_LEFT    0x000200u
#define MENUKEY_PAD_DOWN    0x000400u
#define MENUKEY_PAD_UP      0x000800u
#define MENUKEY_START       0x001000u
#define MENUKEY_Z           0x002000u   // N64 Z trigger
#define MENUKEY_CANCEL      0x004000u   // escape, right mouse button (N64: B)
#define MENUKEY_CONFIRM     0x008000u   // enter, left mouse button (N64: A)
#define MENUKEY_DOWN        0x100000u   // 0x100000..0x800000: arrow keys, stick and mouse movement
#define MENUKEY_UP          0x200000u
#define MENUKEY_RIGHT       0x400000u
#define MENUKEY_LEFT        0x800000u

// the combinations the menus test
#define MENUKEYS_DOWN       (MENUKEY_DOWN | MENUKEY_PAD_DOWN)
#define MENUKEYS_UP         (MENUKEY_UP | MENUKEY_PAD_UP)
#define MENUKEYS_RIGHT      (MENUKEY_RIGHT | MENUKEY_PAD_RIGHT)
#define MENUKEYS_LEFT       (MENUKEY_LEFT | MENUKEY_PAD_LEFT)
#define MENUKEYS_SELECT     (MENUKEY_CONFIRM | MENUKEY_START)
#define MENUKEYS_SKIP       (MENUKEYS_SELECT | MENUKEY_CANCEL)   // any of the three leaves the screen
