// Libs/insane/source/image/ (Bitmap library continued): clipped copies that mirror, flip or rotate
// a source bitmap into a destination of the same pixel size (graphic import, TGA orientation).
// The "Image*" names come from the first annotation pass; they are really Bitmap_Blit* helpers.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"
#include "Fett/source/fett.h"

RE_FUNC(0x0052F592, s32, __cdecl, Bitmap_ConvertPixels,
        (const u8 *src, InsaneBitmap *srcBm, s32 count, u32 *palette, u8 *dst, InsaneBitmap *dstBm, const void *lookup));

// Copies one pixel of bpp bytes (bpp is 1..4; the original has a loop per size).
static inline void CopyPixel(u8 *d, const u8 *s, s32 bpp)
{
    switch (bpp) {
    case 1: *d = *s; break;
    case 2: memcpy(d, s, 2); break;
    case 3: memcpy(d, s, 3); break;
    case 4: memcpy(d, s, 4); break;
    }
}

// 00532eff: copy src into dst at (x, y), clipped to clip (or dst), each row mirrored left to right.
// Does nothing unless both bitmaps have the same bytes per pixel (bpp 1..4).
void __cdecl Bitmap_ImageConvert(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src)
{
    InsaneRect whole;
    if (clip == 0) {
        whole.x = 0;
        whole.y = 0;
        whole.w = dst->width;
        whole.h = dst->height;
        clip = &whole;
    }
    s32 skipX = 0, skipY = 0;
    s32 w = src->width, h = src->height;
    s32 d = clip->x - x;
    if (d > 0) {
        w -= d;
        x += d;
        skipX = d;
    }
    d = clip->y - y;
    if (d > 0) {
        h -= d;
        y += d;
        skipY = d;
    }
    if (x + w > clip->x + clip->w)
        w = clip->x + clip->w - x;
    if (y + h > clip->y + clip->h)
        h = clip->y + clip->h - y;
    if (w > 0 && h > 0 && src->bytesPerPixel == dst->bytesPerPixel) {
        s32 bpp = dst->bytesPerPixel;
        s32 dstAdv = dst->pitch - w * bpp;
        s32 srcAdv = src->pitch + w * bpp;
        u8 *dp = dst->bits + dst->pitch * y + x * bpp;
        u8 *sp = src->bits + src->pitch * skipY + (skipX - 1 + w) * bpp;
        if (bpp >= 1 && bpp <= 4) {
            for (s32 r = h; r != 0; r--) {
                for (s32 c = w; c != 0; c--) {
                    CopyPixel(dp, sp, bpp);
                    dp += bpp;
                    sp -= bpp;
                }
                dp += dstAdv;
                sp += srcAdv;
            }
        }
    }
}
RE_HOOK(0x00532EFF, Bitmap_ImageConvert);

// 00532b90: copy src rotated by 90 degrees (src columns become dst rows) into dst at (x, y),
// clipped like the others. The skip counters are only partly maintained by the original (x clipping
// at the left does not advance the source): kept.
void __cdecl Bitmap_ImageScale(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src)
{
    InsaneRect whole;
    if (clip == 0) {
        whole.x = 0;
        whole.y = 0;
        whole.w = dst->width;
        whole.h = dst->height;
        clip = &whole;
    }
    s32 skipA = 0, skipB = 0;
    s32 w = src->height, h = src->width;
    s32 d = clip->x - x;
    if (d > 0) {
        x += d;
        w -= d;
    }
    d = clip->y - y;
    if (d > 0) {
        y += d;
        h -= d;
        skipA = d;
    }
    d = (x + w - clip->x) - clip->w;
    if (d > 0) {
        w -= d;
        skipB = d;
    }
    d = (y + h - clip->y) - clip->h;
    if (d > 0)
        h -= d;
    if (w > 0 && h > 0 && src->bytesPerPixel == dst->bytesPerPixel) {
        s32 bpp = dst->bytesPerPixel;
        s32 dstAdv = dst->pitch - w * bpp;
        s32 srcPitch = src->pitch;
        u8 *dp = dst->bits + dst->pitch * y + x * bpp;
        u8 *sp = src->bits + srcPitch * (skipB - 1 + w) + skipA * src->bytesPerPixel;
        if (bpp >= 1 && bpp <= 4) {
            for (s32 r = h; r != 0; r--) {
                u8 *rowStart = sp;
                for (s32 c = w; c != 0; c--) {
                    CopyPixel(dp, sp, bpp);
                    dp += bpp;
                    sp -= srcPitch;
                }
                dp += dstAdv;
                sp = rowStart + bpp;
            }
        }
    }
}
RE_HOOK(0x00532B90, Bitmap_ImageScale);

// 00533267: copy src into dst at (x, y), clipped, rows flipped top to bottom, converting every row
// through Bitmap_ConvertPixels (so the formats may differ; palette is for indexed sources).
void __cdecl Bitmap_ImageConvertToFormat(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src,
                                         u32 *palette)
{
    InsaneRect whole;
    if (clip == 0) {
        whole.x = 0;
        whole.y = 0;
        whole.w = dst->width;
        whole.h = dst->height;
        clip = &whole;
    }
    s32 skipX = 0, skipY = 0;
    s32 w = src->width, h = src->height;
    s32 d = clip->x - x;
    if (d > 0) {
        w -= d;
        x += d;
        skipX = d;
    }
    d = clip->y - y;
    if (d > 0) {
        h -= d;
        y += d;
        skipY = d;
    }
    if (x + w > clip->x + clip->w)
        w = clip->x + clip->w - x;
    if (y + h > clip->y + clip->h)
        h = clip->y + clip->h - y;
    if (w > 0 && h > 0) {
        s32 dstPitch = dst->pitch;
        s32 srcPitch = src->pitch;
        u8 *dp = dst->bits + dstPitch * y + x * dst->bytesPerPixel;
        u8 *sp = src->bits + srcPitch * (skipY + h - 1) + skipX * src->bytesPerPixel;
        for (s32 r = h; r > 0; r--) {
            Bitmap_ConvertPixels(sp, src, w, palette, dp, dst, 0);
            dp += dstPitch;
            sp -= srcPitch;
        }
    }
}
RE_HOOK(0x00533267, Bitmap_ImageConvertToFormat);
