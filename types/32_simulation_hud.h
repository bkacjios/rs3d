/* simulation HUD and radar records (src/main/score.c, src/main/radar.c). Ghidra only;
 * the C sources keep their own copies of these structs. */


typedef struct RadarTri {
    u32 flags;              /* +0x00 4 | 0x82 */
    u32 offsets;            /* +0x04 0x090c8005 */
    u16 pad08;
    u16 material;           /* +0x0a */
    u16 vtx[3];             /* +0x0c centre (10), ring i, ring i + 1 */
    u16 pad12;
    s16 uv[3][2];           /* +0x14 0x1000 = 1.0 */
    u8 rgba[4];             /* +0x20 */
} RadarTri;

typedef struct RadarVtx {
    s16 x, y, z;
    s16 pad;
} RadarVtx;

typedef struct RadarBlip {
    u16 ofs;                /* +0 byte offset in the image */
    u8 saved[4];            /* +2 bytes at ofs, ofs + 1, ofs + 0x20, ofs + 0x21 (wrapped to 0x800) */
} RadarBlip;

typedef struct Radar {
    u8 image[0x800];        /* +0x000 64x64 4-bit: byte (x, z) at z * 64 + x and z * 64 + 0x20 + x */
    HalMaterial matTmpl;    /* +0x800 "radar_disp", scale 0.2 x 1.0 */
    HalTexInfo tex;         /* +0x824 CI4 64x64, clamped, palette 0x5f9a50 (0x5f9a80 with loop flag 0x200) */
    u16 material;           /* +0x858 */
    u16 dirMaterial;        /* +0x85a "ov/ov_rdir" */
    s16 cellX;              /* +0x85c map cell at the image centre */
    s16 cellZ;              /* +0x85e */
    HalMatrix screenMtx;    /* +0x860 HUD placement (scale 0.2, at 0, -0.25, 1) */
    HalNode node;           /* +0x890 node.local = screenMtx or the cockpit matrix */
    HalObject obj;          /* +0x8dc */
    HalMesh mesh;           /* +0x920 */
    RadarVtx verts[11];     /* +0x930 ring of 8 (radius 0x1000) and the centre (10) */
    RadarVtx ckpVerts[11];  /* +0x988 the cockpit "ckp_ra" rim sorted by angle (8), centre at [10] */
    RadarTri tris[16];      /* +0x9e0 [0..7] direction pointer, [8..15] terrain fan */
    RadarBlip blips[64];    /* +0xc20 */
    u16 numBlips;           /* +0xda0 */
    u16 pad_da2;
    f32 markerAngle;        /* +0xda4 degrees to the nearest marker */
    f32 markerSpread;       /* +0xda8 pointer half width: 15..160 degrees, wider when nearer */
    f32 markerAlpha;        /* +0xdac 0 within 8 units */
    s16 marker;             /* +0xdb0 index in g_RadarMarkers, -1 none */
    u16 pad_db2;
    f32 markerFade;         /* +0xdb4 0..1 after the marker changes (Radar_FadeIn) */
    u8 hasCockpitRim;       /* +0xdb8 the cockpit has "ckp_ra" */
    u8 pad_db9[3];
} Radar;

typedef struct HudFace {
    u8   unk_00[0x20];
    u32  flags;             /* +0x20 0x100 hidden (Hud_SetText id 0xffff), 0x180, 2 (flag arg) */
    u32  header;            /* +0x24 0x0a0c9005: 10 dwords */
    u32  material;          /* +0x28 id << 16 */
    u16  vtx[4];            /* +0x2c corners: top left, top right, bottom right, bottom left */
    u16  uv[4][2];          /* +0x34 */
    u32  rgba;              /* +0x44 */
} HudFace;

typedef struct HudMenuItem {
    u32  flags;             /* 1 selectable, 2/4/8 toggles bit `arg` of g_LoopFlags / the player's */
                            /* control flags / g_GameFlags2, 0x10 goal `text`, 0x20 opens menu `arg`, */
                            /* 0x40 resume, 0x80 quit, 0x100 inverted toggle, 0x200 volume `arg`, */
                            /* 0x400 two-line header, 0x800 volume bar (arg 0) or its frame, */
                            /* 0x1000 gap of `text` half lines, 0x4000 dim, 0x8000 white, */
                            /* 0x10000 restart */
    s16  text;              /* +4 TextRes index (goal number for 0x10, volume for 0x800) */
    s16  arg;               /* +6 */
} HudMenuItem;

