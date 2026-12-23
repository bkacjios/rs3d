// Libs/insane/source/image/Writauto.c (file name from the assert strings): ImgWriteAuto image writer: service startup/shutdown, handle close and the one-shot ReadImage/WriteImage entry
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// The module's state lives in the EXE (.bss at 0x6c52xx..0x6c54xx), bound by address. Its service
// tables come from the LecShare host (MEMORY.workspace, FILE.io, ...); slot 1 of both is Free.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/image/image.h"

#define STR(a) ((char *)(a))
typedef void(__cdecl * FreeFn)(void *);                                   // FILE.io +4: close
typedef void(__cdecl * MemFreeFn)(void *, const char *file, s32 line);   // MEMORY.workspace +4: free

static inline void *RdPtr(const void *base, int off)   // handle fields are not 4 aligned
{
    void *p;
    memcpy(&p, (const u8 *)base + off, sizeof p);
    return p;
}

s32 __cdecl ImgWriteAuto_Open(void **handle, const char *name);
s32 __cdecl ImgWriteAuto_WriteFrame(void *handle, InsaneBitmap *bm, u32 *palette);
void __cdecl ImgWriteAuto_Close(void **handle);

// ---- ImgWriteAuto: Startup acquires the services, Shutdown releases them ----
RE_VAR(0x006C52BC, LecShareHost *, ImgWriteAuto_host);
RE_VAR_DEF(0x006C52BC, 0x4, LecShareHost *, ImgWriteAuto_host);
RE_VAR(0x006C52C0, void *, ImgWriteAuto_param);
RE_VAR_DEF(0x006C52C0, 0x4, void *, ImgWriteAuto_param);
RE_VAR(0x006C52B4, MemoryVtbl *, g_wrAutoMem);
RE_VAR_DEF(0x006C52B4, 0x4, MemoryVtbl *, g_wrAutoMem);
RE_VAR(0x006C52B8, void *, g_wrAutoFile);
RE_VAR_DEF(0x006C52B8, 0x4, void *, g_wrAutoFile);
// 00536897
s32 __cdecl ImgWriteAuto_Startup(void)
{
    RE_VIEW(void *, g_wrAutoMem) = ImgWriteAuto_host->Acquire(STR(RE_ADDR(0x006360D4)), ImgWriteAuto_param);   // "MEMORY.workspace"
    g_wrAutoFile = ImgWriteAuto_host->Acquire(STR(RE_ADDR(0x006360E8)), ImgWriteAuto_param);   // "FILE.io"
    
    if (RE_VIEW(void *, g_wrAutoMem) == 0) {
        ImgWriteAuto_host->Error(STR(RE_ADDR(0x006360F0)));
        return -1;
    }
    else if (g_wrAutoFile == 0) {
        ImgWriteAuto_host->Error(STR(RE_ADDR(0x00636124)));
        return -1;
    }
    return 0;
}
RE_HOOK(0x00536897, ImgWriteAuto_Startup);

