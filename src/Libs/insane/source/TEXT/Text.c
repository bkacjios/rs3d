// INSANE text renderer "TEXT=insane" (Libs/insane/source/TEXT/Text.c, original path
// F:\btm\INSANE\source\TEXT\Text.c). Fonts are ANIMRES images (frame N = glyph N); a font set is a
// circular list of fonts selected with ^fNN inside the text.
//
// Markup: ^^ literal '^', ^fNN font, ^cNNN palette colour, ^rRRGGBBAA colour, ^l skip (disables the
// double-byte reading of the next pair). TEXT_RAW (0x80) prints '^' as is.
//
// Rewritten here: module plumbing, font set open/close, GetWidth/GetHeight, DrawChar, DrawStringF,
// the built-in glyph, the foreign (double-byte) font loader, and the three drawing functions
// Text_DrawString (word wrap, alignment), Text_DrawLine and Text_DrawLineBuiltin.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"

static const char kTextSrc[] = "F:\\btm\\INSANE\\source\\TEXT\\Text.c";

// ---- original globals ----
RE_VAR(0x006CF9D8, MemoryVtbl *, g_textMemory);
RE_VAR_DEF(0x006CF9D8, 0x4, MemoryVtbl *, g_textMemory);
RE_VAR(0x006CF9DC, TextAnimResVtbl *, g_textRenderer);
RE_VAR_DEF(0x006CF9DC, 0x4, TextAnimResVtbl *, g_textRenderer);
RE_VAR(0x006CF9E0, TextFont *, g_textCurFont);
RE_VAR_DEF(0x006CF9E0, 0x4, TextFont *, g_textCurFont);
RE_VAR(0x006CF9E4, LecShareHost *, g_textHost);
RE_VAR_DEF(0x006CF9E4, 0x4, LecShareHost *, g_textHost);
#define g_textForeignFontName RE_ARRAY(0x006CF9E8, char)
RE_VAR(0x006CFA4C, void *, g_textHostParam);
RE_VAR_DEF(0x006CFA4C, 0x4, void *, g_textHostParam);
RE_VAR(0x006CFA50, ResourceVtbl *, g_textResource);
RE_VAR_DEF(0x006CFA50, 0x4, ResourceVtbl *, g_textResource);
#define g_textFormatBuf       RE_ARRAY(0x006CFA58, char)
RE_VAR(0x006CFC5C, void *, g_textForeignFont);
RE_VAR_DEF(0x006CFC5C, 0x4, void *, g_textForeignFont);
RE_VAR(0x006CFC60, TextFont *, g_textDefaultFontSet);
RE_VAR_DEF(0x006CFC60, 0x4, TextFont *, g_textDefaultFontSet);
#define g_textRawMode         RE_GLOBAL(0x006CFC64, u32)
RE_VAR(0x006CFC68, ResourceVtbl *, g_textForeignRes);
RE_VAR_DEF(0x006CFC68, 0x4, ResourceVtbl *, g_textForeignRes);
#define g_textForeignFontType RE_GLOBAL(0x00639BC0, s32)
#define g_textForeignGlyphW   RE_GLOBAL(0x00639BC4, s32)
#define g_textForeignGlyphH   RE_GLOBAL(0x00639BC8, s32)
#define g_textTabWidth        RE_GLOBAL(0x00639C04, s32)
#define g_textBuiltinFont     RE_ARRAY(0x00639C08, u8)    // glyph data, addressed by offset
#define g_textBuiltinOffsets  RE_ARRAY(0x00639C0C, s32)   // [128] offsets from g_textBuiltinFont
#define g_textForeignWidthCopy  RE_GLOBAL(0x0063A3B4, s32)
#define g_textForeignHeightCopy RE_GLOBAL(0x0063A3B8, s32)
RE_VAR(0x00639BD0, LecModule, g_textModule);
RE_VAR(0x00639BE0, TextVtbl, g_textVtbl);

RE_FUNC(0x00550ABD, void, __cdecl, LecList_Insert, (LecNode *node, void *where, s32 before));
RE_FUNC(0x00550B29, void, __cdecl, LecList_Remove, (LecNode *node));
RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect,
        (InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color));
// Double-byte lead byte test for the foreign font type (0 Shift-JIS, 1 Korean, 2 Chinese).
RE_FUNC(0x00556335, u32, __cdecl, Text_IsLeadByte, (u32 c, s32 type));
// Double-byte glyph blit (gui_cjk.c); `color` is passed as a pointer (original), c1/c2 are the two bytes.
RE_FUNC(0x00555E40, void, __cdecl, Text_BlitForeignGlyph,
        (void *fontData, s32 type, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 *color, u32 bg,
         u32 flags, u32 c1, u32 c2));
RE_FUNC(0x005A24A0, s32, __cdecl, Text_Sscanf, (const char *buf, const char *fmt, ...));

s32 __cdecl Text_LoadForeignFont(const char *fileName, s32 type, void **data, s32 *width, s32 *height,
                                 ResourceVtbl *res);
