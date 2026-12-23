// Run-length encoder of the INSANE memory library (5bacf0..5badc6, in the CRT address range), the counterpart of
// Rle_Decode (550b80, memory.c). Output is a sequence of groups: a control byte c with count (c >> 1) + 1 followed by
// either `count` literal bytes (bit 0 clear) or one byte repeated `count` times (bit 0 set); counts go up to 128.
// A run is only started after 4 equal bytes in a row inside a literal group (3 equal bytes at a group start).
// The encoder is a small state machine kept in globals (one encode at a time); only Rle_Encode (ImageBank) calls it.

#include "re/hook.h"
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/window/bitdraw.h"

enum { kRleLiteral = 0, kRleRun = 1, kRlePending = 2, kRleStart = 3 };

#define g_rleEncState  RE_GLOBAL(0x00703510, s32)  // kRle*
#define g_rleEncMax    RE_GLOBAL(0x00703514, s32)  // output limit
RE_VAR(0x00703518, u8 *, g_rleEncOut);  // next output byte
RE_VAR_DEF(0x00703518, 0x4, u8 *, g_rleEncOut);
#define g_rleEncLen    RE_GLOBAL(0x0070351C, s32)  // bytes written so far
RE_VAR(0x00703520, u8 *, g_rleEncCtl);  // control byte of the open group
RE_VAR_DEF(0x00703520, 0x4, u8 *, g_rleEncCtl);
#define g_rleEncRepeat RE_GLOBAL(0x00703524, s32)  // equal bytes seen in a row inside a literal group
#define g_rleEncLast   RE_GLOBAL(0x00703528, u8)   // previous input byte

static void __cdecl Rle_EncodeBegin(void *dst, s32 max);
static s32 __cdecl Rle_EncodeByte(u8 b);
static s32 __cdecl Rle_EncodeEnd(void);

// @ 0x005bacf0  Rle_Encode
// Returns the encoded size; 0 when the output would pass `max` (also when the input is empty).
s32 __cdecl Rle_Encode(void *dst, const void *src, s32 n, s32 max)
{
    const u8 *in = (const u8 *)src;
    Rle_EncodeBegin(dst, max);
    while (n-- != 0) {
        u8 b = *in++;
        if (Rle_EncodeByte(b) != 0)
            return 0;
    }
    return Rle_EncodeEnd();
}
RE_HOOK(0x005BACF0, Rle_Encode);

// @ 0x005bad44  Rle_EncodeBegin
static void __cdecl Rle_EncodeBegin(void *dst, s32 max)
{
    g_rleEncLen = 0;
    g_rleEncMax = max;
    g_rleEncOut = (u8 *)dst;
    g_rleEncState = kRleStart;
}
RE_HOOK(0x005BAD44, Rle_EncodeBegin);

// @ 0x005bad6e  Rle_EncodeEnd (flush)
// A byte still pending is written as a one-byte literal group (when it fits); returns the output size, 0 when it does not fit.
static s32 __cdecl Rle_EncodeEnd(void)
{
    if (g_rleEncState == kRlePending) {
        if (g_rleEncLen >= g_rleEncMax)
            return 0;
        *g_rleEncOut = 0;
        g_rleEncOut++;
        *g_rleEncOut = g_rleEncLast;
        g_rleEncLen += 2;
    }
    return g_rleEncLen;
}
RE_HOOK(0x005BAD6E, Rle_EncodeEnd);

// @ 0x005badc6  Rle_EncodeByte
// Feeds one byte; returns -1 when the output limit is reached, else 0.
static s32 __cdecl Rle_EncodeByte(u8 b)
{
    switch (g_rleEncState) {
    case kRleLiteral:
        if (b == g_rleEncLast)
            g_rleEncRepeat++;
        else
            g_rleEncRepeat = 0;
        if (g_rleEncRepeat < 3) {
            if (g_rleEncLen >= g_rleEncMax)
                return -1;
            *g_rleEncCtl += 2;
            *g_rleEncOut = b;
            g_rleEncOut++;
            if (*g_rleEncCtl == 0xfe)
                g_rleEncState = kRleStart;
            g_rleEncLen++;
        } else {
            // the last two literals and this byte become a run of 3 (size unchanged)
            *g_rleEncCtl -= 4;
            g_rleEncOut -= 2;
            g_rleEncCtl = g_rleEncOut;
            g_rleEncOut++;
            *g_rleEncCtl = 5;
            g_rleEncState = kRleRun;
            *g_rleEncOut = b;
            g_rleEncOut++;
        }
        break;
    case kRleRun:
        if (b == g_rleEncLast) {
            *g_rleEncCtl += 2;
            if (*g_rleEncCtl == 0xff)
                g_rleEncState = kRleStart;
        } else {
            g_rleEncState = kRlePending;
        }
        break;
    case kRlePending:
        if (b == g_rleEncLast) {
            if (g_rleEncLen >= g_rleEncMax)
                return -1;
            g_rleEncCtl = g_rleEncOut;
            g_rleEncOut++;
            *g_rleEncCtl = 3;
            g_rleEncState = kRleRun;
            *g_rleEncOut = b;
            g_rleEncOut++;
            g_rleEncLen += 2;
        } else {
            if (g_rleEncLen >= g_rleEncMax)
                return -1;
            g_rleEncCtl = g_rleEncOut;
            g_rleEncOut++;
            *g_rleEncCtl = 2;
            g_rleEncState = kRleLiteral;
            *g_rleEncOut = g_rleEncLast;
            g_rleEncOut++;
            *g_rleEncOut = b;
            g_rleEncOut++;
            g_rleEncLen += 3;
            g_rleEncRepeat = 0;
        }
        break;
    case kRleStart:
        g_rleEncState = kRlePending;
        break;
    default:
        break;
    }
    g_rleEncLast = b;
    return 0;
}
RE_HOOK(0x005BADC6, Rle_EncodeByte);
