/* glide_types.h -- Glide 2.x backend of the Rogue Squadron 3D renderer HAL.
 * Glide API types (Gr*, Gu*) follow 3Dfx glide.h 2.x as linked by this binary
 * (GLIDE_NUM_TMU = 2, so GrVertex is 0x3c bytes, not 0x48).
 * Game-side types are prefixed Glide*.  Needs 00_base.h, 10_platform_gsys.h, 21_renderer_hal.h.
 * All Glide entry points are __stdcall (FX_CALL); the @N suffix of the
 * exported name gives the stack size used for the argument counts below. */

/* ---------------------------------------------------------------- scalars */
typedef s32 FxBool;
typedef u32 GrColor_t;      /* packed 0xAABBGGRR (grSstWinOpen uses GR_COLORFORMAT_ABGR) */
typedef u8  GrAlpha_t;
typedef s32 GrChipID_t;     /* GR_TMU0 = 0, GR_TMU1 = 1 */
typedef u8  GrFog_t;
typedef s32 GrMipMapId_t;

/* ---------------------------------------------------------------- enums */
typedef enum GrSstType {
    GR_SSTTYPE_VOODOO  = 0,
    GR_SSTTYPE_SST96   = 1,
    GR_SSTTYPE_AT3D    = 2,
    GR_SSTTYPE_Voodoo2 = 3
} GrSstType;

typedef enum GrScreenResolution_t {
    GR_RESOLUTION_320x200   = 0,
    GR_RESOLUTION_320x240   = 1,
    GR_RESOLUTION_400x256   = 2,
    GR_RESOLUTION_512x384   = 3,
    GR_RESOLUTION_640x200   = 4,
    GR_RESOLUTION_640x350   = 5,
    GR_RESOLUTION_640x400   = 6,
    GR_RESOLUTION_640x480   = 7,
    GR_RESOLUTION_800x600   = 8,
    GR_RESOLUTION_960x720   = 9,
    GR_RESOLUTION_856x480   = 10,
    GR_RESOLUTION_512x256   = 11,
    GR_RESOLUTION_1024x768  = 12,
    GR_RESOLUTION_1280x1024 = 13,
    GR_RESOLUTION_1600x1200 = 14,
    GR_RESOLUTION_400x300   = 15,
    GR_RESOLUTION_NONE      = 255
} GrScreenResolution_t;

typedef enum GrScreenRefresh_t {
    GR_REFRESH_60Hz = 0, GR_REFRESH_70Hz = 1, GR_REFRESH_72Hz = 2, GR_REFRESH_75Hz = 3,
    GR_REFRESH_80Hz = 4, GR_REFRESH_90Hz = 5, GR_REFRESH_100Hz = 6, GR_REFRESH_85Hz = 7,
    GR_REFRESH_120Hz = 8
} GrScreenRefresh_t;

typedef enum GrColorFormat_t {
    GR_COLORFORMAT_ARGB = 0, GR_COLORFORMAT_ABGR = 1, GR_COLORFORMAT_RGBA = 2, GR_COLORFORMAT_BGRA = 3
} GrColorFormat_t;

typedef enum GrOriginLocation_t {
    GR_ORIGIN_UPPER_LEFT = 0, GR_ORIGIN_LOWER_LEFT = 1
} GrOriginLocation_t;

typedef enum GrBuffer_t {
    GR_BUFFER_FRONTBUFFER = 0, GR_BUFFER_BACKBUFFER = 1, GR_BUFFER_AUXBUFFER = 2,
    GR_BUFFER_DEPTHBUFFER = 3, GR_BUFFER_ALPHABUFFER = 4, GR_BUFFER_TRIPLEBUFFER = 5
} GrBuffer_t;

typedef enum GrLock_t {
    GR_LFB_READ_ONLY = 0, GR_LFB_WRITE_ONLY = 1, GR_LFB_NOIDLE = 0x10
} GrLock_t;

typedef enum GrLfbWriteMode_t {
    GR_LFBWRITEMODE_565 = 0, GR_LFBWRITEMODE_555 = 1, GR_LFBWRITEMODE_1555 = 2,
    GR_LFBWRITEMODE_888 = 4, GR_LFBWRITEMODE_8888 = 5, GR_LFBWRITEMODE_ANY = 0xff
} GrLfbWriteMode_t;

typedef enum GrControl_t {
    GR_CONTROL_ACTIVATE = 1, GR_CONTROL_DEACTIVATE = 2, GR_CONTROL_RESIZE = 3, GR_CONTROL_MOVE = 4
} GrControl_t;

typedef enum GrHint_t {
    GR_HINT_STWHINT = 0, GR_HINT_FIFOCHECKHINT = 1, GR_HINT_FPUPRECISION = 2, GR_HINT_ALLOW_MIPMAP_DITHER = 3
} GrHint_t;

