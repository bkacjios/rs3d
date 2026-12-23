// INSANE bundle file system: Libs/insane/source/FILE/Bundle.c
// (original path D:\Scoundrel\Libs\insane\source\FILE\Bundle.c)
//
// A FILIO service ("FILIO=insane_bundle") layered over a lower FILIO ("FILIO.chainto").
// At startup every BUNDLE.nnn in the current directory contributes its BNHD index (hash table +
// directory). Entry data (BNDT) is read on demand from the first search directory whose copy of
// the bundle is long enough; only one bundle data file is open at a time.
// Format details and lookup order: decomp/docs/formats.md.
//
// Types: decomp/src/Libs/insane/source/insane.h (mirror of types/70_lecshare.h, 71_bundle.h).

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"

static const char kSrcFile[] = "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Bundle.c";

enum { kDebugTraceOpens = 0x80000 };
enum { kMaxSearchDirs = 5, kMaxBundles = 50 };

// ---- original globals (all still used by the EXE) -----------------------------------------
RE_VAR(0x006B89C4, LecShareHost *, g_bundleHost);
RE_VAR_DEF(0x006B89C4, 0x4, LecShareHost *, g_bundleHost);
RE_VAR(0x006B8DC8, void *, g_bundleHostParam);
RE_VAR_DEF(0x006B8DC8, 0x4, void *, g_bundleHostParam);
RE_VAR(0x006B89C8, FilioVtbl *, g_bundleFilio);  // chained lower FILIO
RE_VAR_DEF(0x006B89C8, 0x4, FilioVtbl *, g_bundleFilio);
RE_VAR(0x006B89C0, MemoryVtbl *, g_bundleMemory);
RE_VAR_DEF(0x006B89C0, 0x4, MemoryVtbl *, g_bundleMemory);
RE_VAR(0x006B89CC, VirthercVtbl *, g_bundleDebugOut);
RE_VAR_DEF(0x006B89CC, 0x4, VirthercVtbl *, g_bundleDebugOut);
#define g_bundleDebugFlags      RE_GLOBAL(0x006B8DCC, u32)
RE_VAR(0x006B8DB8, LecList, g_bundleList);
RE_VAR_DEF(0x006B8DB8, 0x10, LecList, g_bundleList);
#define g_bundleSearchDirs      RE_ARRAY(0x006B89D0, BundleDirPath)      // [5]; [0] = "" (current dir)
#define g_bundleSearchDirCount  RE_GLOBAL(0x00634838, s32)           // initial 1
#define g_bundleNameFormat      RE_ARRAY(0x00634770, char)           // "BUNDLE.%03d"
#define g_bundleBaseDir         RE_ARRAY(0x006B8DD0, char)           // [200]
#define g_bundleLogName         RE_ARRAY(0x006B8E98, char)           // [264]
RE_VAR(0x006B8FA0, void *, g_bundleLogFile);
RE_VAR_DEF(0x006B8FA0, 0x4, void *, g_bundleLogFile);
#define g_bundleLooseDir        RE_ARRAY(0x006B8FA8, char)           // [200]
RE_VAR(0x00634768, BundleDiskSwapFn, g_bundleDiskSwapFn);  // default Bundle_AskInsertDisk
#define g_bundleEmptyString     RE_ARRAY(0x006B9070, char)
typedef char BundleDirPath[200];

// Interface names: Publish strips whitespace in place, so pass the EXE's own (writable) strings.
#define kStrModuleName   RE_ARRAY(0x006348A8, char)  // "LECMODULE=insane_bundle"
#define kStrDebugName    RE_ARRAY(0x006348C0, char)  // "DEBUG=insane_bundle"
#define kStrFilioName    RE_ARRAY(0x006348D4, char)  // "FILIO=insane_bundle"
#define kStrFilioName2   RE_ARRAY(0x006348E8, char)  // copies used by Bundle_Unregister
#define kStrDebugName2   RE_ARRAY(0x006348FC, char)
#define kStrModuleName2  RE_ARRAY(0x00634910, char)

