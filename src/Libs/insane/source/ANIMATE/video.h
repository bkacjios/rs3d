// insane video / SMUSH player types for DLL source. Mirror of types/74_insane_video.h (Ghidra-only); keep both in sync.
#pragma once
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/FILE/file.h"

/* Frame-buffer lock info (renderer HalFrameBufferInfo, types/21_renderer_hal.h; local mirror until renderer provides one). */
typedef struct VideoLockInfo {
    void *pixels;               /* +0x00 */
    u16  width;                 /* +0x04 */
    u16  height;                /* +0x06 */
    s32  pitch;                 /* +0x08 bytes */
    u32  format;                /* +0x0c HAL_TEXFORM_* (4 RGBA, 8 GRAY) */
    u8   bpp;                   /* +0x10 */
    u8   rShift, rBits;         /* +0x11 */
    u8   gShift, gBits;         /* +0x13 */
    u8   bShift, bBits;         /* +0x15 */
    u8   aShift, aBits;         /* +0x17 */
} VideoLockInfo;

/* ---- SPRITE=rogue: software mouse pointer / overlay sprites (10 slots at 0x653be0) ---- */

enum { VID_SPRITE_COUNT = 10 };

/* One sprite slot (0x458 bytes). Sprite ids are slot index + 1. */
typedef struct VidSprite {
    void *image;        /* +0x000 InsaneBitmap*: sprite image (Sprite_SetImage copies into it) */
    void *composite;    /* +0x004 InsaneBitmap*: background + sprite, blitted to the screen */
    void *saveUnder;    /* +0x008 InsaneBitmap*: screen pixels under the sprite */
    s32 x;              /* +0x00c position applied by Sprite_UpdateAll */
    s32 y;              /* +0x010 */
    s32 w;              /* +0x014 visible image size (image rect) */
    s32 h;              /* +0x018 */
    s32 drawnX;         /* +0x01c rect last drawn on the screen */
    s32 drawnY;         /* +0x020 */
    s32 drawnW;         /* +0x024 */
    s32 drawnH;         /* +0x028 */
    s32 clipX;          /* +0x02c intersection scratch of Sprite_PreBlit/PostBlit */
    s32 clipY;          /* +0x030 */
    s32 clipW;          /* +0x034 set to 0 when the sprite does not overlap the blit */
    s32 clipH;          /* +0x038 */
    s32 flags;          /* +0x03c from Sprite_Create / Sprite_Move (stored, not read) */
    s32 drawn;          /* +0x040 sprite currently on the screen */
    s32 busy;           /* +0x044 nonzero while the slot is being changed (timer skips it) */
    s32 visible;        /* +0x048 Sprite_Show / Sprite_Hide */
    s32 dirty;          /* +0x04c needs redraw */
    s32 newX;           /* +0x050 position requested by Sprite_Move */
    s32 newY;           /* +0x054 */
    u32 palette[256];   /* +0x058 image palette (ARGB, alpha 0 = transparent) */
} VidSprite;

/* "SPRITE=rogue" interface (0x609a80). */
typedef struct SpriteVtbl {
    s32 (*Create)(s32 *id, s32 w, s32 h, s32 flags);  /* +0x00 004e5e00, -0x65 when no slot or no memory */
    void (*Destroy)(s32 *id);                         /* +0x04 004e5ffd */
    void (*SetImage)(s32 id, void *image, s32 *rect); /* +0x08 rect = {x, y, w, h} in image or 0 */
    void *(*GetImage)(s32 id);                        /* +0x0c */
    void (*Show)(s32 id);                             /* +0x10 */
    void (*Hide)(s32 id);                             /* +0x14 */
    void (*Move)(s32 id, s32 x, s32 y, s32 flags);    /* +0x18 */
} SpriteVtbl;

/* ---- VIDEO=rogue (0x609a50): 640x480 frame buffer access through hal_LockFrameBuffer ---- */
typedef struct VideoVtbl {
    void (*GetSize)(s32 *w, s32 *h);                                     /* +0x00 */
    void *(*GetScreenBitmap)(void);                                      /* +0x04 InsaneBitmap* g_videoScreen */
    void (*Blit)(void *bm, s32 x, s32 y, s32 *clip);                     /* +0x08 bitmap -> screen */
    void (*Grab)(void *bm, s32 x, s32 y, s32 *clip);                     /* +0x0c screen -> bitmap */
    void (*PaletteShow)(const u32 *pal);                                 /* +0x10 all 256 entries */
    void (*PaletteShowRange)(const u32 *pal, s32 first, s32 count);      /* +0x14 */
    void (*PaletteFill)(u32 color, s32 first, s32 count);                /* +0x18 */
    u32 *(*GetPalette)(void);                                            /* +0x1c */
    void (*SetBrightness)(s32 level);                                    /* +0x20 0..255, 0x80 = identity */
    s32 (*GetBrightness)(void);                                          /* +0x24 */
    void (*BlitLookup)(void *bm, s32 x, s32 y, s32 *clip, const u8 *lookup); /* +0x28 */
} VideoVtbl;

