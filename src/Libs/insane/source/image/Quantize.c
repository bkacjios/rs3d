// Libs/insane/source/image/ (range 0x532640..0x532b90): area-averaging resample of an 8 bit image
// with nearest palette colour matching, used by the Fett graphic import (O_graph.c).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"
#include "Fett/source/fett.h"

// 0050163c: palette lookup used by the resampler. With the colour box table (0x6a5f60) loaded it
// returns the index of the box holding (r, g, b); otherwise it calls 0051c400, which in turn calls this
// function again (the original recurses without end when no table is loaded).
RE_FUNC(0x0051CA71, u8, __cdecl, Pal_LookupBoxTable, (void *tab, s32 count, u8 r, u8 g, u8 b));
RE_FUNC(0x0051C400, s32, __cdecl, Pal_FindNearestColorFwd, (void *pal, s32 first, s32 count, s32 r, s32 g, s32 b));
RE_VAR(0x006A5F60, void *, g_boxTable);
RE_VAR_DEF(0x006A5F60, 0x4, void *, g_boxTable);

s32 __cdecl Pal_NearestOrBox(void *pal, s32 first, s32 count, s32 r, s32 g, s32 b)
{
    if (g_boxTable != 0)
        return Pal_LookupBoxTable(g_boxTable, 0x100, (u8)r, (u8)g, (u8)b);
    return Pal_FindNearestColorFwd(pal, first, count, r, g, b);
}
RE_HOOK(0x0050163C, Pal_NearestOrBox);

// 005328ec: accumulates the palette colours of the source pixels covering the fixed point (12 bit
// fraction) span [x0, x1) of one source row into sums[0..2] (R, G, B) and *total. The partial
// first and last pixels are weighted by the coverage times `weight`; whole pixels in between are
// weighted 0x1000 (the original ignores `weight` there). `unused` and `flag` are never read.
void __cdecl Bitmap_QuantizeRow(s32 *sumR, s32 *sumG, s32 *sumB, s32 *total, s32 *unused, const u8 *src,
                                const u8 *palette, s32 x0, s32 x1, s32 weight, u8 flag)
{
    s32 x = x0 & 0xfffff000;
    if (x < x0) {
        const u8 *e = palette + (u32)*src++ * 4;
        s32 w = (weight * (x - x0 + 0x1000)) >> 12;
        *sumR += e[0] * w;
        *sumG += e[1] * w;
        *sumB += e[2] * w;
        *total += w;
        x += 0x1000;
    }
    while (x <= x1 - 0x1000) {
        const u8 *e = palette + (u32)*src++ * 4;
        *sumR += e[0] << 12;
        *sumG += e[1] << 12;
        *sumB += e[2] << 12;
        *total += 0x1000;
        x += 0x1000;
    }
    if (x < x1) {
        const u8 *e = palette + (u32)*src++ * 4;
        s32 w = (weight * (x1 - x)) >> 12;
        *sumR += e[0] * w;
        *sumG += e[1] * w;
        *sumB += e[2] * w;
        *total += w;
    }
}
RE_HOOK(0x005328EC, Bitmap_QuantizeRow);

