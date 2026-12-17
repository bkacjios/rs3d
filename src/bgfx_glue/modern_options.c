// RE_MODERN_RENDERER: renderer, display, antialiasing, texture filtering and master volume in the options.
//
// The video page is a view file of the game (config\video_P.slb, docs/fett.md section 6), and it stays as it is on the disk:
// modern_PatchView adds four boxes and their script and moves the others apart while FettView_Load reads it. Their script asks for the texts and
// changes the options through GetGameData and SetGameData with a category of our own (OPTION_CATEGORY, game_settings.c).
// The audio page (config\audio_P.slb) gets a fourth slider the same way.
// The options belong to the machine and not to a pilot: they are in HKEY_CURRENT_USER, which needs no administrator (with
// RE_SDL in rogue_re.ini).
#ifdef RE_MODERN_RENDERER
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bgfx_glue/modern.h"
#include "dx_glue/windowed.h"
#include "Libs/insane/source/FILE/file.h"
#include "main/game.h"
#include "sdl/registry.h"

#define g_VideoDeviceList RE_GLOBAL(0x00704CD8, VideoDeviceList*)
#define g_AppDescriptor   RE_GLOBAL(0x005F8898, AppDescriptor)
#define OPTIONS_KEY RE_OPTIONS_KEY

ModernOptions g_modernOptions;
static int s_picked = -1;                 // device for the next start; -1: the running one
static char s_text[4][0x60];
static volatile s32 s_volume = -1;        // master volume; -1: not read yet

// What the scripts read and set.
enum { OPT_RENDERER, OPT_ANTIALIASING, OPT_FILTER, OPT_DISPLAY, OPT_IS_MODERN, OPT_RESTART, OPT_VOLUME };

// ---- registry ----

static void Save(const char* name, DWORD type, const void* data, DWORD size)
{
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, OPTIONS_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL) != 0)
        return;
    RegSetValueExA(key, name, 0, type, data, size);
    RegCloseKey(key);
}

static int Load(const char* name, DWORD type, void* data, DWORD size)
{
    HKEY key;
    DWORD got = 0, len = size;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, OPTIONS_KEY, 0, KEY_QUERY_VALUE, &key) != 0)
        return 0;
    const int ok = RegQueryValueExA(key, name, NULL, &got, data, &len) == 0 && got == type && len != 0;
    RegCloseKey(key);
    return ok;
}

void modern_LoadOptions(void)
{
    DWORD v;
    if (Load("Antialiasing", REG_DWORD, &v, sizeof v) && (v == 2 || v == 4 || v == 8))
        g_modernOptions.samples = (u8)v;
    if (Load("Filtering", REG_DWORD, &v, sizeof v) && v < MODERN_FILTERS)
        g_modernOptions.filter = (u8)v;
}

int modern_SavedDevice(const VideoDeviceList* list)
{
    char name[0x40] = {0};
    if (!Load("Renderer", REG_SZ, name, sizeof name - 1))
        return -1;
    for (u32 i = 0; i < list->count; i++)
        if (strcmp(list->devices[i].name, name) == 0)
            return s_picked = (int)i;
    return -1;
}

void modern_ForgetDevice(void)
{
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, OPTIONS_KEY, 0, KEY_SET_VALUE, &key) == 0) {
        RegDeleteValueA(key, "Renderer");
        RegCloseKey(key);
    }
}

int modern_SavedDisplay(int other)
{
    DWORD v;
    return Load("Display", REG_DWORD, &v, sizeof v) && v < DISPLAYS ? (int)v : other;
}

void modern_SaveDisplay(int display)
{
    const DWORD v = (DWORD)display;
    Save("Display", REG_DWORD, &v, sizeof v);
}

void modern_SavedWindow(u32* w, u32* h, int* maximized)
{
    DWORD a, b, m;
    if (Load("WindowWidth", REG_DWORD, &a, sizeof a) && Load("WindowHeight", REG_DWORD, &b, sizeof b) && a >= 640 && b >= 480 &&
        a <= 16384 && b <= 16384) {
        *w = a;
        *h = b;
    }
    if (Load("WindowMaximized", REG_DWORD, &m, sizeof m))
        *maximized = m != 0;
}

