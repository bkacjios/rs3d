// INSANE "Blocky16" SMUSH frame decoder (FLOBDEC=insane_blocky16, chunk tag 'Bl16') and the
// generic bitmap blit / pixel format conversion routines that live in the same object file.
// Original: F:\btm\INSANE\source\FLOBJECT\D_bloc16.c. Format: decomp/docs/smush.md section 5.
#include <stdarg.h>
#include "re/hook.h"
#include "Libs/insane/source/ANIMATE/video.h"

#include <string.h>

// ---- original callees (other areas) ----
RE_FUNC(0x005506D0, void, __cdecl, Mem_Copy, (void *dst, const void *src, s32 n));
RE_FUNC(0x00550B60, void, __cdecl, Mem_Set, (void *dst, u8 value, s32 n));
RE_FUNC(0x00550B80, void, __cdecl, Rle_Decode, (u8 *dst, const u8 *src, s32 n));
RE_FUNC(0x00550BBB, void, __cdecl, Rle_Begin, (const u8 *src));
RE_FUNC(0x00550BD7, u32, __cdecl, Rle_GetByte, (void));
RE_FUNC(0x00550BD2, void, __cdecl, Rle_End, (void));
RE_FUNC(0x004EA239, void, __cdecl, Mem_CopyFast, (void *dst, const void *src, s32 n));
// Fills count pixels of bm's format with the pixel at `pixel`.
RE_FUNC(0x00533AE0, void, __cdecl, Image_FillPixels, (void *dst, InsaneBitmap *bm, s32 count, const void *pixel));
// Copies a rectangle of rowBytes x rows; the four zero arguments are unused offsets.
RE_FUNC(0x005307C0, void, __cdecl, Image_CopyRect,
        (u8 *dst, const u8 *src, s32 a3, s32 a4, s32 a5, s32 a6, s32 rowBytes, s32 rows,
         s32 dstPitch, s32 srcPitch));
// Expand 8-bit / 16-bit pixels through a lookup table into outBytes-sized pixels.
RE_FUNC(0x00533CA4, void, __cdecl, Image_Lookup8, (u8 *dst, const u8 *src, s32 count, s32 outBytes, const void *lookup));
RE_FUNC(0x00533D46, void, __cdecl, Image_Lookup16, (u8 *dst, const u8 *src, s32 count, s32 outBytes, const void *lookup));
// 555 / 565 fast paths: RGB(A) bytes <-> 16-bit pixels.
RE_FUNC(0x00533E76, void, __cdecl, Image_Unpack555, (u8 *rgba, const u8 *src, s32 count));
RE_FUNC(0x00534065, void, __cdecl, Image_Unpack565Bgr, (u8 *rgba, const u8 *src, s32 count));
RE_FUNC(0x00533F74, void, __cdecl, Image_Unpack565, (u8 *rgba, const u8 *src, s32 count));
RE_FUNC(0x00533DFC, void, __cdecl, Image_Pack555, (u8 *dst, const u8 *rgba, s32 count));
RE_FUNC(0x00533FF8, void, __cdecl, Image_Pack565Bgr, (u8 *dst, const u8 *rgba, s32 count));
RE_FUNC(0x00533EFA, void, __cdecl, Image_Pack565, (u8 *dst, const u8 *rgba, s32 count));

// ---- globals ----
RE_VAR(0x006B9E48, LecShareHost *, g_bl16Host);
RE_VAR_DEF(0x006B9E48, 0x4, LecShareHost *, g_bl16Host);
RE_VAR(0x006B9E4C, void *, g_bl16HostParam);
RE_VAR_DEF(0x006B9E4C, 0x4, void *, g_bl16HostParam);
RE_VAR(0x006B9E40, MemoryVtbl *, g_bl16Memory);
RE_VAR_DEF(0x006B9E40, 0x4, MemoryVtbl *, g_bl16Memory);
RE_VAR(0x006B9E44, BitmapVtbl *, g_bl16BitmapApi);
RE_VAR_DEF(0x006B9E44, 0x4, BitmapVtbl *, g_bl16BitmapApi);
RE_VAR(0x006B9E50, Bl16BlitFn, g_bl16BlitHook);
RE_VAR_DEF(0x006B9E50, 0x4, Bl16BlitFn, g_bl16BlitHook);
RE_VAR(0x006B9E54, InsaneBitmap *, g_bl16LastBitmap);
RE_VAR_DEF(0x006B9E54, 0x4, InsaneBitmap *, g_bl16LastBitmap);
RE_VAR(0x006B9E58, u16 *, g_bl16CurBuf);
RE_VAR_DEF(0x006B9E58, 0x4, u16 *, g_bl16CurBuf);
RE_VAR(0x006B9E5C, u16 *, g_bl16PixelLookup);
RE_VAR_DEF(0x006B9E5C, 0x4, u16 *, g_bl16PixelLookup);
#define g_bl16LookupRedShift  RE_GLOBAL(0x006B9E60, s32)
#define g_bl16LookupGreenShift RE_GLOBAL(0x006B9E64, s32)
#define g_bl16LookupBlueShift RE_GLOBAL(0x006B9E68, s32)
#define g_bl16BitmapType      RE_GLOBAL(0x006B9E6C, s32)
RE_VAR(0x006B9E70, InsaneBitmap *, g_bl16BitmapA);
RE_VAR_DEF(0x006B9E70, 0x4, InsaneBitmap *, g_bl16BitmapA);
RE_VAR(0x006B9E74, InsaneBitmap *, g_bl16BitmapB);
RE_VAR_DEF(0x006B9E74, 0x4, InsaneBitmap *, g_bl16BitmapB);
RE_VAR(0x006B9E78, InsaneBitmap *, g_bl16BitmapC);
RE_VAR_DEF(0x006B9E78, 0x4, InsaneBitmap *, g_bl16BitmapC);
#define g_bl16PixelCount      RE_GLOBAL(0x006B9E7C, s32)
RE_VAR(0x006B9E80, u16 *, g_bl16Shown);
RE_VAR_DEF(0x006B9E80, 0x4, u16 *, g_bl16Shown);
#define g_bl16EmptyString     RE_ARRAY(0x006B9E84, char)
RE_VAR(0x007086C0, u16 *, g_bl16DeltaBuf0);
RE_VAR_DEF(0x007086C0, 0x4, u16 *, g_bl16DeltaBuf0);
RE_VAR(0x00720AE0, u16 *, g_bl16DeltaBuf1);
RE_VAR_DEF(0x00720AE0, 0x4, u16 *, g_bl16DeltaBuf1);
#define g_bl16PrevSeq         RE_GLOBAL(0x00635A30, s32)
#define g_bl16TableWidth      RE_GLOBAL(0x0063592C, s32)
#define g_bl16MotionVectors   RE_ARRAY(0x00635530, s16)    // 255 (x, y) pairs
#define g_bl16Glyph4X         RE_ARRAY(0x00635930, s32)
#define g_bl16Glyph4Y         RE_ARRAY(0x00635970, s32)
#define g_bl16Glyph8X         RE_ARRAY(0x006359B0, s32)
#define g_bl16Glyph8Y         RE_ARRAY(0x006359F0, s32)
#define g_bl16MvOffsetTable   RE_ARRAY(0x00728B00, s16)
#define g_bl16Glyph4          RE_ARRAY(0x00720B00, Bl16Glyph4)
#define g_bl16Glyph8          RE_ARRAY(0x007086E0, Bl16Glyph8)
RE_VAR(0x00635500, LecModule, g_bl16Module);
RE_VAR(0x00635510, FlobdecVtbl, g_bl16Flobdec);
#define g_bitMaskTable        RE_ARRAY(0x00635CB0, u32)
#define g_bitmapBlendSrcRows  RE_ARRAY(0x006B9E88, u8)
#define g_bitmapBlendDstRows  RE_ARRAY(0x006BC688, u8)
#define g_bitmapBlendDepth    RE_GLOBAL(0x006BEE88, s32)
#define g_bitmapConvertToggle RE_GLOBAL(0x006BEE8C, u32)
#define g_bitmapConvertScratch RE_ARRAY(0x00728D00, u8)

// Original strings (MEMORY service file/line tags and service names).
#define s_D_bloc16_alloc      RE_ARRAY(0x00635C54, const char) // "F:\btm\INSANE\source\FLOBJECT\D_bloc16.c"
#define s_D_bloc16_free       RE_ARRAY(0x00635C80, const char)
#define s_Bl16_ShortName      RE_ARRAY(0x00635B48, const char)
#define s_Bl16_LongName       RE_ARRAY(0x00635B58, const char)
#define s_Bl16_Description    RE_ARRAY(0x00635B84, const char)

