// Libs/insane/source/window/gui.c: the GUI module ("LECMODULE=insane_gui"): service acquisition, the
// screen bitmap, and the event pump that routes mouse and key input to the window tree.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (assert path F:\btm\INSANE\source\WINDOW\Window.c).
//
// Window proc messages sent from here: 1 mouse down, 2 mouse move, 3 key, 0xf mouse up.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/window/dialog.h"

RE_VAR(0x0072B520, TextFont *, g_guiFont);  // font set of the text service (not a bitmap)
RE_VAR_DEF(0x0072B520, 0x4, TextFont *, g_guiFont);
RE_VAR(0x0072B52C, GuiWindow *, g_guiRoot);
RE_VAR(0x0072B530, GuiWindow *, g_guiFocus);  // window that gets key input
RE_VAR_DEF(0x0072B530, 0x4, GuiWindow *, g_guiFocus);
RE_VAR(0x0072B534, GuiWindow *, g_guiCapture);  // window that gets mouse input (0 = root)
RE_VAR_DEF(0x0072B534, 0x4, GuiWindow *, g_guiCapture);
RE_VAR(0x0072B538, char *, g_clipRows);
RE_VAR(0x0072B540, GuiBitmapSvc *, g_svcBitmap);
RE_VAR_DEF(0x0072B540, 0x4, GuiBitmapSvc *, g_svcBitmap);
#define g_svcBitmap_slots RE_VIEW(void**, g_svcBitmap)
typedef struct DirectoryVtbl DirectoryVtbl;
RE_VAR(0x0072B544, DirectoryVtbl *, g_svcDirectory);
RE_VAR_DEF(0x0072B544, 0x4, DirectoryVtbl *, g_svcDirectory);
#define g_svcDirectory_slots RE_VIEW(void**, g_svcDirectory)
RE_VAR(0x0072B548, GuiKeySvc *, g_svcKeyboard);
RE_VAR_DEF(0x0072B548, 0x4, GuiKeySvc *, g_svcKeyboard);
#define g_svcKeyboard_slots RE_VIEW(void**, g_svcKeyboard)
RE_VAR(0x0072B54C, GuiMemSvc *, g_svcMemory);
RE_VAR_DEF(0x0072B54C, 0x4, GuiMemSvc *, g_svcMemory);
#define g_svcMemory_slots RE_VIEW(void**, g_svcMemory)
RE_VAR(0x0072B550, GuiMouseSvc *, g_svcMouse);
RE_VAR_DEF(0x0072B550, 0x4, GuiMouseSvc *, g_svcMouse);
#define g_svcMouse_slots RE_VIEW(void**, g_svcMouse)
typedef struct TextVtbl TextVtbl;
RE_VAR(0x0072B554, TextVtbl *, g_svcText);
RE_VAR_DEF(0x0072B554, 0x4, TextVtbl *, g_svcText);
#define g_svcText_slots RE_VIEW(void**, g_svcText)
RE_VAR(0x0072B558, GuiTimerSvc *, g_svcTimer);
RE_VAR_DEF(0x0072B558, 0x4, GuiTimerSvc *, g_svcTimer);
#define g_svcTimer_slots RE_VIEW(void**, g_svcTimer)
RE_VAR(0x0072B55C, GuiVideoSvc *, g_svcVideo);
RE_VAR_DEF(0x0072B55C, 0x4, GuiVideoSvc *, g_svcVideo);
#define g_svcVideo_slots RE_VIEW(void**, g_svcVideo)
RE_VAR(0x0072B560, LecShareHost *, g_guiHost);
RE_VAR_DEF(0x0072B560, 0x4, LecShareHost *, g_guiHost);
RE_VAR(0x006CFC6C, void *, g_guiParam);
RE_VAR_DEF(0x006CFC6C, 0x4, void *, g_guiParam);
#define g_guiRefs RE_GLOBAL(0x006CFC70, s32)
#define g_lastButtons RE_GLOBAL(0x006CFC74, s32)
#define g_lastY RE_GLOBAL(0x006CFC78, s32)
#define g_lastX RE_GLOBAL(0x006CFC7C, s32)

