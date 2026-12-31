// RE_ENHANCEMENTS: master volume on the audio page, the pad's own names on the joystick page. Also what it shares with the video page (RE_MODERN_RENDERER,
// bgfx_glue/modern_options.c): the saved settings and the change of a page while it is loaded.
//
// The pages are view files of the game (config\audio_P.slb, docs/fett.md section 6), and they stay as they are on the disk:
// option_PatchView changes the text while FettView_Load reads it. The added script reads and sets the options through
// GetGameData and SetGameData with a category of our own (OPTION_CATEGORY, game_settings.c).
// The options belong to the machine and not to a pilot: they are in HKEY_CURRENT_USER, which needs no administrator (with
// RE_SDL in rogue_re.ini).
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "re/hook.h"
#include "pc/option_pages.h"
#include "Libs/insane/source/clami/value.h"
#ifdef RE_OPTION_PAGES
#include "Libs/insane/source/FILE/file.h"
#include "main/game.h"
#include "gsys/input.h"
#include "sdl/gyro.h"
#include "sdl/registry.h"
#ifdef __ANDROID__
#include "linux/touch.h"
#include "vr/vr.h"
#endif
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

// ---- registry ----

void option_Save(const char* name, unsigned type, const void* data, unsigned size)
{
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, RE_OPTIONS_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL) != 0)
        return;
    RegSetValueExA(key, name, 0, type, data, size);
    RegCloseKey(key);
}

int option_Load(const char* name, unsigned type, void* data, unsigned size)
{
    HKEY key;
    DWORD got = 0, len = size;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, RE_OPTIONS_KEY, 0, KEY_QUERY_VALUE, &key) != 0)
        return 0;
    const int ok = RegQueryValueExA(key, name, NULL, &got, data, &len) == 0 && got == type && len != 0;
    RegCloseKey(key);
    return ok;
}

void option_Forget(const char* name)
{
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, RE_OPTIONS_KEY, 0, KEY_SET_VALUE, &key) == 0) {
        RegDeleteValueA(key, name);
        RegCloseKey(key);
    }
}

// ---- master volume ----

#ifdef RE_ENHANCEMENTS
static volatile s32 s_volume = -1;        // -1: not read yet
static int s_volumeChanged;               // and not saved yet

s32 option_MasterVolume(void)
{
    if (s_volume < 0) {
        DWORD v;
        s_volume = option_Load("MasterVolume", REG_DWORD, &v, sizeof v) && v <= 127 ? (s32)v : 127;
    }
    return s_volume;
}

void option_SetMasterVolume(s32 volume)
{
    volume = volume < 0 ? 0 : volume > 127 ? 127 : volume;
    if (volume != option_MasterVolume()) {
        s_volume = volume;
        s_volumeChanged = 1;
    }
}

void option_SaveMasterVolume(void)
{
    if (!s_volumeChanged)
        return;
    const DWORD v = (DWORD)s_volume;
    s_volumeChanged = 0;
    option_Save("MasterVolume", REG_DWORD, &v, sizeof v);
}

// ---- wide screens ----

// hal_InitCommon and menuScale_Pick: on a wide screen missions, the hangar and the level select show more at the sides,
// or, off, the original's 4:3 picture is stretched over it. From the next mode: a mission, or the menus' next size.
static volatile s32 s_wide = -1;          // -1: not read yet

static s32 s_fullDetail = -1;
int option_FullDetail(void)
{
    if (s_fullDetail < 0) {
        DWORD v;
        s_fullDetail = option_Load("FullDetail", REG_DWORD, &v, sizeof v) ? v != 0 : 0;
    }
    return s_fullDetail;
}

static s32 s_fullModels = -1;
int option_FullModels(void)
{
    if (s_fullModels < 0) {
        DWORD v;
        s_fullModels = option_Load("FullModels", REG_DWORD, &v, sizeof v) ? v != 0 : 0;
    }
    return s_fullModels;
}

int option_WideScreen(void)
{
    if (s_wide < 0) {
        DWORD v;
        s_wide = option_Load("WideScreen", REG_DWORD, &v, sizeof v) ? v != 0 : 1;
    }
    return s_wide;
}

// "LeadMarker" = 0 leaves out the marker that shows where to aim at a moving flyer (craft/xwing.c). It goes with the crosshairs.
int option_LeadMarker(void)
{
    static int on = -1;
    DWORD v;
    if (on < 0)
        on = option_Load("LeadMarker", REG_DWORD, &v, sizeof v) ? v != 0 : 1;
    return on;
}

// "AimAssist" = 0 leaves the player's lasers to the original's own help (craft/xwing.c, Lead_Aim).
int option_AimAssist(void)
{
    static int on = -1;
    DWORD v;
    if (on < 0)
        on = option_Load("AimAssist", REG_DWORD, &v, sizeof v) ? v != 0 : 1;
    return on;
}

static void SetWideScreen(int on)
{
    const DWORD v = on != 0;
    s_wide = (s32)v;
    option_Save("WideScreen", REG_DWORD, &v, sizeof v);
}
#endif

// ---- the sound device and the pad ----

int ds_DeviceCount(void);                   // musyx/ds.c: what DirectSound enumerated at the start
const char* ds_DeviceName(int i);
int ds_DeviceInUse(void);                   // -1: none

// The device picked on the audio page: a name ("AudioDevice"), as DirectSound lists them. ds_InitDirectSound tries it
// first, from the next start: the sound system is made once.
static int PickedAudioDevice(void)
{
    char name[0x104];
    if (!option_Load("AudioDevice", REG_SZ, name, sizeof name - 1))
        return -1;
    name[sizeof name - 1] = '\0';
    for (int i = 0; i < ds_DeviceCount(); i++)
        if (strcmp(ds_DeviceName(i), name) == 0)
            return i;
    return -1;
}

int option_AudioDeviceOrder(int n)
{
    const int picked = PickedAudioDevice();
    return picked < 0 ? n : n == 0 ? picked : n <= picked ? n - 1 : n;
}

static int s_audioPick = -1;                // the page's choice; -1: the one in use

static int AudioPick(void)
{
    if (s_audioPick < 0 || s_audioPick >= ds_DeviceCount())
        s_audioPick = ds_DeviceInUse() >= 0 ? ds_DeviceInUse() : 0;
    return s_audioPick;
}

static void NextAudioDevice(void)
{
    const int count = ds_DeviceCount();
    if (count == 0)
        return;
    s_audioPick = (AudioPick() + 1) % count;
    const char* name = ds_DeviceName(s_audioPick);
    option_Save("AudioDevice", REG_SZ, name, (unsigned)strlen(name) + 1);
}

// The pad: its name ("Pad") and which of the pads of that name it is ("PadNumber", 0: the first), as gsys_GetInputDeviceInfo
// names them. SDL's numbers for them change from one start to the next, the original's "JoystickGUID" with them.
#define g_JoystickCount    RE_GLOBAL(0x007ACFA9, u8)

static int Pads(void) { return g_JoystickCount < 4 ? g_JoystickCount : 4; }

// Which of the pads named as pad i it is.
static int PadNumber(int i)
{
    int n = 0;
    for (int k = 0; k < i; k++)
        n += strcmp(g_InputDevices.joysticks[k].name, g_InputDevices.joysticks[i].name) == 0;
    return n;
}

void option_PickPad(void)
{
    char name[0x100];
    DWORD number = 0;
    if (!option_Load("Pad", REG_SZ, name, sizeof name - 1))
        return;
    name[sizeof name - 1] = '\0';
    option_Load("PadNumber", REG_DWORD, &number, sizeof number);
    for (int i = 0; i < Pads(); i++)
        if (g_InputDevices.joysticks[i].present && strcmp(g_InputDevices.joysticks[i].name, name) == 0 &&
            PadNumber(i) == (int)number) {
            g_SelectedJoystick = (u8)i;
            return;
        }
}

