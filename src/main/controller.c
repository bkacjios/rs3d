// src/main/controller.c: virtual controller, the leaf query functions.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
//
// Input sets (first index of the binding tables): 0 joystick buttons,
// 1 mouse buttons, 2..4 keyboard scan codes (three keys per action).
// 34 actions per set.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/input.h"
#include "main/game.h"
#include "frontend/cheats.h"
#include <string.h>
RE_VAR(0x007ACFAC, GsysJoystick[4], g_Joysticks);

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
        Assert_Fail(((const char*)(RE_ADDR(0x005F829C))),   // "(button & 0xffff) != 0"
                    ((const char*)(RE_ADDR(0x005F826C))),   // ...RoguePC\src\main\controller.c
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
    return NULL;
}
RE_HOOK(0x00468700, Ctrl_GetAxisPtr);

// 0046884a: value behind Ctrl_GetAxisPtr; 0 if unmapped. For the mouse the
// low 16 bits of the s32 delta are returned (as the original does).
s16 __cdecl Ctrl_GetAxis(s32 device, s32 axis)
{
    s16* p = ((s16*)(Ctrl_GetAxisPtr(device, axis)));
    if (p != NULL && (device == 0 || device == 1))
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
#ifdef RE_ENHANCEMENTS
    if (device == 0 && v < -0x14)        // a stick looks both ways, and a trigger brakes
        return 1;
#endif
    if (device == 1 && v > 5)
        return 1;
    return 0;
}
RE_HOOK(0x0046888A, Ctrl_IsAxisActive);

// ---- bindings and setup -----------------------------------
#define g_GameInfoFlags     RE_GLOBAL(0x00704240, u32)
#define g_ControlScheme        RE_GLOBAL(0x00704225, u8)
#define g_DemoSavedControlScheme   RE_GLOBAL(0x0064AED0, u8)
#define g_CtrlJoyInvert     RE_ARRAY(0x005F7FD4, u8)     // 3 flags
#define g_CtrlMouseInvert   RE_ARRAY(0x005F7FD8, u8)     // 3 flags
#define g_CtrlMouseSens     RE_ARRAY(0x005F7FE0, s32)    // 3 entries, all set to the same value
RE_VAR(0x005F7FF0, const u16*[4], g_CtrlDefaultSets);  // 4 default binding sets
#define g_JoystickCountCtl  RE_GLOBAL(0x007ACFA9, u8)
#define g_CtrlLatches       RE_ARRAY(0x00706C68, u16)    // joystick, mouse, keyboard latch words
void __cdecl Ctrl_ResetDevice(s32 device);

// 00466a73: the per-player timers restart (timer = 0, timer2 = 30). During demo
// playback or recording the control scheme is saved and cleared first.
void __cdecl Ctrl_ResetPlayerTimers()
{
    if ((g_GameInfoFlags & GAMEF_DEMO) || (g_GameInfoFlags & 0x40)) {
        g_DemoSavedControlScheme = g_ControlScheme;
        g_ControlScheme = 0;
    }
    for (int p = 0; p < 1; p++) {
        CraftVars* cv = &g_Players[p].craftVars;
        cv->timer = 0;
        cv->timer2 = 0x1e;
    }
}
RE_HOOK(0x00466A73, Ctrl_ResetPlayerTimers);

// 004667f7: loads default binding set `set` (0..3) as the bindings of input set `device`.
void __cdecl Ctrl_LoadDefaultBindings(s32 device, s32 set)
{
    if (device < 0)
        Assert_Fail((const char*)RE_ADDR(0x005F8158), (const char*)RE_ADDR(0x005F8128), 0x2e8);   // "0 <= player"
    if (set < 0)
        Assert_Fail((const char*)RE_ADDR(0x005F8194), (const char*)RE_ADDR(0x005F8164), 0x2ea);   // "0 <= set"
    if (set > 3)
        Assert_Fail((const char*)RE_ADDR(0x005F81D0), (const char*)RE_ADDR(0x005F81A0), 0x2eb);   // "set < MAX_CONTROL_SETS"
    g_CtrlLatches[device] = 0;
    Ctrl_ResetDevice(device);
    const u16* src = g_CtrlDefaultSets[set];
    for (int i = 0; i < 0x22; i++)
        g_CtrlBindings[device][i] = src[i];
}
RE_HOOK(0x004667F7, Ctrl_LoadDefaultBindings);

