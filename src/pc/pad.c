// Default controls for pads such as the Steam Deck's (RE_ENHANCEMENTS, not original code). The original's defaults are for a
// flight stick with buttons in no particular order. These follow Luke's layout of the N64 pad: its A (thrust) on the pad's A,
// its B (fire) on X beside it, Z and R (the snowspeeder's left and right air brake) on the triggers, its C buttons
// on B, Y and the right stick, its D-pad views on the D-pad. The triggers are also the analog brake and thrust of the
// other craft.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/input.h"
#include "main/game.h"
#include <string.h>
RE_VAR(0x006034C0, const u16*[6], g_OptDeviceLists);
RE_VAR(0x006034A8, const u16*[6], g_OptAxisLists);
RE_VAR(0x00603490, const u16*[6], g_OptBindingLists);

#ifdef RE_ENHANCEMENTS

static const u16 s_bindings[34] = {
    [0x00] = PAD_START,    // pause
    [0x04] = PAD_RIGHT,    // cockpit
    [0x05] = PAD_LEFT,     // close behind
    [0x06] = PAD_UP,       // behind
    [0x07] = PAD_UP,       // up and down in the pause menu
    [0x08] = PAD_DOWN,
    [0x0a] = PAD_LT,       // snowspeeder: left air brake (other craft: the trigger brakes on the axis)
    [0x0b] = PAD_RT,       // snowspeeder: right air brake (other craft: the trigger is thrust on the axis)
    [0x0c] = PAD_A,        // boost
    [0x0d] = PAD_X,        // primary weapon
    [0x0e] = PAD_B,        // secondary weapon, tow cable
    [0x0f] = PAD_LB,       // link weapons
    [0x10] = PAD_RB,       // roll
    [0x11] = PAD_Y,        // special: S-foils
    [0x1d] = PAD_RSTICK,   // look back
};
// Earlier layouts, which pilots may have saved: they count as untouched too.
static const u16 s_bindingsV1[34] = {   // b7731e7a
    [0x00] = PAD_START, [0x01] = PAD_LB, [0x02] = PAD_BACK, [0x04] = PAD_UP, [0x05] = PAD_LEFT, [0x06] = PAD_RIGHT,
    [0x07] = PAD_UP, [0x08] = PAD_DOWN, [0x0c] = PAD_LSTICK, [0x0d] = PAD_A, [0x0e] = PAD_B, [0x0f] = PAD_Y,
    [0x10] = PAD_RB, [0x11] = PAD_X, [0x1d] = PAD_DOWN,
};
static const u16 s_bindingsV2[34] = {   // eff1fc44
    [0x00] = PAD_START, [0x01] = PAD_UP, [0x02] = PAD_RIGHT, [0x04] = PAD_LEFT, [0x07] = PAD_UP, [0x08] = PAD_DOWN,
    [0x09] = PAD_LB, [0x0c] = PAD_RB, [0x0d] = PAD_A, [0x0e] = PAD_B, [0x0f] = PAD_Y, [0x10] = PAD_LSTICK,
    [0x11] = PAD_X, [0x1d] = PAD_DOWN,
};
static const u16 s_bindingsV3[34] = {   // c3cc9e1d: fire on B, secondary on X
    [0x00] = PAD_START, [0x04] = PAD_RIGHT, [0x05] = PAD_LEFT, [0x06] = PAD_UP, [0x07] = PAD_UP, [0x08] = PAD_DOWN,
    [0x0a] = PAD_LT, [0x0b] = PAD_RT, [0x0c] = PAD_A, [0x0d] = PAD_B, [0x0e] = PAD_X, [0x0f] = PAD_LB,
    [0x10] = PAD_RB, [0x11] = PAD_Y, [0x1d] = PAD_RSTICK,
};
// pitch, turn, thrust and brake, camera up and down, camera left and right
static const u16 s_axes[5] = {2, 1, 3, 5, 4};

int pad_IsSelected(void)
{
    const GsysJoystickInfo* joy = &g_InputDevices.joysticks[g_SelectedJoystick];
    return joy->present && joy->subType == 2 && (joy->axisMask & (JOYAXISF_X | JOYAXISF_Y | JOYAXISF_Z | JOYAXISF_RX | JOYAXISF_RY | JOYAXISF_RZ)) ==
               (JOYAXISF_X | JOYAXISF_Y | JOYAXISF_Z | JOYAXISF_RX | JOYAXISF_RY) && joy->buttons >= 10 && joy->povs != 0;
}

u16 pad_DefaultBinding(s32 action) { return s_bindings[action]; }
u16 pad_DefaultAxis(s32 function) { return s_axes[function]; }

static int Same(const ProfileSettings* s, const u16* bindings, const u16* axes)
{
    return memcmp(s->bindings[0], bindings, sizeof s->bindings[0]) == 0 && memcmp(s->axes[0], axes, sizeof s->axes[0]) == 0;
}

// A pilot who never changed the joystick's controls gets those of the pad: they are the original's defaults, or nothing if
// the pilot was made without a joystick. The file changes only when the game saves it.
void pad_UpdateUntouched(ProfileSettings* s)
{
    static const u16 none[34];
    if (!pad_IsSelected())
        return;
    const u16* buttons = g_OptBindingLists[0];      // the original's defaults (game_settings.c)
    const u16* axes = g_OptAxisLists[0];
    if (memcmp(s->bindings[0], none, sizeof none) == 0 && memcmp(s->axes[0], none, sizeof s->axes[0]) == 0) {
        memcpy(s->deviceOptions[0], g_OptDeviceLists[0], sizeof s->deviceOptions[0]);
    } else if (!Same(s, buttons, axes) && !Same(s, s_bindingsV1, s_axes) && !Same(s, s_bindingsV2, s_axes) &&
               !Same(s, s_bindingsV3, s_axes)) {
        return;
    }
    memcpy(s->bindings[0], s_bindings, sizeof s_bindings);
    memcpy(s->axes[0], s_axes, sizeof s_axes);
}
#endif
