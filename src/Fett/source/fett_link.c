// Fett/source/Link.c and shell glue: link list teardown, link entry allocation, debug box,
// error reporting, object destroy/select/activate. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include <stdio.h>

#include "fett_classio.h"
#include "Libs/insane/source/window/window.h"
RE_VAR(0x00669A38, char *[20], g_dbgNames);
RE_VAR_DEF(0x00669A38, 0x50, char *[20], g_dbgNames);
RE_VAR(0x00669A88, void **[20], g_dbgMods);
RE_VAR_DEF(0x00669A88, 0x50, void **[20], g_dbgMods);
RE_VAR(0x006599B0, void *[8], g_linkAnimSvc);
RE_VAR_DEF(0x006599B0, 0x20, void *[8], g_linkAnimSvc);
RE_VAR(0x00658E08, InsaneBitmap *, g_fettScreenBitmap);
RE_VAR(0x0065998C, FettObject *, g_lastCodeObject);
RE_VAR_DEF(0x0065998C, 0x4, FettObject *, g_lastCodeObject);
RE_VAR(0x00659990, FettObject *, g_hilite);
RE_VAR_DEF(0x00659990, 0x4, FettObject *, g_hilite);
typedef struct LecShareHost LecShareHost;
RE_VAR(0x006599E0, LecShareHost *, g_linkDebugHost);
#define g_linkDebugHost_slots RE_VIEW(void* *, g_linkDebugHost)
RE_VAR(0x00669A20, LecNode *, g_linkLastNode);
RE_VAR_DEF(0x00669A20, 0x4, LecNode *, g_linkLastNode);
RE_VAR(0x00669A34, LecShareHost *, g_dbgHost);
RE_VAR(0x00669AD8, void *, g_dbgWin);
RE_VAR_DEF(0x00669AD8, 0x4, void *, g_dbgWin);
RE_VAR(0x00708648, void* *, g_svcLanguage);
RE_VAR_DEF(0x00708648, 0x4, void* *, g_svcLanguage);
RE_VAR(0x0070864C, void* *, g_inputSvc_m);
RE_VAR(0x0070865C, void* *, g_fettScript);
RE_VAR(0x00708664, void* *, g_animSvc);
RE_VAR_DEF(0x00708664, 0x4, void* *, g_animSvc);
RE_VAR_DEF(0x00669A34, 0x4, LecShareHost *, g_dbgHost);
#define g_dbgHost_slots RE_VIEW(void* *, g_dbgHost)

RE_FUNC(0x00550B29, void, __cdecl, LecList_Remove, (LecNode * node));
RE_FUNC(0x00550ABD, void, __cdecl, LecList_Insert, (void *node, void *where, s32 toTail));
RE_FUNC(0x00550A90, void, __cdecl, LecList_Init, (void *list));
RE_FUNC(0x004ECAC2, FettObject *, __cdecl, FettObject_Create, (const char *name, s32 classIndex));
RE_FUNC(0x004ECA7C, void, __cdecl, FettObject_SetHilite, (FettObject * obj));
RE_FUNC(0x004F03C8, void, __cdecl, FettObject_Relayout, (FettObject * obj, s32 ticks, s32 invalidate, s32 force));
RE_FUNC(0x004EF02A, FettObject *, __cdecl, obj_ObjectFind, (const char *name));
RE_FUNC(0x004ECD46, s32, __cdecl, obj_ObjectSetVal, (FettObject * obj, s32 msg, s32 a, s32 b, s32 c, s32 d));
RE_FUNC(0x004EBDCA, s32, __cdecl, Fett_GotoView, (const char *viewFile, const char *target, u32 flags));
RE_FUNC(0x005509C2, char *, __cdecl, Insane_PopError, (s32 all));
RE_FUNC(0x00506940, void, __cdecl, FettGui_ShowScriptsDisabled, (s32 arg));
RE_FUNC(0x00507878, void *, __cdecl, FettGui_Popup, (const char *fmt, ...));
RE_FUNC(0x005079EE, s32, __cdecl, FettGui_PopupClose, (void *win));
RE_FUNC(0x00507178, s32, __cdecl, FettGui_SetCursor, (s32 cursor));
RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x004E89C5, s32, __cdecl, KbdMod_Update, (void));
RE_FUNC(0x005A1F40, void, __cdecl, CRT_exit, (s32 code));
RE_FUNC(0x004EDE73, s32, __cdecl, FettObject_HandleInput,
        (InsaneBitmap *screen, s32 flag, s32 mx, s32 my, s32 buttons, s32 wheel, s32 ticks, s32 a7, s32 *a8));

RE_VAR(0x00659930, const char *[20], g_fettClassNames);

#define LINK_C_STR RE_ADDR(0x0060EA28)   // "D:\\Scoundrel\\Code\\Fett\\source\\Link.c" (one copy per call site, same text)

