// frontend/fonts.c: the layered font system (12 fonts, <=20 text layers each). Original source path
// D:\Scoundrel\Code\RoguePC\src\frontend\fonts.c.
//
// Decompiled here: font table access, layer colour/alpha, material and width lookups, tab stops.
// Font_Load, Font_Layout (Font_SetText), FontFade and FontGlow stay original for now.
#include "frontend/common.h"

#define FONT_ID_CHECK(id, line) \
    FRONTEND_ASSERT((id) < 12, "font_id < FONTS_MAX_FONTS", "fonts.c", line)

#define g_FontLayoutFlags  RE_GLOBAL(0x006477BC, u8)
#define g_FontWrapWidth    RE_GLOBAL(0x006477B8, u16)
#define g_FontCentreWidth  RE_GLOBAL(0x006477E4, u16)
typedef s16(__cdecl* FontLineFn)(s16 line);
#define g_FontLineOffsetFn RE_GLOBAL(0x006477C0, FontLineFn)
#define g_FxMatAlpha       RE_ARRAY(0x006477C8, u16)   // [6] glow/effect glyph materials (alpha)
#define g_FxMatSolid       RE_ARRAY(0x006477D8, u16)   // [6] same, opaque
#define g_FxGlyphWidth     RE_ARRAY(0x005EEA58, s8)    // [6] advance of the effect glyphs 1..6


// 00432d40: reset the runtime state of all fonts (resources are loaded later by Font_Load).
void __cdecl Font_InitAll(void)
{
    for (u32 id = 0; id < 12; id++) {
        Font* f = g_Fonts[id];
        f->charToGlyph = nullptr;
        f->alphaMaterials = nullptr;
        f->solidMaterials = nullptr;
        f->numLayers = 0;
        f->visibleMask = 0;
        for (u32 l = 0; l < 20; l++) {
            f->layers[l] = nullptr;
            f->solidState[l] = 0;
        }
        f->idChar = (char)('A' + id);
        f->offsetPool = nullptr;
        f->materialPool = nullptr;
        f->pool = nullptr;
        f->tabStops = nullptr;
    }
    g_FontLayoutFlags = 1;
    g_FontCentreWidth = 0x140;
    g_FontWrapWidth = 0x140;
}
RE_HOOK(0x00432D40, Font_InitAll);

// 00432e3a: no bounds check (callers pass a valid id).
u8* __cdecl Font_GetCharMap(u8 fontId)
{
    return g_Fonts[fontId]->charToGlyph;
}
RE_HOOK(0x00432E3A, Font_GetCharMap);

// 004338d7: char code -> glyph index. Codes 1..6 select the effect glyphs and map to glyph 0 here.
void __cdecl Font_BuildCharMap(u8 fontId)
{
    Font* f = g_Fonts[fontId];
    f->charToGlyph = (u8*)gsys_malloc(0x100, 0);
    FRONTEND_ASSERT(f->charToGlyph != nullptr, "f->Mapping != NULL", "fonts.c", 0x276);
    for (u32 c = 0; c < 0x100; c++) {
        u8 glyph = 0xff;
        if (c == 0 || c > 6) {
            for (u32 g = 0; g < f->numGlyphs; g++) {
                if ((u8)f->charList[g] == c) {
                    glyph = (u8)g;
                    break;
                }
            }
        } else {
            glyph = 0;
        }
        f->charToGlyph[c] = glyph;
    }
}
RE_HOOK(0x004338D7, Font_BuildCharMap);

// 00433c1b: forget the font's resources (pointers only, nothing is freed) and clear its layer mask.
void __cdecl Font_Detach(u16 fontId)
{
    FONT_ID_CHECK(fontId, 0x37c);
    Font* f = g_Fonts[fontId];
    f->solidMaterials = nullptr;
    f->alphaMaterials = nullptr;
    f->charToGlyph = nullptr;
    f->visibleMask = 0;
}
RE_HOOK(0x00433C1B, Font_Detach);

