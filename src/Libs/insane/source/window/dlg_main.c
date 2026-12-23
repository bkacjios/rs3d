// Libs/insane/source/window/dlg_main.c: the modal dialogs of the GUI service (GUI+0x70 .. +0x9c): item table dialogs
// (Dlg_Run), string input, message box, list pickers, multi line text, value dialog and file dialog. Every one opens a
// centred dialog window, adds its controls and then runs its own message loop (keyboard service GetKey, mouse service
// GetState, Gui_PostEvent) until Escape, a button flag or its own condition ends it. Decompiled from ROGUE SQUADRON.EXE
// v1.0 (assert path F:\btm\INSANE\source\WINDOW; Getedit.c is the text editor dialog).
//
// All of them take the colour table as the first argument (0 = GUI_DEFAULT_COLORS; the .tsv called it "parent"). The
// button size is computed with Gui_MaxTextWidth / Gui_MaxTextHeight, which measure with the swapped text service
// slots (see gui_text.c): the value from Gui_MaxTextWidth becomes the button HEIGHT, the one from Gui_MaxTextHeight the
// WIDTH. The "Okay" / "Cancel" buttons get the hotkeys 'o' (0x6f) / 'c' (0x63).
#include <stdarg.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Libs/insane/source/window/dialog.h"

#define DLG_SEND(w, msg, a, p1, p2, p3, p4) \
    ((w)->proc != 0 ? (w)->proc((w), (msg), (a), 0, (intptr_t)(p1), (intptr_t)(p2), (intptr_t)(p3), (intptr_t)(p4)) : 0)

#define DLG_FONT g_guiFont
RE_VAR(0x0072B500, GuiWindow *, g_dlgFileListWin);
RE_VAR_DEF(0x0072B500, 0x4, GuiWindow *, g_dlgFileListWin);
RE_VAR(0x0072B504, GuiWindow *, g_dlgFileNameWin);
RE_VAR_DEF(0x0072B504, 0x4, GuiWindow *, g_dlgFileNameWin);
// position and size the multi line text dialog (Dlg_EditText) had when it was closed last
#define g_dlgEditX RE_GLOBAL(0x006CFC80, s32)
#define g_dlgEditY RE_GLOBAL(0x006CFC84, s32)
#define g_dlgEditW RE_GLOBAL(0x006CFC88, s32)
#define g_dlgEditH RE_GLOBAL(0x006CFC8C, s32)
#define g_dlgLabelText2  RE_ARRAY(0x006CFCFC, const char)   // text of the 2nd label of a radio row, 100 bytes; the 1st is at 0x6cfc98 (g_dlgSplitText of dlg_value.c)
#define g_dlgLabelText3  RE_ARRAY(0x006CFD60, const char)
#define g_dlgLabelText4  RE_ARRAY(0x006CFDC4, const char)
#define g_dlgLabelText5  RE_ARRAY(0x006CFE28, const char)
#define g_dlgLabelText6  RE_ARRAY(0x006CFE8C, const char)
#define g_dlgLabelText7  RE_ARRAY(0x006CFEF0, const char)
#define g_dlgLabelText8  RE_ARRAY(0x006CFF54, const char)
#define g_dlgLabelText9  RE_ARRAY(0x006CFFB8, const char)
#define g_dlgLabelText10 RE_ARRAY(0x006D001C, const char)
#define g_dlgLabelText11 RE_ARRAY(0x006D0080, const char)
RE_VAR(0x0063A860, const char *[10], g_dlgRadioLabels);  // pointers to the 2nd .. 11th label of Dlg_ValueRadioNotify
RE_VAR(0x0063A8A8, const char *[3], g_dlgFileMenu);     // "Delete", "Rename", "New Folder"

// mouse service slots without a name: 3 = hide the cursor / start (called on opening), 5 = counterpart (on closing),
// 4 = called by the file dialog only
#define MOUSE_SLOT(n) ((void(__cdecl *)(void))(((void **)g_svcMouse)[n]))

RE_FUNC(0x0055EB00, s32, __cdecl, Dlg_TextEditor_r,
        (GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, intptr_t cookie, u32 flags,
         const GuiColors *colors, char *text, s32 size));

static inline s32 Dlg_Half(s32 v) { return v / 2; }

// reads keyboard and mouse for one pass of a dialog loop and hands them to the GUI; returns the key the keyboard gave
#define DLG_POLL(key, mx, my, mb)                              \
    key = g_svcKeyboard->GetKey(1);                            \
    g_svcMouse->GetState(&(mx), &(my), &(mb), 0)

