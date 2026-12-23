// RE_MODERN_RENDERER: renderer, display, antialiasing, texture filtering, lighting, ambient occlusion and fog on the video
// page; fog and (RE_ENHANCEMENTS, option_pages.c) Wide screen are check boxes.
//
// The page gets six boxes, two check boxes, two titles and their script, and the others move, while it is loaded
// (pc/option_pages.c). The script asks for the texts and changes the options through option_Get and option_Set.
#ifdef RE_MODERN_RENDERER
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bgfx_glue/modern.h"
#include "pc/option_pages.h"
#include "dx_glue/windowed.h"
#include "main/game.h"
#include "Libs/insane/source/clami/value.h"
#ifdef RE_EDITOR
#include "editor/editor.h"
#endif

RE_VAR(0x00704CD8, VideoDeviceList *, g_VideoDeviceList);
RE_VAR(0x005F8898, AppDescriptor, g_AppDescriptor);

ModernOptions g_modernOptions;
static int s_picked = -1;                 // device for the next start; -1: the running one
static char s_text[6][0x60];

// What the scripts read and set. 6 and 7 belong to option_pages.c.
enum { OPT_RENDERER, OPT_ANTIALIASING, OPT_FILTER, OPT_DISPLAY, OPT_IS_MODERN, OPT_RESTART, OPT_LIGHTING = OPTION_LIGHTING,
       OPT_AO = OPTION_AO, OPT_FOG = OPTION_FOG, OPT_REFLECTIONS = OPTION_REFLECTIONS };

// ---- what is saved ----

void modern_LoadOptions(void)
{
    DWORD v;
    if (option_Load("Antialiasing", REG_DWORD, &v, sizeof v) && (v == 2 || v == 4 || v == 8))
        g_modernOptions.samples = (u8)v;
    if (option_Load("Filtering", REG_DWORD, &v, sizeof v) && v < MODERN_FILTERS)
        g_modernOptions.filter = (u8)v;
    if (option_Load("Lighting", REG_DWORD, &v, sizeof v)) {
        if (v < MODERN_LIGHTS && v != 4)
            g_modernOptions.lighting = (u8)v;
        else if (v == 4) {   // "ray traced + AO" of before: the ambient occlusion is an option of its own now
            g_modernOptions.lighting = MODERN_LIGHT_RAYTRACED;
            g_modernOptions.ao = MODERN_AO_GTAO;
        }
    }
    if (option_Load("AmbientOcclusion", REG_DWORD, &v, sizeof v) && v < MODERN_AOS)
        g_modernOptions.ao = (u8)v;
    if (option_Load("Fog", REG_DWORD, &v, sizeof v) && v < MODERN_FOGS)
        g_modernOptions.fog = (u8)v;
    if (option_Load("Reflections", REG_DWORD, &v, sizeof v))
        g_modernOptions.reflections = v != 0;
#ifdef __ANDROID__   // the first start: what a phone does easily; the video page has the rest
    if (!option_Load("Lighting", REG_DWORD, &v, sizeof v))
        g_modernOptions.lighting = MODERN_LIGHT_ORIGINAL;
    if (!option_Load("AmbientOcclusion", REG_DWORD, &v, sizeof v))
        g_modernOptions.ao = MODERN_AO_OFF;
    if (!option_Load("Reflections", REG_DWORD, &v, sizeof v))
        g_modernOptions.reflections = 0;
#endif
#ifdef RE_S30
    // The Mali-400 (s30/s30_dev.c): no antialiasing, lighting on the CPU as the original ("dynamic": with the
    // models' shadows on the ground), fog by the depth.
    g_modernOptions.samples = 0;
    g_modernOptions.filter = g_modernOptions.filter == MODERN_FILTER_ANISOTROPIC ? MODERN_FILTER_MIPMAPS : g_modernOptions.filter;
    if (g_modernOptions.lighting != MODERN_LIGHT_DYNAMIC)
        g_modernOptions.lighting = MODERN_LIGHT_ORIGINAL;
    g_modernOptions.ao = MODERN_AO_OFF;
    g_modernOptions.fog = MODERN_FOG_ORIGINAL;
    g_modernOptions.reflections = 0;
#endif
}

