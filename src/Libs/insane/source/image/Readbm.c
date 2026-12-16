// Libs/insane/source/image/Readbm.c (file name from the assert strings): ImgBm image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// The module's state lives in the EXE (.bss at 0x6c52xx..0x6c54xx), bound by address. Its service
// tables come from the LecShare host (MEMORY.workspace, FILE.io, ...); slot 1 of both is Free.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"

#define STR(a) ((char *)(a))
typedef void(__cdecl * FreeFn)(void *);                                   // FILE.io +4: close
typedef void(__cdecl * MemFreeFn)(void *, const char *file, s32 line);   // MEMORY.workspace +4: free

static inline void *RdPtr(const void *base, int off)   // handle fields are not 4 aligned
{
    void *p;
    memcpy(&p, (const u8 *)base + off, sizeof p);
    return p;
}

s32 __cdecl ImgBm_Open(void **handle, const char *name);
s32 __cdecl ImgBm_GetFrame(void *handle, InsaneBitmap *bm, u32 *palette);
s32 __cdecl ImgBm_DecodeRows(void *file, u8 *dst, s32 bytesPerPixel, s32 pixels);
RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit, (InsaneBitmap * dst, void *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));

// ---- ImgBm: Startup acquires the services, Shutdown releases them ----
#define ImgBm_host RE_GLOBAL(0x006C53CC, LecShareHost *)
#define ImgBm_param RE_GLOBAL(0x006C53D0, void *)
// 00538257
s32 __cdecl ImgBm_Startup(void)
{
    RE_GLOBAL(0x006C53C0, void *) = ImgBm_host->Acquire(STR(RE_ADDR(0x006369C4)), ImgBm_param);   // "MEMORY.workspace"
    RE_GLOBAL(0x006C53C4, void *) = ImgBm_host->Acquire(STR(RE_ADDR(0x006369D8)), ImgBm_param);   // "FILE.io"
    RE_GLOBAL(0x006C53C8, void *) = ImgBm_host->Acquire(STR(RE_ADDR(0x006369E0)), ImgBm_param);   // "BITMAP.workspace"
    
    if (RE_GLOBAL(0x006C53C0, void *) == 0) {
        ImgBm_host->Error(STR(RE_ADDR(0x006369F4)));
        return -1;
    }
    else if (RE_GLOBAL(0x006C53C4, void *) == 0) {
        ImgBm_host->Error(STR(RE_ADDR(0x00636A24)));
        return -1;
    }
    else if (RE_GLOBAL(0x006C53C8, void *) == 0) {
        ImgBm_host->Error(STR(RE_ADDR(0x00636A54)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x00538257, ImgBm_Startup);

// 0053830f
void __cdecl ImgBm_Shutdown(void)
{
    ImgBm_host->Release(RE_GLOBAL(0x006C53C0, void *));
    ImgBm_host->Release(RE_GLOBAL(0x006C53C4, void *));
    ImgBm_host->Release(RE_GLOBAL(0x006C53C8, void *));
}
RE_HOOK(0x0053830F, ImgBm_Shutdown);

// 00538724: frees the file handle (+0x88) and the decoder state ("Readbm.c" line 286)
void __cdecl ImgBm_Close(void **handle)
{
    if (handle != 0 && *handle != 0) {
        if (RdPtr(*handle, 0x88) != 0)
            ((FreeFn)RE_GLOBAL(0x006C53C4, void **)[1])(RdPtr(*handle, 0x88));
        if (*handle != 0)
            ((MemFreeFn)RE_GLOBAL(0x006C53C0, void **)[1])(*handle, STR(RE_ADDR(0x00636B28)), 286);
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
        r = ImgBm_GetFrame(h, pixels, palette);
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
        void **file = RE_GLOBAL(0x006C53C4, void **);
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
        *width = (u32)RdS32(h, 0x80);
    if (height)
        *height = (u32)RdS32(h, 0x84);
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
#define bmMem RE_GLOBAL(0x006C53C0, MemoryVtbl *)
#define bmFile RE_GLOBAL(0x006C53C4, void **)   // FILE.io: [0] open, [1] close, [2] read, [4] tell, [5] seek, [11] getc
#define bmBitmap RE_GLOBAL(0x006C53C8, void **) // BITMAP.workspace: [0] create, [1] create custom, [2] free
#define bmHost RE_GLOBAL(0x006C53CC, LecShareHost *)

typedef s32(__cdecl * BmReadFn)(void *file, void *buf, s32 n);
typedef s32(__cdecl * BmTellFn)(void *file);
typedef s32(__cdecl * BmSeekFn)(void *file, s32 pos, s32 whence);
typedef s32(__cdecl * BmGetcFn)(void *file);
typedef s32(__cdecl * BmCreateFn)(InsaneBitmap **out, s32 w, s32 h, s32 kind);
typedef s32(__cdecl * BmCreateCustomFn)(InsaneBitmap **out, s32 w, s32 h, s32 kind, s32 bytesPerPixel, s32 depth, void *fmt);
typedef void(__cdecl * BmFreeFn)(InsaneBitmap **bm);

static inline u8 *bmState(void *h) { return (u8 *)h; }
static inline s32 bmGetc(void *file) { return ((BmGetcFn)bmFile[11])(file); }

// 005384df: opens the file and checks the "BM  " magic; -0x66 bad magic, -0x67 cannot open, -1 no memory
s32 __cdecl ImgBm_Open(void **handle, const char *name)
{
    s32 r = 0;
    u8 *h = bmMem->Alloc(0x90, STR(RE_ADDR(0x00636ADC)), 0xd4);
    if (h == 0)
        return -1;
    void *file = ((void *(__cdecl *)(const char *, const char *))bmFile[0])(name, STR(RE_ADDR(0x00636B00)));
    memcpy(h + 0x88, &file, 4);
    if (file != 0) {
        h[0] = 0;
        ((BmReadFn)bmFile[2])(file, h, 0x80);
        ((BmReadFn)bmFile[2])(file, h + 0x80, 8);
        // the original copies each header dword onto itself (a byte swap that is a no-op here)
        u32 magic = ((u32)h[0] << 24) | ((u32)h[1] << 16) | ((u32)h[2] << 8) | h[3];
        if (magic == 0x424d2020) {
            memset(h + 0x8c, 0, 4);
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
s32 __cdecl ImgBm_GetFrame(void *handle, InsaneBitmap *bm, u32 *palette)
{
    u8 *h = bmState(handle);
    InsaneBitmap *work = 0;
    u32 frames = (u32)RdS32(h, 0x8c);
    if (frames > (u32)RdS32(h, 0x10))
        return -1;
    void *file = RdPtr(h, 0x88);
    memcpy(h + 0x8c, &(s32){(s32)frames + 1}, 4);
    if (frames != 0)
        ((BmReadFn)bmFile[2])(file, h + 0x80, 8);
    if (bm != 0) {
        s32 w = RdS32(h, 0x80);
        s32 ht = RdS32(h, 0x84);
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
            bmHost->Error(STR(RE_ADDR(0x00636B4C)));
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
RE_HOOK(0x00538902, ImgBm_GetFrame);
