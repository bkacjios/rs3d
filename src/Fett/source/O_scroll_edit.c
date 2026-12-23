// Fett/source/O_scroll_edit.c: SCROLL class: row list rebuild, SetValue and the properties dialogs (static templates
// run through DlgRun of the GUI service whose value cells are pointers patched at run time).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "Libs/insane/source/window/dialog.h"
#include "O_scroll.h"
#include "Libs/insane/source/window/window.h"

RE_FUNC(0x00504158, void *, __cdecl, dbs_DatabaseOpen_e, (const char *dir, const char *name));
RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose_e, (void *db));
RE_FUNC(0x00504700, s32, __cdecl, dbs_RecordSeek_e, (void *db, s32 index, s32 mode));
RE_FUNC(0x00504EAF, s32, __cdecl, dbs_FieldSize_e, (void *db, s32 field));
RE_FUNC(0x00504D91, s32, __cdecl, dbs_FieldGet_e, (void *db, char *dst, s32 max, s32 field));
RE_FUNC(0x004F4042, void, __cdecl, FettScroll_Refresh_e, (FettScroll *obj, s32 force));
RE_FUNC(0x004EF27A, void, __cdecl, FettObject_LinkToViewDialog_e, (s32 mode, FettObject *obj));
RE_FUNC(0x004F4E08, void, __cdecl, FettScroll_EditText_e, (FettScroll *obj));
#define RUN_DIALOG(tmpl) (((s32(__cdecl *)(void *, void *))g_fettGui->DlgRun)(0, (void *)(tmpl)))
RE_VAR(0x0066AF70, FettScroll *, SCROLL_OBJ);
RE_VAR_DEF(0x0066AF70, 0x4, FettScroll *, SCROLL_OBJ);

// 004f4538: frees the row texts and reads the visible rows (visibleRows records from firstRow on) from the field dbField
// of the database; the first LF or CR of a row ends it.
void __cdecl FettScroll_UpdateItems(FettScroll *obj)
{
    for (s32 i = 0; i < FETT_SCROLL_ROWS; i++) {
        if (obj->rows[i] != 0) {
            g_fettMem->Free(obj->rows[i], STR(RE_ADDR(0x00610E80)), 0x1a4);
            obj->rows[i] = 0;
        }
    }
    if (obj->db == 0)
        obj->db = dbs_DatabaseOpen_e(obj->dbDir, obj->dbName);
    if (obj->db == 0)
        return;
    for (s32 i = obj->firstRow; i < obj->firstRow + obj->visibleRows && i < obj->recordCount; i++) {
        dbs_RecordSeek_e(obj->db, i, 0);
        s32 size = dbs_FieldSize_e(obj->db, obj->dbField);
        s32 row = i - obj->firstRow;
        obj->rows[row] = g_fettMem->Alloc(size + 1, STR(RE_ADDR(0x00610EAC)), 0x1b0);
        if (obj->rows[row] == 0)
            continue;
        dbs_FieldGet_e(obj->db, obj->rows[row], size, obj->dbField);
        for (char *p = obj->rows[row]; *p != 0; p++) {
            if (*p == '\n' || *p == '\r') {
                *p = 0;
                break;
            }
        }
    }
}
RE_HOOK(0x004F4538, FettScroll_UpdateItems);

