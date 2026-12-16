// INSANE "Blocky16" SMUSH frame decoder (FLOBDEC=insane_blocky16, chunk tag 'Bl16') and the
// generic bitmap blit / pixel format conversion routines that live in the same object file.
// Original: F:\btm\INSANE\source\FLOBJECT\D_bloc16.c. Format: decomp/docs/smush.md section 5.
#include "re/hook.h"
#include "musyx/asmsym.h"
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
#define g_bl16Host            RE_GLOBAL(0x006B9E48, LecShareHost *)
#define g_bl16HostParam       RE_GLOBAL(0x006B9E4C, void *)
#define g_bl16Memory          RE_GLOBAL(0x006B9E40, MemoryVtbl *)
#define g_bl16BitmapApi       RE_GLOBAL(0x006B9E44, BitmapVtbl *)
#define g_bl16BlitHook        RE_GLOBAL(0x006B9E50, Bl16BlitFn)
#define g_bl16LastBitmap      RE_GLOBAL(0x006B9E54, InsaneBitmap *)
#define g_bl16CurBuf          RE_GLOBAL(0x006B9E58, u16 *)
#define g_bl16PixelLookup     RE_GLOBAL(0x006B9E5C, u16 *)
#define g_bl16LookupRedShift  RE_GLOBAL(0x006B9E60, s32)
#define g_bl16LookupGreenShift RE_GLOBAL(0x006B9E64, s32)
#define g_bl16LookupBlueShift RE_GLOBAL(0x006B9E68, s32)
#define g_bl16BitmapType      RE_GLOBAL(0x006B9E6C, s32)
#define g_bl16BitmapA         RE_GLOBAL(0x006B9E70, InsaneBitmap *)
#define g_bl16BitmapB         RE_GLOBAL(0x006B9E74, InsaneBitmap *)
#define g_bl16BitmapC         RE_GLOBAL(0x006B9E78, InsaneBitmap *)
#define g_bl16PixelCount      RE_GLOBAL(0x006B9E7C, s32)
#define g_bl16Shown           RE_GLOBAL(0x006B9E80, u16 *)
#define g_bl16EmptyString     RE_ARRAY(0x006B9E84, char)
#define g_bl16DeltaBuf0       RE_GLOBAL(0x007086C0, u16 *)
#define g_bl16DeltaBuf1       RE_GLOBAL(0x00720AE0, u16 *)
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
#define g_bl16Module          RE_GLOBAL(0x00635500, LecModule)
#define g_bl16Flobdec         RE_GLOBAL(0x00635510, FlobdecVtbl)
#define g_bitMaskTable        RE_ARRAY(0x00635CB0, u32)
#define g_mulDiv255Table      RE_ARRAY(0x005C27F0, u8)     // [a * 256 + b] = a * b / 255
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
    void **arg = (void **)(&tag + 1);
    while (tag != 0) {
        if (tag == 1)
            g_bl16BlitHook = (Bl16BlitFn)*arg;
        else if (tag == 2)
            *(Bl16BlitFn *)*arg = g_bl16BlitHook;
        else if (tag == 3)
            *(InsaneBitmap **)*arg = g_bl16LastBitmap;
        else
            return -1;
        tag = *(s32 *)(arg + 1);
        arg += 2;
    }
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
// Subcodec 2: block codec (original: hand-written asm with register arguments)
// ======================================================================================

