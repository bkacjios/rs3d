// fett GUI window system (INSANE "GUI=insane", source files Winobj.c / Window.c): the window object, the control
// records that follow it, and the services the GUI module acquires. One struct for every Win_* function.
#pragma once
#include "re/hook.h"
#include "insane/core.h"
#include "insane/insane.h"

typedef struct GuiWindow GuiWindow;

// Window procedure: win, message, a, userdata (+0x8c), p1..p4 (see GuiMsg). Control class procs get the class
// record in place of userdata (Win_ClassProc substitutes it).
typedef s32(__cdecl *GuiWinProc)(GuiWindow *win, s32 msg, s32 a, s32 user, s32 p1, s32 p2, s32 p3, s32 p4);

// Messages sent to a window proc. p1.. depend on the message.
enum GuiMsg {
    GMSG_PAINT = 0,      // p1 = InsaneRect *clip (in surface coordinates), p2 = GuiPaintFlag bits
    GMSG_MOUSE_DOWN = 1, // p1 x, p2 y, p3 buttons, p4 previous buttons
    GMSG_MOUSE_MOVE = 2, // p1 x, p2 y, p3 previous x, p4 previous y
    GMSG_KEY = 3,        // p1 key code
    GMSG_RESHAPE = 4,    // p1 = old rect (parent relative), p2 = InsaneRect *new (may be changed; return 1 = proc
                         // already stored it), p3 = parent, p4 = parent rect
    GMSG_NOTIFY = 5,     // control -> its owner callback: p1 = new state or value
    GMSG_EDIT = 7,       // text line control: a = 0xc, p1 = text
    GMSG_PAINTED = 0xa,  // sent to the owner callback after the paint when the control flag 0x10 is set
    GMSG_COMMAND = 0xb,  // a = 0x12 close, 0x13 ask, 0x14 select
    GMSG_COMMAND2 = 0xc, // field: copy the text out to p1
    GMSG_MOUSE_UP = 0xf,
};

enum GuiPaintFlag {
    GPF_PRESSED = 1,  // Win_Invalidate(win, 0, 1): drawn pressed
    GPF_DISABLED = 2, // window has GWF_DISABLED
    GPF_FOCUS = 4,    // the window is the active one
};

enum GuiWindowFlag {
    GWF_SURFACE_GIVEN = 1,  // a bitmap was supplied by the creator (no own bitmap is allocated)
    GWF_IN_PARENT = 2,      // draws into the surface of its parent (no own bitmap)
    GWF_CAPTURE = 4,        // activation also captures the mouse
    GWF_DISABLED = 8,       // passes GPF_DISABLED to the paint message
    GWF_DESTROYED = 0x10,   // marked by Win_Destroy, freed by Win_ReapDestroyed; skipped by painting and routing
    GWF_X_PERCENT = 0x100,  // x is in 1/1000 of the parent width
    GWF_Y_PERCENT = 0x200,
    GWF_W_PERCENT = 0x400,
    GWF_H_PERCENT = 0x800,
    GWF_W_ADD_PARENT = 0x1000,  // w += parent width
    GWF_H_ADD_PARENT = 0x2000,
    GWF_X_FROM_RIGHT = 0x4000,  // x += parent width - w
    GWF_Y_FROM_BOTTOM = 0x8000,
    GWF_IN_CLIENT = 0x10000,    // relative to the parent's client area (inside its margins)
    GWF_BACK = 0x20000,         // listed last among its siblings (painted first)
};

// The window object (0xa4 bytes); the class record of a control follows directly (classData == this + 1).
// Coordinates: "surface" ones are in the bitmap the window draws into, "screen" ones are absolute on the desktop.
struct GuiWindow {
    LecNode node;              // +0x00 link in the parent's child list (first = frontmost)
    InsaneBitmap *surface;     // +0x08 bitmap the window draws into: own bitmap, or the one of the nearest ancestor
    InsaneRect surfaceRect;    // +0x0c position (x,y) and size (w,h) of the window in that bitmap
    InsaneRect screenRect;     // +0x1c position and size on the desktop
    InsaneRect clientSurface;  // +0x2c client area (inside the margins) in the surface
    InsaneRect clientScreen;   // +0x3c client area on the desktop
    void *classData;           // +0x4c control class record
    GuiWinProc proc;           // +0x50
    LecList children;          // +0x54 (first at +0x58, end marker = +0x5c, link at +4)
    GuiWindow *parent;         // +0x64
    InsaneBitmap *bitmap;      // +0x68 own backing bitmap (0 for GWF_IN_PARENT / GWF_SURFACE_GIVEN windows)
    InsaneRect rect;           // +0x6c position relative to the parent (x,y) and size (w,h)
    InsaneRect request;        // +0x7c rect as requested by the creator (before Win_ResolveRect)
    s32 user;                  // +0x8c userdata passed to the proc
    u32 flags;                 // +0x90 GuiWindowFlag
    s32 marginTop;             // +0x94
    s32 marginBottom;          // +0x98
    s32 marginLeft;            // +0x9c
    s32 marginRight;           // +0xa0
};
_Static_assert(sizeof(GuiWindow) == 0xa4, "GuiWindow is 0xa4 bytes");
_Static_assert(__builtin_offsetof(GuiWindow, children) == 0x54, "children");
_Static_assert(__builtin_offsetof(GuiWindow, parent) == 0x64, "parent");
_Static_assert(__builtin_offsetof(GuiWindow, flags) == 0x90, "flags");

