// Libs/insane/source/image/ (Bitmap library continued): clipped fills and spans.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// `color` is passed as a full dword on the stack; for non-indexed bitmaps the RGBA bytes are read
// from that stack slot (Bitmap_PackFromRGBA takes a pointer), so the parameters are u32.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/window/bitdraw.h"

RE_FUNC(0x0053000E, s32, __cdecl, Bitmap_PackFromRGBA, (u8 * dst, InsaneBitmap *bm, s32 count, u32 *palette, const u8 *rgba));
void __cdecl Bitmap_FillSpan(u8 *dst, InsaneBitmap *bm, s32 count, const u8 *pixel);

// 00533ae0: fills count pixels (1 to 4 bytes each, by bm->bytesPerPixel) with the packed pixel. When all
// bytes of the pixel are the same it uses one memset. A count of 0 or less in the copy loops runs
// on until it wraps (the original tests the count before decrementing it); callers pass real lengths.
void __cdecl Bitmap_FillSpan(u8 *dst, InsaneBitmap *bm, s32 count, const u8 *pixel)
{
    switch (bm->bytesPerPixel) {
    case 1: memset(dst, pixel[0], (u32)count); break;
    case 2:
        if (pixel[0] == pixel[1]) {
            memset(dst, pixel[0], (u32)count << 1);
        } else {
            while (count-- != 0) {
                memcpy(dst, pixel, 2);
                dst += 2;
            }
        }
        break;
    case 3:
        if (pixel[0] == pixel[1] && pixel[2] == pixel[1]) {
            memset(dst, pixel[0], (u32)(count + count + count));
        } else {
            while (count-- != 0) {
                *dst++ = pixel[0];
                *dst++ = pixel[1];
                *dst++ = pixel[2];
            }
        }
        break;
    case 4:
        if (pixel[0] == pixel[1] && pixel[2] == pixel[1] && pixel[3] == pixel[1]) {
            memset(dst, pixel[0], (u32)count << 2);
        } else {
            while (count-- != 0) {
                memcpy(dst, pixel, 4);
                dst += 4;
            }
        }
        break;
    default: break;
    }
}
RE_HOOK(0x00533AE0, Bitmap_FillSpan);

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
    u8 pixel[20]; // the 16-bit packers write a pixel pair even for count 1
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
            pixel[0] = (u8)color;
        else
            Bitmap_PackFromRGBA(pixel, bm, 1, 0, (u8 *)&color);
        u8 *p;
        switch (bm->bytesPerPixel) {
        case 1:
            p = bm->bits + x + pitch * y;
            for (; len != 0; len--, p += pitch)
                *p = pixel[0];
            break;
        case 2:
            p = bm->bits + x * 2 + pitch * y;
            for (; len != 0; len--, p += pitch)
                memcpy(p, pixel, 2);
            break;
        case 3:
            p = bm->bits + x * 3 + pitch * y;
            for (; len != 0; len--, p += pitch)
                memcpy(p, pixel, 3);
            break;
        case 4:
            p = bm->bits + x * 4 + pitch * y;
            for (; len != 0; len--, p += pitch)
                memcpy(p, pixel, 4);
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

RE_FUNC(0x0052F874, s32, __cdecl, Bitmap_UnpackToRGBA, (const u8 *src, InsaneBitmap *bm, s32 count, u32 *palette, u8 *rgba));
#define g_blendTable RE_ARRAY(0x005C27F0, u8)  // [alpha * 256 + v] = v * alpha / 255
#define g_rgbaScratch RE_ARRAY(0x006BEE98, u8) // unpacked RGBA row

// 00532030: fill with alpha blend. `alpha` 0..255: dst = color * alpha + dst * (255 - alpha) (via the table).
// Indexed bitmaps ignore alpha and fill solid.
void __cdecl Bitmap_FillRectBlend(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color, s32 alpha)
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
    if (w <= 0 || h <= 0)
        return;
    if (bm->kind == 0)
        pixel[0] = (u8)color;
    else
        Bitmap_PackFromRGBA(pixel, bm, 1, 0, (u8 *)&color);
    u8 *row = bm->bits + bm->pitch * y + x * bm->bytesPerPixel;
    if (bm->kind == 0) {
        for (s32 n = h; n > 0; n--) {
            Bitmap_FillSpan(row, bm, w, pixel);
            row += bm->pitch;
        }
        return;
    }
    const u8 *srcTab = g_blendTable + alpha * 256;
    const u8 *dstTab = g_blendTable + (0xff - alpha) * 256;
    bool direct = bm->kind == 2 && bm->bytesPerPixel == 4 && bm->redShift == 0 && bm->greenShift == 8
                  && bm->blueShift == 16;
    u8 *scratch = g_rgbaScratch;
    u32 cr = srcTab[color & 0xff];
    u32 cg = srcTab[(color >> 8) & 0xff];
    u32 cb = srcTab[(color >> 16) & 0xff];
    for (s32 n = h; n > 0; n--) {
        if (direct)
            scratch = row;
        else if (Bitmap_UnpackToRGBA(row, bm, w, 0, scratch) != 0)
            return;
        u8 *p = scratch;
        for (s32 i = w; i > 0; i--, p += 4) {
            p[0] = (u8)(cr + dstTab[p[0]]);
            p[1] = (u8)(cg + dstTab[p[1]]);
            p[2] = (u8)(cb + dstTab[p[2]]);
        }
        if (!direct && Bitmap_PackFromRGBA(row, bm, w, 0, scratch) != 0)
            return;
        row += bm->pitch;
    }
}
RE_HOOK(0x00532030, Bitmap_FillRectBlend);

