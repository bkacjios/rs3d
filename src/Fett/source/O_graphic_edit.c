// Fett/source/O_graphic_edit.c: GRAPHIC class editor slots: EditText (flip / rotate menu), ResizeQuery (crop rectangle
// drag) and EditProperties (static template run through GUI slot +0x98). Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"
#include "Libs/insane/source/window/dialog.h"
#include "O_graphic.h"
RE_VAR(0x006A5E48, FettObject *, g_dlgObj);
RE_VAR(0x0070864C, void* *, g_inputSvc_m);

#define g_guiSvc_ge RE_VIEW(void* *, g_fettGui)

RE_FUNC(0x004FF910, void, __cdecl, FettGraphic_Refresh_ge, (FettObject *obj, s32 force));

RE_VAR(0x00618A30, const char *[5], g_graphicMenuTexts);
RE_VAR_DATA(0x00618A30, 0x14, const char *[5], g_graphicMenuTexts,
{
    "^f01Mirror Object Horizontally",
    "^f01Mirror Object Vertically",
    "^f01Rotate Object 90 deg CW",
    "^f01Rotate Object 90 deg CCW",
    "CANCEL",
});

// 0050037a: "Manipulate Graphic" menu. The graphic keeps its crop rectangle and the size of the
// whole picture (imageWidth, imageHeight); the options (0x8 / 0x10 / 0x20) say how the picture is mirrored.
// Entries: 0 toggles 0x8, 1 toggles 0x8 and 0x20, 2 / 3 toggle the 0x10 / 0x20 pair and rotate the crop rectangle
// (swap width / height, x / y and the picture size, then mirror x resp. y). The texts are g_graphicMenuTexts.
void __cdecl FettGraphic_EditText(FettObject *obj)
{
    FettGraphic *self = (FettGraphic *)obj;
    if (self->frames == 0)
        return;
    s32 choice = ((s32(__cdecl *)(void *, const char *, s32, const char **, const s32 *))g_guiSvc_ge[0x7c / 4])(
        0, "^f02Manipulate Graphic", 5, g_graphicMenuTexts, 0);
    switch (choice) {
    case 0:
        self->options ^= 0x8;
        break;
    case 1:
        self->options ^= 0x8;
        self->options ^= 0x20;
        break;
    case 2: {
        if ((self->options & 0x10) != 0)
            self->options ^= 0x20;
        self->options ^= 0x10;
        s32 t = self->crop.w;
        self->crop.w = self->crop.h;
        self->crop.h = t;
        t = self->crop.x;
        self->crop.x = self->crop.y;
        self->crop.y = t;
        t = self->imageWidth;
        self->imageWidth = self->imageHeight;
        self->imageHeight = t;
        self->crop.x = self->imageWidth - self->crop.x - self->crop.w;
        break;
    }
    case 3: {
        if ((self->options & 0x10) == 0)
            self->options ^= 0x20;
        self->options ^= 0x10;
        s32 t = self->crop.w;
        self->crop.w = self->crop.h;
        self->crop.h = t;
        t = self->crop.x;
        self->crop.x = self->crop.y;
        self->crop.y = t;
        t = self->imageWidth;
        self->imageWidth = self->imageHeight;
        self->imageHeight = t;
        self->crop.y = self->imageHeight - self->crop.y - self->crop.h;
        break;
    }
    default:
        return;
    }
    FettGraphic_Refresh_ge(obj, 1);
}
RE_HOOK(0x0050037A, FettGraphic_EditText);

// Drag state shared between the calls of one resize drag (set up by the call with c != 0).
#define rs_mouseX RE_GLOBAL(0x006729C0, s32)    // current mouse position
#define rs_startX RE_GLOBAL(0x006729C4, s32)    // mouse position at the start of the drag
#define rs_crop(i) RE_ARRAY(0x006729D0, s32)[i]   // crop rectangle at the start (x, y, w, h)
#define rs_startY RE_GLOBAL(0x006729E0, s32)
#define rs_mouseY RE_GLOBAL(0x006A5E50, s32)
#define rs_rect(i) RE_ARRAY(0x006A5CA8, s32)[i]   // on screen rectangle at the start (x, y, w, h)