void __cdecl Text_FreeForeignFont(void **data);
void __cdecl Text_CloseFontSet(TextFont **set);
void __cdecl Text_CloseFont(TextFont **font);
s32 __cdecl Text_OpenFont(TextFont **font, const char *name, s32 index);
s32 __cdecl Text_GetWidthN(TextFont *set, const char *s, s32 len);
s32 __cdecl Text_GetHeightN(TextFont *set, const char *s, s32 len);
u8 __cdecl Text_DrawBuiltinGlyph(u8 *bits, s32 x, s32 y, u8 fg, u8 bg, s32 pitch, u8 c);
s32 __cdecl Text_DrawString(TextFont *set, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 color, u32 bg,
                            u32 flags, InsaneRect *bounds, const char *s);
s32 __cdecl Text_DrawLine(TextFont *set, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 flags, u32 color,
                          u32 bg, u32 *curColor, const char *s, s32 len);
void __cdecl Text_DrawLineBuiltin(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 *color, u32 bg,
                                  const char *s, s32 len);

// @ 0x005532f0  Text_Register   (LECMODULE=insane_text, TEXT=insane)
s32 __cdecl Text_Register(LecShareHost *host, void *param)
{
    g_textHost = host;
    g_textHostParam = param;
    host->Publish((char *)"LECMODULE=insane_text", &g_textModule);
    g_textHost->Publish((char *)"TEXT=insane", &g_textVtbl);
    g_textForeignFont = 0;
    g_textForeignFontName[0] = 0;
    g_textForeignFontType = -1;
    return 0;
}
RE_HOOK(0x005532F0, Text_Register);

// @ 0x0055334c  Text_Config: tag 1 = (foreign font type, file name); 0-terminated tag list
s32 __cdecl Text_Config(s32 tag, ...)
{
    va_list ap;   // (tag, type, name) triples; the original walks the stack from &tag
    va_start(ap, tag);
    while (tag != 0) {
        if (tag != 1) {
            va_end(ap);
            return -1;
        }
        g_textForeignFontType = va_arg(ap, s32);
        strcpy(g_textForeignFontName, va_arg(ap, const char *));
        tag = va_arg(ap, s32);
    }
    va_end(ap);
    return 0;
}
RE_HOOK(0x0055334C, Text_Config);

// @ 0x005533c6  Text_Unregister
void __cdecl Text_Unregister(void)
{
    g_textHost->Unpublish("TEXT=insane");
    g_textHost->Unpublish("LECMODULE=insane_text");
}
RE_HOOK(0x005533C6, Text_Unregister);

// @ 0x005533ec  Text_Startup: acquires ANIMRES.renderer, MEMORY.workspace, RESOURCE.foreignfont and
// loads the configured foreign font (nothing when none is configured)
s32 __cdecl Text_Startup(void)
{
    g_textRenderer = (TextAnimResVtbl *)g_textHost->Acquire("ANIMRES.renderer", (const char *)g_textHostParam);
    g_textMemory = (MemoryVtbl *)g_textHost->Acquire("MEMORY.workspace", (const char *)g_textHostParam);
    g_textResource = (ResourceVtbl *)g_textHost->Acquire("RESOURCE.foreignfont", (const char *)g_textHostParam);
    if (g_textRenderer == 0) {
        g_textHost->Error("Text Module: Cannot allocate animres services.");
        return -1;
    }
    if (g_textMemory == 0) {
        g_textHost->Error("Text Module: Cannot allocate memory services.");
        return -1;
    }
    if (g_textResource == 0) {
        g_textHost->Error("Text Module: Cannot allocate resource services.");
        return -1;
    }
    return Text_LoadForeignFont(g_textForeignFontName, g_textForeignFontType, &g_textForeignFont,
                                &g_textForeignGlyphW, &g_textForeignGlyphH, g_textResource);
}
RE_HOOK(0x005533EC, Text_Startup);

// @ 0x005534cb  Text_Shutdown
void __cdecl Text_Shutdown(void)
{
    g_textHost->Release(g_textRenderer);
    g_textHost->Release(g_textMemory);
    g_textHost->Release(g_textResource);
    if (g_textForeignFont != 0)
        Text_FreeForeignFont(&g_textForeignFont);
}
RE_HOOK(0x005534CB, Text_Shutdown);

// @ 0x0055351d  Text_OpenFontSet   (TEXT+0x00)
// Opens `count` fonts (names follow) into one circular list; set == 0 opens the default set (and
// closes the old one first). 0 on success, else the last Text_OpenFont error.
// Quirk kept: a failing font is skipped, and a later success resets the result to 0.
s32 __cdecl Text_OpenFontSet(TextFont **set, s32 count, const char *name0, ...)
{
    TextFont *font = 0;
    s32 result;
    TextFont **target = set;
    if (set == 0) {
        Text_CloseFontSet(0);
        target = &g_textDefaultFontSet;
    }
    result = Text_OpenFont(target, name0, 0);
    if (result == 0) {
        va_list ap;
        va_start(ap, name0);
        for (s32 i = 1; i < count; i++) {
            const char *name = va_arg(ap, const char *);
            result = Text_OpenFont(&font, name, i);
            if (result == 0)
                LecList_Insert((LecNode *)font, *target, 1);
        }
        va_end(ap);
        if (result == 0)
            return 0;
        // failure: close everything again
        while ((font = (*target)->next) != *target) {
            LecList_Remove((LecNode *)font);
            Text_CloseFont(&font);
        }
        Text_CloseFont(target);
    }
    return result;
}
RE_HOOK(0x0055351D, Text_OpenFontSet);