// ---- The block kernels: hand-written assembler in the original (register arguments), ported as such --------------------
//
// One block of the Bl16 subcodec 2 is decoded by Bl16_Block8x8 (an 8x8 pixel block); its opcode 0xff splits into four
// 4x4 blocks (Bl16_Block4x4), which split again into four 2x2 blocks (Bl16_Block2x2). Registers on entry (all three):
//   esi = the opcode stream, advanced past what the block consumed (returned in esi)
//   edi = the block's top-left pixel in the destination (preserved)
//   ebp = destination pitch in bytes (preserved)
// eax, ebx, ecx, edx are scratch. The kernels read the state Bl16_DecodeBlocks keeps in globals (set at its entry):
//   g_bl16MvOffsets      s16 table: the offsets (in pixels) of the motion vector opcodes 0x00..0xf4
//   g_bl16PrevOffset     bytes from the block to the same pixels of the previous frame (opcode 0x00..0xf5 copy base)
//   g_bl16Prev2Offset    bytes to the frame before that (opcode 0xf6)
//   g_bl16ParamColors    the 4 colours of opcodes 0xf9..0xfc, stored as (pointer - 2 * 0xf9) so that the opcode indexes it
//   g_bl16ColorTable     the 256 entry colour table (opcodes 0xfd, 0xf7)
//   g_bl16Glyph4/8       the glyph tables (opcodes 0xf7, 0xf8)
// Opcodes: 0x00..0xf4 copy the block from the previous frame at the motion vector offset, 0xf5 the same with a 16 bit
// offset in the stream, 0xf6 copy from the frame before, 0xf7 glyph with two colour table colours, 0xf8 glyph with two
// raw colours, 0xf9..0xfc fill with a parameter colour, 0xfd fill with a table colour, 0xfe fill with a raw colour, 0xff
// split into four. (2x2 has no glyphs: 0xf7 is four table pixels, 0xf8 and 0xff four raw pixels.) Original quirks: the
// glyph pixel lists are do-while loops (a count of 0 still writes the first pixel); the unused tail of the fill kernels
// (3 add / 4 sub to the row pointers) and the unreachable `cmp al, 0xf6` of 2x2 are kept.
__asm__(
    ".intel_syntax noprefix\n"
    ".equ G_bl16MvOffsets,   " RE_ASM_ADDR(0x708698) "\n"
    ".equ G_bl16Glyph8,      " RE_ASM_ADDR(0x70869c) "\n"
    ".equ G_bl16ParamColors, " RE_ASM_ADDR(0x7086a0) "\n"
    ".equ G_bl16PrevOffset,  " RE_ASM_ADDR(0x7086a4) "\n"
    ".equ G_bl16Prev2Offset, " RE_ASM_ADDR(0x7086b4) "\n"
    ".equ G_bl16ColorTable,  " RE_ASM_ADDR(0x7086b8) "\n"
    ".equ G_bl16Glyph4,      " RE_ASM_ADDR(0x7086bc) "\n"
    /* the block <-> block+offset exchange: dst row of esi (row + n/2), edi (row) = the rows at +ecx / +edx; k = byte */
    ".macro COPY_PAIR k\n"
    "    mov eax, dword ptr [esi+ecx+\\k]\n"
    "    mov ebx, dword ptr [edi+edx+\\k]\n"
    "    mov dword ptr [esi+\\k], eax\n"
    "    mov dword ptr [edi+\\k], ebx\n"
    ".endm\n"
    ".macro COPY_PAIR0\n"
    "    mov eax, dword ptr [esi+ecx]\n"
    "    mov ebx, dword ptr [edi+edx]\n"
    "    mov dword ptr [esi], eax\n"
    "    mov dword ptr [edi], ebx\n"
    ".endm\n"
    ".macro FILL_PAIR k\n"
    "    mov dword ptr [esi+\\k], eax\n"
    "    mov dword ptr [edi+\\k], ebx\n"
    ".endm\n"
    ".macro FILL_PAIR0\n"
    "    mov dword ptr [esi], eax\n"
    "    mov dword ptr [edi], ebx\n"
    ".endm\n"
    /* one pixel row (16 bytes = 8 pixels) of the pair of rows */
    ".macro COPY_ROW8\n"
    "    COPY_PAIR0\n    COPY_PAIR 4\n    COPY_PAIR 8\n    COPY_PAIR 12\n"
    ".endm\n"
    ".macro COPY_ROW4\n"
    "    COPY_PAIR0\n    COPY_PAIR 4\n"
    ".endm\n"
    ".macro FILL_ROW8\n"
    "    FILL_PAIR0\n    FILL_PAIR 4\n    FILL_PAIR 8\n    FILL_PAIR 12\n"
    ".endm\n"
    ".macro NEXT_ROW\n"
    "    add esi, ebp\n"
    "    add edi, ebp\n"
    ".endm\n"
    /* a glyph: the pixels listed in two offset lists get the low / high colour of ecx; ebx = glyph index; the list /
       count positions are kernel specific (OFFS1 = byte offset of the second list, CNT0 = of the first count); ebp (pitch)
       is the loop counter and restored; \glyphTab is the glyph table global and \shift/\size convert the index to a record */
    ".macro GLYPH_FILL offs1, cnt0, cnt1\n"
    "    push ebp\n"
    "    xor ebx, ebx\n"
    "    mov bl, byte ptr [eax+\\cnt0]\n"
    "    mov ebp, ebx\n"
    "    mov edx, eax\n"
    "1:  movzx ebx, word ptr [edx]\n"                 /* pixel offset (u16) */
    "    mov word ptr [edi+ebx*2], cx\n"
    "    add edx, 2\n"
    "    dec ebp\n"
    "    jg 1b\n"
    "    xor ebx, ebx\n"
    "    mov bl, byte ptr [eax+\\cnt1]\n"
    "    mov ebp, ebx\n"
    "    shr ecx, 0x10\n"
    "    lea edx, [eax+\\offs1]\n"
    "2:  movzx ebx, word ptr [edx]\n"
    "    mov word ptr [edi+ebx*2], cx\n"
    "    add edx, 2\n"
    "    dec ebp\n"
    "    jg 2b\n"
    "    pop ebp\n"
    ".endm\n"
    /* 0xf7 glyph colours: ecx = table[stream[3]] << 16 | table[stream[2]]; ebx = glyph index stream[1]; esi += 4 */
    ".macro GLYPH_COLORS_TABLE\n"
    "    xor edx, edx\n"
    "    mov bx, word ptr [esi+0x2]\n"
    "    mov eax, dword ptr ds:G_bl16ColorTable\n"
    "    mov dl, bh\n"
    "    mov cx, word ptr [eax+edx*2]\n"
    "    shl ecx, 0x10\n"
    "    mov dl, bl\n"
    "    mov cx, word ptr [eax+edx*2]\n"
    ".endm\n"
    /* ebx = (eax << 16) | ax: the colour in both halves, for the dword stores */
    ".macro DUP_COLOR\n"
    "    mov ebx, eax\n"
    "    shl ebx, 0x10\n"
    "    mov bx, ax\n"
    ".endm\n"
    ".att_syntax prefix\n");

