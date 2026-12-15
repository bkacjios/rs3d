/* renderer: Direct3D 6 backend (d3d.c, d3d_texture.c, ddraw.c) state and texture records.
 * Needs 20_renderer_dx.h (COM interfaces) and 21_renderer_hal.h (HAL types). */
/* D3D per-texture record, malloc(100), pointed to by g_d3dTextures[idx] (0072bcc0) */
typedef struct D3DTexRecord {
    u16 flags;           /* 0x00 HalTexFlags (copied from texinfo) */
    u16 palIdx;          /* 0x02 g_d3dPalettes index, 0xffff none */
    u16 srcW;            /* 0x04 source width */
    u16 srcH;            /* 0x06 source height */
    u16 surfW;           /* 0x08 surface width (pow2, >=minTexW, also dst pitch in pixels) */
    u16 surfH;           /* 0x0a surface height */
    f32 uScale[2];       /* 0x0c (srcW-1)/surfW; [0]/[1] = two uv sets (d3d picks by state flag 0x40) */
    f32 vScale[2];       /* 0x14 (srcH-1)/surfH */
    f32 uBias[2];        /* 0x1c 0.5/(srcW-1) or 0 per g_d3dUVQuirkMode */
    f32 vBias[2];        /* 0x24 0.5/(srcH-1) or 0 */
    u32 colourKey;       /* 0x2c from texinfo if HALTEXF_COLOURKEY */
    u32 byteSize;        /* 0x30 surface bytes: PAL4 w*h/2, PAL8 w*h, else bpp*w*h/8 */
    IDirectDrawSurface4 *surface; /* 0x34 DDSCAPS_TEXTURE + DDSCAPS2_TEXTUREMANAGE */
    IDirect3DTexture2   *d3dTex;  /* 0x38 QueryInterface(IID_IDirect3DTexture2) */
    DDPIXELFORMAT *pf;   /* 0x3c -> g_d3dTexFormats[n].ddpf */
    u8  mipCount;        /* 0x40 */
    char name[0x23];     /* 0x41 strcpy of texinfo name */
} D3DTexRecord;          /* 0x64 */

/* Palette slot, g_d3dPalettes[0x800] @00734500 */
typedef struct D3DPaletteRec {
    u8  *rgb;                   /* 0x0 malloc(count*3) RGB triplets, NULL = free */
    IDirectDrawPalette *ddpal;  /* 0x4 NULL for soft palettes */
    u16 count;                  /* 0x8 16 or 256 */
    u16 pad;                    /* 0xa */
} D3DPaletteRec;                /* 0xc */

/* Enumerated texture format kind (D3DTexFormat.kind & 0xf) */
typedef enum D3DTexFmtKind {
    D3DTF_PAL4  = 0,
    D3DTF_PAL8  = 1,
    D3DTF_RGB16 = 2,
    D3DTF_RGB32 = 3,
    D3DTF_LUM   = 5,      /* DDPF_LUMINANCE; L in the G slot, alpha in A slot */
    D3DTF_HASALPHA = 0x8000
} D3DTexFmtKind;

/* g_d3dTexFormats[16] @0072dce0 */
typedef struct D3DTexFormat {
    u16 kind;            /* 0x00 D3DTexFmtKind | 0x8000 if alpha bits */
    u8  rShift;          /* 0x02 */
    u8  rBits;           /* 0x03 */
    u8  gShift;          /* 0x04 (L shift for LUM) */
    u8  gBits;           /* 0x05 (L bits for LUM) */
    u8  bShift;          /* 0x06 */
    u8  bBits;           /* 0x07 */
    u8  aShift;          /* 0x08 */
    u8  aBits;           /* 0x09 */
    u8  pad[2];          /* 0x0a */
    DDPIXELFORMAT ddpf;  /* 0x0c copy of the enumerated format */
} D3DTexFormat;          /* 0x2c */

/* g_d3dUVQuirkTable @0063b248 */
typedef struct D3DUVQuirkEntry {
    u32 vendorId;
    u32 deviceId;
    u8  mode;            /* -> g_d3dUVQuirkMode */
    u8  pad[3];
} D3DUVQuirkEntry;

