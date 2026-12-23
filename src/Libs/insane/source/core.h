// core services types for DLL source. Mirror of types/75_core.h (Ghidra-only); keep both in sync.
#pragma once
#include "Libs/insane/source/insane.h"


/* ---- MEMORY=insane_debug ---- */

/* Tracking record of one allocation (0x1c bytes, in g_memTrackList).
 * The user block is preceded by a u32 size and followed by a u32 guard = block address. */
typedef struct MemTrackNode {
    LecNode node;       /* +0x00 */
    void *block;        /* +0x08 raw block (size word first) */
    u32 size;           /* +0x0c user size */
    s32 line;           /* +0x10 */
    const char *file;   /* +0x14 */
    s32 allocCount;     /* +0x18 1 live, 0 freed, <0 freed twice */
} MemTrackNode;

/* x, y, width, height rectangle used by INSANE (clip rects, text bounds). */
typedef struct InsaneRect {
    s32 x;
    s32 y;
    s32 w;
    s32 h;
} InsaneRect;

/* ---- TIMER=insane ---- */

typedef void (*TimerCallback)(s32 id, void *user);

/* Timer flags (TimerSlot.flags). */
enum {
    TIMER_ASYNC = 1, /* called directly in the timer thread tick */
    TIMER_ONESHOT = 2, /* period cleared after the first call */
    TIMER_DEFERRED = 4, /* called from Timer_RunDeferred */
    TIMER_RESYNC = 8, /* Timer_Resync folds missed time into the accumulator */
};

/* One timer (0x20 bytes, g_timerSlots[20] at 0x6cf718; id 0 unused). */
typedef struct TimerSlot {
    TimerCallback fn;   /* +0x00 0 = free slot */
    s32 period;         /* +0x04 in PIT ticks (1193180 Hz); 0 = stopped */
    u32 flags;          /* +0x08 TIMER_* */
    void *user;         /* +0x0c */
    s32 busy;           /* +0x10 reentrancy guard of the synchronous pass */
    s32 accum;          /* +0x14 PIT ticks accumulated since the last call */
    s32 inDeferred;     /* +0x18 set while Timer_RunDeferred visits the slot */
    s32 sinceResync;    /* +0x1c PIT ticks since the last Timer_Resync */
} TimerSlot;

/* "TIMER=insane" interface (0x639b00). */
typedef struct TimerVtbl {
    s32 (*Add)(TimerCallback fn, s32 period, u32 flags, void *user); /* +0x00 returns id 1..19, 0 = full */
    void (*Remove)(s32 id);                                          /* +0x04 */
    void (*Suspend)(void);                                           /* +0x08 nested SuspendThread */
    void (*Resume)(void);                                            /* +0x0c */
    void (*SetPeriod)(s32 id, s32 period);                           /* +0x10 also clears the accumulator */
    void (*Wait)(s32 ticks);                                         /* +0x14 busy-wait on Timer_GetTime */
    s32 (*GetTime)(void);                                            /* +0x18 PIT ticks since start */
    s32 (*GetTickIncrement)(void);                                   /* +0x1c PIT ticks per 16 ms tick (0x4dae) */
    void (*Resync)(s32 elapsed);                                     /* +0x20 */
} TimerVtbl;

/* ---- REGISTRY=insane ---- */

/* "REGISTRY=insane" interface (0x639a78). Values live under
 * HKLM\<root>\<company>\<product>\<version>; the setters always write REG_DWORD-typed data. */
typedef struct RegistryVtbl {
    void (*SetEntry)(const char *root, const char *company, const char *product, const char *version); /* +0x00 */
    s32 (*ReadValue)(const char *name);                          /* +0x04 -1 if missing */
    s32 (*WriteValue)(const char *name, s32 value);              /* +0x08 */
    s32 (*ReadData)(const char *name, void *buf, u32 size);      /* +0x0c 0 ok, -1 fail */
    s32 (*WriteData)(const char *name, const void *buf, u32 size); /* +0x10 */
    s32 (*ReadString)(const char *name, char *buf, u32 size);    /* +0x14 same function as ReadData */
    s32 (*WriteString)(const char *name, const char *str);       /* +0x18 */
} RegistryVtbl;

