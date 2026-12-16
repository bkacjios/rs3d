// src/pc/game_settings.c (platform): GAME service [6]/[7]: reading and writing the pilot's settings by
// category (what the Fett options screens use). Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "platform/base.h"
#include "platform/gsys.h"
#include "platform/input.h"
#include "platform/game.h"

#define g_Settings       RE_GLOBAL(0x007035E0, ProfileSettings)
#define g_SettingsClean  RE_GLOBAL(0x00602CCC, u8)           // cleared by every write that is not a roster command
#define g_InputDevices   RE_GLOBAL(0x00704280, GsysInputDevices)
#define g_SelectedJoystick RE_GLOBAL(0x0064AED4, u8)
#define g_GameInfo       RE_GLOBAL(0x00704220, GameInfo)

// Tables of the options screens, indexed by device (0 joystick, 1 mouse, 2.. keyboard etc.):
// u16 lists of the actions / axes / options that the device offers (0 = none).
#define g_OptBindingLists RE_ARRAY(0x00603490, u16*)         // [5]
#define g_OptAxisLists    RE_ARRAY(0x006034A8, u16*)         // [5] (2 used)
#define g_OptDeviceLists  RE_ARRAY(0x006034C0, u16*)         // [5] (2 used)
#define g_OptGeneral      RE_ARRAY(0x00603508, u32)          // category 5 defaults, [5]
#define g_OptVideo        RE_ARRAY(0x006034F0, u32)          // category 3 defaults
#define g_OptAudio        RE_ARRAY(0x006034D8, u32)          // category 4 defaults

RE_FUNC(0x0046829C, s32, __cdecl, Ctrl_ButtonBitIndex, (u32 mask));
RE_FUNC(0x004DAAA2, void, __cdecl, Roster_Query, (s32 what, s32 index, s32 field, u32* out));
RE_FUNC(0x004DB2DF, void, __cdecl, Roster_Scan, (void));
RE_FUNC(0x004DAC97, void, __cdecl, Roster_Command, (s32 op, s32 index, s32 flag, s32 arg));
RE_FUNC(0x004DB037, void, __cdecl, Roster_SaveCurrentPlayer, (void));
RE_FUNC(0x004DA20B, void, __cdecl, Settings_Apply, (void));

_Static_assert(sizeof(GsysJoystickInfo) == 0x108, "joystick info stride");

