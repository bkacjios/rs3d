/* renderer HAL (Factor 5 "HAL" library: hal.c, hal_material.c, hal_hook.c, d3d_texture.c,
 * Glide and Direct3D glue). See decomp/docs/hal.md for semantics.
 * Partial structs: unknown regions are u8 unk_XXX[n] (XXX = hex offset).
 *
 * Architecture in one paragraph: the game builds a scene (HalView -> HalNode tree -> HalObject
 * lists, plus sprites, 2D bitmaps, lights). hal_RenderView walks it and *compiles* every object
 * into a byte-coded display list (DL) in 4 KB blocks; opaque object lists are sorted by material,
 * translucent ones are bucketed back-to-front. hal_FinishFrameDL links all per-view lists with
 * CALL ops; at hal_EndFrame the active backend (Glide 2 or Direct3D 6) interprets the DL:
 * transforms vertices on the CPU, clips, lights, fogs and draws screen-space triangles.
 */

/* ------------------------------------------------------------------ */
/* Math (hal_misc: __fastcall helpers)                                  */

typedef struct HalVec3 {
    f32 x, y, z;
} HalVec3;

/* Quaternion stored w first: [0] = cos(a/2), [1..3] = axis * sin(a/2). */
typedef struct HalQuat {
    f32 w, x, y, z;
} HalQuat;

/* Affine transform: 3x3 rotation rows r[0..2] then translation t.
 * out = R * v + t (out.x = r[0].v + t.x, ...). 0x30 bytes. */
typedef struct HalMatrix {
    f32 m[9];                   /* +0x00 row-major 3x3 */
    HalVec3 t;                  /* +0x24 translation */
} HalMatrix;

/* 4x4 matrix (projection / combined clip matrix) used by the D3D/Glide transform. Column-major
 * as consumed by d3d_TransformVertices: clip.x = m[0]*x + m[1]*y + m[2]*z + m[3]... see code. */
typedef struct HalMatrix44 {
    f32 m[16];
} HalMatrix44;

/* ------------------------------------------------------------------ */
/* Display list                                                         */

typedef enum HalLimits {
    HAL_DL_BLOCK_SIZE = 0x1000,
    HAL_MAX_MATERIALS = 0x800,
    MAX_SOLID_LISTS = 0x400,
    MAX_TRANS_LISTS = 0x200,
    HAL_MAX_UNCACHE = 0x100,
    HAL_VTXBUF_SIZE = 0x1000,
    HAL_MAX_DEBUG_CHARS = 0x800
} HalLimits;

typedef struct HalDLBlock {
    struct HalDLBlock *next;    /* +0x00 */
    struct HalDLBlock *prev;    /* +0x04 */
    u8 data[0x1000]; /* +0x08 commands; limit pointer = data + 0xfff */
} HalDLBlock;

/* Head/tail pair of a block chain (frame chains at 00743168/0073d7d8, per-object at obj+0x3c). */
typedef struct HalDLChain {
    HalDLBlock *head;
    HalDLBlock *tail;
} HalDLChain;

