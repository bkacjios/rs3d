// Libs/insane/source/window/dialog.c: the GUI module's dialog helpers (Dlg_*): string input wrappers, window
// procs of the small modal dialogs, progress window close. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "insane/insane.h"
#include "fett/fett.h"

typedef struct DlgMemSvc {   // GUI memory service (pointer at 0x72b54c)
    void *(*Alloc)(u32 size, const char *file, s32 line);
    void (*Free)(void *p, const char *file, s32 line);
} DlgMemSvc;

#define g_dlgMem RE_GLOBAL(0x0072B54C, DlgMemSvc *)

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
s32 __cdecl Dlg_StringProc(void *win, s32 msg, s32 a, s32 b, s32 key)
{
    if (msg == 3 && key == 0xd)
        *(s32 *)b = 1;
    return 2;
}
RE_HOOK(0x0055984E, Dlg_StringProc);

// 0055a1d3: window proc that stores the value of message 5 in a global (list chooser selection).
s32 __cdecl Dlg_ChooserProc(void *win, s32 msg, s32 a, s32 b)
{
    if (msg == 5)
        RE_GLOBAL(0x006CFC90, s32) = b;
    return 2;
}
RE_HOOK(0x0055A1D3, Dlg_ChooserProc);

// 0055d911: creates the text edit control inside a file dialog's window record (control kind 0x1a).
void __cdecl Dlg_CreateEditControl(void *unused, u8 *dlg)
{
    void **svc = RE_GLOBAL(0x0072B544, void **);
    *(s32 *)(dlg + 0x340) = ((s32(__cdecl *)(u8 *, s32, s32))svc[4])(dlg + 0x34, 0x1a, 0);
}
RE_HOOK(0x0055D911, Dlg_CreateEditControl);

// 005575d6: closes the progress window: destroys it and frees the progress record (0x94 bytes).
void __cdecl Dlg_ProgressClose(void **progress)
{
    Win_Destroy_r(progress);
    if (progress != 0)
        g_dlgMem->Free(progress, (const char *)0x0063A7B4, 0x94);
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

// List box item events (message 5). `ctx` is the owner dialog (callback +8, user data +0xc); `w` is the item
// window (5 = item size 0x5c) whose parent record (+0x50) keeps the callback (+0x1c), the first item (+0x24)
// and the last callback result (+0x2c).
static void Dlg_ListItemNotify(void *ctx, u8 *w)
{
    u8 *list = *(u8 **)(w + 0x50);
    if (*(void **)(list + 0x1c) != 0)
        *(s32 *)(list + 0x2c) = ((s32(__cdecl *)(s32, void *, s32))*(void **)(list + 0x1c))(
            *(s32 *)((u8 *)ctx + 8), (u8 *)ctx + 0xc, ((s32)w - *(s32 *)(list + 0x24)) / 0x5c);
}

// 005580de
s32 __cdecl Dlg_ListItemEvent(void *ctx, s32 msg, s32 a, s32 w)
{
    if (msg == 5)
        Dlg_ListItemNotify(ctx, (u8 *)w);
    return 0;
}
RE_HOOK(0x005580DE, Dlg_ListItemEvent);

// 0055807a and 005581c5 (identical): also store the extra value in the item's link (+4).
s32 __cdecl Dlg_ListItemEvent2(void *ctx, s32 msg, s32 a, s32 w, s32 value)
{
    if (msg == 5) {
        **(s32 **)((u8 *)w + 4) = value;
        Dlg_ListItemNotify(ctx, (u8 *)w);
    }
    return 0;
}
RE_HOOK(0x0055807A, Dlg_ListItemEvent2);
s32 __cdecl Dlg_ListItemEvent3(void *ctx, s32 msg, s32 a, s32 w, s32 value)
{
    if (msg == 5) {
        **(s32 **)((u8 *)w + 4) = value;
        Dlg_ListItemNotify(ctx, (u8 *)w);
    }
    return 0;
}
RE_HOOK(0x005581C5, Dlg_ListItemEvent3);

// 0055d679: message 5: scroll offset (+0x8128) = line height (+0x8130) * value; repaints the window.
s32 __cdecl Dlg_TextScrollEvent(void *ctx, s32 msg, s32 a, u8 *w, s32 value)
{
    if (msg != 5)
        return 2;
    u8 *ed = *(u8 **)(w + 0x4c);
    *(s32 *)(ed + 0x8128) = *(s32 *)(ed + 0x8130) * value;
    Win_Invalidate_r(w, 0, 0);
    Win_Update_r(w, 0, 0);
    return 1;
}
RE_HOOK(0x0055D679, Dlg_TextScrollEvent);

// 00561085: pads the text row `row` of the editor with spaces up to `n` characters.
void __cdecl WobEdit_PadRow(u8 *ed, s32 n, s32 row)
{
    char *s = (char *)WobEdit_Fn5611c8_r(ed + 0x5c, 0, row);
    s32 len = Crt_Strlen_w(s);
    if (n > len)
        Mem_Set_r(s + Crt_Strlen_w(s), 0x20, n - len);
}
RE_HOOK(0x00561085, WobEdit_PadRow);

RE_FUNC(0x0055D936, void, __cdecl, Dlg_TextEditorLayout_r, (u8 *w, u8 *ed));
RE_FUNC(0x005675FD, void, __cdecl, Win_ActivatePrevious_r, (void *win));
RE_FUNC(0x0059E470, s32, __cdecl, Crt_Sprintf_w, (char *dst, const char *fmt, ...));
typedef s32(__cdecl *DlgWinProc)(void *win, s32 msg, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f);

// 0055d8a4: message 5 of the text editor's scroll bar: stores the position through the pointer at +0x28 of the
// editor record, re-lays out and repaints.
s32 __cdecl Dlg_TextBarEvent(void *ctx, s32 msg, s32 a, u8 *w, s32 value)
{
    if (msg != 5)
        return 2;
    **(s32 **)(*(u8 **)(w + 0x4c) + 0x28) = value;
    Dlg_TextEditorLayout_r(w, *(u8 **)(w + 0x4c));
    Win_ActivatePrevious_r(w);
    Win_Invalidate_r(w, 0, 0);
    Win_Update_r(w, 0, 0);
    return 1;
}
RE_HOOK(0x0055D8A4, Dlg_TextBarEvent);

// 0055ad0b: message 5 of a number slider: value = base (+0xc) + position, shown as text "%ld" in the owner (+0x18).
s32 __cdecl Dlg_SliderEvent(void *ctx, s32 msg, s32 a, u8 *w, s32 position)
{
    char text[0x30];
    if (msg != 5)
        return 0;
    *(s32 *)(w + 8) = *(s32 *)(w + 0xc) + position;
    Crt_Sprintf_w(text, "%ld", *(s32 *)(w + 8));
    u8 *owner = *(u8 **)(w + 0x18);
    if (*(DlgWinProc *)(owner + 0x50) != 0)
        (*(DlgWinProc *)(owner + 0x50))(owner, 0xb, 0x17, 0, (s32)text, 0, 0, 0);
    return 2;
}
RE_HOOK(0x0055AD0B, Dlg_SliderEvent);