// @ 0x00553618  Text_CloseFontSet   (TEXT+0x04)
void __cdecl Text_CloseFontSet(TextFont **set)
{
    TextFont **target = set != 0 ? set : &g_textDefaultFontSet;
    if (*target == 0)
        return;
    TextFont *font;
    while ((font = (*target)->next) != *target) {
        LecList_Remove((LecNode *)font);
        Text_CloseFont(&font);
    }
    Text_CloseFont(target);
}
RE_HOOK(0x00553618, Text_CloseFontSet);

// @ 0x00553682  Text_OpenFont: one ANIMRES as a font. Line height = height of glyph 'y', else 'H',
// else ' ' (the highest one the font has), else 4. 0 ok, -1 no memory, else the ANIMRES error.
s32 __cdecl Text_OpenFont(TextFont **font, const char *name, s32 index)
{
    *font = (TextFont *)g_textMemory->Alloc(sizeof(TextFont), kTextSrc, 0x150);
    if (*font == 0)
        return -1;
    s32 err = g_textRenderer->Open(&(*font)->anim, name);
    if (err != 0) {
        g_textHost->Error("Cannot open font %s.", name);
        if (*font != 0)
            g_textMemory->Free(*font, kTextSrc, 0x16a);
        *font = 0;
        return err;
    }
    TextFont *f = *font;
    f->prev = f;
    f->next = f;
    f->glyphCount = g_textRenderer->GetFrameCount(f->anim);
    if (f->glyphCount > 0x79)
        f->height = g_textRenderer->GetFrameHeight(f->anim, 0x79);
    else if (f->glyphCount > 0x48)
        f->height = g_textRenderer->GetFrameHeight(f->anim, 0x48);
    else if (f->glyphCount > 0x20)
        f->height = g_textRenderer->GetFrameHeight(f->anim, 0x20);
    else
        f->height = 4;
    f->index = index;
    return 0;
}
RE_HOOK(0x00553682, Text_OpenFont);

// @ 0x00553803  Text_CloseFont
void __cdecl Text_CloseFont(TextFont **font)
{
    if (*font == 0)
        return;
    if ((*font)->anim != 0)
        g_textRenderer->Close(&(*font)->anim);
    if (*font != 0)
        g_textMemory->Free(*font, kTextSrc, 0x17c);
    *font = 0;
}
RE_HOOK(0x00553803, Text_CloseFont);

// ^fNN: select font NN of the set (back to the primary first; the primary if NN is not in the set)
static void SelectFont(s32 index)
{
    while (g_textCurFont->index != 0)
        g_textCurFont = g_textCurFont->prev;
    if (index != 0) {
        g_textCurFont = g_textCurFont->next;
        while (g_textCurFont->index != index && g_textCurFont->index != 0)
            g_textCurFont = g_textCurFont->next;
    }
}

// True when the NUL-free run s[from..to] is complete (markup arguments must not hit the end).
static bool MarkupComplete(const char *s, int from, int to)
{
    for (int i = from; i <= to; i++)
        if (s[i] == 0)
            return false;
    return true;
}

// @ 0x0055385e  Text_GetWidth   (TEXT+0x08)
s32 __cdecl Text_GetWidth(TextFont *set, const char *s) { return Text_GetWidthN(set, s, 100000); }
RE_HOOK(0x0055385E, Text_GetWidth);

// @ 0x00553878  Text_GetWidthN   (TEXT+0x10)
// Width of the widest line among the first `len` characters. With no font every glyph is 4 pixels.
// Quirk kept: '\n' only restarts the line width when the line was wider than the maximum so far.
// -0x69 when s == 0.
s32 __cdecl Text_GetWidthN(TextFont *set, const char *s, s32 len)
{
    s32 maxWidth = 0;
    s32 width = 0;
    if (len == 0)
        return 0;
    if (s == 0)
        return -0x69;
    TextFont *font = set;
    if (set == (TextFont *)-1)
        font = g_textDefaultFontSet;
    g_textCurFont = font;
    const bool raw = g_textRawMode != 0;

    for (;;) {
        u8 c = (u8)*s;
        if (c == 0 || len == 0)
            break;
        const char *next = s + 1;
        s32 nextLen = len - 1;
        bool drawGlyph = true; // false: character consumed without width

        if (c == '^' && !raw) {
            if (s[1] == 0) {
                s = next;
                len = nextLen;
                continue;
            }
            char m = s[1];
            if (m == '^') {
                next = s + 2;
                nextLen = len - 2;
            } else if (m == 'f') {
                if (s[2] == 0 || s[3] == 0) {
                    len = 0;
                    continue;
                }
                if (font != 0)
                    SelectFont((s[2] - 0x30) * 10 + s[3] - 0x30);
                next = s + 4;
                nextLen = len - 4;
                drawGlyph = false;
            } else if (m == 'c') {
                if (!MarkupComplete(s, 2, 4)) {
                    len = 0;
                    continue;
                }
                next = s + 5;
                nextLen = len - 5;
                drawGlyph = false;
            } else if (m == 'r') {
                if (!MarkupComplete(s, 2, 9)) {
                    len = 0;
                    continue;
                }
                next = s + 10;
                nextLen = len - 10;
                drawGlyph = false;
            } else if (m == 'l' && font != 0) {
                next = s + 2;
                nextLen = len - 2;
                drawGlyph = false;
            } else {
                goto plain;
            }
        } else {
        plain:
            if (c == '\n') {
                if (maxWidth < width) {
                    maxWidth = width;
                    width = 0;
                }
                drawGlyph = false;
            } else if (c == '\t') {
                width += g_textTabWidth - width % g_textTabWidth;
                drawGlyph = false;
            } else if (c == '\r' || c == 0xfe) {
                drawGlyph = false;
            } else if (font != 0 && g_textForeignFont != 0 && s[1] != 0 &&
                       (Text_IsLeadByte(c, g_textForeignFontType) & 0xff) != 0 &&
                       !(s[-1] == 'l' && s[-2] == '^')) {
                width += g_textForeignGlyphW;
                next = s + 2;
                nextLen = len - 2;
                drawGlyph = false;
            }
        }
        if (drawGlyph) {
            if (font == 0)
                width += 4;
            else if ((s32)c < g_textCurFont->glyphCount)
                width += g_textRenderer->GetFrameWidth(g_textCurFont->anim, (s32)c);
        }
        s = next;
        len = nextLen;
    }
    if (maxWidth < width)
        maxWidth = width;
    return maxWidth;
}
RE_HOOK(0x00553878, Text_GetWidthN);

