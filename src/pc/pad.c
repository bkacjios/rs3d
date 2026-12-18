// Default controls for pads such as the Steam Deck's (RE_ENHANCEMENTS, not original code). The original's defaults are for a
// flight stick with buttons in no particular order. These keep the actions of the N64 pad, A and B for the weapons included,
// and give the rest to what its pad did not have: triggers, a second stick and a D-pad.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/input.h"
#include "main/game.h"
#include <string.h>

#ifdef RE_ENHANCEMENTS
#define g_InputDevices     RE_GLOBAL(0x00704280, GsysInputDevices)
#define g_SelectedJoystick RE_GLOBAL(0x0064AED4, u8)

static const u16 s_bindings[34] = {
    [0x00] = PAD_START,    // pause
    [0x01] = PAD_UP,       // next camera
    [0x02] = PAD_RIGHT,    // drop camera
    [0x04] = PAD_LEFT,     // cockpit
    [0x07] = PAD_UP,       // up and down in the pause menu
    [0x08] = PAD_DOWN,
    [0x09] = PAD_LB,       // full brake, besides the trigger
    [0x0c] = PAD_RB,       // boost, besides the trigger
    [0x0d] = PAD_A,        // primary weapon
    [0x0e] = PAD_B,        // secondary weapon
    [0x0f] = PAD_Y,        // link weapons
    [0x10] = PAD_LSTICK,   // roll
    [0x11] = PAD_X,        // special: S-foils
    [0x1d] = PAD_DOWN,     // look back
};
// The first layout (b7731e7a), which pilots may have saved: it counts as untouched too.
static const u16 s_bindingsV1[34] = {
    [0x00] = PAD_START, [0x01] = PAD_LB, [0x02] = PAD_BACK, [0x04] = PAD_UP, [0x05] = PAD_LEFT, [0x06] = PAD_RIGHT,
    [0x07] = PAD_UP, [0x08] = PAD_DOWN, [0x0c] = PAD_LSTICK, [0x0d] = PAD_A, [0x0e] = PAD_B, [0x0f] = PAD_Y,
    [0x10] = PAD_RB, [0x11] = PAD_X, [0x1d] = PAD_DOWN,
};
// pitch, turn, thrust and brake, camera up and down, camera left and right
static const u16 s_axes[5] = {2, 1, 3, 5, 4};

int pad_IsSelected(void)
{
    const GsysJoystickInfo* joy = &g_InputDevices.joysticks[g_SelectedJoystick];
    return joy->present && joy->subType == 2 && (joy->axisMask & 0x3f) == 0x1f && joy->buttons >= 10 && joy->povs != 0;
}

u16 pad_DefaultBinding(s32 action) { return s_bindings[action]; }
u16 pad_DefaultAxis(s32 function) { return s_axes[function]; }

// A pilot who never changed the joystick's controls gets those of the pad: they are the original's defaults, or nothing if
// the pilot was made without a joystick. The file changes only when the game saves it.
void pad_UpdateUntouched(ProfileSettings* s)
{
    static const u16 none[34];
    if (!pad_IsSelected())
        return;
    const u16* buttons = RE_GLOBAL(0x00603490, const u16*);      // the original's defaults (game_settings.c)
    const u16* axes = RE_GLOBAL(0x006034A8, const u16*);
    if (memcmp(s->bindings[0], none, sizeof none) == 0 && memcmp(s->axes[0], none, sizeof s->axes[0]) == 0) {
        memcpy(s->deviceOptions[0], RE_GLOBAL(0x006034C0, const u16*), sizeof s->deviceOptions[0]);
    } else if ((memcmp(s->bindings[0], buttons, sizeof s->bindings[0]) != 0 ||
                memcmp(s->axes[0], axes, sizeof s->axes[0]) != 0) &&
               (memcmp(s->bindings[0], s_bindingsV1, sizeof s_bindingsV1) != 0 ||
                memcmp(s->axes[0], s_axes, sizeof s_axes) != 0)) {
        return;
    }
    memcpy(s->bindings[0], s_bindings, sizeof s_bindings);
    memcpy(s->axes[0], s_axes, sizeof s_axes);
}
#endif