// 0052e40e  Bl16_Block8x8: decodes one 8x8 block (registers as above). Size 0x395 (Ghidra says 0x38d).
//   op <= 0xf5: copy 8 rows of 16 bytes from block + offset (the rows 4..7 and 0..3 are exchanged in lockstep)
//   0xff: Bl16_Block4x4 for the four quarters (top-left, top-right, bottom-left, bottom-right)
//   0xf9..0xfe: fill with a colour; 0xf7 / 0xf8: glyph; 0xf6: copy from the frame before
__attribute__((naked)) void Bl16_Block8x8(void)
{
    __asm__(
        ".intel_syntax noprefix\n"
        "    mov al, byte ptr [esi]\n"
        "    cmp al, 0xf5\n"
        "    ja .Lb8_special\n"
        "    jne .Lb8_mv_table\n"
        /* 0xf5: offset = s16 [esi+1] * 2 */
        "    movsx ecx, word ptr [esi+0x1]\n"
        "    add ecx, ecx\n"
        "    add esi, 0x3\n"
        "    jmp .Lb8_copy\n"
        ".Lb8_mv_table:\n"
        /* 0x00..0xf4: offset = mvOffsets[op] * 2 */
        "    and eax, 0xff\n"
        "    mov ecx, dword ptr ds:G_bl16MvOffsets\n"
        "    add esi, 0x1\n"
        "    movsx ecx, word ptr [ecx+eax*2]\n"
        "    add ecx, ecx\n"
        ".Lb8_copy:\n"
        /* ecx = edx = offset + previous frame distance; esi walks the lower half, edi the upper half of the block */
        "    push edi\n"
        "    push esi\n"
        "    add ecx, dword ptr ds:G_bl16PrevOffset\n"
        "    lea esi, [edi+ebp*4]\n"
        "    mov edx, ecx\n"
        ".Lb8_copy_rows:\n"
        "    COPY_ROW8\n    NEXT_ROW\n"
        "    COPY_ROW8\n    NEXT_ROW\n"
        "    COPY_ROW8\n    NEXT_ROW\n"
        "    COPY_ROW8\n    NEXT_ROW\n"
        "    pop esi\n"
        "    pop edi\n"
        "    ret\n"
        ".byte 0x8d, 0x49, 0x00\n"                       /* lea ecx, [ecx+0]: alignment padding of the original */
        ".Lb8_special:\n"
        "    cmp al, 0xff\n"
        "    jne .Lb8_notsplit\n"
        /* 0xff: four 4x4 blocks */
        "    add esi, 0x1\n"
        "    push edi\n"
        "    call " RE_SYM(Bl16_Block4x4) "\n"
        "    add edi, 0x8\n"
        "    call " RE_SYM(Bl16_Block4x4) "\n"
        "    lea edi, [edi+ebp*4-0x8]\n"
        "    call " RE_SYM(Bl16_Block4x4) "\n"
        "    add edi, 0x8\n"
        "    call " RE_SYM(Bl16_Block4x4) "\n"
        "    pop edi\n"
        "    ret\n"
        ".Lb8_notsplit:\n"
        "    cmp al, 0xfd\n"
        "    ja .Lb8_fill_raw\n"
        "    je .Lb8_fill_table\n"
        "    cmp al, 0xf9\n"
        "    jb .Lb8_below_f9\n"
        /* 0xf9..0xfc: parameter colour (the table base is biased by 2 * 0xf9) */
        "    and eax, 0xff\n"
        "    mov ecx, dword ptr ds:G_bl16ParamColors\n"
        "    add esi, 0x1\n"
        "    mov eax, dword ptr [ecx+eax*2]\n"
        "    DUP_COLOR\n"
        "    jmp .Lb8_fill\n"
        ".Lb8_fill_table:\n"
        /* 0xfd: colour = colorTable[stream[1]] */
        "    xor eax, eax\n"
        "    mov al, byte ptr [esi+0x1]\n"
        "    mov ecx, dword ptr ds:G_bl16ColorTable\n"
        "    add esi, 0x2\n"
        "    mov eax, dword ptr [ecx+eax*2]\n"
        "    DUP_COLOR\n"
        "    jmp .Lb8_fill\n"
        ".Lb8_fill_raw:\n"
        /* 0xfe: colour = the 16 bit value in the stream */
        "    xor eax, eax\n"
        "    mov eax, dword ptr [esi+0x1]\n"
        "    DUP_COLOR\n"
        "    add esi, 0x3\n"
        ".Lb8_fill:\n"
        /* ebx = the colour twice: 8 rows of 4 dword stores, two rows per step */
        "    push edi\n"
        "    push esi\n"
        "    mov eax, ebx\n"
        "    lea esi, [edi+ebp*4]\n"
        "    FILL_ROW8\n    NEXT_ROW\n"
        "    FILL_ROW8\n    NEXT_ROW\n"
        "    FILL_ROW8\n    NEXT_ROW\n"
        "    FILL_ROW8\n"
        "    sub esi, ebp\n"
        "    sub edi, ebp\n"
        "    sub esi, ebp\n"
        "    sub edi, ebp\n"
        "    pop esi\n"
        "    pop edi\n"
        "    ret\n"
        ".byte 0x8b, 0xff\n"                             /* mov edi, edi: alignment padding of the original */
        ".Lb8_below_f9:\n"
        "    cmp al, 0xf8\n"
        "    je .Lb8_glyph_raw\n"
        "    cmp al, 0xf7\n"
        "    jne .Lb8_copy_prev2\n"
        /* 0xf7: glyph index stream[1], colours from the table at stream[2], stream[3] */
        "    GLYPH_COLORS_TABLE\n"
        "    xor ebx, ebx\n"
        "    mov bl, byte ptr [esi+0x1]\n"
        "    add esi, 0x4\n"
        "    jmp .Lb8_glyph\n"
        ".Lb8_glyph_raw:\n"
        /* 0xf8: glyph index stream[1], two raw colours at stream[2..5] */
        "    mov ecx, dword ptr [esi+0x2]\n"
        "    xor ebx, ebx\n"
        "    mov bl, byte ptr [esi+0x1]\n"
        "    add esi, 0x6\n"
        ".Lb8_glyph:\n"
        /* glyph record = glyphTable + index * 0x184 (computed as index * (4 + 3 * 128)) */
        "    lea eax, [ebx*4+0x0]\n"
        "    shl ebx, 0x7\n"
        "    add eax, ebx\n"
        "    add eax, ebx\n"
        "    add eax, ebx\n"
        "    add eax, dword ptr ds:G_bl16Glyph8\n"
        "    GLYPH_FILL 0x80, 0x180, 0x181\n"
        "    ret\n"
        ".byte 0x8d, 0x49, 0x00\n"                       /* lea ecx, [ecx+0]: alignment padding of the original */
        ".Lb8_copy_prev2:\n"
        /* 0xf6: copy from the frame before the previous one */
        "    add esi, 0x1\n"
        "    push edi\n"
        "    push esi\n"
        "    mov ecx, dword ptr ds:G_bl16Prev2Offset\n"
        "    lea esi, [edi+ebp*4]\n"
        "    mov edx, ecx\n"
        "    COPY_ROW8\n    NEXT_ROW\n"
        "    COPY_ROW8\n    NEXT_ROW\n"
        "    COPY_ROW8\n    NEXT_ROW\n"
        "    COPY_ROW8\n    NEXT_ROW\n"
        "    pop esi\n"
        "    pop edi\n"
        "    ret\n"
        ".att_syntax prefix\n");
}
RE_HOOK(0x0052E40E, Bl16_Block8x8);

