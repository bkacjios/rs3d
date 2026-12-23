// DLL-side mirror of types/60_frontend.h (Ghidra-only). Keep both in sync.
#pragma once
#include "gsys/base.h"
#include "hal/hal.h"

/* game front end (src/frontend/ sources). Partial: unknown bytes are unk_XXX (hex offset).
 * Mirrored for the DLL in src/frontend/frontend.h. */

/* ------------------------------------------------------------------ */
/* fonts.c / layer_util.c: text is drawn as "layers" (an N64-era font system). A Font (12 of them,
 * g_Fonts at 005ef920) owns up to 20 FontLayers; each layer holds one laid-out string as parallel
 * arrays of glyph materials and (x,y) offsets. A LayerPool z-orders layers for drawing. All of it is portable: ordinary
 * pointers, so the offsets and sizes are those of a 32-bit build, which shares these structures with the original. */
typedef HalBitmap FontLayer;

enum {
    FONTS_MAX_FONTS = 0xc,
    FONTS_MAX_MIPMAP = 8,
    FONTS_MAX_LAYERS_PER_FONT = 0x14,
    FONTS_MAX_GLOW_LEN = 0x100,
};

typedef struct LayerPoolItem {      /* 8 bytes */
    FontLayer *layer;
    u8   priority;
    u8   visible;
    u8   pad[2];
} LayerPoolItem;

typedef struct LayerPool {
    LayerPoolItem *Items;
    u16  NumLayers;
    u16  MaxNumLayers;
} LayerPool;

typedef struct Font {               /* 0x104 bytes, one static instance per font */
    u16  numGlyphs;                 /* +0x00 */
    u16  glyphWidth;                /* +0x02 cell width (also texture width) */
    u16  glyphHeight;               /* +0x04 cell height (line advance base) */
    u16  textureHeight;             /* +0x06 */
    s16  letterSpacing;             /* +0x08 added to every advance */
    s16  lineSpacing;               /* +0x0a added to every line advance */
    char *charList;                 /* +0x0c char code of each glyph */
    char *fileName;                 /* +0x10 "fonts\%s" base name */
    u8   monospace;                 /* +0x14 1 = every glyph uses glyphWidth */
    u8   unk_15[3];
    u8  *widthTable;                /* +0x18 advance per glyph */
    s8   spaceExtra;                /* +0x1c extra advance of a space */
    u8   numMips;                   /* +0x1d */
    u8   hasAlphaMaterials;         /* +0x1e */
    u8   hasSolidMaterials;         /* +0x1f */
    u8  *Mapping;                   /* +0x20 256 entries, 0xff = no glyph */
    u16 *MaterialIDs_ALPHA;         /* +0x24 material id per glyph, alpha-blended */
    u16 *MaterialIDs_SOLID;         /* +0x28 material id per glyph, opaque */
    u16  MaxLayers;                 /* +0x2c */
    u16  unk_2e;
    u32  visibleMask;               /* +0x30 bit n: layer n has text */
    FontLayer *Layers[FONTS_MAX_LAYERS_PER_FONT]; /* +0x34 */
    u8   solidState[FONTS_MAX_LAYERS_PER_FONT]; /* +0x84 per layer: 1 = layer uses the solid materials */
    s16  layerOrigin[FONTS_MAX_LAYERS_PER_FONT][2]; /* +0x98 x,y given to Font_SetText */
    u16  maxChars;                  /* +0xe8 chars per layer */
    u16  unk_ea;
    s16 *OffsetPool;                /* +0xec MaxLayers * maxChars * 4 */
    u16 *MaterialPool;              /* +0xf0 MaxLayers * maxChars * 2 */
    LayerPool *pool;                /* +0xf4 draw pool the layers are registered in (or NULL) */
    char idChar;                    /* +0xf8 'A' + font id, first char of material names */
    u8   unk_f9[3];
    s16 *tabStops;                  /* +0xfc */
    s16  numTabStops;               /* +0x100 */
    u8   useSolid;                  /* +0x102 Font_Layout picks MaterialIDs_SOLID when set */
    u8   unk_103;
} Font;