// 00536914
void __cdecl ImgWriteAuto_Shutdown(void)
{
    ImgWriteAuto_host->Release(RE_VIEW(void *, g_wrAutoMem));
    ImgWriteAuto_host->Release(g_wrAutoFile);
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


// Handle of the dispatcher: [0] the chosen writer's vtable, [1] its open handle (8 bytes, MEMORY.workspace).
// 00536a95: picks the first other WRITEANIM module whose Accepts(name) is true and opens it.
s32 __cdecl ImgWriteAuto_Open(void **handle, const char *name)
{
    void **h = g_wrAutoMem->Alloc(2 * sizeof(void *), STR(RE_ADDR(0x006362B8)), 0xe4);
    if (h == 0)
        return -1;
    s32 count = ImgWriteAuto_host->Exists(STR(RE_ADDR(0x006362E0)));
    for (s32 i = 0; i < count; i++) {
        const char *modName = ImgWriteAuto_host->Enumerate(STR(RE_ADDR(0x006362EC)), i);
        if (modName == 0)
            continue;
        h[0] = ImgWriteAuto_host->Acquire(STR(RE_ADDR(0x006362F8)), modName);
        if (h[0] == 0)
            continue;
        ImgWriteVtbl *vt = (ImgWriteVtbl *)h[0];
        if ((void *)vt != g_imgWriteAutoTable && ((s32(__cdecl *)(const char *))vt->Accepts)(name) != 0) {
            s32 r = vt->Open((void *)&h[1], name);
            if (r == 0) {
                *handle = h;
                return 0;
            }
            ImgWriteAuto_host->Release(h[0]);
            g_wrAutoMem->Free(h, STR(RE_ADDR(0x00636364)), 0x105);
            return r;
        }
        ImgWriteAuto_host->Release(h[0]);
    }
    ImgWriteAuto_host->Error(STR(RE_ADDR(0x0063630C)));
    g_wrAutoMem->Free(h, STR(RE_ADDR(0x0063633C)), 0xfd);
    return -1;
}
RE_HOOK(0x00536A95, ImgWriteAuto_Open);

// 00536c18
void __cdecl ImgWriteAuto_Close(void **handle)
{
    void **h = *handle;
    ((ImgWriteVtbl *)h[0])->Close((void *)&h[1]);
    ImgWriteAuto_host->Release(h[0]);
    if (*handle != 0)
        g_wrAutoMem->Free(*handle, STR(RE_ADDR(0x0063638C)), 0x119);
    *handle = 0;
}
RE_HOOK(0x00536C18, ImgWriteAuto_Close);

// 00536c79: WRITEANIM slot 3, forwarded with the inner handle (the two extra stack words are
// passed on as they are).
s32 __cdecl ImgWriteAuto_Setup(void *handle, s32 a, s32 b, s32 c)
{
    typedef s32(__cdecl * Fn)(void *, s32, s32, s32);
    void **h = handle;
    return ((Fn)((ImgWriteVtbl *)h[0])->Setup)(h[1], a, b, c);
}
RE_HOOK(0x00536C79, ImgWriteAuto_Setup);

// 00536ca5
s32 __cdecl ImgWriteAuto_WriteFrame(void *handle, InsaneBitmap *bm, u32 *palette)
{
    void **h = handle;
    return ((ImgWriteVtbl *)h[0])->WriteFrame(h[1], bm, palette);
}
RE_HOOK(0x00536CA5, ImgWriteAuto_WriteFrame);

// 00536d1b / 00536d4f: slots 7 and 8, forwarded with five further words.
s32 __cdecl ImgWriteAuto_Slot7(void *handle, s32 a, s32 b, s32 c, s32 d, s32 e)
{
    typedef s32(__cdecl * Fn)(void *, s32, s32, s32, s32, s32);
    void **h = handle;
    return ((Fn)((ImgWriteVtbl *)h[0])->unk1c)(h[1], a, b, c, d, e);
}
RE_HOOK(0x00536D1B, ImgWriteAuto_Slot7);
s32 __cdecl ImgWriteAuto_Slot8(void *handle, s32 a, s32 b, s32 c, s32 d, s32 e)
{
    typedef s32(__cdecl * Fn)(void *, s32, s32, s32, s32, s32);
    void **h = handle;
    return ((Fn)((ImgWriteVtbl *)h[0])->unk20)(h[1], a, b, c, d, e);
}
RE_HOOK(0x00536D4F, ImgWriteAuto_Slot8);

RE_VAR_DATA(0x00636038, 0x10, void *[4], g_imgWriteAutoModule,
{
    (void*)ImgWriteAuto_Register, (void*)ImgWriteAuto_Unregister, (void*)ImgWriteAuto_Startup,
    (void*)ImgWriteAuto_Shutdown,
});

RE_VAR_DATA(0x00636048, 0x24, void *[9], g_imgWriteAutoTable,
{
    (void*)ImgWriteAuto_Describe, (void*)ImgWriteAuto_Open, (void*)ImgWriteAuto_Close, (void*)ImgWriteAuto_Setup,
    (void*)ImgWriteAuto_WriteFrame, (void*)ImgWriteAuto_WriteImage, (void*)ImgWriteAuto_Accepts,
    (void*)ImgWriteAuto_Slot7, (void*)ImgWriteAuto_Slot8,
});