typedef enum GrSTWHint_t {
    GR_STWHINT_W_DIFF_FBI  = 0x01,
    GR_STWHINT_W_DIFF_TMU0 = 0x02,
    GR_STWHINT_ST_DIFF_TMU0 = 0x04,
    GR_STWHINT_W_DIFF_TMU1 = 0x08,
    GR_STWHINT_ST_DIFF_TMU1 = 0x10,
    GR_STWHINT_W_DIFF_TMU2 = 0x20,
    GR_STWHINT_ST_DIFF_TMU2 = 0x40
} GrSTWHint_t;

typedef enum GrCombineFunction_t {
    GR_COMBINE_FUNCTION_ZERO = 0,
    GR_COMBINE_FUNCTION_LOCAL = 1,
    GR_COMBINE_FUNCTION_LOCAL_ALPHA = 2,
    GR_COMBINE_FUNCTION_SCALE_OTHER = 3,
    GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL = 4,
    GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL_ALPHA = 5,
    GR_COMBINE_FUNCTION_SCALE_OTHER_MINUS_LOCAL = 6,
    GR_COMBINE_FUNCTION_BLEND = 7,
    GR_COMBINE_FUNCTION_SCALE_OTHER_MINUS_LOCAL_ADD_LOCAL_ALPHA = 8,
    GR_COMBINE_FUNCTION_BLEND_LOCAL = 9,
    GR_COMBINE_FUNCTION_SCALE_MINUS_LOCAL_ADD_LOCAL_ALPHA = 0x10
} GrCombineFunction_t;

typedef enum GrCombineFactor_t {
    GR_COMBINE_FACTOR_ZERO = 0,
    GR_COMBINE_FACTOR_LOCAL = 1,
    GR_COMBINE_FACTOR_OTHER_ALPHA = 2,
    GR_COMBINE_FACTOR_LOCAL_ALPHA = 3,
    GR_COMBINE_FACTOR_TEXTURE_ALPHA = 4,
    GR_COMBINE_FACTOR_LOD_FRACTION = 5,
    GR_COMBINE_FACTOR_ONE = 8,
    GR_COMBINE_FACTOR_ONE_MINUS_LOCAL = 9,
    GR_COMBINE_FACTOR_ONE_MINUS_OTHER_ALPHA = 0xa,
    GR_COMBINE_FACTOR_ONE_MINUS_LOCAL_ALPHA = 0xb,
    GR_COMBINE_FACTOR_ONE_MINUS_TEXTURE_ALPHA = 0xc,
    GR_COMBINE_FACTOR_ONE_MINUS_LOD_FRACTION = 0xd
} GrCombineFactor_t;

typedef enum GrCombineLocal_t {
    GR_COMBINE_LOCAL_ITERATED = 0, GR_COMBINE_LOCAL_CONSTANT = 1, GR_COMBINE_LOCAL_DEPTH = 2
} GrCombineLocal_t;

typedef enum GrCombineOther_t {
    GR_COMBINE_OTHER_ITERATED = 0, GR_COMBINE_OTHER_TEXTURE = 1, GR_COMBINE_OTHER_CONSTANT = 2
} GrCombineOther_t;

typedef enum GrAlphaBlendFnc_t {
    GR_BLEND_ZERO = 0, GR_BLEND_SRC_ALPHA = 1, GR_BLEND_SRC_COLOR = 2, GR_BLEND_DST_ALPHA = 3,
    GR_BLEND_ONE = 4, GR_BLEND_ONE_MINUS_SRC_ALPHA = 5, GR_BLEND_ONE_MINUS_SRC_COLOR = 6,
    GR_BLEND_ONE_MINUS_DST_ALPHA = 7, GR_BLEND_ALPHA_SATURATE = 0xf
} GrAlphaBlendFnc_t;

typedef enum GrCmpFnc_t {
    GR_CMP_NEVER = 0, GR_CMP_LESS = 1, GR_CMP_EQUAL = 2, GR_CMP_LEQUAL = 3,
    GR_CMP_GREATER = 4, GR_CMP_NOTEQUAL = 5, GR_CMP_GEQUAL = 6, GR_CMP_ALWAYS = 7
} GrCmpFnc_t;

typedef enum GrCullMode_t {
    GR_CULL_DISABLE = 0, GR_CULL_NEGATIVE = 1, GR_CULL_POSITIVE = 2
} GrCullMode_t;

typedef enum GrDepthBufferMode_t {
    GR_DEPTHBUFFER_DISABLE = 0, GR_DEPTHBUFFER_ZBUFFER = 1, GR_DEPTHBUFFER_WBUFFER = 2,
    GR_DEPTHBUFFER_ZBUFFER_COMPARE_TO_BIAS = 3, GR_DEPTHBUFFER_WBUFFER_COMPARE_TO_BIAS = 4
} GrDepthBufferMode_t;

typedef enum GrDitherMode_t {
    GR_DITHER_DISABLE = 0, GR_DITHER_2x2 = 1, GR_DITHER_4x4 = 2
} GrDitherMode_t;

