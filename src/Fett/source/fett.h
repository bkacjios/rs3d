// Fett (SWEET) screen-object types for DLL source. Mirror of types/80_fett.h
// (Ghidra-only); keep both in sync. See docs/fett.md.
#pragma once
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/clami/script.h"

typedef struct FettScrObjVtbl FettScrObjVtbl;

// One screen object: the part that all classes share; the class structs start with it. Objects are saved as
// text (ReadScript / WriteScript), never as a block of memory.
typedef struct FettObject {
    LecNode node;             // +0x000 link in the global object list (0x7085f0)
    s32 classIndex;           // +0x008 index into the SCROBJECT class table (0x6596f0)
    char name[40];            // +0x00c object name (obj_ObjectFind key)
    InsaneRect rect;          // +0x034 x, y, w, h on the view
    s32 anchors[4][2];        // +0x044 four points (x, y), set by msg 0x109
    s32 borderWidth;          // +0x064 width of the frame
    s32 borderGap;            // +0x068 gap between the rectangle and the frame
    s32 borderColor;          // +0x06c colour of the frame
    u32 color;                // +0x070
    s32 backColor;            // +0x074 colour of the shade
    s32 animStart;            // +0x078 timing: start tick
    s32 animLength;           // +0x07c duration (0 = static)
    s32 animEaseIn;           // +0x080
    s32 animEaseOut;          // +0x084
    s32 sound;                // +0x088 played when it is selected
    s32 mode;                 // +0x08c
    s32 unrolloverSound;      // +0x090 number of the sound when the pointer leaves it (dialog "Object Sounds")
    u32 cursor;               // +0x094
    u32 flags;                // +0x098
    void *code;               // +0x09c id of the compiled script (a number, SCRIPT service)
    void *parseCtx;       // +0x0a0 of the script it was read from
    char linkView[0xc8];      // +0x0a4
    char linkTarget[0x40];    // +0x16c
    FettScrObjVtbl *vtbl;     // +0x1ac
    char groupName[40];       // +0x1b0 the object it is a slave of
    u8 unk_1d8[4];            // +0x1d8
    s32 laidOut;              // +0x1dc 0: has to be laid out again
} FettObject;
RE_LAYOUT32(FettObject, 0x1e0);

// FIELD: a text line that is edited in a window.
typedef struct FettField {
    FettObject base;
    void *window;         // +0x1e0 the edit window while it exists
    s32 maxLen;               // +0x1e4 0x14
    s32 unk_1e8;              // +0x1e8
    u32 options;              // +0x1ec
    s32 laidOut;              // +0x1f0 0: Layout marks the rectangle dirty
} FettField;
RE_LAYOUT32(FettField, 0x1f4);

// A loaded picture in the table of FettGraphic_CacheFind.
typedef struct FettFrameSet {
    char *name;           // +0x00 file name, 0 = free entry
    s32 frameCount;           // +0x04
    s32 width;                // +0x08
    s32 height;               // +0x0c
    s32 format;               // +0x10
    u32 palette[0x100];       // +0x14
    InsaneBitmap * *frames; // +0x414
} FettFrameSet;
RE_LAYOUT32(FettFrameSet, 0x418);

// An entry of the link index (key and text follow the record).
typedef struct FettLinkEntry {
    LecNode node;
    char *key;            // +0x08
    char *text;           // +0x0c
    u32 keyLen;               // +0x10
    u32 textLen;              // +0x14
    s32 handle;               // +0x18 user links only (FettLink_AddLocal)
    void *object;         // +0x1c the same
    char strings[];           // +0x20
} FettLinkEntry;
RE_LAYOUT32(FettLinkEntry, 0x20);

// A link in a text that is on the screen.
typedef struct FettLink {
    LecNode node;
    InsaneRect rects[2];      // +0x08 where it was drawn
    FettLinkEntry *entry; // +0x28
    s32 rectCount;            // +0x2c
    u32 flags;                // +0x30 1 = under the cursor
    const char *start;    // +0x34 in the text
    const char *end;      // +0x38
    s32 color;                // +0x3c
    s32 hoverColor;           // +0x40
    s32 handle;               // +0x44
} FettLink;
RE_LAYOUT32(FettLink, 0x48);

// An open text database (dbs_DatabaseOpen).
typedef struct FettDb {
    char path[0x10c];         // +0x000
    void *file;               // +0x10c handle of the FILE service
    s32 cursor;               // +0x110 number of the current record
    s32 count;                // +0x114 records, -1 = not counted yet
    s32 capacity;             // +0x118 entries `index` has room for
    s32 known;                // +0x11c valid entries of it
    s32 *index;           // +0x120 file position of each known record line
} FettDb;
RE_LAYOUT32(FettDb, 0x124);

typedef struct FettScrObjVtbl {
    char *(* Describe)(s32 what);
    s32 (* Create)(FettObject **out);
    void (* Destroy)(FettObject **obj);
    s32 (* ReadScript)(void *file, FettObject *obj);
    s32 (* WriteScript)(void *file, FettObject *obj, s32 indent);
    void *slot5;
    void *slot6;
    void *slot7;
    void (* Refresh)(FettObject *obj, s32 force);
    void (* Layout)(FettObject *obj, s32 scale, s32 force, s32 ticks);
    s32 (* Draw)(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b);
    void (* EditText)(FettObject *obj);
    void (* EditProperties)(FettObject *obj);
    void *slot13;
    void *slot14;
    s32 (* ResizeQuery)(FettObject *obj, s32 handle, s32 *dx, s32 *dy, s32 a, s32 b, s32 c);
    s32 (* MouseEvent)(FettObject *obj, s32 x, s32 y, s32 buttons);
    s32 (* SetValue)(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d);
    s32 (* GetValue)(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d);
} FettScrObjVtbl;