void modern_SaveWindow(u32 w, u32 h, int maximized)
{
    const DWORD a = w, b = h, m = maximized != 0;
    if (w) {
        Save("WindowWidth", REG_DWORD, &a, sizeof a);
        Save("WindowHeight", REG_DWORD, &b, sizeof b);
    }
    Save("WindowMaximized", REG_DWORD, &m, sizeof m);
}

s32 modern_MasterVolume(void)
{
    if (s_volume < 0) {
        DWORD v;
        s_volume = Load("MasterVolume", REG_DWORD, &v, sizeof v) && v <= 127 ? (s32)v : 127;
    }
    return s_volume;
}

// ---- what the pages' scripts ask ----

static int Picked(void)
{
    return s_picked >= 0 ? s_picked : g_AppDescriptor.hal.videoDevice;
}

s32 modern_GetOption(s32 what, u32* out)
{
    static const char* const filters[MODERN_FILTERS] = {"original", "smooth", "anisotropic 16x"};
    static const char* const displays[DISPLAYS] = {"windowed", "borderless", "fullscreen"};
    const VideoDeviceList* list = g_VideoDeviceList;
    const int device = Picked();
    switch (what) {
    case OPT_RENDERER:
        if (list->driverType[device] == 2)
            snprintf(s_text[0], sizeof s_text[0], "Direct3D 6");
        else
            snprintf(s_text[0], sizeof s_text[0], "%s", list->devices[device].name);
        *out = (u32)s_text[0];
        break;
    case OPT_ANTIALIASING:
        if (g_modernOptions.samples)
            snprintf(s_text[1], sizeof s_text[1], "Antialiasing: %dx", g_modernOptions.samples);
        else
            snprintf(s_text[1], sizeof s_text[1], "Antialiasing: off");
        *out = (u32)s_text[1];
        break;
    case OPT_FILTER:
        snprintf(s_text[2], sizeof s_text[2], "Filter: %s", filters[g_modernOptions.filter]);
        *out = (u32)s_text[2];
        break;
    case OPT_DISPLAY:
        snprintf(s_text[3], sizeof s_text[3], "Display: %s", displays[windowed_Display()]);
        *out = (u32)s_text[3];
        break;
    case OPT_IS_MODERN:   // antialiasing and filter have an effect
        *out = list->driverType[device] == VIDEO_DRIVER_MODERN;
        break;
    case OPT_RESTART:   // another renderer than the running one
        *out = device != g_AppDescriptor.hal.videoDevice;
        break;
    case OPT_VOLUME:
        *out = (u32)modern_MasterVolume();
        break;
    }
    return 0;
}

// The volume is set to value, the others go on to their next choice.
s32 modern_SetOption(s32 what, s32 value)
{
    const VideoDeviceList* list = g_VideoDeviceList;
    DWORD v;
    switch (what) {
    case OPT_RENDERER:
        s_picked = (Picked() + 1) % list->count;
        Save("Renderer", REG_SZ, list->devices[s_picked].name, (DWORD)strlen(list->devices[s_picked].name) + 1);
        break;
    case OPT_ANTIALIASING:
        v = g_modernOptions.samples == 0 ? 2 : g_modernOptions.samples == 8 ? 0 : g_modernOptions.samples * 2u;
        g_modernOptions.samples = (u8)v;  // menuScale_ShellUpdate makes the new pictures
        Save("Antialiasing", REG_DWORD, &v, sizeof v);
        break;
    case OPT_FILTER:
        v = (g_modernOptions.filter + 1u) % MODERN_FILTERS;
        g_modernOptions.filter = (u8)v;
        Save("Filtering", REG_DWORD, &v, sizeof v);
        break;
    case OPT_DISPLAY:
        windowed_SetDisplay((windowed_Display() + 1) % (windowed_CanSwitchMode() ? DISPLAYS : DISPLAY_FULLSCREEN));
        break;
    case OPT_VOLUME:
        v = value < 0 ? 0 : value > 127 ? 127 : (DWORD)value;
        if ((s32)v != modern_MasterVolume()) {
            s_volume = (s32)v;
            Save("MasterVolume", REG_DWORD, &v, sizeof v);
        }
        break;
    }
    return 0;
}

