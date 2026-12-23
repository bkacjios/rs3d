// frontend/fonts.c: the layered font system (12 fonts, <=20 text layers each). Original source path
// D:\Scoundrel\Code\RoguePC\src\frontend\fonts.c.
//
// Decompiled here: font table access, layer colour/alpha, material and width lookups, tab stops,
// text layout (Font_Layout/Font_SetText), FontFade create/update/set text, FontGlow create/start.
// Font_Load and FontGlow_Update: see the end of the file.
#include "frontend/common.h"
#include "hal/hal.h"
#include <stdio.h>

// HAL / data bindings used by Font_Load, Font_LoadEffectMaterials and FontGlow_CreateGlowLayer.
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
RE_FUNC(0x00586E60, int, __stdcall, gsys_LoadResource, (u32 thread, u16* asyncStatus, int group, const char* name, u16 flags));
RE_FUNC(0x005872D0, u8, __stdcall, gsys_UnloadResource, (u32 thread, int slot));
RE_FUNC(0x005873F0, u32, __stdcall, gsys_GetResourceLength, (int group, const char* name));
RE_FUNC(0x00587500, u8, __stdcall, gsys_GetData, (u32 thread, u16* asyncStatus, int slot, u32 offset, u32 length, void* dest));
static const char* const s_fxBitmapNames[6] = {"yellow_bnt", "m_bronze", "m_silver", "m_gold", "tm", "r"};   // 0x005EEA40, fonts\%s

void __cdecl FontFade_Update(FontFade* fade, f32 scale, f32 dt);
FontLayer* __cdecl FontGlow_CreateGlowLayer(u16 xsize, u16 ysize);

#define FONT_ID_CHECK(id, line) \
    FE_ASSERT((id) < FONTS_MAX_FONTS, "font_id < FONTS_MAX_FONTS", "fonts.c", line)

#define g_FontLayoutFlags  RE_GLOBAL(0x006477BC, u8)
#define g_FontWrapWidth    RE_GLOBAL(0x006477B8, u16)
#define g_FontCentreWidth  RE_GLOBAL(0x006477E4, u16)
typedef s16(__cdecl* FontLineFn)(s16 line);
#define FONTS_FX_MatIDs_ALPHA       RE_ARRAY(0x006477C8, u16) // [6] glow/effect glyph materials (alpha)
#define FONTS_FX_MatIDs_SOLID       RE_ARRAY(0x006477D8, u16) // [6] same, opaque
#define g_FxGlyphWidth     RE_ARRAY(0x005EEA58, s8)    // [6] advance of the effect glyphs 1..6


RE_VAR_DEF(0x005EF920, 0x30, Font*[FONTS_MAX_FONTS], g_Fonts);
RE_VAR(0x006477C0, FontLineFn, g_FontLineOffsetFn);
RE_VAR_DEF(0x006477C0, 4, FontLineFn, g_FontLineOffsetFn);

#ifdef RE_STANDALONE
// The first 0x20 bytes of a Font as the EXE has them, for all twelve; the rest of it is zero there.
typedef struct FontRecord {
    u16 numGlyphs, glyphWidth, glyphHeight, textureHeight;
    s16 letterSpacing, lineSpacing;
    u32 charList, fileName;     // pointers
    u8 monospace, unk_15[3];
    u32 widthTable;             // pointer
    s8 spaceExtra;
    u8 numMips, hasAlphaMaterials, hasSolidMaterials;
} FontRecord;
_Static_assert(sizeof(FontRecord) == 0x20, "FontRecord");

// Make the fonts from the records of the EXE (the hook build uses those in place).
static void LoadFontRecords(void)
{
    static Font fonts[FONTS_MAX_FONTS];
    const u32* records = RE_IMAGE(0x005EF920, u32);
    for (u32 id = 0; id < FONTS_MAX_FONTS; id++) {
        const FontRecord* r = (const FontRecord*)RE_IMAGE_PTR(records[id]);
        fonts[id] = (Font){
            .numGlyphs = r->numGlyphs,
            .glyphWidth = r->glyphWidth,
            .glyphHeight = r->glyphHeight,
            .textureHeight = r->textureHeight,
            .letterSpacing = r->letterSpacing,
            .lineSpacing = r->lineSpacing,
            .charList = (char*)RE_IMAGE_PTR(r->charList),
            .fileName = (char*)RE_IMAGE_PTR(r->fileName),
            .monospace = r->monospace,
            .widthTable = (u8*)RE_IMAGE_PTR(r->widthTable),
            .spaceExtra = r->spaceExtra,
            .numMips = r->numMips,
            .hasAlphaMaterials = r->hasAlphaMaterials,
            .hasSolidMaterials = r->hasSolidMaterials,
        };
        g_Fonts[id] = &fonts[id];
    }
}
#endif

// 00432d40: reset the runtime state of all fonts (resources are loaded later by Font_Load).
void __cdecl Font_InitAll(void)
{
#ifdef RE_STANDALONE
    if (g_Fonts[0] == NULL)
        LoadFontRecords();
#endif
    for (u32 id = 0; id < FONTS_MAX_FONTS; id++) {
        Font* f = g_Fonts[id];
        f->Mapping = NULL;
        f->MaterialIDs_ALPHA = NULL;
        f->MaterialIDs_SOLID = NULL;
        f->MaxLayers = 0;
        f->visibleMask = 0;
        for (u32 l = 0; l < FONTS_MAX_LAYERS_PER_FONT; l++) {
            f->Layers[l] = NULL;
            f->solidState[l] = 0;
        }
        f->idChar = (char)('A' + id);
        f->OffsetPool = NULL;
        f->MaterialPool = NULL;
        f->pool = NULL;
        f->tabStops = NULL;
    }
    g_FontLayoutFlags = 1;
    g_FontCentreWidth = 0x140;
    g_FontWrapWidth = 0x140;
}
RE_HOOK(0x00432D40, Font_InitAll);

// 00432e3a: no bounds check (callers pass a valid id).
u8* __cdecl Font_GetCharMap(u8 font_id)
{
    return g_Fonts[font_id]->Mapping;
}
RE_HOOK(0x00432E3A, Font_GetCharMap);