// ---- Link.c ---------------------------------------------------------------------------------------
// 004f13fd: copies the AnimRes service table (0x708664, 8 words) into the Link module's own copy.
s32 __cdecl FettLink_Startup(void)
{
    void **src = g_animSvc;
    if (src == g_linkAnimSvc) {
        ((void(__cdecl *)(const char *))g_linkDebugHost_slots[8])("Link Module: AnimRes Services are linked circularly.");
        return -1;
    }
    memcpy(g_linkAnimSvc, src, 8 * sizeof(void *));
    g_linkAnimSvc[2] = (void *)RE_CODE(0x004F2265);   // FettDebug_Fn4f2265
    g_linkAnimSvc[5] = (void *)RE_CODE(0x004F2225);   // FettObject_Fn4f2225
    LecList_Init((void *)&g_linkIndexList);
    LecList_Init((void *)&g_linkUserList);
    LecList_Init((void *)&g_linkLocalList);
    return 0;
}
RE_HOOK(0x004F13FD, FettLink_Startup);

// 004f1a14: frees the two entry lists (0x6599d4 and 0x669a04, ends 0x6599d8 / 0x669a08).
void __cdecl FettLink_FreeLists(void)
{
    LecNode *n;
    while (g_linkLocalList.first != (LecNode *)&g_linkLocalList.last) {
        n = g_linkLocalList.first;
        LecList_Remove(n);
        if (n)
            g_fettMem->Free(n, STR(RE_ADDR(0x0060EA50)), 0xEE);
    }
    while (g_linkUserList.first != (LecNode *)&g_linkUserList.last) {
        n = g_linkUserList.first;
        LecList_Remove(n);
        if (n)
            g_fettMem->Free(n, STR(RE_ADDR(0x0060EA78)), 0xF5);
    }
}
RE_HOOK(0x004F1A14, FettLink_FreeLists);

// 004f19ab: frees the lists, clears the 64 KB link hash table and frees the link nodes (list 0x6599ec).
void __cdecl FettLink_FreeAll(void)
{
    FettLink_FreeLists();
    memset((void *)RE_ADDR(0x00659A00), 0, 0x10000);
    while (g_linkIndexList.first != (LecNode *)&g_linkIndexList.last) {
        LecNode *n = g_linkIndexList.first;
        LecList_Remove(n);
        if (n)
            g_fettMem->Free(n, STR(LINK_C_STR), 0xD9);
    }
}
RE_HOOK(0x004F19AB, FettLink_FreeAll);

// 004f1485: allocates a link entry (the record, 3 bytes, key and text) and links it into `list`.
s32 __cdecl FettLink_AllocEntry(LecNode *list, void **out, const char *key, u32 keyLen, const char *text, u32 textLen)
{
    *out = g_fettMem->Alloc(keyLen + textLen + sizeof(FettLinkEntry) + 3, STR(RE_ADDR(0x0060E9BC)), 0x7A);
    if (*out == 0)
        return -1;
    FettLinkEntry *e = *out;
    memset(e, 0, keyLen + textLen + sizeof(FettLinkEntry) + 3);
    LecList_Insert(e, list, 0);
    e->key = e->strings;
    e->text = e->key + keyLen + 1;
    e->keyLen = keyLen;
    e->textLen = textLen;
    strncpy(e->key, key, keyLen);
    strncpy(e->text, text, textLen);
    return 0;
}
RE_HOOK(0x004F1485, FettLink_AllocEntry);

// ---- shell glue -----------------------------------------------------------------------------------
// 004eb360: system request (window close): in the editor asks "Quit the Editor?".
s32 __cdecl Fett_SystemRequestCallback(s32 unused, s32 event)
{
    typedef s32(__cdecl * MsgBoxFn)(void *, const char *, const char *, const char *, const char *, s32, s32, s32, const char *);
    if (event == 5) {
        s32 quit = 1;
        if (RE_GLOBAL(0x00658DF0, s32) != 0 &&
            ((MsgBoxFn)((void **)g_fettGui)[0x80 / 4])(0, "^f02System Request", "Yes", "No", 0, 0x79, 0x6E, 0,
                                                       "^f01Quit the Editor?") != 0)
            quit = 0;
        RE_GLOBAL(0x00658DF8, s32) = quit;
    }
    return 0;
}
RE_HOOK(0x004EB360, Fett_SystemRequestCallback);

// 004eb2d4: mouse event callback; runs the object input walk once per frame.
s32 __cdecl Fett_MouseCallback(s32 unused, s32 event)
{
    if (event > 0 && (event <= 3 || event == 0xF)) {
        if ((RE_GLOBAL(0x00658DF4, s32) != 0 || RE_GLOBAL(0x00658DFC, s32) == 0) &&
            RE_GLOBAL(0x00658E1C, s32) != RE_GLOBAL(0x0060DB14, s32)) {
            FettObject_HandleInput(g_fettScreenBitmap, 0, RE_GLOBAL(0x00658E2C, s32),
                                   RE_GLOBAL(0x00658E30, s32), RE_GLOBAL(0x00658E38, s32),
                                   RE_GLOBAL(0x00658E3C, s32), RE_GLOBAL(0x00658E20, s32),
                                   RE_GLOBAL(0x00658DF4, s32), &RE_GLOBAL(0x00658E00, s32));
            RE_GLOBAL(0x0060DB14, s32) = RE_GLOBAL(0x00658E1C, s32);
        }
    }
    return 0;
}
RE_HOOK(0x004EB2D4, Fett_MouseCallback);

