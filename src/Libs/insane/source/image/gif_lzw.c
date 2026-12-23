// The GIF LZW decoder of the INSANE image library (0053ea08..0053ef96), used by Readgif.c. It is linked in the middle of
// the libjpeg objects, so it was taken for a part of libjpeg at first. No assert names the source file; the file name is
// ours. Codes are read least significant bit first from length-prefixed sub-blocks through the FILE.io service; strings
// come out of the stack backwards, so NextPixel pops one pixel per call and refills the stack when it is empty.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"

typedef s32(__cdecl *LzwReadFn)(void *f, void *buf, s32 len);

RE_VAR(0x006CAB64, void**, g_lzwFile);  // FILE.io table, slot 2 = Read
RE_VAR_DEF(0x006CAB64, 0x4, void**, g_lzwFile);
#define g_lzwPrevCode   RE_GLOBAL(0x006C5C20, s16)
#define g_lzwInitBits   RE_GLOBAL(0x006C5C24, s16)
#define g_lzwByte       RE_GLOBAL(0x006C5C28, u8)        // byte the next code starts in
#define g_lzwFirstFree  RE_GLOBAL(0x006C5C2C, s32)
#define g_lzwFree       RE_GLOBAL(0x006C5C30, s16)       // next table entry
#define g_lzwBlock      RE_ARRAY(0x006C5C38, u8)         // current sub-block
#define g_lzwBlockPos   RE_GLOBAL(0x006CAB70, s16)
#define g_lzwClear      RE_GLOBAL(0x006CAB74, s32)
#define g_lzwStack      RE_ARRAY(0x006CAB78, u8)
#define g_lzwEnd        RE_GLOBAL(0x006CBF08, s32)
RE_VAR(0x006CBF0C, u8 *, g_lzwSp);
RE_VAR_DEF(0x006CBF0C, 0x4, u8 *, g_lzwSp);
#define g_lzwBits       RE_GLOBAL(0x006CBF10, s16)
#define g_lzwFirstByte  RE_GLOBAL(0x006CBF14, u16)
#define g_lzwCleared    RE_GLOBAL(0x006CBF18, s32)
#define g_lzwBitPos     RE_GLOBAL(0x006CBF1C, s16)       // 0..7
#define g_lzwBlockLen   RE_GLOBAL(0x006CE638, s16)       // only the low byte is read from the file
#define g_lzwMaxCode    RE_GLOBAL(0x006CE63C, s16)
#define g_lzwTableSize  RE_GLOBAL(0x00638FF8, s16)       // 0x1000
#define g_lzwMasks      RE_ARRAY(0x00639010, u8)         // 0, 1, 3, 7 ... 0xff
RE_VAR(0x0063901C, s16 *, g_lzwPrefix);
RE_VAR(0x00639020, u8 *, g_lzwSuffix);

s16 __cdecl GifLzw_NextCode(void *file);
s16 __cdecl GifLzw_NextByte(void *file);

// 0053ea08
s32 __cdecl GifLzw_Init(void *fileSvc, s32 codeSize)
{
    g_lzwFile = fileSvc;
    g_lzwInitBits = (s16)(codeSize + 1);
    g_lzwClear = 1 << codeSize;
    g_lzwEnd = g_lzwClear + 1;
    g_lzwFirstFree = g_lzwEnd + 1;
    g_lzwBits = g_lzwInitBits;
    g_lzwCleared = 0;
    g_lzwBits = g_lzwInitBits;
    g_lzwMaxCode = (s16)((1 << g_lzwBits) - 1);
    memset(g_lzwPrefix, 0, 0x400);
    for (s16 i = 255; i >= 0; i--)
        g_lzwSuffix[i] = (u8)i;
    g_lzwFree = (s16)g_lzwFirstFree;
    g_lzwSp = g_lzwStack;
    g_lzwBlockPos = g_lzwBlockLen;
    g_lzwBitPos = 0;
    return 0;
}
RE_HOOK(0x0053EA08, GifLzw_Init);

