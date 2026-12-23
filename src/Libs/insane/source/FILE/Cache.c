// INSANE "FILIO=insane_cache": whole-file read cache in memory, loaded per 2 KB sector on demand.
// Original path D:\Scoundrel\Libs\insane\source\FILE\Cache.c. 0051fbe0..005208ed.
//
// Binary read-only opens of a file smaller than g_cacheMaxFileSize share one CacheEntry holding
// the whole file; sectors are read from the chained FILIO (game: insane_bundle) the first time a
// read touches them. Entries stay cached after the last close (idle) until evicted LRU to keep
// g_cacheBytesUsed within g_cacheBudget. Text ("rt") and write modes pass through uncached.
// Open of "$CACHE_PRE_DISK_SWAP$" (game, before a CD change) drops every idle entry and marks the
// in-use ones to be freed at their last close, so no entry keeps a handle on the old disk.
//
// Entry list order: in-use entries first (most recently opened first), then idle entries from
// most to least recently closed; eviction takes the tail while it is idle.

#include <stdarg.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/FILE/file.h"

static const char kSrcFile[] = "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Cache.c";
enum { kSectorShift = 11, kSector = 1 << kSectorShift };
enum { kDebugTrace = 0x80000, kDebugDump = (s32)0xc0000000 };

RE_VAR(0x006B9080, LecShareHost *, g_cacheHost);
RE_VAR_DEF(0x006B9080, 0x4, LecShareHost *, g_cacheHost);
RE_VAR(0x006B90B4, void *, g_cacheHostParam);
RE_VAR_DEF(0x006B90B4, 0x4, void *, g_cacheHostParam);
RE_VAR(0x006B9098, FilioCoreVtbl *, g_cacheFilio);
RE_VAR_DEF(0x006B9098, 0x4, FilioCoreVtbl *, g_cacheFilio);
RE_VAR(0x006B9078, MemoryVtbl *, g_cacheMemory);
RE_VAR_DEF(0x006B9078, 0x4, MemoryVtbl *, g_cacheMemory);
RE_VAR(0x006B90B0, VirthercVtbl *, g_cacheDebugOut);
RE_VAR_DEF(0x006B90B0, 0x4, VirthercVtbl *, g_cacheDebugOut);
#define g_cacheBytesUsed    RE_GLOBAL(0x006b907c, s32)
#define g_cacheBudget       RE_GLOBAL(0x00634c80, s32)
#define g_cacheMaxFileSize  RE_GLOBAL(0x00634c84, s32)
RE_VAR(0x006B90A0, LecList, g_cacheEntryList);
RE_VAR_DEF(0x006B90A0, 0x10, LecList, g_cacheEntryList);
RE_VAR(0x006B9088, LecList, g_cacheHandleList);
RE_VAR_DEF(0x006B9088, 0x10, LecList, g_cacheHandleList);
#define g_cacheDebugFlags   RE_GLOBAL(0x006b90b8, u32)
#define g_cacheEmptyName    RE_ARRAY(0x006b90bc, char)
RE_VAR(0x00634C88, LecModule, g_cacheModule);
RE_VAR(0x00634C98, FilioCoreVtbl, g_cacheFilioVtbl);
RE_VAR(0x00634CB8, DebugVtbl, g_cacheDebugVtbl);

// LecList helpers (?memory.c, core). where: list header (insert at head) or a node
// (before == 1: insert before it).
RE_FUNC(0x00550A90, void, __cdecl, LecList_Init, (LecList *list));
RE_FUNC(0x00550ABD, void, __cdecl, LecList_Insert, (void *node, void *where, s32 before));
RE_FUNC(0x00550B29, void, __cdecl, LecList_Remove, (void *node));
RE_FUNC(0x0059EFB0, int, __cdecl, crt_stricmp, (const char *a, const char *b));

// VIRTHERC=debug slots used by the dump (only Printf is named in insane.h).
typedef struct VirthercSlots VirthercSlots;
struct VirthercSlots {
    void (*Clear)(s32, s32);             // +0x00
    void *fn4, *fn8;
    void (*Printf)(const char *fmt, ...); // +0x0c
    void *fn10;
    void (*SetCursor)(s32, s32, s32);    // +0x14
    s32 (*GetLines)(s32);                // +0x18
    s32 (*GetTop)(s32);                  // +0x1c
};