/* DL opcodes (first byte of every command). Sizes in bytes. */
typedef enum HalDLOp {
    DLOP_END            = 0x00, /* 4: end of list / return from CALL */
    DLOP_JUMP           = 0x01, /* 8: continue at ptr (+4) */
    DLOP_CALL           = 0x02, /* 8: call sub-list at ptr (+4), max nesting 9 */
    DLOP_CLEAR          = 0x03, /* 8: clear current viewport: b1 colour, b2 depth, rgba at +4 */
    DLOP_VIEWPORT       = 0x04, /* 0x14: scissor/viewport rect (s16 x0,y0,x1,y1) + f32 zNear,zFar */
    DLOP_LOAD_MATRIX    = 0x05, /* 8: clip matrix = projection * (HalMatrix*)(+4) */
    DLOP_PROJECTION     = 0x06, /* 8: set projection (HalMatrix44*)(+4) */
    DLOP_RENDER_MODE    = 0x07, /* 0x14: HalDLRenderMode: filter / fixed depth / fog */
    DLOP_SORT_PASS      = 0x08, /* 4: b1: 0 = normal bucket, 1 = "decal/two-sided" bucket (sets backend flag 0x10) */
    DLOP_DEPTH          = 0x09, /* 4: b1 z-test enable, b2 z-write enable */
    DLOP_MATERIAL       = 0x0a, /* 4: untextured material, u16 material index at +2 */
    DLOP_VERTICES       = 0x0b, /* 0x14: HalDLVertices: load + transform vertex array */
    DLOP_SCREEN         = 0x0c, /* 0x14: f32 centreX, centreY, width, height of the viewport */
    DLOP_CULL           = 0x0d, /* 4: b1 0 = no culling, 1 = cull back faces */
    DLOP_BLEND          = 0x0e, /* 4: b1 0 opaque, 1 alpha blend, 2 additive */
    DLOP_TEXTURE        = 0x0f, /* 4: textured material, u16 material index at +2 */
    DLOP_TEXENV         = 0x10, /* 4: b1 1 = modulate texture by vertex colour, 0 = decal; b2 alpha flag */
    DLOP_BEGIN_VIEW     = 0x11, /* 4: per-view state reset (borders, z enable, shading) */
    DLOP_TRI_G          = 0x20, /* 0x20 HalDLTri: gouraud triangle */
    DLOP_TRI_GT         = 0x21, /* 0x38 HalDLTriTex: gouraud textured triangle */
    DLOP_TRI_F          = 0x22, /* 0x14 HalDLTriFlat: flat triangle */
    DLOP_TRI_FT         = 0x23, /* 0x2c HalDLTriFlatTex: flat textured triangle */
    DLOP_QUAD_G         = 0x30, /* 0x28 HalDLQuad */
    DLOP_QUAD_GT        = 0x31, /* 0x48 HalDLQuadTex */
    DLOP_QUAD_F         = 0x32, /* 0x14 HalDLQuadFlat */
    DLOP_QUAD_FT        = 0x33, /* 0x34 HalDLQuadFlatTex */
    DLOP_RECT2D         = 0x40, /* 0x28 HalDLRect: screen-space textured rectangle */
    DLOP_HEIGHTMAP      = 0x41, /* 0x34 heightmap (terrain/water grid) patch, 12 dwords copied from a HalHeightPatch */
    DLOP_LIGHT          = 0x50, /* 0x5c b1 1 = view light, 0 = object light; HalLight copied at +4 */
    DLOP_POP_LIGHTS     = 0x51, /* 4: drop object lights */
    DLOP_LIGHTING       = 0x52, /* 4: b1 enable vertex lighting (prepare lights) */
    DLOP_LIGHT_MATRIX   = 0x53, /* 8: matrix for transforming lights into object space */
    DLOP_NEXT_BLOCK     = 0xff  /* continue at next HalDLBlock's data */
} HalDLOp;

typedef struct HalDLHeader {
    u8  op;
    u8  b1;
    u16 w2;
} HalDLHeader;

/* DLOP_RENDER_MODE (built by hal_EmitRenderMode 0056a330). */
typedef struct HalDLRenderMode {
    u8  op;                     /* 0x07 */
    u8  dither;                 /* +1 render-quality/dither index (table 0063aff4) */
    u16 flags;                  /* +2 bit0 point sampling, bit1 fixed depth (sky), bit2 fog enable */
    f32 fogStart;               /* +4 (fogDist-near)/(far-near), or -1 */
    f32 nearOverFog;            /* +8 near/fogDist */
    f32 depthNum;               /* +0x0c */
    f32 depthDen;               /* +0x10 */
} HalDLRenderMode;