// 005323b0: filled ellipse inscribed in the box (x,y)-(w,h) using the midpoint algorithm; the frame
// is the filled shape in `light`. (`dark` is unused.) Note w and h are the opposite corner here:
// the semi-axes come from |x - w| and |y - h|.
void __cdecl Bitmap_FrameRectBevel(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 light, u32 dark)
{
    (void)dark;
    s32 cx0 = (x + w) / 2;
    s32 cy0 = (y + h) / 2;
    s32 cx1 = (x + 1 + w) / 2;
    s32 cy1 = (y + 1 + h) / 2;
    s32 dx = x - w;
    if (dx < 0)
        dx = -dx;
    s32 dy = y - h;
    if (dy < 0)
        dy = -dy;
    s32 b = dy / 2;
    s32 col = 0;
    s32 a2 = (dx / 2) * (dx / 2);
    s32 b2 = b * b;
    s32 err = (b2 - a2 * b) + a2 / 4;
    s32 t1 = 0;
    s32 t2 = a2 * 2 * b;
    while (t1 < t2) {
        Bitmap_VLine(bm, clip, cx0 - col, cy0 - b, (cy1 - cy0) + b * 2 + 1, light);
        Bitmap_VLine(bm, clip, cx1 + col, cy0 - b, (cy1 - cy0) + b * 2 + 1, light);
        if (err > 0) {
            b--;
            t2 -= a2 * 2;
            err -= t2;
        }
        col++;
        t1 += b2 * 2;
        err += b2 + t1;
    }
    err += (((a2 - b2) * 3) / 2 - (t1 + t2)) / 2;
    for (; b >= 0; b--) {
        Bitmap_HLine(bm, clip, cx0 - col, cy0 - b, (cx1 - cx0) + col * 2 + 1, light);
        Bitmap_HLine(bm, clip, cx0 - col, cy1 + b, (cx1 - cx0) + col * 2 + 1, light);
        if (err < 0) {
            col++;
            t1 += b2 * 2;
            err += t1;
        }
        t2 -= a2 * 2;
        err += a2 - t2;
    }
}
RE_HOOK(0x005323B0, Bitmap_FrameRectBevel);

