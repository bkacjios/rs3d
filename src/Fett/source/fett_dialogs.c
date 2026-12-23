// Fett/source/fett_dialogs.c: font list window, popup message window.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// Services used: GUI (0x708640): [7] destroy window, [15] show, [16] activate, [17] create window
// (out, 1, parent, x, y, w, h, proc, userdata, flags, 0, d, title). Text (0x70862c): [0] load fonts,
// [1] free fonts, [2] text width, [3] text height, [6] draw text. Bitmap (0x70860c): [0] create
// (&bmp, w, h, 3), [2] free (&bmp).
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Fett/source/file_masks.h"
#include "Libs/insane/source/window/window.h"

#define g_guiSlots RE_VIEW(void* *, g_fettGui)
RE_VAR(0x0070862C, void* *, g_fettTextSvc);
RE_VAR_DEF(0x0070862C, 0x4, void* *, g_fettTextSvc);
RE_VAR(0x0070860C, void* *, g_bitmapSvc);
RE_VAR(0x0070861C, void* *, g_videoSvc);

#define g_fontCount RE_GLOBAL(0x006AE6A0, s32)
RE_VAR(0x006AE734, void *, g_fontsWin);
RE_VAR_DEF(0x006AE734, 0x4, void *, g_fontsWin);
#define g_fontsRect RE_ARRAY(0x006AE738, s32)          // x, y, w, h of the fonts window (remembered)
#define g_popupCount RE_GLOBAL(0x006AE958, s32)
#define g_popupText RE_ARRAY(0x006AE438, char)
#define g_fontDirs RE_ARRAY(0x006AEF50, char)          // 0xc8 bytes per slot
#define g_fontNames RE_ARRAY(0x006AF720, char)         // 0x40 bytes per slot
#define g_fontPaths RE_ARRAY(0x006AF9A0, char)         // 0x108 bytes per slot

#define TEXT_FONT_DEFAULT ((void *)(intptr_t)-1)       // font set of the text service: its default one
typedef s32(__cdecl *TextSizeFn)(void *font, const char *text);
typedef s32(__cdecl *TextDrawFn)(void *font, void *bmp, void *clip, s32 x, s32 y, s32 a, s32 b, s32 c, void *clip2,
                                 const char *text);
typedef s32(__cdecl *WinCreateFn)(void **out, s32 a, void *parent, s32 x, s32 y, s32 w, s32 h, void *proc,
                                  void *userdata, u32 flags, void *colors, void *bitmap, const char *title);
typedef void(__cdecl *WinShowFn)(void *win, void *rect, s32 flag);

RE_FUNC(0x0059E470, s32, __cdecl, Crt_Sprintf_d, (char *dst, const char *fmt, ...));
RE_FUNC(0x005A2DD0, s32, __cdecl, Crt_Vsprintf, (char *dst, const char *fmt, va_list args));
RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect_d, (InsaneBitmap *bm, void *clip, s32 x, s32 y, s32 w, s32 h, u32 color));
RE_FUNC(0x00531F90, void, __cdecl, Bitmap_FrameRect_d, (InsaneBitmap *bm, void *clip, s32 x, s32 y, s32 w, s32 h, u32 color));

static inline void Win_Show(void *win)
{
    ((WinShowFn)g_guiSlots[0x3c / 4])(win, 0, 0);
    ((WinShowFn)g_guiSlots[0x40 / 4])(win, 0, 0);
}

// 00507372: script native: frees the loaded fonts (all != 0) or just the last one, reloads the rest from
// their files (up to 9 are passed to the text service) and refreshes the fonts window. -1 if none.
s32 __cdecl wor_FontFree(s32 all)
{
    if (g_fontCount == 0)
        return -1;
    if (all != 0)
        g_fontCount = 0;
    else
        g_fontCount--;
    ((void(__cdecl *)(void *))g_fettTextSvc[1])(0);
    if (g_fontCount == 0)
        return 0;
    for (s32 i = 0; i < g_fontCount; i++)
        Crt_Sprintf_d(g_fontPaths + i * 0x108, "%s%s", g_fontDirs + i * 0xc8, g_fontNames + i * 0x40);
    char *p = g_fontPaths;
    s32 r = ((s32(__cdecl *)(void *, s32, char *, char *, char *, char *, char *, char *, char *, char *, char *))g_fettTextSvc[0])(
        0, g_fontCount, p, p + 0x108, p + 0x210, p + 0x318, p + 0x420, p + 0x528, p + 0x630, p + 0x738, p + 0x840);
    if (g_fontsWin != 0)
        Win_Show(g_fontsWin);
    return r;
}
RE_HOOK(0x00507372, wor_FontFree);