// 004668b5: installs a pilot's bindings, axis maps and device options (only player 0 exists).
// Option blocks are u16 arrays used byte-wise: [0] enable, [2] [4] [6] invert flags, mouse [8] sensitivity.
void __cdecl Ctrl_SetBindings(s32 player, u16* joyButtons, u16* mouseButtons, u16* keys1, u16* keys2,
                              u16* keys3, u16* joyAxes, u16* mouseAxes, u8* joyOptions, u8* mouseOptions)
{
    if (player < 0)
        Assert_Fail((const char*)RE_ADDR(0x005F8218), (const char*)RE_ADDR(0x005F81E8), 0x311);   // "0 <= player"
    if (player > 0)
        Assert_Fail((const char*)RE_ADDR(0x005F8254), (const char*)RE_ADDR(0x005F8224), 0x312);   // "player < MAX_PLAYERS"
    for (int d = 0; d < 3; d++) {
        g_CtrlLatches[d] = 0;
        Ctrl_ResetDevice(d);
    }
    for (int i = 0; i < 0x22; i++) {
        g_CtrlBindings[0][i] = joyButtons[i];
        g_CtrlBindings[1][i] = mouseButtons[i];
        g_CtrlBindings[2][i] = keys1[i];
        g_CtrlBindings[3][i] = keys2[i];
        g_CtrlBindings[4][i] = keys3[i];
    }
    for (int i = 0; i < 5; i++) {
        g_CtrlJoyAxisMap[i] = joyAxes[i];
        g_CtrlMouseAxisMap[i] = mouseAxes[i];
    }
    g_CtrlJoystickEnabled = joyOptions[0];
    g_CtrlJoyInvert[0] = joyOptions[2];
    g_CtrlJoyInvert[1] = joyOptions[4];
    g_CtrlJoyInvert[2] = joyOptions[6];
    g_CtrlMouseEnabled = mouseOptions[0];
    g_CtrlMouseInvert[0] = mouseOptions[2];
    g_CtrlMouseInvert[1] = mouseOptions[4];
    g_CtrlMouseInvert[2] = mouseOptions[6];
    g_CtrlMouseSens[2] = ((u16*)mouseOptions)[4];
    g_CtrlMouseSens[0] = g_CtrlMouseSens[2];
    g_CtrlMouseSens[1] = g_CtrlMouseSens[2];
}
RE_HOOK(0x004668B5, Ctrl_SetBindings);

// 00468e90: joysticks with force feedback (the record's `povs`) get axisMask bit 0x40.
void __cdecl Ctrl_FlagForceFeedbackSticks()
{
    for (u8 i = 0; i < g_JoystickCountCtl; i++) {
        GsysJoystickInfo* dev = &RE_GLOBAL(0x00704280, GsysInputDevices).joysticks[i];
        if (dev->povs > 0)
            dev->axisMask |= 0x40;
    }
}
RE_HOOK(0x00468E90, Ctrl_FlagForceFeedbackSticks);

// ---------------------------------------------------------------------------------------
// Device reset
// ---------------------------------------------------------------------------------------
#define g_CtrlRumbleRaw   RE_ARRAY(0x007068C0, f32)         // [device][6]: rumble timers (0,1) + 4 outputs
#define g_CtrlAxesRaw     RE_ARRAY(0x00706920, f32)         // [device][5] analogue outputs
#define g_MouseCtrlCur    RE_ARRAY(0x007068A0, s32)         // live mouse deltas (dx,dy,dz)
#define g_MouseCtrlButtons RE_GLOBAL(0x007068AC, u8)
#define g_KeyCtrlLatchKeys RE_ARRAY(0x00706961, u8)         // per scan code

