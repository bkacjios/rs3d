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

#define JD_U8(d, off)   (*(u8*)((u8*)(d) + (off)))
#define JD_PTR(d, off)  (*(void**)((u8*)(d) + (off)))

// 00436b08: free everything the decoder allocated, then the decoder itself. Component buffers
// (0xa8 bytes per component from +0x5c, bit i of the byte at +0x48 = component i present), the
// three Huffman tables (0x2c bytes from +0x708, tables 0..2 only), the block rows (+0x77c), the
// file buffer (+0x50, allocated 0x100 bytes before its start) and four more buffers.
void __cdecl JpegDec_Free(JpegDec* d)
{
    if (d != NULL) {
        for (u8 i = 0; i < 4; i++) {
            if (JD_U8(d, 0x48) & (1 << i)) {
                gsys_free(*(void**)((u8*)d + 0x5c + (u32)i * 0xa8));
                gsys_free(*(void**)((u8*)d + 0x60 + (u32)i * 0xa8));
            }
        }
        for (u8 i = 0; i < 3; i++) {
            void* p = *(void**)((u8*)d + 0x708 + (u32)i * 0x2c);
            if (p != NULL)
                gsys_free(p);
        }
        if (JD_PTR(d, 0x77c) != NULL)
            gsys_free(JD_PTR(d, 0x77c));
        if (JD_PTR(d, 0x50) != NULL) {
            JD_PTR(d, 0x50) = (u8*)JD_PTR(d, 0x50) - 0x100;
            gsys_free(JD_PTR(d, 0x50));
        }
        if (JD_PTR(d, 0x7d8) != NULL)
            gsys_free(JD_PTR(d, 0x7d8));
        if (JD_PTR(d, 0x7dc) != NULL)
            gsys_free(JD_PTR(d, 0x7dc));
        if (JD_PTR(d, 0x7e0) != NULL)
            gsys_free(JD_PTR(d, 0x7e0));
        if (JD_PTR(d, 0x7e4) != NULL)
            gsys_free(JD_PTR(d, 0x7e4));
        if (JD_PTR(d, 0x30) != NULL)
            gsys_free(JD_PTR(d, 0x30));
    }
    gsys_free(d);
}
RE_HOOK(0x00436B08, JpegDec_Free);

// 00436caa: check the JFIF APP0 header at the start of the file (cursor at +0x34, file start at
// +0x30). Returns 0 when valid, otherwise 3 (bad marker/identifier), 4 (version != 1.1), 7
// (embedded thumbnail) or 8 (segment length does not match what was read).
u8 __cdecl JpegDec_FindJfif(JpegDec* d)
{
    static const u8 marker[2] = { 0xff, 0xe0 };
    static const u8 ident[5] = { 'J', 'F', 'I', 'F', 0 };
    u8** cur = (u8**)((u8*)d + 0x34);
    for (u32 i = 0; i < 2; i++) {
        u8 b = **cur;
        (*cur)++;
        if (b != marker[i])
            return 3;
    }
    u16 len = (u16)(((*cur)[0] << 8) | (*cur)[1]);
    *cur += 2;
    for (u32 i = 0; i < 5; i++) {
        u8 b = **cur;
        (*cur)++;
        if (b != ident[i])
            return 3;
    }
    u16 version = (u16)(((*cur)[0] << 8) | (*cur)[1]);
    *cur += 2;
    if (version != 0x101)
        return 4;
    for (u32 i = 0; i < 5; i++)
        (*cur)++;
    u8 thumbW = **cur;
    (*cur)++;
    u8 thumbH = **cur;
    (*cur)++;
    if (thumbW != 0 || thumbH != 0)
        return 7;
    if ((u32)(*cur - (u8*)JD_PTR(d, 0x30)) != (u32)len + 4)
        return 8;
    return 0;
}
RE_HOOK(0x00436CAA, JpegDec_FindJfif);
