// Fett/source/O_radio_edit.c: RADIO class properties dialog (static template run through GUI slot +0x98 with
// patched value cells) and its text button callback. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"
#include "Libs/insane/source/window/dialog.h"
#include "O_map.h"
#include "O_radio.h"

RE_FUNC(0x004FA28A, void, __cdecl, FettRadio_Refresh_e, (FettObject *obj, s32 force));
#define g_guiSvc_r2 RE_VIEW(void* *, g_fettGui)
RE_VAR(0x0066EDD4, FettObject *, RADIO_OBJ);
RE_VAR_DEF(0x0066EDD4, 0x4, FettObject *, RADIO_OBJ);

// 004fac9b: button callback of the dialog: 3 edits the onText, 4 offText.
s32 __cdecl FettRadio_PropsButton(InsaneBitmap *surface, InsaneRect *rect, s32 which)
{
    if (which == 3)
        ((void(__cdecl *)(void *, const char *, s32, char *, char *))g_guiSvc_r2[0x84 / 4])(
            0, STR(RE_ADDR(0x00614550)), 0x13, ((FettRadio *)RADIO_OBJ)->onText, ((FettRadio *)RADIO_OBJ)->onText);
    else if (which == 4)
        ((void(__cdecl *)(void *, const char *, s32, char *, char *))g_guiSvc_r2[0x84 / 4])(
            0, STR(RE_ADDR(0x00614568)), 0x13, ((FettRadio *)RADIO_OBJ)->offText, ((FettRadio *)RADIO_OBJ)->offText);
    return 0;
}
RE_HOOK(0x004FAC9B, FettRadio_PropsButton);

RE_VAR(0x006136D0, DlgItem[25], g_radioDlgItems);
RE_VAR_DATA(0x006136D0, 0x8fc, DlgItem[25], g_radioDlgItems, {
    {4, {0}, 0, "^f01Pointer:", 5, 5, 5, 20, 140, 25,
     .choices = (const char *[]){"^f010: Standard", "^f011: Select", "^f012: Wait", "^f013: Custom 1", "^f014: Custom 2"},
     .choiceCount = 5},
    {0, {0}, 0, "^f01Set Code...", 0, 0, 5, 80, 140, 25, 0, 1, .choices = (const char **)'c'},
    {0, {0}, 0, "^f01Animation...", 0, 0, 5, 110, 140, 25, 0, 1, .choices = (const char **)'a'},
    {0, {0}, 0, "^f01Mod Check Text...", 0, 0, 5, 140, 140, 25, 0, 1, .choices = (const char **)'k'},
    {0, {0}, 0, "^f01Mod Uncheck Text...", 0, 0, 5, 170, 140, 25, 0, 1, .choices = (const char **)'u'},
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
});
RE_VAR(0x00613FD0, DlgTemplate, g_radioDlg);
RE_VAR_DATA(0x00613FD0, 0x30, DlgTemplate, g_radioDlg,
            {0, 0, 130, 30, 380, 420, "^f02Radio Properties", 0, 25, g_radioDlgItems});

// 004fa9a8: RADIO properties: cursor, border style (object flags bits 9..11), borderWidth, borderGap and the colours textColor
// (r g b), textBack and borderColor (r g b a). Always relayouts and refreshes afterwards, even when cancelled.
void __cdecl FettRadio_EditProperties(FettObject *obj)
{
    FettRadio *self = (FettRadio *)obj;
    RADIO_OBJ = obj;
    g_radioDlg.callback = (void *)RE_CODE(0x004FAC9B);
    s32 v94 = obj->cursor;
    s32 bits = (obj->flags & 0xe00) >> 9;
    s32 t1 = self->borderWidth, t2 = self->borderGap;
    s32 ar = self->borderColor & 0xff, ag = (self->borderColor >> 8) & 0xff, ab = (self->borderColor >> 16) & 0xff,
        aa = ((u32)self->borderColor >> 24) & 0xff;
    s32 br = self->textColor & 0xff, bg = (self->textColor >> 8) & 0xff, bb = (self->textColor >> 16) & 0xff;
    s32 cr = self->textBack & 0xff, cg = (self->textBack >> 8) & 0xff, cb = (self->textBack >> 16) & 0xff,
        ca = ((u32)self->textBack >> 24) & 0xff;
    g_radioDlgItems[0].value = &v94;
    g_radioDlgItems[22].value = &br;
    g_radioDlgItems[23].value = &bg;
    g_radioDlgItems[24].value = &bb;
    g_radioDlgItems[7].value = &bits;
    g_radioDlgItems[8].value = &t1;
    g_radioDlgItems[9].value = &t2;
    g_radioDlgItems[10].value = &ar;
    g_radioDlgItems[11].value = &ag;
    g_radioDlgItems[12].value = &ab;
    g_radioDlgItems[13].value = &aa;
    g_radioDlgItems[16].value = &cr;
    g_radioDlgItems[17].value = &cg;
    g_radioDlgItems[18].value = &cb;
    g_radioDlgItems[19].value = &ca;
    if (((s32(__cdecl *)(void *, void *))g_guiSvc_r2[0x98 / 4])(0, &g_radioDlg) == 0) {
        obj->cursor = v94;
        self->borderWidth = t1;
        self->borderGap = t2;
        obj->flags &= ~0xe00;
        obj->flags |= (bits << 9) & 0xe00;
        self->textColor = (br & 0xff) | ((bg & 0xff) << 8) | ((bb & 0xff) << 16) | (s32)0xff000000;
        self->textBack = (cr & 0xff) | ((cg & 0xff) << 8) | ((cb & 0xff) << 16) | ((ca & 0xff) << 24);
        self->borderColor = (ar & 0xff) | ((ag & 0xff) << 8) | ((ab & 0xff) << 16) | ((aa & 0xff) << 24);
    }
    self->laidOut = 0;
    FettRadio_Refresh_e(obj, 1);
}
RE_HOOK(0x004FA9A8, FettRadio_EditProperties);