// The editor's Far view (world/world_pc.c, l3d.c): the terrain as far as the engine can draw it, in its edit mode. Never
// in the game itself.
int modern_FarView(void)
{
#ifdef RE_EDITOR
    return editor_FarView();
#else
    return 0;
#endif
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
#ifdef RE_SDL
    // A modern one is the default (App_SelectVideoDevice): the next start needs another by name.
    const VideoDeviceList* list = g_VideoDeviceList;
    for (u32 i = 0; list && i < list->count; i++)
        if (list->driverType[i] == 2) {
            option_Save("Renderer", REG_SZ, list->devices[i].name, (DWORD)strlen(list->devices[i].name) + 1);
            return;
        }
#endif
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
                                                     [MODERN_LIGHT_DYNAMIC] = "dynamic"};
    static const char* const aos[MODERN_AOS] = {"off", "SSAO", "HBAO", "GTAO"};
    const VideoDeviceList* list = g_VideoDeviceList;
    const int device = Picked();
    switch (what) {
    case OPT_RENDERER:
        if (list->driverType[device] == 2)
            snprintf(s_text[0], sizeof s_text[0], "Direct3D 6");
        else
            snprintf(s_text[0], sizeof s_text[0], "%s", list->devices[device].name);
        *out = (u32)Clami_ValueOfPointer(s_text[0]);
        break;
    case OPT_ANTIALIASING:
        if (g_modernOptions.samples)
            snprintf(s_text[1], sizeof s_text[1], "AA: %dx", g_modernOptions.samples);
        else
            snprintf(s_text[1], sizeof s_text[1], "AA: off");
        *out = (u32)Clami_ValueOfPointer(s_text[1]);
        break;
    case OPT_FILTER:
        snprintf(s_text[2], sizeof s_text[2], "Filter: %s", filters[g_modernOptions.filter]);
        *out = (u32)Clami_ValueOfPointer(s_text[2]);
        break;
    case OPT_DISPLAY:
        snprintf(s_text[3], sizeof s_text[3], "Mode: %s", displays[windowed_Display()]);
        *out = (u32)Clami_ValueOfPointer(s_text[3]);
        break;
    case OPT_LIGHTING:
        snprintf(s_text[4], sizeof s_text[4], "Lighting: %s", lights[g_modernOptions.lighting]);
        *out = (u32)Clami_ValueOfPointer(s_text[4]);
        break;
    case OPT_AO:
        snprintf(s_text[5], sizeof s_text[5], "AO: %s", aos[g_modernOptions.ao]);
        *out = (u32)Clami_ValueOfPointer(s_text[5]);
        break;
    case OPT_FOG:   // a check box
        *out = g_modernOptions.fog;
        break;
    case OPT_REFLECTIONS:   // a check box
        *out = g_modernOptions.reflections;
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
        if (v >= MODERN_LIGHTS || v == 4)
            return;
        g_modernOptions.lighting = (u8)v;
        option_Save("Lighting", REG_DWORD, &d, sizeof d);
        break;
    case OPT_DISPLAY:
        if (v < DISPLAYS && (v != DISPLAY_FULLSCREEN || windowed_CanSwitchMode()))
            windowed_SetDisplay((int)v);
        break;
    case OPT_AO:
        if (v >= MODERN_AOS)
            return;
        g_modernOptions.ao = (u8)v;
        option_Save("AmbientOcclusion", REG_DWORD, &d, sizeof d);
        break;
    case OPT_FOG:
        if (v >= MODERN_FOGS)
            return;
        g_modernOptions.fog = (u8)v;
        option_Save("Fog", REG_DWORD, &d, sizeof d);
        break;
    case OPT_REFLECTIONS:
        d = v != 0;
        g_modernOptions.reflections = (u8)d;
        option_Save("Reflections", REG_DWORD, &d, sizeof d);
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
#ifdef RE_S30
        if (v == MODERN_FILTER_ANISOTROPIC)
            v = 0;
#endif
        g_modernOptions.filter = (u8)v;
        option_Save("Filtering", REG_DWORD, &v, sizeof v);
        break;
    case OPT_LIGHTING:
        v = g_modernOptions.lighting == MODERN_LIGHT_PIXEL ? MODERN_LIGHT_DYNAMIC   // from the plainest to the finest
          : g_modernOptions.lighting == MODERN_LIGHT_DYNAMIC ? MODERN_LIGHT_RAYTRACED
          : g_modernOptions.lighting == MODERN_LIGHT_RAYTRACED ? MODERN_LIGHT_ORIGINAL : g_modernOptions.lighting + 1u;
#ifdef RE_S30
        v = g_modernOptions.lighting == MODERN_LIGHT_DYNAMIC ? MODERN_LIGHT_ORIGINAL : MODERN_LIGHT_DYNAMIC;
#endif
        g_modernOptions.lighting = (u8)v;
        option_Save("Lighting", REG_DWORD, &v, sizeof v);
        break;
    case OPT_DISPLAY:
        windowed_SetDisplay((windowed_Display() + 1) % (windowed_CanSwitchMode() ? DISPLAYS : DISPLAY_FULLSCREEN));
        break;
    case OPT_AO:   // at once, as the fog
        v = (g_modernOptions.ao + 1u) % MODERN_AOS;
        g_modernOptions.ao = (u8)v;
        option_Save("AmbientOcclusion", REG_DWORD, &v, sizeof v);
        break;
    case OPT_FOG:
        v = (g_modernOptions.fog + 1u) % MODERN_FOGS;
        g_modernOptions.fog = (u8)v;
        option_Save("Fog", REG_DWORD, &v, sizeof v);
        break;
    case OPT_REFLECTIONS:
        modern_SetOptionValue(OPT_REFLECTIONS, !g_modernOptions.reflections);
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
    if (strcmp(button, "videobox_9") == 0)
#ifdef RE_S30
        return "Click for shadows of the craft and buildings on the ground: dynamic. It is slower.";
#else
        return "Click for smoother light, and sun shadows: dynamic (faster) or ray traced.";
#endif
    if (strcmp(button, "videobox_11") == 0)
        return "Click for darker creases and corners: SSAO, HBAO or GTAO (the best, slowest).";
    if (strcmp(button, "videobox_12") == 0)
        return "Click for fog by the distance: turning the view no longer uncovers things.";
    if (strcmp(button, "videobox_15") == 0)
        return "Click for shiny metal. Needs lighting per pixel, dynamic or ray traced.";
    if (strcmp(button, "videobox_10") == 0)
        return "Click to draw the hills at full detail at any distance, so they keep their shape.";
    if (strcmp(button, "videobox_14") == 0)
        return "Click to draw models at full detail at any distance, so they keep their shape.";
    if (strcmp(button, "videobox_13") == 0)
        return "Click to see more at the sides on a wide screen, or the original stretched 4:3.";
    return NULL;
}