// 004dca88: GAME[6] get; the value goes to *out (u32), the result is always 0.
//   category 9: what the options screens may offer. a = kind (0 bindable buttons, 1 axes, 2 device
//     options, 3 video, 4 audio, 5 general), b = device (0 joystick, 1 mouse), c = entry. *out is the
//     entry's code, or 0 when the selected device cannot do it.
//   0 bindings[a][b], 1 axes[a][b], 2 deviceOptions[a][b], 3 words from resolutionId, 4 words from
//   volume[0], 5 general options (a == 6 copies the passcode mask to the game's progress flags),
//   6 roster query (a, b, c), 8 roster rescan; 7 does nothing.
s32 __cdecl Game_GetSetting(s32 category, s32 a, s32 b, s32 c, u32* out)
{
    ProfileSettings* st = &g_Settings;
    if (category == 9) {
        s32 kind = a;
        s32 dev = b;
        s32 entry = c;
        switch (kind) {
        case 0: {
            u16* list = g_OptBindingLists[dev];
            if (list == NULL || list[entry] == 0) {
                *out = 0;
            } else if (dev == 0 || dev == 1) {
                u8 limit = 0;
                s32 bit = Ctrl_ButtonBitIndex(list[entry]);
                *out = 0;
                if (dev == 1) {
                    limit = g_InputDevices.mouse.buttons;
                } else {
                    // a joystick with a hat may also bind the hat codes 0x1000..0x8000
                    GsysJoystickInfo* joy = &g_InputDevices.joysticks[g_SelectedJoystick];
                    if (joy->povs != 0 && list[entry] >= 0x1000 && list[entry] <= 0x8000)
                        *out = list[entry];
                    else
                        limit = joy->buttons;
                }
                if (bit < (s32)limit && *out == 0)
                    *out = list[entry];
            } else {
                *out = list[entry];
            }
            break;
        }
        case 1: {
            u16* list = g_OptAxisLists[dev];
            if (list == NULL) {
                *out = 0;
            } else {
                u8 ok;
                if (dev == 0)    // axis present on the selected joystick; only the low byte of the test is kept
                    ok = (u8)((1u << ((list[entry] - 1) & 31)) & g_InputDevices.joysticks[g_SelectedJoystick].axisMask);
                else
                    ok = 1;
                *out = ok ? list[entry] : 0;
            }
            break;
        }
        case 2: {
            u16* list = g_OptDeviceLists[dev];
            if (list == NULL) {
                *out = 0;
            } else {
                // The original leaves ok undefined for entries other than 0 and 5 (joystick) or 0
                // (mouse); treated as "not available" here.
                u8 ok = 0;
                if (dev == 0) {
                    GsysJoystickInfo* joy = &g_InputDevices.joysticks[g_SelectedJoystick];
                    if (entry == 0)
                        ok = joy->present;
                    else if (entry == 5)
                        ok = joy->forceFeedback;
                } else if (dev == 1) {
                    if (entry == 0)
                        ok = g_InputDevices.mouse.present;
                } else {
                    ok = 1;
                }
                *out = ok ? list[entry] : 0;
            }
            break;
        }
        case 3:
            *out = g_OptVideo[dev];
            break;
        case 4:
            *out = g_OptAudio[dev];
            break;
        case 5:
            if (dev < 5) {
                *out = g_OptGeneral[dev];
            } else if (dev == 6) {
                g_GameInfo.progressFlags = 0;
                g_GameInfo.unk_2c = 0;
            }
            break;
        }
    } else {
        switch (category) {
        case 0: *out = st->bindings[a][b]; break;
        case 1: *out = st->axes[a][b]; break;
        case 2: *out = st->deviceOptions[a][b]; break;
        case 3: *out = (&st->resolutionId)[a]; break;
        case 4: *out = ((u32*)st)[a]; break;
        case 5:
            if (a < 5) {
                *out = st->generalOption[a];
            } else if (a == 6) {
                g_GameInfo.progressFlags = st->passcodeMask[0];
                g_GameInfo.unk_2c = st->passcodeMask[1];
            }
            break;
        case 6:
            Roster_Query(a, b, c, out);
            break;
        case 8:
            Roster_Scan();
            break;
        }
    }
    return 0;
}
RE_HOOK(0x004DCA88, Game_GetSetting);

// 004dcf42: GAME[7] set; stores `value` like Game_GetSetting reads (categories 0..5 write the
// settings, 6 is a roster command (a, b, c, value), 7 saves the current pilot) and applies them.
// Everything but 6 and 7 marks the settings as changed. Returns 0.
s32 __cdecl Game_SetSetting(s32 category, s32 a, s32 b, s32 c, u32 value)
{
    if (category != 6 && category != 7)
        g_SettingsClean = 0;
    ProfileSettings* st = &g_Settings;
    switch (category) {
    case 0: st->bindings[a][b] = (u16)value; break;
    case 1: st->axes[a][b] = (u16)value; break;
    case 2: st->deviceOptions[a][b] = (u16)value; break;
    case 3: (&st->resolutionId)[a] = value; break;
    case 4: ((u32*)st)[a] = value; break;
    case 5:
        if (a < 5) {
            st->generalOption[a] = value;
        } else if (a == 6) {
            st->passcodeMask[0] = g_GameInfo.progressFlags;
            st->passcodeMask[1] = g_GameInfo.unk_2c;
        }
        break;
    case 6:
        Roster_Command(a, b, c, value);
        break;
    case 7:
        Roster_SaveCurrentPlayer();
        break;
    }
    Settings_Apply();
    return 0;
}
RE_HOOK(0x004DCF42, Game_SetSetting);