#define GUI_WIN_FIRST_CHILD(w) ((GuiWindow *)(w)->children.first)
#define GUI_WIN_CHILD_END(w) ((GuiWindow *)&(w)->children.last)
#define GUI_WIN_NEXT(c) ((GuiWindow *)(c)->node.succ)
#define GUI_WIN_PREV(c) ((GuiWindow *)(c)->node.pred)

// The owner's callback of a control (record +4): gets every message of the control first (return 1 = handled),
// plus GMSG_NOTIFY (5) and GMSG_PAINTED (0xa, when the control flag 0x10 is set). `cookie` is the record's +0xc.
typedef s32(__cdecl *GuiNotifyFn)(GuiWindow *win, s32 msg, s32 a, s32 cookie, s32 p1, s32 p2, s32 p3, s32 p4);

// Palette indices a control draws with (the table 0x63a4b0 and its three siblings are the defaults).
typedef struct GuiColors {
    u8 c[8];
} GuiColors;
#define GUI_DEFAULT_COLORS ((const GuiColors *)0x0063A4B0)

// Control class records: every one starts with these four fields (kind is the Win_Create* "kind" argument).
#define GUI_CTL_HEAD    \
    u8 kind;            \
    u8 pad1[3];         \
    GuiNotifyFn notify; \
    u32 flags;          \
    s32 cookie;

// Control kinds the code tests for.
enum GuiCtlKind {
    GCK_PUSH_BUTTON = 0x14,
    GCK_TOGGLE_BUTTON = 0x15,
    GCK_SCROLL_UP = 0x1b, // arrow button kinds (text starts with these codes)
    GCK_SCROLL_DOWN = 0x1c,
    GCK_SCROLL_TEXT = 0x1f,
    GCK_FRAME_FILLED = 0x6f,
};

// Label (0x10 bytes, class proc 00565c1d): just the common head.
typedef struct GuiLabelCtl {
    GUI_CTL_HEAD
} GuiLabelCtl;

// Button (0x28 bytes, class proc Win_ButtonProc): kind 0x14 push button, 0x15 toggle button (flag 0x10000 = on).
typedef struct GuiButtonCtl {
    GUI_CTL_HEAD
    const GuiColors *colors; // +0x10
    const char *text;        // +0x14 (first byte 0x1b / 0x1c = arrow glyph, centred one pixel left)
    s32 key;                 // +0x18 hotkey with flag bits 0x2000 / 0x4000 (dotted underline), 0 = none
    s32 underX;              // +0x1c hotkey underline: offset from the window, -1 = none
    s32 underY;              // +0x20
    s32 underW;              // +0x24
} GuiButtonCtl;

// Frame (class proc Win_FrameProc, created by Win_CreateFrame): a bevel drawn with three colour indices.
typedef struct GuiFrameCtl {
    GUI_CTL_HEAD
    const GuiColors *colors; // +0x10
    s32 pad14;
    s32 lightIdx;            // +0x18
    s32 midIdx;              // +0x1c (filled frames only)
    s32 darkIdx;             // +0x20
} GuiFrameCtl;

// Picture / text caption (class proc Win_PictureProc), 0x2c bytes. No owner callback.
typedef struct GuiPictureCtl {
    GUI_CTL_HEAD
    const GuiColors *colors; // +0x10
    const char *text;        // +0x14 drawn with the TEXT service
    s32 fgIdx;               // +0x18
    s32 bgIdx;               // +0x1c
    u32 textFlags;           // +0x20 TEXT_* draw flags; bit 0 / bit 1 = centre / right align on x
    s32 x0, y0;              // +0x24, +0x28 requested position
} GuiPictureCtl;

