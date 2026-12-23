// INSANE "FILE=insane_stdfile": stdio-like helpers over a FILIO chain.
// File assignment provisional: the original source name is not in the binary (no asserts);
// the funcmap's guess "?stdfile.c" is kept. 0051d2a0..0051d5ad.
//
// The FILE handle is the chained FILIO handle itself; stdfile keeps no per-file state.
// Game wiring: register param "FILIO=insane_cache", so FILE.app -> insane_cache -> insane_bundle
// -> insane_stdio (see decomp/docs/insane_file.md).

#include <stdarg.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/FILE/file.h"

RE_VAR(0x006B898C, LecShareHost *, g_stdfileHost);
RE_VAR_DEF(0x006B898C, 0x4, LecShareHost *, g_stdfileHost);
RE_VAR(0x006B8994, void *, g_stdfileHostParam);
RE_VAR_DEF(0x006B8994, 0x4, void *, g_stdfileHostParam);
RE_VAR(0x006B8990, FilioCoreVtbl *, g_stdfileFilio);
RE_VAR_DEF(0x006B8990, 0x4, FilioCoreVtbl *, g_stdfileFilio);
RE_VAR(0x00634168, LecModule, g_stdfileModule);
RE_VAR(0x00634178, StdFileVtbl, g_stdfileVtbl);

// Game CRT vsprintf (the format may use MSVC-only conversions).
RE_FUNC(0x005A2DD0, int, __cdecl, crt_vsprintf, (char *buf, const char *fmt, va_list args));

// @ 0x0051d2a0  StdFile_Register
s32 __cdecl StdFile_Register(LecShareHost *host, void *param)
{
    g_stdfileHost = host;
    g_stdfileHostParam = param;
    host->Publish((char *)"LECMODULE=insane_stdfile", &g_stdfileModule);
    g_stdfileHost->Publish((char *)"FILE=insane_stdfile", &g_stdfileVtbl);
    return 0;
}
RE_HOOK(0x0051D2A0, StdFile_Register);

// @ 0x0051d2e1  StdFile_Unregister
void __cdecl StdFile_Unregister(void)
{
    g_stdfileHost->Unpublish("FILE=insane_stdfile");
    g_stdfileHost->Unpublish("LECMODULE=insane_stdfile");
}
RE_HOOK(0x0051D2E1, StdFile_Unregister);

