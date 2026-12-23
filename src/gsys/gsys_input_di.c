// gsys/gsys_input_di.c: DirectInput device code of the gsys layer: mouse, keyboard,
// joysticks, InitInput/ShutdownInput. Decompiled from ROGUE SQUADRON.EXE v1.0.
//
// The original talks to DirectInput 3/5 through raw vtable calls; the same is done here
// (IDirectInput/IDirectInputDevice are COM objects whose vtable slot is offset / 4).
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/input.h"

#include <string.h>
#include <windows.h>
#include "dx_glue/windowed.h"
#include "re/replay.h"
#ifdef RE_EDITOR
#include "editor/editor.h"
#endif
#ifdef RE_SDL
#include "sdl/input.h"
#endif

// ---- COM helpers (all stdcall; every argument has the size of a pointer) -------------------------
#define VT(o) (*(void***)(o))
static inline s32 com0(void* o, int slot) { return ((s32(__stdcall*)(void*))VT(o)[slot])(o); }
static inline s32 com1(void* o, int slot, uintptr_t a) { return ((s32(__stdcall*)(void*, uintptr_t))VT(o)[slot])(o, a); }
static inline s32 com2(void* o, int slot, uintptr_t a, uintptr_t b)
{
    return ((s32(__stdcall*)(void*, uintptr_t, uintptr_t))VT(o)[slot])(o, a, b);
}
static inline s32 com3(void* o, int slot, uintptr_t a, uintptr_t b, uintptr_t c)
{
    return ((s32(__stdcall*)(void*, uintptr_t, uintptr_t, uintptr_t))VT(o)[slot])(o, a, b, c);
}
static inline s32 com4(void* o, int slot, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    return ((s32(__stdcall*)(void*, uintptr_t, uintptr_t, uintptr_t, uintptr_t))VT(o)[slot])(o, a, b, c, d);
}
#define ADDR(a) ((uintptr_t)(a))
// Vtable slots (offset / 4). IDirectInput: 2 Release, 3 CreateDevice, 4 EnumDevices.
// IDirectInputDevice: 0 QueryInterface, 2 Release, 3 GetCapabilities, 6 SetProperty, 7 Acquire,
// 9 GetDeviceState, 11 SetDataFormat, 13 SetCooperativeLevel, 15 GetDeviceInfo, 19 EnumObjects;
// IDirectInputDevice2: 25 Poll.
enum { DI_RELEASE = 2, DI_CREATEDEVICE = 3, DI_ENUMDEVICES = 4 };
enum { DEV_QI = 0, DEV_RELEASE = 2, DEV_GETCAPS = 3, DEV_SETPROP = 6, DEV_ACQUIRE = 7, DEV_GETSTATE = 9,
       DEV_SETFORMAT = 11, DEV_SETCOOP = 13, DEV_GETINFO = 15, DEV_ENUMOBJECTS = 0x4c / 4, DEV2_POLL = 0x64 / 4 };

// ---- globals --------------------------------------------------------------
RE_VAR(0x00796628, void *, g_hMainWnd);
RE_VAR(0x00796620, HINSTANCE, g_hInstance);
RE_VAR(0x007905C8, AppDescriptor *, g_AppDesc);
RE_VAR(0x007ACFA0, void *, g_DirectInput);
RE_VAR_DEF(0x007ACFA0, 0x4, void *, g_DirectInput);
#define g_DirectInputVersion RE_GLOBAL(0x007ACFA4, u32)
#define g_JoystickCount     RE_GLOBAL(0x007ACFA9, u8)
RE_VAR(0x007ACFAC, GsysJoystick[4], g_Joysticks);
RE_VAR_DEF(0x007ACFAC, 0x11dd0, GsysJoystick[4], g_Joysticks);
RE_VAR(0x006DEBD0, GsysJoystickObjects *, g_EnumJoystickObjects);
RE_VAR_DEF(0x006DEBD0, 0x4, GsysJoystickObjects *, g_EnumJoystickObjects);
RE_VAR(0x006DEDD8, GsysJoystickState *, g_JoystickStateBuf);
RE_VAR_DEF(0x006DEDD8, 0x4, GsysJoystickState *, g_JoystickStateBuf);
RE_VAR(0x006DEDDC, GsysMouseState *, g_MouseStateBuf);
RE_VAR_DEF(0x006DEDDC, 0x4, GsysMouseState *, g_MouseStateBuf);
RE_VAR(0x006DEDE4, GsysKeyboardState *, g_KeyboardStateBuf);
RE_VAR_DEF(0x006DEDE4, 0x4, GsysKeyboardState *, g_KeyboardStateBuf);
RE_VAR(0x006DE5B0, CRITICAL_SECTION, g_KeyCharCS);
RE_VAR_DEF(0x006DE5B0, 0x18, CRITICAL_SECTION, g_KeyCharCS);

