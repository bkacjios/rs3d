// Libs/insane/source/image/Readilbm.c (file name from the assert strings): ImgIlbm image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

// Decoder state (0x1c0 bytes with 4-byte pointers)
typedef struct IlbmState {
    s32 unk0;
    u8 bmhd[0x14];        // +0x04
    u32 chunk[2];         // +0x18 current chunk: id, size
    void *file;           // +0x20
    u32 form;             // +0x24 'ILBM' or 'PBM '
    s32 frames;           // +0x28 frames read
    s32 chain;            // +0x2c ImgAuto_CountChain()
    char name[200];
    char nextName[200];   // scratch: name of the next file of the chain
} IlbmState;

s32 __cdecl img_readilbm_Open(void **handle, const char *name);
s32 __cdecl ImgIlbm_GetFrame(void *handle, InsaneBitmap *bm, u32 *palette);
s32 __cdecl ImgIlbm_ReadChunkHeader(void *file, u32 *chunk);
void __cdecl ImgIlbm_ReadBmhd(void *file, u8 *state);
void __cdecl ImgIlbm_ReadCmap(void *file, const s32 *bmhd, u8 *palette, s32 bytes);
void __cdecl ImgIlbm_ReadPbmRows(void *file, const u8 *bmhd, u8 *pixels, s32 w, s32 h);
void __cdecl ImgIlbm_ReadIlbmRows(void *file, const u8 *bmhd, u8 *pixels, s32 w, s32 h);
RE_FUNC(0x0053CEC0, s32, __cdecl, ImgAuto_CountChain, (void *fileSvc, const char *name));
RE_FUNC(0x0053CF6F, s32, __cdecl, ImgAuto_ChainName, (char *dst, const char *src, s32 n));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));