static inline LecNode *EntryListEnd() { return (LecNode *)&g_cacheEntryList.last; }
static inline LecNode *HandleListEnd() { return (LecNode *)&g_cacheHandleList.last; }
static inline CacheEntry *LastEntry() { return (CacheEntry *)g_cacheEntryList.last; }

void __cdecl Cache_FreeHandle(CacheFile *f);
void __cdecl Cache_FreeEntry(CacheEntry *e);
void __cdecl Cache_DebugDump(void);

// @ 0x0051fbe0  Cache_Register
s32 __cdecl Cache_Register(LecShareHost *host, void *param)
{
    g_cacheHost = host;
    g_cacheHostParam = param;
    host->Publish((char *)"LECMODULE=insane_cache", &g_cacheModule);
    g_cacheHost->Publish((char *)"DEBUG=insane_cache", &g_cacheDebugVtbl);
    g_cacheHost->Publish((char *)"FILIO=insane_cache", &g_cacheFilioVtbl);
    return 0;
}
RE_HOOK(0x0051FBE0, Cache_Register);

// @ 0x0051fc36  Cache_Config
// Tag list, 0-terminated: 1 budget in bytes, 2 maximum cached file size. Unknown tag: -1.
// The game never calls it (defaults 5000000 / 2000000).
s32 __cdecl Cache_Config(s32 tag, ...)
{
    va_list args;
    va_start(args, tag);
    for (; tag != 0; tag = va_arg(args, s32)) {
        if (tag == 1) {
            g_cacheBudget = va_arg(args, s32);
        } else if (tag == 2) {
            g_cacheMaxFileSize = va_arg(args, s32);
        } else {
            va_end(args);
            return -1;
        }
    }
    va_end(args);
    return 0;
}
RE_HOOK(0x0051FC36, Cache_Config);

// @ 0x0051fcb0  Cache_Unregister
void __cdecl Cache_Unregister(void)
{
    g_cacheHost->Unpublish("FILIO=insane_cache");
    g_cacheHost->Unpublish("DEBUG=insane_cache");
    g_cacheHost->Unpublish("LECMODULE=insane_cache");
}
RE_HOOK(0x0051FCB0, Cache_Unregister);

// @ 0x0051fce7  Cache_Startup
s32 __cdecl Cache_Startup(void)
{
    const char *cfg = (const char *)g_cacheHostParam;
    g_cacheFilio = (FilioCoreVtbl *)g_cacheHost->Acquire("FILIO.chainto", cfg);
    g_cacheMemory = (MemoryVtbl *)g_cacheHost->Acquire("MEMORY.buffers", cfg);
    g_cacheDebugOut = (VirthercVtbl *)g_cacheHost->Acquire("VIRTHERC.debug", cfg);
    if (g_cacheFilio == 0) {
        g_cacheHost->Error("Cache Module: Cannot allocate filio services.");
        return -1;
    }
    if (g_cacheMemory == 0) {
        g_cacheHost->Error("Cache Module: Cannot allocate memory services.");
        return -1;
    }
    LecList_Init(&g_cacheEntryList);
    LecList_Init(&g_cacheHandleList);
    g_cacheBytesUsed = 0;
    return 0;
}
RE_HOOK(0x0051FCE7, Cache_Startup);

// @ 0x0051fda4  Cache_Shutdown
// Quirk: VIRTHERC.debug is not released.
void __cdecl Cache_Shutdown(void)
{
    while ((LecNode *)g_cacheEntryList.last != (LecNode *)&g_cacheEntryList) // not empty
        Cache_FreeEntry(LastEntry());
    while ((LecNode *)g_cacheHandleList.last != (LecNode *)&g_cacheHandleList)
        Cache_FreeHandle((CacheFile *)g_cacheHandleList.last);
    g_cacheHost->Release(g_cacheFilio);
    g_cacheHost->Release(g_cacheMemory);
}
RE_HOOK(0x0051FDA4, Cache_Shutdown);