RE_VAR(0x007BEFB4, void *, g_MouseDevice);
RE_VAR_DEF(0x007BEFB4, 0x4, void *, g_MouseDevice);
#define g_MouseInstance     RE_ARRAY(0x007BEFB8, DiDeviceInstance)
#define g_MouseAcquired     RE_GLOBAL(0x007BF1E8, u8)
#define g_MouseLost         RE_GLOBAL(0x007BF1E9, u8)
#define g_MouseCaps         RE_ARRAY(0x007BF1EC, DiDevCaps)
RE_VAR(0x007BED7C, void *, g_KeyboardDevice);
RE_VAR_DEF(0x007BED7C, 0x4, void *, g_KeyboardDevice);
#define g_KeyboardInstance  RE_ARRAY(0x007BED80, DiDeviceInstance)
#define g_KeyboardAcquired  RE_GLOBAL(0x007BEFB0, u8)
#define g_KeyboardLost      RE_GLOBAL(0x007BEFB1, u8)

// EXE data: GUIDs, data formats, log strings
#define GUID_SYSMOUSE       RE_ADDR(0x005E58F8)
#define GUID_SYSKEYBOARD    RE_ADDR(0x005E5908)
#define IID_DEVICE2         RE_ADDR(0x005E5818)
#ifdef RE_STANDALONE
extern const char c_dfDIMouse[], c_dfDIKeyboard[], c_dfDIJoystick[];   // dinput.lib
#define DF_MOUSE            ((uintptr_t)c_dfDIMouse)
#define DF_KEYBOARD         ((uintptr_t)c_dfDIKeyboard)
#define DF_JOYSTICK         ((uintptr_t)c_dfDIJoystick)
#else
#define DF_MOUSE            0x005BB400
#define DF_KEYBOARD         0x005BC420
#define DF_JOYSTICK         0x005BB370
#endif

RE_FUNC(0x00587A10, void, __fastcall, gsys_LogLine, (const char* text));
RE_FUNC(0x00587A50, void, __cdecl, gsys_LogPrintf, (const char* fmt, ...));
RE_FUNC(0x00584BA0, u8, __fastcall, gsys_FFCreateDefaultEffect, (void* device2, void** outEffect));
RE_FUNC(0x005852A0, void, __fastcall, gsys_FFReleaseDefaultEffect, (void* device2, GsysJoystickObjects* objects));
RE_FUNC(0x005852C0, void, __cdecl, gsys_InitFFEffects, (void));
RE_FUNC(0x005852F0, void, __cdecl, gsys_FFShutdown, (void));
RE_FUNC(0x005BC438, s32, __stdcall, DirectInputCreateA_, (void* hinst, u32 version, void** out, void* outer));
RE_FUNC(0x0059EC10, char*, __cdecl, crt_strcpy, (char* dst, const char* src));

#ifdef RE_ENHANCEMENTS
// Also S_FALSE, "already acquired": InputUnfocused can end without the devices having been lost (the mouse left the window and
// came back, the focus stayed). Taken for a failure, the device would never be read again.
#define ACQUIRED(hr) ((s32)(hr) >= 0)
#else
#define ACQUIRED(hr) ((hr) == 0)
#endif
u8 __cdecl gsys_AcquireMouse(void);
u8 __cdecl gsys_AcquireKeyboard(void);

