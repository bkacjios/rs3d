// Libs/insane/source/image/Readflic.c (file name from the assert strings): ImgFlic image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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


// ---- ImgFlic: Startup acquires the services, Shutdown releases them ----
#define ImgFlic_host RE_GLOBAL(0x006C5408, LecShareHost *)
#define ImgFlic_param RE_GLOBAL(0x006C540C, void *)
// 0053a5d7
s32 __cdecl ImgFlic_Startup(void)
{
    RE_GLOBAL(0x006C5404, void *) = ImgFlic_host->Acquire(STR(0x006372AC), ImgFlic_param);   // "FILE.io"
    RE_GLOBAL(0x006C5400, void *) = ImgFlic_host->Acquire(STR(0x006372B4), ImgFlic_param);   // "MEMORY.workspace"
    
    if (RE_GLOBAL(0x006C5404, void *) == 0) {
        ImgFlic_host->Error(STR(0x006372C8));
        return -1;
    }
    else if (RE_GLOBAL(0x006C5400, void *) == 0) {
        ImgFlic_host->Error(STR(0x006372F8));
        return -1;
    }
    return 0;
}
RE_HOOK(0x0053A5D7, ImgFlic_Startup);

// 0053a654
void __cdecl ImgFlic_Shutdown(void)
{
    ImgFlic_host->Release(RE_GLOBAL(0x006C5400, void *));
    ImgFlic_host->Release(RE_GLOBAL(0x006C5404, void *));
}
RE_HOOK(0x0053A654, ImgFlic_Shutdown);

// 0053aadf: frees the file handle (+0x9a) and the decoder state ("Readflic.c" line 349)
void __cdecl ImgFlic_Close(void **handle)
{
    void *h = *handle;
    if (h != 0) {
        ((FreeFn)RE_GLOBAL(0x006C5404, void **)[1])(RdPtr(h, 0x9a));
        if (h != 0)
            ((MemFreeFn)RE_GLOBAL(0x006C5400, void **)[1])(h, STR(0x006374B8), 349);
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
    if (len > 4 && Crt_Stricmp(name + (len - 4), STR(0x006373D4)) == 0)
        return 1;
    if (len > 4 && Crt_Stricmp(name + (len - 4), STR(0x006373DC)) == 0)
        return 1;
    if (pass != 0) {
        void **file = RE_GLOBAL(0x006C5404, void **);
        void *f = ((FileOpenFn)file[0])(name, STR(0x006373E4));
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