typedef struct HalDLVertices {
    u8   op;                    /* 0x0b */
    u8   isFloat;               /* +1 0: s16 x,y,z,pad (8 bytes, 8.8 fixed); 1: f32 x,y,z (12 bytes) */
    u8   b2;                    /* +2 */
    u8   pad;
    void *verts;                /* +4 */
    void *normals;              /* +8 (lighting) */
    u32  count;                 /* +0x0c */
    u32  normalCount;           /* +0x10 */
} HalDLVertices;

typedef struct HalDLTri {       /* 0x20 gouraud */
    u8  op, pad1;
    u16 pad2;
    u32 polyFlags;              /* +4 copy of the source polygon flags (0x40 lit, 0x8 quad, 0x2 vertex alpha) */
    u16 v[3];                   /* +8 vertex indices */
    u16 n[3];                   /* +0x0e normal indices */
    u32 rgba[3];                /* +0x14 */
} HalDLTri;

typedef struct HalDLTriTex {    /* 0x38 */
    HalDLTri tri;
    f32 uv[3][2];               /* +0x20 */
} HalDLTriTex;

typedef struct HalDLTriFlat {   /* 0x14 */
    u8  op, pad1;
    u16 n;                      /* +2 normal index */
    u32 polyFlags;              /* +4 */
    u16 v[3];                   /* +8 */
    u16 pad;
    u32 rgba;                   /* +0x10 */
} HalDLTriFlat;

typedef struct HalDLTriFlatTex {/* 0x2c */
    HalDLTriFlat tri;
    f32 uv[3][2];               /* +0x14 */
} HalDLTriFlatTex;

typedef struct HalDLQuad {      /* 0x28 */
    u8  op, pad1;
    u16 pad2;
    u32 polyFlags;
    u16 v[4];                   /* +8 drawn as fan v0 v1 v2 v3 */
    u16 n[4];                   /* +0x10 */
    u32 rgba[4];                /* +0x18 */
} HalDLQuad;

typedef struct HalDLQuadTex {   /* 0x48 */
    HalDLQuad quad;
    f32 uv[4][2];               /* +0x28 */
} HalDLQuadTex;

typedef struct HalDLQuadFlat {  /* 0x14 */
    u8  op, pad1;
    u16 n;
    u32 polyFlags;
    u16 v[4];
    u32 rgba;                   /* +0x10 */
} HalDLQuadFlat;

typedef struct HalDLQuadFlatTex {/* 0x34 */
    HalDLQuadFlat quad;
    f32 uv[4][2];               /* +0x14 */
} HalDLQuadFlatTex;

typedef struct HalDLRect {      /* 0x28 */
    u8  op, pad1;
    u16 pad2;
    f32 x0, y0, x1, y1;         /* +4 screen pixels */
    f32 u0, v0, u1, v1;         /* +0x14 */
    u8  r, g, b, a;             /* +0x24 */
} HalDLRect;

typedef struct HalDLClear {     /* 8 */
    u8 op;                      /* 0x03 */
    u8 clearColor;
    u8 clearDepth;
    u8 pad;
    u8 r, g, b, a;
} HalDLClear;

typedef struct HalDLViewport {  /* 0x14 */
    u8  op, pad1;
    u16 pad2;
    s16 x0, y0, x1, y1;         /* +4 inclusive pixel rect (y includes top border) */
    f32 zNear;                  /* +0x0c */
    f32 zFar;                   /* +0x10 */
} HalDLViewport;

/* ------------------------------------------------------------------ */
/* Materials                                                            */


/* g_halMaterials[0x800] at 0079ae80, 0x24 bytes each. Index 0 = "mat_default". */
typedef struct HalMaterial {
    u16  flags;                 /* +0x00 0 = free; bit0 textured; bit1 set by default init */
    u16  texture;               /* +0x02 backend texture handle (Glide 00732500 / D3D 0072bcc0 table index) */
    f32  scaleU;                /* +0x04 1.0 */
    f32  scaleV;                /* +0x08 1.0 */
    u32  unk_0c;                /* +0x0c 0; not read */
    u8   unk_10;                /* +0x10 0 or 1; not read */
    u8   unk_11[3];
    char name[16];              /* +0x14 not NUL-terminated if 16 chars */
} HalMaterial;