RE_VAR(0x0063A3C0, void *[4], g_guiModuleTable);
RE_VAR(0x0063A3D0, void *[42], g_guiTable);        // GUI=insane (GuiVtbl)
RE_VAR(0x0063A478, void *[13], g_guiDialogTable);  // DIALOG=insane: the dialogs of the GUI table again

void __cdecl Gui_Unregister(void);
GuiWindow *__cdecl Win_GetFocus(void);

#define k_strServiceBitmap    RE_ARRAY(0x0063A540, const char)   // "BITMAP.buffers"
#define k_strServiceDirectory RE_ARRAY(0x0063A550, const char)   // "DIRECTORY.find"
#define k_strServiceKeyboard  RE_ARRAY(0x0063A560, const char)   // "KEYBOARD.input"
#define k_strServiceMemory    RE_ARRAY(0x0063A570, const char)   // "MEMORY.workspace"
#define k_strServiceMouse     RE_ARRAY(0x0063A584, const char)   // "MOUSE.input"
#define k_strServiceText      RE_ARRAY(0x0063A590, const char)   // "TEXT.labels"
#define k_strServiceTimer     RE_ARRAY(0x0063A59C, const char)   // "TIMER.delays"
#define k_strServiceVideo     RE_ARRAY(0x0063A5AC, const char)   // "VIDEO.display"
#define k_strNoBitmap         RE_ARRAY(0x0063A5BC, const char)   // "Gui Module: Cannot allocate bitmap services."
#define k_strNoDirectory      RE_ARRAY(0x0063A5EC, const char)   // "Gui Module: Cannot allocate directory services."
#define k_strNoKeyboard       RE_ARRAY(0x0063A61C, const char)   // "Gui Module: Cannot allocate keyboard services."
#define k_strNoMemory         RE_ARRAY(0x0063A64C, const char)   // "Gui Module: Cannot allocate memory services."
#define k_strNoMouse          RE_ARRAY(0x0063A67C, const char)   // "Gui Module: Cannot allocate mouse services."
#define k_strNoText           RE_ARRAY(0x0063A6A8, const char)   // "Gui Module: Cannot allocate text services."
#define k_strNoTimer          RE_ARRAY(0x0063A6D4, const char)   // "Gui Module: Cannot allocate timer services."
#define k_strNoVideo          RE_ARRAY(0x0063A700, const char)   // "Gui Module: Cannot allocate video services."

// 00556710: LECMODULE=insane_gui, GUI=insane, DIALOG=insane.
s32 __cdecl Gui_Register(LecShareHost *host, void *param)
{
    // one memset of 0x44 bytes in the original
    g_guiFont = NULL;
    g_guiFontW = g_guiFontH = 0;
    g_guiRoot = g_guiFocus = g_guiCapture = NULL;
    g_clipRows = NULL;
    g_clipCount = 0;
    g_svcBitmap = NULL;
    g_svcDirectory = NULL;
    g_svcKeyboard = NULL;
    g_svcMemory = NULL;
    g_svcMouse = NULL;
    g_svcText = NULL;
    g_svcTimer = NULL;
    g_svcVideo = NULL;
    g_guiHost = host;
    g_guiParam = param;
    g_guiHost->Publish((char *)RE_ADDR(0x0063A4D8), g_guiModuleTable);
    g_guiHost->Publish((char *)RE_ADDR(0x0063A4F0), g_guiTable);
    g_guiHost->Publish((char *)RE_ADDR(0x0063A4FC), g_guiDialogTable);
    return 0;
}
RE_HOOK(0x00556710, Gui_Register);

