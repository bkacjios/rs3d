// Fett/source/*: editor dialogs over the selected objects, link entry helpers, controller
// detection and the script Delay native. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include <stdio.h>

#include "fett_classio.h"
#include "Libs/insane/source/window/dialog.h"
#include "gsys/input.h"
#include "Fett/source/file_masks.h"
RE_VAR(0x00708630, void **, g_pictSvc);
RE_VAR(0x00659990, FettObject *, g_hilite);
RE_VAR(0x00708608, void* *, g_fettShell);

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

#define OBJ_FIRST ((FettObject *)g_fettObjList.first)
#define OBJ_END   ((FettObject *)&g_fettObjList.last)
#define OBJ_NEXT(o) ((FettObject *)((o)->node.succ))
#define GUI_SLOT(off) (((void **)g_fettGui)[(off) / 4])

#define g_fettNotJoystick RE_GLOBAL(0x0060DB24, s32)   // 1: the mouse or the keyboard was used last, 0: the joystick (FettApi_WhichController); 1 at the start
#define g_fettLastMouseX  RE_GLOBAL(0x00659650, s32)   // mouse position at the last FettApi_WhichController; never read
#define g_fettLastMouseY  RE_GLOBAL(0x00659654, s32)
#define g_fettLastJoyX    RE_GLOBAL(0x00659658, s32)   // joystick position at the last FettApi_WhichController
#define g_fettLastJoyY    RE_GLOBAL(0x0065965C, s32)
#define g_objDescription  RE_ARRAY(0x00659840, char)   // line about an object, made by FettObject_Fn4ef890
#define k_strEmptyFlags   RE_GLOBAL(0x006599A4, u8)   // an empty string (its one byte): the first value of `flags` there
#define k_strEmptyTag     RE_GLOBAL(0x006599A8, u8)   // ... of `tag`

typedef s32(__cdecl * StringDlgFn)(void *parent, const char *title, s32 maxLen, char *buf, char *buf2);

// 004eef5d: renames the selected objects (name field, 39 chars).
void __cdecl FettObject_RenameObjectDialog_ef5d(void)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o))
        if (o->flags & 4)
            ((StringDlgFn)GUI_SLOT(0x84))(0, "^f02Rename Object...", 0x27, o->name, o->name);
}
RE_HOOK(0x004EEF5D, FettObject_RenameObjectDialog_ef5d);

// 004eefc1: edits the slave name of the selected objects.
void __cdecl FettObject_SetObjectSlaveDialog_efc1(void)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o))
        if (o->flags & 4)
            ((StringDlgFn)GUI_SLOT(0x84))(0, "^f02Set Object Slave...", 0x27, o->groupName, o->groupName);
}
RE_HOOK(0x004EEFC1, FettObject_SetObjectSlaveDialog_efc1);

RE_VAR(0x0060E068, DlgItem[4], g_objSoundsDlgItems);
RE_VAR_DATA(0x0060E068, 0x170, DlgItem[4], g_objSoundsDlgItems, {
    {1, {0}, 0, "^f01Activate %ld:   ", 5, 5, 5, 30, 140, 15, 0, 50},
    {1, {0}, 0, "^f01Rollover %ld:   ", 5, 50, 5, 75, 140, 15, 0, 50},
    {1, {0}, 0, "^f01UnRollover %ld:   ", 5, 95, 5, 120, 140, 15, 0, 50},
    {4, {0}, 0, "^f01Rollover Type:", 5, 140, 5, 155, 140, 25,
     .choices = (const char *[]){"^f01Start Only", "^f01Start-Stop"}, .choiceCount = 2},
});
RE_VAR(0x0060E1D8, DlgTemplate, g_objSoundsDlg);
RE_VAR_DATA(0x0060E1D8, 0x30, DlgTemplate, g_objSoundsDlg,
            {0, 0, 230, 100, 180, 280, "^f02Object Sounds", 0, 4, g_objSoundsDlgItems});

