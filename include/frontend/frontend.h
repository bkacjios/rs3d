// frontend DLL-side mirror of types/60_frontend_frontend.h (Ghidra-only). Keep both in sync.
#pragma once
#include "platform/base.h"
#include "renderer/hal.h"

/* frontend: game front end (src/frontend/ sources). Owner: frontend. Partial: unknown bytes are unk_XXX (hex offset).
 * Mirrored for the DLL in include/frontend/frontend.h. */

/* ------------------------------------------------------------------ */
/* fonts.c / layer_util.c: text is drawn as "layers" (an N64-era font system). A Font (12 of them,
 * g_Fonts at 005ef920) owns up to 20 FontLayers; each layer holds one laid-out string as parallel
 * arrays of glyph materials and (x,y) offsets. A LayerPool z-orders layers for drawing. */
typedef struct FontLayer {          /* 0x30 bytes */
    struct FontLayer *next;         /* +0x00 set by LayerPool_BuildDrawList */
    struct FontLayer *prev;         /* +0x04 */
    u16  numChars;                  /* +0x08 glyphs in the layer */
    u16  unk_0a;                    /* +0x0a 1 */
    u16 *materials;                 /* +0x0c material id per glyph */
    s16 *offsets;                   /* +0x10 (x,y) s16 pair per glyph */
    u32  flags;                     /* +0x14 bit0 hidden/solid mode, default 0x12 */
    f32  x;                         /* +0x18 */
    f32  y;                         /* +0x1c */
    u32  unk_20;
    f32  scaleX;                    /* +0x24 */
    f32  scaleY;                    /* +0x28 */
    u8   rgba[4];                   /* +0x2c colour; [3] (+0x2f) is the alpha, 0 = hidden */
} FontLayer;

typedef struct LayerPoolItem {      /* 8 bytes */
    FontLayer *layer;
    u8   priority;
    u8   visible;
    u8   pad[2];
} LayerPoolItem;

typedef struct LayerPool {
    LayerPoolItem *items;
    u16  count;
    u16  capacity;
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
    u8  *charToGlyph;               /* +0x20 256 entries, 0xff = no glyph */
    u16 *alphaMaterials;            /* +0x24 material id per glyph, alpha-blended */
    u16 *solidMaterials;            /* +0x28 material id per glyph, opaque */
    u16  numLayers;                 /* +0x2c */
    u16  unk_2e;
    u32  visibleMask;               /* +0x30 bit n: layer n has text */
    FontLayer *layers[20];          /* +0x34 */
    u8   solidState[20];            /* +0x84 per layer: 1 = layer uses the solid materials */
    s16  layerOrigin[20][2];        /* +0x98 x,y given to Font_SetText */
    u16  maxChars;                  /* +0xe8 chars per layer */
    u16  unk_ea;
    s16 *offsetPool;                /* +0xec numLayers * maxChars * 4 */
    u16 *materialPool;              /* +0xf0 numLayers * maxChars * 2 */
    LayerPool *pool;                /* +0xf4 draw pool the layers are registered in (or NULL) */
    char idChar;                    /* +0xf8 'A' + font id, first char of material names */
    u8   unk_f9[3];
    s16 *tabStops;                  /* +0xfc */
    s16  numTabStops;               /* +0x100 */
    u8   useSolid;                  /* +0x102 Font_Layout picks solidMaterials when set */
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
    u8   unk_00[0x14];
    u32  flags;                     /* +0x14 */
    u8   unk_18[0xc];
    f32  scaleX;                    /* +0x24 */
    f32  scaleY;                    /* +0x28 */
    u8   unk_2c[4];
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
    u8   glowLen;                   /* +0x47 trailing glow glyphs (shrinks to 0, then the glow stops) */
    u8   alpha;                     /* +0x48 alpha of the object's own header layer */
    u8   unk_49;
    s16  glowOffsets[0x100][2];     /* +0x4a */
    u8   unk_44a[2];
    FontLayer *glowLayer;           /* +0x44c */
    LayerPool *pool;                /* +0x450 */
    u8   erasing;                   /* +0x454 */
    u8   unk_455;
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
    u32  unk_08[2];
} BackdropInfo;

typedef struct Backdrop {           /* 0x38 bytes */
    u16  tileW;                     /* +0x00 pixel width of one tile (64) */
    u16  tileH;                     /* +0x02 pixel height of one tile (16) */
    u16  mipCount;                  /* +0x04 1 */
    u8   unk_06[2];
    u32  numTiles;                  /* +0x08 */
    FontLayer *layer;               /* +0x0c */
    BackdropInfo *info;             /* +0x10 */
    u16 *tileMaterials;             /* +0x14 */
    u8   index;                     /* +0x18 value of g_BackdropCount when created (names the materials) */
    u8   unk_19[3];
    u32  flags;                     /* +0x1c bit1/2: second image (alpha) */
    u8   unk_20[0x14];
    u16  unk_34;
    u16  unk_36;
} Backdrop;