// 005567ae: acquires the eight services (BITMAP, DIRECTORY, KEYBOARD, MEMORY, MOUSE, TEXT, TIMER, VIDEO)
// and creates the root window at the video size. -1 (with a message) when one is missing.
s32 __cdecl Gui_Startup(void)
{
    static const char *const names[8] = {k_strServiceBitmap, k_strServiceDirectory, k_strServiceKeyboard, k_strServiceMemory,
                                         k_strServiceMouse, k_strServiceText, k_strServiceTimer, k_strServiceVideo};
    static const char *const errors[8] = {k_strNoBitmap, k_strNoDirectory, k_strNoKeyboard, k_strNoMemory,
                                         k_strNoMouse, k_strNoText, k_strNoTimer, k_strNoVideo};
    void ***svc[8] = {&g_svcBitmap_slots, &g_svcDirectory_slots, &g_svcKeyboard_slots, &g_svcMemory_slots,
                      &g_svcMouse_slots,  &g_svcText_slots,      &g_svcTimer_slots,    &g_svcVideo_slots};
    s32 w, h;
    for (s32 i = 0; i < 8; i++)
        *svc[i] = (void **)g_guiHost->Acquire(names[i], (const char *)g_guiParam);
    for (s32 i = 0; i < 8; i++) {
        if (*svc[i] == 0) {
            g_guiHost->Error(errors[i]);
            return -1;
        }
    }
    ((void(__cdecl *)(s32 *, s32 *))g_svcVideo_slots[0])(&w, &h);
    extern s32 __cdecl Gui_Acquire(TextFont *font, s32 w, s32 h, s32 unused);
    return Gui_Acquire(0, w, h, 0);
}
RE_HOOK(0x005567AE, Gui_Startup);

// 00556a62: reference counted setup: the first user creates the root window (w x h), shows the mouse
// cursor and caches the font metrics of the font. Returns 0 or the Win_Create error.
s32 __cdecl Gui_Acquire(TextFont *font, s32 w, s32 h, s32 unused)
{
    (void)unused;
    s32 refs = g_guiRefs++;
    if (refs != 0)
        return 0;
    g_guiFontW = 4;
    g_guiFontH = 5;
    s32 r = Win_Create(&g_guiRoot, 0, 0, 0, w, h, 0, 0, 1, 0, 0);
    if (r != 0)
        return r;
    g_guiFocus = 0;
    g_guiCapture = 0;
    ((void(__cdecl *)(s32))g_svcMouse_slots[1])(0);
    ((void(__cdecl *)(void))g_svcMouse_slots[3])();
    g_guiFont = font;
    g_guiFontW = ((s32(__cdecl *)(TextFont *, const char *))g_svcText_slots[2])(font, (const char *)RE_ADDR(0x0063A72C));
    g_guiFontH = ((s32(__cdecl *)(TextFont *, const char *))g_svcText_slots[3])(font, (const char *)RE_ADDR(0x0063A730));
    return 0;
}
RE_HOOK(0x00556A62, Gui_Acquire);

// 00556b39: drops one reference; the last one destroys the root window and the scratch buffer.
void __cdecl Gui_Release(void)
{
    if (--g_guiRefs != 0)
        return;
    Win_Destroy(&g_guiRoot);
    if (g_clipRows != 0) {
        ((void(__cdecl *)(void *, const char *, s32))g_svcMemory_slots[1])(g_clipRows, (const char *)RE_ADDR(0x0063A734), 0x13d);
        g_clipRows = 0;
        g_clipCount = 0;
    }
    ((void(__cdecl *)(void))g_svcMouse_slots[5])();
}
RE_HOOK(0x00556B39, Gui_Release);

// 005569c6: releases the eight services and one reference.
void __cdecl Gui_Shutdown(void)
{
    void **svc[8] = {g_svcBitmap_slots, g_svcDirectory_slots, g_svcKeyboard_slots, g_svcMemory_slots, g_svcMouse_slots, g_svcText_slots, g_svcTimer_slots, g_svcVideo_slots};
    for (s32 i = 0; i < 8; i++)
        g_guiHost->Release(svc[i]);
    Gui_Release();
}
RE_HOOK(0x005569C6, Gui_Shutdown);

// 00556bae: GUI service slot 2: sets the font set and caches its font metrics.
void __cdecl Gui_SetFont(TextFont *font)
{
    g_guiFont = font;
    g_guiFontW = ((s32(__cdecl *)(TextFont *, const char *))g_svcText_slots[2])(font, (const char *)RE_ADDR(0x0063A75C));
    g_guiFontH = ((s32(__cdecl *)(TextFont *, const char *))g_svcText_slots[3])(font, (const char *)RE_ADDR(0x0063A760));
}
RE_HOOK(0x00556BAE, Gui_SetFont);