typedef struct Hud {
    u16  radarTex[4];       /* +0x000 "ov/radar" set */
    u16  playerIdTex;       /* +0x008 */
    u8   unk_00a[4];
    u16  craftTex;          /* +0x00e craft icon (sprites 2, 3) */
    u16  secTex;            /* +0x010 secondary icon (sprite 5) */
    u16  secLevelTex;       /* +0x012 upgrade level (sprite 6) */
    u16  ammoTex[2];        /* +0x014 ammo digits (sprite 4) */
    u16  font[16];          /* +0x018 "o_fn" digits */
    u16  wipeTex[2];        /* +0x038 "ov/ov_wb" edge, "ov/ov_wp" plain */
    HudSprite spr[9];       /* +0x03c 0 wipe, 1 lives, 2 3 craft, 4 ammo, 5 secondary, 6 level, */
                            /*        7 radar frame, 8 player id */
    s16  ammoPos[2][2];     /* +0x1ec */
    s16  radarPos[4][2];    /* +0x1f4 */
    u8   colour[9][4];      /* +0x204 per sprite; alpha is scaled by g_HudAlpha */
    u16  introTime;         /* +0x228 8.8 seconds; lives digit fade in/out, 0xffff done */
    u8   unk_22a[2];
    HalNode* radarNode;     /* +0x22c */
    Radar* radar;           /* +0x230 */
    s32  player;            /* +0x234 */
    f32  pulse;             /* +0x238 low health blink phase */
    f32  flash;             /* +0x23c damage flash, 1 -> 0 */
    f32  lastHealth;        /* +0x240 */
    f32  unk_244;           /* +0x244 1.0 */
    f32  wipeRate;          /* +0x248 */
    f32  wipe;              /* +0x24c 1 -> 0 */
    ModelInst* logo;        /* +0x250 "r_logo_ref" */
    HalObject** logoWnd;    /* +0x254 "wnd_a" */
    u8   menuState;         /* +0x258 0 closed, 1 opening, 2 closing, 3 open */
    u8   unk_259[3];
    f32  menuFade;          /* +0x25c 0..1 */
    f32  logoSpin;          /* +0x260 */
    HudSprite menuSpr[16];  /* +0x264 one per row */
    u16  menuTex[300];      /* +0x564 glyphs of all rows */
    u16  savedLatch[3];     /* +0x7bc g_CtrlLatchJoy while the menu is open */
    u8   goalSpeech;        /* +0x7c2 next goal to read out */
    u8   speakingGoal;      /* +0x7c3 0xff none */
    s16  menuPos[300][2];   /* +0x7c4 */
    HalNode menuNode;       /* +0xc74 dark backdrop quad */
    HalObject menuObj;      /* +0xcc0 */
    HalMesh menuMesh;       /* +0xd04 */
    u32  menuPoly[2];       /* +0xd14 */
    u32  menuMaterial;      /* +0xd1c */
    u16  menuIdx[4];        /* +0xd20 */
    u8   menuRgba[4];       /* +0xd28 */
    s16  menuVerts[4][4];   /* +0xd2c */
    s16  cursor;            /* +0xd4c selectable row */
    u8   menuId;            /* +0xd4e */
    u8   inputLatch;        /* +0xd4f */
    u8   saveDelay;         /* +0xd50 frames to Settings_Store (menu 0) */
    u8   unk_d51[3];
    f32  blink;             /* +0xd54 cursor blink phase */
    f32  time;              /* +0xd58 logo wobble */
    f32  repeat;            /* +0xd5c up/down repeat delay */
    f32  unk_d60;           /* +0xd60 counts down, unused */
    f32  speechTimer;       /* +0xd64 */
    HudFace faces[7];       /* +0xd68 cockpit text: sy, n0, n1, n3, li, sh, kr */
    u8   hasCockpit;        /* +0xf60 */
    u8   secIcon;           /* +0xf61 */
    u8   secLevel;          /* +0xf62 */
    u8   wipeRand;          /* +0xf63 */
} Hud;
