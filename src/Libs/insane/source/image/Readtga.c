// Libs/insane/source/image/Readtga.c (file name from the assert strings): ImgTga image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// The module's state lives in the EXE (.bss at 0x6c52xx..0x6c54xx), bound by address. Its service
// tables come from the LecShare host (MEMORY.workspace, FILE.io, ...); slot 1 of both is Free.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/image/image.h"

#define STR(a) ((char *)(a))
typedef void(__cdecl * FreeFn)(void *);                                   // FILE.io +4: close
typedef void(__cdecl * MemFreeFn)(void *, const char *file, s32 line);   // MEMORY.workspace +4: free

// Decoder state (0x1ae bytes with 4-byte pointers). The header is the first 18 bytes of the file, so the rest is not aligned.
typedef struct __attribute__((packed)) TgaState {
    u8 header[0x12];
    void *file;           // +0x12
    s32 frames;           // +0x16 frames read
    s32 chain;            // +0x1a ImgAuto_CountChain()
    char name[200];
    char nextName[200];   // scratch: name of the next file of the chain
} TgaState;

s32 __cdecl ImgTga_Open(void **handle, const char *name);
s32 __cdecl img_readtga_GetFrame(void *handle, u8 *pixels, u32 *palette);

// ---- ImgTga: Startup acquires the services, Shutdown releases them ----
RE_VAR(0x006C53B4, LecShareHost *, ImgTga_host);
RE_VAR_DEF(0x006C53B4, 0x4, LecShareHost *, ImgTga_host);
RE_VAR(0x006C53B8, void *, ImgTga_param);
RE_VAR_DEF(0x006C53B8, 0x4, void *, ImgTga_param);
RE_VAR(0x006C53A8, MemoryVtbl *, g_tgaMem);
RE_VAR_DEF(0x006C53A8, 0x4, MemoryVtbl *, g_tgaMem);
RE_VAR(0x006C53AC, FilioVtbl *, g_tgaFile);
RE_VAR_DEF(0x006C53AC, 0x4, FilioVtbl *, g_tgaFile);
RE_VAR(0x006C53B0, BitmapVtbl *, g_tgaBitmap);
RE_VAR_DEF(0x006C53B0, 0x4, BitmapVtbl *, g_tgaBitmap);
// 00537517
s32 __cdecl ImgTga_Startup(void)
{
    RE_VIEW(void *, g_tgaMem) = ImgTga_host->Acquire(STR(RE_ADDR(0x00636704)), ImgTga_param);   // "MEMORY.workspace"
    RE_VIEW(void *, g_tgaFile) = ImgTga_host->Acquire(STR(RE_ADDR(0x00636718)), ImgTga_param);   // "FILE.io"
    RE_VIEW(void *, g_tgaBitmap) = ImgTga_host->Acquire(STR(RE_ADDR(0x00636720)), ImgTga_param);   // "BITMAP.work"
    
    if (RE_VIEW(void *, g_tgaMem) == 0) {
        ImgTga_host->Error(STR(RE_ADDR(0x0063672C)));
        return -1;
    }
    else if (RE_VIEW(void *, g_tgaFile) == 0) {
        ImgTga_host->Error(STR(RE_ADDR(0x00636760)));
        return -1;
    }
    else if (RE_VIEW(void *, g_tgaBitmap) == 0) {
        ImgTga_host->Error(STR(RE_ADDR(0x00636790)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x00537517, ImgTga_Startup);

// 005375cf
void __cdecl ImgTga_Shutdown(void)
{
    ImgTga_host->Release(RE_VIEW(void *, g_tgaMem));
    ImgTga_host->Release(RE_VIEW(void *, g_tgaFile));
    ImgTga_host->Release(RE_VIEW(void *, g_tgaBitmap));
}
RE_HOOK(0x005375CF, ImgTga_Shutdown);

// 00537855: frees the file handle (+0x12) and the decoder state ("Readtga.c" line 255)
void __cdecl ImgTga_Close(void **handle)
{
    if (handle != 0 && *handle != 0) {
        if (((TgaState *)*handle)->file != 0)
            ((FreeFn)RE_VIEW(void**, g_tgaFile)[1])(((TgaState *)*handle)->file);
        if (*handle != 0)
            ((MemFreeFn)RE_VIEW(void**, g_tgaMem)[1])(*handle, STR(RE_ADDR(0x006368E4)), 255);
        *handle = 0;
    }
}
RE_HOOK(0x00537855, ImgTga_Close);

// 00538195: open, convert one frame, close
s32 __cdecl ImgTga_ReadImage(u8 *pixels, u32 *palette, char *name)
{
    void *h;
    s32 r = ImgTga_Open(&h, name);
    if (r == 0) {
        r = img_readtga_GetFrame(h, pixels, palette);
        ImgTga_Close(&h);
    }
    return r;
}
RE_HOOK(0x00538195, ImgTga_ReadImage);


RE_FUNC(0x0059EFB0, int, __cdecl, Crt_Stricmp, (const char *a, const char *b));
typedef void *(__cdecl * FileOpenFn)(const char *name, const char *mode);
typedef s32(__cdecl * FileReadFn)(void *file, void *buf, s32 n);
typedef void(__cdecl * FileCloseFn)(void *file);

// 005376cb: READANIM slot 6: the extension is ".tga" (at least 4 characters).
s32 __cdecl ImgTga_Accepts(const char *name, s32 pass)
{
    (void)pass;
    s32 len = (s32)strlen(name);
    if (len < 4 || Crt_Stricmp(name + (len - 4), STR(RE_ADDR(0x00636888))) != 0)
        return 0;
    return 1;
}
RE_HOOK(0x005376CB, ImgTga_Accepts);

// 005378bb: READANIM slot 3
s32 __cdecl ImgTga_GetInfo(void *handle, u32 *width, u32 *height, u32 *rate, u32 *pixelKind, u32 *extra)
{
    const u8 *h = (const u8 *)handle;
    if (!handle)
        return -0x69;
    if (width)
        *width = *(const u16 *)(h + 0xc);
    if (height)
        *height = *(const u16 *)(h + 0xe);
    if (extra)
        *extra = (u32)((const TgaState *)handle)->chain;
    if (rate)
        *rate = 100000;
    if (pixelKind) {   // by bits per pixel (byte +0x10)
        u8 bpp = h[0x10];
        *pixelKind = bpp < 9 ? 0 : bpp < 0x10 ? 2 : bpp < 0x11 ? 5 : bpp < 0x19 ? 4 : 6;
    }
    return 0;
}
RE_HOOK(0x005378BB, ImgTga_GetInfo);


// ---- Open / row decoder --------------------------------------------------------------------------
RE_FUNC(0x0053CEC0, s32, __cdecl, ImgAuto_CountChain, (void *fileSvc, const char *name)); // stored at handle+0x1a
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
s32 __cdecl ImgTga_ReadRows(void *file, u8 *pixels, s32 bpp, s32 count);

// 0053770d: allocates the 0x1ae byte state, opens the file ("rb"), reads the 18 byte TGA header into
// the start of the state; +0x12 file, +0x16 frames read, +0x1a ImgAuto_CountChain(), +0x1e name.
s32 __cdecl ImgTga_Open(void **handle, const char *name)
{
    TgaState *h = g_tgaMem->Alloc(sizeof(TgaState), STR(RE_ADDR(0x00636890)), 0xcd);
    if (h == 0)
        return -1;
    void *file = ((FileOpenFn)g_tgaFile->Open)(name, STR(RE_ADDR(0x006368B8)));
    h->file = file;
    if (file == 0) {
        g_tgaMem->Free(h, STR(RE_ADDR(0x006368BC)), 0xe8);
        return -0x67;
    }
    ((FileReadFn)g_tgaFile->Read)(file, h->header, 0x12);
    h->frames = 0;
    h->chain = ImgAuto_CountChain(g_tgaFile, name);
    Crt_Strcpy(h->name, name);
    *handle = h;
    return 0;
}
RE_HOOK(0x0053770D, ImgTga_Open);

// 00537faf: decodes `count` pixels of `bpp` bytes (1..4) from the packet stream of an RLE TGA
// (type 9/10/11: a header byte with bit 7 = run, low bits = length - 1). Returns -1 when getc hits EOF.
s32 __cdecl ImgTga_ReadRows(void *file, u8 *pixels, s32 bpp, s32 count)
{
    typedef s32(__cdecl * GetcFn)(void *);
    while (count > 0) {
        u32 c = (u32)((GetcFn)((void **)g_tgaFile)[0x2c / 4])(file);
        if (c == 0xffffffffu)
            return -1;
        u32 n = (c & 0x7f) + 1;
        count -= (s32)n;
        if (!(c & 0x80)) {
            ((FileReadFn)g_tgaFile->Read)(file, pixels, (s32)(n * bpp));
            pixels += n * bpp;
            continue;
        }
        switch (bpp) {
        case 1: {
            u32 v = (u32)((GetcFn)((void **)g_tgaFile)[0x2c / 4])(file);
            memset(pixels, (int)(u8)v, n);
            pixels += n;
            break;
        }
        case 2: {
            u16 v;
            ((FileReadFn)g_tgaFile->Read)(file, &v, 2);
            for (; (s32)n > 0; n--, pixels += 2)
                memcpy(pixels, &v, 2);
            break;
        }
        case 3: {
            u8 b;
            u16 v;
            ((FileReadFn)g_tgaFile->Read)(file, &b, 1);
            ((FileReadFn)g_tgaFile->Read)(file, &v, 2);
            for (; (s32)n > 0; n--, pixels += 3) {
                pixels[0] = b;
                memcpy(pixels + 1, &v, 2);
            }
            break;
        }
        case 4: {
            u32 v;
            ((FileReadFn)g_tgaFile->Read)(file, &v, 4);
            for (; (s32)n > 0; n--, pixels += 4)
                memcpy(pixels, &v, 4);
            break;
        }
        }
    }
    return 0;
}
RE_HOOK(0x00537FAF, ImgTga_ReadRows);

// ---- GetFrame --------------------------------------------------------------------------------------
RE_FUNC(0x0053CF6F, s32, __cdecl, ImgAuto_ChainName, (char *dst, const char *src, s32 n)); // name of the n-th chained file
RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit, (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));

// bytes per pixel / palette entry for a bit depth: 1 up to 8 bits, 2 up to 16, 3 up to 24, else 4.
static s32 TgaBytes(u32 bits) { return bits <= 8 ? 1 : bits <= 16 ? 2 : (bits > 24) + 3; }

// 00537992: READANIM slot 4. `pixels` is the destination InsaneBitmap, `palette` (optional) receives
// the colour map as 0xAABBGGRR. The first call decodes the file; each further call (an image
// sequence) derives the next file name and reads it with ImgTga_ReadImage.
// Header offsets: 0 idLen, 1 cmapType, 2 imageType, 5 cmapLen, 7 cmapBits, 0xc width, 0xe height,
// 0x10 bits per pixel, 0x11 descriptor (bit 4 right to left, bit 5 top to bottom).
s32 __cdecl img_readtga_GetFrame(void *handle, u8 *pixels, u32 *palette)
{
    TgaState *st = handle;
    const u8 *h = st->header;
    s32 frames = st->frames;
    st->frames = frames + 1;
    if (frames != 0) {
        ImgAuto_ChainName(st->nextName, st->name, frames);
        Crt_Strcpy(st->name, st->nextName);
        return ImgTga_ReadImage(pixels, palette, st->nextName);
    }
    void *file = st->file;
    u32 cmapLen = *(u16 *)(h + 5);
    u32 cmapBits = h[7];
    if (palette != 0 && h[1] != 0) {
        g_tgaFile->Seek(file, h[0] + 0x12, 0);
        switch (cmapBits) {
        case 0x0f:
        case 0x10:
            for (u32 i = 0; (s32)i < (s32)cmapLen; i++) {
                u8 b[2];
                g_tgaFile->Read(file, b, 2);
                if ((s32)i < 0x100)
                    palette[i] = ((b[1] << 1) & 0xf8) | ((((b[1] << 6) | (b[0] >> 2)) & 0xf8) << 8)
                                 | (((b[0] << 3) & 0xff) << 16) | 0xff000000u;
            }
            break;
        case 0x18:
            for (u32 i = 0; (s32)i < (s32)cmapLen; i++) {
                u8 b[3];
                g_tgaFile->Read(file, b, 3);
                if ((s32)i < 0x100)
                    palette[i] = b[2] | (b[1] << 8) | ((u32)b[0] << 16) | 0xff000000u;
            }
            break;
        case 0x20:
            for (u32 i = 0; (s32)i < (s32)cmapLen; i++) {
                u8 b[4];
                g_tgaFile->Read(file, b, 4);
                if ((s32)i < 0x100)
                    palette[i] = b[2] | (b[1] << 8) | ((u32)b[0] << 16) | ((u32)b[3] << 24);
            }
            break;
        default:
            g_tgaFile->Seek(file, (s32)cmapLen * TgaBytes(cmapBits), 1);
            break;
        }
    } else {
        g_tgaFile->Seek(file, (s32)cmapLen * TgaBytes(cmapBits), 1);
    }
    if (pixels == 0)
        return 0;
    s32 w = *(u16 *)(h + 0xc);
    s32 ht = *(u16 *)(h + 0xe);
    s32 bpp = TgaBytes(h[0x10]);
    s32 bytes = w * ht * bpp;
    InsaneBitmap *bm = 0;
    switch (bpp) {
    case 1: g_tgaBitmap->Create(&bm, w, ht, 0); break;
    case 2: g_tgaBitmap->Create(&bm, w, ht, 2); break;
    case 3: g_tgaBitmap->Create(&bm, w, ht, 4); break;
    case 4: g_tgaBitmap->Create(&bm, w, ht, 6); break;
    }
    if (bm == 0) {
        ImgTga_host->Error(STR(RE_ADDR(0x0063690C)));   // "img_readtga_GetFrame: Can't allocate..."
        return -0x65;
    }
    if (h[2] < 9)
        g_tgaFile->Read(file, bm->bits, bytes);
    else
        ImgTga_ReadRows(file, bm->bits, bpp, w * ht);
    InsaneBitmap *dst = (InsaneBitmap *)pixels;
    switch (h[0x11] & 0x30) {
    case 0x00: Bitmap_ImageConvertToFormat(dst, 0, 0, 0, bm, 0); break;
    case 0x10: Bitmap_ImageConvert(dst, 0, 0, 0, bm); break;
    case 0x20: Bitmap_Blit(dst, 0, 0, 0, bm, 0); break;
    case 0x30:
        Bitmap_ImageConvert(dst, 0, 0, 0, bm);
        // quirk: the second pass flips the destination onto itself
        Bitmap_ImageConvertToFormat(dst, 0, 0, 0, dst, 0);
        break;
    }
    g_tgaBitmap->Free(&bm);
    return 0;
}
RE_HOOK(0x00537992, img_readtga_GetFrame);

RE_VAR_DATA(0x00636678, 0x10, void *[4], g_imgTgaModule,
{
    (void*)ImgTga_Register, (void*)ImgTga_Unregister, (void*)ImgTga_Startup, (void*)ImgTga_Shutdown,
});

RE_VAR_DATA(0x00636688, 0x1c, void *[7], g_imgTgaTable,
{
    (void*)ImgTga_Describe, (void*)ImgTga_Open, (void*)ImgTga_Close, (void*)ImgTga_GetInfo, (void*)img_readtga_GetFrame,
    (void*)ImgTga_ReadImage, (void*)ImgTga_Accepts,
});
