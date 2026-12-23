// Fett/source/O_graphic_dlg.c: GRAPHIC properties dialog callback (0x500b64) and its two sub dialogs (stretch / flip
// modes 0x500bfa, timing and margins 0x500f67). Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"
#include "Libs/insane/source/window/dialog.h"
#include "O_graphic.h"

#define g_guiSvc_gd RE_VIEW(void* *, g_fettGui)
RE_VAR(0x006A5E48, FettObject *, g_dlgObj);
RE_VAR_DEF(0x006A5E48, 0x4, FettObject *, g_dlgObj);
RE_VAR(0x00617858, DlgItem[25], g_graphicDlgItems);

RE_FUNC(0x004FF910, void, __cdecl, FettGraphic_Refresh_gd, (FettObject *obj, s32 force));
RE_FUNC(0x004EF27A, void, __cdecl, FettObject_LinkToViewDialog_gd, (s32 mode, FettObject *obj));
RE_FUNC(0x00501111, void, __cdecl, FettGraphic_ChooseFileDialog_gd, (FettObject *obj));
RE_FUNC(0x0050037A, void, __cdecl, FettGraphic_EditText_gd, (FettObject *obj));

RE_VAR(0x00618188, DlgItem[6], g_graphicLookDlgItems);
RE_VAR_DATA(0x00618188, 0x228, DlgItem[6], g_graphicLookDlgItems, {
    {4, {0}, 0, "^f01Transparency:", 5, 5, 5, 20, 140, 25,
     .choices = (const char *[]){"^f01None", "^f01Simple", "^f01Imbedded straight", "^f01Premultiplied on black",
     "^f01Premultiplied on white"}, .choiceCount = 5},
    {4, {0}, 0, "^f01Scaling:", 5, 50, 5, 65, 140, 25,
     .choices = (const char *[]){"^f01None", "^f01Integer (Fast)", "^f01Smooth (Slow)"}, .choiceCount = 3},
    {1, {0}, 0, "^f01Opacity: %ld  ", 5, 95, 5, 110, 140, 20, 0, 255},
    {1, {0}, 0, "^f01Transparent Color: %ld  ", 185, 5, 185, 20, 140, 20, 0, 255},
    {1, {0}, 0, "^f01Briteness: %ld  ", 185, 50, 185, 65, 140, 20, -100, 100},
    {1, {0}, 0, "^f01Contrast: %ld  ", 185, 95, 185, 110, 140, 20, -100, 100},
});
RE_VAR(0x006183B0, DlgTemplate, g_graphicLookDlg);
RE_VAR_DATA(0x006183B0, 0x30, DlgTemplate, g_graphicLookDlg,
            {0, 0, 137, 140, 365, 200, "^f02Appearance Properties", 0, 6, g_graphicLookDlgItems});

// 00500bfa: "stretch" dialog (template 0x6183b0): A (0..4) picks the tiling bits 0x1000 / 0x2000 / 0x4000 of the options (or
// bit 4), B the crop mode (0 = whole picture: the crop rectangle is limited to the picture, 1 / 2 = bit 0).
void __cdecl FettGraphic_StretchDialog(FettObject *obj)
{
    FettGraphic *self = (FettGraphic *)obj;
    u32 f = self->options;
    s32 a;
    if ((f & 0x1000) && (f & 0x2000) && (f & 0x4000))
        a = 4;
    else if ((f & 0x1000) && (f & 0x2000))
        a = 3;
    else if (f & 0x1000)
        a = 2;
    else
        a = (f & 4) != 0;
    s32 v18 = self->transparentIndex;
    s32 v14 = self->paletteLevelA;
    s32 v8 = self->paletteLevelB;
    s32 vc = self->alphaTo;
    s32 b;
    if (self->frames != 0 && self->crop.w == obj->rect.w && self->crop.h == obj->rect.h)
        b = 0;
    else
        b = (self->options & 1) ? 1 : 2;
    g_graphicLookDlgItems[0].value = &a;
    g_graphicLookDlgItems[3].value = &v18;
    g_graphicLookDlgItems[4].value = &v14;
    g_graphicLookDlgItems[5].value = &v8;
    g_graphicLookDlgItems[1].value = &b;
    g_graphicLookDlgItems[2].value = &vc;
    if (((s32(__cdecl *)(void *, void *))g_guiSvc_gd[0x98 / 4])(0, &g_graphicLookDlg) != 0)
        return;
    self->options &= 0xffff8ffb;
    switch (a) {
    case 1:
        self->options |= 0x4;
        break;
    case 2:
        self->options |= 0x1000;
        break;
    case 3:
        self->options |= 0x3000;
        break;
    case 4:
        self->options |= 0x7000;
        break;
    }
    self->transparentIndex = v18;
    self->paletteLevelA = v14;
    self->paletteLevelB = v8;
    self->alphaTo = vc;
    if (b == 0 && self->frames != 0) {
        self->crop.w = obj->rect.w;
        self->crop.h = obj->rect.h;
        if (self->crop.x + self->crop.w > self->imageWidth) {
            self->crop.w = self->imageWidth - self->crop.x;
            obj->rect.w = self->crop.w;
        }
        if (self->crop.y + self->crop.h > self->imageHeight) {
            self->crop.h = self->imageHeight - self->crop.y;
            obj->rect.h = self->crop.h;
        }
    } else if (b == 1) {
        self->options |= 1;
    } else {
        self->options &= ~1;
    }
    FettGraphic_Refresh_gd(obj, 1);
}
RE_HOOK(0x00500BFA, FettGraphic_StretchDialog);