typedef struct FontFade {           /* 0x18 bytes, two layers cross-fading between texts */
    u8   front;                     /* +0x00 which of the two layers is current (0/1) */
    s8   direction;                 /* +0x01 fade direction (+1/-1), 0 = idle */
    u8   unk_02[2];
    f32  alpha;                     /* +0x04 0..255 */
    u8   font;                      /* +0x08 */
    u8   layer;                     /* +0x09 first of the two layers */
    s16  x;                         /* +0x0a */
    s16  y;                         /* +0x0c */
    u8   rate;                      /* +0x0e */
    u8   unk_0f;
    char *text;                     /* +0x10 */
    LayerPool *pool;                /* +0x14 */
} FontFade;

typedef struct FontGlow {           /* 0x458 bytes: typewriter text with a glow trail (partial) */
    FontLayer header;               /* +0x00 the object is a layer of the pool itself: the revealed text's glow */
    f32  timer;                     /* +0x30 */
    f32  trailTimer;                /* +0x34 counts down the glow trail once all text is shown */
    f32  scale;                     /* +0x38 glyph scale (raw dword passed to FontGlow_Create) */
    u8   font;                      /* +0x3c */
    u8   layer;                     /* +0x3d */
    u16  shown;                     /* +0x3e chars revealed */
    s16  x;                         /* +0x40 */
    s16  y;                         /* +0x42 */
    u16  total;                     /* +0x44 */
    u8   rate;                      /* +0x46 chars revealed per second */
    u8   GlowLen;                   /* +0x47 trailing glow glyphs (shrinks to 0, then the glow stops) */
    u8   alpha;                     /* +0x48 alpha of the object's own header layer */
    u8   unk_49;
    s16  glowOffsets[FONTS_MAX_GLOW_LEN][2]; /* +0x4a */
    u8   unk_44a[2];
    FontLayer *glowLayer;           /* +0x44c */
    LayerPool *pool;                /* +0x450 */
    u8   erasing;                   /* +0x454 */
    u8   endReported;               /* +0x455 the update has returned its "all text shown" event */
    u8   started;                   /* +0x456 */
    u8   unk_457;
} FontGlow;

/* ------------------------------------------------------------------ */
/* backdrop.c: a full-screen image made of tiles (JPEG, 64x16 pieces) drawn as one FontLayer */
typedef struct BackdropInfo {       /* 0x10 bytes */
    u16  id;
    u16  unk_02;
    u16  tileW;                     /* +0x04 */
    u16  tileH;                     /* +0x06 */
    u32  unk_08[2];                 /* +0x08 the image data begins in the second word */
} BackdropInfo;

typedef struct ShadowInfo {         /* drop shadow of a layer */
    FontLayer *ShadowLayers[2];         /* +0x00 LR / TD shadow layers */
    FontLayer *src;                     /* +0x08 the layer that casts the shadow */
    f32  depth;                     /* +0x0c shadow offset/size */
    u16  w;                         /* +0x10 */
    u16  h;                         /* +0x12 */
} ShadowInfo;

typedef struct Backdrop {           /* 0x38 bytes */
    u16  tileW;                     /* +0x00 pixel width of one tile (64) */
    u16  tileH;                     /* +0x02 pixel height of one tile (16) */
    u16  mipCount;                  /* +0x04 1 */
    u8   unk_06[2];
    u32  numTiles;                  /* +0x08 */
    FontLayer *Layer;                   /* +0x0c */
    BackdropInfo *Image;                /* +0x10 */
    u16 *MaterialIDs;                   /* +0x14 */
    u8   index;                     /* +0x18 value of g_BackdropCount when created (names the materials) */
    u8   unk_19[3];
    u32  flags;                     /* +0x1c bit1/2: second image (alpha) */
    ShadowInfo shadow;              /* +0x20 */
    u16  offX;                      /* +0x34 Backdrop_CreateSub: origin of the sub-rectangle in the image (JpegInfo.offX) */
    u16  offY;                      /* +0x36 */
} Backdrop;
/* Backdrop.flags: a second image, half as wide and high, holds the alpha */
enum { BACKDROPF_ALPHA4 = 2, BACKDROPF_ALPHA8 = 4 };

