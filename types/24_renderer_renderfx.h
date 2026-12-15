/* renderer src/main/{AnimSystem,downscale,particle,shadows,tex_anim}.c types.
 * Needs 21_renderer_hal.h (HalNode, HalObject, HalSprite, HalTexLock). */

/* ---------------- AnimSystem.c ---------------- */
/* g_animHandles @0064ab18 [16] : cache of loaded animation resources by name */
typedef struct AnimSystemHandle {
    void *asys_Handle;          /* +0x00 resource data (gsys_malloc'd, relocated by 00583b00) */
    char  name[32];             /* +0x04 resource path, strlen < 32 */
} AnimSystemHandle;             /* size 0x24 */

/* ---------------- downscale.c ---------------- */
/* Texture image header ("ti") as stored in object/texture resources
 * (record = u32 size + this header + data; records 4-aligned). */
typedef struct DownscaleTexInfo {
    u8   *mips[8];              /* +0x00 pixel data per level (mips[0] = RGB24 for fmt 3) */
    void *palette;              /* +0x20 palette ptr (relocated by loader) */
    void *ptr24;                /* +0x24 (relocated by loader) */
    s16   width;                /* +0x28 */
    s16   height;               /* +0x2a */
    u8    level;                /* +0x2c number of levels; must be 1 to downscale */
    u8    pad2d;                /* +0x2d */
    u16   format;               /* +0x2e low nibble 3 = RGB24; 0x8000 = unsupported for downscale; 0x2000 set for shadow tex */
} DownscaleTexInfo;             /* size 0x30 */

/* ---------------- HAL node + its single object, embedded in game records ----------------
 * Particle emitters (+0x80) and shadows (+0x20) embed a HalNode whose object list points at
 * the HalObject that follows it. */
typedef struct HalNodeObject {
    HalNode   node;             /* +0x00 node.objects -> &obj */
    HalObject obj;              /* +0x4c */
} HalNodeObject;                /* size 0x90 */

/* ---------------- particle.c ---------------- */
typedef struct ParticleForce {
    f32 pos[3];                 /* +0x00 centre (world) for point forces */
    f32 accel[3];               /* +0x0c constant acceleration (or extra accel inside radius) */
    f32 radiusSq;               /* +0x18 point force: active if distSq < radiusSq */
    f32 strength;               /* +0x1c point force pull strength */
    u8  isPoint;                /* +0x20 0 = global constant accel, 1 = point attractor */
    u8  pad21[3];
} ParticleForce;                /* size 0x24 */


/* particle_pool @0064b79c: 128 entries, 0x3600 bytes */
typedef struct Particle {
    s16  prev;                  /* +0x00 index links (free list / emitter list), -1 = none */
    s16  next;                  /* +0x02 */
    f32  pos[3];                /* +0x04 relative to emitter pos */
    f32  vel[3];                /* +0x10 */
    f32  life;                  /* +0x1c seconds left */
    u16  flags;                 /* +0x20 copy of params.flags */
    u16  pad22;
    u16  frameCount;            /* +0x24 numFrames<<8 (child-object mode: object id) */
    u16  framePos;              /* +0x26 8.8 frame accumulator (child mode: link id) */
    s16  frameSpeed;            /* +0x28 8.8 frames/sec (child mode: f32 life copy at +0x28) */
    u16  colorCount;            /* +0x2a numColours<<8 */
    u16  colorPos;              /* +0x2c 8.8 */
    s16  colorSpeed;            /* +0x2e 8.8 per sec */
    s16  sizeSpeed;             /* +0x30 size change per sec, 8.8 */
    u16  pad32;
    HalSprite spr;              /* +0x34 */
    u16 *frames;                /* +0x64 material index per frame (params.frames) */
    u32 *colors;                /* +0x68 RGBA table (params.colors) */
} Particle;                     /* size 0x6c */

/* Creation parameters; first 0x80 bytes of ParticleEmitter (copied from create message) */
typedef struct ParticleEmitterParams {
    f32  radius;                /* +0x00 cull sphere radius (default 5) */
    f32  pos[3];                /* +0x04 world position */
    f32  vel[3];                /* +0x10 base particle velocity (rotated by random spread) */
    f32  speedVar;              /* +0x1c random speed scale variance */
    f32  dir[3];                /* +0x20 emitter axis (from object fwd) */
    f32  side[3];               /* +0x2c dir x up */
    f32  spawnRadius;           /* +0x38 random spawn offset radius around dir */
    s16  spreadDir;             /* +0x3c random angle (deg) around dir */
    s16  spreadSide;            /* +0x3e random angle (deg) around side */
    f32  rate;                  /* +0x40 particles/sec (default 10) */
    f32  rateVar;               /* +0x44 */
    f32  rateDecay;             /* +0x48 rate decrease per sec; emitter dies when rate < 0 */
    f32  life;                  /* +0x4c particle life (default 2) */
    f32  lifeVar;               /* +0x50 */
    f32  drag;                  /* +0x54 */
    f32  unk58;                 /* +0x58 default 1.0 (not used in particle.c) */
    f32  unk5c;                 /* +0x5c default 0.7 (not used in particle.c) */
    void *childHandler;         /* +0x60 object handler when flags&0x40 (particles are objects) */
    u16 *frames;                /* +0x64 sprite material table (default part_spr) */
    u32 *colors;                /* +0x68 colour table (part_pal) */
    u8   numFrames;             /* +0x6c */
    u8   numColors;             /* +0x6d 0 = no colour animation */
    u16  pad6e;
    u16  sizeStart;             /* +0x70 8.8 (default 12) */
    u16  sizeEnd;               /* +0x72 8.8, 0 = constant */
    s16  maxParticles;          /* +0x74 count down, 0 = unlimited */
    u16  pad76;
    u32  meshFlags;             /* +0x78 HAL mesh flags (|0x40000000 added) */
    u16  flags;                 /* +0x7c 1 translucent, 2 follow attached object orientation, 8 random flip/rot,
                                   0x10 clamp animation (no loop), 0x40 particles are child objects,
                                   0x80 child object create mode 2 */
    u16  pad7e;
} ParticleEmitterParams;        /* size 0x80 */