// 005075ca: window proc of the fonts window. Message 5 / code 0x1e (close) destroys it; message 10 draws a
// sample line "ABCDEFabcdef" in every loaded font and remembers the window rectangle.
s32 __cdecl FettGui_FontsProc(u8 *win, s32 msg, s32 code)
{
    if (msg == 5) {
        if (code == 0x1e)
            ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])(&g_fontsWin);
    } else if (msg == 10) {
        void *bitmap = ((GuiWindow *)win)->surface;
        s32 *rect = (s32 *)&((GuiWindow *)win)->clientSurface;
        s32 y = 4;
        for (s32 i = 0; i < g_fontCount; i++) {
            char text[0x4c];
            Crt_Sprintf_d(text, "^f%02dFont %02d ABCDEFabcdef", i, i);
            ((TextDrawFn)g_fettTextSvc[6])(TEXT_FONT_DEFAULT, bitmap, rect, rect[0] + 4, rect[1] + y, 0, 0, 0, rect, text);
            y += ((TextSizeFn)g_fettTextSvc[3])(TEXT_FONT_DEFAULT, text);
        }
        s32 *r = (s32 *)&((GuiWindow *)win)->screenRect;
        g_fontsRect[0] = r[0];
        g_fontsRect[1] = r[1];
        g_fontsRect[2] = r[2];
        g_fontsRect[3] = r[3];
    }
    return 0;
}
RE_HOOK(0x005075CA, FettGui_FontsProc);

// 0050749e: toggles the "Fonts" window, which lists a sample of every loaded font.
void __cdecl FettGui_FontsDialog(void)
{
    if (g_fontsWin != 0) {
        ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])(&g_fontsWin);
        return;
    }
    s32 height = 0x28;
    s32 width = 0x14;
    for (s32 i = 0; i < g_fontCount; i++) {
        char text[0x4c];
        Crt_Sprintf_d(text, "^f%02dFont %02d ABCDEFabcdef", i, i);
        height += ((TextSizeFn)g_fettTextSvc[3])(TEXT_FONT_DEFAULT, text);
        s32 w = ((TextSizeFn)g_fettTextSvc[2])(TEXT_FONT_DEFAULT, text) + 0x14;
        if (w > width)
            width = w;
    }
    if (((WinCreateFn)g_guiSlots[0x44 / 4])(&g_fontsWin, 1, 0, g_fontsRect[0], g_fontsRect[1], width, height,
                                            (void *)FettGui_FontsProc, 0, 0xb0012, 0, 0, "^f02Fonts") == 0)
        Win_Show(g_fontsWin);
}
RE_HOOK(0x0050749E, FettGui_FontsDialog);

// 0050777c: window proc of the popup message window: on message 0 (draw) paints a black, grey framed
// box and the message text (userdata) centred in it.
s32 __cdecl FettGui_PopupProc(u8 *win, s32 msg, s32 code, const char *text)
{
    if (msg == 0) {
        InsaneBitmap *bmp = ((GuiWindow *)win)->surface;
        s32 *rect = (s32 *)&((GuiWindow *)win)->surfaceRect;
        Bitmap_FillRect_d(bmp, rect, rect[0], rect[1], rect[2], rect[3], 0xff000000);
        Bitmap_FrameRect_d(bmp, rect, rect[0], rect[1], rect[2], rect[3], 0xff808080);
        s32 th = ((TextSizeFn)g_fettTextSvc[3])(TEXT_FONT_DEFAULT, text);
        s32 tw = ((TextSizeFn)g_fettTextSvc[2])(TEXT_FONT_DEFAULT, text);
        ((TextDrawFn)g_fettTextSvc[6])(TEXT_FONT_DEFAULT, bmp, 0, (s32)((u32)bmp->width >> 1) - tw / 2, (s32)((u32)bmp->height >> 1) - th / 2,
                                   -1, 0, 0, 0, text);
    }
    return 0;
}
RE_HOOK(0x0050777C, FettGui_PopupProc);

