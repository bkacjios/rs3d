// RE_MODERN_RENDERER: renderer, display, antialiasing, texture filtering and lighting on the video page.
//
// The page gets five boxes and their script, and the others move apart, while it is loaded (pc/option_pages.c). The script
// asks for the texts and changes the options through option_Get and option_Set.
#ifdef RE_MODERN_RENDERER
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bgfx_glue/modern.h"
#include "pc/option_pages.h"
#include "dx_glue/windowed.h"
#include "main/game.h"
#ifdef RE_EDITOR
#include "editor/editor.h"
#endif

#define g_VideoDeviceList RE_GLOBAL(0x00704CD8, VideoDeviceList*)
#define g_AppDescriptor   RE_GLOBAL(0x005F8898, AppDescriptor)

ModernOptions g_modernOptions;
static int s_picked = -1;                 // device for the next start; -1: the running one
static char s_text[5][0x60];

// What the scripts read and set. 6 and 7 belong to option_pages.c.
enum { OPT_RENDERER, OPT_ANTIALIASING, OPT_FILTER, OPT_DISPLAY, OPT_IS_MODERN, OPT_RESTART, OPT_LIGHTING = OPTION_LIGHTING,
       OPT_FAR_VIEW = OPTION_FAR_VIEW };

// ---- what is saved ----

void modern_LoadOptions(void)
{
    DWORD v;
    if (option_Load("Antialiasing", REG_DWORD, &v, sizeof v) && (v == 2 || v == 4 || v == 8))
        g_modernOptions.samples = (u8)v;
    if (option_Load("Filtering", REG_DWORD, &v, sizeof v) && v < MODERN_FILTERS)
        g_modernOptions.filter = (u8)v;
    if (option_Load("Lighting", REG_DWORD, &v, sizeof v) && v < MODERN_LIGHTS)
        g_modernOptions.lighting = (u8)v;
    if (option_Load("FarView", REG_DWORD, &v, sizeof v))
        g_modernOptions.farView = v != 0;
}

// The video page's Far view (world/world_pc.c): the terrain as far as the engine can draw it. Not in the editor's edit
// mode, which has a toggle of its own.
int modern_FarView(void)
{
#ifdef RE_EDITOR
    if (editor_Editing())
        return editor_FarView();
#endif
    return g_modernOptions.farView;
}

int modern_SavedDevice(const VideoDeviceList* list)
{
    char name[0x40] = {0};
    if (!option_Load("Renderer", REG_SZ, name, sizeof name - 1))
        return -1;
    for (u32 i = 0; i < list->count; i++)
        if (strcmp(list->devices[i].name, name) == 0)
            return s_picked = (int)i;
    return -1;
}

void modern_ForgetDevice(void)
{
    option_Forget("Renderer");
}

int modern_SavedDisplay(int other)
{
    DWORD v;
    return option_Load("Display", REG_DWORD, &v, sizeof v) && v < DISPLAYS ? (int)v : other;
}

void modern_SaveDisplay(int display)
{
    const DWORD v = (DWORD)display;
    option_Save("Display", REG_DWORD, &v, sizeof v);
}

void modern_SavedWindow(u32* w, u32* h, int* maximized)
{
    DWORD a, b, m;
    if (option_Load("WindowWidth", REG_DWORD, &a, sizeof a) && option_Load("WindowHeight", REG_DWORD, &b, sizeof b) && a >= 640 && b >= 480 &&
        a <= 16384 && b <= 16384) {
        *w = a;
        *h = b;
    }
    if (option_Load("WindowMaximized", REG_DWORD, &m, sizeof m))
        *maximized = m != 0;
}

void modern_SaveWindow(u32 w, u32 h, int maximized)
{
    const DWORD a = w, b = h, m = maximized != 0;
    if (w) {
        option_Save("WindowWidth", REG_DWORD, &a, sizeof a);
        option_Save("WindowHeight", REG_DWORD, &b, sizeof b);
    }
    option_Save("WindowMaximized", REG_DWORD, &m, sizeof m);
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
    static const char* const lights[MODERN_LIGHTS] = {"original", "per vertex", "per pixel", "ray traced",
                                                                "ray traced + AO"};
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
    case OPT_LIGHTING:
        snprintf(s_text[4], sizeof s_text[4], "Lighting: %s", lights[g_modernOptions.lighting]);
        *out = (u32)s_text[4];
        break;
    case OPT_FAR_VIEW:
        *out = g_modernOptions.farView;
        break;
    case OPT_IS_MODERN:   // antialiasing, filter and lighting have an effect
        *out = list->driverType[device] == VIDEO_DRIVER_MODERN;
        break;
    case OPT_RESTART:   // another renderer than the running one
        *out = device != g_AppDescriptor.hal.videoDevice;
        break;
    }
    return 0;
}