// Single line text field (class proc Win_FieldProc, created by Win_CreateField with userSize = capacity + 1).
typedef struct GuiFieldCtl {
    GUI_CTL_HEAD
    const GuiColors *colors; // +0x10
    s32 maxLen;              // +0x14 capacity in characters
    s32 caret;               // +0x18 insert position; negative = the whole text is selected
    s32 textX;               // +0x1c x of the first character in the surface
    s32 focused;             // +0x20 painted as the active window
    char text[];             // +0x24
} GuiFieldCtl;

// Dialog window (class proc Win_DialogProc), 0x30 bytes.
typedef struct GuiDialogCtl {
    GUI_CTL_HEAD
    const GuiColors *colors; // +0x10
    const char *title;       // +0x14
    s32 titleTextH;          // +0x18
    s32 titleBarH;           // +0x1c height of the title bar (margin top = this + 2)
    s32 borderBottom;        // +0x20
    s32 borderLeft;          // +0x24
    s32 borderRight;         // +0x28
    GuiWindow *closeButton;  // +0x2c
} GuiDialogCtl;

// Choice / drop-down control (class proc Win_ChoiceProc, created by Win_CreateChoice), 0x30 bytes. Kind 0x1f shows the
// selected entry in a sunken box with an arrow button (proc Win_ChoiceButtonProc, window `button`) next to it.
typedef struct GuiChoiceCtl {
    GUI_CTL_HEAD
    const GuiColors *colors; // +0x10
    s32 count;               // +0x14 number of entries
    const char **items;      // +0x18 entry texts; a leading '>' per level marks a sub menu entry
    const s32 *keys;         // +0x1c hotkey of every entry (0 = none) or NULL
    s32 itemH;               // +0x20 row height of the popup (widest text + 4, at least 10 scaled pixels)
    GuiWindow *button;       // +0x24 the arrow button
    s32 selected;            // +0x28 entry shown, -1 = none
    s32 buttonW;             // +0x2c width of the arrow button (kind 0x1f)
} GuiChoiceCtl;

// 16x16 colour grid (class proc Win_PaletteProc, created by Win_CreatePalette), 0x134 bytes. Cell n is the palette
// colour n (column = n / 16, row = n % 16). The `count` entries from `first` are selectable; `marks` holds one flag per
// entry (selected).
typedef struct GuiPaletteCtl {
    GUI_CTL_HEAD
    const GuiColors *colors; // +0x10 (the grid indexes it far beyond 8 entries: the colour table of the palette)
    u8 *marks;               // +0x14 flag per entry; points at `inlineMarks` unless the creator gave a buffer
    u8 inlineMarks[0x100];   // +0x18
    s32 first;               // +0x118 first selectable colour
    s32 count;               // +0x11c number of selectable colours
    s32 maxMarked;           // +0x120 how many may be marked at once (1 = single choice)
    s32 gridX;               // +0x124 position of the grid in the window
    s32 gridY;               // +0x128
    s32 cellW;               // +0x12c
    s32 cellH;               // +0x130
} GuiPaletteCtl;
_Static_assert(sizeof(GuiPaletteCtl) == 0x134, "GuiPaletteCtl is 0x134 bytes");

// Radio button group in a frame with a title (class proc Win_RadioGroupProc, created by Win_CreateRadioGroup),
// 0x58 bytes. Note the order differs from the other controls: colours at +0xc, cookie at +0x10.
typedef struct GuiRadioGroupCtl {
    u8 kind;
    u8 pad1[3];
    GuiNotifyFn notify;      // +0x04
    u32 flags;               // +0x08 (2 = no frame)
    const GuiColors *colors; // +0x0c
    s32 cookie;              // +0x10
    const char *title;       // +0x14
    const char **items;      // +0x18 label of every button
    s32 selected;            // +0x1c
    s32 count;               // +0x20
    s32 v24, v28;            // +0x24, +0x28 creator arguments, not used by the class proc
    s32 titleH;              // +0x2c height of the title text
    s32 headerH;             // +0x30 height of the title band
    s32 frameX, frameY;      // +0x34, +0x38 frame rectangle (relative to the window)
    s32 frameW, frameH;      // +0x3c, +0x40
    s32 boxX, boxY;          // +0x44, +0x48 first button (relative to the window)
    s32 boxW, boxH;          // +0x4c, +0x50 button size
    s32 rowH;                // +0x54 distance of the rows
} GuiRadioGroupCtl;
_Static_assert(sizeof(GuiRadioGroupCtl) == 0x58, "GuiRadioGroupCtl is 0x58 bytes");