// 00507878: printf style popup: formats into 0x6ae438, makes a bitmap sized to the text (at least
// 200x75) and opens a window centred on the screen. Returns the window, 0 on failure.
void *__cdecl FettGui_Popup(const char *fmt, ...)
{
    void *win;
    InsaneBitmap *bmp;
    g_popupCount++;
    InsaneBitmap *screen = ((InsaneBitmap * (__cdecl *)(void))g_videoSvc[1])();
    va_list va;
    va_start(va, fmt);
    Crt_Vsprintf(g_popupText, fmt, va);
    va_end(va);
    s32 th = ((TextSizeFn)g_fettTextSvc[3])(TEXT_FONT_DEFAULT, g_popupText);
    s32 tw = ((TextSizeFn)g_fettTextSvc[2])(TEXT_FONT_DEFAULT, g_popupText);
    s32 w = tw + 0x32 < 0xc8 ? 0xc8 : tw + 0x32;
    s32 h = th + 0x32 < 0x4b ? 0x4b : th + 0x32;
    if (((s32(__cdecl *)(InsaneBitmap **, s32, s32, s32))g_bitmapSvc[0])(&bmp, w, h, 3) != 0)
        return 0;
    if (((WinCreateFn)g_guiSlots[0x44 / 4])(&win, 1, 0, (s32)((u32)screen->width >> 1) - w / 2,
                                            (s32)((u32)screen->height >> 1) - h / 2, w, h, (void *)FettGui_PopupProc,
                                            g_popupText, 0x20, 0, bmp, (const char *)RE_ADDR(0x006B0508)) == 0) {
        Win_Show(win);
        return win;
    }
    ((void(__cdecl *)(InsaneBitmap **))g_bitmapSvc[2])(&bmp);
    return 0;
}
RE_HOOK(0x00507878, FettGui_Popup);

// 005079ee: closes a popup window (frees its bitmap too) and refocuses.
s32 __cdecl FettGui_PopupClose(u8 *win)
{
    if (win != 0) {
        InsaneBitmap *bmp = ((GuiWindow *)win)->surface;
        ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])(&win);
        ((void(__cdecl *)(InsaneBitmap **))g_bitmapSvc[2])(&bmp);
        ((WinShowFn)g_guiSlots[0x40 / 4])(0, 0, 0);
        g_popupCount--;
    }
    return 0;
}
RE_HOOK(0x005079EE, FettGui_PopupClose);

// ---- editor menu bar, script editor, database chooser ---------------------------------------------
// GUI service slots used here: [2] set the font table, [7] destroy, [13] move/scroll, [19] menu button,
// [24] drop down menu, [29] file dialog, [36] text edit dialog, [37] number chooser dialog.
RE_VAR(0x0070865C, void* *, g_fettScript);  // [1] compile, [2] free, [7] source text copy
typedef struct FettMemSvc FettMemSvc;
RE_VAR(0x00708658, FettMemSvc *, g_fettMem);  // [1] free(ptr, file, line)
#define g_fettMem_slots RE_VIEW(void* *, g_fettMem)
RE_VAR(0x006B0624, void *, g_menuBar);
RE_VAR_DEF(0x006B0624, 0x4, void *, g_menuBar);
RE_VAR(0x006B0628, void *, g_menuBackdrop);
RE_VAR_DEF(0x006B0628, 0x4, void *, g_menuBackdrop);
RE_VAR(0x006B062C, void *, g_menuFonts);
RE_VAR_DEF(0x006B062C, 0x4, void *, g_menuFonts);
RE_VAR(0x006B0578, void *, g_dbHandle);
typedef struct FettFileSvc FettFileSvc;
RE_VAR(0x00708644, FettFileSvc *, g_fettFile);
#define g_fettFile_slots RE_VIEW(void* *, g_fettFile)
RE_VAR_DEF(0x006B0578, 0x4, void *, g_dbHandle);
#define g_dbRecordText RE_ARRAY(0x006B0510, char)
#define g_dbFieldText RE_ARRAY(0x006B0580, char)

RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf_d, (const char *fmt, ...));
RE_FUNC(0x0059ED00, size_t, __cdecl, Crt_Strlen, (const char *s));
RE_FUNC(0x00504158, void *, __cdecl, dbs_DatabaseOpen_d, (const char *dir, const char *name));
RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose_d, (void *db));
RE_FUNC(0x00504700, s32, __cdecl, dbs_RecordSeek_d, (void *db, s32 index, s32 mode));
RE_FUNC(0x00504B3F, s32, __cdecl, dbs_RecordCount_d, (void *db));
RE_FUNC(0x00504C56, s32, __cdecl, dbs_RecordGet_d, (void *db, char *buf, s32 max));
RE_FUNC(0x00504CE6, s32, __cdecl, dbs_FieldCount_d, (void *db));
RE_FUNC(0x00504D91, s32, __cdecl, dbs_FieldGet_d, (void *db, char *buf, s32 max, s32 field));

// Entries of the four menus: a leading '>' puts an entry into the sub menu of the ">>" entry above it.
RE_VAR(0x0061A3A8, const char *[17], g_menuViewTexts);
RE_VAR_DATA(0x0061A3A8, 0x44, const char *[17], g_menuViewTexts,
{
    "^f01New View...",
    "^f01Load View...\t\t\t^f03(ALT+l)",
    "^f01Save View...\t\t\t^f03(ALT+s)",
    "",
    "^f01Edit...>>",
    ">^f01Enter Code \t\t\t^f03(ALT+e)",
    ">^f01Exit  Code \t\t\t^f03(ALT+x)",
    ">^f01Loop  Code \t\t\t^f03(ALT+p)",
    ">^f01External File...\t\t^f03(ALT+r)",
    "^f01Templates...>>",
    ">Set Underlay...\t\t\t^f03(ALT+n)",
    ">Set Overlay... \t\t\t^f03(ALT+v)",
    "",
    "^f01Reset All",
    "^f01Update Pal/Links \t^f03(ALT+u)",
    "^f01Dump Screen Image\t^f03(ALT+d)",
    "^f01Quit             \t^f03(SH+q)",
});
RE_VAR(0x0061A438, const char *[38], g_menuObjectTexts);
RE_VAR_DATA(0x0061A438, 0x98, const char *[38], g_menuObjectTexts,
{
    "^f01Create New.. \t^f03(CTL+n)",
    "^f01Load...      \t^f03(CTL+l)",
    "^f01Save...      \t\t^f03(CTL+s)",
    "^f01Clone...     \t\t^f03(CTL+e)",
    "",
    "^f01Hide         \t^f03(CTL+z)",
    "^f01Move...      \t^f03(CTL+v)",
    "^f01Show   >>",
    ">^f01Show All",
    ">^f01Show Selected",
    "^f01Hold/Unhold  \t^f03(CTL+h)",
    "^f01Select >>",
    ">^f01Select All",
    ">^f01Select By Name",
    ">^f01Deselect All",
    ">^f01Deselect By Name",
    "",
    "^f01Delete       \t(DEL)",
    "^f01Rename...        \t^f03(CTL+r)",
    "^f01Set Slave...",
    "^f01Layer     >>",
    ">^f01Bring to Front  \t^f03(CTL+f)",
    ">^f01Send to Back    \t^f03(CTL+b)",
    ">^f01Up one Layer    \t^f03(CTL+u)",
    ">^f01Down one Layer  \t^f03(CTL+d)",
    "",
    "^f01Import...    \t\t^f03(CTL+i)",
    "^f01Export..     \t^f03(CTL+x)",
    "^f01Modify...    \t^f03(CTL+m)",
    "^f01Action   >>",
    ">^f01Clear",
    ">^f01Set Link... \t^f03(CTL+k)",
    ">^f01Set Code... \t^f03(CTL+c)",
    "^f01Properties...\t\t^f03(CTL+p)",
    "^f01Audio...     \t\t^f03(CTL+a)",
    "^f01Mark AutoHide  >>",
    ">^f01Autohide ON\t^f03(CTL+o)",
    ">^f01Autohide OFF\t^f03(CTL+j)",
});
RE_VAR(0x0061A568, const char *[15], g_menuToolsTexts);
RE_VAR_DATA(0x0061A568, 0x3c, const char *[15], g_menuToolsTexts,
{
    "Databases files...  >>",
    ">^f01Sort by field value...",
    ">",
    ">^f01Filter equal...",
    ">^f01Filter not equal...",
    ">^f01Filter less than...",
    ">^f01Filter greater than...",
    ">^f01Filter starts with...",
    ">",
    ">^f01Create Speed Index...",
    "Align Top",
    "Align Left",
    "Align Right",
    "Align Bottom",
    "Location",
});
RE_VAR(0x0061A5A8, const char *[19], g_menuConfigTexts);
RE_VAR_DATA(0x0061A5A8, 0x4c, const char *[19], g_menuConfigTexts,
{
    "^f01Load Configuration...",
    "^f01Save Configuration...",
    "",
    "^f01Fonts >>",
    ">^f01Load...",
    ">^f01Free",
    ">^f01Free All",
    ">^f01View...",
    "^f01Cursors >>",
    ">^f01Load...",
    ">^f01Free",
    "^f01Link Index >>",
    ">^f01Load...",
    ">^f01Free",
    ">^f01Edit...",
    "",
    "^f01Toggle Editing Mode \t\t^f03(TB)",
    "^f01Toggle Debug        \t^f03(ALT+t)",
    "^f01Toggle Scripts      \t^f03(CTL+t)",
});