typedef struct ParticleEmitter {
    ParticleEmitterParams p;    /* +0x000 */
    HalNodeObject hal;          /* +0x080 mtx = scale 0.25 + translate pos; mesh.prims = sprite list */
    f32  spawnAccum;            /* +0x110 fractional particles to spawn */
    f32  dtAccum;               /* +0x114 time since last draw */
    u16  particles;             /* +0x118 head index of live particle list (0xffff none) */
    u16  pad11a;
    ParticleForce *forces[3];   /* +0x11c NULL terminated, max 2 */
    u16  attachLink;            /* +0x128 object link id (0xffff none) */
    u16  pad12a;
    f32  attachOffset[3];       /* +0x12c local offset on attached object */
    f32  vel[3];                /* +0x138 emitter velocity (inherited by particles) */
    f32  velInherit;            /* +0x144 */
    u8   dead;                  /* +0x148 stop emitting / delete when empty */
    u8   pad149[3];
} ParticleEmitter;              /* size 0x14c */

/* ---------------- shadows.c ---------------- */
typedef struct ShadowFrame {    /* object orientation as used by Shadow_Draw */
    f32 pos[3];                 /* +0x00 */
    f32 fwd[3];                 /* +0x0c */
    f32 up[3];                  /* +0x18 */
} ShadowFrame;

typedef struct ShadowPoly {     /* N64-style packed textured quad (see BRIEF DL polygon records) */
    u32  flags;                 /* +0x00 0x0e */
    u32  offsets;               /* +0x04 packed sub-record offsets 0x0a0c9005 */
    u16  pad08;
    u16  material;              /* +0x0a */
    u16  vtx[4];                /* +0x0c indices into 3x3 vertex grid */
    s16  uv[4][2];              /* +0x14 0x1000 = 1.0 (0x800 for half-size special textures) */
    u8   rgba[4];               /* +0x24 alpha at +0x27 */
} ShadowPoly;                   /* size 0x28 */

typedef struct ShadowPrimList {
    void *next;                 /* +0x00 */
    u32   unk04;                /* +0x04 */
    ShadowPoly *polys;          /* +0x08 */
    u32   count;                /* +0x0c 4 */
} ShadowPrimList;

typedef struct Shadow {
    f32  offsSide;              /* +0x000 */
    f32  offsFwd;               /* +0x004 */
    f32  halfWidth;             /* +0x008 */
    f32  halfLength;            /* +0x00c */
    f32  heightShift;           /* +0x010 shift along light dir per unit height (0.5; 0 for static) */
    f32  fadeHeight;            /* +0x014 alpha falls to 0 at this height above ground (2.0; 100 static) */
    f32  maxAlpha;              /* +0x018 1.0 */
    s16  losTimer;              /* +0x01c frames until next line-of-sight test */
    s16  alpha;                 /* +0x01e 0..255, negative = fading out, +-0x20/frame */
    HalNodeObject hal;          /* +0x020 mtx at +0x3c (translation +0x60), mesh at +0x6c, mesh flags +0x78 */
    ShadowPrimList prims;       /* +0x0b0 */
    ShadowPoly polys[4];        /* +0x0c0 copied from template @005fb2b8 */
    f32  verts[9][3];           /* +0x160 3x3 terrain-conforming grid relative to centre */
} Shadow;                       /* size 0x1cc */

typedef struct ShadowObjVars {  /* vars of shadow objects 0048848f / 00488632 */
    f32  pos[3];                /* +0x00 copy of shadow matrix translation */
    Shadow *shadow;             /* +0x0c */
    f32  fade;                  /* +0x10 fading decal only: 1.0 -> 0 at 0.5/sec */
} ShadowObjVars;

/* ---------------- tex_anim.c ---------------- */

typedef struct TexAnim {
    HalTexLock *buf;            /* +0x00 info + numFrames*frameSize */
    s16  numFrames;             /* +0x04 */
    u16  flags;                 /* +0x06 0x8000 slot used/owns buf, 0x4000 playing, low bits user flags */
    u32  framePos;              /* +0x08 24.8 fixed frame position */
    s32  speed;                 /* +0x0c frames/sec * 256 */
} TexAnim;                      /* size 0x10 */