// 004338d7: char code -> glyph index. Codes 1..6 select the effect glyphs and map to glyph 0 here.
void __cdecl Font_BuildCharMap(u8 font_id)
{
    Font* f = g_Fonts[font_id];
    f->Mapping = (u8*)gsys_malloc(0x100, 0);
    FE_ASSERT(f->Mapping != NULL, "f->Mapping != NULL", "fonts.c", 0x276);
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
        f->Mapping[c] = glyph;
    }
}
RE_HOOK(0x004338D7, Font_BuildCharMap);

// 00433c1b: forget the font's resources (pointers only, nothing is freed) and clear its layer mask.
void __cdecl Font_Detach(u16 font_id)
{
    FONT_ID_CHECK(font_id, 0x37c);
    Font* f = g_Fonts[font_id];
    f->MaterialIDs_SOLID = NULL;
    f->MaterialIDs_ALPHA = NULL;
    f->Mapping = NULL;
    f->visibleMask = 0;
}
RE_HOOK(0x00433C1B, Font_Detach);

// 00433c82
void __cdecl Font_SetLayerColour(u16 font_id, u16 layer, u8* rgb)
{
    FONT_ID_CHECK(font_id, 0x39f);
    FontLayer* l = g_Fonts[font_id]->Layers[layer];
    FE_ASSERT(l != NULL, "l", "fonts.c", 0x3a1);
    l->rgba[0] = rgb[0];
    l->rgba[1] = rgb[1];
    l->rgba[2] = rgb[2];
}
RE_HOOK(0x00433C82, Font_SetLayerColour);

// 00434254
FontLayer* __cdecl Font_GetLayer(u16 font_id, u16 layer)
{
    FONT_ID_CHECK(font_id, 0x424);
    return g_Fonts[font_id]->Layers[layer];
}
RE_HOOK(0x00434254, Font_GetLayer);

// Swap every glyph material of a layer between the alpha and the solid set (and the effect glyphs).
static void SwapLayerMaterials(Font* f, FontLayer* l, const u16* from, const u16* to, const u16* fxFrom,
                               const u16* fxTo)
{
    for (u32 i = 0; i < l->cols; i++) {
        for (u32 g = 0; g < f->numGlyphs; g++) {
            if (l->tiles[i] == from[g]) {
                l->tiles[i] = to[g];
                break;
            }
        }
        for (u32 g = 0; g < 6; g++) {
            if (l->tiles[i] == fxFrom[g]) {
                l->tiles[i] = fxTo[g];
                break;
            }
        }
    }
}

// 00433d0e: alpha 0..254 translucent (alpha materials), 0xfe = opaque with alpha materials,
// 0xff (-1) = opaque with the solid materials (falls back to 0xfe when the font has no solid set
// or has alpha materials). Layers that are not in visibleMask are left alone. The stored byte is
// the layer alpha; 0 hides the layer in the pool.
void __cdecl Font_SetLayerAlpha(u16 font_id, u16 layer, s8 alpha)
{
    FONT_ID_CHECK(font_id, 0x3b2);
    Font* f = g_Fonts[font_id];
    if ((f->visibleMask & (1u << (layer & 0x1f))) == 0)
        return;
    if (alpha == -1 && f->hasAlphaMaterials != 0)
        alpha = -2;
    if (alpha == -1 && f->hasSolidMaterials == 0)
        alpha = -2;
    FontLayer* l = Font_GetLayer(font_id, layer);
    if (alpha == -1) {
        if (f->solidState[layer] == 0) {
            SwapLayerMaterials(f, l, f->MaterialIDs_ALPHA, f->MaterialIDs_SOLID, FONTS_FX_MatIDs_ALPHA, FONTS_FX_MatIDs_SOLID);
            f->solidState[layer] = 1;
        }
        l->flags &= ~HALBMP_TRANSLUCENT;
    } else {
        if (f->solidState[layer] != 0) {
            SwapLayerMaterials(f, l, f->MaterialIDs_SOLID, f->MaterialIDs_ALPHA, FONTS_FX_MatIDs_SOLID, FONTS_FX_MatIDs_ALPHA);
            f->solidState[layer] = 0;
        }
        l->flags |= HALBMP_TRANSLUCENT;
    }
    l->rgba[3] = (u8)alpha;
    if (f->pool != NULL)
        LayerPool_SetVisible(f->pool, l, (alpha == 0 || l->cols == 0) ? 0 : 1);
}
RE_HOOK(0x00433D0E, Font_SetLayerAlpha);

// 00434073: sets the layer scale and moves it so the text keeps its centre.
f32 __cdecl Font_CentreLayer(u16 font_id, u16 layer, f32 scale)
{
    FONT_ID_CHECK(font_id, 0x404);
    Font* f = g_Fonts[font_id];
    FontLayer* l = f->Layers[layer];
    s16 minX = 10000;
    s16 maxX = -10000;
    for (s16 i = 0; (int)i < (int)l->cols; i++) {
        s16 x = l->positions[i * 2];
        s16 right = (s16)(x + Font_GetMaterialWidth(font_id, l->tiles[i]));
        if (maxX < right)
            maxX = right;
        if (l->positions[i * 2] < minX)
            minX = l->positions[i * 2];
    }
    s16 lastY = l->positions[(s32)l->cols * 2 - 1];
    u16 texH = f->textureHeight;
    s16 firstY = l->positions[1];
    l->scaleX = scale;
    l->scaleY = scale;
    // (double) here and below: the original keeps the intermediate results on the x87, at 53 bits
    f32 dy = (f32)(((1.0 - (double)scale) * (double)(int)(((int)lastY + (u32)texH) - (int)firstY)) / 2.0);
    l->x = (f32)(((double)((int)maxX - (int)minX) / 2.0 + (double)minX) * (1.0 - (double)scale) +
                 (double)f->layerOrigin[layer][0]);
    l->y = (f32)((double)f->layerOrigin[layer][1] + (double)dy);
    return dy;
}
RE_HOOK(0x00434073, Font_CentreLayer);