// 004eb181: shows `text` in the object named "debug_box" (first call only, when debug is enabled).
void __cdecl Fett_ShowDebugBox(const char *text)
{
    if (RE_GLOBAL(0x00658DA4, s32) != 0 || RE_GLOBAL(0x00659648, u8) == 0)
        return;
    RE_GLOBAL(0x00658DA4, s32) = 1;
    FettObject *box = obj_ObjectFind("debug_box");
    if (box) {
        obj_ObjectSetVal(box, 0x102, 1, 1, 0, 0);
        obj_ObjectSetVal(box, 0x105, (s32)0xFF000000, 0, 0, 0);
        obj_ObjectSetVal(box, 2, Clami_ValueOfPointer(text), 0, 0, 0);
    }
}
RE_HOOK(0x004EB181, Fett_ShowDebugBox);

// 004eb20c: shows the error text, or (text == 0) all queued INSANE errors joined by a separator
// (the first plus at most 8 more), then reports "Scripts Disabled".
void __cdecl Fett_ReportErrors(const char *text)
{
    char buf[0x320];
    if (text != 0) {
        Fett_ShowDebugBox(text);
        return;
    }
    text = Insane_PopError(0);
    if (text == 0)
        return;
    strcpy(buf, text);
    for (s32 i = 0; i < 8; i++) {
        text = Insane_PopError(0);
        if (text != 0) {
            strcat(buf, STR(RE_ADDR(0x0060DB88)));
            strcat(buf, text);
        }
    }
    Fett_ShowDebugBox(buf);
    FettGui_ShowScriptsDisabled(0);
}
RE_HOOK(0x004EB20C, Fett_ReportErrors);

// 004f2872: tears down the debug window and its slots.
void __cdecl FettDebug_Shutdown(void)
{
    if (g_dbgWin != NULL)
        ((void(__cdecl *)(void *))((void **)g_fettGui)[0x1C / 4])((void *)&g_dbgWin);
    for (s32 i = 0; i < RE_GLOBAL(0x00669AF8, s32); i++) {
        void **slot = g_dbgMods[i];
        ((void(__cdecl *)(s32))slot[1])(0);
        // quirk: frees the entry at index `count`, not `i`
        ((void(__cdecl *)(void *))g_dbgHost_slots[3])((void *)g_dbgMods[RE_GLOBAL(0x00669AF8, s32)]);
    }
    RE_GLOBAL(0x00669AF8, s32) = 0;
}
RE_HOOK(0x004F2872, FettDebug_Shutdown);

// 005036f0: "Please Insert Disk %d" popup; waits for a key, ESC quits the game.
void __cdecl Fett_PumpInput(s32 disk)
{
    typedef s32(__cdecl * KeyFn)(s32);
    KeyFn getKey = (KeyFn)g_inputSvc_m[0];
    while (getKey(1) != 0) {}
    const char *fmt = ((const char *(__cdecl *)(void *, const char *))g_svcLanguage[2])(
        0, STR(RE_ADDR(0x00619860)));
    void *popup = FettGui_Popup(fmt, disk + 1);
    s32 key;
    do {
        gsys_PollInput();
        KbdMod_Update();
        key = getKey(1);
    } while (key == 0);
    FettGui_PopupClose(popup);
    if (key == 0x1B)
        CRT_exit(0);
}
RE_HOOK(0x005036F0, Fett_PumpInput);

// ---- objects --------------------------------------------------------------------------------------
// 004ecc05: unlinks and destroys one object through its class.
void __cdecl FettObject_Destroy(FettObject *obj)
{
    if (obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x0060E480)), STR(RE_ADDR(0x0060E458)), 0x15A);
        return;
    }
    if (obj == g_lastCodeObject)
        g_lastCodeObject = 0;
    if (obj == g_hilite)
        g_hilite = 0;
    if (obj->code != 0)
        ((void(__cdecl *)(void *))g_fettScript[2])(obj->code);   // free the script code
    LecList_Remove(&obj->node);
    obj->vtbl->Destroy(&obj);
    RE_GLOBAL(0x00659984, s32)--;
}
RE_HOOK(0x004ECC05, FettObject_Destroy);

void __cdecl FettObject_Select(FettObject *a, FettObject *b, s32 force, s32 invalidate);