typedef struct BackdropLoadState {  /* stack state of Backdrop_Load, 0x74 bytes in 32 bits */
    char matName[8];                /* +0x00 "P?___" material name template (byte 1 = 'A' + index) */
    char texName[8];                /* +0x08 "Q?___" texture name template */
    s32  curr_tile;                 /* +0x10 */
    HalMaterial mat;                /* +0x14 */
    HalTexInfo tex_info;            /* +0x38 mip[0] = colour data, mip[1] = alpha data */
    struct JpegDec *d;              /* +0x6c */
    struct JpegDec *d_a;            /* +0x70 */
} BackdropLoadState;

/* ------------------------------------------------------------------ */
/* jpeg.c: the game's own baseline JPEG decoder. Portable: ordinary pointers, so the offsets and sizes are those of a
 * 32-bit build, which shares these structures with the original. */
typedef struct JpegInfo {           /* 0x30 bytes, copied into the decoder */
    u16  tileW;                     /* +0x00 output width of one strip (JpegDec_DecodeStrip) */
    u16  tileH;                     /* +0x02 output height */
    u16  flags;                     /* +0x04 bit0/1/2: per-channel bias +0x10/+0x12/+0x14 in use,
                                       bit3 plain 15-bit, bit4 smoothed chroma, bit5 own IDCT
                                       constants (+0x18), bit6 size need not divide, bit7 scaled */
    u16  unk_06;                    /* +0x06 left uninitialised by Backdrop_OpenImages */
    u32  mode;                      /* +0x08 output format: 2 = 15 bit, 3 = 24 bit, 4 = 4 bit gray, 5 = 8 bit gray */
    u32  allocFlags;                /* +0x0c gsys_malloc flags; must be 0 or 4 */
    s16  bias[3];                   /* +0x10 +0x12 +0x14 (flags bit0..2), range -256..256 */
    u8   unk_16[2];
    f32  idctConst[4];              /* +0x18 flags bit5: replaces the IDCT scale constants */
    u16  offX;                      /* +0x28 sub-rectangle origin */
    u16  offY;                      /* +0x2a */
    u8   unk_2c[4];
} JpegInfo;

/* One Huffman table (a DHT entry), 0xa8 bytes, four per decoder, indexed class + 2 * id
 * (0 DC0, 1 AC0, 2 DC1, 3 AC1). */
typedef struct JpegHuff {
    u8  *counts;                    /* +0x00 the 16 code counts, inside the file buffer */
    u8  *sizes;                     /* +0x04 code length of every symbol (allocated) */
    s32 *codes;                     /* +0x08 code of every symbol (allocated) */
    s16  nvals;                     /* +0x0c number of symbols */
    u8   unk_0e[2];
    u8  *vals;                      /* +0x10 symbol values, inside the file buffer */
    s32  maxcode[18];               /* +0x14 per code length 1..16 (-1: none), [17] = 0xfffff stop */
    s32  valoff[18];                /* +0x5c per code length: index of the first symbol - first code */
    s32  count;                     /* +0xa4 number of symbols as counted by BuildHuffTable */
} JpegHuff;

typedef struct JpegComp {           /* 0x2c bytes, one per colour component (at most 3 fit) */
    u8   id;                        /* +0x00 */
    u8   h;                         /* +0x01 horizontal sampling */
    u8   v;                         /* +0x02 vertical sampling */
    u8   tq;                        /* +0x03 quantisation table */
    u8   dcTable;                   /* +0x04 */
    u8   acTable;                   /* +0x05 */
    s16  dcPred;                    /* +0x06 */
    s32  width;                     /* +0x08 row pitch of the component plane */
    s32  height;                    /* +0x0c */
    u8  *Image;                     /* +0x10 plane (allocated) */
    s32  h2;                        /* +0x14 copy of h */
    s32  v2;                        /* +0x18 copy of v */
    s32  blocks;                    /* +0x1c h * v blocks per MCU */
    s32  mcuW;                      /* +0x20 h * 8 pixels per MCU */
    s32  rows;                      /* +0x24 */
    s32  cols;                      /* +0x28 */
} JpegComp;

