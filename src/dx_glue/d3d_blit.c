// Texture image converters used by d3dtex_ConvertImage (0x0057c8e0..0x00581030). Each one writes a converted
// copy of a source image into a locked DirectDraw surface and returns the advanced destination pointer.
#include <string.h>
#include "re/hook.h"
#include "platform/base.h"

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));

// 0057c8e0 (fastcall, ecx plane, edx width, stack height, log2Scale, planeMode; ret 0xc): build a width x height
// A8 buffer from an alpha plane by nearest-neighbour upsampling by 1 << log2Scale. planeMode & 1 selects a 4 bpp
// plane (high nibble first, each nibble n expanded to n | n << 4). The caller frees the buffer. Like the original, the
// horizontal pass writes whole runs of `scale` bytes, so a width that is not a multiple of the scale overruns the row.
u8* __fastcall hal_BlitExpandAlphaPlane(const u8* plane, u16 width, u16 height, u8 log2Scale, u32 planeMode)
{
    u8* out = gsys_malloc((u32)width * height, 0);
    u32 scale = 1u << (log2Scale & 31);
    u8* d = out;
    const u8* s = plane;
    bool nibbles = (planeMode & 1) != 0;
    for (u32 y = 0; y < height; y += scale) {
        for (u32 x = 0; x < width; x += nibbles ? scale * 2 : scale) {
            if (nibbles) {
                u8 hi = *s >> 4, lo = *s & 0xf;
                s++;
                memset(d, hi | (hi << 4), scale);
                d += scale;
                memset(d, lo | (lo << 4), scale);
                d += scale;
            } else {
                memset(d, *s++, scale);
                d += scale;
            }
        }
        for (u32 r = 1; r < scale; r++) {
            memcpy(d, d - width, width);
            d += width;
        }
    }
    return out;
}
RE_HOOK(0x0057c8e0, hal_BlitExpandAlphaPlane);

RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
#define g_halBlitInvertAlpha RE_GLOBAL(0x006d26fc, u8)

// An I4 nibble n expanded to a full byte.
static inline u8 nib8(u8 n) { return (u8)(n | (n << 4)); }

// 0057ce90 (fastcall, ecx dst, edx dstW, stack dstH, src, srcW, srcH, planeMode, alphaInfo; ret 0x18): I4 colour plus a
// separate alpha plane (alphaInfo[0] = plane, alphaInfo[1] = log2 of its scale) to AI88 (byte 0 intensity, byte 1
// alpha). Quirk kept: the expanded alpha plane has srcW bytes per row but is read with a stride of srcW rounded up
// to even.
void* __fastcall hal_BlitI4AlphaPlaneToAI88(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 planeMode,
                                            const u32* alphaInfo)
{
    u8* plane = hal_BlitExpandAlphaPlane((const u8*)alphaInfo[0], srcW, srcH, (u8)alphaInfo[1], planeMode);
    u32 pw = ((u32)srcW + 1) & 0xfffe;
    const u8* a = plane;
    for (u32 y = 0; y < srcH; y++) {
        if ((u16)pw) {
            for (u32 n = (pw + 1) >> 1; n; n--) {
                dst[0] = nib8(*src >> 4);
                dst[1] = a[0];
                dst[2] = nib8(*src & 0xf);
                dst[3] = a[1];
                src++;
                dst += 4;
                a += 2;
            }
        }
        dst += (dstW - pw) * 2;
    }
    gsys_free(plane);
    return dst;
}
RE_HOOK(0x0057ce90, hal_BlitI4AlphaPlaneToAI88);