// 004ec9e3: asks for an object type, creates it, selects it and highlights it.
FettObject *__cdecl FettObject_NewFromMenu(void)
{
    typedef s32(__cdecl * ChooseFn)(void *, const char *, s32, const char **, void *);
    s32 sel = ((ChooseFn)((void **)g_fettGui)[0x7C / 4])(0, "^f02Choose an object type",
                                                         RE_GLOBAL(0x00659988, s32), g_fettClassNames,
                                                         (void *)RE_ADDR(0x006597E8));
    if (sel < 0)
        return 0;
    FettScrObjVtbl *cls = g_fettClasses[sel].vtbl;   // class table entry: vtbl, ...
    FettObject *obj = FettObject_Create(cls->Describe(4), sel);
    if (obj == 0)
        return 0;
    FettObject_Select(obj, 0, 0, 1);
    obj->flags |= 4;
    FettObject_SetHilite(obj);
    return obj;
}
RE_HOOK(0x004EC9E3, FettObject_NewFromMenu);

// 004ef997: deselects every selected/flagged (0x1004) object except a and b, then relayouts it.
void __cdecl FettObject_Select(FettObject *a, FettObject *b, s32 force, s32 invalidate)
{
    for (FettObject *o = (FettObject *)g_fettObjList.first; o != (FettObject *)&g_fettObjList.last;
         o = (FettObject *)o->node.succ) {
        if (o == a || o == b)
            continue;
        if ((o->flags & 0x1004) == 0)
            continue;
        o->flags &= ~4u;
        o->flags &= ~0x1000u;
        if (g_hilite == o)
            FettObject_SetHilite(0);
        FettObject_Relayout(o, force, invalidate, invalidate);
    }
}
RE_HOOK(0x004EF997, FettObject_Select);

// 004ecca3: lets the class handle the activation; otherwise follows a link (flag 8) or runs the
// object's code (flag 0x10). Argument e is unused.
s32 __cdecl obj_ObjectActivate(FettObject *obj, s32 a, s32 b, s32 c, s32 d, s32 e)
{
    if (obj->vtbl->MouseEvent(obj, a, b, c + d) != 0)
        return 0;
    if (obj->flags & 8) {
        Fett_GotoView(obj->linkView, obj->linkTarget, 0);
        return -1;
    }
    if ((obj->flags & 0x10) && obj->code != 0) {
        g_lastCodeObject = obj;
        ((void(__cdecl *)(void *, s32))g_fettScript[9])(obj->code, 0);   // run the script code
        return -2;
    }
    return 0;
}
RE_HOOK(0x004ECCA3, obj_ObjectActivate);

// ---- text link index (Link.c) ---------------------------------------------------------------------
RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect_l, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color));
RE_FUNC(0x005A4230, s32, __cdecl, Crt_Strnicmp, (const char *a, const char *b, s32 n));

#define LINK_INDEX_LIST &g_linkIndexList   // index entries (FettLink_AllocEntry)
#define LINK_LOCAL_LIST &g_linkLocalList   // local link records (FettLink), one per match
#define LINK_HASH ((u8 *)RE_ADDR(0x00659A00)) // 64 KB: flag per first two characters of every index key (all four letter cases)

// Folds a key character the way the four hash variants of FettLink_LoadIndex do: `up` maps a-z to A-Z, `low` maps
// A-Z to a-z; the char is the signed byte of the key, only the low 8 bits are used for the table index.
static inline s32 LinkFoldUp(s8 c) { return (c >= 0x61 && c <= 0x7a) ? c - 0x20 : c; }
static inline s32 LinkFoldLow(s8 c) { return (c >= 0x41 && c <= 0x5a) ? c + 0x20 : c; }
static inline void LinkMark(s32 a, s32 b) { LINK_HASH[((a & 0xff) << 8) | (b & 0xff)] = 1; }

// 004f1564: reads an index file ("<dir><name>", text mode): every line whose first token starts with a printable
// character becomes an entry (key = the text from token 2 on, text = the line up to it) and marks the four
// letter case spellings of the key's first two characters in the hash table. Frees the old index first.
// Returns 0, or -1 when the file cannot be opened. A key of one character also reads its terminator.
s32 __cdecl FettLink_LoadIndex(const char *dir, const char *name)
{
    char path[0x100];
    char line[0xC8];
    char *entry;

    FettLink_FreeAll();
    sprintf(path, "%s%s", dir, name);
    void *file = ((void *(__cdecl *)(const char *, const char *))((void **)g_fettFile)[0])(path, "rt");
    if (file == 0) {
        Insane_ErrorPrintf("Can't open index file %s", path);
        return -1;
    }
    FettGui_SetCursor(2);
    while (g_fettFile->Gets(file, line, 0xC7) != 0) {
        if (*(s8 *)FettSkipTokens(line, 0) <= 0x20)
            continue;
        char *key = FettSkipTokens(line, 2);
        if (FettLink_AllocEntry((LecNode *)LINK_INDEX_LIST, (void **)&entry, key, strlen(key), line, key - line) != 0) {
            Insane_ErrorPrintf("Can't allocate index entry");
            continue;
        }
        const s8 *k = (const s8 *)((FettLinkEntry *)entry)->key;   // the stored key copy
        LinkMark(LinkFoldUp(k[0]), LinkFoldUp(k[1]));
        LinkMark(LinkFoldUp(k[0]), LinkFoldLow(k[1]));
        LinkMark(LinkFoldLow(k[0]), LinkFoldUp(k[1]));
        LinkMark(LinkFoldLow(k[0]), LinkFoldLow(k[1]));
    }
    FettGui_SetCursor(0);
    ((void(__cdecl *)(void *))((void **)g_fettFile)[1])(file);
    return 0;
}
RE_HOOK(0x004F1564, FettLink_LoadIndex);