// Interface tables in the EXE (their entries point at the hooked originals).
RE_VAR(0x00634840, void *[4], g_bundleModuleTable);  // LECMODULE=insane_bundle
RE_VAR(0x00634850, void *[8], g_bundleFilioTable);  // FILIO=insane_bundle
RE_VAR(0x00634870, void *[3], g_bundleDebugTable);  // DEBUG=insane_bundle

// LecList helpers (?memory.c) and the game's CRT.
RE_FUNC(0x00550A90, void, __cdecl, LecList_Init, (LecList *list));
RE_FUNC(0x00550ABD, void, __cdecl, LecList_Insert, (LecNode *node, void *where, s32 toTail));
RE_FUNC(0x00550B29, void, __cdecl, LecList_Remove, (LecNode *node));
RE_FUNC(0x005A2560, int, __cdecl, game_printf, (const char *fmt, ...));
RE_FUNC(0x005A4340, int, __cdecl, game_getch, ());

#define TRACE(...) \
    do { if (g_bundleDebugOut && (g_bundleDebugFlags & kDebugTraceOpens)) g_bundleDebugOut->Printf(__VA_ARGS__); } while (0)

static inline u32 ReadBE32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static inline LecNode *ListEnd(LecList *l) { return (LecNode *)&l->last; } // tail sentinel

// @ 0x0051e6b0  Bundle_AskInsertDisk
// Default disk-swap callback. Returns nonzero (give up) when the answer is 'f'.
s32 Bundle_AskInsertDisk(s32 bundleIndex)
{
    game_printf("Please insert Disk %d, (R)etry?", bundleIndex + 1);
    return game_getch() == 'f';
}

// @ 0x0051e6d8  Bundle_Register
s32 Bundle_Register(LecShareHost *host, void *param)
{
    g_bundleHost = host;
    g_bundleHostParam = param;
    for (s32 i = 0; i < kMaxSearchDirs; i++)
        g_bundleSearchDirs[i][0] = '\0';
    g_bundleSearchDirCount = 1; // dir 0 = "" = current directory
    g_bundleHost->Publish(kStrModuleName, g_bundleModuleTable);
    g_bundleHost->Publish(kStrDebugName, g_bundleDebugTable);
    g_bundleHost->Publish(kStrFilioName, g_bundleFilioTable);
    return 0;
}

// @ 0x0051e765  Bundle_Config
// Tag/value list terminated by tag 0. Unknown tag: -1.
s32 Bundle_Config(s32 tag, ...)
{
    va_list ap;
    va_start(ap, tag);
    while (tag != 0) {
        switch (tag) {
        case 1: strcpy(g_bundleNameFormat, va_arg(ap, const char *)); break;
        case 2: strcpy(g_bundleBaseDir, va_arg(ap, const char *)); break;
        case 3: strcpy(g_bundleLogName, va_arg(ap, const char *)); break;
        case 4: g_bundleDiskSwapFn = va_arg(ap, BundleDiskSwapFn); break;
        case 5: strcpy(g_bundleLooseDir, va_arg(ap, const char *)); break;
        case 6: strcpy(g_bundleSearchDirs[g_bundleSearchDirCount++], va_arg(ap, const char *)); break; // no bound check
        default: va_end(ap); return -1;
        }
        tag = va_arg(ap, s32);
    }
    va_end(ap);
    return 0;
}

// @ 0x0051e8b4  Bundle_Unregister
void Bundle_Unregister(void)
{
    g_bundleHost->Unpublish(kStrFilioName2);
    g_bundleHost->Unpublish(kStrDebugName2);
    g_bundleHost->Unpublish(kStrModuleName2);
}

