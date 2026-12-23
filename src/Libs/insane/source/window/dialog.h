// dialog library (INSANE "GUI=insane", source files in F:\btm\INSANE\source\WINDOW): records of the dialogs, the
// file list control and the scroll bar control, and the helpers they share. Names after the role the code shows; a name
// marked "(guess)" in a comment is not certain.
#pragma once
#include <stdarg.h>
#include "Libs/insane/source/FILE/file.h"
#include "Libs/insane/source/window/window.h"

// ---- original CRT / helper functions the dialogs call (cdecl) ----
RE_FUNC(0x0059EC10, char *, __cdecl, Dlg_Strcpy, (char *dst, const char *src));
RE_FUNC(0x0059EFB0, s32, __cdecl, Dlg_Stricmp, (const char *a, const char *b));
RE_FUNC(0x0059ED00, s32, __cdecl, Dlg_Strlen, (const char *s));
RE_FUNC(0x0059E470, s32, __cdecl, Dlg_Sprintf, (char *dst, const char *fmt, ...));
RE_FUNC(0x005A24A0, s32, __cdecl, Dlg_Sscanf, (const char *src, const char *fmt, ...));

RE_FUNC(0x005A2DD0, s32, __cdecl, Dlg_Vsprintf, (char *dst, const char *fmt, va_list args));

// Original procs and owner callbacks that are stored by their original addresses (the hooks redirect the calls)
#define DLG_NOTIFY_ACCEPT_ENTER ((GuiNotifyFn)RE_CODE(0x00568002))   // Gui_ProcAcceptEnter
#define DLG_NOTIFY_ACCEPT_DEFAULT ((GuiNotifyFn)RE_CODE(0x00567FEC)) // Gui_ProcAcceptDefault

s32 __cdecl Gui_MaxTextWidth(s32 current, const char *text);
s32 __cdecl Gui_MaxTextHeight(s32 current, const char *text);
s32 __cdecl Gui_PostEvent(s32 x, s32 y, s32 buttons, s32 key);

// Directory service (0x72b544): list directories / files, parent directory, joined paths, drives.
RE_VAR(0x0072B544, DirectoryVtbl *, g_svcDirectory);

s32 __cdecl Dlg_GetString(void *parent, const char *title, s32 maxLen, char *buf, char *initial);
s32 __cdecl Dlg_GetStringUpper(void *parent, const char *title, s32 maxLen, char *buf, char *initial);
s32 __cdecl Dlg_GetStringNumber(void *parent, const char *title, s32 maxLen, char *buf, char *initial);
void **__cdecl Dlg_ProgressOpen(const char *colors, const char *title, const char *a, s32 b);
s32 __cdecl Dlg_ProgressUpdate(void **dlg, s32 cur, s32 max, const char *fmt, ...);
void __cdecl Dlg_ProgressClose(void **progress);

// 1/40 of the screen width, at least 16: the unit of every control size in these dialogs
static inline s32 Dlg_Unit(void)
{
    s32 m = (g_guiRoot->screenRect.w * 8) / 0x140; // root +0x24 is the surface width
    return m < 0x10 ? 0x10 : m;
}

// ---- Dlg_Run template: a dialog described by a table of items ----
typedef struct DlgItem DlgItem;
typedef struct DlgTemplate DlgTemplate;

// Item kinds (byte at +0): 0 button, 1 slider with text, 2 radio group, 4 choice, 6 caption, 7 frame, 8 text field.
// The record is 0x5c bytes; `control` / `label` are filled by Dlg_Run.
struct DlgItem {
    u8 kind;               // +0x00
    u8 pad[3];
    s32 *value;            // +0x04 current value (slider, choice, radio) or the text buffer (field)
    const char *text;      // +0x08 button text / label / caption
    s32 labelX, labelY;    // +0x0c, +0x10 position of the label
    s32 x, y, w, h;        // +0x14 .. +0x20
    s32 min, max;          // +0x24, +0x28 slider range / field capacity
    s32 pad2c[2];          // +0x2c, +0x30
    u32 flags;             // +0x34 control flags (bit 0x40 forced on)
    const char **choices;  // +0x38 choice / radio entries
    s32 choiceCount;       // +0x3c
    const s32 *keys;       // +0x40 hotkeys of the entries
    s32 key;               // +0x44 hotkey of a button
    GuiWindow *control;    // +0x48
    GuiWindow *label;      // +0x4c
    DlgTemplate *owner;    // +0x50
    const GuiColors *colors; // +0x54
    s32 pad58;
};
_Static_assert(sizeof(void*) != 4 || (sizeof(DlgItem) == 0x5c), "DlgItem is 0x5c bytes");