RE_FUNC(0x004F1DA8, s32, __cdecl, FettLink_AddLocal_s,
        (const char *text, s32 textLen, const char *tag, s32 tagLen, s32 x, s32 y, s32 handle, void *node));

// (The three lists are walked backwards: from the last node (list+8) along pred (+0) to the head sentinel (list+0).)
// 004f1aae: scans `text` for local links "<tag@text>" (each one is passed to FettLink_AddLocal and its "<tag@"
// part and the closing '>' are overwritten with CR (0xd), so the visible text stays in place), then finds every
// index key in the text (case-insensitive, not preceded or followed by a letter) and adds a link record (FettLink) for it
// to the local list (FettLink_DrawGlyph underlines the text with them).
// Always returns 0. Original bugs kept: a '<' without '@' or '>' makes the scan run past the terminator (it
// overwrites it with CR); the hash index of a char >= 0x80 is negative (reads before the table).
s32 __cdecl FettLink_Add(const char *text, s32 color, s32 hoverColor, s32 handle, void *node)
{
    s8 prev = 0;
    s32 len = strlen(text);
    char *p = (char *)text;
    for (; *(u8 *)p != 0; p++) {
        if (*(u8 *)p != 0x3c)
            continue;
        char *open = p;
        char *at;
        while (*(u8 *)p != 0 && *(u8 *)p != 0x40)
            p++;
        at = p;
        while (*(u8 *)p != 0 && *(u8 *)p != 0x3e)
            p++;
        char *close = p;
        FettLink_AddLocal_s(at + 1, close - at - 1, open + 1, at - open - 1, color, hoverColor, handle, node);
        memset(open, 0xd, at - open + 1);
        *p = 0xd;
    }
    for (s32 i = 0; i < len; i++) {
        s8 cur = text[i];
        if (LINK_HASH[((s32)cur << 8) | (u8)text[i + 1]] != 0) {
            for (LecNode *n = g_linkIndexList.last; n != (LecNode *)LINK_INDEX_LIST; n = n->pred) {
                const char *key = ((FettLinkEntry *)n)->key;
                s32 keyLen = ((FettLinkEntry *)n)->keyLen;
                if (i + keyLen > len)
                    continue;
                if ((prev >= 0x41 && prev <= 0x5a) || (prev >= 0x61 && prev <= 0x7a))
                    continue;
                s8 after = text[i + keyLen];
                if ((after >= 0x41 && after <= 0x5a) || (after >= 0x61 && after <= 0x7a))
                    continue;
                if (Crt_Strnicmp(text + i, key, keyLen) != 0)
                    continue;
                FettLink *rec = g_fettMem->Alloc(sizeof(FettLink), STR(RE_ADDR(0x0060EAAC)), 0x164);
                if (rec == 0) {
                    Insane_ErrorPrintf("Can't alloc link struct");
                    continue;
                }
                memset(rec, 0, sizeof(FettLink));
                LecList_Insert(rec, (void *)LINK_LOCAL_LIST, 0);
                rec->entry = (FettLinkEntry *)n;
                rec->start = text + i;
                rec->end = text + i + keyLen;
                rec->color = color;
                rec->hoverColor = hoverColor;
                rec->handle = handle;
            }
        }
        prev = cur;
    }
    return 0;
}
RE_HOOK(0x004F1AAE, FettLink_Add);

RE_VAR(0x00708618, void* *, g_fettDebugSvc);  // VIRTHERC service, used here as a text console (names are guesses)
RE_VAR_DEF(0x00708618, 0x4, void* *, g_fettDebugSvc);

