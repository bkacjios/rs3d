// Libs/insane/source/image/Writauto.c (file name from the assert strings): ImgWriteAuto image writer: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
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

RE_FUNC(0x00536A95, s32, __cdecl, ImgWriteAuto_Open, (void **handle, const char *name));
RE_FUNC(0x00536CA5, s32, __cdecl, ImgWriteAuto_WriteFrame, (void *handle, InsaneBitmap *bm, u32 *palette));
RE_FUNC(0x00536C18, void, __cdecl, ImgWriteAuto_Close, (void **handle));

// ---- ImgWriteAuto: Startup acquires the services, Shutdown releases them ----
#define ImgWriteAuto_host RE_GLOBAL(0x006C52BC, LecShareHost *)
#define ImgWriteAuto_param RE_GLOBAL(0x006C52C0, void *)
// 00536897
s32 __cdecl ImgWriteAuto_Startup(void)
{
    RE_GLOBAL(0x006C52B4, void *) = ImgWriteAuto_host->Acquire(STR(0x006360D4), ImgWriteAuto_param);   // "MEMORY.workspace"
    RE_GLOBAL(0x006C52B8, void *) = ImgWriteAuto_host->Acquire(STR(0x006360E8), ImgWriteAuto_param);   // "FILE.io"
    
    if (RE_GLOBAL(0x006C52B4, void *) == 0) {
        ImgWriteAuto_host->Error(STR(0x006360F0));
        return -1;
    }
    else if (RE_GLOBAL(0x006C52B8, void *) == 0) {
        ImgWriteAuto_host->Error(STR(0x00636124));
        return -1;
    }
    return 0;
}
RE_HOOK(0x00536897, ImgWriteAuto_Startup);

// 00536914
void __cdecl ImgWriteAuto_Shutdown(void)
{
    ImgWriteAuto_host->Release(RE_GLOBAL(0x006C52B4, void *));
    ImgWriteAuto_host->Release(RE_GLOBAL(0x006C52B8, void *));
}
RE_HOOK(0x00536914, ImgWriteAuto_Shutdown);

// 00536ccd: open, convert one frame, close
s32 __cdecl ImgWriteAuto_WriteImage(InsaneBitmap *bm, u32 *palette, char *name)
{
    void *h;
    s32 r = ImgWriteAuto_Open(&h, name);
    if (r == 0) {
        r = ImgWriteAuto_WriteFrame(h, bm, palette);
        ImgWriteAuto_Close(&h);
    }
    return r;
}
RE_HOOK(0x00536CCD, ImgWriteAuto_WriteImage);

