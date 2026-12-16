// Fett/source/Link.c and shell glue: link list teardown, link entry allocation, debug box,
// error reporting, object destroy/select/activate. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include <stdio.h>

#include "fett_classio.h"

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
        (s32 screen, s32 flag, s32 mx, s32 my, s32 buttons, s32 wheel, s32 ticks, s32 a7, s32 *a8));

#define LINK_C_STR 0x0060EA28   // "D:\\Scoundrel\\Code\\Fett\\source\\Link.c" (one copy per call site, same text)

// ---- Link.c ---------------------------------------------------------------------------------------
// 004f13fd: copies the AnimRes service table (0x708664, 8 words) into the Link module's own copy.
s32 __cdecl FettLink_Startup(void)
{
    void **src = RE_GLOBAL(0x00708664, void **);
    if (src == RE_ARRAY(0x006599B0, void *)) {
        ((void(__cdecl *)(const char *))RE_GLOBAL(0x006599E0, void **)[8])("Link Module: AnimRes Services are linked circularly.");
        return -1;
    }
    memcpy(RE_ARRAY(0x006599B0, void *), src, 8 * sizeof(void *));
    RE_ARRAY(0x006599B0, void *)[2] = (void *)0x004F2265;   // FettDebug_Fn4f2265
    RE_ARRAY(0x006599B0, void *)[5] = (void *)0x004F2225;   // FettObject_Fn4f2225
    LecList_Init((void *)0x006599E8);
    LecList_Init((void *)0x00669A00);
    LecList_Init((void *)0x006599D0);
    return 0;
}
RE_HOOK(0x004F13FD, FettLink_Startup);

// 004f1a14: frees the two entry lists (0x6599d4 and 0x669a04, ends 0x6599d8 / 0x669a08).
void __cdecl FettLink_FreeLists(void)
{
    LecNode *n;
    while (RE_GLOBAL(0x006599D4, LecNode *) != (LecNode *)0x006599D8) {
        n = RE_GLOBAL(0x006599D4, LecNode *);
        LecList_Remove(n);
        if (n)
            g_fettMem->Free(n, STR(0x0060EA50), 0xEE);
    }
    while (RE_GLOBAL(0x00669A04, LecNode *) != (LecNode *)0x00669A08) {
        n = RE_GLOBAL(0x00669A04, LecNode *);
        LecList_Remove(n);
        if (n)
            g_fettMem->Free(n, STR(0x0060EA78), 0xF5);
    }
}
RE_HOOK(0x004F1A14, FettLink_FreeLists);

// 004f19ab: frees the lists, clears the 64 KB link hash table and frees the link nodes (list 0x6599ec).
void __cdecl FettLink_FreeAll(void)
{
    FettLink_FreeLists();
    memset((void *)0x00659A00, 0, 0x10000);
    while (RE_GLOBAL(0x006599EC, LecNode *) != (LecNode *)0x006599F0) {
        LecNode *n = RE_GLOBAL(0x006599EC, LecNode *);
        LecList_Remove(n);
        if (n)
            g_fettMem->Free(n, STR(LINK_C_STR), 0xD9);
    }
}
RE_HOOK(0x004F19AB, FettLink_FreeAll);

// 004f1485: allocates a link entry (0x23 header bytes + key + text) and links it into `list`.
// Layout: +8 key pointer, +0xc text pointer, +0x10 key length, +0x14 text length; strings follow at +0x20.
s32 __cdecl FettLink_AllocEntry(LecNode *list, void **out, const char *key, u32 keyLen, const char *text, u32 textLen)
{
    *out = g_fettMem->Alloc(keyLen + textLen + 0x23, STR(0x0060E9BC), 0x7A);
    if (*out == 0)
        return -1;
    u8 *e = *out;
    memset(e, 0, keyLen + textLen + 0x23);
    LecList_Insert(e, list, 0);
    *(u8 **)(e + 8) = e + 0x20;
    *(u8 **)(e + 0xC) = *(u8 **)(e + 8) + keyLen + 1;
    *(u32 *)(e + 0x10) = keyLen;
    *(u32 *)(e + 0x14) = textLen;
    strncpy(*(char **)(e + 8), key, keyLen);
    strncpy(*(char **)(e + 0xC), text, textLen);
    return 0;
}
RE_HOOK(0x004F1485, FettLink_AllocEntry);