// 0057cae0 (fastcall, ecx dst, edx dstW, stack dstH, src, srcW, srcH, keyIndex, flags; ret 0x18): I4 (two pixels per
// byte, high nibble first) to a byte per pixel (flag 8 clear) or AI88 (flag 8 set). Flag 4 makes alpha follow the
// intensity (inverted when g_halBlitInvertAlpha; with flag 8 clear only the low-nibble pixel is inverted and the
// result is a plain I byte pair, kept as in the original). A key index gives alpha 0 for pixels equal to *keyIndex >> 4.
// Returns the destination end.
void* __fastcall hal_BlitI4ToAI88(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, const u8* keyIndex, u32 flags)
{
    u32 pw = ((u32)srcW + 1) & 0xfffe;
    bool ai = (flags & 8) != 0;
    bool inv = g_halBlitInvertAlpha != 0;
    u8 k = keyIndex ? (u8)(*keyIndex >> 4) : 0;
    for (u32 y = 0; y < srcH; y++) {
        if ((u16)pw) {
            for (u32 n = (pw + 1) >> 1; n; n--) {
                u8 hi = *src >> 4, lo = *src & 0xf;
                src++;
                if (!ai) {
                    if (keyIndex) {
                        dst[0] = (u8)((hi != k ? 0xf0 : 0) | hi);
                        dst[1] = (u8)((lo != k ? 0xf0 : 0) | lo);
                    } else if (flags & 4) {
                        dst[0] = nib8(hi);
                        dst[1] = inv ? (u8)~nib8(lo) : nib8(lo);
                    } else {
                        dst[0] = nib8(hi);
                        dst[1] = nib8(lo);
                    }
                    dst += 2;
                } else if (keyIndex) {
                    dst[0] = nib8(hi);
                    dst[1] = hi != k ? 0xff : 0;
                    dst[2] = nib8(lo);
                    dst[3] = lo != k ? 0xff : 0;
                    dst += 4;
                } else if (flags & 4) {
                    dst[0] = nib8(hi);
                    dst[1] = inv ? (u8)~nib8(hi) : nib8(hi);
                    dst[2] = nib8(lo);
                    dst[3] = inv ? (u8)~nib8(lo) : nib8(lo);
                    dst += 4;
                } else {
                    dst[0] = nib8(hi);
                    dst[1] = nib8(lo);
                    dst += 2;
                }
            }
        }
        // the no-alpha forms keep a byte per pixel row pitch (the AI88 no-key no-flag form does too)
        bool wide = ai && (keyIndex || (flags & 4));
        dst += wide ? (dstW - pw) * 2 : (dstW - pw);
    }
    return dst;
}
RE_HOOK(0x0057cae0, hal_BlitI4ToAI88);

// ---- generic 16 / 32 bpp targets -------------------------------------------------------------------------------------
// The format table gives a shift and a bit count per channel; a channel value v becomes (v >> (8 - bits)) << shift.
// The shift counts are masked to five bits like the x86 shifts of the original.

typedef struct ChFmt {
    u8 rS, rB, gS, gB, bS, bB, aS, aB;
} ChFmt;

static inline u32 ch_pack(const ChFmt* f, u32 r, u32 g, u32 b, u32 a)
{
    return ((a >> ((8 - f->aB) & 31)) << (f->aS & 31)) | ((b >> ((8 - f->bB) & 31)) << (f->bS & 31)) |
           ((g >> ((8 - f->gB) & 31)) << (f->gS & 31)) | ((r >> ((8 - f->rB) & 31)) << (f->rS & 31));
}

// Produces the next destination pixel of a row.
typedef u32 (*PixFn)(void* state, const ChFmt* f);

static inline void px_store(u8* p, int bpp, u32 v)
{
    if (bpp == 1)
        *p = (u8)v;
    else if (bpp == 2)
        *(u16*)p = (u16)v;
    else
        *(u32*)p = v;
}
static inline u32 px_load(const u8* p, int bpp) { return bpp == 1 ? *p : bpp == 2 ? *(const u16*)p : *(const u32*)p; }

// Shared row loop of the I4/I8/IA/P4/P8/RGB converters: `count` pixels per source row are produced, a row shorter than
// dstW is padded with its last pixel, and when the source has fewer rows than dstH the last row is repeated. `bpp` is 2
// 1, 2 or 4. Faithful to the original, including the read of the pixel before dst for an empty row.
static void* blit_rows(u8* dst, u16 dstW, u16 dstH, u16 srcH, u16 count, int bpp, PixFn fn, void* st, const ChFmt* f)
{
    for (u32 y = 0; y < srcH; y++) {
        for (u32 x = 0; x < count; x++) {
            px_store(dst, bpp, fn(st, f));
            dst += bpp;
        }
        u32 last = px_load(dst - bpp, bpp);
        for (u32 x = count; x < dstW; x++) {
            px_store(dst, bpp, last);
            dst += bpp;
        }
    }
    if (srcH < dstH) {
        const u8* lastRow = dst - (u32)dstW * bpp;
        for (u32 y = srcH; y < dstH; y++) {
            memcpy(dst, lastRow, (u32)dstW * bpp);
            dst += (u32)dstW * bpp;
        }
    }
    return dst;
}