// 00559373: single line string input (GUI +0x84 / +0x88 / +0x8c through Dlg_GetString / Upper / Number). The field has
// `flags` | 0x481 and `maxLen` characters; `initial` is its text; the typed text is copied to `buf` when the dialog is
// accepted. Returns 0 accepted, 1 cancelled / Escape.
s32 __cdecl Dlg_GetStringCore(const GuiColors *colors, const char *title, s32 maxLen, char *buf, const char *initial, u32 flags)
{
    s32 okFlag = 0, cancelFlag = 0;
    GuiWindow *win = 0, *field;
    s32 btnH = Dlg_Unit(), btnW = Dlg_Unit() * 2;
    const char *okText = "Okay", *cancelText = "Cancel";
    s32 okKey = 0x6f, cancelKey = 0x63;
    if (colors == 0)
        colors = GUI_DEFAULT_COLORS;
    btnH = Gui_MaxTextWidth(btnH, okText);
    btnH = Gui_MaxTextWidth(btnH, cancelText) + 8;
    btnW = Gui_MaxTextHeight(btnW, okText);
    btnW = Gui_MaxTextHeight(btnW, cancelText) + 8;
    MOUSE_SLOT(3)();
    s32 w = g_guiFontW * maxLen + Dlg_Unit() * 2;
    if (w > (g_guiRoot->surfaceRect.w * 4) / 5)
        w = (g_guiRoot->surfaceRect.w * 4) / 5;
    else if (w < g_guiRoot->surfaceRect.w / 2)
        w = g_guiRoot->surfaceRect.w / 2;
    s32 h = (g_guiRoot->surfaceRect.h / 4 + btnH) + Dlg_Unit();
    s32 x = g_guiRoot->surfaceRect.w / 2 - w / 2, y = g_guiRoot->surfaceRect.h / 2 - h / 2;
    s32 r = Win_CreateDialog(&win, 1, 0, x, y, w, h, DLG_NOTIFY_ACCEPT_ENTER, (intptr_t)&cancelFlag, 0xb000b, colors, 0, title);
    if (r != 0)
        return r;
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -2, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&okFlag, 0x7004, colors, okText, okKey);
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -4 - btnW, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&cancelFlag, 0x7002, colors,
                     cancelText, cancelKey);
    Win_CreateField(&field, 0x32, win, Dlg_Unit(), 0x190, -Dlg_Unit() * 2, Dlg_Unit() + 4, (GuiNotifyFn)RE_CODE(0x0055984E), (intptr_t)&okFlag,
                    flags | 0x481, colors, initial, maxLen);
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    s32 key, mx, my, mb;
    do {
        DLG_POLL(key, mx, my, mb);
        Gui_PostEvent(mx, my, mb, key);
    } while (key != 0x1b && okFlag == 0 && cancelFlag == 0);
    if (okFlag != 0)
        DLG_SEND(field, GMSG_COMMAND2, 0x18, buf, 0, 0, 0);
    Win_Destroy(&win);
    MOUSE_SLOT(5)();
    return okFlag == 0;
}
RE_HOOK(0x00559373, Dlg_GetStringCore);

// 005598c0 (GUI +0x80): message box with up to three buttons (text + hotkey each) and a printf style message. Returns 0 for
// the first button, 1 for the second, 2 for the third or Escape.
s32 __cdecl Dlg_MessageBox(const GuiColors *colors, const char *title, const char *btn1, const char *btn2, const char *btn3,
                           s32 key1, s32 key2, s32 key3, const char *fmt, ...)
{
    char text[0x204];
    s32 flag1 = 0, flag2 = 0, flag3 = 0;
    GuiWindow *win = 0;
    s32 btnH = Dlg_Unit(), btnW = Dlg_Unit() * 2;
    if (colors == 0)
        colors = GUI_DEFAULT_COLORS;
    MOUSE_SLOT(3)();
    va_list ap;
    va_start(ap, fmt);
    Dlg_Vsprintf(text, fmt, ap);
    va_end(ap);
    btnH = Gui_MaxTextWidth(btnH, btn1);
    btnH = Gui_MaxTextWidth(btnH, btn2);
    btnH = Gui_MaxTextWidth(btnH, btn3) + 8;
    btnW = Gui_MaxTextHeight(btnW, btn1);
    btnW = Gui_MaxTextHeight(btnW, btn2);
    btnW = Gui_MaxTextHeight(btnW, btn3) + 8;
    s32 textH = g_svcText->GetHeight(DLG_FONT, text);
    s32 textW = g_svcText->GetWidth(DLG_FONT, text);
    s32 w = (textW > btnW * 3 ? textW : btnW * 3) + Dlg_Unit() * 4;
    if (w > g_guiRoot->surfaceRect.w)
        w = g_guiRoot->surfaceRect.w;
    else if (w < (g_guiRoot->surfaceRect.w * 3) / 5)
        w = (g_guiRoot->surfaceRect.w * 3) / 5;
    s32 h = textH + btnH + Dlg_Unit() * 4;
    if (h > g_guiRoot->surfaceRect.h)
        h = g_guiRoot->surfaceRect.h;
    else if (h < g_guiRoot->surfaceRect.h / 3)
        h = g_guiRoot->surfaceRect.h / 3;
    s32 x = g_guiRoot->surfaceRect.w / 2 - w / 2, y = g_guiRoot->surfaceRect.h / 2 - h / 2;
    s32 r = Win_CreateDialog(&win, 1, 0, x, y, w, h, DLG_NOTIFY_ACCEPT_ENTER, (intptr_t)&flag2, 0xb000b, colors, 0, title);
    if (r != 0)
        return r;
    Win_CreatePicture(0, GCK_PUSH_BUTTON, win, 0x1f4, ((win->clientSurface.h - btnH) - textH) / 2, 1, 1, 0, 0, 0x4040, colors, text, 4,
                      2, 1);
    if (btn1 != 0)
        Win_CreateButton(0, GCK_PUSH_BUTTON, win, -6, -2, 0x14a, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&flag1, 0x7144, colors, btn1, key1);
    if (btn2 != 0)
        Win_CreateButton(0, GCK_PUSH_BUTTON, win, -0x151, -2, 0x14a, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&flag2, 0x7142, colors, btn2, key2);
    if (btn3 != 0)
        Win_CreateButton(0, GCK_PUSH_BUTTON, win, -0x29c, -2, 0x14a, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&flag3, 0x7142, colors, btn3, key3);
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    s32 key, mx, my, mb;
    do {
        DLG_POLL(key, mx, my, mb);
        Gui_PostEvent(mx, my, mb, key);
    } while (key != 0x1b && flag1 == 0 && flag2 == 0 && flag3 == 0);
    Win_Destroy(&win);
    MOUSE_SLOT(5)();
    return flag1 != 0 ? 0 : 2 - (flag2 != 0);
}
RE_HOOK(0x005598C0, Dlg_MessageBox);