// Writes one packed pixel (bpp bytes) to p.
static inline void PutPixel(u8 *p, s32 bpp, u32 pixel)
{
    switch (bpp) {
    case 1: *p = (u8)pixel; break;
    case 2: memcpy(p, &pixel, 2); break;
    case 3: memcpy(p, &pixel, 3); break;
    case 4: memcpy(p, &pixel, 4); break;
    }
}

// Bresenham walk of n pixels from p. `major` is the pointer step of the major axis, `minor` the step
// taken when the error term goes negative. err is advanced by `inc` per pixel and by `wrap` when negative.
static inline void WalkLine(u8 *p, s32 bpp, u32 pixel, s32 n, s32 err, s32 major, s32 inc, s32 wrap, s32 minor)
{
    while (n-- > 0) {
        PutPixel(p, bpp, pixel);
        p += major;
        err += inc;
        if (err < 0) {
            err += wrap;
            p += minor;
        }
    }
}

// 005309e0: clipped line. Axis aligned lines go to Bitmap_HLine/VLine; others are clipped to the
// rectangle (Cohen-Sutherland style with integer division) and drawn with a Bresenham walk per octant.
// The octant tests (including the `dy == dx` tie-breaks) follow the original.
void __cdecl Bitmap_DrawLine(InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, u32 color)
{
    if (y0 == y1) {
        s32 len = x0 - x1;
        if (len < 0)
            len = -len;
        Bitmap_HLine(bm, clip, x0 < x1 ? x0 : x1, y0, len + 1, color);
        return;
    }
    if (x0 == x1) {
        s32 len = y0 - y1;
        if (len < 0)
            len = -len;
        Bitmap_VLine(bm, clip, x0, y0 < y1 ? y0 : y1, len + 1, color);
        return;
    }
    s32 minX, minY, maxX, maxY;
    if (clip == 0) {
        minX = 0;
        minY = 0;
        maxX = bm->width - 1;
        maxY = bm->height - 1;
    } else {
        minX = clip->x;
        minY = clip->y;
        maxX = clip->x - 1 + clip->w;
        maxY = clip->y - 1 + clip->h;
    }
    if (x1 != x0) {
        if (x0 < minX) {
            if (x1 < minX)
                return;
            y0 = y1 + ((y0 - y1) * (minX - x1)) / (x0 - x1);
            x0 = minX;
        } else if (maxX < x0) {
            if (maxX < x1)
                return;
            y0 = y1 + ((y0 - y1) * (maxX - x1)) / (x0 - x1);
            x0 = maxX;
        }
    }
    if (x1 == x0) {
        if (x1 < minX || maxX < x1)
            return;
    } else if (x1 < minX) {
        y1 = y0 + ((y1 - y0) * (minX - x0)) / (x1 - x0);
        x1 = minX;
    } else if (maxX < x1) {
        y1 = y0 + ((y1 - y0) * (maxX - x0)) / (x1 - x0);
        x1 = maxX;
    }
    if (y1 != y0) {
        if (y0 < minY) {
            if (y1 < minY)
                return;
            x0 = x1 + ((x0 - x1) * (minY - y1)) / (y0 - y1);
            y0 = minY;
        } else if (maxY < y0) {
            if (maxY < y1)
                return;
            x0 = x1 + ((x0 - x1) * (maxY - y1)) / (y0 - y1);
            y0 = maxY;
        }
    }
    if (y1 == y0) {
        if (y1 < minY || maxY < y1)
            return;
    } else if (y1 < minY) {
        x1 = x0 + ((x1 - x0) * (minY - y0)) / (y1 - y0);
        y1 = minY;
    } else if (maxY < y1) {
        x1 = x0 + ((x1 - x0) * (maxY - y0)) / (y1 - y0);
        y1 = maxY;
    }
    u32 pixel = 0;
    if (bm->kind == 0)
        pixel = (u8)color;
    else {
        u8 packed[20]; // the 16-bit packers write a pixel pair even for count 1
        Bitmap_PackFromRGBA(packed, bm, 1, 0, (u8 *)&color);
        memcpy(&pixel, packed, 4);
    }
    s32 bpp = bm->bytesPerPixel;
    if (bpp < 1 || bpp > 4)
        return;
    s32 pitch = bm->pitch;
    u8 *p = bm->bits + pitch * y0 + x0 * bpp;
    s32 dx = x1 - x0;
    s32 dy = y1 - y0;
    if (dx >= 0 && dy >= 0) {
        if (dy < dx)
            WalkLine(p, bpp, pixel, dx + 1, dx >> 1, bpp, -dy, dx, pitch);
        else
            WalkLine(p, bpp, pixel, dy + 1, dy >> 1, pitch, -dx, dy, bpp);
    } else if (dy < 0) {
        if (dx < 0) {
            if (dy == dx || -dx < -dy)
                WalkLine(p, bpp, pixel, 1 - dy, (-dy) >> 1, -pitch, dx, -dy, -bpp);
            else
                WalkLine(p, bpp, pixel, 1 - dx, (-dx) >> 1, -bpp, dy, -dx, -pitch);
        } else if (-dy < dx) {
            WalkLine(p, bpp, pixel, dx + 1, dx >> 1, bpp, dy, dx, -pitch);
        } else {
            WalkLine(p, bpp, pixel, 1 - dy, (-dy) >> 1, -pitch, -dx, -dy, bpp);
        }
    } else {
        // dx < 0, dy >= 0
        if (-dy == dx || -dx < dy)
            WalkLine(p, bpp, pixel, dy + 1, dy >> 1, pitch, dx, dy, -bpp);
        else
            WalkLine(p, bpp, pixel, 1 - dx, (-dx) >> 1, -bpp, -dy, -dx, pitch);
    }
}
RE_HOOK(0x005309E0, Bitmap_DrawLine);