// Forward declarations
u32 __cdecl Bl16_Decode(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 *palette,
                        const Bl16Header *hdr, u32 flags);
void __cdecl Bl16_Reset(void);
void __cdecl Bl16_FreeBuffers(void);
void __cdecl Bitmap_BlitLookup(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src,
                               u32 *palette, const void *lookup);
s32 __cdecl Bitmap_ConvertPixels(const u8 *src, InsaneBitmap *srcBm, s32 count, u32 *palette,
                                 u8 *dst, InsaneBitmap *dstBm, const void *lookup);
s32 __cdecl Bitmap_UnpackToRGBA(const u8 *src, InsaneBitmap *bm, s32 count, u32 *palette, u8 *rgba);
s32 __cdecl Bitmap_PackFromRGBA(u8 *dst, InsaneBitmap *bm, s32 count, u32 *palette, const u8 *rgba);
s32 __cdecl Bitmap_BuildPaletteLookup(InsaneBitmap *src, InsaneBitmap *dst, void *lookup, u32 *palette);

// ======================================================================================
// Module
// ======================================================================================

// @ 0x0052C5A0  Bl16_Register
s32 __cdecl Bl16_Register(LecShareHost *host, void *param)
{
    g_bl16Host = host;
    g_bl16HostParam = param;
    g_bl16Host->Publish((char *)"LECMODULE=insane_blocky16_flobdec", &g_bl16Module);
    g_bl16Host->Publish((char *)"FLOBDEC=insane_blocky16", &g_bl16Flobdec);
    return 0;
}
RE_HOOK(0x0052C5A0, Bl16_Register);

// @ 0x0052C5E1  Bl16_Config
// Tag list terminated by 0. 1: set the blit hook, 2: read it, 3: read the last shown bitmap.
s32 __cdecl Bl16_Config(s32 tag, ...)
{
    // (tag, value) pairs. The original walks the stack from &tag; va_arg does the same on any ABI.
    va_list ap;
    va_start(ap, tag);
    while (tag != 0) {
        void *arg = va_arg(ap, void *);
        if (tag == 1)
            g_bl16BlitHook = (Bl16BlitFn)arg;
        else if (tag == 2)
            *(Bl16BlitFn *)arg = g_bl16BlitHook;
        else if (tag == 3)
            *(InsaneBitmap **)arg = g_bl16LastBitmap;
        else {
            va_end(ap);
            return -1;
        }
        tag = va_arg(ap, s32);
    }
    va_end(ap);
    return 0;
}
RE_HOOK(0x0052C5E1, Bl16_Config);

// @ 0x0052C68E  Bl16_Unregister
void __cdecl Bl16_Unregister(void)
{
    g_bl16Host->Unpublish("FLOBDEC=insane_blocky16");
    g_bl16Host->Unpublish("LECMODULE=insane_blocky16_flobdec");
}
RE_HOOK(0x0052C68E, Bl16_Unregister);

