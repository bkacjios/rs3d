// Libs/insane/source/image/Writtga.c (file name from the assert strings): ImgWriteTga image writer: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

RE_FUNC(0x005362CD, s32, __cdecl, ImgWriteTga_Open, (void **handle, const char *name));
RE_FUNC(0x0053643A, s32, __cdecl, ImgWriteTga_WriteFrame, (void *handle, InsaneBitmap *bm, u32 *palette));

// ---- ImgWriteTga: Startup acquires the services, Shutdown releases them ----
#define ImgWriteTga_host RE_GLOBAL(0x006C52A8, LecShareHost *)
#define ImgWriteTga_param RE_GLOBAL(0x006C52AC, void *)
// 005360d7
s32 __cdecl ImgWriteTga_Startup(void)
{
    RE_GLOBAL(0x006C52A4, void *) = ImgWriteTga_host->Acquire(STR(0x00635D74), ImgWriteTga_param);   // "BITMAP.workspace"
    RE_GLOBAL(0x006C529C, void *) = ImgWriteTga_host->Acquire(STR(0x00635D88), ImgWriteTga_param);   // "MEMORY.workspace"
    RE_GLOBAL(0x006C52A0, void *) = ImgWriteTga_host->Acquire(STR(0x00635D9C), ImgWriteTga_param);   // "FILE.io"
    
    if (RE_GLOBAL(0x006C52A4, void *) == 0) {
        ImgWriteTga_host->Error(STR(0x00635DA4));
        return -1;
    }
    else if (RE_GLOBAL(0x006C529C, void *) == 0) {
        ImgWriteTga_host->Error(STR(0x00635DD8));
        return -1;
    }
    else if (RE_GLOBAL(0x006C52A0, void *) == 0) {
        ImgWriteTga_host->Error(STR(0x00635E0C));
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
            ((MemFreeFn)RE_GLOBAL(0x006C529C, void **)[1])(*handle, STR(0x00635FCC), 248);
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