// The next pad there is, at once: its controls are the pilot's joystick controls, the pad's own if the pilot did not
// change them (pad_UpdateUntouched).
void Settings_ApplyForceFeedback(void);     // pc_profile.c

static void NextPad(void)
{
    const int count = Pads();
    for (int k = 1; k <= count; k++) {
        const int i = (g_SelectedJoystick + k) % count;
        if (!g_InputDevices.joysticks[i].present)
            continue;
        g_SelectedJoystick = (u8)i;
        const DWORD number = (DWORD)PadNumber(i);
        option_Save("Pad", REG_SZ, g_InputDevices.joysticks[i].name, (unsigned)strlen(g_InputDevices.joysticks[i].name) + 1);
        option_Save("PadNumber", REG_DWORD, &number, sizeof number);
        pad_UpdateUntouched(&g_Settings);
        Settings_ApplyForceFeedback();
        return;
    }
}

static char s_deviceText[2][0x120];

// "label: name" in at most max characters, the name cut short with "..." if it is longer: the box shows one line.
static const char* DeviceText(char* out, const char* label, const char* name, int max)
{
    const int room = max - (int)strlen(label) - 2;
    if ((int)strlen(name) <= room)
        snprintf(out, sizeof s_deviceText[0], "%s: %s", label, name);
    else
        snprintf(out, sizeof s_deviceText[0], "%s: %.*s...", label, room - 3, name);
    return out;
}

// ---- what the pages' scripts ask ----

s32 option_Get(s32 what, u32* out)
{
#ifdef RE_ENHANCEMENTS
    if (what == OPTION_MASTER_VOLUME) {
        *out = (u32)option_MasterVolume();
        return 0;
    }
    if (what == OPTION_PAD) {
        *out = (u32)pad_IsSelected();
        return 0;
    }
    if (what == OPTION_WIDE_SCREEN) {
        *out = (u32)option_WideScreen();
        return 0;
    }
    if (what == OPTION_FULL_DETAIL) {
        *out = (u32)option_FullDetail();
        return 0;
    }
    if (what == OPTION_FULL_MODELS) {
        *out = (u32)option_FullModels();
        return 0;
    }
    if (what == OPTION_AUDIO_DEVICE) {
        *out = (u32)Clami_ValueOfPointer(DeviceText(s_deviceText[0], "Sound", ds_DeviceCount() ? ds_DeviceName(AudioPick()) : "none", 36));
        return 0;
    }
    if (what == OPTION_AUDIO_RESTART) {
        *out = ds_DeviceCount() != 0 && AudioPick() != ds_DeviceInUse();
        return 0;
    }
    if (what == OPTION_PAD_DEVICE) {
        const GsysJoystickInfo* joy = &g_InputDevices.joysticks[g_SelectedJoystick];
        const int there = g_SelectedJoystick < Pads() && joy->present;
        *out = (u32)Clami_ValueOfPointer(DeviceText(s_deviceText[1], "Controller", there ? joy->name : "none", 30));
        return 0;
    }
#ifdef RE_GYRO
    if (what == OPTION_GYRO || what == OPTION_GYRO_WHEN) {
        static const char* const strength[] = {"Gyro: Off", "Gyro: Low", "Gyro: Mid", "Gyro: High"};
        static const char* const when[] = {"Gyro always on", "Gyro on while L CLICK held", "Gyro off while L CLICK held",
                                         "Gyro on while PADDLE held", "Gyro off while PADDLE held"};
        *out = (u32)Clami_ValueOfPointer((void*)(what == OPTION_GYRO ? strength[gyro_Strength()] : when[gyro_When()]));
        return 0;
    }
    if (what == OPTION_GYRO_RESTART) {
        *out = (u32)gyro_NeedsRestart();
        return 0;
    }
#endif
#ifdef __ANDROID__
    if (what == OPTION_TOUCH) {
        *out = (u32)touch_Enabled();
        return 0;
    }
    if (what == OPTION_TOUCH_KEY) {
        *out = (u32)touch_Key();
        return 0;
    }
#endif
#endif
#ifdef RE_MODERN_RENDERER
    return modern_GetOption(what, out);
#else
    return 0;
#endif
}

s32 option_Set(s32 what, s32 value)
{
#ifdef RE_ENHANCEMENTS
    if (what == OPTION_MASTER_VOLUME) {
        option_SetMasterVolume(value);
        option_SaveMasterVolume();
        return 0;
    }
    if (what == OPTION_WIDE_SCREEN) {   // the page's check box: the other choice
        SetWideScreen(!option_WideScreen());
        return 0;
    }
    if (what == OPTION_FULL_DETAIL) {   // from the next frame
        const DWORD v = !option_FullDetail();
        s_fullDetail = (s32)v;
        option_Save("FullDetail", REG_DWORD, &v, sizeof v);
        return 0;
    }
    if (what == OPTION_FULL_MODELS) {
        const DWORD v = !option_FullModels();
        s_fullModels = (s32)v;
        option_Save("FullModels", REG_DWORD, &v, sizeof v);
        return 0;
    }
    if (what == OPTION_AUDIO_DEVICE) {
        NextAudioDevice();
        return 0;
    }
    if (what == OPTION_PAD_DEVICE) {
        NextPad();
        return 0;
    }
#ifdef RE_GYRO
    if (what == OPTION_GYRO || what == OPTION_GYRO_WHEN) {
        gyro_Next(what == OPTION_GYRO_WHEN);
        return 0;
    }
#endif
#ifdef __ANDROID__
    if (what == OPTION_TOUCH) {
        touch_Enable(!touch_Enabled());
        return 0;
    }
    if (what == OPTION_TOUCH_KEY) {
        touch_Wait(value);
        vr_PadWait(value);
        return 0;
    }
#endif
#endif
#ifdef RE_MODERN_RENDERER
    return modern_SetOption(what);
#else
    return 0;
#endif
}

const char* option_Help(const char* button)
{
#ifdef RE_MODS_PAGE
    if (option_ModHelp(button))
        return option_ModHelp(button);
#endif
#ifdef RE_ENHANCEMENTS
    if (strncmp(button, "passcode_", 9) == 0 && ((button[9] >= '1' && button[9] <= '4') || strcmp(button + 9, "select_box") == 0))
        return pad_IsSelected() ? "To remove a passcode: select it, then press X or SHIFT-DELETE." : NULL;
    if (strncmp(button, "master_volume_", 14) == 0)
        return "Adjust the volume of music, effects and voices together.";
    if (strcmp(button, "audiobox_3") == 0)
        return "Click to choose where the sound plays. From the next start.";
    if (strcmp(button, "joybox_25") == 0)
        return "Click to choose the joystick or pad that the game uses.";
    if (strcmp(button, "joybox_26") == 0)
        return "Show a stick and buttons in the missions while no gamepad is connected.";
    if (strcmp(button, "joybox_27") == 0)
        return "Steer by tilting: how far the ship turns with it.";
    if (strcmp(button, "joybox_28") == 0)
        return "Click to choose when tilting steers. L CLICK: press the left stick.";
#endif
#ifdef RE_MODERN_RENDERER
    return modern_OptionHelp(button);
#else
    return NULL;
#endif
}

// ---- changing the text of a page ----

