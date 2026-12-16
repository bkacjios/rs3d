// Libs/insane/source/image/Writtga.c (file name from the assert strings): ImgWriteTga image writer: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

RE_FUNC(0x0059EFB0, int, __cdecl, Crt_Stricmp, (const char *a, const char *b));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
RE_FUNC(0x00533267, void, __cdecl, Bitmap_BlitFlipV, (InsaneBitmap * dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));
RE_FUNC(0x0053CF6F, s32, __cdecl, ImgAuto_ChainName, (char *dst, const char *src, s32 n));   // name of the n-th chained file
s32 __cdecl ImgWriteTga_Open(void **handle, const char *name);
s32 __cdecl ImgWriteTga_WriteFrame(void *handle, InsaneBitmap *bm, u32 *palette);
static inline void wtgaPut16(u8 *p, u16 v) { memcpy(p, &v, 2); }

#define g_wtgaMem RE_GLOBAL(0x006C529C, MemoryVtbl *)      // MEMORY.workspace
#define g_wtgaFile RE_GLOBAL(0x006C52A0, void **)         // FILE.io: [0] open, [1] close, [3] write(file, buf, n), [12] putc(file, byte)
#define g_wtgaBitmap RE_GLOBAL(0x006C52A4, BitmapVtbl *)   // BITMAP.workspace
#define g_wtgaHost RE_GLOBAL(0x006C52A8, LecShareHost *)

typedef void *(__cdecl * WtgaOpenFn)(const char *name, const char *mode);
typedef s32(__cdecl * WtgaWriteFn)(void *file, const void *buf, s32 n);
typedef s32(__cdecl * WtgaPutcFn)(void *file, s32 byte);