// ---- the page ----

// A box of the right column that shows an option and goes on to its next choice: x, y, width; option: what next_option gets.
#define BOX(n, y, option) BOX_AT(n, "254", y, "251", option)
#define BOX_AT(n, x, y, w, option)                                                                                      \
    "\t\tOBJECT videobox_" n "\n\t\t\tTEXT  1\n\t\t\t" x " " y " " w " 22\n\t\t\t254 159 354 159 354 259 254 259\n"    \
    "\t\t\t1 8209 0 0 0\n\t\t\t1 0 ff738200\n\t\t\tffb8ff00 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n"                \
    "   FCODE Object Code\n      FCSTART -----------------\n{\n   next_option(" option ");\n}\n"                        \
    "      FCEND -------------------\n"                                                                                 \
    "\t\t\tTEXT\n\t\t\t\t514 ffff8080 ff00afff 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"  \
    "\t\t\t   TSTART\n\n\t\t\t   TEND\n"

// A check box, as V-Sync's: its text, frame, tick and the button over them (label, x<n>, x<n>-x, videobox_<n>); a click
// runs fn(). x: the box; lx, lw: the text; bw: the button's width.
#define CHECK_BOX_AT(label, n, x, lx, lw, bw, y, text, fn)                                                                         \
    "\t\tOBJECT " label "\n\t\t\tTEXT  1\n\t\t\t" lx " " y " " lw " 22\n\t\t\t207 204 307 204 307 304 207 304\n"                \
    "\t\t\t1 8193 0 0 0\n\t\t\t0 0 ff828200\n\t\t\tffc8ff00 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n   CODE 0\n"         \
    "\t\t\tTEXT\n\t\t\t\t1280 ffff8080 ff00afff 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"          \
    "\t\t\t   TSTART\n" text "\n\t\t\t   TEND\n"                                                                      \
    "\t\tOBJECT x" n "\n\t\t\tTEXT  1\n\t\t\t" x " " y " 22 22\n\t\t\t342 257 442 257 442 357 342 357\n"                     \
    "\t\t\t1 8209 0 0 0\n\t\t\t1 0 ff738200\n\t\t\tff0096ff 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n   CODE 0\n"         \
    "\t\t\tTEXT\n\t\t\t\t514 ffff8080 ff0096ff 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"           \
    "\t\t\t   TSTART\n\n\t\t\t   TEND\n"                                                                              \
    "\t\tOBJECT x" n "-x\n\t\t\tGRPH  0\n\t\t\t" x " " y " 22 22\n\t\t\t290 206 390 206 390 306 290 306\n"                   \
    "\t\t\t0 8193 0 0 0\n\t\t\t1 0 ff738200\n\t\t\tffffffff 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n   CODE 0\n"         \
    "\t\t\tGRAPHIC\n\t\t\t\t0 0 22 22\n\t\t\t\t0 0 255 255\n\t\t\t\t0 0\n\t\t\t\t0 12289\n\t\t\t\t0 0 0 0\n\n\n"           \
    "\t\t\t\t\\scoundrel\\data\\fett\\rogue\\images\\\n\t\t\t\tCheck.TGA\n"                                                \
    "\t\tOBJECT videobox_" n "\n\t\t\tTEXT  1\n\t\t\t" x " " y " " bw " 22\n\t\t\t291 206 391 206 391 306 291 306\n"            \
    "\t\t\t1 8209 0 0 0\n\t\t\t0 0 ffffffff\n\t\t\tffffffff 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n"                    \
    "   FCODE Object Code\n      FCSTART -----------------\n{\n   " fn "();\n}\n      FCEND -------------------\n"        \
    "\t\t\tTEXT\n\t\t\t\t0 ffff8080 ffffff00 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"             \
    "\t\t\t   TSTART\n\t\t\t   TEND\n"