/* ---- RESOURCE=insane ---- */

/* "RESOURCE=insane" interface (0x6394d8). */
typedef struct ResourceVtbl {
    s32 (*Load)(void **buf, s32 *size, const char *name); /* +0x0 whole file into MEMORY; 0, -0x67 open, -0x65 alloc */
    void (*Free)(void **buf);                             /* +0x4 */
} ResourceVtbl;

/* ---- POLYGLOT=insane_polyglot ---- */

/* Loaded translation table (16 bytes). */
typedef struct PolyglotTable {
    char *data;         /* +0x0 file contents (decrypted), lines split in place */
    char **lines;       /* +0x4 sorted (strcmp) array of upper-case keys; value follows the key's NUL */
    s32 count;          /* +0x8 */
    s32 mode;           /* +0xc 0 translate, 1 return strings unchanged, 2 always use the inline default */
} PolyglotTable;

/* "POLYGLOT=insane_polyglot" interface (0x6392b8). */
typedef struct PolyglotVtbl {
    s32 (*Load)(PolyglotTable **table, const char *fileName);     /* +0x0 table 0 = default table; 0 ok, 1 fail */
    void (*Unload)(PolyglotTable **table);                        /* +0x4 */
    const char *(*Translate)(PolyglotTable *table, const char *s); /* +0x8 "/KEY/default" -> translation */
    s32 (*SetOption)(PolyglotTable *table, s32 option, s32 value); /* +0xc option 1 = mode */
} PolyglotVtbl;

/* ---- BITMAP=insane ---- */

/* Bitmap types accepted by Bitmap_Create. */
enum {
    BITMAP_I8 = 0, /* 8-bit, no palette */
    BITMAP_I8_PAL = 1, /* 8-bit with 256-entry palette */
    BITMAP_RGB555 = 2,
    BITMAP_RGB565 = 3,
    BITMAP_RGB888 = 4,
    BITMAP_ARGB1555 = 5,
    BITMAP_XRGB8888 = 6,
    BITMAP_BGR555 = 7,
    BITMAP_BGR565 = 8,
    BITMAP_BGR888 = 9,
    BITMAP_ABGR1555 = 10,
    BITMAP_ARGB8888_B = 11,
    BITMAP_ARGB8888_C = 12,
    BITMAP_SCREEN = -1, /* same format as VIDEO.getbm's screen bitmap */
};

/* Bitmap header (0x54 bytes). Allocated as 8 bytes of prefix + header + pixels (+ palette). */
typedef struct InsaneBitmap {
    u8 *bits;           /* +0x00 */
    s32 width;          /* +0x04 */
    s32 height;         /* +0x08 */
    s32 bytesPerPixel;  /* +0x0c */
    s32 bitsPerPixel;   /* +0x10 */
    s32 pitch;          /* +0x14 width * bytesPerPixel */
    s32 unk18;          /* +0x18 0 */
    s32 unk1c;          /* +0x1c 0 */
    s32 kind;           /* +0x20 0 indexed, 1 RGB, 2 RGB + alpha */
    intptr_t fmt24;     /* +0x24 indexed: palette pointer; RGB: red bits */
    s32 fmt28;          /* +0x28 indexed: palette entries; RGB: green bits */
    s32 blueBits;       /* +0x2c */
    s32 redShift;       /* +0x30 */
    s32 greenShift;     /* +0x34 */
    s32 blueShift;      /* +0x38 */
    s32 redLoss;        /* +0x3c 8 - bits */
    s32 greenLoss;      /* +0x40 */
    s32 blueLoss;       /* +0x44 */
    s32 alphaBits;      /* +0x48 */
    s32 alphaShift;     /* +0x4c */
    s32 alphaLoss;      /* +0x50 */
} InsaneBitmap;

