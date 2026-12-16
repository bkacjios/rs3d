// Fett/source/object.c (assert path), input part: FettObject_HandleInput, the per-frame dispatch of
// mouse and keyboard over the screen object list. Read from the disassembly (Ghidra's version has
// register confusion).
// Flow: (1) hover over a link rectangle (view links, ~CODE / ~LINK) starts it on a click; (2) if the mouse
// moved, the buttons changed or 1 s passed, find the first visible object under the cursor: hover
// highlight (flag 4), press/release activation (flag 0x20 chooses press or release), editor
// selection with shift / ctrl; (3) in editor mode the selected objects are resized with the mouse
// (handles) or moved / restyled with the keyboard.
// Object flags: 1 hidden, 2 polygon hit test, 4 selected/hover, 0x20 activate on press, 0x100 disabled,
// 0x1000 button held, 0x2000 locked.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include <string.h>

#include "fett_classio.h"

// callees not decompiled yet
RE_FUNC(0x004F1FC1, char *, __cdecl, FettLink_HitTest, (s32 x, s32 y, FettObject **objOut));   // text of the link under (x,y), 0 if none
RE_FUNC(0x00507178, void, __cdecl, FettGui_SetCursor, (s32 cursor));
RE_FUNC(0x004F0251, s32, __cdecl, FettObject_HitTest, (FettObject * obj, s32 x, s32 y, s32 allowHidden, s32 usePolygon, s32 margin));
RE_FUNC(0x004EF997, void, __cdecl, FettObject_Select, (FettObject * obj, FettObject *group, s32 ticks, s32 editorMode));
RE_FUNC(0x004F00A7, s32, __cdecl, FettObject_HitHandle, (FettObject * obj, s32 x, s32 y));
RE_FUNC(0x004EFA38, void, __cdecl, FettObject_ResizeDrag, (FettObject * obj, s32 handle, s32 dx, s32 dy, s32 viewW, s32 viewH, s32 apply));
RE_FUNC(0x004F03C8, void, __cdecl, FettObject_Relayout, (FettObject * obj, s32 ticks, s32 invalidate, s32 force));
RE_FUNC(0x004ECCA3, s32, __cdecl, FettObject_Activate, (FettObject * obj, s32 x, s32 y, s32 buttons, s32 prevButtons, s32 e));
RE_FUNC(0x004ECD46, s32, __cdecl, FettObject_SetVal6, (FettObject * obj, s32 msg, s32 a, s32 b, s32 c, s32 d));
RE_FUNC(0x004ED0A1, s32, __cdecl, FettObject_GetVal6, (FettObject * obj, s32 msg, s32 *a, s32 b, s32 c, s32 d));

// hooked in other files
FettObject *__cdecl obj_ObjectFind(const char *name);
s32 __cdecl Fett_GotoView(const char *viewFile, const char *target, u32 flags);
s32 __cdecl ctl_KeyboardRead(void);
void __cdecl FettObject_SetHilite(FettObject *obj);
void __cdecl FettObject_DrawAll(InsaneBitmap *dst, s32 unused, s32 ticks, s32 editorMode);
void __cdecl FettDirty_Add(InsaneRect *r);
void __cdecl FettDirty_Flush(void *unused);
s32 __cdecl sou_SoundStop(s32 voice);
s32 __cdecl FettSound_Play(s32 slot, s32 vol, s32 pan);

#define OBJ_FIRST RE_GLOBAL(0x007085F4, FettObject *)
#define OBJ_END ((FettObject *)RE_ADDR(0x007085F8))
#define OBJ_NEXT(o) ((FettObject *)((o)->node.succ))

#define g_lastCodeObject RE_GLOBAL(0x0065998C, FettObject *)   // object whose ~CODE / link code ran last
#define g_inputBusy RE_GLOBAL(0x0065999C, s32)                 // HandleInput has run since the view loaded
#define g_lastTicks RE_GLOBAL(0x006599A0, s32)
#define g_lastMouseX RE_GLOBAL(0x0060E300, s32)
#define g_lastMouseY RE_GLOBAL(0x0060E304, s32)
#define g_hilite RE_GLOBAL(0x00659990, FettObject *)

