// Libs/insane/source/image/readjpeg.c (F:\btm\INSANE\source\image\readjpeg.c, from the assert strings):
// "READANIM=insane_jpeg", the JPEG image reader of the INSANE runtime. It was mislabelled libjpeg in the funcmap.
// Same shape as Readtga.c: Register/Unregister publish the module and the READANIM table (0x6363b8 / 0x6363c8),
// Startup acquires MEMORY.workspace, FILE.io and BITMAP.work, Open/GetFrame/Close walk one file (or a numbered
// sequence of files) through the IJG libjpeg 6b that is linked into the EXE (0053d0f0..0055015c). That library is
// vendor code and stays in the EXE; it is called by address with its standard names. Two of its entry points are
// INSANE's own additions (they hand it the game's memory and file services).
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/insane.h"

// ---- libjpeg 6b in the EXE (cdecl) ----
RE_FUNC(0x0053DDA0, void, __cdecl, jpeg_SetMemoryService, (MemoryVtbl * mem));   // INSANE addition (jmemnobs.c): stores the allocator
RE_FUNC(0x0053D900, void, __cdecl, jpeg_SetFileService, (FilioVtbl * file));     // INSANE addition: stores the FILE.io table the source reads through
RE_FUNC(0x0053DAF0, void *, __cdecl, jpeg_std_error, (void *err));
RE_FUNC(0x0053D0F0, void, __cdecl, jpeg_CreateDecompress, (void *cinfo, s32 version, u32 structsize));
RE_FUNC(0x0053D90D, void, __cdecl, jpeg_stdio_src, (void *cinfo, void *infile));   // reads through the FILE.io service, not a stdio FILE
RE_FUNC(0x0053D28C, s32, __cdecl, jpeg_read_header, (void *cinfo, s32 require_image));
RE_FUNC(0x0053DE80, s32, __cdecl, jpeg_start_decompress, (void *cinfo));
RE_FUNC(0x0053E10F, u32, __cdecl, jpeg_read_scanlines, (void *cinfo, u8 **scanlines, u32 max_lines));
RE_FUNC(0x0053D7E9, s32, __cdecl, jpeg_finish_decompress, (void *cinfo));
RE_FUNC(0x0053D26A, void, __cdecl, jpeg_destroy_decompress, (void *cinfo));

#define JPEG_LIB_VERSION 62
#define JPOOL_IMAGE 1

typedef struct JpegMemMgr {
    void *alloc_small;
    void *alloc_large;
    u8 **(__cdecl *alloc_sarray)(void *cinfo, s32 pool_id, u32 samplesperrow, u32 numrows);   // +8
} JpegMemMgr;

// jpeg_decompress_struct (0x1d0 bytes), only the fields this file reads.
typedef struct JpegDecompress {
    void *err;                  /* +0x00 */
    JpegMemMgr *mem;            /* +0x04 */
    u8 pad08[0x14];             /* +0x08 progress, client_data, is_decompressor, global_state, src */
    u32 image_width;            /* +0x1c */
    u32 image_height;           /* +0x20 */
    s32 num_components;         /* +0x24 */
    s32 jpeg_color_space;       /* +0x28 3 = JCS_YCbCr */
    u8 pad2c[0x44];             /* +0x2c */
    u32 output_width;           /* +0x70 */
    u32 output_height;          /* +0x74 */
    u8 pad78[4];                /* +0x78 */
    s32 output_components;      /* +0x7c */
    u8 pad80[0xc];              /* +0x80 */
    u32 output_scanline;        /* +0x8c */
    u8 pad90[0x1d0 - 0x90];
} JpegDecompress;

// The reader's handle, 0x370 bytes from MEMORY.workspace.
typedef struct ImgJpegHandle {
    JpegDecompress cinfo;       /* +0x000 */
    void *file;                 /* +0x1d0 FILE.io handle */
    s32 frame;                  /* +0x1d4 frames handed out */
    s32 chain;                  /* +0x1d8 ImgAuto_CountChain: files in the numbered sequence */
    char name[200];             /* +0x1dc file name of the current frame */
    char nextName[204];         /* +0x2a4 name of the next file of the sequence */
} ImgJpegHandle;
_Static_assert(sizeof(void*) != 4 || (sizeof(JpegDecompress) == 0x1d0 && offsetof(JpegDecompress, output_scanline) == 0x8c), "cinfo layout");
_Static_assert(sizeof(void*) != 4 || (sizeof(ImgJpegHandle) == 0x370 && offsetof(ImgJpegHandle, nextName) == 0x2a4), "handle layout");