// 00556bf7 / 00556c01 / 00556c06: GUI slots: current font set, an empty slot, and one that returns 0.
TextFont *__cdecl Gui_GetFont(void) { return g_guiFont; }
RE_HOOK(0x00556BF7, Gui_GetFont);
void __cdecl Gui_Slot_Nop(void) {}
RE_HOOK(0x00556C01, Gui_Slot_Nop);
s32 __cdecl Gui_Slot_Zero(void) { return 0; }
RE_HOOK(0x00556C06, Gui_Slot_Zero);

// 00556d4f: mouse routing. Recursively visits the children of win (root when 0) whose rectangle holds
// (x, y), then sends the window proc message 1 (button pressed), 0xf (released) and 2 (moved) as the
// button state / position differ from the previous ones. Returns 1 to stop (root missing / handled), else
// the last non zero proc result.
static s32 Gui_RouteMouse(GuiWindow *win, s32 x, s32 y, s32 buttons, s32 prevX, s32 prevY, s32 prevButtons)
{
    s32 result = 0;
    if (win == 0)
        win = g_guiRoot;
    if (win == 0)
        return 1;
    if (win->flags & GWF_DESTROYED)
        return 0;
    for (GuiWindow *c = GUI_WIN_FIRST_CHILD(win); c != GUI_WIN_CHILD_END(win); c = GUI_WIN_NEXT(c)) {
        InsaneRect *r = &c->screenRect;
        if (x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h) {
            s32 sub = Gui_RouteMouse(c, x, y, buttons, prevX, prevY, prevButtons);
            if (sub == 1)
                return 1;
            if (sub != 0)
                result = sub;
        }
    }
    if (buttons != 0 && prevButtons == 0) {
        s32 r = win->proc ? win->proc(win, 1, 0, win->user, x, y, buttons, prevButtons) : 0;
        if (r != 0)
            result = r;
    }
    if (buttons == 0 && prevButtons != 0) {
        s32 r = win->proc ? win->proc(win, 0xf, 0, win->user, x, y, buttons, prevButtons) : 0;
        if (r != 0)
            result = r;
    }
    if (x != prevX || y != prevY) {
        s32 r = win->proc ? win->proc(win, 2, 0, win->user, x, y, prevX, prevY) : 0;
        if (r != 0)
            result = r;
    }
    return result;
}
s32 __cdecl Gui_RouteMouse_(GuiWindow *win, s32 x, s32 y, s32 buttons, s32 prevX, s32 prevY, s32 prevButtons)
{
    return Gui_RouteMouse(win, x, y, buttons, prevX, prevY, prevButtons);
}
RE_HOOK(0x00556D4F, Gui_RouteMouse_);

// 00556f5d: key routing: children first, then the window proc gets message 3 with the key.
s32 __cdecl Gui_RouteKey(GuiWindow *win, s32 key)
{
    s32 result = 0;
    if (win->flags & GWF_DESTROYED)
        return 0;
    for (GuiWindow *c = GUI_WIN_FIRST_CHILD(win); c != GUI_WIN_CHILD_END(win); c = GUI_WIN_NEXT(c)) {
        s32 sub = Gui_RouteKey(c, key);
        if (sub == 1)
            return 1;
        if (sub != 0)
            result = sub;
    }
    s32 r = win->proc ? win->proc(win, 3, 0, win->user, key, 0, 0, 0) : 0;
    if (r != 0)
        result = r;
    return result;
}
RE_HOOK(0x00556F5D, Gui_RouteKey);