// One of the grid under both columns: x of the box and of its text.
#define CHECK_BOX(label, n, x, lx, y, text, fn) CHECK_BOX_AT(label, n, x, lx, "98", "143", y, text, fn)

// A title over a group of the right column, as the page's own "Current Video Device" (which becomes "Display").
#define HEADER(name, y, text)                                                                                           \
    "\t\tOBJECT " name "\n\t\t\tTEXT  1\n\t\t\t254 " y " 251 20\n\t\t\t295 144 395 144 395 244 295 244\n"               \
    "\t\t\t0 8193 0 0 0\n\t\t\t0 0 ffffffff\n\t\t\tff0000ff 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n   CODE 0\n"         \
    "\t\t\tTEXT\n\t\t\t\t1536 ffff8080 ff00afff 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"          \
    "\t\t\t   TSTART\n" text "\n\t\t\t   TEND\n"

// The right column, from x 254 to 505, has the boxes with choices, all as wide as it: under Display (y 70) the display mode
// (videobox_8); under Graphics (118) renderer (5), AA (6), filter (7), lighting (9) and AO (11), next to the resolutions.
// Under both columns are the check boxes, three to a row: V-Sync, Wide screen (13), Distance fog (12); Full terrain (10),
// Full models (14), Reflections (15). The third column is the modern renderers' only. Rows 26 apart (4 pixels between the
// boxes); brightness and gamma move down to make room. Buttons 18 to 28 of the keyboard navigation are the new boxes:
// renderer (18), AA (19), filter (20), display (21), lighting (22), AO (23), Distance fog (24), Wide screen (25), Full
// terrain (26), Full models (27), Reflections (28); V-Sync stays 15.
// RE_S30: antialiasing, Reflections, AO and Distance fog, which it cannot do, are hidden (HIDE) and the others close up; the
// navigation leaves them out. NAV_ROW: the box beside the resolution of that row.
#ifdef RE_S30
#define Y_FILTER   "166"
#define Y_LIGHTING "192"
#define HIDE "   obj_ObjectSetVal(obj_ObjectFind(\"videobox_6\"),OBJECT_SETVAL_enable,0,1,0,0);\n"   \
             "   obj_ObjectSetVal(obj_ObjectFind(\"videobox_11\"),OBJECT_SETVAL_enable,0,1,0,0);\n"  \
             "   set_check_box(\"x12\",-1);\n"                                                       \
             "   obj_ObjectSetVal(obj_ObjectFind(\"videobox_12\"),OBJECT_SETVAL_enable,0,1,0,0);\n"  \
             "   obj_ObjectSetVal(obj_ObjectFind(\"fog_label\"),OBJECT_SETVAL_enable,0,1,0,0);\n"  \
             "   set_check_box(\"x15\",-1);\n"                                                       \
             "   obj_ObjectSetVal(obj_ObjectFind(\"videobox_15\"),OBJECT_SETVAL_enable,0,1,0,0);\n"  \
             "   obj_ObjectSetVal(obj_ObjectFind(\"shine_label\"),OBJECT_SETVAL_enable,0,1,0,0);\n"