// ---- ImgIlbm: Startup acquires the services, Shutdown releases them ----
RE_VAR(0x006C5420, LecShareHost *, ImgIlbm_host);
RE_VAR_DEF(0x006C5420, 0x4, LecShareHost *, ImgIlbm_host);
RE_VAR(0x006C5BF8, void *, ImgIlbm_param);
RE_VAR_DEF(0x006C5BF8, 0x4, void *, ImgIlbm_param);
RE_VAR(0x006C5418, MemoryVtbl *, ilbmMem);
RE_VAR_DEF(0x006C5418, 0x4, MemoryVtbl *, ilbmMem);
RE_VAR(0x006C541C, FilioVtbl *, g_ilbmFile);
RE_VAR_DEF(0x006C541C, 0x4, FilioVtbl *, g_ilbmFile);
// 0053bb67
s32 __cdecl ImgIlbm_Startup(void)
{
    RE_VIEW(void *, ilbmMem) = ImgIlbm_host->Acquire(STR(RE_ADDR(0x006375C8)), ImgIlbm_param);   // "MEMORY.workspace"
    RE_VIEW(void *, g_ilbmFile) = ImgIlbm_host->Acquire(STR(RE_ADDR(0x006375DC)), ImgIlbm_param);   // "FILE.io"
    
    if (RE_VIEW(void *, ilbmMem) == 0) {
        ImgIlbm_host->Error(STR(RE_ADDR(0x006375E4)));
        return -1;
    }
    else if (RE_VIEW(void *, g_ilbmFile) == 0) {
        ImgIlbm_host->Error(STR(RE_ADDR(0x00637618)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x0053BB67, ImgIlbm_Startup);

// 0053bbe4
void __cdecl ImgIlbm_Shutdown(void)
{
    ImgIlbm_host->Release(RE_VIEW(void *, ilbmMem));
    ImgIlbm_host->Release(RE_VIEW(void *, g_ilbmFile));
}
RE_HOOK(0x0053BBE4, ImgIlbm_Shutdown);

// 0053c02e: frees the file handle (+0x20) and the decoder state ("Readilbm.c" line 319)
void __cdecl ImgIlbm_Close(void **handle)
{
    void *h = *handle;
    if (h != 0) {
        ((FreeFn)RE_VIEW(void**, g_ilbmFile)[1])(((IlbmState *)h)->file);
        if (h != 0)
            ((MemFreeFn)RE_VIEW(void**, ilbmMem)[1])(h, STR(RE_ADDR(0x006378D8)), 319);
        *handle = 0;
    }
}
RE_HOOK(0x0053C02E, ImgIlbm_Close);

// 0053c32a: open, convert one frame, close
s32 __cdecl ImgIlbm_ReadImage(InsaneBitmap *pixels, u32 *palette, char *name)
{
    void *h;
    s32 r = img_readilbm_Open(&h, name);
    if (r == 0) {
        r = ImgIlbm_GetFrame(h, pixels, palette);
        ImgIlbm_Close(&h);
    }
    return r;
}
RE_HOOK(0x0053C32A, ImgIlbm_ReadImage);


RE_FUNC(0x0059EFB0, int, __cdecl, Crt_Stricmp, (const char *a, const char *b));
typedef void *(__cdecl * FileOpenFn)(const char *name, const char *mode);
typedef s32(__cdecl * FileReadFn)(void *file, void *buf, s32 n);
typedef void(__cdecl * FileCloseFn)(void *file);

// 0053bccd: ".lbm", or (pass != 0) an IFF "FORM....ILBM" header.
s32 __cdecl ImgIlbm_Accepts(const char *name, s32 pass)
{
    s32 len = (s32)strlen(name);
    if (len > 4 && Crt_Stricmp(name + (len - 4), STR(RE_ADDR(0x006377D0))) == 0)
        return 1;
    if (pass != 0) {
        void **file = RE_VIEW(void**, g_ilbmFile);
        void *f = ((FileOpenFn)file[0])(name, STR(RE_ADDR(0x006377D8)));
        if (f) {
            u8 header[12];
            ((FileReadFn)file[2])(f, header, 12);
            ((FileCloseFn)file[1])(f);
            if (memcmp(header, STR(RE_ADDR(0x006377DC)), 4) == 0 && memcmp(header + 8, STR(RE_ADDR(0x006377E4)), 4) == 0)
                return 1;
        }
    }
    return 0;
}
RE_HOOK(0x0053BCCD, ImgIlbm_Accepts);

// 0053c086: READANIM slot 3
s32 __cdecl ImgIlbm_GetInfo(void *handle, u32 *width, u32 *height, u32 *rate, u32 *pixelKind, u32 *extra)
{
    const u8 *h = (const u8 *)handle;
    if (!handle)
        return -0x69;
    if (width)
        *width = *(const s16 *)(h + 4);
    if (height)
        *height = *(const s16 *)(h + 6);
    if (extra)
        *extra = (u32)((const IlbmState *)handle)->chain;
    if (rate)
        *rate = 100000;
    if (pixelKind)
        *pixelKind = 0;
    return 0;
}
RE_HOOK(0x0053C086, ImgIlbm_GetInfo);


// ---- IFF decoding helpers -------------------------------------------------------------------------
static inline s32 IlbmGetc(void *file) { return ((s32(__cdecl *)(void *))((void **)g_ilbmFile)[0x2c / 4])(file); }

// 0053c378: reads a chunk id and a size (both 32 bit big endian) into chunk[0], chunk[1].
// The return value is the last byte read (the original leaves it in eax).
s32 __cdecl ImgIlbm_ReadChunkHeader(void *file, u32 *chunk)
{
    u32 b0 = (u32)IlbmGetc(file), b1 = (u32)IlbmGetc(file), b2 = (u32)IlbmGetc(file), b3 = (u32)IlbmGetc(file);
    chunk[0] = b0 << 24 | b1 << 16 | b2 << 8 | b3;
    b0 = (u32)IlbmGetc(file);
    b1 = (u32)IlbmGetc(file);
    b2 = (u32)IlbmGetc(file);
    b3 = (u32)IlbmGetc(file);
    chunk[1] = b0 << 24 | b1 << 16 | b2 << 8 | b3;
    return (s32)b3;
}
RE_HOOK(0x0053C378, ImgIlbm_ReadChunkHeader);

// 0053c57d: ByteRun1 decompression of one row: reads packets until `count` (clamped to 0x74e) bytes
// were produced. Note the loop does not stop mid packet: a packet may write past `count`.
void __cdecl ImgIlbm_UnpackRow(void *file, s32 count, u8 *row)
{
    if (count > 0x74e)
        count = 0x74e;
    s32 done = 0;
    do {
        s32 n = IlbmGetc(file);
        if (n < 0x80) {
            n++;
            do {
                *row++ = (u8)IlbmGetc(file);
                done++;
                n--;
            } while (n != 0);
        } else {
            u8 v = (u8)IlbmGetc(file);
            n = 0x100 - n;
            bool more;
            do {
                *row++ = v;
                done++;
                more = n != 0;
                n--;
            } while (more);
        }
    } while (done < count);
}
RE_HOOK(0x0053C57D, ImgIlbm_UnpackRow);

// 0053c769: converts one row of bitplane data to chunky pixels. `planeCount` plane rows of
// rowBytes = ((width + 15) / 16) * 2 bytes follow each other; for every byte column and each of its
// 8 bits one output pixel is built from that bit of every plane (plane i = bit i). Writes
// rowBytes * 8 pixels.
void __cdecl ImgIlbm_PlanesToChunky(const u8 *planes, u8 *dst, s32 planeCount, s32 width)
{
    static const u8 bitMask[8] = {0x80, 0x40, 0x20, 0x10, 8, 4, 2, 1};
    s32 w = planeCount;
    s32 rowBytes = ((width + 15) >> 4) * 2;
    for (s32 col = 0; col < rowBytes; col++) {
        for (s32 bit = 0; bit < 8; bit++) {
            u8 acc = 0;
            u8 weight = 1;
            for (s32 x = 0; x < w; x++) {
                if (planes[col + rowBytes * x] & bitMask[bit])
                    acc = (u8)(acc + weight);
                weight = (u8)(weight << 1);
            }
            *dst++ = acc;
        }
    }
}
RE_HOOK(0x0053C769, ImgIlbm_PlanesToChunky);

// 0053c832: CMAP chunk to RGBA palette: `bmhd[1]` bytes are consumed, the first `bytes` of them
// stored (an alpha 0xff after every third byte), the rest skipped.
void __cdecl ImgIlbm_ReadCmap(void *file, const s32 *bmhd, u8 *palette, s32 bytes)
{
    for (s32 i = 0; i < bmhd[1]; i++) {
        if (i < bytes) {
            *palette++ = (u8)IlbmGetc(file);
            if (i % 3 == 2)
                *palette++ = 0xff;
        } else {
            IlbmGetc(file);
        }
    }
}
RE_HOOK(0x0053C832, ImgIlbm_ReadCmap);

// 0053c8b7: BMHD chunk (20 bytes); the 16 bit fields at 0, 2, 4, 6, 0xc, 0x10, 0x12 are byte swapped.
void __cdecl ImgIlbm_ReadBmhd(void *file, u8 *state)
{
    g_ilbmFile->Read(file, state, 0x14);
    static const u8 swapAt[] = {0, 2, 4, 6, 0xc, 0x10, 0x12};
    for (unsigned i = 0; i < sizeof swapAt; i++) {
        u8 t = state[swapAt[i]];
        state[swapAt[i]] = state[swapAt[i] + 1];
        state[swapAt[i] + 1] = t;
    }
}
RE_HOOK(0x0053C8B7, ImgIlbm_ReadBmhd);

#define g_ilbmRow RE_ARRAY(0x006C5428, u8)   // one decoded scanline
RE_FUNC(0x005506D0, void, __cdecl, Mem_Copy, (void *dst, const void *src, u32 n));

// 0053c42a: PBM (chunky) rows: reads bmhd height rows of bmhd width bytes (raw or ByteRun1) and
// copies the first min(bmhd width, w) bytes of each row that is inside h into pixels (pitch w).
void __cdecl ImgIlbm_ReadPbmRows(void *file, const u8 *bmhd, u8 *pixels, s32 w, s32 h)
{
    s16 bw = *(const s16 *)bmhd, bh = *(const s16 *)(bmhd + 2);
    if (bmhd[10] == 0) {
        for (s32 row = 0; row < bh; row++) {
            for (s32 x = 0; x < bw; x++)
                g_ilbmRow[x] = (u8)IlbmGetc(file);
            if (row < h)
                Mem_Copy(pixels + row * w, g_ilbmRow, bw < w ? (u32)bw : (u32)w);
        }
    } else if (bmhd[10] == 1) {
        for (s32 row = 0; row < bh; row++) {
            ImgIlbm_UnpackRow(file, bw, g_ilbmRow);
            if (row < h)
                Mem_Copy(pixels + row * w, g_ilbmRow, bw < w ? (u32)bw : (u32)w);
        }
    }
}
RE_HOOK(0x0053C42A, ImgIlbm_ReadPbmRows);

// 0053c64f: planar rows: each row is bmhd planes (+8) of ((w + 15) / 16) * 2 bytes, converted to
// chunky into pixels + w * row for rows inside h.
void __cdecl ImgIlbm_ReadIlbmRows(void *file, const u8 *bmhd, u8 *pixels, s32 w, s32 h)
{
    s32 rowBytes = ((w + 15) >> 4) * 2;
    bool packed = true;
    if (bmhd[10] == 0)
        packed = false;
    else if (bmhd[10] != 1)
        return;
    s16 bw = *(const s16 *)bmhd, bh = *(const s16 *)(bmhd + 2);
    for (s32 row = 0; row < bh; row++) {
        if (packed) {
            ImgIlbm_UnpackRow(file, rowBytes * bmhd[8], g_ilbmRow);
        } else {
            for (s32 i = 0; i < rowBytes * bmhd[8]; i++)
                g_ilbmRow[i] = (u8)IlbmGetc(file);
        }
        if (row < h)
            ImgIlbm_PlanesToChunky(g_ilbmRow, pixels + w * row, bmhd[8], w < bw ? w : bw);
    }
}
RE_HOOK(0x0053C64F, ImgIlbm_ReadIlbmRows);

// ---- Open / GetFrame ----------------------------------------------------------------------------------
// Decoder state (0x1c0 bytes): +4 BMHD (20 bytes), +0x18 current chunk (id, size), +0x20 file,
// +0x24 form type ('ILBM' or 'PBM '), +0x28 frames read, +0x2c chain count, +0x30 name, +0xf8 next name.
#define FOURCC(a, b, c, d) (((u32)(a) << 24) | ((u32)(b) << 16) | ((u32)(c) << 8) | (u32)(d))

// 0053bd92: -0x6a no BMHD chunk, -0x66 not an ILBM or PBM, -0x67 cannot open, -0x65 no memory
s32 __cdecl img_readilbm_Open(void **handle, const char *name)
{
    s32 r = 0;
    IlbmState *h = ilbmMem->Alloc(sizeof(IlbmState), STR(RE_ADDR(0x006377EC)), 0xf2);
    if (h == 0) {
        ImgIlbm_host->Error(STR(RE_ADDR(0x006378A8)));
        return -0x65;
    }
    void *file = g_ilbmFile->Open(name, STR(RE_ADDR(0x00637814)));
    h->file = file;
    if (file != 0) {
        g_ilbmFile->Seek(file, 0, 2);
        s32 size = g_ilbmFile->Tell(file);
        g_ilbmFile->Seek(file, 8, 0);
        u32 b0 = (u32)IlbmGetc(file), b1 = (u32)IlbmGetc(file), b2 = (u32)IlbmGetc(file), b3 = (u32)IlbmGetc(file);
        u32 form = b0 << 24 | b1 << 16 | b2 << 8 | b3;
        h->form = form;
        if (form == FOURCC('I', 'L', 'B', 'M') || form == FOURCC('P', 'B', 'M', ' ')) {
            for (;;) {
                ImgIlbm_ReadChunkHeader(file, h->chunk);
                if (h->chunk[0] == FOURCC('B', 'M', 'H', 'D')) {
                    ImgIlbm_ReadBmhd(file, h->bmhd);
                    h->frames = 0;
                    h->chain = ImgAuto_CountChain(g_ilbmFile, name);
                    Crt_Strcpy(h->name, name);
                    *handle = h;
                    return 0;
                }
                u32 skip = h->chunk[1];
                g_ilbmFile->Seek(file, (s32)skip, 1);
                if (skip & 1)
                    IlbmGetc(file);
                if (g_ilbmFile->Tell(file) >= size - 1)
                    break;
            }
            ImgIlbm_host->Error(STR(RE_ADDR(0x00637818)));
            r = -0x6a;
        } else {
            r = -0x66;
            ImgIlbm_host->Error(STR(RE_ADDR(0x00637850)));
        }
        g_ilbmFile->Close(file);
    } else {
        r = -0x67;
    }
    if (h != 0)
        ilbmMem->Free(h, STR(RE_ADDR(0x00637880)), 0x12a);
    return r;
}
RE_HOOK(0x0053BD92, img_readilbm_Open);

// 0053c0ed: walks the chunks from the current position: CMAP fills palette, BODY is decoded onto bm
// (PBM chunky or ILBM planar). Later frames of a numbered chain are separate files. -0x6b if there is
// no BODY chunk.
s32 __cdecl ImgIlbm_GetFrame(void *handle, InsaneBitmap *bm, u32 *palette)
{
    IlbmState *h = handle;
    s32 r = -0x6b;
    s32 frames = h->frames;
    s32 next = frames + 1;
    h->frames = next;
    if (frames != 0) {
        ImgAuto_ChainName(h->nextName, h->name, next - 1);
        Crt_Strcpy(h->name, h->nextName);
        return ImgIlbm_ReadImage(bm, palette, h->nextName);
    }
    void *file = h->file;
    s32 pos = g_ilbmFile->Tell(file);
    g_ilbmFile->Seek(file, 0, 2);
    s32 size = g_ilbmFile->Tell(file);
    g_ilbmFile->Seek(file, pos, 0);
    do {
        ImgIlbm_ReadChunkHeader(file, h->chunk);
        pos = g_ilbmFile->Tell(file);
        u32 id = h->chunk[0];
        if (id == FOURCC('B', 'O', 'D', 'Y')) {
            r = 0;
            if (bm == 0) {
                // nothing to decode
            } else if (h->form == FOURCC('I', 'L', 'B', 'M')) {
                ImgIlbm_ReadIlbmRows(file, h->bmhd, bm->bits, bm->width, bm->height);
            } else if (h->form == FOURCC('P', 'B', 'M', ' ')) {
                ImgIlbm_ReadPbmRows(file, h->bmhd, bm->bits, bm->width, bm->height);
            }
        } else if (id == FOURCC('C', 'M', 'A', 'P')) {
            if (palette != 0)
                ImgIlbm_ReadCmap(file, (const s32 *)h->chunk, (u8 *)palette, 0x300);
        }
        g_ilbmFile->Seek(file, pos + (s32)h->chunk[1], 0);
        if (h->chunk[1] & 1)
            IlbmGetc(file);
    } while (g_ilbmFile->Tell(file) < size - 1);
    return r;
}
RE_HOOK(0x0053C0ED, ImgIlbm_GetFrame);

RE_VAR_DATA(0x00637528, 0x10, void *[4], g_imgIlbmModule,
{
    (void*)ImgIlbm_Register, (void*)ImgIlbm_Unregister, (void*)ImgIlbm_Startup, (void*)ImgIlbm_Shutdown,
});

RE_VAR_DATA(0x00637538, 0x1c, void *[7], g_imgIlbmTable,
{
    (void*)ImgIlbm_Describe, (void*)img_readilbm_Open, (void*)ImgIlbm_Close, (void*)ImgIlbm_GetInfo, (void*)ImgIlbm_GetFrame,
    (void*)ImgIlbm_ReadImage, (void*)ImgIlbm_Accepts,
});