typedef struct JpegDec {            /* 0x7f0 bytes */
    JpegInfo cfg;                   /* +0x00 copy of the caller's JpegInfo */
    u8  *file;                      /* +0x30 whole file (allocated) */
    u8  *cursor;                    /* +0x34 read pointer into the file */
    u8  *scan;                      /* +0x38 start of the entropy-coded data */
    u16  width;                     /* +0x3c image size */
    u16  height;                    /* +0x3e */
    u16  stripW;                    /* +0x40 size of one decoded strip (= cfg.tileW/tileH unless scaled) */
    u16  stripH;                    /* +0x42 */
    u16  bitBuf;                    /* +0x44 */
    s16  bitsLeft;                  /* +0x46 */
    u8   huffMask;                  /* +0x48 bit n: huff[n] present */
    u8   quantMask;                 /* +0x49 bit n: quantisation table n present */
    u8   sampH;                     /* +0x4a largest horizontal sampling */
    u8   sampV;                     /* +0x4b */
    u8   ncomp;                     /* +0x4c 1 or 3 */
    u8   eoi;                       /* +0x4d */
    u8   unk_4e[2];
    u8  *clamp;                     /* +0x50 range limit table, used with +0x80 and index & 0x3ff */
    u8  *ColorRangeLimitTab;        /* +0x54 same, values >> 3 */
    JpegHuff huff[4];               /* +0x58 */
    f32  quant[4][64];              /* +0x2f8 dequantisation multipliers (scaled for the AAN IDCT) */
    JpegComp Components[3];         /* +0x6f8 */
    u8  *blocks[16];                /* +0x77c coefficient blocks of one MCU (rows of 0x80 bytes) */
    u8   blockComp[16];             /* +0x7bc component of each block of the MCU */
    u16  mcuCols;                   /* +0x7cc MCUs per row */
    u16  blocksPerMcu;              /* +0x7ce */
    u16  mcuRowCount;               /* +0x7d0 number of MCU rows */
    u16  rowsDone;                  /* +0x7d2 MCU rows decoded */
    u16  mcuHeight;                 /* +0x7d4 pixel rows per MCU row */
    u8   unk_7d6[2];
    s32 *tabCrR;                    /* +0x7d8 YCC tables of 256 ints: Cr to R, Cb to B, Cr to G, Cb to G */
    s32 *tabCbB;                    /* +0x7dc */
    s32 *tabCrG;                    /* +0x7e0 */
    s32 *tabCbG;                    /* +0x7e4 */
    u16  stripX;                    /* +0x7e8 next column to output */
    u16  stripY;                    /* +0x7ea next row to output */
    u16  rowOffset;                 /* +0x7ec row offset of the next MCU row inside the component planes */
    u16  rowsReady;                 /* +0x7ee pixel rows decoded so far */
} JpegDec;

/* ------------------------------------------------------------------ */
/* medals.c: medal_info is 19 levels x 3 medals (bronze, silver, gold) x 12 bytes */
enum { MAX_LEVELS = 0x13, MEDAL_GOLD = 3 };

typedef struct MedalRequirement {   /* 12 bytes; Medal_GetRequirement returns a converted copy */
    u32  maxTime;                   /* +0x00 seconds (as float in the file) */
    u16  minScore;                  /* +0x04 */
    u8   minPercent;                /* +0x06 % of targets destroyed */
    u8   minLives;                  /* +0x07 */
    u8   minOther;                  /* +0x08 */
    u8   pad[3];
} MedalRequirement;

typedef struct MissionStats {       /* end-of-mission statistics passed to Medal_* */
    u32  time;                      /* +0x00 */
    u32  totalTargets;              /* +0x04 */
    u32  destroyed;                 /* +0x08 */
    u16  score;                     /* +0x0c */
    u8   lives;                     /* +0x0e (mission 0x10: awarded medal) */
    u8   other;                     /* +0x0f */
} MissionStats;