/* ---- FLOBDEC=...: frame-object decoder interface (one per SMUSH codec tag) ---- */

/* Decode result bits (returned by FlobdecVtbl.Decode, folded by AnimFrame_RenderFrame). */
enum FlobResult {
    FLOB_DREW = 1,          /* destination bitmap changed: blit it */
    FLOB_PAL_CHANGED = 2,   /* palette changed: show it */
    FLOB_PAL_BLACK = 4,     /* palette must be blacked out first */
    FLOB_STOP = 0x80        /* stop the animation */
};
typedef enum FlobResult FlobResult;

/* Decode flags (AnimFrame_RenderFrame builds them from the player flags). */
enum FlobDecodeFlags {
    FLOB_SKIP = 4           /* player is late: Bl16 skips subcodec 2-4 frames that are not kept as reference (swap 0) */
};
typedef enum FlobDecodeFlags FlobDecodeFlags;

typedef struct FlobdecVtbl {
    const char *(*Describe)(s32 what);         /* +0x00 0 short, 1 long name, 2 description */
    u32 (*GetTag)(void);                       /* +0x04 chunk tag, big-endian ('Bl16' = 0x426c3136) */
    u32 (*GetFlags)(void);                     /* +0x08 0x10: chunks may be kept by 'stor' */
    void (*Reset)(void);                       /* +0x0c frees the decoder buffers */
    s32 (*SetHeader)(const u8 *flhdEntry);     /* +0x10 8-byte FLHD entry body {s16 0, w, h, type} */
    u32 (*Decode)(void *dst, s32 *clip, s32 x, s32 y, u32 *palette, const u8 *data, s32 size,
                  u32 flags, s32 arg9, s32 arg10); /* +0x14 returns FLOB_* bits */
    s32 (*Fn18)(void);                         /* +0x18 Bl16: returns -1 */
    s32 (*GetInfo)(const u8 *data, s32 what, s32 *x, s32 *y, s32 *w, s32 *h); /* +0x1c what = 0x100 */
} FlobdecVtbl;

/* Bl16 chunk body header (0x230 bytes, little-endian), followed by the subcodec data. */
#pragma pack(push, 1)
typedef struct Bl16Header {
    s16 x;              /* +0x000 */
    s16 pad02;
    s16 y;              /* +0x004 */
    s16 pad06;
    s16 width;          /* +0x008 */
    s16 pad0a;
    s16 height;         /* +0x00c */
    s16 pad0e;
    s16 seq;            /* +0x010 frame sequence number, 0 = key frame (resets delta buffers) */
    u8 subcodec;        /* +0x012 0 raw, 1 half-res raw, 2 blocks, 3 prev, 4 prev2, 5 RLE, 6 indexed, 7 half-res indexed, 8 RLE indexed */
    u8 swap;            /* +0x013 0 none, 1 swap cur/delta1, 2 rotate delta0<-delta1<-cur */
    u32 unk14;          /* +0x014 */
    u16 paramColors[4]; /* +0x018 block opcodes 0xf9..0xfc fill colours */
    u16 bgColor[2];     /* +0x020 key frame: both delta buffers are filled with this pixel */
    u32 rleSize;        /* +0x024 subcodec 5/8: decoded byte count */
    u16 colorTable[256];/* +0x028 block opcodes 0xf7/0xfd, subcodecs 6-8 */
    s16 bitmapType;     /* +0x228 BITMAP type of the decoder buffers (3 = RGB565), 0 = default 8 */
    s16 pad22a[3];
} Bl16Header;
#pragma pack(pop)

/* 4x4 glyph (0x80 bytes): pixel offsets of the two colour sets. */
typedef struct Bl16Glyph4 {
    u16 offsets0[16];   /* +0x00 row * width + col, filled with the first colour */
    u16 offsets1[16];   /* +0x20 second colour */
    u8 cells0[16];      /* +0x40 (row << 2) | col */
    u8 cells1[16];      /* +0x50 */
    u8 count0;          /* +0x60 */
    u8 count1;          /* +0x61 */
    u8 pad[30];
} Bl16Glyph4;

