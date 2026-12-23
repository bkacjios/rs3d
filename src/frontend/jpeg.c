// frontend/jpeg.c: the game's own baseline JPEG decoder (used for the backdrops): header parser,
// Huffman decoder, float AAN IDCT and the colour conversion into 15 bit / 24 bit / gray strips.
// Not IJG libjpeg. Original source path D:\Scoundrel\Code\RoguePC\src\frontend\jpeg.c.
// Error codes written to Create's `err` byte: 1 no file, 2 read failed, 3 not a JFIF file,
// 4/7/8 bad JFIF header, 5 unsupported SOF, 6 out of memory, 9 DQT table id, 0xa not 8 bit,
// 0xb bad marker, 0xc component count, 0xd DHT id, 0xe SOS, 0xf missing table, 0x10 bad Huffman
// table, 0x11 too many blocks per MCU, 0x12 bad config, 0x13 component id, 0x15 size not a
// multiple of the tile, 0x16 bad mode.
#include "frontend/common.h"

RE_FUNC(0x00584550, void, __fastcall, Jpeg_MemCopy, (void* dst, const void* src, u32 n));
RE_FUNC(0x005873F0, u32, __stdcall, Jpeg_GetResourceLength, (s32 group, const char* name));
RE_FUNC(0x00586E60, s32, __stdcall, Jpeg_LoadResource, (u32 thread, u16* async, s32 group, const char* name, u16 flags));
RE_FUNC(0x00587500, u8, __stdcall, Jpeg_GetData, (u32 thread, u16* async, s32 slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x005872D0, u8, __stdcall, Jpeg_UnloadResource, (u32 thread, s32 slot));

// 005bfb00: zigzag order. A run in corrupt data can push the index of DecodeBlock up to 78: the 16 bytes that follow the
// table in the EXE belong to it.
static const u8 s_zigzag[80] = {
     0,  1,  8, 16,  9,  2,  3, 10, 17, 24, 32, 25, 18, 11,  4,  5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13,  6,  7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
    63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63,
};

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

// 00437a6d: one 0x800 byte buffer cut into 16 blocks of 0x80 bytes (64 s16 coefficients)
void __cdecl JpegDec_AllocBlocks(JpegDec* d)
{
    u8* buffer = (u8*)gsys_malloc(0x800, (u16)d->cfg.allocFlags);
    FE_ASSERT(buffer != NULL, "buffer", "jpeg.c", 0x421);
    for (u8 i = 0; i < 0x10; i++)
        d->blocks[i] = buffer + (u32)i * 0x80;
}
RE_HOOK(0x00437A6D, JpegDec_AllocBlocks);

// 00436b08: free everything the decoder allocated, then the decoder itself: the Huffman tables that huffMask names, the
// component planes, the blocks, the clamp table (allocated 0x100 bytes before its start), the colour tables and the file.
// ColorRangeLimitTab is not freed (original leak).
void __cdecl JpegDec_Free(JpegDec* d)
{
    if (d != NULL) {
        for (u8 i = 0; i < 4; i++) {
            if (d->huffMask & (1 << i)) {
                gsys_free(d->huff[i].sizes);
                gsys_free(d->huff[i].codes);
            }
        }
        for (u8 i = 0; i < 3; i++) {
            if (d->Components[i].Image != NULL)
                gsys_free(d->Components[i].Image);
        }
        if (d->blocks[0] != NULL)
            gsys_free(d->blocks[0]);
        if (d->clamp != NULL) {
            d->clamp -= 0x100;
            gsys_free(d->clamp);
        }
        if (d->tabCrR != NULL)
            gsys_free(d->tabCrR);
        if (d->tabCbB != NULL)
            gsys_free(d->tabCbB);
        if (d->tabCrG != NULL)
            gsys_free(d->tabCrG);
        if (d->tabCbG != NULL)
            gsys_free(d->tabCbG);
        if (d->file != NULL)
            gsys_free(d->file);
    }
    gsys_free(d);
}
RE_HOOK(0x00436B08, JpegDec_Free);

// 00436caa: check the JFIF APP0 header at the start of the file (read through d->cursor). Returns 0 when valid, otherwise 3 (bad marker/identifier), 4 (version != 1.1), 7
// (embedded thumbnail) or 8 (segment length does not match what was read).
u8 __cdecl JpegDec_FindJfif(JpegDec* d)
{
    static const u8 marker[2] = { 0xff, 0xe0 };
    static const u8 ident[5] = { 'J', 'F', 'I', 'F', 0 };
    for (u32 i = 0; i < 2; i++) {
        u8 b = *d->cursor;
        d->cursor++;
        if (b != marker[i])
            return 3;
    }
    u16 len = (u16)((d->cursor[0] << 8) | d->cursor[1]);
    d->cursor += 2;
    for (u32 i = 0; i < 5; i++) {
        u8 b = *d->cursor;
        d->cursor++;
        if (b != ident[i])
            return 3;
    }
    u16 version = (u16)((d->cursor[0] << 8) | d->cursor[1]);
    d->cursor += 2;
    if (version != 0x101)
        return 4;
    for (u32 i = 0; i < 5; i++)
        d->cursor++;
    u8 thumbW = *d->cursor;
    d->cursor++;
    u8 thumbH = *d->cursor;
    d->cursor++;
    if (thumbW != 0 || thumbH != 0)
        return 7;
    if ((u32)(d->cursor - d->file) != (u32)len + 4)
        return 8;
    return 0;
}
RE_HOOK(0x00436CAA, JpegDec_FindJfif);

// ---------------------------------------------------------------------------------------------
// Tables and setup

// 00437aec: two 0x580 byte clamp tables, 0..255 saturating add of a +-0x180 range. clamp (+0x50)
// is the identity table (index masked to 10 bits after +0x80 by Idct8x8), ColorRangeLimitTab (+0x54) the same
// values >> 3 (five bit channels). Both pointers point 0x100 bytes into their allocation
// (Free/Init subtract 0x100). The scratch `table` is never freed (original leak).
void __cdecl JpegDec_BuildRangeLimit(JpegDec* d)
{
    u8* table = (u8*)gsys_malloc(0x580, (u16)d->cfg.allocFlags);
    FE_ASSERT(table != NULL, "table", "jpeg.c", 0x433);
    memset(table, 0, 0x580);
    u8* p = table + 0x100;
    d->clamp = p;
    for (s32 i = 0; i < 0x100; i++)
        p[i] = (u8)i;
    p = table + 0x180;
    for (s32 i = 0x80; i < 0x200; i++)
        p[i] = 0xff;
    Jpeg_MemCopy(p + 0x380, d->clamp, 0x80);
    d->ColorRangeLimitTab = (u8*)gsys_malloc(0x580, (u16)d->cfg.allocFlags);
    FE_ASSERT(d->ColorRangeLimitTab != NULL, "d->ColorRangeLimitTab", "jpeg.c", 0x442);
    Jpeg_MemCopy(d->ColorRangeLimitTab, table, 0x580);
    for (s32 i = 0; i < 0x580; i++)
        d->ColorRangeLimitTab[i] = (u8)(d->ColorRangeLimitTab[i] >> 3);
    d->ColorRangeLimitTab += 0x100;
}
RE_HOOK(0x00437AEC, JpegDec_BuildRangeLimit);

// 00437c62: MCU geometry. mcuCols MCUs per row, mcuRowCount MCU rows, per component the plane
// size in blocks, and the table blockComp[] telling which component each block of an MCU
// belongs to (at most 16 blocks per MCU, else error 0x11).
u32 __cdecl JpegDec_ComputeMcus(JpegDec* d)
{
    s32 mcuW = (s32)d->sampH << 3;
    s32 mcuH = (s32)d->sampV << 3;
    d->mcuCols = (u16)((d->width + mcuW - 1) / mcuW);
    d->mcuRowCount = (u16)((d->height + mcuH - 1) / mcuH);
    d->blocksPerMcu = 0;
    for (u32 i = 0; i < d->ncomp; i++) {
        JpegComp* c = &d->Components[i];
        c->cols = (d->width * c->h + mcuW - 1) / mcuW;
        c->rows = (d->height * c->v + mcuH - 1) / mcuH;
        c->h2 = c->h;
        c->v2 = c->v;
        c->blocks = c->h2 * c->v2;
        c->mcuW = c->h2 << 3;
        s32 n = c->blocks;
        if (d->blocksPerMcu + n > 0x10)
            return 0x11;
        while (n-- > 0) {
            d->blockComp[d->blocksPerMcu] = (u8)i;
            d->blocksPerMcu++;
        }
        c->dcPred = 0;
    }
    return 0;
}
RE_HOOK(0x00437C62, JpegDec_ComputeMcus);

// 00437e28: sizes[] = code length of each symbol (from the 16 counts), 0 terminated, and the
// symbol count at +0xa4. Error 0x10: more than 256 symbols, 6: out of memory.
u32 __cdecl JpegDec_BuildHuffTable(JpegDec* d, u32 idx, const u8* counts)
{
    JpegHuff* t = &d->huff[idx & 0xff];
    s32 total = 0;
    for (s32 len = 1; len <= 16; len++) {
        s32 n = counts[len - 1];
        if (total + n > 0x100)
            return 0x10;
        while (n-- != 0)
            total++;
    }
    t->sizes = (u8*)gsys_malloc((u32)(total + 1), (u16)d->cfg.allocFlags);
    if (t->sizes == NULL)
        return 6;
    total = 0;
    for (s32 len = 1; len <= 16; len++) {
        s32 n = counts[len - 1];
        while (n-- != 0)
            t->sizes[total++] = (u8)len;
    }
    t->sizes[total] = 0;
    t->count = total;
    return 0;
}
RE_HOOK(0x00437E28, JpegDec_BuildHuffTable);

// 00437f83: canonical Huffman codes of every symbol. sizes are read as signed chars. Error 0x10:
// more codes of a length than fit, 6: out of memory.
u32 __cdecl JpegDec_BuildHuffCodes(JpegDec* d, u32 idx)
{
    JpegHuff* t = &d->huff[idx & 0xff];
    s32 i = 0;
    s32 code = 0;
    s32 len = (s8)t->sizes[0];
    while ((s8)t->sizes[i] != 0) {
        while ((s8)t->sizes[i] == len) {
            i++;
            code++;
        }
        if (code >= (1 << len))
            return 0x10;
        code <<= 1;
        len++;
    }
    t->codes = (s32*)gsys_malloc((u32)i << 2, (u16)d->cfg.allocFlags);
    if (t->codes == NULL)
        return 6;
    i = 0;
    code = 0;
    len = (s8)t->sizes[0];
    while ((s8)t->sizes[i] != 0) {
        while ((s8)t->sizes[i] == len) {
            t->codes[i] = code;
            i++;
            code++;
        }
        code <<= 1;
        len++;
    }
    return 0;
}
RE_HOOK(0x00437F83, JpegDec_BuildHuffCodes);

// 00438136: per code length k: maxcode[k] (largest code, -1 if none) and valoff[k] (symbol index
// of its first code minus the code). maxcode[17] = 0xfffff ends the search of DecodeHuff. A DC
// table (even index) must only hold values 0..15; the check runs one entry past the symbols
// (original), error 0x10.
u32 __cdecl JpegDec_BuildHuffLookup(JpegDec* d, u32 idx)
{
    JpegHuff* t = &d->huff[idx & 0xff];
    s32 pos = 0;
    for (s32 k = 1; k <= 16; k++) {
        if (t->counts[k - 1] == 0) {
            t->maxcode[k] = -1;
            t->valoff[k] = -1;
        } else {
            t->valoff[k] = pos - t->codes[pos];
            pos += t->counts[k - 1];
            t->maxcode[k] = t->codes[pos - 1];
        }
    }
    t->maxcode[17] = 0xfffff;
    if ((idx & 0xff & 1) == 0) {
        for (u32 i = 0; i <= (u32)t->count; i++) {
            if (t->vals[i] > 0xf)
                return 0x10;
        }
    }
    return 0;
}
RE_HOOK(0x00438136, JpegDec_BuildHuffLookup);

// 00438253: four tables of 256 ints for the YCbCr -> RGB conversion (16.16 fixed point), from
// the constants 1.402, 1.772, 0.71414, 0.34414 or the four floats of cfg (flags bit 5):
// Cr->R, Cb->B, Cr->G, Cb->G, each indexed by the channel value (stored with -128 bias).
void __cdecl JpegDec_InitIdctTables(JpegDec* d)
{
    u32 bits[4];
    if (d->cfg.flags & 0x20) {
        for (s32 i = 0; i < 4; i++)
            memcpy(&bits[i], &d->cfg.idctConst[i], 4);
    } else {
        bits[0] = 0x3fb374bc;   // 1.402
        bits[1] = 0x3fe2d0e5;   // 1.772
        bits[2] = 0x3f36d1e1;   // 0.71414
        bits[3] = 0x3eb0331e;   // 0.34414
    }
    f32 k[4];
    for (s32 i = 0; i < 4; i++)
        memcpy(&k[i], &bits[i], 4);
    d->tabCrR = (s32*)gsys_malloc(0x400, (u16)d->cfg.allocFlags);
    d->tabCbB = (s32*)gsys_malloc(0x400, (u16)d->cfg.allocFlags);
    d->tabCrG = (s32*)gsys_malloc(0x400, (u16)d->cfg.allocFlags);
    d->tabCbG = (s32*)gsys_malloc(0x400, (u16)d->cfg.allocFlags);
    s32 v = -0x80;
    for (s32 i = 0; i < 0x100; i++, v++) {
        s32 a = (s32)(long long)((double)k[0] * 65536.0f + 0.5f);
        d->tabCrR[i] = (a * v + 0x8000) >> 16;
        s32 b = (s32)(long long)((double)k[1] * 65536.0f + 0.5f);
        d->tabCbB[i] = (b * v + 0x8000) >> 16;
        s32 c = (s32)(long long)((double)k[2] * 65536.0f + 0.5f);
        d->tabCrG[i] = -c * v;
        s32 e = (s32)(long long)((double)k[3] * 65536.0f + 0.5f);
        d->tabCbG[i] = -e * v + 0x8000;
    }
}
RE_HOOK(0x00438253, JpegDec_InitIdctTables);

// ---------------------------------------------------------------------------------------------
// Header parsing (cursor points just after the marker)

#define JPEG_BE16(p) ((u16)(((p)[0] << 8) | (p)[1]))

// 00436e6c: SOF0 (baseline). 8 bit only (error 0xa); size must be a multiple of the tile unless
// flags bit 6 (0x15); 1 or 3 components (0xc), component ids 1,2,3 (0x13).
u32 __cdecl JpegDec_ParseSOF(JpegDec* d)
{
    d->cursor += 2;                         // length
    u8 precision = *d->cursor;
    d->cursor++;
    if (precision != 8)
        return 0xa;
    d->height = JPEG_BE16(d->cursor);
    d->cursor += 2;
    d->width = JPEG_BE16(d->cursor);
    d->cursor += 2;
    if (!(d->cfg.flags & 0x40)) {
        if (d->width % d->cfg.tileW != 0 || d->height % d->cfg.tileH != 0)
            return 0x15;
    }
    d->ncomp = *d->cursor;
    d->cursor++;
    if (d->ncomp != 3 && d->ncomp != 1)
        return 0xc;
    for (u8 i = 0; i < d->ncomp; i++) {
        d->Components[i].id = *d->cursor;
        d->cursor++;
        if (d->Components[i].id != i + 1)
            return 0x13;
        u8 hv = *d->cursor;
        d->cursor++;
        d->Components[i].h = hv >> 4;
        d->Components[i].v = hv & 0xf;
        d->Components[i].tq = *d->cursor;
        d->cursor++;
    }
    d->sampH = 1;
    d->sampV = 1;
    for (u8 i = 0; i < d->ncomp; i++) {
        JpegComp* c = &d->Components[i];
        d->sampH = (d->sampH > c->h) ? d->sampH : c->h;
        d->sampV = (d->sampV > c->v) ? d->sampV : c->v;
    }
    // pixel rows per MCU row (about 8 * sampV): (h - 1 + n) / n with n the number of MCU rows
    s32 n = (d->height + d->sampV * 8 - 1) / (d->sampV << 3);
    d->mcuHeight = (u16)((d->height - 1 + n) / n);
    for (u8 i = 0; i < d->ncomp; i++) {
        JpegComp* c = &d->Components[i];
        c->width = (d->width * c->h + d->sampH - 1) / d->sampH;
        c->height = (d->height * c->v + d->sampV - 1) / d->sampV;
    }
    return 0;
}
RE_HOOK(0x00436E6C, JpegDec_ParseSOF);

// AAN IDCT scale factors cos(k*pi/16) * sqrt(2) (k = 1..7, 1 for k = 0) as stored in the EXE at
// 005bfb50 (doubles that hold f32 values)
static const double s_aanScale[8] = {
    1.0,
    1.3870398998260498,
    1.3065630197525024,
    1.1758755445480347,
    1.0,
    0.78569495677948,
    0.5411961078643799,
    0.27589938044548035,
};

// 0043729f: DQT. Only 8 bit tables with id 0..3 (error 9). The 64 values come in zigzag order;
// each is multiplied by the AAN scale factors of its row and column so that Idct8x8 needs no
// further scaling. The product is formed in extended precision and rounded once to f32.
u32 __cdecl JpegDec_ParseDQT(JpegDec* d)
{
    f32 raw[64];
    u16 left = JPEG_BE16(d->cursor);
    d->cursor += 2;
    left = (u16)(left - 2);
    do {
        u16 tq = *d->cursor;
        d->cursor++;
        if (tq >= 4)
            return 9;
        for (u16 i = 0; i < 0x40; i++) {
            raw[s_zigzag[i]] = (f32)(s32)*d->cursor;
            d->cursor++;
        }
        d->quantMask = (u8)(d->quantMask | (1 << tq));
        u16 k = 0;
        for (u16 row = 0; row < 8; row++) {
            for (u16 col = 0; col < 8; col++) {
                d->quant[tq][k] = (f32)((double)raw[k] * s_aanScale[row] * s_aanScale[col]);
                k++;
            }
        }
        left = (u16)(left - 0x41);
    } while (left != 0);
    return 0;
}
RE_HOOK(0x0043729F, JpegDec_ParseDQT);

// 0043747e: DHT, any number of tables in one segment. Table index = class + 2 * id (class 0 DC,
// 1 AC; id 0 or 1), error 0xd otherwise; BuildHuffTable/Codes errors are passed on.
u32 __cdecl JpegDec_ParseDHT(JpegDec* d)
{
    s16 left = (s16)JPEG_BE16(d->cursor);
    d->cursor += 2;
    left = (s16)(left - 2);
    for (;;) {
        u8 info = *d->cursor;
        d->cursor++;
        u8* counts = d->cursor;
        u8 cls = info >> 4;
        u8 id = info & 0xf;
        if (cls > 1 || id >= 2)
            return 0xd;
        u8 idx = (u8)(cls + id * 2);
        u16 total = 0;
        for (u8 i = 0; i < 0x10; i++) {
            total = (u16)(total + *d->cursor);
            d->cursor++;
        }
        d->huff[idx].counts = counts;
        d->huff[idx].vals = d->cursor;
        d->huff[idx].nvals = (s16)total;
        // skip the symbols; the counter is a byte, so 256 or more symbols (corrupt file) never end
        for (u8 i = 0; i < total; i++)
            d->cursor++;
        u8 err = (u8)JpegDec_BuildHuffTable(d, idx, counts);
        if (err != 0)
            return err;
        err = (u8)JpegDec_BuildHuffCodes(d, idx);
        if (err != 0)
            return err;
        JpegDec_BuildHuffLookup(d, idx);    // result ignored by the original
        d->huffMask = (u8)(d->huffMask | (1 << idx));
        left = (s16)(left - (total + 0x11));
        if (left == 0)
            return 0;
    }
}
RE_HOOK(0x0043747E, JpegDec_ParseDHT);

// 004376af: SOS (single scan). Per component the DC/AC table ids (original quirk: the presence
// check tests huffMask bit `dc` and bit `ac + 1`, while DecodeBlock uses tables 2 * dc and
// 2 * ac + 1; the same for id 0, only differently wrong for id 1) and the allocation of the
// component plane: pitch * (strip height rounded up to whole MCU rows, in 16 bit, scaled by the
// component's vertical subsampling). Then the spectral selection must be 0, 63, 0.
u8 __cdecl JpegDec_ParseSOS(JpegDec* d)
{
    d->cursor += 2;
    u8 n = *d->cursor;
    d->cursor++;
    if (n != d->ncomp)
        return 0xc;
    for (u8 i = 0; i < n; i++) {
        JpegComp* c = &d->Components[i];
        u8 id = *d->cursor;
        d->cursor++;
        if (id != i + 1)
            return 0xe;
        u8 tables = *d->cursor;
        d->cursor++;
        c->dcTable = tables >> 4;
        c->acTable = tables & 0xf;
        if (!(d->huffMask & (1 << (tables >> 4))))
            return 0xf;
        if (!(d->huffMask & (1 << ((tables & 0xf) + 1))))
            return 0xf;
        d->stripW = d->cfg.tileW;
        d->stripH = d->cfg.tileH;
        if (d->cfg.flags & 0x80) {
            d->stripW = (u16)((d->width * d->cfg.tileW) / d->cfg.offX);
            d->stripH = (u16)((d->height * d->cfg.tileH) / d->cfg.offY);
        }
        u16 pitch = (u16)c->width;
        u16 rows = (u16)((d->stripH + d->mcuHeight - 1) / d->mcuHeight);
        rows = (u16)(rows + (d->stripH % d->mcuHeight != 0));
        rows = (u16)(rows * d->mcuHeight);
        rows = (u16)(rows >> ((d->sampV - c->v) & 0x1f));
        c->Image = (u8*)gsys_malloc((u32)pitch * rows, (u16)d->cfg.allocFlags);
        FE_ASSERT(c->Image != NULL, "d->Components[i].Image", "jpeg.c", 0x317);
    }
    u8 ss = *d->cursor;
    d->cursor++;
    u8 se = *d->cursor;
    d->cursor++;
    u8 ahal = *d->cursor;
    d->cursor++;
    if (ss != 0 || se != 0x3f || ahal != 0)
        return 0xe;
    return (u8)JpegDec_ComputeMcus(d);
}
RE_HOOK(0x004376AF, JpegDec_ParseSOS);

// 004368ed: copy the caller's config (0x30 bytes), validate it and build the tables. Returns 0 or
// an error code: 0x12 for a bias outside -256..256 (flags bits 0..2), allocFlags not 0 or 4, or
// 0x16 for a mode other than 2..5. A second call frees the clamp tables of the first.
u32 __cdecl JpegDec_Init(JpegDec* d, const JpegInfo* info)
{
    Jpeg_MemCopy(&d->cfg, info, sizeof(JpegInfo));
    for (s32 i = 0; i < 3; i++) {
        if ((d->cfg.flags & (1 << i)) && (d->cfg.bias[i] < -0x100 || d->cfg.bias[i] > 0x100))
            return 0x12;
    }
    if (d->cfg.allocFlags != 0 && d->cfg.allocFlags != 4)
        return 0x12;
    if (d->clamp != NULL) {
        d->clamp -= 0x100;
        gsys_free(d->clamp);
    }
    if (d->ColorRangeLimitTab != NULL) {
        d->ColorRangeLimitTab -= 0x100;
        gsys_free(d->ColorRangeLimitTab);
    }
    JpegDec_BuildRangeLimit(d);
    if (d->tabCrR != NULL)
        gsys_free(d->tabCrR);
    if (d->tabCbB != NULL)
        gsys_free(d->tabCbB);
    if (d->tabCrG != NULL)
        gsys_free(d->tabCrG);
    if (d->tabCbG != NULL)
        gsys_free(d->tabCbG);
    JpegDec_InitIdctTables(d);
    u32 mode = d->cfg.mode;
    if (mode != 2 && mode != 3 && mode != 4 && mode != 5)
        return 0x16;
    d->cursor = d->scan;
    d->bitsLeft = 0;
    d->rowOffset = 0;
    d->rowsReady = 0;
    d->rowsDone = 0;
    d->stripX = 0;
    d->stripY = 0;
    d->eoi = 0;
    return 0;
}
RE_HOOK(0x004368ED, JpegDec_Init);

// 00436520: load the file `file` (a resource of the level group) and parse its headers up to the
// SOS marker. Returns the decoder, or NULL with an error code in *err (see the top of the file;
// the half built decoder is leaked). Markers: only SOI (JFIF check), SOF0, DHT, DQT, SOS and
// COM are accepted, everything else (APPn, SOF1.., DRI, RSTn, EOI) is error 0xb or 5.
JpegDec* __cdecl JpegDec_Create(const char* file, const JpegInfo* info, char* err, u32 thread)
{
    JpegDec* d = (JpegDec*)gsys_malloc(sizeof(JpegDec), 0);
    if (d == NULL) {
        *err = 6;
        return NULL;
    }
    memset(d, 0, sizeof(JpegDec));
    u8 code = (u8)JpegDec_Init(d, info);
    if (code != 0) {
        *err = (char)code;
        return NULL;
    }
    u32 length = Jpeg_GetResourceLength(g_LevelResGroup, file);
    if (length == 0 || length == 0xffffffff) {
        *err = 1;
        return NULL;
    }
    d->file = (u8*)gsys_malloc(length, (u16)d->cfg.allocFlags);
    if (d->file == NULL) {
        *err = 6;
        return NULL;
    }
    s32 slot = Jpeg_LoadResource(thread, NULL, g_LevelResGroup, file, 0);
    code = Jpeg_GetData(thread, NULL, slot, 0, length, d->file);
    if (code != 0) {
        *err = 2;
        return NULL;
    }
    Jpeg_UnloadResource(thread, slot);
    JpegDec_AllocBlocks(d);
    u8 done = 0;
    d->cursor = d->file;
    for (;;) {
        u8 ff = *d->cursor;
        d->cursor++;
        if (ff != 0xff) {
            *err = 3;
            return NULL;
        }
        while (*d->cursor == 0xff)
            d->cursor++;
        u8 marker = *d->cursor;
        d->cursor++;
        switch (marker) {
        case 0xd8:
            code = (u8)JpegDec_FindJfif(d);
            if (code != 0) {
                *err = (char)code;
                return NULL;
            }
            break;
        case 0xc0:
            code = (u8)JpegDec_ParseSOF(d);
            if (code != 0) {
                *err = (char)code;
                return NULL;
            }
            break;
        case 0xdb:
            code = (u8)JpegDec_ParseDQT(d);
            if (code != 0) {
                *err = (char)code;
                return NULL;
            }
            break;
        case 0xc4:
            code = (u8)JpegDec_ParseDHT(d);
            if (code != 0) {
                *err = (char)code;
                return NULL;
            }
            break;
        case 0xda:
            code = JpegDec_ParseSOS(d);
            if (code != 0) {
                *err = (char)code;
                return NULL;
            }
            d->scan = d->cursor;
            done = 1;
            break;
        case 0xfe: {
            u16 len = JPEG_BE16(d->cursor);
            d->cursor += 2;
            for (u32 i = 0; i < (u32)len - 2; i++)
                d->cursor++;
            break;
        }
        case 0xc1: case 0xc2: case 0xc3: case 0xc5: case 0xc6: case 0xc7: case 0xc8:
        case 0xc9: case 0xca: case 0xcb: case 0xcd: case 0xce: case 0xcf:
            *err = 5;
            return NULL;
        default:
            *err = 0xb;
            return NULL;
        }
        if (done) {
            *err = 0;
            return d;
        }
    }
}
RE_HOOK(0x00436520, JpegDec_Create);

// ---------------------------------------------------------------------------------------------
// Entropy decoding

// 0043a473: decode one Huffman symbol with table `idx` (canonical code search by length, using
// the inlined fast path of GetBit). A code longer than 16 bits decodes as symbol vals[valoff[1]].
u8 __cdecl JpegDec_DecodeHuff(JpegDec* d, u32 idx)
{
    s32 len = 1;
    JpegHuff* t = &d->huff[idx & 0xff];
    u32 bit;
    if (d->bitsLeft == 0) {
        bit = JpegDec_GetBit(d);
    } else {
        d->bitsLeft--;
        d->bitBuf = (u16)(d->bitBuf << 1);
        bit = (d->bitBuf >> 8) & 1;
    }
    s32 code = (s32)bit;
    while (code > t->maxcode[len]) {
        code <<= 1;
        if (d->bitsLeft == 0) {
            bit = JpegDec_GetBit(d);
        } else {
            d->bitsLeft--;
            d->bitBuf = (u16)(d->bitBuf << 1);
            bit = (d->bitBuf >> 8) & 1;
        }
        code |= (s32)bit;
        len++;
    }
    if (len > 16) {
        code = 0;
        len = 1;
    }
    return t->vals[code + t->valoff[len]];
}
RE_HOOK(0x0043A473, JpegDec_DecodeHuff);

// 0043a132: one 8x8 block of coefficients (natural order, 64 s16) of component `comp`: the DC
// difference (added to the component's running predictor) then AC run/size pairs through the
// zigzag table. Table indices: DC 2 * dcTable, AC 2 * acTable + 1. A run can push the index
// past 63; the zigzag table is read there as it lies in the EXE (original).
void __cdecl JpegDec_DecodeBlock(JpegDec* d, u32 comp, s16* out)
{
    JpegComp* c = &d->Components[comp & 0xff];
    memset(out, 0, 0x80);
    u8 dcTable = (u8)(c->dcTable << 1);
    u8 acTable = (u8)(c->acTable * 2 + 1);
    s16 diff = 0;
    s32 size = JpegDec_DecodeHuff(d, dcTable);
    if (size != 0) {
        diff = (s16)JpegDec_GetBits(d, (u8)size);
        s32 v;
        if (diff < (1 << (size - 1)))
            v = diff + (s32)(~0u << size) + 1;
        else
            v = diff;
        diff = (s16)v;
    }
    s16 dc = (s16)(c->dcPred + diff);
    c->dcPred = dc;
    out[0] = dc;
    s32 k = 1;
    while (k < 0x40) {
        s32 rs = JpegDec_DecodeHuff(d, acTable);
        s32 run = rs >> 4;
        s32 bits = rs & 0xf;
        if (bits != 0) {
            k += run;
            s32 v = JpegDec_GetBits(d, (u8)bits);
            if (v < (1 << (bits - 1)))
                v = v + (s32)(~0u << bits) + 1;
            out[s_zigzag[k]] = (s16)v;
        } else {
            if (run != 0xf)
                break;
            k += 0xf;
        }
        k++;
    }
}
RE_HOOK(0x0043A132, JpegDec_DecodeBlock);

// ---------------------------------------------------------------------------------------------
// IDCT

// A value the original keeps in a stack float: rounded to f32 here, once. The x87 forms the expression in higher
// precision, so an expression of more than one operation has a (double) for the CPUs that would round every step.
#define JF(v) (__extension__({ volatile f32 jf_ = (f32)(v); jf_; }))

static const f32 s_idctSqrt2 = 1.41421354f;     // 3fb504f3
static const f32 s_idctC1847 = 1.84775901f;     // 3fec835e
static const f32 s_idctC1082 = 1.08239222f;     // 3f8a8bd4
static const f32 s_idctCm2613 = -2.61312604f;   // c0273d75

// The odd half of the AAN butterfly shared by both passes; in: z13 = a5 + a3, z10 = a5 - a3,
// z11 = a1 + a7, z12 = a1 - a7. Outputs t7, t6, t5, t4 (rounded to f32 like the original's locals).
static inline void IdctOdd(f32 z13, f32 z10, f32 z11, f32 z12, f32* t7, f32* t6, f32* t5, f32* t4)
{
    f32 v7 = JF(z11 + z13);
    f32 v11 = JF(((double)z11 - z13) * s_idctSqrt2);
    f32 z5 = JF(((double)z10 + z12) * s_idctC1847);
    f32 v10 = JF((double)s_idctC1082 * z12 - z5);
    f32 v6 = JF(((double)s_idctCm2613 * z10 + z5) - v7);
    f32 v5 = JF(v11 - v6);
    f32 v4 = JF(v10 + v5);
    *t7 = v7;
    *t6 = v6;
    *t5 = v5;
    *t4 = v4;
}

// 00439a27: dequantise and inverse transform one block of component `comp` (float AAN, column
// pass into a 64 float workspace, row pass with +4 >> 3 rounding and the clamp table), writing the
// 8x8 pixels at row `row`, column `x` of the component plane. `x` is a pixel offset.
// Columns whose AC coefficients are all zero take the DC-only shortcut.
void __cdecl JpegDec_Idct8x8(JpegDec* d, u32 comp, s16* coef, s32 x, s32 row)
{
    JpegComp* c = &d->Components[comp & 0xff];
    const f32* q = d->quant[c->tq];
    f32 ws[64];
    const u8* lim = d->clamp + 0x80;
    f32* w = ws;
    const s16* in = coef;
    for (s32 col = 8; col != 0; col--, in++, q++, w++) {
        if (in[8] == 0 && in[16] == 0 && in[24] == 0 && in[32] == 0 && in[40] == 0 && in[48] == 0 && in[56] == 0) {
            f32 dc = JF((f32)in[0] * q[0]);
            for (s32 r = 0; r < 8; r++)
                w[r * 8] = dc;
            continue;
        }
        f32 d0 = JF((f32)in[0] * q[0]);
        f32 d2 = JF((f32)in[16] * q[16]);
        f32 d4 = JF((f32)in[32] * q[32]);
        f32 d6 = JF((f32)in[48] * q[48]);
        f32 t10 = JF(d0 + d4);
        f32 t11 = JF(d0 - d4);
        f32 t13 = JF(d2 + d6);
        f32 t12 = JF(((double)d2 - d6) * s_idctSqrt2 - t13);
        f32 e0 = JF(t10 + t13);
        f32 e6 = JF(t10 - t13);
        f32 e2 = JF(t11 + t12);
        f32 e4 = JF(t11 - t12);
        f32 o1 = JF((f32)in[8] * q[8]);
        f32 o3 = JF((f32)in[24] * q[24]);
        f32 o5 = JF((f32)in[40] * q[40]);
        f32 o7 = JF((f32)in[56] * q[56]);
        f32 t7, t6, t5, t4;
        IdctOdd(JF(o5 + o3), JF(o5 - o3), JF(o1 + o7), JF(o1 - o7), &t7, &t6, &t5, &t4);
        w[0 * 8] = JF(e0 + t7);
        w[7 * 8] = JF(e0 - t7);
        w[1 * 8] = JF(e2 + t6);
        w[6 * 8] = JF(e2 - t6);
        w[2 * 8] = JF(e4 + t5);
        w[5 * 8] = JF(e4 - t5);
        w[4 * 8] = JF(e6 + t4);
        w[3 * 8] = JF(e6 - t4);
    }
    w = ws;
    for (u32 r = 0; r < 8; r++, w += 8) {
        u8* dst = c->Image + x + (row + (s32)r) * c->width;
        f32 t10 = JF(w[0] + w[4]);
        f32 t11 = JF(w[0] - w[4]);
        f32 t13 = JF(w[2] + w[6]);
        f32 t12 = JF(((double)w[2] - w[6]) * s_idctSqrt2 - t13);
        f32 e0 = JF(t10 + t13);
        f32 e6 = JF(t10 - t13);
        f32 e2 = JF(t11 + t12);
        f32 e4 = JF(t11 - t12);
        f32 t7, t6, t5, t4;
        IdctOdd(JF(w[5] + w[3]), JF(w[5] - w[3]), JF(w[1] + w[7]), JF(w[1] - w[7]), &t7, &t6, &t5, &t4);
#define IDCT_PIX(v) lim[(((s32)(long long)(v)) + 4 >> 3) & 0x3ff]
        dst[0] = IDCT_PIX((double)e0 + t7);
        dst[7] = IDCT_PIX((double)e0 - t7);
        dst[1] = IDCT_PIX((double)e2 + t6);
        dst[6] = IDCT_PIX((double)e2 - t6);
        dst[2] = IDCT_PIX((double)e4 + t5);
        dst[5] = IDCT_PIX((double)e4 - t5);
        dst[4] = IDCT_PIX((double)e6 + t4);
        dst[3] = IDCT_PIX((double)e6 - t4);
#undef IDCT_PIX
    }
}
RE_HOOK(0x00439A27, JpegDec_Idct8x8);

// 0043981b: decode one MCU row: every MCU's blocks (entropy decode), then the IDCT of each block
// into the component planes. Returns whether all MCU rows are done (rowsDone >= mcuRowCount).
u8 __cdecl JpegDec_DecodeMcuRow(JpegDec* d)
{
    for (u8 mx = 0; mx < d->mcuCols; mx++) {
        for (u8 b = 0; b < d->blocksPerMcu; b++)
            JpegDec_DecodeBlock(d, d->blockComp[b], (s16*)d->blocks[b]);
        u8 blockIdx = 0;
        for (u8 ci = 0; ci < d->ncomp; ci++) {
            JpegComp* c = &d->Components[ci];
            s32 y = d->rowOffset >> (d->sampV - c->v);
            for (u8 by = 0; by < c->v2; by++) {
                s32 x = mx * c->mcuW;
                for (u8 bx = 0; bx < c->h2; bx++) {
                    JpegDec_Idct8x8(d, ci, (s16*)d->blocks[(u8)(blockIdx + bx)], x, y);
                    x += 8;
                }
                y += 8;
                blockIdx = (u8)(blockIdx + c->h2);
            }
        }
    }
    d->rowsDone++;
    d->rowOffset = (u16)(d->rowOffset + d->mcuHeight);
    return d->rowsDone >= d->mcuRowCount;
}
RE_HOOK(0x0043981B, JpegDec_DecodeMcuRow);

// ---------------------------------------------------------------------------------------------
// Colour conversion

// One pixel of YCbCr -> R, G, B through the 16.16 tables of InitIdctTables and the three clamp
// table bases (the clamp tables plus the per channel bias).
static inline void YccToRgb(const JpegDec* d, u32 y, u32 cb, u32 cr, const u8* lutR, const u8* lutG,
                            const u8* lutB, u8* r, u8* g, u8* b)
{
    *r = lutR[(s32)y + d->tabCrR[cr]];
    *g = lutG[((d->tabCbG[cb] + d->tabCrG[cr]) >> 16) + (s32)y];
    *b = lutB[(s32)y + d->tabCbB[cb]];
}

// +1 / -1 neighbour step of the smoothed chroma (odd positions look right/down, even left/up);
// 0 at the first and last position.
static inline s32 ChromaStep(u32 pos, u32 last)
{
    if (pos == 0 || pos == last)
        return 0;
    return (pos & 1) ? 1 : -1;
}

// Chroma of a pixel from the chroma planes at index `idx`; with `smooth` a 10:3:3 weighted
// average of the sample and its horizontal and diagonal neighbours (16 bit arithmetic).
static inline void ChromaAt(const JpegDec* d, s32 idx, bool smooth, s32 stepX, s32 stepY, s32 pitch,
                            u32* cb, u32* cr)
{
    const u8* p1 = d->Components[1].Image;
    const u8* p2 = d->Components[2].Image;
    if (!smooth) {
        *cb = p1[idx];
        *cr = p2[idx];
        return;
    }
    u16 b = (u16)(p1[idx] * 10);
    u16 r = (u16)(p2[idx] * 10);
    idx += stepX;
    b = (u16)(b + p1[idx] * 3);
    r = (u16)(r + p2[idx] * 3);
    idx += stepY * pitch;
    b = (u16)(b + p1[idx] * 3);
    b >>= 4;
    r = (u16)(r + p2[idx] * 3);
    r >>= 4;
    *cb = b;
    *cr = r;
}

// 0043840b: convert the next tile (cfg.tileW x cfg.tileH) of the image into `dest`, decoding MCU
// rows as needed, then advance (stripX, stripY) by one tile (row by row, left to right).
// Returns 0 when the whole image is done, else 1. Output by cfg.mode:
//   2: 15 bit (R << 10 | G << 5 | B) u16 using the >> 3 clamp table (flags bit 3: chroma
//      not smoothed; bit 4 smoothed; bit 7 sample the image scaled to tile size),
//   3: bytes R, G, B (smoothed unless flags bit 3 and not bit 4),
//   4: 4 bit gray (two pixels per byte, even x in the low nibble), 5: 8 bit gray.
// The component planes keep only the rows of the current tile: rows already decoded below it
// are moved to the top first.
u32 __cdecl JpegDec_DecodeStrip(JpegDec* d, void* dest)
{
    if (d->stripX == d->width && d->stripY == d->height)
        return 0;
    u8* out = (u8*)dest;
    s32 tileW = d->cfg.tileW;
    s32 tileH = d->cfg.tileH;
    if ((s32)d->rowsReady < (s32)d->stripY + d->stripH) {
        s16 keep = (s16)(d->rowsReady - d->stripY);
        if (keep > 0) {
            for (s16 i = 0; i < (s16)d->ncomp; i++) {
                JpegComp* c = &d->Components[i];
                Jpeg_MemCopy(c->Image, c->Image + c->width * d->stripH, (u32)(keep * c->width));
            }
            d->rowOffset = (u16)keep;
        } else {
            d->rowOffset = 0;
        }
        while ((s32)d->rowsReady < (s32)d->stripY + d->stripH) {
            JpegDec_DecodeMcuRow(d);
            d->rowsReady = (u16)(d->rowsReady + d->mcuHeight);
        }
    }
    const u8* lutR = NULL;
    const u8* lutG = NULL;
    const u8* lutB = NULL;
    if (d->cfg.mode == 2) {
        lutR = d->ColorRangeLimitTab + ((d->cfg.flags & 1) ? d->cfg.bias[0] : 0);
        lutG = d->ColorRangeLimitTab + ((d->cfg.flags & 2) ? d->cfg.bias[1] : 0);
        lutB = d->ColorRangeLimitTab + ((d->cfg.flags & 4) ? d->cfg.bias[2] : 0);
    } else if (d->cfg.mode == 3) {
        lutR = d->clamp + ((d->cfg.flags & 1) ? d->cfg.bias[0] : 0);
        lutG = d->clamp + ((d->cfg.flags & 2) ? d->cfg.bias[1] : 0);
        lutB = d->clamp + ((d->cfg.flags & 4) ? d->cfg.bias[2] : 0);
    }
    s32 idx = 0;
    const u8* luma = d->Components[0].Image;
    s32 pitch = d->Components[0].width;
    if (d->cfg.mode == 5 || d->cfg.mode == 4) {
        if (d->cfg.mode == 4) {
            for (u16 y = 0; y < tileH; y++) {
                for (u16 x = d->stripX; x < d->stripX + tileW; x++) {
                    u16 v = luma[x + (s32)y * pitch];
                    if (x & 1) {
                        out[idx] = (u8)(out[idx] | (v & 0xf0));
                        idx++;
                    } else {
                        out[idx] = (u8)(v >> 4);
                    }
                }
            }
        } else {
            for (u16 y = 0; y < tileH; y++) {
                for (u16 x = d->stripX; x < d->stripX + tileW; x++)
                    out[idx++] = luma[x + (s32)y * pitch];
            }
        }
    } else {
        s32 cpitch = d->Components[1].width;
        u8 shX = (u8)(d->sampH - d->Components[1].h);
        u8 shY = (u8)(d->sampV - d->Components[1].v);
        u16 flags = d->cfg.flags;
        // column range: the strip's columns, or (flags bit 7, scaled) tileW samples mapped onto it
        s32 x0 = (flags & 0x80) ? 0 : d->stripX;
        s32 x1 = (flags & 0x80) ? tileW : d->stripX + tileW;
        if (d->cfg.mode == 2 && (flags & 8)) {
            // 15 bit, chroma not smoothed
            for (u16 y = 0; y < tileH; y++) {
                for (u16 x = x0; x < x1; x++) {
                    u16 px = x;
                    u16 py = y;
                    if (flags & 0x80) {
                        px = (u16)((x * d->width) / d->cfg.offX + d->stripX);
                        py = (u16)((y * d->height) / d->cfg.offY);
                    }
                    u32 yy = luma[px + (s32)py * pitch];
                    u32 cb, cr;
                    ChromaAt(d, (px >> shX) + (py >> shY) * cpitch, false, 0, 0, cpitch, &cb, &cr);
                    u8 r, g, b;
                    YccToRgb(d, yy, cb, cr, lutR, lutG, lutB, &r, &g, &b);
                    ((u16*)out)[idx] = (u16)(b | (g << 5) | (r << 10));
                    idx++;
                }
            }
        } else if (d->cfg.mode == 2 && (flags & 0x10)) {
            // 15 bit, smoothed chroma
            for (u16 y = 0; y < tileH; y++) {
                s32 stepY = ChromaStep(y, (u32)(tileH - 1));
                for (u16 x = x0; x < x1; x++) {
                    u16 px = x;
                    u16 py = y;
                    if (flags & 0x80) {
                        px = (u16)((x * d->width) / d->cfg.offX + d->stripX);
                        py = (u16)((y * d->height) / d->cfg.offY);
                    }
                    u32 yy = luma[px + (s32)py * pitch];
                    s32 stepX = ChromaStep(px, (u32)(tileW - 1));
                    u32 cb, cr;
                    ChromaAt(d, (px >> shX) + (py >> shY) * cpitch, true, stepX, stepY, cpitch, &cb, &cr);
                    u8 r, g, b;
                    YccToRgb(d, yy, cb, cr, lutR, lutG, lutB, &r, &g, &b);
                    ((u16*)out)[idx] = (u16)(b | (g << 5) | (r << 10));
                    idx++;
                }
            }
        } else {
            // bytes R, G, B (mode 3, or mode 2 without flags 3/4)
            bool smooth = (flags & 0x18) != 8;
            for (u16 y = 0; y < tileH; y++) {
                s32 stepY = ChromaStep(y, (u32)(tileH - 1));
                for (u16 x = d->stripX; x < d->stripX + tileW; x++) {
                    u32 yy = luma[x + (s32)y * pitch];
                    s32 stepX = ChromaStep(x, (u32)(tileW - 1));
                    u32 cb, cr;
                    ChromaAt(d, (x >> shX) + (y >> shY) * cpitch, smooth, stepX, stepY, cpitch, &cb, &cr);
                    u8 r, g, b;
                    YccToRgb(d, yy, cb, cr, lutR, lutG, lutB, &r, &g, &b);
                    out[idx++] = r;
                    out[idx++] = g;
                    out[idx++] = b;
                }
            }
        }
    }
    d->stripX = (u16)(d->stripX + d->stripW);
    if (d->stripX == d->width) {
        d->stripX = 0;
        d->stripY = (u16)(d->stripY + d->stripH);
    }
    return 1;
}
RE_HOOK(0x0043840B, JpegDec_DecodeStrip);
