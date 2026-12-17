// RE_MODERN_RENDERER: renderer, antialiasing and texture filtering in the options.
//
// The video page is a view file of the game (config\video_P.slb, docs/fett.md section 6), and it stays as it is on the disk:
// modern_PatchView adds three boxes and their script while FettView_Load reads it. Their script asks for the texts and
// changes the options through GetGameData and SetGameData with a category of our own (OPTION_CATEGORY, game_settings.c).
// The options belong to the machine and not to a pilot: they are in HKEY_CURRENT_USER, which needs no administrator (with
// RE_SDL in rogue_re.ini).
#ifdef RE_MODERN_RENDERER
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bgfx_glue/modern.h"
#include "Libs/insane/source/FILE/file.h"
#include "main/game.h"
#include "sdl/registry.h"

#define g_VideoDeviceList RE_GLOBAL(0x00704CD8, VideoDeviceList*)
#define g_AppDescriptor   RE_GLOBAL(0x005F8898, AppDescriptor)
#define OPTIONS_KEY RE_OPTIONS_KEY

ModernOptions g_modernOptions;
static int s_picked = -1;                 // device for the next start; -1: the running one
static char s_text[3][0x60];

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

// ---- what the page's script asks ----

static int Picked(void)
{
    return s_picked >= 0 ? s_picked : g_AppDescriptor.hal.videoDevice;
}

s32 modern_GetOption(s32 what, u32* out)
{
    static const char* const filters[MODERN_FILTERS] = {"original", "smooth", "anisotropic 16x"};
    const VideoDeviceList* list = g_VideoDeviceList;
    const int device = Picked();
    switch (what) {
    case 0:
        if (list->driverType[device] == 2)
            snprintf(s_text[0], sizeof s_text[0], "Direct3D 6");
        else
            snprintf(s_text[0], sizeof s_text[0], "%s", list->devices[device].name);
        *out = (u32)s_text[0];
        break;
    case 1:
        if (g_modernOptions.samples)
            snprintf(s_text[1], sizeof s_text[1], "Antialiasing: %dx", g_modernOptions.samples);
        else
            snprintf(s_text[1], sizeof s_text[1], "Antialiasing: off");
        *out = (u32)s_text[1];
        break;
    case 2:
        snprintf(s_text[2], sizeof s_text[2], "Filter: %s", filters[g_modernOptions.filter]);
        *out = (u32)s_text[2];
        break;
    case 3:   // the other two options have an effect
        *out = list->driverType[device] == VIDEO_DRIVER_MODERN;
        break;
    case 4:   // another renderer than the running one
        *out = device != g_AppDescriptor.hal.videoDevice;
        break;
    }
    return 0;
}