// Binary read modes. Quirk: "r+" also counts (only a '+' in the third char is checked).
static bool IsCacheableMode(const char *mode)
{
    return (mode[0] == 'r' || mode[0] == 'R') && (mode[1] == '\0' || mode[2] != '+') &&
           mode[1] != 't' && mode[1] != 'T';
}

// @ 0x0051fe07  Cache_Open
CacheFile *__cdecl Cache_Open(const char *name, const char *mode)
{
    if (strcmp(name, "$CACHE_PRE_DISK_SWAP$") == 0) {
        while ((LecNode *)g_cacheEntryList.last != (LecNode *)&g_cacheEntryList && LastEntry()->refCount == 0)
            Cache_FreeEntry(LastEntry());
        for (LecNode *n = g_cacheEntryList.first; n != EntryListEnd(); n = n->succ)
            ((CacheEntry *)n)->discardOnClose = 1;
        return 0;
    }

    CacheFile *f = (CacheFile *)g_cacheMemory->Alloc(sizeof(CacheFile), kSrcFile, 0x11a);
    if (f == 0)
        return 0;
    LecList_Insert(f, &g_cacheHandleList, 0);
    f->file = 0;
    f->readOnly = IsCacheableMode(mode) ? 1 : 0;
    f->entry = 0;
    f->pos = 0;

    // Existing entry of the same name?
    for (LecNode *n = g_cacheEntryList.first; n != EntryListEnd(); n = n->succ) {
        CacheEntry *e = (CacheEntry *)n;
        if (crt_stricmp(name, e->name) != 0)
            continue;
        if (f->readOnly == 0) {
            // Writing a cached file: fail while it is open, else drop the stale copy.
            if (e->refCount != 0) {
                Cache_FreeHandle(f);
                return 0;
            }
            Cache_FreeEntry(e);
        } else {
            if (n != g_cacheEntryList.first) { // move to the front (most recently used)
                LecList_Remove(e);
                LecList_Insert(e, &g_cacheEntryList, 0);
            }
            f->entry = e;
            e->refCount++;
        }
        break;
    }

    // Open the chained file unless an attached entry already has it open or is fully loaded.
    CacheEntry *e = f->entry;
    if ((f->readOnly == 0 || e == 0 || e->file == 0) &&
        (f->readOnly == 0 || e == 0 || memchr(e->loaded, 0, e->sectorCount) != 0)) {
        f->file = g_cacheFilio->Open(name, mode);
        if (f->file == 0) {
            if (f->entry != 0)
                f->entry->refCount--;
            Cache_FreeHandle(f);
            return 0;
        }
        if (f->readOnly != 0 && f->entry != 0) {
            f->entry->file = f->file;
            f->file = 0;
        }
    }

    // New cacheable file: create an entry if it is small enough and fits after eviction.
    if (f->readOnly != 0 && f->entry == 0) {
        g_cacheFilio->Seek(f->file, 0, 2);
        s32 size = g_cacheFilio->Tell(f->file);
        g_cacheFilio->Seek(f->file, 0, 0);
        s32 sectors = (size + kSector - 1) / kSector;
        if (size < g_cacheMaxFileSize) {
            while (g_cacheBudget < g_cacheBytesUsed + size &&
                   (LecNode *)g_cacheEntryList.last != (LecNode *)&g_cacheEntryList &&
                   LastEntry()->refCount == 0)
                Cache_FreeEntry(LastEntry());
            CacheEntry *ne;
            if (g_cacheBytesUsed + size <= g_cacheBudget &&
                (ne = (CacheEntry *)g_cacheMemory->Alloc(sectors + sizeof(CacheEntry) + size, kSrcFile, 0x194)) != 0) {
                LecList_Insert(ne, &g_cacheEntryList, 0);
                strcpy(ne->name, name);
                ne->data = ne->loaded + sectors;
                ne->size = size;
                ne->sectorCount = sectors;
                ne->refCount = 1;
                ne->file = f->file;
                ne->discardOnClose = 0;
                memset(ne->loaded, 0, sectors);
                g_cacheBytesUsed += ne->size;
                f->entry = ne;
                f->file = 0;
            }
        }
    }

    Cache_DebugDump();
    if (g_cacheDebugOut != 0 && (g_cacheDebugFlags & kDebugTrace))
        g_cacheDebugOut->Printf("Open %s mode '%s' return %lx\n", name, mode, f);
    return f;
}
RE_HOOK(0x0051FE07, Cache_Open);