RE_FUNC(0x0059EFB0, s32, __cdecl, Crt_Stricmp, (const char *a, const char *b));
RE_FUNC(0x0053CEC0, s32, __cdecl, ImgAuto_CountChain, (void *fileSvc, const char *name));
RE_FUNC(0x0053CF6F, s32, __cdecl, ImgAuto_ChainName, (char *dst, const char *src, s32 n));
RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit, (InsaneBitmap * dst, void *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));

RE_VAR(0x006C52C8, MemoryVtbl *, g_jpegMem);  // MEMORY.workspace
RE_VAR_DEF(0x006C52C8, 0x4, MemoryVtbl *, g_jpegMem);
RE_VAR(0x006C5394, FilioVtbl *, g_jpegFile);  // FILE.io
RE_VAR_DEF(0x006C5394, 0x4, FilioVtbl *, g_jpegFile);
RE_VAR(0x006C5398, BitmapVtbl *, g_jpegBitmap);  // BITMAP.work
RE_VAR_DEF(0x006C5398, 0x4, BitmapVtbl *, g_jpegBitmap);
RE_VAR(0x006C539C, LecShareHost *, g_jpegHost);
RE_VAR_DEF(0x006C539C, 0x4, LecShareHost *, g_jpegHost);
RE_VAR(0x006C53A0, void *, g_jpegParam);
RE_VAR_DEF(0x006C53A0, 0x4, void *, g_jpegParam);
#define g_jpegErrorMgr ((void *)RE_ADDR(0x006C52D0))                 // jpeg_error_mgr, filled by jpeg_std_error
#define g_jpegEmptyText ((char *)RE_ADDR(0x006C53A4))                // returned for unknown GetText selectors

#define JPEG_SOURCE "F:\\btm\\INSANE\\source\\image\\readjpeg.c"

RE_VAR(0x006363B8, void *[4], g_jpegModule);  // LECMODULE=insane_readjpeg
RE_VAR(0x006363C8, void *[7], g_jpegTable);   // READANIM=insane_jpeg

s32 __cdecl ImgJpeg_Open(void **out, char *name);
void __cdecl ImgJpeg_Close(void **handle);
s32 __cdecl img_readjpeg_GetFrame(void *h, InsaneBitmap *dst, s32 unused);
s32 __cdecl ImgJpeg_ReadImage(InsaneBitmap *dst, s32 unused, char *name);

// @ 0x00536d90  Register: LECMODULE=insane_readjpeg (0x6363b8) and READANIM=insane_jpeg (0x6363c8)
s32 __cdecl ImgJpeg_Register(LecShareHost *host, void *param)
{
    g_jpegHost = host;
    g_jpegParam = param;
    g_jpegHost->Publish((char *)"LECMODULE=insane_readjpeg", g_jpegModule);
    g_jpegHost->Publish((char *)"READANIM=insane_jpeg", g_jpegTable);
    return 0;
}
RE_HOOK(0x00536D90, ImgJpeg_Register);

// @ 0x00536dd1  Unregister
void __cdecl ImgJpeg_Unregister(void)
{
    g_jpegHost->Unpublish("READANIM=insane_jpeg");
    g_jpegHost->Unpublish("LECMODULE=insane_readjpeg");
}
RE_HOOK(0x00536DD1, ImgJpeg_Unregister);

