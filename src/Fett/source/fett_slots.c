// Fett/source/fett_slots.c: small class slots (GetValue / SetValue / MouseEvent / editor dialogs) of the
// ANIM, SCROLL, FIELD and RADIO classes, read from the disassembly.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "Libs/insane/source/window/dialog.h"
#include "O_anim.h"
#include "O_arrow.h"
#include "O_graphic.h"
#include "O_map.h"
#include "O_radio.h"
#include "O_scroll.h"
#include "O_text.h"
#include "Libs/insane/source/window/window.h"
#include "Fett/source/file_masks.h"

#define g_guiSlots RE_VIEW(void* *, g_fettGui)

RE_FUNC(0x0059EFB0, s32, __cdecl, Crt_Stricmp, (const char *a, const char *b));
RE_FUNC(0x005508FB, s32, __cdecl, Rect_Contains, (const InsaneRect *r, s32 x, s32 y));
RE_FUNC(0x004F30FC, void, __cdecl, FettAnim_Refresh_re, (FettObject *obj, s32 force));
RE_FUNC(0x004F4042, void, __cdecl, FettScroll_Refresh_re, (FettObject *obj, s32 force));
RE_FUNC(0x004FA28A, void, __cdecl, FettRadio_Refresh_re, (FettObject *obj, s32 force));
RE_FUNC(0x004FC32B, void, __cdecl, FettField_Refresh_re, (FettObject *obj, s32 force));
RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose_s, (void *db));
RE_FUNC(0x005085A3, s32, __cdecl, FettGui_UseDatabaseDialog_s, (char *dir, char *name, s32 *record, s32 *field));

typedef s32(__cdecl *ValueDlgFn)(void *parent, const char *title, s32 count, ...);
typedef s32(__cdecl *TextDlgFn)(void *parent, const char *title, s32 max, char **text, const char *initial);
typedef s32(__cdecl *FileDlgFn)(void *parent, const char *title, char *dir, char *name, FettFileMasks *masks, char *dir2, char *name2);
typedef s32(__cdecl *WinProc)(void *win, s32 msg, s32 a, intptr_t user, intptr_t p1, intptr_t p2, intptr_t p3, intptr_t p4);

// ---- ANIM -------------------

RE_VAR(0x0060EDB8, FettFileMasks, g_animMasks);
RE_VAR_DATA(0x0060EDB8, 0x58, FettFileMasks, g_animMasks,
{
    0, 3, {"*.snm", "*.snt", "*.*"},
});

// 004f3806: slot 13: asks for an animation file; on OK stores dir/name and refreshes.
s32 __cdecl FettAnim_ChooseFileDialog(FettObject *obj)
{
    FettAnim *self = (FettAnim *)obj;
    if (((FileDlgFn)g_guiSlots[0x74 / 4])(0, (const char *)RE_ADDR(0x0060F0D8), self->chosenDir, self->chosenFile,
                                          &g_animMasks, self->chosenDir, self->chosenFile) == 0) {
        Crt_Strcpy(self->dir, self->chosenDir);
        Crt_Strcpy(self->file, self->chosenFile);
        FettAnim_Refresh_re(obj, 1);
    }
    return 0;
}
RE_HOOK(0x004F3806, FettAnim_ChooseFileDialog);

// 004f38ae: SetValue. msg 1 (a = dir, b = name, c = force): loads another animation file; msg 3: frame (a).
s32 __cdecl FettAnim_SetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    FettAnim *self = (FettAnim *)obj;
    if (msg == 1) {
        const char *dir = Clami_PointerOfValue(a), *file = Clami_PointerOfValue(b);
        if (dir != 0 && file != 0) {
            if (Crt_Stricmp(self->dir, dir) != 0 || Crt_Stricmp(self->file, file) != 0 || c != 0) {
                Crt_Strcpy(self->dir, dir);
                Crt_Strcpy(self->file, file);
                FettAnim_Refresh_re(obj, 1);
            }
        }
    } else if (msg == 3) {
        self->frameRate = a;
        FettAnim_Refresh_re(obj, 1);
    }
    return 0;
}
RE_HOOK(0x004F38AE, FettAnim_SetValue);

// 004f3976: GetValue. msg 2: *a = 1 when a clip is loaded and not finished.
s32 __cdecl FettAnim_GetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    FettAnim *self = (FettAnim *)obj;
    if (msg == 2 && a != 0)
        *(s32 *)Clami_PointerOfValue(a) = (self->player != 0 && self->finished == 0) ? 1 : 0;
    return 0;
}
RE_HOOK(0x004F3976, FettAnim_GetValue);