// 005081d0: builds the top menu bar: the screen sized backdrop window and an 18 pixel strip, and with
// editorFlags the "X" button and the File / Object / Tools / Config drop down menus (each with the
// item text table and item id table that sit in the data segment). Returns 0 or the failing window result.
s32 __cdecl FettGui_BuildMenuBar(InsaneBitmap *screen, s32 editorFlags)
{
    typedef s32(__cdecl * MenuFn)(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, void *proc, intptr_t cookie, u32 flags, void *colors,
                                  const char *title, s32 id, const char **items, s32 count, void *ids);
    typedef s32(__cdecl * ButtonFn)(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, void *proc, intptr_t cookie, u32 flags, void *colors,
                                    const char *title, s32 id);
    s32 width, height;
    s32 r;
    ((void(__cdecl *)(s32 *, s32 *))g_videoSvc[0])(&width, &height);
    ((void(__cdecl *)(void *, s32, void *, void *, void *, void *))g_fettTextSvc[0])(&g_menuFonts, 4, (void *)RE_ADDR(0x0061A648),
                                                                                (void *)RE_ADDR(0x0061EE50), (void *)RE_ADDR(0x006240A0),
                                                                                (void *)RE_ADDR(0x00629B60));
    ((void(__cdecl *)(void *))g_guiSlots[2])(g_menuFonts);
    r = ((WinCreateFn)g_guiSlots[0x44 / 4])(&g_menuBackdrop, 1, 0, 0, 0, width, height, (void *)RE_CODE(0x004EB2D4), 0, 0x40021, 0,
                                            screen, (const char *)RE_ADDR(0x006B064C));
    if (r == 0) {
        r = ((WinCreateFn)g_guiSlots[0x44 / 4])(&g_menuBar, 1, g_menuBackdrop, width, 0, width, 0x12, (void *)RE_CODE(0x004EB2D4), 0,
                                                0x10000, 0, 0, (const char *)RE_ADDR(0x006B0650));
        if (r == 0 && editorFlags != 0) {
            ((ButtonFn)g_guiSlots[0x4c / 4])(0, 0x14, g_menuBar, 0, 0, 0x10, 0xf, (void *)RE_CODE(0x004EB360), 0, 0, 0,
                                             (const char *)RE_ADDR(0x0062D2C8), 0x51);
            MenuFn menu = (MenuFn)g_guiSlots[0x60 / 4];
            menu(0, 0x1e, g_menuBar, 0x14, 0, 0x50, 0x11, (void *)RE_CODE(0x004EB3CD), 0, 0, 0, (const char *)RE_ADDR(0x0062D2D0), 0x4066,
                 g_menuViewTexts, 0x11, (void *)RE_ADDR(0x0061A3F0));
            menu(0, 0x1e, g_menuBar, 0x64, 0, 0x50, 0x11, (void *)RE_CODE(0x004EB68C), 0, 0, 0, (const char *)RE_ADDR(0x0062D2DC), 0x406f,
                 g_menuObjectTexts, 0x26, (void *)RE_ADDR(0x0061A4D0));
            menu(0, 0x1e, g_menuBar, 0xb4, 0, 0x50, 0x11, (void *)RE_CODE(0x004EB938), 0, 0, 0, (const char *)RE_ADDR(0x0062D2E8), 0x4074,
                 g_menuToolsTexts, 0xf, (void *)RE_ADDR(0x006B05E8));
            menu(0, 0x1e, g_menuBar, 0x104, 0, 0x50, 0x11, (void *)RE_CODE(0x004EBA88), 0, 0, 0, (const char *)RE_ADDR(0x0062D2F4), 0x4063,
                 g_menuConfigTexts, 0x13, (void *)RE_ADDR(0x0061A5F8));
        }
    }
    Win_Show(0);
    return r;
}
RE_HOOK(0x005081D0, FettGui_BuildMenuBar);