// 00559eb0 (GUI +0x7c): list of buttons, one per name (hotkeys[i] or none); returns the index of the button pressed
// (set by Dlg_ChooserProc through g_dlgChosen), -1 for Escape.
s32 __cdecl Dlg_ChooseFromList(const GuiColors *colors, const char *title, s32 count, const char **names, const s32 *hotkeys)
{
    GuiWindow *win = 0;
    s32 done = 0;
    if (colors == 0)
        colors = GUI_DEFAULT_COLORS;
    MOUSE_SLOT(3)();
    g_dlgChosen = -1;
    s32 w = g_guiRoot->surfaceRect.w / 3;
    s32 tw = g_svcText->GetWidth(DLG_FONT, title);
    if (tw > w)
        w = tw;
    s32 itemH = Dlg_Unit();
    for (s32 i = 0; i < count; i++) {
        tw = g_svcText->GetWidth(DLG_FONT, names[i]);
        if (tw > w)
            w = tw;
        s32 th = g_svcText->GetHeight(DLG_FONT, names[i]);
        if (th > itemH)
            itemH = th;
    }
    itemH += 8;
    s32 width = w + 0x32;
    s32 height = itemH * count + Dlg_Unit() * 5;
    s32 x = g_guiRoot->surfaceRect.w / 2 - width / 2, y = g_guiRoot->surfaceRect.h / 2 - height / 2;
    s32 r = Win_CreateDialog(&win, 1, 0, x, y, width, height, DLG_NOTIFY_ACCEPT_ENTER, (intptr_t)&done, 0xb000b, colors, 0, title);
    if (r != 0)
        return r;
    s32 rowH = (win->clientSurface.h - 0xa) / count;
    for (s32 i = 0; i < count; i++)
        Win_CreateButton(0, GCK_PUSH_BUTTON, win, 0xa, i * rowH + 5, -0x14, rowH - 4, (GuiNotifyFn)RE_CODE(0x0055A1D3), i, 0x4403, colors,
                         names[i], hotkeys != 0 ? hotkeys[i] : 0);
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    s32 key, mx, my, mb;
    do {
        DLG_POLL(key, mx, my, mb);
        Gui_PostEvent(mx, my, mb, key);
    } while (done == 0 && key != 0x1b && g_dlgChosen < 0);
    Win_Destroy(&win);
    MOUSE_SLOT(5)();
    return g_dlgChosen;
}
RE_HOOK(0x00559EB0, Dlg_ChooseFromList);