// @ 0x00553eea  Text_GetHeight   (TEXT+0x0c)
s32 __cdecl Text_GetHeight(TextFont *set, const char *s) { return Text_GetHeightN(set, s, 100000); }
RE_HOOK(0x00553EEA, Text_GetHeight);

// @ 0x00553f04  Text_GetHeightN   (TEXT+0x14)
// Height of the first `len` characters. No font: 6 pixels per line. With a font each line is its
// tallest glyph font height + 1. Quirks kept: "^^" and a raw '^' set the line height outright, and
// blank lines are only counted when text follows them (the result is only updated by non-empty lines).
s32 __cdecl Text_GetHeightN(TextFont *set, const char *s, s32 len)
{
    s32 result = 0;
    if (len == 0)
        return 0;
    if (s == 0)
        return -0x69;
    TextFont *font = set;
    if (set == (TextFont *)-1)
        font = g_textDefaultFontSet;
    g_textCurFont = font;
    const bool raw = g_textRawMode != 0;

    if (font == 0) {
        for (;;) {
            char c = *s++;
            if (c == 0 || len == 0)
                break;
            len--;
            if (c == '\n')
                result += 6;
        }
        return result + 6;
    }

    s32 lineHeight = 0; // tallest glyph of the current line
    s32 done = 0;       // height of the finished lines
    for (;;) {
        u8 c = (u8)*s;
        if (c == 0 || len == 0)
            break;
        const char *next = s + 1;
        s32 nextLen = len - 1;
        enum { kSkip, kSet, kMax } how = kMax; // how the glyph height enters lineHeight

        if (c == '^' && !raw) {
            if (s[1] == 0) {
                s = next;
                len = nextLen;
                continue;
            }
            char m = s[1];
            if (m == '^') {
                next = s + 2;
                nextLen = len - 2;
                how = kSet;
            } else if (m == 'f') {
                if (s[2] == 0 || s[3] == 0) {
                    len = 0;
                    continue;
                }
                SelectFont((s[2] - 0x30) * 10 + s[3] - 0x30);
                next = s + 4;
                nextLen = len - 4;
                how = kSkip;
            } else if (m == 'c') {
                if (!MarkupComplete(s, 2, 4)) {
                    len = 0;
                    continue;
                }
                next = s + 5;
                nextLen = len - 5;
                how = kSkip;
            } else if (m == 'r') {
                if (!MarkupComplete(s, 2, 9)) {
                    len = 0;
                    continue;
                }
                next = s + 10;
                nextLen = len - 10;
                how = kSkip;
            } else if (m == 'l') {
                next = s + 2;
                nextLen = len - 2;
                how = kSkip;
            }
        } else if (c == '^') {
            how = kSet; // raw '^'
        }
        if (how == kMax) {
            if (c == '\n') {
                if (lineHeight == 0) {
                    done += 1 + g_textCurFont->height;
                } else {
                    result = done + 1 + lineHeight;
                    lineHeight = 0;
                    done = result;
                }
                how = kSkip;
            } else if (c == '\r' || c == 0xfe) {
                how = kSkip;
            } else if (g_textForeignFont != 0 && s[1] != 0 &&
                       (Text_IsLeadByte(c, g_textForeignFontType) & 0xff) != 0 &&
                       !(s[-1] == 'l' && s[-2] == '^')) {
                if (lineHeight < g_textForeignGlyphH)
                    lineHeight = g_textForeignGlyphH;
                next = s + 2;
                nextLen = len - 2;
                how = kSkip;
            }
        }
        if (how == kSet)
            lineHeight = g_textCurFont->height;
        else if (how == kMax && lineHeight < g_textCurFont->height)
            lineHeight = g_textCurFont->height;
        s = next;
        len = nextLen;
    }
    if (lineHeight != 0)
        result = done + 1 + lineHeight;
    return result;
}
RE_HOOK(0x00553F04, Text_GetHeightN);