typedef enum GrFogMode_t {
    GR_FOG_DISABLE = 0, GR_FOG_WITH_ITERATED_ALPHA = 1, GR_FOG_WITH_TABLE = 2,
    GR_FOG_WITH_ITERATED_Z = 3, GR_FOG_MULT2 = 0x100, GR_FOG_ADD2 = 0x200
} GrFogMode_t;

typedef enum GrTextureFormat_t {
    GR_TEXFMT_RGB_332 = 0, GR_TEXFMT_YIQ_422 = 1, GR_TEXFMT_ALPHA_8 = 2, GR_TEXFMT_INTENSITY_8 = 3,
    GR_TEXFMT_ALPHA_INTENSITY_44 = 4, GR_TEXFMT_P_8 = 5, GR_TEXFMT_RSVD0 = 6, GR_TEXFMT_RSVD1 = 7,
    GR_TEXFMT_ARGB_8332 = 8, GR_TEXFMT_AYIQ_8422 = 9, GR_TEXFMT_RGB_565 = 0xa, GR_TEXFMT_ARGB_1555 = 0xb,
    GR_TEXFMT_ARGB_4444 = 0xc, GR_TEXFMT_ALPHA_INTENSITY_88 = 0xd, GR_TEXFMT_AP_88 = 0xe, GR_TEXFMT_RSVD2 = 0xf
} GrTextureFormat_t;

typedef enum GrLOD_t {
    GR_LOD_256 = 0, GR_LOD_128 = 1, GR_LOD_64 = 2, GR_LOD_32 = 3, GR_LOD_16 = 4,
    GR_LOD_8 = 5, GR_LOD_4 = 6, GR_LOD_2 = 7, GR_LOD_1 = 8
} GrLOD_t;

typedef enum GrAspectRatio_t {
    GR_ASPECT_8x1 = 0, GR_ASPECT_4x1 = 1, GR_ASPECT_2x1 = 2, GR_ASPECT_1x1 = 3,
    GR_ASPECT_1x2 = 4, GR_ASPECT_1x4 = 5, GR_ASPECT_1x8 = 6
} GrAspectRatio_t;

typedef enum GrTextureClampMode_t {
    GR_TEXTURECLAMP_WRAP = 0, GR_TEXTURECLAMP_CLAMP = 1
} GrTextureClampMode_t;

typedef enum GrTextureFilterMode_t {
    GR_TEXTUREFILTER_POINT_SAMPLED = 0, GR_TEXTUREFILTER_BILINEAR = 1
} GrTextureFilterMode_t;

typedef enum GrMipMapMode_t {
    GR_MIPMAP_DISABLE = 0, GR_MIPMAP_NEAREST = 1, GR_MIPMAP_NEAREST_DITHER = 2
} GrMipMapMode_t;

typedef enum GrMipMapLevelMask_t {
    GR_MIPMAPLEVELMASK_EVEN = 1, GR_MIPMAPLEVELMASK_ODD = 2, GR_MIPMAPLEVELMASK_BOTH = 3
} GrMipMapLevelMask_t;

typedef enum GrTexTable_t {
    GR_TEXTABLE_NCC0 = 0, GR_TEXTABLE_NCC1 = 1, GR_TEXTABLE_PALETTE = 2
} GrTexTable_t;

/* ---------------------------------------------------------------- Glide structs */
typedef struct GrTmuVertex {
    f32 sow;                /* 0x0 s/w */
    f32 tow;                /* 0x4 t/w */
    f32 oow;                /* 0x8 1/w for this TMU */
} GrTmuVertex;

typedef struct GrVertex {
    f32 x;                  /* 0x00 screen x (snapped) */
    f32 y;                  /* 0x04 screen y (snapped) */
    f32 z;                  /* 0x08 unused by the game (W-buffer) */
    f32 r;                  /* 0x0c 0..255 */
    f32 g;                  /* 0x10 */
    f32 b;                  /* 0x14 */
    f32 ooz;                /* 0x18 unused (W-buffer) */
    f32 a;                  /* 0x1c 0..255; fog factor when fog uses iterated alpha */
    f32 oow;                /* 0x20 1/w for FBI (W-buffer depth / fog) */
    GrTmuVertex tmuvtx[2];  /* 0x24 TMU0, 0x30 TMU1 */
} GrVertex;                 /* 0x3c */

typedef struct GrTexInfo {
    GrLOD_t smallLod;               /* 0x00 */
    GrLOD_t largeLod;               /* 0x04 */
    GrAspectRatio_t aspectRatio;    /* 0x08 */
    GrTextureFormat_t format;       /* 0x0c */
    void *data;                     /* 0x10 */
} GrTexInfo;                        /* 0x14 */

typedef struct GuTexPalette {
    u32 data[256];          /* 0xAARRGGBB */
} GuTexPalette;

typedef struct GrTMUConfig {
    s32 tmuRev;
    s32 tmuRam;             /* MB */
} GrTMUConfig;