// 0043429a
void __cdecl Font_AddLayersToPool(u16 font_id, u8 priority)
{
    FONT_ID_CHECK(font_id, 0x431);
    Font* f = g_Fonts[font_id];
    if (f->pool == NULL)
        return;
    for (u32 i = 0; i < f->MaxLayers; i++)
        LayerPool_Add(f->pool, f->Layers[i], priority);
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

// 004339a3: the six glow/icon bitmaps (control codes 1..6 of a text) -> alpha and opaque materials
// FONTS_FX_MatIDs_ALPHA / FONTS_FX_MatIDs_SOLID. skipSolid: share the alpha material instead of creating an opaque one.
void __cdecl Font_LoadEffectMaterials(s8 skipSolid)
{
    HalMaterial mat = {};
    mat.flags = HALMATF_TEXTURED;
    mat.scaleU = 1.0f;
    mat.scaleV = 1.0f;
    memcpy(mat.name, "___", 4);               // 005f0070
    char texName[8] = "___";                  // original: static string at 005f0078
    HalTexInfo tex = {};
    tex.name = texName;
    tex.mipCount = 1;
    for (u32 i = 0; i < 6; i++) {
        char path[64];
        sprintf(path, "fonts/%s", s_fxBitmapNames[i]);
        HalImage* Image = (HalImage*)Data_Load(path);
        FE_ASSERT(Image != NULL, "Image", "fonts.c", 0x352);
        tex.colourKey = Image->colourKey[0] | (Image->colourKey[1] << 8) | (Image->colourKey[2] << 16);
        tex.width = Image->width;
        tex.height = Image->height;
        texName[0] = 'X';
        texName[1] = (char)('0' + i);
        mat.name[0] = 'X';
        mat.name[1] = (char)('0' + i);
        tex.mip[0] = Image->data;
        mat.name[2] = 'A';
        texName[2] = 'A';
        tex.flags = HALTEX_RGBA16 | HALTEXF_ALPHA;
        FONTS_FX_MatIDs_ALPHA[i] = (u16)hal_MaterialCreateAuto(&mat, &tex, 0);
        FE_ASSERT(FONTS_FX_MatIDs_ALPHA[i] != HAL_MATERR, "FONTS_FX_MatIDs_ALPHA[i] != HAL_MATERR", "fonts.c", 0x365);
        if (skipSolid == 0) {
            mat.name[2] = 'S';
            texName[2] = 'S';
            tex.flags = HALTEX_RGBA16 | HALTEXF_COLOURKEY;
            FONTS_FX_MatIDs_SOLID[i] = (u16)hal_MaterialCreateAuto(&mat, &tex, 0);
            FE_ASSERT(FONTS_FX_MatIDs_SOLID[i] != HAL_MATERR, "FONTS_FX_MatIDs_SOLID[i] != HAL_MATERR", "fonts.c", 0x36d);
        } else {
            FONTS_FX_MatIDs_SOLID[i] = FONTS_FX_MatIDs_ALPHA[i];
        }
        gsys_free(Image);
    }
}
RE_HOOK(0x004339A3, Font_LoadEffectMaterials);

// 00432e5a: load a font: reads the mip files "fonts\<name>[_mmN]", creates one alpha and/or opaque
// material per glyph ("<idChar><char>A|S"), allocates num_layers FontLayers and the per-font pools of
// maxChars glyph slots per layer. pool = the draw pool the layers register in (may be NULL).
void __cdecl Font_Load(LayerPool* pool, u16 font_id, u16 num_layers, u16 maxChars)
{
    HalMaterial mat = {};
    mat.flags = HALMATF_TEXTURED;
    mat.scaleU = 1.0f;
    mat.scaleV = 1.0f;
    memcpy(mat.name, "___", 4);               // 005efd04
    char texName[8] = "___";                  // original: static string at 005efd0c
    HalTexInfo tex = {};
    tex.name = texName;
    tex.mipCount = 1;
    tex.flags = HALTEX_I4;
    u8 mipmap_level = 0;

    FONT_ID_CHECK(font_id, 0x2a6);
    Font* f = g_Fonts[font_id];
    Font_BuildCharMap((u8)font_id);
    f->MaterialIDs_SOLID = (u16*)gsys_malloc((u32)f->numGlyphs << 1, 0);
    f->MaterialIDs_ALPHA = (u16*)gsys_malloc((u32)f->numGlyphs << 1, 0);
    FE_ASSERT(f->MaterialIDs_SOLID != NULL && f->MaterialIDs_ALPHA != NULL,
               "f->MaterialIDs_SOLID && f->MaterialIDs_ALPHA", "fonts.c", 0x2ad);

    u8* FontMEM[FONTS_MAX_MIPMAP];
    for (u32 i = 0; i < FONTS_MAX_MIPMAP; i++)
        FontMEM[i] = NULL;
    for (u32 i = 0; i < f->numMips; i++) {
        char suffix[8];
        char name[64];
        suffix[0] = 0;
        if (i != 0)
            sprintf(suffix, "_mm%ld", (long)i);
        sprintf(name, "fonts/%s%s", f->fileName, suffix);
        u32 len = gsys_GetResourceLength(-1, name);
        if (len == 0xffffffffu || len == 0)
            break;
        FontMEM[i] = (u8*)gsys_malloc(len, 0);
        FE_ASSERT(FontMEM[i] != NULL, "FontMEM[i]", "fonts.c", 700);
        int slot = gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, name, 0);
        gsys_GetData(g_GameThreadId, NULL, slot, 0, len, FontMEM[i]);
        gsys_UnloadResource(g_GameThreadId, slot);
        mipmap_level = (u8)(i + 1);
        FE_ASSERT(mipmap_level <= FONTS_MAX_MIPMAP, "mipmap_level <= FONTS_MAX_MIPMAP", "fonts.c", 0x2c2);
    }

    tex.colourKey = FontMEM[0][8] | (FontMEM[0][9] << 8) | (FontMEM[0][10] << 16);
    tex.height = f->textureHeight;
    texName[0] = f->idChar;
    mat.name[0] = f->idChar;
    for (u32 i = 0; i < f->numGlyphs; i++) {
        mat.name[1] = f->charList[i];
        texName[1] = f->charList[i];
        for (u32 lvl = 0; lvl < mipmap_level; lvl++) {
            u32 div = 1u << (lvl & 0x1f);
            tex.mip[lvl] = FontMEM[lvl] + 0xc + (((f->glyphWidth / div + 1) >> 1) * f->glyphHeight / div) * i;
        }
        if (mipmap_level == 1 && font_id != 3) {
            // single level fonts: trim the glyph to its used width (even number of 4-bit pixels)
            u16 w = f->widthTable[i];
            if (font_id == 0 || font_id == 5) {
                w = (u16)(w + 3);
                if (f->glyphWidth < w)
                    w = f->glyphWidth;
            }
            u16 newW = (u16)((w + 1) & 0xfffe);
            for (u16 row = 0; row < f->textureHeight; row++) {
                u8* src = tex.mip[0] + (int)((u32)row * f->glyphWidth) / 2;
                u8* dst = tex.mip[0] + (int)((u32)row * newW) / 2;
                hal_MemCopy(dst, src, (u32)newW / 2);
            }
            tex.width = newW;
        } else {
            tex.width = f->glyphWidth;
        }
        tex.mipCount = mipmap_level;
        if (f->hasSolidMaterials == 1) {
            mat.name[2] = 'S';
            texName[2] = 'S';
            tex.flags = HALTEX_I4 | HALTEXF_COLOURKEY;
            f->MaterialIDs_SOLID[i] = (u16)hal_MaterialCreateAuto(&mat, &tex, 0);
            FE_ASSERT(f->MaterialIDs_SOLID[i] != HAL_MATERR, "f->MaterialIDs_SOLID[i] != HAL_MATERR", "fonts.c", 0x305);
        } else {
            f->MaterialIDs_SOLID[i] = HAL_MATERR;
        }
        if (f->hasAlphaMaterials == 1) {
            mat.name[2] = 'A';
            texName[2] = 'A';
            tex.flags = HALTEX_I4 | HALTEXF_INTENSITY_A;
            f->MaterialIDs_ALPHA[i] = (u16)hal_MaterialCreateAuto(&mat, &tex, 0);
            FE_ASSERT(f->MaterialIDs_ALPHA[i] != HAL_MATERR, "f->MaterialIDs_ALPHA[i] != HAL_MATERR", "fonts.c", 0x30e);
        } else {
            f->MaterialIDs_ALPHA[i] = HAL_MATERR;
        }
    }
    for (u32 i = 0; i < FONTS_MAX_MIPMAP; i++) {
        if (FontMEM[i] != NULL) {
            gsys_free(FontMEM[i]);
            FontMEM[i] = NULL;
        }
    }
    for (u32 i = 0; i < FONTS_MAX_LAYERS_PER_FONT; i++) {
        f->solidState[i] = 1;
        f->Layers[i] = NULL;
    }
    FE_ASSERT(num_layers <= FONTS_MAX_LAYERS_PER_FONT, "num_layers <= FONTS_MAX_LAYERS_PER_FONT", "fonts.c", 0x321);
    for (u32 i = 0; i < num_layers; i++) {
        f->Layers[i] = (FontLayer*)gsys_malloc(sizeof(FontLayer), 0);
        FE_ASSERT(f->Layers[i] != NULL, "f->Layers[i]", "fonts.c", 0x324);
    }
    for (u32 i = 0; i < num_layers; i++) {
        FontLayer* l = f->Layers[i];
        memset(l, 0, sizeof(FontLayer));
        l->rows = 1;
        l->cols = 1;
        l->scaleX = 1.0f;
        l->scaleY = 1.0f;
        l->flags = HALBMP_OWN_COLOUR | HALBMP_TILE_POS;
        l->rgba[0] = l->rgba[1] = l->rgba[2] = l->rgba[3] = 0xff;
    }
    f->MaxLayers = num_layers;
    f->visibleMask = 0;
    f->pool = pool;
    f->tabStops = NULL;
    f->maxChars = maxChars;
    f->OffsetPool = (s16*)gsys_malloc((u32)maxChars * 4 * num_layers, 0);
    f->MaterialPool = (u16*)gsys_malloc((u32)maxChars * 2 * num_layers, 0);
    FE_ASSERT(f->OffsetPool != NULL, "f->OffsetPool", "fonts.c", 0x33b);
    FE_ASSERT(f->MaterialPool != NULL, "f->MaterialPool", "fonts.c", 0x33c);
    f->useSolid = f->hasSolidMaterials;
}
RE_HOOK(0x00432E5A, Font_Load);

