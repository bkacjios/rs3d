// gsys/gsys_input.c (platform): input layer glue (DirectInput device code is still
// original). Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "re/replay.h"
#include "platform/base.h"
#include "platform/input.h"

#include <windows.h>

#define g_InputTable          RE_ARRAY(0x006DE5D0, u32)            // 128 entries x 12 bytes, first word -1 = free
#define g_InputTableCount     RE_GLOBAL(0x006DEBD4, u32)
#define g_KeyCharCS           RE_GLOBAL(0x006DE5B0, CRITICAL_SECTION)
#define g_KeyCharQueue        RE_ARRAY(0x006DEBD8, GsysKeyChar)    // 64 entries
#define g_KeyCharCount        RE_GLOBAL(0x006DEDE0, u8)
#define g_KeyCharQueueEnabled RE_GLOBAL(0x006DEDE8, u8)
#define g_JoystickStateBuf    RE_GLOBAL(0x006DEDD8, GsysJoystickState*)
#define g_KeyboardStateBuf    RE_GLOBAL(0x006DEDE4, GsysKeyboardState*)
#define g_MouseStateBuf       RE_GLOBAL(0x006DEDDC, GsysMouseState*)
#define g_FFDisabled          RE_GLOBAL(0x007ACFA8, u8)
#define g_JoystickCount       RE_GLOBAL(0x007ACFA9, u8)
#define g_FFEffects           RE_ARRAY(0x007ACEE0, GsysFFEffectSlot)   // 16 slots

RE_FUNC(0x00584D50, u8,   __fastcall, gsys_FFStopEffect,   (int id));
RE_FUNC(0x00584ED0, void, __fastcall, gsys_FFReapFinished, (u32 unused));
RE_FUNC(0x00585770, u8,   __cdecl,    gsys_PollJoysticks,  ());
RE_FUNC(0x00585DB0, u8,   __cdecl,    gsys_PollKeyboard,   ());
RE_FUNC(0x00585B80, u8,   __cdecl,    gsys_PollMouse,      ());
RE_FUNC(0x00585C60, void, __fastcall, gsys_GetMouseInfo,    (GsysMouseInfo* out));
RE_FUNC(0x00585990, void, __fastcall, gsys_GetJoystickInfo, (GsysJoystickInfo* out));
RE_FUNC(0x00585F80, void, __fastcall, gsys_GetKeyboardInfo, (GsysKeyboardInfo* out));

// 00584eb0: marks all 128 table entries free.
void __cdecl gsys_ResetInputTable()
{
    for (u32* e = g_InputTable; e < g_InputTable + 384; e += 3)
        *e = 0xffffffff;
    g_InputTableCount = 0;
}
RE_HOOK(0x00584EB0, gsys_ResetInputTable);

// 00585f10: called from the window procedure; queues up to 64 typed
// characters for the next gsys_PollKeyboard. `released` is stored in the
// first padding byte of the entry (0x200 in scan marks release elsewhere).
void __fastcall gsys_QueueKeyChar(u32 ch, u16 scan, u8 released)
{
    if (g_KeyCharQueueEnabled == 0)
        return;
    EnterCriticalSection(&g_KeyCharCS);
    if (g_KeyCharCount < 0x40) {
        GsysKeyChar* e = &g_KeyCharQueue[g_KeyCharCount];
        e->ch = ch;
        e->scan = scan;
        e->unk_06[0] = released;
        g_KeyCharCount++;
    }
    LeaveCriticalSection(&g_KeyCharCS);
}
RE_HOOK(0x00585F10, gsys_QueueKeyChar);

// 005860f0: registers the caller's buffer for one device kind (GSYS_INPUT_*)
// and invalidates it. Kind 1 only clears 24 bytes and returns 0 (kept).
// Joysticks return whether any joystick exists.
u8 __fastcall gsys_SetInputBuffer(u8 kind, void* buffer)
{
    switch (kind) {
    case GSYS_INPUT_PADS: {
        u32* p = static_cast<u32*>(buffer);
        for (int i = 0; i < 6; i++)
            p[i] = 0;
        u8* b = static_cast<u8*>(buffer) + 4;
        for (int i = 0; i < 4; i++, b += 6)
            *b = 0;
        break;
    }
    case GSYS_INPUT_JOYSTICK:
        g_JoystickStateBuf = static_cast<GsysJoystickState*>(buffer);
        for (int i = 0; i < 4; i++)
            g_JoystickStateBuf[i].valid = 0;
        return g_JoystickCount != 0;
    case GSYS_INPUT_KEYBOARD:
        g_KeyboardStateBuf = static_cast<GsysKeyboardState*>(buffer);
        g_KeyboardStateBuf->valid = 0;
        return 1;
    case GSYS_INPUT_MOUSE:
        g_MouseStateBuf = static_cast<GsysMouseState*>(buffer);
        g_MouseStateBuf->valid = 0;
        return 1;
    }
    return 0;
}
RE_HOOK(0x005860F0, gsys_SetInputBuffer);

// 00586180: polls joysticks, keyboard, mouse in that order; stops at the first failure.
u8 __cdecl gsys_PollInput()
{
    gsys_FFReapFinished(0);
    if (!gsys_PollJoysticks())
        return 0;
    if (!gsys_PollKeyboard())
        return 0;
    u8 ok = gsys_PollMouse() != 0;
    // Test harness only: replayed input (env RE_INPUT); no effect otherwise.
    re::ReplayOverlay(g_KeyboardStateBuf, g_MouseStateBuf);
    return ok;
}
RE_HOOK(0x00586180, gsys_PollInput);

// 005861b0
u8 __fastcall gsys_GetInputDeviceInfo(GsysInputDevices* out)
{
    gsys_GetMouseInfo(&out->mouse);
    gsys_GetJoystickInfo(out->joysticks);
    gsys_GetKeyboardInfo(&out->keyboard);
    return 1;
}
RE_HOOK(0x005861B0, gsys_GetInputDeviceInfo);

// 00586200: stops every non-persistent force feedback effect.
void __cdecl gsys_FFStopAllEffects()
{
    for (int i = 0; i < 16; i++) {
        if (g_FFEffects[i].id != -1 && g_FFEffects[i].persistent == 0)
            gsys_FFStopEffect(g_FFEffects[i].id);
    }
}
RE_HOOK(0x00586200, gsys_FFStopAllEffects);

// 005861e0: disabling stops all running effects first.
u8 __fastcall gsys_FFSetDisabled(u8 disabled)
{
    if (g_FFDisabled == 0 && disabled != 0)
        gsys_FFStopAllEffects();
    g_FFDisabled = disabled;
    return 1;
}
RE_HOOK(0x005861E0, gsys_FFSetDisabled);
