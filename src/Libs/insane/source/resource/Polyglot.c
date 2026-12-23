// INSANE multi-language strings "POLYGLOT=insane_polyglot" (Libs/insane/source/resource/Polyglot.c,
// original path F:\btm\insane\source\resource\Polyglot.c).
//
// Strings in the UI may be written "/KEY/default text". Translate looks KEY up in a loaded table and
// returns its text, or the default. The table file (the game loads .\language.tab, which the English
// release does not ship) is "KEY<TAB>text" lines, optionally XOR-encrypted behind an "RCNE" magic.
// See decomp/docs/insane_core.md section 6.
//
// The memset/memcpy helpers and the RLE decoder that the funcmap also puts in this file
// (00550b60..00550ce0) are in memory/memory.c.

#include <stdlib.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"

static const char kSrcFile[] = "F:\\btm\\insane\\source\\resource\\Polyglot.c";

// ---- original globals -------------------------------------------------------------------------
RE_VAR(0x006CF62C, MemoryVtbl *, g_polyMemory);
RE_VAR_DEF(0x006CF62C, 0x4, MemoryVtbl *, g_polyMemory);
RE_VAR(0x006CF630, FilioVtbl *, g_polyFile);  // "FILE.io"
RE_VAR_DEF(0x006CF630, 0x4, FilioVtbl *, g_polyFile);
RE_VAR(0x006CF634, PolyglotTable *, g_polyDefaultTable);
RE_VAR_DEF(0x006CF634, 0x4, PolyglotTable *, g_polyDefaultTable);
RE_VAR(0x006CF638, LecShareHost *, g_polyHost);
RE_VAR_DEF(0x006CF638, 0x4, LecShareHost *, g_polyHost);
RE_VAR(0x006CF63C, void *, g_polyHostParam);
RE_VAR_DEF(0x006CF63C, 0x4, void *, g_polyHostParam);

RE_VAR(0x006392A8, void *[4], g_polyModuleTable);  // LECMODULE=insane_polyglot
RE_VAR(0x006392B8, void *[4], g_polyTable);  // POLYGLOT=insane_polyglot (PolyglotVtbl)
#define kNameModule         RE_ARRAY(0x006392C8, char)             // "LECMODULE=insane_polyglot"
#define kNamePolyglot       RE_ARRAY(0x006392E4, char)             // "POLYGLOT=insane_polyglot"

enum { kMagicRCNE = 0x454E4352 /* "RCNE" */, kXorKey = 0xDD };

RE_FUNC(0x0059F660, char *, __cdecl, game_strchr, (const char *s, int c));
RE_FUNC(0x0059ED80, char *, __cdecl, game_strupr, (char *s));
RE_FUNC(0x0059F350, void, __cdecl, game_qsort, (void *base, u32 n, u32 size, int(__cdecl *cmp)(const void *, const void *)));
RE_FUNC(0x005A16D0, void *, __cdecl, game_bsearch,
        (const void *key, const void *base, u32 n, u32 size, int(__cdecl *cmp)(const void *, const void *)));

char *__cdecl Polyglot_StrChr(char *s, s32 c);
s32 __cdecl Polyglot_CompareKeys(char **a, char **b);

// @ 0x00550d40  Polyglot_Register
s32 __cdecl Polyglot_Register(LecShareHost *host, void *param)
{
    g_polyHost = host;
    g_polyHostParam = param;
    host->Publish(kNameModule, g_polyModuleTable);
    g_polyHost->Publish(kNamePolyglot, g_polyTable);
    return 0;
}
RE_HOOK(0x00550D40, Polyglot_Register);

// @ 0x00550d81  Polyglot_Unregister
void __cdecl Polyglot_Unregister(void)
{
    g_polyHost->Unpublish("POLYGLOT=insane_polyglot");
    g_polyHost->Unpublish("LECMODULE=insane_polyglot");
}
RE_HOOK(0x00550D81, Polyglot_Unregister);