// A layer of one tile with the tile's material right behind it (0x34 bytes in the original).
typedef struct GlowLayer {
    FontLayer layer;
    u16 MatID;
} GlowLayer;
RE_LAYOUT32(GlowLayer, 0x34);

// 00435cd2: a layer holding one white texture of xsize x ysize (<= 64) pixels ("ZA_fnt").
FontLayer* __cdecl FontGlow_CreateGlowLayer(u16 xsize, u16 ysize)
{
    HalMaterial mat = {};
    mat.flags = HALMATF_TEXTURED;
    mat.scaleU = 1.0f;
    mat.scaleV = 1.0f;
    memcpy(mat.name, "ZA_fnt", 7);
    char texName[8] = "ZA_fnt";               // original: static string at 005f0630
    HalTexInfo tex_info = {};
    tex_info.name = texName;
    tex_info.mipCount = 1;
    tex_info.flags = HALTEX_I8;
    FE_ASSERT((s16)xsize <= 0x40 && (s16)ysize <= 0x40, "(xsize <= 64) && (ysize <= 64)", "fonts.c", 0x68b);
    GlowLayer* b = (GlowLayer*)gsys_malloc(sizeof(GlowLayer), 0);
    FE_ASSERT(b != NULL, "b", "fonts.c", 0x68d);
    memset(b, 0, sizeof(GlowLayer));
    tex_info.width = xsize;
    tex_info.height = ysize;
    tex_info.mip[0] = (u8*)gsys_malloc((s32)(s16)xsize * (s32)(s16)ysize, 0);
    FE_ASSERT(tex_info.mip[0] != NULL, "tex_info.data[0]", "fonts.c", 0x694);
    memset(tex_info.mip[0], 0xff, (s32)(s16)xsize * (s32)(s16)ysize);
    u16 matId = (u16)hal_MaterialCreateAuto(&mat, &tex_info, 0);
    b->MatID = matId;
    FE_ASSERT(matId != HAL_MATERR, "b->MatID != HAL_MATERR", "fonts.c", 0x697);
    gsys_free(tex_info.mip[0]);
    FontLayer* l = &b->layer;
    l->prev = NULL;
    l->next = NULL;
    l->rows = 1;
    l->cols = 1;
    l->y = 0.0f;
    l->x = 0.0f;
    l->scaleY = 1.0f;
    l->scaleX = 1.0f;
    l->fog = 0;
    l->flags = HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    l->tiles = &b->MatID;
    l->positions = NULL;
    l->rgba[3] = l->rgba[2] = l->rgba[1] = l->rgba[0] = 0xff;
    return l;
}
RE_HOOK(0x00435CD2, FontGlow_CreateGlowLayer);