// ---- shell glue -----------------------------------------------------------------------------------
// 004eb360: system request (window close): in the editor asks "Quit the Editor?".
s32 __cdecl Fett_SystemRequestCallback(s32 unused, s32 event)
{
    typedef s32(__cdecl * MsgBoxFn)(s32, const char *, const char *, const char *, s32, s32, s32, s32, const char *);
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
            FettObject_HandleInput(RE_GLOBAL(0x00658E08, s32), 0, RE_GLOBAL(0x00658E2C, s32),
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
        obj_ObjectSetVal(box, 2, (s32)text, 0, 0, 0);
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
            strcat(buf, STR(0x0060DB88));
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
    if (RE_GLOBAL(0x00669AD8, s32) != 0)
        ((void(__cdecl *)(void *))((void **)g_fettGui)[0x1C / 4])((void *)0x00669AD8);
    for (s32 i = 0; i < RE_GLOBAL(0x00669AF8, s32); i++) {
        void **slot = RE_ARRAY(0x00669A88, void **)[i];
        ((void(__cdecl *)(s32))slot[1])(0);
        // quirk: frees the entry at index `count`, not `i`
        ((void(__cdecl *)(void *))RE_GLOBAL(0x00669A34, void **)[3])(RE_ARRAY(0x00669A88, void *)[RE_GLOBAL(0x00669AF8, s32)]);
    }
    RE_GLOBAL(0x00669AF8, s32) = 0;
}
RE_HOOK(0x004F2872, FettDebug_Shutdown);

// 005036f0: "Please Insert Disk %d" popup; waits for a key, ESC quits the game.
void __cdecl Fett_PumpInput(s32 disk)
{
    typedef s32(__cdecl * KeyFn)(s32);
    KeyFn getKey = (KeyFn)RE_GLOBAL(0x0070864C, void **)[0];
    while (getKey(1) != 0) {}
    const char *fmt = ((const char *(__cdecl *)(s32, const char *))RE_GLOBAL(0x00708648, void **)[2])(
        0, STR(0x00619860));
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
        Insane_ErrorPrintf(STR(0x0060E480), STR(0x0060E458), 0x15A);
        return;
    }
    if (obj == RE_GLOBAL(0x0065998C, FettObject *))
        RE_GLOBAL(0x0065998C, FettObject *) = 0;
    if (obj == RE_GLOBAL(0x00659990, FettObject *))
        RE_GLOBAL(0x00659990, FettObject *) = 0;
    if (obj->code != 0)
        ((void(__cdecl *)(void *))RE_GLOBAL(0x0070865C, void **)[2])(obj->code);   // free the script code
    LecList_Remove(&obj->node);
    obj->vtbl->Destroy(&obj);
    RE_GLOBAL(0x00659984, s32)--;
}
RE_HOOK(0x004ECC05, FettObject_Destroy);

void __cdecl FettObject_Select(FettObject *a, FettObject *b, s32 force, s32 invalidate);

// 004ec9e3: asks for an object type, creates it, selects it and highlights it.
FettObject *__cdecl FettObject_NewFromMenu(void)
{
    typedef s32(__cdecl * ChooseFn)(s32, const char *, s32, void *, void *);
    s32 sel = ((ChooseFn)((void **)g_fettGui)[0x7C / 4])(0, "^f02Choose an object type",
                                                         RE_GLOBAL(0x00659988, s32), (void *)0x00659930,
                                                         (void *)(0x006596F0 + 0xF8));
    if (sel < 0)
        return 0;
    FettScrObjVtbl *cls = *(FettScrObjVtbl **)(0x006596F0 + sel * 12);   // class table entry: vtbl, ...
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
    for (FettObject *o = (FettObject *)RE_GLOBAL(0x007085F4, LecNode *); o != (FettObject *)0x007085F8;
         o = (FettObject *)o->node.succ) {
        if (o == a || o == b)
            continue;
        if ((o->flags & 0x1004) == 0)
            continue;
        o->flags &= ~4u;
        o->flags &= ~0x1000u;
        if (RE_GLOBAL(0x00659990, FettObject *) == o)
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
        RE_GLOBAL(0x0065998C, FettObject *) = obj;
        ((void(__cdecl *)(void *, s32))RE_GLOBAL(0x0070865C, void **)[9])(obj->code, 0);   // run the script code
        return -2;
    }
    return 0;
}
RE_HOOK(0x004ECCA3, obj_ObjectActivate);

// ---- text link index (Link.c) ---------------------------------------------------------------------
RE_FUNC(0x005A4230, s32, __cdecl, Crt_Strnicmp, (const char *a, const char *b, s32 n));

