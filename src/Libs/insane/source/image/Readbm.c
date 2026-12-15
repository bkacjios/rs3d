// Libs/insane/source/image/Readbm.c (file name from the assert strings): ImgBm image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

RE_FUNC(0x005384DF, s32, __cdecl, ImgBm_Open, (void **handle, const char *name));
RE_FUNC(0x00538902, s32, __cdecl, ImgBm_GetFrame, (void *handle, u8 *pixels, u32 *palette));

// ---- ImgBm: Startup acquires the services, Shutdown releases them ----
#define ImgBm_host RE_GLOBAL(0x006C53CC, LecShareHost *)
#define ImgBm_param RE_GLOBAL(0x006C53D0, void *)
// 00538257
s32 __cdecl ImgBm_Startup(void)
{
    RE_GLOBAL(0x006C53C0, void *) = ImgBm_host->Acquire(STR(0x006369C4), ImgBm_param);   // "MEMORY.workspace"
    RE_GLOBAL(0x006C53C4, void *) = ImgBm_host->Acquire(STR(0x006369D8), ImgBm_param);   // "FILE.io"
    RE_GLOBAL(0x006C53C8, void *) = ImgBm_host->Acquire(STR(0x006369E0), ImgBm_param);   // "BITMAP.workspace"
    
    if (RE_GLOBAL(0x006C53C0, void *) == 0) {
        ImgBm_host->Error(STR(0x006369F4));
        return -1;
    }
    else if (RE_GLOBAL(0x006C53C4, void *) == 0) {
        ImgBm_host->Error(STR(0x00636A24));
        return -1;
    }
    else if (RE_GLOBAL(0x006C53C8, void *) == 0) {
        ImgBm_host->Error(STR(0x00636A54));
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
            ((MemFreeFn)RE_GLOBAL(0x006C53C0, void **)[1])(*handle, STR(0x00636B28), 286);
        *handle = 0;
    }
}
RE_HOOK(0x00538724, ImgBm_Close);

// 00539294: open, convert one frame, close
s32 __cdecl ImgBm_ReadImage(u8 *pixels, u32 *palette, char *name)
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
    if (len > 3 && Crt_Stricmp(name + (len - 3), STR(0x00636AD4)) == 0)
        return 1;
    if (pass != 0) {
        void **file = RE_GLOBAL(0x006C53C4, void **);
        void *f = ((FileOpenFn)file[0])(name, STR(0x00636AD8));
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
