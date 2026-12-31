// RE_ENHANCEMENTS (standalone): the mods page of the options: every folder in mods, a check box to switch it off, and what is wrong with it.
//
// The general page has a box that leads here (option_pages.c, s_modsButtonEdits). The view "mods.slb" is no file of the game: FettView_Load
// opens the audio page for it (option_ViewFile), and mods_EditPage keeps its frame, tabs and buttons and puts our own objects and
// scripts in place of the rest. The scripts ask with GetGameData and SetGameData (OPTION_MODS and on), b being the mod's number.
#if defined(RE_STANDALONE) && defined(RE_ENHANCEMENTS)
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "re/hook.h"
#include "re/mods.h"
#include "craft/craft_ctrl.h"
#include "craft/craft_fire.h"
#include "craft/mod_ships.h"
#include "main/game.h"
#include "main/speech_files.h"
#include "pc/option_pages.h"
#include "Libs/insane/source/clami/value.h"

// ---- what the scripts ask ----

enum { ROWS = 7 };                      // as in the scripts
static unsigned char s_wasOff[MODS_MAX];     // when the page was opened, for "cancel"
static int s_count, s_top;              // s_top: the mod in the first row

// Text for the page's font: ^ would begin one of its commands.
static const char* Clean(char* text)
{
    for (char* c = text; *c; c++)
        if (*c == '^' || *c == '\n' || *c == '\r' || *c == '\t')
            *c = ' ';
    return text;
}

static const char* RootOf(int i)
{
    static char root[MAX_PATH + 8];
    snprintf(root, sizeof root, "mods\\%s", mods_Name(i));
    return root;
}

static const char* NameOf(int i)
{
    static char name[ROWS][32];
    char* out = name[i % ROWS];
    if (!modship_TitleIn(RootOf(i), out, sizeof name[0]))
        snprintf(out, sizeof name[0], strlen(mods_Name(i)) < sizeof name[0] ? "%s" : "%.27s...", mods_Name(i));
    return Clean(out);
}

static int IsWrong(int i)
{
    int count;
    return mods_IsLoaded(mods_Name(i)) && !mods_IsOff(mods_Name(i)) && mods_ProblemOf(mods_Name(i), &count) != NULL;
}

// "Ship with bombs, on Y-wing missions. Unlocked by BOMBSAWAY": two lines of the page have room for it.
static void DescribeShip(const ModShip* s, char* out, size_t size)
{
    static const struct { int weapon; const char* name; } weapons[] = {{SECONDARY_MISSILE, "missiles"}, {SECONDARY_HOMING_MISSILE, "seeker missiles"},
        {SECONDARY_BOMB, "bombs"}, {SECONDARY_TORPEDO, "torpedoes"}, {SECONDARY_HOMING_TORPEDO, "seeker torpedoes"},
        {SECONDARY_CLUSTER, "cluster missiles"}, {SECONDARY_HOMING_CLUSTER, "seeker cluster missiles"}};
    static const struct { u32 craft; const char* name; } missions[] = {{CRAFTBIT_XWING, "X-wing"}, {CRAFTBIT_YWING, "Y-wing"},
        {CRAFTBIT_AWING, "A-wing"}, {CRAFTBIT_VWING, "V-wing"}, {CRAFTBIT_TIE, "TIE Interceptor"}, {CRAFTBIT_NABOO, "Naboo Starfighter"}};
    const char *special = s->throttle.burst > 0.0f ? "a speed burst" : NULL, *where = NULL;
    for (size_t i = 0; i < sizeof weapons / sizeof weapons[0]; i++)
        if (s->v.secondary == weapons[i].weapon)
            special = weapons[i].name;
    for (size_t i = 0; i < sizeof missions / sizeof missions[0]; i++)
        if (s->missions == missions[i].craft)
            where = missions[i].name;
    snprintf(out, size, "Ship%s%s%s%s%s%s%s", special ? " with " : "", special ? special : "", special && where ? "," : "", where ? " on " : "",
             where ? where : "", where ? " missions." : ".", !s->code[0] ? "" : modship_NeedsCode(s) ? " Passcode: " : " Unlocked by ");
    const size_t n = strlen(out);
    snprintf(out + n, size - n, "%s", s->code);
}