RE_VAR(0x006126B8, DlgItem[12], g_navMapAnimDlgItems);
RE_VAR_DATA(0x006126B8, 0x450, DlgItem[12], g_navMapAnimDlgItems, {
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
RE_VAR(0x00612B08, DlgTemplate, g_navMapAnimDlg);
RE_VAR_DATA(0x00612B08, 0x30, DlgTemplate, g_navMapAnimDlg,
            {0, 0, 140, 100, 360, 280, "^f02Map Animation Properties", 0, 12, g_navMapAnimDlgItems});

// 004f9964: timing dialog of the NAVMAP (static template 0x612b08): edits animStart, animLength, animEaseIn,
// animEaseOut, slideX, slideY, alphaFrom and alphaTo and stores them only when the dialog is accepted.
void __cdecl FettRadio_Fn4f9964(FettObject *obj)
{
    FettNavMap *self = (FettNavMap *)obj;
    s32 a78 = obj->animStart, a7c = obj->animLength, a84 = obj->animEaseOut, a80 = obj->animEaseIn;
    s32 b33c = self->slideX, b340 = self->slideY, b344 = self->alphaFrom, b348 = self->alphaTo;
    g_navMapAnimDlgItems[0].value = &a78;
    g_navMapAnimDlgItems[1].value = &a7c;
    g_navMapAnimDlgItems[7].value = &a80;
    g_navMapAnimDlgItems[6].value = &a84;
    g_navMapAnimDlgItems[9].value = &b33c;
    g_navMapAnimDlgItems[10].value = &b340;
    g_navMapAnimDlgItems[3].value = &b344;
    g_navMapAnimDlgItems[4].value = &b348;
    if (((s32(__cdecl *)(void *, void *))g_guiSvc_r2[0x98 / 4])(0, &g_navMapAnimDlg) == 0) {
        obj->animStart = a78;
        obj->animLength = a7c;
        obj->animEaseIn = a80;
        obj->animEaseOut = a84;
        self->slideX = b33c;
        self->slideY = b340;
        self->alphaFrom = b344;
        self->alphaTo = b348;
    }
}
RE_HOOK(0x004F9964, FettRadio_Fn4f9964);

RE_FUNC(0x004ECC05, void, __cdecl, FettObject_Destroy_r, (FettObject * obj));
RE_FUNC(0x00506607, s32, __cdecl, FettGui_LoadViewByName_r, (const char *dir, const char *file));
#define g_navMapLoading RE_GLOBAL(0x0066C6AC, s32)   // 1 while FettRadio_Fn4f9b1f loads the view of a NAVMAP

// 004f9b1f: when the NAVMAP names a view (dir, file), destroys all map nodes and loads that view. Guarded against re-entry by g_navMapLoading.
void __cdecl FettRadio_Fn4f9b1f(FettObject *obj)
{
    FettNavMap *self = (FettNavMap *)obj;
    if (self->file[0] != 0 && g_navMapLoading == 0) {
        g_navMapLoading = 1;
        while (g_mapNodeCount > 0)
            FettObject_Destroy_r(&MAPNODE_OF(g_mapNodeList.first)->base);
        FettGui_LoadViewByName_r(self->dir, self->file);
        self->laidOut = 0;
        g_navMapLoading = 0;
    }
}
RE_HOOK(0x004F9B1F, FettRadio_Fn4f9b1f);
