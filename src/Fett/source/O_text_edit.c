// Fett/source/O_text_edit.c: TEXT class properties dialogs (static templates run through DlgRun of the GUI service
// whose value cells are patched pointers) and their callbacks. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"
#include "Libs/insane/source/window/dialog.h"
#include "O_text.h"

RE_FUNC(0x004FCF16, void, __cdecl, FettText_Refresh_e, (FettText *obj, s32 force));
RE_FUNC(0x004FE063, void, __cdecl, FettText_EditText_e, (FettText *obj));
RE_FUNC(0x004EF27A, void, __cdecl, FettObject_LinkToViewDialog_t, (s32 mode, FettObject *obj));
RE_FUNC(0x004F1F87, void, __cdecl, FettObject_Fn4f1f87_t, (s32 p));
RE_FUNC(0x004EAF35, void, __cdecl, Fett_RunFrameDrawFirst_t, (s32 a));
RE_VAR(0x006154C8, DlgItem[25], g_textDlgItems);
#define RUN_DIALOG(tmpl) (((s32(__cdecl *)(void *, void *))g_fettGui->DlgRun)(0, (void *)(tmpl)))
RE_VAR(0x00672994, FettText *, TEXT_OBJ);
RE_VAR_DEF(0x00672994, 0x4, FettText *, TEXT_OBJ);
#define TEXT_FLAG RE_GLOBAL(0x0067298C, s32)
#define RGB(r, g, b) (((r) & 0xff) | (((g) & 0xff) << 8) | (((b) & 0xff) << 16))

// 004fdfed: scroll bar callback (msg 5): stores the position in scrollPos, clears laidOut, repaints.
s32 __cdecl FettText_BarEvent(void *win, s32 msg, s32 what, FettText *obj, s32 value)
{
    if (msg == 5) {
        obj->laidOut = 0;
        obj->scrollPos = value;
        if (what == 7 || what == 0x1f || what == 0x20)
            Fett_RunFrameDrawFirst_t(0);
        if (obj->links != 0) {
            obj->drawnHidden = -1;
            FettObject_Fn4f1f87_t(obj->links);
        }
    }
    return 0;
}
RE_HOOK(0x004FDFED, FettText_BarEvent);