// 004f1fc1: finds the local link record under (x, y). Every record has rectCount rectangles;
// flag 1 marks the record under the cursor (all others are cleared first). Sets
// 0x669a18 (handle of the hit) and 0x669a1c (the hit differs from the previous one), remembers the record in
// 0x669a20 and returns the index entry's text; *objOut gets the entry's object. Returns 0 (and clears the
// remembered record) when nothing is hit. With the debug flags 0xc0000000 set in 0x669a10 it first prints
// "Local Links" and every record through the console service.
char *__cdecl FettLink_HitTest(s32 x, s32 y, FettObject **objOut)
{
    typedef s32(__cdecl * Fn1)(s32);
    typedef void(__cdecl * Fn3)(s32, s32, s32);
    typedef void(__cdecl * Fn2)(s32, s32);
    typedef void(__cdecl * PrintFn)(const char *, ...);

    RE_GLOBAL(0x00669A18, s32) = 0;
    RE_GLOBAL(0x00669A1C, s32) = 0;
    if ((RE_GLOBAL(0x00669A10, u32) & 0xC0000000) != 0) {
        s32 r1 = ((Fn1)g_fettDebugSvc[0x18 / 4])(0x20);
        s32 r2 = ((Fn1)g_fettDebugSvc[0x1C / 4])(r1);
        ((Fn3)g_fettDebugSvc[0x14 / 4])(0, 0, r2);
        ((Fn2)g_fettDebugSvc[0])(0, 0);
        ((PrintFn)g_fettDebugSvc[0xC / 4])("Local Links\n");
        for (LecNode *n = g_linkLocalList.last; n != (LecNode *)LINK_LOCAL_LIST; n = n->pred) {
            FettLink *l = (FettLink *)n;
            const u8 *t = (const u8 *)l->start;
            ((PrintFn)g_fettDebugSvc[0xC / 4])("%ld. (%d,%d,%d,%d)   '%c%c%c%c...'\n", l->handle, l->rects[0].x,
                                               l->rects[0].y, l->rects[0].w, l->rects[0].h, t[0], t[1], t[2], t[3]);
        }
    }
    for (LecNode *n = g_linkLocalList.last; n != (LecNode *)LINK_LOCAL_LIST; n = n->pred)
        ((FettLink *)n)->flags &= ~1;
    for (LecNode *n = g_linkLocalList.last; n != (LecNode *)LINK_LOCAL_LIST; n = n->pred) {
        FettLink *l = (FettLink *)n;
        for (s32 i = 0; i < l->rectCount; i++) {
            s32 *r = &l->rects[i].x;
            if (x < r[0] || y < r[1] || x >= r[0] + r[2] || y >= r[1] + r[3])
                continue;
            l->flags |= 1;
            RE_GLOBAL(0x00669A18, s32) = l->handle;
            RE_GLOBAL(0x00669A1C, s32) = (n != g_linkLastNode);
            if (objOut != 0)
                *objOut = l->entry->object;
            g_linkLastNode = n;
            return l->entry->text;
        }
    }
    g_linkLastNode = NULL;
    return 0;
}
RE_HOOK(0x004F1FC1, FettLink_HitTest);

// ---- text link drawing and the debug window (Link.c / Debug.c) ---------------------------------------
RE_VAR(0x00669A24, uintptr_t, g_linkLastChar);             // text position of the previous glyph, like `pos`
RE_VAR_DEF(0x00669A24, 0x4, uintptr_t, g_linkLastChar);
#define g_linkOffset RE_GLOBAL(0x00669A28, s32)    // added to the character code (the '{' '}' paging of fonts above 256 glyphs)
#define g_linkLastEndX RE_GLOBAL(0x0060E8F4, s32)  // end x of the previous underlined glyph
#define g_linkLastY RE_GLOBAL(0x0060E8F8, s32)     // its y (-1 after a visible non space glyph that was not a link)
RE_FUNC(0x00531BEE, void, __cdecl, Bitmap_HLine_l, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 len, s32 color));