// 005585a0 (GUI +0x94): list picker. `count` entries, getText(i) gives the text of entry i (`linesPerRow` lines per row),
// *selection is the entry shown selected and receives the choice. Up / Down / Page keys move the selection (the bar does not
// follow the keys, the original never updates it), Return accepts. Returns 0 accepted, 1 cancelled.
s32 __cdecl Dlg_ChooseFromListEx(const GuiColors *colors, const char *title, s32 count, s32 linesPerRow, s32 *selection,
                                 const char *(__cdecl *getText)(s32 index))
{
    s32 okFlag = 0, cancelFlag = 0;
    GuiWindow *win = 0;
    DlgListBox list;
    s32 btnH = Dlg_Unit(), btnW = Dlg_Unit() * 2;
    const char *okText = "Okay", *cancelText = "Cancel";
    if (colors == 0)
        colors = GUI_DEFAULT_COLORS;
    btnH = Gui_MaxTextWidth(btnH, okText);
    btnH = Gui_MaxTextWidth(btnH, cancelText) + 8;
    btnW = Gui_MaxTextHeight(btnW, okText);
    btnW = Gui_MaxTextHeight(btnW, cancelText) + 8;
    list.first = 0;
    list.visible = 10;
    list.count = count;
    list.getText = getText;
    list.colors = (const u8 *)colors;
    list.selected = *selection > count - 1 ? count - 1 : (*selection < 0 ? 0 : *selection);
    MOUSE_SLOT(3)();
    s32 w = (g_guiRoot->surfaceRect.w * 4) / 5, h = (g_guiRoot->surfaceRect.h * 4) / 5; // surfaceRect, not screenRect (Dlg_Unit uses screenRect)
    s32 x = g_guiRoot->surfaceRect.w / 2 - w / 2, y = g_guiRoot->surfaceRect.h / 2 - h / 2;
    s32 r = Win_CreateDialog(&win, 1, 0, x, y, w, h, DLG_NOTIFY_ACCEPT_ENTER, (intptr_t)&cancelFlag, 0xb000b, colors, 0, title);
    if (r != 0)
        return r;
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -2, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&okFlag, 0x7004, colors, okText, 0x6f);
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -4 - btnW, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&cancelFlag, 0x7002, colors,
                     cancelText, 0x63);
    Win_CreateLabel(&list.window, 0xa, win, 2, 2, -0xa - Dlg_Unit(), -btnH - 6, (GuiNotifyFn)RE_CODE(0x00558C88), (intptr_t)&list, 0x4c01);
    list.rowH = linesPerRow * g_guiFontH + 2;
    list.visible = list.window->surfaceRect.h / list.rowH;
    s32 pageDen = list.visible > count ? list.visible : count;
    s32 maxPos = count - list.visible >= 0 ? count - list.visible : 0;
    Win_CreateScrollBar(0, 0x29, win, -2, 2, Dlg_Unit() + 4, -6 - btnH, (GuiNotifyFn)RE_CODE(0x00558BFC), (intptr_t)&list, 0x5800, colors,
                        list.first, maxPos, list.visible, pageDen, 1);
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    s32 key, mx, my, mb;
    do {
        DLG_POLL(key, mx, my, mb);
        if (Gui_PostEvent(mx, my, mb, key) != 0) {
            switch (key) {
            case 0x148: // up
                if (list.selected > 0) {
                    list.selected--;
                    if (list.selected >= list.first + list.visible)
                        list.first = list.selected - list.visible + 1;
                    if (list.selected < list.first)
                        list.first = list.selected;
                }
                Win_Invalidate(list.window, 0, 0);
                Win_Update(list.window, 0, 0);
                break;
            case 0x150: // down
                if (list.selected < count - 1) {
                    list.selected++;
                    if (list.selected >= list.first + list.visible)
                        list.first = list.selected - list.visible + 1;
                    if (list.selected < list.first)
                        list.first = list.selected;
                }
                Win_Invalidate(list.window, 0, 0);
                Win_Update(list.window, 0, 0);
                break;
            case 0x149: // page up
                list.first -= list.visible;
                if (list.first < 0)
                    list.first = 0;
                if (list.selected >= list.first + list.visible)
                    list.selected = list.first + list.visible - 1;
                Win_Invalidate(list.window, 0, 0);
                Win_Update(list.window, 0, 0);
                break;
            case 0x151: // page down
                list.first += list.visible;
                if (list.first > count - list.visible)
                    list.first = count - list.visible;
                if (list.first < 0)
                    list.first = 0;
                if (list.selected < list.first)
                    list.selected = list.first;
                Win_Invalidate(list.window, 0, 0);
                Win_Update(list.window, 0, 0);
                break;
            case 0xd:
                okFlag = 1;
                break;
            }
        }
    } while (key != 0x1b && okFlag == 0 && cancelFlag == 0);
    Win_Destroy(&win);
    if (okFlag != 0)
        *selection = list.selected;
    MOUSE_SLOT(5)();
    return okFlag == 0;
}
RE_HOOK(0x005585A0, Dlg_ChooseFromListEx);

// 00558f20 (GUI +0x90): multi line text edit in a window that remembers its place (g_dlgEdit*; 7/8 of the screen the first
// time). `text` is the text (or *textPtr when text is 0); on accept the old buffer *textPtr is freed (assert path
// Getedit.c line 0x82) and the editor writes the new one there (message 0xd / 0x19). Returns 0 accepted, 1 cancelled.
s32 __cdecl Dlg_EditText(const GuiColors *colors, const char *title, s32 maxLen, char **textPtr, char *text)
{
    s32 okFlag = 0, cancelFlag = 0;
    GuiWindow *win = 0, *editor;
    s32 btnH = Dlg_Unit(), btnW = Dlg_Unit() * 2;
    const char *okText = "Okay", *cancelText = "Cancel";
    if (colors == 0)
        colors = GUI_DEFAULT_COLORS;
    btnH = Gui_MaxTextWidth(btnH, okText);
    btnH = Gui_MaxTextWidth(btnH, cancelText) + 8;
    btnW = Gui_MaxTextHeight(btnW, okText);
    btnW = Gui_MaxTextHeight(btnW, cancelText) + 8;
    MOUSE_SLOT(3)();
    if (g_dlgEditW == 0 || g_dlgEditX + g_dlgEditW > g_guiRoot->surfaceRect.w || g_dlgEditH == 0 ||
        g_dlgEditY + g_dlgEditH > g_guiRoot->surfaceRect.h) {
        g_dlgEditW = (g_guiRoot->surfaceRect.w * 7) / 8;
        g_dlgEditH = (g_guiRoot->surfaceRect.h * 7) / 8;
        g_dlgEditX = g_guiRoot->surfaceRect.w / 2 - g_dlgEditW / 2;
        g_dlgEditY = g_guiRoot->surfaceRect.h / 2 - g_dlgEditH / 2;
    }
    s32 r = Win_CreateDialog(&win, 1, 0, g_dlgEditX, g_dlgEditY, g_dlgEditW, g_dlgEditH, DLG_NOTIFY_ACCEPT_ENTER, (intptr_t)&cancelFlag,
                             0xb000b, colors, 0, title);
    if (r != 0)
        return r;
    char *shown = text != 0 ? text : *textPtr;
    Dlg_TextEditor_r(&editor, 0x3c, win, 2, 2, -4, -btnH - 4, 0, (intptr_t)&okFlag, 0x4c01, colors, shown, maxLen);
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -2, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&okFlag, 0x7004, colors, okText, 0x6f);
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -4 - btnW, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&cancelFlag, 0x7002, colors,
                     cancelText, 0x63);
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    s32 key, mb;
    do {
        key = g_svcKeyboard->GetKey(1);
        g_svcMouse->GetState(&g_dlgEditX, &g_dlgEditY, &mb, 0); // the mouse position goes straight into the saved place
        Gui_PostEvent(g_dlgEditX, g_dlgEditY, mb, key);
    } while (key != 0x1b && okFlag == 0 && cancelFlag == 0);
    if (okFlag != 0 && textPtr != 0) {
        if (*textPtr != 0)
            g_svcMemory->Free(*textPtr, "F:\\btm\\INSANE\\source\\WINDOW\\Getedit.c", 0x82);
        *textPtr = 0;
        DLG_SEND(editor, 0xd, 0x19, textPtr, 0, 0, 0);
    }
    g_dlgEditW = win->screenRect.w;
    g_dlgEditH = win->screenRect.h;
    g_dlgEditX = win->screenRect.x;
    g_dlgEditY = win->screenRect.y;
    Win_Destroy(&win);
    MOUSE_SLOT(5)();
    return okFlag == 0;
}
RE_HOOK(0x00558F20, Dlg_EditText);