// 00433c82
void __cdecl Font_SetLayerColour(u16 fontId, u16 layer, u8* rgb)
{
    FONT_ID_CHECK(fontId, 0x39f);
    FontLayer* l = g_Fonts[fontId]->layers[layer];
    FRONTEND_ASSERT(l != nullptr, "f->Layers[layer_num]", "fonts.c", 0x3a1);
    l->rgba[0] = rgb[0];
    l->rgba[1] = rgb[1];
    l->rgba[2] = rgb[2];
}
RE_HOOK(0x00433C82, Font_SetLayerColour);

// 00434254
FontLayer* __cdecl Font_GetLayer(u16 fontId, u16 layer)
{
    FONT_ID_CHECK(fontId, 0x424);
    return g_Fonts[fontId]->layers[layer];
}
RE_HOOK(0x00434254, Font_GetLayer);

// Swap every glyph material of a layer between the alpha and the solid set (and the effect glyphs).
static void SwapLayerMaterials(Font* f, FontLayer* l, const u16* from, const u16* to, const u16* fxFrom,
                               const u16* fxTo)
{
    for (u32 i = 0; i < l->numChars; i++) {
        for (u32 g = 0; g < f->numGlyphs; g++) {
            if (l->materials[i] == from[g]) {
                l->materials[i] = to[g];
                break;
            }
        }
        for (u32 g = 0; g < 6; g++) {
            if (l->materials[i] == fxFrom[g]) {
                l->materials[i] = fxTo[g];
                break;
            }
        }
    }
}

// 00433d0e: alpha 0..254 translucent (alpha materials), 0xfe = opaque with alpha materials,
// 0xff (-1) = opaque with the solid materials (falls back to 0xfe when the font has no solid set
// or has alpha materials). Layers that are not in visibleMask are left alone. The stored byte is
// the layer alpha; 0 hides the layer in the pool.
void __cdecl Font_SetLayerAlpha(u16 fontId, u16 layer, s8 alpha)
{
    FONT_ID_CHECK(fontId, 0x3b2);
    Font* f = g_Fonts[fontId];
    if ((f->visibleMask & (1u << (layer & 0x1f))) == 0)
        return;
    if (alpha == -1 && f->hasAlphaMaterials != 0)
        alpha = -2;
    if (alpha == -1 && f->hasSolidMaterials == 0)
        alpha = -2;
    FontLayer* l = Font_GetLayer(fontId, layer);
    if (alpha == -1) {
        if (f->solidState[layer] == 0) {
            SwapLayerMaterials(f, l, f->alphaMaterials, f->solidMaterials, g_FxMatAlpha, g_FxMatSolid);
            f->solidState[layer] = 1;
        }
        l->flags &= ~1u;
    } else {
        if (f->solidState[layer] != 0) {
            SwapLayerMaterials(f, l, f->solidMaterials, f->alphaMaterials, g_FxMatSolid, g_FxMatAlpha);
            f->solidState[layer] = 0;
        }
        l->flags |= 1u;
    }
    l->rgba[3] = (u8)alpha;
    if (f->pool != nullptr)
        LayerPool_SetVisible(f->pool, l, (alpha == 0 || l->numChars == 0) ? 0 : 1);
}
RE_HOOK(0x00433D0E, Font_SetLayerAlpha);

// 00434073: sets the layer scale and moves it so the text keeps its centre.
f32 __cdecl Font_CentreLayer(u16 fontId, u16 layer, f32 scale)
{
    FONT_ID_CHECK(fontId, 0x404);
    Font* f = g_Fonts[fontId];
    FontLayer* l = f->layers[layer];
    s16 minX = 10000;
    s16 maxX = -10000;
    for (s16 i = 0; (int)i < (int)l->numChars; i++) {
        s16 x = l->offsets[i * 2];
        s16 right = (s16)(x + Font_GetMaterialWidth(fontId, l->materials[i]));
        if (maxX < right)
            maxX = right;
        if (l->offsets[i * 2] < minX)
            minX = l->offsets[i * 2];
    }
    s16 lastY = l->offsets[(u32)l->numChars * 2 - 1];
    u16 texH = f->textureHeight;
    s16 firstY = l->offsets[1];
    l->scaleX = scale;
    l->scaleY = scale;
    f32 dy = ((1.0f - scale) * (f32)(int)(((int)lastY + (u32)texH) - (int)firstY)) / 2.0f;
    l->x = ((f32)((int)maxX - (int)minX) / 2.0f + (f32)(int)minX) * (1.0f - scale) +
           (f32)(int)f->layerOrigin[layer][0];
    l->y = (f32)(int)f->layerOrigin[layer][1] + dy;
    return dy;
}
RE_HOOK(0x00434073, Font_CentreLayer);

