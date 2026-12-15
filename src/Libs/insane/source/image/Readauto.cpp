// Libs/insane/source/image: READANIM chaining reader (Readauto.c) and the PCX probe (Readpcx.c).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md section "Image readers".
//
// Only the leaf functions are written here. The readers are LECMODULEs whose Register functions
// publish string literals in the DLL's .rdata, so they are left to the original code.
#include <cstring>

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
        if (f != nullptr) {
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