// Effect glyph tables of the original (control codes 1..6 in a text select one of six icons).
#define g_FxGlyphOffset   RE_ARRAY(0x005EEA5C, s16)    // [c*2], [c*2+1]: (x, y) offset of effect glyph c (c = 1..6)
#define g_FxMatSolidByCode ((u16*)RE_ADDR(0x006477D6))          // material of effect glyph c = [c] (always the opaque set)
#define g_FxGlyphAdvance  ((s8*)RE_ADDR(0x005EEA57))            // advance of effect glyph c = [c]

// 00434518: lay a string out into the layer's material/offset arrays.
// Control codes: \n new line, ~ half pixel line (y += 1), \t next tab stop, 1..6 effect glyphs, other
// codes below 0x20 are blank cells. Layout flags (g_FontLayoutFlags): 4 = word wrap at g_FontWrapWidth
// (REWRITES the space before the overflowing word into '\n' IN THE CALLER'S TEXT), 2 / 0x10 = centre /
// right align each line within g_FontCentreWidth after the pass.
void __cdecl Font_Layout(u16 font_id, FontLayer* l, u32 max_len, char* text, s16 x, s16 y)
{
    FONT_ID_CHECK(font_id, 0x47a);
    Font* f = g_Fonts[font_id];
    u16* materials = l->tiles;
    s16* offsets = l->positions;
    u8 tab = 0;
    s16 lineY = 0;
    s32 pos = 0;                    // read index into text
    s16 curX = Font_GetLineOffset(0);
    u32 count = 0;                  // glyphs emitted

    for (;;) {
        u8 c = (u8)text[pos];
        pos++;
        if (c == 0)
            break;
        if (c == 9) {
            if (f->tabStops != NULL) {
                curX = f->tabStops[tab];
                if ((int)tab < f->numTabStops - 1)
                    tab++;
            }
            continue;
        }
        if (c == 10) {
            lineY = (s16)(lineY + (u16)f->glyphHeight + f->lineSpacing);
            curX = Font_GetLineOffset(lineY);
            tab = 0;
            continue;
        }
        if (c == 0x20) {
            curX = (s16)(curX + (u16)f->glyphWidth + f->letterSpacing + f->spaceExtra);
            continue;
        }
        if (c == 0x7e) {
            lineY = (s16)(lineY + 1);
            curX = Font_GetLineOffset(lineY);
            tab = 0;
            continue;
        }
        s32 advance;
        if (c < 0x20) {
            if (c > 6) {
                curX = (s16)(curX + (u16)f->glyphWidth + f->letterSpacing);
                continue;
            }
            materials[count] = g_FxMatSolidByCode[c];
            offsets[count * 2] = (s16)(curX + g_FxGlyphOffset[c * 2]);
            offsets[count * 2 + 1] = (s16)(lineY + g_FxGlyphOffset[c * 2 + 1]);
            advance = g_FxGlyphAdvance[c] + f->letterSpacing;
        } else {
            u8 glyph = f->Mapping[c];
            if (glyph == 0xff) {
                curX = (s16)(curX + (u16)f->glyphWidth + f->letterSpacing);
                continue;
            }
            materials[count] = f->useSolid != 0 ? f->MaterialIDs_SOLID[glyph] : f->MaterialIDs_ALPHA[glyph];
            offsets[count * 2] = curX;
            offsets[count * 2 + 1] = lineY;
            u16 w = f->monospace != 0 ? f->glyphWidth : (u16)f->widthTable[glyph];
            advance = (s16)(w + f->letterSpacing);
        }
        curX = (s16)(curX + advance);
        count++;
        if ((s8)g_FontLayoutFlags & 4) {
            if ((s16)curX > (s16)g_FontWrapWidth) {
                // back up to the last space, dropping the glyphs of the word again
                for (;;) {
                    pos--;
                    if (f->Mapping[(u8)text[pos]] != 0xff)
                        count--;
                    if (text[pos] == ' ') {
                        text[pos] = '\n';
                        break;
                    }
                }
            }
        }
    }

    FE_ASSERT(count <= max_len, "c <= max_len", "fonts.c", 0x4d2);
    l->cols = (u16)count;
    l->x = (f32)(int)x;
    l->y = (f32)(int)y;
    if (((s8)g_FontLayoutFlags & 0x12) != 0) {
        // centre (flag 2) or right align (flag 0x10) every line: a new line starts where x does not increase
        u32 i = 0;
        while (i < count) {
            s16 end = (s16)i;
            for (;;) {
                if ((u32)(int)end >= count)
                    break;
                u32 old = (u32)(int)end;
                end = (s16)(end + 1);
                if (old >= count - 1)
                    continue;
                if (!(offsets[(int)end * 2] > offsets[(int)end * 2 - 2]))
                    break;
            }
            s16 right = (s16)((s16)Font_GetMaterialWidth(font_id, (s16)materials[(int)end - 1]) +
                              offsets[(int)end * 2 - 2]);
            int div = (((s8)g_FontLayoutFlags & 2) != 0) + 1;
            for (s16 k = (s16)i; k < end; k++)
                offsets[k * 2] = (s16)(offsets[k * 2] + (s16)(((int)(s16)g_FontCentreWidth - (int)right) / div));
            i = (u32)(int)end;
        }
    }
}
RE_HOOK(0x00434518, Font_Layout);