// ---- services the GUI module acquires (pointers at 0x72b540..0x72b55c) ----
typedef struct GuiBitmapSvc {
    s32(__cdecl *Create)(InsaneBitmap **out, s32 w, s32 h, s32 format); // +0x00 0 = ok
    void *slot1;
    void(__cdecl *Free)(InsaneBitmap **bmp); // +0x08
} GuiBitmapSvc;

typedef struct GuiMemSvc {
    void *(__cdecl *Alloc)(u32 size, const char *file, s32 line); // +0x00
    void(__cdecl *Free)(void *p, const char *file, s32 line);     // +0x04
} GuiMemSvc;

typedef struct GuiVideoSvc {
    void *slot0, *slot1;
    void(__cdecl *Present)(InsaneBitmap *bmp, s32 x, s32 y, InsaneRect *clip); // +0x08 copy to the screen
    void *slot3;
    void(__cdecl *SetPalette)(const u8 *rgba); // +0x10 (Win_Create passes GUI_PALETTE for the desktop)
} GuiVideoSvc;

typedef struct GuiMouseSvc {
    void *slot0, *slot1, *slot2, *slot3, *slot4, *slot5;
    void(__cdecl *GetState)(s32 *x, s32 *y, s32 *buttons, s32 unused); // +0x18
    void(__cdecl *Idle)(s32 arg);                                        // +0x1c
} GuiMouseSvc;

typedef struct GuiKeySvc {
    s32(__cdecl *GetKey)(s32 arg);   // +0x00
    s32(__cdecl *IsKeyDown)(s32 key); // +0x04
} GuiKeySvc;

typedef struct GuiTimerSvc {
    void *slot0, *slot1, *slot2, *slot3, *slot4;
    void(__cdecl *Sleep)(s32 ms); // +0x14
} GuiTimerSvc;

// ---- window system entry points (winobj.c, window.c) ----
s32 __cdecl Win_Create(GuiWindow **out, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiWinProc proc, s32 user,
                       u32 flags, InsaneBitmap *bitmap, s32 userSize);
void __cdecl Win_Destroy(GuiWindow **win);
void __cdecl Win_ReapDestroyed(void);
s32 __cdecl Win_FindDestroyed(GuiWindow *win);
void __cdecl Win_FreeTree(GuiWindow **win);
void __cdecl Win_ResolveRect(s32 *x, s32 *y, s32 *w, s32 *h, GuiWindow *parent, u32 flags);
void __cdecl Win_SetMargins(GuiWindow *win, s32 top, s32 bottom, s32 left, s32 right);
s32 __cdecl Win_ActivatePrevious(GuiWindow *win);
void __cdecl Win_SetScroll(GuiWindow *win, s32 x, s32 y, u32 flags);
void __cdecl Win_SetClientSize(GuiWindow *win, s32 w, s32 h);
void __cdecl Win_Invalidate(GuiWindow *win, InsaneRect *rect, s32 flag);
void __cdecl Win_Update(GuiWindow *win, InsaneRect *clip, s32 flag);
void __cdecl Win_Redraw(GuiWindow *win, InsaneRect *rect, u32 flag);
void __cdecl Win_UpdateRegion(GuiWindow *win, GuiWindow *top, InsaneRect *rects, s32 *count, s32 flag);
void __cdecl Win_Relayout(GuiWindow *win, s32 resize);
void __cdecl Win_RelayoutChildren(GuiWindow *win, s32 resize);
s32 __cdecl Win_ClassProc(GuiWindow *win, s32 msg, s32 a, s32 unused, s32 p1, s32 p2, s32 p3, s32 p4);
void __cdecl Win_ToggleControl(GuiWindow *win, u8 *ctl);