// @ 0x005202f1  Cache_Close
void __cdecl Cache_Close(CacheFile *f)
{
    CacheEntry *e = f->entry;
    if (e == 0) {
        if (f->file != 0)
            g_cacheFilio->Close(f->file);
    } else {
        e->refCount--;
        if (e->refCount == 0) {
            if (e->file != 0) {
                g_cacheFilio->Close(e->file);
                e->file = 0;
            }
            if (e->discardOnClose == 0) {
                // Becomes the most recently used idle entry: insert before the first idle one.
                LecList_Remove(e);
                LecNode *n = g_cacheEntryList.first;
                while (n != EntryListEnd() && ((CacheEntry *)n)->refCount != 0)
                    n = n->succ;
                LecList_Insert(e, n, 1);
            } else {
                Cache_FreeEntry(e);
            }
        }
    }
    Cache_FreeHandle(f);
    Cache_DebugDump();
    if (g_cacheDebugOut != 0 && (g_cacheDebugFlags & kDebugTrace))
        g_cacheDebugOut->Printf("Close %lx\n", f); // quirk: f is already freed (address only)
}
RE_HOOK(0x005202F1, Cache_Close);

// @ 0x0052043f  Cache_Read
// Reads the span from the first to the last not-yet-loaded sector covering [pos, pos+len) with a
// single chained read (already loaded sectors inside it are read again), marks it loaded, copies.
s32 __cdecl Cache_Read(CacheFile *f, void *buf, s32 len)
{
    void *lower = f->entry ? f->entry->file : f->file;
    CacheEntry *e = f->entry;
    if (e == 0)
        return lower ? g_cacheFilio->Read(lower, buf, len) : 0;

    if (e->size < f->pos + len)
        len = e->size - f->pos;
    if (len < 1)
        return 0;

    s32 last = (f->pos - 1 + len) >> kSectorShift;
    s32 first = f->pos >> kSectorShift;
    while (e->loaded[first] != 0 && first <= last)
        first++;
    while (e->loaded[last] != 0 && first <= last)
        last--;
    if (first <= last) {
        if (lower == 0)
            return 0;
        g_cacheFilio->Seek(lower, first << kSectorShift, 0);
        u8 *dst = e->data + first * kSector;
        if (last < e->sectorCount - 1) {
            if (last - first != -1 && g_cacheFilio->Read(lower, dst, (last - first + 1) * kSector) == 0)
                return 0;
        } else if (e->size - first * kSector != 0 &&
                   g_cacheFilio->Read(lower, dst, e->size - first * kSector) == 0) {
            return 0;
        }
        memset(e->loaded + first, 1, last - first + 1);
    }
    memcpy(buf, e->data + f->pos, len);
    f->pos += len;
    return len;
}
RE_HOOK(0x0052043F, Cache_Read);

// @ 0x00520678  Cache_Write
s32 __cdecl Cache_Write(CacheFile *f, const void *buf, s32 len)
{
    if (f->file == 0)
        return 0;
    return g_cacheFilio->Write(f->file, buf, len);
}
RE_HOOK(0x00520678, Cache_Write);

// @ 0x005206ad  Cache_Tell
s32 __cdecl Cache_Tell(CacheFile *f)
{
    if (f->entry != 0)
        return f->pos;
    if (f->file == 0)
        return 0;
    return g_cacheFilio->Tell(f->file);
}
RE_HOOK(0x005206AD, Cache_Tell);

// @ 0x005206eb  Cache_Seek
void __cdecl Cache_Seek(CacheFile *f, s32 off, s32 whence)
{
    CacheEntry *e = f->entry;
    if (e == 0) {
        g_cacheFilio->Seek(f->file, off, whence);
        return;
    }
    if (whence == 0)
        f->pos = off;
    else if (whence == 1)
        f->pos += off;
    else if (whence == 2)
        f->pos = e->size + off;
    if (f->pos < 0)
        f->pos = 0;
    if (e->size < f->pos)
        f->pos = e->size;
}
RE_HOOK(0x005206EB, Cache_Seek);

