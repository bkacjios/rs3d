// frontend front end: shared declarations of original functions/globals used by src/frontend/*.cpp.
#pragma once
#include "re/hook.h"
#include "frontend/frontend.h"
#include "platform/game.h"
#include <string.h>

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x0059DCF0, void, __cdecl, gsys_AssertFail, (const char* expr, const char* file, int line));

// Original assert: report through the game's assert dialog, then continue.
#define FRONTEND_ASSERT(cond, text, file, line) \
    do { if (!(cond)) gsys_AssertFail(text, "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\" file, line); } while (0)

#define g_Fonts RE_ARRAY(0x005EF920, Font*)

// Decompiled functions shared between the frontend sources (defined in src/frontend/*.cpp).
LayerPool* __cdecl LayerPool_Create(u16 maxLayers);
void __cdecl LayerPool_Destroy(LayerPool* pool);
void __cdecl LayerPool_Add(LayerPool* pool, FontLayer* layer, u8 priority);
void __cdecl LayerPool_Remove(LayerPool* pool, FontLayer* layer);
void __cdecl LayerPool_SetVisible(LayerPool* pool, FontLayer* layer, u8 visible);
u8 __cdecl LayerPool_GetVisible(LayerPool* pool, FontLayer* layer);
FontLayer* __cdecl Font_GetLayer(u16 fontId, u16 layer);
u16 __cdecl Font_GetMaterialWidth(u16 fontId, s16 materialId);