typedef struct ImgReadVtbl {
    char *(* Describe)(s32 what);
    s32 (* Open)(void **handle, const char *name);
    void (* Close)(void **handle);
    s32 (* GetInfo)(void *handle, u32 *width, u32 *height, u32 *rate, u32 *pixelKind, u32 *extra);
    s32 (* GetFrame)(void *handle, u8 *pixels, u32 *palette);
    s32 (* ReadImage)(u8 *pixels, u32 *palette, const char *name);
    s32 (* Accepts)(const char *name, s32 pass);
} ImgReadVtbl;

typedef struct ImgWriteVtbl {
    char *(* Describe)(s32 what);
    s32 (* Open)(void **handle, const char *name);
    void (* Close)(void **handle);
    s32 (* Setup)(void *handle);
    s32 (* WriteFrame)(void *handle, InsaneBitmap *bm, u32 *palette);
    s32 (* WriteImage)(InsaneBitmap *bm, u32 *palette, const char *name);
    s32 (* Accepts)(const char *name, s32 pass);
    s32 (* unk1c)(void);
    s32 (* unk20)(void);
} ImgWriteVtbl;

// Bitmap sprite/glyph stamping (src/Libs/insane/source/image/bitblit.c). The source only supplies an
// alpha mask: `color` is the stamp colour, `alpha` selects a row of the blend table at 0x5c27f0.
void __cdecl Bitmap_StretchRow(u8 *dstPtr, InsaneBitmap *dst, const u8 *srcPtr, InsaneBitmap *src, u32 *palette,
                               s32 w, s32 h, u32 alpha, u32 color, s32 bufIdx);

// Bitmap draw helpers (image/bitimage.c)
void __cdecl Bitmap_ImageConvert(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src);
void __cdecl Bitmap_ImageScale(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src);
void __cdecl Bitmap_ImageConvertToFormat(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette);

// "GUI=insane" window service table (0x63a3d0, 42 slots; the pointer is at 0x708640).
typedef struct GuiVtbl {
    void (* PollEvents)(void);                                      // +0x00
    s32 (* PostEvent)(s32 x, s32 y, s32 buttons, s32 key);          // +0x04 returns the key left over
    void (* SetScreen)(InsaneBitmap *screen);                       // +0x08
    void (* stub3)(void);                                           // +0x0c
    void (* stub4)(void);                                           // +0x10
    void (* stub5)(void);                                           // +0x14
    s32 (* WinCreate)(void **out, void *parent, s32 x, s32 y, s32 w, s32 h, void *proc, intptr_t user, u32 flags,
                     void *bitmap, s32 userSize);                  // +0x18
    void (* WinDestroy)(void **win);                                // +0x1c
    void (* WinReapDestroyed)(void);                                // +0x20
    void (* WinResolveRect)(s32 *x, s32 *y, s32 *w, s32 *h, void *parent, u32 flags); // +0x24
    void (* WinSetMargins)(void *win, s32 left, s32 top, s32 right, s32 bottom);       // +0x28
    void (* stub11)(void);                                          // +0x2c
    void (* WinActivatePrevious)(void *win);                        // +0x30
    void (* WinSetScroll)(void *win, s32 x, s32 y, u32 flags);      // +0x34
    void (* WinSetClientSize)(void *win, s32 w, s32 h);             // +0x38
    void (* WinInvalidate)(void *win, InsaneRect *rect, s32 flag);  // +0x3c
    void (* WinUpdate)(void *win, InsaneRect *clip, s32 flag);      // +0x40 win 0 = the desktop
    void *slots17_25[9];                                           // +0x44 Win_Create* (dialog, label, button, picture, text, edit, list, scrollbar, custom)
    void *DlgTextEditor, * DlgSlot27, * DlgFileRequester, * DlgSlot29, * DlgSlot30; // +0x68..
    void *DlgChooseFromList, * DlgMessageBox, * DlgGetString, * DlgGetStringUpper, * DlgGetStringNumber; // +0x7c..
    void *DlgEditText, * DlgChooseFromListEx, * DlgRun;              // +0x90..
    void *DlgProgressOpen, * DlgProgressUpdate, * DlgProgressClose;  // +0x9c..
} GuiVtbl;

RE_VAR(0x00708640, GuiVtbl *, g_fettGui);

s32 __cdecl Fett_Begin(void);
s32 __cdecl Fett_RunFrame(u32 flags);
void __cdecl Fett_Tick(u32 flags);

// The lists. An end is compared with the list's own sentinel nodes: &list and &list.last.
RE_VAR(0x007085F0, LecList, g_fettObjList);     // all objects (FettObject.node)
RE_VAR(0x006599D0, LecList, g_linkLocalList);   // local link records (0x48 bytes)
RE_VAR(0x006599E8, LecList, g_linkIndexList);   // index entries of the link files
RE_VAR(0x00669A00, LecList, g_linkUserList);    // index entries of the "user" links
RE_VAR(0x0066C530, LecList, g_mapNodeList);     // MAPNODE objects (node at +0x1e0)
RE_VAR(0x0066C550, LecList, g_navmapList);      // NAVMAP records

typedef struct FettClass {      // an acquired SCROBJECT module
    FettScrObjVtbl *vtbl;
    const char *name;       // Describe(0)
    const char *menuText;   // Describe(3)
} FettClass;
RE_VAR(0x006596F0, FettClass[20], g_fettClasses);