const char* modern_OptionHelp(const char* button)
{
    if (strcmp(button, "videobox_5") == 0)
        return "Click to change the renderer. It is used from the next start of the game.";
    if (strcmp(button, "videobox_6") == 0)
        return "Click for smoother edges. Higher values need a faster graphics card.";
    if (strcmp(button, "videobox_7") == 0)
        return "Click for calmer and sharper textures in the distance.";
    if (strcmp(button, "videobox_8") == 0)
        return "Click for a window, a borderless window or full screen. Alt+Enter or F11 switches too.";
    if (strncmp(button, "master_volume_", 14) == 0)
        return "Adjust the volume of music, effects and voices together.";
    return NULL;
}

// ---- the page ----

#define BOX(n, y)                                                                                                       \
    "\t\tOBJECT videobox_" n "\n\t\t\tTEXT  1\n\t\t\t254 " y " 211 22\n\t\t\t254 159 354 159 354 259 254 259\n"         \
    "\t\t\t1 8209 0 0 0\n\t\t\t1 0 ff738200\n\t\t\tffb8ff00 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n"                \
    "   FCODE Object Code\n      FCSTART -----------------\n{\n   next_option(" n "-5);\n}\n"                           \
    "      FCEND -------------------\n"                                                                                 \
    "\t\t\tTEXT\n\t\t\t\t514 ffff8080 ff00afff 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"  \
    "\t\t\t   TSTART\n\n\t\t\t   TEND\n"

// What is in the file, what takes its place, and how often it is there (0: once, -1: any number).
typedef struct Edit { const char *from, *to; int count; } Edit;