// 00466570: device 0 joystick, 1 mouse, 2 keyboard. Clears its live input, latch, axis outputs
// and held-time table.
void __cdecl Ctrl_ResetDevice(s32 device)
{
    if (device == 0) {
        GsysJoystickState* js = &g_JoystickStates[g_SelectedJoystick];
        js->x = 0;
        js->y = 0;
        js->z = 0;
        js->rx = 0;
        js->ry = 0;
        js->rz = 0;
        js->buttons = 0;
        // Prev state is indexed by the device number (0 here)
        g_CtrlPrevJoystick[device].buttons = *(u16*)((u8*)&g_CtrlLatchJoy + device * 2);
        g_CtrlPrevJoystick[device].x = 0;
        g_CtrlPrevJoystick[device].y = 0;
        g_CtrlPrevJoystick[device].z = 0;
        g_CtrlPrevJoystick[device].rx = 0;
        g_CtrlPrevJoystick[device].ry = 0;
        g_CtrlPrevJoystick[device].rz = 0;
    } else if (device == 1) {
        g_MouseState.dx = 0;
        g_MouseState.dy = 0;
        g_MouseState.dz = 0;
        g_MouseState.buttons = 0;
        g_MouseCtrlButtons = *((u8*)&g_CtrlLatchJoy + device * 2);
        g_MouseCtrlCur[0] = 0;
        g_MouseCtrlCur[1] = 0;
        g_MouseCtrlCur[2] = 0;
    } else if (device == 2) {
        for (int i = 0; i < 0x22; i++) {
            g_KeyboardState.keys[g_CtrlBindings[2][i]] = 0;
            g_KeyCtrlLatchKeys[g_CtrlBindings[2][i]] = 0;
        }
    }
    f32* rumble = &g_CtrlRumbleRaw[device * 6];
    rumble[2] = 0.0f;
    rumble[3] = 0.0f;
    rumble[4] = 0.0f;
    rumble[5] = 0.0f;
    for (int i = 0; i < 5; i++)
        g_CtrlAxesRaw[device * 5 + i] = 0.0f;
    for (int i = 0; i < 0x22; i++)
        g_CtrlHeldTime[device][i] = 0.0f;
    rumble[0] = 0.0f;
    rumble[1] = 0.0f;
}
RE_HOOK(0x00466570, Ctrl_ResetDevice);

// ---------------------------------------------------------------------------------------
// Mouse axis decay, registry joystick selection
// ---------------------------------------------------------------------------------------

// 0046811f: mouse axis falls off in steps once the mouse stops. The timer is reset to 1.5 s
// on movement and counts down while idle; the axis is scaled by 0.75 / 0.5 / 0.25 per time band
// and zeroed once the timer has run out. A paused game (loop mode 5) clears the timer.
void __cdecl Ctrl_DecayMouseAxis(f32 dt, s16 delta, f32* axis, f32* timer)
{
    f32 t = *timer;
    if (delta != 0) {
        *timer = 1.5f;
    } else if (RE_GLOBAL(0x00704D28, s32) == 5) {
        t = 0.0f;
        *timer = 0.0f;
    } else if (t > 0.0) {
        *timer = *timer - dt;
    }
    // the thresholds are the original f64 constants (0.3 and 0.6 one ulp up, 0.9 one ulp down)
    if (t >= 0.6000000000000001 && t <= 0.8999999999999999)
        *axis = (f32)(*axis * 0.75);
    else if (t >= 0.30000000000000004 && t <= 0.6000000000000001)
        *axis = (f32)(*axis * 0.5);
    else if (t >= 0.0 && t <= 0.30000000000000004)
        *axis = (f32)(*axis * 0.25);
    else if (!(t > 0.0f)) // fcomp + test ah,0x41: also true for a NaN timer (found by the t_ctrl test)
        *axis = 0.0f;
}
RE_HOOK(0x0046811F, Ctrl_DecayMouseAxis);

typedef int (__stdcall *StringFromGUID2Fn)(const void* guid, wchar_t* out, int cch);
RE_FUNC(0x004D9F40, u8, __cdecl, PcRegistry_ReadValue, (char* out, const char* name, int size));