/* Source texture kind = flags & 0xf (game/N64-style source formats) */
typedef enum HalTexKind {
    HALTEX_CI4    = 0,   /* 4-bit indices, 16-entry RGB palette */
    HALTEX_CI8    = 1,   /* 8-bit indices, 256-entry RGB palette */
    HALTEX_RGBA16 = 2,   /* 16-bit 5551 */
    HALTEX_RGBA32 = 3,   /* 32-bit 8888 */
    HALTEX_I4     = 4,   /* 4-bit intensity (IA4 if alpha flags) */
    HALTEX_I8     = 5    /* 8-bit intensity (IA8 if alpha flags) */
} HalTexKind;

/* Texture flags (HalTexInfo.flags == D3DTexRecord.flags) */
typedef enum HalTexFlags {
    HALTEXF_KIND_MASK    = 0x000f,
    HALTEXF_CLAMP_S      = 0x0100, /* inferred (brief: 0x300 clamp); not used in d3d_texture.c */
    HALTEXF_CLAMP_T      = 0x0200, /* inferred */
    HALTEXF_ALPHAPLANE8  = 0x0400, /* separate 8-bit alpha map in mip[1] (alpha mode 2) */
    HALTEXF_ALPHAPLANE4  = 0x0800, /* separate 4-bit (packed nibbles) alpha map in mip[1] (alpha mode 1) */
    HALTEXF_SINGLELEVEL  = 0x1000, /* force mipCount = 1 */
    HALTEXF_INTENSITY_A  = 0x2000, /* I4/I8: alpha derived from intensity (inferred) */
    HALTEXF_COLOURKEY    = 0x4000, /* colourKey valid; texels equal to key get alpha 0 */
    HALTEXF_ALPHA        = 0x8000  /* source carries alpha (IA, RGBA32 alpha, CI alpha) */
} HalTexFlags;

/* Game-side texture descriptor passed to hal_material 00569900 (hal_SetMaterial).
   Fields are forwarded to hal_CreateTexture 00569700 -> d3dtex_CreateTexture. */
typedef struct HalTexInfo {
    u8  *mip[8];         /* 0x00 per-level pixel data (alpha-plane formats: mip[1] = alpha map) */
    u8  *palette;        /* 0x20 RGB triplets (16 or 256) for CI kinds */
    char *name;          /* 0x24 <=16 chars (asserted) */
    u16 width;           /* 0x28 */
    u16 height;          /* 0x2a */
    u8  mipCount;        /* 0x2c (D3D path only accepts 1) */
    u8  alphaPlaneShift; /* 0x2d alpha map is (w>>shift)x(h>>shift), expanded by 1<<shift */
    u16 flags;           /* 0x2e HalTexFlags */
    u32 colourKey;       /* 0x30 RGB bytes compared against texels (r,g,b order) when HALTEXF_COLOURKEY */
} HalTexInfo;            /* >= 0x34 */

/* Pixel format description returned to hal/game by d3dtex_GetPixelFormatDesc (00573070) */
typedef struct HalPixelFormatDesc {
    u32 type;            /* 0x0 1 PAL4, 2 PAL8, 4 RGB, 8 luminance */
    u8  bpp;             /* 0x4 (4/8 for palettes, dwRGBBitCount otherwise) */
    u8  rShift;          /* 0x5 */
    u8  rBits;           /* 0x6 */
    u8  gShift;          /* 0x7 */
    u8  gBits;           /* 0x8 */
    u8  bShift;          /* 0x9 */
    u8  bBits;           /* 0xa */
    u8  aShift;          /* 0xb */
    u8  aBits;           /* 0xc */
    u8  pad[3];
} HalPixelFormatDesc;