// Control creators (win_create.c). Every one builds the Win_Create flags from the control flags, creates a window with
// the control's class proc and fills the record. `notify` / `cookie` are the owner callback and its argument, `colors`
// the palette indices (NULL = GUI_DEFAULT_COLORS).
s32 __cdecl Win_CreateLabel(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, s32 cookie, u32 flags);
s32 __cdecl Win_CreateFrame(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, s32 cookie, u32 flags, const GuiColors *colors, s32 lightIdx, s32 midIdx, s32 darkIdx);
s32 __cdecl Win_CreateButton(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, s32 cookie, u32 flags, const GuiColors *colors, const char *text, s32 key);
s32 __cdecl Win_CreateRadioGroup(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, s32 cookie, u32 flags, const GuiColors *colors, const char *title, s32 v28, const char **items, s32 count, s32 v24, s32 selected);
s32 __cdecl Win_CreatePalette(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, s32 cookie, u32 flags, const GuiColors *colors, s32 first, s32 count, s32 maxMarked, u8 *marks);
s32 __cdecl Win_CreatePicture(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, s32 cookie, u32 flags, const GuiColors *colors, const char *text, s32 fgIdx, s32 bgIdx, u32 textFlags);
s32 __cdecl Win_CreateField(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, s32 cookie, u32 flags, const GuiColors *colors, const char *str, s32 userSize);
s32 __cdecl Win_CreateDialog(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, s32 cookie, u32 flags, const GuiColors *colors, InsaneBitmap *bitmap, const char *title);
s32 __cdecl Win_CreateChoice(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, s32 cookie, u32 flags, const GuiColors *colors, const char *buttonText, s32 buttonKey, const char **items, s32 count, const s32 *keys);

// win_ctrl.c: sets the label and hotkey of a button
void __cdecl Win_ButtonSetText(GuiWindow *win, GuiButtonCtl *ctl, const char *text, s32 key);



// ---- GUI module globals ----
#define g_guiFont RE_GLOBAL(0x0072B520, TextFont *)           // font set of the screen (text service argument)
#define g_guiFontW RE_GLOBAL(0x0072B524, s32)                 // cached metrics of that font
#define g_guiFontH RE_GLOBAL(0x0072B528, s32)
#define g_guiRoot RE_GLOBAL(0x0072B52C, GuiWindow *)          // the desktop window
#define g_guiFocus RE_GLOBAL(0x0072B530, GuiWindow *)         // window that gets key input
#define g_guiCapture RE_GLOBAL(0x0072B534, GuiWindow *)       // window that gets mouse input (0 = root)
#define g_svcBitmap RE_GLOBAL(0x0072B540, GuiBitmapSvc *)
#define g_svcKeyboard RE_GLOBAL(0x0072B548, GuiKeySvc *)
#define g_svcMemory RE_GLOBAL(0x0072B54C, GuiMemSvc *)
#define g_svcMouse RE_GLOBAL(0x0072B550, GuiMouseSvc *)
#define g_svcText RE_GLOBAL(0x0072B554, TextVtbl *)
#define g_svcTimer RE_GLOBAL(0x0072B558, GuiTimerSvc *)
#define g_svcVideo RE_GLOBAL(0x0072B55C, GuiVideoSvc *)
#define g_guiHost RE_GLOBAL(0x0072B560, LecShareHost *)

// Runs the owner callback of a control first: returns 1 when it handled the message (res = 1), else the callback's
// value in *res (0 without callback).
static inline s32 GuiCtl_Prehook(GuiWindow *win, GuiNotifyFn notify, s32 cookie, s32 msg, s32 a, s32 p1, s32 p2, s32 p3, s32 p4, s32 *res)
{
    if (notify != 0) {
        s32 r = notify(win, msg, a, cookie, p1, p2, p3, p4);
        if (r == 1)
            return 1;
        if (r != *res)
            *res = r;
    }
    return 0;
}

// ---- bitmap drawing helpers the controls use (renderer / insane code, still original) ----
RE_FUNC(0x005B8D30, void, __cdecl, Bitmap_FillFrame, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 c0, s32 c1, s32 c2));
RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 color));
RE_FUNC(0x00531BEE, void, __cdecl, Bitmap_HLine, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 len, s32 color));
RE_FUNC(0x00531D2C, void, __cdecl, Bitmap_VLine, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 len, s32 color));
RE_FUNC(0x005309E0, void, __cdecl, Bitmap_DrawLine, (InsaneBitmap * bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 color));
RE_FUNC(0x005B9190, void, __cdecl, Bitmap_DrawPatternLine, (InsaneBitmap * bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 patLen, const u8 *pat, s32 mask));
// 005b8df0: XORs a rectangle with a colour (caret / selection of the text field)
RE_FUNC(0x005B8DF0, void, __cdecl, Bitmap_XorRect, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 color));
// 005b90f6: fills a rectangle with a repeating pattern (patW x patH bytes at `pat`, here 2 x 2)
RE_FUNC(0x005B90F6, void, __cdecl, Bitmap_FillPattern, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, const u8 *pat, s32 patW, s32 patH));

// 005507e3: out = a clipped to b; returns nonzero when the result is empty (w or h < 1)
RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect_w, (InsaneRect * out, const InsaneRect *a, const InsaneRect *b));