typedef struct GrVoodooConfig {     /* also layout of GrVoodoo2Config */
    s32 fbRam;              /* 0x00 MB (SSTs[i]+0x04) */
    s32 fbiRev;             /* 0x04 bit 0x1000 => Banshee */
    s32 nTexelfx;           /* 0x08 number of TMUs */
    FxBool sliDetect;       /* 0x0c */
    GrTMUConfig tmuConfig[2]; /* 0x10 */
} GrVoodooConfig;           /* 0x20 */

typedef struct GrSst96Config {
    s32 fbRam;              /* 0x00 */
    s32 nTexelfx;           /* 0x04 */
    GrTMUConfig tmuConfig;  /* 0x08 */
    u8  pad[0x10];
} GrSst96Config;            /* padded to union size 0x20 */

typedef struct GrSstEntry {
    GrSstType type;         /* 0x00 */
    GrVoodooConfig board;   /* 0x04 union {Voodoo,SST96,AT3D,Voodoo2}; Voodoo layout */
} GrSstEntry;               /* 0x24 */

typedef struct GrHwConfiguration {
    s32 num_sst;            /* 0x00 */
    GrSstEntry SSTs[4];     /* 0x04 */
} GrHwConfiguration;        /* 0x94 */

typedef struct GrLfbInfo_t {
    s32 size;               /* 0x00 = 0x14 */
    void *lfbPtr;           /* 0x04 */
    u32 strideInBytes;      /* 0x08 */
    GrLfbWriteMode_t writeMode; /* 0x0c */
    GrOriginLocation_t origin;  /* 0x10 */
} GrLfbInfo_t;              /* 0x14 */

typedef struct GrSstPerfStats_t {
    u32 pixelsIn;
    u32 chromaFail;
    u32 zFuncFail;
    u32 aFuncFail;
    u32 pixelsOut;
} GrSstPerfStats_t;

typedef struct GrState {
    u8 pad[312];
} GrState;

