// Options that the original does not have: where they are kept, and how they get onto the game's options pages.
//   master volume          RE_ENHANCEMENTS      option_pages.c
//   wide screen            RE_ENHANCEMENTS      option_pages.c (its check box: on the video page)
//   pad names (joystick)   RE_ENHANCEMENTS      option_pages.c
//   sound device, pad      RE_ENHANCEMENTS      option_pages.c (audio and joystick pages)
//   video page             RE_MODERN_RENDERER   bgfx_glue/modern_options.c
//   mods page              RE_ENHANCEMENTS      mods_page.c (standalone)
// And a fix to the views' scripts (RE_FIXES): a box that closes goes back to the button that opened it.
// Plain C types: it is used with and without windows.h.
#pragma once

#if defined(RE_ENHANCEMENTS) || defined(RE_MODERN_RENDERER) || defined(RE_FIXES)
#define RE_OPTION_PAGES
#endif

// ---- settings, for all pilots ----
void option_Save(const char* name, unsigned type, const void* data, unsigned size);   // type: REG_DWORD or REG_SZ
int  option_Load(const char* name, unsigned type, void* data, unsigned size);         // 0: not there
int  option_AimAssist(void);                     // turn the lasers to a flyer near the line of fire
int  option_LeadMarker(void);                    // show where to aim at a moving flyer
void option_Forget(const char* name);

// ---- RE_ENHANCEMENTS: wide screens ----
int  option_FullDetail(void);                          // 1: hills at full detail at any distance; 0: the original
int  option_FullModels(void);                          // 1: models at full detail at any distance; 0: the original
int  option_WideScreen(void);                           // 1: show more at the sides (the default); 0: the original 4:3

// ---- RE_ENHANCEMENTS: the sound device and the pad ----
int  option_AudioDeviceOrder(int n);                    // the nth device for ds_InitDirectSound to try: the picked one first
void option_PickPad(void);                              // selects the picked pad, if it is there

// ---- RE_ENHANCEMENTS: master volume ----
int  option_MasterVolume(void);                         // 0 to 127
void option_SetMasterVolume(int volume);                // heard at once, not saved yet
void option_SaveMasterVolume(void);                     // if it was changed

// ---- for the pages' scripts (game_settings.c) ----
enum { OPTION_CATEGORY = 100 };                         // for GetGameData and SetGameData
enum { OPTION_MASTER_VOLUME = 6 };                      // 0 to 5: modern_options.c
enum { OPTION_PAD = 7 };                                // 1: an Xbox-style pad is selected (joystick page)
enum { OPTION_LIGHTING = 8 };                           // modern_options.c
enum { OPTION_FULL_DETAIL = 9 };                        // RE_ENHANCEMENTS, here: 0 or 1
enum { OPTION_WIDE_SCREEN = 10 };                       // RE_ENHANCEMENTS, here: 0 or 1
enum { OPTION_AO = 11, OPTION_FOG = 12 };               // modern_options.c: MODERN_AO_*, MODERN_FOG_*
enum { OPTION_FULL_MODELS = 13 };                       // RE_ENHANCEMENTS, here: 0 or 1
enum { OPTION_AUDIO_DEVICE = 14 };                      // RE_ENHANCEMENTS, here: its text; set: the next device
enum { OPTION_AUDIO_RESTART = 15 };                     // 1: the device picked is not the one in use until a restart
enum { OPTION_REFLECTIONS = 17 };                       // modern_options.c: 0 or 1
enum { OPTION_PAD_DEVICE = 16 };                        // RE_ENHANCEMENTS, here: its text; set: the next pad
enum { OPTION_KEYBOARD = 18 };                          // RE_ASK_FIELD: 0: no keyboard, 1: typed, 2: cancelled
// No keyboard: the system asks for the text of a field; vr_keys.c in a headset (vr/vr.h: RE_VR)
#if defined(RE_S30) || defined(__3DS__) || defined(__ANDROID__) || \
    (defined(RE_64) && defined(RE_SDL) && defined(RE_ENHANCEMENTS) && defined(RE_MODERN_RENDERER) && !defined(__APPLE__))
#define RE_ASK_FIELD
void keyboard_AskField(char* text, int max, int passcode);   // s30/s30_input.c, linux/android.c, vr/vr_keys.c
int  keyboard_FieldResult(void);
#endif
enum { OPTION_TOUCH = 19 };                             // Android, linux/touch.c: 0 or 1
enum { OPTION_TOUCH_KEY = 20 };                         // set: touch_Wait, get: touch_Key
enum { OPTION_GYRO = 21, OPTION_GYRO_WHEN = 22 };         // sdl/gyro.c: their texts; set: the next choice
enum { OPTION_GYRO_RESTART = 23 };                      // 1: under Steam the gyro works from the next start
enum { OPTION_MODS = 24 };                              // the mods page: how many; set: see option_SetMod
enum { OPTION_MOD_NAME = 25, OPTION_MOD_STATE = 26, OPTION_MOD_ON = 27, OPTION_MOD_WRONG = 28 };   // of one: two texts, 0 or 1 each
enum { OPTION_MODS_RESTART = 29 };                      // 1: from the next start it will be other mods than now
#if defined(RE_STANDALONE) && defined(RE_ENHANCEMENTS) && !defined(RE_NO_MODS_PAGE)     // not in tests/renderer/modern_driver.c
#define RE_MODS_PAGE
int  option_GetMod(int what, int i, unsigned* out);     // mods_page.c; i: the mod's number
int  option_SetMod(int what, int i, int value);
const char* option_ModHelp(const char* button);
char* mods_EditPage(const char* file, unsigned size);
#endif
int  option_Get(int what, unsigned* out);
int  option_Set(int what, int value);
const char* option_Help(const char* button);            // explanation line, NULL: not one of ours

// ---- changing a page while it is loaded ----
const char* option_ViewFile(const char* name);          // the file that FettView_Load opens for a view
// What is in the file, what takes its place, and how often it is there (0: once, -1: any number).
typedef struct PageEdit { const char *from, * to; int count; } PageEdit;
// A check box, as V-Sync's: its text, frame, tick and the button over them (label, x<n>, x<n>-x, button); a click
// runs fn(). x: the box; lx, lw: the text; bw: the button's width.
#define CHECK_BOX_AT(button, label, n, x, lx, lw, bw, y, text, fn)                                                                         \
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
    "\t\tOBJECT " button "\n\t\t\tTEXT  1\n\t\t\t" x " " y " " bw " 22\n\t\t\t291 206 391 206 391 306 291 306\n"            \
    "\t\t\t1 8209 0 0 0\n\t\t\t0 0 ffffffff\n\t\t\tffffffff 0\n\t\t\t0 0 0 0\n\t\t\t\n\t\t\t\n\t\t\t\n"                    \
    "   FCODE Object Code\n      FCSTART -----------------\n{\n   " fn "();\n}\n      FCEND -------------------\n"        \
    "\t\t\tTEXT\n\t\t\t\t0 ffff8080 ffffff00 5 5 5 5\n\t\t\t\t0 0 255 255 0\n\t\t\t\t\n\t\t\t\t\n\t\t\t\t0 0\n"             \
    "\t\t\t   TSTART\n\t\t\t   TEND\n"

char* option_PageText(const char* file, unsigned size);
char* option_EditText(char* text, const PageEdit* edits, unsigned count, const char* name);
