// frontend text/font API (src/frontend/fonts.cpp), for use by other areas (e.g. audio Subtitles).
// All functions are plain __cdecl with stack arguments. The game's calling convention is the same
// for the original EXE callers and for DLL callers, so these can be called by address through RE_FUNC
// or directly (the definitions are hooked over the originals).
//
// A font (fontId 0..11) owns up to 20 text layers. Subtitles use one font and one or more layers:
//   Font_SetText(font, text, layer, x, y)   lays out text, returns the layer
//   Font_SetLayerColour / Font_SetLayerAlpha(font, layer, a)  alpha 0 hides, 0xfe = opaque
//   Font_Detach(font)                        (was named TextWindow_Destroy by audio, 0x00433C1B)
// Font_SetText with layout flag 4 (word wrap, see Font_SetLayoutMode) REWRITES SPACES IN THE TEXT
// BUFFER to '\n': pass a writable buffer.
#pragma once
#include "frontend/frontend.h"

FontLayer* __cdecl Font_SetText(u16 fontId, char* text, u16 layer, s16 x, s16 y);          // 0043432a
void __cdecl Font_Layout(u16 fontId, FontLayer* l, u32 maxLen, char* text, s16 x, s16 y);  // 00434518
void __cdecl Font_Load(LayerPool* pool, u16 fontId, u16 numLayers, u16 maxChars);          // 00432e5a
void __cdecl Font_Detach(u16 fontId);                                                      // 00433c1b
void __cdecl Font_SetLayerColour(u16 fontId, u16 layer, u8* rgb);                          // 00433c82
void __cdecl Font_SetLayerAlpha(u16 fontId, u16 layer, s8 alpha);                          // 00433d0e
f32 __cdecl Font_CentreLayer(u16 fontId, u16 layer, f32 scale);                            // 00434073 (returns dy)
FontLayer* __cdecl Font_GetLayer(u16 fontId, u16 layer);                                   // 00434254
void __cdecl Font_AddLayersToPool(u16 fontId, u8 priority);                                // 0043429a
void __cdecl Font_SetLayoutMode(u8 flags, u16 centreWidth, u16 wrapWidth);                 // 00434b08 flags: 1 left 2 centre 4 wrap 8 lineoffset 0x10 right
void __cdecl Font_SetLineOffsetFn(void* fn);                                               // 00436309 s16 (__cdecl*)(s16 line)
void __cdecl Font_SetTabStops(u16 fontId, s16* stops, u8 count);                           // 00436316
void __cdecl Font_ClearTabStops(u16 fontId);                                               // 00436370
u16 __cdecl Font_GetHeight(u16 fontId);                                                    // 00436182 texture height
s32 __cdecl Font_GetLayerHeight(u16 fontId, u16 layer);                                    // 004363c8 laid-out pixel height
s32 __cdecl Font_GetLineAdvance(u16 fontId);                                               // 0043646e
u16 __cdecl Font_GetCharWidth(u16 fontId, s8 ch);                                          // 004360dc
u16 __cdecl Font_GetMaterialWidth(u16 fontId, s16 materialId);                             // 004361c8

FontFade* __cdecl FontFade_Create(u16 fontId, char* text, u8 rate, u16 layer, s16 x, s16 y); // 00434b2b
s32 __cdecl FontFade_SetText(FontFade* fade, char* text);                                    // 00434c53
void __cdecl FontFade_Update(FontFade* fade, f32 scale, f32 dt);                             // 00434db0 scale = 1.0f
FontLayer* __cdecl FontFade_GetFront(FontFade* fade);                                        // 00434d59
FontLayer* __cdecl FontFade_GetBack(FontFade* fade);                                         // 00434d81
u8 __cdecl FontFade_IsBusy(FontFade* fade);                                                  // 00434efb

FontGlow* __cdecl FontGlow_Create(u16 fontId, u8 rate, u8 layer, s16 x, s16 y, u8 alpha, f32 scale); // 00434f0d
void __cdecl FontGlow_Start(FontGlow* g, char* text, u8 glowLen);                            // 0043510b
u8 __cdecl FontGlow_Update(FontGlow* g, f32 dt);                                             // 004351ef
void __cdecl FontGlow_StartErase(FontGlow* g);                                               // 00435ca0
u8 __cdecl FontGlow_IsIdle(FontGlow* g);                                                     // 00435c51
