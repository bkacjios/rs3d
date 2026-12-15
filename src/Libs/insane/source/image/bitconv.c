// Libs/insane/source/image/Writtga.c range (0x5307c0..0x5340d0): INSANE bitmap draw/convert library.
// Here: the pixel row converters between 32 bit RGBA (byte order R, G, B, A in memory) and the
// 16 bit formats. Hand written assembly in the original: the main loop converts two pixels per
// pass and always runs at least once, so count 0 or 1 touches two extra pixels (kept, callers
// pass real widths).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include <string.h>

#include "re/hook.h"
#include "fett/fett.h"

static inline u32 RdU32(const u8 *p)
{
    u32 v;
    memcpy(&v, p, 4);
    return v;
}
static inline void WrU32(u8 *p, u32 v) { memcpy(p, &v, 4); }
static inline u16 RdU16(const u8 *p)
{
    u16 v;
    memcpy(&v, p, 2);
    return v;
}
static inline void WrU16(u8 *p, u16 v) { memcpy(p, &v, 2); }

// Each converter is  pixel -> pixel; the shared driver does the odd pixel and the pair loop.
static inline u16 Pack555(u32 p) { return (u16)((((p >> 0) & 0xff) >> 3) << 10 | (((p >> 8) & 0xff) >> 3) << 5 | (((p >> 16) & 0xff) >> 3)); }
static inline u16 Pack565(u32 p) { return (u16)((((p >> 0) & 0xff) >> 3) << 11 | (((p >> 8) & 0xff) >> 2) << 5 | (((p >> 16) & 0xff) >> 3)); }
static inline u16 Pack565BGR(u32 p) { return (u16)((((p >> 0) & 0xff) >> 3) | (((p >> 8) & 0xff) >> 2) << 5 | (((p >> 16) & 0xff) >> 3) << 11); }

#define DEFINE_PACK(NAME, FN)                                     \
    void __cdecl NAME(u8 *dst, const u8 *rgba, s32 count)                \
    {                                                                    \
        s32 pairs = (s32)((u32)count >> 1);                              \
        if (count & 1) {                                                 \
            WrU16(dst, FN(RdU32(rgba)));                                 \
            rgba += 4;                                                   \
            dst += 2;                                                    \
        }                                                                \
        do {                                                             \
            u32 lo = FN(RdU32(rgba));                                    \
            u32 hi = FN(RdU32(rgba + 4));                                \
            WrU32(dst, lo | hi << 16);                                   \
            rgba += 8;                                                   \
            dst += 4;                                                    \
            pairs--;                                                     \
        } while (pairs > 0);                                             \
    }

#define DEFINE_UNPACK(NAME, FN)                                   \
    void __cdecl NAME(u8 *rgba, const u8 *src, s32 count)                \
    {                                                                    \
        s32 pairs = (s32)((u32)count >> 1);                              \
        if (count & 1) {                                                 \
            WrU32(rgba, FN(RdU16(src)));                                 \
            src += 2;                                                    \
            rgba += 4;                                                   \
        }                                                                \
        do {                                                             \
            u32 lo = FN(RdU16(src));                                     \
            u32 hi = FN(RdU16(src + 2));                                 \
            WrU32(rgba, lo);                                             \
            WrU32(rgba + 4, hi);                                         \
            src += 4;                                                    \
            rgba += 8;                                                   \
            pairs--;                                                     \
        } while (pairs > 0);                                             \
    }

// Unpack: the low bits are filled with ones (5 bit 31 -> 0xff), alpha 0xff.
static inline u32 Unpack555(u32 w) { return 0xff000000u | (((w >> 0) & 31) << 3 | 7) << 16 | (((w >> 5) & 31) << 3 | 7) << 8 | (((w >> 10) & 31) << 3 | 7); }
static inline u32 Unpack565(u32 w) { return 0xff000000u | (((w >> 0) & 31) << 3 | 7) << 16 | (((w >> 5) & 63) << 2 | 3) << 8 | (((w >> 11) & 31) << 3 | 7); }
// BGR variant: zero filled, alpha 0.
static inline u32 Unpack565BGR(u32 w) { return (((w >> 11) & 31) << 3) << 16 | (((w >> 5) & 63) << 2) << 8 | (((w >> 0) & 31) << 3); }

DEFINE_PACK(Bitmap_PackRow555, Pack555);
RE_HOOK(0x00533DFC, Bitmap_PackRow555);
DEFINE_UNPACK(Bitmap_UnpackRow555, Unpack555);
RE_HOOK(0x00533E76, Bitmap_UnpackRow555);
DEFINE_PACK(Bitmap_PackRow565, Pack565);
RE_HOOK(0x00533EFA, Bitmap_PackRow565);
DEFINE_UNPACK(Bitmap_UnpackRow565, Unpack565);
RE_HOOK(0x00533F74, Bitmap_UnpackRow565);
DEFINE_PACK(Bitmap_PackRow565BGR, Pack565BGR);
RE_HOOK(0x00533FF8, Bitmap_PackRow565BGR);
DEFINE_UNPACK(Bitmap_UnpackRow565BGR, Unpack565BGR);
RE_HOOK(0x00534065, Bitmap_UnpackRow565BGR);

