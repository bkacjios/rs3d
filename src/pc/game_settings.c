// src/pc/game_settings.c: GAME service [6]/[7]: reading and writing the pilot's settings by
// category (what the Fett options screens use). Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/gsys.h"
#include "gsys/input.h"
#include "main/game.h"
#include <string.h>
#include "pc/option_pages.h"
#include "Libs/insane/source/clami/value.h"


// Tables of the options screens, indexed by device (0 joystick, 1 mouse, 2.. keyboard etc.):
// u16 lists of the actions / axes / options that the device offers (0 = none).
RE_VAR(0x00603490, u16*[6], g_OptBindingLists);  // [5]
RE_VAR(0x006034A8, u16*[6], g_OptAxisLists);  // [5] (2 used)
RE_VAR(0x006034C0, u16*[6], g_OptDeviceLists);  // [5] (2 used)

RE_FUNC(0x0046829C, s32, __cdecl, Ctrl_ButtonBitIndex, (u32 mask));
RE_FUNC(0x004DAAA2, void, __cdecl, Roster_Query, (s32 what, s32 index, s32 field, u32* out));
RE_FUNC(0x004DB2DF, void, __cdecl, Roster_Scan, (void));
RE_FUNC(0x004DAC97, void, __cdecl, Roster_Command, (s32 op, s32 index, s32 flag, s32 arg));
RE_FUNC(0x004DB037, void, __cdecl, Roster_SaveCurrentPlayer, (void));
RE_FUNC(0x004DA20B, void, __cdecl, Settings_Apply, (void));
RE_FUNC(0x0059E470, int, __cdecl, CRT_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x004EF02A, void*, __cdecl, obj_ObjectFind, (const char* name));
RE_FUNC(0x004ECD46, s32, __cdecl, obj_ObjectSetVal, (void* obj, s32 msg, s32 a, s32 b, s32 c, s32 d));
RE_FUNC(0x0048CD2A, char*, __cdecl, TextRes_GetString, (s32 index));
RE_FUNC(0x004DD400, void, __cdecl, Str_TitleCase, (char* s));

#define g_ExplainText    RE_ARRAY(0x006530C0, char)           // text currently shown (0x64 bytes)
// Fixed help lines of the front end buttons: {button name, text}, ends with a NULL name (text NULL = none).
// The explanations: pairs of pointers in the original's data, the button's name and the text. NULL ends them.
static const char* Explain_String(s32 entry, s32 part)
{
    u32 word = RE_IMAGE(0x006056E8, u32)[entry * 2 + part];
    return word ? (const char*)RE_IMAGE_PTR(word) : NULL;
}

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
#ifdef RE_MODS_PAGE
    if (category == OPTION_CATEGORY && a >= OPTION_MODS && a <= OPTION_MODS_RESTART)
        return option_GetMod(a, b, out);
#endif
#ifdef RE_OPTION_PAGES
    if (category == OPTION_CATEGORY)
#ifdef RE_ASK_FIELD
    {
        if (a == OPTION_KEYBOARD) {
            *out = (u32)keyboard_FieldResult();
            return 0;
        }
        return option_Get(a, out);
    }
#else
        return option_Get(a, out);
