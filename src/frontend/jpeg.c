// frontend/jpeg.c: the game's own baseline JPEG decoder (used for backdrops). Only the bit
// reader and block allocation are ported; the rest is still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\jpeg.c.
#include "frontend/common.h"

// 0043a39a: next bit of the entropy-coded data, MSB first. A 0xff byte is followed by a stuffing
// byte which is skipped; 0xff 0xd9 (EOI) sets d->eoi, after which zero bytes are fed.
u32 __cdecl JpegDec_GetBit(JpegDec* d)
{
    if (d->bitsLeft == 0) {
        d->bitsLeft = 8;
        u16 byte;
        if (d->eoi == 0) {
            byte = *d->cursor;
            d->cursor++;
        } else {
            byte = 0;
        }
        d->bitBuf = byte;
        if (d->bitBuf == 0xff) {
            u8 next = *d->cursor;
            d->cursor++;
            if (next == 0xd9)
                d->eoi = 1;
        }
    }
    d->bitsLeft--;
    u16 old = d->bitBuf;
    d->bitBuf = (u16)(d->bitBuf << 1);
    return (old >> 7) & 1;
}
RE_HOOK(0x0043A39A, JpegDec_GetBit);

// 0043a2ff: n bits as a number, MSB first (n is a byte)
s32 __cdecl JpegDec_GetBits(JpegDec* d, u8 n)
{
    s32 value = 0;
    for (u8 i = 0; i < n; i++) {
        u32 bit;
        if (d->bitsLeft == 0) {
            bit = JpegDec_GetBit(d);
        } else {
            d->bitsLeft--;
            d->bitBuf = (u16)(d->bitBuf << 1);
            bit = (d->bitBuf >> 8) & 1;
        }
        value = (s32)bit + value * 2;
    }
    return value;
}
RE_HOOK(0x0043A2FF, JpegDec_GetBits);

// 00437a6d: one 0x800 byte buffer cut into 16 block rows of 0x80 bytes (pointers at +0x77c)
void __cdecl JpegDec_AllocBlocks(JpegDec* d)
{
    u8* buf = (u8*)gsys_malloc(0x800, *(u16*)((u8*)d + 0xc));
    FRONTEND_ASSERT(buf != NULL, "buffer", "jpeg.c", 0x421);
    for (u8 i = 0; i < 0x10; i++)
        *(u8**)((u8*)d + 0x77c + (u32)i * 4) = buf + (u32)i * 0x80;
}
RE_HOOK(0x00437A6D, JpegDec_AllocBlocks);