// 0052e7a3  Bl16_Block4x4: the same for a 4x4 block (rows of 8 bytes); 0xff splits into four Bl16_Block2x2. Size 0x1c4.
__attribute__((naked)) void Bl16_Block4x4(void)
{
    __asm__(
        ".intel_syntax noprefix\n"
        "    mov al, byte ptr [esi]\n"
        "    cmp al, 0xf5\n"
        "    ja .Lb4_special\n"
        "    jne .Lb4_mv_table\n"
        "    movsx ecx, word ptr [esi+0x1]\n"
        "    add ecx, ecx\n"
        "    add esi, 0x3\n"
        "    jmp .Lb4_copy\n"
        ".Lb4_mv_table:\n"
        "    and eax, 0xff\n"
        "    mov ecx, dword ptr ds:G_bl16MvOffsets\n"
        "    add esi, 0x1\n"
        "    movsx ecx, word ptr [ecx+eax*2]\n"
        "    add ecx, ecx\n"
        ".Lb4_copy:\n"
        "    push edi\n"
        "    push esi\n"
        "    add ecx, dword ptr ds:G_bl16PrevOffset\n"
        "    lea esi, [edi+ebp*2]\n"
        "    mov edx, ecx\n"
        "    COPY_ROW4\n    NEXT_ROW\n"
        "    COPY_ROW4\n"
        "    pop esi\n"
        "    pop edi\n"
        "    ret\n"
        ".byte 0x8b, 0xff\n"                             /* mov edi, edi: alignment padding of the original */
        ".Lb4_special:\n"
        "    cmp al, 0xff\n"
        "    jne .Lb4_notsplit\n"
        /* 0xff: four 2x2 blocks */
        "    add esi, 0x1\n"
        "    push edi\n"
        "    call " RE_SYM(Bl16_Block2x2) "\n"
        "    add edi, 0x4\n"
        "    call " RE_SYM(Bl16_Block2x2) "\n"
        "    lea edi, [edi+ebp*2-0x4]\n"
        "    call " RE_SYM(Bl16_Block2x2) "\n"
        "    add edi, 0x4\n"
        "    call " RE_SYM(Bl16_Block2x2) "\n"
        "    pop edi\n"
        "    ret\n"
        ".Lb4_notsplit:\n"
        "    cmp al, 0xfd\n"
        "    ja .Lb4_fill_raw\n"
        "    je .Lb4_fill_table\n"
        "    cmp al, 0xf9\n"
        "    jb .Lb4_below_f9\n"
        "    and eax, 0xff\n"
        "    mov ecx, dword ptr ds:G_bl16ParamColors\n"
        "    add esi, 0x1\n"
        "    mov eax, dword ptr [ecx+eax*2]\n"
        "    DUP_COLOR\n"
        "    jmp .Lb4_fill\n"
        ".Lb4_fill_table:\n"
        "    xor eax, eax\n"
        "    mov al, byte ptr [esi+0x1]\n"
        "    mov ecx, dword ptr ds:G_bl16ColorTable\n"
        "    add esi, 0x2\n"
        "    mov eax, dword ptr [ecx+eax*2]\n"
        "    DUP_COLOR\n"
        "    jmp .Lb4_fill\n"
        ".Lb4_fill_raw:\n"
        "    mov eax, dword ptr [esi+0x1]\n"
        "    DUP_COLOR\n"
        "    add esi, 0x3\n"
        ".Lb4_fill:\n"
        /* rows 0..3 through two pointers (edi and edx = edi, the second dword of each row at +4) */
        "    mov eax, ebx\n"
        "    mov edx, edi\n"
        "    mov ecx, ebp\n"
        "    mov dword ptr [edi], ebx\n"
        "    mov dword ptr [edx+0x4], eax\n"
        "    add edi, ebp\n"
        "    add edx, ecx\n"
        "    mov dword ptr [edi], ebx\n"
        "    mov dword ptr [edx+0x4], eax\n"
        "    mov dword ptr [edi+ebp*1], ebx\n"
        "    mov dword ptr [edx+ecx*1+0x4], eax\n"
        "    mov dword ptr [edi+ebp*2], ebx\n"
        "    mov dword ptr [edx+ecx*2+0x4], eax\n"
        "    sub edi, ebp\n"
        "    ret\n"
        "    nop\n"                                         /* alignment padding of the original */
        ".Lb4_below_f9:\n"
        "    cmp al, 0xf8\n"
        "    je .Lb4_glyph_raw\n"
        "    cmp al, 0xf7\n"
        "    jne .Lb4_copy_prev2\n"
        "    GLYPH_COLORS_TABLE\n"
        "    xor eax, eax\n"
        "    mov al, byte ptr [esi+0x1]\n"
        "    add esi, 0x4\n"
        "    jmp .Lb4_glyph\n"
        ".Lb4_glyph_raw:\n"
        "    mov ecx, dword ptr [esi+0x2]\n"
        "    xor eax, eax\n"
        "    mov al, byte ptr [esi+0x1]\n"
        "    add esi, 0x6\n"
        ".Lb4_glyph:\n"
        /* glyph record = glyphTable + index * 0x80 */
        "    shl eax, 0x7\n"
        "    add eax, dword ptr ds:G_bl16Glyph4\n"
        "    GLYPH_FILL 0x20, 0x60, 0x61\n"
        "    ret\n"
        "    nop\n"                                         /* alignment padding of the original */
        ".Lb4_copy_prev2:\n"
        "    add esi, 0x1\n"
        "    push edi\n"
        "    push esi\n"
        "    mov ecx, dword ptr ds:G_bl16Prev2Offset\n"
        "    lea esi, [edi+ebp*2]\n"
        "    mov edx, ecx\n"
        "    COPY_ROW4\n    NEXT_ROW\n"
        "    COPY_ROW4\n"
        "    pop esi\n"
        "    pop edi\n"
        "    ret\n"
        ".att_syntax prefix\n");
}
RE_HOOK(0x0052E7A3, Bl16_Block4x4);