RE_VAR(0x006183E0, DlgItem[17], g_graphicAnimDlgItems);
RE_VAR_DATA(0x006183E0, 0x61c, DlgItem[17], g_graphicAnimDlgItems, {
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
    {4, {0}, 0, "^f01Pageflip Mode", 374, 10, 374, 28, 140, 20,
     .choices = (const char *[]){"^f01None", "^f01Forward", "^f01Backward", "^f01Pong", "^f01Random"}, .choiceCount = 5},
    {1, {0}, 0, "^f01Frame Rate (fps): %ld  ", 374, 55, 374, 73, 140, 20, 0, 30},
    {7, {0}, 0, 0, 0, 0, 364, 5, 160, 200, 0, 1},
    {1, {0}, 0, "^f01End Hold (frm): %ld  ", 374, 115, 374, 133, 140, 20, 0, 100},
    {1, {0}, 0, "^f01Start Hold (frm): %ld  ", 374, 160, 374, 178, 140, 20, 0, 100},
});
RE_VAR(0x00618A00, DlgTemplate, g_graphicAnimDlg);
RE_VAR_DATA(0x00618A00, 0x30, DlgTemplate, g_graphicAnimDlg,
            {0, 0, 50, 100, 540, 280, "^f02Graphic Animation Properties", 0, 17, g_graphicAnimDlgItems});

// 00500f67: timing dialog (template 0x618a00): the four animation values of the object and the eight
// numbers animMode .. alphaTo.
void __cdecl FettGraphic_TimingDialog(FettObject *obj)
{
    FettGraphic *self = (FettGraphic *)obj;
    s32 l24 = obj->animStart, l10 = obj->animLength, l20 = obj->animEaseOut, lc = obj->animEaseIn;
    s32 l4 = self->slideX, l8 = self->slideY, l1c = self->alphaFrom, l30 = self->alphaTo;
    s32 l2c = self->animMode, l14 = self->framesPerSecond, l34 = self->holdEnd, l28 = self->holdStart;
    g_graphicAnimDlgItems[0].value = &l24;
    g_graphicAnimDlgItems[1].value = &l10;
    g_graphicAnimDlgItems[7].value = &lc;
    g_graphicAnimDlgItems[6].value = &l20;
    g_graphicAnimDlgItems[9].value = &l4;
    g_graphicAnimDlgItems[10].value = &l8;
    g_graphicAnimDlgItems[3].value = &l1c;
    g_graphicAnimDlgItems[4].value = &l30;
    g_graphicAnimDlgItems[12].value = &l2c;
    g_graphicAnimDlgItems[13].value = &l14;
    g_graphicAnimDlgItems[15].value = &l34;
    g_graphicAnimDlgItems[16].value = &l28;
    if (((s32(__cdecl *)(void *, void *))g_guiSvc_gd[0x98 / 4])(0, &g_graphicAnimDlg) != 0)
        return;
    obj->animStart = l24;
    obj->animLength = l10;
    obj->animEaseIn = lc;
    obj->animEaseOut = l20;
    self->animMode = l2c;
    self->framesPerSecond = l14;
    self->holdEnd = l34;
    self->holdStart = l28;
    self->slideX = l4;
    self->slideY = l8;
    self->alphaFrom = l1c;
    self->alphaTo = l30;
}
RE_HOOK(0x00500F67, FettGraphic_TimingDialog);

// 00500b64: button callback of the GRAPHIC properties dialog; id 5 link to view, 6 stretch, 7 timing, 8 choose file,
// 9 manipulate. Returns 0.
s32 __cdecl FettGraphic_PropsCallback(InsaneBitmap *surface, InsaneRect *rect, s32 id)
{
    switch (id) {
    case 5:
        FettObject_LinkToViewDialog_gd(*g_graphicDlgItems[4].value, g_dlgObj);
        break;
    case 6:
        FettGraphic_StretchDialog(g_dlgObj);
        break;
    case 7:
        FettGraphic_TimingDialog(g_dlgObj);
        break;
    case 8:
        FettGraphic_ChooseFileDialog_gd(g_dlgObj);
        break;
    case 9:
        FettGraphic_EditText_gd(g_dlgObj);
        break;
    }
    return 0;
}
RE_HOOK(0x00500B64, FettGraphic_PropsCallback);