#ifdef RE_ENHANCEMENTS
// The game runs on without the focus (dx_glue/windowed.c). The devices cannot be read then: they report that nothing is
// pressed, so that a key held while switching away does not stay down. The same while the mouse is not over the picture.
int InputUnfocused(void)
{
    s32 x, y, w, h;
    int inside;
#ifdef RE_EDITOR
    if (editor_BlocksGameInput())
        return 1;                           // the editor has the mouse and the keyboard
#endif
    if (!windowed_Enabled() || re_ReplayActive())
        return 0;
    return GetForegroundWindow() != (HWND)g_hMainWnd || !windowed_CursorPos(&x, &y, &w, &h, &inside) || !inside;
}
#endif

// ======================= mouse ==============================================
void __cdecl gsys_InitMouse(void)   // 00585ac0
{
    g_MouseAcquired = 0;
    g_MouseStateBuf = 0;
    if (com3(g_DirectInput, DI_CREATEDEVICE, GUID_SYSMOUSE, ADDR(&g_MouseDevice), 0) < 0)
        return;
    if (com1(g_MouseDevice, DEV_SETFORMAT, DF_MOUSE) < 0)
        return;
    if (com2(g_MouseDevice, DEV_SETCOOP, ADDR(g_hMainWnd), 6) < 0)
        return;
    g_MouseInstance->size = 0x230;
    if (com1(g_MouseDevice, DEV_GETINFO, ADDR(g_MouseInstance)) < 0)
        return;
    g_MouseCaps->size = 0x2c;
    if (com1(g_MouseDevice, DEV_GETCAPS, ADDR(g_MouseCaps)) < 0)
        return;
    g_MouseAcquired = 1;
    g_MouseLost = 1;
    gsys_LogLine("Mouse detected and initialized.");
}
RE_HOOK(0x00585AC0, gsys_InitMouse);

void __cdecl gsys_ShutdownMouse(void) { com0(g_MouseDevice, DEV_RELEASE); }   // 00585b70
RE_HOOK(0x00585B70, gsys_ShutdownMouse);

u8 __cdecl gsys_AcquireMouse(void) { return ACQUIRED(com0(g_MouseDevice, DEV_ACQUIRE)); }   // 00585c40
RE_HOOK(0x00585C40, gsys_AcquireMouse);

// 00585b80: DIMOUSESTATE -> GsysMouseState (delta, wheel, 4 button bits).
u8 __cdecl gsys_PollMouse(void)
{
    if (g_MouseStateBuf == 0)
        return 1;
    g_MouseStateBuf->valid = 0;
    if (g_MouseAcquired == 0)
        return 1;
#ifdef RE_ENHANCEMENTS
    static u8 heldOutside;   // a button pressed outside, or the click that gives the focus, does nothing until it is released
    if (InputUnfocused()) {
        heldOutside = 1;
        g_MouseLost = 1;
        g_MouseStateBuf->dx = g_MouseStateBuf->dy = g_MouseStateBuf->dz = 0;
        g_MouseStateBuf->buttons = 0;
        g_MouseStateBuf->valid = 1;
        return 1;
    }
#endif
    if (g_MouseLost != 0) {
        g_MouseLost = gsys_AcquireMouse() == 0;
        if (g_MouseLost)
            return 1;
    }
    struct {
        s32 lX, lY, lZ;
        u8 buttons[4];
    } st;
    if (com2(g_MouseDevice, DEV_GETSTATE, 0x10, ADDR(&st)) != 0) {
        g_MouseLost = gsys_AcquireMouse() == 0;
        return 1;
    }
    g_MouseStateBuf->dx = st.lX;
    g_MouseStateBuf->dy = st.lY;
    g_MouseStateBuf->dz = st.lZ;
    g_MouseStateBuf->buttons = 0;
    for (u32 i = 0; i < 4; i++) {
        if (st.buttons[i] & 0x80)
            g_MouseStateBuf->buttons |= (u8)(1u << i);
    }
#ifdef RE_ENHANCEMENTS
    if (g_MouseStateBuf->buttons == 0)
        heldOutside = 0;
    else if (heldOutside)
        g_MouseStateBuf->buttons = 0;
#endif
    g_MouseStateBuf->valid = 1;
    return 1;
}
RE_HOOK(0x00585B80, gsys_PollMouse);