// 0052e967  Bl16_Block2x2: the same for a 2x2 block (rows of 4 bytes, no glyphs). Size 0x10d (Ghidra says 0x105).
//   op <= 0xf5: copy; 0xf6: copy from the frame before; 0xf7: four colour table pixels (stream[1..4], row by row);
//   0xf8 / 0xff: four raw pixels (stream[1..8], two dwords); 0xf9..0xfe: fill
__attribute__((naked)) void Bl16_Block2x2(void)
{
    __asm__(
        ".intel_syntax noprefix\n"
        "    mov al, byte ptr [esi]\n"
        "    cmp al, 0xf5\n"
        "    ja .Lb2_special\n"
        "    jne .Lb2_mv_table\n"
        "    movsx ecx, word ptr [esi+0x1]\n"
        "    add ecx, ecx\n"
        "    add esi, 0x3\n"
        "    jmp .Lb2_copy\n"
        ".Lb2_mv_table:\n"
        "    and eax, 0xff\n"
        "    mov ecx, dword ptr ds:G_bl16MvOffsets\n"
        "    add esi, 0x1\n"
        "    movsx ecx, word ptr [ecx+eax*2]\n"
        "    add ecx, ecx\n"
        ".Lb2_copy:\n"
        /* two rows of one dword each, no esi / edi pair here */
        "    add ecx, dword ptr ds:G_bl16PrevOffset\n"
        "    mov eax, dword ptr [edi+ecx]\n"
        "    mov dword ptr [edi], eax\n"
        "    add edi, ebp\n"
        "    mov eax, dword ptr [edi+ecx]\n"
        "    mov dword ptr [edi], eax\n"
        "    sub edi, ebp\n"
        "    ret\n"
        "    nop\n"                                         /* alignment padding of the original */
        ".Lb2_special:\n"
        "    cmp al, 0xff\n"
        "    je .Lb2_raw4\n"
        "    cmp al, 0xf8\n"
        "    jne .Lb2_notraw4\n"
        ".Lb2_raw4:\n"
        /* 0xf8 / 0xff: row 0 = stream[1..4], row 1 = stream[5..8] */
        "    mov eax, dword ptr [esi+0x1]\n"
        "    mov dword ptr [edi], eax\n"
        "    mov ebx, dword ptr [esi+0x5]\n"
        "    mov dword ptr [edi+ebp*1], ebx\n"
        "    add esi, 0x9\n"
        "    ret\n"
        "    nop\n"                                         /* alignment padding of the original */
        ".Lb2_notraw4:\n"
        "    cmp al, 0xfd\n"
        "    ja .Lb2_fill_raw\n"
        "    je .Lb2_fill_table\n"
        "    cmp al, 0xf9\n"
        "    jb .Lb2_below_f9\n"
        "    and eax, 0xff\n"
        "    mov ecx, dword ptr ds:G_bl16ParamColors\n"
        "    add esi, 0x1\n"
        "    mov eax, dword ptr [ecx+eax*2]\n"
        "    DUP_COLOR\n"
        "    mov dword ptr [edi], ebx\n"
        "    mov dword ptr [edi+ebp*1], ebx\n"
        "    ret\n"
        ".byte 0x8d, 0x49, 0x00\n"                       /* lea ecx, [ecx+0]: alignment padding of the original */
        ".Lb2_fill_table:\n"
        "    xor eax, eax\n"
        "    mov al, byte ptr [esi+0x1]\n"
        "    mov ecx, dword ptr ds:G_bl16ColorTable\n"
        "    add esi, 0x2\n"
        "    mov eax, dword ptr [ecx+eax*2]\n"
        "    DUP_COLOR\n"
        "    mov dword ptr [edi], ebx\n"
        "    mov dword ptr [edi+ebp*1], ebx\n"
        "    ret\n"
        "    nop\n"                                         /* alignment padding of the original */
        ".Lb2_fill_raw:\n"
        "    mov eax, dword ptr [esi+0x1]\n"
        "    DUP_COLOR\n"
        "    add esi, 0x3\n"
        "    mov dword ptr [edi], ebx\n"
        "    mov dword ptr [edi+ebp*1], ebx\n"
        "    ret\n"
        ".Lb2_below_f9:\n"
        "    cmp al, 0xf7\n"
        "    jne .Lb2_f6\n"
        /* 0xf7: the four bytes stream[1..4] index the colour table: pixels (0,0) (1,0) (0,1) (1,1) */
        "    mov ecx, dword ptr ds:G_bl16ColorTable\n"
        "    mov ebx, dword ptr [esi+0x1]\n"
        "    xor eax, eax\n"
        "    mov al, bl\n"
        "    mov edx, dword ptr [ecx+eax*2]\n"
        "    mov word ptr [edi], dx\n"
        "    mov al, bh\n"
        "    mov edx, dword ptr [ecx+eax*2]\n"
        "    mov word ptr [edi+0x2], dx\n"
        "    shr ebx, 0x10\n"
        "    mov al, bl\n"
        "    mov edx, dword ptr [ecx+eax*2]\n"
        "    mov word ptr [edi+ebp*1], dx\n"
        "    mov al, bh\n"
        "    mov edx, dword ptr [ecx+eax*2]\n"
        "    add esi, 0x5\n"
        "    mov word ptr [edi+ebp*1+0x2], dx\n"
        "    ret\n"
        ".byte 0x8b, 0xff\n"                             /* mov edi, edi: alignment padding of the original */
        ".Lb2_f6:\n"
        /* (never taken for op < 0xf6: those were handled above; 0xf6 itself copies from the frame before) */
        "    cmp al, 0xf6\n"
        "    jb .Lb2_end\n"
        "    add esi, 0x1\n"
        "    mov ecx, dword ptr ds:G_bl16Prev2Offset\n"
        "    mov eax, dword ptr [edi+ecx]\n"
        "    mov dword ptr [edi], eax\n"
        "    add edi, ebp\n"
        "    mov eax, dword ptr [edi+ecx]\n"
        "    mov dword ptr [edi], eax\n"
        "    sub edi, ebp\n"
        ".Lb2_end:\n"
        "    ret\n"
        ".att_syntax prefix\n");
}
RE_HOOK(0x0052E967, Bl16_Block2x2);

