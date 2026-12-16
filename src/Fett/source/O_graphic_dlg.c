// Fett/source/O_graphic_dlg.c: GRAPHIC properties dialog callback (0x500b64) and its two sub dialogs (stretch / flip
// modes 0x500bfa, timing and margins 0x500f67). Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"

#define g_guiSvc_gd RE_GLOBAL(0x00708640, void **)
#define PATCH(addr, var) (RE_AT(addr, s32 *) = &(var))
#define g_dlgObj RE_GLOBAL(0x006A5E48, FettObject *)

RE_FUNC(0x004FF910, void, __cdecl, FettGraphic_Refresh_gd, (FettObject *obj, s32 force));
RE_FUNC(0x004EF27A, void, __cdecl, FettObject_LinkToViewDialog_gd, (s32 mode, FettObject *obj));
RE_FUNC(0x00501111, void, __cdecl, FettGraphic_ChooseFileDialog_gd, (FettObject *obj));
RE_FUNC(0x0050037A, void, __cdecl, FettGraphic_EditText_gd, (FettObject *obj));

// 00500bfa: "stretch" dialog (template 0x6183b0): A (0..4) picks the tiling bits 0x1000 / 0x2000 / 0x4000 of +0xb34 (or
// bit 4), B the crop mode (0 = whole picture: the crop rectangle at +0x1e8 is limited to the picture, 1 / 2 = bit 0).
void __cdecl FettGraphic_StretchDialog(FettObject *obj)
{
    u32 f = FIELD(obj, 0xb34);
    s32 a;
    if ((f & 0x1000) && (f & 0x2000) && (f & 0x4000))
        a = 4;
    else if ((f & 0x1000) && (f & 0x2000))
        a = 3;
    else if (f & 0x1000)
        a = 2;
    else
        a = (f & 4) != 0;
    s32 v18 = FIELD(obj, 0xb30);
    s32 v14 = FIELD(obj, 0xb28);
    s32 v8 = FIELD(obj, 0xb2c);
    s32 vc = FIELD(obj, 0xb24);
    s32 b;
    if (FIELD(obj, 0x1e0) != 0 && FIELD(obj, 0x1f0) == FIELD(obj, 0x3c) && FIELD(obj, 0x1f4) == FIELD(obj, 0x40))
        b = 0;
    else
        b = (FIELD(obj, 0xb34) & 1) ? 1 : 2;
    PATCH(RE_ADDR(0x0061818C), a);
    PATCH(RE_ADDR(0x006182A0), v18);
    PATCH(RE_ADDR(0x006182FC), v14);
    PATCH(RE_ADDR(0x00618358), v8);
    PATCH(RE_ADDR(0x006181E8), b);
    PATCH(RE_ADDR(0x00618244), vc);
    if (((s32(__cdecl *)(s32, void *))g_guiSvc_gd[0x98 / 4])(0, (void *)RE_ADDR(0x006183B0)) != 0)
        return;
    FIELD(obj, 0xb34) &= 0xffff8ffb;
    switch (a) {
    case 1:
        FIELD(obj, 0xb34) |= 0x4;
        break;
    case 2:
        FIELD(obj, 0xb34) |= 0x1000;
        break;
    case 3:
        FIELD(obj, 0xb34) |= 0x3000;
        break;
    case 4:
        FIELD(obj, 0xb34) |= 0x7000;
        break;
    }
    FIELD(obj, 0xb30) = v18;
    FIELD(obj, 0xb28) = v14;
    FIELD(obj, 0xb2c) = v8;
    FIELD(obj, 0xb24) = vc;
    if (b == 0 && FIELD(obj, 0x1e0) != 0) {
        FIELD(obj, 0x1f0) = FIELD(obj, 0x3c);
        FIELD(obj, 0x1f4) = FIELD(obj, 0x40);
        if (FIELD(obj, 0x1e8) + FIELD(obj, 0x1f0) > FIELD(obj, 0x1f8)) {
            FIELD(obj, 0x1f0) = FIELD(obj, 0x1f8) - FIELD(obj, 0x1e8);
            FIELD(obj, 0x3c) = FIELD(obj, 0x1f0);
        }
        if (FIELD(obj, 0x1ec) + FIELD(obj, 0x1f4) > FIELD(obj, 0x1fc)) {
            FIELD(obj, 0x1f4) = FIELD(obj, 0x1fc) - FIELD(obj, 0x1ec);
            FIELD(obj, 0x40) = FIELD(obj, 0x1f4);
        }
    } else if (b == 1) {
        FIELD(obj, 0xb34) |= 1;
    } else {
        FIELD(obj, 0xb34) &= ~1;
    }
    FettGraphic_Refresh_gd(obj, 1);
}
RE_HOOK(0x00500BFA, FettGraphic_StretchDialog);

// 00500f67: timing dialog (template 0x618a00): the animation values +0x78 / +0x7c / +0x80 / +0x84 and the twelve
// numbers at +0xb08..+0xb24.
void __cdecl FettGraphic_TimingDialog(FettObject *obj)
{
    s32 l24 = FIELD(obj, 0x78), l10 = FIELD(obj, 0x7c), l20 = FIELD(obj, 0x84), lc = FIELD(obj, 0x80);
    s32 l4 = FIELD(obj, 0xb18), l8 = FIELD(obj, 0xb1c), l1c = FIELD(obj, 0xb20), l30 = FIELD(obj, 0xb24);
    s32 l2c = FIELD(obj, 0xb08), l14 = FIELD(obj, 0xb0c), l34 = FIELD(obj, 0xb10), l28 = FIELD(obj, 0xb14);
    PATCH(RE_ADDR(0x006183E4), l24);
    PATCH(RE_ADDR(0x00618440), l10);
    PATCH(RE_ADDR(0x00618668), lc);
    PATCH(RE_ADDR(0x0061860C), l20);
    PATCH(RE_ADDR(0x00618720), l4);
    PATCH(RE_ADDR(0x0061877C), l8);
    PATCH(RE_ADDR(0x006184F8), l1c);
    PATCH(RE_ADDR(0x00618554), l30);
    PATCH(RE_ADDR(0x00618834), l2c);
    PATCH(RE_ADDR(0x00618890), l14);
    PATCH(RE_ADDR(0x00618948), l34);
    PATCH(RE_ADDR(0x006189A4), l28);
    if (((s32(__cdecl *)(s32, void *))g_guiSvc_gd[0x98 / 4])(0, (void *)RE_ADDR(0x00618A00)) != 0)
        return;
    FIELD(obj, 0x78) = l24;
    FIELD(obj, 0x7c) = l10;
    FIELD(obj, 0x80) = lc;
    FIELD(obj, 0x84) = l20;
    FIELD(obj, 0xb08) = l2c;
    FIELD(obj, 0xb0c) = l14;
    FIELD(obj, 0xb10) = l34;
    FIELD(obj, 0xb14) = l28;
    FIELD(obj, 0xb18) = l4;
    FIELD(obj, 0xb1c) = l8;
    FIELD(obj, 0xb20) = l1c;
    FIELD(obj, 0xb24) = l30;
}
RE_HOOK(0x00500F67, FettGraphic_TimingDialog);

// 00500b64: button callback of the GRAPHIC properties dialog; id 5 link to view, 6 stretch, 7 timing, 8 choose file,
// 9 manipulate. Returns 0.
s32 __cdecl FettGraphic_PropsCallback(s32 a, s32 b, s32 id)
{
    switch (id) {
    case 5:
        FettObject_LinkToViewDialog_gd(**(s32 **)RE_ADDR(0x006179CC), g_dlgObj);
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