// text, malloc'ed, with the edits done; or NULL, text freed, if one does not fit. count -1: every one there is.
char* option_EditText(char* text, const PageEdit* edits, u32 count, const char* name)
{
    for (u32 i = 0; text && i < count; i++) {
        const char *from = edits[i].from, *to = edits[i].to;
        const size_t a = strlen(from), b = strlen(to), size = strlen(text);
        int n = 0;
        for (const char* at = text; (at = strstr(at, from)) != NULL; at += a)
            n++;
        char* out = n == 0 || (edits[i].count >= 0 && n != (edits[i].count ? edits[i].count : 1))
                        ? NULL : malloc(size + (size_t)n * b + 1);
        if (!out) {
            re_Log("options: the %s page is another version, its options stay as they are (edit %u)\n", name, i);
        } else {
            char* o = out;
            const char *in = text, *at;
            while ((at = strstr(in, from)) != NULL) {
                memcpy(o, in, (size_t)(at - in));
                o += at - in;
                memcpy(o, to, b);
                o += b;
                in = at + a;
            }
            strcpy(o, in);
        }
        free(text);
        text = out;
    }
    return text;
}

#ifdef RE_FIXES
// A box that closes puts the pointer back on the button that opened it. The pages took button_currentButton for that one, which
// only the keys and the stick keep up to date: after a click the pointer went to some other button (on the pilot screen, CREATE).
// The object whose code ran last is the one that was pressed, with the mouse too.
#define PRESSED_BUTTON(var, indent) \
    {indent var " = button_currentButton;\n", \
     indent var " = button_getButtonNumber(obj_ObjectGetCurrent());\n" \
     indent "if (" var " == -1)\n" indent "   " var " = button_currentButton;\n"}
static const PageEdit s_boxEdits[] = {      // joystick, keyboard and mouse pages: the boxes that ask for a button or a key
    PRESSED_BUTTON("current_button_button", "   "),
};
#endif

// The file without its \r; the reader takes lines without it as well.
char* option_PageText(const char* file, u32 size)
{
    char* text = malloc(size + 1);
    u32 n = 0;
    for (u32 i = 0; text && i < size; i++)
        if (file[i] != '\r')
            text[n++] = file[i];
    if (text)
        text[n] = '\0';
    return text;
}

// ---- the audio page ----

#ifdef RE_ENHANCEMENTS
// The audio page after AddMasterSlider: the master slider is above the other three, which move down a little, the check boxes
// up. The script's slider mode works on audioData, whose size is the game's: it gets a variable of its own instead. (Not a pointer:
// the interpreter's += does not work through one.)
// Buttons 18 and 19 of the keyboard navigation are the new slider and its "off".
static const PageEdit s_audioEdits[] = {
    {"\tOBJLIST 55\n", "\tOBJLIST 61\n"},
    {"\t\t\t91 147 155 22\n", "\t\t\t91 128 155 22\n"},
    {"\t\t\t296 147 188 22\n", "\t\t\t296 128 188 22\n"},
    {"\t\t\t267 147 22 22\n", "\t\t\t267 128 22 22\n", 2},
    {"\t\t\t62 147 22 22\n", "\t\t\t62 128 22 22\n", 2},
    {"\t\t\t267 147 217 22\n", "\t\t\t267 128 217 22\n"},
    {"\t\t\t62 147 184 22\n", "\t\t\t62 128 184 22\n"},
    {"\t\t\t50 228 100 21\n", "\t\t\t50 219 100 21\n"},
    {"\t\t\t101 250 353 22\n", "\t\t\t101 242 353 22\n", 2},
    {"\t\t\t50 250 22 22\n", "\t\t\t50 242 22 22\n"},
    {"\t\t\t455 250 22 22\n", "\t\t\t455 242 22 22\n"},
    {"\t\t\t73 250 27 22\n", "\t\t\t73 242 27 22\n"},
    {"\t\t\t50 278 132 21\n", "\t\t\t50 273 132 21\n"},
    {"\t\t\t101 300 353 22\n", "\t\t\t101 296 353 22\n", 2},
    {"\t\t\t50 300 22 22\n", "\t\t\t50 296 22 22\n"},
    {"\t\t\t455 300 22 22\n", "\t\t\t455 296 22 22\n"},
    {"\t\t\t73 300 27 22\n", "\t\t\t73 296 27 22\n"},
    {"      GetGameData(GET_DEFAULT,AUDIO,i,0,&audioData[i]);\n",
     "      GetGameData(GET_DEFAULT,AUDIO,i,0,&audioData[i]);\n   set_master(127);\n"},
    {"long slider_old_value;\n",
     "long slider_old_value;\nlong slider_value;\nlong master_volume;\n"},
    {"long slider_names[9]={", "long slider_names[12]={"},
    {"\"voice_volume_light\", VOICE_VOLUME};",
     "\"voice_volume_light\", VOICE_VOLUME,\n   \"master_volume_dark\",\"master_volume_light\", 0};"},
    {"long NUM_NAV_BUTTONS = 18;", "long NUM_NAV_BUTTONS = 20;"},
    {"      \"voice_volume_off\"\n   };",
     "      \"voice_volume_off\",\n      \"master_volume_dark\",\n      \"master_volume_off\"\n   };"},
    {"1,2,3,4,5,6,7,8,9,11,10,12,15,13,16,14,17,0};", "1,2,3,4,5,6,7,8,9,11,19,10,16,17,0,12,13,14,15,18};"},
    {"nav_move_10[4] = {2,6,12,11};", "nav_move_10[4] = {2,6,18,11};"},
    {"nav_move_11[4] = {1,10,15,6};", "nav_move_11[4] = {1,10,19,6};"},
    {"nav_move_12[4] = {10,7,13,15};", "nav_move_12[4] = {18,7,13,15};"},
    {"nav_move_15[4] = {11,12,16,7};",
     "nav_move_15[4] = {19,12,16,7};\nlong nav_move_18[4] = {10,7,12,19};\nlong nav_move_19[4] = {11,18,15,7};"},
    {"nav_move_15,nav_move_16,nav_move_17", "nav_move_15,nav_move_16,nav_move_17,\n      nav_move_18,nav_move_19"},
    {"// Turns on slider mode so you can adjust volume with keyboard/joystick.\n",
     "long set_master(long volume)\n{\n   master_volume = volume;\n   SetGameData(100,6,0,0,volume);\n}\n"
     "// Sets and plays the volume that slider mode has changed.\n"
     "long apply_slider(long i)\n{\n   if (slider_number == 3)\n      set_master(slider_value);\n   else\n   {\n"
     "      audioData[i] = slider_value;\n      TestVolume(i, slider_value, TRUE);\n   }\n}\n"
     "// Turns on slider mode so you can adjust volume with keyboard/joystick.\n"},
    {"      slider_old_value = audioData[slider_names[(slider_number*3)+2]];\n",
     "      if (slider_number == 3)\n         slider_value = master_volume;\n      else\n"
     "         slider_value = audioData[slider_names[(slider_number*3)+2]];\n      slider_old_value = slider_value;\n"},
    {"      button_hiliteButton(12+slider_number);\n",
     "      if (slider_number == 3)\n         button_hiliteButton(18);\n      else\n"
     "         button_hiliteButton(12+slider_number);\n"},
    {"   if ((but>=12)&&(but<=14))\n",
     "   if (but==18)\n   {\n      sou_SoundStart(135,127,64,0);\n      enable_slider_mode(TRUE,3);\n      return(TRUE);\n   }\n"
     "   if ((but>=12)&&(but<=14))\n"},
    {"   TestVolume(MUSIC_VOLUME, audioData[MUSIC_VOLUME], FALSE);\n",
     "   GetGameData(100,6,0,0,&master_volume);\n"
     "   setDarkener(\"master_volume_light\", \"master_volume_dark\", 0, 127, master_volume);\n"
     "   TestVolume(MUSIC_VOLUME, audioData[MUSIC_VOLUME], FALSE);\n"},
    {"long display_list_length = 30;", "long display_list_length = 40;"},
    {"      \"voice_volume_more\",    1\n",
     "      \"voice_volume_more\",    1,\n\n      \"master_volume_less\",    1,\n      \"master_volume_off\",     1,\n"
     "      \"master_volume_light\",   0,\n      \"master_volume_dark\",    1,\n      \"master_volume_more\",    1\n"},
    // slider mode, in the loop
    {"         audioData[i] += move_direction;\n", "         slider_value += move_direction;\n"},
    {"if (audioData[i]<0) audioData[i] = 0;", "if (slider_value<0) slider_value = 0;"},
    {"if (audioData[i]>127) audioData[i] = 127;", "if (slider_value>127) slider_value = 127;"},
    {"            0,127,audioData[i]);\n", "            0,127,slider_value);\n", 2},
    {"         TestVolume(i, audioData[i], TRUE);\n", "         apply_slider(i);\n", 2},
    {"         audioData[i] = slider_old_value;\n", "         slider_value = slider_old_value;\n"},
};