#define g_scriptSvc2 RE_GLOBAL(0x0070865C, void **)   // SCRIPT: [1] compile text -> handle, [9] run(handle, 0)
#define g_keyboardSvc RE_GLOBAL(0x0070864C, void **)  // KEYBOARD: [1] key down?
#define g_mouseSvc RE_GLOBAL(0x00708634, void **)     // MOUSE: [6] poll(&x, &y, &buttons, 0)
#define g_videoSvc RE_GLOBAL(0x0070861C, void **)     // VIDEO: [2] present(bitmap, 0, 0, arg)

#define F_HIDDEN 0x1
#define F_POLYGON 0x2
#define F_SELECTED 0x4
#define F_PRESS 0x20
#define F_DISABLED 0x100
#define F_HELD 0x1000
#define F_LOCKED 0x2000
#define OBJ_GROUP_NAME(o) ((char *)(o) + 0x1b0)
#define OBJ_LAID_OUT(o) (*(s32 *)((u8 *)(o) + 0x1dc))
#define OBJ_SOUND(o) (*(s32 *)((u8 *)(o) + 0x88))
#define OBJ_MODE(o) (*(s32 *)((u8 *)(o) + 0x8c))     // keys 0..9 in editor mode
#define OBJ_CURSOR(o) (*(s32 *)((u8 *)(o) + 0x94))

typedef s32(__cdecl *KeyDownFn)(s32 code);
typedef s32(__cdecl *MousePollFn)(s32 *x, s32 *y, s32 *buttons, s32 zero);
typedef s32(__cdecl *ScriptCompileFn)(const char *text, s32 zero, const char *name, s32 size);
typedef s32(__cdecl *ScriptRunFn)(s32 handle, s32 zero);
typedef s32(__cdecl *VideoPresentFn)(InsaneBitmap *bm, s32 a, s32 b, s32 c);

static s32 keyDown(s32 code)
{
    return ((KeyDownFn)g_keyboardSvc[1])(code);
}

// plays the click sound of `o` (sound slot at +0x88) unless it is already selected. The original
// pushes 5 arguments (slot, 0x6e, 0, 0, 0x3e8); the callee takes the first three.
static void playSelectSound(FettObject *o)
{
    sou_SoundStop(0x3e8);
    FettSound_Play(OBJ_SOUND(o), 0x6e, 0);
}

static void textClassSetVal(FettObject *o, s32 msg, s32 value)
{
    FettObject_SetVal6(o, msg, value, 0, 0, 0);
}

