// Fett/source/*: editor dialogs over the selected objects, link entry helpers, controller
// detection and the script Delay native. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include <stdio.h>

#include "fett_classio.h"

RE_FUNC(0x00550B29, void, __cdecl, LecList_Remove, (LecNode * node));
RE_FUNC(0x00550ABD, void, __cdecl, LecList_Insert, (void *node, void *where, s32 before));
RE_FUNC(0x004ECA7C, void, __cdecl, FettObject_SetHilite, (FettObject * obj));
RE_FUNC(0x004F03C8, void, __cdecl, FettObject_Relayout, (FettObject * obj, s32 ticks, s32 invalidate, s32 force));
RE_FUNC(0x004EFA38, void, __cdecl, FettObject_ResizeDrag,
        (FettObject * obj, s32 handle, s32 dx, s32 dy, s32 viewW, s32 viewH, s32 apply));
RE_FUNC(0x00502F94, void, __cdecl, FettDirty_Flush, (void));
RE_FUNC(0x004EF6DB, FettObject *, __cdecl, FettObject_NthBySelection, (s32 index, s32 selected));
RE_FUNC(0x0050849C, void, __cdecl, FettGui_EditScript, (void *slot, void *picture, const char *name, const char *title));
RE_FUNC(0x00507178, s32, __cdecl, FettGui_SetCursor, (s32 cursor));
RE_FUNC(0x004EA013, s32, __cdecl, MouseMod_HasMoved, (void));
RE_FUNC(0x004EBD2F, u32, __cdecl, ctl_JoystickRead, (void));

s32 __cdecl FettLink_AllocEntry(LecNode *list, void **out, const char *key, u32 keyLen, const char *text, u32 textLen);

#define OBJ_FIRST RE_GLOBAL(0x007085F4, FettObject *)
#define OBJ_END   ((FettObject *)0x007085F8)
#define OBJ_NEXT(o) ((FettObject *)((o)->node.succ))
#define GUI_SLOT(off) (((void **)g_fettGui)[(off) / 4])

typedef s32(__cdecl * StringDlgFn)(void *parent, const char *title, s32 maxLen, char *buf, char *buf2);

// 004eef5d: renames the selected objects (name field, 39 chars).
void __cdecl FettObject_RenameObjectDialog_ef5d(void)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o))
        if (o->flags & 4)
            ((StringDlgFn)GUI_SLOT(0x84))(0, "^f02Rename Object...", 0x27, o->name, o->name);
}
RE_HOOK(0x004EEF5D, FettObject_RenameObjectDialog_ef5d);

// 004eefc1: edits the slave name (text at +0x1b0) of the selected objects.
void __cdecl FettObject_SetObjectSlaveDialog_efc1(void)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o))
        if (o->flags & 4)
            ((StringDlgFn)GUI_SLOT(0x84))(0, "^f02Set Object Slave...", 0x27, (char *)o + 0x1B0, (char *)o + 0x1B0);
}
RE_HOOK(0x004EEFC1, FettObject_SetObjectSlaveDialog_efc1);

// 004ef169: timing dialog (static template at 0x60e1d8) for each selected object: start, length,
// ease in/out are patched into the template's pointer table; flag 0x4000 is the loop checkbox.
void __cdecl FettObject_Fn4ef169(void)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (!(o->flags & 4))
            continue;
        s32 a = FIELD(o, 0x88);
        s32 c = FIELD(o, 0x8C);
        s32 b = FIELD(o, 0x90);
        s32 loop = o->flags & 0x4000;
        RE_GLOBAL(0x0060E0C8, s32 *) = &a;
        RE_GLOBAL(0x0060E180, s32 *) = &loop;
        RE_GLOBAL(0x0060E06C, s32 *) = &c;
        RE_GLOBAL(0x0060E124, s32 *) = &b;
        if (((s32(__cdecl *)(void *, void *))GUI_SLOT(0x98))(0, (void *)0x0060E1D8) == 0) {
            FIELD(o, 0x88) = a;
            FIELD(o, 0x8C) = c;
            FIELD(o, 0x90) = b;
            if (loop)
                o->flags |= 0x4000;
            else
                o->flags &= ~0x4000u;
        }
    }
}
RE_HOOK(0x004EF169, FettObject_Fn4ef169);

