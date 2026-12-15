// Libs/insane/source/image/Readpcx.c (file name from the assert strings): ImgPcx image reader: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

RE_FUNC(0x00539FFB, s32, __cdecl, ImgPcx_Open, (void **handle, const char *name));
RE_FUNC(0x0053A23B, s32, __cdecl, ImgPcx_GetFrame, (void *handle, u8 *pixels, u32 *palette));

// ---- ImgPcx: Startup acquires the services, Shutdown releases them ----
#define ImgPcx_host RE_GLOBAL(0x006C53F4, LecShareHost *)
#define ImgPcx_param RE_GLOBAL(0x006C53F8, void *)
// 00539de7
s32 __cdecl ImgPcx_Startup(void)
{
    RE_GLOBAL(0x006C53EC, void *) = ImgPcx_host->Acquire(STR(0x00636F7C), ImgPcx_param);   // "MEMORY.workspace"
    RE_GLOBAL(0x006C53F0, void *) = ImgPcx_host->Acquire(STR(0x00636F90), ImgPcx_param);   // "FILE.io"
    
    if (RE_GLOBAL(0x006C53EC, void *) == 0) {
        ImgPcx_host->Error(STR(0x00636F98));
        return -1;
    }
    else if (RE_GLOBAL(0x006C53F0, void *) == 0) {
        ImgPcx_host->Error(STR(0x00636FCC));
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
            ((MemFreeFn)RE_GLOBAL(0x006C53EC, void **)[1])(*handle, STR(0x00637168), 280);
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

