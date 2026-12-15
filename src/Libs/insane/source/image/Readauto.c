// Libs/insane/source/image: READANIM chaining reader (Readauto.c) and the PCX probe (Readpcx.c).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md section "Image readers".
//
// Only the leaf functions are written here. The readers are LECMODULEs whose Register functions
// publish string literals in the DLL's .rdata, so they are left to the original code.
#include <string.h>

#include "re/hook.h"
#include "fett/fett.h"

RE_FUNC(0x0059EFB0, int, __cdecl, CrtStrcmpi, (const char *a, const char *b));

// Per-module copy of the FILE service table (slot 0 open, 1 close, 2 read).
#define g_pcxFile RE_GLOBAL(0x006C53F0, void **)
#define PCX_EXT_STR RE_ARRAY(0x006370B4, char)    // ".pcx"
#define PCX_MODE_STR RE_ARRAY(0x006370BC, char)   // "rb"

// 0053cbfe: the auto reader is never selected by name; it dispatches through READANIM.chainto.
s32 __cdecl ImgAuto_Accepts(const char *, s32)
{
    return 0;
}
RE_HOOK(0x0053CBFE, ImgAuto_Accepts);

// 0053ce64: forwards to the chained reader's GetInfo (slot +0xc). handle[0] is that reader's
// vtable, handle[1] its open handle.
s32 __cdecl ImgAuto_GetInfo(void *handle, u32 *width, u32 *height, u32 *rate, u32 *pixelKind, u32 *extra)
{
    typedef s32(__cdecl * GetInfoFn)(void *, u32 *, u32 *, u32 *, u32 *, u32 *);
    void **self = (void **)handle;
    ImgReadVtbl *vt = (ImgReadVtbl *)self[0];
    return ((GetInfoFn)vt->GetInfo)(self[1], width, height, rate, pixelKind, extra);
}
RE_HOOK(0x0053CE64, ImgAuto_GetInfo);

// 00539f4d: PCX if the name ends in ".pcx", or (pass != 0) the first byte of the file is 0x0a.
s32 __cdecl ImgPcx_Accepts(const char *name, s32 pass)
{
    typedef void *(__cdecl * OpenFn)(const char *, const char *);
    typedef void(__cdecl * CloseFn)(void *);
    typedef s32(__cdecl * ReadFn)(void *, void *, s32);

    int len = (int)strlen(name);
    if (len > 4 && CrtStrcmpi(name + len - 4, PCX_EXT_STR) == 0)
        return 1;
    if (pass != 0) {
        void *f = ((OpenFn)g_pcxFile[0])(name, PCX_MODE_STR);
        if (f != NULL) {
            u32 header[32];
            ((ReadFn)g_pcxFile[2])(f, header, 0x80);
            ((CloseFn)g_pcxFile[1])(f);
            if ((header[0] & 0xff) == 10)
                return 1;
        }
    }
    return 0;
}
RE_HOOK(0x00539F4D, ImgPcx_Accepts);

// ---- READANIM "auto" reader: service startup/shutdown and the one-shot ReadImage -----------------
#define STR(a) ((char *)(a))
RE_FUNC(0x0053CC53, s32, __cdecl, ImgAuto_Open, (void **handle, const char *name));
RE_FUNC(0x0053CE98, s32, __cdecl, ImgAuto_GetFrame, (void *handle, u8 *pixels, u32 *palette));
RE_FUNC(0x0053CE03, void, __cdecl, ImgAuto_Close, (void **handle));

// ---- ImgAuto: Startup acquires the services, Shutdown releases them ----
#define ImgAuto_host RE_GLOBAL(0x006C5C08, LecShareHost *)
#define ImgAuto_param RE_GLOBAL(0x006C5C0C, void *)
// 0053ca07
s32 __cdecl ImgAuto_Startup(void)
{
    RE_GLOBAL(0x006C5C00, void *) = ImgAuto_host->Acquire(STR(0x00637994), ImgAuto_param);   // "MEMORY.workspace"
    RE_GLOBAL(0x006C5C04, void *) = ImgAuto_host->Acquire(STR(0x006379A8), ImgAuto_param);   // "FILE.io"
    
    if (RE_GLOBAL(0x006C5C00, void *) == 0) {
        ImgAuto_host->Error(STR(0x006379B0));
        return -1;
    }
    else if (RE_GLOBAL(0x006C5C04, void *) == 0) {
        ImgAuto_host->Error(STR(0x006379E4));
        return -1;
    }
    return 0;
}
RE_HOOK(0x0053CA07, ImgAuto_Startup);

// 0053ca84
void __cdecl ImgAuto_Shutdown(void)
{
    ImgAuto_host->Release(RE_GLOBAL(0x006C5C00, void *));
    ImgAuto_host->Release(RE_GLOBAL(0x006C5C04, void *));
}
RE_HOOK(0x0053CA84, ImgAuto_Shutdown);

// 0053cc05: open, convert one frame, close
s32 __cdecl ImgAuto_ReadImage(u8 *pixels, u32 *palette, char *name)
{
    void *h;
    s32 r = ImgAuto_Open(&h, name);
    if (r == 0) {
        r = ImgAuto_GetFrame(h, pixels, palette);
        ImgAuto_Close(&h);
    }
    return r;
}
RE_HOOK(0x0053CC05, ImgAuto_ReadImage);