/* "BITMAP=insane" interface (0x632ad0). */
typedef struct BitmapVtbl {
    s32 (*Create)(InsaneBitmap **bm, s32 width, s32 height, s32 type); /* +0x0 0 ok, -0x65 alloc, -1 bad type */
    s32 (*CreateCustom)(InsaneBitmap **bm, s32 width, s32 height, s32 kind, s32 bytesPerPixel,
                        s32 bitsPerPixel, const s32 *format);           /* +0x4 */
    void (*Free)(InsaneBitmap **bm);                                    /* +0x8 */
} BitmapVtbl;

/* ---- IMAGEBANK=insane ---- */

/* One stored image (0x14 bytes). */
typedef struct ImageBankEntry {
    s32 width;          /* +0x00 */
    s32 height;         /* +0x04 */
    s32 storage;        /* +0x08 0 empty, 2 RLE packed, 3 raw copy */
    s32 dataSize;       /* +0x0c */
    void *data;         /* +0x10 */
} ImageBankEntry;

/* One cached (unpacked) bitmap (0x10 bytes). */
typedef struct ImageBankSlot {
    InsaneBitmap *bitmap; /* +0x00 */
    s32 entry;          /* +0x04 image index held, -1 none */
    u32 flags;          /* +0x08 2 dirty (pack back on eviction), 4 keep */
    s32 age;            /* +0x0c LRU counter, 0 = most recent */
} ImageBankSlot;

/* Image bank header (0x20 bytes) followed by slots[slotCount] and entries[capacity]. */
typedef struct ImageBank {
    s32 capacity;       /* +0x00 entries allocated (count + 10 spare) */
    s32 count;          /* +0x04 */
    s32 slotCount;      /* +0x08 */
    s32 unk0c;          /* +0x0c */
    s32 bitmapType;     /* +0x10 BITMAP_* of the cache bitmaps */
    u32 flags;          /* +0x14 1 store raw (no RLE), slotCount >= count */
    ImageBankSlot *slots;   /* +0x18 */
    ImageBankEntry *entries; /* +0x1c */
} ImageBank;

/* "IMAGEBANK=insane" interface (0x639628). */
typedef struct ImageBankVtbl {
    s32 (*Create)(ImageBank **bank, s32 width, s32 height, s32 count, s32 slots, s32 bitmapType, u32 flags); /* +0x00 */
    void (*Destroy)(ImageBank **bank);                                         /* +0x04 */
    s32 (*Insert)(ImageBank **bank, s32 at, s32 n, s32 width, s32 height);     /* +0x08 */
    s32 (*Delete)(ImageBank **bank, s32 at, s32 n);                            /* +0x0c */
    s32 (*GetWidth)(ImageBank *bank, s32 index);                               /* +0x10 */
    s32 (*GetHeight)(ImageBank *bank, s32 index);                              /* +0x14 */
    s32 (*GetCount)(ImageBank *bank);                                          /* +0x18 */
    InsaneBitmap *(*Lock)(ImageBank *bank, s32 index, u32 flags);              /* +0x1c flags 1 load pixels, 2 dirty, 4 keep */
} ImageBankVtbl;

/* ---- TEXT=insane ---- */

/* Text's view of the ANIMRES interface ("ANIMRES.renderer"); only the slots Text uses. */
typedef struct TextAnimResVtbl {
    s32 (*Open)(void **handle, const char *name);   /* +0x00 0 ok */
    void (*Close)(void **handle);                   /* +0x04 */
    void (*DrawFrame)(void *handle, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y,
                      u32 color, u32 bg, s32 frame, s32 mode, uintptr_t pos); /* +0x08 pos: the character's address or 0 */
    void *fn0c;
    void *fn10;
    s32 (*GetFrameWidth)(void *handle, s32 frame);  /* +0x14 */
    s32 (*GetFrameHeight)(void *handle, s32 frame); /* +0x18 */
    s32 (*GetFrameCount)(void *handle);             /* +0x1c */
} TextAnimResVtbl;

