// Libs/insane/source/window/dialog.c: the GUI module's dialog helpers (Dlg_*): string input wrappers, window
// procs of the small modal dialogs, progress window close. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/window/dialog.h"

typedef struct DlgMemSvc {   // GUI memory service (pointer at 0x72b54c)
    void *(*Alloc)(u32 size, const char *file, s32 line);
    void (*Free)(void *p, const char *file, s32 line);
} DlgMemSvc;

typedef struct GuiMemSvc GuiMemSvc;
RE_VAR(0x0072B54C, GuiMemSvc *, g_svcMemory);
#define g_svcMemory_DlgMemSvc RE_VIEW(DlgMemSvc *, g_svcMemory)

RE_FUNC(0x00559373, s32, __cdecl, Dlg_GetStringCore_r, (void *parent, const char *title, s32 maxLen, char *buf, char *initial, u32 flags));
RE_FUNC(0x00566ABD, void, __cdecl, Win_Destroy_r, (void **win));
RE_FUNC(0x0059ED00, s32, __cdecl, Crt_Strlen_w, (const char *s));

// 00559350: GUI+0x84: single line string input.
s32 __cdecl Dlg_GetString(void *parent, const char *title, s32 maxLen, char *buf, char *initial)
{
    return Dlg_GetStringCore_r(parent, title, maxLen, buf, initial, 0);
}
RE_HOOK(0x00559350, Dlg_GetString);

// 0055986d: same, input forced to upper case (flag 0x10000).
s32 __cdecl Dlg_GetStringUpper(void *parent, const char *title, s32 maxLen, char *buf, char *initial)
{
    return Dlg_GetStringCore_r(parent, title, maxLen, buf, initial, 0x10000);
}
RE_HOOK(0x0055986D, Dlg_GetStringUpper);

// 00559893: same, digits only (flag 0x200000).
s32 __cdecl Dlg_GetStringNumber(void *parent, const char *title, s32 maxLen, char *buf, char *initial)
{
    return Dlg_GetStringCore_r(parent, title, maxLen, buf, initial, 0x200000);
}
RE_HOOK(0x00559893, Dlg_GetStringNumber);

// 0055984e: window proc of the string input dialog: Return (key 0xd on msg 3) sets the "done" flag in a.
s32 __cdecl Dlg_StringProc(void *win, s32 msg, s32 a, intptr_t b, s32 key)
{
    if (msg == 3 && key == 0xd)
        *(s32 *)b = 1;
    return 2;
}
RE_HOOK(0x0055984E, Dlg_StringProc);

// 0055a1d3: window proc that stores the value of message 5 in a global (list chooser selection).
s32 __cdecl Dlg_ChooserProc(void *win, s32 msg, s32 a, intptr_t b)
{
    if (msg == 5)
        RE_GLOBAL(0x006CFC90, s32) = b;
    return 2;
}
RE_HOOK(0x0055A1D3, Dlg_ChooserProc);

// 005575d6: closes the progress window: destroys it and frees the progress record (0x94 bytes).
void __cdecl Dlg_ProgressClose(void **progress)
{
    Win_Destroy_r(progress);
    if (progress != 0)
        g_svcMemory_DlgMemSvc->Free(progress, (const char *)RE_ADDR(0x0063A7B4), 0x94);
}
RE_HOOK(0x005575D6, Dlg_ProgressClose);

// 005611b7
s32 __cdecl WobEdit_StrLen(const char *s)
{
    return Crt_Strlen_w(s);
}
RE_HOOK(0x005611B7, WobEdit_StrLen);

RE_FUNC(0x00566EE7, void, __cdecl, Win_Invalidate_r, (void *win, void *rect, s32 flag));
RE_FUNC(0x00567119, void, __cdecl, Win_Update_r, (void *win, void *clip, s32 flag));
RE_FUNC(0x00550B60, void, __cdecl, Mem_Set_r, (void *dst, u8 value, u32 n));
RE_FUNC(0x005611C8, u8 *, __cdecl, WobEdit_Fn5611c8_r, (u8 *p, s32 b, s32 c));

// Dialog item events (message 5): tells the callback of the dialog which item changed and keeps its result.
static void Dlg_ListItemNotify(GuiWindow *win, DlgItem *item)
{
    DlgTemplate *dlg = item->owner;
    if (dlg->callback != 0)
        dlg->result = dlg->callback(win->surface, &win->surfaceRect, item - dlg->items);
}

// 005580de
s32 __cdecl Dlg_ListItemEvent(void *ctx, s32 msg, s32 a, intptr_t w)
{
    if (msg == 5)
        Dlg_ListItemNotify(ctx, (DlgItem *)w);
    return 0;
}
RE_HOOK(0x005580DE, Dlg_ListItemEvent);

// 0055807a and 005581c5 (identical): also store the extra value where the item's `value` points.
s32 __cdecl Dlg_ListItemEvent2(void *ctx, s32 msg, s32 a, intptr_t w, s32 value)
{
    if (msg == 5) {
        *((DlgItem *)w)->value = value;
        Dlg_ListItemNotify(ctx, (DlgItem *)w);
    }
    return 0;
}
RE_HOOK(0x0055807A, Dlg_ListItemEvent2);
s32 __cdecl Dlg_ListItemEvent3(void *ctx, s32 msg, s32 a, intptr_t w, s32 value)
{
    if (msg == 5) {
        *((DlgItem *)w)->value = value;
        Dlg_ListItemNotify(ctx, (DlgItem *)w);
    }
    return 0;
}
RE_HOOK(0x005581C5, Dlg_ListItemEvent3);

// 00561085: pads the text row `row` of the editor with spaces up to `n` characters.
void __cdecl WobEdit_PadRow(WobEditCtl *ed, s32 n, s32 row)
{
    char *s = (char *)WobEdit_Fn5611c8_r((u8 *)ed->text, 0, row);
    s32 len = Crt_Strlen_w(s);
    if (n > len)
        Mem_Set_r(s + Crt_Strlen_w(s), 0x20, n - len);
}
RE_HOOK(0x00561085, WobEdit_PadRow);

RE_FUNC(0x0059E470, s32, __cdecl, Crt_Sprintf_w, (char *dst, const char *fmt, ...));

// 0055ad0b: message 5 of a number slider: value = lo + position, shown as text "%ld" in the number field.
s32 __cdecl Dlg_SliderEvent(void *ctx, s32 msg, s32 a, DlgValueRow *row, s32 position)
{
    char text[0x30];
    if (msg != 5)
        return 0;
    row->value = row->lo + position;
    Crt_Sprintf_w(text, "%ld", row->value);
    GuiWindow *field = row->field;
    if (field->proc != 0)
        field->proc(field, 0xb, 0x17, 0, (intptr_t)text, 0, 0, 0);
    return 2;
}
RE_HOOK(0x0055AD0B, Dlg_SliderEvent);