// The level editor's settings: one option to a value, saved as the video page saves it. Antialiasing is used when the
// pictures are made again (a level loads), filtering by the textures loaded after.
void modern_SetOptionValue(s32 what, u32 v)
{
    DWORD d = v;
    switch (what) {
    case OPT_ANTIALIASING:
        if (v != 0 && v != 2 && v != 4 && v != 8)
            return;
        g_modernOptions.samples = (u8)v;
        option_Save("Antialiasing", REG_DWORD, &d, sizeof d);
        break;
    case OPT_FILTER:
        if (v >= MODERN_FILTERS)
            return;
        g_modernOptions.filter = (u8)v;
        option_Save("Filtering", REG_DWORD, &d, sizeof d);
        break;
    case OPT_LIGHTING:
        if (v >= MODERN_LIGHTS)
            return;
        g_modernOptions.lighting = (u8)v;
        option_Save("Lighting", REG_DWORD, &d, sizeof d);
        break;
    case OPT_DISPLAY:
        if (v < DISPLAYS && (v != DISPLAY_FULLSCREEN || windowed_CanSwitchMode()))
            windowed_SetDisplay((int)v);
        break;
    }
}

// Goes on to the next choice.
s32 modern_SetOption(s32 what)
{
    const VideoDeviceList* list = g_VideoDeviceList;
    DWORD v;
    switch (what) {
    case OPT_RENDERER:
        s_picked = (Picked() + 1) % list->count;
        option_Save("Renderer", REG_SZ, list->devices[s_picked].name, (DWORD)strlen(list->devices[s_picked].name) + 1);
        break;
    case OPT_ANTIALIASING:
        v = g_modernOptions.samples == 0 ? 2 : g_modernOptions.samples == 8 ? 0 : g_modernOptions.samples * 2u;
        g_modernOptions.samples = (u8)v;  // menuScale_ShellUpdate makes the new pictures
        option_Save("Antialiasing", REG_DWORD, &v, sizeof v);
        break;
    case OPT_FILTER:
        v = (g_modernOptions.filter + 1u) % MODERN_FILTERS;
        g_modernOptions.filter = (u8)v;
        option_Save("Filtering", REG_DWORD, &v, sizeof v);
        break;
    case OPT_LIGHTING:
        v = (g_modernOptions.lighting + 1u) % MODERN_LIGHTS;
        g_modernOptions.lighting = (u8)v;
        option_Save("Lighting", REG_DWORD, &v, sizeof v);
        break;
    case OPT_DISPLAY:
        windowed_SetDisplay((windowed_Display() + 1) % (windowed_CanSwitchMode() ? DISPLAYS : DISPLAY_FULLSCREEN));
        break;
    case OPT_FAR_VIEW:   // the view distance at once, the tile cache it needs from the next level (world_load.c)
        v = !g_modernOptions.farView;
        g_modernOptions.farView = (u8)v;
        option_Save("FarView", REG_DWORD, &v, sizeof v);
        break;
    }
    return 0;
}

// At most about 80 characters: the help line at the bottom of the page has room for no more (the game's own are as long).
const char* modern_OptionHelp(const char* button)
{
    if (strcmp(button, "videobox_5") == 0)
        return "Click to change the renderer. It is used from the next start of the game.";
    if (strcmp(button, "videobox_6") == 0)
        return "Click for smoother edges. Higher values need a faster graphics card.";
    if (strcmp(button, "videobox_7") == 0)
        return "Click for calmer and sharper textures in the distance.";
    if (strcmp(button, "videobox_8") == 0)
        return "Click for a window, a borderless window or full screen.";
    if (strcmp(button, "videobox_10") == 0)
        return "Click to see the terrain about three times as far. Needs a faster graphics card.";
    if (strcmp(button, "videobox_9") == 0)
        return "Click for smoother light, or ray-traced sun shadows and ambient occlusion.";
    return NULL;
}

// ---- the page ----

#define BOX(n, y) BOX_OPTION(n, y, n "-5")
#define BOX_OPTION(n, y, option)                                                                                        \
    "\t\tOBJECT videobox_" n "\n\t\t\tTEXT  1\n\t\t\t254 " y " 211 22\n\t\t\t254 159 354 159 354 259 254 259\n"         \
    "\t\t\t1 8209 0 0 0\n\t\t\t1 0 ff738200\n\t\t\tffb8ff00 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n"                \
    "   FCODE Object Code\n      FCSTART -----------------\n{\n   next_option(" option ");\n}\n"                        \
    "      FCEND -------------------\n"                                                                                 \
    "\t\t\tTEXT\n\t\t\t\t514 ffff8080 ff00afff 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"  \
    "\t\t\t   TSTART\n\n\t\t\t   TEND\n"

