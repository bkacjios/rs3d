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
#include "insane/insane.h"
#include "fett/fett.h"

#define g_guiSlots RE_GLOBAL(0x00708640, void **)
#define g_textSvc RE_GLOBAL(0x0070862C, void **)
#define g_bitmapSvc RE_GLOBAL(0x0070860C, void **)
#define g_screenSvc RE_GLOBAL(0x0070861C, void **)

#define g_fontCount RE_GLOBAL(0x006AE6A0, s32)
#define g_fontsWin RE_GLOBAL(0x006AE734, void *)
#define g_fontsRect RE_ARRAY(0x006AE738, s32)          // x, y, w, h of the fonts window (remembered)
#define g_popupCount RE_GLOBAL(0x006AE958, s32)
#define g_popupText RE_ARRAY(0x006AE438, char)
#define g_fontDirs RE_ARRAY(0x006AEF50, char)          // 0xc8 bytes per slot
#define g_fontNames RE_ARRAY(0x006AF720, char)         // 0x40 bytes per slot
#define g_fontPaths RE_ARRAY(0x006AF9A0, char)         // 0x108 bytes per slot

typedef s32(__cdecl *TextSizeFn)(s32 font, const char *text);
typedef s32(__cdecl *TextDrawFn)(s32 font, void *bmp, void *clip, s32 x, s32 y, s32 a, s32 b, s32 c, void *clip2,
                                 const char *text);
typedef s32(__cdecl *WinCreateFn)(void **out, s32 a, void *parent, s32 x, s32 y, s32 w, s32 h, void *proc,
                                  void *userdata, u32 flags, s32 c, void *d, const char *title);
typedef void(__cdecl *WinShowFn)(void *win, s32 a, s32 b);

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
    ((void(__cdecl *)(s32))g_textSvc[1])(0);
    if (g_fontCount == 0)
        return 0;
    for (s32 i = 0; i < g_fontCount; i++)
        Crt_Sprintf_d(g_fontPaths + i * 0x108, "%s%s", g_fontDirs + i * 0xc8, g_fontNames + i * 0x40);
    char *p = g_fontPaths;
    s32 r = ((s32(__cdecl *)(s32, s32, char *, char *, char *, char *, char *, char *, char *, char *, char *))g_textSvc[0])(
        0, g_fontCount, p, p + 0x108, p + 0x210, p + 0x318, p + 0x420, p + 0x528, p + 0x630, p + 0x738, p + 0x840);
    if (g_fontsWin != 0)
        Win_Show(g_fontsWin);
    return r;
}
RE_HOOK(0x00507372, wor_FontFree);

// 005075ca: window proc of the fonts window. Message 5 / code 0x1e (close) destroys it; message 10 draws a
// sample line "ABCDEFabcdef" in every loaded font. All messages remember the window rectangle.
s32 __cdecl FettGui_FontsProc(u8 *win, s32 msg, s32 code)
{
    if (msg == 5) {
        if (code == 0x1e)
            ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])(&g_fontsWin);
    } else if (msg == 10) {
        void *bitmap = *(void **)(win + 8);
        s32 *rect = (s32 *)(win + 0x2c);
        s32 y = 4;
        for (s32 i = 0; i < g_fontCount; i++) {
            char text[0x4c];
            Crt_Sprintf_d(text, "^f%02dFont %02d ABCDEFabcdef", i, i);
            ((TextDrawFn)g_textSvc[6])(-1, bitmap, rect, rect[0] + 4, rect[1] + y, 0, 0, 0, rect, text);
            y += ((TextSizeFn)g_textSvc[3])(-1, text);
        }
    }
    s32 *r = (s32 *)(win + 0x1c);
    g_fontsRect[0] = r[0];
    g_fontsRect[1] = r[1];
    g_fontsRect[2] = r[2];
    g_fontsRect[3] = r[3];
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
        height += ((TextSizeFn)g_textSvc[3])(-1, text);
        s32 w = ((TextSizeFn)g_textSvc[2])(-1, text) + 0x14;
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
        InsaneBitmap *bmp = *(InsaneBitmap **)(win + 8);
        s32 *rect = (s32 *)(win + 0xc);
        Bitmap_FillRect_d(bmp, rect, rect[0], rect[1], rect[2], rect[3], 0xff000000);
        Bitmap_FrameRect_d(bmp, rect, rect[0], rect[1], rect[2], rect[3], 0xff808080);
        s32 th = ((TextSizeFn)g_textSvc[3])(-1, text);
        s32 tw = ((TextSizeFn)g_textSvc[2])(-1, text);
        ((TextDrawFn)g_textSvc[6])(-1, bmp, 0, (s32)((u32)bmp->width >> 1) - tw / 2, (s32)((u32)bmp->height >> 1) - th / 2,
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
    InsaneBitmap *screen = ((InsaneBitmap * (__cdecl *)(void))g_screenSvc[1])();
    va_list va;
    va_start(va, fmt);
    Crt_Vsprintf(g_popupText, fmt, va);
    va_end(va);
    s32 th = ((TextSizeFn)g_textSvc[3])(-1, g_popupText);
    s32 tw = ((TextSizeFn)g_textSvc[2])(-1, g_popupText);
    s32 w = tw + 0x32 < 0xc8 ? 0xc8 : tw + 0x32;
    s32 h = th + 0x32 < 0x4b ? 0x4b : th + 0x32;
    if (((s32(__cdecl *)(InsaneBitmap **, s32, s32, s32))g_bitmapSvc[0])(&bmp, w, h, 3) != 0)
        return 0;
    if (((WinCreateFn)g_guiSlots[0x44 / 4])(&win, 1, 0, (s32)((u32)screen->width >> 1) - w / 2,
                                            (s32)((u32)screen->height >> 1) - h / 2, w, h, (void *)FettGui_PopupProc,
                                            g_popupText, 0x20, 0, bmp, (const char *)0x006B0508) == 0) {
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
        InsaneBitmap *bmp = *(InsaneBitmap **)(win + 8);
        ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])(&win);
        ((void(__cdecl *)(InsaneBitmap **))g_bitmapSvc[2])(&bmp);
        ((WinShowFn)g_guiSlots[0x40 / 4])(0, 0, 0);
        g_popupCount--;
    }
    return 0;
}
RE_HOOK(0x005079EE, FettGui_PopupClose);
