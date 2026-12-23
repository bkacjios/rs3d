// Libs/insane/source/window/dlg_progress.c: progress bar window (assert path F:\btm\INSANE\source\WINDOW\getbar.c).
// Dlg_ProgressOpen creates a centred dialog (3/5 of the screen wide, 1/4 high) with an optional cancel button;
// Dlg_ProgressUpdate draws the caption and the bar and polls the GUI. The 16 byte record: +0 window, +4 colour
// table (bytes 0..4), +0xc cancel flag. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include <stdarg.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/window/window.h"

typedef struct ProgMemSvc {
    void *(*Alloc)(u32 size, const char *file, s32 line);
    void (*Free)(void *p, const char *file, s32 line);
} ProgMemSvc;

RE_VAR(0x0072B54C, GuiMemSvc *, g_svcMemory);
#define g_svcMemory_ProgMemSvc RE_VIEW(ProgMemSvc *, g_svcMemory)
RE_VAR(0x0072B52C, GuiWindow *, g_guiRoot);
RE_VAR_DEF(0x0072B52C, 0x4, GuiWindow *, g_guiRoot);
RE_VAR(0x0072B554, TextVtbl *, g_svcText);
RE_VAR(0x0072B520, TextFont *, g_guiFont);
#define g_svcText_slots RE_VIEW(void**, g_svcText)

RE_FUNC(0x00567F40, s32, __cdecl, Gui_MaxTextWidth_p, (s32 current, const char *text));
RE_FUNC(0x00567F78, s32, __cdecl, Gui_MaxTextHeight_p, (s32 current, const char *text));
RE_FUNC(0x00565C70, s32, __cdecl, Win_CreateDialog_p,
        (void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, void *proc, void *extra, u32 flags, const char *font,
         void *bitmap, const char *title));
RE_FUNC(0x00564CA0, s32, __cdecl, Win_CreateButton_p,
        (void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, void *proc, void *extra, u32 flags, const char *font,
         const char *a, s32 b));
RE_FUNC(0x00566EE7, void, __cdecl, Win_Invalidate_p, (void *win, void *rect, s32 flag));
RE_FUNC(0x00567119, void, __cdecl, Win_Update_p, (void *win, void *clip, s32 flag));
RE_FUNC(0x00556C0D, s32, __cdecl, Gui_PollEvents_p, (void));
RE_FUNC(0x005A2DD0, s32, __cdecl, Crt_Vsprintf_p, (char *buf, const char *fmt, va_list args));

// the 1/40 screen metric (at least 16) used for the control sizes
static s32 ProgMetric(void)
{
    s32 m = g_guiRoot->screenRect.w * 8 / 0x140;
    return m < 0x10 ? 0x10 : m;
}

// 00557020: opens the bar. `colors` (default 0x63a4b0) is the colour / font record, `title` the window title, `a` / `b` the
// button text and its argument (no button when a == 0). Returns the record or 0.
void **__cdecl Dlg_ProgressOpen(const char *colors, const char *title, const char *a, s32 b)
{
    s32 v8 = ProgMetric();
    s32 v4 = ProgMetric() * 2;
    if (colors == 0)
        colors = (const char *)RE_ADDR(0x0063A4B0);
    v8 = Gui_MaxTextWidth_p(v8, a) + 8;
    v4 = Gui_MaxTextHeight_p(v4, a) + 8;
    void **rec = g_svcMemory_ProgMemSvc->Alloc(4 * sizeof(void *), (const char *)RE_ADDR(0x0063A764), 0x37);
    if (rec == 0)
        return 0;
    rec[1] = (void *)colors;
    rec[3] = 0;
    s32 sw = g_guiRoot->surfaceRect.w, sh = g_guiRoot->surfaceRect.h;
    s32 vc = sw * 3 / 5;
    s32 v10 = sh / 4;
    s32 x = sw / 2 - vc / 2;
    s32 y = sh / 2 - v10 / 2;
    s32 r = Win_CreateDialog_p(rec, 1, 0, x, y, vc, v10, (void *)RE_CODE(0x00568002), &rec[3], 0xb0003, colors, 0, title);
    if (r != 0)
        return 0;
    if (rec[0] != 0) {
        if (a != 0)
            Win_CreateButton_p(0, 0x14, rec[0], -2, -2, v4, v8, (void *)RE_CODE(0x00567FEC), &rec[3], 0x7002, colors, a, b);
        Win_Invalidate_p(rec[0], 0, 0);
        Win_Update_p(rec[0], 0, 0);
        return rec;
    }
    if (rec != 0)
        g_svcMemory_ProgMemSvc->Free(rec, (const char *)RE_ADDR(0x0063A78C), 0x52);
    return 0;
}
RE_HOOK(0x00557020, Dlg_ProgressOpen);

// 00557263: sets the caption (printf style) and the bar to cur / max; returns the cancel flag.
s32 __cdecl Dlg_ProgressUpdate(void **dlg, s32 cur, s32 max, const char *fmt, ...)
{
    char buf[0x20c];
    va_list ap;
    va_start(ap, fmt);
    Crt_Vsprintf_p(buf, fmt, ap);
    va_end(ap);
    GuiWindow *win = (GuiWindow *)dlg[0];
    u8 *clip = (u8 *)&win->surfaceRect;
    InsaneBitmap *bmp = win->surface;
    s32 wx = win->surfaceRect.x, wy = win->surfaceRect.y, ww = win->surfaceRect.w, wh = win->surfaceRect.h;
    u8 *style = (u8 *)dlg[1];
    if (cur < 0)
        cur = 0;
    if (cur > max)
        cur = max;
    Win_Invalidate_p(dlg[0], 0, 0);
    ((void(__cdecl *)(TextFont *, InsaneBitmap *, u8 *, s32, s32, s32, s32, s32, u8 *, const char *))g_svcText_slots[6])(
        g_guiFont, bmp, clip, wx + ww / 2, wy + 0x1e, style[4], style[2], 1, clip, buf);
    s32 m = ProgMetric();
    Bitmap_FillFrame(bmp, 0, wx + ww / 8, wy + wh / 2 - m / 2, ww * 3 / 4, m + 4, style[3], style[1], style[0]);
    m = ProgMetric();
    Bitmap_FillFrame(bmp, 0, wx + ww / 8 + 2, wy + wh / 2 - m / 2 + 2, (ww * 3 / 4 - 4) * cur / max, m, style[0],
                       style[1], style[3]);
    Win_Update_p(dlg[0], 0, 0);
    Gui_PollEvents_p();
    return (intptr_t)dlg[3];
}
RE_HOOK(0x00557263, Dlg_ProgressUpdate);