// @ 0x00554ffd  Text_DrawChar   (TEXT+0x20)
// One glyph at (x, y); flags 1 centre, 2 right (about x), 0x10 background fill, 0x80 raw.
// Without a font the built-in 4x5 glyph is drawn into an 8-bit bitmap (only if fully inside clip).
void __cdecl Text_DrawChar(TextFont *set, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 color,
                           u32 bg, u32 flags, char c)
{
    TextFont *font = set;
    if (set == (TextFont *)-1)
        font = g_textDefaultFontSet;
    g_textRawMode = flags & 0x80;
    InsaneRect full = {0, 0, bm->width, bm->height};
    if (clip == 0)
        clip = &full;
    g_textCurFont = font;
    if (font == 0) {
        if (flags & 1)
            x -= 2;
        if (flags & 2)
            x -= 4;
        if (x >= clip->x && x + 4 <= clip->x + clip->w && y >= clip->y && y + 5 <= clip->y + clip->h)
            Text_DrawBuiltinGlyph(bm->bits, x, y, (u8)color, (u8)bg, bm->width, (u8)c);
    } else if (font->glyphCount > (s32)c) {
        s32 w = g_textRenderer->GetFrameWidth(g_textCurFont->anim, (s32)c);
        if (flags & 1)
            x -= w / 2;
        if (flags & 2)
            x -= w;
        if (flags & 0x10)
            Bitmap_FillRect(bm, clip, x, y, w, g_textCurFont->height, bg);
        g_textRenderer->DrawFrame(g_textCurFont->anim, bm, clip, x, y, color, bg, (s32)c, 2, 0);
    }
    g_textRawMode = 0;
}
RE_HOOK(0x00554FFD, Text_DrawChar);