// Grey source (I4 or I8): the intensity feeds r, g and b; alpha is the intensity (inverted when g_halBlitInvertAlpha)
// or, with a key colour, 0 where the pixel equals the key in all three channels and 255 elsewhere.
typedef struct GreySt {
    const u8* src;
    u32 idx;          // pixel index within a row (I4 only)
    const u8* key;
    bool nibbles;
} GreySt;

static u32 grey_pixel(void* p, const ChFmt* f)
{
    GreySt* s = p;
    u8 v;
    if (s->nibbles) {
        u8 n;
        if ((s->idx & 1) == 0) {
            n = *s->src >> 4;
        } else {
            n = *s->src & 0xf;
            s->src++;
        }
        s->idx++;
        v = nib8(n);
    } else {
        v = *s->src++;
    }
    u8 a;
    if (!s->key)
        a = g_halBlitInvertAlpha ? (u8)~v : v;
    else
        a = (v == s->key[0] && v == s->key[1] && v == s->key[2]) ? 0 : 0xff;
    return ch_pack(f, v, v, v, a);
}

#define BLIT_ARGS_COMMON u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH
#define BLIT_FMT_ARGS u8 rShift, u8 rBits, u8 gShift, u8 gBits, u8 bShift, u8 bBits, u8 aShift, u8 aBits
#define BLIT_FMT ((ChFmt){rShift, rBits, gShift, gBits, bShift, bBits, aShift, aBits})

// 0057f740 / 0057fb70 (I4) and 0057f960 / 0057fdb0 (I8): grey image to a generic 16 or 32 bpp format. All four are
// fastcall: ecx dst, edx dstW, then stack dstH, src, srcW, srcH, the eight channel parameters, keyRGB, flags (unused);
// ret 0x38.
void* __fastcall hal_BlitI4To16(BLIT_ARGS_COMMON, BLIT_FMT_ARGS, const u8* keyRGB, u32 flags)
{
    ChFmt f = BLIT_FMT;
    GreySt st = {src, 0, keyRGB, true};
    return blit_rows(dst, dstW, dstH, srcH, (u16)((srcW + 1) & 0xfffe), 2, grey_pixel, &st, &f);
}
RE_HOOK(0x0057f740, hal_BlitI4To16);

void* __fastcall hal_BlitI4To32(BLIT_ARGS_COMMON, BLIT_FMT_ARGS, const u8* keyRGB, u32 flags)
{
    ChFmt f = BLIT_FMT;
    GreySt st = {src, 0, keyRGB, true};
    return blit_rows(dst, dstW, dstH, srcH, (u16)((srcW + 1) & 0xfffe), 4, grey_pixel, &st, &f);
}
RE_HOOK(0x0057fb70, hal_BlitI4To32);

void* __fastcall hal_BlitI8To16(BLIT_ARGS_COMMON, BLIT_FMT_ARGS, const u8* keyRGB, u32 flags)
{
    ChFmt f = BLIT_FMT;
    GreySt st = {src, 0, keyRGB, false};
    return blit_rows(dst, dstW, dstH, srcH, srcW, 2, grey_pixel, &st, &f);
}
RE_HOOK(0x0057f960, hal_BlitI8To16);

void* __fastcall hal_BlitI8To32(BLIT_ARGS_COMMON, BLIT_FMT_ARGS, const u8* keyRGB, u32 flags)
{
    ChFmt f = BLIT_FMT;
    GreySt st = {src, 0, keyRGB, false};
    return blit_rows(dst, dstW, dstH, srcH, srcW, 4, grey_pixel, &st, &f);
}
RE_HOOK(0x0057fdb0, hal_BlitI8To32);