/* ------------------------------------------------------------------ */
/* queue.c: speech queue, a list of samples played back to back */
enum { SPEECH_MAX_QUEUE_LENGTH = 8 };

typedef struct SpeechQueue {        /* 0x24 bytes */
    f32  gap;                       /* +0x00 pause between samples */
    f32  gapTimer;                  /* +0x04 */
    u16  ids[SPEECH_MAX_QUEUE_LENGTH]; /* +0x08 */
    u16  count;                     /* +0x18 */
    u8   current;                   /* +0x1a index of the next sample */
    u8   volume;                    /* +0x1b */
    u8   handle;                    /* +0x1c speech handle of the sample playing */
    u8   playing;                   /* +0x1d */
    u8   fadingOut;                 /* +0x1e */
    u8   unk_1f;
    f32  fade;                      /* +0x20 */
} SpeechQueue;

/* load_save.c. A pilot name of MAX_PLAYERNAME characters needs one more byte for the end. */
enum { MAX_PLAYERNAME = 0x14 };

/* Saved-game slot, passcode and settings structures are the ProfileProgress / ProfileSettings /
 * HighScoreRecord (types/12_game.h). 00647804 holds 11 ProfileProgress, 00647af2 10 HighScoreRecord. */

/* opaque UI objects (menus, hangar/bridge scenes, scroller, credits): layouts are in the sources */
// A menu of the title screen, the one at 006492e8 (Menu_Build)
enum { TITLE_MAX_ENTRIES = 8 };     /* items of a menu */

typedef struct Menu {
    const char *title;              /* +0x00 */
    u8   screen;                    /* +0x04 */
    u8   back;                      /* +0x05 screen that "back" leads to */
    u8   pad_06[2];
    const char *items[TITLE_MAX_ENTRIES]; /* +0x08 texts (an empty one hides the item) */
    u8   kind[TITLE_MAX_ENTRIES];   /* +0x28 0 label, 1 button, 5 option, 0x19 "back" ... */
    s16  pos[9][2];                 /* +0x30 offset (x, y) per item; [8] the title's */
    f32  scale[TITLE_MAX_ENTRIES];  /* +0x54 */
    u32  value[TITLE_MAX_ENTRIES];  /* +0x74 what the item returns; the MenuOptionDef of an option */
    u8   selected;                  /* +0x94 */
    u8   count;                     /* +0x95 */
    s16  yBase;                     /* +0x96 offset of the whole list */
    u16  mask;                      /* +0x98 items with a text */
    u8   pad_9a[2];
    f32  shadow;                    /* +0x9c distance of the selection's shadow, grows to 5 */
    f32  phase;                     /* +0xa0 of the pulsing selection */
    f32  messageTime;               /* +0xa4 1..0 while the message changes */
    u32  unk_a8;
    const char *message;            /* +0xac the next message */
    f32  itemX[TITLE_MAX_ENTRIES];  /* +0xb0 where the items slide to */
    f32  itemY[TITLE_MAX_ENTRIES];  /* +0xd0 */
    f32  titleX, titleY;            /* +0xf0 */
} Menu;
RE_LAYOUT32(Menu, 0xf8);

RE_LAYOUT32(LayerPoolItem, 8);
RE_LAYOUT32(LayerPool, 8);
RE_LAYOUT32(Font, 0x104);
RE_LAYOUT32(FontFade, 0x18);
RE_LAYOUT32(FontGlow, 0x458);
RE_LAYOUT(BackdropInfo, 0x10);
RE_LAYOUT32(ShadowInfo, 0x14);
RE_LAYOUT32(Backdrop, 0x38);
RE_LAYOUT(JpegInfo, 0x30);
RE_LAYOUT32(JpegDec, 0x7f0);
RE_LAYOUT(MedalRequirement, 12);
RE_LAYOUT(MissionStats, 0x10);
RE_LAYOUT(SpeechQueue, 0x24);
RE_LAYOUT32(BackdropLoadState, 0x74);