// @ 0x0052C6B4  Bl16_Startup
s32 __cdecl Bl16_Startup(void)
{
    g_bl16BitmapApi = (BitmapVtbl *)g_bl16Host->Acquire("BITMAP.clear", (const char *)g_bl16HostParam);
    g_bl16Memory = (MemoryVtbl *)g_bl16Host->Acquire("MEMORY.workspace", (const char *)g_bl16HostParam);
    if (g_bl16BitmapApi == 0) {
        g_bl16Host->Error("FlobDec Blocky16 Module: Cannot allocate bitmap services.");
        return -1;
    }
    if (g_bl16Memory == 0) {
        g_bl16Host->Error("FlobDec Blocky16 Module: Cannot allocate memory services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x0052C6B4, Bl16_Startup);

// @ 0x0052C731  Bl16_Shutdown
void __cdecl Bl16_Shutdown(void)
{
    Bl16_Reset();
    g_bl16Host->Release(g_bl16BitmapApi);
    g_bl16Host->Release(g_bl16Memory);
}
RE_HOOK(0x0052C731, Bl16_Shutdown);

// @ 0x0052C75F  Bl16_Describe
const char *__cdecl Bl16_Describe(s32 what)
{
    if (what == 0)
        return s_Bl16_ShortName;       // "Blocky16 Tile"
    if (what == 1)
        return s_Bl16_LongName;        // "Decompresses a block16 tile video..."
    if (what == 2)
        return s_Bl16_Description;     // "This module decompresses the blo..."
    return g_bl16EmptyString;
}
RE_HOOK(0x0052C75F, Bl16_Describe);

// @ 0x0052C79B  Bl16_GetTag
u32 __cdecl Bl16_GetTag(void)
{
    return 0x426C3136; // 'Bl16'
}
RE_HOOK(0x0052C79B, Bl16_GetTag);

// @ 0x0052C7A5  Bl16_GetFlags
u32 __cdecl Bl16_GetFlags(void)
{
    return 0;
}
RE_HOOK(0x0052C7A5, Bl16_GetFlags);

// @ 0x0052C7AC  Bl16_Reset
void __cdecl Bl16_Reset(void)
{
    Bl16_FreeBuffers();
}
RE_HOOK(0x0052C7AC, Bl16_Reset);

// ======================================================================================
// Tables
// ======================================================================================

// @ 0x0052CB19  Bl16_BuildOffsetTables
// Converts the motion vectors and the glyph cell lists into pixel offsets for `width`.
void __cdecl Bl16_BuildOffsetTables(s32 width)
{
    if (width == g_bl16TableWidth)
        return;
    g_bl16TableWidth = width;
    s16 w = (s16)width;
    for (s32 i = 0; i < 255; i++)
        g_bl16MvOffsetTable[i] = (s16)(g_bl16MotionVectors[i * 2 + 1] * w + g_bl16MotionVectors[i * 2]);
    for (s32 g = 0; g < 256; g++) {
        Bl16Glyph4 *g4 = &g_bl16Glyph4[g];
        for (s32 i = 0; i < g4->count0; i++)
            g4->offsets0[i] = (u16)((s16)(g4->cells0[i] >> 2) * w + (g4->cells0[i] & 3));
        for (s32 i = 0; i < g4->count1; i++)
            g4->offsets1[i] = (u16)((s16)(g4->cells1[i] >> 2) * w + (g4->cells1[i] & 3));
        Bl16Glyph8 *g8 = &g_bl16Glyph8[g];
        for (s32 i = 0; i < g8->count0; i++)
            g8->offsets0[i] = (u16)((s16)(g8->cells0[i] >> 3) * w + (g8->cells0[i] & 7));
        for (s32 i = 0; i < g8->count1; i++)
            g8->offsets1[i] = (u16)((s16)(g8->cells1[i] >> 3) * w + (g8->cells1[i] & 7));
    }
}
RE_HOOK(0x0052CB19, Bl16_BuildOffsetTables);

// Edge class of glyph point i: 0 top, 1 bottom, 2 left, 3 right, 4 inside.
static s32 GlyphEdge(const s32 *xs, const s32 *ys, s32 i, s32 n)
{
    if (ys[i] == 0)
        return 0;
    if (ys[i] == n - 1)
        return 1;
    if (xs[i] == 0)
        return 2;
    if (xs[i] == n - 1)
        return 3;
    return 4;
}

static s32 Abs(s32 v) { return v < 0 ? -v : v; }

// @ 0x0052CD87  Bl16_BuildGlyphTable
// Builds the 256 glyphs of size n (4 or 8). Glyph a * 16 + b: a line between edge points b and
// a, with the pixels on one side of it set (side chosen from the edges the points lie on).
// Set pixels go to list 0 (first colour), the others to list 1.
void __cdecl Bl16_BuildGlyphTable(s32 n)
{
    const s32 *xs = 0;
    const s32 *ys = 0;
    s32 glyph = 0;
    s32 mask[64];

    if (n == 8) {
        xs = g_bl16Glyph8X;
        ys = g_bl16Glyph8Y;
        for (s32 i = 0; i < 256; i++)
            g_bl16Glyph8[i].count0 = 0;
        for (s32 i = 0; i < 256; i++)
            g_bl16Glyph8[i].count1 = 0;
    }
    if (n == 4) {
        xs = g_bl16Glyph4X;
        ys = g_bl16Glyph4Y;
        for (s32 i = 0; i < 256; i++)
            g_bl16Glyph4[i].count0 = 0;
        for (s32 i = 0; i < 256; i++)
            g_bl16Glyph4[i].count1 = 0;
    }

    for (s32 a = 0; a < 16; a++) {
        for (s32 b = 0; b < 16; b++) {
            s32 ea = GlyphEdge(xs, ys, a, n);
            s32 eb = GlyphEdge(xs, ys, b, n);
            for (s32 k = n * n; k != 0; k--)
                mask[k - 1] = 0;

            s32 dx = Abs(xs[a] - xs[b]);
            s32 dy = Abs(ys[a] - ys[b]);
            s32 len = dy < dx ? dx : dy;
            for (s32 t = 0; t < len + 1; t++) {
                s32 px, py;
                if (len + 1 < 2) {
                    px = xs[a];
                    py = ys[a];
                } else {
                    px = (xs[a] * t + xs[b] * (len - t) + (len >> 1)) / len;
                    py = (ys[a] * t + ys[b] * (len - t) + (len >> 1)) / len;
                }
                mask[py * n + px] = 1;
                if ((ea == 2 && eb == 3) || (eb == 2 && ea == 3) || (ea == 0 && eb != 1) ||
                    (eb == 0 && ea != 1)) {
                    for (s32 k = py; k >= 0; k--)
                        mask[k * n + px] = 1;                 // up
                } else if ((ea == 1 && eb != 0) || (eb == 1 && ea != 0)) {
                    for (s32 k = py; k < n; k++)
                        mask[k * n + px] = 1;                 // down
                } else if ((ea == 0 && eb == 1) || (eb == 0 && ea == 1) || (ea == 3 && eb != 2) ||
                           (eb == 3 && ea != 2)) {
                    for (s32 k = px; k < n; k++)
                        mask[py * n + k] = 1;                 // right
                } else if ((ea == 2 && eb != 3) || (eb == 2 && ea != 3)) {
                    for (s32 k = px; k >= 0; k--)
                        mask[py * n + k] = 1;                 // left
                }
            }

            if (n == 8) {
                Bl16Glyph8 *g8 = &g_bl16Glyph8[glyph];
                for (s32 k = 64; k-- != 0;) {
                    if (mask[k] == 0)
                        g8->cells1[g8->count1++] = (u8)k;
                    else
                        g8->cells0[g8->count0++] = (u8)k;
                }
            } else if (n == 4) {
                Bl16Glyph4 *g4 = &g_bl16Glyph4[glyph];
                for (s32 k = 16; k-- != 0;) {
                    if (mask[k] == 0)
                        g4->cells1[g4->count1++] = (u8)k;
                    else
                        g4->cells0[g4->count0++] = (u8)k;
                }
            }
            glyph++;
        }
    }
}
RE_HOOK(0x0052CD87, Bl16_BuildGlyphTable);

// ======================================================================================
// Buffers
// ======================================================================================

// @ 0x0052C839  Bl16_AllocBuffers
s32 __cdecl Bl16_AllocBuffers(s32 width, s32 height, s32 bitmapType)
{
    g_bl16PixelCount = width * height;
    Bl16_BuildGlyphTable(4);
    Bl16_BuildGlyphTable(8);
    g_bl16LookupRedShift = 0;
    g_bl16LookupGreenShift = 0;
    g_bl16LookupBlueShift = 0;

    s32 err = g_bl16BitmapApi->Create(&g_bl16BitmapA, width, height, bitmapType);
    if (err == 0) {
        err = g_bl16BitmapApi->Create(&g_bl16BitmapB, width, height, bitmapType);
        if (err == 0) {
            err = g_bl16BitmapApi->Create(&g_bl16BitmapC, width, height, bitmapType);
            if (err == 0) {
                g_bl16BitmapType = bitmapType;
                g_bl16DeltaBuf0 = (u16 *)g_bl16BitmapA->bits;
                g_bl16DeltaBuf1 = (u16 *)g_bl16BitmapB->bits;
                g_bl16CurBuf = (u16 *)g_bl16BitmapC->bits;
                Mem_Set(g_bl16DeltaBuf0, 0, g_bl16PixelCount << 1);
                Mem_Set(g_bl16DeltaBuf1, 0, g_bl16PixelCount << 1);
                Mem_Set(g_bl16CurBuf, 0, g_bl16PixelCount << 1);
                g_bl16PixelLookup = (u16 *)g_bl16Memory->Alloc(0x20000, s_D_bloc16_alloc, 0x148);
                err = (g_bl16PixelLookup != 0) - 1;
                if (err == 0)
                    return 0;
                g_bl16BitmapApi->Free(&g_bl16BitmapC);
            }
            g_bl16BitmapApi->Free(&g_bl16BitmapB);
        }
        g_bl16BitmapApi->Free(&g_bl16BitmapA);
    }
    return err;
}
RE_HOOK(0x0052C839, Bl16_AllocBuffers);

// @ 0x0052C9E3  Bl16_FreeBuffers
void __cdecl Bl16_FreeBuffers(void)
{
    if (g_bl16BitmapA != 0)
        g_bl16BitmapApi->Free(&g_bl16BitmapA);
    if (g_bl16BitmapB != 0)
        g_bl16BitmapApi->Free(&g_bl16BitmapB);
    if (g_bl16BitmapC != 0)
        g_bl16BitmapApi->Free(&g_bl16BitmapC);
    if (g_bl16PixelLookup != 0) {
        g_bl16Memory->Free(g_bl16PixelLookup, s_D_bloc16_free, 0x160);
        g_bl16PixelLookup = 0;
    }
    g_bl16LastBitmap = 0;
    g_bl16PixelCount = 0;
}
RE_HOOK(0x0052C9E3, Bl16_FreeBuffers);

// @ 0x0052C7B6  Bl16_SetHeader
// FLHD entry body: {s16 0, s16 width, s16 height, s16 bitmapType}.
s32 __cdecl Bl16_SetHeader(const s16 *entry)
{
    s32 width = entry[1];
    u32 height = (u32)(entry[2] + 7) & ~7u;
    if (entry[3] != g_bl16BitmapType || g_bl16BitmapA == 0 || width != g_bl16BitmapA->width ||
        height != (u32)g_bl16BitmapA->height) {
        Bl16_FreeBuffers();
        Bl16_AllocBuffers(width, (s32)height, entry[3]);
    }
    return 0;
}
RE_HOOK(0x0052C7B6, Bl16_SetHeader);

// @ 0x0052CAAA  Bl16_Fn18
s32 __cdecl Bl16_Fn18(void)
{
    return -1;
}
RE_HOOK(0x0052CAAA, Bl16_Fn18);

// @ 0x0052CAB2  Bl16_GetInfo
s32 __cdecl Bl16_GetInfo(const s16 *data, s32 what, s32 *x, s32 *y, s32 *w, s32 *h)
{
    if (what != 0x100)
        return -1;
    if (x)
        *x = data[0];
    if (y)
        *y = data[2];
    if (w)
        *w = data[4];
    if (h)
        *h = data[6];
    return 0;
}
RE_HOOK(0x0052CAB2, Bl16_GetInfo);

// @ 0x0052CA81  Bl16_DecodeEntry
// FLOBDEC Decode entry. The size argument is not needed (and the player's arg9/arg10 are ignored).
u32 __cdecl Bl16_DecodeEntry(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 *palette,
                             const u8 *data, s32 size, u32 flags)
{
    (void)size;
    return Bl16_Decode(dst, clip, x, y, palette, (const Bl16Header *)data, flags);
}
RE_HOOK(0x0052CA81, Bl16_DecodeEntry);

// ======================================================================================
// Subcodecs 1 and 7: half resolution, upscaled
// ======================================================================================

// @ 0x0052E0D2  Bl16_Average565
u32 __cdecl Bl16_Average565(u32 a, u32 b)
{
    return (((a & 0x1f) + (b & 0x1f)) >> 1) |
           ((((a & 0x7e0) + (b & 0x7e0)) >> 1) & 0x7e0) |
           ((((a & 0xf800) + (b & 0xf800)) >> 1) & 0xf800);
}
RE_HOOK(0x0052E0D2, Bl16_Average565);

// Shared body of subcodecs 1 and 7. The source holds (width/2) x (height/2) pixels; they go to
// the odd rows as  s0 s0 avg(s0,s1) s1 avg(s1,s2) s2 ... (one pixel to the right of centre),
// row 0 is a copy of row 1, and each other even row is the average of its neighbours.
// Pixels come from src16 (subcodec 1) or, when it is NULL, from colorTable[*src8] (subcodec 7).
static u16 HalfResFetch(const u16 **src16, const u8 **src8, const u16 *colorTable)
{
    return *src16 ? *(*src16)++ : colorTable[*(*src8)++];
}

static void HalfResUpscale(u16 *dst, s32 width, s32 height, const u16 *src16, const u8 *src8,
                           const u16 *colorTable)
{
    u32 *out = (u32 *)(dst + width);
    for (s32 rows = height; rows > 0; rows -= 2) {
        u16 prev = HalfResFetch(&src16, &src8, colorTable);
        *out = ((u32)prev << 16) | prev;
        s32 cols = width;
        for (;;) {
            out++;
            cols -= 2;
            if (cols <= 0)
                break;
            u16 cur = HalfResFetch(&src16, &src8, colorTable);
            *out = (Bl16_Average565(prev, cur) & 0xffff) | ((u32)cur << 16);
            prev = cur;
        }
        out = (u32 *)((u8 *)out + width * 2);
    }
    Mem_Copy(dst, dst + width, width << 1);

    u16 *p = dst + width * 2;
    for (s32 rows = height - 2; rows > 0; rows -= 2) {
        for (s32 cols = width; cols != 0; cols--) {
            *p = (u16)Bl16_Average565(p[width], p[-width]);
            p++;
        }
        p += width;
    }
}

// @ 0x0052DF63  Bl16_DecodeHalfRes
// Subcodec 1. Note the fetch order: the first pixel of each row is read before the loop, the
// following ones after advancing, exactly one per output u32.
void __cdecl Bl16_DecodeHalfRes(u16 *dst, const u16 *src, s32 width, s32 height)
{
    // The original advances src after every output u32 and reads the pixel at the new
    // position, so the pixels consumed per row are src[0], src[1], ... (width/2 of them).
    HalfResUpscale(dst, width, height, src, NULL, NULL);
}
RE_HOOK(0x0052DF63, Bl16_DecodeHalfRes);

// @ 0x0052E146  Bl16_DecodeHalfResIndexed
// Subcodec 7: as subcodec 1 with one byte per pixel through the colour table.
void __cdecl Bl16_DecodeHalfResIndexed(u16 *dst, const u8 *src, s32 width, s32 height,
                                       const u16 *colorTable)
{
    HalfResUpscale(dst, width, height, NULL, src, colorTable);
}
RE_HOOK(0x0052E146, Bl16_DecodeHalfResIndexed);

// @ 0x0052E2D0  Bl16_DecodeHalfRes8
// 8-bit variant (hand-written asm, no callers): averageTable[(a << 8) | b] mixes two indices.
// dst is (width) bytes per row.
void __cdecl Bl16_DecodeHalfRes8(u8 *dst, const u8 *src, s32 width, s32 height, const u8 *averageTable)
{
    u8 *row = dst;
    s32 rows = height;
    do {
        u8 prev = *src++;
        u8 *out = row + width;
        out[0] = prev;
        out[1] = prev;
        out += 2;
        s32 cols = width - 2;
        bool more;
        do {
            u8 cur = *src++;
            out[0] = averageTable[((u32)prev << 8) | cur];
            out[1] = cur;
            out += 2;
            prev = cur;
            more = cols > 1;
            cols -= 2;
        } while (cols != 0 && more);
        row = out;
        more = rows > 1;
        rows -= 2;
        if (!(rows != 0 && more))
            break;
    } while (true);

    for (s32 i = 0; i < width; i++)
        dst[i] = dst[width + i];

    u8 *p = dst + width;
    rows = height - 2;
    do {
        p += width;
        s32 cols = width;
        bool more;
        do {
            *p = averageTable[((u32)p[width] << 8) | p[-width]];
            p++;
            more = cols > 0;
            cols--;
        } while (cols != 0 && more);
        more = rows > 1;
        rows -= 2;
        if (!(rows != 0 && more))
            break;
    } while (true);
}
RE_HOOK(0x0052E2D0, Bl16_DecodeHalfRes8);

// ======================================================================================
// Subcodec 2: block codec
// ======================================================================================

// ---- The block decoders ----------------------------------------------------------------------------------------------
//
// One block of subcodec 2 is decoded by Bl16_Block8x8; its opcode 0xff splits the block into four 4x4 blocks
// (Bl16_Block4x4), which split again into four 2x2 blocks (Bl16_Block2x2). Each takes the opcode stream, the block's
// top-left pixel and the pitch in bytes, and returns the stream past what the block consumed.
//
// In the original the three are assembler with register arguments (stream in esi, block in edi, pitch in ebp), called only
// from Bl16_DecodeBlocks and from each other. A C function cannot take their place at those addresses, so they have no
// RE_HOOK; Bl16_DecodeBlocks calls them directly.
//
// Opcodes, with the number of stream bytes:
//   0x00..0xf4  1  copy from the previous frame, at the motion vector offset of the opcode
//   0xf5        3  the same with the offset (s16, in pixels) in the stream
//   0xf6        1  copy from the frame before the previous one, same place
//   0xf7        4  glyph with two colours of the colour table        (2x2: four colour table pixels, 5 bytes)
//   0xf8        6  glyph with two raw colours                        (2x2: four raw pixels, 9 bytes)
//   0xf9..0xfc  1  fill with one of the frame's four parameter colours
//   0xfd        2  fill with a colour of the colour table
//   0xfe        3  fill with a raw colour
//   0xff        1  split into four                                   (2x2: four raw pixels, as 0xf8)
RE_VAR(0x00708698, const s16 *, g_bl16MvOffsets);  // offsets in pixels of the opcodes 0x00..0xf4
RE_VAR_DEF(0x00708698, 0x4, const s16 *, g_bl16MvOffsets);
RE_VAR(0x0070869C, const Bl16Glyph8 *, g_bl16Glyphs8);
RE_VAR_DEF(0x0070869C, 0x4, const Bl16Glyph8 *, g_bl16Glyphs8);
RE_VAR(0x007086A0, const u8 *, g_bl16ParamColors);  // biased by -2 * 0xf9, so that the opcode indexes it
RE_VAR_DEF(0x007086A0, 0x4, const u8 *, g_bl16ParamColors);
#define g_bl16PrevOffset  RE_GLOBAL(0x007086A4, s32)              // bytes from a block to the same place in the previous frame
#define g_bl16Prev2Offset RE_GLOBAL(0x007086B4, s32)              // ... and in the frame before that
#define g_bl16RowSkip   RE_GLOBAL(0x00708694, s32)   // bytes from the end of a row of blocks to the next: 14 * width
#define g_bl16RowsLeft  RE_GLOBAL(0x007086A8, u8)   // rows of blocks still to decode, 0 = 256
#define g_bl16ColsLeft  RE_GLOBAL(0x007086A9, u8)   // blocks still to decode in this row, 0 = 256
#define g_bl16Width     RE_GLOBAL(0x007086AC, s32)   // width in pixels; never read
#define g_bl16BlockCols RE_GLOBAL(0x007086B0, u8)   // blocks in a row
RE_VAR(0x007086B8, const u16 *, g_bl16ColorTable);
RE_VAR_DEF(0x007086B8, 0x4, const u16 *, g_bl16ColorTable);
RE_VAR(0x007086BC, const Bl16Glyph4 *, g_bl16Glyphs4);
RE_VAR_DEF(0x007086BC, 0x4, const Bl16Glyph4 *, g_bl16Glyphs4);

// Stream values and pixel pairs are unaligned.
static inline u16 Bl16_Load16(const u8 *p) { u16 v; memcpy(&v, p, sizeof v); return v; }
static inline u32 Bl16_Load32(const u8 *p) { u32 v; memcpy(&v, p, sizeof v); return v; }
static inline void Bl16_Store32(u8 *p, u32 v) { memcpy(p, &v, sizeof v); }

// Copies a size x size block (8 or 4) from block + offset, two pixels at a time. The lower half is copied in step with the
// upper half; that order shows when a motion vector makes source and destination overlap, so it is kept.
static inline void Bl16_CopyBlock(u8 *block, s32 pitch, s32 offset, s32 size)
{
    u8 *upper = block;
    u8 *lower = block + pitch * (size / 2);
    for (s32 row = 0; row < size / 2; row++) {
        for (s32 x = 0; x < size * 2; x += 4) {
            u32 low = Bl16_Load32(lower + offset + x);
            u32 high = Bl16_Load32(upper + offset + x);
            Bl16_Store32(lower + x, low);
            Bl16_Store32(upper + x, high);
        }
        lower += pitch;
        upper += pitch;
    }
}

static inline void Bl16_FillBlock(u8 *block, s32 pitch, u16 color, s32 size)
{
    u32 pair = (u32)color << 16 | color;
    for (s32 row = 0; row < size; row++, block += pitch)
        for (s32 x = 0; x < size * 2; x += 4)
            Bl16_Store32(block + x, pair);
}

// Writes one colour to the listed pixels of a glyph. As in the original a count of 0 still writes the first pixel.
static inline void Bl16_FillList(u8 *block, const u16 *offsets, s32 count, u16 color)
{
    do {
        ((u16 *)block)[*offsets++] = color;
    } while (--count > 0);
}

// The motion vector of the opcodes 0x00..0xf5, in bytes relative to the block; advances the stream.
static inline s32 Bl16_ReadMotion(const u8 **src)
{
    const u8 *s = *src;
    s32 pixels;
    if (s[0] == 0xF5) {
        pixels = (s16)Bl16_Load16(s + 1);
        *src = s + 3;
    } else {
        pixels = g_bl16MvOffsets[s[0]];
        *src = s + 1;
    }
    return pixels * 2 + g_bl16PrevOffset;
}

// The colour of the fill opcodes 0xf9..0xfe; advances the stream.
static inline u16 Bl16_ReadFillColor(const u8 **src)
{
    const u8 *s = *src;
    if (s[0] == 0xFE) {
        *src = s + 3;
        return Bl16_Load16(s + 1);
    }
    if (s[0] == 0xFD) {
        *src = s + 2;
        return g_bl16ColorTable[s[1]];
    }
    *src = s + 1;
    return Bl16_Load16(g_bl16ParamColors + s[0] * 2);
}

// The two colours of the glyph opcodes 0xf7 / 0xf8; advances the stream.
static inline void Bl16_ReadGlyphColors(const u8 **src, u16 *color0, u16 *color1)
{
    const u8 *s = *src;
    if (s[0] == 0xF7) {
        *color0 = g_bl16ColorTable[s[2]];
        *color1 = g_bl16ColorTable[s[3]];
        *src = s + 4;
    } else {
        *color0 = Bl16_Load16(s + 2);
        *color1 = Bl16_Load16(s + 4);
        *src = s + 6;
    }
}

// @ 0x0052E967  Bl16_Block2x2 (register arguments, see above)
static const u8 *Bl16_Block2x2(const u8 *src, u8 *block, s32 pitch)
{
    u8 op = src[0];
    if (op <= 0xF6) {
        s32 offset;
        if (op == 0xF6) {
            offset = g_bl16Prev2Offset;
            src++;
        } else {
            offset = Bl16_ReadMotion(&src);
        }
        // row by row here, not in halves
        Bl16_Store32(block, Bl16_Load32(block + offset));
        Bl16_Store32(block + pitch, Bl16_Load32(block + pitch + offset));
        return src;
    }
    if (op == 0xF7) {
        const u16 *colors = g_bl16ColorTable;
        u16 *row0 = (u16 *)block, *row1 = (u16 *)(block + pitch);
        row0[0] = colors[src[1]];
        row0[1] = colors[src[2]];
        row1[0] = colors[src[3]];
        row1[1] = colors[src[4]];
        return src + 5;
    }
    if (op == 0xF8 || op == 0xFF) {
        Bl16_Store32(block, Bl16_Load32(src + 1));
        Bl16_Store32(block + pitch, Bl16_Load32(src + 5));
        return src + 9;
    }
    u16 color = Bl16_ReadFillColor(&src);
    Bl16_FillBlock(block, pitch, color, 2);
    return src;
}
// RE_NOHOOK(0x0052E967, Bl16_Block2x2)

// @ 0x0052E7A3  Bl16_Block4x4 (register arguments, see above)
static const u8 *Bl16_Block4x4(const u8 *src, u8 *block, s32 pitch)
{
    u8 op = src[0];
    if (op <= 0xF5) {
        s32 offset = Bl16_ReadMotion(&src);
        Bl16_CopyBlock(block, pitch, offset, 4);
    } else if (op == 0xF6) {
        src++;
        Bl16_CopyBlock(block, pitch, g_bl16Prev2Offset, 4);
    } else if (op <= 0xF8) {
        const Bl16Glyph4 *glyph = &g_bl16Glyphs4[src[1]];
        u16 color0, color1;
        Bl16_ReadGlyphColors(&src, &color0, &color1);
        Bl16_FillList(block, glyph->offsets0, glyph->count0, color0);
        Bl16_FillList(block, glyph->offsets1, glyph->count1, color1);
    } else if (op == 0xFF) {
        src = Bl16_Block2x2(src + 1, block, pitch);
        src = Bl16_Block2x2(src, block + 4, pitch);
        src = Bl16_Block2x2(src, block + pitch * 2, pitch);
        src = Bl16_Block2x2(src, block + pitch * 2 + 4, pitch);
    } else {
        u16 color = Bl16_ReadFillColor(&src);
        Bl16_FillBlock(block, pitch, color, 4);
    }
    return src;
}
// RE_NOHOOK(0x0052E7A3, Bl16_Block4x4)

// @ 0x0052E40E  Bl16_Block8x8 (register arguments, see above)
static const u8 *Bl16_Block8x8(const u8 *src, u8 *block, s32 pitch)
{
    u8 op = src[0];
    if (op <= 0xF5) {
        s32 offset = Bl16_ReadMotion(&src);
        Bl16_CopyBlock(block, pitch, offset, 8);
    } else if (op == 0xF6) {
        src++;
        Bl16_CopyBlock(block, pitch, g_bl16Prev2Offset, 8);
    } else if (op <= 0xF8) {
        const Bl16Glyph8 *glyph = &g_bl16Glyphs8[src[1]];
        u16 color0, color1;
        Bl16_ReadGlyphColors(&src, &color0, &color1);
        Bl16_FillList(block, glyph->offsets0, glyph->count0, color0);
        Bl16_FillList(block, glyph->offsets1, glyph->count1, color1);
    } else if (op == 0xFF) {
        src = Bl16_Block4x4(src + 1, block, pitch);
        src = Bl16_Block4x4(src, block + 8, pitch);
        src = Bl16_Block4x4(src, block + pitch * 4, pitch);
        src = Bl16_Block4x4(src, block + pitch * 4 + 8, pitch);
    } else {
        u16 color = Bl16_ReadFillColor(&src);
        Bl16_FillBlock(block, pitch, color, 8);
    }
    return src;
}
// RE_NOHOOK(0x0052E40E, Bl16_Block8x8)

// @ 0x0052E351  Bl16_DecodeBlocks
// Subcodec 2. prevOffset / prev2Offset are pixel distances from dst to delta1 / delta0.
// Blocks are visited 8 pixels apart; after each block row the pointer advances 7 more rows
// (14 * width bytes), as in the original (also when width is not a multiple of 8).
void __cdecl Bl16_DecodeBlocks(u16 *dst, const u8 *src, s32 prevOffset, s32 prev2Offset, s32 width,
                               const s16 *mvOffsets, const u16 *paramColors, s32 height, s32 unused,
                               Bl16Glyph4 *glyph4, Bl16Glyph8 *glyph8, const u16 *colorTable)
{
    (void)unused;
    // The globals the block decoders read (the original also keeps its loop counters and the row skip in globals; nothing
    // else reads those).
    g_bl16PrevOffset = prevOffset * 2;
    g_bl16Prev2Offset = prev2Offset * 2;
    g_bl16Width = width;
    g_bl16MvOffsets = mvOffsets;
    g_bl16ParamColors = (const u8 *)paramColors - 2 * 0xF9;   // biased: the opcode 0xf9.. indexes it
    g_bl16Glyphs4 = glyph4;
    g_bl16Glyphs8 = glyph8;
    g_bl16ColorTable = colorTable;

    s32 pitch = width * 2;
    u8 *block = (u8 *)dst;
    // the original keeps its loop counters (u8, so 0 = 256 passes) and the row skip in globals
    g_bl16RowsLeft = (u8)((u32)(height + 7) >> 3);    // block rows left
    g_bl16BlockCols = (u8)((u32)(width + 7) >> 3);     // block columns per row
    g_bl16RowSkip = pitch * 7;                      // after a block row: 7 more pixel rows
    do {
        g_bl16ColsLeft = g_bl16BlockCols;   // block columns left
        do {
            src = Bl16_Block8x8(src, block, pitch);
            block += 16;
        } while (--g_bl16ColsLeft != 0);
        block += g_bl16RowSkip;
    } while (--g_bl16RowsLeft != 0);
}
RE_HOOK(0x0052E351, Bl16_DecodeBlocks);

// ======================================================================================
// Frame decode
// ======================================================================================

// @ 0x0052DE50  Bl16_BuildPixelLookup
// For a 16-bit RGB destination whose channel layout differs from the decoder's: build a
// 65536-entry table decoder pixel -> destination pixel (rebuilt only when the layout changes).
void __cdecl Bl16_BuildPixelLookup(InsaneBitmap *dst)
{
    InsaneBitmap *a = g_bl16BitmapA;
    if (g_bl16PixelLookup == 0 || dst->bytesPerPixel != 2 || (dst->kind != 1 && dst->kind != 2))
        return;
    if (dst->redShift == a->redShift && dst->blueShift == a->blueShift &&
        dst->greenShift == a->greenShift)
        return;
    if (dst->redShift == g_bl16LookupRedShift && dst->blueShift == g_bl16LookupBlueShift &&
        dst->greenShift == g_bl16LookupGreenShift)
        return;
    g_bl16LookupRedShift = dst->redShift;
    g_bl16LookupGreenShift = dst->greenShift;
    g_bl16LookupBlueShift = dst->blueShift;
    for (s32 i = 0; i < 0x10000; i++)
        g_bl16PixelLookup[i] = (u16)i;
    Bitmap_ConvertPixels((const u8 *)g_bl16PixelLookup, a, 0x10000, 0, (u8 *)g_bl16PixelLookup, dst, 0);
}
RE_HOOK(0x0052DE50, Bl16_BuildPixelLookup);

// @ 0x0052D756  Bl16_Decode
u32 __cdecl Bl16_Decode(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 *palette,
                        const Bl16Header *hdr, u32 flags)
{
    const u8 *gfx = (const u8 *)hdr + sizeof(Bl16Header);
    u32 width = (u32)hdr->width;
    s32 height = hdr->height;
    // The original leaves the result uninitialised when nothing is blitted.
    u32 result = 0;

    if (g_bl16BitmapA == 0 || width != (u32)g_bl16BitmapA->width ||
        ((u32)(height + 7) & ~7u) != (u32)g_bl16BitmapA->height) {
        Bl16_FreeBuffers();
        Bl16_AllocBuffers((s32)width, (s32)((u32)(height + 7) & ~7u),
                          hdr->bitmapType == 0 ? 8 : hdr->bitmapType);
    }
    s32 prevOffset = (s32)((u8 *)g_bl16DeltaBuf1 - (u8 *)g_bl16CurBuf);
    s32 prev2Offset = (s32)((u8 *)g_bl16DeltaBuf0 - (u8 *)g_bl16CurBuf);

    if (dst != 0)
        Bl16_BuildPixelLookup(dst);

    if (hdr->seq == 0) {                    // key frame: reset both delta buffers
        Bl16_BuildOffsetTables((s32)width);
        InsaneBitmap *a = g_bl16BitmapA;
        Image_FillPixels(g_bl16DeltaBuf0, a, a->width * a->height, hdr->bgColor);
        Image_FillPixels(g_bl16DeltaBuf1, a, a->width * a->height, hdr->bgColor);
        g_bl16PrevSeq = -1;
    }

    // Subcodecs 2-4 may be dropped when the player is late, unless the frame is a reference.
    bool skippable = (flags & FLOB_SKIP) != 0 && hdr->swap == 0;
    switch (hdr->subcodec) {
    case 0:
        Mem_Copy(g_bl16CurBuf, gfx, width * height * 2);
        g_bl16Shown = g_bl16CurBuf;
        break;
    case 1:
        Bl16_DecodeHalfRes(g_bl16CurBuf, (const u16 *)gfx, (s32)width, height);
        g_bl16Shown = g_bl16CurBuf;
        break;
    case 2:
        if (skippable) {
            g_bl16PrevSeq = hdr->seq;
            return 0;
        }
        if (hdr->seq == g_bl16PrevSeq + 1) {
            Bl16_DecodeBlocks(g_bl16CurBuf, gfx, prevOffset >> 1, prev2Offset >> 1, (s32)width,
                              g_bl16MvOffsetTable, hdr->paramColors, height,
                              (s32)(width * 9 - (width & ~7u)), g_bl16Glyph4, g_bl16Glyph8,
                              hdr->colorTable);
            g_bl16Shown = g_bl16CurBuf;
        }
        break;
    case 3:
        if (skippable) {
            g_bl16PrevSeq = hdr->seq;
            return 0;
        }
        Mem_Copy(g_bl16CurBuf, g_bl16DeltaBuf1, width * height * 2);
        g_bl16Shown = g_bl16CurBuf;
        break;
    case 4:
        if (skippable) {
            g_bl16PrevSeq = hdr->seq;
            return 0;
        }
        Mem_Copy(g_bl16CurBuf, g_bl16DeltaBuf0, width * height * 2);
        g_bl16Shown = g_bl16CurBuf;
        break;
    case 5:
        Rle_Decode((u8 *)g_bl16CurBuf, gfx, (s32)hdr->rleSize);
        g_bl16Shown = g_bl16CurBuf;
        break;
    case 6: {
        u16 *out = g_bl16CurBuf;
        for (s32 n = (s32)(width * height); n != 0; n--)
            *out++ = hdr->colorTable[*gfx++];
        g_bl16Shown = g_bl16CurBuf;
        break;
    }
    case 7:
        Bl16_DecodeHalfResIndexed(g_bl16CurBuf, gfx, (s32)width, height, hdr->colorTable);
        g_bl16Shown = g_bl16CurBuf;
        break;
    case 8: {
        Rle_Begin(gfx);
        u16 *out = g_bl16CurBuf;
        for (s32 n = (s32)(width * height); n != 0; n--)
            *out++ = hdr->colorTable[Rle_GetByte() & 0xff];
        Rle_End();
        g_bl16Shown = g_bl16CurBuf;
        break;
    }
    }

    if (g_bl16Shown != 0 && dst != 0) {
        const u16 *lookup =
            (g_bl16LookupRedShift == 0 && g_bl16LookupGreenShift == 0) ? 0 : g_bl16PixelLookup;
        InsaneBitmap *shown = 0;
        if (g_bl16Shown == (u16 *)g_bl16BitmapA->bits)
            shown = g_bl16BitmapA;
        else if (g_bl16Shown == (u16 *)g_bl16BitmapB->bits)
            shown = g_bl16BitmapB;
        else if (g_bl16Shown == (u16 *)g_bl16BitmapC->bits)
            shown = g_bl16BitmapC;
        if (g_bl16BlitHook == 0) {
            if (shown != 0) {
                g_bl16LastBitmap = shown;
                Bitmap_BlitLookup(dst, clip, x, y, shown, palette, lookup);
            }
            result = FLOB_DREW;
        } else if (shown != 0) {
            g_bl16LastBitmap = shown;
            result = g_bl16BlitHook(dst, clip, x, y, shown, palette, lookup);
        }
    }

    if (hdr->seq == g_bl16PrevSeq + 1) {
        u16 *cur = g_bl16CurBuf;
        u16 *delta0 = g_bl16DeltaBuf0;
        if (hdr->swap == 1) {
            g_bl16CurBuf = g_bl16DeltaBuf1;
            g_bl16DeltaBuf1 = cur;
        } else if (hdr->swap == 2) {
            g_bl16DeltaBuf0 = g_bl16DeltaBuf1;
            g_bl16DeltaBuf1 = g_bl16CurBuf;
            g_bl16CurBuf = delta0;
        }
    }
    g_bl16PrevSeq = hdr->seq;
    return result;
}
RE_HOOK(0x0052D756, Bl16_Decode);

// ======================================================================================
// Bitmap blits and pixel conversion
// ======================================================================================

// Clips a w x h source placed at (*x, *y) against clip. Returns the source offset.
static void ClipBlit(InsaneRect *clip, s32 *x, s32 *y, s32 *w, s32 *h, s32 *srcX, s32 *srcY)
{
    *srcX = 0;
    *srcY = 0;
    s32 d = clip->x - *x;
    if (d > 0) {
        *w -= d;
        *x += d;
        *srcX = d;
    }
    d = clip->y - *y;
    if (d > 0) {
        *h -= d;
        *y += d;
        *srcY = d;
    }
    if (clip->x + clip->w < *x + *w)
        *w = clip->x + clip->w - *x;
    if (clip->y + clip->h < *y + *h)
        *h = clip->y + clip->h - *y;
}

// True for 32-bit RGBA bitmaps whose bytes are already R, G, B, A.
static bool IsRgbaBytes(const InsaneBitmap *bm)
{
    return bm->kind == 2 && bm->bytesPerPixel == 4 && bm->redShift == 0 && bm->greenShift == 8 &&
           bm->blueShift == 16;
}

// @ 0x0052EAA7  Bitmap_BlitLookup
void __cdecl Bitmap_BlitLookup(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src,
                               u32 *palette, const void *lookup)
{
    InsaneRect full;
    if (clip == 0) {
        clip = &full;
        full.x = 0;
        full.y = 0;
        full.w = dst->width;
        full.h = dst->height;
    }
    s32 w = src->width, h = src->height, srcX, srcY;
    ClipBlit(clip, &x, &y, &w, &h, &srcX, &srcY);
    if (w <= 0 || h <= 0)
        return;

    u8 *dp = dst->bits + dst->pitch * y + x * dst->bytesPerPixel;
    const u8 *sp = src->bits + src->pitch * srcY + srcX * src->bytesPerPixel;
    if (src->bitsPerPixel == dst->bitsPerPixel && src->kind == dst->kind &&
        ((src->kind != 1 && src->kind != 2) ||
         (src->redShift == dst->redShift && src->greenShift == dst->greenShift &&
          src->blueShift == dst->blueShift))) {
        Image_CopyRect(dp, sp, 0, 0, 0, 0, w * dst->bytesPerPixel, h, dst->pitch, src->pitch);
        return;
    }
    u8 paletteLookup[1024];
    if (lookup == 0 && src->bytesPerPixel == 1) {
        Bitmap_BuildPaletteLookup(src, dst, paletteLookup, palette);
        lookup = paletteLookup;
    }
    for (s32 rows = h; rows != 0; rows--) {
        if (Bitmap_ConvertPixels(sp, src, w, palette, dp, dst, lookup) != 0)
            break;
        dp += dst->pitch;
        sp += src->pitch;
    }
}
RE_HOOK(0x0052EAA7, Bitmap_BlitLookup);

// @ 0x0052EA80  Bitmap_Blit
void __cdecl Bitmap_Blit(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette)
{
    Bitmap_BlitLookup(dst, clip, x, y, src, palette, 0);
}
RE_HOOK(0x0052EA80, Bitmap_Blit);

// @ 0x0052EDE0  Bitmap_Clear
// Quirks: indexed bitmaps clear pitch * height * bytesPerPixel bytes (pitch is already in
// bytes); direct-colour bitmaps pack `value` as the red byte of an RGBA quad whose other bytes
// are the rest of the caller's stack slot (zero here).
void __cdecl Bitmap_Clear(InsaneBitmap *bm, u8 value)
{
    if (bm->pitch <= 0)
        return;
    if (bm->kind == 0) {
        Mem_Set(bm->bits, value, bm->pitch * bm->height * bm->bytesPerPixel);
    } else {
        u8 pixel[20];
        u32 rgba = value;
        Bitmap_PackFromRGBA(pixel, bm, 1, 0, (const u8 *)&rgba);
        Image_FillPixels(bm->bits, bm, bm->width * bm->height, pixel);
    }
}
RE_HOOK(0x0052EDE0, Bitmap_Clear);

// @ 0x0052F463  Bitmap_BlitRows8Masked
// 8-bit to 8-bit: copies the pixels whose palette entry has alpha bit 7 set.
void __cdecl Bitmap_BlitRows8Masked(u8 *dst, InsaneBitmap *dstBm, const u8 *src, InsaneBitmap *srcBm,
                                    const u32 *palette, s32 w, s32 h)
{
    for (s32 rows = h; rows != 0; rows--) {
        u8 *d = dst;
        const u8 *s = src;
        for (s32 n = w; n != 0; n--) {
            if (((const u8 *)&palette[*s])[3] & 0x80)
                *d = *s;
            s++;
            d++;
        }
        dst += dstBm->pitch;
        src += srcBm->pitch;
    }
}
RE_HOOK(0x0052F463, Bitmap_BlitRows8Masked);

// @ 0x0052F151  Bitmap_BlendRows
// Alpha blend through RGBA rows. Effective alpha = mul(alpha, src.a): >= 0xf0 copies the
// source pixel, <= 5 leaves the destination; result alpha = max(effective, dst.a).
// Scratch rows are taken at depth * 8 bytes into the scratch areas (as in the original).
void __cdecl Bitmap_BlendRows(u8 *dst, InsaneBitmap *dstBm, const u8 *src, InsaneBitmap *srcBm,
                              u32 *palette, s32 w, s32 h, s32 alpha, s32 depth)
{
    bool srcRgba = IsRgbaBytes(srcBm);
    bool dstRgba = IsRgbaBytes(dstBm);
    u8 *srcRow = 0, *dstRow = 0;
    if (!srcRgba)
        srcRow = g_bitmapBlendSrcRows + depth * 8;
    if (!dstRgba)
        dstRow = g_bitmapBlendDstRows + depth * 8;
    const u8 *mul = g_mulDiv255Table;

    for (s32 rows = h; rows != 0; rows--) {
        if (srcRgba)
            srcRow = (u8 *)src;
        else if (Bitmap_UnpackToRGBA(src, srcBm, w, palette, srcRow) != 0)
            return;
        if (dstRgba)
            dstRow = dst;
        else if (Bitmap_UnpackToRGBA(dst, dstBm, w, palette, dstRow) != 0)
            return;

        const u8 *s = srcRow;
        u8 *d = dstRow;
        for (s32 n = w; n != 0; n--, s += 4, d += 4) {
            if (s[3] == 0)
                continue;
            u32 a = mul[alpha * 256 + s[3]];
            if (a >= 0xf0) {
                memcpy(d, s, 4);
            } else if (a > 5) {
                s32 inv = 0xff - a;
                u32 outA = a < d[3] ? d[3] : a;
                u32 r = (mul[a * 256 + s[0]] + mul[inv * 256 + d[0]]) & 0xff;
                u32 g = (mul[a * 256 + s[1]] + mul[inv * 256 + d[1]]) & 0xff;
                u32 b = (mul[a * 256 + s[2]] + mul[inv * 256 + d[2]]) & 0xff;
                u32 v = r | (g << 8) | (b << 16) | (outA << 24);
                memcpy(d, &v, 4);
            }
        }
        if (!dstRgba && Bitmap_PackFromRGBA(dst, dstBm, w, palette, dstRow) != 0)
            return;
        dst += dstBm->pitch;
        src += srcBm->pitch;
    }
}
RE_HOOK(0x0052F151, Bitmap_BlendRows);

// @ 0x0052F432  Bitmap_BlendRowsFrom8
void __cdecl Bitmap_BlendRowsFrom8(u8 *dst, InsaneBitmap *dstBm, const u8 *src, InsaneBitmap *srcBm,
                                   u32 *palette, s32 w, s32 h, s32 alpha, s32 depth)
{
    Bitmap_BlendRows(dst, dstBm, src, srcBm, palette, w, h, alpha, depth);
}
RE_HOOK(0x0052F432, Bitmap_BlendRowsFrom8);

// @ 0x0052EE70  Bitmap_BlendBlit
void __cdecl Bitmap_BlendBlit(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src,
                              u32 *palette, s16 alpha)
{
    if (alpha == 0)
        return;
    g_bitmapBlendDepth++;
    if (g_bitmapBlendDepth < 2) {
        InsaneRect full;
        if (clip == 0) {
            clip = &full;
            full.x = 0;
            full.y = 0;
            full.w = dst->width;
            full.h = dst->height;
        }
        s32 w = src->width, h = src->height, srcX, srcY;
        ClipBlit(clip, &x, &y, &w, &h, &srcX, &srcY);
        if (w > 0 && h > 0) {
            bool src8 = src->kind == 0 && src->bytesPerPixel == 1;
            bool dst8 = dst->kind == 0 && dst->bytesPerPixel == 1;
            u8 *dp = dst->bits + dst->pitch * y + x * dst->bytesPerPixel;
            u8 *sp = src->bits + src->pitch * srcY + srcX * src->bytesPerPixel;
            u32 *pal = src->fmt24 != 0 ? (u32 *)(uintptr_t)src->fmt24 : palette;
            if (src8 && dst8)
                Bitmap_BlitRows8Masked(dp, dst, sp, src, pal, w, h);
            else if (src8)
                Bitmap_BlendRowsFrom8(dp, dst, sp, src, pal, w, h, alpha, g_bitmapBlendDepth);
            else
                Bitmap_BlendRows(dp, dst, sp, src, pal, w, h, alpha, g_bitmapBlendDepth);
        }
    }
    g_bitmapBlendDepth--;
}
RE_HOOK(0x0052EE70, Bitmap_BlendBlit);

// @ 0x0052F520  Bitmap_BuildPaletteLookup
// Indexed source, direct-colour destination: the 256 palette entries packed as dst pixels.
s32 __cdecl Bitmap_BuildPaletteLookup(InsaneBitmap *src, InsaneBitmap *dst, void *lookup, u32 *palette)
{
    if (src->kind != 0 || src->bytesPerPixel != 1 || dst->kind == 0)
        return -1;
    u32 *pal = src->fmt24 != 0 ? (u32 *)(uintptr_t)src->fmt24 : palette;
    if (pal == 0)
        return -1;
    Bitmap_PackFromRGBA((u8 *)lookup, dst, 256, 0, (const u8 *)pal);
    return 0;
}
RE_HOOK(0x0052F520, Bitmap_BuildPaletteLookup);

// @ 0x0052F592  Bitmap_ConvertPixels
s32 __cdecl Bitmap_ConvertPixels(const u8 *src, InsaneBitmap *srcBm, s32 count, u32 *palette,
                                 u8 *dst, InsaneBitmap *dstBm, const void *lookup)
{
    if (srcBm->bitsPerPixel == dstBm->bitsPerPixel && srcBm->kind == dstBm->kind &&
        ((srcBm->kind != 1 && srcBm->kind != 2) ||
         (srcBm->redShift == dstBm->redShift && srcBm->greenShift == dstBm->greenShift &&
          srcBm->blueShift == dstBm->blueShift))) {
        Mem_CopyFast(dst, src, count * dstBm->bytesPerPixel);
        return 0;
    }
    if (lookup != 0 && srcBm->kind == 0 && srcBm->bytesPerPixel == 1) {
        Image_Lookup8(dst, src, count, dstBm->bytesPerPixel, lookup);
        return 0;
    }
    if (lookup != 0 && srcBm->bytesPerPixel == 2 && dstBm->kind != 0) {
        Image_Lookup16(dst, src, count, dstBm->bytesPerPixel, lookup);
        return 0;
    }

    bool srcRgba = IsRgbaBytes(srcBm);
    bool dstRgba = IsRgbaBytes(dstBm);
    s32 n = count < 0x500 ? count : 0x500;
    while (n > 0) {
        if (srcRgba) {
            if (Bitmap_PackFromRGBA(dst, dstBm, n, palette, src) != 0)
                return -1;
        } else if (dstRgba) {
            if (Bitmap_UnpackToRGBA(src, srcBm, n, palette, dst) != 0)
                return -1;
        } else {
            g_bitmapConvertToggle++;
            u8 *tmp = g_bitmapConvertScratch + (g_bitmapConvertToggle & 1) * 0x1400;
            if (Bitmap_UnpackToRGBA(src, srcBm, n, palette, tmp) != 0)
                return -1;
            if (Bitmap_PackFromRGBA(dst, dstBm, n, palette, tmp) != 0)
                return -1;
        }
        count -= n;
        src += n * srcBm->bytesPerPixel;
        dst += n * dstBm->bytesPerPixel;
        n = count < 0x500 ? count : 0x500;
    }
    return 0;
}
RE_HOOK(0x0052F592, Bitmap_ConvertPixels);

static bool Is16(const InsaneBitmap *bm, s32 r, s32 g, s32 b)
{
    return bm->redShift == r && bm->greenShift == g && bm->blueShift == b;
}

// @ 0x0052F874  Bitmap_UnpackToRGBA
// Pixels -> R, G, B, A bytes. Channel = ((pixel >> shift) << loss) & topBitsMask.
s32 __cdecl Bitmap_UnpackToRGBA(const u8 *src, InsaneBitmap *bm, s32 count, u32 *palette, u8 *rgba)
{
    if (bm->kind == 1 && bm->bytesPerPixel == 2) {
        if (Is16(bm, 10, 5, 0)) {
            Image_Unpack555(rgba, src, count);
            return 0;
        }
        if (Is16(bm, 0, 5, 11)) {
            Image_Unpack565Bgr(rgba, src, count);
            return 0;
        }
        if (Is16(bm, 11, 5, 0)) {
            Image_Unpack565(rgba, src, count);
            return 0;
        }
    }
    if (bm->kind == 0) {
        const u32 *pal = bm->fmt24 != 0 ? (const u32 *)(uintptr_t)bm->fmt24 : palette;
        if (pal == 0)
            return -1;
        Image_Lookup8(rgba, src, count, 4, pal);
        return 0;
    }
    if (bm->kind != 1 && bm->kind != 2)
        return -1;
    if (bm->bytesPerPixel < 2 || bm->bytesPerPixel > 4)
        return -1;

    bool hasAlpha = bm->kind == 2;
    u8 rMask = (u8)g_bitMaskTable[bm->fmt24], gMask = (u8)g_bitMaskTable[bm->fmt28];
    u8 bMask = (u8)g_bitMaskTable[bm->blueBits];
    u8 aMask = hasAlpha ? (u8)g_bitMaskTable[bm->alphaBits] : 0;
    for (s32 n = count; n != 0; n--) {
        u32 v;
        if (bm->bytesPerPixel == 2) {
            u16 p;
            memcpy(&p, src, 2);
            v = p;
            src += 2;
        } else if (bm->bytesPerPixel == 3) {
            memcpy(&v, src, 4);       // reads one byte past the pixel, as the original
            v &= 0xffffff;
            src += 3;
        } else {
            memcpy(&v, src, 4);
            src += 4;
        }
        rgba[0] = (u8)((v >> (bm->redShift & 31)) << (bm->redLoss & 31)) & rMask;
        rgba[1] = (u8)((v >> (bm->greenShift & 31)) << (bm->greenLoss & 31)) & gMask;
        rgba[2] = (u8)((v >> (bm->blueShift & 31)) << (bm->blueLoss & 31)) & bMask;
        rgba[3] = hasAlpha ? (u8)((v >> (bm->alphaShift & 31)) << (bm->alphaLoss & 31)) & aMask : 0xff;
        rgba += 4;
    }
    return 0;
}
RE_HOOK(0x0052F874, Bitmap_UnpackToRGBA);

// @ 0x0053000E  Bitmap_PackFromRGBA
// R, G, B, A bytes -> pixels. Channel bits = ((byte & topBitsMask) << shift) >> loss.
s32 __cdecl Bitmap_PackFromRGBA(u8 *dst, InsaneBitmap *bm, s32 count, u32 *palette, const u8 *rgba)
{
    (void)palette;
    if (bm->kind == 1 && bm->bytesPerPixel == 2) {
        if (Is16(bm, 10, 5, 0)) {
            Image_Pack555(dst, rgba, count);
            return 0;
        }
        if (Is16(bm, 0, 5, 11)) {
            Image_Pack565Bgr(dst, rgba, count);
            return 0;
        }
        if (Is16(bm, 11, 5, 0)) {
            Image_Pack565(dst, rgba, count);
            return 0;
        }
    }
    if (bm->kind != 1 && bm->kind != 2)
        return -1;
    bool hasAlpha = bm->kind == 2;
    s32 bpp = bm->bytesPerPixel;
    // kind 1 supports 1..4 bytes per pixel, kind 2 only 2..4.
    if (bpp < (hasAlpha ? 2 : 1) || bpp > 4)
        return -1;

    u8 rMask = (u8)g_bitMaskTable[bm->fmt24], gMask = (u8)g_bitMaskTable[bm->fmt28];
    u8 bMask = (u8)g_bitMaskTable[bm->blueBits];
    u8 aMask = hasAlpha ? (u8)g_bitMaskTable[bm->alphaBits] : 0;
    for (s32 n = count; n != 0; n--) {
        u32 v = (((u32)(rgba[0] & rMask) << (bm->redShift & 31)) >> (bm->redLoss & 31)) |
                (((u32)(rgba[1] & gMask) << (bm->greenShift & 31)) >> (bm->greenLoss & 31)) |
                (((u32)(rgba[2] & bMask) << (bm->blueShift & 31)) >> (bm->blueLoss & 31));
        if (hasAlpha)
            v |= ((u32)(rgba[3] & aMask) << (bm->alphaShift & 31)) >> (bm->alphaLoss & 31);
        rgba += 4;
        if (bpp == 1) {
            *dst++ = (u8)v;
        } else if (bpp == 2) {
            u16 p = (u16)v;
            memcpy(dst, &p, 2);
            dst += 2;
        } else if (bpp == 3) {
            dst[0] = (u8)v;
            dst[1] = (u8)(v >> 8);
            dst[2] = (u8)(v >> 16);
            dst += 3;
        } else {
            memcpy(dst, &v, 4);
            dst += 4;
        }
    }
    return 0;
}
RE_HOOK(0x0053000E, Bitmap_PackFromRGBA);

RE_VAR_DATA(0x00635500, 0x10, LecModule, g_bl16Module,
{
    (void*)Bl16_Register, (void*)Bl16_Unregister, (void*)Bl16_Startup, (void*)Bl16_Shutdown,
});

RE_VAR_DATA(0x00635510, 0x20, FlobdecVtbl, g_bl16Flobdec,
{
    (void*)Bl16_Describe, (void*)Bl16_GetTag, (void*)Bl16_GetFlags, (void*)Bl16_Reset, (void*)Bl16_SetHeader,
    (void*)Bl16_DecodeEntry, (void*)Bl16_Fn18, (void*)Bl16_GetInfo,
});