// A box that shows a choice and goes on to the next on a click, as the video page's: name, x, y, width; fn: what a click runs.
#define CHOICE_BOX(name, x, y, w, fn) CHOICE_BOX_TEXT(name, x, y, w, fn, "")
#define CHOICE_BOX_TEXT(name, x, y, w, fn, text)                                                                             \
    "\t\tOBJECT " name "\n\t\t\tTEXT  1\n\t\t\t" x " " y " " w " 22\n\t\t\t254 159 354 159 354 259 254 259\n"           \
    "\t\t\t1 8209 0 0 0\n\t\t\t1 0 ff738200\n\t\t\tffb8ff00 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n"                \
    "   FCODE Object Code\n      FCSTART -----------------\n{\n   " fn "();\n}\n      FCEND -------------------\n"        \
    "\t\t\tTEXT\n\t\t\t\t514 ffff8080 ff00afff 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"           \
    "\t\t\t   TSTART\n" text "\n\t\t\t   TEND\n"

// The sound device, after s_audioEdits: a box (audiobox_3, button 20 of the keyboard navigation) right of the page's title,
// above the check boxes. DisplayButtons shows and hides it with the other audioboxes.
static const PageEdit s_audioDeviceEdits[] = {
    {"\tOBJLIST 61\n", "\tOBJLIST 62\n"},
    {"\t\tOBJECT popup_cover_box\n", CHOICE_BOX("audiobox_3", "200", "90", "284", "next_audio_device") "\t\tOBJECT popup_cover_box\n"},
    {"   make_rollers();\n",
     "   make_rollers();\n   roller_registerRoller(\"audiobox_3\",\"audiobox_3\",\"audiobox_3\",\n"
     "      global_rollover_plain_color,global_rollover_hilite_color);\n   show_audio_device();\n"},
    {"// Main enter code.\n",
     "// The sound device's box (GetGameData 100, 14); a click picks the next, used from the next start (100, 15).\n"
     "long show_audio_device()\n{\n   long text;\n   GetGameData(100,14,0,0,&text);\n"
     "   obj_ObjectSetVal(obj_ObjectFind(\"audiobox_3\"),TEXT_SETVAL_source_text,text,0,0,0);\n}\n"
     "long next_audio_device()\n{\n   long restart;\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,14,0,0,1);\n"
     "   show_audio_device();\n   GetGameData(100,15,0,0,&restart);\n   if (restart)\n"
     "      start_flashy_explanation(\"Restart the game to use this sound device.\",5000);\n"
     "   else\n      stop_flashy_explanation();\n}\n\n// Main enter code.\n"},
    {"long NUM_NAV_BUTTONS = 20;", "long NUM_NAV_BUTTONS = 21;"},
    {"      \"master_volume_off\"\n   };", "      \"master_volume_off\",\n      \"audiobox_3\"\n   };"},
    {"1,2,3,4,5,6,7,8,9,11,19,10,16,17,0,12,13,14,15,18};", "1,2,3,4,5,6,7,8,9,20,19,10,16,17,0,12,13,14,15,18,11};"},
    {"nav_move_2[4] = {14,3,10,1};", "nav_move_2[4] = {14,3,20,1};"},
    {"nav_move_3[4] = {14,4,10,2};", "nav_move_3[4] = {14,4,20,2};"},
    {"nav_move_10[4] = {2,6,18,11};", "nav_move_10[4] = {20,6,18,11};"},
    {"nav_move_11[4] = {1,10,19,6};", "nav_move_11[4] = {20,10,19,6};"},
    {"long nav_move_19[4] = {11,18,15,7};", "long nav_move_19[4] = {11,18,15,7};\nlong nav_move_20[4] = {2,5,10,11};"},
    {"      nav_move_18,nav_move_19", "      nav_move_18,nav_move_19,nav_move_20"},
};

// The music slider's objects to the master's.
static const PageEdit s_masterEdits[] = {
    {"\t\t\t50 228 100 21\n", "\t\t\t50 165 120 21\n"},
    {"\t\t\t101 250 353 22\n", "\t\t\t101 188 353 22\n", 2},
    {"\t\t\t50 250 22 22\n", "\t\t\t50 188 22 22\n"},
    {"\t\t\t455 250 22 22\n", "\t\t\t455 188 22 22\n"},
    {"\t\t\t73 250 27 22\n", "\t\t\t73 188 27 22\n"},
    {"\t\tOBJECT 7\n", "\t\tOBJECT 9\n"},
    {"\nMusic Volume\n", "\nMaster Volume\n"},
    {"TestVolume(MUSIC_VOLUME, audioData[MUSIC_VOLUME], TRUE);", "set_master(master_volume);", -1},
    {"audioData[MUSIC_VOLUME]", "master_volume", -1},
    {"music_volume_", "master_volume_", -1},
};

// The audio page with the objects of a fourth slider, made from those of the music slider. Frees text.
static char* AddMasterSlider(char* text)
{
    // the bar, then the title, arrows and "off"
    static const char* const parts[2][2] = {{"\t\tOBJECT music_volume_dark\n", "\t\tOBJECT voice_volume_dark\n"},
                                            {"\t\tOBJECT 7\n", "\t\tOBJECT 8\n"}};
    static const char before[] = "\t\tOBJECT popup_cover_box\n";
    const char* at = text ? strstr(text, before) : NULL;
    char* added = text ? malloc(strlen(text) + 1) : NULL;
    char* out = NULL;
    if (added) {
        added[0] = '\0';
        for (int i = 0; i < 2; i++) {
            const char* a = strstr(text, parts[i][0]);
            const char* b = a ? strstr(a, parts[i][1]) : NULL;
            if (b)
                strncat(added, a, (size_t)(b - a));
        }
        added = option_EditText(added, s_masterEdits, sizeof s_masterEdits / sizeof *s_masterEdits, "audio");
    }
    if (at && added && (out = malloc(strlen(text) + strlen(added) + 1)) != NULL) {
        const size_t head = (size_t)(at - text);
        memcpy(out, text, head);
        strcpy(out + head, added);
        strcat(out, at);
    }
    free(added);
    free(text);
    return out;
}

// The edited text of the page, or NULL if it is not the file we know.
static char* EditAudioPage(const char* file, u32 size)
{
    char* text = option_EditText(AddMasterSlider(option_PageText(file, size)), s_audioEdits,
                                 sizeof s_audioEdits / sizeof *s_audioEdits, "audio");
    return option_EditText(text, s_audioDeviceEdits, sizeof s_audioDeviceEdits / sizeof *s_audioDeviceEdits, "audio");
}
#endif

