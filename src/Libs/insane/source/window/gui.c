// Libs/insane/source/window/gui.c: the GUI module ("LECMODULE=insane_gui"): service acquisition, the
// screen bitmap, and the event pump that routes mouse and key input to the window tree.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (assert path F:\btm\INSANE\source\WINDOW\Window.c).
//
// Window layout used here (full structure is in window.c work, fett round 4): +0x1c x, +0x20 y, +0x24 w, +0x28 h,
// +0x50 window proc (win, msg, 0, userdata, a, b, c, d), +0x58 first child, +0x5c child list end marker,
// +0x8c user data, +0x90 flags (0x10 = hidden). Child nodes link through +4.
// Window proc messages sent from here: 1 mouse down, 2 mouse move, 3 key, 0xf mouse up.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"

#define g_guiFont RE_GLOBAL(0x0072B520, TextFont *) // font set of the text service (not a bitmap)
#define g_guiFontW RE_GLOBAL(0x0072B524, s32)
#define g_guiFontH RE_GLOBAL(0x0072B528, s32)
#define g_guiRoot RE_GLOBAL(0x0072B52C, void *)
#define g_guiFocus RE_GLOBAL(0x0072B530, u8 *)       // window that gets key input
#define g_guiCapture RE_GLOBAL(0x0072B534, u8 *)     // window that gets mouse input (0 = root)
#define g_guiBuf RE_GLOBAL(0x0072B538, void *)
#define g_guiBufSize RE_GLOBAL(0x0072B53C, s32)
#define g_svcBitmap RE_GLOBAL(0x0072B540, void **)
#define g_svcDirectory RE_GLOBAL(0x0072B544, void **)
#define g_svcKeyboard RE_GLOBAL(0x0072B548, void **)
#define g_svcMemory RE_GLOBAL(0x0072B54C, void **)
#define g_svcMouse RE_GLOBAL(0x0072B550, void **)
#define g_svcText RE_GLOBAL(0x0072B554, void **)
#define g_svcTimer RE_GLOBAL(0x0072B558, void **)
#define g_svcVideo RE_GLOBAL(0x0072B55C, void **)
#define g_guiHost RE_GLOBAL(0x0072B560, LecShareHost *)
#define g_guiParam RE_GLOBAL(0x006CFC6C, void *)
#define g_guiRefs RE_GLOBAL(0x006CFC70, s32)
#define g_lastButtons RE_GLOBAL(0x006CFC74, s32)
#define g_lastY RE_GLOBAL(0x006CFC78, s32)
#define g_lastX RE_GLOBAL(0x006CFC7C, s32)

RE_FUNC(0x00566880, s32, __cdecl, Win_Create, (void **out, s32 a, s32 b, s32 c, s32 w, s32 h, s32 d, s32 e, s32 f, s32 g, s32 i));

RE_FUNC(0x00566ABD, void, __cdecl, Win_Destroy, (void **win));
RE_FUNC(0x00566B25, void, __cdecl, Win_ReapDestroyed, (void));

typedef s32(__cdecl *WinProc)(u8 *win, s32 msg, s32 a, s32 userdata, s32 p1, s32 p2, s32 p3, s32 p4);
#define WIN_PROC(w) (*(WinProc *)((w) + 0x50))
#define WIN_USER(w) (*(s32 *)((w) + 0x8c))
#define WIN_FLAGS(w) (*(u32 *)((w) + 0x90))
#define WIN_FIRST_CHILD(w) (*(u8 **)((w) + 0x58))
#define WIN_CHILD_END(w) ((u8 *)(w) + 0x5c)
#define NODE_NEXT(n) (*(u8 **)((n) + 4))
#define WIN_RECT(w) ((s32 *)((w) + 0x1c))

// 00556710: LECMODULE=insane_gui, GUI=insane, DIALOG=insane.
s32 __cdecl Gui_Register(LecShareHost *host, void *param)
{
    memset((void *)RE_ADDR(0x0072B520), 0, 0x44);
    g_guiHost = host;
    g_guiParam = param;
    g_guiHost->Publish((char *)RE_ADDR(0x0063A4D8), (void *)RE_ADDR(0x0063A3C0));
    g_guiHost->Publish((char *)RE_ADDR(0x0063A4F0), (void *)RE_ADDR(0x0063A3D0));
    g_guiHost->Publish((char *)RE_ADDR(0x0063A4FC), (void *)RE_ADDR(0x0063A478));
    return 0;
}
RE_HOOK(0x00556710, Gui_Register);

// 005567ae: acquires the eight services (BITMAP, DIRECTORY, KEYBOARD, MEMORY, MOUSE, TEXT, TIMER, VIDEO)
// and creates the root window at the video size. -1 (with a message) when one is missing.
s32 __cdecl Gui_Startup(void)
{
    static const u32 names[8] = {RE_ADDR(0x0063A540), RE_ADDR(0x0063A550), RE_ADDR(0x0063A560), RE_ADDR(0x0063A570), RE_ADDR(0x0063A584), RE_ADDR(0x0063A590), RE_ADDR(0x0063A59C), RE_ADDR(0x0063A5AC)};
    static const u32 errors[8] = {RE_ADDR(0x0063A5BC), RE_ADDR(0x0063A5EC), RE_ADDR(0x0063A61C), RE_ADDR(0x0063A64C), RE_ADDR(0x0063A67C), RE_ADDR(0x0063A6A8), RE_ADDR(0x0063A6D4), RE_ADDR(0x0063A700)};
    void ***svc[8] = {&g_svcBitmap, &g_svcDirectory, &g_svcKeyboard, &g_svcMemory,
                      &g_svcMouse,  &g_svcText,      &g_svcTimer,    &g_svcVideo};
    s32 w, h;
    for (s32 i = 0; i < 8; i++)
        *svc[i] = (void **)g_guiHost->Acquire((const char *)names[i], (const char *)g_guiParam);
    for (s32 i = 0; i < 8; i++) {
        if (*svc[i] == 0) {
            g_guiHost->Error((const char *)errors[i]);
            return -1;
        }
    }
    ((void(__cdecl *)(s32 *, s32 *))g_svcVideo[0])(&w, &h);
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
    ((void(__cdecl *)(s32))g_svcMouse[1])(0);
    ((void(__cdecl *)(void))g_svcMouse[3])();
    g_guiFont = font;
    g_guiFontW = ((s32(__cdecl *)(TextFont *, const char *))g_svcText[2])(font, (const char *)RE_ADDR(0x0063A72C));
    g_guiFontH = ((s32(__cdecl *)(TextFont *, const char *))g_svcText[3])(font, (const char *)RE_ADDR(0x0063A730));
    return 0;
}
RE_HOOK(0x00556A62, Gui_Acquire);