// 0053eaff: the next pixel, or -1 at the end code (or for a negative code).
s32 __cdecl GifLzw_NextPixel(void *file)
{
    if (g_lzwSp == g_lzwStack) {
        s16 code = GifLzw_NextCode(file);
        if (code <= -1)
            return -1;
        if (code == g_lzwClear) {
            memset(g_lzwPrefix, 0, 0x400);
            g_lzwCleared = 1;
            g_lzwFree = (s16)(g_lzwFirstFree - 1);
            code = GifLzw_NextCode(file);
            if (code == -1)
                return -1;
        }
        if (code == g_lzwEnd)
            return -1;
        s16 inCode = code;
        if (code >= g_lzwFree) {
            *g_lzwSp = (u8)g_lzwFirstByte;
            g_lzwSp++;
            code = g_lzwPrevCode;
        }
        while (code >= g_lzwEnd) {
            *g_lzwSp = g_lzwSuffix[code];
            g_lzwSp++;
            code = g_lzwPrefix[code];
        }
        g_lzwFirstByte = g_lzwSuffix[code];
        *g_lzwSp = (u8)g_lzwFirstByte;
        g_lzwSp++;
        code = g_lzwFree;
        if (code < g_lzwTableSize) {
            g_lzwPrefix[code] = g_lzwPrevCode;
            g_lzwSuffix[code] = (u8)g_lzwFirstByte;
            g_lzwFree = (s16)(code + 1);
        }
        g_lzwPrevCode = inCode;
    }
    g_lzwSp--;
    return *g_lzwSp;
}
RE_HOOK(0x0053EAFF, GifLzw_NextPixel);

// 0053ecd3: the next code. Quirk: the three end-of-data tests compare a sign-extended short with 0xffff, so they never
// hold; after a read error the bits are 1s.
s16 __cdecl GifLzw_NextCode(void *file)
{
    if (g_lzwFree > g_lzwMaxCode) {
        g_lzwBits++;
        if (g_lzwBits == 12)
            g_lzwMaxCode = g_lzwTableSize;
        else
            g_lzwMaxCode = (s16)((1 << g_lzwBits) - 1);
    }
    if (g_lzwCleared > 0) {
        g_lzwBits = g_lzwInitBits;
        g_lzwMaxCode = (s16)((1 << g_lzwBits) - 1);
        g_lzwCleared = 0;
    }
    s16 code;
    if (g_lzwBitPos == 0) {
        code = GifLzw_NextByte(file);
        if (code == 0xffff)
            return -1;
        g_lzwByte = (u8)code;
    }
    s16 shift = g_lzwBitPos;
    s16 left = g_lzwBits;
    shift &= 7;
    code = (s16)(g_lzwByte >> shift);
    left -= (s16)(8 - shift);
    shift = (s16)(8 - shift);
    if (left >= 8) {
        s16 b = GifLzw_NextByte(file);
        if (b == 0xffff)
            return -1;
        g_lzwByte = (u8)b;
        code |= (s16)(g_lzwByte << shift);
        shift += 8;
        left -= 8;
    }
    if (left > 0) {
        s16 b = GifLzw_NextByte(file);
        if (b == 0xffff)
            return -1;
        g_lzwByte = (u8)b;
        code |= (s16)((b & g_lzwMasks[left]) << shift);
    }
    g_lzwBitPos += g_lzwBits;
    g_lzwBitPos &= 7;
    return (s16)(code & ((1 << g_lzwBits) - 1));
}
RE_HOOK(0x0053ECD3, GifLzw_NextCode);

// 0053eeff: the next data byte; reads the next sub-block when the current one is used up. -1 on a short read.
s16 __cdecl GifLzw_NextByte(void *file)
{
    if (g_lzwBlockPos == g_lzwBlockLen) {
        g_lzwBlockLen = 0;
        if (((LzwReadFn)g_lzwFile[2])(file, &g_lzwBlockLen, 1) != 1)
            return -1;
        if (((LzwReadFn)g_lzwFile[2])(file, g_lzwBlock, g_lzwBlockLen) != g_lzwBlockLen)
            return -1;
        g_lzwBlockPos = 0;
    }
    return g_lzwBlock[g_lzwBlockPos++];
}
RE_HOOK(0x0053EEFF, GifLzw_NextByte);

RE_VAR_DATA(0x0063901C, 0x4, s16 *, g_lzwPrefix,
(s16*)RE_ADDR(0x006CBF20));

RE_VAR_DATA(0x00639020, 0x4, u8 *, g_lzwSuffix,
(u8*)RE_ADDR(0x006C5D38));
