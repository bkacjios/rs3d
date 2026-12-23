// INSANE "FILIO=insane_zfilio": transparent gzip decompression layer.
// Original path D:\Scoundrel\Libs\insane\source\FILE\zfilio\zfilio.c. 0051e020..0051e665
// (the funcmap gives 0051e5e1/0051e665 to Bundle.c; they are zfilio Seek/Flush).
//
// A read-mode open of a name whose extension is in g_zfilioExts (".gz", plus ".znm" added by the
// game's main) goes through zlib 1.0.9 gzopen, which uses the CRT directly: such files must be
// loose files on disk, not inside a bundle. The uncompressed size is the gzip ISIZE trailer, read
// through the chained FILIO. Everything else is forwarded to the chain ("FILIO.chainto";
// game: insane_bundle). No shipped file uses the format (see decomp/docs/insane_file.md).
// zlib is vendor code: called by address, never decompiled.

#include <stdarg.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/FILE/file.h"

static const char kSrcFile[] = "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\zfilio\\zfilio.c";
enum { kMaxExts = 50 };

RE_VAR(0x006B89B0, LecShareHost *, g_zfilioHost);
RE_VAR_DEF(0x006B89B0, 0x4, LecShareHost *, g_zfilioHost);
RE_VAR(0x006B89B8, void *, g_zfilioHostParam);
RE_VAR_DEF(0x006B89B8, 0x4, void *, g_zfilioHostParam);
typedef struct GameFile GameFile;
RE_VAR(0x00708690, GameFile *, g_zfilioFilio);
RE_VAR_DEF(0x00708690, 0x4, GameFile *, g_zfilioFilio);
#define g_zfilioFilio_FilioCoreVtbl RE_VIEW(FilioCoreVtbl *, g_zfilioFilio)
RE_VAR(0x006B89AC, MemoryVtbl *, g_zfilioMemory);
RE_VAR_DEF(0x006B89AC, 0x4, MemoryVtbl *, g_zfilioMemory);
RE_VAR(0x006B89B4, VirthercVtbl *, g_zfilioDebugOut);
RE_VAR_DEF(0x006B89B4, 0x4, VirthercVtbl *, g_zfilioDebugOut);
#define g_zfilioExtCount   RE_GLOBAL(0x00634498, s32)
RE_VAR(0x006344A0, const char *[50], g_zfilioExts);
#define g_zfilioDebugFlags RE_GLOBAL(0x00634568, u32)
RE_VAR(0x00634570, LecModule, g_zfilioModule);
RE_VAR(0x00634580, FilioCoreVtbl, g_zfilioFilioVtbl);

// zlib 1.0.9 (vendor) and game CRT.
RE_FUNC(0x005211E4, void *, __cdecl, gzopen, (const char *path, const char *mode));
RE_FUNC(0x005224A2, int, __cdecl, gzclose, (void *file));
RE_FUNC(0x00521A4B, int, __cdecl, gzread, (void *file, void *buf, unsigned len));
RE_FUNC(0x00521E08, int, __cdecl, gzwrite, (void *file, const void *buf, unsigned len));
RE_FUNC(0x00522148, long, __cdecl, gzseek, (void *file, long off, int whence));
RE_FUNC(0x00521FB7, int, __cdecl, gzflush, (void *file, int flush));
RE_FUNC(0x0059EFB0, int, __cdecl, crt_stricmp, (const char *a, const char *b));

// @ 0x0051e020  Zfilio_Register
s32 __cdecl Zfilio_Register(LecShareHost *host, void *param)
{
    g_zfilioHost = host;
    g_zfilioHostParam = param;
    host->Publish((char *)"LECMODULE=insane_zfilio", &g_zfilioModule);
    g_zfilioHost->Publish((char *)"FILIO=insane_zfilio", &g_zfilioFilioVtbl);
    return 0;
}
RE_HOOK(0x0051E020, Zfilio_Register);