// @ 0x0052079c  Cache_Flush
void __cdecl Cache_Flush(CacheFile *f)
{
    if (f->entry == 0)
        g_cacheFilio->Flush(f->file);
}
RE_HOOK(0x0052079C, Cache_Flush);

// @ 0x005207be  Cache_FreeHandle
void __cdecl Cache_FreeHandle(CacheFile *f)
{
    LecList_Remove(f);
    if (f != 0)
        g_cacheMemory->Free(f, kSrcFile, 0x293);
}
RE_HOOK(0x005207BE, Cache_FreeHandle);

// @ 0x005207f6  Cache_FreeEntry
void __cdecl Cache_FreeEntry(CacheEntry *e)
{
    for (LecNode *n = g_cacheHandleList.first; n != HandleListEnd(); n = n->succ)
        if (((CacheFile *)n)->entry == e)
            ((CacheFile *)n)->entry = 0;
    if (e->file != 0)
        g_cacheFilio->Close(e->file);
    g_cacheBytesUsed -= e->size;
    LecList_Remove(e);
    if (e != 0)
        g_cacheMemory->Free(e, kSrcFile, 0x2b4);
}
RE_HOOK(0x005207F6, Cache_FreeEntry);

// @ 0x0052089a  Cache_DebugDescribe
const char *__cdecl Cache_DebugDescribe(s32 what)
{
    if (what == 0)
        return "File Cache";
    if (what == 1)
        return "Insane File-caching Debug.";
    if (what == 2)
        return "The debugging interface for the Insance file-caching system.";
    return g_cacheEmptyName;
}
RE_HOOK(0x0052089A, Cache_DebugDescribe);

// @ 0x005208d6  Cache_DebugSetFlags
void __cdecl Cache_DebugSetFlags(u32 flags) { g_cacheDebugFlags = flags; }
RE_HOOK(0x005208D6, Cache_DebugSetFlags);

// @ 0x005208e3  Cache_DebugGetFlags
u32 __cdecl Cache_DebugGetFlags(void) { return g_cacheDebugFlags; }
RE_HOOK(0x005208E3, Cache_DebugGetFlags);

// @ 0x005208ed  Cache_DebugDump
// With any of the flags 0xc0000000: clears the debug window and lists the entries.
void __cdecl Cache_DebugDump(void)
{
    VirthercSlots *out = (VirthercSlots *)g_cacheDebugOut;
    if (out == 0 || (g_cacheDebugFlags & (u32)kDebugDump) == 0)
        return;
    s32 lines = out->GetLines(0x20);
    s32 top = out->GetTop(lines);
    out->SetCursor(0, 0, top);
    out->Clear(0, 0);
    out->Printf("Cached Files:\n\n");
    for (LecNode *n = g_cacheEntryList.first; n != EntryListEnd(); n = n->succ) {
        if (lines < 8) {
            out->Printf("...\n");
            break;
        }
        CacheEntry *e = (CacheEntry *)n;
        out->Printf("   (%2d) %7d - %s\n", e->refCount, e->size, e->name);
        lines--;
    }
    out->Printf("\nTotal Used:      %ld\n", g_cacheBytesUsed);
    out->Printf("Total Available:   %ld\n", g_cacheBudget);
    out->Printf("Maximum File size: %ld\n", g_cacheMaxFileSize);
}
RE_HOOK(0x005208ED, Cache_DebugDump);

RE_VAR_DATA(0x00634C88, 0x10, LecModule, g_cacheModule,
{
    (void*)Cache_Register, (void*)Cache_Unregister, (void*)Cache_Startup, (void*)Cache_Shutdown,
});

RE_VAR_DATA(0x00634C98, 0x1c, FilioCoreVtbl, g_cacheFilioVtbl,
{
    (void*)Cache_Open, (void*)Cache_Close, (void*)Cache_Read, (void*)Cache_Write, (void*)Cache_Tell,
    (void*)Cache_Seek, (void*)Cache_Flush,
});

RE_VAR_DATA(0x00634CB8, 0xc, DebugVtbl, g_cacheDebugVtbl,
{
    (void*)Cache_DebugDescribe, (void*)Cache_DebugSetFlags, (void*)Cache_DebugGetFlags,
});