void __fastcall gsys_GetMouseInfo(GsysMouseInfo* out)   // 00585c60
{
    if (!g_MouseAcquired) {
        out->present = 0;
        return;
    }
    s32 v = (s8)(g_MouseInstance->devType >> 8);
    switch (v) {
    case 1: out->subType = 0xff; break;
    case 2: out->subType = 0; break;
    case 3: out->subType = 1; break;
    case 4: out->subType = 2; break;
    case 5: out->subType = 3; break;
    default: break;
    }
    strncpy(out->name, g_MouseInstance->productName, 0xff);
    out->nul = 0;
    out->buttons = (u8)g_MouseCaps->buttons;
    out->present = 1;
}
RE_HOOK(0x00585C60, gsys_GetMouseInfo);

// ======================= keyboard ===========================================
void __cdecl gsys_InitKeyboard(void)   // 00585cf0
{
    g_KeyboardAcquired = 0;
    g_KeyboardStateBuf = 0;
    if (com3(g_DirectInput, DI_CREATEDEVICE, GUID_SYSKEYBOARD, ADDR(&g_KeyboardDevice), 0) < 0)
        return;
    if (com1(g_KeyboardDevice, DEV_SETFORMAT, DF_KEYBOARD) < 0)
        return;
    if (com2(g_KeyboardDevice, DEV_SETCOOP, ADDR(g_hMainWnd), 6) < 0)
        return;
    g_KeyboardInstance->size = 0x230;
    if (com1(g_KeyboardDevice, DEV_GETINFO, ADDR(g_KeyboardInstance)) < 0)
        return;
    g_KeyboardAcquired = 1;
    g_KeyboardLost = 1;
    InitializeCriticalSection(&g_KeyCharCS);
    g_KeyCharCount = 0;
    g_KeyCharQueueEnabled = 1;
    gsys_LogLine("Keyboard detected and initialized.");
}
RE_HOOK(0x00585CF0, gsys_InitKeyboard);

void __cdecl gsys_ShutdownKeyboard(void) { com0(g_KeyboardDevice, DEV_RELEASE); }   // 00585da0
RE_HOOK(0x00585DA0, gsys_ShutdownKeyboard);

u8 __cdecl gsys_AcquireKeyboard(void) { return ACQUIRED(com0(g_KeyboardDevice, DEV_ACQUIRE)); }   // 00585ef0
RE_HOOK(0x00585EF0, gsys_AcquireKeyboard);

