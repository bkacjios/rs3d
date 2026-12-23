// front end: shared declarations of original functions/globals used by src/frontend/*.c.
#pragma once
#include "re/hook.h"
#include "frontend/frontend.h"
#include "main/game.h"
#include "frontend/cheats.h"
#include "frontend/menu_keys.h"
#include <string.h>

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x0059DCF0, void, __cdecl, gsys_AssertFail, (const char* expr, const char* file, int line));

// Original assert: report through the game's assert dialog, then continue.
#define FE_ASSERT(cond, text, file, line) \
    do { if (!(cond)) gsys_AssertFail(text, "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\" file, line); } while (0)

RE_VAR(0x005EF920, Font*[12], g_Fonts);

// Decompiled functions shared between the frontend sources (defined in src/frontend/*.c).
LayerPool* __cdecl LayerPool_Create(u16 maxLayers);
void __cdecl LayerPool_Destroy(LayerPool* pool);
void __cdecl LayerPool_Add(LayerPool* pool, FontLayer* layer, u8 priority);
void __cdecl LayerPool_Remove(LayerPool* pool, FontLayer* layer);
void __cdecl LayerPool_SetVisible(LayerPool* pool, FontLayer* layer, u8 visible);
u8 __cdecl LayerPool_GetVisible(LayerPool* pool, FontLayer* layer);
void __cdecl Shadow_UpdateLayers(LayerPool* pool, void* a, ShadowInfo* info, f32 t);   // backdrop.c
FontLayer* __cdecl Font_GetLayer(u16 fontId, u16 layer);
u16 __cdecl Font_GetMaterialWidth(u16 fontId, s16 materialId);

#define g_GameInfo RE_GLOBAL(0x00704220, GameInfo)
// GameInfo.progressFlags (+0x28) and progressFlags2 (+0x2c): 35 passcode/progress bits, 32 per word
#define g_ProgressWords RE_ARRAY(0x00704248, u32)

RE_FUNC(0x00429778, void, __cdecl, Cutscene_Play_Orig, (u16 level, s8 type, u8 flag));
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (const char* name));

#define g_MenuKeys      RE_ARRAY(0x00647CF8, u32)     // [4] keys pressed this frame, per player
#define g_MenuKeysPrev  RE_ARRAY(0x00647D08, u32)     // [4] keys held last frame
#define g_InputLocked   RE_GLOBAL(0x00704246, u8)     // GameInfo.inputLocked: nonzero = menus get no input

// backdrop.c
FontLayer* __cdecl Backdrop_GetLayer(Backdrop* b);
Backdrop* __cdecl Backdrop_CreateBlank(const char* name, u16 width, u16 height, s8 mode);   // 00427cbc
void __cdecl Backdrop_SetPosition(Backdrop* b, s16 x, s16 y);                               // 004283a9
Backdrop* __cdecl Fade_CreateLayer(s16 xsize, s16 ysize);
