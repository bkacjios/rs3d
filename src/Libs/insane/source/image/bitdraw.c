// Libs/insane/source/image/ (Bitmap library continued): clipped fills and spans.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// `color` is passed as a full dword on the stack; for non-indexed bitmaps the RGBA bytes are read
// from that stack slot (Bitmap_PackFromRGBA takes a pointer), so the parameters are u32.
#include <string.h>

#include "re/hook.h"
#include "insane/core.h"
#include "fett/fett.h"

RE_FUNC(0x0053000E, s32, __cdecl, Bitmap_PackFromRGBA, (u8 * dst, InsaneBitmap *bm, s32 count, u32 *palette, const u8 *rgba));
RE_FUNC(0x00533AE0, void, __cdecl, Bitmap_FillSpan, (u8 * dst, InsaneBitmap *bm, s32 count, const u8 *pixel));

// 00531bee: horizontal span clipped to clip (or the bitmap when clip is 0).
void __cdecl Bitmap_HLine(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 len, u32 color)
{
    s32 lastRow;
    u8 pixel[20];
    if (clip == 0) {
        if (x < 0) {
            len += x;
            x = 0;
        }
        if (len < 1)
            return;
        if (bm->width < x + len)
            len = bm->width - x;
        if (y < 0)
            return;
        lastRow = bm->height - 1;
    } else {
        if (x < clip->x) {
            len += x - clip->x;
            x = clip->x;
        }
        if (len < 1)
            return;
        if (clip->x + clip->w < x + len)
            len = clip->x + clip->w - x;
        if (y < clip->y)
            return;
        lastRow = clip->y - 1 + clip->h;
    }
    if (y <= lastRow && len > 0) {
        if (bm->kind == 0)
            pixel[0] = (u8)color;
        else
            Bitmap_PackFromRGBA(pixel, bm, 1, 0, (u8 *)&color);
        Bitmap_FillSpan(bm->bits + x * bm->bytesPerPixel + bm->pitch * y, bm, len, pixel);
    }
}
RE_HOOK(0x00531BEE, Bitmap_HLine);

// 00531d2c: vertical span, same clipping rules.
void __cdecl Bitmap_VLine(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 len, u32 color)
{
    s32 lastCol;
    u32 pixel;
    s32 pitch = bm->pitch;
    if (clip == 0) {
        if (y < 0) {
            len += y;
            y = 0;
        }
        if (len < 1)
            return;
        if (bm->height < y + len)
            len = bm->height - y;
        if (x < 0)
            return;
        lastCol = bm->width - 1;
    } else {
        if (y < clip->y) {
            len += y - clip->y;
            y = clip->y;
        }
        if (len < 1)
            return;
        if (clip->y + clip->h < y + len)
            len = clip->y + clip->h - y;
        if (x < clip->x)
            return;
        lastCol = clip->x - 1 + clip->w;
    }
    if (x <= lastCol && len > 0) {
        if (bm->kind == 0)
            pixel = (u8)color;
        else
            Bitmap_PackFromRGBA((u8 *)&pixel, bm, 1, 0, (u8 *)&color);
        u8 *p;
        switch (bm->bytesPerPixel) {
        case 1:
            p = bm->bits + x + pitch * y;
            for (; len != 0; len--, p += pitch)
                *p = (u8)pixel;
            break;
        case 2:
            p = bm->bits + x * 2 + pitch * y;
            for (; len != 0; len--, p += pitch)
                memcpy(p, &pixel, 2);
            break;
        case 3:
            p = bm->bits + x * 3 + pitch * y;
            for (; len != 0; len--, p += pitch)
                memcpy(p, &pixel, 3);
            break;
        case 4:
            p = bm->bits + x * 4 + pitch * y;
            for (; len != 0; len--, p += pitch)
                memcpy(p, &pixel, 4);
            break;
        }
    }
}
RE_HOOK(0x00531D2C, Bitmap_VLine);

// 00530830: filled rectangle, clipped to clip (or the bitmap).
void __cdecl Bitmap_FillRect(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color)
{
    u8 pixel[20];
    if (clip == 0) {
        if (y < 0) {
            h += y;
            y = 0;
        }
        if (bm->height < y + h)
            h = bm->height - y;
        if (x < 0) {
            w += x;
            x = 0;
        }
        if (bm->width < x + w)
            w = bm->width - x;
    } else {
        if (y < clip->y) {
            h += y - clip->y;
            y = clip->y;
        }
        if (clip->y + clip->h < y + h)
            h = clip->y + clip->h - y;
        if (x < clip->x) {
            w += x - clip->x;
            x = clip->x;
        }
        if (clip->x + clip->w < x + w)
            w = clip->x + clip->w - x;
    }
    if (w > 0 && h > 0) {
        if (bm->kind == 0)
            pixel[0] = (u8)color;
        else
            Bitmap_PackFromRGBA(pixel, bm, 1, 0, (u8 *)&color);
        u8 *row = bm->bits + x * bm->bytesPerPixel + bm->pitch * y;
        for (s32 n = h; n > 0; n--) {
            Bitmap_FillSpan(row, bm, w, pixel);
            row += bm->pitch;
        }
    }
}
RE_HOOK(0x00530830, Bitmap_FillRect);