// 00585db0: immediate key states plus the characters queued by gsys_QueueKeyChar.
u8 __cdecl gsys_PollKeyboard(void)
{
    u8 keys[256];
    GsysKeyboardState* kb = g_KeyboardStateBuf;
    if (kb == 0)
        return 1;
    kb->valid = 0;
    if (g_KeyboardAcquired == 0)
        return 1;
#ifdef RE_ENHANCEMENTS
    if (InputUnfocused()) {
        g_KeyboardLost = 1;
        memset(kb->keys, 0, sizeof kb->keys);
        kb->charCount = 0;
        kb->valid = 1;
        EnterCriticalSection(&g_KeyCharCS);
        g_KeyCharCount = 0;   // a key pressed just before the switch (Alt of Alt+Tab) must not arrive afterwards
        LeaveCriticalSection(&g_KeyCharCS);
        return 1;
    }
#endif
    if (g_KeyboardLost != 0) {
        g_KeyboardLost = gsys_AcquireKeyboard() == 0;
        if (g_KeyboardLost)
            return 1;
    }
    if (com2(g_KeyboardDevice, DEV_GETSTATE, 0x100, ADDR(keys)) != 0) {
        g_KeyboardLost = gsys_AcquireKeyboard() == 0;
        return 1;
    }
#ifdef RE_ENHANCEMENTS
    // Alt+Enter switches full screen: the game does not see that Enter (nor the one on the keypad) until it is released.
    static u8 hideEnter;
    if (!((keys[0x1c] | keys[0x9c]) & 0x80))
        hideEnter = 0;
    else if ((keys[0x38] | keys[0xb8]) & 0x80)
        hideEnter = 1;
    if (hideEnter)
        keys[0x1c] = keys[0x9c] = 0;
    keys[0x57] = 0;   // F11 switches too
#endif
    for (s32 i = 0; i < 0x100; i++)
        g_KeyboardStateBuf->keys[i] = (keys[i] >> 7) & 1;
    g_KeyboardStateBuf->valid = 1;
    EnterCriticalSection(&g_KeyCharCS);
    g_KeyboardStateBuf->charCount = g_KeyCharCount;
    for (s32 i = 0; i < (s32)g_KeyCharCount; i++) {
        GsysKeyboardState* k = g_KeyboardStateBuf;
        k->chars[i].ch = g_KeyCharQueue[i].ch;
        u16 rel = g_KeyCharQueue[i].unk_06[0] ? 0x200 : 0;
        k->chars[i].scan = rel | g_KeyCharQueue[i].scan;
    }
    g_KeyCharCount = 0;
    LeaveCriticalSection(&g_KeyCharCS);
    return 1;
}
RE_HOOK(0x00585DB0, gsys_PollKeyboard);

void __fastcall gsys_GetKeyboardInfo(GsysKeyboardInfo* out)   // 00585f80
{
    if (!g_KeyboardAcquired) {
        out->present = 0;
        return;
    }
    u32 v = (u32)(s32)(s8)(g_KeyboardInstance->devType >> 8);
    if (v <= 12)
        out->subType = (v == 0) ? 0xff : (u8)(v - 1);
    strncpy(out->name, g_KeyboardInstance->productName, 0xff);
    out->nul = 0;
    out->present = 1;
}
RE_HOOK(0x00585F80, gsys_GetKeyboardInfo);

// ======================= joysticks ==========================================
u8 __fastcall gsys_AcquireJoystick(int joystick)   // 00585970
{
    return ACQUIRED(com0(g_Joysticks[joystick].device, DEV_ACQUIRE));
}
RE_HOOK(0x00585970, gsys_AcquireJoystick);

void __cdecl gsys_InitJoysticks(void)   // 00585700
{
    g_JoystickCount = 0;
    g_JoystickStateBuf = 0;
    void* cb = (void*)RE_CODE(0x00585320);   // gsys_EnumJoysticksCb
#if defined(RE_SDL) && defined(_WIN32)
    // Joysticks and pads from SDL (sdl/input.c): DirectInput does not see those that are XInput only, such as the pads of
    // Steam Input. The callback creates the devices through g_DirectInput, so it is SDL's for the time of the enumeration.
    void* real = g_DirectInput;
    g_DirectInput = sdl_JoystickInput();
    com4(g_DirectInput, DI_ENUMDEVICES, 4, ADDR(cb), 0, 1);
    g_DirectInput = real;
#else
    com4(g_DirectInput, DI_ENUMDEVICES, 4, ADDR(cb), 0, 1);
#endif
}
RE_HOOK(0x00585700, gsys_InitJoysticks);

void __cdecl gsys_ShutdownJoysticks(void)   // 00585730
{
    for (s32 i = 0; i < (s32)g_JoystickCount; i++) {
        gsys_FFReleaseDefaultEffect(g_Joysticks[i].device2, &g_Joysticks[i].objects);
        com0(g_Joysticks[i].device, DEV_RELEASE);
    }
}
RE_HOOK(0x00585730, gsys_ShutdownJoysticks);

#ifdef RE_SDL
#include "main/game.h"
#include "pc/option_pages.h"
void __cdecl Ctrl_FlagForceFeedbackSticks(void);
void __cdecl Ctrl_SelectRegistryJoystick(void);
u8 __fastcall gsys_GetInputDeviceInfo(GsysInputDevices* out);   // gsys_input.c