// 004f57c0: SetValue. 0x100 selects row a (clamped to -1..count-1) and scrolls it into view, 1 sets the database
// (dir a, name b, record c, field d), 2 clears it, 4 sets the first visible row.
s32 __cdecl FettScroll_SetValue(FettScroll *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    switch (msg) {
    case 0x100: {
        if (obj->selected == a)
            break;
        s32 oldTop = obj->firstRow;
        s32 sel;
        if (a > obj->recordCount - 1)
            sel = obj->recordCount - 1;
        else
            sel = a < -1 ? -1 : a;
        obj->selected = sel;
        if (obj->selected >= 0) {
            s32 top;
            if (obj->firstRow > obj->selected) {
                top = obj->selected;
            } else {
                s32 low = obj->selected - obj->visibleRows + 1;
                top = obj->firstRow < low ? low : obj->firstRow;
            }
            obj->firstRow = top;
        }
        if (oldTop != obj->firstRow)
            FettScroll_UpdateItems(obj);
        if (obj->bar != 0 && ((GuiWindow *)obj->bar)->proc != 0) {
            s32 range = obj->recordCount - obj->visibleRows;
            ((GuiWindow *)obj->bar)->proc(
                obj->bar, GMSG_COMMAND, 0xf, 0, obj->firstRow, range < 0 ? 0 : range, 0, 0);
        }
        obj->laidOut = 0;
        break;
    }
    case 1: {
        const char *dir = Clami_PointerOfValue(a), *name = Clami_PointerOfValue(b);
        if (strcmp(obj->dbDir, dir) != 0 || strcmp(obj->dbName, name) != 0) {
            if (obj->db != 0) {
                dbs_DatabaseClose_e(obj->db);
                obj->db = 0;
            }
            Crt_Strcpy(obj->dbDir, dir);
            Crt_Strcpy(obj->dbName, name);
        }
        obj->selected = c;
        obj->dbField = d;
        FettScroll_Refresh_e(obj, 1);
        break;
    }
    case 4:
        obj->firstRow = a;
        FettScroll_UpdateItems(obj);
        obj->laidOut = 0;
        break;
    case 2:
        Crt_Strcpy(obj->dbDir, STR(RE_ADDR(0x0066AF94)));
        Crt_Strcpy(obj->dbName, STR(RE_ADDR(0x0066AF98)));
        obj->selected = 0;
        obj->dbField = 0;
        if (obj->db != 0) {
            dbs_DatabaseClose_e(obj->db);
            obj->db = 0;
        }
        FettScroll_Refresh_e(obj, 1);
        break;
    }
    return 0;
}
RE_HOOK(0x004F57C0, FettScroll_SetValue);

RE_VAR(0x006102B0, DlgItem[12], g_scrollAnimDlgItems);
RE_VAR_DATA(0x006102B0, 0x450, DlgItem[12], g_scrollAnimDlgItems, {
    {1, {0}, 0, "^f01Start (msec): %ld  ", 16, 10, 16, 28, 140, 20, 0, 10000},
    {1, {0}, 0, "^f01Duration (msec): %ld  ", 16, 55, 16, 73, 140, 20, 0, 10000},
    {7, {0}, 0, 0, 0, 0, 6, 5, 160, 95, 0, 1},
    {1, {0}, 0, "^f01Start Opacity: %ld  ", 195, 10, 195, 28, 140, 20, 0, 255},
    {1, {0}, 0, "^f01Final Opacity: %ld  ", 195, 55, 195, 73, 140, 20, 0, 255},
    {7, {0}, 0, 0, 0, 0, 185, 5, 160, 95, 0, 1},
    {1, {0}, 0, "^f01Ease In: %ld  ", 16, 115, 16, 133, 140, 20, 0, 100},
    {1, {0}, 0, "^f01Ease Out: %ld  ", 16, 160, 16, 178, 140, 20, 0, 100},
    {7, {0}, 0, 0, 0, 0, 6, 110, 160, 95, 0, 1},
    {1, {0}, 0, "^f01Horiz Slide: %ld  ", 195, 115, 195, 133, 140, 20, -1000, 1000},
    {1, {0}, 0, "^f01Vert Slide: %ld  ", 195, 160, 195, 178, 140, 20, -1000, 1000},
    {7, {0}, 0, 0, 0, 0, 185, 110, 160, 95, 0, 1},
});
RE_VAR(0x00610700, DlgTemplate, g_scrollAnimDlg);
RE_VAR_DATA(0x00610700, 0x30, DlgTemplate, g_scrollAnimDlg,
            {0, 0, 140, 100, 360, 280, "^f02Scroll Animation Properties", 0, 12, g_scrollAnimDlgItems});

// 004f55f7: animation dialog: times, slideX / slideY, alphaFrom / alphaTo.
void __cdecl FettScroll_EditRects(FettScroll *obj)
{
    s32 v78 = obj->base.animStart, v7c = obj->base.animLength, v84 = obj->base.animEaseOut, v80 = obj->base.animEaseIn;
    s32 f4 = obj->slideX, f8 = obj->slideY, fc = obj->alphaFrom, f0 = obj->alphaTo;
    g_scrollAnimDlgItems[0].value = &v78;
    g_scrollAnimDlgItems[1].value = &v7c;
    g_scrollAnimDlgItems[7].value = &v80;
    g_scrollAnimDlgItems[6].value = &v84;
    g_scrollAnimDlgItems[9].value = &f4;
    g_scrollAnimDlgItems[10].value = &f8;
    g_scrollAnimDlgItems[3].value = &fc;
    g_scrollAnimDlgItems[4].value = &f0;
    if (RUN_DIALOG(&g_scrollAnimDlg) == 0) {
        obj->base.animStart = v78;
        obj->base.animLength = v7c;
        obj->base.animEaseIn = v80;
        obj->base.animEaseOut = v84;
        obj->slideX = f4;
        obj->slideY = f8;
        obj->alphaFrom = fc;
        obj->alphaTo = f0;
    }
}