static const char* StateOf(int i)
{
    static char state[ROWS][240];
    char* out = state[i % ROWS];
    const size_t size = sizeof state[0];
    const char* name = mods_Name(i);
    const int off = mods_IsOff(name);
    if (!mods_IsLoaded(name)) {
        snprintf(out, size, "%s", off ? "Off" : mods_ChosenAtStart() ? "Not used: the game was started with -mod or -nomods" : "On from the next start");
        return out;
    }
    if (off) {
        snprintf(out, size, "Off from the next start");
        return out;
    }
    u32 ship = 0;
    const ModShip* s = modship_OfFolder(RootOf(i), &ship);
    if (s != NULL)
        modship_Usable(ship);           // looks at its model; the shell has the game's data open
    int count;
    const char* problem = mods_ProblemOf(name, &count);
    const int files = mods_FileCount(name), lines = (int)speechfiles_CountIn(RootOf(i));
    if (problem && count > 1)
        snprintf(out, size, "%s (and %d more in rogue_re.log)", problem, count - 1);
    else if (problem)
        snprintf(out, size, "%s", problem);
    else if (s)
        DescribeShip(s, out, size);
    else if (files && lines)
        snprintf(out, size, "%d file%s and %d voice line%s", files, files == 1 ? "" : "s", lines, lines == 1 ? "" : "s");
    else if (lines)
        snprintf(out, size, lines == 1 ? "%d voice line" : "%d voice lines", lines);
    else if (files)
        snprintf(out, size, files == 1 ? "%d file" : "%d files", files);
    else
        snprintf(out, size, "There is nothing in it that the game uses");
    if (out[0] >= 'a' && out[0] <= 'z' && strncmp(out, "ship.ini", 8) != 0)
        out[0] -= 'a' - 'A';
    return Clean(out);
}

static int NeedsRestart(void)
{
    for (int i = 0; i < s_count && !mods_ChosenAtStart(); i++)
        if (mods_IsLoaded(mods_Name(i)) == mods_IsOff(mods_Name(i)))
            return 1;
    return 0;
}

int option_GetMod(int what, int i, unsigned* out)
{
    *out = 0;
    if (what == OPTION_MODS) {
        *out = (unsigned)s_count;
        return 0;
    }
    if (what == OPTION_MODS_RESTART) {
        *out = (unsigned)NeedsRestart();
        return 0;
    }
    if (i < 0 || i >= s_count)
        return 0;
    if (what == OPTION_MOD_NAME) {
        s_top = i / ROWS * ROWS;
        *out = (unsigned)Clami_ValueOfPointer(NameOf(i));
    } else if (what == OPTION_MOD_STATE) {
        *out = (unsigned)Clami_ValueOfPointer(StateOf(i));
    } else if (what == OPTION_MOD_ON) {
        *out = !mods_IsOff(mods_Name(i));
    } else if (what == OPTION_MOD_WRONG) {
        *out = (unsigned)IsWrong(i);
    }
    return 0;
}

int option_SetMod(int what, int i, int value)
{
    if (what == OPTION_MODS) {          // 0: the page opens, 1: all on ("defaults"), 2: as they were then ("cancel")
        if (value == 0) {
            modship_Count();            // reads the ship.ini files
            s_count = mods_Scan();
        }
        for (int k = 0; k < s_count; k++) {
            if (value == 0)
                s_wasOff[k] = (unsigned char)mods_IsOff(mods_Name(k));
            else
                mods_SetOff(mods_Name(k), value == 2 && s_wasOff[k]);
        }
    } else if (what == OPTION_MOD_ON && i >= 0 && i < s_count) {
        mods_SetOff(mods_Name(i), !mods_IsOff(mods_Name(i)));
    }
    return 0;
}