// 00557610 (GUI +0x98): dialog from a template table (DlgTemplate with `count` DlgItem records). Item kinds: 0 button,
// 1 number slider (a "#" button to type the value, a scroll bar and the text with the value), 2 radio group, 4 choice,
// 6 caption, 7 frame, 8 text field; kinds 3 and 5 make no control. The item callbacks (dlg_value.c, dialog.c) set
// template->result: 1 / 2 end the dialog, 3 re-reads every control from its value, 4 only repaints. Returns 0 when the
// dialog ended by "Okay" or result 1, else 1 (Cancel, Escape, result 2).
s32 __cdecl Dlg_Run(const GuiColors *colors, DlgTemplate *t)
{
    s32 okFlag = 0, cancelFlag = 0;
    GuiWindow *win = 0;
    s32 btnH = Dlg_Unit(), btnW = Dlg_Unit() * 2;
    const char *okText = "Okay", *cancelText = "Cancel";
    s32 okKey = 0x6f, cancelKey = 0x63;
    if (colors == 0)
        colors = GUI_DEFAULT_COLORS;
    btnH = Gui_MaxTextWidth(btnH, okText);
    btnH = Gui_MaxTextWidth(btnH, cancelText) + 8;
    btnW = Gui_MaxTextHeight(btnW, okText);
    btnW = Gui_MaxTextHeight(btnW, cancelText) + 8;
    MOUSE_SLOT(3)();
    s32 r = Win_CreateDialog(&win, 1, 0, t->x, t->y, t->w, t->h, DLG_NOTIFY_ACCEPT_ENTER, (intptr_t)&cancelFlag, 0xb0009, colors, 0, t->title);
    if (r != 0)
        return r;
    t->window = win;
    for (s32 i = 0; i < t->count; i++) {
        DlgItem *it = &t->items[i];
        it->label = 0;
        it->control = 0;
        it->owner = t;
        it->colors = colors;
        it->flags |= 0x4000;
        switch (it->kind) {
        case 1: {
            Win_CreateButton(&it->label, GCK_PUSH_BUTTON, win, it->x, it->y, Dlg_Unit(), it->h, (GuiNotifyFn)RE_CODE(0x005583C2), (intptr_t)it,
                             it->flags, colors, "#", 0);
            s32 pg = it->max - it->min + 1;
            Win_CreateScrollBar(&it->control, 0x28, win, it->x + Dlg_Unit(), it->y, it->w - Dlg_Unit(), it->h, (GuiNotifyFn)RE_CODE(0x00558229),
                                (intptr_t)it, it->flags | 0x10, colors, *it->value - it->min, it->max - it->min, 1, pg > 10 ? 10 : pg, 1);
            break;
        }
        case 4:
            Win_CreateChoice(&it->control, 0x1f, win, it->x, it->y, it->w, it->h, (GuiNotifyFn)RE_CODE(0x0055807A), (intptr_t)it, it->flags, colors,
                             "\x1c", 0, it->choices, it->choiceCount, it->keys);
            DLG_SEND(it->control, GMSG_COMMAND, 0x14, *it->value, 0, 0, 0);
            if (it->text != 0 && *it->text != 0)
                Win_CreatePicture(&it->label, 0x64, win, it->labelX, it->labelY, 1, 1, 0, (intptr_t)it, 0x4000, colors, it->text, 4, 1, 0);
            break;
        case 0:
            Win_CreateButton(&it->control, GCK_PUSH_BUTTON, win, it->x, it->y, it->w, it->h, (GuiNotifyFn)RE_CODE(0x005580DE), (intptr_t)it, it->flags,
                             colors, it->text, it->key);
            break;
        case 8:
            Win_CreateField(&it->control, 0x32, win, it->x, it->y, it->w, it->h, (GuiNotifyFn)RE_CODE(0x00558137), (intptr_t)it, it->flags, colors,
                            (const char *)it->value, it->max);
            if (it->text != 0 && *it->text != 0)
                Win_CreatePicture(&it->label, 0x64, win, it->labelX, it->labelY, 1, 1, 0, (intptr_t)it, 0x4000, colors, it->text, 4, 1, 0);
            break;
        case 2:
            Win_CreateRadioGroup(&it->control, 0x5a, win, it->x, it->y, it->w, it->h, (GuiNotifyFn)RE_CODE(0x005581C5), (intptr_t)it, it->flags,
                                 colors, it->text, it->key, it->choices, it->choiceCount, (intptr_t)it->keys, *it->value);
            break;
        case 6:
            Win_CreatePicture(0, 0x64, win, it->x, it->y, it->w, it->h, 0, (intptr_t)it, 0x4000, colors, it->text, 4, 1, it->flags);
            break;
        case 7:
            Win_CreateFrame(0, 0x6e, win, it->x, it->y, it->w, it->h, 0, (intptr_t)it, 0x4000, colors, 3, 1, 0);
            break;
        }
    }
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -2, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&okFlag, 0x7004, colors, okText, okKey);
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -4 - btnW, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&cancelFlag, 0x7002, colors,
                     cancelText, cancelKey);
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    s32 key, mx, my, mb;
    do {
        DLG_POLL(key, mx, my, mb);
        t->result = 0;
        Gui_PostEvent(mx, my, mb, key);
        if (t->result == 3) {
            for (s32 i = 0; i < t->count; i++) {
                DlgItem *it = &t->items[i];
                switch (it->kind) {
                case 1: {
                    DLG_SEND(it->control, GMSG_COMMAND, 0xf, *it->value - it->min, it->max - it->min, 0, 0);
                    s32 pg = it->max - it->min + 1;
                    DLG_SEND(it->control, GMSG_COMMAND, 0x10, 1, pg > 10 ? 10 : pg, 0, 0);
                    break;
                }
                case 4:
                    DLG_SEND(it->control, GMSG_COMMAND, 0x14, *it->value, 0, 0, 0);
                    break;
                case 8:
                    DLG_SEND(it->control, GMSG_COMMAND, 0x17, it->value, 0, 0, 0);
                    break;
                case 2:
                    DLG_SEND(it->control, GMSG_COMMAND, 0x15, *it->value, it->choiceCount, 0, 0);
                    break;
                }
            }
        }
        if (t->result == 3 || t->result == 4) {
            Win_Invalidate(win, 0, 0);
            Win_Update(win, 0, 0);
        }
    } while (t->result != 1 && t->result != 2 && key != 0x1b && okFlag == 0 && cancelFlag == 0);
    Win_Destroy(&win);
    MOUSE_SLOT(5)();
    return !(t->result == 1 || okFlag != 0);
}
RE_HOOK(0x00557610, Dlg_Run);