// 004ef27a: kind 1 = link-to-view dialog, kind 2 = edit object code; for obj, or every selected
// object when obj is 0.
void __cdecl FettObject_LinkToViewDialog_f27a(s32 kind, FettObject *obj)
{
    typedef s32(__cdecl * FileDlgFn)(void *, const char *, char *, char *, const char *, char *, char *);
    for (FettObject *o = obj ? obj : OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (o->flags & 4) {
            o->flags &= ~0x10u;
            o->flags &= ~8u;
            if (kind == 1) {
                o->flags |= 8;
                ((FileDlgFn)GUI_SLOT(0x74))(0, "^f02Link to View...", o->linkView, o->linkTarget, STR(0x0060E2A8),
                                            o->linkView, o->linkTarget);
            } else if (kind == 2) {
                o->flags |= 0x10;
                FettGui_EditScript(&o->code, (void *)FIELD(o, 0xA0), "Object Code", "^f02Edit Object Code");
            }
        }
        if (obj)
            break;
    }
}
RE_HOOK(0x004EF27A, FettObject_LinkToViewDialog_f27a);

// 004ef3ae: moves the first selected object in the list: 0 to front, 1 to back, 2 one step
// forward (toward the head), 3 one step back.
void __cdecl FettObject_Fn4ef3ae(s32 how)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (!(o->flags & 4))
            continue;
        LecNode *n = &o->node;
        switch (how) {
        case 0:
            LecList_Remove(n);
            LecList_Insert(o, (void *)0x007085F0, 0);
            break;
        case 1:
            LecList_Remove(n);
            LecList_Insert(o, (void *)0x007085F8, 1);
            break;
        case 2: {
            LecNode *prev = n->pred;
            if (prev != (LecNode *)0x007085F0) {
                LecList_Remove(n);
                LecList_Insert(o, prev, 1);
            }
            break;
        }
        case 3: {
            LecNode *next = n->succ;
            if (next != (LecNode *)0x007085F8) {
                LecList_Remove(n);
                LecList_Insert(o, next, 0);
            }
            break;
        }
        }
        return;
    }
}
RE_HOOK(0x004EF3AE, FettObject_Fn4ef3ae);

// 004ef5e7: sets (select != 0) or clears the selected flag of obj, or of all objects when obj is 0.
void __cdecl FettObject_Fn4ef5e7(FettObject *obj, s32 ticks, s32 invalidate, s32 select)
{
    for (FettObject *o = obj ? obj : OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (select && !(o->flags & 4)) {
            o->flags |= 4;
            FettObject_SetHilite(o);
            FettObject_Relayout(o, ticks, invalidate, invalidate);
        } else if (!select && (o->flags & 4)) {
            o->flags &= ~4u;
            if (RE_GLOBAL(0x00659990, FettObject *) == o)
                FettObject_SetHilite(0);
            FettObject_Relayout(o, ticks, invalidate, invalidate);
        }
        if (obj)
            break;
    }
}
RE_HOOK(0x004EF5E7, FettObject_Fn4ef5e7);

// 004ef890: one line description of the sel-th selected (or unselected) object, for the lists.
char *__cdecl FettObject_Fn4ef890(s32 index)
{
    FettObject *o = FettObject_NthBySelection(index, RE_GLOBAL(0x00659908, s32));
    if (o == 0)
        return "None";
    char flags[16] = {0};
    char tag[32] = {0};
    flags[0] = RE_GLOBAL(0x006599A4, u8);
    tag[0] = RE_GLOBAL(0x006599A8, u8);
    if (o->flags & 0x100)
        strcat(flags, STR(0x0060E890));
    if (o->flags & 0x8000)
        strcat(flags, STR(0x0060E894));
    if (strlen(flags) > 0)
        sprintf(tag, " [%s]", flags);
    sprintf(RE_ARRAY(0x00659840, char), "%-40s( %3d, %3d, %3d, %3d )%s", o->name, o->rect.x, o->rect.y,
            o->rect.w, o->rect.h, tag);
    return RE_ARRAY(0x00659840, char);
}
RE_HOOK(0x004EF890, FettObject_Fn4ef890);