// 00556b39: drops one reference; the last one destroys the root window and the scratch buffer.
void __cdecl Gui_Release(void)
{
    if (--g_guiRefs != 0)
        return;
    Win_Destroy(&g_guiRoot);
    if (g_guiBuf != 0) {
        ((void(__cdecl *)(void *, const char *, s32))g_svcMemory[1])(g_guiBuf, (const char *)RE_ADDR(0x0063A734), 0x13d);
        g_guiBuf = 0;
        g_guiBufSize = 0;
    }
    ((void(__cdecl *)(void))g_svcMouse[5])();
}
RE_HOOK(0x00556B39, Gui_Release);

// 005569c6: releases the eight services and one reference.
void __cdecl Gui_Shutdown(void)
{
    void **svc[8] = {g_svcBitmap, g_svcDirectory, g_svcKeyboard, g_svcMemory, g_svcMouse, g_svcText, g_svcTimer, g_svcVideo};
    for (s32 i = 0; i < 8; i++)
        g_guiHost->Release(svc[i]);
    Gui_Release();
}
RE_HOOK(0x005569C6, Gui_Shutdown);

// 00556bae: GUI service slot 2: sets the font set and caches its font metrics.
void __cdecl Gui_SetFont(TextFont *font)
{
    g_guiFont = font;
    g_guiFontW = ((s32(__cdecl *)(TextFont *, const char *))g_svcText[2])(font, (const char *)RE_ADDR(0x0063A75C));
    g_guiFontH = ((s32(__cdecl *)(TextFont *, const char *))g_svcText[3])(font, (const char *)RE_ADDR(0x0063A760));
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
static s32 Gui_RouteMouse(u8 *win, s32 x, s32 y, s32 buttons, s32 prevX, s32 prevY, s32 prevButtons)
{
    s32 result = 0;
    if (win == 0)
        win = (u8 *)g_guiRoot;
    if (win == 0)
        return 1;
    if (WIN_FLAGS(win) & 0x10)
        return 0;
    for (u8 *c = WIN_FIRST_CHILD(win); c != WIN_CHILD_END(win); c = NODE_NEXT(c)) {
        s32 *r = WIN_RECT(c);
        if (x >= r[0] && x < r[0] + r[2] && y >= r[1] && y < r[1] + r[3]) {
            s32 sub = Gui_RouteMouse(c, x, y, buttons, prevX, prevY, prevButtons);
            if (sub == 1)
                return 1;
            if (sub != 0)
                result = sub;
        }
    }
    if (buttons != 0 && prevButtons == 0) {
        s32 r = WIN_PROC(win) ? WIN_PROC(win)(win, 1, 0, WIN_USER(win), x, y, buttons, prevButtons) : 0;
        if (r != 0)
            result = r;
    }
    if (buttons == 0 && prevButtons != 0) {
        s32 r = WIN_PROC(win) ? WIN_PROC(win)(win, 0xf, 0, WIN_USER(win), x, y, buttons, prevButtons) : 0;
        if (r != 0)
            result = r;
    }
    if (x != prevX || y != prevY) {
        s32 r = WIN_PROC(win) ? WIN_PROC(win)(win, 2, 0, WIN_USER(win), x, y, prevX, prevY) : 0;
        if (r != 0)
            result = r;
    }
    return result;
}
s32 __cdecl Gui_RouteMouse_(u8 *win, s32 x, s32 y, s32 buttons, s32 prevX, s32 prevY, s32 prevButtons)
{
    return Gui_RouteMouse(win, x, y, buttons, prevX, prevY, prevButtons);
}
RE_HOOK(0x00556D4F, Gui_RouteMouse_);

// 00556f5d: key routing: children first, then the window proc gets message 3 with the key.
s32 __cdecl Gui_RouteKey(u8 *win, s32 key)
{
    s32 result = 0;
    if (WIN_FLAGS(win) & 0x10)
        return 0;
    for (u8 *c = WIN_FIRST_CHILD(win); c != WIN_CHILD_END(win); c = NODE_NEXT(c)) {
        s32 sub = Gui_RouteKey(c, key);
        if (sub == 1)
            return 1;
        if (sub != 0)
            result = sub;
    }
    s32 r = WIN_PROC(win) ? WIN_PROC(win)(win, 3, 0, WIN_USER(win), key, 0, 0, 0) : 0;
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
    ((void(__cdecl *)(s32 *, s32 *, s32 *, s32))g_svcMouse[6])(&x, &y, &buttons, 0);
    s32 key = ((s32(__cdecl *)(s32))g_svcKeyboard[0])(1);
    return Gui_DispatchEvent(x, y, buttons, key);
}
RE_HOOK(0x00556C0D, Gui_PollEvents);