struct DlgTemplate {
    s32 pad0, pad4;
    s32 x, y, w, h;          // +0x08 .. +0x14 dialog rectangle
    const char *title;       // +0x18
    s32 (__cdecl *callback)(InsaneBitmap *surface, InsaneRect *rect, s32 index); // +0x1c called for every changed item
    s32 count;               // +0x20 number of items
    DlgItem *items;          // +0x24
    GuiWindow *window;       // +0x28 the dialog window while it runs
    s32 result;              // +0x2c 1 / 2 / 3 / 4 set by the item callbacks (3 = refresh, 4 = update only)
};

// ---- number rows of the value dialog (Dlg_Slot30): 0x28 bytes each ----
typedef struct DlgValueRow {
    const char *text;       // +0x00 caption; for a radio row the labels separated by TAB
    s32 *valuePtr;          // +0x04 where the result goes
    s32 value;              // +0x08 current value
    s32 lo, hi;             // +0x0c, +0x10 range (hi <= 0: radio row with -hi + lo + 1 choices... see Dlg_Slot30)
    GuiWindow *scroll;      // +0x14 scroll bar
    GuiWindow *field;       // +0x18 number field
    s32 textH;              // +0x1c text height
    s32 rowH;               // +0x20 height of the row
    GuiWindow *next;        // +0x24 window that gets the focus on Tab
} DlgValueRow;
_Static_assert(sizeof(void*) != 4 || (sizeof(DlgValueRow) == 0x28), "DlgValueRow is 0x28 bytes");

void __cdecl Dlg_ValueApply(DlgValueRow *row);

// ---- list box of Dlg_ChooseFromListEx (record of the label control, 0x20 bytes) ----
typedef struct DlgListBox {
    s32 selected;           // +0x00
    s32 first;              // +0x04 first visible entry
    s32 visible;            // +0x08 number of visible rows
    s32 count;              // +0x0c
    s32 rowH;               // +0x10
    const char *(__cdecl *getText)(s32 index); // +0x14
    const u8 *colors;       // +0x18
    GuiWindow *window;      // +0x1c scroll bar (guess: the owner of the notification)
} DlgListBox;

// ---- scroll bar control (class proc 0055dc3a, created by 0055da60); 0x74 bytes ----
// Kind 0x28 = horizontal, 0x29 = vertical. The thumb length is track * pageNum / pageDen (at least the width of an arrow).
typedef struct DlgScrollCtl {
    u8 kind;                // +0x00
    u8 pad1[3];
    GuiNotifyFn notify;     // +0x04
    u32 flags;              // +0x08 control flags
    const GuiColors *colors; // +0x0c
    intptr_t cookie;             // +0x10
    s32 value;              // +0x14 position, 0 .. range
    s32 range;              // +0x18
    s32 pageNum, pageDen;   // +0x1c, +0x20
    s32 step;               // +0x24 change of one arrow click
    InsaneRect thumb;       // +0x28 (surface coordinates, set by the paint)
    InsaneRect track;       // +0x38
    InsaneRect arrow1;      // +0x48 left / top arrow
    InsaneRect arrow2;      // +0x58 right / bottom arrow
    s32 thumbPressed;       // +0x68
    s32 arrow2Pressed;      // +0x6c
    s32 arrow1Pressed;      // +0x70
} DlgScrollCtl;
_Static_assert(sizeof(void*) != 4 || (sizeof(DlgScrollCtl) == 0x74), "DlgScrollCtl is 0x74 bytes");

// ---- file list control (class proc 0055c2c4, created by 0055ba90); 0x8144 bytes ----
enum { FILELIST_MAX_ENTRIES = 500, FILELIST_NAME = 64, FILELIST_PATH = 200 };
typedef struct DlgFileFilter {
    s32 selected;           // index of the pattern in use
    s32 count;
    const char *patterns[]; // +0x08
} DlgFileFilter;

