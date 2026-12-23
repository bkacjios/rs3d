// INSANE LecShare: the interface registry (Libs/insane/source/?lecshare/?lecshare.c, file name guessed).
//
// LecShare keeps a flat table of named interface tables ("CLASS=impl" -> table). Every INSANE module
// has a register function (host, param) that publishes its tables; modules then look services up
// with Acquire("CLASS.qualifier", cfg). See decomp/docs/insane_core.md section 1.
//
// Types: decomp/types/70_lecshare.h (src/Libs/insane/source/insane.h).

#include <string.h>
#include <windows.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"

enum { kMaxEntries = 0x200 };

// ---- original globals -------------------------------------------------------------------------
RE_VAR(0x00632950, LecShareHost, g_lecShareHost);
#define g_lecReady          RE_GLOBAL(0x006B2FF0, s32)
RE_VAR(0x006B2FF4, const char *, g_lecDefaultCfg);
RE_VAR_DEF(0x006B2FF4, 0x4, const char *, g_lecDefaultCfg);
RE_VAR(0x006B2FF8, const char *, g_lecOverrideCfg);
RE_VAR_DEF(0x006B2FF8, 0x4, const char *, g_lecOverrideCfg);
RE_VAR(0x006B2FFC, LecShareEntry *, g_lecLastStarted);
RE_VAR_DEF(0x006B2FFC, 0x4, LecShareEntry *, g_lecLastStarted);
#define g_lecCount          RE_GLOBAL(0x006B3000, u32)
RE_VAR(0x006B3004, LecShareEntry[512], g_lecEntries);  // [0x200]
RE_VAR_DEF(0x006B3004, 0x1800, LecShareEntry[512], g_lecEntries);
RE_VAR(0x006B4804, LecShareEntry *, g_lecEnumCursor);
RE_VAR_DEF(0x006B4804, 0x4, LecShareEntry *, g_lecEnumCursor);
#define g_lecEnumIndex      RE_GLOBAL(0x006B4808, s32)
#define g_lecEnumClass      RE_ARRAY(0x006B0F88, char)               // [100]
#define g_lecCfgBuf         RE_ARRAY(0x006B0FF0, char)               // [0x2000]

// The "LECMODULE" literals: each function uses its own copy in the original.
static const char kLecModule[] = "LECMODULE";

RE_FUNC(0x005A2B90, int, __cdecl, game_toupper, (int c));
RE_FUNC(0x0059EC20, char *, __cdecl, game_strcat, (char *dst, const char *src));

// Declarations of the functions below (all hooked; calls go straight to the C++ versions).
s32 __cdecl LecShare_Shutdown(void);
s32 __cdecl LecShare_ClassLength(const char *name);
s32 __cdecl LecShare_StrICmp(const char *a, const char *b);
s32 __cdecl LecShare_StrNICmp(const char *a, const char *b, s32 n);
void __cdecl LecShare_StripBlanks(char *s);
void __cdecl LecShare_Reset(const char *defaultCfg, const char *overrideCfg);
char *__cdecl LecShare_ConfigLookup(const char *name, const char *cfg);
LecShareEntry *__cdecl LecShare_Find(const char *name);
const char *__cdecl LecShare_Enumerate(const char *className, s32 index);
s32 __cdecl LecShare_Count(const char *className);
void *__cdecl LecShare_Acquire(const char *name, const char *cfg);
s32 __cdecl LecShare_Release(void *table);

static inline bool IsBlank(char c) { return c < '!' || c > 0x7f; }           // signed char: >0x7f never true
static inline bool IsSeparator(char c) { return IsBlank(c) || c == ',' || c == ';'; }

// True when entry name's class part equals cls ("LECMODULE=insane_timer" vs "LECMODULE").
static bool ClassIs(const char *cls, const char *name)
{
    return strlen(cls) == (size_t)LecShare_ClassLength(name) &&
           LecShare_StrNICmp(cls, name, LecShare_ClassLength(name)) == 0;
}

// @ 0x0050b720  LecShare_Initialize
// The 5th stack slot seen by Ghidra (ECX) is garbage passed on to LecShare_Reset, which ignores it.
LecShareHost *__cdecl LecShare_Initialize(LecErrorFn errorFn, LecRegisterEntry *list,
                                          const char *defaultCfg, const char *overrideCfg)
{
    if (errorFn)
        g_lecShareHost.Error = errorFn;
    LecShare_Reset(defaultCfg, overrideCfg);
    g_lecReady = 0;
    g_lecEnumCursor = 0;
    if (list) {
        for (; list->reg; list++)
            list->reg(&g_lecShareHost, (void *)list->param);
    }
    g_lecReady = 1;
    return &g_lecShareHost;
}
RE_HOOK(0x0050B720, LecShare_Initialize);

