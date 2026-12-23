// Libs/insane/source/image/ (Bitmap library continued): colour stamping of alpha masks (glyphs,
// sprites). The original names (StretchBlit/StretchRow/StretchSetup) are misleading: nothing is
// scaled. The source bitmap only supplies per-pixel alpha, the colour comes from `color`.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "re/hook.h"
#include "Libs/insane/source/core.h"
#include "Fett/source/fett.h"

RE_FUNC(0x0052F874, s32, __cdecl, Bitmap_UnpackToRGBA, (const u8 *src, InsaneBitmap *bm, s32 count, u32 *palette, u8 *rgba));
RE_FUNC(0x0053000E, s32, __cdecl, Bitmap_PackFromRGBA, (u8 *dst, InsaneBitmap *bm, s32 count, u32 *palette, const u8 *rgba));
extern void __cdecl Bitmap_StretchRowWrap(u8 *dstPtr, InsaneBitmap *dst, const u8 *srcPtr, InsaneBitmap *src,
                                          u32 *palette, s32 w, s32 h, u32 alpha, u32 color, s32 bufIdx);

#define g_blendTable RE_ARRAY(0x005C27F0, u8)   // [a * 256 + v] = v * a / 255
#define g_blitSrcRows RE_ARRAY(0x006C0298, u8)  // RGBA scratch rows, 8 bytes per nesting index
#define g_blitDstRows RE_ARRAY(0x006C2A98, u8)
#define g_blitDepth RE_GLOBAL(0x006C5298, s32)

static bool IsRGBA8888(const InsaneBitmap *bm)
{
    return bm->kind == 2 && bm->bytesPerPixel == 4 && bm->redShift == 0 && bm->greenShift == 8
           && bm->blueShift == 16;
}

// 00533a3a: both bitmaps indexed. Writes `value` into dst wherever the source pixel's palette entry
// has alpha bit 7 set. `alpha` is unused.
void __cdecl Bitmap_StretchSetup(u8 *dstPtr, InsaneBitmap *dst, const u8 *srcPtr, InsaneBitmap *src, u32 *palette,
                                 s32 w, s32 h, u32 alpha, u8 value)
{
    (void)alpha;
    for (s32 rows = h; rows != 0; rows--) {
        u8 *d = dstPtr;
        const u8 *s = srcPtr;
        for (s32 n = w; n != 0; n--) {
            if (palette[*s++] & 0x80000000u)
                *d = value;
            d++;
        }
        dstPtr += dst->pitch;
        srcPtr += src->pitch;
    }
}
RE_HOOK(0x00533A3A, Bitmap_StretchSetup);

// 0053370d: stamp `color` through the source alpha. Alpha is scaled by blend row `alpha`; >= 0xf0
// writes the colour opaque, <= 0x10 skips, otherwise blends (result alpha = max of both).
void __cdecl Bitmap_StretchRow(u8 *dstPtr, InsaneBitmap *dst, const u8 *srcPtr, InsaneBitmap *src, u32 *palette,
                               s32 w, s32 h, u32 alpha, u32 color, s32 bufIdx)
{
    u32 cr = color & 0xff, cg = (color >> 8) & 0xff, cb = (color >> 16) & 0xff;
    color |= 0xff000000u;
    bool srcDirect = IsRGBA8888(src);
    bool dstDirect = IsRGBA8888(dst);
    u8 *srcRow = g_blitSrcRows + bufIdx * 8;
    u8 *dstRow = g_blitDstRows + bufIdx * 8;
    for (s32 rows = h; rows != 0; rows--) {
        const u8 *alphaTab = g_blendTable + alpha * 256;
        if (srcDirect)
            srcRow = (u8 *)srcPtr;
        else if (Bitmap_UnpackToRGBA(srcPtr, src, w, palette, srcRow) != 0)
            return;
        if (dstDirect)
            dstRow = dstPtr;
        else if (Bitmap_UnpackToRGBA(dstPtr, dst, w, palette, dstRow) != 0)
            return;
        const u8 *s = srcRow;
        u8 *d = dstRow;
        for (s32 n = w; n != 0; n--, s += 4, d += 4) {
            if (s[3] == 0)
                continue;
            u32 a = alphaTab[s[3]];
            if (a >= 0xf0) {
                *(u32 *)d = color;
            } else if (a > 0x10) {
                const u8 *srcTab = g_blendTable + a * 256;
                const u8 *dstTab = g_blendTable + (0xff - a) * 256;
                u32 outA = a;
                if (outA < d[3])
                    outA = d[3];
                u32 r = (srcTab[cr] + dstTab[d[0]]) & 0xff;
                u32 g = (srcTab[cg] + dstTab[d[1]]) & 0xff;
                u32 b = (srcTab[cb] + dstTab[d[2]]) & 0xff;
                *(u32 *)d = r | g << 8 | b << 16 | (outA & 0xff) << 24;
            }
        }
        if (!dstDirect && Bitmap_PackFromRGBA(dstPtr, dst, w, palette, dstRow) != 0)
            return;
        dstPtr += dst->pitch;
        srcPtr += src->pitch;
    }
}
RE_HOOK(0x0053370D, Bitmap_StretchRow);

// 00533420: clipped stamp of src's alpha mask at (x, y) in `color`. alpha (low 16 bits) 0 = no-op.
// Re-entrancy guard: only the outermost call (g_blitDepth == 1) draws.
void __cdecl Bitmap_StretchBlit(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette,
                                u32 alpha, u32 color)
{
    InsaneRect whole;
    if ((alpha & 0xffff) == 0)
        return;
    g_blitDepth++;
    if (g_blitDepth < 2) {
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
            skipX += d;
            w -= d;
            x += d;
        }
        d = clip->y - y;
        if (d > 0) {
            skipY += d;
            h -= d;
            y += d;
        }
        if (x + w > clip->x + clip->w)
            w = clip->x + clip->w - x;
        if (y + h > clip->y + clip->h)
            h = clip->y + clip->h - y;
        if (w > 0 && h > 0) {
            bool srcIndexed = src->kind == 0 && src->bytesPerPixel == 1;
            bool dstIndexed = dst->kind == 0 && dst->bytesPerPixel == 1;
            u8 *dstPtr = dst->bits + dst->pitch * y + x * dst->bytesPerPixel;
            u8 *srcPtr = src->bits + src->pitch * skipY + skipX * src->bytesPerPixel;
            u32 *pal = src->fmt24 ? (u32 *)(uintptr_t)src->fmt24 : palette;
            if (srcIndexed && dstIndexed)
                Bitmap_StretchSetup(dstPtr, dst, srcPtr, src, pal, w, h, alpha & 0xffff, color);
            else if (srcIndexed)
                Bitmap_StretchRowWrap(dstPtr, dst, srcPtr, src, pal, w, h, alpha & 0xffff, color, g_blitDepth);
            else
                Bitmap_StretchRow(dstPtr, dst, srcPtr, src, pal, w, h, alpha & 0xffff, color, g_blitDepth);
        }
    }
    g_blitDepth--;
}
RE_HOOK(0x00533420, Bitmap_StretchBlit);