// 0050841b: destroys the menu bar windows and the menu font table.
void __cdecl FettGui_DestroyMenuBar(void)
{
    ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])(&g_menuBar);
    ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])(&g_menuBackdrop);
    ((void(__cdecl *)(void *))g_guiSlots[2])(0);
    ((void(__cdecl *)(void *))g_fettTextSvc[1])(&g_menuFonts);
}
RE_HOOK(0x0050841B, FettGui_DestroyMenuBar);

// 0050845f: shifts the menu bar window up (hide: 0) by 18 pixels or back to the top (show: nonzero).
void __cdecl FettGui_MoveMenuBar(s32 show)
{
    ((void(__cdecl *)(void *, s32, s32, s32))g_guiSlots[0x34 / 4])(g_menuBar, 0, show == 0 ? -0x12 : 0, 0);
}
RE_HOOK(0x0050845F, FettGui_MoveMenuBar);

// 0050849c: edits the script held in *slot with the text edit dialog, recompiling it (picture, name)
// and replacing the slot when the edited text is not empty.
void __cdecl FettGui_EditScript(s32 *slot, void *picture, const char *name, const char *title)
{
    char *text = 0;
    void *source = ((void *(__cdecl *)(s32))g_fettScript[7])(*slot);
    if (((s32(__cdecl *)(void *, const char *, s32, char **, void *))g_guiSlots[0x90 / 4])(0, title, 4000, &text, source) == 0) {
        if (text != 0 && text[0] != 0) {
            s32 script = ((s32(__cdecl *)(char *, void *, const char *, s32, s32))g_fettScript[1])(text, picture, name,
                                                                                                 Crt_Strlen(text) + 1, 0);
            if (script != 0) {
                ((void(__cdecl *)(s32))g_fettScript[2])(*slot);
                *slot = script;
            }
        }
        if (text != 0) {
            ((void(__cdecl *)(void *, const char *, s32))g_fettMem_slots[1])(text, "D:\\Scoundrel\\Code\\Fett\\source\\Gui.c", 0x9b);
            text = 0;
        }
    }
    if (source != 0)
        ((void(__cdecl *)(void *, const char *, s32))g_fettMem_slots[1])(source, "D:\\Scoundrel\\Code\\Fett\\source\\Gui.c", 0x9e);
}
RE_HOOK(0x0050849C, FettGui_EditScript);

// 005086e5: text of record n of the open database (cut at the first control character), for the chooser.
char *__cdecl FettGui_DbRecordName(s32 n)
{
    dbs_RecordSeek_d(g_dbHandle, n, 0);
    dbs_RecordGet_d(g_dbHandle, g_dbRecordText, 100);
    for (s32 i = 0; i <= 100; i++) {
        if (g_dbRecordText[i] < ' ') {
            g_dbRecordText[i] = 0;
            break;
        }
    }
    return g_dbRecordText;
}
RE_HOOK(0x005086E5, FettGui_DbRecordName);

// 00508752: text of field n of the current record, for the chooser.
char *__cdecl FettGui_DbFieldName(s32 n)
{
    dbs_FieldGet_d(g_dbHandle, g_dbFieldText, 100, n);
    for (s32 i = 0; i <= 100; i++) {
        if (g_dbFieldText[i] < ' ') {
            g_dbFieldText[i] = 0;
            break;
        }
    }
    return g_dbFieldText;
}
RE_HOOK(0x00508752, FettGui_DbFieldName);

