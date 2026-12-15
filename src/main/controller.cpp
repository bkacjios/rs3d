// src/main/controller.c (platform): virtual controller, the leaf query functions.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
//
// Input sets (first index of the binding tables): 0 joystick buttons,
// 1 mouse buttons, 2..4 keyboard scan codes (three keys per action).
// 34 actions per set.
#include "re/hook.h"
#include "platform/base.h"
#include "platform/input.h"

typedef u16 CtrlBindRow[34];
typedef f32 CtrlTimeRow[34];

#define g_CtrlJoystickEnabled RE_GLOBAL(0x005F7FC8, u8)
#define g_CtrlMouseEnabled    RE_GLOBAL(0x005F7FCC, u8)
#define g_CtrlKeyboardEnabled RE_GLOBAL(0x005F7FD0, u8)
#define g_CtrlLatchJoy        RE_GLOBAL(0x00706C68, u16)   // actions masked until released
#define g_CtrlLatchMouse      RE_GLOBAL(0x00706C6A, u16)
#define g_CtrlJoyAxisMap      RE_ARRAY(0x00706C80, u16)    // 1 x, 2 y, 3 z, 4 rx, 5 ry, 6 rz, 7 pov
#define g_CtrlMouseAxisMap    RE_ARRAY(0x00706C8A, u16)    // 1 dx, 2 dy, 3 dz
#define g_CtrlBindings        RE_ARRAY(0x00706CA0, CtrlBindRow)
#define g_CtrlKeyLatch        RE_ARRAY(0x00706E00, u16)
#define g_CtrlHeldTime        RE_ARRAY(0x00706E60, CtrlTimeRow)
#define g_CtrlPrevJoystick    RE_ARRAY(0x00707120, GsysJoystickState)
#define g_MouseState          RE_GLOBAL(0x007041F0, GsysMouseState)
#define g_JoystickStates      RE_ARRAY(0x007048C0, GsysJoystickState)
#define g_KeyboardState       RE_GLOBAL(0x00704980, GsysKeyboardState)
#define g_SelectedJoystick    RE_GLOBAL(0x0064AED4, u8)

// Library assertion reporter (message, file, line).
RE_FUNC(0x0059DCF0, void, __cdecl, Assert_Fail, (const char* expr, const char* file, int line));

// 0046829c: index of the lowest set bit of a 16 bit button mask. When the low
// byte is empty the search runs from bit 15 downward (so it finds the highest
// bit of the upper byte). Asserts when the mask is 0.
s32 __cdecl Ctrl_ButtonBitIndex(u32 mask)
{
    if ((mask & 0xffff) == 0)
        Assert_Fail(reinterpret_cast<const char*>(0x005F829C),   // "(button & 0xffff) != 0"
                    reinterpret_cast<const char*>(0x005F826C),   // ...RoguePC\src\main\controller.c
                    0x58c);
    s32 bit;
    if ((mask & 0xff) == 0) {
        bit = 15;
        while ((mask & 0x8000) == 0) {
            bit--;
            mask = (u16)(mask << 1);
        }
    } else {
        bit = 0;
        for (; (mask & 1) == 0; mask = (mask >> 1) & 0x7fff)
            bit++;
    }
    return bit;
}
RE_HOOK(0x0046829C, Ctrl_ButtonBitIndex);

// POV direction as virtual buttons. The POV angle is in
// hundredths of a degree: up 0x1000, right 0x2000, down 0x4000, left 0x8000.
// 0 when centred or the joystick is disabled.
// Quirk kept: an angle >= 3600 other than 0xffff is returned unchanged.
// 0046893f
u16 __cdecl Ctrl_GetPovButtons()
{
    u16 pov = 0;
    if (g_CtrlJoystickEnabled != 0 && g_JoystickStates[0].valid == 1) {
        pov = (u16)g_JoystickStates[g_SelectedJoystick].pov[0];
        if (pov == 0xffff) {
            pov = 0;
        } else if (pov < 0x1c2 || (pov > 0xc4d && pov < 0xe11)) {
            pov = 0x1000;
        } else if (pov < 0x1c2 || pov > 0x545) {
            if (pov < 0x546 || pov > 0x8c9) {
                if (pov > 0x8c9 && pov < 0xc4e)
                    pov = 0x8000;
            } else {
                pov = 0x4000;
            }
        } else {
            pov = 0x2000;
        }
    }
    return pov;
}
RE_HOOK(0x0046893F, Ctrl_GetPovButtons);

