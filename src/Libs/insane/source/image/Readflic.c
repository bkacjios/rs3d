// Libs/insane/source/image/Readflic.c (file name from the assert strings): ImgFlic image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

// Reader state (0x4a2 bytes with 4-byte pointers); the headers are as in the file, so the rest is not aligned.
typedef struct __attribute__((packed)) FlicState {
    s32 unk0;
    u8 header[0x80];      // +0x04
    u8 frameHeader[0x10]; // +0x84 size, type 0xf1fa, chunk count
    u8 chunkHeader[6];    // +0x94 size, type
    void *file;           // +0x9a
    s32 frames;           // +0x9e frames read
    u32 palette[256];     // +0xa2
} FlicState;


// ---- ImgFlic: Startup acquires the services, Shutdown releases them ----
RE_VAR(0x006C5408, LecShareHost *, ImgFlic_host);
RE_VAR_DEF(0x006C5408, 0x4, LecShareHost *, ImgFlic_host);
RE_VAR(0x006C540C, void *, ImgFlic_param);
RE_VAR_DEF(0x006C540C, 0x4, void *, ImgFlic_param);
RE_VAR(0x006C5400, MemoryVtbl *, flicMem);
RE_VAR_DEF(0x006C5400, 0x4, MemoryVtbl *, flicMem);
RE_VAR(0x006C5404, FilioVtbl *, g_flicFile);
RE_VAR_DEF(0x006C5404, 0x4, FilioVtbl *, g_flicFile);
// 0053a5d7
s32 __cdecl ImgFlic_Startup(void)
{
    RE_VIEW(void *, g_flicFile) = ImgFlic_host->Acquire(STR(RE_ADDR(0x006372AC)), ImgFlic_param);   // "FILE.io"
    RE_VIEW(void *, flicMem) = ImgFlic_host->Acquire(STR(RE_ADDR(0x006372B4)), ImgFlic_param);   // "MEMORY.workspace"
    
    if (RE_VIEW(void *, g_flicFile) == 0) {
        ImgFlic_host->Error(STR(RE_ADDR(0x006372C8)));
        return -1;
    }
    else if (RE_VIEW(void *, flicMem) == 0) {
        ImgFlic_host->Error(STR(RE_ADDR(0x006372F8)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x0053A5D7, ImgFlic_Startup);

// 0053a654
void __cdecl ImgFlic_Shutdown(void)
{
    ImgFlic_host->Release(RE_VIEW(void *, flicMem));
    ImgFlic_host->Release(RE_VIEW(void *, g_flicFile));
}
RE_HOOK(0x0053A654, ImgFlic_Shutdown);

// 0053aadf: frees the file handle (+0x9a) and the decoder state ("Readflic.c" line 349)
void __cdecl ImgFlic_Close(void **handle)
{
    void *h = *handle;
    if (h != 0) {
        ((FreeFn)RE_VIEW(void**, g_flicFile)[1])(((FlicState *)h)->file);
        if (h != 0)
            ((MemFreeFn)RE_VIEW(void**, flicMem)[1])(h, STR(RE_ADDR(0x006374B8)), 349);
        *handle = 0;
    }
}
RE_HOOK(0x0053AADF, ImgFlic_Close);


RE_FUNC(0x0059EFB0, int, __cdecl, Crt_Stricmp, (const char *a, const char *b));
typedef void *(__cdecl * FileOpenFn)(const char *name, const char *mode);
typedef s32(__cdecl * FileReadFn)(void *file, void *buf, s32 n);
typedef void(__cdecl * FileCloseFn)(void *file);

static inline s32 RdS32(const void *base, int off) { s32 v; memcpy(&v, (const u8 *)base + off, 4); return v; }

// 0053a749: ".flc" / ".fli", or (pass != 0) header word at +4 is 0xAF11 / 0xAF12.
s32 __cdecl ImgFlic_Accepts(const char *name, s32 pass)
{
    s32 len = (s32)strlen(name);
    if (len > 4 && Crt_Stricmp(name + (len - 4), STR(RE_ADDR(0x006373D4))) == 0)
        return 1;
    if (len > 4 && Crt_Stricmp(name + (len - 4), STR(RE_ADDR(0x006373DC))) == 0)
        return 1;
    if (pass != 0) {
        void **file = RE_VIEW(void**, g_flicFile);
        void *f = ((FileOpenFn)file[0])(name, STR(RE_ADDR(0x006373E4)));
        if (f) {
            u8 header[0x80];
            ((FileReadFn)file[2])(f, header, 0x80);
            ((FileCloseFn)file[1])(f);
            s16 magic;
            memcpy(&magic, header + 4, 2);
            if (magic == -0x50ef || magic == -0x50ee)
                return 1;
        }
    }
    return 0;
}
RE_HOOK(0x0053A749, ImgFlic_Accepts);

// 0053ab3a: READANIM slot 3
s32 __cdecl ImgFlic_GetInfo(void *handle, u32 *width, u32 *height, u32 *rate, u32 *pixelKind, u32 *extra)
{
    const u8 *h = (const u8 *)handle;
    if (!handle)
        return -0x69;
    if (width)
        *width = *(const s16 *)(h + 0xc);
    if (height)
        *height = *(const s16 *)(h + 0xe);
    if (extra)
        *extra = (u32)(s32)*(const s16 *)(h + 10);
    if (rate)
        *rate = (u32)(RdS32(h, 0x14) * 1000);
    if (pixelKind)
        *pixelKind = 0;
    return 0;
}
RE_HOOK(0x0053AB3A, ImgFlic_GetInfo);


void __cdecl ImgFlic_DeltaFlc(void *flic, InsaneBitmap *bm);

// ---- Chunk decoders (FLI/FLC) -------------------------------------------------------------------
// `flic` is the reader state: +0xc width (s16), +0xe height (s16), +0x94 size of the current chunk,
// +0x9a the file. `bm` is the destination 8 bit InsaneBitmap (bits, width at +4, height at +8).
RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_Clear, (InsaneBitmap *bm, u8 value));

static inline s32 FlicGetc(void *file) { return ((s32(__cdecl *)(void *))((void **)g_flicFile)[0x2c / 4])(file); }
static inline s16 FlicS16(const u8 *flic, int off) { s16 v; memcpy(&v, flic + off, 2); return v; }
static inline s32 FlicS32(const u8 *flic, int off) { s32 v; memcpy(&v, flic + off, 4); return v; }

// 0053b75c: chunk 13 BLACK: skip the body, clear the bitmap.
void __cdecl ImgFlic_Black(void *flic, InsaneBitmap *bm)
{
    g_flicFile->Seek(((FlicState *)flic)->file, FlicS32(flic, 0x94) - 6, 1);
    Bitmap_Clear(bm, 0);
}
RE_HOOK(0x0053B75C, ImgFlic_Black);

// 0053b9c6: chunk 16 FLI_COPY: uncompressed rows, cropped to the bitmap.
void __cdecl ImgFlic_Copy(void *flic, InsaneBitmap *bm)
{
    u8 *p = bm->bits;
    void *file = ((FlicState *)flic)->file;
    s32 fw = FlicS16(flic, 0xc);
    for (u32 row = 0; (s32)row < FlicS16(flic, 0xe); row++) {
        if (row < (u32)bm->height) {
            if ((u32)bm->width < (u32)fw) {
                g_flicFile->Read(file, p, bm->width);
                g_flicFile->Seek(file, fw - bm->width, 1);
            } else {
                g_flicFile->Read(file, p, fw);
            }
        } else {
            g_flicFile->Seek(file, fw, 1);
        }
        p += bm->width;
    }
}
RE_HOOK(0x0053B9C6, ImgFlic_Copy);

// 0053ae77: chunk 4 COLOR_256: packets of (skip, count, RGB bytes).
void __cdecl ImgFlic_ReadColor256(void *flic, u32 *palette)
{
    u8 rgb[768];
    void *file = ((FlicState *)flic)->file;
    s32 packets = 0;
    g_flicFile->Read(file, &packets, 2);
    packets = (s16)packets;
    s32 idx = 0;
    while (packets != 0) {
        packets--;
        idx += FlicGetc(file) & 0xff;
        u32 n = (u32)FlicGetc(file) & 0xff;
        if (n == 0)
            n = 0x100;
        g_flicFile->Read(file, rgb, (s32)(n * 3));
        for (s32 i = 0; i < (s32)n; i++)
            palette[i + idx] = rgb[i * 3] | (rgb[i * 3 + 1] << 8) | ((u32)rgb[i * 3 + 2] << 16) | 0xff000000u;
        idx += (s32)n;
    }
}
RE_HOOK(0x0053AE77, ImgFlic_ReadColor256);

// 0053afa4: chunk 11 COLOR_64: the same with 6 bit components.
void __cdecl ImgFlic_ReadColor64(void *flic, u32 *palette)
{
    u8 rgb[768];
    void *file = ((FlicState *)flic)->file;
    s32 packets = 0;
    g_flicFile->Read(file, &packets, 2);
    packets = (s16)packets;
    s32 idx = 0;
    while (packets != 0) {
        packets--;
        idx += FlicGetc(file) & 0xff;
        u32 n = (u32)FlicGetc(file) & 0xff;
        if (n == 0)
            n = 0x100;
        g_flicFile->Read(file, rgb, (s32)(n * 3));
        for (s32 i = 0; i < (s32)n; i++)
            palette[i + idx] = ((rgb[i * 3] & 0x3f) << 2) | ((rgb[i * 3 + 1] & 0x3f) << 10)
                               | ((u32)(rgb[i * 3 + 2] & 0x3f) << 18) | 0xff000000u;
        idx += (s32)n;
    }
}
RE_HOOK(0x0053AFA4, ImgFlic_ReadColor64);

// 0053b794: chunk 15 BYTE_RUN: per row one (ignored) packet count byte, then runs of
// n < 0: -n literal bytes; n >= 0: one byte repeated n times. Output is cropped to the bitmap width;
// rows beyond the bitmap height are skipped.
void __cdecl ImgFlic_ByteRun(void *flic, InsaneBitmap *bm)
{
    void *file = ((FlicState *)flic)->file;
    u8 *p = bm->bits;
    s32 fw = FlicS16(flic, 0xc);
    for (u32 row = 0; (s32)row < FlicS16(flic, 0xe); row++) {
        u8 *rowStart = p;
        g_flicFile->Seek(file, 1, 1);
        u32 x = 0;
        while ((s32)x < fw) {
            s8 n = (s8)FlicGetc(file);
            if (n < 0) {
                if (row < (u32)bm->height) {
                    if ((u32)bm->width < x - (s32)n) {
                        while (n != 0) {
                            n++;
                            u8 v = (u8)FlicGetc(file);
                            x++;
                            if (x <= (u32)bm->width)
                                *p++ = v;
                        }
                    } else {
                        g_flicFile->Read(file, p, -(s32)n);
                        p += -(s32)n;
                        x += -(s32)n;
                    }
                } else {
                    g_flicFile->Seek(file, -(s32)n, 1);
                    x += -(s32)n;
                }
            } else {
                u8 v = (u8)FlicGetc(file);
                if (row < (u32)bm->height) {
                    if ((u32)bm->width < x + (s32)n) {
                        while (n != 0) {
                            n--;
                            x++;
                            if (x <= (u32)bm->width)
                                *p++ = v;
                        }
                    } else {
                        x += (s32)n;
                        for (; n != 0; n--)
                            *p++ = v;
                    }
                } else {
                    x += (s32)n;
                }
            }
        }
        p = rowStart + bm->width;
    }
}
RE_HOOK(0x0053B794, ImgFlic_ByteRun);

// 0053b4b4: chunk 12 DELTA_FLI (byte oriented line compression). Header: first line, line count;
// per line a packet count, then packets (skip, n): n >= 0 copies n literal bytes, n < 0 repeats one
// byte -n times. Output is cropped to the bitmap; the clipped repeat loop stops at the first pixel
// beyond the width (kept).
void __cdecl ImgFlic_DeltaFli(void *flic, InsaneBitmap *bm)
{
    void *file = ((FlicState *)flic)->file;
    s32 y = 0, lines = 0;
    g_flicFile->Read(file, &y, 2);
    y = (s16)y;
    g_flicFile->Read(file, &lines, 2);
    lines = (s16)lines;
    u8 *p = bm->bits + y * bm->width;
    while (lines != 0) {
        u8 *rowStart = p;
        u32 x = 0;
        lines--;
        s8 packets = (s8)FlicGetc(file);
        while (packets-- != 0) {
            u8 skip = (u8)FlicGetc(file);
            s8 n = (s8)FlicGetc(file);
            x += skip;
            p += skip;
            if (n < 0) {
                u8 v = (u8)FlicGetc(file);
                if ((u32)y < (u32)bm->height) {
                    if ((u32)bm->width < x - (s32)n) {
                        for (;;) {
                            bool more = n != 0;
                            n++;
                            if (!more)
                                break;
                            x++;
                            if (x > (u32)bm->width)
                                break;
                            *p++ = v;
                        }
                    } else {
                        x -= (s32)n;
                        for (; n != 0; n++)
                            *p++ = v;
                    }
                }
            } else if ((u32)y < (u32)bm->height) {
                if ((u32)bm->width < x + (s32)n) {
                    while (n != 0) {
                        n--;
                        u8 v = (u8)FlicGetc(file);
                        x++;
                        if (x <= (u32)bm->width)
                            *p++ = v;
                    }
                } else {
                    g_flicFile->Read(file, p, (s32)n);
                    p += n;
                    x += (s32)n;
                }
            } else {
                g_flicFile->Seek(file, (s32)n, 1);
            }
        }
        p = rowStart + bm->width;
        y++;
    }
}
RE_HOOK(0x0053B4B4, ImgFlic_DeltaFli);

// 0053b0ea: chunk 7 DELTA_FLC (word oriented line compression, "SS2"). Per line: opcode words (top two
// bits 0 = packet count, 1 = illegal, 2 = value for the last byte of an odd width line, 3 = skip -n lines),
// then packets (skip, n): n >= 0 copies n words, n < 0 repeats one word -n times. Output is cropped
// to the bitmap.
void __cdecl ImgFlic_DeltaFlc(void *flic, InsaneBitmap *bm)
{
    void *file = ((FlicState *)flic)->file;
    u8 *p = bm->bits;
    s32 lines = 0;
    g_flicFile->Read(file, &lines, 2);
    lines = (s16)lines;
    u32 y = 0;
    while (lines-- != 0) {
        s32 lastByte = -1;
        s32 packets = -1;
        while (packets < 0) {
            s32 w = 0;
            g_flicFile->Read(file, &w, 2);
            w = (s16)w;
            switch ((u32)(w & 0xc000) >> 14) {
            case 0: packets = w; break;
            case 1: ImgFlic_host->Error(STR(RE_ADDR(0x00637500))); return;
            case 2: lastByte = w & 0xff; break;
            case 3:
                y -= (u32)w;
                p += ((u32)(-w) & 0xffff) * (u32)bm->width;
                break;
            }
        }
        u8 *rowStart = p;
        u32 x = 0;
        while (packets-- != 0) {
            u8 skip = (u8)FlicGetc(file);
            s8 n = (s8)FlicGetc(file);
            x += skip;
            p += skip;
            if (n < 0) {
                u8 pair[2];
                g_flicFile->Read(file, pair, 2);
                if (y < (u32)bm->height) {
                    if (x - (s32)n - (s32)n > (u32)bm->width) {
                        for (;;) {
                            bool more = n != 0;
                            n++;
                            if (!more)
                                break;
                            x++;
                            if (x > (u32)bm->width)
                                break;
                            *p++ = pair[0];
                            x++;
                            if (x > (u32)bm->width)
                                break;
                            *p++ = pair[1];
                        }
                    } else {
                        x += -(s32)n - (s32)n;
                        for (;;) {
                            bool more = n != 0;
                            n++;
                            if (!more)
                                break;
                            *p++ = pair[0];
                            *p++ = pair[1];
                        }
                    }
                }
            } else if (y < (u32)bm->height) {
                if (x + (s32)n + (s32)n > (u32)bm->width) {
                    for (;;) {
                        bool more = n != 0;
                        n--;
                        if (!more)
                            break;
                        u8 pair[2];
                        g_flicFile->Read(file, pair, 2);
                        x++;
                        if (x <= (u32)bm->width)
                            *p++ = pair[0];
                        x++;
                        if (x <= (u32)bm->width)
                            *p++ = pair[1];
                    }
                } else {
                    g_flicFile->Read(file, p, (s32)n + (s32)n);
                    p += n + n;
                    x += n + n;
                }
            } else {
                g_flicFile->Seek(file, (s32)n << 1, 1);
            }
        }
        if (lastByte >= 0 && (u32)FlicS16(flic, 0xc) <= (u32)bm->width)
            rowStart[FlicS16(flic, 0xc) - 1] = (u8)lastByte;
        p = rowStart + bm->width;
        y++;
    }
}
RE_HOOK(0x0053B0EA, ImgFlic_DeltaFlc);

// ---- Open / ReadFrame ---------------------------------------------------------------------------------
// Reader state (0x4a2 bytes): +4 the 128 byte file header, +8 magic (0xaf11 FLI, 0xaf12 FLC), +0xa frame
// count, +0xc/+0xe size, +0x54 offset of the first frame (FLC), +0x84 current frame header (size, type
// 0xf1fa, chunk count), +0x94 current chunk header (size, type), +0x9a file, +0x9e frames read, +0xa2 the
// 256 entry palette.

// 0053a82f: -0x66 not a FLIC, -0x67 cannot open, -0x65 no memory
s32 __cdecl fle_flic_Open(void **handle, const char *name)
{
    s32 r = 0;
    FlicState *h = flicMem->Alloc(sizeof(FlicState), STR(RE_ADDR(0x006373E8)), 0x106);
    if (h == 0) {
        ImgFlic_host->Error(STR(RE_ADDR(0x0063748C)));
        return -0x65;
    }
    void *file = g_flicFile->Open(name, STR(RE_ADDR(0x00637410)));
    h->file = file;
    if (file != 0) {
        g_flicFile->Seek(file, 0, 2);
        g_flicFile->Tell(file);   // file size, unused
        g_flicFile->Seek(file, 0, 0);
        g_flicFile->Read(file, h->header, 0x80);
        h->frames = 0;
        // the original also copies each header field onto itself (a byte swap that is a no-op here)
        s16 magic = FlicS16((u8 *)h, 8);
        if (magic == (s16)0xaf12) {
            g_flicFile->Seek(file, FlicS32((u8 *)h, 0x54), 0);
            *handle = h;
            return 0;
        }
        if (magic == (s16)0xaf11) {
            memcpy((u8 *)h + 0xc, &(s16){0x140}, 2);
            memcpy((u8 *)h + 0xe, &(s16){0xc8}, 2);
            *handle = h;
            return 0;
        }
        r = -0x66;
        ImgFlic_host->Error(STR(RE_ADDR(0x00637414)));
        g_flicFile->Close(file);
    } else {
        r = -0x67;
        ImgFlic_host->Error(STR(RE_ADDR(0x00637440)), name);
    }
    flicMem->Free(h, STR(RE_ADDR(0x00637464)), 0x148);
    return r;
}
RE_HOOK(0x0053A82F, fle_flic_Open);

// 0053abaa: decodes the next frame onto bm (the first call clears it first) and copies the palette to
// palette. -1 after the last frame, -0x6a on a bad frame header.
s32 __cdecl ImgFlic_ReadFrame(void *handle, InsaneBitmap *bm, u32 *palette)
{
    FlicState *st = handle;
    u8 *h = handle;
    s32 done = st->frames;
    if (done >= FlicS16(h, 0xa))
        return -1;
    if (done == 0 && bm != 0)
        Bitmap_Clear(bm, 0);
    st->frames = done + 1;
    void *file = st->file;
    g_flicFile->Read(file, h + 0x84, 0x10);
    s32 frameSize = FlicS32(h, 0x84) - 0x10;
    s32 frameStart = g_flicFile->Tell(file);
    if (FlicS16(h, 0x88) != (s16)0xf1fa) {
        ImgFlic_host->Error(STR(RE_ADDR(0x006374E0)), FlicS16(h, 0x88), g_flicFile->Tell(file));
        return -0x6a;
    }
    s32 chunks = FlicS16(h, 0x8a);
    while (chunks-- != 0) {
        g_flicFile->Read(file, h + 0x94, 6);
        s32 bodySize = FlicS32(h, 0x94) - 6;
        s32 bodyStart = g_flicFile->Tell(file);
        switch (FlicS16(h, 0x98)) {
        case 4: ImgFlic_ReadColor256(h, (u32 *)(h + __builtin_offsetof(FlicState, palette))); break;
        case 7:
            if (bm != 0)
                ImgFlic_DeltaFlc(h, bm);
            break;
        case 11: ImgFlic_ReadColor64(h, (u32 *)(h + __builtin_offsetof(FlicState, palette))); break;
        case 12:
            if (bm != 0)
                ImgFlic_DeltaFli(h, bm);
            break;
        case 13:
            if (bm != 0)
                ImgFlic_Black(h, bm);
            break;
        case 15:
            if (bm != 0)
                ImgFlic_ByteRun(h, bm);
            break;
        case 16:
            if (bm != 0)
                ImgFlic_Copy(h, bm);
            break;
        default: break;
        }
        g_flicFile->Seek(file, bodyStart + bodySize, 0);
    }
    g_flicFile->Seek(file, frameStart + frameSize, 0);
    if (palette != 0)
        memcpy(palette, st->palette, 0x400);
    return 0;
}
RE_HOOK(0x0053ABAA, ImgFlic_ReadFrame);

// 0053baaf: open, decode one frame, close
s32 __cdecl ImgFlic_ReadImage(InsaneBitmap *bm, u32 *palette, char *name)
{
    void *h;
    s32 r = fle_flic_Open(&h, name);
    if (r == 0) {
        r = ImgFlic_ReadFrame(h, bm, palette);
        ImgFlic_Close(&h);
    }
    return r;
}
RE_HOOK(0x0053BAAF, ImgFlic_ReadImage);

RE_VAR_DATA(0x00637218, 0x10, void *[4], g_imgFlicModule,
{
    (void*)ImgFlic_Register, (void*)ImgFlic_Unregister, (void*)ImgFlic_Startup, (void*)ImgFlic_Shutdown,
});

RE_VAR_DATA(0x00637228, 0x1c, void *[7], g_imgFlicTable,
{
    (void*)ImgFlic_Describe, (void*)fle_flic_Open, (void*)ImgFlic_Close, (void*)ImgFlic_GetInfo,
    (void*)ImgFlic_ReadFrame, (void*)ImgFlic_ReadImage, (void*)ImgFlic_Accepts,
});