#ifdef RE_ENHANCEMENTS
// The joystick page names the buttons of an Xbox-style pad (pad_IsSelected) A, B, X, Y, LB and so on, its hat the D-pad and
// its axes the sticks and triggers, instead of "BUTTON 3" or "X AXIS": short and in capitals like those, the boxes are narrow. The script asks GetGameData(100, OPTION_PAD).
#if defined RE_S30 || defined __3DS__   // the pad's buttons go by their place (sdl/input.c), and these are the labels there
#define PAD_FACE_NAMES "\"B\",\"A\",\"Y\",\"X\""
#else
#define PAD_FACE_NAMES "\"A\",\"B\",\"X\",\"Y\""
#endif
#ifdef __3DS__  // L and R are the triggers (linux/window.c)
#define PAD_OTHER_NAMES "\"ZL\",\"ZR\",\"SELECT\",\"START\",\n      \"L CLICK\",\"R CLICK\",\"L\",\"R\""
#define PAD_TRIGGERS    "\"L/R\""
#else
#define PAD_OTHER_NAMES "\"LB\",\"RB\",\"BACK\",\"START\",\n      \"L CLICK\",\"R CLICK\",\"LT\",\"RT\""
#define PAD_TRIGGERS    "\"LT/RT\""
#endif
static const PageEdit s_joystickEdits[] = {
    {"// Displays or hides the objects on the screen.\n"
     "long enableThings",
     "// The names of an Xbox-style pad's buttons, D-pad and axes, when one is selected (GetGameData 100, 7).\n"
     "long pad_button_names[12]={" PAD_FACE_NAMES "," PAD_OTHER_NAMES "};\n"
     "long pad_axis_names[10]={\n"
     "      CONTROLLER_AXIS_X,         \"L X AXIS\",\n"
     "      CONTROLLER_AXIS_Y,         \"L Y AXIS\",\n"
     "      CONTROLLER_AXIS_Z,         " PAD_TRIGGERS ",\n"
     "      CONTROLLER_AXIS_XROT,      \"R X AXIS\",\n"
     "      CONTROLLER_AXIS_YROT,      \"R Y AXIS\"\n"
     "   };\n"
     "long pad_pov_names[8]={\n"
     "      CONTROLLER_POV_UP,         \"D-PAD UP\",\n"
     "      CONTROLLER_POV_DOWN,       \"D-PAD DOWN\",\n"
     "      CONTROLLER_POV_LEFT,       \"D-PAD LEFT\",\n"
     "      CONTROLLER_POV_RIGHT,      \"D-PAD RIGHT\"\n"
     "   };\n"
     "// The pad's name of a button or D-pad direction, or of an axis (is_axis); 0 if it has none.\n"
     "long pad_name(long what, long is_axis)\n"
     "{\n"
     "   long is_pad, i, n;\n"
     "   is_pad = 0;\n"
     "   GetGameData(100,7,0,0,&is_pad);\n"
     "   if ((!is_pad) || (!what))\n"
     "      return(0);\n"
     "   if (is_axis)\n"
     "   {\n"
     "      for(i=0; i<10; i+=2)\n"
     "         if (what == pad_axis_names[i])\n"
     "            return(pad_axis_names[i+1]);\n"
     "      return(0);\n"
     "   }\n"
     "   for(i=0; i<8; i+=2)\n"
     "      if (what == pad_pov_names[i])\n"
     "         return(pad_pov_names[i+1]);\n"
     "   n = getButtonNumber(what);\n"
     "   if ((n>=1) && (n<=12))\n"
     "      return(pad_button_names[n-1]);\n"
     "   return(0);\n"
     "}\n"
     "\n"
     "// Displays or hides the objects on the screen.\n"
     "long enableThings"},
    {"               sprintf(string,\"%s\",pov_to_desc[j+1]);\n"
     "      }else",
     "               sprintf(string,\"%s\",pov_to_desc[j+1]);\n"
     "         if (pad_name(button,0))\n"
     "            strcpy(string, pad_name(button,0));\n"
     "      }else"},
    {"                  strcpy(string, axis_to_desc[j+1]);\n"
     "         }else",
     "                  strcpy(string, axis_to_desc[j+1]);\n"
     "            if (pad_name(axis,1))\n"
     "               strcpy(string, pad_name(axis,1));\n"
     "         }else"},
    {"               sprintf(current_function_name, \"%s\",pov_to_desc[j+1]);\n",
     "               sprintf(current_function_name, \"%s\",pov_to_desc[j+1]);\n"
     "         if (pad_name(current_chosen_function,0))\n"
     "            strcpy(current_function_name, pad_name(current_chosen_function,0));\n"},
    {"                  strcpy(current_function_name, axis_to_desc[j+1]);\n",
     "                  strcpy(current_function_name, axis_to_desc[j+1]);\n"
     "            if (pad_name(current_chosen_function,1))\n"
     "               strcpy(current_function_name, pad_name(current_chosen_function,1));\n"},
};

// The pad: a box (joybox_25, button 35 of the keyboard navigation) over the right column, right of the page's title and
// above its "Button Settings" (object 29, y 100 to 127).
// enableThings shows and hides it with the other joyboxes. A click picks the next pad at once and shows its controls.
static const PageEdit s_padEdits[] = {
    {"\tOBJLIST 115\n", "\tOBJLIST 116\n"},
    {"\t\tOBJECT popup_cover_box\n", CHOICE_BOX("joybox_25", "271", "74", "219", "next_pad") "\t\tOBJECT popup_cover_box\n"},
    {"   makeRollies();\n",
     "   makeRollies();\n   roller_registerRoller(\"joybox_25\",\"joybox_25\",\"joybox_25\",\n"
     "      global_rollover_plain_color,global_rollover_hilite_color);\n   show_pad();\n"},
    {"// Main enter code.\n",
     "// The pad's box (GetGameData 100, 16); a click picks the next pad there is.\n"
     "long show_pad()\n{\n   long text;\n   GetGameData(100,16,0,0,&text);\n"
     "   obj_ObjectSetVal(obj_ObjectFind(\"joybox_25\"),TEXT_SETVAL_source_text,text,0,0,0);\n}\n"
     "long next_pad()\n{\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,16,0,0,1);\n   show_pad();\n"
     "   readJoystickData();\n   displayControls(TRUE);\n}\n\n// Main enter code.\n"},
    {"long NUM_NAV_BUTTONS = 35;", "long NUM_NAV_BUTTONS = 36;"},
    {"      \"joybox_22\"\n   };", "      \"joybox_22\",\n      \"joybox_25\"\n   };"},
    {"1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,0};", "1,2,3,4,5,6,7,8,9,10,35,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,0,11};"},
    {"long nav_move_3[4] = {34,4,19,2};", "long nav_move_3[4] = {34,4,35,2};"},
    {"long nav_move_19[4] = {3,6,20,11};", "long nav_move_19[4] = {35,6,20,11};"},
    {"long nav_move_34[4] = {32,10,3,29};", "long nav_move_34[4] = {32,10,3,29};\nlong nav_move_35[4] = {3,5,19,11};"},
    {"nav_move_30,nav_move_31,nav_move_32,nav_move_33,nav_move_34\n",
     "nav_move_30,nav_move_31,nav_move_32,nav_move_33,nav_move_34,nav_move_35\n"},
};

