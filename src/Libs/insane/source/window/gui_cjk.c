// Libs/insane/source/window/gui_cjk.c: double-byte (Japanese / Korean / Chinese) code page helpers of the GUI
// text drawing. Dead in the English game but still reachable. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Libs/insane/source/window/window.h"

// 00556531: Shift-JIS code to a linear glyph row.
s32 __cdecl Gui_SjisToIndex(u32 code)
{
    u32 row;
    if (code >= 0xE000)
        row = (code & 0x1F00) * 2 + 0x5F00;
    else
        row = (code & 0x7F00) * 2 + 0x1F00;
    u32 lo = code & 0xFF;
    if (lo < 0x1F)
        row += lo + 0xE1;
    else if (lo >= 0x9F)
        row += lo + 0x82;
    else if (lo < 0x7F)
        row += lo - 0x1F;
    else
        row += lo - 0x20;
    return (s32)row;
}
RE_HOOK(0x00556531, Gui_SjisToIndex);

// 00556335: is `b` a lead byte of the code page `mode` (0 Shift-JIS, 1 Korean, 2 Chinese Big5); else 0.
s32 __cdecl Gui_IsLeadByte(u8 b, s32 mode)
{
    if (mode == 0)
        return (b >= 0x80 && b <= 0x9F) || (b >= 0xE0 && b <= 0xFC);
    if (mode == 1)
        return b >= 0xB0 && b <= 0xD0;
    if (mode == 2)
        return b >= 0xA0;
    return 0;
}
RE_HOOK(0x00556335, Gui_IsLeadByte);

// 005565dc: second stage of the Shift-JIS glyph index (JIS row layout inside the font file).
s32 __cdecl Gui_JisRowOffset(u32 x)
{
    u32 r;
    if (x < 0x2000) {
        x %= 0x1000;
        r = (x >> 3) & 0xFFE0;
    } else if (x < 0x3000) {
        u32 adj = 0;
        if (x >= 0x2800 && ((x >> 5) & 3) != 0)
            adj = 0x100;
        u32 hi = (x >> 3) & 0x3E0;
        u32 lo = x & 0x7F;
        if (lo < 0x40)
            lo = 0;
        else if (lo < 0x60)
            lo = 0x200;
        else
            lo = 0x100;
        r = hi + lo - adj;
    } else {
        u32 t = x & 0x60;
        if (t != 0) {
            u32 c = (((x - 0x3000) & 0xF000) >> 4) * 6 + 0x400;
            t = c + ((t - 0x20) << 4);
        }
        r = t + ((x >> 3) & 0x1E0);
        if (r >= 0x2000)
            r -= 0x400;
    }
    return (s32)(r + (x & 0x1F));
}
RE_HOOK(0x005565DC, Gui_JisRowOffset);

// 005563f5: byte offset of a glyph in the foreign font file for the character (a, b) in code page `mode`.
s32 __cdecl Gui_GlyphOffset(s32 mode, u32 a, u32 b)
{
    s32 r = 0;
    if (mode == 0) {
        if ((a & 0xFF) == 0xFD)
            a &= ~0xFFu;
        u32 code = ((a & 0xFF) << 8) | (b & 0xFF);
        r = Gui_SjisToIndex(code);
        r = Gui_JisRowOffset(r) << 5;
    } else if (mode == 1) {
        r = ((s32)(a & 0xFF) - 0xB0) * 0x5E + (s32)(b & 0xFF) - 0xA1;
        s32 rowBytes = (RE_GLOBAL(0x0063A3B4, s32) + 7) >> 3;
        r = r * (rowBytes * RE_GLOBAL(0x0063A3B8, s32)) + 4;
    } else if (mode == 2) {
        u32 code = ((a & 0xFF) << 8) | (b & 0xFF);
        r = (s32)(code - 0xA440);
        if ((b & 0xFF) >= 0x40 && (b & 0xFF) <= 0x7E)
            r = (s32)(code - 0xA440);
        else if ((b & 0xFF) >= 0xA1 && (b & 0xFF) <= 0xFE)
            r = (s32)(code - 0xA462);
    }
    return r;
}
RE_HOOK(0x005563F5, Gui_GlyphOffset);

// 00555e40 (guess name; was Gui_Fn555e40, called by Text_DrawLine 00555230): draws one glyph of the foreign (double-byte)
// font straight into the pixels of an 8 bit bitmap. `fontData` + the offset of the character (c1, c2) in code page `mode`
// is its bitmap: one 16 bit word per row, the leftmost pixel is bit 0x80, then 0x40 .. 0x01, then 0x8000 .. 0x100 (16
// pixels wide whatever the glyph width in 0063a3b4 is). `color` points at the foreground colour byte. flags 0x10 fills the
// (width + 1) x (height + 1) box with `bg` first, flags 0x20 writes colour 0 to the pixel right of every set pixel (a
// shadow; the next set pixel covers it). With a clip rectangle nothing is drawn unless the whole box is inside it; without
// one the box must be inside the bitmap (x + width + 1 <= bitmap width, compared unsigned). The glyph size is 0063a3b4 x 0063a3b8.
void __cdecl Gui_BlitForeignGlyph(const u8 *fontData, s32 mode, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, const u8 *color,
                                  s32 bg, u32 flags, u8 c1, u8 c2)
{
    s32 glyphW = RE_GLOBAL(0x0063A3B4, s32), glyphH = RE_GLOBAL(0x0063A3B8, s32);
    s32 offset = Gui_GlyphOffset(mode, c1, c2);
    if (clip != 0) {
        if (x < clip->x || x + glyphW + 1 > clip->x + clip->w || y < clip->y || y + glyphH + 1 > clip->y + clip->h)
            return;
    } else {
        if (x < 0 || (u32)(x + glyphW + 1) > (u32)bm->width || y < 0 || (u32)(y + glyphH + 1) > (u32)bm->height)
            return;
    }
    const s16 *src = (const s16 *)(fontData + offset);
    u8 *dst = bm->bits + y * bm->width + x;
    if (flags & 0x10)
        Bitmap_FillRect(bm, clip, x, y, glyphW + 1, glyphH + 1, bg);
    static const s32 bit[16] = {0x80, 0x40, 0x20, 0x10, 8, 4, 2, 1, 0x8000, 0x4000, 0x2000, 0x1000, 0x800, 0x400, 0x200, 0x100};
    for (s32 row = 0; row < glyphH; row++) {
        s32 bits = *src;
        for (s32 i = 0; i < 16; i++) {
            if (bits & bit[i]) {
                dst[i] = *color;
                if (flags & 0x20)
                    dst[i + 1] = 0;
            }
        }
        dst += bm->width;
        src++;
    }
}
RE_HOOK(0x00555E40, Gui_BlitForeignGlyph);