// 005011b9: resizing the shown part of the picture by dragging a handle (1 left top, 2 right top, 3 right bottom,
// 4 left bottom). The mouse motion is scaled from screen to picture pixels, clamped to the picture
// and written to the crop rectangle; *dx / *dy are corrected to the clamped motion. c != 0 starts a drag.
// Holding key 0x166 (or an unsupported handle) restores the crop rectangle.
s32 __cdecl FettGraphic_ResizeQuery(FettObject *obj, s32 handle, s32 *dx, s32 *dy, s32 a, s32 b, s32 c)
{
    FettGraphic *self = (FettGraphic *)obj;
    rs_mouseX = *dx;
    rs_mouseY = *dy;
    if (c != 0) {
        for (s32 i = 0; i < 4; i++) {
            rs_crop(i) = (&self->crop.x)[i];
            rs_rect(i) = (&obj->rect.x)[i];
        }
        rs_startX = rs_mouseX;
        rs_startY = rs_mouseY;
        return 0;
    }
    if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x166) == 0 && self->frames != 0 && handle >= 1 &&
        handle <= 4) {
        s32 limW = self->imageWidth, limH = self->imageHeight;
        s32 vx0 = (rs_mouseX - rs_startX) * rs_crop(2) / rs_rect(2);
        s32 vy0 = (rs_mouseY - rs_startY) * rs_crop(3) / rs_rect(3);
        s32 vx = vx0, vy = vy0;
        s32 cx = rs_crop(0), cy = rs_crop(1), cw = rs_crop(2), ch = rs_crop(3);
        switch (handle) {
        case 1:
            if (cx + vx < 0)
                vx = -cx;
            if (cw - vx < 1)
                vx = cw - 1;
            if (cy + vy < 0)
                vy = -cy;
            if (ch - vy < 1)
                vy = ch - 1;
            self->crop.x = cx + vx;
            self->crop.y = cy + vy;
            self->crop.w = cw - vx;
            self->crop.h = ch - vy;
            break;
        case 2:
            if (cx + cw + vx > limW)
                vx = limW - cx - cw;
            if (cw + vx < 1)
                vx = -cw + 1;
            if (cy + vy < 0)
                vy = -cy;
            if (ch - vy < 1)
                vy = ch - 1;
            self->crop.w = cw + vx;
            self->crop.y = cy + vy;
            self->crop.h = ch - vy;
            break;
        case 3:
            if (cx + cw + vx > limW)
                vx = limW - cx - cw;
            if (cw + vx < 1)
                vx = -cw + 1;
            if (cy + ch + vy > limH)
                vy = limH - cy - ch;
            if (ch + vy < 1)
                vy = -ch + 1;
            self->crop.w = cw + vx;
            self->crop.h = ch + vy;
            break;
        case 4:
            if (cx + vx < 0)
                vx = -cx;
            if (cw - vx < 1)
                vx = cw - 1;
            if (cy + ch + vy > limH)
                vy = limH - cy - ch;
            if (ch + vy < 1)
                vy = -ch + 1;
            self->crop.x = cx + vx;
            self->crop.w = cw - vx;
            self->crop.h = ch + vy;
            break;
        }
        if (vx != vx0)
            *dx = rs_rect(2) * vx / cw + rs_startX;
        if (vy != vy0)
            *dy = rs_rect(3) * vy / ch + rs_startY;
    } else {
        for (s32 i = 0; i < 4; i++)
            (&self->crop.x)[i] = rs_crop(i);
    }
    return 0;
}
RE_HOOK(0x005011B9, FettGraphic_ResizeQuery);