#ifdef __ANDROID__
// After those: the gamepad on the screen (linux/touch.c), a check box (joybox_26, button 36) under "Force Feedback", which moves up a little.
static const PageEdit s_touchEdits[] = {
    {"\t\t\t271 360 126 22\n", "\t\t\t271 345 126 22\n"},
    {"\t\t\t296 360 100 22\n", "\t\t\t296 345 100 22\n"},
    {"\t\t\t271 360 22 22\n", "\t\t\t271 345 22 22\n", 2},
    {"\tOBJLIST 116\n", "\tOBJLIST 120\n"},
    {"\t\tOBJECT popup_cover_box\n", CHECK_BOX_AT("joybox_26", "26", "26", "271", "296", "150", "176", "370", "On-screen Controls", "switch_touch")
                                       "\t\tOBJECT popup_cover_box\n"},
    {"   makeRollies();\n",
     "   makeRollies();\n   roller_registerRoller(\"joybox_26\",\"26\",\"26\",\n"
     "      global_rollover_plain_color,global_rollover_hilite_color);\n"},
    {"      set_check_box(\"x2\",controlJoystickMiscData[FORCE_FEEDBACK_ENABLED]);\n",
     "      set_check_box(\"x2\",controlJoystickMiscData[FORCE_FEEDBACK_ENABLED]);\n      show_touch();\n", 2},
    {"      set_check_box(\"x2\", -1);\n", "      set_check_box(\"x2\", -1);\n      set_check_box(\"x26\", -1);\n"},
    {"// Main enter code.\n",
     "// The check box of the controls on the screen (GetGameData 100, 19).\n"
     "long show_touch()\n{\n   long on;\n   GetGameData(100,19,0,0,&on);\n   set_check_box(\"x26\",on);\n}\n"
     "long switch_touch()\n{\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,19,0,0,1);\n   show_touch();\n}\n\n"
     "// Main enter code.\n"},
    // While the page waits for a button or an axis, that gamepad is there to press one (GetGameData 100, 20), with "cancel"
    // and "none" for the keyboard's Escape and Shift+Delete.
    {"long enableGetKey(long enabled) \n{\n",
     "long enableGetKey(long enabled) \n{\n   if (enabled)\n      SetGameData(100,20,0,0,gFlags);\n   else\n"
     "      SetGameData(100,20,0,0,0);\n"},
    {"   scanCode=ctl_KeyboardReadScanCode();\n",
     "   scanCode=ctl_KeyboardReadScanCode();\n   GetGameData(100,20,0,0,&touch_key);\n"
     "   if (touch_key==1)\n      scanCode = DIK_ESCAPE;\n   if (touch_key==2)\n      scanCode = DIK_DELETE;\n"},
    {"   long scanCode;\n   long newX,newY,newZ;\n", "   long scanCode,touch_key;\n   long newX,newY,newZ;\n"},
    {"if((scanCode == DIK_DELETE) && shift_down()) ", "if((scanCode == DIK_DELETE) && ((touch_key==2) || shift_down())) "},
    {"long NUM_NAV_BUTTONS = 36;", "long NUM_NAV_BUTTONS = 37;"},
    {"      \"joybox_25\"\n   };", "      \"joybox_25\",\n      \"joybox_26\"\n   };"},
    {"31,32,33,34,0,11};", "31,32,33,34,36,11,0};"},
    {"long nav_move_30[4] = {29,34,1,10};", "long nav_move_30[4] = {29,36,1,10};"},
    {"long nav_move_34[4] = {32,10,3,29};", "long nav_move_34[4] = {32,10,36,29};\nlong nav_move_36[4] = {34,10,3,30};"},
    {"nav_move_34,nav_move_35\n", "nav_move_34,nav_move_35,nav_move_36\n"},
};
#endif

#ifdef RE_GYRO
// After all of those: the gyro (sdl/gyro.c), a box right of "Force Feedback" (joybox_27) and, but not on Android, whose own box is
// there, one below for when it steers (joybox_28).
#define GYRO_SCRIPT                                                                                                     \
    "// The gyro's boxes (GetGameData 100, 21 and 22); a click picks the next choice.\n"                                \
    "long show_gyro()\n{\n   long text, object;\n   GetGameData(100,21,0,0,&text);\n"                                   \
    "   obj_ObjectSetVal(obj_ObjectFind(\"joybox_27\"),TEXT_SETVAL_source_text,text,0,0,0);\n"                          \
    "   if (object = obj_ObjectFind(\"joybox_28\"))\n   {\n      GetGameData(100,22,0,0,&text);\n"                     \
    "      obj_ObjectSetVal(object,TEXT_SETVAL_source_text,text,0,0,0);\n   }\n}\n"                                    \
    "long next_gyro()\n{\n   long restart;\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,21,0,0,1);\n"         \
    "   show_gyro();\n   GetGameData(100,23,0,0,&restart);\n   if (restart)\n"                                         \
    "      start_flashy_explanation(\"Restart the game to use the gyro under Steam.\",5000);\n"                       \
    "   else\n      stop_flashy_explanation();\n}\n"                                                                  \
    "long next_gyro_when()\n{\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,22,0,0,1);\n   show_gyro();\n}\n\n" \
    "// Main enter code.\n"
#define GYRO_ROLLER(box) \
    "   roller_registerRoller(\"" box "\",\"" box "\",\"" box "\",\n      global_rollover_plain_color,global_rollover_hilite_color);\n"
static const PageEdit s_gyroEdits[] = {
    {"// Main enter code.\n", GYRO_SCRIPT},
#ifdef __ANDROID__
    {"\tOBJLIST 120\n", "\tOBJLIST 121\n"},
    {"\t\tOBJECT popup_cover_box\n", CHOICE_BOX("joybox_27", "400", "345", "90", "next_gyro") "\t\tOBJECT popup_cover_box\n"},
    {"   makeRollies();\n", "   makeRollies();\n" GYRO_ROLLER("joybox_27") "   show_gyro();\n"},
    {"long NUM_NAV_BUTTONS = 37;", "long NUM_NAV_BUTTONS = 38;"},
    {"      \"joybox_26\"\n   };", "      \"joybox_26\",\n      \"joybox_27\"\n   };"},
    {"31,32,33,34,36,11,0};", "31,32,33,34,37,11,0,36};"},
    {"long nav_move_33[4] = {26,10,34,32};", "long nav_move_33[4] = {26,10,37,32};"},
    {"long nav_move_34[4] = {32,10,36,29};", "long nav_move_34[4] = {32,37,36,29};\nlong nav_move_37[4] = {33,10,36,34};"},
    {"nav_move_35,nav_move_36\n", "nav_move_35,nav_move_36,nav_move_37\n"},
#else
    {"\t\t\t271 360 126 22\n", "\t\t\t271 345 126 22\n"},
    {"\t\t\t296 360 100 22\n", "\t\t\t296 345 100 22\n"},
    {"\t\t\t271 360 22 22\n", "\t\t\t271 345 22 22\n", 2},
    {"\tOBJLIST 116\n", "\tOBJLIST 118\n"},
    {"\t\tOBJECT popup_cover_box\n", CHOICE_BOX("joybox_27", "400", "345", "90", "next_gyro")
                                       CHOICE_BOX("joybox_28", "271", "370", "219", "next_gyro_when") "\t\tOBJECT popup_cover_box\n"},
    {"   makeRollies();\n", "   makeRollies();\n" GYRO_ROLLER("joybox_27") GYRO_ROLLER("joybox_28") "   show_gyro();\n"},
    {"long NUM_NAV_BUTTONS = 36;", "long NUM_NAV_BUTTONS = 38;"},
    {"      \"joybox_25\"\n   };", "      \"joybox_25\",\n      \"joybox_27\",\n      \"joybox_28\"\n   };"},
    {"31,32,33,34,0,11};", "31,32,33,34,36,11,37,0};"},
    {"long nav_move_3[4] = {34,4,35,2};", "long nav_move_3[4] = {37,4,35,2};"},
    {"long nav_move_30[4] = {29,34,1,10};", "long nav_move_30[4] = {29,37,1,10};"},
    {"long nav_move_33[4] = {26,10,34,32};", "long nav_move_33[4] = {26,10,36,32};"},
    {"long nav_move_34[4] = {32,10,3,29};", "long nav_move_34[4] = {32,36,37,29};\nlong nav_move_36[4] = {33,10,37,34};\nlong nav_move_37[4] = {34,10,3,30};"},
    {"nav_move_34,nav_move_35\n", "nav_move_34,nav_move_35,nav_move_36,nav_move_37\n"},
#endif
};
#endif