// ---- ImgWriteTga: Startup acquires the services, Shutdown releases them ----
#define ImgWriteTga_host RE_GLOBAL(0x006C52A8, LecShareHost *)
#define ImgWriteTga_param RE_GLOBAL(0x006C52AC, void *)
// 005360d7
s32 __cdecl ImgWriteTga_Startup(void)
{
    RE_GLOBAL(0x006C52A4, void *) = ImgWriteTga_host->Acquire(STR(RE_ADDR(0x00635D74)), ImgWriteTga_param);   // "BITMAP.workspace"
    RE_GLOBAL(0x006C529C, void *) = ImgWriteTga_host->Acquire(STR(RE_ADDR(0x00635D88)), ImgWriteTga_param);   // "MEMORY.workspace"
    RE_GLOBAL(0x006C52A0, void *) = ImgWriteTga_host->Acquire(STR(RE_ADDR(0x00635D9C)), ImgWriteTga_param);   // "FILE.io"
    
    if (RE_GLOBAL(0x006C52A4, void *) == 0) {
        ImgWriteTga_host->Error(STR(RE_ADDR(0x00635DA4)));
        return -1;
    }
    else if (RE_GLOBAL(0x006C529C, void *) == 0) {
        ImgWriteTga_host->Error(STR(RE_ADDR(0x00635DD8)));
        return -1;
    }
    else if (RE_GLOBAL(0x006C52A0, void *) == 0) {
        ImgWriteTga_host->Error(STR(RE_ADDR(0x00635E0C)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x005360D7, ImgWriteTga_Startup);

// 0053618f
void __cdecl ImgWriteTga_Shutdown(void)
{
    ImgWriteTga_host->Release(RE_GLOBAL(0x006C52A4, void *));
    ImgWriteTga_host->Release(RE_GLOBAL(0x006C529C, void *));
    ImgWriteTga_host->Release(RE_GLOBAL(0x006C52A0, void *));
}
RE_HOOK(0x0053618F, ImgWriteTga_Shutdown);

// 005363c4: frees the file handle (+0x12) and the decoder state ("Writtga.c" line 248)
void __cdecl ImgWriteTga_Close(void **handle)
{
    if (handle != 0 && *handle != 0) {
        if (RdPtr(*handle, 0x12) != 0)
            ((FreeFn)RE_GLOBAL(0x006C52A0, void **)[1])(RdPtr(*handle, 0x12));
        if (*handle != 0)
            ((MemFreeFn)RE_GLOBAL(0x006C529C, void **)[1])(*handle, STR(RE_ADDR(0x00635FCC)), 248);
        *handle = 0;
    }
}
RE_HOOK(0x005363C4, ImgWriteTga_Close);

// 005367c4: open, convert one frame, close
s32 __cdecl ImgWriteTga_WriteImage(InsaneBitmap *bm, u32 *palette, char *name)
{
    void *h;
    s32 r = ImgWriteTga_Open(&h, name);
    if (r == 0) {
        r = ImgWriteTga_WriteFrame(h, bm, palette);
        ImgWriteTga_Close(&h);
    }
    return r;
}
RE_HOOK(0x005367C4, ImgWriteTga_WriteImage);


// 0053628b: WRITEANIM slot 6: the name ends in ".tga" (and has more than 4 characters)
s32 __cdecl ImgWriteTga_Accepts(const char *name, s32 pass)
{
    (void)pass;
    s32 len = (s32)strlen(name);
    if (len > 4 && Crt_Stricmp(name + (len - 4), ".tga") == 0)
        return 1;
    return 0;
}
RE_HOOK(0x0053628B, ImgWriteTga_Accepts);

// 005362cd: allocates the 0x1ae byte state and creates the file ("wb"). +0x00 the 18 byte TGA header (zeroed),
// +0x12 file, +0x16 frames written, +0x1e file name, +0xe6 scratch name of the next frame.
s32 __cdecl ImgWriteTga_Open(void **handle, const char *name)
{
    u8 *h = g_wtgaMem->Alloc(0x1ae, STR(RE_ADDR(0x00635F24)), 0xd0);
    s32 r = (h == 0) ? -1 : 0;
    if (r != 0) {
        g_wtgaHost->Error("img_writetga_Open: Cannot alloc work buffer");
        return r;
    }
    void *file = ((WtgaOpenFn)g_wtgaFile[0])(name, "wb");
    memcpy(h + 0x12, &file, 4);
    if (file != 0) {
        memset(h, 0, 0x12);
        memset(h + 0x16, 0, 4);
        Crt_Strcpy((char *)h + 0x1e, name);
        *handle = h;
        return 0;
    }
    g_wtgaHost->Error("img_writetga_Open: Cannot open file %s", name);
    r = -0x68;
    if (h != 0)
        g_wtgaMem->Free(h, STR(RE_ADDR(0x00635F78)), 0xe0);
    return r;
}
RE_HOOK(0x005362CD, ImgWriteTga_Open);

// 0053643a: frame 0 writes the header, the palette (256 entries R,G,B,A) and the bitmap, flipped vertically;
// later frames go to successively numbered files (NAMExxx.EXT) through ImgWriteTga_WriteImage.
s32 __cdecl ImgWriteTga_WriteFrame(void *handle, InsaneBitmap *bm, u32 *palette)
{
    u8 *h = (u8 *)handle;
    if (bm == 0)
        return -1;
    s32 frame;
    memcpy(&frame, h + 0x16, 4);
    s32 next = frame + 1;
    memcpy(h + 0x16, &next, 4);
    if (frame != 0) {
        if (ImgAuto_ChainName((char *)h + 0xe6, (char *)h + 0x1e, next - 1) != 0) {
            g_wtgaHost->Error("WriteTga Module: Can't increment filename (expecting NAMExxx.EXT)");
            return -1;
        }
        Crt_Strcpy((char *)h + 0x1e, (char *)h + 0xe6);
        return ImgWriteTga_WriteImage(bm, palette, (char *)h + 0xe6);
    }
    if (palette != 0) {
        h[1] = 1;                   // colour map present
        wtgaPut16(h + 5, 0x100);    // 256 entries
        h[7] = 0x20;                // 32 bits per entry
    }
    // image type: 1 colour mapped, 2 true colour, 3 greyscale for bitmap kinds 7 and 8
    h[2] = (bm->kind == 0) ? 1 : (bm->kind == 7 || bm->kind == 8) ? 3 : 2;
    wtgaPut16(h + 0xc, (u16)bm->width);
    wtgaPut16(h + 0xe, (u16)bm->height);
    h[0x10] = (u8)(bm->bytesPerPixel >= 4 ? 0x20 : bm->bytesPerPixel >= 2 ? 0x18 : 8);
    void *file;
    memcpy(&file, h + 0x12, 4);
    ((WtgaWriteFn)g_wtgaFile[3])(file, h, 0x12);
    for (s32 i = 0; i < 0x100; i++) {
        ((WtgaPutcFn)g_wtgaFile[12])(file, (palette[i] >> 16) & 0xff);
        ((WtgaPutcFn)g_wtgaFile[12])(file, (palette[i] >> 8) & 0xff);
        ((WtgaPutcFn)g_wtgaFile[12])(file, palette[i] & 0xff);
        ((WtgaPutcFn)g_wtgaFile[12])(file, (palette[i] >> 24) & 0xff);
    }
    InsaneBitmap *flipped = 0;
    switch (bm->bytesPerPixel) {
    case 1: g_wtgaBitmap->Create(&flipped, bm->width, bm->height, 0); break;
    case 2:
    case 3: g_wtgaBitmap->Create(&flipped, bm->width, bm->height, 4); break;
    case 4: g_wtgaBitmap->Create(&flipped, bm->width, bm->height, 6); break;
    default: break;
    }
    if (flipped == 0)
        return -1;
    Bitmap_BlitFlipV(flipped, 0, 0, 0, bm, 0);
    ((WtgaWriteFn)g_wtgaFile[3])(file, flipped->bits, flipped->pitch * flipped->height);
    g_wtgaBitmap->Free(&flipped);
    return 0;
}
RE_HOOK(0x0053643A, ImgWriteTga_WriteFrame);