// 0043429a
void __cdecl Font_AddLayersToPool(u16 fontId, u8 priority)
{
    FONT_ID_CHECK(fontId, 0x431);
    Font* f = g_Fonts[fontId];
    if (f->pool == nullptr)
        return;
    for (u32 i = 0; i < f->numLayers; i++)
        LayerPool_Add(f->pool, f->layers[i], priority);
}
RE_HOOK(0x0043429A, Font_AddLayersToPool);

// 00434ad4: per-line x offset hook, only active when layout flag 8 is set.
s16 __cdecl Font_GetLineOffset(s16 line)
{
    if ((g_FontLayoutFlags & 8) == 0)
        return 0;
    return g_FontLineOffsetFn(line);
}
RE_HOOK(0x00434AD4, Font_GetLineOffset);

// 00434b08: layout flags: 1 left, 2 centre, 4 word wrap, 8 line-offset callback, 0x10 right.
void __cdecl Font_SetLayoutMode(u8 flags, u16 centreWidth, u16 wrapWidth)
{
    g_FontLayoutFlags = flags;
    g_FontCentreWidth = centreWidth;
    g_FontWrapWidth = wrapWidth;
}
RE_HOOK(0x00434B08, Font_SetLayoutMode);

// 00434d59 / 00434d81: front / back layer of a FontFade. The originals return Font_GetLayer's
// result in EAX, and callers (0x44a9ef, 0x44ac41) use it.
FontLayer* __cdecl FontFade_GetFront(FontFade* fade)
{
    return Font_GetLayer(fade->font, (u16)(fade->front + fade->layer));
}
RE_HOOK(0x00434D59, FontFade_GetFront);

FontLayer* __cdecl FontFade_GetBack(FontFade* fade)
{
    return Font_GetLayer(fade->font, (u16)((1 - fade->front) + fade->layer));
}
RE_HOOK(0x00434D81, FontFade_GetBack);

// 00434efb
u8 __cdecl FontFade_IsBusy(FontFade* fade)
{
    return fade->direction != 0;
}
RE_HOOK(0x00434EFB, FontFade_IsBusy);

// 00435c51: idle = not started and not erasing
u8 __cdecl FontGlow_IsIdle(FontGlow* g)
{
    return g->started == 0 && g->erasing == 0;
}
RE_HOOK(0x00435C51, FontGlow_IsIdle);

// 00435c92
FontLayer* __cdecl FontGlow_GetGlowLayer(FontGlow* g)
{
    return g->glowLayer;
}
RE_HOOK(0x00435C92, FontGlow_GetGlowLayer);

// 00435ca0
void __cdecl FontGlow_StartErase(FontGlow* g)
{
    if (g->erasing == 0) {
        g->started = 0;
        g->erasing = 1;
        g->timer = 0.0f;
    }
}
RE_HOOK(0x00435CA0, FontGlow_StartErase);

// 00435f43: opaque material of a char or 0xffff.
u16 __cdecl Font_GetSolidMaterial(u16 fontId, s8 ch)
{
    FONT_ID_CHECK(fontId, 0x6b3);
    Font* f = g_Fonts[fontId];
    for (u16 i = 0; i < f->numGlyphs; i++)
        if (f->charList[i] == ch)
            return f->solidMaterials[i];
    return 0xffff;
}
RE_HOOK(0x00435F43, Font_GetSolidMaterial);

// 00435fe9: alpha material of a char; chars 1..6 are the effect glyphs.
u16 __cdecl Font_GetAlphaMaterial(u16 fontId, s8 ch)
{
    FONT_ID_CHECK(fontId, 0x6c6);
    Font* f = g_Fonts[fontId];
    for (u16 i = 0; i < f->numGlyphs; i++)
        if (f->charList[i] == ch)
            return f->alphaMaterials[i];
    for (u16 i = 0; i < 6; i++)
        if (ch == (s8)(i + 1))
            return g_FxMatAlpha[i];
    return 0xffff;
}
RE_HOOK(0x00435FE9, Font_GetAlphaMaterial);