// Buttons 18 to 21 of the keyboard navigation are the new boxes: down the right column they are renderer (18), display (21),
// V-Sync (15), antialiasing (19), filter (20).
static const Edit s_videoEdits[] = {
    {"\tOBJLIST 58\n", "\tOBJLIST 62\n"},
    // The resolutions and the right column begin higher and have gaps.
    {"\t\t\t85 135 121 22\n", "\t\t\t85 117 121 22\n"},
    {"\t\t\t85 159 121 114\n", "\t\t\t85 140 121 130\n"},
    {"\t\t\t85 159 121 22\n", "\t\t\t85 140 121 22\n"},
    {"\t\t\t85 182 121 22\n", "\t\t\t85 167 121 22\n"},
    {"\t\t\t85 205 121 22\n", "\t\t\t85 194 121 22\n", 2},
    {"\t\t\t85 228 121 22\n", "\t\t\t85 221 121 22\n"},
    {"\t\t\t85 251 121 22\n", "\t\t\t85 248 121 22\n"},
    {"(size*23)-1", "(size*27)-5"},
    {"\t\t\t211 159 22 22\n", "\t\t\t211 140 22 22\n", 2},
    {"\t\t\t211 182 22 68\n", "\t\t\t211 163 22 84\n"},
    {"\t\t\t211 251 22 22\n", "\t\t\t211 248 22 22\n", 2},
    {"\t\t\t290 135 144 22\n", "\t\t\t290 92 144 22\n"},
    {"\t\t\t320 206 114 22\n", "\t\t\t320 182 114 22\n"},
    {"\t\t\t290 206 22 22\n", "\t\t\t290 182 22 22\n", 2},
    {"\t\t\t290 206 145 22\n", "\t\t\t290 182 145 22\n"},
    {"\t\t\t65 283 112 21\n", "\t\t\t65 280 112 21\n"},
    {"\t\t\t89 306 353 22\n", "\t\t\t89 303 353 22\n", 2},
    {"\t\t\t66 306 22 22\n", "\t\t\t66 303 22 22\n"},
    {"\t\t\t443 306 22 22\n", "\t\t\t443 303 22 22\n"},
    {"\t\t\t65 333 112 21\n", "\t\t\t65 336 112 21\n"},
    {"\t\t\t89 356 353 22\n", "\t\t\t89 359 353 22\n", 2},
    {"\t\t\t66 356 22 22\n", "\t\t\t66 359 22 22\n"},
    {"\t\t\t443 356 22 22\n", "\t\t\t443 359 22 22\n"},
    {"\nCurrent Video Device\n", "\nRenderer\n"},
    {"\t\t\t254 159 200 22\n", "\t\t\t0 0 0 0\n"},   // showcurrentdrivers: the name of the device, never shown
    {"\t\tOBJECT popup_cover_box\n", BOX("5", "116") BOX("6", "215") BOX("7", "248") BOX("8", "149") "\t\tOBJECT popup_cover_box\n"},
    {"long NUM_NAV_BUTTONS = 18;", "long NUM_NAV_BUTTONS = 22;"},
    {"      \"brightness_dark\",\n      \"gamma_dark\"\n   };",
     "      \"brightness_dark\",\n      \"gamma_dark\",\n      \"videobox_5\",\n      \"videobox_6\",\n      \"videobox_7\",\n      \"videobox_8\"\n   };"},
    {"15,16,17,0};", "15,16,17,18,19,20,21,0};"},
    {"nav_move_2[4] = {17,3,15,1};", "nav_move_2[4] = {17,3,18,1};"},
    {"nav_move_3[4] = {17,4,15,2};", "nav_move_3[4] = {17,4,18,2};"},
    {"nav_move_10[4] = {-1,6,11,6};", "nav_move_10[4] = {-1,21,11,6};"},
    {"nav_move_13[4] = {12,15,14,8};", "nav_move_13[4] = {12,19,14,8};"},
    {"nav_move_14[4] = {13,8,-1,8};", "nav_move_14[4] = {13,20,-1,8};"},
    {"nav_move_15[4] = {2,7,16,12};",
     "nav_move_15[4] = {21,7,19,12};\nlong nav_move_18[4] = {2,6,21,10};\nlong nav_move_19[4] = {15,7,20,13};\n"
     "long nav_move_20[4] = {19,8,16,14};\nlong nav_move_21[4] = {18,6,15,10};"},
    {"nav_move_16[4] = {15,9,17,9};", "nav_move_16[4] = {20,9,17,9};"},
    {"nav_move_15,nav_move_16,nav_move_17", "nav_move_15,nav_move_16,nav_move_17,\n      nav_move_18,nav_move_19,nav_move_20,nav_move_21"},
    {"   // If brightness bar doesn't exist.\n",
     "   // Antialiasing and filter are only there for the modern renderers.\n"
     "   if ((but==19) || (but==20))\n   {\n      if (dir == BUTTON_DOWN)\n      {\n"
     "         if (videoData[BRIGHTNESS] >= 0)\n            return(16);\n"
     "         if (videoData[GAMMA_CORRECTION] >= 0)\n            return(17);\n         return(1);\n      }\n"
     "      return(15);\n   }\n   // If brightness bar doesn't exist.\n"},
    {"      set_check_box(\"x4\",videoData[VSYNC_ENABLED]);\n",
     "      set_check_box(\"x4\",videoData[VSYNC_ENABLED]);\n      show_options();\n"},
    {"   make_rollers();\n",
     "   make_rollers();\n   for(i=5; i<9; i++)\n   {\n      sprintf(name,\"videobox_%d\",i);\n"
     "      roller_registerRoller(name,name,name,global_rollover_plain_color,global_rollover_hilite_color);\n   }\n"},
    {"long right_pressed()\n",
     "// Renderer, antialiasing, filter, display: the texts, and the middle two only for the modern renderers.\n"
     "long show_options()\n{\n   long text,modern,i;\n   char name[200];\n   GetGameData(100,4,0,0,&modern);\n"
     "   for(i=0; i<4; i++)\n   {\n      sprintf(name,\"videobox_%d\",i+5);\n      GetGameData(100,i,0,0,&text);\n"
     "      obj_ObjectSetVal(obj_ObjectFind(name),TEXT_SETVAL_source_text,text,0,0,0);\n"
     "      if ((i==1) || (i==2))\n         obj_ObjectSetVal(obj_ObjectFind(name),OBJECT_SETVAL_enable,modern,!modern,0,0);\n   }\n}\n"
     "long next_option(long which)\n{\n   long restart;\n   sou_SoundStart(109,127,64,0);\n"
     "   SetGameData(100,which,0,0,1);\n   show_options();\n   GetGameData(100,5,0,0,&restart);\n"
     "   if (which == 0)\n   {\n      if (restart)\n"
     "         start_flashy_explanation(\"Restart the game to use this renderer.\",5000);\n"
     "      else\n         stop_flashy_explanation();\n   }\n}\n"
     "long right_pressed()\n"},
};