// @ 0x0052E351  Bl16_DecodeBlocks
// Subcodec 2. prevOffset / prev2Offset are pixel distances from dst to delta1 / delta0.
// Blocks are visited 8 pixels apart; after each block row the pointer advances 7 more rows
// (14 * width bytes), as in the original (also when width is not a multiple of 8).
void __cdecl Bl16_DecodeBlocks(u16 *dst, const u8 *src, s32 prevOffset, s32 prev2Offset, s32 width,
                               const s16 *mvOffsets, const u16 *paramColors, s32 height, s32 unused,
                               Bl16Glyph4 *glyph4, Bl16Glyph8 *glyph8, const u16 *colorTable)
{
    (void)unused;
    // The globals the block kernels read (the original also keeps its loop counters and the row skip in globals; nothing
    // else reads those).
    RE_GLOBAL(0x007086A4, s32) = prevOffset * 2;
    RE_GLOBAL(0x007086B4, s32) = prev2Offset * 2;
    RE_GLOBAL(0x007086AC, s32) = width;
    RE_GLOBAL(0x00708698, const s16 *) = mvOffsets;
    RE_GLOBAL(0x007086A0, const u8 *) = (const u8 *)paramColors - 2 * 0xF9;   // biased: the opcode 0xf9.. indexes it
    RE_GLOBAL(0x007086BC, Bl16Glyph4 *) = glyph4;
    RE_GLOBAL(0x0070869C, Bl16Glyph8 *) = glyph8;
    RE_GLOBAL(0x007086B8, const u16 *) = colorTable;

    s32 pitch = width * 2;
    u8 *block = (u8 *)dst;
    // the original keeps its loop counters (u8, so 0 = 256 passes) and the row skip in globals
    RE_GLOBAL(0x007086A8, u8) = (u8)((u32)(height + 7) >> 3);    // block rows left
    RE_GLOBAL(0x007086B0, u8) = (u8)((u32)(width + 7) >> 3);     // block columns per row
    RE_GLOBAL(0x00708694, s32) = pitch * 7;                      // after a block row: 7 more pixel rows
    do {
        RE_GLOBAL(0x007086A9, u8) = RE_GLOBAL(0x007086B0, u8);   // block columns left
        do {
            // Bl16_Block8x8: esi = stream (advanced), edi = block, ebp = pitch; the kernel preserves edi / ebp
            s32 pitchReg = pitch;                      // ecx: the kernel uses it as scratch
            __asm__ volatile(
                "push %%ebp\n\t"
                "mov %%ecx, %%ebp\n\t"
                "call " RE_SYM(Bl16_Block8x8) "\n\t"
                "pop %%ebp"
                : "+S"(src), "+D"(block), "+c"(pitchReg)
                :
                : "eax", "ebx", "edx", "cc", "memory");
            block += 16;
        } while (--RE_GLOBAL(0x007086A9, u8) != 0);
        block += RE_GLOBAL(0x00708694, s32);
    } while (--RE_GLOBAL(0x007086A8, u8) != 0);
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