// 0057cf50 / 0057d150: I4 colour plus alpha plane to a generic 16 or 32 bpp format (ecx dst, edx dstW, stack dstH, src,
// srcW, srcH, eight channel parameters, planeMode, alphaInfo; ret 0x38). The alpha plane has srcW bytes per row but is read with
// a stride of srcW rounded up to even, as in hal_BlitI4AlphaPlaneToAI88.
void* __fastcall hal_BlitI4AlphaPlaneTo16(BLIT_ARGS_COMMON, BLIT_FMT_ARGS, u32 planeMode, const u32* alphaInfo)
{
    u8* plane = hal_BlitExpandAlphaPlane((const u8*)alphaInfo[0], srcW, srcH, (u8)alphaInfo[1], planeMode);
    ChFmt f = BLIT_FMT;
    u32 pw = ((u32)srcW + 1) & 0xfffe;
    const u8* a = plane;
    for (u32 y = 0; y < srcH; y++) {
        if ((u16)pw) {
            for (u32 n = (pw + 1) >> 1; n; n--) {
                u8 hi = nib8(*src >> 4), lo = nib8(*src & 0xf);
                src++;
                ((u16*)dst)[0] = (u16)ch_pack(&f, hi, hi, hi, a[0]);
                ((u16*)dst)[1] = (u16)ch_pack(&f, lo, lo, lo, a[1]);
                dst += 4;
                a += 2;
            }
        }
        dst += (dstW - pw) * 2;
    }
    gsys_free(plane);
    return dst;
}
RE_HOOK(0x0057cf50, hal_BlitI4AlphaPlaneTo16);

void* __fastcall hal_BlitI4AlphaPlaneTo32(BLIT_ARGS_COMMON, BLIT_FMT_ARGS, u32 planeMode, const u32* alphaInfo)
{
    u8* plane = hal_BlitExpandAlphaPlane((const u8*)alphaInfo[0], srcW, srcH, (u8)alphaInfo[1], planeMode);
    ChFmt f = BLIT_FMT;
    u32 pw = ((u32)srcW + 1) & 0xfffe;
    const u8* a = plane;
    for (u32 y = 0; y < srcH; y++) {
        if ((u16)pw) {
            for (u32 n = (pw + 1) >> 1; n; n--) {
                u8 hi = nib8(*src >> 4), lo = nib8(*src & 0xf);
                src++;
                ((u32*)dst)[0] = ch_pack(&f, hi, hi, hi, a[0]);
                ((u32*)dst)[1] = ch_pack(&f, lo, lo, lo, a[1]);
                dst += 8;
                a += 2;
            }
        }
        dst += (dstW - pw) * 4;
    }
    gsys_free(plane);
    return dst;
}
RE_HOOK(0x0057d150, hal_BlitI4AlphaPlaneTo32);

// ---- 8 bit and AI44 / AI88 targets ----------------------------------------------------------------------------------

// 0057e3a0 (ecx dst, edx dstW, stack dstH, src, srcW, srcH, planeMode, alphaInfo; ret 0x18): I8 plus alpha plane to AI88.
void* __fastcall hal_BlitI8AlphaPlaneToAI88(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 planeMode,
                                            const u32* alphaInfo)
{
    u8* plane = hal_BlitExpandAlphaPlane((const u8*)alphaInfo[0], srcW, srcH, (u8)alphaInfo[1], planeMode);
    const u8* a = plane;
    for (u32 y = 0; y < srcH; y++) {
        for (u32 x = 0; x < srcW; x++) {
            dst[0] = *src++;
            dst[1] = *a++;
            dst += 2;
        }
        dst += ((u32)dstW - srcW) * 2;
    }
    gsys_free(plane);
    return dst;
}
RE_HOOK(0x0057e3a0, hal_BlitI8AlphaPlaneToAI88);

// 0057e430 (same arguments; ret 0x18): I8 plus alpha plane to AI44 (alpha in the high nibble, intensity in the low).
void* __fastcall hal_BlitI8AlphaPlaneToAI44(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 planeMode,
                                            const u32* alphaInfo)
{
    u8* plane = hal_BlitExpandAlphaPlane((const u8*)alphaInfo[0], srcW, srcH, (u8)alphaInfo[1], planeMode);
    const u8* a = plane;
    for (u32 y = 0; y < srcH; y++) {
        for (u32 x = 0; x < srcW; x++) {
            *dst++ = (u8)((*src++ >> 4) | (*a++ & 0xf0));
        }
        dst += (u32)dstW - srcW;
    }
    gsys_free(plane);
    return dst;
}
RE_HOOK(0x0057e430, hal_BlitI8AlphaPlaneToAI44);