// Far view: a check box beside V-Sync, which moves left and is called "V-Sync" for the room. Its frame, tick and text as
// V-Sync's (x4, x4-x, 4), its button 23 of the keyboard navigation (videobox_10).
#define FAR_VIEW_OBJECTS                                                                                                \
    "\t\tOBJECT far_label\n\t\t\tTEXT  1\n\t\t\t386 182 79 22\n\t\t\t207 204 307 204 307 304 207 304\n"                     \
    "\t\t\t1 8193 0 0 0\n\t\t\t0 0 ff828200\n\t\t\tffc8ff00 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n   CODE 0\n"         \
    "\t\t\tTEXT\n\t\t\t\t1280 ffff8080 ff00afff 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"          \
    "\t\t\t   TSTART\nFar view\n\t\t\t   TEND\n"                                                                          \
    "\t\tOBJECT x10\n\t\t\tTEXT  1\n\t\t\t360 182 22 22\n\t\t\t342 257 442 257 442 357 342 357\n"                          \
    "\t\t\t1 8209 0 0 0\n\t\t\t1 0 ff738200\n\t\t\tff0096ff 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n   CODE 0\n"         \
    "\t\t\tTEXT\n\t\t\t\t514 ffff8080 ff0096ff 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"           \
    "\t\t\t   TSTART\n\n\t\t\t   TEND\n"                                                                              \
    "\t\tOBJECT x10-x\n\t\t\tGRPH  0\n\t\t\t360 182 22 22\n\t\t\t290 206 390 206 390 306 290 306\n"                        \
    "\t\t\t0 8193 0 0 0\n\t\t\t1 0 ff738200\n\t\t\tffffffff 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n   CODE 0\n"         \
    "\t\t\tGRAPHIC\n\t\t\t\t0 0 22 22\n\t\t\t\t0 0 255 255\n\t\t\t\t0 0\n\t\t\t\t0 12289\n\t\t\t\t0 0 0 0\n\n\n"           \
    "\t\t\t\t\\scoundrel\\data\\fett\\rogue\\images\\\n\t\t\t\tCheck.TGA\n"                                                \
    "\t\tOBJECT videobox_10\n\t\t\tTEXT  1\n\t\t\t360 182 105 22\n\t\t\t291 206 391 206 391 306 291 306\n"                 \
    "\t\t\t1 8209 0 0 0\n\t\t\t0 0 ffffffff\n\t\t\tffffffff 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n"                    \
    "   FCODE Object Code\n      FCSTART -----------------\n{\n   far_view();\n}\n      FCEND -------------------\n"        \
    "\t\t\tTEXT\n\t\t\t\t0 ffff8080 ffffff00 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"             \
    "\t\t\t   TSTART\n\t\t\t   TEND\n"

