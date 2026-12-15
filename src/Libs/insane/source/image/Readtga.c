// Libs/insane/source/image/Readtga.c (file name from the assert strings): ImgTga image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// The module's state lives in the EXE (.bss at 0x6c52xx..0x6c54xx), bound by address. Its service
// tables come from the LecShare host (MEMORY.workspace, FILE.io, ...); slot 1 of both is Free.
#include <string.h>

#include "re/hook.h"
#include "insane/insane.h"
#include "fett/fett.h"

#define STR(a) ((char *)(a))
typedef void(__cdecl * FreeFn)(void *);                                   // FILE.io +4: close
typedef void(__cdecl * MemFreeFn)(void *, const char *file, s32 line);   // MEMORY.workspace +4: free

static inline void *RdPtr(const void *base, int off)   // handle fields are not 4 aligned
{
    void *p;
    memcpy(&p, (const u8 *)base + off, sizeof p);
    return p;
}

RE_FUNC(0x0053770D, s32, __cdecl, ImgTga_Open, (void **handle, const char *name));
RE_FUNC(0x00537992, s32, __cdecl, ImgTga_GetFrame, (void *handle, u8 *pixels, u32 *palette));

// ---- ImgTga: Startup acquires the services, Shutdown releases them ----
#define ImgTga_host RE_GLOBAL(0x006C53B4, LecShareHost *)
#define ImgTga_param RE_GLOBAL(0x006C53B8, void *)
// 00537517
s32 __cdecl ImgTga_Startup(void)
{
    RE_GLOBAL(0x006C53A8, void *) = ImgTga_host->Acquire(STR(0x00636704), ImgTga_param);   // "MEMORY.workspace"
    RE_GLOBAL(0x006C53AC, void *) = ImgTga_host->Acquire(STR(0x00636718), ImgTga_param);   // "FILE.io"
    RE_GLOBAL(0x006C53B0, void *) = ImgTga_host->Acquire(STR(0x00636720), ImgTga_param);   // "BITMAP.work"
    
    if (RE_GLOBAL(0x006C53A8, void *) == 0) {
        ImgTga_host->Error(STR(0x0063672C));
        return -1;
    }
    else if (RE_GLOBAL(0x006C53AC, void *) == 0) {
        ImgTga_host->Error(STR(0x00636760));
        return -1;
    }
    else if (RE_GLOBAL(0x006C53B0, void *) == 0) {
        ImgTga_host->Error(STR(0x00636790));
        return -1;
    }
    return 0;
}
RE_HOOK(0x00537517, ImgTga_Startup);

// 005375cf
void __cdecl ImgTga_Shutdown(void)
{
    ImgTga_host->Release(RE_GLOBAL(0x006C53A8, void *));
    ImgTga_host->Release(RE_GLOBAL(0x006C53AC, void *));
    ImgTga_host->Release(RE_GLOBAL(0x006C53B0, void *));
}
RE_HOOK(0x005375CF, ImgTga_Shutdown);

// 00537855: frees the file handle (+0x12) and the decoder state ("Readtga.c" line 255)
void __cdecl ImgTga_Close(void **handle)
{
    if (handle != 0 && *handle != 0) {
        if (RdPtr(*handle, 0x12) != 0)
            ((FreeFn)RE_GLOBAL(0x006C53AC, void **)[1])(RdPtr(*handle, 0x12));
        if (*handle != 0)
            ((MemFreeFn)RE_GLOBAL(0x006C53A8, void **)[1])(*handle, STR(0x006368E4), 255);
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
        r = ImgTga_GetFrame(h, pixels, palette);
        ImgTga_Close(&h);
    }
    return r;
}
RE_HOOK(0x00538195, ImgTga_ReadImage);


RE_FUNC(0x0059EFB0, int, __cdecl, Crt_Stricmp, (const char *a, const char *b));
typedef void *(__cdecl * FileOpenFn)(const char *name, const char *mode);
typedef s32(__cdecl * FileReadFn)(void *file, void *buf, s32 n);
typedef void(__cdecl * FileCloseFn)(void *file);

static inline s32 RdS32(const void *base, int off) { s32 v; memcpy(&v, (const u8 *)base + off, 4); return v; }

// 005376cb: READANIM slot 6: the extension is ".tga" (at least 4 characters).
s32 __cdecl ImgTga_Accepts(const char *name, s32 pass)
{
    (void)pass;
    s32 len = (s32)strlen(name);
    if (len < 4 || Crt_Stricmp(name + (len - 4), STR(0x00636888)) != 0)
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
        *extra = (u32)RdS32(h, 0x1a);
    if (rate)
        *rate = 100000;
    if (pixelKind) {   // by bits per pixel (byte +0x10)
        u8 bpp = h[0x10];
        *pixelKind = bpp < 9 ? 0 : bpp < 0x10 ? 2 : bpp < 0x11 ? 5 : bpp < 0x19 ? 4 : 6;
    }
    return 0;
}
RE_HOOK(0x005378BB, ImgTga_GetInfo);