#endif
#endif
    ProfileSettings* st = &g_Settings;
    if (category == SETCAT_DEFAULTS) {
        s32 kind = a;
        s32 dev = b;
        s32 entry = c;
        switch (kind) {
        case SETCAT_BINDINGS: {
            const u16* list = g_OptBindingLists[dev];
#ifdef RE_ENHANCEMENTS
            if (dev == 0 && pad_IsSelected()) {
                *out = pad_DefaultBinding(entry);
                break;
            }
#endif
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
        case SETCAT_AXES: {
            const u16* list = g_OptAxisLists[dev];
#ifdef RE_ENHANCEMENTS
            if (dev == 0 && pad_IsSelected()) {
                *out = pad_DefaultAxis(entry);
                break;
            }
#endif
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
        case SETCAT_DEVICES: {
            u16* list = g_OptDeviceLists[dev];
            if (list == NULL) {
                *out = 0;
            } else {
                // Quirk: the original leaves ok unset for joystick entries other than 0 and 5 and mouse entries
                // other than 0. Its only caller (Settings_ResetDefaults) calls Game_SetSetting in between, whose
                // call of Settings_Apply saves ebp over that byte: not 0 (unless the frame address ends in 00),
                // so these entries count as available. Checked with tests/frontend_emu/t_reset.py.
                u8 ok = 1;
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
        case SETCAT_VIDEO:
            *out = g_OptVideo[dev];
            break;
        case SETCAT_AUDIO:
            *out = g_OptAudio[dev];
            break;
        case SETCAT_GENERAL:
            if (dev < 5) {
                *out = g_OptGeneral[dev];
            } else if (dev == 6) {
                g_GameInfo.progressFlags = 0;
                g_GameInfo.progressFlags2 = 0;
            }
            break;
        }
    } else {
        switch (category) {
        case SETCAT_BINDINGS: *out = st->bindings[a][b]; break;
        case SETCAT_AXES: *out = st->axes[a][b]; break;
        case SETCAT_DEVICES: *out = st->deviceOptions[a][b]; break;
        case SETCAT_VIDEO: *out = (&st->resolutionId)[a]; break;
        case SETCAT_AUDIO: *out = ((u32*)st)[a]; break;
        case SETCAT_GENERAL:
            if (a < 5) {
                *out = st->generalOption[a];
            } else if (a == 6) {
                g_GameInfo.progressFlags = st->passcodeMask[0];
                g_GameInfo.progressFlags2 = st->passcodeMask[1];
            }
            break;
        case SETCAT_ROSTER:
            Roster_Query(a, b, c, out);
            break;
        case SETCAT_SCAN:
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
#ifdef RE_MODS_PAGE
    if (category == OPTION_CATEGORY && a >= OPTION_MODS && a <= OPTION_MODS_RESTART)
        return option_SetMod(a, b, (s32)value);
#endif
#ifdef RE_OPTION_PAGES
    if (category == OPTION_CATEGORY)
#ifdef RE_ASK_FIELD
    {
        if (a == OPTION_KEYBOARD) {   // value: the field's text, b: its longest, c: a passcode
            keyboard_AskField(Clami_PointerOfValue((s32)value), b, c != 0);
            return 0;
        }
        return option_Set(a, (s32)value);
    }
#else
        return option_Set(a, (s32)value);
#endif
#endif
    if (category != SETCAT_ROSTER && category != SETCAT_SAVE)
        g_SettingsClean = 0;
    ProfileSettings* st = &g_Settings;
    switch (category) {
    case SETCAT_BINDINGS: st->bindings[a][b] = (u16)value; break;
    case SETCAT_AXES: st->axes[a][b] = (u16)value; break;
    case SETCAT_DEVICES: st->deviceOptions[a][b] = (u16)value; break;
    case SETCAT_VIDEO: (&st->resolutionId)[a] = value; break;
    case SETCAT_AUDIO: ((u32*)st)[a] = value; break;
    case SETCAT_GENERAL:
        if (a < 5) {
            st->generalOption[a] = value;
        } else if (a == 6) {
            st->passcodeMask[0] = g_GameInfo.progressFlags;
            st->passcodeMask[1] = g_GameInfo.progressFlags2;
        }
        break;
    case SETCAT_ROSTER:
        Roster_Command(a, b, c, value);
        break;
    case SETCAT_SAVE:
        Roster_SaveCurrentPlayer();
        break;
    }
    Settings_Apply();
    return 0;
}
RE_HOOK(0x004DCF42, Game_SetSetting);

// 004dd0d2: GAME[10]: sets the help line ("expline" object) for the hovered front end button,
// `buttonName` (NULL clears it). Looks the name up in g_ExplainTable; "player_<n>" and
// "selected_player_box" show the pilot's rank text and name. The name is remembered in
// g_ExplainText so that an unchanged button does nothing; unknown names clear the line.
// Always returns 0.
s32 __cdecl Game_SetExplainLine(char* buttonName)
{
    char text[0x98];
    char player[0x18];
    if (!g_ExplainEnabled) {
        g_ExplainText[0] = '\0';
        return 0;
    }
    bool found = false;
    s32 idx;
    if (buttonName != NULL) {
        if (strcmp(buttonName, g_ExplainText) == 0) {
            found = true;                       // already showing it
        } else {
#ifdef RE_OPTION_PAGES
            const char* help = strncmp(buttonName, "passcode_", 9) == 0 ? option_Help(buttonName) : NULL;   // ours instead of the original's
#else
            const char* help = NULL;
#endif
            for (idx = 0; help == NULL && Explain_String(idx, 0) != NULL; idx++) {
                if (strcmp(Explain_String(idx, 0), buttonName) == 0 && Explain_String(idx, 1) != NULL) {
                    void* obj = obj_ObjectFind("expline");
                    if (obj != NULL)
                        obj_ObjectSetVal(obj, 2, Clami_ValueOfPointer(Explain_String(idx, 1)), 0, 0, 0);
                    found = true;
                    break;
                }
            }
#ifdef RE_OPTION_PAGES
            if (!found && help == NULL)
                help = option_Help(buttonName);
            if (help != NULL) {
                void* obj = obj_ObjectFind("expline");
                if (obj != NULL)
                    obj_ObjectSetVal(obj, 2, Clami_ValueOfPointer(help), 0, 0, 0);
                found = true;
            }
#endif
            if (!found && g_PlayerCount != 0) {
                for (idx = 0; idx < g_PlayerCount; idx++) {
                    CRT_sprintf(player, "player_%d", idx + 1);
                    if (strcmp(player, buttonName) == 0) {
                        found = true;
                        break;
                    }
                }
                if (!found && strcmp("selected_player_box", buttonName) == 0) {
                    idx = g_CurrentPlayer;
                    found = true;
                }
                if (found) {
                    void* obj = obj_ObjectFind("expline");   // not checked for NULL, as in the original
                    RosterEntry* pilot = &g_Roster[idx];
                    if (pilot->progress.missionsCompleted > 0) {
                        CRT_sprintf(text, "%s, %s", TextRes_GetString(pilot->progress.missionsCompleted),
                                    pilot->progress.timestamp);
                    } else {
                        // (the original tests > 15 here, which cannot be true for 0; that branch
                        // formatted "%s, %s" with string 15 and the timestamp)
                        strcpy(text, TextRes_GetString(0));
                    }
                    Str_TitleCase(text);
                    obj_ObjectSetVal(obj, 2, Clami_ValueOfPointer(text), 0, 0, 0);
                }
            }
        }
        strcpy(g_ExplainText, buttonName);
    } else {
        g_ExplainText[0] = '\0';
    }
    if (!found) {
        void* obj = obj_ObjectFind("expline");
        if (obj != NULL)
            obj_ObjectSetVal(obj, 2, Clami_ValueOfPointer(""), 0, 0, 0);
    }
    return 0;
}
RE_HOOK(0x004DD0D2, Game_SetExplainLine);

RE_VAR_DATA(0x00603490, 0x18, u16*[6], g_OptBindingLists,
{
    (u16*)RE_ADDR(0x006032E0), (u16*)RE_ADDR(0x00603328), (u16*)RE_ADDR(0x00603370), (u16*)RE_ADDR(0x006033B8),
    (u16*)RE_ADDR(0x00603400),
});

RE_VAR_DATA(0x006034A8, 0x18, u16*[6], g_OptAxisLists,
{
    (u16*)RE_ADDR(0x00603450), (u16*)RE_ADDR(0x00603460),
});

RE_VAR_DATA(0x006034C0, 0x18, u16*[6], g_OptDeviceLists,
{
    (u16*)RE_ADDR(0x00603470), (u16*)RE_ADDR(0x00603480),
});
