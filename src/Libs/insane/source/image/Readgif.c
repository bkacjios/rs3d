// Libs/insane/source/image/Readgif.c (file name from the assert strings): ImgGif image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

// Decoder state (0x1b0 bytes with 4-byte pointers). The first 7 bytes are the GIF logical screen descriptor, the next 9 the
// descriptor of the current image.
typedef struct __attribute__((packed)) GifState {
    s16 width, height;       // +0x00
    u8 screenFlags;          // +0x04 bit 7: global colour table, size 2 << (flags & 0xf)
    u8 background, aspect;   // +0x05
    s16 left, top;           // +0x07
    s16 imgWidth, imgHeight; // +0x0b
    u8 imgFlags;             // +0x0f bit 7 local colour table, bit 6 interlaced
    void *file;              // +0x10
    s32 expectedPos;         // +0x14 file position after the header
    s32 frame;               // +0x18 frames read
    s32 chain;               // +0x1c ImgAuto_CountChain()
    char name[200];          // +0x20
    char nextName[200];      // +0xe8
} GifState;

s32 __cdecl img_readgif_Open(void **handle, const char *name);
s32 __cdecl ImgGif_GetFrame(void *handle, InsaneBitmap *bm, u32 *palette);
RE_FUNC(0x0053EA08, void, __cdecl, GifLzw_Init, (void *fileSvc, s32 codeSize));   // starts the LZW decoder
RE_FUNC(0x0053EAFF, s32, __cdecl, GifLzw_NextPixel, (void *file));                 // next decoded index (byte)
RE_FUNC(0x0053CF6F, s32, __cdecl, ImgAuto_ChainName, (char *dst, const char *src, s32 n));
RE_FUNC(0x0053CEC0, s32, __cdecl, ImgAuto_CountChain, (void *fileSvc, const char *name));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
void __cdecl Bitmap_CopyRows(u8 *dst, u8 *src, s32 dstX, s32 dstY, s32 srcX, s32 srcY, u32 bytes, s32 rows,
                             s32 dstPitch, s32 srcPitch);

