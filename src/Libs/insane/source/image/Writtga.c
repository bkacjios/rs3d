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

#define DEFINE_PACK(NAME, ADDR, FN)                                     \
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
    }                                                                    \
    RE_HOOK(ADDR, NAME)

#define DEFINE_UNPACK(NAME, ADDR, FN)                                   \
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
    }                                                                    \
    RE_HOOK(ADDR, NAME)

// Unpack: the low bits are filled with ones (5 bit 31 -> 0xff), alpha 0xff.
static inline u32 Unpack555(u32 w) { return 0xff000000u | (((w >> 0) & 31) << 3 | 7) << 16 | (((w >> 5) & 31) << 3 | 7) << 8 | (((w >> 10) & 31) << 3 | 7); }
static inline u32 Unpack565(u32 w) { return 0xff000000u | (((w >> 0) & 31) << 3 | 7) << 16 | (((w >> 5) & 63) << 2 | 3) << 8 | (((w >> 11) & 31) << 3 | 7); }
// BGR variant: zero filled, alpha 0.
static inline u32 Unpack565BGR(u32 w) { return (((w >> 11) & 31) << 3) << 16 | (((w >> 5) & 63) << 2) << 8 | (((w >> 0) & 31) << 3); }

DEFINE_PACK(Bitmap_PackRow555, 0x00533DFC, Pack555);
DEFINE_UNPACK(Bitmap_UnpackRow555, 0x00533E76, Unpack555);
DEFINE_PACK(Bitmap_PackRow565, 0x00533EFA, Pack565);
DEFINE_UNPACK(Bitmap_UnpackRow565, 0x00533F74, Unpack565);
DEFINE_PACK(Bitmap_PackRow565BGR, 0x00533FF8, Pack565BGR);
DEFINE_UNPACK(Bitmap_UnpackRow565BGR, 0x00534065, Unpack565BGR);