/* Texture-animation lock descriptor (owned by hal/tex_anim; filled by d3dtex_TexAnimBeginLock) */
typedef struct HalTexLock {
    u16 matIdx;          /* 0x00 material index (set by hal 00569b90) */
    u8  ownsBuffer;      /* 0x02 1 if hal allocated the shadow buffer (00569be0); freed in 00569d80 */
    u8  pad3;
    u16 texFlags;        /* 0x04 */
    u8  colourKey[4];    /* 0x06 unaligned copy of rec->colourKey */
    u16 pad0a;
    u32 bufferSize;      /* 0x0c rec->byteSize + palCount*3 (palette appended at end of buffer) */
    u32 texIdx;          /* 0x10 */
} HalTexLock;            /* 0x14 */

/* ------------------------------------------------------------------ */
/* Scene                                                                */

struct HalObject;
struct HalLight;

/* Light (0x58 bytes, copied verbatim into DLOP_LIGHT). */
typedef struct HalLight {
    struct HalLight *next;      /* +0x00 */
    struct HalLight *prev;      /* +0x04 */
    u8   type;                  /* +0x08 1 directional, 2 point, 3 spot */
    u8   unk_09[0x27];          /* +0x09 colour, attenuation ... */
    f32  range;                 /* +0x30 0 = infinite */
    f32  coneDeg;               /* +0x34 spot cone angle (degrees) */
    HalVec3 pos;                /* +0x38 */
    HalVec3 dir;                /* +0x44 */
    f32  rangeXf;               /* +0x50 range after transform */
    f32  cosHalfCone;           /* +0x54 */
} HalLight;

/* Mesh part (list at HalObject+0x20 for ordinary meshes): packed N64-style polygon records. */
typedef struct HalMesh {
    struct HalMesh *next;       /* +0x00 */
    u32  unk_04;
    u32 *polys;                 /* +0x08 variable-length polygon records (word1 bits 24..29 = length in dwords) */
    u32  numPolys;              /* +0x0c */
} HalMesh;

/* Billboard sprite (list at HalObject+0x20 when flags & HALOBJ_SPRITES). 0x30 bytes. */
typedef struct HalSprite {
    struct HalSprite *next;     /* +0x00 */
    struct HalSprite *prev;     /* +0x04 */
    s16  pos[3];                /* +0x08 object space, 8.8 fixed (scaled by 1/256) */
    u16  pad0e;
    u16  flags;                 /* +0x10 1 rotate by angle, 2 velocity aligned (pos2), 0x100 translucent,
                                   0x200 own colour, 0x400 rotate 90, 0x800 flip U, 0x1000 flip V */
    u16  material;              /* +0x12 HAL material index */
    s16  pos2[3];               /* +0x14 second point for velocity-aligned sprites */
    u16  pad1a;
    f32  angle;                 /* +0x1c */
    f32  width;                 /* +0x20 */
    f32  height;                /* +0x24 */
    u16  pivotX;                /* +0x28 1/256 units */
    u16  pivotY;                /* +0x2a */
    u32  rgba;                  /* +0x2c */
} HalSprite;