// @ 0x00554350  Text_DrawString   (TEXT+0x18)
// Draws `s` with the font set at (x, y) and returns the y below the text. flags: 1 centre about x, 2 right
// aligned at x, 4 word wrap inside `bounds`, 0x40 centre vertically about y, 0x100 (with 4) do not clamp y,
// 0x10 fill the glyph background, 0x80 raw. bounds == 0: the whole bitmap. Lines are drawn by Text_DrawLine;
// ^fNN changes g_textCurFont and the following lines keep that font.
// Quirks kept: without word wrap the left-aligned branch draws a line even when y is below the bounds, the
// other two skip the draw; with word wrap at most 1500 lines are kept (later text is dropped).
s32 __cdecl Text_DrawString(TextFont *set, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 color, u32 bg,
                            u32 flags, InsaneRect *bounds, const char *s)
{
    enum { kMaxLines = 1500 };
    TextFont *font = set;
    u32 curColor = color; // ^cNNN / ^rRRGGBBAA change it for the rest of the text
    InsaneRect fullClip;
    InsaneRect fullBounds;
    s32 starts[kMaxLines + 1]; // first character of each wrapped line
    s32 lens[kMaxLines];
    s32 widths[kMaxLines];
    s32 heights[kMaxLines];

    if (s == 0)
        return y;
    g_textRawMode = flags & 0x80;
    if (font == (TextFont *)-1)
        font = g_textDefaultFontSet;
    const s32 slen = (s32)strlen(s);
    if (clip == 0) {
        fullClip = (InsaneRect){0, 0, bm->width, bm->height};
        clip = &fullClip;
    }
    if (bounds == 0) {
        fullBounds = (InsaneRect){0, 0, bm->width, bm->height};
        bounds = &fullBounds;
    }
    g_textCurFont = font;
    const s32 boundsRight = bounds->x + bounds->w;
    const s32 boundsBottom = bounds->y + bounds->h;

    if (flags & TEXT_WRAP) {
        const s32 maxWidth = bounds->w;
        s32 lineWidth = 0; // width of the line being built
        s32 count = 0;
        s32 pos = -1; // the separator that ended the previous word
        starts[0] = 0;
        while (pos < slen) {
            // the separator run (blanks and 0xfe) and the word after it
            s32 wordStart = pos + 1;
            while (s[wordStart] == ' ' || (u8)s[wordStart] == 0xfe)
                wordStart++;
            const s32 gapWidth = pos >= 0 ? Text_GetWidthN(g_textCurFont, s + pos, wordStart - pos) : 0;
            s32 wordEnd = wordStart;
            while (!(s[wordEnd] == ' ' || (u8)s[wordEnd] == 0xfe || s[wordEnd] == 0 || s[wordEnd] == '\n' ||
                     wordEnd >= slen))
                wordEnd++;
            const s32 wordWidth = wordEnd > wordStart ? Text_GetWidthN(g_textCurFont, s + wordStart, wordEnd - wordStart) : 0;
            if (lineWidth + gapWidth + wordWidth > maxWidth && lineWidth != 0) {
                if (count < kMaxLines) {
                    widths[count] = lineWidth;
                    lens[count] = pos - starts[count];
                    count++;
                }
                lineWidth = wordWidth;
                starts[count] = wordStart;
            } else {
                lineWidth += gapWidth + wordWidth;
            }
            pos = wordEnd;
            if (!(s[pos] == ' ' || (u8)s[pos] == 0xfe)) {
                // NUL or '\n': the line ends here
                if (count < kMaxLines) {
                    widths[count] = lineWidth;
                    lens[count] = pos - starts[count];
                    count++;
                    starts[count] = pos + 1;
                }
                lineWidth = 0;
            }
        }
        if (lineWidth != 0 && count < kMaxLines) {
            widths[count] = lineWidth;
            lens[count] = pos - starts[count];
            count++;
        }

        // line heights (a blank line, except the last, counts as one blank glyph line)
        g_textCurFont = font;
        s32 total = 0;
        s32 widest = 0;
        for (s32 i = 0; i < count; i++) {
            if (widths[i] > widest)
                widest = widths[i];
            heights[i] = Text_GetHeightN(g_textCurFont, s + starts[i], lens[i]);
            if (heights[i] == 0 && i < count - 1)
                heights[i] = Text_GetHeightN(g_textCurFont, (const char *)RE_ADDR(0x0063A3AC) /* " " */, 1);
            total += heights[i];
        }
        // the original reads heights[count - 1] (count >= 1 always); half of the last line is counted
        total += (count > 0 ? heights[count - 1] : 0) / 2;
        if (flags & TEXT_VCENTER)
            y -= total / 2;
        if ((flags & 0x104) != 0x104) {
            if (y + total > boundsBottom)
                y = boundsBottom - total;
            if (y < bounds->y)
                y = bounds->y;
        }
        g_textCurFont = font;
        if (flags & TEXT_CENTER) {
            const s32 half = widest / 2;
            if (x + half > boundsRight)
                x = boundsRight - half;
            if (x - half < bounds->x)
                x = bounds->x + half;
            for (s32 i = 0; i < count; i++) {
                if (y <= boundsBottom)
                    Text_DrawLine(g_textCurFont, bm, clip, x - widths[i] / 2, y, flags, color, bg, &curColor,
                                  s + starts[i], lens[i]);
                y += heights[i];
            }
        } else if (flags & TEXT_RIGHT) {
            if (x > boundsRight)
                x = boundsRight;
            if (x - widest < bounds->x)
                x = bounds->x + widest;
            for (s32 i = 0; i < count; i++) {
                if (y <= boundsBottom)
                    Text_DrawLine(g_textCurFont, bm, clip, x - widths[i], y, flags, color, bg, &curColor,
                                  s + starts[i], lens[i]);
                y += heights[i];
            }
        } else {
            if (x + widest > boundsRight)
                x = boundsRight - widest;
            if (x < bounds->x)
                x = bounds->x;
            for (s32 i = 0; i < count; i++) {
                if (y <= boundsBottom)
                    Text_DrawLine(g_textCurFont, bm, clip, x, y, flags, color, bg, &curColor, s + starts[i],
                                  lens[i]);
                y += heights[i];
            }
        }
    } else {
        if (flags & TEXT_VCENTER)
            y -= Text_GetHeightN(font, s, slen) / 2;
        s32 start = 0;
        for (s32 i = 0; i <= slen; i++) {
            if (s[i] != '\n' && s[i] != 0)
                continue;
            if (flags & TEXT_CENTER) {
                const s32 width = Text_GetWidthN(font, s + start, i - start);
                if (y <= boundsBottom)
                    Text_DrawLine(font, bm, clip, x - width / 2, y, flags, color, bg, &curColor, s + start,
                                  i - start);
                y += Text_GetHeightN(font, s + start, i - start);
            } else if (flags & TEXT_RIGHT) {
                const s32 width = Text_GetWidthN(font, s + start, i - start);
                if (y <= boundsBottom)
                    Text_DrawLine(font, bm, clip, x - width, y, flags, color, bg, &curColor, s + start, i - start);
                y += Text_GetHeightN(font, s + start, i - start);
            } else {
                Text_DrawLine(font, bm, clip, x, y, flags, color, bg, &curColor, s + start, i - start);
                if (y <= boundsBottom)
                    y += Text_GetHeightN(font, s + start, i - start);
            }
            font = g_textCurFont;
            start = i + 1;
        }
    }
    g_textRawMode = 0;
    return y;
}
RE_HOOK(0x00554350, Text_DrawString);