// 00556c6f: core of PostEvent. Returns the key when nothing took it, -1 when neither mouse nor key
// was handled, else 0.
s32 __cdecl Gui_DispatchEvent(s32 x, s32 y, s32 buttons, s32 key)
{
    s32 mouseHandled = 0, keyHandled = 0;
    if (Gui_RouteMouse(g_guiCapture, x, y, buttons, g_lastX, g_lastY, g_lastButtons) != 0)
        mouseHandled = 1;
    g_lastButtons = buttons;
    g_lastX = x;
    g_lastY = y;
    if (key != 0 && g_guiFocus != 0 && Gui_RouteKey(g_guiFocus, key) != 0)
        keyHandled = 1;
    Win_ReapDestroyed();
    if (key != 0 && !keyHandled)
        return key;
    if (!mouseHandled && !keyHandled)
        return -1;
    return 0;
}
RE_HOOK(0x00556C6F, Gui_DispatchEvent);

// 00556c52: GUI slot 1: injects an event.
s32 __cdecl Gui_PostEvent(s32 x, s32 y, s32 buttons, s32 key)
{
    return Gui_DispatchEvent(x, y, buttons, key);
}
RE_HOOK(0x00556C52, Gui_PostEvent);

// 00556c0d: GUI slot 0: reads the mouse and the pending key and dispatches them.
s32 __cdecl Gui_PollEvents(void)
{
    s32 x, y, buttons;
    ((void(__cdecl *)(s32 *, s32 *, s32 *, s32))g_svcMouse_slots[6])(&x, &y, &buttons, 0);
    s32 key = ((s32(__cdecl *)(s32))g_svcKeyboard_slots[0])(1);
    return Gui_DispatchEvent(x, y, buttons, key);
}
RE_HOOK(0x00556C0D, Gui_PollEvents);

RE_VAR_DATA(0x0063A3C0, 0x10, void *[4], g_guiModuleTable,
{
    (void*)Gui_Register, (void*)Gui_Unregister, (void*)Gui_Startup, (void*)Gui_Shutdown,
});

RE_VAR_DATA(0x0063A3D0, 0xa8, void *[42], g_guiTable,
{
    (void*)Gui_PollEvents, (void*)Gui_PostEvent, (void*)Gui_SetFont, (void*)Gui_GetFont, (void*)Gui_Slot_Nop,
    (void*)Gui_Slot_Zero, (void*)Win_Create, (void*)Win_Destroy, (void*)Win_ReapDestroyed, (void*)Win_ResolveRect,
    (void*)Win_SetMargins, (void*)Win_GetFocus, (void*)Win_ActivatePrevious, (void*)Win_SetScroll,
    (void*)Win_SetClientSize, (void*)Win_Invalidate, (void*)Win_Update, (void*)Win_CreateDialog, (void*)Win_CreateLabel,
    (void*)Win_CreateButton, (void*)Win_CreatePicture, (void*)Win_CreateFrame, (void*)Win_CreateRadioGroup,
    (void*)Win_CreatePalette, (void*)Win_CreateChoice, (void*)Win_CreateField, (void*)Dlg_TextEditor,
    (void*)Win_CreateScrollBar, (void*)Win_CreateFileList, (void*)Dlg_FileDialog, (void*)Dlg_ValueDialog,
    (void*)Dlg_ChooseFromList, (void*)Dlg_MessageBox, (void*)Dlg_GetString, (void*)Dlg_GetStringUpper,
    (void*)Dlg_GetStringNumber, (void*)Dlg_EditText, (void*)Dlg_ChooseFromListEx, (void*)Dlg_Run,
    (void*)Dlg_ProgressOpen, (void*)Dlg_ProgressUpdate, (void*)Dlg_ProgressClose,
});

RE_VAR_DATA(0x0063A478, 0x34, void *[13], g_guiDialogTable,
{
    (void*)Dlg_FileDialog, (void*)Dlg_ValueDialog, (void*)Dlg_ChooseFromList, (void*)Dlg_MessageBox,
    (void*)Dlg_GetString, (void*)Dlg_GetStringUpper, (void*)Dlg_GetStringNumber, (void*)Dlg_EditText,
    (void*)Dlg_ChooseFromListEx, (void*)Dlg_Run, (void*)Dlg_ProgressOpen, (void*)Dlg_ProgressUpdate,
    (void*)Dlg_ProgressClose,
});
