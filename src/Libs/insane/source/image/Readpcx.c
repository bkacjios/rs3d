// Libs/insane/source/image/Readpcx.c (file name from the assert strings): ImgPcx image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

s32 __cdecl ImgPcx_Open(void **handle, const char *name);
s32 __cdecl ImgPcx_GetFrame(void *handle, u8 *pixels, u32 *palette);

// ---- ImgPcx: Startup acquires the services, Shutdown releases them ----
#define ImgPcx_host RE_GLOBAL(0x006C53F4, LecShareHost *)
#define ImgPcx_param RE_GLOBAL(0x006C53F8, void *)
// 00539de7
s32 __cdecl ImgPcx_Startup(void)
{
    RE_GLOBAL(0x006C53EC, void *) = ImgPcx_host->Acquire(STR(RE_ADDR(0x00636F7C)), ImgPcx_param);   // "MEMORY.workspace"
    RE_GLOBAL(0x006C53F0, void *) = ImgPcx_host->Acquire(STR(RE_ADDR(0x00636F90)), ImgPcx_param);   // "FILE.io"
    
    if (RE_GLOBAL(0x006C53EC, void *) == 0) {
        ImgPcx_host->Error(STR(RE_ADDR(0x00636F98)));
        return -1;
    }
    else if (RE_GLOBAL(0x006C53F0, void *) == 0) {
        ImgPcx_host->Error(STR(RE_ADDR(0x00636FCC)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x00539DE7, ImgPcx_Startup);

// 00539e64
void __cdecl ImgPcx_Shutdown(void)
{
    ImgPcx_host->Release(RE_GLOBAL(0x006C53EC, void *));
    ImgPcx_host->Release(RE_GLOBAL(0x006C53F0, void *));
}
RE_HOOK(0x00539E64, ImgPcx_Shutdown);

// 0053a156: frees the file handle (+0x80) and the decoder state ("Readpcx.c" line 280)
void __cdecl ImgPcx_Close(void **handle)
{
    if (handle != 0 && *handle != 0) {
        if (RdPtr(*handle, 0x80) != 0)
            ((FreeFn)RE_GLOBAL(0x006C53F0, void **)[1])(RdPtr(*handle, 0x80));
        if (*handle != 0)
            ((MemFreeFn)RE_GLOBAL(0x006C53EC, void **)[1])(*handle, STR(RE_ADDR(0x00637168)), 280);
        *handle = 0;
    }
}
RE_HOOK(0x0053A156, ImgPcx_Close);

// 0053a51c: open, convert one frame, close
s32 __cdecl ImgPcx_ReadImage(u8 *pixels, u32 *palette, char *name)
{
    void *h;
    s32 r = ImgPcx_Open(&h, name);
    if (r == 0) {
        r = ImgPcx_GetFrame(h, pixels, palette);
        ImgPcx_Close(&h);
    }
    return r;
}
RE_HOOK(0x0053A51C, ImgPcx_ReadImage);


RE_FUNC(0x0059EFB0, int, __cdecl, Crt_Stricmp, (const char *a, const char *b));
typedef void *(__cdecl * FileOpenFn)(const char *name, const char *mode);
typedef s32(__cdecl * FileReadFn)(void *file, void *buf, s32 n);
typedef void(__cdecl * FileCloseFn)(void *file);

static inline s32 RdS32(const void *base, int off) { s32 v; memcpy(&v, (const u8 *)base + off, 4); return v; }
// 0053a1c2: READANIM slot 3
s32 __cdecl ImgPcx_GetInfo(void *handle, u32 *width, u32 *height, u32 *rate, u32 *pixelKind, u32 *extra)
{
    const u8 *h = (const u8 *)handle;
    if (!handle)
        return -0x69;
    if (width)
        *width = (u32)(*(const s16 *)(h + 8) + 1);
    if (height)
        *height = (u32)(*(const s16 *)(h + 10) + 1);
    if (extra)
        *extra = (u32)RdS32(h, 0x88);
    if (rate)
        *rate = 100000;
    if (pixelKind)
        *pixelKind = 0;
    return 0;
}
RE_HOOK(0x0053A1C2, ImgPcx_GetInfo);


// ---- Open / GetFrame --------------------------------------------------------------------------------
#define g_pcxMem RE_GLOBAL(0x006C53EC, MemoryVtbl *)
#define g_pcxFilio RE_GLOBAL(0x006C53F0, FilioVtbl *)
RE_FUNC(0x0053CEC0, s32, __cdecl, ImgAuto_CountChain, (void *fileSvc, const char *name));
RE_FUNC(0x0053CF6F, s32, __cdecl, ImgAuto_ChainName, (char *dst, const char *src, s32 n));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
RE_FUNC(0x005307C0, void, __cdecl, Bitmap_CopyRows,
        (u8 *dst, u8 *src, s32 dstX, s32 dstY, s32 srcX, s32 srcY, u32 bytes, s32 rows, s32 dstPitch, s32 srcPitch));

// 00539ffb: state 0x21c bytes: +0 the 0x80 byte PCX header (first byte 0x0a), +0x80 file, +0x84 frames
// read, +0x88 ImgAuto_CountChain(), +0x8c name, +0x154 scratch name.
s32 __cdecl ImgPcx_Open(void **handle, const char *name)
{
    u8 *h = g_pcxMem->Alloc(0x21c, STR(RE_ADDR(0x006370C0)), 0xe9);
    if (h == 0) {
        ImgPcx_host->Error(STR(RE_ADDR(0x0063713C)));
        return -1;
    }
    void *file = ((void *(__cdecl *)(const char *, const char *))g_pcxFilio->Open)(name, STR(RE_ADDR(0x006370E8)));
    memcpy(h + 0x80, &file, sizeof file);
    s32 r;
    if (file == 0) {
        r = -0x67;
    } else {
        g_pcxFilio->Read(file, h, 0x80);
        if (h[0] == 0x0a) {
            s32 zero = 0;
            memcpy(h + 0x84, &zero, 4);
            s32 chain = ImgAuto_CountChain(g_pcxFilio, name);
            memcpy(h + 0x88, &chain, 4);
            Crt_Strcpy((char *)h + 0x8c, name);
            *handle = h;
            return 0;
        }
        r = -0x66;
        ImgPcx_host->Error(STR(RE_ADDR(0x006370EC)), name);
        g_pcxFilio->Close(file);
    }
    g_pcxMem->Free(h, STR(RE_ADDR(0x00637114)), 0x101);
    return r;
}
RE_HOOK(0x00539FFB, ImgPcx_Open);

// 0053a23b: the first call decodes the whole image (RLE, 8 bit, followed by a 256 entry RGB palette
// after a marker byte) into `pixels` (an InsaneBitmap), cropped to its size. Later calls read the
// next file of the sequence.
s32 __cdecl ImgPcx_GetFrame(void *handle, u8 *pixels, u32 *palette)
{
    u8 *h = handle;
    s32 frames;
    memcpy(&frames, h + 0x84, 4);
    s32 inc = frames + 1;
    memcpy(h + 0x84, &inc, 4);
    if (frames != 0) {
        ImgAuto_ChainName((char *)h + 0x154, (char *)h + 0x8c, frames);
        Crt_Strcpy((char *)h + 0x8c, (char *)h + 0x154);
        return ImgPcx_ReadImage(pixels, palette, (char *)h + 0x154);
    }
    void *file = RdPtr(h, 0x80);
    u32 rowStep = (u32)((s16) * (u16 *)(h + 8) + 1);
    u32 rows = (u32)((s16) * (u16 *)(h + 10) + 1);
    u32 size = rowStep * rows;
    u8 *buf = g_pcxMem->Alloc(size, STR(RE_ADDR(0x00637190)), 0x157);
    if (buf == 0) {
        ImgPcx_host->Error(STR(RE_ADDR(0x006371E0)));
        return -0x65;
    }
    typedef s32(__cdecl * GetcFn)(void *);
    GetcFn getc_ = (GetcFn)((void **)g_pcxFilio)[0x2c / 4];
    u8 *p = buf;
    while (p < buf + size) {
        u8 b = (u8)getc_(file);
        if ((b & 0xc0) == 0xc0) {
            u8 v = (u8)getc_(file);
            for (u8 n = b & 0x3f; n != 0; n--)
                *p++ = v;
        } else {
            *p++ = b;
        }
    }
    if (pixels != 0) {
        InsaneBitmap *bm = (InsaneBitmap *)pixels;
        if ((u32)bm->height <= rows)
            rows = (u32)bm->height;
        u32 bytes = rowStep < (u32)bm->width ? rowStep : (u32)bm->width;
        Bitmap_CopyRows(bm->bits, buf, 0, 0, 0, 0, bytes, (s32)rows, bm->width, (s32)rowStep);
    }
    if (buf != 0)
        g_pcxMem->Free(buf, STR(RE_ADDR(0x006371B8)), 0x171);
    getc_(file);
    if (palette == 0) {
        g_pcxFilio->Seek(file, 0x300, 1);
    } else {
        for (s32 i = 0; i < 0x100; i++) {
            g_pcxFilio->Read(file, &palette[i], 3);
            palette[i] = (palette[i] & 0xffffff) | 0xff000000u;
        }
    }
    return 0;
}
RE_HOOK(0x0053A23B, ImgPcx_GetFrame);
