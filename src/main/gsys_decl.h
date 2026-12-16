// audio: original gsys/library functions and globals used by the audio game code.
#pragma once
#include "re/hook.h"
#include <stdint.h>

#define g_GameThreadId RE_GLOBAL(0x00704FF0, uint32_t)
#define g_dataArchive  RE_GLOBAL(0x007051F0, void*)   // archive group id used for sound/*, *_TXT

RE_FUNC(0x00586E60, int, __stdcall, gsys_LoadResource, (uint32_t thread, uint16_t* asyncStatus, int group, const char* name, uint16_t flags));
RE_FUNC(0x005872D0, uint8_t, __stdcall, gsys_UnloadResource, (uint32_t thread, int slot));
RE_FUNC(0x005873F0, uint32_t, __stdcall, gsys_GetResourceLength, (int group, const char* name));
RE_FUNC(0x00587500, uint8_t, __stdcall, gsys_GetData, (uint32_t thread, uint16_t* asyncStatus, int slot, uint32_t offset, uint32_t length, void* dest));
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (uint32_t size, uint32_t flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x0059DCF0, void, __cdecl, gsys_AssertFail, (const char* expr, const char* file, int line));