// @ 0x0051e8eb  Bundle_Startup
// Loads the BNHD of BUNDLE.000.. until a number fails to open.
s32 Bundle_Startup(void)
{
    g_bundleFilio = (FilioVtbl *)g_bundleHost->Acquire("FILIO.chainto", (const char *)g_bundleHostParam);
    g_bundleMemory = (MemoryVtbl *)g_bundleHost->Acquire("MEMORY.buffers", (const char *)g_bundleHostParam);
    g_bundleDebugOut = (VirthercVtbl *)g_bundleHost->Acquire("VIRTHERC.debug", (const char *)g_bundleHostParam);
    if (!g_bundleFilio) {
        g_bundleHost->Error("Bundle Module: Cannot allocate filio services.\n");
        return -1;
    }
    if (!g_bundleMemory) {
        g_bundleHost->Error("Bundle Module: Cannot allocate memory services.\n");
        return -1;
    }

    LecList_Init(&g_bundleList);
    for (s32 n = 0; n < kMaxBundles; n++) {
        char name[200];
        sprintf(name, g_bundleNameFormat, n);
        void *f = g_bundleFilio->Open(name, "rb");
        if (!f)
            break;

        u8 head[16]; // "BUND" size "BNHD" size, big-endian
        g_bundleFilio->Read(f, head, 16);
        if (ReadBE32(head) == 0x42554E44u /* 'BUND' */) {
            u32 hdrSize = ReadBE32(head + 12);
            BundleInfo *b = (BundleInfo *)g_bundleMemory->Alloc(hdrSize + sizeof(BundleInfo), kSrcFile, 0x116);
            if (!b) {
                g_bundleHost->Error("Bundle Module: Cannot allocate memory for Bundle Header.\n");
            } else {
                g_bundleFilio->Read(f, (u8 *)b + sizeof(BundleInfo), hdrSize);
                LecList_Insert(&b->node, ListEnd(&g_bundleList), 1);
                b->index = n;
                strcpy(b->fileName, name);
                b->hdr = (BundleHeader *)((u8 *)b + sizeof(BundleInfo));
                b->buckets = (u16 *)((u8 *)b->hdr + sizeof(BundleHeader));
                b->dir = (BundleDirEntry *)(b->buckets + b->hdr->bucketCount);
                b->dataOffset = hdrSize + 0x18; // after BUND/BNHD heads, BNHD payload, BNDT head
                b->hashMask = (u16)b->hdr->bucketCount - 1;
                b->file = 0;
                b->filePos = -1;
            }
        } else {
            g_bundleHost->Error("Bundle Module: Invalid Bundle file found.\n");
        }
        g_bundleFilio->Close(f);
    }

    if (g_bundleLogName[0] != '\0')
        g_bundleLogFile = g_bundleFilio->Open(g_bundleLogName, "wt");
    return 0;
}

// @ 0x0051ebd3  Bundle_Shutdown
void Bundle_Shutdown(void)
{
    if (g_bundleLogFile) {
        g_bundleFilio->Close(g_bundleLogFile);
        g_bundleLogFile = 0;
    }
    // Note: open bundle data files are not closed here.
    while (g_bundleList.first != ListEnd(&g_bundleList)) {
        LecNode *n = g_bundleList.first;
        LecList_Remove(n);
        if (n)
            g_bundleMemory->Free(n, kSrcFile, 0x159);
    }
    g_bundleHost->Release(g_bundleFilio);
    g_bundleHost->Release(g_bundleMemory);
    if (g_bundleDebugOut)
        g_bundleHost->Release(g_bundleDebugOut);
}

// @ 0x0051ec8a  Bundle_FindLastDataBundle
// Highest bundle number 0..9 in the current dir whose BUND chunk is more than its BNHD + 100
// bytes, i.e. which also holds BNDT data. -1 if none.
s32 Bundle_FindLastDataBundle(void)
{
    s32 last = -1;
    for (s32 n = 0; n < 10; n++) {
        char name[52];
        sprintf(name, g_bundleNameFormat, n);
        void *f = g_bundleFilio->Open(name, "rb");
        if (f) {
            u8 head[16];
            g_bundleFilio->Read(f, head, 16); // reads into the name buffer in the original
            if (ReadBE32(head + 12) + 100 < ReadBE32(head + 4))
                last = n;
            g_bundleFilio->Close(f);
        }
    }
    return last;
}

// Builds the lookup path: base dir for relative names, "\\" collapsed. Returns the path without drive.
static char *Bundle_MakePath(char *buf, const char *name)
{
    if (name[0] == '\\' || name[1] == ':')
        buf[0] = '\0';
    else
        strcpy(buf, g_bundleBaseDir);
    size_t out = strlen(buf);
    for (u32 i = 0;; i++) {
        if (name[i] != '\\' || name[i + 1] != '\\')
            buf[out++] = name[i];
        if (name[i] == '\0')
            break;
    }
    return buf + (buf[1] == ':' ? 2 : 0);
}

