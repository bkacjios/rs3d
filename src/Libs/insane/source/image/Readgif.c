// Libs/insane/source/image/Readgif.c (file name from the assert strings): ImgGif image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

RE_FUNC(0x00539582, s32, __cdecl, ImgGif_Open, (void **handle, const char *name));
RE_FUNC(0x005397DE, s32, __cdecl, ImgGif_GetFrame, (void *handle, u8 *pixels, u32 *palette));

// ---- ImgGif: Startup acquires the services, Shutdown releases them ----
#define ImgGif_host RE_GLOBAL(0x006C53E0, LecShareHost *)
#define ImgGif_param RE_GLOBAL(0x006C53E4, void *)
// 00539357
s32 __cdecl ImgGif_Startup(void)
{
    RE_GLOBAL(0x006C53D8, void *) = ImgGif_host->Acquire(STR(0x00636C30), ImgGif_param);   // "MEMORY.workspace"
    RE_GLOBAL(0x006C53DC, void *) = ImgGif_host->Acquire(STR(0x00636C44), ImgGif_param);   // "FILE.io"
    
    if (RE_GLOBAL(0x006C53D8, void *) == 0) {
        ImgGif_host->Error(STR(0x00636C4C));
        return -1;
    }
    else if (RE_GLOBAL(0x006C53DC, void *) == 0) {
        ImgGif_host->Error(STR(0x00636C80));
        return -1;
    }
    return 0;
}
RE_HOOK(0x00539357, ImgGif_Startup);

// 005393d4
void __cdecl ImgGif_Shutdown(void)
{
    ImgGif_host->Release(RE_GLOBAL(0x006C53D8, void *));
    ImgGif_host->Release(RE_GLOBAL(0x006C53DC, void *));
}
RE_HOOK(0x005393D4, ImgGif_Shutdown);

// 00539709: frees the file handle (+0x10) and the decoder state ("Readgif.c" line 310)
void __cdecl ImgGif_Close(void **handle)
{
    if (handle != 0 && *handle != 0) {
        if (RdPtr(*handle, 0x10) != 0)
            ((FreeFn)RE_GLOBAL(0x006C53DC, void **)[1])(RdPtr(*handle, 0x10));
        if (*handle != 0)
            ((MemFreeFn)RE_GLOBAL(0x006C53D8, void **)[1])(*handle, STR(0x00636E54), 310);
        *handle = 0;
    }
}
RE_HOOK(0x00539709, ImgGif_Close);

// 00539d30: open, convert one frame, close
s32 __cdecl ImgGif_ReadImage(u8 *pixels, u32 *palette, char *name)
{
    void *h;
    s32 r = ImgGif_Open(&h, name);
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

static inline s32 RdS32(const void *base, int off) { s32 v; memcpy(&v, (const u8 *)base + off, 4); return v; }

// 005394bd: ".gif", or (pass != 0) the file starts with "GIF87a" / "GIF89a".
s32 __cdecl ImgGif_Accepts(const char *name, s32 pass)
{
    s32 len = (s32)strlen(name);
    if (len > 4 && Crt_Stricmp(name + (len - 4), STR(0x00636DA8)) == 0)
        return 1;
    if (pass != 0) {
        void **file = RE_GLOBAL(0x006C53DC, void **);
        void *f = ((FileOpenFn)file[0])(name, STR(0x00636DB0));
        if (f) {
            u8 magic[12];
            ((FileReadFn)file[2])(f, magic, 6);
            ((FileCloseFn)file[1])(f);
            if (memcmp(magic, STR(0x00636DB4), 6) == 0 || memcmp(magic, STR(0x00636DBC), 6) == 0)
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
        *extra = (u32)RdS32(h, 0x1c);
    if (rate)
        *rate = 100000;
    if (pixelKind)
        *pixelKind = 0;
    return 0;
}
RE_HOOK(0x0053976F, ImgGif_GetInfo);