#define LINK_INDEX_LIST 0x006599E8   // index entries (FettLink_AllocEntry); +0x18/+0x1c are set by FettLink_AddLocal
#define LINK_LOCAL_LIST 0x006599D0   // local link records (0x48 bytes), one per match
#define LINK_HASH ((u8 *)0x00659A00) // 64 KB: flag per first two characters of every index key (all four letter cases)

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
        const s8 *k = (const s8 *)FIELD(entry, 8);   // the stored key copy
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
// index key in the text (case-insensitive, not preceded or followed by a letter) and adds a 0x48 byte link record
// for it to the local list: +0x28 index entry, +0x34 / +0x38 start / end in `text`, +0x3c x, +0x40 y, +0x44 handle.
// Always returns 0. Original bugs kept: a '<' without '@' or '>' makes the scan run past the terminator (it
// overwrites it with CR); the hash index of a char >= 0x80 is negative (reads before the table).
s32 __cdecl FettLink_Add(const char *text, s32 x, s32 y, s32 handle, void *node)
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
        FettLink_AddLocal_s(at + 1, close - at - 1, open + 1, at - open - 1, x, y, handle, node);
        memset(open, 0xd, at - open + 1);
        *p = 0xd;
    }
    for (s32 i = 0; i < len; i++) {
        s8 cur = text[i];
        if (LINK_HASH[((s32)cur << 8) | (u8)text[i + 1]] != 0) {
            for (LecNode *n = RE_GLOBAL(0x006599F0, LecNode *); n != (LecNode *)LINK_INDEX_LIST; n = n->pred) {
                const char *key = (const char *)FIELD(n, 8);
                s32 keyLen = FIELD(n, 0x10);
                if (i + keyLen > len)
                    continue;
                if ((prev >= 0x41 && prev <= 0x5a) || (prev >= 0x61 && prev <= 0x7a))
                    continue;
                s8 after = text[i + keyLen];
                if ((after >= 0x41 && after <= 0x5a) || (after >= 0x61 && after <= 0x7a))
                    continue;
                if (Crt_Strnicmp(text + i, key, keyLen) != 0)
                    continue;
                u8 *rec = g_fettMem->Alloc(0x48, STR(0x0060EAAC), 0x164);
                if (rec == 0) {
                    Insane_ErrorPrintf("Can't alloc link struct");
                    continue;
                }
                memset(rec, 0, 0x48);
                LecList_Insert(rec, (void *)LINK_LOCAL_LIST, 0);
                FIELD(rec, 0x28) = (s32)n;
                FIELD(rec, 0x34) = (s32)(text + i);
                FIELD(rec, 0x38) = (s32)(text + i + keyLen);
                FIELD(rec, 0x3c) = x;
                FIELD(rec, 0x40) = y;
                FIELD(rec, 0x44) = handle;
            }
        }
        prev = cur;
    }
    return 0;
}
RE_HOOK(0x004F1AAE, FettLink_Add);

#define g_fettDebugSvc RE_GLOBAL(0x00708618, void **)   // VIRTHERC service, used here as a text console (names are guesses)

// 004f1fc1: finds the local link record under (x, y). Every record has `count` (+0x2c) rectangles of 16 bytes
// (x, y, w, h) from +8; flag 1 of +0x30 marks the record under the cursor (all others are cleared first). Sets
// 0x669a18 (handle of the hit) and 0x669a1c (the hit differs from the previous one), remembers the record in
// 0x669a20 and returns the index entry's text (+0xc); *objOut gets the entry's +0x1c. Returns 0 (and clears the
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
        for (LecNode *n = RE_GLOBAL(0x006599D8, LecNode *); n != (LecNode *)LINK_LOCAL_LIST; n = n->pred) {
            const u8 *t = (const u8 *)FIELD(n, 0x34);
            ((PrintFn)g_fettDebugSvc[0xC / 4])("%ld. (%d,%d,%d,%d)   '%c%c%c%c...'\n", FIELD(n, 0x44), FIELD(n, 8),
                                               FIELD(n, 0xC), FIELD(n, 0x10), FIELD(n, 0x14), t[0], t[1], t[2], t[3]);
        }
    }
    for (LecNode *n = RE_GLOBAL(0x006599D8, LecNode *); n != (LecNode *)LINK_LOCAL_LIST; n = n->pred)
        FIELD(n, 0x30) &= ~1;
    for (LecNode *n = RE_GLOBAL(0x006599D8, LecNode *); n != (LecNode *)LINK_LOCAL_LIST; n = n->pred) {
        for (s32 i = 0; i < FIELD(n, 0x2C); i++) {
            s32 *r = (s32 *)((u8 *)n + i * 16 + 8);
            if (x < r[0] || y < r[1] || x >= r[0] + r[2] || y >= r[1] + r[3])
                continue;
            FIELD(n, 0x30) |= 1;
            RE_GLOBAL(0x00669A18, s32) = FIELD(n, 0x44);
            RE_GLOBAL(0x00669A1C, s32) = (n != RE_GLOBAL(0x00669A20, LecNode *));
            if (objOut != 0)
                *(s32 *)objOut = FIELD(FIELD(n, 0x28), 0x1C);
            RE_GLOBAL(0x00669A20, LecNode *) = n;
            return (char *)FIELD(FIELD(n, 0x28), 0xC);
        }
    }
    RE_GLOBAL(0x00669A20, s32) = 0;
    return 0;
}
RE_HOOK(0x004F1FC1, FettLink_HitTest);
