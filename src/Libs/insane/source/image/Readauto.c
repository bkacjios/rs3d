// Libs/insane/source/image: READANIM chaining reader (Readauto.c) and the PCX probe (Readpcx.c).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md section "Image readers".
//
// Only the leaf functions are written here. The readers are LECMODULEs whose Register functions
// publish string literals in the DLL's .rdata, so they are left to the original code.
#include <stdio.h>
#include <string.h>

#include "re/hook.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/image/image.h"

RE_FUNC(0x0059EFB0, int, __cdecl, CrtStrcmpi, (const char *a, const char *b));

// Per-module copy of the FILE service table (slot 0 open, 1 close, 2 read).
typedef struct FilioVtbl FilioVtbl;
RE_VAR(0x006C53F0, FilioVtbl *, g_pcxFilio);
#define g_pcxFilio_slots RE_VIEW(void**, g_pcxFilio)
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
        void *f = ((OpenFn)g_pcxFilio_slots[0])(name, PCX_MODE_STR);
        if (f != NULL) {
            u32 header[32];
            ((ReadFn)g_pcxFilio_slots[2])(f, header, 0x80);
            ((CloseFn)g_pcxFilio_slots[1])(f);
            if ((header[0] & 0xff) == 10)
                return 1;
        }
    }
    return 0;
}
RE_HOOK(0x00539F4D, ImgPcx_Accepts);

// ---- READANIM "auto" reader: service startup/shutdown and the one-shot ReadImage -----------------
#define STR(a) ((char *)(a))
s32 __cdecl ImgAuto_Open(void **handle, const char *name);
s32 __cdecl ImgAuto_GetFrame(void *handle, u8 *pixels, u32 *palette);
void __cdecl ImgAuto_Close(void **handle);