u32 Bundle_HashName(const char *name, const BundleHeader *hdr);
s32 Bundle_OpenDataFile(BundleInfo *b);

// @ 0x0051ed88  Bundle_Open
BundleFile *Bundle_Open(const char *name, const char *mode)
{
    s32 lastDataBundle = -1;

    if (strcmp(name, "$PRE_DISK_SWAP$") == 0) {
        for (LecNode *n = g_bundleList.first; n != ListEnd(&g_bundleList); n = n->succ) {
            BundleInfo *b = (BundleInfo *)n;
            if (b->file) {
                g_bundleFilio->Close(b->file);
                b->file = 0;
            }
        }
        TRACE("Closing all bundles\n");
        return 0;
    }

    BundleFile *bf = (BundleFile *)g_bundleMemory->Alloc(sizeof(BundleFile), kSrcFile, 0x1ca);
    if (!bf) {
        TRACE("Bundler Memory Alloc fail");
        return 0;
    }
    bf->raw = 0;

    char path[204];
    // 1. Loose-file override directory.
    if (g_bundleLooseDir[0] != '\0') {
        char *rel = Bundle_MakePath(path, name);
        char loose[200];
        strcpy(loose, g_bundleLooseDir);
        strcat(loose, rel);
        bf->raw = g_bundleFilio->Open(loose, mode);
        if (bf->raw) {
            TRACE("Open Unbundled '%s': %s\n", mode, name);
            return bf;
        }
    }

    // 2. Bundles, read-only modes only ("r"/"rb"/"R", not "r+"/"rb+").
    if (g_bundleList.first != ListEnd(&g_bundleList) && (mode[0] == 'r' || mode[0] == 'R') &&
        mode[1] != '+' && (mode[1] == '\0' || mode[2] != '+')) {
        char *rel = Bundle_MakePath(path, name);
        u32 hash = 0;
        BundleInfo *b = 0;
        // Original prints the hash and mask before either is set (uninitialized locals).
        TRACE("Looking for file '%s' Hash=%hx\n", rel, 0);
        if (g_bundleLogFile) {
            g_bundleFilio->Write(g_bundleLogFile, rel, strlen(rel));
            g_bundleFilio->Write(g_bundleLogFile, "\n", strlen("\n"));
        }
        // All bundles share the hash function, so the first bundle's header selects it.
        if (g_bundleList.first != ListEnd(&g_bundleList))
            hash = Bundle_HashName(rel, ((BundleInfo *)g_bundleList.first)->hdr);

        // Without any open data file, prefer the last bundle that holds data in the current dir.
        for (b = (BundleInfo *)g_bundleList.first; (LecNode *)b != ListEnd(&g_bundleList) && b->file == 0;
             b = (BundleInfo *)b->node.succ) {
        }
        if ((LecNode *)b == ListEnd(&g_bundleList))
            lastDataBundle = Bundle_FindLastDataBundle();

        // Pass 0: bundle with open data file; 1: lastDataBundle; 2: the rest.
        for (s32 pass = 0; pass < 3; pass++) {
            for (b = (BundleInfo *)g_bundleList.first; (LecNode *)b != ListEnd(&g_bundleList);
                 b = (BundleInfo *)b->node.succ) {
                bool take = (pass == 0 && b->file != 0) ||
                            (pass == 1 && b->file == 0 && b->index == lastDataBundle) ||
                            (pass == 2 && b->file == 0 && b->index != lastDataBundle);
                if (!take)
                    continue;

                const u8 key = b->hdr->nameKey;
                u8 encoded[204];
                for (size_t i = 0;; i++) {
                    encoded[i] = (u8)toupper(rel[i]) ^ key;
                    if (rel[i] == '\0')
                        break;
                }
                s32 first = b->buckets ? b->buckets[hash & b->hashMask] : 0;
                // Linear scan from the bucket's first entry to the end of the directory.
                for (s32 e = first; e < (s32)b->hdr->entryCount; e++) {
                    const u8 *stored = (const u8 *)b->dir[e].name;
                    size_t i = 0;
                    while (encoded[i] != key && stored[i] != key && stored[i] == encoded[i])
                        i++;
                    if (encoded[i] == key && stored[i] == key) {
                        bf->pos = 0; // field 1 doubles as position for bundled files
                        bf->bundle = b;
                        bf->entry = &b->dir[e];
                        return bf;
                    }
                }
            }
        }
    }

    // 3. Plain file through the chained FILIO.
    bf->raw = g_bundleFilio->Open(name, mode);
    if (!bf->raw) {
        TRACE("Cannot find '%s': %s\n", mode, name);
        g_bundleMemory->Free(bf, kSrcFile, 0x293);
        return 0;
    }
    TRACE("Open Unbundled '%s': %s\n", mode, name);
    return bf;
}

