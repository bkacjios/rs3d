// The structures of the title screen, the ending and the credits (title.c).
#pragma once
#include "main/object.h"
#include "main/renderfx.h"
#include "frontend/frontend.h"

// One of the three pilot cards (0064a880)
typedef struct SaveSlot {
    Backdrop *picture;          // +0x00
    s16  x, y;                  // +0x04 on the ring
    f32  scale;                 // +0x08
    ProfileProgress *SavedGame; // +0x0c NULL = empty
    char name[4];               // +0x10 the pilot's three letters
    u8   rank;                  // +0x14
    u8   isEmpty;               // +0x15 shows the Rebel logo
    u8   isLoaded;              // +0x16 the picture is there
    u8   pad_17;
    f32  fade;                  // +0x18 of the picture, 0..1
    f32  alpha;                 // +0x1c of the card, 0..1
    u8   loadId;                // +0x20 Backdrop_ReloadMasked
    char file[0x20];            // +0x21 "levelN" or "empty"
    u8   state;                 // +0x41 0 loading, 1 fading out, 2 fading in, 3 idle, 4 new picture wanted
    u8   pad_42[2];
    f32  logoAngle;             // +0x44 degrees
} SaveSlot;
RE_LAYOUT32(SaveSlot, 0x48);

// A textured polygon with a colour per corner
typedef struct TitleQuad {
    u32 flags;                  // +0x00
    u32 offsets;                // +0x04 of the parts below, packed
    u32 material;               // +0x08 << 16
    u16 vtx[4];                 // +0x0c
    u16 uv[4][2];               // +0x14 0x1000 = 1.0
    union {
        u8  rgba[4][4];         // +0x24
        u32 colour[4];
    };
} TitleQuad;
RE_LAYOUT(TitleQuad, 0x34);

enum { TITLE_MAX_POLYGON_TILES = 0x30, TITLE_NUM_LETTERS = 0x1d, TITLE_NUM_PHYSICAL_BUTTONS = 0xe, NUM_TALLY_MODES = 4, CREDIT_NUM_LAYERS = 0x10 };

// The moving column of the sweep between two pictures (Starfield_Create)
typedef struct StarMesh {
    u16       numTiles;         // +0x000
    HalNode   node;             // +0x004
    HalObject obj;              // +0x050
    HalMesh   mesh;             // +0x094
    TitleQuad tiles[TITLE_MAX_POLYGON_TILES];           // +0x0a4
    HalVec3   verts[TITLE_MAX_POLYGON_TILES * 4];       // +0xa64
} StarMesh;
RE_LAYOUT32(StarMesh, 0x1364);

// A letter of the wheel
typedef struct TitleLetter {
    TitleQuad quad;             // +0x00
    s16       normal;           // +0x34
    u16       pad_36;
} TitleLetter;
RE_LAYOUT(TitleLetter, 0x38);

// The wheel of letters to enter a name with (TitleText_Create)
typedef struct TitleText {
    HalNode     node[2];        // +0x0000 outside, inside
    HalObject   obj[2];         // +0x0098
    HalMesh     mesh[2];        // +0x0120
    TitleLetter letters[2][TITLE_NUM_LETTERS];          // +0x0140
    HalVec3     verts[TITLE_NUM_LETTERS * 4];           // +0x0df0
    HalVec3     normals[TITLE_NUM_LETTERS];             // +0x1360
    f32         speed;          // +0x14bc degrees per second
    f32         angle;          // +0x14c0
    f32         time;           // +0x14c4 since the letter in front changed
    f32         y;              // +0x14c8
    f32         tilt;           // +0x14cc degrees
    u8          current;        // +0x14d0 the letter in front, 0xff = none
    u8          pad_14d1[3];
} TitleText;
RE_LAYOUT32(TitleText, 0x14d4);

// The models that take turns on the ending screen (005f3290, [18])
typedef struct EndShuttleDef {
    u32 package;                // +0x00 text (RE_IMAGE_PTR)
    u32 model;                  // +0x04 text
    f32 scale;                  // +0x08
    f32 y;                      // +0x0c
} EndShuttleDef;
RE_LAYOUT(EndShuttleDef, 0x10);

typedef struct EndShuttle {
    u8   phase;                 // +0x00 0 grows, 1 stays for 15 s or until a button, 2 shrinks and makes way for the next
    u8   model;                 // +0x01 EndShuttleDef
    u8   pad_02[2];
    f32  time;                  // +0x04 in phase 1
    f32  size;                  // +0x08 0..1
    f32  angle;                 // +0x0c
    ModelInst *Instance;        // +0x10
    void *glow;                 // +0x14 Glow_Create
    SfxGlow engineGlows;        // +0x18 Sfx_AttachCraftGlows; type SFXGLOW_NONE = none
} EndShuttle;
RE_LAYOUT32(EndShuttle, 0x50);

typedef struct Credits {
    const char *text;           // +0x00 the part of the script to come
    const char *script;         // +0x04
    f32  hold;                  // +0x08 seconds
    f32  fade;                  // +0x0c
    u32  layers;                // +0x10 mask of the layers of font 9 in use
    u8   state;                 // +0x14 0 next page, 1 fades in, 2 stays, 3 fades out, 4 scrolls
    u8   scrolls;               // +0x15
    u8   pad_16[2];
    union {
        char *lines[CREDIT_NUM_LAYERS];                 // +0x18
        struct {
            char *Left, *Right;                         // the two columns
            char *Mid[CREDIT_NUM_LAYERS - 2];           // lines in the middle
        };
    };
    f32  scroll;                // +0x58
    f32  speed;                 // +0x5c
    u8   isLast;                // +0x60
    u8   pad_61[3];
} Credits;
RE_LAYOUT32(Credits, 0x64);

// Reverb of snd_HwCallIfActive
typedef struct ReverbParams {
    u16 unk_00, unk_02;
    u8  unk_04[0x0e];
    u8  unk_12;
    u8  unk_13[7];
    u8  unk_1a, unk_1b, unk_1c;
    u8  unk_1d;
    u16 unk_1e, unk_20, unk_22, unk_24;
} ReverbParams;
RE_LAYOUT(ReverbParams, 0x26);

// One page of the pilots' biographies (005f29e8)
typedef struct BiographyDef {
    u16  title;                 // +0x00 text ids
    u16  pad_02;
    u32  picture;               // +0x04 name of the backdrop (RE_IMAGE_PTR)
    u16  width, height;         // +0x08
    u16  x, y;                  // +0x0c
    s16  itemX;                 // +0x10 of the menu item
    u16  text;                  // +0x12
    u16  textWidth;             // +0x14 Title_GetTextWidth
    u16  textBottom;            // +0x16
    s16  speech[6];             // +0x18
} BiographyDef;
RE_LAYOUT(BiographyDef, 0x24);

// The table of the best pilots (Passcode_Screen, 0064aa18)
typedef struct HighScoreState {
    u8   phase;                 // +0x00 0 builds the text, 1 slides in, 2 waits 10 s or for a key, 3 slides out and turns the page
    s8   first;                 // +0x01 record at the top
    s8   dir;                   // +0x02 of the page to come, 1 or -1
    u8   pad_03;
    f32  time;                  // +0x04 in the phase
    f32  textX[5];              // +0x08 where the layers rest: font 0xb, 1..5
    f32  nameX[5];              // +0x1c font 5, 2..6
    f32  headX[10];             // +0x30 font 8
    f32  textY[5];              // +0x58
    f32  nameY[5];              // +0x6c
    f32  headY[9];              // +0x80
} HighScoreState;
RE_LAYOUT(HighScoreState, 0xa4);
