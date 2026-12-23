// Libs/insane/source/image/Readbm.c (file name from the assert strings): ImgBm image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

// Decoder state (0x90 bytes with 4-byte pointers)
typedef struct BmState {
    u8 header[0x80];
    s32 width, height;    // +0x80 the 8 byte frame header
    void *file;           // +0x88
    s32 frames;           // +0x8c frames read
} BmState;

s32 __cdecl ImgBm_Open(void **handle, const char *name);
s32 __cdecl img_readbm_GetFrame(void *handle, InsaneBitmap *bm, u32 *palette);
s32 __cdecl ImgBm_DecodeRows(void *file, u8 *dst, s32 bytesPerPixel, s32 pixels);
RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit, (InsaneBitmap * dst, void *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));

// ---- ImgBm: Startup acquires the services, Shutdown releases them ----
RE_VAR(0x006C53CC, LecShareHost *, ImgBm_host);
RE_VAR_DEF(0x006C53CC, 0x4, LecShareHost *, ImgBm_host);
RE_VAR(0x006C53D0, void *, ImgBm_param);
RE_VAR_DEF(0x006C53D0, 0x4, void *, ImgBm_param);
RE_VAR(0x006C53C0, MemoryVtbl *, bmMem);
RE_VAR_DEF(0x006C53C0, 0x4, MemoryVtbl *, bmMem);
RE_VAR(0x006C53C4, void**, bmFile);
RE_VAR_DEF(0x006C53C4, 0x4, void**, bmFile);
RE_VAR(0x006C53C8, void**, bmBitmap);
RE_VAR_DEF(0x006C53C8, 0x4, void**, bmBitmap);
// 00538257
s32 __cdecl ImgBm_Startup(void)
{
    RE_VIEW(void *, bmMem) = ImgBm_host->Acquire(STR(RE_ADDR(0x006369C4)), ImgBm_param);   // "MEMORY.workspace"
    RE_VIEW(void *, bmFile) = ImgBm_host->Acquire(STR(RE_ADDR(0x006369D8)), ImgBm_param);   // "FILE.io"
    RE_VIEW(void *, bmBitmap) = ImgBm_host->Acquire(STR(RE_ADDR(0x006369E0)), ImgBm_param);   // "BITMAP.workspace"
    
    if (RE_VIEW(void *, bmMem) == 0) {
        ImgBm_host->Error(STR(RE_ADDR(0x006369F4)));
        return -1;
    }
    else if (RE_VIEW(void *, bmFile) == 0) {
        ImgBm_host->Error(STR(RE_ADDR(0x00636A24)));
        return -1;
    }
    else if (RE_VIEW(void *, bmBitmap) == 0) {
        ImgBm_host->Error(STR(RE_ADDR(0x00636A54)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x00538257, ImgBm_Startup);

// 0053830f
void __cdecl ImgBm_Shutdown(void)
{
    ImgBm_host->Release(RE_VIEW(void *, bmMem));
    ImgBm_host->Release(RE_VIEW(void *, bmFile));
    ImgBm_host->Release(RE_VIEW(void *, bmBitmap));
}
RE_HOOK(0x0053830F, ImgBm_Shutdown);

// 00538724: frees the file handle (+0x88) and the decoder state ("Readbm.c" line 286)
void __cdecl ImgBm_Close(void **handle)
{
    if (handle != 0 && *handle != 0) {
        if (((BmState *)*handle)->file != 0)
            ((FreeFn)bmFile[1])(((BmState *)*handle)->file);
        if (*handle != 0)
            ((MemFreeFn)RE_VIEW(void**, bmMem)[1])(*handle, STR(RE_ADDR(0x00636B28)), 286);
        *handle = 0;
    }
}
RE_HOOK(0x00538724, ImgBm_Close);

// 00539294: open, convert one frame, close
s32 __cdecl ImgBm_ReadImage(InsaneBitmap *pixels, u32 *palette, char *name)
{
    void *h;
    s32 r = ImgBm_Open(&h, name);
    if (r == 0) {
        r = img_readbm_GetFrame(h, pixels, palette);
        ImgBm_Close(&h);
    }
    return r;
}
RE_HOOK(0x00539294, ImgBm_ReadImage);


RE_FUNC(0x0059EFB0, int, __cdecl, Crt_Stricmp, (const char *a, const char *b));
typedef void *(__cdecl * FileOpenFn)(const char *name, const char *mode);
typedef s32(__cdecl * FileReadFn)(void *file, void *buf, s32 n);
typedef void(__cdecl * FileCloseFn)(void *file);

static inline s32 RdS32(const void *base, int off) { s32 v; memcpy(&v, (const u8 *)base + off, 4); return v; }

// 0053840b: ".bm" extension, or (pass != 0) the first four bytes of the file are "BM  ".
s32 __cdecl ImgBm_Accepts(const char *name, s32 pass)
{
    s32 len = (s32)strlen(name);
    if (len > 3 && Crt_Stricmp(name + (len - 3), STR(RE_ADDR(0x00636AD4))) == 0)
        return 1;
    if (pass != 0) {
        void **file = bmFile;
        void *f = ((FileOpenFn)file[0])(name, STR(RE_ADDR(0x00636AD8)));
        if (f) {
            u8 magic[4];
            ((FileReadFn)file[2])(f, magic, 4);
            ((FileCloseFn)file[1])(f);
            if (magic[0] == 'B' && magic[1] == 'M' && magic[2] == ' ' && magic[3] == ' ')
                return 1;
        }
    }
    return 0;
}
RE_HOOK(0x0053840B, ImgBm_Accepts);

// 00538790: READANIM slot 3. Pixel kind from the bitmap class (+0x20), bit depth (+0x24) and flag (+0x48).
s32 __cdecl ImgBm_GetInfo(void *handle, u32 *width, u32 *height, u32 *rate, u32 *pixelKind, u32 *extra)
{
    const u8 *h = (const u8 *)handle;
    if (!handle)
        return -0x69;
    if (width)
        *width = (u32)((const BmState *)handle)->width;
    if (height)
        *height = (u32)((const BmState *)handle)->height;
    if (extra)
        *extra = (u32)RdS32(h, 0x10);
    if (rate)
        *rate = 100000;
    if (pixelKind) {
        s32 depth = RdS32(h, 0x24);
        s32 flag = RdS32(h, 0x48) != 0;
        switch (RdS32(h, 0x20)) {
        case 0: *pixelKind = 0; break;
        case 1:
            if (depth == 0xf)
                *pixelKind = flag ? 7 : 2;
            else if (depth == 0x10)
                *pixelKind = flag ? 8 : 3;
            else
                *pixelKind = flag ? 9 : 4;
            break;
        case 2:
            if (depth == 0x10)
                *pixelKind = flag ? 10 : 5;
            else
                *pixelKind = flag ? 0xb : 6;
            break;
        case 3:
        case 4: *pixelKind = 6; break;
        }
    }
    return 0;
}
RE_HOOK(0x00538790, ImgBm_GetInfo);

// ---- Open / GetFrame / row decoder -------------------------------------------------------------------
// Decoder state (0x90 bytes): 0x00..0x7f is the file header ("BM  " magic, big-endian fields in the
// file), 0x80/0x84 width and height from the 8-byte frame header, 0x88 the file, 0x8c frames read.

typedef s32(__cdecl * BmReadFn)(void *file, void *buf, s32 n);
typedef s32(__cdecl * BmTellFn)(void *file);
typedef s32(__cdecl * BmSeekFn)(void *file, s32 pos, s32 whence);
typedef s32(__cdecl * BmGetcFn)(void *file);
typedef s32(__cdecl * BmCreateFn)(InsaneBitmap **out, s32 w, s32 h, s32 kind);
typedef s32(__cdecl * BmCreateCustomFn)(InsaneBitmap **out, s32 w, s32 h, s32 kind, s32 bytesPerPixel, s32 depth, void *fmt);
typedef void(__cdecl * BmFreeFn)(InsaneBitmap **bm);

static inline s32 bmGetc(void *file) { return ((BmGetcFn)bmFile[11])(file); }

// 005384df: opens the file and checks the "BM  " magic; -0x66 bad magic, -0x67 cannot open, -1 no memory
s32 __cdecl ImgBm_Open(void **handle, const char *name)
{
    s32 r = 0;
    BmState *h = bmMem->Alloc(sizeof(BmState), STR(RE_ADDR(0x00636ADC)), 0xd4);
    if (h == 0)
        return -1;
    void *file = ((void *(__cdecl *)(const char *, const char *))bmFile[0])(name, STR(RE_ADDR(0x00636B00)));
    h->file = file;
    if (file != 0) {
        h->header[0] = 0;
        ((BmReadFn)bmFile[2])(file, h->header, 0x80);
        ((BmReadFn)bmFile[2])(file, &h->width, 8);
        // the original copies each header dword onto itself (a byte swap that is a no-op here)
        u32 magic = ((u32)h->header[0] << 24) | ((u32)h->header[1] << 16) | ((u32)h->header[2] << 8) | h->header[3];
        if (magic == 0x424d2020) {
            h->frames = 0;
            *handle = h;
            return 0;
        }
        r = -0x66;
        ((FreeFn)bmFile[1])(file);
    } else {
        r = -0x67;
    }
    bmMem->Free(h, STR(RE_ADDR(0x00636B04)), 0x107);
    return r;
}
RE_HOOK(0x005384DF, ImgBm_Open);

// 00538ee3: decodes `pixels` pixels of PackBits-like runs. Each control byte: negative ends, bit 0 set
// is a run of ((c >> 1) + 1) copies of one pixel, bit 0 clear is that many literal pixels.
s32 __cdecl ImgBm_DecodeRows(void *file, u8 *dst, s32 bytesPerPixel, s32 pixels)
{
    ((BmGetcFn)bmFile[11])(file);   // the original reads and discards 4 bytes first
    ((BmGetcFn)bmFile[11])(file);
    ((BmGetcFn)bmFile[11])(file);
    ((BmGetcFn)bmFile[11])(file);
    switch (bytesPerPixel) {
    case 1:
        while (pixels > 0) {
            s32 c = bmGetc(file);
            if (c < 0)
                break;
            s32 n = (c >> 1) + 1;
            if (c & 1)
                memset(dst, bmGetc(file), (u32)n);
            else
                ((BmReadFn)bmFile[2])(file, dst, n);
            pixels -= n;
            dst += n;
        }
        break;
    case 2:
        while (pixels > 0) {
            s32 c = bmGetc(file);
            if (c < 0)
                break;
            s32 n = (c >> 1) + 1;
            if (c & 1) {
                u16 v;
                ((BmReadFn)bmFile[2])(file, &v, 2);
                for (s32 i = 0; i < n; i++, dst += 2)
                    memcpy(dst, &v, 2);
            } else {
                ((BmReadFn)bmFile[2])(file, dst, n * 2);
                dst += n * 2;
            }
            pixels -= n;
        }
        break;
    case 3:
        while (pixels > 0) {
            s32 c = bmGetc(file);
            if (c < 0)
                break;
            s32 n = (c >> 1) + 1;
            if (c & 1) {
                u8 lo = (u8)bmGetc(file);
                u16 hi;
                ((BmReadFn)bmFile[2])(file, &hi, 2);
                for (s32 i = 0; i < n; i++, dst += 3) {
                    dst[0] = lo;
                    memcpy(dst + 1, &hi, 2);
                }
            } else {
                ((BmReadFn)bmFile[2])(file, dst, n * 3);
                dst += n * 3;
            }
            pixels -= n;
        }
        break;
    case 4:
        while (pixels > 0) {
            s32 c = bmGetc(file);
            if (c < 0)
                break;
            s32 n = (c >> 1) + 1;
            if (c & 1) {
                u32 v;
                ((BmReadFn)bmFile[2])(file, &v, 4);
                for (s32 i = 0; i < n; i++, dst += 4)
                    memcpy(dst, &v, 4);
            } else {
                ((BmReadFn)bmFile[2])(file, dst, n * 4);
                dst += n * 4;
            }
            pixels -= n;
        }
        break;
    }
    return 0;
}
RE_HOOK(0x00538EE3, ImgBm_DecodeRows);

// 00538902: reads the next frame (the first one has its header already read by Open) into a work bitmap
// built from the file's format descriptor, blits it onto bm, and reads the palette stored at the end
// of the file (type 2: 256 RGB triples, type 3: 256 RGBA entries).
s32 __cdecl img_readbm_GetFrame(void *handle, InsaneBitmap *bm, u32 *palette)
{
    BmState *st = handle;
    const u8 *h = st->header;
    InsaneBitmap *work = 0;
    u32 frames = (u32)st->frames;
    if (frames > (u32)RdS32(h, 0x10))
        return -1;
    void *file = st->file;
    st->frames = (s32)frames + 1;
    if (frames != 0)
        ((BmReadFn)bmFile[2])(file, &st->width, 8);
    if (bm != 0) {
        s32 w = st->width;
        s32 ht = st->height;
        s32 depth = RdS32(h, 0x24);
        s32 bpp = depth <= 8 ? 1 : depth <= 0x10 ? 2 : 3 + (0x18 < depth);
        s32 total = w * ht * bpp;
        s32 fmt[12];
        switch (RdS32(h, 0x20)) {
        case 0:
            ((BmCreateFn)bmBitmap[0])(&work, w, ht, 0);
            break;
        case 1:
            for (s32 i = 0; i < 9; i++)
                fmt[i] = RdS32(h, 0x28 + i * 4);
            ((BmCreateCustomFn)bmBitmap[1])(&work, w, ht, 1, bpp, depth, fmt);
            break;
        case 2: {
            static const u8 order[12] = {0x28, 0x2c, 0x30, 0x4c, 0x34, 0x38, 0x3c, 0x50, 0x40, 0x44, 0x48, 0x54};
            for (s32 i = 0; i < 12; i++)
                fmt[i] = RdS32(h, order[i]);
            ((BmCreateCustomFn)bmBitmap[1])(&work, w, ht, 2, bpp, depth, fmt);
            break;
        }
        case 3:
            for (s32 i = 0; i < 9; i++)
                fmt[i] = RdS32(h, 0x28 + i * 4);
            ((BmCreateCustomFn)bmBitmap[1])(&work, w, ht, 3, bpp, depth, fmt);
            break;
        case 4:
            for (s32 i = 0; i < 9; i++)
                fmt[i] = RdS32(h, 0x28 + i * 4);
            ((BmCreateCustomFn)bmBitmap[1])(&work, w, ht, 5, bpp, depth, fmt);
            break;
        }
        if (work == 0) {
            ImgBm_host->Error(STR(RE_ADDR(0x00636B4C)));
            return -0x65;
        }
        s32 mode = RdS32(h, 8);
        if (mode == 0)
            ((BmReadFn)bmFile[2])(file, work->bits, total);
        else if (mode > 0 && mode <= 2)
            ImgBm_DecodeRows(file, work->bits, bm->bytesPerPixel, w * ht);
        Bitmap_Blit(bm, 0, 0, 0, work, 0);
        ((BmFreeFn)bmBitmap[2])(&work);
    }
    if (palette != 0) {
        s32 pt = RdS32(h, 0xc);
        if (pt == 2) {
            u8 raw[0x300];
            s32 pos = ((BmTellFn)bmFile[4])(file);
            ((BmSeekFn)bmFile[5])(file, -0x300, 2);
            ((BmReadFn)bmFile[2])(file, raw, 0x300);
            for (s32 i = 0; i < 0x100; i++)
                palette[i] = raw[i * 3] | ((u32)raw[i * 3 + 1] << 8) | ((u32)raw[i * 3 + 2] << 16) | 0xff000000u;
            ((BmSeekFn)bmFile[5])(file, pos, 0);
        } else if (pt == 3) {
            s32 pos = ((BmTellFn)bmFile[4])(file);
            ((BmSeekFn)bmFile[5])(file, -0x400, 2);
            ((BmReadFn)bmFile[2])(file, palette, 0x400);
            ((BmSeekFn)bmFile[5])(file, pos, 0);
        }
    }
    return 0;
}
RE_HOOK(0x00538902, img_readbm_GetFrame);

RE_VAR_DATA(0x00636940, 0x10, void *[4], g_imgBmModule,
{
    (void*)ImgBm_Register, (void*)ImgBm_Unregister, (void*)ImgBm_Startup, (void*)ImgBm_Shutdown,
});

RE_VAR_DATA(0x00636950, 0x1c, void *[7], g_imgBmTable,
{
    (void*)ImgBm_Describe, (void*)ImgBm_Open, (void*)ImgBm_Close, (void*)ImgBm_GetInfo, (void*)img_readbm_GetFrame,
    (void*)ImgBm_ReadImage, (void*)ImgBm_Accepts,
});