// 00532640: scales the srcW x srcH area at (srcX, srcY) of the 8 bit bitmap `src` to dstW x dstH at
// (dstX, dstY) of `dst`. Every destination pixel is the colour average of the covered source pixels
// (source indices are looked up in `palette`), matched back to palette[first .. first + count).
// Pixels that cover nothing are left alone. The bitmaps are used with the width at +4 as pitch.
void __cdecl Bitmap_QuantizeToPalette(InsaneBitmap *dst, InsaneBitmap *src, s32 dstX, s32 dstY, s32 dstW,
                                      s32 dstH, s32 srcX, s32 srcY, s32 srcW, s32 srcH, const u8 *palette,
                                      s32 first, s32 count)
{
    u8 *out = dst->bits;
    const u8 *in = src->bits;
    s32 dstPitch = dst->width;
    s32 srcPitch = src->width;
    out += dstY * dstPitch + dstX;
    in += srcY * srcPitch + srcX;
    s32 xStep = (srcW << 12) / dstW;
    s32 yStep = (srcH << 12) / dstH;
    s32 y0 = 0;
    s32 y1 = yStep;
    for (s32 j = 0; j < dstH; j++, y0 = y1, y1 += yStep) {
        const u8 *rowIn = in + (y0 >> 12) * srcPitch;
        s32 x0 = 0;
        s32 x1 = xStep;
        for (s32 i = 0; i < dstW; i++, x0 = x1, x1 += xStep) {
            const u8 *p = rowIn + (x0 >> 12);
            s32 r = 0, g = 0, b = 0, total = 0, unused = 0;
            s32 y = y0 & 0xfffff000;
            if (y < y0) {
                Bitmap_QuantizeRow(&r, &g, &b, &total, &unused, p, palette, x0, x1, y - y0 + 0x1000, 0);
                p += srcPitch;
                y += 0x1000;
            }
            while (y <= y1 - 0x1000) {
                Bitmap_QuantizeRow(&r, &g, &b, &total, &unused, p, palette, x0, x1, 0x1000, 0);
                p += srcPitch;
                y += 0x1000;
            }
            if (y < y1) {
                Bitmap_QuantizeRow(&r, &g, &b, &total, &unused, p, palette, x0, x1, y1 - y, 0);
                y += 0x1000;
            }
            // x87 compare: taken when 0.5 * unused is below the total or the compare is unordered
            if (!((double)unused * 0.5 >= (double)total) && total != 0) {
                *out++ = (u8)(first + Pal_NearestOrBox((void *)palette, first, count, r / total, g / total, b / total));
            } else {
                out++;
            }
        }
        out += dstPitch - dstW;
    }
}
RE_HOOK(0x00532640, Bitmap_QuantizeToPalette);

void __cdecl Bitmap_ImageFilterCore(InsaneBitmap *bm, const s32 *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 step,
                                    const u8 *src);

// 00532ae0: draws h horizontal spans of w pixels starting at (x, y) of `out` (clipped to `clip`, which may
// be null) from successive rows of the source bitmap `bm` at (srcX, srcY). The source row advances with a
// Bresenham style accumulator (dy per output row against h).
void __cdecl Bitmap_ImageFilter(InsaneBitmap *out, const s32 *clip, s32 x, s32 y, s32 w, s32 h, InsaneBitmap *bm,
                                s32 srcX, s32 srcY, s32 arg, s32 dy)
{
    const u8 *src = bm->bits + srcY * bm->pitch + srcX * bm->bytesPerPixel;
    s32 err = -h;
    s32 rows = h;
    while (rows-- != 0) {
        Bitmap_ImageFilterCore(out, clip, x, y, x + w - 1, y, arg, src);
        err += dy;
        while (err > 0) {
            err -= h;
            src += bm->pitch;
        }
        y++;
    }
}
RE_HOOK(0x00532AE0, Bitmap_ImageFilter);

// Draws one pixel run of cnt = n + 1 pixels from src (bpp bytes each) into d, advancing d by majorStep
// bytes per pixel and by minorStep bytes whenever the line error runs below zero. The source advances
// one pixel every `stride` units of an accumulator (refilled by n + 1).
static void FilterRun(u8 *d, const u8 *s, s32 bpp, s32 n, s32 majorStep, s32 minor, s32 minorStep, s32 stride,
                      s32 acc)
{
    s32 cnt = n + 1;
    s32 err = n >> 1;
    while (cnt-- > 0) {
        memcpy(d, s, (size_t)bpp);
        d += majorStep;
        err -= minor;
        if (err < 0) {
            err += n;
            d += minorStep;
        }
        acc -= stride;
        while (acc < 0) {
            acc += n + 1;
            s += bpp;
        }
    }
}

