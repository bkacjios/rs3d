// INSANE bitmap allocator "BITMAP=insane" (Libs/insane/source/bitmap/Bitmap.c, original path
// F:\btm\INSANE\source\bitmap\Bitmap.c).
//
// Create / CreateCustom / Free are slots 0..2 of the BITMAP table (BitmapVtbl at 0x632ad0). One
// allocation holds an 8-byte prefix (the allocator's), the 0x54-byte InsaneBitmap, the pixels and,
// for type 1, a 256-entry palette. The InsaneBitmap* handed out points 8 bytes into the block.
// The converters that read these headers are in image/bit*.c and FLOBJECT/D_bloc16.c.

#include "re/hook.h"
#include "Libs/insane/source/core.h"

static const char kSrcFile[] = "F:\\btm\\INSANE\\source\\bitmap\\Bitmap.c";

// ---- original globals -------------------------------------------------------------------------
RE_VAR(0x006B4810, MemoryVtbl *, g_bitmapMemory);
RE_VAR_DEF(0x006B4810, 0x4, MemoryVtbl *, g_bitmapMemory);
RE_VAR(0x006B4814, LecShareHost *, g_bitmapHost);
RE_VAR_DEF(0x006B4814, 0x4, LecShareHost *, g_bitmapHost);
RE_VAR(0x006B4818, void *, g_bitmapHostParam);
RE_VAR_DEF(0x006B4818, 0x4, void *, g_bitmapHostParam);
// "VIDEO.getbm" table: slot 1 returns the screen InsaneBitmap.
typedef InsaneBitmap *(*VideoGetBmFn)(void);
RE_VAR(0x006B481C, VideoGetBmFn *, g_bitmapVideoGetBm);
RE_VAR_DEF(0x006B481C, 0x4, VideoGetBmFn *, g_bitmapVideoGetBm);

RE_VAR(0x00632AC0, void *[4], g_bitmapModuleTable);  // LECMODULE=insane_bitmap table
RE_VAR(0x00632AD0, void *[3], g_bitmapTable);  // BITMAP=insane (BitmapVtbl)

RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char *fmt, ...));
s32 __cdecl Bitmap_UnpackToRGBA(const u8 *src, InsaneBitmap *bm, s32 count, u32 *palette, u8 *rgba);

enum {
    kErrNoMemory = -0x65,
    kPrefixSize = 8,
    kHeaderSize = kPrefixSize + sizeof(InsaneBitmap),   // 0x5c in the original
    kTypeVideo = -1,       // copy the screen format
};

// @ 0x0050b6a9  Bitmap_GetPixel
// Indexed bitmaps return the byte; anything else is unpacked to RGBA (low byte = red ... as the
// converter writes it) and returned as a dword.
u32 __cdecl Bitmap_GetPixel(InsaneBitmap *bm, s32 x, s32 y)
{
    u32 pixel;
    if (bm->kind == 0)
        return bm->bits[bm->pitch * y + x * bm->bytesPerPixel];
    Bitmap_UnpackToRGBA(bm->bits + bm->pitch * y + bm->bytesPerPixel * x, bm, 1, NULL, (u8 *)&pixel);
    return pixel;
}
RE_HOOK(0x0050B6A9, Bitmap_GetPixel);

// @ 0x0050d1d0  Bitmap_Register
s32 __cdecl Bitmap_Register(LecShareHost *host, void *param)
{
    g_bitmapHost = host;
    g_bitmapHostParam = param;
    g_bitmapHost->Publish("LECMODULE=insane_bitmap", g_bitmapModuleTable);
    g_bitmapHost->Publish("BITMAP=insane", g_bitmapTable);
    return 0;
}
RE_HOOK(0x0050D1D0, Bitmap_Register);

// @ 0x0050d211  Bitmap_Unregister
void __cdecl Bitmap_Unregister(void)
{
    g_bitmapHost->Unpublish("BITMAP=insane");
    g_bitmapHost->Unpublish("LECMODULE=insane_bitmap");
}
RE_HOOK(0x0050D211, Bitmap_Unregister);