// 004f2265 (was FettDebug_Fn4f2265; AnimRes service slot 2, installed by FettLink_Startup): the glyph draw hook of the text
// link module. `pos` is the address of the character in the text being drawn.
// A glyph inside a link record (start .. end) is
// recorded in the record's rectangles (at most two, a new one when the line changes; flag 1 selects the hover colour)
// and drawn with an underline (a horizontal line below the glyph, joined with the previous glyph's when it follows on the
// same line within 0x32 pixels), then the original glyph function (slot 2 of the saved table) draws it. Characters above
// the font size 0x100 use '{' / '}' to page through the high glyphs. Always returns 0.
s32 __cdecl FettLink_DrawGlyph(void *font, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 color, s32 a20, s32 ch, s32 a28,
                               uintptr_t pos)
{
    typedef s32(__cdecl * Fn1)(void *);
    typedef s32(__cdecl * Fn2)(void *, s32);
    typedef s32(__cdecl * DrawFn)(void *, InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, s32, s32, uintptr_t);
    if (pos < g_linkLastChar || pos > g_linkLastChar + 0x64)
        g_linkOffset = 0;
    if (((Fn1)g_animSvc[0x1C / 4])(font) > 0x100) {
        if (ch == 0x7B) {
            g_linkOffset += 0x100;
            g_linkLastChar = pos - 1;
            return 0;
        }
        if (ch == 0x7D) {
            g_linkOffset -= 0x100;
            if (g_linkOffset < 0)
                g_linkOffset = 0;
            g_linkLastChar = pos;
            return 0;
        }
        ch += g_linkOffset;
    }
    if (font != 0 && ch > 0x20) {
        s32 w = ((Fn2)g_animSvc[0x14 / 4])(font, ch);
        s32 below = ((Fn2)g_animSvc[0x18 / 4])(font, 0x70);
        s32 inside;
        if (clip == 0)
            inside = (y + below) >= 0 && (u32)y <= (u32)bm->height;
        else
            inside = (y + below) >= clip->y && y <= clip->y + clip->h;
        if (inside) {
            for (LecNode *n = g_linkLocalList.last; n != (LecNode *)LINK_LOCAL_LIST; n = n->pred) {
                FettLink *l = (FettLink *)n;
                if (pos < (uintptr_t)l->start || pos >= (uintptr_t)l->end)
                    continue;
                s32 *rects = &l->rects[0].x;
                s32 *count = &l->rectCount;
                if (pos == (uintptr_t)l->start || g_linkLastChar < (uintptr_t)l->start || g_linkLastChar > pos) {
                    rects[0] = x;
                    rects[1] = y;
                    rects[2] = w;
                    rects[3] = below;
                    *count = 1;
                } else if (*count != 0) {
                    s32 *last = rects + (*count - 1) * 4;
                    if (last[1] == y) {
                        last[2] += w;
                    } else if (*count < 2) {
                        s32 *r = rects + *count * 4;
                        r[0] = x;
                        r[1] = y;
                        r[2] = w;
                        r[3] = below;
                        (*count)++;
                    }
                }
                color = (l->flags & 1) ? l->hoverColor : l->color;
                if (g_linkLastY == y && x > g_linkLastEndX && x < g_linkLastEndX + 0x32 && pos != (uintptr_t)l->start &&
                    pos != (uintptr_t)l->start + 1)
                    Bitmap_HLine_l(bm, clip, g_linkLastEndX, y + below, w + x - g_linkLastEndX, color);
                else
                    Bitmap_HLine_l(bm, clip, x, y + below, w, color);
                ((DrawFn)g_animSvc[2])(font, bm, clip, x, y, color, a20, ch, a28, pos);
                g_linkLastChar = pos;
                g_linkLastEndX = x + w;
                g_linkLastY = y;
                return 0;
            }
        }
    }
    if (ch != 0x20)
        g_linkLastY = -1;
    ((DrawFn)g_animSvc[2])(font, bm, clip, x, y, color, a20, ch, a28, pos);
    g_linkLastChar = pos;
    return 0;
}
RE_HOOK(0x004F2265, FettLink_DrawGlyph);

// ---- Debug.c: the "Debug Data" window ------------------------------------------------------------------
#define g_dbgShow RE_GLOBAL(0x00669ADC, s32)        // wanted: window shown
#define g_dbgCur RE_GLOBAL(0x00669A30, s32)         // module chosen with "Set..."
#define g_dbgCount RE_GLOBAL(0x00669AF8, s32)

// 004f26f2 (FettDebug_Register's Startup): collects the DEBUG modules (at most 0x14) and asks each for its name (Describe(0))
// and then to start (slot 1 with 0). The default window rectangle is 0x17c, 0x14, 0x104, 0x1cc. Returns 0, -1 / -2 when a
// module entry cannot be fetched / acquired.
s32 __cdecl FettDebug_Startup(void)
{
    typedef s32(__cdecl * Fn1)(const char *);
    typedef void *(__cdecl * Fn2)(const char *, s32);
    typedef void **(__cdecl * AcquireFn)(const char *, void *);
    typedef char *(__cdecl * DescribeFn)(s32);
    typedef void(__cdecl * ShowFn)(s32);
    g_dbgShow = 0;
    g_dbgWin = 0;
    g_dbgCur = 0;
    RE_GLOBAL(0x00669AE8, s32) = 0x17C;
    RE_GLOBAL(0x00669AEC, s32) = 0x14;
    RE_GLOBAL(0x00669AF0, s32) = 0x104;
    RE_GLOBAL(0x00669AF4, s32) = 0x1CC;
    g_dbgCount = 0;
    s32 n = ((Fn1)g_dbgHost_slots[0x1C / 4])("DEBUG");
    for (s32 i = 0; i < n && i < 0x14; i++) {
        void *entry = ((Fn2)g_dbgHost_slots[0x18 / 4])("DEBUG", i);
        if (entry == 0) {
            Insane_ErrorPrintf("%s line %d: GetEntry Error.", "D:\\Scoundrel\\Code\\Fett\\source\\Debug.c", 0x70);
            return -1;
        }
        g_dbgMods[g_dbgCount] = ((AcquireFn)g_dbgHost_slots[0x8 / 4])("DEBUG", entry);
        if (g_dbgMods[g_dbgCount] == 0) {
            Insane_ErrorPrintf("%s line %d: GetEntry Error.", "D:\\Scoundrel\\Code\\Fett\\source\\Debug.c", 0x78);
            return -2;
        }
        g_dbgNames[g_dbgCount] = ((DescribeFn)g_dbgMods[g_dbgCount][0])(0);
        g_dbgCount++;
    }
    for (s32 i = 0; i < g_dbgCount; i++)
        ((ShowFn)g_dbgMods[i][1])(0);
    return 0;
}
RE_HOOK(0x004F26F2, FettDebug_Startup);