// @ 0x00550da7  Polyglot_Startup
s32 __cdecl Polyglot_Startup(void)
{
    g_polyMemory = (MemoryVtbl *)g_polyHost->Acquire("MEMORY.workspace", (const char *)g_polyHostParam);
    g_polyFile = (FilioVtbl *)g_polyHost->Acquire("FILE.io", (const char *)g_polyHostParam);
    if (!g_polyMemory) {
        g_polyHost->Error("Polyglot Module: Cannot allocate memory services.");
        return -1;
    }
    if (!g_polyFile) {
        g_polyHost->Error("Polyglot Module: Cannot allocate file services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x00550DA7, Polyglot_Startup);

// @ 0x00550e24  Polyglot_Shutdown
void __cdecl Polyglot_Shutdown(void)
{
    g_polyHost->Release(g_polyMemory);
    g_polyHost->Release(g_polyFile);
}
RE_HOOK(0x00550E24, Polyglot_Shutdown);

// @ 0x00550e4d  Polyglot_Load
// Returns 1 on failure (the table pointer stays set when only the open fails: quirk).
s32 __cdecl Polyglot_Load(PolyglotTable **table, const char *fileName)
{
    if (!table)
        table = &g_polyDefaultTable;
    PolyglotTable *t = (PolyglotTable *)g_polyMemory->Alloc(sizeof(PolyglotTable), kSrcFile, 199);
    if (!t) {
        *table = 0;
        return 1;
    }
    *table = t;
    t->mode = 0;

    void *f = g_polyFile->Open(fileName, "rb");
    if (!f)
        return 1;
    u32 magic;
    g_polyFile->Read(f, &magic, 4);
    g_polyFile->Seek(f, 0, 2);
    s32 size = g_polyFile->Tell(f);
    g_polyFile->Seek(f, 0, 0);
    t->data = (char *)g_polyMemory->Alloc(size, kSrcFile, 0xDC);
    g_polyFile->Read(f, t->data, size);
    g_polyFile->Close(f);

    if (magic == kMagicRCNE) {
        size -= 4;
        for (s32 i = 0; i < size; i++)
            t->data[i] = t->data[4 + i] ^ kXorKey;
    }
    // Note: the buffer is not NUL-terminated beyond the file data; the scans rely on the CR of the
    // last line (Polyglot_StrChr returns 0 at a NUL, which would crash here as in the original).

    // Count lines (CR LF terminated).
    t->count = 0;
    char *p = t->data;
    do {
        p = Polyglot_StrChr(p, '\r') + 2;
        t->count++;
    } while (p < t->data - 1 + size);

    t->lines = (char **)g_polyMemory->Alloc(t->count * sizeof *t->lines, kSrcFile, 0xF0);
    p = t->data;
    s32 n = 0;
    do {
        char *cr = Polyglot_StrChr(p, '\r');
        *cr = '\0';
        char *text = game_strchr(p, '\t');
        if (text)
            *text = '\0';
        text++; // quirk: 1 when the line has no tab
        while ((text = Polyglot_StrChr(text, '\v')) != 0)
            *text = '\n';
        game_strupr(p);
        t->lines[n++] = p;
        p = cr + 2;
    } while (p < t->data - 1 + size);

    game_qsort(t->lines, t->count, sizeof *t->lines, (int(__cdecl *)(const void *, const void *))Polyglot_CompareKeys);
    return 0;
}
RE_HOOK(0x00550E4D, Polyglot_Load);

// @ 0x005510ee  Polyglot_StrChr
char *__cdecl Polyglot_StrChr(char *s, s32 c)
{
    while (*s && *s != c)
        s++;
    return *s ? s : 0;
}
RE_HOOK(0x005510EE, Polyglot_StrChr);

// @ 0x00551124  Polyglot_CompareKeys
// Quirk: the original discards strcmp's result (void function); EAX still holds it, so it works.
s32 __cdecl Polyglot_CompareKeys(char **a, char **b) { return strcmp(*a, *b); }
RE_HOOK(0x00551124, Polyglot_CompareKeys);

// @ 0x0055113d  Polyglot_Unload
void __cdecl Polyglot_Unload(PolyglotTable **table)
{
    if (!table)
        table = &g_polyDefaultTable;
    PolyglotTable *t = *table;
    if (!t)
        return;
    if (t->data) {
        g_polyMemory->Free(t->data, kSrcFile, 0x12A);
        t->data = 0;
    }
    if (t->lines) {
        g_polyMemory->Free(t->lines, kSrcFile, 299);
        t->lines = 0;
    }
    if (*table)
        g_polyMemory->Free(*table, kSrcFile, 300);
    *table = 0;
}
RE_HOOK(0x0055113D, Polyglot_Unload);

// @ 0x005511fd  Polyglot_Translate
const char *__cdecl Polyglot_Translate(PolyglotTable *table, const char *s)
{
    char key[100];
    char *keyPtr = key;
    if (!table)
        table = g_polyDefaultTable;
    if (!s || *s == '\0' || *s != '/')
        return s;

    const char *def = game_strchr(s + 1, '/') + 1;
    if (def == (const char *)1)
        def = s; // no closing '/'
    if (!table)
        return def;
    if (table->mode == 1)
        return s;
    if (table->mode == 2 || table->data == 0)
        return def;

    strncpy(key, s + 1, 99);
    char *slash = game_strchr(key, '/');
    if (slash)
        *slash = '\0';
    game_strupr(key);
    char **hit = (char **)game_bsearch(&keyPtr, table->lines, table->count, sizeof *table->lines,
                                       (int(__cdecl *)(const void *, const void *))Polyglot_CompareKeys);
    if (!hit)
        return def;
    const char *text = *hit + strlen(*hit) + 1;
    if (*text == '\0')
        return s; // quirk: an empty translation returns the whole "/KEY/default" string
    return text;
}
RE_HOOK(0x005511FD, Polyglot_Translate);

// @ 0x00551354  Polyglot_SetOption
// Option 1 = mode: 0 translate, 1 return strings verbatim, 2 always use the inline default.
s32 __cdecl Polyglot_SetOption(PolyglotTable *table, s32 option, s32 value)
{
    if (!table)
        table = g_polyDefaultTable;
    if (!table || option != 1)
        return -1;
    table->mode = value;
    return 0;
}
RE_HOOK(0x00551354, Polyglot_SetOption);

RE_VAR_DATA(0x006392A8, 0x10, void *[4], g_polyModuleTable,
{
    (void*)Polyglot_Register, (void*)Polyglot_Unregister, (void*)Polyglot_Startup, (void*)Polyglot_Shutdown,
});

RE_VAR_DATA(0x006392B8, 0x10, void *[4], g_polyTable,
{
    (void*)Polyglot_Load, (void*)Polyglot_Unload, (void*)Polyglot_Translate, (void*)Polyglot_SetOption,
});