typedef struct BackdropLoadState {  /* stack state of Backdrop_Load, 0x74 bytes */
    char matName[8];                /* +0x00 "P?___" material name template (byte 1 = 'A' + index) */
    char texName[8];                /* +0x08 "Q?___" texture name template */
    s32  curTile;                   /* +0x10 */
    HalMaterial mat;                /* +0x14 */
    HalTexInfo tex;                 /* +0x38 mip[0] = colour data, mip[1] = alpha data */
    void *jpegDec;                  /* +0x6c */
    void *alphaDec;                 /* +0x70 */
} BackdropLoadState;

typedef struct ShadowInfo {         /* 0x20 bytes at +0x20 of a Backdrop (only 0x14 are used) */
    FontLayer *layers[2];           /* +0x00 LR / TD shadow layers */
    FontLayer *src;                 /* +0x08 the layer that casts the shadow */
    f32  depth;                     /* +0x0c shadow offset/size */
    u16  w;                         /* +0x10 */
    u16  h;                         /* +0x12 */
    u8   unk_14[0xc];
} ShadowInfo;

/* ------------------------------------------------------------------ */
/* jpeg.c / layer_util.c: the game's own baseline JPEG decoder */
typedef struct JpegInfo {           /* 0x30 bytes, copied into the decoder */
    u16  tileW;                     /* +0x00 */
    u16  tileH;                     /* +0x02 */
    u16  flags;                     /* +0x04 bit0/1/2: range-checked fields below */
    u16  unk_06;                    /* +0x06 left uninitialised by Backdrop_OpenImages */
    u32  mode;                      /* +0x08 backdrop image id, 4/5 for the alpha image */
    u32  unk_0c;                    /* +0x0c */
    s16  param0;                    /* +0x10 */
    s16  param1;                    /* +0x12 */
    u8   unk_14[0x14];
    u16  offX;                      /* +0x28 sub-rectangle origin */
    u16  offY;                      /* +0x2a */
    u8   unk_2c[4];
} JpegInfo;

typedef struct JpegDec {            /* 0x7f0 bytes (partial) */
    u8   unk_00[0x34];
    u8  *cursor;                    /* +0x34 read pointer into the file */
    u8   unk_38[0x0c];
    u16  bitBuf;                    /* +0x44 */
    s16  bitsLeft;                  /* +0x46 */
    u8   unk_48[2];
    u8   sampH;                     /* +0x4a */
    u8   sampV;                     /* +0x4b */
    u8   unk_4c;
    u8   eoi;                       /* +0x4d */
    u8   unk_4e[2];
    u8   unk_50[0x77c];
    u16  mcuCols;                   /* +0x7cc */
    u16  mcuRows;                   /* +0x7ce */
    u16  curRow;                    /* +0x7d0 */
    u16  rowsDone;                  /* +0x7d2 */
    u8   unk_7d4[0x1c];
} JpegDec;

/* ------------------------------------------------------------------ */
/* medals.c: medal_info is 19 levels x 3 medals (bronze, silver, gold) x 12 bytes */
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
typedef struct SpeechQueue {        /* 0x24 bytes */
    f32  gap;                       /* +0x00 pause between samples */
    f32  gapTimer;                  /* +0x04 */
    u16  ids[8];                    /* +0x08 */
    u16  count;                     /* +0x18 */
    u8   current;                   /* +0x1a index of the next sample */
    u8   volume;                    /* +0x1b */
    u8   handle;                    /* +0x1c speech handle of the sample playing */
    u8   playing;                   /* +0x1d */
    u8   fadingOut;                 /* +0x1e */
    u8   unk_1f;
    f32  fade;                      /* +0x20 */
} SpeechQueue;

/* Saved-game slot, passcode and settings structures are platform's ProfileProgress / ProfileSettings /
 * HighScoreRecord (types/12_platform_game.h). 00647804 holds 11 ProfileProgress, 00647af2 10 HighScoreRecord. */

/* opaque UI objects (menus, hangar/bridge scenes, scroller, credits): layouts are in the sources */
typedef struct Menu {
    u8   unk_00[0x100];
} Menu;

typedef struct Scroller {
    u8   unk_00[0x30];
} Scroller;

_Static_assert(sizeof(FontLayer) == 0x30, "FontLayer");
_Static_assert(sizeof(LayerPoolItem) == 8, "LayerPoolItem");
_Static_assert(sizeof(LayerPool) == 8, "LayerPool");
_Static_assert(sizeof(Font) == 0x104, "Font");
_Static_assert(sizeof(FontFade) == 0x18, "FontFade");
_Static_assert(sizeof(FontGlow) == 0x458, "FontGlow");
_Static_assert(sizeof(BackdropInfo) == 0x10, "BackdropInfo");
_Static_assert(sizeof(Backdrop) == 0x38, "Backdrop");
_Static_assert(sizeof(JpegInfo) == 0x30, "JpegInfo");
_Static_assert(sizeof(JpegDec) == 0x7f0, "JpegDec");
_Static_assert(sizeof(MedalRequirement) == 12, "MedalRequirement");
_Static_assert(sizeof(MissionStats) == 0x10, "MissionStats");
_Static_assert(sizeof(SpeechQueue) == 0x24, "SpeechQueue");
_Static_assert(sizeof(BackdropLoadState) == 0x74, "BackdropLoadState");
