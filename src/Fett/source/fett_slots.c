// Fett/source/fett_slots.c: small class slots (GetValue / SetValue / MouseEvent / editor dialogs) of the
// ANIM, SCROLL, FIELD and RADIO classes, read from the disassembly. Field offsets are into the object.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

#define g_guiSlots RE_GLOBAL(0x00708640, void **)

RE_FUNC(0x0059EFB0, s32, __cdecl, Crt_Stricmp, (const char *a, const char *b));
RE_FUNC(0x005508FB, s32, __cdecl, Rect_Contains, (const InsaneRect *r, s32 x, s32 y));
RE_FUNC(0x004F30FC, void, __cdecl, FettAnim_Refresh_re, (FettObject *obj, s32 force));
RE_FUNC(0x004F4042, void, __cdecl, FettScroll_Refresh_re, (FettObject *obj, s32 force));
RE_FUNC(0x004FA28A, void, __cdecl, FettRadio_Refresh_re, (FettObject *obj, s32 force));
RE_FUNC(0x004FC32B, void, __cdecl, FettField_Refresh_re, (FettObject *obj, s32 force));
RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose_s, (void *db));
RE_FUNC(0x005085A3, s32, __cdecl, FettGui_UseDatabaseDialog_s, (char *dir, char *name, s32 *record, s32 *field));

typedef s32(__cdecl *ValueDlgFn)(s32 parent, const char *title, s32 count, ...);
typedef s32(__cdecl *TextDlgFn)(s32 parent, const char *title, s32 max, char **text, const char *initial);
typedef s32(__cdecl *FileDlgFn)(s32 parent, const char *title, char *dir, char *name, void *masks, char *dir2, char *name2);
typedef s32(__cdecl *WinProc)(void *win, s32 msg, s32 a, s32 ud, s32 p1, s32 p2, s32 p3, s32 p4);

// ---- ANIM (module and file name at +0x2e8 / +0x3b0, chosen copies at +0x1e0 / +0x2a8) -------------------

// 004f3806: slot 13: asks for an animation file; on OK stores dir/name and refreshes.
s32 __cdecl FettAnim_ChooseFileDialog(FettObject *obj)
{
    if (((FileDlgFn)g_guiSlots[0x74 / 4])(0, (const char *)RE_ADDR(0x0060F0D8), FCHARS(obj, 0x1e0), FCHARS(obj, 0x2a8),
                                          (void *)RE_ADDR(0x0060EDB8), FCHARS(obj, 0x1e0), FCHARS(obj, 0x2a8)) == 0) {
        Crt_Strcpy(FCHARS(obj, 0x2e8), FCHARS(obj, 0x1e0));
        Crt_Strcpy(FCHARS(obj, 0x3b0), FCHARS(obj, 0x2a8));
        FettAnim_Refresh_re(obj, 1);
    }
    return 0;
}
RE_HOOK(0x004F3806, FettAnim_ChooseFileDialog);

// 004f38ae: SetValue. msg 1 (a = dir, b = name, c = force): loads another animation file; msg 3: frame (a).
s32 __cdecl FettAnim_SetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    if (msg == 1) {
        if (a != 0 && b != 0) {
            if (Crt_Stricmp(FCHARS(obj, 0x2e8), (const char *)a) != 0 || Crt_Stricmp(FCHARS(obj, 0x3b0), (const char *)b) != 0 ||
                c != 0) {
                Crt_Strcpy(FCHARS(obj, 0x2e8), (const char *)a);
                Crt_Strcpy(FCHARS(obj, 0x3b0), (const char *)b);
                FettAnim_Refresh_re(obj, 1);
            }
        }
    } else if (msg == 3) {
        FIELD(obj, 0x3f0) = a;
        FettAnim_Refresh_re(obj, 1);
    }
    return 0;
}
RE_HOOK(0x004F38AE, FettAnim_SetValue);

// 004f3976: GetValue. msg 2: *a = 1 when a clip is loaded (+0x3fc) and not playing (+0x418).
s32 __cdecl FettAnim_GetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    if (msg == 2 && a != 0)
        *(s32 *)a = (FIELD(obj, 0x3fc) != 0 && FIELD(obj, 0x418) == 0) ? 1 : 0;
    return 0;
}
RE_HOOK(0x004F3976, FettAnim_GetValue);