// A joystick or pad plugged in or out while the game runs: what the game does at its start (PC_StartShell), again. The
// original knows only those there at the start; one plugged in later had no buttons for the controls' defaults.
static void RescanJoysticks(void)
{
    if (!sdl_JoysticksChanged())
        return;
    GsysJoystickState* buf = g_JoystickStateBuf;   // gsys_InitJoysticks clears it
    gsys_ShutdownJoysticks();
    gsys_InitJoysticks();
    g_JoystickStateBuf = buf;
    gsys_GetInputDeviceInfo(&g_InputDevices);
    Ctrl_FlagForceFeedbackSticks();
    Ctrl_SelectRegistryJoystick();
#ifdef RE_ENHANCEMENTS
    option_PickPad();                   // the one picked on the joystick page, if it is there
    pad_UpdateUntouched(&g_Settings);   // a pilot without joystick controls gets the pad's
#endif
    gsys_LogPrintf("Joysticks changed: %d now.\n", (u32)g_JoystickCount);
}
#endif

// 00585770: DIJOYSTATE -> GsysJoystickState[4] (axes only where the device has them).
u8 __cdecl gsys_PollJoysticks(void)
{
#ifdef RE_SDL
    RescanJoysticks();
#endif
    if (g_JoystickStateBuf == 0)
        return 0;
    for (s32 i = 0; i < 4; i++)
        g_JoystickStateBuf[i].valid = 0;
    for (s32 p = 0; p < (s32)g_JoystickCount; p++) {
        GsysJoystick* j = &g_Joysticks[p];
#ifdef RE_ENHANCEMENTS
        if (InputUnfocused()) {
            GsysJoystickState* idle = &g_JoystickStateBuf[p];
            j->lost = 1;
            memset(idle, 0, sizeof *idle);
            idle->axisMask = j->axisMask;
            for (s32 k = 0; k < 4; k++)
                idle->pov[k] = (s16)0xffff;
            idle->valid = 1;
            continue;
        }
#endif
        if (j->lost) {
            j->lost = (gsys_AcquireJoystick(p) == 0);
            if (j->lost)
                continue;
        }
        if (j->device2)
            com0(j->device2, DEV2_POLL);
        struct {
            s32 lX, lY, lZ, lRx, lRy, lRz;
            s32 slider[2];
            u32 pov[4];
            u8 buttons[32];
        } st;
        if (com2(j->device, DEV_GETSTATE, 0x50, ADDR(&st)) != 0) {
            j->lost = (gsys_AcquireJoystick(p) == 0);
            continue;
        }
        GsysJoystickState* o = &g_JoystickStateBuf[p];
        o->valid = 1;
        o->x = (s16)st.lX;
        o->y = (s16)st.lY;
        o->z = (j->axisMask & JOYAXISF_Z) ? (s16)st.lZ : 0;
        o->rx = (j->axisMask & JOYAXISF_RX) ? (s16)st.lRx : 0;
        o->ry = (j->axisMask & JOYAXISF_RY) ? (s16)st.lRy : 0;
        o->rz = (j->axisMask & JOYAXISF_RZ) ? (s16)st.lRz : 0;
        o->axisMask = j->axisMask;
        for (s32 k = 0; k < 4; k++) {
            if ((st.pov[k] & 0xffff) == 0xffff)
                o->pov[k] = (s16)0xffff;
            else
                o->pov[k] = (s16)(st.pov[k] / 10);
        }
        o->buttons = 0;
        for (s32 b = 0; b < 32; b++) {
            if (st.buttons[b] & 0x80)
                o->buttons |= 1u << b;
        }
    }
    return 1;
}
RE_HOOK(0x00585770, gsys_PollJoysticks);

