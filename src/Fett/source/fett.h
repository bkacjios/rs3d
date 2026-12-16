// fett Fett (SWEET) screen-object types for DLL source. Mirror of types/80_fett_fett.h
// (Ghidra-only); keep both in sync. See docs/fett.md.
#pragma once
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/clami/script.h"

typedef struct FettScrObjVtbl FettScrObjVtbl;

// One screen object, common header (0x1b0 bytes). Class data follows at +0x1b0.
typedef struct FettObject {
    LecNode node;             // +0x000 link in the global object list (0x7085f0)
    s32 classIndex;           // +0x008 index into the SCROBJECT class table (0x6596f0)
    char name[40];            // +0x00c object name (obj_ObjectFind key)
    InsaneRect rect;          // +0x034 x, y, w, h on the view
    s32 anchors[4][2];        // +0x044 per-edge (mode, value) pairs written by msg 0x109
    s32 unk_064;              // +0x064
    s32 unk_068;              // +0x068
    s32 unk_06c;              // +0x06c
    u32 color;                // +0x070
    s32 unk_074;              // +0x074
    s32 animStart;            // +0x078 timing: start tick
    s32 animLength;           // +0x07c duration (0 = static)
    s32 animEaseIn;           // +0x080
    s32 animEaseOut;          // +0x084
    s32 unk_088;              // +0x088
    s32 unk_08c;              // +0x08c
    s32 unk_090;              // +0x090
    u32 unk_094;              // +0x094
    u32 flags;                // +0x098
    void *code;               // +0x09c
    u8 unk_0a0[4];            // +0x0a0
    char linkView[0xc8];      // +0x0a4
    char linkTarget[0x40];    // +0x16c
    FettScrObjVtbl *vtbl;     // +0x1ac
} FettObject;

typedef struct FettScrObjVtbl {
    char *(*Describe)(s32 what);
    s32 (*Create)(FettObject **out);
    void (*Destroy)(FettObject **obj);
    s32 (*ReadScript)(void *file, FettObject *obj);
    s32 (*WriteScript)(void *file, FettObject *obj, s32 indent);
    void *slot5;
    void *slot6;
    void *slot7;
    void (*Refresh)(FettObject *obj, s32 force);
    void (*Layout)(FettObject *obj, s32 scale, s32 force, s32 ticks);
    s32 (*Draw)(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b);
    void (*EditText)(FettObject *obj);
    void (*EditProperties)(FettObject *obj);
    void *slot13;
    void *slot14;
    s32 (*ResizeQuery)(FettObject *obj, s32 handle, s32 *dx, s32 *dy, s32 a, s32 b, s32 c);
    s32 (*MouseEvent)(FettObject *obj, s32 x, s32 y, s32 buttons);
    s32 (*SetValue)(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d);
    s32 (*GetValue)(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d);
} FettScrObjVtbl;

typedef struct ImgReadVtbl {
    char *(*Describe)(s32 what);
    s32 (*Open)(void **handle, const char *name);
    void (*Close)(void **handle);
    s32 (*GetInfo)(void *handle, u32 *width, u32 *height, u32 *rate, u32 *pixelKind, u32 *extra);
    s32 (*GetFrame)(void *handle, u8 *pixels, u32 *palette);
    s32 (*ReadImage)(u8 *pixels, u32 *palette, const char *name);
    s32 (*Accepts)(const char *name, s32 pass);
} ImgReadVtbl;

typedef struct ImgWriteVtbl {
    char *(*Describe)(s32 what);
    s32 (*Open)(void **handle, const char *name);
    void (*Close)(void **handle);
    s32 (*Setup)(void *handle);
    s32 (*WriteFrame)(void *handle, InsaneBitmap *bm, u32 *palette);
    s32 (*WriteImage)(InsaneBitmap *bm, u32 *palette, const char *name);
    s32 (*Accepts)(const char *name, s32 pass);
    s32 (*unk1c)(void);
    s32 (*unk20)(void);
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
    void (*PollEvents)(void);                                      // +0x00
    s32 (*PostEvent)(s32 x, s32 y, s32 buttons, s32 key);          // +0x04 returns the key left over
    void (*SetScreen)(InsaneBitmap *screen);                       // +0x08
    void (*stub3)(void);                                           // +0x0c
    void (*stub4)(void);                                           // +0x10
    void (*stub5)(void);                                           // +0x14
    s32 (*WinCreate)(void **out, void *parent, s32 x, s32 y, s32 w, s32 h, void *proc, s32 a, u32 flags,
                     void *bitmap, s32 userSize);                  // +0x18
    void (*WinDestroy)(void **win);                                // +0x1c
    void (*WinReapDestroyed)(void);                                // +0x20
    void (*WinResolveRect)(s32 *x, s32 *y, s32 *w, s32 *h, void *parent, u32 flags); // +0x24
    void (*WinSetMargins)(void *win, s32 left, s32 top, s32 right, s32 bottom);       // +0x28
    void (*stub11)(void);                                          // +0x2c
    void (*WinActivatePrevious)(void *win);                        // +0x30
    void (*WinSetScroll)(void *win, s32 x, s32 y, u32 flags);      // +0x34
    void (*WinSetClientSize)(void *win, s32 w, s32 h);             // +0x38
    void (*WinInvalidate)(void *win, InsaneRect *rect, s32 flag);  // +0x3c
    void (*WinUpdate)(void *win, InsaneRect *clip, s32 flag);      // +0x40 win 0 = the desktop
    void *slots17_25[9];                                           // +0x44 Win_Create* (dialog, label, button, picture, text, edit, list, scrollbar, custom)
    void *DlgTextEditor, *DlgSlot27, *DlgFileRequester, *DlgSlot29, *DlgSlot30; // +0x68..
    void *DlgChooseFromList, *DlgMessageBox, *DlgGetString, *DlgGetStringUpper, *DlgGetStringNumber; // +0x7c..
    void *DlgEditText, *DlgChooseFromListEx, *DlgRun;              // +0x90..
    void *DlgProgressOpen, *DlgProgressUpdate, *DlgProgressClose;  // +0x9c..
} GuiVtbl;

#define g_fettGui RE_GLOBAL(0x00708640, GuiVtbl *)

s32 __cdecl Fett_Begin(void);
s32 __cdecl Fett_RunFrame(u32 flags);
void __cdecl Fett_Tick(u32 flags);
