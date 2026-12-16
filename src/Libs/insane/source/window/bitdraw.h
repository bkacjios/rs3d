// Bitmap drawing helpers of the INSANE bitmap library that sit in the CRT address range (5b8d30..5ba440), defined in
// src/Libs/insane/source/image/bitdraw.c. The 8-bit-only functions use bm->width as the row pitch (as the original does).
#pragma once

#include "Libs/insane/source/core.h"

// 5b8d30: beveled box: fill with `fill`, top and left edges `light`, bottom and right edges `dark`
void __cdecl Bitmap_FillFrame(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 light, s32 fill, s32 dark);
// 5b8df0: XORs the pixels of a rectangle with a colour byte (caret / selection of the text field)
void __cdecl Bitmap_XorRect(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 color);
// 5b8f90: XOR outline of a rectangle (the corners belong to the vertical sides)
void __cdecl Bitmap_OutlineRect(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 value);
// 5b9050: fills a rectangle with a tile cut out of the 8-bit bitmap `tile` (origin tx, ty, size tw x th)
void __cdecl Bitmap_FillTiled(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, InsaneBitmap *tile, s32 tx, s32 ty, s32 tw, s32 th);
// 5b90f6: fills a rectangle with a repeating pattern (patW x patH bytes at `pat`, here 2 x 2)
void __cdecl Bitmap_FillPattern(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, const u8 *pat, s32 patW, s32 patH);
// 5ba440: line (clipped to clip or the bitmap) drawn with a repeating byte pattern of patLen bytes
void __cdecl Bitmap_PatternLine(InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 patLen, const u8 *pat);
// 5b9190: the same, pattern bytes equal to the low byte of `mask` are skipped (transparent); a single point is always written
void __cdecl Bitmap_DrawPatternLine(InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 patLen, const u8 *pat, s32 mask);
// 5b9b50: line that XORs every pixel with a colour byte
void __cdecl Bitmap_XorLine(InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 color);

// 5bacf0: run-length encoder matching Rle_Decode (550b80): control byte c, count (c >> 1) + 1, bit 0 = run of one byte,
// else literals. Returns the encoded size, or 0 when the output would exceed max.
s32 __cdecl Rle_Encode(void *dst, const void *src, s32 n, s32 max);