// @ 0x00555230  Text_DrawLine
// One line (no '\n'): `len` characters of `s` at (x, y); returns the tallest font used + 1. *curColor is
// the current colour (^cNNN: palette index 0..255, else `color`; ^rRRGGBBAA: hex read by sscanf and byte
// swapped). A glyph is drawn when its frame is not above/below the bitmap (bm->height as s16 is the only
// bound; `clip` goes to the renderer), x advances by the frame width even when it was not drawn.
// Quirks kept: ^r writes a NUL into the string while it parses; the colour argument of the foreign glyph
// blit is the pointer curColor; ^cNNN with non-digits gives a negative or large palette index.
s32 __cdecl Text_DrawLine(TextFont *set, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 flags, u32 color,
                          u32 bg, u32 *curColor, const char *s, s32 len)
{
    const s32 startX = x;
    g_textCurFont = set;
    if (set == 0) {
        Text_DrawLineBuiltin(bm, clip, x, y, curColor, bg, s, len);
        return 6;
    }
    s32 lineHeight = g_textCurFont->height;
    for (;;) {
        const u8 c = (u8)*s++;
        if (c == 0)
            break;
        if (len-- <= 0)
            break;
        if (c == '^' && g_textRawMode != 0)
            goto draw;
        if (c == '^') {
            const char m = *s;
            if (m == 0)
                continue;
            if (m == '^') { // "^^": a literal '^'
                s++;
                len--;
                goto draw;
            }
            if (m == 'f') { // ^fNN
                len -= 3;
                if (s[1] == 0) {
                    s += 1;
                    continue;
                }
                if (s[2] == 0) {
                    s += 2;
                    continue;
                }
                const s32 index = (s[1] - 0x30) * 10 + s[2] - 0x30;
                s += 3;
                SelectFont(index);
                if (lineHeight < g_textCurFont->height)
                    lineHeight = g_textCurFont->height;
                continue;
            }
            if (m == 'c') { // ^cNNN
                len -= 4;
                if (s[1] == 0) {
                    s += 1;
                    continue;
                }
                if (s[2] == 0) {
                    s += 2;
                    continue;
                }
                if (s[3] == 0) {
                    s += 3;
                    continue;
                }
                const s32 index = (s[1] - 0x30) * 100 + (s[2] - 0x30) * 10 + s[3] - 0x30;
                *curColor = index < 0x100 ? (u32)index : color;
                s += 4;
                continue;
            }
            if (m == 'r') { // ^rRRGGBBAA
                len -= 9;
                bool complete = true;
                for (s32 k = 1; k <= 8; k++) {
                    if (s[k] == 0) {
                        s += k;
                        complete = false;
                        break;
                    }
                }
                if (!complete)
                    continue;
                char *text = (char *)s;
                const char saved = text[9];
                text[9] = 0;
                Text_Sscanf(text + 1, "%lx", curColor);
                const u32 v = *curColor;
                *curColor = (v << 24) | ((v & 0xff00) << 8) | ((v >> 8) & 0xff00) | (v >> 24);
                text[9] = saved;
                s += 9;
                continue;
            }
            if (m == 'l') { // ^l: the next double-byte pair is not read as one glyph
                s++;
                len--;
                continue;
            }
        }
        if (c == 0x0d || c == 0xfe)
            continue;
        if (c == 9) {
            x += g_textTabWidth - (x - startX) % g_textTabWidth;
            continue;
        }
        if (g_textForeignFont != 0 && *s != 0 && Text_IsLeadByte(c, g_textForeignFontType) != 0 &&
            !(s[-2] == 'l' && s[-3] == '^')) {
            len--;
            const u8 second = (u8)*s++;
            Text_BlitForeignGlyph(g_textForeignFont, g_textForeignFontType, bm, clip, x, y, curColor, bg, flags, c,
                                  second);
            x += g_textForeignGlyphW;
            continue;
        }
    draw:
        if (g_textCurFont->glyphCount <= (s32)c)
            continue;
        const s16 glyphW = (s16)g_textRenderer->GetFrameWidth(g_textCurFont->anim, (s32)c);
        const s16 glyphH = (s16)g_textRenderer->GetFrameHeight(g_textCurFont->anim, (s32)c);
        if (y + glyphH > 0 && y < (s16)bm->height) {
            if (flags & 0x10)
                Bitmap_FillRect(bm, clip, x, y, glyphW, g_textCurFont->height, bg);
            g_textRenderer->DrawFrame(g_textCurFont->anim, bm, clip, x, y, *curColor, bg, (s32)c, 2,
                                      (uintptr_t)(s - 1));
        }
        x += glyphW;
    }
    return lineHeight + 1;
}
RE_HOOK(0x00555230, Text_DrawLine);

// @ 0x0055587d  Text_DrawLineBuiltin
// Text_DrawLine for a set of 0 fonts: the built-in 4x5 glyphs (8-bit bitmaps, 4 pixels per character).
// Characters left of the clip are skipped, the line ends at the first one that does not fit. ^cNNN and ^rRRGGBBAA
// are skipped without changing the colour, ^fNN too (always 3 characters when the two digits are there), and
// ^l is not known (it prints '^' then 'l'). Quirk kept: the skip of characters left of the clip does not stop
// at the end of the string.
void __cdecl Text_DrawLineBuiltin(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 *color, u32 bg,
                                  const char *s, s32 len)
{
    const s32 startX = x;
    InsaneRect full;
    if (clip == 0) {
        full = (InsaneRect){0, 0, bm->width, bm->height};
        clip = &full;
    }
    if (y + 5 >= clip->y + clip->h)
        return;
    while (x < clip->x) {
        s++;
        len--;
        x += 4;
    }
    for (;;) {
        const u8 c = (u8)*s++;
        if (c == 0)
            return;
        if (len-- <= 0)
            return;
        if (c == '^' && g_textRawMode != 0)
            goto draw;
        if (c == '^') {
            const char m = *s;
            if (m == 0)
                continue;
            if (m == '^') {
                s++;
                len--;
                goto draw;
            }
            if (m == 'f') {
                len -= 3;
                s += s[1] == 0 ? 1 : s[2] == 0 ? 2 : 3;
                continue;
            }
            if (m == 'c') {
                len -= 4;
                s += s[1] == 0 ? 1 : s[2] == 0 ? 2 : s[3] == 0 ? 3 : 4;
                continue;
            }
            if (m == 'r') {
                len -= 9;
                s32 k = 1;
                while (k <= 8 && s[k] != 0)
                    k++;
                s += k <= 8 ? k : 9;
                continue;
            }
        }
        if (c == 9) {
            x += g_textTabWidth - (x - startX) % g_textTabWidth;
            continue;
        }
        if (c == 0x0d || c == 0xfe)
            continue;
    draw:
        if (x + 4 > clip->x + clip->w || c > 0x7e)
            return;
        x += Text_DrawBuiltinGlyph(bm->bits, x, y, (u8)*color, (u8)bg, bm->width, c);
    }
}
RE_HOOK(0x0055587D, Text_DrawLineBuiltin);