void __fastcall gsys_GetJoystickInfo(GsysJoystickInfo* out)   // 00585990
{
    u8 n = 0;
    while (n < g_JoystickCount) {
        GsysJoystick* j = &g_Joysticks[n];
        s32 v = (s8)((u16)j->instance.devType >> 8);
        switch (v) {
        case 1: out->subType = 0xff; break;
        case 2: out->subType = 0; break;
        case 3: out->subType = 1; break;
        case 4: out->subType = 2; break;
        case 5: out->subType = 3; break;
        case 6: out->subType = 4; break;
        case 7: out->subType = 5; break;
        default: break;
        }
        strncpy(out->name, j->instance.productName, 0xff);
        out->nul = 0;
        out->axisMask = j->axisMask;
        out->buttons = j->caps.buttons;
        out->povs = j->caps.povs;
        if (out->povs > 4)
            out->povs = 4;
        out->present = 1;
        out->forceFeedback = (j->caps.flags >> 8) & 1;
        n++;
        out++;
    }
    for (; n < 4; n++, out++)
        out->present = 0;
}
RE_HOOK(0x00585990, gsys_GetJoystickInfo);

// What an effect of a joystick can do: the DIEFT_ bits of DirectInput
enum {
    FFTYPE_ATTACK              = 0x0200,
    FFTYPE_FADE                = 0x0400,
    FFTYPE_SATURATION          = 0x0800,
    FFTYPE_POSNEG_COEFFICIENTS = 0x1000,
    FFTYPE_POSNEG_SATURATION   = 0x2000,
    FFTYPE_DEADBAND            = 0x4000
};

// 00584f30: DIDEVICEOBJECTINSTANCE callback; fills the per-joystick object table
// (GsysJoystickObjects). No bounds check on the copy,
// as in the original.
s32 __stdcall gsys_EnumJoystickObjectsCb(const DiObjectInstance* inst, void* ref)
{
    (void)ref;
    GsysJoystickObjects* table = g_EnumJoystickObjects;
    u32 n = table->count;
    if (n < 0x40) {
        s32 ofs = (s8)inst->ofs;
        u8 kind;
        switch (ofs) {
        case 1: kind = 1; break;
        case 2: kind = 6; break;
        case 3: kind = 5; break;
        case 4: kind = 2; break;
        case 5: kind = 3; break;
        default: kind = 7; break;
        }
        table->list[n].kind = kind;
    }
    GsysJoystickObject* e = &table->list[n];
    memcpy(e->guidType, inst->guidType, 16);
    u32 type = inst->ofs;
    if (type & FFTYPE_DEADBAND) e->flags |= 1;
    if (type & FFTYPE_ATTACK) e->flags |= 2;
    if (type & FFTYPE_FADE) e->flags |= 4;
    if (type & FFTYPE_POSNEG_COEFFICIENTS) e->flags |= 8;
    if (type & FFTYPE_POSNEG_SATURATION) e->flags |= 0x10;
    if (type & FFTYPE_SATURATION) e->flags |= 0x20;
    crt_strcpy(e->name, inst->name);
    table->count = n + 1;
    return 1;
}
RE_HOOK(0x00584F30, gsys_EnumJoystickObjectsCb);

// 00585230: enumerates the objects of a joystick and creates the default force feedback effect.
void __fastcall gsys_EnumJoystickObjects(void* device2, GsysJoystickObjects* objects)
{
    objects->count = 0;
    objects->ffAvailable = 0;
    if (g_AppDesc->hal.flags & 1)
        return;
    g_EnumJoystickObjects = objects;
    if (com3(device2, DEV_ENUMOBJECTS, RE_CODE(0x00584F30), ADDR(device2), 0) != 0)
        return;
    if (objects->count == 0)
        return;
    gsys_LogLine("Initializing force feedback...");
    g_FFDisabled = 0;
    objects->ffAvailable = gsys_FFCreateDefaultEffect(device2, &objects->ffEffect);
}
RE_HOOK(0x00585230, gsys_EnumJoystickObjects);

typedef struct DiPropRange { u32 size, headerSize, obj, how; s32 min, max; } DiPropRange;
typedef struct DiPropDword { u32 size, headerSize, obj, how, data; } DiPropDword;