RE_VAR(0x00617858, DlgItem[25], g_graphicDlgItems);
RE_VAR_DATA(0x00617858, 0x8fc, DlgItem[25], g_graphicDlgItems, {
    {4, {0}, 0, "^f01Pointer:", 5, 5, 5, 20, 140, 25,
     .choices = (const char *[]){"^f010: Standard", "^f011: Select", "^f012: Wait", "^f013: Custom 1", "^f014: Custom 2",
     "^f014: Custom 3", "^f014: Custom 4", "^f014: Custom 5"}, .choiceCount = 8},
    {4, {0}, 0, "^f01Hotspot:", 5, 50, 5, 65, 140, 25,
     .choices = (const char *[]){"^f01Box", "^f01Poly", "^f01None"}, .choiceCount = 3},
    {4, {0}, 0, "^f01Rollover:", 5, 95, 5, 110, 140, 25,
     .choices = (const char *[]){"^f01None", "^f01AltImage", "^f01Brighten", "^f01Animate"}, .choiceCount = 4},
    {4, {0}, 0, "^f01Activation:", 5, 140, 5, 155, 140, 25,
     .choices = (const char *[]){"^f01None", "^f01AltImage", "^f01Brighten", "^f01Animate"}, .choiceCount = 4},
    {4, {0}, 0, "^f01Action:", 5, 185, 5, 200, 140, 25,
     .choices = (const char *[]){"^f01None", "^f01Link", "^f01Script", "^f01Link (Immediate)", "^f01Script (Immediate)"},
     .choiceCount = 5},
    {0, {0}, 0, "^f01Set Action...", 0, 0, 5, 245, 140, 25, 0, 1, .choices = (const char **)'s'},
    {0, {0}, 0, "^f01Appearance...", 0, 0, 5, 275, 140, 25, 0, 1, .choices = (const char **)'a'},
    {0, {0}, 0, "^f01Animation...", 0, 0, 5, 305, 140, 25, 0, 1, .choices = (const char **)'n'},
    {0, {0}, 0, "^f01Import Image...", 0, 0, 5, 335, 140, 25, 0, 1, .choices = (const char **)'i'},
    {0, {0}, 0, "^f01Modify Image...", 0, 0, 5, 365, 140, 25, 0, 1, .choices = (const char **)'m'},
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
RE_VAR(0x00618158, DlgTemplate, g_graphicDlg);
RE_VAR_DATA(0x00618158, 0x30, DlgTemplate, g_graphicDlg,
            {0, 0, 142, 18, 355, 445, "^f02Graphic Properties", 0, 25, g_graphicDlgItems});

// 005005f6: GRAPHIC properties dialog (static template 0x618158). The callback (0x500b64, still the original) opens the
// file / link / text dialogs. Edits the cursor, the anchor mode (flags bits 3 / 4 / 5), the origin side (bits 0 / 1),
// two modes in the options, the shade mode (flags bits 9..11), the border and its colour and the shade colour.
void __cdecl FettGraphic_EditProperties(FettObject *obj)
{
    FettGraphic *self = (FettGraphic *)obj;
    g_dlgObj = obj;
    g_graphicDlg.callback = (void *)RE_CODE(0x00500B64);
    u32 f98 = obj->flags, fb34 = self->options;
    s32 v94 = obj->cursor;
    s32 anchor;
    if ((f98 & 8) && (f98 & 0x20))
        anchor = 3;
    else if ((f98 & 0x10) && (f98 & 0x20))
        anchor = 4;
    else if (f98 & 8)
        anchor = 1;
    else
        anchor = (f98 & 0x10) ? 2 : 0;
    s32 side = (f98 & 1) ? 2 : ((f98 & 2) ? 1 : 0);
    s32 modeA = (fb34 & 0x80) ? 1 : ((fb34 & 0x100) ? 2 : ((fb34 & 0x8000) ? 3 : 0));
    s32 modeB = (fb34 & 0x400) ? 1 : ((fb34 & 0x800) ? 2 : ((fb34 & 0x10000) ? 3 : 0));
    s32 shade = (f98 & 0xe00) >> 9;
    s32 v64 = obj->borderWidth, v68 = obj->borderGap;
    u32 c6c = obj->borderColor, c74 = obj->backColor;
    s32 r6c = c6c & 0xff, g6c = (c6c >> 8) & 0xff, b6c = (c6c >> 16) & 0xff, a6c = (c6c >> 24) & 0xff;
    s32 r74 = c74 & 0xff, g74 = (c74 >> 8) & 0xff, b74 = (c74 >> 16) & 0xff, a74 = (c74 >> 24) & 0xff;
    g_graphicDlgItems[0].value = &v94;
    g_graphicDlgItems[1].value = &side;
    g_graphicDlgItems[2].value = &modeA;
    g_graphicDlgItems[4].value = &anchor;
    g_graphicDlgItems[3].value = &modeB;
    g_graphicDlgItems[12].value = &shade;
    g_graphicDlgItems[13].value = &v64;
    g_graphicDlgItems[14].value = &v68;
    g_graphicDlgItems[15].value = &r6c;
    g_graphicDlgItems[16].value = &g6c;
    g_graphicDlgItems[17].value = &b6c;
    g_graphicDlgItems[18].value = &a6c;
    g_graphicDlgItems[21].value = &r74;
    g_graphicDlgItems[22].value = &g74;
    g_graphicDlgItems[23].value = &b74;
    g_graphicDlgItems[24].value = &a74;
    if (((s32(__cdecl *)(void *, void *))g_guiSvc_ge[0x98 / 4])(0, &g_graphicDlg) != 0)
        return;
    obj->cursor = v94;
    obj->flags &= ~0x18;
    if (anchor == 1)
        obj->flags |= 0x8;
    else if (anchor == 2)
        obj->flags |= 0x10;
    else if (anchor == 3)
        obj->flags |= 0x28;
    else if (anchor == 4)
        obj->flags |= 0x30;
    obj->flags &= ~3;
    if (side == 1)
        obj->flags |= 2;
    else if (side == 2)
        obj->flags |= 1;
    self->options &= 0xffff7e7f;
    if (modeA == 1)
        self->options |= 0x80;
    if (modeA == 2)
        self->options |= 0x100;
    if (modeA == 3)
        self->options |= 0x8000;
    self->options &= 0xfffef3ff;
    if (modeB == 1)
        self->options |= 0x400;
    if (modeB == 2)
        self->options |= 0x800;
    if (modeB == 3)
        self->options |= 0x10000;
    obj->flags &= ~0xe00;
    obj->flags |= (shade << 9) & 0xe00;
    obj->borderWidth = v64;
    obj->borderGap = v68;
    obj->borderColor = (r6c & 0xff) | ((g6c & 0xff) << 8) | ((b6c & 0xff) << 16) | ((a6c & 0xff) << 24);
    obj->backColor = (r74 & 0xff) | ((g74 & 0xff) << 8) | ((b74 & 0xff) << 16) | ((a74 & 0xff) << 24);
}
RE_HOOK(0x005005F6, FettGraphic_EditProperties);