// Buttons 18 to 22 of the keyboard navigation are the new boxes: down the right column they are renderer (18), display (21),
// V-Sync (15), antialiasing (19), filter (20), lighting (22).
static const PageEdit s_videoEdits[] = {
    {"\tOBJLIST 58\n", "\tOBJLIST 67\n"},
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
    {"\t\t\t320 206 114 22\n", "\t\t\t280 182 70 22\n"},
    {"\t\t\t290 206 22 22\n", "\t\t\t254 182 22 22\n", 2},
    {"\t\t\t290 206 145 22\n", "\t\t\t254 182 96 22\n"},
    {"\nEnable V-Sync\n", "\nV-Sync\n"},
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
    {"\t\tOBJECT popup_cover_box\n", BOX("5", "116") BOX("6", "215") BOX("7", "248") BOX("8", "149") BOX_OPTION("9", "278", "8")
     FAR_VIEW_OBJECTS "\t\tOBJECT popup_cover_box\n"},
    {"long NUM_NAV_BUTTONS = 18;", "long NUM_NAV_BUTTONS = 24;"},
    {"      \"brightness_dark\",\n      \"gamma_dark\"\n   };",
     "      \"brightness_dark\",\n      \"gamma_dark\",\n      \"videobox_5\",\n      \"videobox_6\",\n      \"videobox_7\",\n      \"videobox_8\",\n      \"videobox_9\",\n      \"videobox_10\"\n   };"},
    {"15,16,17,0};", "15,16,17,18,19,20,21,22,23,0};"},
    {"nav_move_2[4] = {17,3,15,1};", "nav_move_2[4] = {17,3,18,1};"},
    {"nav_move_3[4] = {17,4,15,2};", "nav_move_3[4] = {17,4,18,2};"},
    {"nav_move_10[4] = {-1,6,11,6};", "nav_move_10[4] = {-1,21,11,6};"},
    {"nav_move_13[4] = {12,15,14,8};", "nav_move_13[4] = {12,19,14,8};"},
    {"nav_move_14[4] = {13,8,-1,8};", "nav_move_14[4] = {13,20,-1,8};"},
    {"nav_move_15[4] = {2,7,16,12};",
     "nav_move_15[4] = {21,23,19,12};\nlong nav_move_18[4] = {2,6,21,10};\nlong nav_move_19[4] = {15,7,20,13};\n"
     "long nav_move_20[4] = {19,8,22,14};\nlong nav_move_21[4] = {18,6,15,10};\nlong nav_move_22[4] = {20,9,16,14};\n"
     "long nav_move_23[4] = {21,7,19,15};"},
    {"nav_move_16[4] = {15,9,17,9};", "nav_move_16[4] = {22,9,17,9};"},
    {"nav_move_15,nav_move_16,nav_move_17", "nav_move_15,nav_move_16,nav_move_17,\n      nav_move_18,nav_move_19,nav_move_20,nav_move_21,nav_move_22,nav_move_23"},
    {"   // If brightness bar doesn't exist.\n",
     "   // Antialiasing, filter and lighting are only there for the modern renderers.\n"
     "   if ((but==19) || (but==20) || (but==22))\n   {\n      if (dir == BUTTON_DOWN)\n      {\n"
     "         if (videoData[BRIGHTNESS] >= 0)\n            return(16);\n"
     "         if (videoData[GAMMA_CORRECTION] >= 0)\n            return(17);\n         return(1);\n      }\n"
     "      return(15);\n   }\n   // If brightness bar doesn't exist.\n"},
    {"      set_check_box(\"x4\",videoData[VSYNC_ENABLED]);\n",
     "      set_check_box(\"x4\",videoData[VSYNC_ENABLED]);\n      show_options();\n"},
    {"   make_rollers();\n",
     "   make_rollers();\n   for(i=5; i<11; i++)\n   {\n      sprintf(name,\"videobox_%d\",i);\n"
     "      roller_registerRoller(name,name,name,global_rollover_plain_color,global_rollover_hilite_color);\n   }\n"},
    {"long right_pressed()\n",
     "// Renderer, antialiasing, filter, display, lighting (option 8): the texts, and antialiasing, filter and lighting only\n"
     "// for the modern renderers.\n"
     "long show_options()\n{\n   long text,modern,i,option;\n   char name[200];\n   GetGameData(100,4,0,0,&modern);\n"
     "   for(i=0; i<5; i++)\n   {\n      sprintf(name,\"videobox_%d\",i+5);\n      option = i;\n"
     "      if (i==4)\n         option = 8;\n      GetGameData(100,option,0,0,&text);\n"
     "      obj_ObjectSetVal(obj_ObjectFind(name),TEXT_SETVAL_source_text,text,0,0,0);\n"
     "      if ((i==1) || (i==2) || (i==4))\n         obj_ObjectSetVal(obj_ObjectFind(name),OBJECT_SETVAL_enable,modern,!modern,0,0);\n   }\n"
     "   GetGameData(100,9,0,0,&text);\n   if (!modern)\n      text = -1;\n   set_check_box(\"x10\",text);\n"
     "   obj_ObjectSetVal(obj_ObjectFind(\"videobox_10\"),OBJECT_SETVAL_enable,modern,!modern,0,0);\n"
     "   obj_ObjectSetVal(obj_ObjectFind(\"far_label\"),OBJECT_SETVAL_enable,modern,!modern,0,0);\n}\n"
     "long far_view()\n{\n   long on;\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,9,0,0,1);\n"
     "   GetGameData(100,9,0,0,&on);\n   set_check_box(\"x10\",on);\n}\n"
     "long next_option(long which)\n{\n   long restart;\n   sou_SoundStart(109,127,64,0);\n"
     "   SetGameData(100,which,0,0,1);\n   show_options();\n   GetGameData(100,5,0,0,&restart);\n"
     "   if (which == 0)\n   {\n      if (restart)\n"
     "         start_flashy_explanation(\"Restart the game to use this renderer.\",5000);\n"
     "      else\n         stop_flashy_explanation();\n   }\n}\n"
     "long right_pressed()\n"},
};

// The edited text of a page, or NULL if it is not the file we know.
char* modern_EditVideoPage(const char* file, u32 size)
{
    return option_EditText(option_PageText(file, size), s_videoEdits, sizeof s_videoEdits / sizeof *s_videoEdits, "video");
}

#endif
