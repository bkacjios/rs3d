// INSANE whole-file loader "RESOURCE=insane" (Libs/insane/source/RESOURCE/Resource.c,
// original path F:\btm\INSANE\source\RESOURCE\Resource.c).
//
// Resource_Load reads a whole file through FILE.io into a MEMORY.workspace block.
// The funcmap also puts Polyglot_SetOption (00551354) here; it is in resource/Polyglot.c.

#include "re/hook.h"
#include "Libs/insane/source/core.h"

static const char kSrcFile[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Resource.c";

// ---- original globals -------------------------------------------------------------------------
RE_VAR(0x006CF640, MemoryVtbl *, g_resMemory);
RE_VAR_DEF(0x006CF640, 0x4, MemoryVtbl *, g_resMemory);
RE_VAR(0x006CF644, FilioVtbl *, g_resFile);  // "FILE.io"
RE_VAR_DEF(0x006CF644, 0x4, FilioVtbl *, g_resFile);
RE_VAR(0x006CF648, LecShareHost *, g_resHost);
RE_VAR_DEF(0x006CF648, 0x4, LecShareHost *, g_resHost);
RE_VAR(0x006CF64C, void *, g_resHostParam);
RE_VAR_DEF(0x006CF64C, 0x4, void *, g_resHostParam);

RE_VAR(0x006394C8, void *[4], g_resModuleTable);  // LECMODULE=insane_resource
RE_VAR(0x006394D8, void *[2], g_resTable);  // RESOURCE=insane (ResourceVtbl)
#define kNameModule         RE_ARRAY(0x006394E0, char)             // "LECMODULE=insane_resource"
#define kNameResource       RE_ARRAY(0x006394FC, char)             // "RESOURCE=insane"

enum { kErrNoMemory = -0x65, kErrOpen = -0x67 };

// @ 0x005513a0  Resource_Register
s32 __cdecl Resource_Register(LecShareHost *host, void *param)
{
    g_resHost = host;
    g_resHostParam = param;
    host->Publish(kNameModule, g_resModuleTable);
    g_resHost->Publish(kNameResource, g_resTable);
    return 0;
}
RE_HOOK(0x005513A0, Resource_Register);

// @ 0x005513e1  Resource_Unregister
void __cdecl Resource_Unregister(void)
{
    g_resHost->Unpublish("RESOURCE=insane");
    g_resHost->Unpublish("LECMODULE=insane_resource");
}
RE_HOOK(0x005513E1, Resource_Unregister);

// @ 0x00551407  Resource_Startup
s32 __cdecl Resource_Startup(void)
{
    g_resMemory = (MemoryVtbl *)g_resHost->Acquire("MEMORY.workspace", (const char *)g_resHostParam);
    g_resFile = (FilioVtbl *)g_resHost->Acquire("FILE.io", (const char *)g_resHostParam);
    if (!g_resMemory) {
        g_resHost->Error("Resource Module: Cannot allocate memory services.");
        return -1;
    }
    if (!g_resFile) {
        g_resHost->Error("Resource Module: Cannot allocate file services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x00551407, Resource_Startup);

// @ 0x00551484  Resource_Shutdown
void __cdecl Resource_Shutdown(void)
{
    g_resHost->Release(g_resMemory);
    g_resHost->Release(g_resFile);
}
RE_HOOK(0x00551484, Resource_Shutdown);

// @ 0x005514ad  Resource_Load
s32 __cdecl Resource_Load(void **buf, s32 *size, const char *name)
{
    void *f = g_resFile->Open(name, "rb");
    if (!f)
        return kErrOpen;
    g_resFile->Seek(f, 0, 2);
    s32 len = g_resFile->Tell(f);
    if (size)
        *size = len;
    *buf = g_resMemory->Alloc(len, kSrcFile, 0x88);
    if (!*buf) {
        g_resFile->Close(f);
        return kErrNoMemory;
    }
    g_resFile->Seek(f, 0, 0);
    g_resFile->Read(f, *buf, len);
    g_resFile->Close(f);
    return 0;
}
RE_HOOK(0x005514AD, Resource_Load);

// @ 0x00551598  Resource_Free
void __cdecl Resource_Free(void **buf)
{
    if (*buf)
        g_resMemory->Free(*buf, kSrcFile, 0x9E);
    *buf = 0;
}
RE_HOOK(0x00551598, Resource_Free);

RE_VAR_DATA(0x006394C8, 0x10, void *[4], g_resModuleTable,
{
    (void*)Resource_Register, (void*)Resource_Unregister, (void*)Resource_Startup, (void*)Resource_Shutdown,
});

RE_VAR_DATA(0x006394D8, 0x8, void *[2], g_resTable,
{
    (void*)Resource_Load, (void*)Resource_Free,
});