// ---- ImgGif: Startup acquires the services, Shutdown releases them ----
RE_VAR(0x006C53E0, LecShareHost *, g_gifHost);
RE_VAR_DEF(0x006C53E0, 0x4, LecShareHost *, g_gifHost);
RE_VAR(0x006C53E4, void *, ImgGif_param);
RE_VAR_DEF(0x006C53E4, 0x4, void *, ImgGif_param);
RE_VAR(0x006C53D8, MemoryVtbl *, g_gifMem);
RE_VAR_DEF(0x006C53D8, 0x4, MemoryVtbl *, g_gifMem);
RE_VAR(0x006C53DC, void**, g_gifFile);
RE_VAR_DEF(0x006C53DC, 0x4, void**, g_gifFile);
// 00539357
s32 __cdecl ImgGif_Startup(void)
{
    RE_VIEW(void *, g_gifMem) = g_gifHost->Acquire(STR(RE_ADDR(0x00636C30)), ImgGif_param);   // "MEMORY.workspace"
    RE_VIEW(void *, g_gifFile) = g_gifHost->Acquire(STR(RE_ADDR(0x00636C44)), ImgGif_param);   // "FILE.io"
    
    if (RE_VIEW(void *, g_gifMem) == 0) {
        g_gifHost->Error(STR(RE_ADDR(0x00636C4C)));
        return -1;
    }
    else if (RE_VIEW(void *, g_gifFile) == 0) {
        g_gifHost->Error(STR(RE_ADDR(0x00636C80)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x00539357, ImgGif_Startup);

// 005393d4
void __cdecl ImgGif_Shutdown(void)
{
    g_gifHost->Release(RE_VIEW(void *, g_gifMem));
    g_gifHost->Release(RE_VIEW(void *, g_gifFile));
}
RE_HOOK(0x005393D4, ImgGif_Shutdown);

// 00539709: frees the file handle (+0x10) and the decoder state ("Readgif.c" line 310)
void __cdecl ImgGif_Close(void **handle)
{
    if (handle != 0 && *handle != 0) {
        if (((GifState *)*handle)->file != 0)
            ((FreeFn)g_gifFile[1])(((GifState *)*handle)->file);
        if (*handle != 0)
            ((MemFreeFn)RE_VIEW(void**, g_gifMem)[1])(*handle, STR(RE_ADDR(0x00636E54)), 310);
        *handle = 0;
    }
}
RE_HOOK(0x00539709, ImgGif_Close);

// 00539d30: open, convert one frame, close
s32 __cdecl ImgGif_ReadImage(InsaneBitmap *pixels, u32 *palette, char *name)
{
    void *h;
    s32 r = img_readgif_Open(&h, name);
    if (r == 0) {
        r = ImgGif_GetFrame(h, pixels, palette);
        ImgGif_Close(&h);
    }
    return r;
}
RE_HOOK(0x00539D30, ImgGif_ReadImage);


RE_FUNC(0x0059EFB0, int, __cdecl, Crt_Stricmp, (const char *a, const char *b));
typedef void *(__cdecl * FileOpenFn)(const char *name, const char *mode);
typedef s32(__cdecl * FileReadFn)(void *file, void *buf, s32 n);
typedef void(__cdecl * FileCloseFn)(void *file);

// 005394bd: ".gif", or (pass != 0) the file starts with "GIF87a" / "GIF89a".
s32 __cdecl ImgGif_Accepts(const char *name, s32 pass)
{
    s32 len = (s32)strlen(name);
    if (len > 4 && Crt_Stricmp(name + (len - 4), STR(RE_ADDR(0x00636DA8))) == 0)
        return 1;
    if (pass != 0) {
        void **file = g_gifFile;
        void *f = ((FileOpenFn)file[0])(name, STR(RE_ADDR(0x00636DB0)));
        if (f) {
            u8 magic[12];
            ((FileReadFn)file[2])(f, magic, 6);
            ((FileCloseFn)file[1])(f);
            if (memcmp(magic, STR(RE_ADDR(0x00636DB4)), 6) == 0 || memcmp(magic, STR(RE_ADDR(0x00636DBC)), 6) == 0)
                return 1;
        }
    }
    return 0;
}
RE_HOOK(0x005394BD, ImgGif_Accepts);

// 0053976f: READANIM slot 3
s32 __cdecl ImgGif_GetInfo(void *handle, u32 *width, u32 *height, u32 *rate, u32 *pixelKind, u32 *extra)
{
    const u8 *h = (const u8 *)handle;
    if (!handle)
        return -0x69;
    if (width)
        *width = *(const s16 *)h;
    if (height)
        *height = *(const s16 *)(h + 2);
    if (extra)
        *extra = (u32)((const GifState *)handle)->chain;
    if (rate)
        *rate = 100000;
    if (pixelKind)
        *pixelKind = 0;
    return 0;
}
RE_HOOK(0x0053976F, ImgGif_GetInfo);


// ---- Open / GetFrame -------------------------------------------------------------------------------


typedef s32(__cdecl * GifReadFn)(void *file, void *buf, s32 n);
typedef s32(__cdecl * GifTellFn)(void *file);
typedef void(__cdecl * GifSeekFn)(void *file, s32 pos, s32 whence);
typedef s32(__cdecl * GifGetcFn)(void *file);

static s32 gifGetc(void *file) { return ((GifGetcFn)g_gifFile[11])(file); }

// 00539582: opens the file and checks "GIF87a" / "GIF89a"; -0x66 bad signature, -0x67 cannot open.
s32 __cdecl img_readgif_Open(void **handle, const char *name)
{
    s32 r = 0;
    GifState *h = g_gifMem->Alloc(sizeof(GifState), STR(RE_ADDR(0x00636DC4)), 0xfd);
    if (h == 0) {
        g_gifHost->Error("img_readgif_Open: Cannot alloc work buffer");
        return -1;
    }
    h->file = ((FileOpenFn)g_gifFile[0])(name, "rb");
    if (h->file != 0) {
        char magic[6];
        ((GifReadFn)g_gifFile[2])(h->file, magic, 6);
        if (memcmp(magic, "GIF87a", 6) == 0 || memcmp(magic, "GIF89a", 6) == 0) {
            if (((GifReadFn)g_gifFile[2])(h->file, h, 7) == 7) {
                h->expectedPos = ((GifTellFn)g_gifFile[4])(h->file);
                h->frame = 0;
                h->chain = ImgAuto_CountChain(g_gifFile, name);
                Crt_Strcpy(h->name, name);
                *handle = h;
                return 0;
            }
        } else {
            r = -0x66;
        }
        ((FileCloseFn)g_gifFile[1])(h->file);
    } else {
        r = -0x67;
    }
    if (h != 0)
        g_gifMem->Free(h, STR(RE_ADDR(0x00636E00)), 0x11f);
    return r;
}
RE_HOOK(0x00539582, img_readgif_Open);

// interlace passes: first row and row step
static const s32 gifPasses[4][2] = {{0, 8}, {4, 8}, {2, 4}, {1, 2}};

// reads a colour table of `size` entries into palette (at most 256, alpha forced to 0xff) and skips the rest
static void gifReadPalette(void *file, u32 *palette, s32 size)
{
    s32 count = 0;
    if (palette != 0) {
        count = size > 0x100 ? 0x100 : size;
        for (s32 i = 0; i < count; i++) {
            ((GifReadFn)g_gifFile[2])(file, &palette[i], 3);
            palette[i] = (palette[i] & 0xffffff) | 0xff000000;
        }
    }
    ((GifSeekFn)g_gifFile[5])(file, (size - count) * 3, 1);
}

// 005397de: decodes the next image of the file into bm (clipped) and palette; later frames of a numbered
// chain are separate files, read with ImgGif_ReadImage. Returns -0x6b on a truncated file, -0x6a if
// the block structure is wrong, 0 at the trailer; an allocation failure also returns 0 (quirk).
s32 __cdecl ImgGif_GetFrame(void *handle, InsaneBitmap *bm, u32 *palette)
{
    GifState *h = (GifState *)handle;
    s32 prev = h->frame;
    h->frame++;
    if (prev != 0) {
        ImgAuto_ChainName(h->nextName, h->name, h->frame - 1);
        Crt_Strcpy(h->name, h->nextName);
        return ImgGif_ReadImage(bm, palette, h->nextName);
    }
    if (h->expectedPos != ((GifTellFn)g_gifFile[4])(h->file))
        return -0x6b;
    if (h->screenFlags & 0x80)
        gifReadPalette(h->file, palette, 1 << ((h->screenFlags & 0xf) + 1));
    s32 c;
    for (;;) {
        c = gifGetc(h->file) & 0xff;
        if (c == 0x21) {   // extension: label, then sub-blocks up to the 0 length one
            gifGetc(h->file);
            u8 len;
            do {
                len = (u8)gifGetc(h->file);
                if (len != 0)
                    ((GifSeekFn)g_gifFile[5])(h->file, len, 1);
            } while (len != 0);
        } else if (c == 0x3b) {
            return 0;
        } else if (c != 0x2c) {
            g_gifHost->Error("ReadGif: File Image is mangled");
            return -0x6a;
        }
        if (c == 0x2c)
            break;
    }
    if (((GifReadFn)g_gifFile[2])(h->file, &h->left, 9) != 9)
        return -0x6b;
    if (h->imgFlags & 0x80)
        gifReadPalette(h->file, palette, 1 << ((h->imgFlags & 0xf) + 1));
    u8 *buf = g_gifMem->Alloc(h->imgWidth * h->imgHeight, STR(RE_ADDR(0x00636E9C)), 0x1bc);
    if (buf == 0)
        return 0;
    GifLzw_Init(g_gifFile, gifGetc(h->file) & 0xff);
    s32 pass = 0;
    s32 step = (h->imgFlags & 0x40) ? 8 : 1;
    s32 y = 0;
    for (s32 row = 0; row < h->imgHeight; row++) {
        u8 *p = buf + y * h->imgWidth;
        for (s32 x = 0; x < h->imgWidth; x++)
            *p++ = (u8)GifLzw_NextPixel(h->file);
        y += step;
        if (y >= h->imgHeight) {
            pass++;
            y = gifPasses[pass][0];
            step = gifPasses[pass][1];
        }
    }
    gifGetc(h->file);
    if (bm != 0) {
        u32 rows = (u32)(s32)h->imgHeight < (u32)bm->height ? (u32)(s32)h->imgHeight : (u32)bm->height;
        u32 cols = (u32)(s32)h->imgWidth < (u32)bm->width ? (u32)(s32)h->imgWidth : (u32)bm->width;
        Bitmap_CopyRows(bm->bits, buf, h->left, h->top, 0, 0, cols, (s32)rows, bm->width, h->imgWidth);
    }
    if (buf != 0)
        g_gifMem->Free(buf, STR(RE_ADDR(0x00636EC4)), 0x1e4);
    return 0;
}
RE_HOOK(0x005397DE, ImgGif_GetFrame);

RE_VAR_DATA(0x00636B80, 0x10, void *[4], g_imgGifModule,
{
    (void*)ImgGif_Register, (void*)ImgGif_Unregister, (void*)ImgGif_Startup, (void*)ImgGif_Shutdown,
});

RE_VAR_DATA(0x00636B90, 0x1c, void *[7], g_imgGifTable,
{
    (void*)ImgGif_Describe, (void*)img_readgif_Open, (void*)ImgGif_Close, (void*)ImgGif_GetInfo, (void*)ImgGif_GetFrame,
    (void*)ImgGif_ReadImage, (void*)ImgGif_Accepts,
});