// @ 0x0050b79c  LecShare_UnregisterAll
s32 __cdecl LecShare_UnregisterAll(void)
{
    for (s32 i = (s32)g_lecCount - 1; i >= 0; i--) {
        LecShareEntry *e = &g_lecEntries[i];
        if (e->name && ClassIs(kLecModule, e->name)) {
            LecModule *m = (LecModule *)e->table;
            if (m->Unregister)
                m->Unregister();
        }
    }
    return 0;
}
RE_HOOK(0x0050B79C, LecShare_UnregisterAll);

// @ 0x0050b840  LecShare_Startup
// Starts the modules in publish order. A module without Startup still counts as started.
s32 __cdecl LecShare_Startup(void)
{
    LecShareEntry *e = &g_lecEntries[0];
    g_lecLastStarted = 0;
    for (u32 n = g_lecCount; n != 0; n--, e++) {
        if (!e->name || !ClassIs(kLecModule, e->name))
            continue;
        LecModule *m = (LecModule *)e->table;
        if (m->Startup) {
            s32 err = m->Startup();
            if (err) {
                re_Log("LecShare_Startup: module %s failed (%d)\n", e->name, err);
                if (g_lecShareHost.Error)
                    g_lecShareHost.Error("LecShare_Startup: Failed with module %s.", e->name);
                LecShare_Shutdown();
                return err;
            }
        }
        g_lecLastStarted = e;
    }
    return 0;
}
RE_HOOK(0x0050B840, LecShare_Startup);

// @ 0x0050b93d  LecShare_Shutdown
// Shuts down from the last started module back to the first entry.
s32 __cdecl LecShare_Shutdown(void)
{
    if (!g_lecLastStarted)
        return 1;
    s32 count = (s32)(g_lecLastStarted - &g_lecEntries[0]) + 1;
    LecShareEntry *e = g_lecLastStarted + 1;
    g_lecLastStarted = e; // quirk: left pointing one past the last started module
    while (count-- != 0) {
        e--;
        if (e->name && ClassIs(kLecModule, e->name)) {
            LecModule *m = (LecModule *)e->table;
            if (m->Shutdown)
                m->Shutdown();
        }
    }
    return 0;
}
RE_HOOK(0x0050B93D, LecShare_Shutdown);

// @ 0x0050ba0e  LecShare_LoadLibrary
// Loads a DLL and calls its exported register function. Unused by the game.
void *__cdecl LecShare_LoadLibrary(const char *dllName, const char *procName, void *param)
{
    HMODULE module = LoadLibraryA(dllName);
    if (!module)
        return 0;
    if (procName) {
        LecRegisterFn reg = (LecRegisterFn)(void *)GetProcAddress(module, procName);
        if (reg)
            reg(&g_lecShareHost, param);
    }
    return module;
}
RE_HOOK(0x0050BA0E, LecShare_LoadLibrary);

// @ 0x0050ba60  LecShare_FreeLibrary
void __cdecl LecShare_FreeLibrary(void *module) { FreeLibrary((HMODULE)module); }
RE_HOOK(0x0050BA60, LecShare_FreeLibrary);

// @ 0x0050ba6f  LecShare_GetProcAddress
// Quirk: the original discards GetProcAddress's result (declared void), so it returns garbage
// (whatever EAX holds, in practice the address). Written here as returning it.
void *__cdecl LecShare_GetProcAddress(void *module, const char *procName)
{
    return (void *)GetProcAddress((HMODULE)module, procName);
}
RE_HOOK(0x0050BA6F, LecShare_GetProcAddress);

// @ 0x0050ba82  LecShare_LoadLibraries
void __cdecl LecShare_LoadLibraries(LecDynLib *list)
{
    for (; list->dllName; list++)
        list->module = LecShare_LoadLibrary(list->dllName, list->procName, list->param);
}
RE_HOOK(0x0050BA82, LecShare_LoadLibraries);

// @ 0x0050babd  LecShare_FreeLibraries
void __cdecl LecShare_FreeLibraries(LecDynLib *list)
{
    for (; list->dllName; list++)
        if (list->module)
            LecShare_FreeLibrary(list->module);
}
RE_HOOK(0x0050BABD, LecShare_FreeLibraries);