// @ 0x0051e061  Zfilio_Config
// Tag list (tag, value)..., 0-terminated. Tag 1: add a compressed-file extension.
// An unknown tag returns -1. Quirk: past 50 extensions the value is not skipped, so it is then
// read as the next tag.
s32 __cdecl Zfilio_Config(s32 tag, ...)
{
    va_list args;
    va_start(args, tag);
    while (tag != 0) {
        if (tag != 1) {
            va_end(args);
            return -1;
        }
        if (g_zfilioExtCount < kMaxExts) {
            g_zfilioExts[g_zfilioExtCount] = va_arg(args, const char *);
            g_zfilioExtCount++;
        } else if (g_zfilioDebugOut != 0) {
            g_zfilioDebugOut->Printf("Too many zfilio extension set");
        }
        tag = va_arg(args, s32);
    }
    va_end(args);
    return 0;
}
RE_HOOK(0x0051E061, Zfilio_Config);

// @ 0x0051e0f6  Zfilio_Unregister
void __cdecl Zfilio_Unregister(void)
{
    g_zfilioHost->Unpublish("FILIO=insane_zfilio");
    g_zfilioHost->Unpublish("LECMODULE=insane_zfilio");
}
RE_HOOK(0x0051E0F6, Zfilio_Unregister);