// 004ef169: timing dialog (static template at 0x60e1d8) for each selected object: start, length,
// ease in/out are patched into the template's pointer table; flag 0x4000 is the loop checkbox.
void __cdecl FettObject_Fn4ef169(void)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (!(o->flags & 4))
            continue;
        s32 a = o->sound;
        s32 c = o->mode;
        s32 b = o->unrolloverSound;
        s32 loop = o->flags & 0x4000;
        g_objSoundsDlgItems[1].value = &a;
        g_objSoundsDlgItems[3].value = &loop;
        g_objSoundsDlgItems[0].value = &c;
        g_objSoundsDlgItems[2].value = &b;
        if (((s32(__cdecl *)(void *, void *))GUI_SLOT(0x98))(0, &g_objSoundsDlg) == 0) {
            o->sound = a;
            o->mode = c;
            o->unrolloverSound = b;
            if (loop)
                o->flags |= 0x4000;
            else
                o->flags &= ~0x4000u;
        }
    }
}
RE_HOOK(0x004EF169, FettObject_Fn4ef169);

RE_VAR(0x0060E2A8, FettFileMasks, g_linkViewMasks);
RE_VAR_DATA(0x0060E2A8, 0x58, FettFileMasks, g_linkViewMasks,
{
    0, 2, {"*.slb", "*.*"},
});