// 005ba223 (guess name): XORs a horizontal run of w pixels with `value`; clipped to clip, or to the bitmap when clip is NULL.
void __cdecl Bitmap_XorHLine(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, u8 value)
{
    if (clip == 0) {
        if (x < 0) {
            w += x;
            x = 0;
        }
        if ((u32)(x + w) > (u32)bm->width)
            w = bm->width - x;
        if (y < 0 || (u32)y > (u32)bm->height - 1)
            return;
    } else {
        if (x < clip->x) {
            w += x - clip->x;
            x = clip->x;
        }
        if (x + w > clip->x + clip->w)
            w = clip->x + clip->w - x;
        if (y < clip->y || y > clip->y + clip->h - 1)
            return;
    }
    if (w <= 0)
        return;
    u8 *p = (u8 *)bm->bits + bm->width * y + x;
    while (w-- != 0)
        *p++ ^= value;
}
RE_HOOK(0x005BA223, Bitmap_XorHLine);

// 005ba32d (guess name): the same for a vertical run of h pixels. Original bug: unlike the horizontal version it does not
// check h after clipping, so a run that lies below the clip (h < 0) writes on until it crashes.
void __cdecl Bitmap_XorVLine(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 h, u8 value)
{
    s32 pitch = bm->width;
    if (clip == 0) {
        if (y < 0) {
            h += y;
            y = 0;
        }
        if ((u32)(y + h) > (u32)bm->height)
            h = bm->height - y;
        if (x < 0 || (u32)x > (u32)bm->width - 1)
            return;
    } else {
        if (y < clip->y) {
            h += y - clip->y;
            y = clip->y;
        }
        if (y + h > clip->y + clip->h)
            h = clip->y + clip->h - y;
        if (x < clip->x || x > clip->x + clip->w - 1)
            return;
    }
    u8 *p = (u8 *)bm->bits + pitch * y + x;
    while (h-- != 0) {
        *p ^= value;
        p += pitch;
    }
}
RE_HOOK(0x005BA32D, Bitmap_XorVLine);