// The audio page after AddMasterSlider: the master slider is above the other three, which move down a little, the check boxes
// up. The script's slider mode works on audioData, whose size is the game's: it gets a variable of its own instead. (Not a pointer:
// the interpreter's += does not work through one.)
// Buttons 18 and 19 of the keyboard navigation are the new slider and its "off".
static const Edit s_audioEdits[] = {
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

// The music slider's objects to the master's.
static const Edit s_masterEdits[] = {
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

// text, malloc'ed, with the edits done; or NULL, text freed, if one does not fit. count -1: every one there is.
static char* EditText(char* text, const Edit* edits, u32 count, const char* name)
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
            re_Log("modern: the %s page is another version, its options stay as they are (edit %u)\n", name, i);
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

// The file without its \r; the reader takes lines without it as well.
static char* PageText(const char* file, u32 size)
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
        added = EditText(added, s_masterEdits, sizeof s_masterEdits / sizeof *s_masterEdits, "audio");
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

// The edited text of a page, or NULL if it is not the file we know.
char* modern_EditVideoPage(const char* file, u32 size)
{
    return EditText(PageText(file, size), s_videoEdits, sizeof s_videoEdits / sizeof *s_videoEdits, "video");
}

char* modern_EditAudioPage(const char* file, u32 size)
{
    return EditText(AddMasterSlider(PageText(file, size)), s_audioEdits, sizeof s_audioEdits / sizeof *s_audioEdits, "audio");
}

// ---- a file in memory, for stdfile.c ----

static struct { char* text; s32 size, pos; } s_page;

static void __cdecl PageClose(void* f) { (void)f; free(s_page.text); s_page.text = NULL; }
static s32 __cdecl PageTell(void* f) { (void)f; return s_page.pos; }
static s32 __cdecl PageRead(void* f, void* buf, s32 len)
{
    (void)f;
    if (len > s_page.size - s_page.pos)
        len = s_page.size - s_page.pos;
    memcpy(buf, s_page.text + s_page.pos, (size_t)len);
    s_page.pos += len;
    return len;
}
static void __cdecl PageSeek(void* f, s32 off, s32 whence)
{
    (void)f;
    off += whence == 1 ? s_page.pos : whence == 2 ? s_page.size : 0;
    s_page.pos = off < 0 ? 0 : off > s_page.size ? s_page.size : off;
}

FilioCoreVtbl* modern_PageFile(void* f)
{
    static FilioCoreVtbl vtbl;
    if (f != &s_page)
        return NULL;
    vtbl.Close = (void*)PageClose;
    vtbl.Read = (void*)PageRead;
    vtbl.Tell = (void*)PageTell;
    vtbl.Seek = (void*)PageSeek;
    return &vtbl;
}

// FettView_Load: the opened view file, or the edited one instead of it.
void* modern_PatchView(const char* name, void* f, StdFileVtbl* io)
{
    const int video = lstrcmpiA(name, "video_P.slb") == 0 || lstrcmpiA(name, "video.slb") == 0;
    const int audio = lstrcmpiA(name, "audio_P.slb") == 0 || lstrcmpiA(name, "audio.slb") == 0;
    if (s_page.text || (!video && !audio))
        return f;
    const s32 size = io->Length(f);
    char* file = malloc((size_t)size);
    if (!file)
        return f;
    if (io->Read(f, file, size) == size)
        s_page.text = video ? modern_EditVideoPage(file, (u32)size) : modern_EditAudioPage(file, (u32)size);
    free(file);
    if (!s_page.text) {
        io->Seek(f, 0, 0);
        return f;
    }
    io->Close(f);
    s_page.size = (s32)strlen(s_page.text);
    s_page.pos = 0;
    return &s_page;
}
#endif