// @ 0x0050d237  Bitmap_Startup
// VIDEO.getbm is optional (only type -1 needs it). The error text says "Video Module" in the original.
s32 __cdecl Bitmap_Startup(void)
{
    g_bitmapMemory = (MemoryVtbl *)g_bitmapHost->Acquire("MEMORY.workspace", (const char *)g_bitmapHostParam);
    g_bitmapVideoGetBm = (VideoGetBmFn *)g_bitmapHost->Acquire("VIDEO.getbm", (const char *)g_bitmapHostParam);
    if (!g_bitmapMemory) {
        g_bitmapHost->Error("Video Module: Cannot allocate memory services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x0050D237, Bitmap_Startup);

// @ 0x0050d295  Bitmap_Shutdown
void __cdecl Bitmap_Shutdown(void)
{
    g_bitmapHost->Release(g_bitmapMemory);
    if (g_bitmapVideoGetBm)
        g_bitmapHost->Release(g_bitmapVideoGetBm);
}
RE_HOOK(0x0050D295, Bitmap_Shutdown);

// Channel layout of the standard types (see the switch in Bitmap_Create). Types 2..6 are the
// "RGB" orders, 7..12 the same widths with red and blue swapped (BGR); 6/11/12 are 32 bit.
static void FillFormat(InsaneBitmap *b, s32 type, u8 *block, s32 palCount)
{
    switch (type) {
    case 0:
        b->bitsPerPixel = 8;
        b->kind = 0;
        b->fmt28 = palCount;
        b->fmt24 = 0;
        break;
    case 1:
        b->bitsPerPixel = 8;
        b->kind = 0;
        b->fmt28 = palCount;
        b->fmt24 = (intptr_t)(block + kHeaderSize);
        break;
    case 2:
    case 7: // 15 bit 555
        b->bitsPerPixel = 15;
        b->kind = 1;
        b->fmt24 = 5;
        b->fmt28 = 5;
        b->blueBits = 5;
        b->redShift = (type == 2) ? 10 : 0;
        b->greenShift = 5;
        b->blueShift = (type != 2) ? 10 : 0;
        b->redLoss = 3;
        b->greenLoss = 3;
        b->blueLoss = 3;
        break;
    case 3:
    case 8: // 16 bit 565
        b->bitsPerPixel = 16;
        b->kind = 1;
        b->fmt24 = 5;
        b->fmt28 = 6;
        b->blueBits = 5;
        b->redShift = (type == 3) ? 11 : 0;
        b->greenShift = 5;
        b->blueShift = (type != 3) ? 11 : 0;
        b->redLoss = 3;
        b->greenLoss = 2;
        b->blueLoss = 3;
        break;
    case 4:
    case 9: // 24 bit
        b->bitsPerPixel = 24;
        b->kind = 1;
        b->fmt24 = 8;
        b->fmt28 = 8;
        b->blueBits = 8;
        b->redShift = (type == 4) ? 16 : 0;
        b->greenShift = 8;
        b->blueShift = (type != 4) ? 16 : 0;
        b->redLoss = 0;
        b->greenLoss = 0;
        b->blueLoss = 0;
        break;
    case 5:
    case 10: // 16 bit 1555
        b->bitsPerPixel = 16;
        b->kind = 2;
        b->fmt24 = 5;
        b->fmt28 = 5;
        b->blueBits = 5;
        b->alphaBits = 1;
        b->redShift = (type == 5) ? 10 : 0;
        b->greenShift = 5;
        b->blueShift = (type != 5) ? 10 : 0;
        b->alphaShift = 15;
        b->redLoss = 3;
        b->greenLoss = 3;
        b->blueLoss = 3;
        b->alphaLoss = 7;
        break;
    case 6:
    case 11:
    case 12: // 32 bit 8888
        b->bitsPerPixel = 32;
        b->kind = 2;
        b->fmt24 = 8;
        b->fmt28 = 8;
        b->blueBits = 8;
        b->alphaBits = 8;
        b->redShift = (type == 6) ? 16 : (type != 11 ? 24 : 0);
        b->greenShift = (type != 12) ? 8 : 16;
        b->blueShift = (type == 6) ? 0 : 8;
        b->alphaShift = (type != 12) ? 24 : 0;
        b->redLoss = 0;
        b->greenLoss = 0;
        b->blueLoss = 0;
        b->alphaLoss = 0;
        break;
    }
}

// @ 0x0050d2c7  Bitmap_Create   (BITMAP slot 0)
// type: -1 = format of the screen (VIDEO.getbm), 0 indexed without palette, 1 indexed with a
// 256-entry palette after the pixels, 2..12 see FillFormat. Returns 0, -0x65 (alloc) or -1 (type).
// Quirk kept: the error messages pass the line number to a "%s" (the original does too).
s32 __cdecl Bitmap_Create(InsaneBitmap **bm, s32 width, s32 height, s32 type)
{
    s32 bpp = 1;
    s32 palCount = 0;

    switch (type) {
    case 1:
        palCount = 0x100;
        // fall through
    case 0:
        bpp = 1;
        break;
    case 2: case 3: case 5: case 7: case 8: case 10:
        bpp = 2;
        break;
    case 4: case 9:
        bpp = 3;
        break;
    case 6: case 11: case 12:
        bpp = 4;
        break;
    case kTypeVideo:
        if (!g_bitmapVideoGetBm) {
            Insane_ErrorPrintf("%s, line %s:  Type %d not supported", kSrcFile, 0xbe, type);
            return -1;
        }
        bpp = (*g_bitmapVideoGetBm[1])()->bytesPerPixel;
        break;
    default:
        Insane_ErrorPrintf("%s, line %s:  Type %d not supported", kSrcFile, 0xc4, type);
        return -1;
    }

    u8 *block = g_bitmapMemory->Alloc(width * height * bpp + kHeaderSize + palCount * 4, kSrcFile, 0xc8);
    if (!block)
        return kErrNoMemory;

    InsaneBitmap *b = (InsaneBitmap *)(block + kPrefixSize);
    *bm = b;
    b->bits = block + kHeaderSize;
    b->width = width;
    b->pitch = width * bpp;
    b->height = height;
    b->bytesPerPixel = bpp;
    b->unk1c = 0;
    b->unk18 = 0;

    if (type == kTypeVideo) {
        // Copy the screen's channel format: bitsPerPixel, kind, then fmt24/fmt28, then the 12
        // dwords from +0x24 (fmt24 .. alphaLoss; the second copy repeats the first two).
        b->bitsPerPixel = (*g_bitmapVideoGetBm[1])()->bitsPerPixel;
        b->kind = (*g_bitmapVideoGetBm[1])()->kind;
        InsaneBitmap *scr = (*g_bitmapVideoGetBm[1])();
        intptr_t f24 = scr->fmt24;
        s32 f28 = scr->fmt28;
        b->fmt24 = f24;
        b->fmt28 = f28;
        const InsaneBitmap *src = (*g_bitmapVideoGetBm[1])();
        b->fmt24 = src->fmt24;
        for (int i = 0; i < 11; i++)
            (&b->fmt28)[i] = (&src->fmt28)[i];
    } else {
        FillFormat(b, type, block, palCount);
    }
    return 0;
}
RE_HOOK(0x0050D2C7, Bitmap_Create);

// @ 0x0050d91d  Bitmap_CreateCustom   (BITMAP slot 1)
// format: kind 0 {_, paletteEntries}, kinds 1/3/5 copy 9 dwords to +0x24, 2/4/6 copy 12, 7 copies 3.
s32 __cdecl Bitmap_CreateCustom(InsaneBitmap **bm, s32 width, s32 height, s32 kind, s32 bytesPerPixel,
                                s32 bitsPerPixel, const s32 *format)
{
    s32 palCount = 0;
    if (kind == 0)
        palCount = format[1];

    u8 *block = g_bitmapMemory->Alloc(width * height * bytesPerPixel + kHeaderSize + palCount * 4, kSrcFile, 0x162);
    if (!block)
        return kErrNoMemory;

    InsaneBitmap *b = (InsaneBitmap *)(block + kPrefixSize);
    *bm = b;
    b->bits = block + kHeaderSize;
    b->width = width;
    b->pitch = width * bytesPerPixel;
    b->height = height;
    b->bytesPerPixel = bytesPerPixel;
    b->bitsPerPixel = bitsPerPixel;
    b->unk1c = 0;
    b->unk18 = 0;
    b->kind = kind;

    s32 words = 0;
    switch (kind) {
    case 0:
        b->fmt28 = palCount;
        b->fmt24 = (intptr_t)(block + kHeaderSize);
        break;
    case 1: case 3: case 5: words = 9; break;
    case 2: case 4: case 6: words = 12; break;
    case 7: words = 3; break;
    }
    for (s32 i = 0; i < words; i++)
        if (i == 0)
            b->fmt24 = format[i];
        else
            (&b->fmt28)[i - 1] = format[i];
    return 0;
}
RE_HOOK(0x0050D91D, Bitmap_CreateCustom);

// @ 0x0050dae8  Bitmap_Free   (BITMAP slot 2)
// Frees the block that starts 8 bytes before the header; the original does not test *bm for NULL
// (a NULL bitmap would free address -8).
void __cdecl Bitmap_Free(InsaneBitmap **bm)
{
    u8 *block = (u8 *)*bm - kPrefixSize;
    if (block)
        g_bitmapMemory->Free(block, kSrcFile, 0x1be);
    *bm = NULL;
}
RE_HOOK(0x0050DAE8, Bitmap_Free);

RE_VAR_DATA(0x00632AC0, 0x10, void *[4], g_bitmapModuleTable,
{
    (void*)Bitmap_Register, (void*)Bitmap_Unregister, (void*)Bitmap_Startup, (void*)Bitmap_Shutdown,
});

RE_VAR_DATA(0x00632AD0, 0xc, void *[3], g_bitmapTable,
{
    (void*)Bitmap_Create, (void*)Bitmap_CreateCustom, (void*)Bitmap_Free,
});