/* HalObject.flags */
typedef enum HalObjectFlags {
    HALOBJ_FLOAT_VERTS  = 0x00000001, /* f32[3] vertices (else s16[4], 1/256) */
    HALOBJ_FLOAT_NORMALS = 0x00000002, /* f32[3] normals (hal_mesh.c, EmitObjectHeader) */
    HALOBJ_INSTANCE     = 0x00000004, /* shares geometry */
    HALOBJ_CACHE        = 0x00000008, /* keep compiled DL between frames */
    HALOBJ_CACHED       = 0x00000010, /* DL is valid */
    HALOBJ_DYNAMIC      = 0x00000260, /* rebuild every frame */
    HALOBJ_DYNAMIC_20   = 0x00000020, /* the one of the HALOBJ_DYNAMIC bits that the game sets */
    HALOBJ_UNK_80       = 0x00000080, /* set or cleared together with HALOBJ_DYNAMIC_20; nothing found reads them */
    HALOBJ_UNK_100      = 0x00000100,
    HALOBJ_POINTFILTER  = 0x00008000,
    HALOBJ_NOFOG        = 0x00010000,
    HALOBJ_NOZTEST      = 0x00020000,
    HALOBJ_NOZWRITE     = 0x00040000,
    HALOBJ_FIXEDDEPTH   = 0x00080000, /* sky: constant z/rhw */
    HALOBJ_UNLIT        = 0x00100000, /* no vertex lighting (DLOP_LIGHTING off) */
    HALOBJ_UNK_200000   = 0x00200000, /* sky and radar; nothing found reads it */
    HALOBJ_QUALITY_MASK = 0x01c00000, /* (flags>>22)&7 -> render-mode table 0063aff4 */
    HALOBJ_QUALITY_B_MASK = 0x0e000000, /* a second index, mostly set to the same value; nothing found reads it */
    HALOBJ_UNK28_MASK   = 0x30000000, /* two bits, 3 for a terrain in a still view; nothing found reads them */
    HALOBJ_SPRITES      = 0x40000000,
    HALOBJ_HEIGHTMAP    = 0x80000000
} HalObjectFlags;

/* Renderable object (mesh / sprite list / heightmap). 0x44 bytes. */
typedef struct HalObject {
    struct HalObject *next;     /* +0x00 */
    u32  unk_04;
    struct HalObject *source;/* +0x08 object that owns the compiled DL (instances: the shared original) */
    u32  flags;                 /* +0x0c HalObjectFlags */
    struct HalLight *lights;    /* +0x10 object-local lights */
    u32  numVerts;              /* +0x14 */
    u32  numNormals;            /* +0x18 */
    f32  fogDist;               /* +0x1c */
    void *prims;                /* +0x20 HalMesh* / HalSprite* / heightmap patch list by type */
    void *verts;                /* +0x24 */
    void *normals;              /* +0x28 */
    u32  flags2;                /* +0x2c per-view flags, cleared by hal_ClearObjectViewFlags */
    u32  viewStamp;             /* +0x30 */
    u8  *solidDL;               /* +0x34 compiled opaque DL (or NULL) */
    u8  *transDL;               /* +0x38 compiled translucent DL (or NULL) */
    HalDLBlock *dlBlocks;       /* +0x3c private block chain when cached; queued for free by hal_UncacheObject */
    HalDLBlock *dlTail;         /* +0x40 tail of the private chain while it is being built (hal_ObjectBeginDL) */
} HalObject;

/* Scene graph node. Game records embed it (particle emitter +0x80, shadow +0x20). */
typedef struct HalNode {
    struct HalNode *next;       /* +0x00 */
    struct HalNode *prev;       /* +0x04 */
    u32  unk_08;
    struct HalNode *children;   /* +0x0c */
    HalObject *objects;         /* +0x10 */
    u32  unk_14;                /* +0x14 set to 0; not read */
    u32  glowFlags;             /* +0x18 root node of a model: which engine and light glows it has (Sfx_AttachCraftGlows) */
    HalMatrix local;            /* +0x1c node to parent */
} HalNode;                      /* 0x4c */

/* Camera view (embedded at the start of the game's 300-byte viewport records at 00705000). */
typedef struct HalView {
    HalNode *root;              /* +0x00 */
    HalLight *lights;           /* +0x04 view lights */
    void *bitmaps;              /* +0x08 2D bitmap list (drawn by hal_EmitBitmap) [I] */
    u32  unk_0c;
    s32  width;                 /* +0x10 pixels */
    s32  height;                /* +0x14 */
    s32  centerX;               /* +0x18 */
    s32  centerY;               /* +0x1c (excluding top border) */
    f32  fovDeg;                /* +0x20 */
    f32  zNear;                 /* +0x24 */
    f32  zFar;                  /* +0x28 */
    u32  cullFlags;             /* +0x2c cleared by hal_ResetViewCull */
} HalView;