// @ 0x0051f621  Bundle_HashName
u32 Bundle_HashName(const char *name, const BundleHeader *hdr)
{
    u32 h = (u32)strlen(name);
    if (hdr->hashType == 0) {
        for (s32 i = 0; name[i] != '\0'; i++)
            h += toupper(name[i]);
    } else {
        u32 s = 0xABCD;
        for (s32 i = 0; name[i] != '\0'; i++) {
            s = s * 37 + toupper(name[i]);
            h ^= s;
        }
    }
    return h;
}

// @ 0x0051f6d7  Bundle_Close
void Bundle_Close(BundleFile *f)
{
    if (f->raw)
        g_bundleFilio->Close(f->raw);
    if (f)
        g_bundleMemory->Free(f, kSrcFile, 0x2ac);
}

// @ 0x0051f725  Bundle_Read
s32 Bundle_Read(BundleFile *f, void *buf, s32 len)
{
    if (f->raw)
        return g_bundleFilio->Read(f->raw, buf, len);

    if (f->entry->size < f->pos + len)
        len = f->entry->size - f->pos;
    if (len < 1)
        return 0;

    BundleInfo *b = f->bundle;
    if (b->file == 0 && Bundle_OpenDataFile(b) != 0)
        return 0;
    s32 want = b->dataOffset + f->entry->offset + f->pos;
    if (b->filePos != want) {
        b->filePos = want;
        g_bundleFilio->Seek(b->file, b->filePos, 0);
    }
    s32 got = g_bundleFilio->Read(b->file, buf, len);
    b->filePos += got;
    f->pos += got;
    return got;
}

// @ 0x0051f86c  Bundle_Write
s32 Bundle_Write(BundleFile *f, const void *buf, s32 len)
{
    if (f->raw == 0)
        return 0;
    return g_bundleFilio->Write(f->raw, buf, len);
}

// @ 0x0051f89f  Bundle_Tell
s32 Bundle_Tell(BundleFile *f)
{
    if (f->raw == 0)
        return f->pos;
    return g_bundleFilio->Tell(f->raw);
}

// @ 0x0051f8cf  Bundle_Seek
void Bundle_Seek(BundleFile *f, s32 off, s32 whence)
{
    if (f->raw) {
        g_bundleFilio->Seek(f->raw, off, whence);
        return;
    }
    if (whence == 0)
        f->pos = off;
    else if (whence == 1)
        f->pos += off;
    else if (whence == 2)
        f->pos = f->entry->size + off;
    if (f->pos < 0)
        f->pos = 0;
    if (f->entry->size < f->pos)
        f->pos = f->entry->size;
}

// @ 0x0051f989  Bundle_Flush
void Bundle_Flush(BundleFile *f)
{
    if (f->raw)
        g_bundleFilio->Flush(f->raw);
}

// @ 0x0051f9b1  Bundle_DebugDescribe
const char *Bundle_DebugDescribe(s32 what)
{
    if (what == 0) return "File Bundler";
    if (what == 1) return "Insane File-bundler Debug.";
    if (what == 2) return "The debugging interface for the Insance file-bundling system."; // sic
    return g_bundleEmptyString;
}