const char* option_ModHelp(const char* button)
{
    static char text[96];
    if (strcmp(button, "generalbox_10") == 0)
        return "Click to see the mods, and to switch them on and off.";
    if (strcmp(button, "modpage_0") == 0 || strcmp(button, "modpage_1") == 0)
        return "Click to see more mods.";
    if (strncmp(button, "modbox_", 7) != 0)
        return NULL;
    const char* name = mods_Name(s_top + atoi(button + 7));
    snprintf(text, sizeof text, "Click to switch this mod on or off. Its folder: %.*s%s", strlen(name) > 36 ? 33 : 36, name,
             strlen(name) > 36 ? "..." : "");
    return Clean(text);
}

// ---- the page ----

static const char* const s_kept[] = {        // of the audio page's objects
    "GlassAnim", "Tbar", "0", "Rbar", "Bbar", "Lbar", "expline", "general_button", "video_button", "audio_button", "keyboard_button",
    "mouse_button", "joystick_button", "start_button", "defaults_button", "cancel_button", "roster_button", "quit_button", "Tcap", "Rcap",
    "Bcap", "currentplayer", "current_player",
};

#define OBJECT(name, class, x, y, w, h, flags, frame, back, fore)                                                              \
    "\t\tOBJECT " name "\n\t\t\t" class "\n\t\t\t" x " " y " " w " " h "\n\t\t\t0 0 100 0 100 100 0 100\n\t\t\t" flags " 0 0 0\n"  \
    "\t\t\t" frame " 0 " back "\n\t\t\t" fore " 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n"
#define NO_CODE     "   CODE 0\n"
#define CODE(text)  "   FCODE Object Code\n      FCSTART -----------------\n{\n   " text "\n}\n      FCEND -------------------\n"
#define TEXT_PART(options, margins, text)                                                                                       \
    "\t\t\tTEXT\n\t\t\t\t" options " ffff8080 ff00afff " margins "\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"   \
    "\t\t\t   TSTART\n" text "\t\t\t   TEND\n"
// Text that is only to be read; a long one goes on in a second line.
#define LABEL(name, x, y, w, h, color, text) \
    OBJECT(name, "TEXT  1", x, y, w, h, "0 8193", "0", "ffffffff", color) NO_CODE TEXT_PART("512", "1 1 5 5", text)
#define BOX(name, x, y, w, code, text) \
    OBJECT(name, "TEXT  1", x, y, w, "22", "1 8209", "1", "ff738200", "ffb8ff00") CODE(code) TEXT_PART("514", "5 5 5 5", text)
// A mod: its check box, its name and what there is to say about it, and the button over all of them. y5: y + 5
#define ROW(n, y, y5)                                                                                                         \
    LABEL("modname_" n, "56", y, "156", "32", "ffb8ff00", "") LABEL("modstate_" n, "214", y, "292", "32", "ffb8ff00", "")       \
    OBJECT("x" n, "TEXT  1", "32", y5, "22", "22", "1 8209", "1", "ff738200", "ff0096ff") NO_CODE TEXT_PART("514", "5 5 5 5", "\n")  \
    OBJECT("x" n "-x", "GRPH  0", "32", y5, "22", "22", "0 8193", "1", "ff738200", "ffffffff") NO_CODE                         \
    "\t\t\tGRAPHIC\n\t\t\t\t0 0 22 22\n\t\t\t\t0 0 255 255\n\t\t\t\t0 0\n\t\t\t\t0 12289\n\t\t\t\t0 0 0 0\n\n\n"                 \
    "\t\t\t\t\\scoundrel\\data\\fett\\rogue\\images\\\n\t\t\t\tCheck.TGA\n"                                                    \
    OBJECT("modbox_" n, "TEXT  1", "32", y, "474", "32", "1 8209", "0", "ffffffff", "ffffffff")                                \
    CODE("switch_mod(" n ");") TEXT_PART("0", "5 5 5 5", "")