/* ---------------------------------------------------------------- Glide entry points (__stdcall) */
typedef void   (__stdcall *PFN_ConvertAndDownloadRle)(GrChipID_t tmu, u32 startAddress, GrLOD_t thisLod, GrLOD_t largeLod, GrAspectRatio_t aspectRatio, GrTextureFormat_t format, u32 evenOdd, u8 *bm_data, s32 bm_h, u32 u0, u32 v0, u32 width, u32 height, u32 dest_width, u32 dest_height, u16 *tlut);
typedef void   (__stdcall *PFN_grAADrawLine)(GrVertex *v1, GrVertex *v2);
typedef void   (__stdcall *PFN_grAADrawPoint)(GrVertex *p);
typedef void   (__stdcall *PFN_grAADrawPolygon)(int nverts, int *ilist, GrVertex *vlist);
typedef void   (__stdcall *PFN_grAADrawPolygonVertexList)(int nverts, GrVertex *vlist);
typedef void   (__stdcall *PFN_grAADrawTriangle)(GrVertex *a, GrVertex *b, GrVertex *c, FxBool ab_antialias, FxBool bc_antialias, FxBool ca_antialias);
typedef void   (__stdcall *PFN_grAlphaBlendFunction)(GrAlphaBlendFnc_t rgb_sf, GrAlphaBlendFnc_t rgb_df, GrAlphaBlendFnc_t alpha_sf, GrAlphaBlendFnc_t alpha_df);
typedef void   (__stdcall *PFN_grAlphaCombine)(GrCombineFunction_t function, GrCombineFactor_t factor, GrCombineLocal_t local, GrCombineOther_t other, FxBool invert);
typedef void   (__stdcall *PFN_grAlphaControlsITRGBLighting)(FxBool enable);
typedef void   (__stdcall *PFN_grAlphaTestFunction)(GrCmpFnc_t function);
typedef void   (__stdcall *PFN_grAlphaTestReferenceValue)(GrAlpha_t value);
typedef void   (__stdcall *PFN_grBufferClear)(GrColor_t color, GrAlpha_t alpha, u32 depth);
typedef int    (__stdcall *PFN_grBufferNumPending)(void);
typedef void   (__stdcall *PFN_grBufferSwap)(int swap_interval);
typedef void   (__stdcall *PFN_grCheckForRoom)(s32 n);
typedef void   (__stdcall *PFN_grChromakeyMode)(s32 mode);
typedef void   (__stdcall *PFN_grChromakeyValue)(GrColor_t value);
typedef void   (__stdcall *PFN_grClipWindow)(u32 minx, u32 miny, u32 maxx, u32 maxy);
typedef void   (__stdcall *PFN_grColorCombine)(GrCombineFunction_t function, GrCombineFactor_t factor, GrCombineLocal_t local, GrCombineOther_t other, FxBool invert);
typedef void   (__stdcall *PFN_grColorMask)(FxBool rgb, FxBool a);
typedef void   (__stdcall *PFN_grConstantColorValue)(GrColor_t value);
typedef void   (__stdcall *PFN_grConstantColorValue4)(f32 a, f32 r, f32 g, f32 b);
typedef void   (__stdcall *PFN_grCullMode)(GrCullMode_t mode);
typedef void   (__stdcall *PFN_grDepthBiasLevel)(s32 level);
typedef void   (__stdcall *PFN_grDepthBufferFunction)(GrCmpFnc_t function);
typedef void   (__stdcall *PFN_grDepthBufferMode)(GrDepthBufferMode_t mode);
typedef void   (__stdcall *PFN_grDepthMask)(FxBool mask);
typedef void   (__stdcall *PFN_grDisableAllEffects)(void);
typedef void   (__stdcall *PFN_grDitherMode)(GrDitherMode_t mode);
typedef void   (__stdcall *PFN_grDrawLine)(GrVertex *v1, GrVertex *v2);
typedef void   (__stdcall *PFN_grDrawPlanarPolygon)(int nverts, int *ilist, GrVertex *vlist);
typedef void   (__stdcall *PFN_grDrawPlanarPolygonVertexList)(int nverts, GrVertex *vlist);
typedef void   (__stdcall *PFN_grDrawPoint)(GrVertex *pt);
typedef void   (__stdcall *PFN_grDrawPolygon)(int nverts, int *ilist, GrVertex *vlist);
typedef void   (__stdcall *PFN_grDrawPolygonVertexList)(int nverts, GrVertex *vlist);
typedef void   (__stdcall *PFN_grDrawTriangle)(GrVertex *a, GrVertex *b, GrVertex *c);
typedef void   (__stdcall *PFN_grErrorSetCallback)(void *fnc);
typedef void   (__stdcall *PFN_grFogColorValue)(GrColor_t fogcolor);
typedef void   (__stdcall *PFN_grFogMode)(GrFogMode_t mode);
typedef void   (__stdcall *PFN_grFogTable)(GrFog_t *ft);
typedef void   (__stdcall *PFN_grGammaCorrectionValue)(f32 value);
typedef void   (__stdcall *PFN_grGlideGetState)(GrState *state);
typedef void   (__stdcall *PFN_grGlideGetVersion)(char *version);
typedef void   (__stdcall *PFN_grGlideInit)(void);
typedef void   (__stdcall *PFN_grGlideSetState)(GrState *state);
typedef void   (__stdcall *PFN_grGlideShamelessPlug)(FxBool on);
typedef void   (__stdcall *PFN_grGlideShutdown)(void);
typedef void   (__stdcall *PFN_grHints)(GrHint_t hintType, u32 hintMask);
typedef void   (__stdcall *PFN_grLfbConstantAlpha)(GrAlpha_t alpha);
typedef void   (__stdcall *PFN_grLfbConstantDepth)(u32 depth);
typedef FxBool (__stdcall *PFN_grLfbLock)(GrLock_t type, GrBuffer_t buffer, GrLfbWriteMode_t writeMode, GrOriginLocation_t origin, FxBool pixelPipeline, GrLfbInfo_t *info);
typedef FxBool (__stdcall *PFN_grLfbReadRegion)(GrBuffer_t src_buffer, u32 src_x, u32 src_y, u32 src_width, u32 src_height, u32 dst_stride, void *dst_data);
typedef FxBool (__stdcall *PFN_grLfbUnlock)(GrLock_t type, GrBuffer_t buffer);
typedef void   (__stdcall *PFN_grLfbWriteColorFormat)(GrColorFormat_t colorFormat);
typedef void   (__stdcall *PFN_grLfbWriteColorSwizzle)(FxBool swizzleBytes, FxBool swapWords);
typedef FxBool (__stdcall *PFN_grLfbWriteRegion)(GrBuffer_t dst_buffer, u32 dst_x, u32 dst_y, s32 src_format, u32 src_width, u32 src_height, s32 src_stride, void *src_data);
typedef void   (__stdcall *PFN_grRenderBuffer)(GrBuffer_t buffer);
typedef void   (__stdcall *PFN_grResetTriStats)(void);
typedef void   (__stdcall *PFN_grSplash)(f32 x, f32 y, f32 width, f32 height, u32 frame);
typedef FxBool (__stdcall *PFN_grSstControl)(GrControl_t code);
typedef void   (__stdcall *PFN_grSstIdle)(void);
typedef FxBool (__stdcall *PFN_grSstIsBusy)(void);
typedef void   (__stdcall *PFN_grSstOrigin)(GrOriginLocation_t origin);
typedef void   (__stdcall *PFN_grSstPerfStats)(GrSstPerfStats_t *pStats);
typedef FxBool (__stdcall *PFN_grSstQueryBoards)(GrHwConfiguration *hwConfig);
typedef FxBool (__stdcall *PFN_grSstQueryHardware)(GrHwConfiguration *hwConfig);
typedef void   (__stdcall *PFN_grSstResetPerfStats)(void);
typedef u32    (__stdcall *PFN_grSstScreenHeight)(void);
typedef u32    (__stdcall *PFN_grSstScreenWidth)(void);
typedef void   (__stdcall *PFN_grSstSelect)(int which_sst);
typedef u32    (__stdcall *PFN_grSstStatus)(void);
typedef FxBool (__stdcall *PFN_grSstVRetraceOn)(void);
typedef u32    (__stdcall *PFN_grSstVideoLine)(void);
typedef void   (__stdcall *PFN_grSstWinClose)(void);
typedef FxBool (__stdcall *PFN_grSstWinOpen)(u32 hWnd, GrScreenResolution_t screen_resolution, GrScreenRefresh_t refresh_rate, GrColorFormat_t color_format, GrOriginLocation_t origin_location, int nColBuffers, int nAuxBuffers);
typedef u32    (__stdcall *PFN_grTexCalcMemRequired)(GrLOD_t lodmin, GrLOD_t lodmax, GrAspectRatio_t aspect, GrTextureFormat_t fmt);
typedef void   (__stdcall *PFN_grTexClampMode)(GrChipID_t tmu, GrTextureClampMode_t s_clampmode, GrTextureClampMode_t t_clampmode);
typedef void   (__stdcall *PFN_grTexCombine)(GrChipID_t tmu, GrCombineFunction_t rgb_function, GrCombineFactor_t rgb_factor, GrCombineFunction_t alpha_function, GrCombineFactor_t alpha_factor, FxBool rgb_invert, FxBool alpha_invert);
typedef void   (__stdcall *PFN_grTexCombineFunction)(GrChipID_t tmu, s32 fnc);
typedef void   (__stdcall *PFN_grTexDetailControl)(GrChipID_t tmu, int lod_bias, u8 detail_scale, f32 detail_max);
typedef void   (__stdcall *PFN_grTexDownloadMipMap)(GrChipID_t tmu, u32 startAddress, GrMipMapLevelMask_t evenOdd, GrTexInfo *info);
typedef void   (__stdcall *PFN_grTexDownloadMipMapLevel)(GrChipID_t tmu, u32 startAddress, GrLOD_t thisLod, GrLOD_t largeLod, GrAspectRatio_t aspectRatio, GrTextureFormat_t format, GrMipMapLevelMask_t evenOdd, void *data);
typedef void   (__stdcall *PFN_grTexDownloadMipMapLevelPartial)(GrChipID_t tmu, u32 startAddress, GrLOD_t thisLod, GrLOD_t largeLod, GrAspectRatio_t aspectRatio, GrTextureFormat_t format, GrMipMapLevelMask_t evenOdd, void *data, int start, int end);
typedef void   (__stdcall *PFN_grTexDownloadTable)(GrChipID_t tmu, GrTexTable_t type, void *data);
typedef void   (__stdcall *PFN_grTexDownloadTablePartial)(GrChipID_t tmu, GrTexTable_t type, void *data, int start, int end);
typedef void   (__stdcall *PFN_grTexFilterMode)(GrChipID_t tmu, GrTextureFilterMode_t minfilter_mode, GrTextureFilterMode_t magfilter_mode);
typedef void   (__stdcall *PFN_grTexLodBiasValue)(GrChipID_t tmu, f32 bias);
typedef u32    (__stdcall *PFN_grTexMaxAddress)(GrChipID_t tmu);
typedef u32    (__stdcall *PFN_grTexMinAddress)(GrChipID_t tmu);
typedef void   (__stdcall *PFN_grTexMipMapMode)(GrChipID_t tmu, GrMipMapMode_t mode, FxBool lodBlend);
typedef void   (__stdcall *PFN_grTexMultibase)(GrChipID_t tmu, FxBool enable);
typedef void   (__stdcall *PFN_grTexMultibaseAddress)(GrChipID_t tmu, s32 range, u32 startAddress, GrMipMapLevelMask_t evenOdd, GrTexInfo *info);
typedef void   (__stdcall *PFN_grTexNCCTable)(GrChipID_t tmu, s32 table);
typedef void   (__stdcall *PFN_grTexSource)(GrChipID_t tmu, u32 startAddress, GrMipMapLevelMask_t evenOdd, GrTexInfo *info);
typedef u32    (__stdcall *PFN_grTexTextureMemRequired)(GrMipMapLevelMask_t evenOdd, GrTexInfo *info);
typedef void   (__stdcall *PFN_grTriStats)(u32 *trisProcessed, u32 *trisDrawn);
typedef FxBool (__stdcall *PFN_gu3dfGetInfo)(char *filename, void *info);
typedef FxBool (__stdcall *PFN_gu3dfLoad)(char *filename, void *data);
typedef void   (__stdcall *PFN_guAADrawTriangleWithClip)(GrVertex *a, GrVertex *b, GrVertex *c);
typedef void   (__stdcall *PFN_guAlphaSource)(s32 mode);
typedef void   (__stdcall *PFN_guColorCombineFunction)(s32 fnc);
typedef void   (__stdcall *PFN_guDrawPolygonVertexListWithClip)(int nverts, GrVertex *vlist);
typedef void   (__stdcall *PFN_guDrawTriangleWithClip)(GrVertex *a, GrVertex *b, GrVertex *c);
typedef int    (__stdcall *PFN_guEncodeRLE16)(void *dst, void *src, u32 width, u32 height);
typedef u32    (__stdcall *PFN_guEndianSwapBytes)(u32 value);
typedef u16    (__stdcall *PFN_guEndianSwapWords)(u32 value);
typedef void   (__stdcall *PFN_guFogGenerateExp)(GrFog_t *fogtable, f32 density);
typedef void   (__stdcall *PFN_guFogGenerateExp2)(GrFog_t *fogtable, f32 density);
typedef void   (__stdcall *PFN_guFogGenerateLinear)(GrFog_t *fogtable, f32 nearZ, f32 farZ);
typedef f32    (__stdcall *PFN_guFogTableIndexToW)(int i);
typedef GrMipMapId_t (__stdcall *PFN_guTexAllocateMemory)(GrChipID_t tmu, u8 odd_even_mask, int width, int height, GrTextureFormat_t fmt, GrMipMapMode_t mm_mode, GrLOD_t smallest_lod, GrLOD_t largest_lod, GrAspectRatio_t aspect, GrTextureClampMode_t s_clamp_mode, GrTextureClampMode_t t_clamp_mode, GrTextureFilterMode_t minfilter_mode, GrTextureFilterMode_t magfilter_mode, f32 lod_bias, FxBool trilinear);
typedef FxBool (__stdcall *PFN_guTexChangeAttributes)(GrMipMapId_t mmid, int width, int height, GrTextureFormat_t fmt, GrMipMapMode_t mm_mode, GrLOD_t smallest_lod, GrLOD_t largest_lod, GrAspectRatio_t aspect, GrTextureClampMode_t s_clamp_mode, GrTextureClampMode_t t_clamp_mode, GrTextureFilterMode_t minFilterMode, GrTextureFilterMode_t magFilterMode);
typedef void   (__stdcall *PFN_guTexCombineFunction)(GrChipID_t tmu, s32 fnc);
typedef GrMipMapId_t (__stdcall *PFN_guTexCreateColorMipMap)(void);
typedef void   (__stdcall *PFN_guTexDownloadMipMap)(GrMipMapId_t mmid, void *src, void *nccTable);
typedef void   (__stdcall *PFN_guTexDownloadMipMapLevel)(GrMipMapId_t mmid, GrLOD_t lod, void **src);
typedef GrMipMapId_t (__stdcall *PFN_guTexGetCurrentMipMap)(GrChipID_t tmu);
typedef void * (__stdcall *PFN_guTexGetMipMapInfo)(GrMipMapId_t mmid);
typedef u32    (__stdcall *PFN_guTexMemQueryAvail)(GrChipID_t tmu);
typedef void   (__stdcall *PFN_guTexMemReset)(void);
typedef void   (__stdcall *PFN_guTexSource)(GrMipMapId_t mmid);