// 005b8f90 (guess name): XOR outline of a rectangle; the corners belong to the vertical sides.
void __cdecl Bitmap_OutlineRect(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 value)
{
    if (w > 2)
        Bitmap_XorHLine(bm, clip, x + 1, y, w - 2, (u8)value);
    Bitmap_XorVLine(bm, clip, x, y, h, (u8)value);
    if (w > 0)
        Bitmap_XorVLine(bm, clip, x + w - 1, y, h, (u8)value);
    if (w > 2)
        Bitmap_XorHLine(bm, clip, x + 1, y + h - 1, w - 2, (u8)value);
}
RE_HOOK(0x005B8F90, Bitmap_OutlineRect);

// ---- INSANE bitmap library, part in the CRT address range (5b8d30..5ba440): 8-bit helpers of the window system ----

// 005b8d30: beveled box. Fill colour `fill`; light edges on the top and left, dark edges on the bottom and right.
void __cdecl Bitmap_FillFrame(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 light, s32 fill, s32 dark)
{
    Bitmap_FillRect(bm, clip, x, y, w, h, fill);
    Bitmap_HLine(bm, clip, x, y, w, light);
    Bitmap_VLine(bm, clip, x, y, h, light);
    Bitmap_VLine(bm, clip, x + w - 1, y, h, dark);
    Bitmap_HLine(bm, clip, x, y + h - 1, w, dark);
}
RE_HOOK(0x005B8D30, Bitmap_FillFrame);

// 005b8df0: XORs a w x h rectangle with a colour byte; clipped to clip, or to the bitmap when clip is NULL. The pitch is
// bm->width (8-bit bitmaps). With no clip the clamp of y + h and x + w is an unsigned compare as in the original;
// a negative remaining width or height ends the function, zero does not (the loops then run empty).
void __cdecl Bitmap_XorRect(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 color)
{
    s32 pitch = bm->width;
    if (clip == 0) {
        if (y < 0) {
            h += y;
            y = 0;
        }
        if ((u32)(y + h) > (u32)bm->height)
            h = bm->height - y;
        if (x < 0) {
            w += x;
            x = 0;
        }
        if ((u32)(x + w) > (u32)bm->width)
            h = bm->width - x; // sic: the original stores into the height here
    } else {
        if (y < clip->y) {
            h += y - clip->y;
            y = clip->y;
        }
        if (y + h > clip->y + clip->h)
            h = clip->y + clip->h - y;
        if (x < clip->x) {
            w += x - clip->x;
            x = clip->x;
        }
        if (x + w > clip->x + clip->w)
            w = clip->x + clip->w - x;
    }
    if (w < 0 || h < 0)
        return;
    u8 *p = bm->bits + pitch * y + x;
    pitch -= w;
    for (s32 row = 0; row < h; row++) {
        for (s32 col = 0; col < w; col++)
            *p++ ^= (u8)color;
        p += pitch;
    }
}
RE_HOOK(0x005B8DF0, Bitmap_XorRect);

// 005b9050: fills a rectangle with a tile of the 8-bit bitmap `tile`: row r of the rectangle is drawn as a pattern line
// of tw bytes taken from tile row (ty + r mod th) at column tx; after th rows the tile restarts at its first row.
void __cdecl Bitmap_FillTiled(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, InsaneBitmap *tile, s32 tx, s32 ty, s32 tw, s32 th)
{
    u8 *row = tile->bits + ty * tile->width + tx;
    s32 rowsLeft = th;
    u8 *first = row;
    while (h-- != 0) {
        Bitmap_PatternLine(bm, clip, x, y, x + w - 1, y, tw, row);
        if (--rowsLeft == 0) {
            row = first;
            rowsLeft = th;
        } else {
            row += tile->width;
        }
        y++;
    }
}
RE_HOOK(0x005B9050, Bitmap_FillTiled);