// 0055a1f0 (GUI +0x78): value dialog: `count` (at most 10) groups of (text, int *value, lo, hi). hi > 0: a number row, a
// text, an input field and a scroll bar for lo .. hi; otherwise a radio row whose labels are the TAB separated parts of
// `text` (-hi + lo + 1 buttons; hi == 0 is a number row in the size computation but a radio row when built).
// Tab / Return in a field move on; Return elsewhere accepts. Returns 0 accepted, 1 cancelled.
s32 __cdecl Dlg_ValueDialog(const GuiColors *colors, const char *title, s32 count, ...)
{
    DlgValueRow rows[10];
    s32 okFlag = 0, cancelFlag = 0;
    GuiWindow *win = 0;
    s32 btnH = Dlg_Unit(), btnW = Dlg_Unit() * 2;
    const char *okText = "Okay", *cancelText = "Cancel";
    if (colors == 0)
        colors = GUI_DEFAULT_COLORS;
    btnH = Gui_MaxTextWidth(btnH, okText);
    btnH = Gui_MaxTextWidth(btnH, cancelText) + 8;
    btnW = Gui_MaxTextHeight(btnW, okText);
    btnW = Gui_MaxTextHeight(btnW, cancelText) + 8;
    MOUSE_SLOT(3)();
    if (count > 10)
        count = 10;
    va_list ap;
    va_start(ap, count);
    s32 h = btnH + 0xc;
    for (s32 i = 0; i < count; i++) {
        DlgValueRow *row = &rows[i];
        row->text = va_arg(ap, const char *);
        row->valuePtr = va_arg(ap, s32 *);
        row->lo = va_arg(ap, s32);
        row->hi = va_arg(ap, s32);
        row->value = *row->valuePtr;
        if (row->hi >= 0) {
            row->textH = g_svcText->GetHeight(DLG_FONT, row->text);
            row->rowH = row->textH + Dlg_Unit() + 2;
            h += row->rowH;
        } else {
            row->textH = g_svcText->GetHeight(DLG_FONT, row->text);
            row->rowH = row->textH + (row->lo - row->hi + 2) * Dlg_Unit() - 8;
            h += row->rowH;
        }
    }
    va_end(ap);
    if (h < btnH * 4)
        h = btnH * 4;
    s32 w = g_guiRoot->surfaceRect.w / 3 + btnW + 0x46;
    s32 x = g_guiRoot->surfaceRect.w / 2 - w / 2, y = g_guiRoot->surfaceRect.h / 2 - h / 2;
    s32 r = Win_CreateDialog(&win, 1, 0, x, y, w, h, DLG_NOTIFY_ACCEPT_ENTER, (intptr_t)&cancelFlag, 0xb000b, colors, 0, title);
    if (r != 0)
        return r;
    s32 cursorY = 2;
    GuiWindow *first = win;
    s32 prev = -1;
    for (s32 i = 0; i < count; i++) {
        DlgValueRow *row = &rows[i];
        row->next = win;
        if (row->hi > 0) {
            char num[0x30];
            Win_CreatePicture(0, 0x64, win, 0xa, cursorY, 1, 1, 0, (intptr_t)row, 0x4000, colors, row->text, 4, 2, 0);
            Dlg_Sprintf(num, "%ld", row->value);
            s32 fieldW = ((w - btnW - 0x14) + (((w - btnW - 0x14) >> 31) & 3)) >> 2;
            Win_CreateField(&row->field, 0x32, win, 0xa, cursorY + row->textH, fieldW, Dlg_Unit(), (GuiNotifyFn)RE_CODE(0x0055AE7E), (intptr_t)row,
                            (prev < 0) | 0x24000, colors, num, 0xa);
            Win_CreateScrollBar(&row->scroll, 0x28, win, fieldW + 0xf, cursorY + row->textH, (w - btnW + w - btnW - 0x28) / 3, Dlg_Unit(),
                                (GuiNotifyFn)RE_CODE(0x0055AD0B), (intptr_t)row, 0x4000, colors, row->value - row->lo, row->hi - row->lo, 1, 0x14, 1);
            if (prev >= 0)
                rows[prev].next = row->field;
            else
                first = row->field;
            prev = i;
        } else {
            Win_CreateRadioGroup(0, 0x5a, win, 0xa, cursorY - 3, w - btnW - 0x28, row->rowH + 5, (GuiNotifyFn)RE_CODE(0x0055AD8C), (intptr_t)row,
                                 0x4002, colors, (const char *)RE_ADDR(0x006CFC98), 0, g_dlgRadioLabels, -row->hi + row->lo + 1, 0,
                                 row->value + row->lo);
        }
        cursorY += row->rowH;
    }
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -2, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&okFlag, 0x7004, colors, okText, 0x6f);
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -2, -2 - btnH, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&cancelFlag, 0x7002, colors,
                     cancelText, 0x63);
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    s32 key, mx, my, mb;
    do {
        key = g_svcKeyboard->GetKey(1);
        g_svcMouse->GetState(&mx, &my, &mb, 0);
        key = Gui_PostEvent(mx, my, mb, key); // the original goes on with the value Gui_PostEvent returns
        if (key == 0xd)
            okFlag = 1;
        else if (key == 9)
            DLG_SEND(first, 0xe, 0, 0, 0, 0, 0);
    } while (key != 0x1b && okFlag == 0 && cancelFlag == 0);
    if (okFlag != 0) {
        for (s32 i = 0; i < count; i++) {
            if (rows[i].hi > 0)
                Dlg_ValueApply(&rows[i]);
            *rows[i].valuePtr = rows[i].value;
        }
    }
    Win_Destroy(&win);
    MOUSE_SLOT(5)();
    return okFlag == 0;
}
RE_HOOK(0x0055A1F0, Dlg_ValueDialog);