RE_HOOK(0x004F55F7, FettScroll_EditRects);

RE_VAR(0x0060FB50, DlgItem[20], g_scrollOptionsDlgItems);
RE_VAR_DATA(0x0060FB50, 0x730, DlgItem[20], g_scrollOptionsDlgItems, {
    {4, {0}, 0, "^f01Justify Scroll", 5, 5, 5, 20, 170, 25, 0, 2, .flags = 0x2,
     .choices = (const char *[]){"^f01Left", "^f01Center", "^f01Right"}, .choiceCount = 3},
    {4, {0}, 0, "^f01Scroll Bar Type?", 5, 50, 5, 65, 170, 25, 0, 1,
     .choices = (const char *[]){"^f01Right Side", "^f01Left Side", "^f01None"}, .choiceCount = 3},
    {4, {0}, 0, "^f01Mode", 5, 95, 5, 110, 170, 25, 0, 1,
     .choices = (const char *[]){"^f01Box Hilite", "^f01No Hilite", "^f01Brighten"}, .choiceCount = 3},
    {7, {0}, 0, "", 0, 0, 5, 150, 170, 130},
    {6, {0}, 0, "^f02Borders", 10, 153, 10, 153, 0, 0},
    {1, {0}, 0, "Top: %03ld", 110, 175, 10, 175, 90, 18, 0, 100},
    {1, {0}, 0, "Bot: %03ld", 110, 195, 10, 195, 90, 18, 0, 100},
    {1, {0}, 0, "Lft: %03ld", 110, 215, 10, 215, 90, 18, 0, 100},
    {1, {0}, 0, "Rgt: %03ld", 110, 235, 10, 235, 90, 18, 0, 100},
    {1, {0}, 0, "Gap: %03ld", 110, 255, 10, 255, 90, 18, 0, 100},
    {7, {0}, 0, "", 0, 0, 180, 5, 170, 120},
    {6, {0}, 0, "^f02Hilite Foreground", 185, 8, 185, 8, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 30, 185, 30, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 50, 185, 50, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 70, 185, 70, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 180, 150, 170, 90},
    {6, {0}, 0, "^f02Hilite Background", 185, 153, 185, 153, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 175, 185, 175, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 195, 185, 195, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 215, 185, 215, 110, 18, 0, 255},
});
RE_VAR(0x00610280, DlgTemplate, g_scrollOptionsDlg);
RE_VAR_DATA(0x00610280, 0x30, DlgTemplate, g_scrollOptionsDlg,
            {0, 0, 137, 75, 365, 330, "^f02Scroll Appearance", 0, 20, g_scrollOptionsDlgItems});

// 004f5250: list options dialog: scroll bar side (0 right, 1 left, 2 none), selection style, margins, colours.
void __cdecl FettScroll_EditOptions(FettScroll *obj)
{
    s32 flags = obj->options;
    s32 bar = (flags & 4) ? 1 : ((flags & 8) ? 2 : 0);
    s32 align = (flags & 1) ? 2 : ((flags & 2) != 0);
    s32 sel = (flags & 0x20) ? 2 : ((flags & 0x10) != 0);
    s32 m0 = obj->marginTop, m1 = obj->marginBottom, m2 = obj->marginLeft, m3 = obj->marginRight, m4 = obj->rowGap;
    s32 br = obj->selBackColor & 0xff, bg = (obj->selBackColor >> 8) & 0xff, bb = (obj->selBackColor >> 16) & 0xff;
    s32 sr = obj->selColor & 0xff, sg = (obj->selColor >> 8) & 0xff, sb = (obj->selColor >> 16) & 0xff;
    g_scrollOptionsDlgItems[0].value = &align;
    g_scrollOptionsDlgItems[1].value = &bar;
    g_scrollOptionsDlgItems[2].value = &sel;
    g_scrollOptionsDlgItems[5].value = &m0;
    g_scrollOptionsDlgItems[6].value = &m1;
    g_scrollOptionsDlgItems[7].value = &m2;
    g_scrollOptionsDlgItems[8].value = &m3;
    g_scrollOptionsDlgItems[9].value = &m4;
    g_scrollOptionsDlgItems[17].value = &br;
    g_scrollOptionsDlgItems[18].value = &bg;
    g_scrollOptionsDlgItems[19].value = &bb;
    g_scrollOptionsDlgItems[12].value = &sr;
    g_scrollOptionsDlgItems[13].value = &sg;
    g_scrollOptionsDlgItems[14].value = &sb;
    if (RUN_DIALOG(&g_scrollOptionsDlg) != 0)
        return;
    obj->options &= ~3;
    if (align == 1)
        obj->options |= 2;
    else if (align == 2)
        obj->options |= 1;
    obj->options &= ~0xc;
    if (bar == 1)
        obj->options |= 4;
    else if (bar == 2)
        obj->options |= 8;
    obj->options &= ~0x30;
    if (sel == 1)
        obj->options |= 0x10;
    else if (sel == 2)
        obj->options |= 0x20;
    obj->marginTop = m0;
    obj->marginBottom = m1;
    obj->marginLeft = m2;
    obj->marginRight = m3;
    obj->rowGap = m4;
    obj->selBackColor = (br & 0xff) | ((bg & 0xff) << 8) | ((bb & 0xff) << 16) | (s32)0xff000000;
    obj->selColor = (sr & 0xff) | ((sg & 0xff) << 8) | ((sb & 0xff) << 16) | (s32)0xff000000;
}