// 0043432a: set the text of one layer of a font. Marks the layer visible, points it at its slice of
// the font's offset/material pools, lays out the string, registers it in the draw pool.
FontLayer* __cdecl Font_SetText(u16 font_id, char* text, u16 layer_num, s16 x, s16 y)
{
    FONT_ID_CHECK(font_id, 0x443);
    Font* f = g_Fonts[font_id];
    FE_ASSERT((int)layer_num <= (int)f->MaxLayers - 1, "layer_num <= f->MaxLayers-1", "fonts.c", 0x445);
    f->visibleMask |= 1u << (layer_num & 0x1f);
    f->solidState[layer_num] = f->hasSolidMaterials;
    FontLayer* l = f->Layers[layer_num];
    FE_ASSERT(l != NULL, "l", "fonts.c", 0x449);
    l->positions = f->OffsetPool + (u32)f->maxChars * layer_num * 2;
    l->tiles = f->MaterialPool + (u32)f->maxChars * layer_num;
    Font_Layout(font_id, l, f->maxChars, text, x, y);
    if (f->pool != NULL)
        LayerPool_SetVisible(f->pool, f->Layers[layer_num], l->cols != 0);
    if (f->hasSolidMaterials == 0)
        l->flags |= HALBMP_TRANSLUCENT;
    f->layerOrigin[layer_num][0] = x;
    f->layerOrigin[layer_num][1] = y;
    return f->Layers[layer_num];
}
RE_HOOK(0x0043432A, Font_SetText);

// 00434b2b: cross-fading text: two layers (layer, layer + 1) holding the same text; alpha moves between them.
FontFade* __cdecl FontFade_Create(u16 font_id, char* text, u8 rate, u16 layer, s16 x, s16 y)
{
    FONT_ID_CHECK(font_id, 0x510);
    Font* f = g_Fonts[font_id];
    Font_SetText(font_id, text, layer, x, y);
    Font_SetText(font_id, text, (u16)(layer + 1), x, y);
    FontFade* fi = (FontFade*)gsys_malloc(sizeof(FontFade), 0);
    FE_ASSERT(fi != NULL, "fi", "fonts.c", 0x517);
    fi->front = 0;
    fi->direction = 0;
    fi->alpha = 0.0f;
    fi->font = (u8)font_id;
    fi->layer = (u8)layer;
    fi->x = x;
    fi->y = y;
    fi->rate = rate;
    fi->text = text;
    fi->pool = f->pool;
    FontFade_Update(fi, 1.0f, 0.0f);
    return fi;
}
RE_HOOK(0x00434B2B, FontFade_Create);

// 00434c53: swap front/back, lay the new text out in the new front layer and the old text in the back
// layer, then (re)start the fade. Returns the front layer id.
s32 __cdecl FontFade_SetText(FontFade* fade, char* text)
{
    fade->front = (u8)(1 - fade->front);
    Font_SetText(fade->font, text, (u16)(fade->front + fade->layer), fade->x, fade->y);
    Font_SetText(fade->font, fade->text, (u16)((1 - fade->front) + fade->layer), fade->x, fade->y);
    if (fade->direction != 0)
        fade->alpha = (f32)(u8)(fade->direction != -1 ? 0xff : 0);
    fade->direction = (fade->alpha == 255.0f) ? -1 : 1;
    fade->text = text;
    return (u32)fade->front + (u32)fade->layer;
}
RE_HOOK(0x00434C53, FontFade_SetText);

// 00434db0: advance the fade by dt seconds (30 alpha units per rate unit per second), clamp, then set
// the alpha of the two layers: layer = (255 - alpha) * scale, layer + 1 = scale * alpha.
// `scale` is 1.0 from every caller seen so far (the original's second parameter is a float).
void __cdecl FontFade_Update(FontFade* fade, f32 scale, f32 dt)
{
    Font_GetLayer(fade->font, fade->layer);
    Font_GetLayer(fade->font, (u16)(fade->layer + 1));
    if (fade->direction != 0) {
        f32 step = (f32)(fade->direction * (int)fade->rate);
        fade->alpha = (f32)((double)step * (double)dt * 30.0 + (double)fade->alpha);
        if (fade->alpha < 0.0f || !(fade->alpha <= 255.0f)) {
            fade->direction = 0;
            if (fade->alpha < 0.0f)
                fade->alpha = 0.0f;
            if (!(fade->alpha <= 255.0f))
                fade->alpha = 255.0f;
        }
    }
    Font_SetLayerAlpha(fade->font, fade->layer, (s8)(int)((255.0 - (double)fade->alpha) * (double)scale));
    Font_SetLayerAlpha(fade->font, (u16)(fade->layer + 1), (s8)(int)((double)scale * (double)fade->alpha));
}
RE_HOOK(0x00434DB0, FontFade_Update);

// 00434f0d: typewriter text with a glow trail (`rate` chars per second, `scale` glyph scale as a float
// passed by value). The object starts with a layer (header) and is
// registered in the pool itself as a layer that FontGlow_Update fills from the text layer.
FontGlow* __cdecl FontGlow_Create(u16 font_id, u8 rate, u8 layer, s16 x, s16 y, u8 alpha, f32 scale)
{
    FONT_ID_CHECK(font_id, 0x57e);
    Font* f = g_Fonts[font_id];
    FontGlow* gl = (FontGlow*)gsys_malloc(sizeof(FontGlow), 0);
    FE_ASSERT(gl != NULL, "gl", "fonts.c", 0x582);
    memset(gl, 0, sizeof(FontGlow));
    gl->font = (u8)font_id;
    gl->layer = layer;
    gl->x = x;
    gl->y = y;
    gl->alpha = alpha;
    gl->scale = scale;
    gl->rate = rate;
    gl->pool = f->pool;
    gl->glowLayer = FontGlow_CreateGlowLayer(f->glyphWidth, f->textureHeight);
    gl->glowLayer->rgba[3] = 0;
    FontLayer* asLayer = &gl->header;
    asLayer->scaleX = 1.0f;
    asLayer->scaleY = 1.0f;
    asLayer->flags = HALBMP_OWN_COLOUR | HALBMP_TILE_POS;
    asLayer->cols = 1;
    asLayer->rows = 1;
    if (f->hasSolidMaterials == 0)
        asLayer->flags |= HALBMP_TRANSLUCENT;
    if (f->pool != NULL) {
        LayerPool_Add(f->pool, asLayer, 10);
        LayerPool_Add(f->pool, gl->glowLayer, 10);
        LayerPool_SetVisible(f->pool, asLayer, 0);
        LayerPool_SetVisible(f->pool, gl->glowLayer, 0);
    }
    Font_SetText(gl->font, (char*)"", gl->layer, gl->x, gl->y);
    return gl;
}
RE_HOOK(0x00434F0D, FontGlow_Create);