// ---- ImgAuto: Startup acquires the services, Shutdown releases them ----
RE_VAR(0x006C5C08, LecShareHost *, ImgAuto_host);
RE_VAR_DEF(0x006C5C08, 0x4, LecShareHost *, ImgAuto_host);
RE_VAR(0x006C5C0C, void *, ImgAuto_param);
RE_VAR_DEF(0x006C5C0C, 0x4, void *, ImgAuto_param);
RE_VAR(0x006C5C00, MemoryVtbl *, g_rdAutoMem);
RE_VAR_DEF(0x006C5C00, 0x4, MemoryVtbl *, g_rdAutoMem);
RE_VAR(0x006C5C04, void *, g_rdAutoFile);
RE_VAR_DEF(0x006C5C04, 0x4, void *, g_rdAutoFile);
// 0053ca07
s32 __cdecl ImgAuto_Startup(void)
{
    RE_VIEW(void *, g_rdAutoMem) = ImgAuto_host->Acquire(STR(RE_ADDR(0x00637994)), ImgAuto_param);   // "MEMORY.workspace"
    g_rdAutoFile = ImgAuto_host->Acquire(STR(RE_ADDR(0x006379A8)), ImgAuto_param);   // "FILE.io"
    
    if (RE_VIEW(void *, g_rdAutoMem) == 0) {
        ImgAuto_host->Error(STR(RE_ADDR(0x006379B0)));
        return -1;
    }
    else if (g_rdAutoFile == 0) {
        ImgAuto_host->Error(STR(RE_ADDR(0x006379E4)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x0053CA07, ImgAuto_Startup);

// 0053ca84
void __cdecl ImgAuto_Shutdown(void)
{
    ImgAuto_host->Release(RE_VIEW(void *, g_rdAutoMem));
    ImgAuto_host->Release(g_rdAutoFile);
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


// 0053cc53: like the writer dispatcher, but tries every READANIM module twice: pass 0 matches by
// extension, pass 1 by file contents (Accepts(name, pass)).
s32 __cdecl ImgAuto_Open(void **handle, const char *name)
{
    void **h = g_rdAutoMem->Alloc(2 * sizeof(void *), STR(RE_ADDR(0x00637BAC)), 0xfb);
    if (h == 0)
        return -1;
    s32 count = ImgAuto_host->Exists(STR(RE_ADDR(0x00637BD4)));
    for (s32 pass = 0; pass < 2; pass++) {
        for (s32 i = 0; i < count; i++) {
            const char *modName = ImgAuto_host->Enumerate(STR(RE_ADDR(0x00637BE0)), i);
            if (modName == 0)
                continue;
            h[0] = ImgAuto_host->Acquire(STR(RE_ADDR(0x00637BEC)), modName);
            if (h[0] == 0)
                continue;
            ImgReadVtbl *vt = (ImgReadVtbl *)h[0];
            if ((void *)vt != g_imgAutoTable && vt->Accepts(name, pass) != 0) {
                s32 r = vt->Open((void *)&h[1], name);
                if (r == 0) {
                    *handle = h;
                    return 0;
                }
                ImgAuto_host->Release(h[0]);
                g_rdAutoMem->Free(h, STR(RE_ADDR(0x00637C54)), 0x122);
                return r;
            }
            ImgAuto_host->Release(h[0]);
        }
    }
    ImgAuto_host->Error(STR(RE_ADDR(0x00637C00)));
    g_rdAutoMem->Free(h, STR(RE_ADDR(0x00637C2C)), 0x118);
    return -1;
}
RE_HOOK(0x0053CC53, ImgAuto_Open);

// 0053ce03
void __cdecl ImgAuto_Close(void **handle)
{
    void **h = *handle;
    ((ImgReadVtbl *)h[0])->Close((void *)&h[1]);
    ImgAuto_host->Release(h[0]);
    if (*handle != 0)
        g_rdAutoMem->Free(*handle, STR(RE_ADDR(0x00637C7C)), 0x136);
    *handle = 0;
}
RE_HOOK(0x0053CE03, ImgAuto_Close);

// 0053ce98
s32 __cdecl ImgAuto_GetFrame(void *handle, u8 *pixels, u32 *palette)
{
    void **h = handle;
    return ((ImgReadVtbl *)h[0])->GetFrame(h[1], pixels, palette);
}
RE_HOOK(0x0053CE98, ImgAuto_GetFrame);

// ---- numbered file chains (NAME001.EXT, NAME002.EXT, ...) ---------------------------------------
typedef void *(__cdecl * ChainOpenFn)(const char *name, const char *mode);
typedef void(__cdecl * ChainCloseFn)(void *file);

// 0053cf6f: dst = name of the file `n` steps after src: the last run of at least 3 digits that ends
// the name or precedes the extension is incremented by ONE (n only distinguishes 0 = plain copy;
// quirk). Returns 0, -1 if there is no such number, -2 if the result is longer than the original.
s32 __cdecl ImgAuto_ChainName(char *dst, const char *src, s32 n)
{
    if (n == 0) {
        strcpy(dst, src);
        return 0;
    }
    for (s32 i = (s32)strlen(src) - 1; i >= 0; i--) {
        if (src[i] < '0' || src[i] > '9')
            continue;
        if (src[i + 1] != '.' && src[i + 1] != 0)
            continue;
        s32 end = i;
        do {
            i--;
        } while (i >= 0 && src[i] >= '0' && src[i] <= '9');
        s32 start = i + 1;
        if (end - start + 1 < 3)
            continue;
        if (start != 0)
            strncpy(dst, src, (size_t)start);
        dst[start] = 0;
        s32 num;
        sscanf(src + start, "%d", &num);
        sprintf(dst + start, "%0*d", end - start + 1, num + 1);
        if (strlen(dst) > (size_t)(end + 1))
            return -2;
        strcat(dst, src + end + 1);
        return 0;
    }
    return -1;
}
RE_HOOK(0x0053CF6F, ImgAuto_ChainName);

// 0053cec0: how many consecutive files exist, counting `name` as the first (0 if it does not exist).
s32 __cdecl ImgAuto_CountChain(void *fileSvc, const char *name)
{
    char cur[204];
    char next[200];
    s32 count = 0;
    void **svc = (void **)fileSvc;
    strcpy(cur, name);
    while (ImgAuto_ChainName(next, cur, count) == 0) {
        void *f = ((ChainOpenFn)svc[0])(next, "rb");
        if (f == 0)
            break;
        ((ChainCloseFn)svc[1])(f);
        count++;
        strcpy(cur, next);
    }
    return count;
}
RE_HOOK(0x0053CEC0, ImgAuto_CountChain);

RE_VAR_DATA(0x00637900, 0x10, void *[4], g_imgAutoModule,
{
    (void*)ImgAuto_Register, (void*)ImgAuto_Unregister, (void*)ImgAuto_Startup, (void*)ImgAuto_Shutdown,
});

RE_VAR_DATA(0x00637910, 0x1c, void *[7], g_imgAutoTable,
{
    (void*)ImgAuto_Describe, (void*)ImgAuto_Open, (void*)ImgAuto_Close, (void*)ImgAuto_GetInfo, (void*)ImgAuto_GetFrame,
    (void*)ImgAuto_ReadImage, (void*)ImgAuto_Accepts,
});