// @ 0x005551ca  Text_DrawStringF   (TEXT+0x1c): vsprintf into a 516-byte buffer, then DrawString.
// Returns y unchanged when fmt == 0.
s32 __cdecl Text_DrawStringF(TextFont *set, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 color,
                             u32 bg, u32 flags, InsaneRect *bounds, const char *fmt, ...)
{
    if (fmt == 0)
        return y;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_textFormatBuf, 516, fmt, ap); // the original vsprintf is unbounded
    va_end(ap);
    return Text_DrawString(set, bm, clip, x, y, color, bg, flags, bounds, g_textFormatBuf);
}
RE_HOOK(0x005551CA, Text_DrawStringF);

// @ 0x00555c00  Text_DrawBuiltinGlyph: 1-bpp glyph into an 8-bit bitmap. The glyph record is
// {u8 width, u8 height, 2 unused, rows...}; bits are MSB first and run on across rows. Returns the
// width (0 when the character has no glyph).
u8 __cdecl Text_DrawBuiltinGlyph(u8 *bits, s32 x, s32 y, u8 fg, u8 bg, s32 pitch, u8 c)
{
    s32 offset = g_textBuiltinOffsets[c];
    if (offset == 0)
        return 0;
    const u8 *glyph = g_textBuiltinFont + offset;
    u8 width = glyph[0];
    u32 height = glyph[1];
    const u8 *src = glyph + 4;
    u8 bitMask = 0x80;
    u8 data = *src++;
    s32 rowOffset = y * pitch;
    for (u32 row = 0; row < height; row++) {
        u8 *dst = bits + x + rowOffset;
        rowOffset += pitch;
        for (u32 col = 0; col < width; col++) {
            *dst++ = (data & bitMask) != 0 ? fg : bg;
            bitMask >>= 1;
            if (bitMask == 0) {
                data = *src++;
                bitMask = 0x80;
            }
        }
    }
    return width;
}
RE_HOOK(0x00555C00, Text_DrawBuiltinGlyph);

// @ 0x00555d50  Text_LoadForeignFont: double-byte font file through RESOURCE. type 0: 16x16,
// 1: width = header byte 2 + 1, height = header byte 3, 2: 17x15. 0 when no name / type < 0.
s32 __cdecl Text_LoadForeignFont(const char *fileName, s32 type, void **data, s32 *width, s32 *height,
                                 ResourceVtbl *res)
{
    if (fileName == 0 || *fileName == 0 || type < 0)
        return 0;
    g_textForeignRes = res;
    if (*data != 0)
        g_textForeignRes->Free(data);
    s32 err = g_textForeignRes->Load(data, 0, fileName);
    if (err == 0) {
        if (type == 0) {
            *width = 0x10;
            *height = 0x10;
        }
        if (type == 1) {
            const u8 *header = (const u8 *)*data;
            *width = header[2] + 1;
            *height = header[3];
        }
        if (type == 2) {
            *width = 0x11;
            *height = 0xf;
        }
        g_textForeignWidthCopy = *width;
        g_textForeignHeightCopy = *height;
    }
    return err;
}
RE_HOOK(0x00555D50, Text_LoadForeignFont);

// @ 0x00555e23  Text_FreeForeignFont
void __cdecl Text_FreeForeignFont(void **data)
{
    if (*data != 0)
        g_textForeignRes->Free(data);
}
RE_HOOK(0x00555E23, Text_FreeForeignFont);

RE_VAR_DATA(0x00639BD0, 0x10, LecModule, g_textModule,
{
    (void*)Text_Register, (void*)Text_Unregister, (void*)Text_Startup, (void*)Text_Shutdown,
});

RE_VAR_DATA(0x00639BE0, 0x24, TextVtbl, g_textVtbl,
{
    (void*)Text_OpenFontSet, (void*)Text_CloseFontSet, (void*)Text_GetWidth, (void*)Text_GetHeight,
    (void*)Text_GetWidthN, (void*)Text_GetHeightN, (void*)Text_DrawString, (void*)Text_DrawStringF,
    (void*)Text_DrawChar,
});