// 005085a3: "Use Database..." dialog: picks a database file, then (when the pointers are given) a record
// and a field with the chooser dialogs. -1 when the file dialog is cancelled or a chooser cancelled the record.
s32 __cdecl FettGui_UseDatabaseDialog(char *dir, char *name, s32 *record, s32 *field)
{
    typedef s32(__cdecl * FileDlgFn)(void *parent, const char *title, char *dir, char *name, void *masks, char *dir2,
                                     char *name2);
    typedef s32(__cdecl * ChooseFn)(void *colors, const char *title, s32 count, s32 b, s32 *value, void *nameFn);
    s32 value;
    if (((FileDlgFn)g_guiSlots[0x74 / 4])(0, "^f02Use Database...", dir, name, &g_databaseMasks, dir, name) != 0)
        return -1;
    void *db = dbs_DatabaseOpen_d(dir, name);
    if (db == 0)
        return 0;
    s32 nRecords = dbs_RecordCount_d(db);
    g_dbHandle = db;
    if (record == 0) {
        value = 0;
    } else {
        value = *record;
        if (nRecords != 0 && ((ChooseFn)g_guiSlots[0x94 / 4])(0, "^f02Choose Database Record...", nRecords, 1, &value,
                                                              (void *)FettGui_DbRecordName) != 0)
            goto done;
    }
    if (field != 0) {
        if (record != 0)
            *record = value;
        dbs_RecordSeek_d(db, value, 0);
        s32 nFields = dbs_FieldCount_d(db);
        value = *field;
        if (nFields == 0 || ((ChooseFn)g_guiSlots[0x94 / 4])(0, "^f02Choose Database Field...", nFields, 1, &value,
                                                             (void *)FettGui_DbFieldName) == 0)
            *field = value;
    }
done:
    dbs_DatabaseClose_d(db);
    return 0;
}
RE_HOOK(0x005085A3, FettGui_UseDatabaseDialog);

// 005087ae: edits the text file dir/name in the text edit dialog and writes it back. 0 on success (or
// when the dialog is cancelled: its non zero result is returned), -1 when the work buffer cannot be
// allocated, -0x68 when the file cannot be opened for writing.
s32 __cdecl FettGui_EditScriptFile(const char *dir, const char *name)
{
    char path[0x108];
    char *text;
    s32 size;
    s32 result;
    void *f;
    typedef void *(__cdecl * AllocFn)(s32 size, const char *file, s32 line);
    void **fileSvc = g_fettFile_slots;
    Crt_Sprintf_d(path, "%s%s", dir, name);
    f = ((void *(__cdecl *)(const char *, const char *))fileSvc[0])(path, "rb");
    if (f != 0) {
        ((s32(__cdecl *)(void *, s32, s32))fileSvc[5])(f, 0, 2);     // seek to the end
        size = ((s32(__cdecl *)(void *))fileSvc[4])(f);              // tell
        ((s32(__cdecl *)(void *, s32, s32))fileSvc[5])(f, 0, 0);
    } else {
        size = 0;
    }
    text = ((AllocFn)g_fettMem_slots[0])(size + 1, "D:\\Scoundrel\\Code\\Fett\\source\\Gui.c", 0x113);
    result = text != 0 ? 0 : -1;
    if (result == 0) {
        if (f != 0) {
            ((s32(__cdecl *)(void *, char *, s32))fileSvc[2])(f, text, size);
            ((s32(__cdecl *)(void *))fileSvc[1])(f);
        }
        text[size] = 0;
        result = ((s32(__cdecl *)(void *, const char *, s32, char **, void *))g_guiSlots[0x90 / 4])(0, path, 2000, &text, 0);
        if (result == 0) {
            f = ((void *(__cdecl *)(const char *, const char *))fileSvc[0])(path, "wt");
            if (f == 0) {
                Insane_ErrorPrintf_d("Can't open file %s for write", path);
                result = -0x68;
            } else {
                ((s32(__cdecl *)(void *, char *, s32))fileSvc[3])(f, text, Crt_Strlen(text));
                ((s32(__cdecl *)(void *))fileSvc[1])(f);
            }
        }
        if (text != 0) {
            ((void(__cdecl *)(void *, const char *, s32))g_fettMem_slots[1])(text, "D:\\Scoundrel\\Code\\Fett\\source\\Gui.c", 0x12b);
            text = 0;
        }
    } else {
        Insane_ErrorPrintf_d("Can't alloc work buffer");
        ((s32(__cdecl *)(void *))fileSvc[1])(f);
    }
    return result;
}
RE_HOOK(0x005087AE, FettGui_EditScriptFile);