/* ---------------------------------------------------------------- game-side Glide backend types */

/* g_glideFlags @0072e074 bits */
typedef enum GlideFlags {
    GLIDEF_CONST_OOW     = 0x00000001, /* DL op 07 flag bit1: FBI 1/w = g_glideConstOow for every vertex, TMU w per vertex */
    GLIDEF_ITERATED_RGBA = 0x00000002, /* DL op 08: colour/alpha from vertices (gouraud) instead of grConstantColorValue */
    GLIDEF_CULL          = 0x00000004, /* DL op 0d: grCullMode(GR_CULL_POSITIVE) active */
    GLIDEF_VSYNC         = 0x00000008, /* mode flag bit0: grBufferSwap(1) instead of (0) */
    GLIDEF_FOG           = 0x00000010, /* DL op 07 flag bit2: GR_FOG_WITH_ITERATED_ALPHA, vertex alpha = fog factor */
    GLIDEF_GAMMA_OK      = 0x00010000, /* board type != SST96: grGammaCorrectionValue usable */
    GLIDEF_SWAP_PENDING  = 0x80000000  /* frame rendered, grBufferSwap due at next hal_EndFrame / flush */
} GlideFlags;

/* TMU memory block (node of per-TMU free list g_glideTexFree[] or LRU used list g_glideTexUsed[]) */
typedef struct GlideTexBlock {
    struct GlideTexBlock *next;     /* 0x00 */
    struct GlideTexBlock *prev;     /* 0x04 */
    u32 start;                      /* 0x08 TMU address (from grTexMinAddress) */
    u32 size;                       /* 0x0c bytes, multiple of 0x800 */
    u32 lastFrame;                  /* 0x10 g_glideTexFrame when last bound (used blocks) */
    struct GlideTexture *owner;     /* 0x14 used blocks only */
    u8  tmu;                        /* 0x18 */
    u8  pad[3];
} GlideTexBlock;                    /* 0x1c, gsys_malloc'd */