/* 8x8 glyph (0x184 bytes). */
typedef struct Bl16Glyph8 {
    u16 offsets0[64];   /* +0x000 */
    u16 offsets1[64];   /* +0x080 */
    u8 cells0[64];      /* +0x100 (row << 3) | col */
    u8 cells1[64];      /* +0x140 */
    u8 count0;          /* +0x180 */
    u8 count1;          /* +0x181 */
    u8 pad[2];
} Bl16Glyph8;

/* Optional replacement for the final blit of a decoded Bl16 frame (Bl16_Config tag 1). */
typedef u32 (*Bl16BlitFn)(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src,
                          u32 *palette, const u16 *lookup);

/* ---- ANIMFRAME=insane (0x62d738): frame chunk dispatcher ---- */
typedef struct AnimFrameVtbl {
    void (*ResetCodecs)(void);                                      /* +0x00 */
    s32 (*ParseFlhd)(const u8 *data, s32 size);                     /* +0x04 */
    u32 (*RenderFrame)(void *dst, s32 *clip, s32 x, s32 y, u32 *palette, u32 *drew, u32 *palFlags,
                       u32 flags, s32 arg9, s32 arg10, const u8 *data, s32 size); /* +0x08 */
    void (*Present)(void *bm, s32 *clip, s32 x, s32 y, u32 *palette, u32 drew, u32 palFlags,
                    u32 flags);                                     /* +0x0c */
    void (*HandleLoad)(const s16 *data, s32 size);                  /* +0x10 */
    u8 *(*ReadLoadData)(s32 size);                                  /* +0x14 */
} AnimFrameVtbl;

/* ---- ANIMPLAY=insane (0x62dab0): SANM player ---- */

/* Player state machine tags (AnimPlayer.state; FourCCs read big-endian). */
enum AnimState {
    ANIM_STATE_NULL = 0x6e756c6c, /* 'null' read the next chunk header */
    ANIM_STATE_END = 0x656e6420,  /* 'end ' */
    ANIM_STATE_SWAP = 0x70617773, /* 'paws' (swap / pause) */
    ANIM_STATE_WAIT = 0x77616974  /* 'wait' */
};
typedef enum AnimState AnimState;

/* Player (0x70 bytes, MEMORY alloc in AnimPlay_Open). */
typedef struct AnimPlayer {
    s32 frameTimer;     /* +0x00 TIMER id, AnimPlay_FrameTimerProc, period = 'period' */
    s32 syncTimer;      /* +0x04 TIMER id, AnimPlay_SyncTimerProc, period = 'targetPeriod' */
    u32 flags;          /* +0x08 open flags (1: sound sync, 2: never drop frames, 0x8000 skip) */
    u32 fileFlags;      /* +0x0c copy of openFlags when SHDR is read */
    s32 failed;         /* +0x10 set when the reader returns an error */
    s32 framesDue;      /* +0x14 frame timer ticks not yet consumed */
    s32 syncTicks;      /* +0x18 sync timer ticks minus frames shown (lead > 0, lag < 0) */
    s32 targetPeriod;   /* +0x1c PIT ticks per frame (1193180 / fps) */
    s32 period;         /* +0x20 current (adapted) frame timer period */
    u8 *chunk;          /* +0x24 current chunk body, -1 = wait for data, -2 = error */
    s32 frameNo;        /* +0x28 */
    s32 frameCount;     /* +0x2c SHDR frame count */
    s32 chunkSize;      /* +0x30 */
    u32 state;          /* +0x34 chunk tag being processed or ANIM_STATE_* */
    s32 loaded;         /* +0x38 */
    u32 openFlags;      /* +0x3c 0x2000 keep palette, 8 ignore the SHDR frame rate */
    s32 loopRequest;    /* +0x40 */
    s32 looping;        /* +0x44 */
    s32 loopArg48;      /* +0x48 */
    s32 loopFrame;      /* +0x4c */
    s32 loopArg50;      /* +0x50 */
    s32 stopRequest;    /* +0x54 */
    s32 swapMode;       /* +0x58 */
    s32 unk5c;          /* +0x5c */
    void *stream;       /* +0x60 CdStream* (STREAMER=insane_streamer) */
    s32 behind;         /* +0x64 set while the sync timer is 2+ frames ahead of the display */
    s32 lastState;      /* +0x68 last reader result (5 = wait for data) */
    s32 started;        /* +0x6c first frame shown: sync timer starts counting */
} AnimPlayer;