// ---- SCROLL (list: database at +0x9e0, selected item +0x9e4, first visible +0xb04, rect +0xb08) ---------

// 004f4e08: EditText: pick another database / record / field, then refresh.
void __cdecl FettScroll_EditText(FettObject *obj)
{
    if (FIELD(obj, 0x9e0) != 0) {
        dbs_DatabaseClose_s((void *)FIELD(obj, 0x9e0));
        FIELD(obj, 0x9e0) = 0;
    }
    FettGui_UseDatabaseDialog_s(FCHARS(obj, 0x9ec), FCHARS(obj, 0xab4), FPTR(obj, 0x9e4), FPTR(obj, 0x9e8));
    FettScroll_Refresh_re(obj, 1);
}
RE_HOOK(0x004F4E08, FettScroll_EditText);

// 004f572b: MouseEvent: a click inside the list rectangle selects the item under y.
s32 __cdecl FettScroll_MouseEvent(FettObject *obj, s32 x, s32 y, s32 buttons)
{
    if (Rect_Contains((const InsaneRect *)FPTR(obj, 0xb08), x, y) != 0) {
        s32 item = (y - FIELD(obj, 0xb0c)) / FIELD(obj, 0x9c8);
        if (item >= 0 && item < FIELD(obj, 0x9c0) && FIELD(obj, 0xb04) + item < FIELD(obj, 0x9c4)) {
            FIELD(obj, 0x9e4) = FIELD(obj, 0xb04) + item;
            FIELD(obj, 0xb1c) = 0;
        }
    }
    return 0;
}
RE_HOOK(0x004F572B, FettScroll_MouseEvent);

// 004f5b1b: GetValue. msg 1: a = database dir, b = name; msg 4: *a = first visible item; msg 0x100: *a = selection.
s32 __cdecl FettScroll_GetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    if (msg == 0x100) {
        if (a != 0)
            *(s32 *)a = FIELD(obj, 0x9e4);
    } else if (msg == 1) {
        if (a != 0)
            Crt_Strcpy((char *)a, FCHARS(obj, 0x9ec));
        if (b != 0)
            Crt_Strcpy((char *)b, FCHARS(obj, 0xab4));
    } else if (msg == 4) {
        if (a != 0)
            *(s32 *)a = FIELD(obj, 0xb04);
    }
    return 0;
}
RE_HOOK(0x004F5B1B, FettScroll_GetValue);

// ---- FIELD (edit window handle at +0x1e0, max characters +0x1e4) --------------------------------------

// 004fc4d8: properties dialog: maximum character count (1..50).
void __cdecl FettField_EditProperties(FettObject *obj)
{
    s32 count = FIELD(obj, 0x1e4);
    if (((ValueDlgFn)g_guiSlots[0x78 / 4])(0, "Field Properties", 1, "Max character count", &count, 1, 0x32) == 0) {
        FIELD(obj, 0x1e4) = count;
        FettField_Refresh_re(obj, 1);
    }
}
RE_HOOK(0x004FC4D8, FettField_EditProperties);

// 004fc564: GetValue. msg 1: asks the edit window to put its text into a (window proc message 0xc).
s32 __cdecl FettField_GetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    if (msg == 1 && a != 0 && FIELD(obj, 0x1e0) != 0) {
        u8 *win = (u8 *)FIELD(obj, 0x1e0);
        WinProc proc = *(WinProc *)(win + 0x50);
        if (proc != 0)
            proc(win, 0xc, 0x18, 0, a, 0, 0, 0);
    }
    return 0;
}
RE_HOOK(0x004FC564, FettField_GetValue);

// ---- RADIO (text at +0x20c, value at +0x228 scaled by +0x234 over the object's height) -----------------

// 004fa944: EditText: edit the label (100 characters).
void __cdecl FettRadio_EditText(FettObject *obj)
{
    const char *cur = FIELD(obj, 0x20c) != 0 ? (const char *)FIELD(obj, 0x20c) : (const char *)RE_ADDR(0x0066EDEC);
    ((TextDlgFn)g_guiSlots[0x90 / 4])(0, "^f02Edit Text", 100, (char **)FPTR(obj, 0x20c), cur);
    FettRadio_Refresh_re(obj, 1);
}
RE_HOOK(0x004FA944, FettRadio_EditText);