/* Glide texture record; g_glideTextures[0x800] @00732500 holds pointers to these */
typedef struct GlideTexture {
    u16 flags;              /* 0x00 HalTexFlags: low nibble HalTexKind, 0x100 wrapT, 0x200 wrapS, 0x400/0x800 alpha plane, 0x1000 single level, 0x2000 IA from intensity, 0x4000 colour key, 0x8000 alpha */
    u16 paletteIdx;         /* 0x02 index into g_glidePalettes, 0xffff = none (only CI4/CI8) */
    u8 *texels;             /* 0x04 host copy already converted to the Glide format (all LODs) */
    u32 texMemSize;         /* 0x08 grTexTextureMemRequired(BOTH,&info) (+info2 in split mode) */
    GlideTexBlock *tmuBlock[2]; /* 0x0c resident block on TMU0 / TMU1, NULL = not resident */
    u16 width;              /* 0x14 source width */
    u16 height;             /* 0x16 source height */
    u16 texWidth;           /* 0x18 power-of-two width (aspect clamped to 8:1) */
    u16 texHeight;          /* 0x1a power-of-two height */
    f32 sScale;             /* 0x1c s = (u + sBias) * sScale; 256/longSide-based, times (width-1) */
    f32 tScale;             /* 0x20 */
    f32 sBias;              /* 0x24 0.5/(width-1)  (half-texel) */
    f32 tBias;              /* 0x28 0.5/(height-1) */
    u32 colourKey;          /* 0x2c RGB bytes, valid if flags & 0x4000 */
    GrTexInfo info;         /* 0x30 TMU texture descriptor (data = texels) */
    GrTexInfo info2;        /* 0x44 second descriptor, split mode only */
    u8  splitTmu;           /* 0x58 split RGB565+A8 over 2 TMUs; always cleared by glide_TexSetupInfo (dead path) */
    u8  numLods;            /* 0x59 mip levels (1 if flags & 0x1000) */
    char name[34];          /* 0x5a */
} GlideTexture;             /* 0x7c */