static char* EditJoystickPage(const char* file, u32 size)
{
    char* text = option_EditText(option_PageText(file, size), s_joystickEdits, sizeof s_joystickEdits / sizeof *s_joystickEdits,
                                 "joystick");
    text = option_EditText(text, s_padEdits, sizeof s_padEdits / sizeof *s_padEdits, "joystick");
#ifdef __ANDROID__
    text = option_EditText(text, s_touchEdits, sizeof s_touchEdits / sizeof *s_touchEdits, "joystick");
#endif
#ifdef RE_GYRO
    text = option_EditText(text, s_gyroEdits, sizeof s_gyroEdits / sizeof *s_gyroEdits, "joystick");
#endif
#ifdef RE_FIXES
    text = option_EditText(text, s_boxEdits, sizeof s_boxEdits / sizeof *s_boxEdits, "joystick");
#endif
    return text;
}
#endif

// ---- the general page ----

#ifdef RE_ENHANCEMENTS
// The list of passcodes: X on the pad takes the selected one off, as Shift+Delete does (GetGameData 100, 7: a pad with that button),
// but asks first, with the quit box (s_askEdits). The code is kept by its name and row meanwhile, as pressing "yes" or "no" takes
// the selection away. Afterwards the pad is back on the row.
// The list stays where it is scrolled to; the original put the selected row's number at its top, so that another code was under
// the selection. If the last row goes, the pad's selection moves to the row above, or to the box over the list.
#define QUIT_QUESTION "Are you sure you\\nwant to quit\\nRogue Squadron?"
static const PageEdit s_generalEdits[] = {
    {"long last_object = NULL, checkIfDone = 1, maxSliderTime = 0;\n",
     "long last_object = NULL, checkIfDone = 1, maxSliderTime = 0;\nlong pad_x_held = TRUE, removing_row = -1;\n"
     "char removing_name[100], removing_text[200];\n"},
    {"   long cur_time, cur_object, cur_scan_code;\n", "   long cur_time, cur_object, cur_scan_code, pad, pad_x;\n"},
    {"   cur_scan_code = ctl_KeyboardReadScanCode();\n",
     "   cur_scan_code = ctl_KeyboardReadScanCode();\n   pad_x = FALSE;\n   GetGameData(100,7,0,0,&pad);\n"
     "   if (pad && (ctl_JoystickGetB() & 4))\n   {\n      if (!pad_x_held)\n         pad_x = TRUE;\n      pad_x_held = TRUE;\n"
     "   }else\n      pad_x_held = FALSE;\n"},
    {"      if ((cur_scan_code == 0xd3) && shift_down())\n",
     "      if (removing_row != -1)\n      {\n         if (!quit_box_enabled)\n         {\n"
     "            if (quit_box_asks == 2)\n            {\n               sou_SoundStart(147,127,64,0);\n"
     "               RemoveCheat(removing_name);\n            }\n            quit_box_asks = 0;\n"
     "            obj_ObjectSetVal(quit_box_object[0],TEXT_SETVAL_source_text,\"" QUIT_QUESTION "\",0,0,0);\n"
     "            select_passcode(-1);\n            display_passcodes(top_passcode);\n"
     "            if (removing_row >= num_passcodes)\n               removing_row = num_passcodes-1;\n"
     "            button_hiliteButton(11+removing_row);\n            if (removing_row != -1)\n"
     "               obj_ObjectActivate(passcode_object[removing_row],0,0,0,0,0);\n            removing_row = -1;\n"
     "         }\n      }else\n      if (pad_x)\n      {\n         if (current_passcode != -1)\n         {\n"
     "            removing_row = current_passcode;\n"
     "            obj_ObjectGetVal(passcode_object[removing_row],TEXT_GETVAL_source_text,removing_name,0,0,0);\n"
     "            sprintf(removing_text,\"Are you sure you\\nwant to remove\\n%s?\",removing_name);\n"
     "            popup_ask_box(removing_text);\n            popup_quit_old_button = 11+removing_row;\n"
     "         }\n      }else\n      if ((cur_scan_code == 0xd3) && shift_down())\n"},
    {"            if (current_passcode == (num_passcodes-1))\n            {\n"
     "               display_passcodes(current_passcode);\n               select_passcode(current_passcode-1);\n"
     "            }else\n            {\n               display_passcodes(current_passcode);\n            }\n",
     "            display_passcodes(top_passcode);\n            if (current_passcode >= num_passcodes)\n            {\n"
     "               select_passcode(current_passcode-1);\n            }\n"},
};

#ifdef RE_MODS_PAGE
// The box that leads to the mods page (generalbox_10, button 20 of the keyboard navigation), under the check boxes.
static const PageEdit s_modsButtonEdits[] = {
    {"\tOBJLIST 63\n", "\tOBJLIST 64\n"},
    {"\t\tOBJECT popup_cover_box\n", CHOICE_BOX_TEXT("generalbox_10", "297", "315", "165", "open_mods", "Mods") "\t\tOBJECT popup_cover_box\n"},
    {"   make_rollers();\n",
     "   make_rollers();\n   roller_registerRoller(\"generalbox_10\",\"generalbox_10\",\"generalbox_10\",\n"
     "      global_rollover_plain_color,global_rollover_hilite_color);\n"},
    {"// Main Enter Code\n",
     "long open_mods()\n{\n   sou_SoundStart(138,127,64,0);\n   ViewGoto(\"rogue\\\\config\\\\\",\"mods.slb\",0);\n}\n\n// Main Enter Code\n"},
    {"long NUM_NAV_BUTTONS = 20;", "long NUM_NAV_BUTTONS = 21;"},
    {"      \"generalbox_5\"\n   };", "      \"generalbox_5\",\n      \"generalbox_10\"\n   };"},
    {"16,17,18,19,0};", "16,17,18,19,20,0};"},
    {"nav_move_1[4] = {19,2,10,0};", "nav_move_1[4] = {20,2,10,0};"},
    {"nav_move_2[4] = {19,3,15,1};", "nav_move_2[4] = {20,3,15,1};"},
    {"nav_move_3[4] = {19,4,15,2};", "nav_move_3[4] = {20,4,15,2};"},
    {"nav_move_19[4] = {18,9,2,14};", "nav_move_19[4] = {18,9,20,14};\nlong nav_move_20[4] = {19,9,2,14};"},
    {"nav_move_18,nav_move_19\n", "nav_move_18,nav_move_19,nav_move_20\n"},
};
#endif

static char* EditGeneralPage(const char* file, u32 size)
{
    char* text = option_EditText(option_PageText(file, size), s_generalEdits, sizeof s_generalEdits / sizeof *s_generalEdits, "general");
#ifdef RE_MODS_PAGE
    text = option_EditText(text, s_modsButtonEdits, sizeof s_modsButtonEdits / sizeof *s_modsButtonEdits, "general");
#endif
    return text;
}
#endif

// ---- a file in memory, for stdfile.c ----

// One for each view open at once: a view's subviews (the quit box in overlay.slb) load while it is still open.
typedef struct PageFile { char* text; s32 size, pos; } PageFile;
static PageFile s_pages[4];

