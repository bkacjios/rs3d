// Options that the original does not have: where they are kept, and how they get onto the game's options pages.
//   master volume          RE_ENHANCEMENTS      option_pages.c
//   wide screen            RE_ENHANCEMENTS      option_pages.c (its check box: on the video page)
//   pad names (joystick)   RE_ENHANCEMENTS      option_pages.c
//   sound device, pad      RE_ENHANCEMENTS      option_pages.c (audio and joystick pages)
//   video page             RE_MODERN_RENDERER   bgfx_glue/modern_options.c
// And a fix to the views' scripts (RE_FIXES): closing the quit question leaves the mouse where it is.
// Plain C types: it is used with and without windows.h.
#pragma once

#if defined(RE_ENHANCEMENTS) || defined(RE_MODERN_RENDERER) || defined(RE_FIXES)
#define RE_OPTION_PAGES
#endif

// ---- settings, for all pilots ----
void option_Save(const char* name, unsigned type, const void* data, unsigned size);   // type: REG_DWORD or REG_SZ
int  option_Load(const char* name, unsigned type, void* data, unsigned size);         // 0: not there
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
#if defined(RE_S30) || defined(__ANDROID__)             // no keyboard: the system asks for the text of a field
#define RE_ASK_FIELD
void keyboard_AskField(char* text, int max, int passcode);   // s30/s30_input.c, linux/android.c
int  keyboard_FieldResult(void);
#endif
int  option_Get(int what, unsigned* out);
int  option_Set(int what, int value);
const char* option_Help(const char* button);            // explanation line, NULL: not one of ours

// ---- changing a page while it is loaded ----
// What is in the file, what takes its place, and how often it is there (0: once, -1: any number).
typedef struct PageEdit { const char *from, * to; int count; } PageEdit;
char* option_PageText(const char* file, unsigned size);
char* option_EditText(char* text, const PageEdit* edits, unsigned count, const char* name);