// 00468f07: registry "JoystickGUID" picks the joystick whose instance GUID string matches;
// falls back to joystick 0.
void __cdecl Ctrl_SelectRegistryJoystick()
{
    char regValue[0x100];
    char guidNarrow[0x100];
    wchar_t guidWide[0x80];
    PcRegistry_ReadValue(regValue, ((const char*)(RE_ADDR(0x005F82B4))), 0x100);
    u8 count = RE_GLOBAL(0x007ACFA9, u8);
    for (u8 i = 0; i < count; i++) {
        const void* guid = g_Joysticks[i].instance.guidInstance;
        int len = RE_IMPORT(0x005BF2AC, StringFromGUID2Fn, StringFromGUID2, 12)(guid, guidWide, 0x100);
        if (len == 0)
            Assert_Fail(((const char*)(RE_ADDR(0x005F82F4))), ((const char*)(RE_ADDR(0x005F82C4))), 0x6ea);
        // narrow the (ASCII) wide string by dropping the zero bytes, up to and including '}'
        const char* raw = ((const char*)(guidWide));
        int out = 0;
        int idx = 0;
        char last;
        do {
            if (raw[idx] != 0)
                guidNarrow[out++] = raw[idx];
            last = raw[idx];
            idx++;
        } while (last != '}');
        if (strncmp(regValue, guidNarrow, (size_t)out) == 0) {
            g_SelectedJoystick = i;
            return;
        }
    }
    g_SelectedJoystick = 0;
}
RE_HOOK(0x00468F07, Ctrl_SelectRegistryJoystick);

// ---------------------------------------------------------------------------------------
// Binding conflict check
// ---------------------------------------------------------------------------------------
#define g_CtrlConflictPairs RE_ARRAY(0x005F8060, u16)        // 16 pairs of actions that must not share an input
RE_FUNC(0x004143FF, void, __cdecl, CraftFx_Kill, (void* craftVars));

// 00468ac5: counts actions of the pair table that are bound to the same input. After 10
// conflicts, if one of them is pressed, the player is killed and 0 is returned.
// The conflict counter is reset only for the first three sets and carries into sets 3, 4 and
// the keyboard cross-set test (original behaviour).
s32 __cdecl Ctrl_CheckBindingConflicts()
{
    s32 count = 0;
    bool kill = false;
    for (int set = 0; set < 5 && !kill; set++) {
        if (set <= 2)
            count = 0;
        for (int k = 0; k < 0x10; k++) {
            u16 a = g_CtrlConflictPairs[k * 2];
            u16 b = g_CtrlConflictPairs[k * 2 + 1];
            if (g_CtrlBindings[set][a] != 0 && g_CtrlBindings[set][a] == g_CtrlBindings[set][b]) {
                count++;
                if (count >= 10) {
                    s32 dev = set > 2 ? 2 : set;
                    if (Ctrl_IsActionDown(-dev, a) != 0) {
                        kill = true;
                        break;
                    }
                }
            }
        }
    }
    if (!kill) {
        for (int k = 0; k < 0x10; k++) {
            u16 u = g_CtrlConflictPairs[k * 2];
            u16 v = g_CtrlConflictPairs[k * 2 + 1];
            const u16* s2 = g_CtrlBindings[2];
            const u16* s3 = g_CtrlBindings[3];
            const u16* s4 = g_CtrlBindings[4];
            bool hit = (s2[u] != 0 && s3[u] != 0 && (s2[u] == s3[v] || s2[v] == s3[u])) ||
                       (s2[u] != 0 && s4[u] != 0 && (s2[u] == s4[v] || s2[v] == s4[u])) ||
                       (s3[u] != 0 && s4[u] != 0 && (s3[u] == s4[v] || s3[v] == s4[u]));
            if (hit) {
                count++;
                if (count >= 10 && Ctrl_IsActionDown(2, u) != 0) {
                    kill = true;
                    break;
                }
            }
        }
    }
    if (!kill)
        return 1;
    CraftFx_Kill(&g_Players[0].craftVars);       // player 0's craft vars
    return 0;
}
RE_HOOK(0x00468AC5, Ctrl_CheckBindingConflicts);

// ---------------------------------------------------------------------------------------
// Per-frame update
// ---------------------------------------------------------------------------------------
#define g_ProgressFlags  RE_GLOBAL(0x00704248, u32)          // bit 31: analogue stick scaled (0.7 / 1.5) instead of clamped
#define g_MouseAxis       RE_ARRAY(0x0064AEE8, f32)           // accumulated mouse deltas (clamped to +-sensitivity)
#define g_MouseAxisTimer  RE_ARRAY(0x0064AEF8, f32)
#define g_KeyAxisX        RE_GLOBAL(0x0064AEE0, f32)          // keyboard stick, ramps to -1..1
#define g_KeyAxisY        RE_GLOBAL(0x0064AEE4, f32)
#define g_JoyInfoFF       RE_ARRAY(0x00704386, u8)            // GsysJoystickInfo.forceFeedback, stride 0x108
RE_VAR(0x0064AECC, f32 *, g_DemoData);
// The original loads and stores these floats through memory (every store rounds to f32): volatile
// keeps GCC from carrying an unrounded x87 value from a store to the next load.
#define VF(lv) (*(volatile f32*)&(lv))
RE_FUNC(0x004663C8, void, __cdecl, Ctrl_DemoReadFrame, (s32 pad, void* demo));
RE_FUNC(0x004DE6DE, void, __cdecl, Ctrl_ApplyStickRumble, (u32 mask, s32 mode));
RE_FUNC(0x0059E160, double, __cdecl, Ctrl_Fabs, (double x));   // CRT fabs (sets the x87 control word around it)