// 0057e920 (ecx dst, edx dstW, stack dstH, src, srcW, srcH, unused; ret 0x14): u16 copy. With g_halBlitInvertAlpha the
// XOR 0xff hits the intensity byte (byte 0), not the alpha; kept from the original.
void* __fastcall hal_BlitIA88ToAI88(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 unused)
{
    for (u32 y = 0; y < srcH; y++) {
        for (u32 x = 0; x < srcW; x++) {
            u16 v = *(const u16*)src;
            src += 2;
            *(u16*)dst = g_halBlitInvertAlpha ? (u16)(v ^ 0xff) : v;
            dst += 2;
        }
        dst += ((u32)dstW - srcW) * 2;
    }
    return dst;
}
RE_HOOK(0x0057e920, hal_BlitIA88ToAI88);

// 0057e140 (as above; ret 0x14): IA44 (intensity in the high nibble, alpha in the low) to AI88, alpha optionally inverted.
void* __fastcall hal_BlitIA44ToAI88(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 unused)
{
    for (u32 y = 0; y < srcH; y++) {
        for (u32 x = 0; x < srcW; x++) {
            u8 b = *src++;
            u8 a = nib8(b & 0xf);
            dst[0] = nib8(b >> 4);
            dst[1] = g_halBlitInvertAlpha ? (u8)~a : a;
            dst += 2;
        }
        dst += ((u32)dstW - srcW) * 2;
    }
    return dst;
}
RE_HOOK(0x0057e140, hal_BlitIA44ToAI88);

// 0057e0b0 (as above; ret 0x14): IA88 (byte 0 intensity, byte 1 alpha) to AI44, alpha optionally inverted.
void* __fastcall hal_BlitIA88ToAI44(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 unused)
{
    for (u32 y = 0; y < srcH; y++) {
        for (u32 x = 0; x < srcW; x++) {
            u8 i = src[0];
            u8 a = g_halBlitInvertAlpha ? (u8)~src[1] : src[1];
            src += 2;
            *dst++ = (u8)((a & 0xf0) | (i >> 4));
        }
        dst += (u32)dstW - srcW;
    }
    return dst;
}
RE_HOOK(0x0057e0b0, hal_BlitIA88ToAI44);

// ---- padded byte / AI88 targets -------------------------------------------------------------------------------------

typedef struct NibSt {
    const u8* src;
    u32 idx;
    bool invOdd;
} NibSt;

// I4 -> AI44 pixel with alpha following the intensity (nibble expanded to a byte). Only the second nibble of a byte is
// inverted, a quirk of the original.
static u32 i4_ai44_pixel(void* p, const ChFmt* f)
{
    NibSt* s = p;
    u8 n;
    bool odd = (s->idx & 1) != 0;
    if (!odd) {
        n = *s->src >> 4;
    } else {
        n = *s->src & 0xf;
        s->src++;
    }
    s->idx++;
    u8 v = nib8(n);
    return (odd && g_halBlitInvertAlpha) ? (u8)~v : v;
}

// 0057d390 (fastcall, ecx dst, edx dstW, stack dstH, src, srcW, srcH, keyIndex, flags; ret 0x18): I4 to AI44. Without a
// key or flag 4 the source bytes are copied unchanged (no pitch skip). Flag 4 makes alpha follow the intensity and
// pads rows / rows to dstW x dstH with the last byte. A key gives alpha 0xf (0 where the nibble equals *key >> 4).
void* __fastcall hal_BlitI4ToAI44(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, const u8* keyIndex, u32 flags)
{
    u32 pw = ((u32)srcW + 1) & 0xfffe;
    if (!keyIndex) {
        if (!(flags & 4)) {
            for (u32 y = 0; y < srcH; y++)
                for (u32 n = (u16)pw ? (pw + 1) >> 1 : 0; n; n--)
                    *dst++ = *src++;
            return dst;
        }
        NibSt st = {src, 0, true};
        return blit_rows(dst, dstW, dstH, srcH, (u16)pw, 1, i4_ai44_pixel, &st, NULL);
    }
    u8 k = *keyIndex >> 4;
    for (u32 y = 0; y < srcH; y++) {
        if ((u16)pw) {
            for (u32 n = (pw + 1) >> 1; n; n--) {
                u8 hi = *src >> 4, lo = *src & 0xf;
                src++;
                dst[0] = (u8)((hi != k ? 0xf0 : 0) | hi);
                dst[1] = (u8)((lo != k ? 0xf0 : 0) | lo);
                dst += 2;
            }
        }
        dst += dstW - pw;
    }
    return dst;
}
RE_HOOK(0x0057d390, hal_BlitI4ToAI44);