// 0055b5e3: the "File" menu button of the file dialog (cookie = the file list window): message 5 with the entry chosen:
// 0 Delete the selected file (after a Yes / No box), 1 Rename it (string input), 2 make a New Folder. Each asks the list
// for the directory (message 0xc / 0x1a) and the selected name (0x1b) and sets the directory afterwards (0xb / 0x16, which
// reads it again). Returns 2 for message 5, else 0.
s32 __cdecl Dlg_FileMenuNotify(GuiWindow *win, s32 msg, s32 a, GuiWindow *list, s32 item)
{
    (void)win; (void)a;
    char name[0x40], dir[0xc8], path[0x108], path2[0x108];
    if (msg != GMSG_NOTIFY)
        return 0;
    switch (item) {
    case 0:
        DLG_SEND(list, GMSG_COMMAND2, 0x1b, name, 0, 0, 0);
        DLG_SEND(list, GMSG_COMMAND2, 0x1a, dir, 0, 0, 0);
        if (name[0] != 0 && Dlg_MessageBox(0, "Confirmation", "Yes", "No", 0, 0x79, 0x6e, 0, "Delete Selected File?") == 0) {
            Dlg_Sprintf(path, "%s%s", dir, name);
            g_svcDirectory->Remove(path);
            DLG_SEND(list, GMSG_COMMAND, 0x16, dir, 0, 0, 0);
        }
        break;
    case 1:
        DLG_SEND(list, GMSG_COMMAND2, 0x1b, name, 0, 0, 0);
        DLG_SEND(list, GMSG_COMMAND2, 0x1a, dir, 0, 0, 0);
        Dlg_Sprintf(path, "%s%s", dir, name);
        if (name[0] != 0 && Dlg_GetString(0, "Rename", 0x40, name, name) == 0) {
            Dlg_Sprintf(path2, "%s%s", dir, name);
            g_svcDirectory->Rename(path, path2);
            DLG_SEND(list, GMSG_COMMAND, 0x16, dir, 0, 0, 0);
        }
        break;
    case 2:
        DLG_SEND(list, GMSG_COMMAND2, 0x1b, name, 0, 0, 0);
        DLG_SEND(list, GMSG_COMMAND2, 0x1a, dir, 0, 0, 0);
        if (Dlg_GetString(0, "New Folder", 0x40, name, "Empty") == 0) {
            Dlg_Sprintf(path, "%s%s", dir, name);
            ((s32(__cdecl *)(const char *))((void **)g_svcDirectory)[8])(path); // directory service +0x20: create directory
            DLG_SEND(list, GMSG_COMMAND, 0x16, dir, 0, 0, 0);
        }
        break;
    }
    return 2;
}
RE_HOOK(0x0055B5E3, Dlg_FileMenuNotify);