// @ 0x00536df7  Startup: the three services; the first missing one is reported (memory, then file, then bitmap).
s32 __cdecl ImgJpeg_Startup(void)
{
    g_jpegMem = g_jpegHost->Acquire("MEMORY.workspace", g_jpegParam);
    g_jpegFile = g_jpegHost->Acquire("FILE.io", g_jpegParam);
    g_jpegBitmap = g_jpegHost->Acquire("BITMAP.work", g_jpegParam);
    if (g_jpegMem == 0) {
        g_jpegHost->Error("ReadJpeg Module: Cannot allocate memory services.");
        return -1;
    }
    if (g_jpegFile == 0) {
        g_jpegHost->Error("ReadJpeg Module: Cannot allocate file services.");
        return -1;
    }
    if (g_jpegBitmap == 0) {
        g_jpegHost->Error("ReadJpeg Module: Cannot allocate bitmap services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x00536DF7, ImgJpeg_Startup);

// @ 0x00536eaf  Shutdown
void __cdecl ImgJpeg_Shutdown(void)
{
    g_jpegHost->Release(g_jpegMem);
    g_jpegHost->Release(g_jpegFile);
    g_jpegHost->Release(g_jpegBitmap);
}
RE_HOOK(0x00536EAF, ImgJpeg_Shutdown);

// @ 0x00536eeb  READANIM slot 0: texts. 0 name, 1 short description, 2 long description, 0x64 file mask.
char *__cdecl ImgJpeg_GetText(s32 which)
{
    switch ((u32)which) {
    case 0: return (char *)"Jpeg";
    case 1: return (char *)"Reads Jpeg (.JPG) files.";
    case 2:
        return (char *)"This module reads JPEG files. If multiple numerically-sequenced files are available, they will be "
                       "treated as as a single animation.";
    case 0x64: return (char *)".JPG";
    default: return g_jpegEmptyText;
    }
}
RE_HOOK(0x00536EEB, ImgJpeg_GetText);

// @ 0x00536fab  READANIM slot 6: the name ends in ".jpg" (case-insensitive, at least 4 characters).
s32 __cdecl ImgJpeg_IsFile(char *name)
{
    s32 len = (s32)strlen(name);
    if (len > 3 && Crt_Stricmp(name + len - 4, ".jpg") == 0)
        return 1;
    return 0;
}
RE_HOOK(0x00536FAB, ImgJpeg_IsFile);

// @ 0x00536fed  READANIM slot 1: allocates the handle, opens the file ("rb") and reads the JPEG header.
// Returns 0, -1 (no memory) or -0x67 (cannot open). The handle is only stored in *out on success.
s32 __cdecl ImgJpeg_Open(void **out, char *name)
{
    s32 rc = 0;
    ImgJpegHandle *h = g_jpegMem->Alloc(sizeof(ImgJpegHandle), JPEG_SOURCE, 0xd3);
    if (h == 0)
        rc = -1;
    if (rc != 0)
        return rc;
    h->file = g_jpegFile->Open(name, "rb");
    if (h->file != 0) {
        jpeg_SetMemoryService(g_jpegMem);
        jpeg_SetFileService(g_jpegFile);
        h->cinfo.err = jpeg_std_error(g_jpegErrorMgr);
        jpeg_CreateDecompress(h, JPEG_LIB_VERSION, sizeof(JpegDecompress));
        jpeg_stdio_src(h, h->file);
        jpeg_read_header(h, 1);
        h->frame = 0;
        h->chain = ImgAuto_CountChain(g_jpegFile, name);
        strcpy(h->name, name);   // unbounded, as the original
        *out = h;
        return 0;
    }
    rc = -0x67;
    if (h != 0)
        g_jpegMem->Free(h, JPEG_SOURCE, 0xf1);
    return rc;
}
RE_HOOK(0x00536FED, ImgJpeg_Open);

// @ 0x0053713f  READANIM slot 2: closes the file and frees the handle. The libjpeg object is not destroyed here
// (GetFrame already did that after the first frame).
void __cdecl ImgJpeg_Close(void **handle)
{
    if (handle != 0 && *handle != 0) {
        ImgJpegHandle *h = *handle;
        if (h->file != 0)
            g_jpegFile->Close(h->file);
        if (*handle != 0)
            g_jpegMem->Free(*handle, JPEG_SOURCE, 0x108);
        *handle = 0;
    }
}
RE_HOOK(0x0053713F, ImgJpeg_Close);

// @ 0x005371ab  READANIM slot 3: width, height, rate (100000), pixel kind 4 (24 bit), frame count. -0x69 for no handle.
s32 __cdecl ImgJpeg_GetInfo(void *handle, s32 *width, s32 *height, s32 *rate, s32 *pixelKind, s32 *frames)
{
    ImgJpegHandle *h = handle;
    if (handle == 0)
        return -0x69;
    if (width != 0)
        *width = (s32)h->cinfo.image_width;
    if (height != 0)
        *height = (s32)h->cinfo.image_height;
    if (frames != 0)
        *frames = h->chain;
    if (rate != 0)
        *rate = 100000;
    if (pixelKind != 0)
        *pixelKind = 4;
    return 0;
}
RE_HOOK(0x005371AB, ImgJpeg_GetInfo);

// @ 0x0053721c  READANIM slot 4: the first call decodes the file the handle was opened on into a 24 bit work
// bitmap (rows copied as 3 bytes per pixel, grey scans expanded; "YCbCr" is jpeg_color_space 3) and blits it to
// dst (when dst is not 0). Every later call opens the next file of the numbered sequence with ReadImage.
// Quirk: the output component count is only checked through jpeg_color_space == 3: an RGB (2) or CMYK (4) file
// takes the grey path and writes 3 bytes for each of width * components source bytes (overruns the row).
s32 __cdecl img_readjpeg_GetFrame(void *handle, InsaneBitmap *dst, s32 unused)
{
    ImgJpegHandle *h = handle;
    s32 frame = h->frame++;
    if (frame != 0) {
        ImgAuto_ChainName(h->nextName, h->name, h->frame - 1);
        strcpy(h->name, h->nextName);
        return ImgJpeg_ReadImage(dst, unused, h->nextName);
    }
    if (dst != 0) {
        InsaneBitmap *work = 0;
        g_jpegBitmap->Create(&work, (s32)h->cinfo.image_width, (s32)h->cinfo.image_height, 9);
        if (work == 0) {
            g_jpegHost->Error("img_readjpeg_GetFrame: Can't allocate work memory.");
            return -0x65;
        }
        u8 *out = work->bits;
        jpeg_start_decompress(h);
        s32 rowBytes = (s32)h->cinfo.output_width * h->cinfo.output_components;
        u8 **rows = h->cinfo.mem->alloc_sarray(h, JPOOL_IMAGE, (u32)rowBytes, 1);
        while (h->cinfo.output_scanline < h->cinfo.output_height) {
            jpeg_read_scanlines(h, rows, 1);
            if (h->cinfo.jpeg_color_space == 3) {
                memcpy(out, rows[0], (u32)rowBytes);
            } else {
                const u8 *src = rows[0];
                u8 *d = out;
                for (s32 i = 0; i < rowBytes; i++) {
                    *d++ = *src;
                    *d++ = *src;
                    *d++ = *src;
                    src++;
                }
            }
            out += work->pitch;
        }
        jpeg_finish_decompress(h);
        jpeg_destroy_decompress(h);
        Bitmap_Blit(dst, 0, 0, 0, work, 0);
        g_jpegBitmap->Free(&work);
    }
    return 0;
}
RE_HOOK(0x0053721C, img_readjpeg_GetFrame);

// @ 0x00537455  READANIM slot 5: open, decode one frame, close.
s32 __cdecl ImgJpeg_ReadImage(InsaneBitmap *dst, s32 unused, char *name)
{
    void *h;
    s32 rc = ImgJpeg_Open(&h, name);
    if (rc == 0) {
        rc = img_readjpeg_GetFrame(h, dst, unused);
        ImgJpeg_Close(&h);
        return rc;
    }
    return rc;
}
RE_HOOK(0x00537455, ImgJpeg_ReadImage);

RE_VAR_DATA(0x006363B8, 0x10, void *[4], g_jpegModule,
{
    (void*)ImgJpeg_Register, (void*)ImgJpeg_Unregister, (void*)ImgJpeg_Startup, (void*)ImgJpeg_Shutdown,
});

RE_VAR_DATA(0x006363C8, 0x1c, void *[7], g_jpegTable,
{
    (void*)ImgJpeg_GetText, (void*)ImgJpeg_Open, (void*)ImgJpeg_Close, (void*)ImgJpeg_GetInfo, (void*)img_readjpeg_GetFrame,
    (void*)ImgJpeg_ReadImage, (void*)ImgJpeg_IsFile,
});