// @ 0x0050baec  LecShare_Reset
void __cdecl LecShare_Reset(const char *defaultCfg, const char *overrideCfg)
{
    // one memset of 0x1818 bytes in the original
    g_lecReady = 0;
    g_lecLastStarted = NULL;
    g_lecCount = 0;
    memset(g_lecEntries, 0, sizeof g_lecEntries);
    g_lecEnumCursor = NULL;
    g_lecDefaultCfg = defaultCfg;
    g_lecOverrideCfg = overrideCfg;
}
RE_HOOK(0x0050BAEC, LecShare_Reset);

// @ 0x0050bb16  LecShare_Publish
// Reuses the last free entry, else appends. Note: strips the name in place (the literals are in
// writable .data) and does not check for duplicates.
s32 __cdecl LecShare_Publish(char *name, void *table)
{
    g_lecEnumCursor = 0;
    LecShare_StripBlanks(name);
    for (s32 i = (s32)g_lecCount - 1; i >= 0; i--) {
        LecShareEntry *e = &g_lecEntries[i];
        if (e->name == 0) {
            e->name = name;
            e->table = table;
            e->refCount = 0;
            return 0;
        }
    }
    if (g_lecCount >= kMaxEntries)
        return 1;
    LecShareEntry *e = &g_lecEntries[g_lecCount++];
    e->name = name;
    e->table = table;
    e->refCount = 0;
    return 0;
}
RE_HOOK(0x0050BB16, LecShare_Publish);

// @ 0x0050bbde  LecShare_Unpublish
// Returns the refcount the entry had (nonzero = still in use, but it is removed anyway), 1 if absent.
s32 __cdecl LecShare_Unpublish(const char *name)
{
    g_lecEnumCursor = 0;
    LecShare_StripBlanks((char *)name);
    for (s32 i = (s32)g_lecCount - 1; i >= 0; i--) {
        LecShareEntry *e = &g_lecEntries[i];
        if (e->name && LecShare_StrICmp(e->name, name) == 0) {
            s32 refs = e->refCount;
            memset(e, 0, sizeof *e);
            return refs;
        }
    }
    return 1;
}
RE_HOOK(0x0050BBDE, LecShare_Unpublish);

// @ 0x0050bc78  LecShare_Acquire
void *__cdecl LecShare_Acquire(const char *name, const char *cfg)
{
    char full[100];
    const char *impl = 0;

    if (!g_lecReady)
        return 0;
    g_lecEnumCursor = 0;

    // Resolution order: override config, the caller's config, the default config.
    if (g_lecOverrideCfg)
        impl = LecShare_ConfigLookup(name, g_lecOverrideCfg);
    if (!impl && cfg)
        impl = LecShare_ConfigLookup(name, cfg);
    if (!impl && g_lecDefaultCfg)
        impl = LecShare_ConfigLookup(name, g_lecDefaultCfg);

    size_t len = LecShare_ClassLength(name);
    strncpy(full, name, len);
    full[len] = '\0';
    if (!impl) {
        // No configured implementation: take the first published one of the class.
        if (LecShare_Count(full) == 0)
            return 0;
        strncpy(full, LecShare_Enumerate(full, 0), 99);
    } else {
        game_strcat(full, "=");
        game_strcat(full, impl);
    }

    LecShareEntry *e = LecShare_Find(full);
    if (!e)
        return 0;
    e->refCount++;
    return e->table;
}
RE_HOOK(0x0050BC78, LecShare_Acquire);

// @ 0x0050bdbd  LecShare_Release
s32 __cdecl LecShare_Release(void *table)
{
    g_lecEnumCursor = 0;
    for (s32 i = (s32)g_lecCount - 1; i >= 0; i--) {
        if (g_lecEntries[i].table == table) {
            g_lecEntries[i].refCount--;
            return 0;
        }
    }
    g_lecEnumCursor = 0;
    return 1;
}
RE_HOOK(0x0050BDBD, LecShare_Release);