static const char* const s_objects[] = {
    LABEL("modnote", "190", "82", "316", "24", "ff0000ff", "Changes count from the next start of the game.\n"),
    LABEL("modnone", "56", "118", "440", "32", "ffb8ff00", "There are no mods. Each has a folder of its own in \"mods\", in the game's folder.\n"),
    ROW("0", "118", "123"), ROW("1", "154", "159"), ROW("2", "190", "195"), ROW("3", "226", "231"), ROW("4", "262", "267"),
    ROW("5", "298", "303"), ROW("6", "334", "339"),
    BOX("modpage_0", "32", "374", "100", "turn_page(-1);", "Previous\n"), BOX("modpage_1", "140", "374", "100", "turn_page(1);", "Next\n"),
    LABEL("modpages", "248", "374", "140", "22", "ffb8ff00", ""),
};

// The buttons of the keyboard navigation: 0 to 5 the tabs, 6 to 10 the buttons on the right, 11 to 17 the mods, 18 and 19 the
// boxes to the other pages of the list. All moves are worked out in view_get_next_button.
static const char* const s_scripts[] = {
    "   FCODE View Enter\n      FCSTART -----------------\n"
    "#include \"rogue\\\\scripts\\\\globals.s\"\n#include \"rogue\\\\scripts\\\\roller.s\"\n#include \"rogue\\\\scripts\\\\kev_butn.s\"\n\n"
    "long glassObj, soundHandle;\nlong num_mods = 0, top_mod = 0, shown_mods = 0;\n"
    "long current_cover_pos = 2;\nlong cover_object[3];\n\n"
    "// Closes the covers; the roster's button asks for it.\n"
    "long set_button_covers(int position)\n{\n   if (position == current_cover_pos)\n      return;\n"
    "   sou_SoundStart(47,127,64,0);\n   sou_SoundStart(77,127,64,0);\n   if (position == 0)\n   {\n"
    "      slide_object_x_y(cover_object[0],11,0,0,550);\n      slide_object_x_y(cover_object[1],518,66,50,400);\n"
    "      slide_object_x_y(cover_object[2],-15,440,75,300);\n   }\n   current_cover_pos = position;\n}\n\n",

    "long NUM_NAV_BUTTONS = 20;\nlong nav_button_names[NUM_NAV_BUTTONS]={\n"
    "      \"general_button\",\"video_button\",\"audio_button\",\"keyboard_button\",\"mouse_button\",\"joystick_button\",\n"
    "      \"start_button\",\"roster_button\",\"defaults_button\",\"cancel_button\",\"quit_button\",\n"
    "      \"modbox_0\",\"modbox_1\",\"modbox_2\",\"modbox_3\",\"modbox_4\",\"modbox_5\",\"modbox_6\",\n"
    "      \"modpage_0\",\"modpage_1\"\n   };\n"
    "long nav_button_tab_order[NUM_NAV_BUTTONS]={\n   1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,0};\n"
    "long nav_ask[4] = {-1,-1,-1,-1};\nplong nav_move_array[NUM_NAV_BUTTONS]={\n"
    "      nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,\n"
    "      nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,nav_ask,nav_ask\n   };\n\n",

    "// Where a move from a button goes.\n"
    "long view_get_next_button(long but, long dir)\n{\n   long pages, last;\n   pages = 0;\n   if (num_mods > 7)\n      pages = 1;\n"
    "   last = 10 + shown_mods;\n"
    "   if (but <= 5)\n   {\n"
    "      if (dir == BUTTON_LEFT)\n         return((but+5) % 6);\n      if (dir == BUTTON_RIGHT)\n         return((but+1) % 6);\n"
    "      if (dir == BUTTON_DOWN)\n      {\n         if ((but == 5) || (shown_mods == 0))\n            return(6);\n         return(11);\n      }\n"
    "      if ((but == 5) || (shown_mods == 0))\n         return(10);\n      if (pages)\n         return(18);\n      return(last);\n   }\n"
    "   if (but <= 10)\n   {\n"
    "      if (dir == BUTTON_UP)\n         return(but-1);\n      if (dir == BUTTON_DOWN)\n      {\n         if (but == 10)\n"
    "            return(5);\n         return(but+1);\n      }\n"
    "      if (shown_mods == 0)\n         return(0);\n      but = 11 + (but-6);\n      if (but > last)\n         return(last);\n      return(but);\n   }\n"
    "   if (but <= 17)\n   {\n"
    "      if (dir == BUTTON_UP)\n      {\n         if (but == 11)\n            return(0);\n         return(but-1);\n      }\n"
    "      if (dir == BUTTON_DOWN)\n      {\n         if (but < last)\n            return(but+1);\n         if (pages)\n            return(18);\n"
    "         return(0);\n      }\n"
    "      but = 6 + (but-11);\n      if (but > 10)\n         return(10);\n      return(but);\n   }\n"
    "   if (dir == BUTTON_UP)\n      return(last);\n   if (dir == BUTTON_DOWN)\n      return(0);\n"
    "   if (but == 18)\n   {\n      if (dir == BUTTON_RIGHT)\n         return(19);\n      return(10);\n   }\n"
    "   if (dir == BUTTON_RIGHT)\n      return(10);\n   return(18);\n}\n\n",

    "long show_object(long name, long shown)\n{\n   obj_ObjectSetVal(obj_ObjectFind(name),OBJECT_SETVAL_enable,shown,!shown,0,0);\n}\n\n"
    "// Fills in the list, or hides it.\n"
    "long show_mods(long enabled)\n{\n   long i,mod,on,wrong,text,shown,pages;\n   char name[40];\n   char numbers[80];\n"
    "   GetGameData(100,24,0,0,&num_mods);\n   shown_mods = num_mods - top_mod;\n   if (shown_mods > 7)\n      shown_mods = 7;\n"
    "   for(i=0; i<7; i++)\n   {\n      shown = 0;\n      on = 0;\n      if (enabled && (i < shown_mods))\n         shown = 1;\n"
    "      mod = top_mod + i;\n      if (shown)\n      {\n"
    "         GetGameData(100,25,mod,0,&text);\n         sprintf(name,\"modname_%d\",i);\n"
    "         obj_ObjectSetVal(obj_ObjectFind(name),TEXT_SETVAL_source_text,text,0,0,0);\n"
    "         GetGameData(100,26,mod,0,&text);\n         sprintf(name,\"modstate_%d\",i);\n"
    "         obj_ObjectSetVal(obj_ObjectFind(name),TEXT_SETVAL_source_text,text,0,0,0);\n"
    "         GetGameData(100,28,mod,0,&wrong);\n         if (wrong)\n"
    "            obj_ObjectSetVal(obj_ObjectFind(name),OBJECT_SETVAL_fore_color,0xff0096ff,0,0,0);\n         else\n"
    "            obj_ObjectSetVal(obj_ObjectFind(name),OBJECT_SETVAL_fore_color,global_rollover_plain_color,0,0,0);\n"
    "         GetGameData(100,27,mod,0,&on);\n      }\n"
    "      sprintf(name,\"modname_%d\",i);\n      show_object(name,shown);\n"
    "      sprintf(name,\"modstate_%d\",i);\n      show_object(name,shown);\n"
    "      sprintf(name,\"modbox_%d\",i);\n      show_object(name,shown);\n"
    "      sprintf(name,\"x%d-x\",i);\n      show_object(name,on);\n"
    "      if (on)\n         shown = 0;\n      sprintf(name,\"x%d\",i);\n      show_object(name,shown);\n   }\n"
    "   pages = 0;\n   if (enabled && (num_mods > 7))\n      pages = 1;\n"
    "   show_object(\"modpage_0\",pages);\n   show_object(\"modpage_1\",pages);\n"
    "   sprintf(numbers,\"%d to %d of %d\",top_mod+1,top_mod+shown_mods,num_mods);\n"
    "   obj_ObjectSetVal(obj_ObjectFind(\"modpages\"),TEXT_SETVAL_source_text,numbers,0,0,0);\n   show_object(\"modpages\",pages);\n"
    "   shown = 0;\n   if (enabled && (num_mods == 0))\n      shown = 1;\n   show_object(\"modnone\",shown);\n"
    "   show_object(\"modnote\",enabled);\n   show_object(\"0\",enabled);\n}\n\n",

    "// Says so when other mods are on than the game started with.\n"
    "long mods_changed()\n{\n   long restart;\n   show_mods(TRUE);\n   GetGameData(100,29,0,0,&restart);\n   if (restart)\n"
    "      start_flashy_explanation(\"Restart the game to use the mods as they are now.\",5000);\n   else\n      stop_flashy_explanation();\n}\n\n"
    "long switch_mod(long row)\n{\n   if (row >= shown_mods)\n      return;\n   sou_SoundStart(109,127,64,0);\n"
    "   SetGameData(100,27,top_mod+row,0,1);\n   mods_changed();\n}\n\n"
    "long turn_page(long dir)\n{\n   sou_SoundStart(109,127,64,0);\n   top_mod = top_mod + (dir*7);\n"
    "   if (top_mod < 0)\n      top_mod = ((num_mods-1)/7)*7;\n   if (top_mod >= num_mods)\n      top_mod = 0;\n   show_mods(TRUE);\n}\n\n"
    "// 1: all on, 2: as they were when the page was opened.\n"
    "long set_all_mods(long how)\n{\n   sou_SoundStart(143,127,64,0);\n   SetGameData(100,24,0,0,how);\n   mods_changed();\n}\n\n",

    "// Main enter code.\n{\n   long i;\n   char box[40];\n   char label[40];\n"
    "   button_initialize(NUM_NAV_BUTTONS,nav_button_names,nav_button_tab_order,nav_move_array,nav_ask,FALSE,FALSE);\n"
    "   button_setHilite(\"general_button\");\n"
    "   cover_object[0] = obj_ObjectFind(\"Tcap\");\n   cover_object[1] = obj_ObjectFind(\"Rcap\");\n   cover_object[2] = obj_ObjectFind(\"Bcap\");\n"
    "   ctl_MouseHide();\n   glassObj = obj_ObjectFind(\"GlassAnim\");\n   obj_ObjectSetVal(glassObj,OBJECT_SETVAL_enable,1,0,0,0);\n"
    "   soundHandle = sou_SoundStart(44,127,64,0);\n"
    "   for(i=0; i<7; i++)\n   {\n      sprintf(box,\"modbox_%d\",i);\n      sprintf(label,\"modname_%d\",i);\n"
    "      roller_registerRoller(box,label,label,global_rollover_plain_color,global_rollover_hilite_color);\n   }\n"
    "   for(i=0; i<2; i++)\n   {\n      sprintf(box,\"modpage_%d\",i);\n"
    "      roller_registerRoller(box,box,box,global_rollover_plain_color,global_rollover_hilite_color);\n   }\n"
    "   SetGameData(100,24,0,0,0);\n   ShowAutoHideObjects(FALSE);\n   show_mods(FALSE);\n   show_current_player();\n   slb_ID = 7;\n}\n"
    "      FCEND -------------------\n",

    "   FCODE View Loop\n      FCSTART -----------------\nlong opening = 1;\n\n{\n   long going,x,y,w,h;\n"
    "   // The list appears when the glass has slid in.\n"
    "   if (opening)\n   {\n      obj_ObjectGetVal(glassObj,ANIM_GETVAL_stream_status,&going,0,0,0);\n      if (!going)\n      {\n"
    "         obj_ObjectGetVal(glassObj,OBJECT_GETVAL_bounds,&x,&y,&w,&h);\n         gra_RefreshRect(x,y,w,h);\n"
    "         sou_SoundStop(soundHandle);\n         opening = 0;\n         ShowAutoHideObjects(TRUE);\n         show_mods(TRUE);\n"
    "         ctl_MouseShow();\n      }\n   }\n"
    "   button_doStuff();\n   roller_doStuff();\n   handle_globals();\n}\n      FCEND -------------------\n",
};