// 0043510b: begin typing `text` (ignored while erasing). glowLen <= 0x100 trailing glow glyphs.
void __cdecl FontGlow_Start(FontGlow* gl, char* text, u8 glowLen)
{
    if (gl->erasing != 0)
        return;
    gl->timer = 0.0f;
    gl->trailTimer = 0.0f;
    gl->GlowLen = glowLen;
    gl->endReported = 0;
    FE_ASSERT(gl->GlowLen <= FONTS_MAX_GLOW_LEN, "gl->GlowLen <= FONTS_MAX_GLOW_LEN", "fonts.c", 0x5b4);
    Font_SetText(gl->font, text, gl->layer, gl->x, gl->y);
    FontLayer* l = Font_GetLayer(gl->font, gl->layer);
    LayerPool_SetVisible(gl->pool, l, 0);
    gl->total = l->cols;
    gl->started = 1;
}
RE_HOOK(0x0043510B, FontGlow_Start);

// 004351ef: advance the typewriter by dt. Typing: shown = timer * rate glyphs of the text layer are
// visible and the last GlowLen of them are copied into the glow header layer (this object) with a
// brighter copy of the last glyph position in the glow layer. Erasing: removes the text line by line
// every 0.05 s. Returns an event: 1 typing started, 2 all text shown, 3 erase started, 4 erase step,
// 5 erase finished, else 0.
u8 __cdecl FontGlow_Update(FontGlow* g, f32 dt)
{
    u8 event = 0;
    FontLayer* glow = g->glowLayer;
    FontLayer* hdr = &g->header;
    FontLayer* text;
    u16 count;

    if (g->erasing != 0) {
        if (g->timer == 0.0f)
            event = 3;
        g->timer = g->timer + dt;
        if (!(g->timer > 0.05f))
            return event;
        g->timer = 0.0f;
        text = Font_GetLayer(g->font, g->layer);
        u16 firstY = (u16)text->positions[1];
        if (event != 3)
            event = 4;
        u16 skip = 0;
        // drop the first line of the text
        while ((s16)text->positions[skip * 2 + 1] == (int)firstY) {
            skip++;
            if (text->cols == skip) {
                g->erasing = 0;
                if (g->pool != NULL) {
                    LayerPool_SetVisible(g->pool, Font_GetLayer(g->font, g->layer), 0);
                    LayerPool_SetVisible(g->pool, glow, 0);
                    LayerPool_SetVisible(g->pool, hdr, 0);
                }
                return 5;
            }
        }
        text->tiles = text->tiles + skip;
        text->positions = text->positions + skip * 2;
        text->cols = (u16)(text->cols - skip);
        // glow the first line that remains
        u16 n = 0;
        firstY = (u16)text->positions[1];
        while ((s16)text->positions[n * 2 + 1] == (int)firstY) {
            if (text->cols == n)
                return event;
            n++;
        }
        count = n;
    } else {
        if (g->started == 0)
            return 0;
        text = Font_GetLayer(g->font, g->layer);
        if (g->timer == 0.0f)
            event = 1;
        g->timer = g->timer + dt;
        g->shown = (u16)(int)((double)g->timer * (double)g->rate);
        if (g->shown == 0)
            g->shown = 1;
        if ((int)g->shown > (int)(s16)g->total)
            g->shown = g->total;
        text->cols = g->shown;
        count = (text->cols > g->GlowLen) ? (u16)g->GlowLen : text->cols;
    }

    Font* f = g_Fonts[g->font];
    // glow offsets are expressed in the object's scaled space
    const double scale = g->scale;
    f32 offX = (f32)(((scale - 1.0) * (double)f->glyphWidth) / (2.0 * scale));
    f32 offY = (f32)(((scale - 1.0) * (double)f->textureHeight) / (2.0 * scale));
    for (u16 i = 0; i < count; i++) {
        if (g->erasing == 0) {
            u32 idx = (u32)text->cols - count + i;
            g->glowOffsets[i][0] = (s16)(int)(((double)text->positions[idx * 2] - (double)offX) / scale + 0.5);
            g->glowOffsets[i][1] = (s16)(int)(((double)text->positions[idx * 2 + 1] - (double)offY) / scale + 0.5);
        } else {
            g->glowOffsets[i][0] = (s16)(int)(((double)text->positions[i * 2] - (double)offX) / scale + 0.5);
            g->glowOffsets[i][1] = (s16)(int)(((double)text->positions[i * 2 + 1] - (double)offY) / scale + 0.5);
        }
    }
    hdr->positions = &g->glowOffsets[0][0];
    hdr->cols = count;
    hdr->tiles = (g->erasing != 0) ? text->tiles : text->tiles + ((u32)text->cols - count);
    hdr->x = text->x;
    hdr->y = text->y;
    // the header layer is the text colour brightened by 1.2, the glow layer by 1.8 (clamped to 255)
    for (u32 c = 0; c < 3; c++) {
        volatile f32 v = (f32)(u32)text->rgba[c] * 1.2f;   // volatile: rounded to 32 bits, as in the original
        hdr->rgba[c] = (u8)(int)(v > 255.0f ? 255.0f : v);
    }
    hdr->rgba[3] = g->alpha;
    hdr->scaleX = g->scale;
    hdr->scaleY = g->scale;
    glow->x = text->x + (f32)(int)text->positions[(s32)text->cols * 2 - 2];
    glow->y = text->y + (f32)(int)text->positions[(s32)text->cols * 2 - 1];
    for (u32 c = 0; c < 3; c++) {
        volatile f32 v = (f32)(u32)text->rgba[c] * 1.8f;
        glow->rgba[c] = (u8)(int)(v > 255.0f ? 255.0f : v);
    }
    glow->rgba[3] = (g->erasing != 0) ? 0 : 0x80;
    if (g->pool != NULL) {
        LayerPool_SetVisible(g->pool, glow, glow->rgba[3] != 0);
        LayerPool_SetVisible(g->pool, hdr, hdr->cols != 0);
        LayerPool_SetVisible(g->pool, text, g->shown != 0);
    }
    if (g->erasing == 0 && (int)g->shown == (int)(s16)g->total) {
        if (g->pool != NULL)
            LayerPool_SetVisible(g->pool, glow, 0);
        if (g->endReported == 0) {
            g->endReported = 1;
            event = 2;
        }
        if (g->GlowLen > 0) {
            g->trailTimer = g->trailTimer + dt;
            if (g->trailTimer > 0.033333335f) {
                g->trailTimer = 0.0f;
                g->GlowLen = (u8)(g->GlowLen - 1);
            }
        } else {
            g->started = 0;
        }
    }
    return event;
}
RE_HOOK(0x004351EF, FontGlow_Update);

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
u16 __cdecl Font_GetSolidMaterial(u16 font_id, s8 ch)
{
    FONT_ID_CHECK(font_id, 0x6b3);
    Font* f = g_Fonts[font_id];
    for (u16 i = 0; i < f->numGlyphs; i++)
        if (f->charList[i] == ch)
            return f->MaterialIDs_SOLID[i];
    return HAL_MATERR;
}
RE_HOOK(0x00435F43, Font_GetSolidMaterial);