/* Palette slot; g_glidePalettes[0x800] @0072e500 */
typedef struct GlidePaletteSlot {
    GuTexPalette *data;     /* 0x00 16 or 256 entries 0xAARRGGBB (gsys_malloc'd) */
    u16 texFlags;           /* 0x04 flags of owning texture (kind nibble selects 16/256, 0x4000 key, 0x8000 alpha) */
    u16 pad;
} GlidePaletteSlot;         /* 0x08 */

/* Transformed vertex scratch (g_glideXfVerts @0072e0cc, 0x1000 entries) */
typedef struct GlideXfVertex {
    f32 x;                  /* 0x00 clip-space x */
    f32 y;                  /* 0x04 */
    f32 z;                  /* 0x08 */
    f32 w;                  /* 0x0c */
    f32 u;                  /* 0x10 texture s (already *sScale) */
    f32 v;                  /* 0x14 texture t */
    f32 xow;                /* 0x18 x/w */
    f32 yow;                /* 0x1c y/w */
    f32 oow;                /* 0x20 g_glideWScale/w (W-buffer 1/w) */
    u8  clip;               /* 0x24 outcode: 1 z>w(far), 2 x>w, 4 x<-w, 8 y>w, 0x10 y<-w, 0x20 z<0(near) */
    u8  pad[3];
} GlideXfVertex;            /* 0x28 */

/* Depth-sorted triangle node for the terrain patch renderer (pool @006d06f8) */
typedef struct GlideSortTri {
    s16 next;               /* 0x00 */
    s16 prev;               /* 0x02 */
    s32 i0;                 /* 0x04 */
    s32 i1;                 /* 0x08 */
    s32 i2;                 /* 0x0c vertex indices */
    f32 depth;              /* 0x10 mean z of the three vertices */
    u8  noCull;             /* 0x14 draw with culling disabled (crack-fill triangles) */
    u8  pad[3];
} GlideSortTri;             /* 0x18 */

/* grSstWinOpen resolution table @0063b3b8 (terminated by w == 0) */
typedef struct GlideResEntry {
    GrScreenResolution_t res;   /* 0x00 */
    u16 width;                  /* 0x04 */
    u16 height;                 /* 0x06 full height incl. letterbox borders */
} GlideResEntry;

/* mode record written by glide_EnumerateDevices into @006d12fa */
typedef struct GlideModeEntry {
    u16 width;
    u16 height;
    u8  bpp;                /* 16 */
    u8  pad;
} GlideModeEntry;           /* 6 */

/* glide_EnumerateDevices fills platform's VideoDeviceList (10_platform_gsys.h): +0x09 u8 numModes[4], +0x10 GlideModeEntry *modes[4]. */

/* glide_LfbLock fills a HalFrameBufferInfo (21_renderer_hal.h). */

