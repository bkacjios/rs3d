// Libs/insane/source/image/Readpcx.c (file name from the assert strings): ImgPcx image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

// Decoder state (0x21c bytes with 4-byte pointers)
typedef struct PcxState {
    u8 header[0x80];
    void *file;           // +0x80
    s32 frames;           // +0x84 frames read
    s32 chain;            // +0x88 ImgAuto_CountChain()
    char name[200];
    char nextName[200];   // scratch: name of the next file of the chain
} PcxState;

s32 __cdecl img_readpcx_Open(void **handle, const char *name);
s32 __cdecl img_readpcx_GetFrame(void *handle, u8 *pixels, u32 *palette);

// ---- ImgPcx: Startup acquires the services, Shutdown releases them ----
RE_VAR(0x006C53F4, LecShareHost *, ImgPcx_host);
RE_VAR_DEF(0x006C53F4, 0x4, LecShareHost *, ImgPcx_host);
RE_VAR(0x006C53F8, void *, ImgPcx_param);
RE_VAR_DEF(0x006C53F8, 0x4, void *, ImgPcx_param);
RE_VAR(0x006C53EC, MemoryVtbl *, g_pcxMem);
RE_VAR_DEF(0x006C53EC, 0x4, MemoryVtbl *, g_pcxMem);
RE_VAR(0x006C53F0, FilioVtbl *, g_pcxFilio);
RE_VAR_DEF(0x006C53F0, 0x4, FilioVtbl *, g_pcxFilio);
// 00539de7
s32 __cdecl ImgPcx_Startup(void)
{
    RE_VIEW(void *, g_pcxMem) = ImgPcx_host->Acquire(STR(RE_ADDR(0x00636F7C)), ImgPcx_param);   // "MEMORY.workspace"
    RE_VIEW(void *, g_pcxFilio) = ImgPcx_host->Acquire(STR(RE_ADDR(0x00636F90)), ImgPcx_param);   // "FILE.io"
    
    if (RE_VIEW(void *, g_pcxMem) == 0) {
        ImgPcx_host->Error(STR(RE_ADDR(0x00636F98)));
        return -1;
    }
    else if (RE_VIEW(void *, g_pcxFilio) == 0) {
        ImgPcx_host->Error(STR(RE_ADDR(0x00636FCC)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x00539DE7, ImgPcx_Startup);

// 00539e64
void __cdecl ImgPcx_Shutdown(void)
{
    ImgPcx_host->Release(RE_VIEW(void *, g_pcxMem));
    ImgPcx_host->Release(RE_VIEW(void *, g_pcxFilio));
}
RE_HOOK(0x00539E64, ImgPcx_Shutdown);

// 0053a156: frees the file handle (+0x80) and the decoder state ("Readpcx.c" line 280)
void __cdecl ImgPcx_Close(void **handle)
{
    if (handle != 0 && *handle != 0) {
        if (((PcxState *)*handle)->file != 0)
            ((FreeFn)RE_VIEW(void**, g_pcxFilio)[1])(((PcxState *)*handle)->file);
        if (*handle != 0)
            ((MemFreeFn)RE_VIEW(void**, g_pcxMem)[1])(*handle, STR(RE_ADDR(0x00637168)), 280);
        *handle = 0;
    }
}
RE_HOOK(0x0053A156, ImgPcx_Close);

// 0053a51c: open, convert one frame, close
s32 __cdecl ImgPcx_ReadImage(u8 *pixels, u32 *palette, char *name)
{
    void *h;
    s32 r = img_readpcx_Open(&h, name);
    if (r == 0) {
        r = img_readpcx_GetFrame(h, pixels, palette);
        ImgPcx_Close(&h);
    }
    return r;
}
RE_HOOK(0x0053A51C, ImgPcx_ReadImage);


RE_FUNC(0x0059EFB0, int, __cdecl, Crt_Stricmp, (const char *a, const char *b));
typedef void *(__cdecl * FileOpenFn)(const char *name, const char *mode);
typedef s32(__cdecl * FileReadFn)(void *file, void *buf, s32 n);
typedef void(__cdecl * FileCloseFn)(void *file);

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
        *extra = (u32)((const PcxState *)handle)->chain;
    if (rate)
        *rate = 100000;
    if (pixelKind)
        *pixelKind = 0;
    return 0;
}
RE_HOOK(0x0053A1C2, ImgPcx_GetInfo);


// ---- Open / GetFrame --------------------------------------------------------------------------------
RE_FUNC(0x0053CEC0, s32, __cdecl, ImgAuto_CountChain, (void *fileSvc, const char *name));
RE_FUNC(0x0053CF6F, s32, __cdecl, ImgAuto_ChainName, (char *dst, const char *src, s32 n));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
RE_FUNC(0x005307C0, void, __cdecl, Bitmap_CopyRows,
        (u8 *dst, u8 *src, s32 dstX, s32 dstY, s32 srcX, s32 srcY, u32 bytes, s32 rows, s32 dstPitch, s32 srcPitch));

// 00539ffb: state 0x21c bytes: +0 the 0x80 byte PCX header (first byte 0x0a), +0x80 file, +0x84 frames
// read, +0x88 ImgAuto_CountChain(), +0x8c name, +0x154 scratch name.
s32 __cdecl img_readpcx_Open(void **handle, const char *name)
{
    PcxState *h = g_pcxMem->Alloc(sizeof(PcxState), STR(RE_ADDR(0x006370C0)), 0xe9);
    if (h == 0) {
        ImgPcx_host->Error(STR(RE_ADDR(0x0063713C)));
        return -1;
    }
    void *file = ((void *(__cdecl *)(const char *, const char *))g_pcxFilio->Open)(name, STR(RE_ADDR(0x006370E8)));
    h->file = file;
    s32 r;
    if (file == 0) {
        r = -0x67;
    } else {
        g_pcxFilio->Read(file, h->header, 0x80);
        if (h->header[0] == 0x0a) {
            h->frames = 0;
            h->chain = ImgAuto_CountChain(g_pcxFilio, name);
            Crt_Strcpy(h->name, name);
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
RE_HOOK(0x00539FFB, img_readpcx_Open);

// 0053a23b: the first call decodes the whole image (RLE, 8 bit, followed by a 256 entry RGB palette
// after a marker byte) into `pixels` (an InsaneBitmap), cropped to its size. Later calls read the
// next file of the sequence.
s32 __cdecl img_readpcx_GetFrame(void *handle, u8 *pixels, u32 *palette)
{
    PcxState *st = handle;
    const u8 *h = st->header;
    s32 frames = st->frames;
    st->frames = frames + 1;
    if (frames != 0) {
        ImgAuto_ChainName(st->nextName, st->name, frames);
        Crt_Strcpy(st->name, st->nextName);
        return ImgPcx_ReadImage(pixels, palette, st->nextName);
    }
    void *file = st->file;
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
RE_HOOK(0x0053A23B, img_readpcx_GetFrame);

RE_VAR_DATA(0x00636EF0, 0x10, void *[4], g_imgPcxModule,
{
    (void*)ImgPcx_Register, (void*)ImgPcx_Unregister, (void*)ImgPcx_Startup, (void*)ImgPcx_Shutdown,
});

RE_VAR_DATA(0x00636F00, 0x1c, void *[7], g_imgPcxTable,
{
    (void*)ImgPcx_Describe, (void*)img_readpcx_Open, (void*)ImgPcx_Close, (void*)ImgPcx_GetInfo, (void*)img_readpcx_GetFrame,
    (void*)ImgPcx_ReadImage, (void*)ImgPcx_Accepts,
});