// 004f2a55 (was FettAnim_ChooseModule): owner callback of the debug window and its "Set..." button. Message 5 (control
// notification): code 0x1e (close box) clears the wanted flag; code 0 opens the module chooser and tells every module
// whether it is the chosen one (-1) or not (0). Message 0xa (painted): clears the client area and lists the console lines.
s32 __cdecl FettDebug_WindowProc(void *win, s32 msg, s32 code, s32 cookie)
{
    typedef s32(__cdecl * ChooseFn)(void *, const char *, s32, void *, void *);
    typedef void(__cdecl * ShowFn)(s32);
    typedef void *(__cdecl * Fn0)(void);
    typedef s32(__cdecl * Fn2)(void *, const char *);
    if (msg == 5) {
        if (code == 0x1E) {
            g_dbgShow = 0;
        } else if (code == 0) {
            s32 sel = ((ChooseFn)((void **)g_fettGui)[0x7C / 4])(0, "^f02Choose module to modify", g_dbgCount, (void *)g_dbgNames, 0);
            if (sel >= 0) {
                g_dbgCur = sel;
                for (s32 i = 0; i < g_dbgCount; i++)
                    ((ShowFn)g_dbgMods[i][1])(i == g_dbgCur ? -1 : 0);
            }
        }
    } else if (msg == 0xA) {
        typedef s32(__cdecl * LinesFn)(void);
        typedef char *(__cdecl * LineFn)(s32);
        s32 lines = ((LinesFn)g_fettDebugSvc[0x18 / 4])();
        void *font = ((Fn0)((void **)g_fettGui)[0xC / 4])();
        InsaneBitmap *bm = ((GuiWindow *)win)->surface;
        InsaneRect *rect = &((GuiWindow *)win)->clientSurface;
        Bitmap_FillRect_l(bm, rect, rect->x, rect->y, rect->w, rect->h, 0);
        s32 yy = 5;
        void **text = g_fettTextSvc;
        for (s32 i = 0; i < lines; i++) {
            char *str = ((LineFn)g_fettDebugSvc[0x20 / 4])(i);
            ((s32(__cdecl *)(void *, InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, s32, InsaneRect *, char *))text[0x18 / 4])(
                font, bm, rect, rect->x + 4, rect->y + yy, 6, 0, 0, rect, str);
            yy += ((Fn2)text[0xC / 4])(font, str);
        }
    }
    return 0;
}
RE_HOOK(0x004F2A55, FettDebug_WindowProc);

// 004f28e8: per frame: opens the "Debug Data" dialog (with a "Set..." button, hotkey 's') when it is wanted and not open, tells
// every module to show (its argument is -1 for the chosen module, else 0); closes it and tells the modules to stop (0) when it is
// no longer wanted; then repaints the window.
void __cdecl Fett_DebugOverlay(void)
{
    typedef void(__cdecl * ShowFn)(s32);
    typedef s32(__cdecl * DlgFn)(void **, s32, void *, s32, s32, s32, s32, void *, intptr_t, u32, void *, void *, const char *);
    typedef s32(__cdecl * BtnFn)(void **, s32, void *, s32, s32, s32, s32, void *, intptr_t, u32, void *, const char *, s32);
    typedef void(__cdecl * WinFn)(void *, InsaneRect *, s32);
    typedef void(__cdecl * DestroyFn)(void **);
    void **gui = (void **)g_fettGui;
    if (g_dbgShow != 0 && g_dbgWin == 0) {
        ((DlgFn)gui[0x44 / 4])(&g_dbgWin, 1, 0, RE_GLOBAL(0x00669AE8, s32), RE_GLOBAL(0x00669AEC, s32), RE_GLOBAL(0x00669AF0, s32),
                               RE_GLOBAL(0x00669AF4, s32), (void *)RE_CODE(0x004F2A55), 0, 0xB0012, 0, 0, "Debug Data");
        if (g_dbgWin != 0)
            ((BtnFn)gui[0x4C / 4])(0, 0x14, g_dbgWin, -0x19, 5, 0x50, 0x12, (void *)RE_CODE(0x004F2A55), 0, 0x1000, 0, "^f01Set...", 0x73);
        for (s32 i = 0; i < g_dbgCount; i++)
            ((ShowFn)g_dbgMods[i][1])(i == g_dbgCur ? -1 : 0);
    } else if (g_dbgShow == 0 && g_dbgWin != 0) {
        ((DestroyFn)gui[0x1C / 4])(&g_dbgWin);
        for (s32 i = 0; i < g_dbgCount; i++)
            ((ShowFn)g_dbgMods[i][1])(0);
    }
    if (g_dbgWin != 0) {
        ((WinFn)gui[0x3C / 4])(g_dbgWin, 0, 0);
        ((WinFn)gui[0x40 / 4])(g_dbgWin, 0, 0);
    }
}
RE_HOOK(0x004F28E8, Fett_DebugOverlay);