// 004360dc: advance width of a char (0 if unknown).
u16 __cdecl Font_GetCharWidth(u16 fontId, s8 ch)
{
    FONT_ID_CHECK(fontId, 0x6de);
    Font* f = g_Fonts[fontId];
    for (u16 i = 0; i < f->numGlyphs; i++)
        if (f->charList[i] == ch)
            return f->widthTable[i];
    return 0;
}
RE_HOOK(0x004360DC, Font_GetCharWidth);

// 00436182
u16 __cdecl Font_GetHeight(u16 fontId)
{
    FONT_ID_CHECK(fontId, 0x6f0);
    return g_Fonts[fontId]->textureHeight;
}
RE_HOOK(0x00436182, Font_GetHeight);

// 004361c8: advance width of a glyph material; the effect glyph solids use a small table.
u16 __cdecl Font_GetMaterialWidth(u16 fontId, s16 materialId)
{
    FONT_ID_CHECK(fontId, 0x6ff);
    Font* f = g_Fonts[fontId];
    u16 i = 0;
    for (;; i++) {
        if (i >= f->numGlyphs) {
            for (u16 j = 0; j < 6; j++)
                if ((s16)g_FxMatSolid[j] == materialId)
                    return (u16)(s16)g_FxGlyphWidth[j];
            return 0;
        }
        if ((s16)f->alphaMaterials[i] == materialId || (s16)f->solidMaterials[i] == materialId)
            break;
    }
    return f->monospace == 0 ? (u16)f->widthTable[i] : f->glyphWidth;
}
RE_HOOK(0x004361C8, Font_GetMaterialWidth);

// 00436309
void __cdecl Font_SetLineOffsetFn(void* fn)
{
    g_FontLineOffsetFn = (FontLineFn)fn;
}
RE_HOOK(0x00436309, Font_SetLineOffsetFn);

// 00436316: tab stop x positions used by '\t' in Font_Layout
void __cdecl Font_SetTabStops(u16 fontId, s16* stops, u8 count)
{
    FONT_ID_CHECK(fontId, 0x724);
    Font* f = g_Fonts[fontId];
    f->tabStops = stops;
    f->numTabStops = count;
}
RE_HOOK(0x00436316, Font_SetTabStops);

// 00436370
void __cdecl Font_ClearTabStops(u16 fontId)
{
    FONT_ID_CHECK(fontId, 0x733);
    Font* f = g_Fonts[fontId];
    f->tabStops = nullptr;
    f->numTabStops = 0;
}
RE_HOOK(0x00436370, Font_ClearTabStops);

// 004363c8: pixel height of a laid-out layer
s32 __cdecl Font_GetLayerHeight(u16 fontId, u16 layer)
{
    FONT_ID_CHECK(fontId, 0x744);
    FontLayer* l = g_Fonts[fontId]->layers[layer];
    return (s32)(f32)(int)(s16)((l->offsets[(u32)l->numChars * 2 - 1] - l->offsets[1]) +
                                g_Fonts[fontId]->textureHeight);
}
RE_HOOK(0x004363C8, Font_GetLayerHeight);

// 0043646e: line advance = cell height + line spacing
s32 __cdecl Font_GetLineAdvance(u16 fontId)
{
    FONT_ID_CHECK(fontId, 0x756);
    return (u32)g_Fonts[fontId]->glyphHeight + (int)g_Fonts[fontId]->lineSpacing;
}
RE_HOOK(0x0043646E, Font_GetLineAdvance);

// 004364c1: choose which material set Font_Layout puts into new text (1 = solid)
void __cdecl Font_UseSolidMaterials(u16 fontId, s8 enable)
{
    FONT_ID_CHECK(fontId, 0x764);
    g_Fonts[fontId]->useSolid = 1 - (enable != 0);
}
RE_HOOK(0x004364C1, Font_UseSolidMaterials);