// 0055af00 (GUI +0x74): file dialog: a name field at the bottom, the file list (Win_CreateFileList, kind 0x46) with the File
// menu (Delete / Rename / New Folder), Okay and Cancel. `dirOut` / `nameOut` receive the directory and the file name
// when accepted (either may be 0); `dirIn` / `nameIn` are the initial ones. Returns 0 accepted, 1 cancelled.
s32 __cdecl Dlg_FileDialog(const GuiColors *colors, const char *title, char *dirOut, char *nameOut, DlgFileFilter *filter,
                           const char *dirIn, const char *nameIn)
{
    s32 okFlag = 0, cancelFlag = 0;
    GuiWindow *win = 0;
    char name[0x40];
    s32 btnH = Dlg_Unit(), btnW = Dlg_Unit() * 2;
    const char *okText = "Okay", *cancelText = "Cancel";
    if (colors == 0)
        colors = GUI_DEFAULT_COLORS;
    btnH = Gui_MaxTextWidth(btnH, okText);
    btnH = Gui_MaxTextWidth(btnH, cancelText) + 8;
    btnW = Gui_MaxTextHeight(btnW, okText);
    btnW = Gui_MaxTextHeight(btnW, cancelText) + 8;
    MOUSE_SLOT(3)();
    s32 w = g_guiRoot->surfaceRect.w / 2 + 0x68, h = (g_guiRoot->surfaceRect.h * 5) / 6;
    s32 x = g_guiRoot->surfaceRect.w / 2 - w / 2, y = g_guiRoot->surfaceRect.h / 2 - h / 2;
    s32 r = Win_CreateDialog(&win, 1, 0, x, y, w, h, DLG_NOTIFY_ACCEPT_ENTER, (intptr_t)&cancelFlag, 0xb000b, colors, 0, title);
    if (r != 0)
        return r;
    name[0] = 0;
    MOUSE_SLOT(4)();
    Win_CreateField(&g_dlgFileNameWin, 0x32, win, btnW + 4, -2, -btnW - btnW - 8, btnH, (GuiNotifyFn)RE_CODE(0x0055B996), (intptr_t)&okFlag, 0x6400,
                    colors, name, 0x40);
    Win_CreateFileList(&g_dlgFileListWin, 0x46, win, 2, Dlg_Unit() + 4, -4, (-btnH - 4) - Dlg_Unit() - 2, (GuiNotifyFn)RE_CODE(0x0055B4EE),
                       (intptr_t)&okFlag, 0x4c05, colors, filter);
    Win_CreateChoice(0, GCK_PUSH_BUTTON, win, 2, 2, btnW, Dlg_Unit(), (GuiNotifyFn)RE_CODE(0x0055B5E3), (intptr_t)g_dlgFileListWin, 0x4000, colors,
                     "File", 0x4066, g_dlgFileMenu, 3, 0);
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, -2, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&okFlag, 0x7004, colors, okText, 0x6f);
    Win_CreateButton(0, GCK_PUSH_BUTTON, win, 2, -2, btnW, btnH, DLG_NOTIFY_ACCEPT_DEFAULT, (intptr_t)&cancelFlag, 0x6002, colors, cancelText,
                     0x63);
    MOUSE_SLOT(5)(); // called once here (the cursor comes back while the dialog is filled) and once at the end
    if (nameIn != 0 || dirIn != 0) {
        DLG_SEND(g_dlgFileListWin, GMSG_COMMAND, 0x16, dirIn, nameIn, 0, 0);
        if (nameIn != 0) {
            Dlg_Strcpy(name, nameIn);
            DLG_SEND(g_dlgFileNameWin, GMSG_COMMAND, 0x17, nameIn, 0, 0, 0);
        }
    }
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    s32 key, mx, my, mb;
    do {
        DLG_POLL(key, mx, my, mb);
        if (Gui_PostEvent(mx, my, mb, key) == 0xd)
            okFlag = 1;
    } while (key != 0x1b && okFlag == 0 && cancelFlag == 0);
    if (okFlag != 0) {
        if (dirOut != 0)
            DLG_SEND(g_dlgFileListWin, GMSG_COMMAND2, 0x1a, dirOut, 0, 0, 0);
        if (nameOut != 0)
            DLG_SEND(g_dlgFileNameWin, GMSG_COMMAND2, 0x18, nameOut, 0, 0, 0);
    }
    Win_Destroy(&win);
    MOUSE_SLOT(5)();
    return okFlag == 0;
}
RE_HOOK(0x0055AF00, Dlg_FileDialog);

RE_VAR_DATA(0x0063A860, 0x28, const char *[10], g_dlgRadioLabels,
{
    g_dlgLabelText2,
    g_dlgLabelText3,
    g_dlgLabelText4,
    g_dlgLabelText5,
    g_dlgLabelText6,
    g_dlgLabelText7,
    g_dlgLabelText8,
    g_dlgLabelText9,
    g_dlgLabelText10,
    g_dlgLabelText11,
});

RE_VAR_DATA(0x0063A8A8, 0xc, const char *[3], g_dlgFileMenu, {"Delete", "Rename", "New Folder"});