#define NAV_AFTER_RENDERER  "20"
#define NAV_BEFORE_FILTER   "18"
#define NAV_AFTER_LIGHTING  "25"
#define NAV_BEFORE_CHECKS   "22"
#define NAV_ROW2 "20"
#define NAV_ROW3 "22"
#define NAV_ROW5 "22"
#else
#define Y_FILTER   "192"
#define Y_LIGHTING "218"
#define HIDE ""
#define NAV_AFTER_RENDERER  "19"
#define NAV_BEFORE_FILTER   "19"
#define NAV_AFTER_LIGHTING  "23"
#define NAV_BEFORE_CHECKS   "23"
#define NAV_ROW2 "19"
#define NAV_ROW3 "20"
#define NAV_ROW5 "23"
#endif
static const PageEdit s_videoEdits[] = {
    {"\tOBJLIST 58\n", "\tOBJLIST 85\n"},
    // The resolutions begin higher and have gaps.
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
    // "Current Video Device" is the title of the Display group; V-Sync goes into the grid, with a shorter name.
    {"\t\t\t290 135 144 22\n", "\t\t\t254 70 251 20\n"},
    {"\nCurrent Video Device\n", "\nDisplay\n"},
    {"\t\t\t320 206 114 22\n", "\t\t\t92 274 98 22\n"},
    {"\t\t\t290 206 22 22\n", "\t\t\t66 274 22 22\n", 2},
    {"\t\t\t290 206 145 22\n", "\t\t\t66 274 143 22\n"},
    {"\nEnable V-Sync\n", "\nV-Sync\n"},
    // Brightness and gamma lower down.
    {"\t\t\t65 283 112 21\n", "\t\t\t65 320 112 21\n"},
    {"\t\t\t89 306 353 22\n", "\t\t\t89 340 353 22\n", 2},
    {"\t\t\t66 306 22 22\n", "\t\t\t66 340 22 22\n"},
    {"\t\t\t443 306 22 22\n", "\t\t\t443 340 22 22\n"},
    {"\t\t\t65 333 112 21\n", "\t\t\t65 361 112 21\n"},
    {"\t\t\t89 356 353 22\n", "\t\t\t89 382 353 22\n", 2},
    {"\t\t\t66 356 22 22\n", "\t\t\t66 382 22 22\n"},
    {"\t\t\t443 356 22 22\n", "\t\t\t443 382 22 22\n"},
    {"\t\t\t254 159 200 22\n", "\t\t\t0 0 0 0\n"},   // showcurrentdrivers: the name of the device, never shown
    {"\t\tOBJECT popup_cover_box\n",
     BOX("8", "92", "3") HEADER("graphics_title", "118", "Graphics") BOX("5", "140", "0") BOX("6", "166", "1")
     BOX("7", Y_FILTER, "2") BOX("9", Y_LIGHTING, "8") BOX("11", "244", "11")
     CHECK_BOX("wide_label", "13", "214", "240", "274", "Wide screen", "wide_screen")
     CHECK_BOX("fog_label", "12", "362", "388", "274", "Distance fog", "distance_fog")
     CHECK_BOX("terrain_label", "10", "66", "92", "298", "Full terrain", "full_terrain")
     CHECK_BOX("models_label", "14", "214", "240", "298", "Full models", "full_models")
     CHECK_BOX("shine_label", "15", "362", "388", "298", "Reflections", "reflections")
     "\t\tOBJECT popup_cover_box\n"},
    {"long NUM_NAV_BUTTONS = 18;", "long NUM_NAV_BUTTONS = 29;"},
    {"      \"brightness_dark\",\n      \"gamma_dark\"\n   };",
     "      \"brightness_dark\",\n      \"gamma_dark\",\n      \"videobox_5\",\n      \"videobox_6\",\n      \"videobox_7\",\n"
     "      \"videobox_8\",\n      \"videobox_9\",\n      \"videobox_11\",\n      \"videobox_12\",\n"
     "      \"videobox_13\",\n      \"videobox_10\",\n      \"videobox_14\",\n      \"videobox_15\"\n   };"},
    {"14,15,16,17,0};", "14,21,18,19,20,22,23,15,25,24,26,27,28,16,17,0};"},
    {"nav_move_2[4] = {17,3,15,1};", "nav_move_2[4] = {17,3,21,1};"},
    {"nav_move_3[4] = {17,4,15,2};", "nav_move_3[4] = {17,4,21,2};"},
    // {up, right, down, left}
    {"nav_move_6[4] = {5,10,7,10};", "nav_move_6[4] = {5,10,7,18};"},
    {"nav_move_7[4] = {6,12,8,15};", "nav_move_7[4] = {6,12,8,22};"},
    {"nav_move_8[4] = {7,13,9,15};", "nav_move_8[4] = {7,13,9,24};"},
    {"nav_move_10[4] = {-1,6,11,6};", "nav_move_10[4] = {-1,18,11,6};"},
    {"nav_move_11[4] = {10,15,12,7};", "nav_move_11[4] = {10," NAV_ROW2 ",12,7};"},
    {"nav_move_12[4] = {11,15,13,7};", "nav_move_12[4] = {11," NAV_ROW3 ",13,7};"},
    {"nav_move_13[4] = {12,15,14,8};", "nav_move_13[4] = {12,22,14,8};"},
    {"nav_move_14[4] = {13,8,-1,8};", "nav_move_14[4] = {13," NAV_ROW5 ",-1,8};"},
    {"nav_move_15[4] = {2,7,16,12};",
     "nav_move_15[4] = {14,25,26,8};\nlong nav_move_18[4] = {21,6," NAV_AFTER_RENDERER ",10};\nlong nav_move_19[4] = {18,6,20,11};\n"
     "long nav_move_20[4] = {" NAV_BEFORE_FILTER ",7,22,12};\nlong nav_move_21[4] = {2,5,18,10};\n"
     "long nav_move_22[4] = {20,7," NAV_AFTER_LIGHTING ",13};\nlong nav_move_23[4] = {22,8,25,14};\n"
     "long nav_move_24[4] = {" NAV_BEFORE_CHECKS ",8,28,25};\nlong nav_move_25[4] = {" NAV_BEFORE_CHECKS ",24,27,15};\n"
     "long nav_move_26[4] = {15,27,16,9};\nlong nav_move_27[4] = {25,28,16,26};\nlong nav_move_28[4] = {24,9,16,27};"},
    {"nav_move_16[4] = {15,9,17,9};", "nav_move_16[4] = {26,9,17,9};"},
    // Down from the resolutions: to the check boxes.
    {"         return(14);\n      }else\n         if (videoData[BRIGHTNESS] >= 0)\n            return(16);\n         else\n"
     "         if (videoData[GAMMA_CORRECTION] >= 0)\n            return(17);\n         else\n            return(1);\n",
     "         return(14);\n      }else\n         return(15);\n"},
    {"      if (dir == BUTTON_DOWN)\n         if (videoData[BRIGHTNESS] >= 0)\n            return(16);\n         else\n"
     "         if (videoData[GAMMA_CORRECTION] >= 0)\n            return(17);\n         else\n            return(1);\n      return(9+num_res);\n",
     "      if (dir == BUTTON_DOWN)\n         return(15);\n      return(9+num_res);\n"},
    {"nav_move_15,nav_move_16,nav_move_17",
     "nav_move_15,nav_move_16,nav_move_17,\n      nav_move_18,nav_move_19,nav_move_20,nav_move_21,nav_move_22,nav_move_23,\n"
     "      nav_move_24,nav_move_25,nav_move_26,nav_move_27,nav_move_28"},
    {"   // If brightness bar doesn't exist.\n",
     "   // Some are only there for the modern renderers. Of the boxes with choices: down goes on to the check boxes,\n"
     "   // anything else back to the renderer. Of the check boxes' third column: right goes on past it, else back left.\n"
     "   if ((but==24) || (but==28))\n   {\n      if (dir == BUTTON_RIGHT)\n         return(8);\n"
     "      if (but == 24)\n         return(25);\n      return(27);\n   }\n"
     "   if ((but==19) || (but==20) || (but==22) || (but==23))\n   {\n"
     "      if (dir == BUTTON_DOWN)\n         return(15);\n"
     "      return(18);\n   }\n   // If brightness bar doesn't exist.\n"},
    {"      set_check_box(\"x4\",videoData[VSYNC_ENABLED]);\n",
     "      set_check_box(\"x4\",videoData[VSYNC_ENABLED]);\n      show_options();\n"},
    {"   make_rollers();\n",
     "   make_rollers();\n   for(i=5; i<16; i++)\n   {\n      sprintf(name,\"videobox_%d\",i);\n"
     "      roller_registerRoller(name,name,name,global_rollover_plain_color,global_rollover_hilite_color);\n   }\n"},
    {"long right_pressed()\n",
     "// The boxes' texts: renderer, antialiasing, filter, display, lighting (option 8) and AO (11); all but renderer\n"
     "// and display only for the modern renderers. The check boxes Distance fog (12, modern only), Wide screen (10), Full\n"
     "// terrain (9) and Full models (13).\n"
     "long show_options()\n{\n   long text,modern,i,option;\n   char name[200];\n   GetGameData(100,4,0,0,&modern);\n"
     "   for(i=0; i<6; i++)\n   {\n      option = i;\n      if (i==4)\n         option = 8;\n      if (i>4)\n"
     "         option = i+6;\n      sprintf(name,\"videobox_%d\",i+5);\n      if (i>4)\n"
     "         sprintf(name,\"videobox_%d\",i+6);\n      GetGameData(100,option,0,0,&text);\n"
     "      obj_ObjectSetVal(obj_ObjectFind(name),TEXT_SETVAL_source_text,text,0,0,0);\n"
     "      if ((i==1) || (i==2) || (i>=4))\n         obj_ObjectSetVal(obj_ObjectFind(name),OBJECT_SETVAL_enable,modern,!modern,0,0);\n   }\n"
     "   GetGameData(100,12,0,0,&text);\n   if (!modern)\n      text = -1;\n   set_check_box(\"x12\",text);\n"
     "   obj_ObjectSetVal(obj_ObjectFind(\"videobox_12\"),OBJECT_SETVAL_enable,modern,!modern,0,0);\n"
     "   obj_ObjectSetVal(obj_ObjectFind(\"fog_label\"),OBJECT_SETVAL_enable,modern,!modern,0,0);\n"
     "   GetGameData(100,17,0,0,&text);\n   if (!modern)\n      text = -1;\n   set_check_box(\"x15\",text);\n"
     "   obj_ObjectSetVal(obj_ObjectFind(\"videobox_15\"),OBJECT_SETVAL_enable,modern,!modern,0,0);\n"
     "   obj_ObjectSetVal(obj_ObjectFind(\"shine_label\"),OBJECT_SETVAL_enable,modern,!modern,0,0);\n"
     HIDE
     "   GetGameData(100,10,0,0,&text);\n   set_check_box(\"x13\",text);\n"
     "   GetGameData(100,9,0,0,&text);\n   set_check_box(\"x10\",text);\n"
     "   GetGameData(100,13,0,0,&text);\n   set_check_box(\"x14\",text);\n}\n"
     "long full_terrain()\n{\n   long on;\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,9,0,0,1);\n"
     "   GetGameData(100,9,0,0,&on);\n   set_check_box(\"x10\",on);\n}\n"
     "long full_models()\n{\n   long on;\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,13,0,0,1);\n"
     "   GetGameData(100,13,0,0,&on);\n   set_check_box(\"x14\",on);\n}\n"
     "long distance_fog()\n{\n   long on;\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,12,0,0,1);\n"
     "   GetGameData(100,12,0,0,&on);\n   set_check_box(\"x12\",on);\n}\n"
     "long reflections()\n{\n   long on;\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,17,0,0,1);\n"
     "   GetGameData(100,17,0,0,&on);\n   set_check_box(\"x15\",on);\n}\n"
     "long wide_screen()\n{\n   long on;\n   sou_SoundStart(109,127,64,0);\n   SetGameData(100,10,0,0,1);\n"
     "   GetGameData(100,10,0,0,&on);\n   set_check_box(\"x13\",on);\n}\n"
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