// ---- SCROLL ---------

// 004f4e08: EditText: pick another database / record / field, then refresh.
void __cdecl FettScroll_EditText(FettObject *obj)
{
    FettScroll *self = (FettScroll *)obj;
    if (self->db != 0) {
        dbs_DatabaseClose_s(self->db);
        self->db = 0;
    }
    FettGui_UseDatabaseDialog_s(self->dbDir, self->dbName, &self->selected, &self->dbField);
    FettScroll_Refresh_re(obj, 1);
}
RE_HOOK(0x004F4E08, FettScroll_EditText);

// 004f572b: MouseEvent: a click inside the list rectangle selects the item under y.
s32 __cdecl FettScroll_MouseEvent(FettObject *obj, s32 x, s32 y, s32 buttons)
{
    FettScroll *self = (FettScroll *)obj;
    if (Rect_Contains(&self->listRect, x, y) != 0) {
        s32 item = (y - self->listRect.y) / self->rowHeight;
        if (item >= 0 && item < self->visibleRows && self->firstRow + item < self->recordCount) {
            self->selected = self->firstRow + item;
            self->laidOut = 0;
        }
    }
    return 0;
}
RE_HOOK(0x004F572B, FettScroll_MouseEvent);

// 004f5b1b: GetValue. msg 1: a = database dir, b = name; msg 4: *a = first visible item; msg 0x100: *a = selection.
s32 __cdecl FettScroll_GetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    FettScroll *self = (FettScroll *)obj;
    if (msg == 0x100) {
        if (a != 0)
            *(s32 *)Clami_PointerOfValue(a) = self->selected;
    } else if (msg == 1) {
        if (a != 0)
            Crt_Strcpy(Clami_PointerOfValue(a), self->dbDir);
        if (b != 0)
            Crt_Strcpy(Clami_PointerOfValue(b), self->dbName);
    } else if (msg == 4) {
        if (a != 0)
            *(s32 *)Clami_PointerOfValue(a) = self->firstRow;
    }
    return 0;
}
RE_HOOK(0x004F5B1B, FettScroll_GetValue);

// ---- FIELD --------------------------------------

// 004fc4d8: properties dialog: maximum character count (1..50).
void __cdecl FettField_EditProperties(FettObject *obj)
{
    FettField *self = (FettField *)obj;
    s32 count = self->maxLen;
    if (((ValueDlgFn)g_guiSlots[0x78 / 4])(0, "Field Properties", 1, "Max character count", &count, 1, 0x32) == 0) {
        self->maxLen = count;
        FettField_Refresh_re(obj, 1);
    }
}
RE_HOOK(0x004FC4D8, FettField_EditProperties);

// 004fc564: GetValue. msg 1: asks the edit window to put its text into a (window proc message 0xc).
s32 __cdecl FettField_GetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    FettField *self = (FettField *)obj;
    if (msg == 1 && a != 0 && self->window != 0) {
        GuiWindow *win = self->window;
        WinProc proc = (WinProc)win->proc;
        if (proc != 0)
            proc(win, 0xc, 0x18, 0, (intptr_t)Clami_PointerOfValue(a), 0, 0, 0);
    }
    return 0;
}
RE_HOOK(0x004FC564, FettField_GetValue);

// ---- RADIO -----------------

// 004fa944: EditText: edit the label (100 characters).
void __cdecl FettRadio_EditText(FettObject *obj)
{
    FettRadio *self = (FettRadio *)obj;
    const char *cur = self->text != 0 ? self->text : (const char *)RE_ADDR(0x0066EDEC);
    ((TextDlgFn)g_guiSlots[0x90 / 4])(0, "^f02Edit Text", 100, &self->text, cur);
    FettRadio_Refresh_re(obj, 1);
}
RE_HOOK(0x004FA944, FettRadio_EditText);

// 004fad2e: MouseEvent: while a button is held, the value follows y inside the object (slider).
s32 __cdecl FettRadio_MouseEvent(FettObject *obj, s32 x, s32 y, s32 buttons)
{
    FettRadio *self = (FettRadio *)obj;
    if (buttons != 0) {
        s32 top = obj->rect.y;
        s32 h = obj->rect.h;
        if (y > top + h - 1)
            y = top + h - 1;
        else if (y < top)
            y = top;
        s32 value = (y - top) * self->lineCount / h;
        if (value != self->value) {
            self->value = value;
            self->laidOut = 0;
        }
    }
    return 0;
}
RE_HOOK(0x004FAD2E, FettRadio_MouseEvent);

// ---- layout and dialog slots of RADIO, ARROW, TEXT, GRAPHIC, NAVMAP ---------------------------------------

RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add_s, (InsaneRect *r));
RE_FUNC(0x004FCF16, void, __cdecl, FettText_Refresh_re, (FettObject *obj, s32 force));
RE_FUNC(0x005017BC, void, __cdecl, FettGraphic_LoadImage_re, (FettObject *obj, const char *dir, const char *name, s32 a));
RE_FUNC(0x004F9B1F, void, __cdecl, FettNavMap_LoadImage_re, (FettObject *obj));

// 004fa5df: RADIO Layout: remembers the hilite/pressed state (`style`) and dirties the rectangle when it
// changed (and the state is not a fully set one), when never laid out, or when forced.
void __cdecl FettRadio_Layout(FettObject *obj, s32 scale, s32 force)
{
    FettRadio *self = (FettRadio *)obj;
    s32 state = ((obj->flags & 4) != 0 ? 1 : 0) | ((obj->flags & 0x1000) != 0 ? 2 : 0);
    s32 dirty;
    if (self->laidOut == 0)
        dirty = 1;
    else if ((state & 3) != (self->style & 3) && (obj->flags & 0xe00) == 0x600)
        dirty = 1;
    else
        dirty = force != 0;
    if (dirty) {
        FettDirty_Add_s(&obj->rect);
        self->laidOut = 1;
    }
    self->style = state;
}
RE_HOOK(0x004FA5DF, FettRadio_Layout);

// 004fb1e8: ARROW Layout: the arrow's extent (from the direction table at 0x614d60: bit 0x500 vertical,
// 0xa00 horizontal) scaled by the 16.16 factor when the style bits 0..1 are set; dirties the rectangle
// when the extent changed.
void __cdecl FettArrow_Layout(FettObject *obj, s32 scale, s32 force)
{
    FettArrow *self = (FettArrow *)obj;
    s16 bits = ((s16 *)RE_ADDR(0x00614D60))[self->shape];
    s32 extent = 0;
    if (bits & 0x500)
        extent += obj->rect.h - 4;
    if (bits & 0xa00)
        extent += obj->rect.w - 4;
    if (self->options & 3)
        extent = (extent * scale) >> 16;
    if (force != 0 || self->laidOut == 0 || extent != self->extent)
        FettDirty_Add_s(&obj->rect);
    self->laidOut = 1;
    self->extent = extent;
}
RE_HOOK(0x004FB1E8, FettArrow_Layout);

// 004fe063: TEXT EditText: database texts (flag 0x80) choose a database record/field, others edit the
// text (100 characters).
void __cdecl FettText_EditText(FettObject *obj)
{
    FettText *self = (FettText *)obj;
    if (self->options & 0x80) {
        FettGui_UseDatabaseDialog_s(self->dbDir, self->dbName, &self->dbRecord, &self->dbField);
        if (self->db != 0) {
            dbs_DatabaseClose_s(self->db);
            self->db = 0;
        }
    } else {
        const char *cur = self->source != 0 ? self->source : (const char *)RE_ADDR(0x006729B8);
        ((TextDlgFn)g_guiSlots[0x90 / 4])(0, (const char *)RE_ADDR(0x00617720), 100, &self->source, cur);
    }
    FettText_Refresh_re(obj, 1);
}
RE_HOOK(0x004FE063, FettText_EditText);

// 00501111: GRAPHIC slot 13: asks for an image file and loads it.
void __cdecl FettGraphic_ChooseFileDialog(FettObject *obj)
{
    FettGraphic *self = (FettGraphic *)obj;
    if (((FileDlgFn)g_guiSlots[0x74 / 4])(0, (const char *)RE_ADDR(0x006193B0), (char *)RE_ADDR(0x006A5E58), (char *)RE_ADDR(0x006A5F20),
                                          &g_graphicMasks, (char *)RE_ADDR(0x006A5E58), (char *)RE_ADDR(0x006A5F20)) == 0) {
        Crt_Strcpy(self->dir, (const char *)RE_ADDR(0x006A5E58));
        Crt_Strcpy(self->file, (const char *)RE_ADDR(0x006A5F20));
        FettGraphic_LoadImage_re(obj, self->dir, self->file, 1);
        self->laidOut = 0;
    }
}
RE_HOOK(0x00501111, FettGraphic_ChooseFileDialog);

RE_VAR(0x00613088, FettFileMasks, g_navMapMasks);
RE_VAR_DATA(0x00613088, 0x58, FettFileMasks, g_navMapMasks,
{
    0, 2, {"*.slb", "*.*"},
});