// @ 0x0051f9ed  Bundle_DebugSetFlags
void Bundle_DebugSetFlags(u32 flags) { g_bundleDebugFlags = flags; }

// @ 0x0051f9fa  Bundle_DebugGetFlags
u32 Bundle_DebugGetFlags(void) { return g_bundleDebugFlags; }

// @ 0x0051fa04  Bundle_OpenDataFile
// Opens the copy of bundle b that holds its BNDT data. Closes every other open bundle first.
s32 Bundle_OpenDataFile(BundleInfo *b)
{
    if (b->file != 0)
        return 0;

    for (LecNode *n = g_bundleList.first; n != ListEnd(&g_bundleList); n = n->succ) {
        BundleInfo *o = (BundleInfo *)n;
        if (o->file) {
            g_bundleFilio->Close(o->file);
            o->file = 0;
        }
    }

    s32 attempt = 0;
    do {
        for (s32 d = 0; d < g_bundleSearchDirCount; d++) {
            char path[264];
            sprintf(path, "%s%s", g_bundleSearchDirs[d], b->fileName);
            b->file = g_bundleFilio->Open(path, "rb");
            if (b->file) {
                TRACE("Opening bundle %s\n", path);
                g_bundleFilio->Seek(b->file, 0, 2);
                b->filePos = g_bundleFilio->Tell(b->file);
                // An index-only copy (BNHD without BNDT) is too short: try the next dir.
                if (b->dataOffset < b->filePos)
                    return 0;
                g_bundleFilio->Close(b->file);
                b->file = 0;
            }
        }
        TRACE("Failed Opening bundle %s", b->fileName);
    } while (g_bundleDiskSwapFn(b->index, attempt++) == 0);
    return -1;
}

// ---- hooks ----------------------------------------------------------------------------------
RE_HOOK(0x0051E6B0, Bundle_AskInsertDisk);
RE_HOOK(0x0051E6D8, Bundle_Register);
RE_HOOK(0x0051E765, Bundle_Config);
RE_HOOK(0x0051E8B4, Bundle_Unregister);
RE_HOOK(0x0051E8EB, Bundle_Startup);
RE_HOOK(0x0051EBD3, Bundle_Shutdown);
RE_HOOK(0x0051EC8A, Bundle_FindLastDataBundle);
RE_HOOK(0x0051ED88, Bundle_Open);
RE_HOOK(0x0051F621, Bundle_HashName);
RE_HOOK(0x0051F6D7, Bundle_Close);
RE_HOOK(0x0051F725, Bundle_Read);
RE_HOOK(0x0051F86C, Bundle_Write);
RE_HOOK(0x0051F89F, Bundle_Tell);
RE_HOOK(0x0051F8CF, Bundle_Seek);
RE_HOOK(0x0051F989, Bundle_Flush);
RE_HOOK(0x0051F9B1, Bundle_DebugDescribe);
RE_HOOK(0x0051F9ED, Bundle_DebugSetFlags);
RE_HOOK(0x0051F9FA, Bundle_DebugGetFlags);
RE_HOOK(0x0051FA04, Bundle_OpenDataFile);

RE_VAR_DATA(0x00634768, 0x4, BundleDiskSwapFn, g_bundleDiskSwapFn,
(void*)Bundle_AskInsertDisk);

extern s32 __cdecl Stdio_Register();
RE_VAR_DATA(0x00634840, 0x10, void *[4], g_bundleModuleTable,
{
    (void*)Stdio_Register, (void*)Bundle_Unregister, (void*)Bundle_Startup, (void*)Bundle_Shutdown,
});

RE_VAR_DATA(0x00634850, 0x20, void *[8], g_bundleFilioTable,
{
    (void*)Bundle_Open, (void*)Bundle_Close, (void*)Bundle_Read, (void*)Bundle_Write, (void*)Bundle_Tell,
    (void*)Bundle_Seek, (void*)Bundle_Flush,
});

RE_VAR_DATA(0x00634870, 0xc, void *[3], g_bundleDebugTable,
{
    (void*)Bundle_DebugDescribe, (void*)Bundle_DebugSetFlags, (void*)Bundle_DebugGetFlags,
});