RE_HOOK(0x004F5250, FettScroll_EditOptions);

// 004f51d5: button callback of the properties dialog: 2 link to view, 3 options, 4 rectangles, 5 edit database.
s32 __cdecl FettScroll_PropsButton(InsaneBitmap *surface, InsaneRect *rect, s32 which)
{
    switch (which) {
    case 2:
        FettObject_LinkToViewDialog_e(2, &SCROLL_OBJ->base);
        break;
    case 3:
        FettScroll_EditOptions(SCROLL_OBJ);
        break;
    case 4:
        FettScroll_EditRects(SCROLL_OBJ);
        break;
    case 5:
        FettScroll_EditText_e(SCROLL_OBJ);
        break;
    }
    return 0;
}
RE_HOOK(0x004F51D5, FettScroll_PropsButton);

RE_VAR(0x0060F168, DlgItem[27], g_scrollDlgItems);
RE_VAR_DATA(0x0060F168, 0x9b4, DlgItem[27], g_scrollDlgItems, {
    {4, {0}, 0, "^f01Pointer:", 5, 5, 5, 20, 170, 25,
     .choices = (const char *[]){"^f010: Standard", "^f011: Select", "^f012: Wait", "^f013: Custom 1", "^f014: Custom 2"},
     .choiceCount = 5},
    {4, {0}, 0, "^f01Hotspot:", 5, 50, 5, 65, 170, 25,
     .choices = (const char *[]){"^f01Box", "^f01Poly", "^f01None"}, .choiceCount = 3},
    {0, {0}, 0, "^f01Edit Code...", 0, 0, 5, 100, 170, 25, 0, 1, .choices = (const char **)'s'},
    {0, {0}, 0, "^f01Appearance...", 0, 0, 5, 130, 170, 25, 0, 1, .choices = (const char **)'a'},
    {0, {0}, 0, "^f01Animation...", 0, 0, 5, 160, 170, 25, 0, 1, .choices = (const char **)'n'},
    {0, {0}, 0, "^f01Set Database...", 0, 0, 5, 190, 170, 25, 0, 1, .choices = (const char **)'d'},
    {7, {0}, 0, "", 0, 0, 180, 5, 170, 235},
    {6, {0}, 0, "^f02Border", 185, 8, 185, 8, 0, 0},
    {4, {0}, 0, "^f01Style:", 185, 23, 185, 40, 140, 25,
     .choices = (const char *[]){"^f01Flat", "^f01Bevel Out", "^f01Bevel In", "^f01Push Button"}, .choiceCount = 4},
    {1, {0}, 0, "^f01Thickness: %ld  ", 185, 67, 185, 85, 140, 18, 0, 50},
    {1, {0}, 0, "^f01Spacing: %ld  ", 185, 112, 185, 130, 140, 18, 0, 50},
    {1, {0}, 0, "R: %03ld", 305, 160, 185, 160, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 180, 185, 180, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 200, 185, 200, 110, 18, 0, 255},
    {1, {0}, 0, "A: %03ld", 305, 220, 185, 220, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 180, 245, 170, 110},
    {6, {0}, 0, "^f02Background", 185, 248, 185, 248, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 270, 185, 270, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 290, 185, 290, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 310, 185, 310, 110, 18, 0, 255},
    {1, {0}, 0, "A: %03ld", 305, 330, 185, 330, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 5, 245, 170, 110},
    {6, {0}, 0, "^f02Foreground", 10, 248, 10, 248, 0, 0},
    {1, {0}, 0, "R: %03ld", 130, 270, 10, 270, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 130, 290, 10, 290, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 130, 310, 10, 310, 110, 18, 0, 255},
    {1, {0}, 0, "A: %03ld", 130, 330, 10, 330, 110, 18, 0, 255},
});
RE_VAR(0x0060FB20, DlgTemplate, g_scrollDlg);
RE_VAR_DATA(0x0060FB20, 0x30, DlgTemplate, g_scrollDlg,
            {0, 0, 137, 30, 365, 420, "^f02Scroll Properties", 0, 27, g_scrollDlgItems});