// Sets range +-1024 and dead zone 0x200 for one axis offset; true when both calls succeed.
static int SetAxis(void* dev, u32 ofs)
{
    DiPropRange r = {0x18, 0x10, ofs, 1, -0x400, 0x400};
    DiPropDword d = {0x14, 0x10, ofs, 1, 0x200};
    if (com2(dev, DEV_SETPROP, 4, ADDR(&r)) != 0)
        return 0;
    return com2(dev, DEV_SETPROP, 5, ADDR(&d)) == 0;
}

// 00585320: DIEnumDevices callback, one call per attached joystick.
s32 __stdcall gsys_EnumJoysticksCb(u8* devInst, void* ref)
{
    (void)ref;
    if (g_JoystickCount >= 4)
        return 1;
    void* dev = 0;
    void* dev2 = 0;
    if (com3(g_DirectInput, DI_CREATEDEVICE, ADDR(devInst + 4), ADDR(&dev), 0) != 0)
        return 1;
    if (com2(dev, DEV_QI, IID_DEVICE2, ADDR(&dev2)) != 0)
        dev2 = 0;
    GsysJoystick* j = &g_Joysticks[g_JoystickCount];
    if (com1(dev, DEV_SETFORMAT, DF_JOYSTICK) != 0)
        goto fail;
    if (com2(dev2 ? dev2 : dev, DEV_SETCOOP, ADDR(g_hMainWnd), 9) != 0)
        goto fail;
    j->instance.size = 0x230;
    if (com1(dev, DEV_GETINFO, ADDR(&j->instance)) < 0)
        goto fail;
    j->caps.size = 0x2c;
    if (com1(dev, DEV_GETCAPS, ADDR(&j->caps)) < 0)
        goto fail;
    if (!SetAxis(dev, 0))   // x, y must succeed
        goto fail;
    if (!SetAxis(dev, 4))
        goto fail;
    u32 mask = JOYAXISF_X | JOYAXISF_Y;
    if (SetAxis(dev, 8))
        mask = JOYAXISF_X | JOYAXISF_Y | JOYAXISF_Z;
    if (SetAxis(dev, 0xc))
        mask |= JOYAXISF_RX;
    if (SetAxis(dev, 0x10))
        mask |= JOYAXISF_RY;
    if (SetAxis(dev, 0x14))
        mask |= JOYAXISF_RZ;
    DiPropDword ac = {0x14, 0x10, 0, 0, (g_AppDesc->hal.flags >> 1) & 1};   // DIPROP_AUTOCENTER
    com2(dev, DEV_SETPROP, 9, ADDR(&ac));
    gsys_LogPrintf("Joystick #%d detected and initialized.\n", (u32)g_JoystickCount);
    j->device = dev;
    j->device2 = dev2;
    j->axisMask = (u16)mask;
    j->lost = 1;
    gsys_EnumJoystickObjects(dev2, &j->objects);
    g_JoystickCount++;
    return 1;
fail:
    com0(dev, DEV_RELEASE);
    return 1;
}
RE_HOOK(0x00585320, gsys_EnumJoysticksCb);

// ======================= init / shutdown ====================================
// 00586050: DirectInput 3 on NT, 5 elsewhere.
u8 __cdecl gsys_InitInput(void)
{
    g_DirectInputVersion = (g_OsType == 2) ? 0x300 : 0x500;
    if (DirectInputCreateA_(g_hInstance, g_DirectInputVersion, &g_DirectInput, 0) < 0) {
        gsys_LogLine("*** Failed to initialize DirectInput.");
        g_JoystickCount = 0;
        g_KeyboardAcquired = 0;
        return 0;
    }
    gsys_InitFFEffects();
    gsys_InitKeyboard();
    gsys_InitJoysticks();
    gsys_InitMouse();
    return 1;
}
RE_HOOK(0x00586050, gsys_InitInput);

void __cdecl gsys_ShutdownInput(void)   // 005860c0
{
    if (g_OsType == 2)
        return;
    gsys_FFShutdown();
    gsys_ShutdownMouse();
    gsys_ShutdownJoysticks();
    gsys_ShutdownKeyboard();
    com0(g_DirectInput, DI_RELEASE);
}
RE_HOOK(0x005860C0, gsys_ShutdownInput);
