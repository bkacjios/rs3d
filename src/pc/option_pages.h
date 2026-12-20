// Options that the original does not have: where they are kept, and how they get onto the game's options pages.
//   master volume          RE_ENHANCEMENTS      option_pages.c
//   pad names (joystick)   RE_ENHANCEMENTS      option_pages.c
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

// ---- RE_ENHANCEMENTS: master volume ----
int  option_MasterVolume(void);                         // 0 to 127
void option_SetMasterVolume(int volume);                // heard at once, not saved yet
void option_SaveMasterVolume(void);                     // if it was changed

// ---- for the pages' scripts (game_settings.c) ----
enum { OPTION_CATEGORY = 100 };                         // for GetGameData and SetGameData
enum { OPTION_MASTER_VOLUME = 6 };                      // 0 to 5: modern_options.c
enum { OPTION_PAD = 7 };                                // 1: an Xbox-style pad is selected (joystick page)
enum { OPTION_LIGHTING = 8 };                           // modern_options.c
enum { OPTION_FAR_VIEW = 9 };                           // modern_options.c: 0 or 1
int  option_Get(int what, unsigned* out);
int  option_Set(int what, int value);
const char* option_Help(const char* button);            // explanation line, NULL: not one of ours

// ---- changing a page while it is loaded ----
// What is in the file, what takes its place, and how often it is there (0: once, -1: any number).
typedef struct PageEdit { const char *from, *to; int count; } PageEdit;
char* option_PageText(const char* file, unsigned size);
char* option_EditText(char* text, const PageEdit* edits, unsigned count, const char* name);