// 004edc3b: asks for a horizontal/vertical shift and moves every selected object by it.
void __cdecl FettObject_MoveSelectedDialog(void)
{
    s32 dx = 0, dy = 0;
    typedef s32(__cdecl * ValueDlgFn)(void *, const char *, s32, const char *, s32 *, s32, s32, const char *, s32 *,
                                      s32, s32);
    if (((ValueDlgFn)GUI_SLOT(0x78))(0, "Move selected objects", 2, "Horizontal Shift", &dx, -640, 640,
                                     "Vertical Shift", &dy, -480, 480) != 0)
        return;
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (!(o->flags & 4))
            continue;
        FettObject_ResizeDrag(o, 9, 0, 0, 640, 480, 1);
        FettDirty_Flush();
        FettObject_Relayout(o, 0, 1, 1);
        FettObject_ResizeDrag(o, 9, dx, dy, 640, 480, 0);
        FettObject_Relayout(o, 0, 1, 1);
        o->vtbl->Refresh(o, 1);
        FIELD(o, 0x1DC) = 0;
    }
}
RE_HOOK(0x004EDC3B, FettObject_MoveSelectedDialog);

// 004f1ea7: drops every link entry and link struct that belongs to `handle` (entries at +0x18 in the
// "user" list 0x669a00, structs at +0x44 in the list 0x6599d0). Walks the lists backwards; after a removal
// it continues from the old predecessor's successor field (as the original does).
void __cdecl FettObject_Fn4f1ea7(s32 handle)
{
    for (u32 *n = *(u32 **)0x00669A08; n != (u32 *)0x00669A00; n = (u32 *)*n) {
        if ((s32)n[6] != handle)
            continue;
        u32 *prev = (u32 *)*n;
        LecList_Remove((LecNode *)n);
        if (n)
            g_fettMem->Free(n, STR(0x0060EB50), 0x1D0);
        n = (u32 *)prev[1];
    }
    for (u32 *n = *(u32 **)0x006599D8; n != (u32 *)0x006599D0; n = (u32 *)*n) {
        if ((s32)n[0x11] != handle)
            continue;
        u32 *prev = (u32 *)*n;
        LecList_Remove((LecNode *)n);
        if (n)
            g_fettMem->Free(n, STR(0x0060EB78), 0x1DE);
        n = (u32 *)prev[1];
    }
}
RE_HOOK(0x004F1EA7, FettObject_Fn4f1ea7);

// 004f1da8: registers a local link: an index entry keyed "user"/tag plus a 0x48 byte link struct.
s32 __cdecl FettLink_AddLocal(const char *text, s32 textLen, const char *tag, s32 tagLen, s32 x, s32 y, s32 handle,
                              void *node)
{
    void *entry;
    if (FettLink_AllocEntry((LecNode *)0x00669A00, &entry, "user", 4, tag, tagLen) != 0) {
        Insane_ErrorPrintf("Can't allocate index entry");
        return 0;
    }
    FIELD(entry, 0x18) = handle;
    FIELD(entry, 0x1C) = (s32)node;
    u8 *link = g_fettMem->Alloc(0x48, STR(0x0060EAF4), 0x19D);
    if (link == 0) {
        Insane_ErrorPrintf("Can't alloc link struct");
        return 0;
    }
    memset(link, 0, 0x48);
    LecList_Insert(link, (void *)0x006599D0, 0);
    FIELD(link, 0x28) = (s32)entry;
    FIELD(link, 0x34) = (s32)text;
    FIELD(link, 0x38) = (s32)text + textLen;
    FIELD(link, 0x3C) = x;
    FIELD(link, 0x40) = y;
    FIELD(link, 0x44) = handle;
    return 0;
}
RE_HOOK(0x004F1DA8, FettLink_AddLocal);