// 005b90f6: fills a rectangle with a repeating pattern of patW x patH bytes (row after row, restarting after patH rows).
void __cdecl Bitmap_FillPattern(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, const u8 *pat, s32 patW, s32 patH)
{
    s32 rowsLeft = patH;
    const u8 *first = pat;
    while (h-- != 0) {
        Bitmap_PatternLine(bm, clip, x, y, x + w - 1, y, patW, pat);
        if (--rowsLeft == 0) {
            pat = first;
            rowsLeft = patH;
        } else {
            pat += patW;
        }
        y++;
    }
}
RE_HOOK(0x005B90F6, Bitmap_FillPattern);

// ---- lines on 8-bit bitmaps: pattern line 5ba440, masked pattern line 5b9190, XOR line 5b9b50 ----
// Each function is written out as in the original, one after the other: the same clip code (to `clip`, or to the bitmap when it is
// NULL: the end points are cut by integer linear interpolation, first in x, then in y; a rectangle of width or height 0 makes it
// divide by zero), then the deltas replace x1 / y1 in place and the walk follows with its own branch for a single point, vertical,
// horizontal (each direction) and for the eight octants (Bresenham, error term starting at half the major length). The pitch is
// bm->width.

// 005ba440: 8-bit line with a repeating byte pattern: pixel n gets pat[n mod patLen] (patLen 0 runs past the pattern).
void __cdecl Bitmap_PatternLine(InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 patLen, const u8 *pat)
{
    s32 xmin, ymin, xmax, ymax;
    if (clip != 0) {
        xmin = clip->x;
        ymin = clip->y;
        xmax = clip->x + clip->w - 1;
        ymax = clip->y + clip->h - 1;
    } else {
        xmin = 0;
        ymin = 0;
        xmax = bm->width - 1;
        ymax = bm->height - 1;
    }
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
    s32 pitch = bm->width;
    u8 *p = bm->bits + x0 + pitch * y0;
    x1 -= x0; // from here x1 / y1 hold the deltas dx / dy
    y1 -= y0;
    s32 n, err, idx;
    if (x1 == 0) {
        if (y1 == 0) {
            *p = pat[0];
        } else if (y1 > 0) {
            y1++;
            n = y1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p += pitch;
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            y1--;
            n = -y1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p -= pitch;
                if (++idx == patLen)
                    idx = 0;
            }
        }
    } else if (y1 == 0) {
        if (x1 > 0) {
            x1++;
            n = x1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p++;
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            x1--;
            n = -x1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p--;
                if (++idx == patLen)
                    idx = 0;
            }
        }
    } else if (x1 >= 0 && y1 >= 0) {
        if (x1 > y1) {
            n = x1 + 1;
            err = x1 >> 1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p++;
                err -= y1;
                if (err < 0) {
                    err += x1;
                    p += pitch;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            n = y1 + 1;
            err = y1 >> 1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p += pitch;
                err -= x1;
                if (err < 0) {
                    err += y1;
                    p++;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        }
    } else if (y1 >= 0) {  // dx < 0
        if (-x1 > y1) {
            n = -x1 + 1;
            err = -x1 >> 1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p--;
                err -= y1;
                if (err < 0) {
                    err += -x1;
                    p += pitch;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            n = y1 + 1;
            err = y1 >> 1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p += pitch;
                err -= -x1;
                if (err < 0) {
                    err += y1;
                    p--;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        }
    } else if (x1 >= 0) {  // dy < 0
        if (x1 > -y1) {
            n = x1 + 1;
            err = x1 >> 1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p++;
                err -= -y1;
                if (err < 0) {
                    err += x1;
                    p -= pitch;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            n = -y1 + 1;
            err = -y1 >> 1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p -= pitch;
                err -= x1;
                if (err < 0) {
                    err += -y1;
                    p++;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        }
    } else {  // dx < 0 and dy < 0
        if (-x1 > -y1) {
            n = -x1 + 1;
            err = -x1 >> 1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p--;
                err -= -y1;
                if (err < 0) {
                    err += -x1;
                    p -= pitch;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            n = -y1 + 1;
            err = -y1 >> 1;
            idx = 0;
            while (n-- > 0) {
                *p = pat[idx];
                p -= pitch;
                err -= -x1;
                if (err < 0) {
                    err += -y1;
                    p--;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        }
    }
}
RE_HOOK(0x005BA440, Bitmap_PatternLine);

// 005b9190: the same with a transparent byte: pattern bytes equal to the low byte of `mask` are not drawn. A line that clips to a
// single point writes pat[0] whatever the mask says.
void __cdecl Bitmap_DrawPatternLine(InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 patLen, const u8 *pat, s32 mask)
{
    s32 xmin, ymin, xmax, ymax;
    if (clip != 0) {
        xmin = clip->x;
        ymin = clip->y;
        xmax = clip->x + clip->w - 1;
        ymax = clip->y + clip->h - 1;
    } else {
        xmin = 0;
        ymin = 0;
        xmax = bm->width - 1;
        ymax = bm->height - 1;
    }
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
    s32 pitch = bm->width;
    u8 *p = bm->bits + x0 + pitch * y0;
    x1 -= x0; // from here x1 / y1 hold the deltas dx / dy
    y1 -= y0;
    s32 n, err, idx;
    if (x1 == 0) {
        if (y1 == 0) {
            *p = pat[0];
        } else if (y1 > 0) {
            y1++;
            n = y1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p += pitch;
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            y1--;
            n = -y1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p -= pitch;
                if (++idx == patLen)
                    idx = 0;
            }
        }
    } else if (y1 == 0) {
        if (x1 > 0) {
            x1++;
            n = x1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p++;
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            x1--;
            n = -x1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p--;
                if (++idx == patLen)
                    idx = 0;
            }
        }
    } else if (x1 >= 0 && y1 >= 0) {
        if (x1 > y1) {
            n = x1 + 1;
            err = x1 >> 1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p++;
                err -= y1;
                if (err < 0) {
                    err += x1;
                    p += pitch;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            n = y1 + 1;
            err = y1 >> 1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p += pitch;
                err -= x1;
                if (err < 0) {
                    err += y1;
                    p++;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        }
    } else if (y1 >= 0) {  // dx < 0
        if (-x1 > y1) {
            n = -x1 + 1;
            err = -x1 >> 1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p--;
                err -= y1;
                if (err < 0) {
                    err += -x1;
                    p += pitch;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            n = y1 + 1;
            err = y1 >> 1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p += pitch;
                err -= -x1;
                if (err < 0) {
                    err += y1;
                    p--;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        }
    } else if (x1 >= 0) {  // dy < 0
        if (x1 > -y1) {
            n = x1 + 1;
            err = x1 >> 1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p++;
                err -= -y1;
                if (err < 0) {
                    err += x1;
                    p -= pitch;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            n = -y1 + 1;
            err = -y1 >> 1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p -= pitch;
                err -= x1;
                if (err < 0) {
                    err += -y1;
                    p++;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        }
    } else {  // dx < 0 and dy < 0
        if (-x1 > -y1) {
            n = -x1 + 1;
            err = -x1 >> 1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p--;
                err -= -y1;
                if (err < 0) {
                    err += -x1;
                    p -= pitch;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        } else {
            n = -y1 + 1;
            err = -y1 >> 1;
            idx = 0;
            while (n-- > 0) {
                if (pat[idx] != (u8)mask)
                    *p = pat[idx];
                p -= pitch;
                err -= -x1;
                if (err < 0) {
                    err += -y1;
                    p--;
                }
                if (++idx == patLen)
                    idx = 0;
            }
        }
    }
}
RE_HOOK(0x005B9190, Bitmap_DrawPatternLine);

// 005b9b50: 8-bit line that XORs every pixel with the colour byte (no caller in the game). The axis-parallel runs count with
// `while (d-- >= 0)` / `while (d++ <= 0)`, the diagonals with a count of major + 1 as in the other two.
void __cdecl Bitmap_XorLine(InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 color)
{
    s32 xmin, ymin, xmax, ymax;
    if (clip != 0) {
        xmin = clip->x;
        ymin = clip->y;
        xmax = clip->x + clip->w - 1;
        ymax = clip->y + clip->h - 1;
    } else {
        xmin = 0;
        ymin = 0;
        xmax = bm->width - 1;
        ymax = bm->height - 1;
    }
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
    s32 pitch = bm->width;
    u8 *p = bm->bits + x0 + pitch * y0;
    x1 -= x0; // from here x1 / y1 hold the deltas dx / dy
    y1 -= y0;
    s32 n, err;
    if (x1 == 0) {
        if (y1 == 0) {
            *p ^= (u8)color;
        } else if (y1 > 0) {
            while (y1-- >= 0) {
                *p ^= (u8)color;
                p += pitch;
            }
        } else {
            while (y1++ <= 0) {
                *p ^= (u8)color;
                p -= pitch;
            }
        }
    } else if (y1 == 0) {
        if (x1 > 0) {
            while (x1-- >= 0) {
                *p ^= (u8)color;
                p++;
            }
        } else {
            while (x1++ <= 0) {
                *p ^= (u8)color;
                p--;
            }
        }
    } else if (x1 >= 0 && y1 >= 0) {
        if (x1 > y1) {
            n = x1 + 1;
            err = x1 >> 1;
            while (n-- > 0) {
                *p ^= (u8)color;
                p++;
                err -= y1;
                if (err < 0) {
                    err += x1;
                    p += pitch;
                }
            }
        } else {
            n = y1 + 1;
            err = y1 >> 1;
            while (n-- > 0) {
                *p ^= (u8)color;
                p += pitch;
                err -= x1;
                if (err < 0) {
                    err += y1;
                    p++;
                }
            }
        }
    } else if (y1 >= 0) {  // dx < 0
        if (-x1 > y1) {
            n = -x1 + 1;
            err = -x1 >> 1;
            while (n-- > 0) {
                *p ^= (u8)color;
                p--;
                err -= y1;
                if (err < 0) {
                    err += -x1;
                    p += pitch;
                }
            }
        } else {
            n = y1 + 1;
            err = y1 >> 1;
            while (n-- > 0) {
                *p ^= (u8)color;
                p += pitch;
                err -= -x1;
                if (err < 0) {
                    err += y1;
                    p--;
                }
            }
        }
    } else if (x1 >= 0) {  // dy < 0
        if (x1 > -y1) {
            n = x1 + 1;
            err = x1 >> 1;
            while (n-- > 0) {
                *p ^= (u8)color;
                p++;
                err -= -y1;
                if (err < 0) {
                    err += x1;
                    p -= pitch;
                }
            }
        } else {
            n = -y1 + 1;
            err = -y1 >> 1;
            while (n-- > 0) {
                *p ^= (u8)color;
                p -= pitch;
                err -= x1;
                if (err < 0) {
                    err += -y1;
                    p++;
                }
            }
        }
    } else {  // dx < 0 and dy < 0
        if (-x1 > -y1) {
            n = -x1 + 1;
            err = -x1 >> 1;
            while (n-- > 0) {
                *p ^= (u8)color;
                p--;
                err -= -y1;
                if (err < 0) {
                    err += -x1;
                    p -= pitch;
                }
            }
        } else {
            n = -y1 + 1;
            err = -y1 >> 1;
            while (n-- > 0) {
                *p ^= (u8)color;
                p -= pitch;
                err -= -x1;
                if (err < 0) {
                    err += -y1;
                    p--;
                }
            }
        }
    }
}
RE_HOOK(0x005B9B50, Bitmap_XorLine);