// @ 0x0051d307  StdFile_Startup
s32 __cdecl StdFile_Startup(void)
{
    g_stdfileFilio = (FilioCoreVtbl *)g_stdfileHost->Acquire("FILIO.chainto", (const char *)g_stdfileHostParam);
    if (g_stdfileFilio == 0) {
        g_stdfileHost->Error("StdFile Module: Cannot allocate filio services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x0051D307, StdFile_Startup);

// @ 0x0051d349  StdFile_Shutdown
void __cdecl StdFile_Shutdown(void)
{
    g_stdfileHost->Release(g_stdfileFilio);
}
RE_HOOK(0x0051D349, StdFile_Shutdown);

// @ 0x0051d360  StdFile_Open
void *__cdecl StdFile_Open(const char *name, const char *mode) { return g_stdfileFilio->Open(name, mode); }
RE_HOOK(0x0051D360, StdFile_Open);

#if defined(RE_ENHANCEMENTS) || defined(RE_MODERN_RENDERER) || defined(RE_FIXES)   // views changed as they load come from memory (pc/option_pages.c)
FilioCoreVtbl *option_PageFile(void *f);
static FilioCoreVtbl *Filio(void *f)
{
    FilioCoreVtbl *page = option_PageFile(f);
    return page ? page : g_stdfileFilio;
}
#define FILIO(f) Filio(f)
#else
#define FILIO(f) g_stdfileFilio
#endif

// @ 0x0051d378  StdFile_Close
void __cdecl StdFile_Close(void *f) { FILIO(f)->Close(f); }
RE_HOOK(0x0051D378, StdFile_Close);

// @ 0x0051d38d  StdFile_Read
s32 __cdecl StdFile_Read(void *f, void *buf, s32 len) { return FILIO(f)->Read(f, buf, len); }
RE_HOOK(0x0051D38D, StdFile_Read);

// @ 0x0051d3a9  StdFile_Write
s32 __cdecl StdFile_Write(void *f, const void *buf, s32 len) { return FILIO(f)->Write(f, buf, len); }
RE_HOOK(0x0051D3A9, StdFile_Write);

// @ 0x0051d3c5  StdFile_Tell
s32 __cdecl StdFile_Tell(void *f) { return FILIO(f)->Tell(f); }
RE_HOOK(0x0051D3C5, StdFile_Tell);

// @ 0x0051d3da  StdFile_Seek
void __cdecl StdFile_Seek(void *f, s32 off, s32 whence) { FILIO(f)->Seek(f, off, whence); }
RE_HOOK(0x0051D3DA, StdFile_Seek);

// @ 0x0051d3f6  StdFile_Flush
void __cdecl StdFile_Flush(void *f) { FILIO(f)->Flush(f); }
RE_HOOK(0x0051D3F6, StdFile_Flush);

// @ 0x0051d40b  StdFile_Length
// Quirk kept: the original passes the saved position as a stray 4th argument to the end seek
// (harmless for cdecl callees).
s32 __cdecl StdFile_Length(void *f)
{
    s32 pos = FILIO(f)->Tell(f);
    ((void (*)(void *, s32, s32, s32))FILIO(f)->Seek)(f, 0, 2, pos);
    s32 len = FILIO(f)->Tell(f);
    FILIO(f)->Seek(f, pos, 0);
    return len;
}
RE_HOOK(0x0051D40B, StdFile_Length);

s32 __cdecl StdFile_Getc(void *f);

// @ 0x0051d467  StdFile_Gets
// fgets-like. Quirk: when size characters are read without a newline the buffer is not
// NUL-terminated, and a '\n' in the last slot is not terminated either.
char *__cdecl StdFile_Gets(void *f, char *buf, s32 size)
{
    s32 n = 0;
    while (n < size) {
        s32 c = StdFile_Getc(f);
        if (c == -1) {
            if (n == 0)
                return 0;
            buf[n] = '\0';
            return buf;
        }
        buf[n] = (char)c;
        if (c == '\n' && n + 1 < size) {
            buf[n + 1] = '\0';
            return buf;
        }
        n++;
    }
    return buf;
}
RE_HOOK(0x0051D467, StdFile_Gets);

// @ 0x0051d4e2  StdFile_Eof
s32 __cdecl StdFile_Eof(void *f)
{
    s32 pos = StdFile_Tell(f);
    return StdFile_Length(f) <= pos;
}
RE_HOOK(0x0051D4E2, StdFile_Eof);

// @ 0x0051d50c  StdFile_Printf
// Formats into a 500-byte stack buffer (no bound check, as in the original).
void __cdecl StdFile_Printf(void *f, const char *fmt, ...)
{
    char text[500];
    va_list args;
    va_start(args, fmt);
    crt_vsprintf(text, fmt, args);
    va_end(args);
    FILIO(f)->Write(f, text, (s32)strlen(text));
}
RE_HOOK(0x0051D50C, StdFile_Printf);

// @ 0x0051d56d  StdFile_Getc
s32 __cdecl StdFile_Getc(void *f)
{
    u32 c;
    if (FILIO(f)->Read(f, &c, 1) == 0)
        return -1;
    return c & 0xff;
}
RE_HOOK(0x0051D56D, StdFile_Getc);

// @ 0x0051d5ad  StdFile_Putc
s32 __cdecl StdFile_Putc(void *f, s32 c)
{
    if (FILIO(f)->Write(f, &c, 1) == 0)
        return -1;
    return c & 0xff;
}
RE_HOOK(0x0051D5AD, StdFile_Putc);

RE_VAR_DATA(0x00634168, 0x10, LecModule, g_stdfileModule,
{
    (void*)StdFile_Register, (void*)StdFile_Unregister, (void*)StdFile_Startup, (void*)StdFile_Shutdown,
});

RE_VAR_DATA(0x00634178, 0x34, StdFileVtbl, g_stdfileVtbl,
{
    (void*)StdFile_Open, (void*)StdFile_Close, (void*)StdFile_Read, (void*)StdFile_Write, (void*)StdFile_Tell,
    (void*)StdFile_Seek, (void*)StdFile_Flush, (void*)StdFile_Length, (void*)StdFile_Gets, (void*)StdFile_Eof,
    (void*)StdFile_Printf, (void*)StdFile_Getc, (void*)StdFile_Putc,
});