// ---- palette lookup rows (hand written assembly; same two-pixels-per-pass loop quirk as above) ----
// 00533ca4: 8 bit source indices through `table` into 1, 2, 3 or 4 byte pixels. Entries of 3 bytes
// are copied with a 4 byte move (the extra byte is overwritten by the next pixel). Other pixel
// sizes do nothing.
void __cdecl Bitmap_LookupRow(u8 *dst, const u8 *src, s32 count, s32 bytesPerPixel, const u8 *table)
{
    switch ((u8)bytesPerPixel) {
    case 1:
        do {
            *dst++ = table[*src++];
            count--;
        } while (count > 0);
        break;
    case 2: {
        s32 pairs = (s32)((u32)count >> 1);
        if (count & 1) {
            WrU16(dst, RdU16(table + *src++ * 2));
            dst += 2;
        }
        do {
            u32 lo = RdU16(table + src[0] * 2);
            u32 hi = RdU16(table + src[1] * 2);
            WrU32(dst, lo | hi << 16);
            src += 2;
            dst += 4;
            pairs--;
        } while (pairs > 0);
        break;
    }
    case 3: {
        // Quirk: the index register is not cleared per pixel, only its low byte is replaced, so the
        // high bits of the previous offset leak into the next one (24 bit tables are never used).
        u32 v = 0;
        do {
            v = (v & ~0xffu) | *src++;
            v *= 3;
            WrU32(dst, RdU32(table + v));
            dst += 3;
            count--;
        } while (count > 0);
        break;
    }
    case 4:
        do {
            WrU32(dst, RdU32(table + *src++ * 4));
            dst += 4;
            count--;
        } while (count > 0);
        break;
    }
}
RE_HOOK(0x00533CA4, Bitmap_LookupRow);

// 00533d46: the same with 16 bit source indices.
void __cdecl Bitmap_LookupRowAlt(u8 *dst, const u8 *src, s32 count, s32 bytesPerPixel, const u8 *table)
{
    switch ((u8)bytesPerPixel) {
    case 1:
        do {
            *dst++ = table[RdU16(src)];
            src += 2;
            count--;
        } while (count > 0);
        break;
    case 2: {
        s32 pairs = (s32)((u32)count >> 1);
        if (count & 1) {
            WrU16(dst, RdU16(table + RdU16(src) * 2));
            src += 2;
            dst += 2;
        }
        do {
            u32 lo = RdU16(table + RdU16(src) * 2);
            u32 hi = RdU16(table + RdU16(src + 2) * 2);
            WrU32(dst, lo | hi << 16);
            src += 4;
            dst += 4;
            pairs--;
        } while (pairs > 0);
        break;
    }
    case 3: {
        u32 v = 0;   // same quirk as Bitmap_LookupRow: only the low 16 bits are replaced
        do {
            v = (v & ~0xffffu) | RdU16(src);
            v *= 3;
            WrU32(dst, RdU32(table + v));
            src += 2;
            dst += 3;
            count--;
        } while (count > 0);
        break;
    }
    case 4:
        do {
            WrU32(dst, RdU32(table + RdU16(src) * 4));
            src += 2;
            dst += 4;
            count--;
        } while (count > 0);
        break;
    }
}
RE_HOOK(0x00533D46, Bitmap_LookupRowAlt);

// ---- small drawing helpers ------------------------------------------------------------------------
RE_FUNC(0x005506D0, void, __cdecl, Mem_Copy, (void *dst, const void *src, u32 n));
RE_FUNC(0x00531BEE, void, __cdecl, Bitmap_HLine, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 len, u32 color));
RE_FUNC(0x00531D2C, void, __cdecl, Bitmap_VLine, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 len, u32 color));
RE_FUNC(0x0053370D, void, __cdecl, Bitmap_StretchRow,
        (s32 a0, s32 a1, s32 a2, s32 a3, s32 a4, s32 a5, s32 a6, s32 a7, s32 a8, s32 a9));

// 005307c0: copies `rows` rows of `bytes` bytes between two pixel buffers (dst/src row pitches are
// separate); the start is offset by (x, y) in each.
void __cdecl Bitmap_CopyRows(u8 *dst, u8 *src, s32 dstX, s32 dstY, s32 srcX, s32 srcY, u32 bytes, s32 rows,
                             s32 dstPitch, s32 srcPitch)
{
    dst += dstPitch * dstY + dstX;
    src += srcPitch * srcY + srcX;
    for (s32 n = rows; n > 0; n--) {
        Mem_Copy(dst, src, bytes);
        dst += dstPitch;
        src += srcPitch;
    }
}
RE_HOOK(0x005307C0, Bitmap_CopyRows);

// 00531f90: one pixel outline of a rectangle.
void __cdecl Bitmap_FrameRect(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color)
{
    Bitmap_HLine(bm, clip, x, y, w, color);
    Bitmap_VLine(bm, clip, x, y, h, color);
    Bitmap_VLine(bm, clip, x + w - 1, y, h, color);
    Bitmap_HLine(bm, clip, x, y + h - 1, w, color);
}
RE_HOOK(0x00531F90, Bitmap_FrameRect);

// 00533a05: forwards its ten arguments to Bitmap_StretchRow.
void __cdecl Bitmap_StretchRowWrap(s32 a0, s32 a1, s32 a2, s32 a3, s32 a4, s32 a5, s32 a6, s32 a7, s32 a8, s32 a9)
{
    Bitmap_StretchRow(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9);
}
RE_HOOK(0x00533A05, Bitmap_StretchRowWrap);
