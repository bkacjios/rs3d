/* fett: Fett (SWEET) screen-object system, INSANE image readers/writers.
 * Depends on types/70..75 (insane): LecNode, LecModule, InsaneBitmap, InsaneRect. */

/* One screen object (Fett/source/Object.c). Instances are allocated by the class's Create
 * slot (size differs per class: arrow 0x1fc, radio 0x2e0), linked into the list at 0x7085f0.
 * Only the common header (0x1b0 bytes) is known; class data follows at +0x1b0. */
typedef struct FettObject {
    LecNode node;             /* +0x000 link in the global object list (0x7085f0) */
    s32 classIndex;           /* +0x008 index into the SCROBJECT class table (0x6596f0) */
    char name[40];            /* +0x00c object name (obj_ObjectFind key) */
    InsaneRect rect;          /* +0x034 x, y, w, h on the view */
    s32 anchors[4][2];        /* +0x044 per-edge (mode, value) pairs written by msg 0x109 */
    s32 unk_064;              /* +0x064 set by msg 0x106 */
    s32 unk_068;              /* +0x068 set by msg 0x107 */
    s32 unk_06c;              /* +0x06c set by msg 0x103 */
    u32 color;                /* +0x070 msg 0x104 (arrow: 0xffffffff default) */
    s32 unk_074;              /* +0x074 msg 0x105 */
    s32 animStart;            /* +0x078 timing: start tick */
    s32 animLength;           /* +0x07c duration (0 = static) */
    s32 animEaseIn;           /* +0x080 */
    s32 animEaseOut;          /* +0x084 */
    s32 unk_088;              /* +0x088 */
    s32 unk_08c;              /* +0x08c */
    s32 unk_090;              /* +0x090 */
    u32 unk_094;              /* +0x094 */
    u32 flags;                /* +0x098 bit0 visible, bit2 hidden, bit3 goes to a view (linkView), bit4 has code, bit8 disabled */
    void *code;               /* +0x09c clami thread/code handle of the object code (~CODE block) */
    u8 unk_0a0[4];            /* +0x0a0 */
    char linkView[0xc8];      /* +0x0a4 view file the object jumps to (see FettView_Goto 004ebdca) */
    char linkTarget[0x40];    /* +0x16c target object/label inside that view */
    struct FettScrObjVtbl *vtbl; /* +0x1ac class interface */
} FettObject;

/* Screen object class interface (SCROBJECT=<name>), 19 slots; the module table
 * (LECMODULE=swe_<name>) is a plain LecModule {Register, Unregister, Startup, Shutdown}.
 * The class table is addressed through obj+0x1ac. Slots marked stub are empty in most classes. */
typedef struct FettScrObjVtbl {
    char *(*Describe)(s32 what);                                      /* +0x00 0 name, 1 short, 2 long text, 3 ?, 4 menu text, 5 hotkey char */
    s32 (*Create)(FettObject **out);                                  /* +0x04 allocates and zeroes the instance, 0 ok */
    void (*Destroy)(FettObject **obj);                                /* +0x08 frees the instance, nulls *obj */
    s32 (*ReadScript)(void *file, FettObject *obj);                   /* +0x0c parse the class fields from a .sob/.slb text file */
    s32 (*WriteScript)(void *file, FettObject *obj, s32 indent);      /* +0x10 write class fields (tab-indented) */
    void *slot5;                                                      /* +0x14 stub */
    void *slot6;                                                      /* +0x18 stub */
    void *slot7;                                                      /* +0x1c stub */
    void (*Refresh)(FettObject *obj, s32 force);                      /* +0x20 rebuild cached layout, invalidates the rect */
    void (*Layout)(FettObject *obj, s32 scale, s32 force);           /* +0x24 scale is 16.16 */
    s32 (*Draw)(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b); /* +0x28 */
    void (*EditText)(FettObject *obj);                                /* +0x2c editor menu: edit text/graphic/node; stub for arrow */
    void (*EditProperties)(FettObject *obj);                          /* +0x30 editor property dialog */
    void *slot13;                                                     /* +0x34 stub */
    void *slot14;                                                     /* +0x38 stub */
    s32 (*ResizeQuery)(FettObject *obj, s32 handle, s32 *dx, s32 *dy, s32 a, s32 b, s32 c); /* +0x3c editor resize clamp */
    s32 (*MouseEvent)(FettObject *obj, s32 x, s32 y, s32 buttons);  /* +0x40 */
    s32 (*SetValue)(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d); /* +0x44 class part of obj_ObjectSetVal (msgs 0x100+) */
    s32 (*GetValue)(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d); /* +0x48 class part of obj_ObjectGetVal */
} FettScrObjVtbl;

/* "READANIM=insane_<fmt>" interface, 7 slots (image/animation readers; Auto chains to the others). */
typedef struct ImgReadVtbl {
    char *(*Describe)(s32 what);                                      /* +0x00 0 name, 1 short, 2 long text */
    s32 (*Open)(void **handle, const char *name);                     /* +0x04 0 ok, -0x67 on failure */
    void (*Close)(void **handle);                                     /* +0x08 */
    s32 (*GetInfo)(void *handle, u32 *width, u32 *height, u32 *rate, u32 *pixelKind, u32 *extra); /* +0x0c */
    s32 (*GetFrame)(void *handle, u8 *pixels, u32 *palette);          /* +0x10 palette = 256 ARGB entries */
    s32 (*ReadImage)(u8 *pixels, u32 *palette, const char *name);     /* +0x14 Open + GetFrame + Close */
    s32 (*Accepts)(const char *name, s32 pass);                       /* +0x18 pass 0 = by extension, 1 = by content */
} ImgReadVtbl;

/* "WRITEANIM=insane_<fmt>" interface. */
typedef struct ImgWriteVtbl {
    char *(*Describe)(s32 what);                                      /* +0x00 */
    s32 (*Open)(void **handle, const char *name);                     /* +0x04 */
    void (*Close)(void **handle);                                     /* +0x08 */
    s32 (*Setup)(void *handle);                                       /* +0x0c stub (TGA: returns 0) */
    s32 (*WriteFrame)(void *handle, InsaneBitmap *bm, u32 *palette);  /* +0x10 */
    s32 (*WriteImage)(InsaneBitmap *bm, u32 *palette, const char *name); /* +0x14 Open + WriteFrame + Close */
    s32 (*Accepts)(const char *name, s32 pass);                       /* +0x18 extension check */
    s32 (*unk1c)(void);                                               /* +0x1c returns -1 */
    s32 (*unk20)(void);                                               /* +0x20 returns -1 */
} ImgWriteVtbl;