s32 modern_NextOption(s32 what)
{
    const VideoDeviceList* list = g_VideoDeviceList;
    DWORD v;
    switch (what) {
    case 0:
        s_picked = (Picked() + 1) % list->count;
        Save("Renderer", REG_SZ, list->devices[s_picked].name, (DWORD)strlen(list->devices[s_picked].name) + 1);
        break;
    case 1:
        v = g_modernOptions.samples == 0 ? 2 : g_modernOptions.samples == 8 ? 0 : g_modernOptions.samples * 2u;
        g_modernOptions.samples = (u8)v;  // menuScale_ShellUpdate makes the new pictures
        Save("Antialiasing", REG_DWORD, &v, sizeof v);
        break;
    case 2:
        v = (g_modernOptions.filter + 1u) % MODERN_FILTERS;
        g_modernOptions.filter = (u8)v;
        Save("Filtering", REG_DWORD, &v, sizeof v);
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

// {what is in the file, once; what takes its place}. Buttons 18 to 20 of the keyboard navigation are the new boxes: down the
// right column they are renderer (18), V-Sync (15), antialiasing (19), filter (20).
static const char* const s_edits[][2] = {
    {"\tOBJLIST 58\n", "\tOBJLIST 61\n"},
    {"\nCurrent Video Device\n", "\nRenderer\n"},
    {"\t\t\t254 159 200 22\n", "\t\t\t0 0 0 0\n"},   // showcurrentdrivers: the name of the device, never shown
    {"\t\tOBJECT popup_cover_box\n", BOX("5", "159") BOX("6", "229") BOX("7", "252") "\t\tOBJECT popup_cover_box\n"},
    {"long NUM_NAV_BUTTONS = 18;", "long NUM_NAV_BUTTONS = 21;"},
    {"      \"brightness_dark\",\n      \"gamma_dark\"\n   };",
     "      \"brightness_dark\",\n      \"gamma_dark\",\n      \"videobox_5\",\n      \"videobox_6\",\n      \"videobox_7\"\n   };"},
    {"15,16,17,0};", "15,16,17,18,19,20,0};"},
    {"nav_move_2[4] = {17,3,15,1};", "nav_move_2[4] = {17,3,18,1};"},
    {"nav_move_3[4] = {17,4,15,2};", "nav_move_3[4] = {17,4,18,2};"},
    {"nav_move_10[4] = {-1,6,11,6};", "nav_move_10[4] = {-1,18,11,6};"},
    {"nav_move_13[4] = {12,15,14,8};", "nav_move_13[4] = {12,19,14,8};"},
    {"nav_move_14[4] = {13,8,-1,8};", "nav_move_14[4] = {13,20,-1,8};"},
    {"nav_move_15[4] = {2,7,16,12};",
     "nav_move_15[4] = {18,7,19,12};\nlong nav_move_18[4] = {2,7,15,10};\nlong nav_move_19[4] = {15,7,20,13};\n"
     "long nav_move_20[4] = {19,7,16,14};"},
    {"nav_move_16[4] = {15,9,17,9};", "nav_move_16[4] = {20,9,17,9};"},
    {"nav_move_15,nav_move_16,nav_move_17", "nav_move_15,nav_move_16,nav_move_17,\n      nav_move_18,nav_move_19,nav_move_20"},
    {"   // If brightness bar doesn't exist.\n",
     "   // Antialiasing and filter are only there for the modern renderers.\n"
     "   if (but >= 19)\n   {\n      if (dir == BUTTON_DOWN)\n      {\n"
     "         if (videoData[BRIGHTNESS] >= 0)\n            return(16);\n"
     "         if (videoData[GAMMA_CORRECTION] >= 0)\n            return(17);\n         return(1);\n      }\n"
     "      return(15);\n   }\n   // If brightness bar doesn't exist.\n"},
    {"      set_check_box(\"x4\",videoData[VSYNC_ENABLED]);\n",
     "      set_check_box(\"x4\",videoData[VSYNC_ENABLED]);\n      show_options();\n"},
    {"   make_rollers();\n",
     "   make_rollers();\n   for(i=5; i<8; i++)\n   {\n      sprintf(name,\"videobox_%d\",i);\n"
     "      roller_registerRoller(name,name,name,global_rollover_plain_color,global_rollover_hilite_color);\n   }\n"},
    {"long right_pressed()\n",
     "// Renderer, antialiasing and filter: the texts, and the last two only for the modern renderers.\n"
     "long show_options()\n{\n   long text,modern,i;\n   char name[200];\n   GetGameData(100,3,0,0,&modern);\n"
     "   for(i=0; i<3; i++)\n   {\n      sprintf(name,\"videobox_%d\",i+5);\n      GetGameData(100,i,0,0,&text);\n"
     "      obj_ObjectSetVal(obj_ObjectFind(name),TEXT_SETVAL_source_text,text,0,0,0);\n"
     "      if (i > 0)\n         obj_ObjectSetVal(obj_ObjectFind(name),OBJECT_SETVAL_enable,modern,!modern,0,0);\n   }\n}\n"
     "long next_option(long which)\n{\n   long restart;\n   sou_SoundStart(109,127,64,0);\n"
     "   SetGameData(100,which,0,0,1);\n   show_options();\n   GetGameData(100,4,0,0,&restart);\n"
     "   if (which == 0)\n   {\n      if (restart)\n"
     "         start_flashy_explanation(\"Restart the game to use this renderer.\",5000);\n"
     "      else\n         stop_flashy_explanation();\n   }\n}\n"
     "long right_pressed()\n"},
};

// The edited text of the page, or NULL if it is not the file we know.
char* modern_EditVideoPage(const char* file, u32 size)
{
    u32 room = size + 1;
    for (u32 i = 0; i < sizeof s_edits / sizeof *s_edits; i++)
        room += (u32)strlen(s_edits[i][1]);
    char* text = malloc(room);
    if (!text)
        return NULL;
    u32 n = 0;
    for (u32 i = 0; i < size; i++)        // the reader takes lines without \r as well
        if (file[i] != '\r')
            text[n++] = file[i];
    text[n] = '\0';
    for (u32 i = 0; i < sizeof s_edits / sizeof *s_edits; i++) {
        const char *from = s_edits[i][0], *to = s_edits[i][1];
        const size_t a = strlen(from), b = strlen(to);
        char* at = strstr(text, from);
        if (!at || strstr(at + 1, from)) {
            re_Log("modern: the video page is another version, its options stay as they are (edit %u)\n", i);
            free(text);
            return NULL;
        }
        memmove(at + b, at + a, strlen(at + a) + 1);
        memcpy(at, to, b);
    }
    return text;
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
    if (s_page.text || (lstrcmpiA(name, "video_P.slb") != 0 && lstrcmpiA(name, "video.slb") != 0))
        return f;
    const s32 size = io->Length(f);
    char* file = malloc((size_t)size);
    if (!file)
        return f;
    if (io->Read(f, file, size) == size)
        s_page.text = modern_EditVideoPage(file, (u32)size);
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