/* ------------------------------------------------------------------ */
/* Direct3D backend state ("d3d" in d3d.c asserts) at 0073a500.          */

typedef struct D3DState {
    s16 width;                  /* +0x000 display width; 0xffff = no mode set */
    s16 height;                 /* +0x002 visible height */
    s16 modeHeight;             /* +0x004 height + top + bottom border */
    u8  bpp;                    /* +0x006 */
    u8  pad_007;
    u32 zBufferDepth;           /* +0x008 best z-buffer bit depth found by enumeration */
    s16 borderTop;              /* +0x00c */
    s16 borderBottom;           /* +0x00e */
    u8  useZBuffer;             /* +0x010 0 if the device does z-less HSR */
    u8  lightingOn;             /* +0x011 vertex lighting enabled (DLOP_LIGHTING) */
    u8  pad_012[2];
    IDirectDrawSurface4 *primary;   /* +0x014 */
    IDirectDrawSurface4 *backBuffer;/* +0x018 */
    IDirectDrawSurface4 *zBuffer;   /* +0x01c */
    IDirect3D3 *d3d;            /* +0x020 */
    IDirect3DDevice3 *device;   /* +0x024 */
    D3DDEVICEDESC hal_caps;     /* +0x028 */
    D3DDEVICEDESC hel_caps;     /* +0x124 */
    IDirect3DViewport3 *viewport;/* +0x220 */
    u32 flags;                  /* +0x224 1 fixed depth, 2 vsync, 4 cull, 8 fog, 0x10 sort pass, 0x20 alpha blend on,
                                   0x40 linear filtering (selects uv set 1), 0x80 NVIDIA TNT z-format quirk */
    u8 *clipVerts;              /* +0x228 0x28-byte clip-space vertices (0x1000) */
    D3DTLVERTEX *tlVerts;       /* +0x22c screen vertices (0x1000) */
    f32 zFar;                   /* +0x230 */
    f32 zNear;                  /* +0x234 */
    f32 fixedRhw;               /* +0x238 */
    f32 fixedZ;                 /* +0x23c */
    f32 fogStart;               /* +0x240 */
    f32 fogEnd;                 /* +0x244 */
    f32 fogStartZ;              /* +0x248 */
    f32 fogEndZ;                /* +0x24c */
    f32 fogScale;               /* +0x250 255/(endZ-startZ) */
    u32 flatColor;              /* +0x254 */
    u32 numVerts;               /* +0x258 */
    HalMaterial *material;      /* +0x25c */
    D3DTexRecord *texture;    /* +0x260 */
    f32 uOffset;                /* +0x264 */
    f32 vOffset;                /* +0x268 */
    f32 uScale;                 /* +0x26c */
    f32 vScale;                 /* +0x270 */
    f32 screenX;                /* +0x274 viewport centre */
    f32 screenY;                /* +0x278 */
    f32 halfWidth;              /* +0x27c */
    f32 halfHeight;             /* +0x280 */
    u8  invertAlpha;            /* +0x284 device blends with inverted alpha */
    u8  noAdditive;             /* +0x285 */
    u8  useAlphaTest;           /* +0x286 */
    u8  vertexFog;              /* +0x287 always 1: fog in specular alpha */
} D3DState;

/* DirectDraw state (ddraw.c) at 0072b580. */
typedef struct DDrawState {
    IDirectDraw  *dd;           /* +0x000 0072b580 */
    IUnknown_    *unk_004;      /* +0x004 */
    IDirectDraw4 *dd4;          /* +0x008 0072b588 */
    GUID_         deviceGuid;   /* +0x00c 0072b58c */
    u8            useGuid;      /* +0x01c 0072b59c */
    u8            pad[3];
    DDDEVICEIDENTIFIER ident;   /* +0x020 0072b5a0 */
    DDCAPS        driverCaps;   /* +0x448 0072b9c8 */
    DDCAPS        helCaps;      /* +0x5c4 0072bb44 */
} DDrawState;