// 004f4e7e: SCROLL properties: cursor, mode (flag 1 = 2, flag 2 = 1), flag bits 9..11, width, gap and colour of the
// frame, colour of the shade (both r g b a), color (r g b) and alphaTo.
void __cdecl FettScroll_EditProperties(FettScroll *obj)
{
    SCROLL_OBJ = obj;
    g_scrollDlg.callback = (void *)RE_CODE(0x004F51D5);
    s32 v94 = obj->base.cursor;
    s32 mode = (obj->base.flags & 1) ? 2 : ((obj->base.flags & 2) != 0);
    s32 bits = (obj->base.flags & 0xe00) >> 9;
    s32 v64 = obj->base.borderWidth, v68 = obj->base.borderGap;
    s32 c6r = obj->base.borderColor & 0xff, c6g = (obj->base.borderColor >> 8) & 0xff, c6b = (obj->base.borderColor >> 16) & 0xff,
        c6a = ((u32)obj->base.borderColor >> 24) & 0xff;
    s32 c4r = obj->base.backColor & 0xff, c4g = (obj->base.backColor >> 8) & 0xff, c4b = (obj->base.backColor >> 16) & 0xff,
        c4a = ((u32)obj->base.backColor >> 24) & 0xff;
    s32 c0r = obj->base.color & 0xff, c0g = (obj->base.color >> 8) & 0xff, c0b = (obj->base.color >> 16) & 0xff;
    s32 vb0 = obj->alphaTo;
    g_scrollDlgItems[0].value = &v94;
    g_scrollDlgItems[1].value = &mode;
    g_scrollDlgItems[8].value = &bits;
    g_scrollDlgItems[9].value = &v64;
    g_scrollDlgItems[10].value = &v68;
    g_scrollDlgItems[11].value = &c6r;
    g_scrollDlgItems[12].value = &c6g;
    g_scrollDlgItems[13].value = &c6b;
    g_scrollDlgItems[14].value = &c6a;
    g_scrollDlgItems[17].value = &c4r;
    g_scrollDlgItems[18].value = &c4g;
    g_scrollDlgItems[19].value = &c4b;
    g_scrollDlgItems[20].value = &c4a;
    g_scrollDlgItems[23].value = &c0r;
    g_scrollDlgItems[24].value = &c0g;
    g_scrollDlgItems[25].value = &c0b;
    g_scrollDlgItems[26].value = &vb0;
    if (RUN_DIALOG(&g_scrollDlg) != 0)
        return;
    obj->base.cursor = v94;
    obj->base.flags &= ~3;
    if (mode == 1)
        obj->base.flags |= 2;
    else if (mode == 2)
        obj->base.flags |= 1;
    obj->base.flags &= ~0xe00;
    obj->base.flags |= (bits << 9) & 0xe00;
    obj->base.borderWidth = v64;
    obj->base.borderGap = v68;
    obj->base.borderColor = (c6r & 0xff) | ((c6g & 0xff) << 8) | ((c6b & 0xff) << 16) | ((c6a & 0xff) << 24);
    obj->base.backColor = (c4r & 0xff) | ((c4g & 0xff) << 8) | ((c4b & 0xff) << 16) | ((c4a & 0xff) << 24);
    obj->base.color = (c0r & 0xff) | ((c0g & 0xff) << 8) | ((c0b & 0xff) << 16) | (s32)0xff000000;
    obj->alphaTo = vb0;
    FettScroll_Refresh_e(obj, 1);
}
RE_HOOK(0x004F4E7E, FettScroll_EditProperties);