// Counts down a rumble / hold timer that is still running.
static void CtrlTick(f32* timer, f32 dt)
{
    if (VF(*timer) > 0.0f)
        VF(*timer) = VF(*timer) - dt;
}

// Held time of every action: += dt while its button is down, else 0 (device rows of 34 actions).
static void CtrlHeldBits(s32 dev, u16 mask, f32 dt)
{
    for (s32 i = 0; i < 0x22; i++) {
        // x86 masks the shift count to 5 bits: actions 32 and 33 test bits 0 and 1
        if ((mask & (1u << (i & 31))) != 0)
            VF(g_CtrlHeldTime[dev][i]) = VF(g_CtrlHeldTime[dev][i]) + dt;
        else
            VF(g_CtrlHeldTime[dev][i]) = 0.0f;
    }
}

// Clamp of an analogue output to -1..1 (NaN gives -1).
static void CtrlClampAxis(f32* axis)
{
    f32 v = VF(*axis);
    if (!(v >= -1.0f))
        v = -1.0f;
    else if (v > 1.0f)
        v = 1.0f;
    VF(*axis) = v;
}

// Dead zone 0.015 (the f64 constant is (double)0.015f); fabs(NaN) is not >= it either, so NaN is zeroed.
static void CtrlDeadZone(f32* axis)
{
    if (!(Ctrl_Fabs((double)VF(*axis)) >= 0.014999999664723873))
        VF(*axis) = 0.0f;
}

// Keyboard stick: moves `*axis` toward the sign of (plus - minus) at `rate` per second and
// stops it at 0 when it would pass through the target. `plus`/`minus`: any key of the three sets down.
static void CtrlKeyAxis(f32* axis, s32 plus, s32 minus, f32 dt, double rate)
{
    f32 prev = VF(*axis);
    f32 target = (f32)((double)(plus - minus) + 0.0);
    // x87 fcomp against the stored axis: an unordered pair counts as equal (C3)
    s32 moving = (target < VF(*axis) || target > VF(*axis)) ? 1 : 0;
    double dir = target > VF(*axis) ? 1.0 : -1.0;
    // the sign test below uses the unrounded sum (fst leaves it in st0)
    double next = (double)VF(*axis) + (((double)dt * rate) * (double)moving) * dir;
    VF(*axis) = (f32)next;
    s32 nextSign = !(next >= 0.0) ? -1 : 1;
    s32 prevSign = !(prev >= 0.0f) ? -1 : 1;
    s32 targetSign = !(target >= 0.0f) ? -1 : (target > 0.0f ? 1 : 0);
    bool zero = targetSign == 0 ? nextSign != prevSign : nextSign != targetSign;
    if (zero)
        VF(*axis) = 0.0f;
    else
        CtrlClampAxis(axis);
}