/* Opaque list entry (MAX_SOLID_LISTS 0x400) at 0073dd20. */
typedef struct HalSolidEntry {
    u8 *dl;                     /* compiled DL */
    HalMatrix *modelView;       /* per-view matrix pair in the frame matrix pool */
    HalMatrix *viewToModel;     /* modelView + 0x30: inverse, used for lights */
    HalObject *object;
} HalSolidEntry;

/* Translucent list entry (MAX_TRANS_LISTS 0x200) at 00797e80, linked into 64 depth buckets per view. */
typedef struct HalTransEntry {
    struct HalTransEntry *next; /* +0x00 */
    u8 *dl;                     /* +0x04 */
    HalMatrix *modelView;       /* +0x08 */
    HalMatrix *viewToModel;     /* +0x0c */
    HalObject *object;          /* +0x10 */
    u8  noSolidPart;            /* +0x14 */
    u8  pad[3];
} HalTransEntry;

/* Per-view bookkeeping (0x10 bytes) at 0073dc00. */
typedef struct HalViewRecord {
    u32 firstSolid;             /* +0x00 index into solid list */
    u32 endSolid;               /* +0x04 */
    u16 bitmapFirstA, bitmapEndA;/* +0x08 */
    u16 bitmapFirst, bitmapEnd; /* +0x0c */
} HalViewRecord;

/* Frame timing output of hal_GetFrameTiming (0056a0f0). Seconds. */
typedef struct HalFrameTiming {
    f32 unk_00[3];
    f32 frameTime;              /* +0x0c last EndFrame-to-EndFrame */
    f32 renderTime;             /* +0x10 last DL execution */
    f32 avgFrameTime;           /* +0x14 */
    f32 avgRenderTime;          /* +0x18 */
    f32 refreshPeriod;          /* +0x1c of the screen, which the front end rounds to; hal_GetFrameTiming gives 0 */
    f32 flipTime;               /* +0x20 */
    f32 sinceLastCall;          /* +0x24 dt used by the game loop */
} HalFrameTiming;

/* RDTSC stopwatch. */
typedef struct HalStopwatch {
    u32 lo;
    u32 hi;
} HalStopwatch;

/* Frame-buffer lock info returned by hal_LockFrameBuffer. */
typedef struct HalFrameBufferInfo {
    void *pixels;               /* +0x00 first visible pixel (after top border) */
    u16  width;                 /* +0x04 */
    u16  height;                /* +0x06 */
    s32  pitch;                 /* +0x08 bytes */
    u32  flags;                 /* +0x0c format: HAL_TEXFORM_* (4 RGBA, 8 GRAY) */
    u8   bpp;                   /* +0x10 16 */
    u8   rShift, rBits;         /* +0x11 */
    u8   gShift, gBits;         /* +0x13 */
    u8   bShift, bBits;         /* +0x15 */
    u8   aShift, aBits;         /* +0x17 */
} HalFrameBufferInfo;

/* HAL hook: called every 10 ms from the multimedia timer thread. */
typedef void (*HalHookFn)(void);

/* Debug font character (6 bytes) at 0073a7a0, up to 0x800 per frame. */
typedef struct HalDebugChar {
    s16 x;
    s16 y;
    char c;
    u8  pad;
} HalDebugChar;

/* ------------------------------------------------------------------ */
/* HAL animation tracks (hal_anim, used by walkers ATAT/ATST/...).       */

typedef struct HalAnimSlot {
    void *data;                 /* +0x00 relocated animation file */
    u32   numFrames;            /* +0x04 */
    void *tracks;               /* +0x08 */
    void *targets;              /* +0x0c */
    u8    inUse;                /* +0x10 */
    u8    ownsData;             /* +0x11 */
    u8    pad[2];
} HalAnimSlot;                  /* 0x14, table at 006de2e8 (1-based handles) */