// @ 0x0050be26  LecShare_BatchSubscribe
s32 __cdecl LecShare_BatchSubscribe(LecSubscription *list, const char *cfg)
{
    LecSubscription *s;
    for (s = list; s->out; s++) {
        if (s->impl == 0 || s->impl[0] == '\0')
            *s->out = 0;
        else
            *s->out = LecShare_Acquire(s->name, s->impl);
        if (*s->out == 0 && cfg && *cfg)
            *s->out = LecShare_Acquire(s->name, cfg);
        if (*s->out == 0)
            *s->out = LecShare_Acquire(s->name, 0);
        if (*s->out == 0) {
            if (g_lecShareHost.Error)
                g_lecShareHost.Error("LecShare:BatchSubscribe Couldn't subscribe to %s interface.", s->name);
            return 1;
        }
    }
    return 0;
}
RE_HOOK(0x0050BE26, LecShare_BatchSubscribe);

// @ 0x0050bf15  LecShare_BatchUnsubscribe
s32 __cdecl LecShare_BatchUnsubscribe(LecSubscription *list)
{
    if (list->out == 0)
        return 1;
    s32 n = 0;
    LecSubscription *s = list;
    do {
        n++;
        s++;
    } while (s->out);
    while (n != 0) {
        s--;
        if (LecShare_Release(*s->out) != 0) {
            if (g_lecShareHost.Error)
                g_lecShareHost.Error("LecShare:BatchUnsubscribe Couldn't unsubscribe from %s interface.", s->name);
            return 1;
        }
        *s->out = 0;
        n--;
    }
    return 0;
}
RE_HOOK(0x0050BF15, LecShare_BatchUnsubscribe);

// @ 0x0050bfb8  LecShare_Enumerate
// index-th published name whose class is className (0 = any class). The previous result is cached
// (entry, index, class) so that enumerating 0, 1, 2... walks the table once; the cache is dropped by
// every Publish/Unpublish/Acquire/Release.
const char *__cdecl LecShare_Enumerate(const char *className, s32 index)
{
    s32 remaining = (s32)g_lecCount;
    s32 step = 1;
    s32 skip = index;
    LecShareEntry *e;

    if (g_lecCount == 0 || index < 0)
        return 0;

    bool sameClass = (className == 0 && g_lecEnumClass[0] == '\0') ||
                     (className != 0 && LecShare_StrICmp(className, g_lecEnumClass) == 0);
    if (g_lecEnumCursor == 0 || !sameClass) {
        e = &g_lecEntries[0];
    } else {
        if (index == g_lecEnumIndex)
            return g_lecEnumCursor->name;
        s32 pos = (s32)(g_lecEnumCursor - &g_lecEntries[0]);
        if (index < g_lecEnumIndex) {
            step = -1;
            remaining = pos;
            skip = g_lecEnumIndex - index;
        } else {
            remaining = remaining - (pos + 1);
            skip = index - g_lecEnumIndex;
        }
        skip--;
        e = g_lecEnumCursor + step;
    }

    g_lecEnumIndex = index;
    if (className == 0) {
        g_lecEnumClass[0] = '\0';
    } else {
        strncpy(g_lecEnumClass, className, 99);
        g_lecEnumClass[99] = '\0';
    }

    for (; remaining != 0; remaining--, e += step) {
        if (e->name == 0)
            continue;
        if (className == 0 || ClassIs(className, e->name)) {
            if (skip-- == 0) {
                g_lecEnumCursor = e;
                return e->name;
            }
        }
    }
    g_lecEnumCursor = 0;
    return 0;
}
RE_HOOK(0x0050BFB8, LecShare_Enumerate);

// @ 0x0050c1b2  LecShare_Count
s32 __cdecl LecShare_Count(const char *className)
{
    s32 count = 0;
    for (s32 i = (s32)g_lecCount - 1; i >= 0; i--) {
        LecShareEntry *e = &g_lecEntries[i];
        if (e->name && (className == 0 || ClassIs(className, e->name)))
            count++;
    }
    return count;
}
RE_HOOK(0x0050C1B2, LecShare_Count);

// @ 0x0050c256  LecShare_Find
LecShareEntry *__cdecl LecShare_Find(const char *name)
{
    for (s32 i = (s32)g_lecCount - 1; i >= 0; i--) {
        // Note: compares free entries too (name 0); the original does the same.
        if (LecShare_StrICmp(g_lecEntries[i].name, name) == 0)
            return &g_lecEntries[i];
    }
    return 0;
}
RE_HOOK(0x0050C256, LecShare_Find);