// 004ef27a: kind 1 = link-to-view dialog, kind 2 = edit object code; for obj, or every selected
// object when obj is 0.
void __cdecl FettObject_LinkToViewDialog_f27a(s32 kind, FettObject *obj)
{
    typedef s32(__cdecl * FileDlgFn)(void *, const char *, char *, char *, FettFileMasks *, char *, char *);
    for (FettObject *o = obj ? obj : OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (o->flags & 4) {
            o->flags &= ~0x10u;
            o->flags &= ~8u;
            if (kind == 1) {
                o->flags |= 8;
                ((FileDlgFn)GUI_SLOT(0x74))(0, "^f02Link to View...", o->linkView, o->linkTarget, &g_linkViewMasks,
                                            o->linkView, o->linkTarget);
            } else if (kind == 2) {
                o->flags |= 0x10;
                FettGui_EditScript(&o->code, o->parseCtx, "Object Code", "^f02Edit Object Code");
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
            LecList_Insert(o, (void *)&g_fettObjList, 0);
            break;
        case 1:
            LecList_Remove(n);
            LecList_Insert(o, (void *)&g_fettObjList.last, 1);
            break;
        case 2: {
            LecNode *prev = n->pred;
            if (prev != (LecNode *)&g_fettObjList) {
                LecList_Remove(n);
                LecList_Insert(o, prev, 1);
            }
            break;
        }
        case 3: {
            LecNode *next = n->succ;
            if (next != (LecNode *)&g_fettObjList.last) {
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
            if (g_hilite == o)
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
    FettObject *o = FettObject_NthBySelection(index, g_objListSelected);
    if (o == 0)
        return "None";
    char flags[16] = {0};
    char tag[32] = {0};
    flags[0] = k_strEmptyFlags;
    tag[0] = k_strEmptyTag;
    if (o->flags & 0x100)
        strcat(flags, STR(RE_ADDR(0x0060E890)));
    if (o->flags & 0x8000)
        strcat(flags, STR(RE_ADDR(0x0060E894)));
    if (strlen(flags) > 0)
        sprintf(tag, " [%s]", flags);
    sprintf(g_objDescription, "%-40s( %3d, %3d, %3d, %3d )%s", o->name, o->rect.x, o->rect.y,
            o->rect.w, o->rect.h, tag);
    return g_objDescription;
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
        o->laidOut = 0;
    }
}
RE_HOOK(0x004EDC3B, FettObject_MoveSelectedDialog);

// 004f1ea7: drops every link entry and link struct that belongs to `handle` (the "user" list 0x669a00
// and the list 0x6599d0). Walks the lists backwards; after a removal
// it continues from the old predecessor's successor field (as the original does).
void __cdecl FettObject_Fn4f1ea7(s32 handle)
{
    for (LecNode *n = g_linkUserList.last; n != (LecNode *)&g_linkUserList; n = n->pred) {
        if (((FettLinkEntry *)n)->handle != handle)
            continue;
        LecNode *prev = n->pred;
        LecList_Remove(n);
        if (n)
            g_fettMem->Free(n, STR(RE_ADDR(0x0060EB50)), 0x1D0);
        n = prev->succ;
    }
    for (LecNode *n = g_linkLocalList.last; n != (LecNode *)&g_linkLocalList; n = n->pred) {
        if (((FettLink *)n)->handle != handle)
            continue;
        LecNode *prev = n->pred;
        LecList_Remove(n);
        if (n)
            g_fettMem->Free(n, STR(RE_ADDR(0x0060EB78)), 0x1DE);
        n = prev->succ;
    }
}
RE_HOOK(0x004F1EA7, FettObject_Fn4f1ea7);

// 004f1da8: registers a local link: an index entry keyed "user"/tag plus a 0x48 byte link struct.
s32 __cdecl FettLink_AddLocal(const char *text, s32 textLen, const char *tag, s32 tagLen, s32 x, s32 y, s32 handle,
                              void *node)
{
    void *entry;
    if (FettLink_AllocEntry((LecNode *)&g_linkUserList, &entry, "user", 4, tag, tagLen) != 0) {
        Insane_ErrorPrintf("Can't allocate index entry");
        return 0;
    }
    ((FettLinkEntry *)entry)->handle = handle;
    ((FettLinkEntry *)entry)->object = node;
    FettLink *link = g_fettMem->Alloc(sizeof(FettLink), STR(RE_ADDR(0x0060EAF4)), 0x19D);
    if (link == 0) {
        Insane_ErrorPrintf("Can't alloc link struct");
        return 0;
    }
    memset(link, 0, sizeof(FettLink));
    LecList_Insert(link, (void *)&g_linkLocalList, 0);
    link->entry = entry;
    link->start = text;
    link->end = text + textLen;
    link->color = x;
    link->hoverColor = y;
    link->handle = handle;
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
    s32 *joy = g_fettJoy;
    s32 key = g_fettKey;
#ifdef RE_ENHANCEMENTS
    static s32 lastPov, lastButtons;
    const s32 pov = pad_IsSelected() ? joy[6] : 0;
    const s32 buttons = pad_IsSelected() ? joy[7] : 0;
    const bool povChanged = pov != lastPov || (buttons & ~lastButtons) != 0;   // or a button newly pressed
    lastPov = pov;
    lastButtons = buttons;
#else
    const bool povChanged = false;
#endif
    if (MouseMod_HasMoved()) {
        g_fettNotJoystick = 1;
        result = 1;
    } else if (joy[0] != g_fettLastJoyX || joy[1] != g_fettLastJoyY || povChanged) {
        g_fettNotJoystick = 0;
        result = 0;
    } else if (key == 0x14B || key == 0x14D || key == 0x148 || key == 0x150 || key == 9 || key == 0xD) {
        g_fettNotJoystick = 1;
        result = 2;
    } else if (g_fettNotJoystick == 0) {
        u32 bits = ctl_JoystickRead();
        bits &= ~0x10u;
        bits &= ~0x20u;
        if (bits == 0)
            result = 0;
    }
    g_fettLastMouseX = g_fettMouseX;
    g_fettLastMouseY = g_fettMouseY;
    g_fettLastJoyX = joy[0];
    g_fettLastJoyY = joy[1];
    return result;
}
RE_HOOK(0x004EC2F6, FettApi_WhichController);

// 005037b1: script native Delay(n): n < 0 sleeps -n * 0x2e9b ticks with the wait cursor; n >= 0 keeps
// the script object redrawing until the interval since the first call has passed.
s32 __cdecl FettApi_Delay(void *ctx, s32 n)
{
    ClamiNativeCtx *thread = ctx;
    void **shell = g_fettShell;
    s32 now = ((s32(__cdecl *)(void))shell[6])();
    if (n < 0) {
        s32 prev = FettGui_SetCursor(2);
        ((void(__cdecl *)(s32))shell[5])(-n * 0x2E9B);
        FettGui_SetCursor(prev);
        return 0;
    }
    if (thread->delayStart == 0) {
        thread->delayStart = now;
        thread->yield = 1;
        thread->repeat = 1;
    } else if (now >= thread->delayStart && now < thread->delayStart + n * 0x2E9B) {
        thread->yield = 1;
        thread->repeat = 1;
    } else {
        thread->delayStart = 0;
    }
    return 0;
}
RE_HOOK(0x005037B1, FettApi_Delay);

// ---- editor menu bar: the four pop-up menus (callbacks of the menu windows made in fett_dialogs.c) ----------------
// Every menu callback is (window, event, ?, ?, item); events other than 5 (item chosen) are ignored, and everything is
// ignored while the editor is not enabled ([0x658df0] == 0). A chosen item clears the mouse buttons first. The item numbers
// are the positions in the menu text. All of them return 0.
RE_FUNC(0x00506421, void, __cdecl, FettGui_EraseView_mn, (void));
RE_FUNC(0x005065BC, void, __cdecl, FettGui_LoadViewDialog_mn, (void));
RE_FUNC(0x005067CA, void, __cdecl, FettGui_SaveViewDialog_mn, (void));
RE_FUNC(0x00506A15, void, __cdecl, FettGui_EditScriptMenu_mn, (s32 which));
RE_FUNC(0x00506AEB, s32, __cdecl, FettGui_SetTemplateDialog_mn, (s32 overlay));
RE_FUNC(0x004EEC5D, void, __cdecl, FettObject_Fn4eec5d_mn, (void));
RE_FUNC(0x004EC9E3, FettObject *, __cdecl, FettObject_NewFromMenu_mn, (void));
RE_FUNC(0x00506337, void, __cdecl, FettGui_LoadObjects_mn, (void *slot, const char *name));
RE_FUNC(0x005063AC, void, __cdecl, FettGui_SaveSelectedObjects_mn, (void *slot, const char *name));
RE_FUNC(0x004EDBC1, void, __cdecl, FettObject_RelayoutSelected_mn, (void));
RE_FUNC(0x004EDD60, void, __cdecl, FettObject_ToggleSelectedLock_mn, (s32 mode));
RE_FUNC(0x004EDDC3, void, __cdecl, FettObject_EnableAll_mn, (void));
RE_FUNC(0x004EDE13, void, __cdecl, FettObject_EnableSelected_mn, (void));
RE_FUNC(0x004EF4C9, void, __cdecl, FettObject_DestroySelected_mn, (void));
RE_FUNC(0x004EF545, void, __cdecl, FettObject_Slot13Selected_mn, (void));
RE_FUNC(0x004EF596, void, __cdecl, FettObject_Slot14Selected_mn, (void));
RE_FUNC(0x004EF0C7, void, __cdecl, FettObject_EditTextSelected_mn, (void));
RE_FUNC(0x004EF118, void, __cdecl, FettObject_EditPropertiesSelected_mn, (void));
RE_FUNC(0x004F11A4, void, __cdecl, FettObject_SetHoverFlags_mn, (s32 on));
RE_FUNC(0x005059BB, s32, __cdecl, prc_SortDatabase_mn, (const char *dir, const char *name, const char *outDir, const char *outName, s32 field));
RE_FUNC(0x00505C7E, s32, __cdecl, prc_FilterDatabase_mn,
        (const char *dir, const char *name, const char *outDir, const char *outName, s32 field, const char *pattern, u32 mode));
RE_FUNC(0x00504FA7, void, __cdecl, dbs_IndexCreate_mn, (const char *dir, const char *name));
RE_FUNC(0x00508A00, void, __cdecl, FettGui_AlignLeftDialog_mn, (void));
RE_FUNC(0x00508A9A, void, __cdecl, FettGui_AlignTopDialog_mn, (void));
RE_FUNC(0x00508B34, void, __cdecl, FettGui_AlignRightDialog_mn, (void));
RE_FUNC(0x00508BD4, void, __cdecl, FettGui_AlignBottomDialog_mn, (void));
RE_FUNC(0x00508C74, void, __cdecl, FettGui_SetLocationDialog_mn, (void));
RE_FUNC(0x00506282, void, __cdecl, FettGui_LoadSettings_mn, (void *slot, const char *name));
RE_FUNC(0x005062EC, void, __cdecl, FettGui_SaveSettings_mn, (void));
RE_FUNC(0x005070CC, s32, __cdecl, wor_CursorLoad_mn, (const char *dir, const char *name));
RE_FUNC(0x00507136, s32, __cdecl, wor_CursorFree_mn, (void));
RE_FUNC(0x005072BD, s32, __cdecl, wor_FontLoad_mn, (const char *dir, const char *name));
RE_FUNC(0x00507372, s32, __cdecl, wor_FontFree_mn, (s32 which));
RE_FUNC(0x0050749E, void, __cdecl, FettGui_FontsDialog_mn, (void));
RE_FUNC(0x005076D1, void, __cdecl, FettGui_LoadIndexDialog_mn, (void));
RE_FUNC(0x0050771C, void, __cdecl, FettGui_ResetIndex_mn, (void));
RE_FUNC(0x0050774A, void, __cdecl, FettGui_ReloadIndex_mn, (void));
RE_FUNC(0x0050845F, void, __cdecl, FettGui_MoveMenuBar_mn, (s32 show));
RE_FUNC(0x004F2BEB, void, __cdecl, FettAnim_Fn4f2beb_mn, (s32 which));
RE_FUNC(0x00506940, void, __cdecl, FettGui_ShowScriptsDisabled_mn, (s32 arg));
RE_FUNC(0x0050306E, void, __cdecl, FettDirty_AddXYWH_mn, (s32 x, s32 y, s32 w, s32 h));
RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_Clear_mn, (InsaneBitmap * bm, u32 color));
void __cdecl FettObject_SelectObjectDialog_f74b(s32 ticks, s32 invalidate, s32 select);

RE_VAR(0x00658E08, InsaneBitmap *, g_fettScreenBitmap);
RE_VAR(0x00708604, void* *, g_dbsSvc);
RE_VAR(0x0070861C, void* *, g_videoSvc);
RE_VAR(0x00708650, void* *, g_editorBitmapSvc);
RE_VAR_DEF(0x00708650, 0x4, void* *, g_editorBitmapSvc);
typedef s32(__cdecl * MenuBoxFn)(void *parent, const char *title, const char *b1, const char *b2, const char *b3, s32 key1, s32 key2, s32 key3,
                                 const char *text);

// Clears the screen bitmap and marks all of it dirty.
static void FettMenu_ClearScreen(void)
{
    Bitmap_Clear_mn(g_fettScreenBitmap, 0);
    FettDirty_AddXYWH_mn(0, 0, g_fettScreenBitmap->width, g_fettScreenBitmap->height);
}

// 004eb3cd: "View" menu: 0 erase view, 1 load, 2 save, 5..8 edit script (enter / exit / loop / file), 10 and 11 underlay /
// overlay template, 13 erase view and flush the files, 14 re-run the view's start, 15 save the screen to SCREEN.TGA, 16 quit.
s32 __cdecl Fett_EditorViewMenu(s32 a, s32 event, s32 b, s32 c, s32 item)
{
    if (g_fettEditorMenu == 0 || event != 5)
        return 0;
    g_fettMouseButtons = 0;
    switch (item) {
    case 0:
        if (((MenuBoxFn)GUI_SLOT(0x80))(0, STR(RE_ADDR(0x0060DBE8)), STR(RE_ADDR(0x0060DBE0)), STR(RE_ADDR(0x0060DBD8)), 0, 0x79, 0x6e, 0, STR(RE_ADDR(0x0060DBC0))) == 0) {
            FettGui_EraseView_mn();
            FettMenu_ClearScreen();
        }
        break;
    case 1:
        FettGui_LoadViewDialog_mn();
        break;
    case 2:
        FettGui_SaveViewDialog_mn();
        break;
    case 5:
        FettGui_EditScriptMenu_mn(0);
        break;
    case 6:
        FettGui_EditScriptMenu_mn(1);
        break;
    case 7:
        FettGui_EditScriptMenu_mn(2);
        break;
    case 8:
        FettGui_EditScriptMenu_mn(3);
        break;
    case 10:
        FettGui_SetTemplateDialog_mn(0);
        break;
    case 11:
        FettGui_SetTemplateDialog_mn(1);
        break;
    case 13:
        if (((MenuBoxFn)GUI_SLOT(0x80))(0, STR(RE_ADDR(0x0060DC24)), STR(RE_ADDR(0x0060DC1C)), STR(RE_ADDR(0x0060DC14)), 0, 0x79, 0x6e, 0, STR(RE_ADDR(0x0060DBFC))) == 0) {
            FettGui_EraseView_mn();
            FettMenu_ClearScreen();
            // service 0x708630 slot 0 (no arguments), then opens "$$FLUSH$$" and ignores the handle (a leak in the original)
            ((void(__cdecl *)(void))g_pictSvc[0])();
            ((void *(__cdecl *)(const char *, const char *))((void **)g_fettFile)[0])(STR(RE_ADDR(0x0060DC3C)), STR(RE_ADDR(0x0060DC38)));
        }
        break;
    case 14:
        FettGui_SetCursor(2);
        FettObject_Fn4eec5d_mn();
        FettGui_SetCursor(0);
        g_fettFrameCounter = 0;   // frame counter
        g_fettFrameTicks = 0;
        g_fettTickRemainder = 0;   // tick remainder
        g_fettLastPit = ((s32(__cdecl *)(void))g_fettShell[6])();   // PIT counter
        break;
    case 15: {
        void *name = ((void *(__cdecl *)(const char *))g_videoSvc[7])(STR(RE_ADDR(0x0060DC48)));
        ((void(__cdecl *)(InsaneBitmap *, void *))g_editorBitmapSvc[5])(g_fettScreenBitmap, name);
        ((MenuBoxFn)GUI_SLOT(0x80))(0, STR(RE_ADDR(0x0060DC94)), STR(RE_ADDR(0x0060DC8C)), 0, 0, 0x6f, 0, 0, STR(RE_ADDR(0x0060DC54)));
        break;
    }
    case 16:
        g_fettQuit =
            (((MenuBoxFn)GUI_SLOT(0x80))(0, STR(RE_ADDR(0x0060DCD4)), STR(RE_ADDR(0x0060DCCC)), STR(RE_ADDR(0x0060DCC4)), 0, 0x79, 0x6e, 0, STR(RE_ADDR(0x0060DCAC))) == 0);
        break;
    }
    return 0;
}
RE_HOOK(0x004EB3CD, Fett_EditorViewMenu);

// 004eb68c: "Object" menu over the selected objects (item numbers as in the menu text; 3 saves the selection to $$TEMP.SOB,
// loads it back as a copy and deletes the file).
s32 __cdecl Fett_EditorObjectMenu(s32 a, s32 event, s32 b, s32 c, s32 item)
{
    if (g_fettEditorMenu == 0 || event != 5)
        return 0;
    g_fettMouseButtons = 0;
    switch (item) {
    case 0:
        FettObject_NewFromMenu_mn();
        break;
    case 1:
        FettGui_LoadObjects_mn(0, 0);
        break;
    case 2:
        FettGui_SaveSelectedObjects_mn(0, 0);
        break;
    case 3:
        FettGui_SaveSelectedObjects_mn((void *)RE_ADDR(0x00659668), STR(RE_ADDR(0x0060DCE8)));
        FettGui_LoadObjects_mn((void *)RE_ADDR(0x0065966C), STR(RE_ADDR(0x0060DCF4)));
        ((void(__cdecl *)(const char *))g_dbsSvc[7])(STR(RE_ADDR(0x0060DD00)));   // delete the file
        break;
    case 5:
        FettObject_RelayoutSelected_mn();
        break;
    case 6:
        FettObject_MoveSelectedDialog();
        break;
    case 8:
        FettObject_EnableAll_mn();
        break;
    case 9:
        FettObject_EnableSelected_mn();
        break;
    case 10:
        FettObject_ToggleSelectedLock_mn(2);
        break;
    case 12:
        FettObject_Fn4ef5e7(0, g_fettFrameTicks, g_fettEditor, 1);
        break;
    case 13:
        FettObject_SelectObjectDialog_f74b(g_fettFrameTicks, g_fettEditor, 1);
        break;
    case 14:
        FettObject_Fn4ef5e7(0, g_fettFrameTicks, g_fettEditor, 0);
        break;
    case 15:
        FettObject_SelectObjectDialog_f74b(g_fettFrameTicks, g_fettEditor, 0);
        break;
    case 17:
        FettObject_DestroySelected_mn();
        break;
    case 18:
        FettObject_RenameObjectDialog_ef5d();
        break;
    case 19:
        FettObject_SetObjectSlaveDialog_efc1();
        break;
    case 21:
        FettObject_Fn4ef3ae(0);
        break;
    case 22:
        FettObject_Fn4ef3ae(1);
        break;
    case 23:
        FettObject_Fn4ef3ae(2);
        break;
    case 24:
        FettObject_Fn4ef3ae(3);
        break;
    case 26:
        FettObject_Slot13Selected_mn();
        break;
    case 27:
        FettObject_Slot14Selected_mn();
        break;
    case 28:
        FettObject_EditTextSelected_mn();
        break;
    case 30:
        FettObject_LinkToViewDialog_f27a(0, 0);
        break;
    case 31:
        FettObject_LinkToViewDialog_f27a(1, 0);
        break;
    case 32:
        FettObject_LinkToViewDialog_f27a(2, 0);
        break;
    case 33:
        FettObject_EditPropertiesSelected_mn();
        break;
    case 34:
        FettObject_Fn4ef169();
        break;
    case 36:
        FettObject_SetHoverFlags_mn(1);
        break;
    case 37:
        FettObject_SetHoverFlags_mn(0);
        break;
    }
    return 0;
}
RE_HOOK(0x004EB68C, Fett_EditorObjectMenu);

// 004eb938: "Database" menu: 1 sort, 3..7 filter (modes 0..4), 9 create index, 10..13 align top / left / right / bottom,
// 14 location (the natives run with empty arguments so that they ask with their own dialogs).
s32 __cdecl Fett_EditorDatabaseMenu(s32 a, s32 event, s32 b, s32 c, s32 item)
{
    if (g_fettEditorMenu == 0 || event != 5)
        return 0;
    g_fettMouseButtons = 0;
    switch (item) {
    case 1:
        prc_SortDatabase_mn(0, 0, 0, 0, 0);
        break;
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
        prc_FilterDatabase_mn(0, 0, 0, 0, 0, 0, item - 3);
        break;
    case 9:
        dbs_IndexCreate_mn(0, 0);
        break;
    case 10:
        FettGui_AlignTopDialog_mn();
        break;
    case 11:
        FettGui_AlignLeftDialog_mn();
        break;
    case 12:
        FettGui_AlignRightDialog_mn();
        break;
    case 13:
        FettGui_AlignBottomDialog_mn();
        break;
    case 14:
        FettGui_SetLocationDialog_mn();
        break;
    }
    return 0;
}
RE_HOOK(0x004EB938, Fett_EditorDatabaseMenu);

// 004eba88: "File" menu: 0 load settings, 1 save, 4 load fonts, 5 / 6 free fonts (which), 7 fonts window, 9 load cursors,
// 10 free cursors, 12 load index, 13 reset index, 14 reload index, 16 toggle the menu bar (and clear the screen),
// 17 and 18 the animation / scripts-disabled helpers with 2.
s32 __cdecl Fett_EditorFileMenu(s32 a, s32 event, s32 b, s32 c, s32 item)
{
    if (g_fettEditorMenu == 0 || event != 5)
        return 0;
    g_fettMouseButtons = 0;
    switch (item) {
    case 0:
        FettGui_LoadSettings_mn(0, 0);
        break;
    case 1:
        FettGui_SaveSettings_mn();
        break;
    case 4:
        wor_FontLoad_mn(0, 0);
        break;
    case 5:
        wor_FontFree_mn(0);
        break;
    case 6:
        wor_FontFree_mn(1);
        break;
    case 7:
        FettGui_FontsDialog_mn();
        break;
    case 9:
        wor_CursorLoad_mn(0, 0);
        break;
    case 10:
        wor_CursorFree_mn();
        break;
    case 12:
        FettGui_LoadIndexDialog_mn();
        break;
    case 13:
        FettGui_ResetIndex_mn();
        break;
    case 14:
        FettGui_ReloadIndex_mn();
        break;
    case 16:
        g_fettEditor = (g_fettEditor == 0);
        FettGui_MoveMenuBar_mn(g_fettEditor);
        FettMenu_ClearScreen();
        break;
    case 17:
        FettAnim_Fn4f2beb_mn(2);
        break;
    case 18:
        FettGui_ShowScriptsDisabled_mn(2);
        break;
    }
    return 0;
}
RE_HOOK(0x004EBA88, Fett_EditorFileMenu);
