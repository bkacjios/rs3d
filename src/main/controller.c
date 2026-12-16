// src/main/controller.c (platform): virtual controller, the leaf query functions.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
//
// Input sets (first index of the binding tables): 0 joystick buttons,
// 1 mouse buttons, 2..4 keyboard scan codes (three keys per action).
// 34 actions per set.
#include "re/hook.h"
#include "platform/base.h"
#include "platform/input.h"
#include <string.h>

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
        Assert_Fail(((const char*)(0x005F829C)),   // "(button & 0xffff) != 0"
                    ((const char*)(0x005F826C)),   // ...RoguePC\src\main\controller.c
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
    if (device == 1 && v > 5)
        return 1;
    return 0;
}
RE_HOOK(0x0046888A, Ctrl_IsAxisActive);

// ---- bindings and setup (platform, round 2) -----------------------------------
#define g_GameInfoFlags     RE_GLOBAL(0x00704240, u32)
#define g_GameInfo05        RE_GLOBAL(0x00704225, u8)
#define g_DemoSavedInfo05   RE_GLOBAL(0x0064AED0, u8)
#define g_CtrlJoyInvert     RE_ARRAY(0x005F7FD4, u8)     // 3 flags
#define g_CtrlMouseInvert   RE_ARRAY(0x005F7FD8, u8)     // 3 flags
#define g_CtrlMouseSens     RE_ARRAY(0x005F7FE0, s32)    // 3 entries, all set to the same value
#define g_CtrlDefaultSets   RE_ARRAY(0x005F7FF0, const u16*)   // 4 default binding sets
#define g_JoystickCountCtl  RE_GLOBAL(0x007ACFA9, u8)
#define g_CtrlLatches       RE_ARRAY(0x00706C68, u16)    // joystick, mouse, keyboard latch words
void __cdecl Ctrl_ResetDevice(s32 device);

// 00466a73: the per-player timers restart (PlayerState +0x298 = 0, +0x29c = 30). During demo
// playback or recording GameInfo+5 is saved and cleared first.
void __cdecl Ctrl_ResetPlayerTimers()
{
    if ((g_GameInfoFlags & 0x20) || (g_GameInfoFlags & 0x40)) {
        g_DemoSavedInfo05 = g_GameInfo05;
        g_GameInfo05 = 0;
    }
    for (int p = 0; p < 1; p++) {
        u8* player = RE_ARRAY(0x00704D40, u8) + p * 0x2a0;
        *(u32*)(player + 0x298) = 0;
        *(u32*)(player + 0x29c) = 0x1e;
    }
}
RE_HOOK(0x00466A73, Ctrl_ResetPlayerTimers);

// 004667f7: loads default binding set `set` (0..3) as the bindings of input set `device`.
void __cdecl Ctrl_LoadDefaultBindings(s32 device, s32 set)
{
    if (device < 0)
        Assert_Fail((const char*)0x005F8158, (const char*)0x005F8128, 0x2e8);   // "0 <= player"
    if (set < 0)
        Assert_Fail((const char*)0x005F8194, (const char*)0x005F8164, 0x2ea);   // "0 <= set"
    if (set > 3)
        Assert_Fail((const char*)0x005F81D0, (const char*)0x005F81A0, 0x2eb);   // "set < MAX_CONTROL_SETS"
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
        Assert_Fail((const char*)0x005F8218, (const char*)0x005F81E8, 0x311);   // "0 <= player"
    if (player > 0)
        Assert_Fail((const char*)0x005F8254, (const char*)0x005F8224, 0x312);   // "player < MAX_PLAYERS"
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
    g_CtrlMouseSens[2] = *(u16*)(mouseOptions + 8);
    g_CtrlMouseSens[0] = g_CtrlMouseSens[2];
    g_CtrlMouseSens[1] = g_CtrlMouseSens[2];
}
RE_HOOK(0x004668B5, Ctrl_SetBindings);

// 00468e90: joysticks with force feedback (device record byte +0x05, i.e. `povs` in the
// Ghidra struct) get axisMask bit 0x40. Device records are 0x108 bytes at 0x70437d.
void __cdecl Ctrl_FlagForceFeedbackSticks()
{
    for (u8 i = 0; i < g_JoystickCountCtl; i++) {
        u8* dev = RE_ARRAY(0x0070437D, u8) + i * 0x108;
        if (dev[0xc] > 0)                   // 0x704389
            *(u16*)(dev + 9) |= 0x40;      // 0x704386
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
    else if (t <= 0.0f)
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
    PcRegistry_ReadValue(regValue, ((const char*)(0x005F82B4)), 0x100);
    u8 count = RE_GLOBAL(0x007ACFA9, u8);
    for (u8 i = 0; i < count; i++) {
        const void* guid = RE_ARRAY(0x007ACFAC, GsysJoystick)[i].instance + 4;
        int len = RE_GLOBAL(0x005BF2AC, StringFromGUID2Fn)(guid, guidWide, 0x100);
        if (len == 0)
            Assert_Fail(((const char*)(0x005F82F4)), ((const char*)(0x005F82C4)), 0x6ea);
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
    CraftFx_Kill(((void*)(0x00704D44)));       // player 0's craft vars
    return 0;
}
RE_HOOK(0x00468AC5, Ctrl_CheckBindingConflicts);
