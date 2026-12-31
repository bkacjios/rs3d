// n3ds_sys.c for the files with windows.h, which has names of its own for some of libctru's.
#pragma once
int  n3ds_SetUp(void);                     // into the game's folder on the SD card; 0: no game there, the player knows
__attribute__((noreturn)) void n3ds_Exit(void);
void n3ds_CatchCrashes(void);              // of the thread that calls it: into crash.log
#ifdef RE_3DS_DEBUG
void n3ds_DebugStart(void);                // n3ds_debug.c
void n3ds_DebugEnd(void);
void n3ds_Note(const char* fmt, ...);
#else
#define n3ds_DebugStart() ((void)0)
#define n3ds_DebugEnd() ((void)0)
#define n3ds_Note(...) ((void)0)
#endif
#ifdef __3DS__
void n3ds_Message(const char* text);       // waits until the player has read it
#else
#define n3ds_Message(text) ((void)fprintf(stderr, "%s\n", text))
#endif