typedef struct DlgFileList {
    u8 kind;                // +0x000
    u8 pad1[3];
    GuiNotifyFn notify;     // +0x004
    u32 flags;              // +0x008 control flags (1 = activate on creation, 0x10 = send GMSG_PAINTED)
    intptr_t cookie;             // +0x00c
    const GuiColors *colors; // +0x010
    GuiWindow *vscroll;     // +0x014 vertical scroll bar
    GuiWindow *drivesButton; // +0x018
    GuiWindow *gotoButton;  // +0x01c
    GuiWindow *filterChoice; // +0x020
    s32 keysEnabled;        // +0x024 keys are only handled when nonzero (never set in the code seen)
    DlgFileFilter *filter;  // +0x028
    s32 lastClick;          // +0x02c entry of the last click (double click detection)
    s32 lastClickTime;      // +0x030 timer service value of that click
    char drives[26][30];    // +0x034 drive names
    s32 driveCount;         // +0x340
    s32 gridX, gridY;       // +0x344, +0x348 the grid of entries in the window
    s32 gridW, gridH;       // +0x34c, +0x350
    char path[FILELIST_PATH]; // +0x354
    char names[FILELIST_MAX_ENTRIES][FILELIST_NAME]; // +0x41c "- PARENT -" row, directories, files
    s32 parentEnd;          // +0x811c entries before this index are the "- PARENT -" row
    s32 dirEnd;             // +0x8120 directories end here
    s32 count;              // +0x8124 total
    s32 scroll;             // +0x8128 first visible entry
    s32 selected;           // +0x812c
    s32 cols, rows;         // +0x8130, +0x8134 visible grid
    s32 cellH, cellW;       // +0x8138, +0x813c
    s32 started;            // +0x8140 the first message filled the list
} DlgFileList;
_Static_assert(sizeof(void*) != 4 || (sizeof(DlgFileList) == 0x8144), "DlgFileList is 0x8144 bytes");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(DlgFileList, names) == 0x41c), "names");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(DlgFileList, path) == 0x354), "path");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(DlgFileList, cellW) == 0x813c), "cellW");

// ---- control creators (win_create.c) ----
s32 __cdecl Win_CreateScrollBar(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                                intptr_t cookie, u32 flags, const GuiColors *colors, s32 value, s32 max, s32 pageNum, s32 pageDen,
                                s32 step);
s32 __cdecl Win_CreateFileList(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                               intptr_t cookie, u32 flags, const GuiColors *colors, DlgFileFilter *filter);

// ---- multi line text editor control (Dlg_TextEditor 0055eb00, class proc 0055f150; wobedit.c); 0x5c bytes + rows ----
// The text is `maxRows` rows of 256 bytes each (NUL terminated, so at most 255 characters); `usedRows` of them are in
// use. The view shows `rows` rows of `cols` characters from (scrollX, scrollY); the cursor (curX, curY) is relative to
// the view, the selection anchor is absolute.
typedef struct WobEditCtl {
    u8 kind;                 // +0x00
    u8 pad1[3];
    GuiNotifyFn notify;      // +0x04
    u32 flags;               // +0x08 control flags (1 = activate on creation, 0x10 = send GMSG_PAINTED)
    const GuiColors *colors; // +0x0c
    intptr_t cookie;              // +0x10
    GuiWindow *vscroll;      // +0x14 scroll bar
    GuiWindow *menu;         // +0x18 "Edit" menu (choice control)
    s32 maxRows;             // +0x1c
    s32 usedRows;            // +0x20
    s32 cols, rows;          // +0x24, +0x28 characters / lines the view shows
    s32 scrollX, scrollY;    // +0x2c, +0x30
    s32 curX, curY;          // +0x34, +0x38 cursor in the view
    s32 anchorX, anchorY;    // +0x3c, +0x40 other end of the selection (absolute)
    s32 inText;              // +0x44 the cursor is on a character or at the end of a line (else drawn as a dotted box)
    s32 focused;             // +0x48 painted as the active window (set by the paint, tested by mouse move and key)
    s32 textX, textY, textW, textH; // +0x4c .. +0x58 text area in the window's surface
    char text[][256];        // +0x5c
} WobEditCtl;
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(WobEditCtl, text) == 0x5c), "WobEditCtl text");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(WobEditCtl, textX) == 0x4c), "WobEditCtl textX");

s32 __cdecl Dlg_TextEditor(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, intptr_t cookie,
                           u32 flags, const GuiColors *colors, const char *text, s32 maxRows);

// ---- modal dialogs (dlg_main.c); `colors` 0 = GUI_DEFAULT_COLORS ----
s32 __cdecl Dlg_MessageBox(const GuiColors *colors, const char *title, const char *btn1, const char *btn2, const char *btn3,
                           s32 key1, s32 key2, s32 key3, const char *fmt, ...);
s32 __cdecl Dlg_ChooseFromList(const GuiColors *colors, const char *title, s32 count, const char **names, const s32 *hotkeys);
s32 __cdecl Dlg_ChooseFromListEx(const GuiColors *colors, const char *title, s32 count, s32 linesPerRow, s32 *selection,
                                 const char *(__cdecl *getText)(s32 index));
s32 __cdecl Dlg_EditText(const GuiColors *colors, const char *title, s32 maxLen, char **textPtr, char *text);
s32 __cdecl Dlg_Run(const GuiColors *colors, DlgTemplate *t);
s32 __cdecl Dlg_ValueDialog(const GuiColors *colors, const char *title, s32 count, ...);
s32 __cdecl Dlg_FileDialog(const GuiColors *colors, const char *title, char *dirOut, char *nameOut, DlgFileFilter *filter,
                           const char *dirIn, const char *nameIn);