/* One font of a font set (0x18 bytes). A font set is a circular list of fonts; ^fNN selects index NN. */
typedef struct TextFont {
    struct TextFont *prev; /* +0x00 */
    struct TextFont *next; /* +0x04 */
    void *anim;         /* +0x08 ANIMRES handle; frame N = glyph of character N */
    s32 glyphCount;     /* +0x0c */
    s32 height;         /* +0x10 height of 'y' (or 'H', ' ', else 4) */
    s32 index;          /* +0x14 position in the set (0 = primary) */
} TextFont;

/* Text_DrawString flags. */
enum {
    TEXT_CENTER = 1,
    TEXT_RIGHT = 2,
    TEXT_WRAP = 4,
    TEXT_BACKGROUND = 0x10,
    TEXT_VCENTER = 0x40,
    TEXT_RAW = 0x80, /* '^' is printed, not a markup escape */
};

/* "TEXT=insane" interface (0x639be0). Font set argument: 0 or -1 = default set (g_textDefaultFontSet). */
typedef struct TextVtbl {
    s32 (*OpenFontSet)(TextFont **set, s32 count, const char *name0, ...); /* +0x00 */
    void (*CloseFontSet)(TextFont **set);                                 /* +0x04 */
    s32 (*GetWidth)(TextFont *set, const char *s);                        /* +0x08 */
    s32 (*GetHeight)(TextFont *set, const char *s);                       /* +0x0c */
    s32 (*GetWidthN)(TextFont *set, const char *s, s32 len);              /* +0x10 */
    s32 (*GetHeightN)(TextFont *set, const char *s, s32 len);             /* +0x14 */
    s32 (*DrawString)(TextFont *set, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 color,
                      u32 bg, u32 flags, InsaneRect *bounds, const char *s); /* +0x18 returns next y */
    s32 (*DrawStringF)(TextFont *set, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 color,
                       u32 bg, u32 flags, InsaneRect *bounds, const char *fmt, ...); /* +0x1c */
    void (*DrawChar)(TextFont *set, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 color,
                     u32 bg, u32 flags, char c);                           /* +0x20 */
} TextVtbl;

_Static_assert(sizeof(void*) != 4 || (sizeof(MemTrackNode) == 0x1c), "MemTrackNode is 0x1c bytes");
_Static_assert(sizeof(void*) != 4 || (sizeof(TimerSlot) == 0x20), "TimerSlot is 0x20 bytes");
_Static_assert(sizeof(void*) != 4 || (sizeof(TimerVtbl) == 0x24), "TimerVtbl has 9 slots");
_Static_assert(sizeof(void*) != 4 || (sizeof(RegistryVtbl) == 0x1c), "RegistryVtbl has 7 slots");
_Static_assert(sizeof(void*) != 4 || (sizeof(PolyglotTable) == 0x10), "PolyglotTable is 16 bytes");
_Static_assert(sizeof(void*) != 4 || (sizeof(InsaneBitmap) == 0x54), "InsaneBitmap header is 0x54 bytes");
_Static_assert(sizeof(void*) != 4 || (sizeof(ImageBank) == 0x20), "ImageBank header is 0x20 bytes");
_Static_assert(sizeof(void*) != 4 || (sizeof(ImageBankSlot) == 0x10), "ImageBankSlot is 16 bytes");
_Static_assert(sizeof(void*) != 4 || (sizeof(ImageBankEntry) == 0x14), "ImageBankEntry is 20 bytes");
_Static_assert(sizeof(void*) != 4 || (sizeof(TextFont) == 0x18), "TextFont is 0x18 bytes");
_Static_assert(sizeof(void*) != 4 || (sizeof(TextAnimResVtbl) == 0x20), "TextAnimResVtbl covers 8 slots");
_Static_assert(sizeof(void*) != 4 || (sizeof(LecShareEntry) == 12), "LecShareEntry is 12 bytes");