// @ 0x0051e11c  Zfilio_Startup
s32 __cdecl Zfilio_Startup(void)
{
    const char *cfg = (const char *)g_zfilioHostParam;
    g_zfilioFilio_FilioCoreVtbl = (FilioCoreVtbl *)g_zfilioHost->Acquire("FILIO.chainto", cfg);
    g_zfilioMemory = (MemoryVtbl *)g_zfilioHost->Acquire("MEMORY.buffers", cfg);
    g_zfilioDebugOut = (VirthercVtbl *)g_zfilioHost->Acquire("VIRTHERC.debug", cfg);
    if (g_zfilioFilio_FilioCoreVtbl == 0) {
        g_zfilioHost->Error("Zfile Module: Cannot allocate filio services.");
        return -1;
    }
    if (g_zfilioMemory == 0) {
        g_zfilioHost->Error("Zfile Module: Cannot allocate memory services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x0051E11C, Zfilio_Startup);

// @ 0x0051e1b5  Zfilio_Shutdown
void __cdecl Zfilio_Shutdown(void)
{
    g_zfilioHost->Release(g_zfilioFilio);
    g_zfilioHost->Release(g_zfilioMemory);
    if (g_zfilioDebugOut != 0)
        g_zfilioHost->Release(g_zfilioDebugOut);
}
RE_HOOK(0x0051E1B5, Zfilio_Shutdown);

static bool IsReadOnlyMode(const char *mode)
{
    return (mode[0] == 'r' || mode[0] == 'R') && mode[1] != '+' && (mode[1] == '\0' || mode[2] != '+');
}

// @ 0x0051e1fa  Zfilio_Open
ZFile *__cdecl Zfilio_Open(const char *name, const char *mode)
{
    ZFile *f = (ZFile *)g_zfilioMemory->Alloc(sizeof(ZFile), kSrcFile, 0xd3);
    if (f == 0) {
        if (g_zfilioDebugOut != 0 && (g_zfilioDebugFlags & 1))
            g_zfilioDebugOut->Printf("Zfile Memory Alloc fail");
        return 0;
    }
    f->h = 0;
    f->isGz = 0;
    if (IsReadOnlyMode(mode)) {
        for (s32 i = 0; i < g_zfilioExtCount; i++) {
            const char *ext = strrchr(name, '.');
            if (ext != 0 && crt_stricmp(ext, g_zfilioExts[i]) == 0) {
                f->h = gzopen(name, mode);
                if (f->h != 0) {
                    f->isGz = 1;
                    f->gzPos = 0;
                    f->pos = 0;
                    // gzip ISIZE: last 4 bytes, little endian. Quirk: the chained open is not checked.
                    s32 size;
                    void *raw = g_zfilioFilio_FilioCoreVtbl->Open(name, mode);
                    g_zfilioFilio_FilioCoreVtbl->Seek(raw, -4, 2);
                    g_zfilioFilio_FilioCoreVtbl->Read(raw, &size, 4);
                    f->size = size;
                    g_zfilioFilio_FilioCoreVtbl->Close(raw);
                    return f;
                }
                break; // gzopen failed: fall back to the chain
            }
        }
    }
    f->h = g_zfilioFilio_FilioCoreVtbl->Open(name, mode);
    if (f->h == 0) {
        g_zfilioMemory->Free(f, kSrcFile, 0x10a);
        return 0;
    }
    return f;
}
RE_HOOK(0x0051E1FA, Zfilio_Open);

// @ 0x0051e3f9  Zfilio_Close
void __cdecl Zfilio_Close(ZFile *f)
{
    if (f->h != 0) {
        if (f->isGz == 0)
            g_zfilioFilio_FilioCoreVtbl->Close(f->h);
        else
            gzclose(f->h);
    }
    if (f != 0)
        g_zfilioMemory->Free(f, kSrcFile, 0x124);
}
RE_HOOK(0x0051E3F9, Zfilio_Close);

// @ 0x0051e460  Zfilio_Read
// gz: seeks only when the logical position moved; positions advance by len even on a short read.
s32 __cdecl Zfilio_Read(ZFile *f, void *buf, s32 len)
{
    s32 got = 0;
    if (f->h != 0) {
        if (f->isGz == 0) {
            got = g_zfilioFilio_FilioCoreVtbl->Read(f->h, buf, len);
        } else {
            if (f->gzPos != f->pos) {
                gzseek(f->h, f->pos, 0);
                f->gzPos = f->pos;
            }
            got = gzread(f->h, buf, (unsigned)len);
            f->gzPos += len;
            f->pos += len;
        }
    }
    return got;
}
RE_HOOK(0x0051E460, Zfilio_Read);

// @ 0x0051e515  Zfilio_Write
s32 __cdecl Zfilio_Write(ZFile *f, const void *buf, s32 len)
{
    s32 put = 0;
    if (f->h != 0) {
        if (f->isGz == 0) {
            put = g_zfilioFilio_FilioCoreVtbl->Write(f->h, buf, len);
        } else {
            put = gzwrite(f->h, buf, (unsigned)len);
            f->gzPos += len;
            f->pos += len;
        }
    }
    return put;
}
RE_HOOK(0x0051E515, Zfilio_Write);

// @ 0x0051e596  Zfilio_Tell
s32 __cdecl Zfilio_Tell(ZFile *f)
{
    if (f->h == 0)
        return 0;
    if (f->isGz == 0)
        return g_zfilioFilio_FilioCoreVtbl->Tell(f->h);
    return f->pos;
}
RE_HOOK(0x0051E596, Zfilio_Tell);

// @ 0x0051e5e1  Zfilio_Seek
// gz: only the logical position changes (unclamped); END is relative to the ISIZE size.
void __cdecl Zfilio_Seek(ZFile *f, s32 off, s32 whence)
{
    if (f->h == 0)
        return;
    if (f->isGz == 0)
        g_zfilioFilio_FilioCoreVtbl->Seek(f->h, off, whence);
    else if (whence == 0)
        f->pos = off;
    else if (whence == 1)
        f->pos += off;
    else if (whence == 2)
        f->pos = f->size + off;
}
RE_HOOK(0x0051E5E1, Zfilio_Seek);

// @ 0x0051e665  Zfilio_Flush
void __cdecl Zfilio_Flush(ZFile *f)
{
    if (f->h == 0)
        return;
    if (f->isGz == 0)
        g_zfilioFilio_FilioCoreVtbl->Flush(f->h);
    else
        gzflush(f->h, 4); // Z_FINISH
}
RE_HOOK(0x0051E665, Zfilio_Flush);

RE_VAR_DATA(0x006344A0, 0xc8, const char *[50], g_zfilioExts,
{
    ".gz",
});

RE_VAR_DATA(0x00634570, 0x10, LecModule, g_zfilioModule,
{
    (void*)Zfilio_Register, (void*)Zfilio_Unregister, (void*)Zfilio_Startup, (void*)Zfilio_Shutdown,
});

RE_VAR_DATA(0x00634580, 0x1c, FilioCoreVtbl, g_zfilioFilioVtbl,
{
    (void*)Zfilio_Open, (void*)Zfilio_Close, (void*)Zfilio_Read, (void*)Zfilio_Write, (void*)Zfilio_Tell,
    (void*)Zfilio_Seek, (void*)Zfilio_Flush,
});