// 004fad2e: MouseEvent: while a button is held, the value follows y inside the object (slider).
s32 __cdecl FettRadio_MouseEvent(FettObject *obj, s32 x, s32 y, s32 buttons)
{
    if (buttons != 0) {
        s32 top = obj->rect.y;
        s32 h = obj->rect.h;
        if (y > top + h - 1)
            y = top + h - 1;
        else if (y < top)
            y = top;
        s32 value = (y - top) * FIELD(obj, 0x234) / h;
        if (value != FIELD(obj, 0x228)) {
            FIELD(obj, 0x228) = value;
            FIELD(obj, 0x2d8) = 0;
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

// 004fa5df: RADIO Layout: remembers the hilite/pressed state (+0x2dc) and dirties the rectangle when it
// changed (and the state is not a fully set one), when never laid out, or when forced.
void __cdecl FettRadio_Layout(FettObject *obj, s32 scale, s32 force)
{
    s32 state = ((obj->flags & 4) != 0 ? 1 : 0) | ((obj->flags & 0x1000) != 0 ? 2 : 0);
    s32 dirty;
    if (FIELD(obj, 0x2d8) == 0)
        dirty = 1;
    else if ((state & 3) != (FIELD(obj, 0x2dc) & 3) && (obj->flags & 0xe00) == 0x600)
        dirty = 1;
    else
        dirty = force != 0;
    if (dirty) {
        FettDirty_Add_s(&obj->rect);
        FIELD(obj, 0x2d8) = 1;
    }
    FIELD(obj, 0x2dc) = state;
}
RE_HOOK(0x004FA5DF, FettRadio_Layout);

// 004fb1e8: ARROW Layout: the arrow's extent (from the direction table at 0x614d60: bit 0x500 vertical,
// 0xa00 horizontal) scaled by the 16.16 factor when the style bits 0..1 are set; dirties the rectangle
// when the extent changed.
void __cdecl FettArrow_Layout(FettObject *obj, s32 scale, s32 force)
{
    s16 bits = ((s16 *)RE_ADDR(0x00614D60))[FIELD(obj, 0x1e4)];
    s32 extent = 0;
    if (bits & 0x500)
        extent += obj->rect.h - 4;
    if (bits & 0xa00)
        extent += obj->rect.w - 4;
    if (FIELD(obj, 0x1f0) & 3)
        extent = (extent * scale) >> 16;
    if (force != 0 || FIELD(obj, 0x1f4) == 0 || extent != FIELD(obj, 0x1f8))
        FettDirty_Add_s(&obj->rect);
    FIELD(obj, 0x1f4) = 1;
    FIELD(obj, 0x1f8) = extent;
}
RE_HOOK(0x004FB1E8, FettArrow_Layout);

// 004fe063: TEXT EditText: database texts (flag 0x80) choose a database record/field, others edit the
// text (100 characters).
void __cdecl FettText_EditText(FettObject *obj)
{
    if (FIELD(obj, 0x1f0) & 0x80) {
        FettGui_UseDatabaseDialog_s(FCHARS(obj, 0x21c), FCHARS(obj, 0x2e4), FPTR(obj, 0x214), FPTR(obj, 0x218));
        if (FIELD(obj, 0x210) != 0) {
            dbs_DatabaseClose_s((void *)FIELD(obj, 0x210));
            FIELD(obj, 0x210) = 0;
        }
    } else {
        const char *cur = FIELD(obj, 0x1e0) != 0 ? (const char *)FIELD(obj, 0x1e0) : (const char *)RE_ADDR(0x006729B8);
        ((TextDlgFn)g_guiSlots[0x90 / 4])(0, (const char *)RE_ADDR(0x00617720), 100, (char **)FPTR(obj, 0x1e0), cur);
    }
    FettText_Refresh_re(obj, 1);
}
RE_HOOK(0x004FE063, FettText_EditText);

// 00501111: GRAPHIC slot 13: asks for an image file and loads it.
void __cdecl FettGraphic_ChooseFileDialog(FettObject *obj)
{
    if (((FileDlgFn)g_guiSlots[0x74 / 4])(0, (const char *)RE_ADDR(0x006193B0), (char *)RE_ADDR(0x006A5E58), (char *)RE_ADDR(0x006A5F20),
                                          (void *)RE_ADDR(0x00618A48), (char *)RE_ADDR(0x006A5E58), (char *)RE_ADDR(0x006A5F20)) == 0) {
        Crt_Strcpy(FCHARS(obj, 0x200), (const char *)RE_ADDR(0x006A5E58));
        Crt_Strcpy(FCHARS(obj, 0x2c8), (const char *)RE_ADDR(0x006A5F20));
        FettGraphic_LoadImage_re(obj, FCHARS(obj, 0x200), FCHARS(obj, 0x2c8), 1);
        FIELD(obj, 0xb58) = 0;
    }
}
RE_HOOK(0x00501111, FettGraphic_ChooseFileDialog);

// 004f9a87: NAVMAP slot 13: asks for an image file and loads it.
void __cdecl FettNavMap_ChooseFileDialog(FettObject *obj)
{
    if (((FileDlgFn)g_guiSlots[0x74 / 4])(0, (const char *)RE_ADDR(0x00613694), (char *)RE_ADDR(0x0066C598), (char *)RE_ADDR(0x0066C660),
                                          (void *)RE_ADDR(0x00613088), (char *)RE_ADDR(0x0066C598), (char *)RE_ADDR(0x0066C660)) == 0) {
        Crt_Strcpy(FCHARS(obj, 0x1e8), (const char *)RE_ADDR(0x0066C598));
        Crt_Strcpy(FCHARS(obj, 0x2b0), (const char *)RE_ADDR(0x0066C660));
        FettNavMap_LoadImage_re(obj);
    }
}
RE_HOOK(0x004F9A87, FettNavMap_ChooseFileDialog);

// 004fbe2e: second FIELD-like property dialog (static template 0x614cd0): the ints +0x78 +0x7c +0x80 +0x84, the
// two ints +0x1e8 / +0x1ec and a mode (flags +0x1f0 & 3: 1 stays 1, 2 stays 2, anything else 0) stored back into
// the low two bits of the flags when accepted.
void __cdecl FettField_Fn4fbe2e(FettObject *obj)
{
    s32 mode = (FIELD(obj, 0x1f0) & 3) == 1 ? 1 : ((FIELD(obj, 0x1f0) & 3) == 2 ? 2 : 0);
    s32 a78 = FIELD(obj, 0x78), a7c = FIELD(obj, 0x7c), a84 = FIELD(obj, 0x84), a80 = FIELD(obj, 0x80);
    s32 t1e8 = FIELD(obj, 0x1e8), t1ec = FIELD(obj, 0x1ec);
    RE_GLOBAL(0x006148DC, s32 *) = &a78;
    RE_GLOBAL(0x00614938, s32 *) = &a7c;
    RE_GLOBAL(0x00614B60, s32 *) = &a80;
    RE_GLOBAL(0x00614B04, s32 *) = &a84;
    RE_GLOBAL(0x006149F0, s32 *) = &t1e8;
    RE_GLOBAL(0x00614A4C, s32 *) = &t1ec;
    RE_GLOBAL(0x00614C18, s32 *) = &mode;
    if (((s32(__cdecl *)(s32, void *))g_guiSlots[0x98 / 4])(0, (void *)RE_ADDR(0x00614CD0)) == 0) {
        FIELD(obj, 0x78) = a78;
        FIELD(obj, 0x7c) = a7c;
        FIELD(obj, 0x80) = a80;
        FIELD(obj, 0x84) = a84;
        FIELD(obj, 0x1e8) = t1e8;
        FIELD(obj, 0x1ec) = t1ec;
        FIELD(obj, 0x1f0) &= ~3;
        if (mode == 1)
            FIELD(obj, 0x1f0) |= 1;
        else if (mode == 2)
            FIELD(obj, 0x1f0) |= 2;
    }
}
RE_HOOK(0x004FBE2E, FettField_Fn4fbe2e);