// 00435fe9: alpha material of a char; chars 1..6 are the effect glyphs.
u16 __cdecl Font_GetAlphaMaterial(u16 font_id, s8 ch)
{
    FONT_ID_CHECK(font_id, 0x6c6);
    Font* f = g_Fonts[font_id];
    for (u16 i = 0; i < f->numGlyphs; i++)
        if (f->charList[i] == ch)
            return f->MaterialIDs_ALPHA[i];
    for (u16 i = 0; i < 6; i++)
        if (ch == (s8)(i + 1))
            return FONTS_FX_MatIDs_ALPHA[i];
    return HAL_MATERR;
}
RE_HOOK(0x00435FE9, Font_GetAlphaMaterial);

// 004360dc: advance width of a char (0 if unknown).
u16 __cdecl Font_GetCharWidth(u16 font_id, s8 ch)
{
    FONT_ID_CHECK(font_id, 0x6de);
    Font* f = g_Fonts[font_id];
    for (u16 i = 0; i < f->numGlyphs; i++)
        if (f->charList[i] == ch)
            return f->widthTable[i];
    return 0;
}
RE_HOOK(0x004360DC, Font_GetCharWidth);

// 00436182
u16 __cdecl Font_GetHeight(u16 font_id)
{
    FONT_ID_CHECK(font_id, 0x6f0);
    return g_Fonts[font_id]->textureHeight;
}
RE_HOOK(0x00436182, Font_GetHeight);

// 004361c8: advance width of a glyph material; the effect glyph solids use a small table.
u16 __cdecl Font_GetMaterialWidth(u16 font_id, s16 materialId)
{
    FONT_ID_CHECK(font_id, 0x6ff);
    Font* f = g_Fonts[font_id];
    u16 i = 0;
    for (;; i++) {
        if (i >= f->numGlyphs) {
            for (u16 j = 0; j < 6; j++)
                if ((s16)FONTS_FX_MatIDs_SOLID[j] == materialId)
                    return (u16)(s16)g_FxGlyphWidth[j];
            return 0;
        }
        if ((s16)f->MaterialIDs_ALPHA[i] == materialId || (s16)f->MaterialIDs_SOLID[i] == materialId)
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
void __cdecl Font_SetTabStops(u16 font_id, s16* stops, u8 count)
{
    FONT_ID_CHECK(font_id, 0x724);
    Font* f = g_Fonts[font_id];
    f->tabStops = stops;
    f->numTabStops = count;
}
RE_HOOK(0x00436316, Font_SetTabStops);

// 00436370
void __cdecl Font_ClearTabStops(u16 font_id)
{
    FONT_ID_CHECK(font_id, 0x733);
    Font* f = g_Fonts[font_id];
    f->tabStops = NULL;
    f->numTabStops = 0;
}
RE_HOOK(0x00436370, Font_ClearTabStops);

// 004363c8: pixel height of a laid-out layer at its scale
s32 __cdecl Font_GetLayerHeight(u16 font_id, u16 layer)
{
    FONT_ID_CHECK(font_id, 0x744);
    FontLayer* l = g_Fonts[font_id]->Layers[layer];
    s16 height = (s16)(l->positions[(s32)l->cols * 2 - 1] - l->positions[1] + g_Fonts[font_id]->textureHeight);
    return (s32)((double)(f32)height * (double)l->scaleY);
}
RE_HOOK(0x004363C8, Font_GetLayerHeight);

// 0043646e: line advance = cell height + line spacing
s32 __cdecl Font_GetLineAdvance(u16 font_id)
{
    FONT_ID_CHECK(font_id, 0x756);
    return (u32)g_Fonts[font_id]->glyphHeight + (int)g_Fonts[font_id]->lineSpacing;
}
RE_HOOK(0x0043646E, Font_GetLineAdvance);

// 004364c1: choose which material set Font_Layout puts into new text (1 = solid)
void __cdecl Font_UseSolidMaterials(u16 font_id, s8 enable)
{
    FONT_ID_CHECK(font_id, 0x764);
    g_Fonts[font_id]->useSolid = 1 - (enable != 0);
}
RE_HOOK(0x004364C1, Font_UseSolidMaterials);

// 00435c8a: returns its argument
u32 __cdecl FontGlow_NoOp(u32 a)
{
    return a;
}
RE_HOOK(0x00435C8A, FontGlow_NoOp);