// @ 0x0050c2af  LecShare_ConfigLookup
// cfg = "KEY=value KEY=value ..." (separators: blanks , ;). Returns the value for name, pointing into
// g_lecCfgBuf (NUL-terminated there). An exact key match returns at once. A key that matches only the
// class of a qualified name ("MEMORY" for "MEMORY.app") is remembered and the scan continues.
char *__cdecl LecShare_ConfigLookup(const char *name, const char *cfg)
{
    char *result = 0;
    bool classMatch = false;

    size_t len = strlen(cfg) < 0x1fff ? strlen(cfg) : 0x1fff;
    memcpy(g_lecCfgBuf, cfg, len); // strncpy in the original; len <= strlen(cfg)
    g_lecCfgBuf[len] = '\0';

    char *p = g_lecCfgBuf;
    while (*p) {
        while (*p && IsSeparator(*p))
            p++;

        // Compare the key with name.
        const char *q = name;
        while (*p && *q && game_toupper(*q) == game_toupper(*p)) {
            q++;
            p++;
        }
        if (*q == '\0' && *p == '.')
            q = name; // key is more specific than name: no match
        bool keyEnded = *p == '\0' || IsBlank(*p) || *p == '=';

        while (*p && *p != '=')
            p++;
        if (*p == '\0')
            return result;
        do {
            p++;
        } while (*p && IsSeparator(*p));

        if (keyEnded && *q == '\0') {
            result = p;
        } else if (*q == '.') {
            result = p; // class-wide value
            classMatch = true;
        }

        while (*p && !IsSeparator(*p))
            p++;

        if (*q == '\0' || classMatch) {
            if (*p == '\0') {
                classMatch = false;
            } else {
                *p++ = '\0';
            }
            if (!classMatch)
                return result;
            classMatch = false;
        }
        while (*p && IsSeparator(*p))
            p++;
    }
    return result;
}
RE_HOOK(0x0050C2AF, LecShare_ConfigLookup);

// @ 0x0050c5c2  LecShare_ClassLength
s32 __cdecl LecShare_ClassLength(const char *name)
{
    const char *p = name;
    while (*p && *p != '.' && *p != '=')
        p++;
    if (p > name && *p == '=') {
        // Trim blanks before '='.
        while (p - 1 > name && p[-1] != '\0' && IsSeparator(p[-1]))
            p--;
    }
    return (s32)(p - name);
}
RE_HOOK(0x0050C5C2, LecShare_ClassLength);

// @ 0x0050c66c  LecShare_DefaultError
s32 __cdecl LecShare_DefaultError(void) { return 0; }
RE_HOOK(0x0050C66C, LecShare_DefaultError);

// @ 0x0050c673  LecShare_StripBlanks
static inline char *in_end(char *s) { return s + strlen(s); }

void __cdecl LecShare_StripBlanks(char *s)
{
    char *out = s;
    for (char *in = s; *in; in++) {
        if (*in > ' ' && *in <= 0x7f) { // signed char: bytes >= 0x80 are dropped too
            if (out != in)
                *out = *in;
            out++;
        }
    }
    // Write only when something was removed: callers pass string literals that live in the DLL's
    // read-only data (the original EXE had them in writable .data).
    if (out != in_end(s))
        *out = '\0';
}
RE_HOOK(0x0050C673, LecShare_StripBlanks);

// @ 0x0050c6d6  LecShare_StrICmp
s32 __cdecl LecShare_StrICmp(const char *a, const char *b)
{
    s32 diff = -1;
    while (*a || *b) {
        diff = game_toupper(*a++);
        diff -= game_toupper(*b++);
        if (diff != 0)
            return diff;
    }
    return diff; // quirk: -1 for two empty strings, 0 otherwise when equal
}
RE_HOOK(0x0050C6D6, LecShare_StrICmp);

// @ 0x0050c757  LecShare_StrNICmp
s32 __cdecl LecShare_StrNICmp(const char *a, const char *b, s32 n)
{
    s32 diff = -1;
    while (n != 0) {
        if (*a == '\0' && *b == '\0')
            break;
        diff = game_toupper(*a++);
        diff -= game_toupper(*b++);
        n--;
        if (diff != 0)
            return diff;
    }
    return diff;
}
RE_HOOK(0x0050C757, LecShare_StrNICmp);

RE_VAR_DATA(0x00632950, 0x24, LecShareHost, g_lecShareHost,
{
    (void*)LecShare_Publish, (void*)LecShare_Unpublish, (void*)LecShare_Acquire, (void*)LecShare_Release,
    (void*)LecShare_BatchSubscribe, (void*)LecShare_BatchUnsubscribe, (void*)LecShare_Enumerate,
    (void*)LecShare_Count, (void*)LecShare_DefaultError,
});