// 00505220: copies the record reference text (leading blanks skipped) and strips up to two trailing
// line end characters.
s32 __cdecl FettDb_ReadRecordRefImpl(char *out, const char *text)
{
    while (*text != 0 && (*text == ' ' || *text == '\t'))
        text++;
    strcpy(out, text);
    for (s32 pass = 0; pass < 2; pass++) {
        if (out[0] == 0)
            return 0;
        size_t n = strlen(out);
        if (out[n - 1] == '\n' || out[n - 1] == '\r')
            out[n - 1] = 0;
    }
    return 0;
}
RE_HOOK(0x00505220, FettDb_ReadRecordRefImpl);

// 004ec2f6: which controller was used last: 1 mouse, 0 joystick, 2 keyboard (cursor keys, TAB, ENTER),
// -1 unchanged (also when a joystick direction is held). Remembers the mouse/joystick position.
s32 __cdecl FettApi_WhichController(void)
{
    s32 result = -1;
    s32 *joy = RE_ARRAY(0x00658E48, s32);
    s32 key = RE_GLOBAL(0x00658E40, s32);
    if (MouseMod_HasMoved()) {
        RE_GLOBAL(0x0060DB24, s32) = 1;
        result = 1;
    } else if (joy[0] != RE_GLOBAL(0x00659658, s32) || joy[1] != RE_GLOBAL(0x0065965C, s32)) {
        RE_GLOBAL(0x0060DB24, s32) = 0;
        result = 0;
    } else if (key == 0x14B || key == 0x14D || key == 0x148 || key == 0x150 || key == 9 || key == 0xD) {
        RE_GLOBAL(0x0060DB24, s32) = 1;
        result = 2;
    } else if (RE_GLOBAL(0x0060DB24, s32) == 0) {
        u32 bits = ctl_JoystickRead();
        bits &= ~0x10u;
        bits &= ~0x20u;
        if (bits == 0)
            result = 0;
    }
    RE_GLOBAL(0x00659650, s32) = RE_GLOBAL(0x00658E2C, s32);
    RE_GLOBAL(0x00659654, s32) = RE_GLOBAL(0x00658E30, s32);
    RE_GLOBAL(0x00659658, s32) = joy[0];
    RE_GLOBAL(0x0065965C, s32) = joy[1];
    return result;
}
RE_HOOK(0x004EC2F6, FettApi_WhichController);

// 005037b1: script native Delay(n): n < 0 sleeps -n * 0x2e9b ticks with the wait cursor; n >= 0 keeps
// the script object redrawing until the interval since the first call has passed.
s32 __cdecl FettApi_Delay(void *ctx, s32 n)
{
    void **shell = RE_GLOBAL(0x00708608, void **);
    s32 now = ((s32(__cdecl *)(void))shell[6])();
    if (n < 0) {
        s32 prev = FettGui_SetCursor(2);
        ((void(__cdecl *)(s32))shell[5])(-n * 0x2E9B);
        FettGui_SetCursor(prev);
        return 0;
    }
    if (FIELD(ctx, 0x1C) == 0) {
        FIELD(ctx, 0x1C) = now;
        FIELD(ctx, 8) = 1;
        FIELD(ctx, 0x20) = 1;
    } else if (now >= FIELD(ctx, 0x1C) && now < FIELD(ctx, 0x1C) + n * 0x2E9B) {
        FIELD(ctx, 8) = 1;
        FIELD(ctx, 0x20) = 1;
    } else {
        FIELD(ctx, 0x1C) = 0;
    }
    return 0;
}
RE_HOOK(0x005037B1, FettApi_Delay);