// 0057dea0 (ecx dst, edx dstW, stack dstH, src, srcW, srcH, unused; ret 0x14): IA44 to AI44, which swaps the nibbles
// (alpha inverted when g_halBlitInvertAlpha), padded to dstW x dstH with the last byte.
static u32 ia44_swap_pixel(void* p, const ChFmt* f)
{
    const u8** s = p;
    u8 b = *(*s)++;
    return g_halBlitInvertAlpha ? (u8)((b >> 4) | ((b ^ 0xf) << 4)) : (u8)((b >> 4) | (b << 4));
}
void* __fastcall hal_BlitIA44ToAI44(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 unused)
{
    return blit_rows(dst, dstW, dstH, srcH, srcW, 1, ia44_swap_pixel, &src, NULL);
}
RE_HOOK(0x0057dea0, hal_BlitIA44ToAI44);

// 0057e200 (ecx dst, edx dstW, stack dstH, src, srcW, srcH, keyIndex, flags; ret 0x18): I8 to I8 copy (no key, flag 4
// clear), AI88 with alpha = intensity padded to dstW x dstH (flag 4) or AI88 with alpha 0 where the pixel equals
// *keyIndex (key).
static u32 i8_ai88_pixel(void* p, const ChFmt* f)
{
    const u8** s = p;
    u8 v = *(*s)++;
    return (u32)v | ((u32)v << 8);
}
void* __fastcall hal_BlitI8ToAI88(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, const u8* keyIndex, u32 flags)
{
    if (!keyIndex) {
        if (flags & 4)
            return blit_rows(dst, dstW, dstH, srcH, srcW, 2, i8_ai88_pixel, &src, NULL);
        for (u32 y = 0; y < srcH; y++) {
            for (u32 x = 0; x < srcW; x++)
                *dst++ = *src++;
            dst += (u32)dstW - srcW;
        }
        return dst;
    }
    for (u32 y = 0; y < srcH; y++) {
        for (u32 x = 0; x < srcW; x++) {
            u8 v = *src++;
            dst[0] = v;
            dst[1] = v != *keyIndex ? 0xff : 0;
            dst += 2;
        }
        dst += ((u32)dstW - srcW) * 2;
    }
    return dst;
}
RE_HOOK(0x0057e200, hal_BlitI8ToAI88);

// 0057d5c0 (same arguments; ret 0x18): I8 to AI44. Two source pixels are consumed per step. Without a key or flag 4 the
// high nibbles are packed two per byte; flag 4 gives AI44 with alpha following the intensity (the original's odd pixel
// of a pair ends up with a low nibble of 0xf when inverting); a key gives alpha 0xf except where the high nibble
// equals the key's.
void* __fastcall hal_BlitI8ToAI44(u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, const u8* keyIndex, u32 flags)
{
    u32 steps = ((u32)srcW + 1) >> 1;
    for (u32 y = 0; y < srcH; y++) {
        if (!keyIndex && !(flags & 4)) {
            for (u32 n = srcW ? steps : 0; n; n--) {
                *dst++ = (u8)((src[0] >> 4) | (src[1] & 0xf0));
                src += 2;
            }
            dst += (s32)((u32)dstW - srcW) >> 1;
        } else if (!keyIndex) {
            for (u32 n = srcW ? steps : 0; n; n--) {
                u8 a = src[0] >> 4, b = src[1] >> 4;
                dst[0] = nib8(a);
                u8 hi = g_halBlitInvertAlpha ? (u8)~(b << 4) : (u8)(b << 4);
                dst[1] = (u8)(hi | b);
                src += 2;
                dst += 2;
            }
            dst += (u32)dstW - srcW;
        } else {
            u8 k = *keyIndex >> 4;
            for (u32 n = srcW ? steps : 0; n; n--) {
                u8 a = src[0] >> 4, b = src[1] >> 4;
                dst[0] = (u8)((a != k ? 0xf0 : 0) | a);
                dst[1] = (u8)((b != k ? 0xf0 : 0) | b);
                src += 2;
                dst += 2;
            }
            dst += (u32)dstW - srcW;
        }
    }
    return dst;
}
RE_HOOK(0x0057d5c0, hal_BlitI8ToAI44);