// 004688ec: joystick button down now, or a POV direction newly pressed
// (not set in the previous frame's state of that device).
s32 __cdecl Ctrl_IsJoyButtonPressed(s32 device, u32 mask)
{
    if ((g_JoystickStates[g_SelectedJoystick].buttons & mask) == 0) {
        u16 pov = Ctrl_GetPovButtons();
        if ((pov & mask & ~g_CtrlPrevJoystick[device].buttons) == 0)
            return 0;
    }
    return 1;
}
RE_HOOK(0x004688EC, Ctrl_IsJoyButtonPressed);

// 0046833e: device >= 0: joystick (edge), mouse and keyboard are all checked;
// -1: mouse only; -2: keyboard only.
s32 __cdecl Ctrl_IsActionDown(s32 device, s32 action)
{
    if (device >= 0 && g_CtrlJoystickEnabled != 0 &&
        Ctrl_IsJoyButtonPressed(device, g_CtrlBindings[0][action]) != 0)
        return 1;
    if ((device < 0 && device != -1) ||
        g_CtrlMouseEnabled == 0 ||
        ((u16)g_MouseState.buttons & g_CtrlBindings[1][action]) == 0) {
        if ((device >= 0 || device == -2) && g_CtrlKeyboardEnabled != 0) {
            for (int set = 0; set < 3; set++) {
                if (g_KeyboardState.keys[g_CtrlBindings[set + 2][action]] != 0)
                    return 1;
            }
        }
        return 0;
    }
    return 1;
}
RE_HOOK(0x0046833E, Ctrl_IsActionDown);

// 0046841c: longest time the action was held on any enabled device.
// Quirk kept: the keyboard branch tests `action != 0`, not the binding.
f32 __cdecl Ctrl_GetActionHeldTime(s32 unused, s32 action)
{
    (void)unused;
    f32 joy = 0.0f, mouse = 0.0f, key = 0.0f;
    if (g_CtrlJoystickEnabled != 0 && g_CtrlBindings[0][action] != 0)
        joy = g_CtrlHeldTime[0][Ctrl_ButtonBitIndex(g_CtrlBindings[0][action])];
    if (g_CtrlMouseEnabled != 0 && g_CtrlBindings[1][action] != 0)
        mouse = g_CtrlHeldTime[1][Ctrl_ButtonBitIndex(g_CtrlBindings[1][action])];
    if (g_CtrlKeyboardEnabled != 0 && action != 0) {
        for (int set = 0; set < 3; set++) {
            if (key < g_CtrlHeldTime[set + 2][action])
                key = g_CtrlHeldTime[set + 2][action];
        }
    }
    f32 best = (joy <= mouse) ? mouse : joy;
    return (best <= key) ? key : best;
}
RE_HOOK(0x0046841C, Ctrl_GetActionHeldTime);

// 0046855c: sets the held time of the action on every enabled device.
// Quirk kept: the keyboard index uses `action` (not its bit) and is only
// done when action != 0.
void __cdecl Ctrl_SetActionHeldTime(s32 unused, s32 action, s32 seconds)
{
    (void)unused;
    if (g_CtrlJoystickEnabled != 0 && g_CtrlBindings[0][action] != 0)
        g_CtrlHeldTime[0][Ctrl_ButtonBitIndex(g_CtrlBindings[0][action])] = (f32)seconds;
    if (g_CtrlMouseEnabled != 0 && g_CtrlBindings[1][action] != 0)
        g_CtrlHeldTime[1][Ctrl_ButtonBitIndex(g_CtrlBindings[1][action])] = (f32)seconds;
    if (g_CtrlKeyboardEnabled != 0 && action != 0) {
        for (int set = 0; set < 3; set++)
            g_CtrlHeldTime[set + 2][action] = (f32)seconds;
    }
}
RE_HOOK(0x0046855C, Ctrl_SetActionHeldTime);