// 004ede73
s32 __cdecl FettObject_HandleInput(InsaneBitmap *screen, s32 unused, s32 mouseX, s32 mouseY, s32 buttons,
                                   s32 prevButtons, s32 ticks, s32 editorMode, s32 *cursorFlag)
{
    FettObject *group = 0;   // object named by the hit object's group name
    s32 cursorOver = *cursorFlag;
    s32 newlySelected = 0;
    FettObject *obj;

    // ---- 1. links ----
    char *link = FettLink_HitTest(mouseX, mouseY, &obj);
    if (link != 0) {
        FettGui_SetCursor(1);
        if (buttons != 0 && prevButtons == 0 && editorMode == 0) {
            if (obj != 0 && strcmp(link, "~CODE") == 0) {
                g_lastCodeObject = obj;
                if (obj->code != 0)
                    ((ScriptRunFn)g_scriptSvc2[9])((s32)obj->code, 0);
                else
                    Fett_GotoView(obj->linkView, obj->linkTarget, 0);
            } else if (obj != 0 && strcmp(link, "~LINK") == 0) {
                Fett_GotoView(obj->linkView, obj->linkTarget, 0);
            } else {
                s32 code = ((ScriptCompileFn)g_scriptSvc2[1])(link, 0, "Link Code", strlen(link) + 1);
                if (code != 0) {
                    g_lastCodeObject = obj;
                    ((ScriptRunFn)g_scriptSvc2[9])(code, 0);
                }
            }
        }
        return 0;
    }

    // ---- 2. hover / press / release (skipped when nothing changed in the last second) ----
    if (!(mouseX == g_lastMouseX && mouseY == g_lastMouseY && buttons == prevButtons && ticks >= g_lastTicks &&
          ticks <= g_lastTicks + 1000 && g_inputBusy != 0)) {
        g_inputBusy = 1;
        cursorOver = 0;
        for (FettObject *node = OBJ_FIRST; node != OBJ_END; node = OBJ_NEXT(node)) {
            obj = node;
            s32 hit = FettObject_HitTest(obj, mouseX, mouseY, editorMode, obj->flags & F_POLYGON, editorMode);
            if ((obj->flags & F_DISABLED) != 0 || (editorMode == 0 && (obj->flags & F_HIDDEN) != 0) || hit == 0) {
                // not under the cursor: drop the hover highlight
                if (editorMode == 0 && obj != group && *cursorFlag != 0) {
                    obj->flags &= ~F_SELECTED;
                    if (g_hilite == obj)
                        FettObject_SetHilite(0);
                }
                continue;
            }
            cursorOver = 1;
            FettGui_SetCursor((OBJ_CURSOR(obj) != 0 && buttons != 0) ? 3 : OBJ_CURSOR(obj));

            if (editorMode == 0 || (buttons != 0 && prevButtons == 0)) {
                if (editorMode != 0 && (keyDown(0x164) || keyDown(0x165) || keyDown(0x166) || keyDown(0x167))) {
                    // editor: shift adds the object to the selection, ctrl removes it
                    if (keyDown(0x164) || keyDown(0x165)) {
                        if ((obj->flags & F_SELECTED) == 0)
                            newlySelected = 1;
                        obj->flags |= F_SELECTED;
                    } else {
                        if ((obj->flags & F_SELECTED) != 0)
                            newlySelected = 1;
                        obj->flags &= ~F_SELECTED;
                        if (g_hilite == obj)
                            FettObject_SetHilite(0);
                    }
                } else {
                    if ((obj->flags & F_SELECTED) == 0)
                        newlySelected = 1;
                    group = (OBJ_GROUP_NAME(obj)[0] != 0) ? obj_ObjectFind(OBJ_GROUP_NAME(obj)) : 0;
                    FettObject_Select(obj, group, ticks, editorMode);
                    if (newlySelected && OBJ_SOUND(obj) != 0)
                        playSelectSound(obj);
                    if (editorMode != 0) {
                        FettDirty_Add(&obj->rect);
                        FettObject_DrawAll(screen, unused, ticks, editorMode);
                    }
                    obj->flags |= F_SELECTED;
                    FettObject_SetHilite(obj);
                    if (group != 0) {
                        if (newlySelected && (group->flags & F_SELECTED) == 0 && OBJ_SOUND(group) != 0)
                            playSelectSound(group);
                        group->flags |= F_SELECTED;
                    }
                }
                if (editorMode != 0)
                    OBJ_LAID_OUT(obj) = 0;
            }

            if (editorMode == 0) {
                if (buttons != 0)
                    obj->flags |= F_HELD;
                else
                    obj->flags &= ~F_HELD;
                // activate on press (flag 0x20) or on release
                if (((obj->flags & F_PRESS) != 0 && buttons != 0 && prevButtons == 0) ||
                    ((obj->flags & F_PRESS) == 0 && buttons == 0 && prevButtons != 0)) {
                    if (FettObject_Activate(obj, mouseX, mouseY, buttons, prevButtons, 0) != 0)
                        return 0;
                }
            }
            break;   // the first object under the cursor wins
        }
        g_lastTicks = ticks;
        g_lastMouseX = mouseX;
        g_lastMouseY = mouseY;
    }

    // ---- 3. editor: resize with the mouse, move / restyle with the keyboard ----
    if (editorMode != 0 && newlySelected == 0) {
        for (FettObject *node = OBJ_FIRST; node != OBJ_END; node = OBJ_NEXT(node)) {
            obj = node;
            if ((obj->flags & F_SELECTED) == 0 || (obj->flags & F_DISABLED) != 0)
                continue;
            if (buttons != 0 && prevButtons == 0 && (obj->flags & F_LOCKED) == 0) {
                s32 handle = FettObject_HitHandle(obj, mouseX, mouseY);
                if (handle == 0)
                    continue;
                s32 x0, y0, x1, y1;
                ((MousePollFn)g_mouseSvc[6])(&x0, &y0, &buttons, 0);
                FettObject_ResizeDrag(obj, handle, x0, y0, screen->width, screen->height, 1);
                do {
                    ((MousePollFn)g_mouseSvc[6])(&x1, &y1, &buttons, 0);
                    FettDirty_Flush(0);
                    FettObject_Relayout(obj, ticks, 1, 1);
                    FettObject_ResizeDrag(obj, handle, x1, y1, screen->width, screen->height, 0);
                    FettObject_Relayout(obj, ticks, 1, 1);
                    FettObject_DrawAll(screen, unused, ticks, editorMode);
                    ((VideoPresentFn)g_videoSvc[2])(screen, 0, 0, unused);
                } while (buttons != 0);
                obj->vtbl->Refresh(obj, 1);
                continue;
            }

            s32 shifted = (keyDown(0x164) != 0 || keyDown(0x165) != 0);
            s32 ctrled = (keyDown(0x166) != 0 || keyDown(0x167) != 0);
            s32 dx = 0, dy = 0;
            s32 handle = shifted ? 3 : 9;
            s32 drag = -1;   // never changed in the original: the drag code below is dead
            s32 key = ctl_KeyboardRead();
            switch (key) {
            case '+':
            case '-':
            case '=':
                if (strcmp("TEXT", obj->vtbl->Describe(3)) == 0) {
                    s32 mode = 0;
                    FettObject_GetVal6(obj, 5, &mode, 0, 0, 0);
                    if (mode == 0) {
                        handle = 3;
                        dx = (key != '-') ? 10 : -10;
                    } else if (mode == 1) {
                        handle = 4;
                        dx = (key != '-') ? 10 : -10;
                    } else if (mode == 2) {
                        handle = 4;
                        dx = (key != '-') ? -10 : 10;
                    }
                }
                break;
            case 'C':
                if (strcmp("TEXT", obj->vtbl->Describe(3)) == 0)
                    FettObject_SetVal6(obj, 5, 1, 0, 0, 0);
                break;
            case 'H':   // hide / unhide
                obj->flags ^= F_HIDDEN;
                OBJ_LAID_OUT(obj) = 0;
                break;
            case 'L':
                if (strcmp("TEXT", obj->vtbl->Describe(3)) == 0)
                    FettObject_SetVal6(obj, 5, 0, 0, 0, 0);
                break;
            case 'R':
                if (strcmp("TEXT", obj->vtbl->Describe(3)) == 0)
                    FettObject_SetVal6(obj, 5, 2, 0, 0, 0);
                break;
            case '0': case '1': case '2': case '3': case '4':
            case '5': case '6': case '7': case '8': case '9':
                OBJ_MODE(obj) = key - '0';
                break;
            case 0x13b: OBJ_CURSOR(obj) = 0; break;   // F1..F3: cursor shape
            case 0x13c: OBJ_CURSOR(obj) = 1; break;
            case 0x13d: OBJ_CURSOR(obj) = 3; break;
            case 0x148:   // up
                dx = 0;
                dy = ctrled ? -10 : -1;
                break;
            case 0x14b:   // left
                dx = ctrled ? -10 : -1;
                dy = 0;
                break;
            case 0x14d:   // right
                dx = ctrled ? 10 : 1;
                dy = 0;
                break;
            case 0x150:   // down
                dx = 0;
                dy = ctrled ? 10 : 1;
                break;
            case 0x154: case 0x155: case 0x156: case 0x157: case 0x158: case 0x159:
            case 0x15d:
                if (strcmp("TEXT", obj->vtbl->Describe(3)) == 0)
                    FettObject_SetVal6(obj, 6, (key - 0x153) % 10, 0, 0, 0);
                break;
            default:
                break;
            }

            if (dx != 0 || dy != 0) {
                if ((obj->flags & F_LOCKED) == 0) {
                    FettObject_ResizeDrag(obj, handle, 0, 0, screen->width, screen->height, 1);
                    FettDirty_Flush(0);
                    FettObject_Relayout(obj, ticks, 1, 1);
                    FettObject_ResizeDrag(obj, handle, dx, dy, screen->width, screen->height, 0);
                    if (drag >= 0)
                        FettObject_ResizeDrag(obj, handle, -dx, dy, screen->width, screen->height, 0);
                    FettObject_Relayout(obj, ticks, 1, 1);
                    FettObject_DrawAll(screen, unused, ticks, editorMode);
                    ((VideoPresentFn)g_videoSvc[2])(screen, 0, 0, unused);
                    obj->vtbl->Refresh(obj, 1);
                }
            }
        }
    }

    // ---- 4. nothing under the cursor ----
    if (cursorOver == 0) {
        FettGui_SetCursor(0);
        if (editorMode == 0) {
            FettObject_SetHilite(0);
            FettObject_Select(0, 0, ticks, editorMode);
        }
    } else {
        *cursorFlag = 1;
    }
    return 0;
}
RE_HOOK(0x004EDE73, FettObject_HandleInput);