/* Called by AnimPlay_PlayFile after each decoded frame (return value ignored; set anim->stopRequest to stop). */
typedef s32 (*AnimFrameCallback)(AnimPlayer *anim, void *bm, u32 *palette, u32 drew, u32 palFlags);

typedef struct AnimPlayVtbl {
    s32 (*PlayFile)(const char *name, s32 fps, u32 flags, s32 x, s32 y, s32 w, s32 h, s32 arg8,
                    s32 arg9, AnimFrameCallback cb, s32 loops, s32 bufSize, s32 maxFrame); /* +0x00 */
    s32 (*Open)(AnimPlayer **out, const char *name, s32 fps, s32 bufSize, s32 maxFrame, u32 flags); /* +0x04 */
    s32 (*GetFrameTimeMs)(AnimPlayer *anim);                        /* +0x08 */
    s32 (*Update)(AnimPlayer *anim, void *bm, s32 *clip, s32 x, s32 y, u32 *palette, u32 *drew,
                  u32 *palFlags, s32 arg9, s32 arg10);              /* +0x0c */
    void (*Present)(AnimPlayer *anim, void *bm, s32 *clip, s32 x, s32 y, u32 *palette, u32 drew,
                    u32 palFlags, u32 flags);                       /* +0x10 */
    void (*Close)(AnimPlayer **panim);                              /* +0x14 */
    s32 (*IsLoaded)(AnimPlayer *anim);                              /* +0x18 0050d0cc */
    void (*Stop)(AnimPlayer *anim);                                 /* +0x1c 0050d0d7 */
    s32 (*Load)(AnimPlayer *anim, const char *name, u32 openFlags, s32 arg4, s32 arg5, s32 loop); /* +0x20 0050d0ed */
    s32 (*SetSwapMode)(AnimPlayer *anim, s32 mode);                 /* +0x24 0050d169 */
    void (*SetRate)(AnimPlayer *anim, s32 fps);                     /* +0x28 */
    void (*ResetSync)(AnimPlayer *anim);                            /* +0x2c */
    s32 (*IsFrameReady)(AnimPlayer *anim);                          /* +0x30 */
} AnimPlayVtbl;

/* ---- ANIMRES=insane_page (0x632780): image "page" cut into cells ---- */

typedef struct PageCell {
    s32 x;              /* +0x0 */
    s32 y;              /* +0x4 */
    s32 w;              /* +0x8 */
    s32 h;              /* +0xc */
} PageCell;

/* Page resource (0x818 + 16 * cellCount bytes). */
typedef struct PageRes {
    s32 cellCount;      /* +0x000 */
    void *bitmap;       /* +0x004 InsaneBitmap* (BITMAP=storage) */
    u32 palette[256];   /* +0x008 colours with the index in the alpha byte (plain blit) */
    u32 blendPalette[256]; /* +0x408 colours with alpha (index 255 transparent when the file has no alpha) */
    PageCell cells[1];  /* +0x808 cellCount entries */
} PageRes;

/* Built-in "PRes" page image header (big-endian fields). */
#pragma pack(push, 1)
typedef struct PageResFile {
    char magic[4];      /* +0x00 "PRes" */
    u8 unk04[6];
    u8 widthBE[2];      /* +0x0a */
    u8 heightBE[2];     /* +0x0c */
    u8 unk0e[2];
    u8 unk10BE[4];      /* +0x10 */
    u8 dataSizeBE[4];   /* +0x14 RLE pixel data size */
    u8 unk18[10];
    u32 palette[256];   /* +0x22 */
    /* +0x422 RLE pixel data */
} PageResFile;
#pragma pack(pop)

typedef struct AnimResVtbl {
    s32 (*Load)(PageRes **out, const char *name);                   /* +0x00 */
    void (*Free)(PageRes **page);                                   /* +0x04 */
    s32 (*Draw)(PageRes *page, void *dst, s32 *clip, s32 x, s32 y, u32 color, s32 arg7, s32 cell,
                u32 flags);                                         /* +0x08 */
    s32 (*GetHotspotX)(PageRes *page, s32 cell);                    /* +0x0c */
    s32 (*GetHotspotY)(PageRes *page, s32 cell);                    /* +0x10 */
    s32 (*GetCellWidth)(PageRes *page, s32 cell);                   /* +0x14 */
    s32 (*GetCellHeight)(PageRes *page, s32 cell);                  /* +0x18 */
    s32 (*GetCellCount)(PageRes *page);                             /* +0x1c */
} AnimResVtbl;