// ---- editor alignment dialogs (apply to every selected object) -------------------------------------
// Object list: sentinel at 0x7085f8. Flag 4 = selected.
#define OBJ_LIST_FIRST ((FettObject *)g_fettObjList.first)
#define OBJ_LIST_END ((FettObject *)&g_fettObjList.last)
#define OBJ_NEXT(o) ((FettObject *)(o)->node.succ)

typedef s32(__cdecl *ValueDlgFn)(void *parent, const char *title, s32 count, ...);

// which: 0 left (x = v), 1 top (y = v), 2 right (x = v - w), 3 bottom (y = v - h)
static void FettGui_AlignSelected(s32 which)
{
    static const char *const titles[4] = {"Align Left", "Align Top", "Align Right", "Align Bottom"};
    static const char *const labels[4] = {"X coordinate", "Y coordinate", "X coordinate", "Y coordinate"};
    s32 value = 0;
    s32 max = (which & 1) ? 0x1e0 : 0x280;
    if (((ValueDlgFn)g_guiSlots[0x78 / 4])(0, titles[which], 1, labels[which], &value, 0, max) != 0)
        return;
    for (FettObject *o = OBJ_LIST_FIRST; o != OBJ_LIST_END; o = OBJ_NEXT(o)) {
        if ((o->flags & 4) == 0)
            continue;
        switch (which) {
        case 0: o->rect.x = value; break;
        case 1: o->rect.y = value; break;
        case 2: o->rect.x = value - o->rect.w; break;
        default: o->rect.y = value - o->rect.h; break;
        }
        o->laidOut = 0;
        o->vtbl->Refresh(o, 1);
    }
}

// 00508a00 / 00508a9a / 00508b34 / 00508bd4: Align Left / Top / Right / Bottom.
void __cdecl FettGui_AlignLeftDialog(void) { FettGui_AlignSelected(0); }
RE_HOOK(0x00508A00, FettGui_AlignLeftDialog);
void __cdecl FettGui_AlignTopDialog(void) { FettGui_AlignSelected(1); }
RE_HOOK(0x00508A9A, FettGui_AlignTopDialog);
void __cdecl FettGui_AlignRightDialog(void) { FettGui_AlignSelected(2); }
RE_HOOK(0x00508B34, FettGui_AlignRightDialog);
void __cdecl FettGui_AlignBottomDialog(void) { FettGui_AlignSelected(3); }
RE_HOOK(0x00508BD4, FettGui_AlignBottomDialog);

// 00508c74: "Set Location" dialog (x, y, width, height) for the first selected object. With no selected
// object the original works on the last object of the list (the one it tested last); with an empty list
// on an uninitialised pointer.
void __cdecl FettGui_SetLocationDialog(void)
{
    FettObject *o = OBJ_LIST_FIRST;
    FettObject *sel;
#ifdef RE_FIXES
    sel = NULL;   // RE_FIXES: an empty list does nothing instead of using an uninitialised pointer
#endif
    while (o != OBJ_LIST_END) {
        sel = o;
        if ((sel->flags & 4) != 0)
            break;
        o = OBJ_NEXT(o);
    }
#ifdef RE_FIXES
    if (sel == NULL)
        return;
#endif
    if (((ValueDlgFn)g_guiSlots[0x78 / 4])(0, "Set Location", 4, "X coordinate", &sel->rect.x, 0, 0x280, "Y coordinate",
                                           &sel->rect.y, 0, 0x1e0, "Width", &sel->rect.w, 0, 0x280, "Height", &sel->rect.h, 0,
                                           0x1e0) == 0) {
        sel->laidOut = 0;
        sel->vtbl->Refresh(sel, 1);
    }
}
RE_HOOK(0x00508C74, FettGui_SetLocationDialog);