// 004f9a87: NAVMAP slot 13: asks for an image file and loads it.
void __cdecl FettNavMap_ChooseFileDialog(FettObject *obj)
{
    FettNavMap *self = (FettNavMap *)obj;
    if (((FileDlgFn)g_guiSlots[0x74 / 4])(0, (const char *)RE_ADDR(0x00613694), (char *)RE_ADDR(0x0066C598), (char *)RE_ADDR(0x0066C660),
                                          &g_navMapMasks, (char *)RE_ADDR(0x0066C598), (char *)RE_ADDR(0x0066C660)) == 0) {
        Crt_Strcpy(self->dir, (const char *)RE_ADDR(0x0066C598));
        Crt_Strcpy(self->file, (const char *)RE_ADDR(0x0066C660));
        FettNavMap_LoadImage_re(obj);
    }
}
RE_HOOK(0x004F9A87, FettNavMap_ChooseFileDialog);

RE_VAR(0x006148D8, DlgItem[11], g_arrowAnimDlgItems);
RE_VAR_DATA(0x006148D8, 0x3f4, DlgItem[11], g_arrowAnimDlgItems, {
    {1, {0}, 0, "^f01Start (msec): %ld  ", 16, 10, 16, 28, 140, 20, 0, 10000},
    {1, {0}, 0, "^f01Duration (msec): %ld  ", 16, 55, 16, 73, 140, 20, 0, 10000},
    {7, {0}, 0, 0, 0, 0, 6, 5, 160, 95, 0, 1},
    {1, {0}, 0, "^f01Start Opacity: %ld  ", 195, 10, 195, 28, 140, 20, 0, 255},
    {1, {0}, 0, "^f01Final Opacity: %ld  ", 195, 55, 195, 73, 140, 20, 0, 255},
    {7, {0}, 0, 0, 0, 0, 185, 5, 160, 95, 0, 1},
    {1, {0}, 0, "^f01Ease In: %ld  ", 16, 115, 16, 133, 140, 20, 0, 100},
    {1, {0}, 0, "^f01Ease Out: %ld  ", 16, 160, 16, 178, 140, 20, 0, 100},
    {7, {0}, 0, 0, 0, 0, 6, 110, 160, 95, 0, 1},
    {4, {0}, 0, "^f01Animation Mode:", 195, 115, 195, 133, 140, 25,
     .choices = (const char *[]){"^f01None", "^f01Forward", "^f01Backward"}, .choiceCount = 3},
    {7, {0}, 0, 0, 0, 0, 185, 110, 160, 95, 0, 1},
});
RE_VAR(0x00614CD0, DlgTemplate, g_arrowAnimDlg);
RE_VAR_DATA(0x00614CD0, 0x30, DlgTemplate, g_arrowAnimDlg,
            {0, 0, 140, 100, 360, 280, "^f02Arrow Animation Properties", 0, 11, g_arrowAnimDlgItems});

// 004fbe2e: timing dialog of the ARROW (static template 0x614cd0): the four animation values, the
// two ints startOpacity / finalOpacity and a mode (options & 3: 1 stays 1, 2 stays 2, anything else 0) stored back into
// the low two bits of the flags when accepted.
void __cdecl FettField_Fn4fbe2e(FettObject *obj)
{
    FettArrow *self = (FettArrow *)obj;
    s32 mode = (self->options & 3) == 1 ? 1 : ((self->options & 3) == 2 ? 2 : 0);
    s32 a78 = obj->animStart, a7c = obj->animLength, a84 = obj->animEaseOut, a80 = obj->animEaseIn;
    s32 t1e8 = self->startOpacity, t1ec = self->finalOpacity;
    g_arrowAnimDlgItems[0].value = &a78;
    g_arrowAnimDlgItems[1].value = &a7c;
    g_arrowAnimDlgItems[7].value = &a80;
    g_arrowAnimDlgItems[6].value = &a84;
    g_arrowAnimDlgItems[3].value = &t1e8;
    g_arrowAnimDlgItems[4].value = &t1ec;
    g_arrowAnimDlgItems[9].value = &mode;
    if (((s32(__cdecl *)(void *, void *))g_guiSlots[0x98 / 4])(0, &g_arrowAnimDlg) == 0) {
        obj->animStart = a78;
        obj->animLength = a7c;
        obj->animEaseIn = a80;
        obj->animEaseOut = a84;
        self->startOpacity = t1e8;
        self->finalOpacity = t1ec;
        self->options &= ~3;
        if (mode == 1)
            self->options |= 1;
        else if (mode == 2)
            self->options |= 2;
    }
}
RE_HOOK(0x004FBE2E, FettField_Fn4fbe2e);