RE_VAR(0x00616838, DlgItem[12], g_textAnimDlgItems);
RE_VAR_DATA(0x00616838, 0x450, DlgItem[12], g_textAnimDlgItems, {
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
RE_VAR(0x00616C88, DlgTemplate, g_textAnimDlg);
RE_VAR_DATA(0x00616C88, 0x30, DlgTemplate, g_textAnimDlg,
            {0, 0, 140, 100, 360, 280, "^f02Text Animation Properties", 0, 12, g_textAnimDlgItems});

// 004feb63: animation dialog: times, slideX / slideY, alphaFrom / alphaTo.
void __cdecl FettText_EditRects(FettText *obj)
{
    s32 v78 = obj->base.animStart, v7c = obj->base.animLength, v84 = obj->base.animEaseOut, v80 = obj->base.animEaseIn;
    s32 a = obj->slideX, b = obj->slideY, c = obj->alphaFrom, d = obj->alphaTo;
    g_textAnimDlgItems[0].value = &v78;
    g_textAnimDlgItems[1].value = &v7c;
    g_textAnimDlgItems[7].value = &v80;
    g_textAnimDlgItems[6].value = &v84;
    g_textAnimDlgItems[9].value = &a;
    g_textAnimDlgItems[10].value = &b;
    g_textAnimDlgItems[3].value = &c;
    g_textAnimDlgItems[4].value = &d;
    if (RUN_DIALOG(&g_textAnimDlg) != 0)
        return;
    obj->base.animStart = v78;
    obj->base.animLength = v7c;
    obj->base.animEaseIn = v80;
    obj->base.animEaseOut = v84;
    obj->slideX = a;
    obj->slideY = b;
    obj->alphaFrom = c;
    obj->alphaTo = d;
}

RE_HOOK(0x004FEB63, FettText_EditRects);

RE_VAR(0x00615DF8, DlgItem[28], g_textOptionsDlgItems);
RE_VAR_DATA(0x00615DF8, 0xa10, DlgItem[28], g_textOptionsDlgItems, {
    {7, {0}, 0, "", 0, 0, 180, 10, 170, 110},
    {6, {0}, 0, "^f02Foreground", 185, 13, 185, 13, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 35, 185, 35, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 55, 185, 55, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 75, 185, 75, 110, 18, 0, 255},
    {1, {0}, 0, "A: %03ld", 305, 95, 185, 95, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 180, 130, 170, 90},
    {6, {0}, 0, "^f02Text Links", 185, 133, 185, 133, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 155, 185, 155, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 175, 185, 175, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 195, 185, 195, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 180, 230, 170, 90},
    {6, {0}, 0, "^f02Highlited Link", 185, 233, 185, 233, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 255, 185, 255, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 275, 185, 275, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 295, 185, 295, 110, 18, 0, 255},
    {4, {0}, 0, "^f01Justify Text", 5, 5, 5, 20, 140, 25, 0, 2, .flags = 0x2,
     .choices = (const char *[]){"^f01Left", "^f01Center", "^f01Right"}, .choiceCount = 3},
    {4, {0}, 0, "^f01Align Text", 5, 50, 5, 65, 140, 25, 0, 2, .flags = 0x2,
     .choices = (const char *[]){"^f01Top", "^f01Middle", "^f01Bottom"}, .choiceCount = 3},
    {4, {0}, 0, "^f01Autowrap Text?", 5, 95, 5, 110, 140, 25, 0, 1, .flags = 0x2,
     .choices = (const char *[]){"^f01Off", "^f01On"}, .choiceCount = 2},
    {4, {0}, 0, "^f01Scroll Bar", 5, 140, 5, 155, 140, 25, 0, 1, .flags = 0x2,
     .choices = (const char *[]){"^f01None", "^f01Always", "^f01Automatic"}, .choiceCount = 3},
    {4, {0}, 0, "^f01Scroll Bar Type?", 5, 185, 5, 200, 140, 25, 0, 1,
     .choices = (const char *[]){"^f01Right Side", "^f01Left Side"}, .choiceCount = 2},
    {4, {0}, 0, "^f01Default Font?", 5, 230, 5, 245, 140, 25, 0, 1,
     .choices = (const char *[]){"^f01Font 00", "^f01Font 01", "^f01Font 02", "^f01Font 03", "^f01Font 04", "^f01Font 05",
     "^f01Font 06", "^f01Font 07", "^f01Font 08", "^f01Font 09"}, .choiceCount = 10},
    {7, {0}, 0, "", 0, 0, 5, 275, 170, 110},
    {6, {0}, 0, "^f02Borders", 10, 278, 10, 278, 0, 0},
    {1, {0}, 0, "Top: %03ld", 110, 300, 10, 300, 90, 18, 0, 200},
    {1, {0}, 0, "Bot: %03ld", 110, 320, 10, 320, 90, 18, 0, 200},
    {1, {0}, 0, "Lft: %03ld", 110, 340, 10, 340, 90, 18, 0, 200},
    {1, {0}, 0, "Rgt: %03ld", 110, 360, 10, 360, 90, 18, 0, 200},
});
RE_VAR(0x00616808, DlgTemplate, g_textOptionsDlg);
RE_VAR_DATA(0x00616808, 0x30, DlgTemplate, g_textOptionsDlg,
            {0, 0, 115, 23, 370, 435, "^f02Text Appearance", 0, 28, g_textOptionsDlgItems});

// 004fe67c: text options dialog: alignment and scroll bar options, the three colours, alphaTo, font and margins.
void __cdecl FettText_EditOptions(FettText *obj)
{
    s32 f = obj->options;
    s32 c70r = obj->base.color & 0xff, c70g = (obj->base.color >> 8) & 0xff, c70b = (obj->base.color >> 16) & 0xff;
    s32 v330 = obj->alphaTo;
    s32 c4r = obj->linkColor & 0xff, c4g = (obj->linkColor >> 8) & 0xff, c4b = (obj->linkColor >> 16) & 0xff;
    s32 c8r = obj->hoverColor & 0xff, c8g = (obj->hoverColor >> 8) & 0xff, c8b = (obj->hoverColor >> 16) & 0xff;
    s32 vert = (f & 0x100) ? 2 : ((f & 0x200) != 0);
    s32 horiz = (f & 1) ? 2 : ((f & 2) != 0);
    s32 flag4 = (f & 4) != 0;
    s32 style = (f & 8) ? 1 : ((f & 0x10) ? 2 : 0);
    s32 flag20 = (f & 0x20) != 0;
    s32 v20c = obj->font, v1fc = obj->marginTop, v200 = obj->marginBottom, v204 = obj->marginLeft,
        v208 = obj->marginRight;
    g_textOptionsDlgItems[2].value = &c70r;
    g_textOptionsDlgItems[3].value = &c70g;
    g_textOptionsDlgItems[4].value = &c70b;
    g_textOptionsDlgItems[5].value = &v330;
    g_textOptionsDlgItems[8].value = &c4r;
    g_textOptionsDlgItems[9].value = &c4g;
    g_textOptionsDlgItems[10].value = &c4b;
    g_textOptionsDlgItems[13].value = &c8r;
    g_textOptionsDlgItems[14].value = &c8g;
    g_textOptionsDlgItems[15].value = &c8b;
    g_textOptionsDlgItems[17].value = &vert;
    g_textOptionsDlgItems[16].value = &horiz;
    g_textOptionsDlgItems[18].value = &flag4;
    g_textOptionsDlgItems[19].value = &style;
    g_textOptionsDlgItems[20].value = &flag20;
    g_textOptionsDlgItems[21].value = &v20c;
    g_textOptionsDlgItems[24].value = &v1fc;
    g_textOptionsDlgItems[25].value = &v200;
    g_textOptionsDlgItems[26].value = &v204;
    g_textOptionsDlgItems[27].value = &v208;
    if (RUN_DIALOG(&g_textOptionsDlg) != 0)
        return;
    obj->options &= ~3;
    if (horiz == 1)
        obj->options |= 2;
    else if (horiz == 2)
        obj->options |= 1;
    obj->options &= ~0x300;
    if (vert == 1)
        obj->options |= 0x200;
    else if (vert == 2)
        obj->options |= 0x100;
    if (flag4 != 0)
        obj->options |= 4;
    else
        obj->options &= ~4;
    if (flag20 != 0)
        obj->options |= 0x20;
    else
        obj->options &= ~0x20;
    obj->options &= ~0x18;
    if (style == 1)
        obj->options |= 8;
    else if (style == 2)
        obj->options |= 0x10;
    obj->base.color = RGB(c70r, c70g, c70b) | (s32)0xff000000;
    obj->linkColor = RGB(c4r, c4g, c4b) | (s32)0xff000000;
    obj->hoverColor = RGB(c8r, c8g, c8b) | (s32)0xff000000;
    obj->alphaTo = v330;
    obj->font = v20c;
    obj->marginTop = v1fc;
    obj->marginBottom = v200;
    obj->marginLeft = v204;
    obj->marginRight = v208;
}

RE_HOOK(0x004FE67C, FettText_EditOptions);

// 004fe5b6: button callback of the properties dialog: 5 link to view (mode taken from the dialog's mode cell),
// 6 options, 7 animation, 8 edit text (after copying the "flag" cell into option 0x80).
s32 __cdecl FettText_PropsButton(InsaneBitmap *surface, InsaneRect *rect, s32 which)
{
    switch (which) {
    case 5:
        FettObject_LinkToViewDialog_t(*g_textDlgItems[2].value, &TEXT_OBJ->base);
        break;
    case 6:
        FettText_EditOptions(TEXT_OBJ);
        break;
    case 7:
        FettText_EditRects(TEXT_OBJ);
        break;
    case 8:
        if (TEXT_FLAG != 0)
            TEXT_OBJ->options |= 0x80;
        else
            TEXT_OBJ->options &= ~0x80;
        FettText_EditText_e(TEXT_OBJ);
        break;
    }
    return 0;
}
RE_HOOK(0x004FE5B6, FettText_PropsButton);

RE_VAR(0x006154C8, DlgItem[25], g_textDlgItems);
RE_VAR_DATA(0x006154C8, 0x8fc, DlgItem[25], g_textDlgItems, {
    {4, {0}, 0, "^f01Pointer:", 5, 5, 5, 20, 140, 25,
     .choices = (const char *[]){"^f010: Standard", "^f011: Select", "^f012: Wait", "^f013: Custom 1", "^f014: Custom 2",
     "^f014: Custom 3", "^f014: Custom 4", "^f014: Custom 5"}, .choiceCount = 8},
    {4, {0}, 0, "^f01Hotspot:", 5, 50, 5, 65, 140, 25,
     .choices = (const char *[]){"^f01Box", "^f01Poly", "^f01None"}, .choiceCount = 3},
    {4, {0}, 0, "^f01Action:", 5, 95, 5, 110, 140, 25,
     .choices = (const char *[]){"^f01None", "^f01Link", "^f01Code", "^f01Link (Immediate)", "^f01Script (Immediate)"},
     .choiceCount = 5},
    {4, {0}, 0, "^f01Source Type:", 5, 140, 5, 155, 140, 25,
     .choices = (const char *[]){"^f01Imbedded", "^f01Database"}, .choiceCount = 2},
    {4, {0}, 0, "^f01Rollover:", 5, 185, 5, 200, 140, 25,
     .choices = (const char *[]){"^f01None", "^f01Hilite Text"}, .choiceCount = 2},
    {0, {0}, 0, "^f01Set Action...", 0, 0, 5, 225, 140, 25, 0, 1, .choices = (const char **)'s'},
    {0, {0}, 0, "^f01Appearance...", 0, 0, 5, 255, 140, 25, 0, 1, .choices = (const char **)'a'},
    {0, {0}, 0, "^f01Animation...", 0, 0, 5, 285, 140, 25, 0, 1, .choices = (const char **)'n'},
    {0, {0}, 0, "^f01Modify Text...", 0, 0, 5, 315, 140, 25, 0, 1, .choices = (const char **)'m'},
    {0, {0}, 0, "^f01Modify Links...", 0, 0, 5, 345, 140, 25, 0, 1, .choices = (const char **)'l'},
    {7, {0}, 0, "", 0, 0, 170, 5, 170, 235},
    {6, {0}, 0, "^f02Border", 175, 8, 175, 8, 0, 0},
    {4, {0}, 0, "^f01Style:", 175, 23, 175, 40, 140, 25,
     .choices = (const char *[]){"^f01Flat", "^f01Bevel Out", "^f01Bevel In", "^f01Push Button", "^f01Hilite Button"},
     .choiceCount = 5},
    {1, {0}, 0, "^f01Thickness: %ld  ", 175, 67, 175, 85, 140, 18, 0, 50},
    {1, {0}, 0, "^f01Spacing: %ld  ", 175, 112, 175, 130, 140, 18, 0, 50},
    {1, {0}, 0, "R: %03ld", 295, 160, 175, 160, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 295, 180, 175, 180, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 295, 200, 175, 200, 110, 18, 0, 255},
    {1, {0}, 0, "A: %03ld", 295, 220, 175, 220, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 170, 245, 170, 110},
    {6, {0}, 0, "^f02Background", 175, 248, 175, 248, 0, 0},
    {1, {0}, 0, "R: %03ld", 295, 270, 175, 270, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 295, 290, 175, 290, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 295, 310, 175, 310, 110, 18, 0, 255},
    {1, {0}, 0, "A: %03ld", 295, 330, 175, 330, 110, 18, 0, 255},
});
RE_VAR(0x00615DC8, DlgTemplate, g_textDlg);
RE_VAR_DATA(0x00615DC8, 0x30, DlgTemplate, g_textDlg,
            {0, 0, 142, 30, 355, 420, "^f02Text Properties", 0, 25, g_textDlgItems});

// 004fe135: TEXT properties: cursor, mode (flags 8 / 0x10 / 0x20), alignment (flags 1 / 2), the options 0x80 (kept in
// a global that the dialog edits) and 0x400, flag bits 9..11, width, gap and colour of the frame, colour of the shade.
void __cdecl FettText_EditProperties(FettText *obj)
{
    TEXT_OBJ = obj;
    g_textDlg.callback = (void *)RE_CODE(0x004FE5B6);
    TEXT_FLAG = (obj->options & 0x80) != 0;
    s32 v94 = obj->base.cursor;
    s32 mode;
    if ((obj->base.flags & 8) && (obj->base.flags & 0x20))
        mode = 3;
    else if ((obj->base.flags & 0x10) && (obj->base.flags & 0x20))
        mode = 4;
    else
        mode = (obj->base.flags & 8) ? 1 : ((obj->base.flags & 0x10) ? 2 : 0);
    s32 align = (obj->base.flags & 1) ? 2 : ((obj->base.flags & 2) != 0);
    s32 f400 = (obj->options & 0x400) != 0;
    s32 bits = (obj->base.flags & 0xe00) >> 9;
    s32 v64 = obj->base.borderWidth, v68 = obj->base.borderGap;
    s32 c6r = obj->base.borderColor & 0xff, c6g = (obj->base.borderColor >> 8) & 0xff, c6b = (obj->base.borderColor >> 16) & 0xff,
        c6a = ((u32)obj->base.borderColor >> 24) & 0xff;
    s32 c4r = obj->base.backColor & 0xff, c4g = (obj->base.backColor >> 8) & 0xff, c4b = (obj->base.backColor >> 16) & 0xff,
        c4a = ((u32)obj->base.backColor >> 24) & 0xff;
    g_textDlgItems[0].value = &v94;
    g_textDlgItems[2].value = &mode;
    g_textDlgItems[1].value = &align;
    g_textDlgItems[4].value = &f400;
    g_textDlgItems[12].value = &bits;
    g_textDlgItems[13].value = &v64;
    g_textDlgItems[14].value = &v68;
    g_textDlgItems[15].value = &c6r;
    g_textDlgItems[16].value = &c6g;
    g_textDlgItems[17].value = &c6b;
    g_textDlgItems[18].value = &c6a;
    g_textDlgItems[21].value = &c4r;
    g_textDlgItems[22].value = &c4g;
    g_textDlgItems[23].value = &c4b;
    g_textDlgItems[24].value = &c4a;
    g_textDlgItems[3].value = &TEXT_FLAG;
    if (RUN_DIALOG(&g_textDlg) != 0)
        return;
    obj->base.cursor = v94;
    obj->options &= ~0x400;
    if (f400 == 1)
        obj->options |= 0x400;
    obj->base.flags &= ~0x18;
    if (mode == 1)
        obj->base.flags |= 8;
    else if (mode == 2)
        obj->base.flags |= 0x10;
    else if (mode == 3)
        obj->base.flags |= 0x28;
    else if (mode == 4)
        obj->base.flags |= 0x30;
    obj->base.flags &= ~3;
    if (align == 1)
        obj->base.flags |= 2;
    else if (align == 2)
        obj->base.flags |= 1;
    obj->base.flags &= ~0xe00;
    obj->base.flags |= (bits << 9) & 0xe00;
    if (TEXT_FLAG != 0)
        obj->options |= 0x80;
    else
        obj->options &= ~0x80;
    obj->base.borderWidth = v64;
    obj->base.borderGap = v68;
    obj->base.borderColor = RGB(c6r, c6g, c6b) | ((c6a & 0xff) << 24);
    obj->base.backColor = RGB(c4r, c4g, c4b) | ((c4a & 0xff) << 24);
    FettText_Refresh_e(obj, 1);
}
RE_HOOK(0x004FE135, FettText_EditProperties);