// 005340d0: draws the line (x0, y0)-(x1, y1) into bm, clipped to the rectangle clip {x, y, w, h} (or to
// the bitmap), taking pixels from the row at src: the source pointer advances one pixel for every
// `step` units along the major axis, scaled by (major length + 1). Handles 1 to 4 bytes per pixel.
// The original is the same code four times, once per pixel size. Axis aligned lines start the
// source accumulator at length + 1, diagonal ones at length (kept).
void __cdecl Bitmap_ImageFilterCore(InsaneBitmap *bm, const s32 *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 step,
                                    const u8 *src)
{
    s32 xmin, ymin, xmax, ymax;
    if (clip != 0) {
        xmin = clip[0];
        ymin = clip[1];
        xmax = clip[0] + clip[2] - 1;
        ymax = clip[1] + clip[3] - 1;
    } else {
        xmin = 0;
        ymin = 0;
        xmax = bm->width - 1;
        ymax = bm->height - 1;
    }
    // trim the first end to the rectangle, then the second; a line that is outside is dropped
    if (x1 != x0) {
        if (x0 < xmin) {
            if (x1 < xmin)
                return;
            y0 = y1 + (y0 - y1) * (xmin - x1) / (x0 - x1);
            x0 = xmin;
        } else if (x0 > xmax) {
            if (x1 > xmax)
                return;
            y0 = y1 + (y0 - y1) * (xmax - x1) / (x0 - x1);
            x0 = xmax;
        }
    }
    if (x1 != x0) {
        if (x1 < xmin) {
            y1 = y0 + (y1 - y0) * (xmin - x0) / (x1 - x0);
            x1 = xmin;
        } else if (x1 > xmax) {
            y1 = y0 + (y1 - y0) * (xmax - x0) / (x1 - x0);
            x1 = xmax;
        }
    } else if (x1 < xmin || x1 > xmax) {
        return;
    }
    if (y1 != y0) {
        if (y0 < ymin) {
            if (y1 < ymin)
                return;
            x0 = x1 + (x0 - x1) * (ymin - y1) / (y0 - y1);
            y0 = ymin;
        } else if (y0 > ymax) {
            if (y1 > ymax)
                return;
            x0 = x1 + (x0 - x1) * (ymax - y1) / (y0 - y1);
            y0 = ymax;
        }
    }
    if (y1 != y0) {
        if (y1 < ymin) {
            x1 = x0 + (x1 - x0) * (ymin - y0) / (y1 - y0);
            y1 = ymin;
        } else if (y1 > ymax) {
            x1 = x0 + (x1 - x0) * (ymax - y0) / (y1 - y0);
            y1 = ymax;
        }
    } else if (y1 < ymin || y1 > ymax) {
        return;
    }

    s32 bpp = bm->bytesPerPixel;
    if (bpp < 1 || bpp > 4)
        return;
    s32 pitch = bm->pitch;
    u8 *d = bm->bits + x0 * bpp + pitch * y0;
    s32 dx = x1 - x0;
    s32 dy = y1 - y0;
    if (dx == 0) {
        if (dy == 0)
            memcpy(d, src, (size_t)bpp);
        else if (dy > 0)
            FilterRun(d, src, bpp, dy, pitch, 0, 0, step, dy + 1);
        else
            FilterRun(d, src, bpp, -dy, -pitch, 0, 0, step, -dy + 1);
    } else if (dy == 0) {
        if (dx > 0)
            FilterRun(d, src, bpp, dx, bpp, 0, 0, step, dx + 1);
        else
            FilterRun(d, src, bpp, -dx, -bpp, 0, 0, step, -dx + 1);
    } else if (dx > 0 && dy > 0) {
        if (dx > dy)
            FilterRun(d, src, bpp, dx, bpp, dy, pitch, step, dx);
        else
            FilterRun(d, src, bpp, dy, pitch, dx, bpp, step, dy);
    } else if (dx < 0 && dy > 0) {
        if (-dx > dy)
            FilterRun(d, src, bpp, -dx, -bpp, dy, pitch, step, -dx);
        else
            FilterRun(d, src, bpp, dy, pitch, -dx, -bpp, step, dy);
    } else if (dx > 0) {   // dy < 0
        if (dx > -dy)
            FilterRun(d, src, bpp, dx, bpp, -dy, -pitch, step, dx);
        else
            FilterRun(d, src, bpp, -dy, -pitch, dx, bpp, step, -dy);
    } else {   // dx < 0, dy < 0
        if (-dx > -dy)
            FilterRun(d, src, bpp, -dx, -bpp, -dy, -pitch, step, -dx);
        else
            FilterRun(d, src, bpp, -dy, -pitch, -dx, -bpp, step, -dy);
    }
}
RE_HOOK(0x005340D0, Bitmap_ImageFilterCore);