// 00466ae7: once per frame. Reads the three devices (0 joystick, 1 mouse, 2 keyboard) into the
// per-device tables: pressed buttons (with latches), analogue outputs g_CtrlAxes[dev][0..4]
// ([0] y, [1] x, then three more), rumble timers and held times. Then sums the devices into
// g_CtrlAxes[0], clamps it, applies the dead zone, and checks the bindings for conflicts.
// During a demo (flags bit 5) the joystick is fed by Demo_ReadFrame and the other two are off.
// Quirks kept: the previous-state copy of the stick axes comes from joystick 0, not from the
// selected one; mouse axis map entries above 3 read stack garbage in the original (0 here);
// with flags2 bit 31 the stick x is scaled by 0.7 (y by 1.5) instead of clamped; a NaN axis becomes -1.
void __cdecl Ctrl_Update(f32 dt)
{
    u8 savedJoy = 0, savedMouse = 0, savedKbd = 0;
    if ((g_GameInfoFlags & GAMEF_DEMO) != 0) {
        savedJoy = g_CtrlJoystickEnabled;
        savedMouse = g_CtrlMouseEnabled;
        savedKbd = g_CtrlKeyboardEnabled;
        g_CtrlJoystickEnabled = 1;
        g_CtrlMouseEnabled = 0;
        g_CtrlKeyboardEnabled = 0;
        Ctrl_DemoReadFrame(g_SelectedJoystick, g_DemoData);
    }

    // ---- joystick (device 0)
    s32 dev = 0;
    if (g_CtrlJoystickEnabled != 0 && g_JoystickStates[g_SelectedJoystick].valid == 1) {
        Ctrl_ApplyStickRumble(0, -1);
        GsysJoystickState* js = &g_JoystickStates[g_SelectedJoystick];
        u16 pov = Ctrl_GetPovButtons();
        u16 cur = (u16)(js->buttons | pov);
        u16 masked = (u16)(g_CtrlPrevJoystick[dev].buttons & g_CtrlLatches[dev]);
        u16 pressed = (u16)(~masked & cur);
        g_JoystickStates[g_SelectedJoystick].buttons = pressed;
        g_CtrlPrevJoystick[dev].buttons = cur;
        js = &g_JoystickStates[g_SelectedJoystick];
        js->x = (s16)(s32)(long long)((double)js->x * (g_CtrlJoyInvert[0] != 0 ? -1.0 : 1.0));
        js->y = (s16)(s32)(long long)((double)js->y * (g_CtrlJoyInvert[1] != 0 ? -1.0 : 1.0));
        js->z = (s16)(s32)(long long)((double)js->z * (g_CtrlJoyInvert[2] != 0 ? -1.0 : 1.0));
        // original: the previous-state copy reads joystick `dev` (0), not the selected one
        g_CtrlPrevJoystick[dev].x = g_JoystickStates[dev].x;
        g_CtrlPrevJoystick[dev].y = g_JoystickStates[dev].y;
        g_CtrlPrevJoystick[dev].z = g_JoystickStates[dev].z;
        g_CtrlPrevJoystick[dev].rx = g_JoystickStates[dev].rx;
        g_CtrlPrevJoystick[dev].ry = g_JoystickStates[dev].ry;
        g_CtrlPrevJoystick[dev].rz = g_JoystickStates[dev].rz;
        f32* axes = &g_CtrlAxesRaw[dev * 5];
        if ((g_GameInfoFlags & GAMEF_DEMO) != 0) {
            js = &g_JoystickStates[g_SelectedJoystick];
            VF(axes[1]) = (f32)((double)(s32)js->x / 75.0);
            VF(axes[0]) = (f32)((double)(s32)js->y / 80.0);
            VF(axes[2]) = 0.0f;
            VF(axes[3]) = 0.0f;
            VF(axes[4]) = 0.0f;
        } else {
            VF(axes[1]) = (f32)((double)(s32)Ctrl_GetAxis(0, 1) / 1024.0);
            VF(axes[0]) = (f32)((double)(s32)Ctrl_GetAxis(0, 0) / 1024.0);
            VF(axes[2]) = (f32)((double)(s32)Ctrl_GetAxis(dev, 2) / 1024.0);
            VF(axes[3]) = (f32)((double)(s32)Ctrl_GetAxis(dev, 3) / 1024.0);
            VF(axes[4]) = (f32)((double)(s32)Ctrl_GetAxis(dev, 4) / 1024.0);
        }
        f32* rumble = &g_CtrlRumbleRaw[dev * 6];
        CtrlTick(&rumble[0], dt);
        CtrlTick(&rumble[1], dt);
        // the four POV hold timers only run when the device has the matching force feedback bit
        if ((g_JoyInfoFF[g_SelectedJoystick * 0x108] & 4) != 0)
            CtrlTick(&rumble[2], dt);
        if ((g_JoyInfoFF[g_SelectedJoystick * 0x108] & 8) != 0)
            CtrlTick(&rumble[3], dt);
        if ((g_JoyInfoFF[g_SelectedJoystick * 0x108] & 0x10) != 0)
            CtrlTick(&rumble[4], dt);
        if ((g_JoyInfoFF[g_SelectedJoystick * 0x108] & 0x20) != 0)
            CtrlTick(&rumble[5], dt);
        CtrlHeldBits(dev, cur, dt);
    } else {
        Ctrl_ResetDevice(dev);
    }

    // ---- mouse (device 1)
    dev = 1;
    if (g_CtrlMouseEnabled != 0 && g_MouseState.valid == 1) {
        u16 cur = g_MouseState.buttons;
        u16 masked = (u16)(g_MouseCtrlButtons & g_CtrlLatches[dev]);
        u16 pressed = (u16)(~masked & cur);
        g_MouseState.buttons = (u8)pressed;
        g_MouseCtrlButtons = (u8)cur;
        if (g_MouseState.dx != 0)
            VF(g_MouseAxis[0]) = (f32)((double)g_MouseState.dx + (double)VF(g_MouseAxis[0]));
        if (g_MouseState.dy != 0)
            VF(g_MouseAxis[1]) = (f32)((double)g_MouseState.dy + (double)VF(g_MouseAxis[1]));
        if (g_MouseState.dz != 0)
            VF(g_MouseAxis[2]) = (f32)((double)g_MouseState.dz + (double)VF(g_MouseAxis[2]));
        // clamp each axis to +-sensitivity (NaN gives +sensitivity), output = axis / sensitivity
        f32 out[4];
        for (s32 i = 0; i < 3; i++) {
            f32 sum = VF(g_MouseAxis[i]) + 0.0f;
            s32 sens = g_CtrlMouseSens[i];
            s32 negSens = (s32)(0u - (u32)sens);
            f32 clamped;
            if ((double)negSens > (double)sum)
                clamped = (f32)negSens;
            else if (!((double)sens >= (double)sum))
                clamped = (f32)sens;
            else
                clamped = sum;
            VF(g_MouseAxis[i]) = clamped;
            out[i] = (f32)(((double)VF(g_MouseAxis[i]) * (g_CtrlMouseInvert[i] != 0 ? -1.0 : 1.0)) / (double)sens);
        }
        out[3] = 0.0f;
        f32* axes = &g_CtrlAxesRaw[dev * 5];
        // output slot k takes axis map entry k (1 based dx, dy, dz; 0 = unmapped)
        for (s32 k = 0; k < 5; k++) {
            s16 pick = (s16)(u16)(g_CtrlMouseAxisMap[k] - 1);
            if (pick >= 0)
                VF(axes[k]) = pick < 4 ? out[pick] : 0.0f;
        }
        Ctrl_DecayMouseAxis(dt, (s16)g_MouseState.dx, &g_MouseAxis[0], &g_MouseAxisTimer[0]);
        Ctrl_DecayMouseAxis(dt, (s16)g_MouseState.dy, &g_MouseAxis[1], &g_MouseAxisTimer[1]);
        Ctrl_DecayMouseAxis(dt, (s16)g_MouseState.dz, &g_MouseAxis[2], &g_MouseAxisTimer[2]);
        f32* rumble = &g_CtrlRumbleRaw[dev * 6];
        CtrlTick(&rumble[0], dt);
        CtrlTick(&rumble[1], dt);
        CtrlTick(&rumble[2], dt);
        CtrlHeldBits(dev, cur, dt);
    } else {
        Ctrl_ResetDevice(dev);
        g_MouseAxis[2] = 0.0f;
        g_MouseAxis[1] = g_MouseAxis[2];
        g_MouseAxis[0] = g_MouseAxis[1];
    }

    // ---- keyboard (device 2)
    dev = 2;
    if (g_CtrlKeyboardEnabled != 0 && g_KeyboardState.valid == 1) {
        // a key counts as down for one frame unless its latch is set (the latch table remembers last frame)
        for (s32 i = 0; i < 0x22; i++) {
            u16 scan = g_CtrlBindings[dev][i];
            u8 down = g_KeyboardState.keys[scan];
            u8 latched = (u8)(g_KeyCtrlLatchKeys[scan] & g_CtrlKeyLatch[i]);
            g_KeyboardState.keys[scan] = (latched == 0 && down != 0) ? 1 : 0;
            g_KeyCtrlLatchKeys[scan] = down;
        }
        s32 xPlus = 0, xMinus = 0, yMinus = 0, yPlus = 0;
        for (s32 k = 0; k < 3; k++) {
            xPlus = xPlus != 0 || g_KeyboardState.keys[g_CtrlBindings[k + 2][19]] != 0;
            xMinus = xMinus != 0 || g_KeyboardState.keys[g_CtrlBindings[k + 2][18]] != 0;
        }
        CtrlKeyAxis(&g_KeyAxisX, xPlus, xMinus, dt, 12.0);
        for (s32 k = 0; k < 3; k++) {
            yMinus = yMinus != 0 || g_KeyboardState.keys[g_CtrlBindings[k + 2][20]] != 0;
            yPlus = yPlus != 0 || g_KeyboardState.keys[g_CtrlBindings[k + 2][21]] != 0;
        }
        CtrlKeyAxis(&g_KeyAxisY, yPlus, yMinus, dt, 10.0);
        VF(g_CtrlAxesRaw[dev * 5 + 1]) = VF(g_KeyAxisX);
        VF(g_CtrlAxesRaw[dev * 5]) = VF(g_KeyAxisY);
        // held times of the three keyboard binding sets (rows 2, 3, 4)
        for (s32 row = dev; row < 5; row++) {
            for (s32 i = 0; i < 0x22; i++) {
                if (g_KeyboardState.keys[g_CtrlBindings[row][i]] != 0)
                    VF(g_CtrlHeldTime[row][i]) = VF(g_CtrlHeldTime[row][i]) + dt;
                else
                    VF(g_CtrlHeldTime[row][i]) = 0.0f;
            }
        }
    } else {
        Ctrl_ResetDevice(dev);
        g_KeyAxisY = 0.0f;
        g_KeyAxisX = g_KeyAxisY;
    }

    // ---- sum of the devices into g_CtrlAxes[0]
    f32* a0 = &g_CtrlAxesRaw[0];
    f32* a1 = &g_CtrlAxesRaw[5];
    f32* a2 = &g_CtrlAxesRaw[10];
    VF(a0[1]) = (f32)(((double)VF(a0[1]) + (double)VF(a1[1])) + (double)VF(a2[1]));
    VF(a0[0]) = (f32)(((double)VF(a0[0]) + (double)VF(a1[0])) + (double)VF(a2[0]));
    VF(a0[2]) = (f32)((double)VF(a0[2]) + (double)VF(a1[2]));
    VF(a0[4]) = (f32)((double)VF(a0[4]) + (double)VF(a1[4]));
    VF(a0[3]) = (f32)((double)VF(a0[3]) + (double)VF(a1[3]));

    if ((g_ProgressFlags & CHEAT_BIT(CHEAT_STICK_SCALE)) == 0) {
        CtrlClampAxis(&a0[1]);
    } else {
        // scaled instead of clamped: 0.7 * v (v itself when they compare equal; the compare is unrounded)
        double scaled = (double)0.7f * (double)VF(a0[1]);
        if (scaled == (double)VF(a0[1]))
            VF(a0[1]) = VF(a0[1]);
        else
            VF(a0[1]) = (f32)scaled;
    }
    CtrlDeadZone(&a0[1]);
    if ((g_ProgressFlags & CHEAT_BIT(CHEAT_STICK_SCALE)) == 0)
        CtrlClampAxis(&a0[0]);
    else
        VF(a0[0]) = VF(a0[0]) * 1.5f;
    CtrlDeadZone(&a0[0]);
    CtrlClampAxis(&a0[2]);
    CtrlDeadZone(&a0[2]);
    CtrlClampAxis(&a0[4]);
    CtrlDeadZone(&a0[4]);
    CtrlClampAxis(&a0[3]);
    CtrlDeadZone(&a0[3]);

    Ctrl_CheckBindingConflicts();
    if ((g_GameInfoFlags & GAMEF_DEMO) != 0) {
        g_CtrlJoystickEnabled = savedJoy;
        g_CtrlMouseEnabled = savedMouse;
        g_CtrlKeyboardEnabled = savedKbd;
    }
}
RE_HOOK(0x00466AE7, Ctrl_Update);

RE_VAR_DATA(0x005F7FF0, 0x10, const u16*[4], g_CtrlDefaultSets,
{
    (const u16*)RE_ADDR(0x005FB440), (const u16*)RE_ADDR(0x005FB3B0), (const u16*)RE_ADDR(0x005FB3F8),
    (const u16*)RE_ADDR(0x005FB488),
});
