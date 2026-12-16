// INSANE "FILIO=insane_stdio": FILIO over the game's C runtime stdio. Bottom of every FILIO chain.
// File assignment provisional ("?stdio.c" in the funcmap; no asserts). 00520a20..00520b30.
// All CRT calls go to the game's own static CRT (its FILE* must not meet ours).

#include "re/hook.h"
#include "Libs/insane/source/FILE/file.h"

#define g_stdioHost      RE_GLOBAL(0x006b90c0, LecShareHost *)
#define g_stdioHostParam RE_GLOBAL(0x006b90c4, void *)
#define g_stdioModule    RE_GLOBAL(0x00634fb8, LecModule)
#define g_stdioFilioVtbl RE_GLOBAL(0x00634fc8, FilioCoreVtbl)

RE_FUNC(0x0059EBF0, void *, __cdecl, crt_fopen, (const char *name, const char *mode));
RE_FUNC(0x0059E9A0, int, __cdecl, crt_fclose, (void *f));
RE_FUNC(0x005A14C0, u32, __cdecl, crt_fread, (void *buf, u32 size, u32 count, void *f));
RE_FUNC(0x0059E740, u32, __cdecl, crt_fwrite, (const void *buf, u32 size, u32 count, void *f));
RE_FUNC(0x005A1010, s32, __cdecl, crt_ftell, (void *f));
RE_FUNC(0x005A1320, int, __cdecl, crt_fseek, (void *f, s32 off, int whence));
RE_FUNC(0x005A2FB0, int, __cdecl, crt_fflush, (void *f));
RE_FUNC(0x005A1DA0, int, __cdecl, crt_remove, (const char *path));

// @ 0x00520a20  Stdio_Register
s32 __cdecl Stdio_Register(LecShareHost *host, void *param)
{
    g_stdioHost = host;
    g_stdioHostParam = param;
    host->Publish((char *)"LECMODULE=insane_stdio", &g_stdioModule);
    g_stdioHost->Publish((char *)"FILIO=insane_stdio", &g_stdioFilioVtbl);
    return 0;
}
RE_HOOK(0x00520A20, Stdio_Register);

// @ 0x00520a61  Stdio_Unregister
void __cdecl Stdio_Unregister(void)
{
    g_stdioHost->Unpublish("FILIO=insane_stdio");
    g_stdioHost->Unpublish("LECMODULE=insane_stdio");
}
RE_HOOK(0x00520A61, Stdio_Unregister);

// @ 0x00520a87  Stdio_Startup
s32 __cdecl Stdio_Startup(void) { return 0; }
RE_HOOK(0x00520A87, Stdio_Startup);

// @ 0x00520a8e  Stdio_Shutdown
void __cdecl Stdio_Shutdown(void) {}
RE_HOOK(0x00520A8E, Stdio_Shutdown);

// @ 0x00520a93  Stdio_Open
// A mode starting with 'w' deletes the file first.
void *__cdecl Stdio_Open(const char *name, const char *mode)
{
    if (*mode == 'w')
        crt_remove(name);
    return crt_fopen(name, mode);
}
RE_HOOK(0x00520A93, Stdio_Open);

// @ 0x00520abf  Stdio_Close
void __cdecl Stdio_Close(void *f) { crt_fclose(f); }
RE_HOOK(0x00520ABF, Stdio_Close);

// @ 0x00520ad0  Stdio_Read
s32 __cdecl Stdio_Read(void *f, void *buf, s32 len) { return (s32)crt_fread(buf, 1, (u32)len, f); }
RE_HOOK(0x00520AD0, Stdio_Read);

// @ 0x00520aeb  Stdio_Write
s32 __cdecl Stdio_Write(void *f, const void *buf, s32 len) { return (s32)crt_fwrite(buf, 1, (u32)len, f); }
RE_HOOK(0x00520AEB, Stdio_Write);

// @ 0x00520b06  Stdio_Tell
s32 __cdecl Stdio_Tell(void *f) { return crt_ftell(f); }
RE_HOOK(0x00520B06, Stdio_Tell);

// @ 0x00520b17  Stdio_Seek
void __cdecl Stdio_Seek(void *f, s32 off, s32 whence) { crt_fseek(f, off, whence); }
RE_HOOK(0x00520B17, Stdio_Seek);

// @ 0x00520b30  Stdio_Flush
void __cdecl Stdio_Flush(void *f) { crt_fflush(f); }
RE_HOOK(0x00520B30, Stdio_Flush);