static const char s_object[] = "\t\tOBJECT ", s_enter[] = "   FCODE View Enter\n", s_tail[] = "   CODE 0\n\\SCOUNDREL";

// The audio button as the other pages have it: not lit, and a click leads to its page.
static const PageEdit s_audioTabEdits[] = {
    {"\t\t\t0 8209 0 0 0\n", "\t\t\t4 8208 0 0 0\n"}, {"\t\t\t\t18 1\n", "\t\t\t\t18 1153\n"}, {"audio0006.TGA", "audio0004.TGA"},
};
static const PageEdit s_titleEdits[] = {{"\naudio settings\n", "\nmods\n"}};

// Puts another script into an object's text. Frees it; NULL if it has none.
static char* SetCode(char* object, const char* code)
{
    static const char from[] = "FCSTART -----------------\n", to[] = "\n      FCEND";
    char* a = object ? strstr(object, from) : NULL;
    const char* b = a ? strstr(a, to) : NULL;
    char* out = b ? malloc(strlen(object) + strlen(code) + 16) : NULL;
    if (out) {
        a += strlen(from);
        sprintf(out, "%.*s{\n   %s\n}%s", (int)(a - object), object, code, b);
    }
    free(object);
    return out;
}

// The text of the page, from that of the audio page; NULL if that is another version.
char* mods_EditPage(const char* file, unsigned size)
{
    char* text = option_PageText(file, size);
    char *at = text ? strstr(text, s_object) : NULL, *end = text ? strstr(text, s_enter) : NULL, *tail = end ? strstr(end, s_tail) : NULL;
    char* cover = text ? strstr(text, "\t\tOBJECT popup_cover_box\n") : NULL;
    size_t room = text ? strlen(text) : 0;
    unsigned count = 0;
    for (size_t i = 0; i < sizeof s_objects / sizeof *s_objects; i++)
        room += strlen(s_objects[i]);
    for (size_t i = 0; i < sizeof s_scripts / sizeof *s_scripts; i++)
        room += strlen(s_scripts[i]);
    char *objects = malloc(room + 1), *out = malloc(room + 64);
    int ok = at && end && tail && cover && cover > at && cover < end && objects && out;
    char* o = objects;
    for (size_t kept = 0; ok && at < cover;) {
        char* next = strstr(at + 1, s_object);
        const char* name = at + strlen(s_object);
        const size_t length = strcspn(name, "\n");
        int keep = 0;
        for (size_t i = 0; i < sizeof s_kept / sizeof *s_kept; i++)
            keep |= strlen(s_kept[i]) == length && strncmp(s_kept[i], name, length) == 0;
        if (keep) {
            char* block = malloc((size_t)(next - at) + 1);
            if (block) {
                memcpy(block, at, (size_t)(next - at));
                block[next - at] = 0;
            }
            if (strncmp(name, "audio_button\n", 13) == 0)
                block = option_EditText(block, s_audioTabEdits, sizeof s_audioTabEdits / sizeof *s_audioTabEdits, "mods");
            else if (strncmp(name, "0\n", 2) == 0)
                block = option_EditText(block, s_titleEdits, 1, "mods");
            else if (strncmp(name, "defaults_button\n", 16) == 0)
                block = SetCode(block, "set_all_mods(1);");
            else if (strncmp(name, "cancel_button\n", 14) == 0)
                block = SetCode(block, "set_all_mods(2);");
            ok = block != NULL;
            if (ok) {
                strcpy(o, block);
                o += strlen(o);
                kept++;
            }
            free(block);
        }
        at = next;
        if (at == cover)
            ok &= kept == sizeof s_kept / sizeof *s_kept;
    }
    if (ok) {
        for (size_t i = 0; i < sizeof s_objects / sizeof *s_objects; i++) {
            strcpy(o, s_objects[i]);
            o += strlen(o);
        }
        sprintf(o, "%.*s", (int)(end - cover), cover);      // over all others
        for (const char* p = objects; (p = strstr(p, s_object)) != NULL; p++)
            count++;
        o = out + sprintf(out, "SWEETVIEW\t1\t0\n  \n\tOBJLIST %u\n%s", count, objects);
        for (size_t i = 0; i < sizeof s_scripts / sizeof *s_scripts; i++)
            o += sprintf(o, "%s", s_scripts[i]);
        strcpy(o, tail);
    } else {
        re_Log("options: the audio page is another version, there is no mods page\n");
        free(out);
        out = NULL;
    }
    free(objects);
    free(text);
    return out;
}
#endif