// 0046861e: masks the action until it is released. Always returns 1.
s32 __cdecl Ctrl_LatchAction(s32 unused, s32 action)
{
    (void)unused;
    if (g_CtrlJoystickEnabled != 0)
        g_CtrlLatchJoy |= g_CtrlBindings[0][action];
    if (g_CtrlMouseEnabled != 0)
        g_CtrlLatchMouse |= g_CtrlBindings[1][action];
    if (g_CtrlKeyboardEnabled != 0)
        g_CtrlKeyLatch[action] = 1;
    return 1;
}
RE_HOOK(0x0046861E, Ctrl_LatchAction);

// 00468688: inverse of Ctrl_LatchAction. Always returns 1.
s32 __cdecl Ctrl_UnlatchAction(s32 unused, s32 action)
{
    (void)unused;
    if (g_CtrlJoystickEnabled != 0)
        g_CtrlLatchJoy &= ~g_CtrlBindings[0][action];
    if (g_CtrlMouseEnabled != 0)
        g_CtrlLatchMouse &= ~g_CtrlBindings[1][action];
    if (g_CtrlKeyboardEnabled != 0)
        g_CtrlKeyLatch[action] = 0;
    return 1;
}
RE_HOOK(0x00468688, Ctrl_UnlatchAction);

// 00468700: address of the raw input value behind an analog axis: device 0 is
// the selected joystick (s16 field picked by the axis map), device 1 the
// mouse (s32 delta). NULL when unmapped.
void* __cdecl Ctrl_GetAxisPtr(s32 device, s32 axis)
{
    if (g_CtrlJoystickEnabled != 0 && device == 0) {
        GsysJoystickState* js = &g_JoystickStates[g_SelectedJoystick];
        switch (g_CtrlJoyAxisMap[axis]) {
        case 1: return &js->x;
        case 2: return &js->y;
        case 3: return &js->z;
        case 4: return &js->rx;
        case 5: return &js->ry;
        case 6: return &js->rz;
        case 7: return js->pov;
        }
    }
    if (g_CtrlMouseEnabled != 0 && device == 1) {
        u16 m = g_CtrlMouseAxisMap[axis];
        if (m == 1) return &g_MouseState.dx;
        if (m == 2) return &g_MouseState.dy;
        if (m == 3) return &g_MouseState.dz;
    }
    return nullptr;
}
RE_HOOK(0x00468700, Ctrl_GetAxisPtr);

// 0046884a: value behind Ctrl_GetAxisPtr; 0 if unmapped. For the mouse the
// low 16 bits of the s32 delta are returned (as the original does).
s16 __cdecl Ctrl_GetAxis(s32 device, s32 axis)
{
    s16* p = static_cast<s16*>(Ctrl_GetAxisPtr(device, axis));
    if (p != nullptr && (device == 0 || device == 1))
        return *p;
    return 0;
}
RE_HOOK(0x0046884A, Ctrl_GetAxis);

// 0046888a: joystick axis > 20, or mouse delta > 5 (positive direction only,
// despite the original comment). Callers look at AL only.
u8 __cdecl Ctrl_IsAxisActive(s32 device, s32 axis)
{
    s16 v = Ctrl_GetAxis(device, axis);
    if (device == 0 && v > 0x14)
        return 1;
    if (device == 1 && v > 5)
        return 1;
    return 0;
}
RE_HOOK(0x0046888A, Ctrl_IsAxisActive);