static void __cdecl PageClose(void* f) { PageFile* p = f; free(p->text); p->text = NULL; }
static s32 __cdecl PageTell(void* f) { return ((PageFile*)f)->pos; }
static s32 __cdecl PageRead(void* f, void* buf, s32 len)
{
    PageFile* p = f;
    if (len > p->size - p->pos)
        len = p->size - p->pos;
    memcpy(buf, p->text + p->pos, (size_t)len);
    p->pos += len;
    return len;
}
static void __cdecl PageSeek(void* f, s32 off, s32 whence)
{
    PageFile* p = f;
    off += whence == 1 ? p->pos : whence == 2 ? p->size : 0;
    p->pos = off < 0 ? 0 : off > p->size ? p->size : off;
}

FilioCoreVtbl* option_PageFile(void* f)
{
    static FilioCoreVtbl vtbl;
    if ((PageFile*)f < s_pages || (PageFile*)f >= s_pages + sizeof s_pages / sizeof *s_pages)
        return NULL;
    vtbl.Close = (void*)PageClose;
    vtbl.Read = (void*)PageRead;
    vtbl.Tell = (void*)PageTell;
    vtbl.Seek = (void*)PageSeek;
    return &vtbl;
}

// FettView_Load: the opened view file, or the edited one instead of it.
#ifdef RE_FIXES
// The pilot screen (rogueLogin_P.slb) starts on START when there are pilots.
static const PageEdit s_quitEdits[] = {
    PRESSED_BUTTON("popup_quit_old_button", "      "),
};
#endif
#ifdef RE_ENHANCEMENTS
// The quit box can ask something else: popup_ask_box(text). When it has closed (quit_box_enabled), quit_box_asks is 2 for "yes"
// and 1 for "no"; who asked sets it back to 0, and the text to QUIT_QUESTION.
static const PageEdit s_askEdits[] = {
    {"long quit_box_enabled = FALSE;\n", "long quit_box_enabled = FALSE;\nlong quit_box_asks = 0;\n"},
    {"{\n//   sou_SoundStart(104,127,64,0);\n",
     "{\n   if (quit_box_asks)\n   {\n      quit_box_asks = 2;\n      popup_quit_box(FALSE);\n   }else\n   {\n"},
    {"   Exit(0);\n}\n", "   Exit(0);\n   }\n}\n"},
    {"// Main enter code for overlay.\n",
     "int popup_ask_box(long text)\n{\n"
     "   obj_ObjectSetVal(quit_box_object[0],TEXT_SETVAL_source_text,text,0,0,0);\n"
     "   quit_box_asks = 1;\n   popup_quit_box(TRUE);\n}\n\n// Main enter code for overlay.\n"},
};
#endif
#if defined(RE_FIXES) || defined(RE_ENHANCEMENTS)
static char* EditOverlay(const char* file, u32 size)
{
    char* text = option_PageText(file, size);
#ifdef RE_FIXES
    text = option_EditText(text, s_quitEdits, sizeof s_quitEdits / sizeof *s_quitEdits, "quit box");
#endif
#ifdef RE_ENHANCEMENTS
    text = option_EditText(text, s_askEdits, sizeof s_askEdits / sizeof *s_askEdits, "quit box");
#endif
    return text;
}
#endif
#ifdef RE_FIXES
static char* EditBoxPage(const char* file, u32 size)
{
    return option_EditText(option_PageText(file, size), s_boxEdits, sizeof s_boxEdits / sizeof *s_boxEdits, "boxes");
}
static const PageEdit s_loginEdits[] = {
    // The pilot screen put the pointer on START (CREATE with no pilots) but left its button at the list's first, CREATE:
    // the keys, the stick and the quit box went on from CREATE.
    {"            button_setHilite(\"start_button\");\n"
     "         else\n"
     "            button_setHilite(\"create_button\");\n",
     "            button_hiliteButton(15);\n"
     "         else\n"
     "            button_hiliteButton(0);\n"},
    {"         current_button_button = button_currentButton;\n",
     "         current_button_button = button_getButtonNumber(obj_ObjectGetCurrent());\n"
     "         if (current_button_button == -1)\n"
     "            current_button_button = button_currentButton;\n", 2},
    // REMOVE is off once the last pilot is gone
    {"      SetGameData(PLAYER, PLAYER_DELETE, 0, 0, NULL);\n      LoadPlayerData();\n",
     "      SetGameData(PLAYER, PLAYER_DELETE, 0, 0, NULL);\n      LoadPlayerData();\n"
     "      if (number_of_players == 0)\n         button_hiliteButton(0);\n"},
};
static char* EditLogin(const char* file, u32 size)
{
    return option_EditText(option_PageText(file, size), s_loginEdits, sizeof s_loginEdits / sizeof *s_loginEdits, "pilot screen");
}
#endif

// The mods page is made of the audio page.
const char* option_ViewFile(const char* name)
{
#ifdef RE_MODS_PAGE
    if (lstrcmpiA(name, "mods.slb") == 0)
        return "audio_P.slb";
#endif
    return name;
}

void* option_PatchView(const char* name, void* f, StdFileVtbl* io)
{
    char* (*edit)(const char* file, u32 size) = NULL;
#ifdef RE_MODERN_RENDERER
    if (lstrcmpiA(name, "video_P.slb") == 0 || lstrcmpiA(name, "video.slb") == 0)
        edit = modern_EditVideoPage;
#endif
#ifdef RE_ENHANCEMENTS
    if (lstrcmpiA(name, "audio_P.slb") == 0 || lstrcmpiA(name, "audio.slb") == 0)
        edit = EditAudioPage;
    if (lstrcmpiA(name, "joystick_P.slb") == 0 || lstrcmpiA(name, "joystick.slb") == 0)
        edit = EditJoystickPage;
    if (lstrcmpiA(name, "general_P.slb") == 0 || lstrcmpiA(name, "general.slb") == 0)
        edit = EditGeneralPage;
#ifdef RE_MODS_PAGE
    if (lstrcmpiA(name, "mods.slb") == 0)
        edit = mods_EditPage;
#endif
#endif
#if defined(RE_FIXES) || defined(RE_ENHANCEMENTS)
    if (lstrcmpiA(name, "overlay.slb") == 0)
        edit = EditOverlay;
#endif
#ifdef RE_FIXES
#ifndef RE_ENHANCEMENTS
    if (lstrcmpiA(name, "joystick_P.slb") == 0 || lstrcmpiA(name, "joystick.slb") == 0)
        edit = EditBoxPage;
#endif
    if (lstrcmpiA(name, "keyboard_P.slb") == 0 || lstrcmpiA(name, "keyboard.slb") == 0 || lstrcmpiA(name, "keyboard2_P.slb") == 0 ||
        lstrcmpiA(name, "keyboard2.slb") == 0 || lstrcmpiA(name, "mouse_P.slb") == 0 || lstrcmpiA(name, "mouse.slb") == 0)
        edit = EditBoxPage;
    if (lstrcmpiA(name, "rogueLogin_P.slb") == 0 || lstrcmpiA(name, "rogueLogin.slb") == 0)
        edit = EditLogin;
#endif
    PageFile* page = NULL;
    for (u32 i = 0; i < sizeof s_pages / sizeof *s_pages && !page; i++)
        if (!s_pages[i].text)
            page = &s_pages[i];
    if (!page || !edit)
        return f;
    const s32 size = io->Length(f);
    char* file = malloc((size_t)size);
    if (!file)
        return f;
    if (io->Read(f, file, size) == size)
        page->text = edit(file, (u32)size);
    free(file);
    if (!page->text) {
        io->Seek(f, 0, 0);
        return f;
    }
    io->Close(f);
    page->size = (s32)strlen(page->text);
    page->pos = 0;
    return page;
}
#endif
