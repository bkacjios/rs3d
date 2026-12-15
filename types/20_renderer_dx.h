/* renderer: DirectX 6 (DirectDraw 4 / Direct3D 3 interfaces) types used by dx_glue.
 * Owner: renderer. Layouts follow the DirectX 6 SDK ABI (32-bit). Only the interfaces the
 * game actually calls are declared; every vtable lists all methods in SDK order so that
 * calls through lpVtbl decompile as named method calls.
 * All COM methods are __stdcall with the interface pointer as first argument.
 */

typedef s32 HRESULT_;           /* HRESULT; 0 = DD_OK / D3D_OK */
typedef void *HWND_;
typedef void *HDC_;
typedef void *HANDLE_;

typedef struct GUID_ {
    u32 Data1;
    u16 Data2;
    u16 Data3;
    u8  Data4[8];
} GUID_;

typedef struct RECT_ {
    s32 left, top, right, bottom;
} RECT_;

/* ------------------------------------------------------------------ */
/* DirectDraw structures                                                */

typedef struct DDCOLORKEY {
    u32 dwColorSpaceLowValue;
    u32 dwColorSpaceHighValue;
} DDCOLORKEY;

typedef struct DDSCAPS2 {
    u32 dwCaps;                 /* DDSCAPS_* (0x200 PRIMARYSURFACE, 0x4 BACKBUFFER, 0x8 COMPLEX, 0x10 FLIP,
                                   0x800 SYSTEMMEMORY, 0x1000 TEXTURE, 0x2000 3DDEVICE, 0x4000 VIDEOMEMORY,
                                   0x20000 ZBUFFER) */
    u32 dwCaps2;                /* DDSCAPS2_* (0x10 TEXTUREMANAGE) */
    u32 dwCaps3;
    u32 dwCaps4;
} DDSCAPS2;

typedef struct DDPIXELFORMAT {
    u32 dwSize;                 /* +0x00 0x20 */
    u32 dwFlags;                /* +0x04 DDPF_* (0x1 ALPHAPIXELS, 0x20 PALETTEINDEXED8, 0x40 RGB, 0x400 ZBUFFER, 0x8 PALETTEINDEXED4) */
    u32 dwFourCC;               /* +0x08 */
    u32 dwRGBBitCount;          /* +0x0c also dwZBufferBitDepth */
    u32 dwRBitMask;             /* +0x10 */
    u32 dwGBitMask;             /* +0x14 */
    u32 dwBBitMask;             /* +0x18 */
    u32 dwRGBAlphaBitMask;      /* +0x1c */
} DDPIXELFORMAT;

typedef struct DDSURFACEDESC2 {
    u32           dwSize;            /* +0x00 0x7c */
    u32           dwFlags;           /* +0x04 DDSD_* (0x1 CAPS, 0x2 HEIGHT, 0x4 WIDTH, 0x8 PITCH, 0x20 BACKBUFFERCOUNT, 0x1000 PIXELFORMAT) */
    u32           dwHeight;          /* +0x08 */
    u32           dwWidth;           /* +0x0c */
    s32           lPitch;            /* +0x10 */
    u32           dwBackBufferCount; /* +0x14 */
    u32           dwMipMapCount;     /* +0x18 */
    u32           dwAlphaBitDepth;   /* +0x1c */
    u32           dwReserved;        /* +0x20 */
    void         *lpSurface;         /* +0x24 */
    DDCOLORKEY    ddckCKDestOverlay; /* +0x28 */
    DDCOLORKEY    ddckCKDestBlt;     /* +0x30 */
    DDCOLORKEY    ddckCKSrcOverlay;  /* +0x38 */
    DDCOLORKEY    ddckCKSrcBlt;      /* +0x40 */
    DDPIXELFORMAT ddpfPixelFormat;   /* +0x48 */
    DDSCAPS2      ddsCaps;           /* +0x68 */
    u32           dwTextureStage;    /* +0x78 */
} DDSURFACEDESC2;                    /* 0x7c */

/* DDCAPS (DirectX 6 size 0x17c). Only the leading fields are named. */
typedef struct DDCAPS {
    u32 dwSize;                 /* +0x00 0x17c */
    u32 dwCaps;                 /* +0x04 */
    u32 dwCaps2;                /* +0x08 DDCAPS2_PRIMARYGAMMA = 0x00020000? game tests 0x100000 (DDCAPS2_CANCALIBRATEGAMMA) */
    u8  unk_0c[0x170];
} DDCAPS;

typedef struct DDDEVICEIDENTIFIER {
    char  szDriver[512];        /* +0x000 */
    char  szDescription[512];   /* +0x200 */
    u32   liDriverVersionLo;    /* +0x400 */
    u32   liDriverVersionHi;    /* +0x404 */
    u32   dwVendorId;           /* +0x408 0x10de NVIDIA, 0x104c TI, 0x12d2 NVIDIA/SGS (Riva 128) */
    u32   dwDeviceId;           /* +0x40c */
    u32   dwSubSysId;           /* +0x410 */
    u32   dwRevision;           /* +0x414 */
    GUID_ guidDeviceIdentifier; /* +0x418 */
} DDDEVICEIDENTIFIER;           /* 0x428 */

typedef struct DDGAMMARAMP {
    u16 red[256];
    u16 green[256];
    u16 blue[256];
} DDGAMMARAMP;

typedef struct PALETTEENTRY_ {
    u8 peRed, peGreen, peBlue, peFlags;
} PALETTEENTRY_;

/* ------------------------------------------------------------------ */
/* Direct3D structures                                                  */

typedef struct D3DPRIMCAPS {
    u32 dwSize;                 /* +0x00 */
    u32 dwMiscCaps;             /* +0x04 */
    u32 dwRasterCaps;           /* +0x08 0x8 ZTEST, 0x8000 ZBUFFERLESSHSR, 0x40000 WBUFFER */
    u32 dwZCmpCaps;             /* +0x0c */
    u32 dwSrcBlendCaps;         /* +0x10 0x10 SRCALPHA, 0x20 INVSRCALPHA, 0x800/0x1000 BOTH(INV)SRCALPHA */
    u32 dwDestBlendCaps;        /* +0x14 */
    u32 dwAlphaCmpCaps;         /* +0x18 */
    u32 dwShadeCaps;            /* +0x1c */
    u32 dwTextureCaps;          /* +0x20 */
    u32 dwTextureFilterCaps;    /* +0x24 */
    u32 dwTextureBlendCaps;     /* +0x28 */
    u32 dwTextureAddressCaps;   /* +0x2c 0x10 INDEPENDENTUV */
    u32 dwStippleWidth;         /* +0x30 */
    u32 dwStippleHeight;        /* +0x34 */
} D3DPRIMCAPS;                  /* 0x38 */

typedef struct D3DDEVICEDESC {
    u32         dwSize;                 /* +0x00 0xfc */
    u32         dwFlags;                /* +0x04 */
    u32         dcmColorModel;          /* +0x08 */
    u32         dwDevCaps;              /* +0x0c */
    u32         dtcTransformCaps[2];    /* +0x10 D3DTRANSFORMCAPS */
    u32         bClipping;              /* +0x18 */
    u32         dlcLightingCaps[4];     /* +0x1c D3DLIGHTINGCAPS */
    D3DPRIMCAPS dpcLineCaps;            /* +0x2c */
    D3DPRIMCAPS dpcTriCaps;             /* +0x64 */
    u32         dwDeviceRenderBitDepth; /* +0x9c */
    u32         dwDeviceZBufferBitDepth;/* +0xa0 */
    u32         dwMaxBufferSize;        /* +0xa4 */
    u32         dwMaxVertexCount;       /* +0xa8 */
    u32         dwMinTextureWidth;      /* +0xac */
    u32         dwMinTextureHeight;     /* +0xb0 */
    u32         dwMaxTextureWidth;      /* +0xb4 */
    u32         dwMaxTextureHeight;     /* +0xb8 */
    u32         dwMinStippleWidth;      /* +0xbc */
    u32         dwMaxStippleWidth;      /* +0xc0 */
    u32         dwMinStippleHeight;     /* +0xc4 */
    u32         dwMaxStippleHeight;     /* +0xc8 */
    u32         dwMaxTextureRepeat;     /* +0xcc */
    u32         dwMaxTextureAspectRatio;/* +0xd0 */
    u32         dwMaxAnisotropy;        /* +0xd4 */
    f32         dvGuardBandLeft;        /* +0xd8 */
    f32         dvGuardBandTop;         /* +0xdc */
    f32         dvGuardBandRight;       /* +0xe0 */
    f32         dvGuardBandBottom;      /* +0xe4 */
    f32         dvExtentsAdjust;        /* +0xe8 */
    u32         dwStencilCaps;          /* +0xec */
    u32         dwFVFCaps;              /* +0xf0 */
    u32         dwTextureOpCaps;        /* +0xf4 */
    u16         wMaxTextureBlendStages; /* +0xf8 */
    u16         wMaxSimultaneousTextures;/* +0xfa */
} D3DDEVICEDESC;                        /* 0xfc */

/* Pre-transformed, lit vertex (FVF 0x1c4 = XYZRHW|DIFFUSE|SPECULAR|TEX1). Specular alpha
 * carries the per-vertex fog factor (255 = no fog). */
typedef struct D3DTLVERTEX {
    f32 sx, sy, sz, rhw;        /* +0x00 */
    u32 color;                  /* +0x10 ARGB (bytes B,G,R,A in memory) */
    u32 specular;               /* +0x14 alpha byte (+0x17) = fog */
    f32 tu, tv;                 /* +0x18 */
} D3DTLVERTEX;                  /* 0x20 */

typedef struct D3DVIEWPORT2 {
    u32 dwSize;                 /* 0x2c */
    u32 dwX, dwY, dwWidth, dwHeight;
    f32 dvClipX, dvClipY, dvClipWidth, dvClipHeight;
    f32 dvMinZ, dvMaxZ;
} D3DVIEWPORT2;

typedef struct D3DRECT_ {
    s32 x1, y1, x2, y2;
} D3DRECT_;

typedef struct D3DMATRIX_ {
    f32 m[16];
} D3DMATRIX_;

/* Direct3D 6 render state ids actually used (SetRenderState). */
typedef enum D3DRenderStateId {
    D3DRS_TEXTUREPERSPECTIVE = 4,
    D3DRS_ZENABLE           = 7,
    D3DRS_SHADEMODE         = 9,
    D3DRS_ZWRITEENABLE      = 14,
    D3DRS_ALPHATESTENABLE   = 15,
    D3DRS_SRCBLEND          = 19,
    D3DRS_DESTBLEND         = 20,
    D3DRS_CULLMODE          = 22,
    D3DRS_ZFUNC             = 23,
    D3DRS_ALPHAFUNC         = 25,
    D3DRS_DITHERENABLE      = 26,
    D3DRS_ALPHABLENDENABLE  = 27,
    D3DRS_FOGENABLE         = 28,
    D3DRS_FOGCOLOR          = 34,
    D3DRS_FOGTABLEMODE      = 35,
    D3DRS_FOGTABLESTART     = 36,
    D3DRS_FOGTABLEEND       = 37
} D3DRenderStateId;

/* Texture stage state ids used (SetTextureStageState, stage 0 only). */
typedef enum D3DTexStageStateId {
    D3DTSS_COLOROP   = 1,
    D3DTSS_COLORARG1 = 2,
    D3DTSS_COLORARG2 = 3,
    D3DTSS_ALPHAOP   = 4,
    D3DTSS_ALPHAARG1 = 5,
    D3DTSS_ALPHAARG2 = 6,
    D3DTSS_ADDRESS   = 12,
    D3DTSS_ADDRESSU  = 13,
    D3DTSS_ADDRESSV  = 14,
    D3DTSS_MAGFILTER = 16,
    D3DTSS_MINFILTER = 17,
    D3DTSS_MIPFILTER = 18
} D3DTexStageStateId;

/* ------------------------------------------------------------------ */
/* COM interfaces                                                       */

typedef struct IUnknown_ IUnknown_;
typedef struct IDirectDraw IDirectDraw;
typedef struct IDirectDraw4 IDirectDraw4;
typedef struct IDirectDrawSurface4 IDirectDrawSurface4;
typedef struct IDirectDrawPalette IDirectDrawPalette;
typedef struct IDirectDrawClipper IDirectDrawClipper;
typedef struct IDirectDrawGammaControl IDirectDrawGammaControl;
typedef struct IDirect3D3 IDirect3D3;
typedef struct IDirect3DDevice3 IDirect3DDevice3;
typedef struct IDirect3DViewport3 IDirect3DViewport3;
typedef struct IDirect3DTexture2 IDirect3DTexture2;

typedef HRESULT_ (__stdcall *DDEnumSurfacesCallback2)(IDirectDrawSurface4 *surf, DDSURFACEDESC2 *desc, void *ctx);
typedef HRESULT_ (__stdcall *DDEnumModesCallback2)(DDSURFACEDESC2 *desc, void *ctx);
typedef HRESULT_ (__stdcall *D3DEnumPixelFormatsCallback)(DDPIXELFORMAT *pf, void *ctx);
typedef HRESULT_ (__stdcall *D3DEnumDevicesCallback)(GUID_ *guid, char *desc, char *name, D3DDEVICEDESC *hal, D3DDEVICEDESC *hel, void *ctx);

typedef struct IUnknownVtbl_ {
    HRESULT_ (__stdcall *QueryInterface)(IUnknown_ *This, GUID_ *riid, void **ppv);
    u32      (__stdcall *AddRef)(IUnknown_ *This);
    u32      (__stdcall *Release)(IUnknown_ *This);
} IUnknownVtbl_;
struct IUnknown_ { IUnknownVtbl_ *lpVtbl; };

/* IDirectDraw (v1): only used to QueryInterface IDirectDraw4 and GetCaps. */
typedef struct IDirectDrawVtbl {
    HRESULT_ (__stdcall *QueryInterface)(IDirectDraw *This, GUID_ *riid, void **ppv); /* 0x00 */
    u32      (__stdcall *AddRef)(IDirectDraw *This);                                 /* 0x04 */
    u32      (__stdcall *Release)(IDirectDraw *This);                                /* 0x08 */
    HRESULT_ (__stdcall *Compact)(IDirectDraw *This);                                /* 0x0c */
    HRESULT_ (__stdcall *CreateClipper)(IDirectDraw *This, u32 flags, IDirectDrawClipper **out, IUnknown_ *outer); /* 0x10 */
    HRESULT_ (__stdcall *CreatePalette)(IDirectDraw *This, u32 flags, PALETTEENTRY_ *entries, IDirectDrawPalette **out, IUnknown_ *outer); /* 0x14 */
    HRESULT_ (__stdcall *CreateSurface)(IDirectDraw *This, void *desc, void **out, IUnknown_ *outer); /* 0x18 */
    HRESULT_ (__stdcall *DuplicateSurface)(IDirectDraw *This, void *src, void **out); /* 0x1c */
    HRESULT_ (__stdcall *EnumDisplayModes)(IDirectDraw *This, u32 flags, void *desc, void *ctx, void *cb); /* 0x20 */
    HRESULT_ (__stdcall *EnumSurfaces)(IDirectDraw *This, u32 flags, void *desc, void *ctx, void *cb); /* 0x24 */
    HRESULT_ (__stdcall *FlipToGDISurface)(IDirectDraw *This);                       /* 0x28 */
    HRESULT_ (__stdcall *GetCaps)(IDirectDraw *This, DDCAPS *driverCaps, DDCAPS *helCaps); /* 0x2c */
    HRESULT_ (__stdcall *GetDisplayMode)(IDirectDraw *This, void *desc);             /* 0x30 */
    HRESULT_ (__stdcall *GetFourCCCodes)(IDirectDraw *This, u32 *num, u32 *codes);   /* 0x34 */
    HRESULT_ (__stdcall *GetGDISurface)(IDirectDraw *This, void **out);              /* 0x38 */
    HRESULT_ (__stdcall *GetMonitorFrequency)(IDirectDraw *This, u32 *freq);         /* 0x3c */
    HRESULT_ (__stdcall *GetScanLine)(IDirectDraw *This, u32 *line);                 /* 0x40 */
    HRESULT_ (__stdcall *GetVerticalBlankStatus)(IDirectDraw *This, s32 *inVB);      /* 0x44 */
    HRESULT_ (__stdcall *Initialize)(IDirectDraw *This, GUID_ *guid);                /* 0x48 */
    HRESULT_ (__stdcall *RestoreDisplayMode)(IDirectDraw *This);                     /* 0x4c */
    HRESULT_ (__stdcall *SetCooperativeLevel)(IDirectDraw *This, HWND_ hwnd, u32 flags); /* 0x50 */
    HRESULT_ (__stdcall *SetDisplayMode)(IDirectDraw *This, u32 w, u32 h, u32 bpp);  /* 0x54 */
    HRESULT_ (__stdcall *WaitForVerticalBlank)(IDirectDraw *This, u32 flags, HANDLE_ ev); /* 0x58 */
} IDirectDrawVtbl;
struct IDirectDraw { IDirectDrawVtbl *lpVtbl; };

typedef struct IDirectDraw4Vtbl {
    HRESULT_ (__stdcall *QueryInterface)(IDirectDraw4 *This, GUID_ *riid, void **ppv); /* 0x00 */
    u32      (__stdcall *AddRef)(IDirectDraw4 *This);                                 /* 0x04 */
    u32      (__stdcall *Release)(IDirectDraw4 *This);                                /* 0x08 */
    HRESULT_ (__stdcall *Compact)(IDirectDraw4 *This);                                /* 0x0c */
    HRESULT_ (__stdcall *CreateClipper)(IDirectDraw4 *This, u32 flags, IDirectDrawClipper **out, IUnknown_ *outer); /* 0x10 */
    HRESULT_ (__stdcall *CreatePalette)(IDirectDraw4 *This, u32 flags, PALETTEENTRY_ *entries, IDirectDrawPalette **out, IUnknown_ *outer); /* 0x14 */
    HRESULT_ (__stdcall *CreateSurface)(IDirectDraw4 *This, DDSURFACEDESC2 *desc, IDirectDrawSurface4 **out, IUnknown_ *outer); /* 0x18 */
    HRESULT_ (__stdcall *DuplicateSurface)(IDirectDraw4 *This, IDirectDrawSurface4 *src, IDirectDrawSurface4 **out); /* 0x1c */
    HRESULT_ (__stdcall *EnumDisplayModes)(IDirectDraw4 *This, u32 flags, DDSURFACEDESC2 *desc, void *ctx, DDEnumModesCallback2 cb); /* 0x20 */
    HRESULT_ (__stdcall *EnumSurfaces)(IDirectDraw4 *This, u32 flags, DDSURFACEDESC2 *desc, void *ctx, DDEnumSurfacesCallback2 cb); /* 0x24 */
    HRESULT_ (__stdcall *FlipToGDISurface)(IDirectDraw4 *This);                       /* 0x28 */
    HRESULT_ (__stdcall *GetCaps)(IDirectDraw4 *This, DDCAPS *driverCaps, DDCAPS *helCaps); /* 0x2c */
    HRESULT_ (__stdcall *GetDisplayMode)(IDirectDraw4 *This, DDSURFACEDESC2 *desc);   /* 0x30 */
    HRESULT_ (__stdcall *GetFourCCCodes)(IDirectDraw4 *This, u32 *num, u32 *codes);   /* 0x34 */
    HRESULT_ (__stdcall *GetGDISurface)(IDirectDraw4 *This, IDirectDrawSurface4 **out); /* 0x38 */
    HRESULT_ (__stdcall *GetMonitorFrequency)(IDirectDraw4 *This, u32 *freq);         /* 0x3c */
    HRESULT_ (__stdcall *GetScanLine)(IDirectDraw4 *This, u32 *line);                 /* 0x40 */
    HRESULT_ (__stdcall *GetVerticalBlankStatus)(IDirectDraw4 *This, s32 *inVB);      /* 0x44 */
    HRESULT_ (__stdcall *Initialize)(IDirectDraw4 *This, GUID_ *guid);                /* 0x48 */
    HRESULT_ (__stdcall *RestoreDisplayMode)(IDirectDraw4 *This);                     /* 0x4c */
    HRESULT_ (__stdcall *SetCooperativeLevel)(IDirectDraw4 *This, HWND_ hwnd, u32 flags); /* 0x50 0xc11 = FULLSCREEN|EXCLUSIVE|ALLOWREBOOT|FPUPRESERVE? ; 0xc08 = NORMAL */
    HRESULT_ (__stdcall *SetDisplayMode)(IDirectDraw4 *This, u32 w, u32 h, u32 bpp, u32 refresh, u32 flags); /* 0x54 */
    HRESULT_ (__stdcall *WaitForVerticalBlank)(IDirectDraw4 *This, u32 flags, HANDLE_ ev); /* 0x58 */
    HRESULT_ (__stdcall *GetAvailableVidMem)(IDirectDraw4 *This, DDSCAPS2 *caps, u32 *total, u32 *free_); /* 0x5c */
    HRESULT_ (__stdcall *GetSurfaceFromDC)(IDirectDraw4 *This, HDC_ dc, IDirectDrawSurface4 **out); /* 0x60 */
    HRESULT_ (__stdcall *RestoreAllSurfaces)(IDirectDraw4 *This);                     /* 0x64 */
    HRESULT_ (__stdcall *TestCooperativeLevel)(IDirectDraw4 *This);                   /* 0x68 */
    HRESULT_ (__stdcall *GetDeviceIdentifier)(IDirectDraw4 *This, DDDEVICEIDENTIFIER *id, u32 flags); /* 0x6c */
} IDirectDraw4Vtbl;
struct IDirectDraw4 { IDirectDraw4Vtbl *lpVtbl; };

typedef struct IDirectDrawSurface4Vtbl {
    HRESULT_ (__stdcall *QueryInterface)(IDirectDrawSurface4 *This, GUID_ *riid, void **ppv); /* 0x00 */
    u32      (__stdcall *AddRef)(IDirectDrawSurface4 *This);                          /* 0x04 */
    u32      (__stdcall *Release)(IDirectDrawSurface4 *This);                         /* 0x08 */
    HRESULT_ (__stdcall *AddAttachedSurface)(IDirectDrawSurface4 *This, IDirectDrawSurface4 *att); /* 0x0c */
    HRESULT_ (__stdcall *AddOverlayDirtyRect)(IDirectDrawSurface4 *This, RECT_ *r);   /* 0x10 */
    HRESULT_ (__stdcall *Blt)(IDirectDrawSurface4 *This, RECT_ *dst, IDirectDrawSurface4 *src, RECT_ *srcRect, u32 flags, void *fx); /* 0x14 */
    HRESULT_ (__stdcall *BltBatch)(IDirectDrawSurface4 *This, void *batch, u32 count, u32 flags); /* 0x18 */
    HRESULT_ (__stdcall *BltFast)(IDirectDrawSurface4 *This, u32 x, u32 y, IDirectDrawSurface4 *src, RECT_ *srcRect, u32 trans); /* 0x1c */
    HRESULT_ (__stdcall *DeleteAttachedSurface)(IDirectDrawSurface4 *This, u32 flags, IDirectDrawSurface4 *att); /* 0x20 */
    HRESULT_ (__stdcall *EnumAttachedSurfaces)(IDirectDrawSurface4 *This, void *ctx, DDEnumSurfacesCallback2 cb); /* 0x24 */
    HRESULT_ (__stdcall *EnumOverlayZOrders)(IDirectDrawSurface4 *This, u32 flags, void *ctx, void *cb); /* 0x28 */
    HRESULT_ (__stdcall *Flip)(IDirectDrawSurface4 *This, IDirectDrawSurface4 *target, u32 flags); /* 0x2c DDFLIP_WAIT 1, NOVSYNC 8 */
    HRESULT_ (__stdcall *GetAttachedSurface)(IDirectDrawSurface4 *This, DDSCAPS2 *caps, IDirectDrawSurface4 **out); /* 0x30 */
    HRESULT_ (__stdcall *GetBltStatus)(IDirectDrawSurface4 *This, u32 flags);         /* 0x34 */
    HRESULT_ (__stdcall *GetCaps)(IDirectDrawSurface4 *This, DDSCAPS2 *caps);         /* 0x38 */
    HRESULT_ (__stdcall *GetClipper)(IDirectDrawSurface4 *This, IDirectDrawClipper **out); /* 0x3c */
    HRESULT_ (__stdcall *GetColorKey)(IDirectDrawSurface4 *This, u32 flags, DDCOLORKEY *key); /* 0x40 */
    HRESULT_ (__stdcall *GetDC)(IDirectDrawSurface4 *This, HDC_ *dc);                 /* 0x44 */
    HRESULT_ (__stdcall *GetFlipStatus)(IDirectDrawSurface4 *This, u32 flags);        /* 0x48 */
    HRESULT_ (__stdcall *GetOverlayPosition)(IDirectDrawSurface4 *This, s32 *x, s32 *y); /* 0x4c */
    HRESULT_ (__stdcall *GetPalette)(IDirectDrawSurface4 *This, IDirectDrawPalette **out); /* 0x50 */
    HRESULT_ (__stdcall *GetPixelFormat)(IDirectDrawSurface4 *This, DDPIXELFORMAT *pf); /* 0x54 */
    HRESULT_ (__stdcall *GetSurfaceDesc)(IDirectDrawSurface4 *This, DDSURFACEDESC2 *desc); /* 0x58 */
    HRESULT_ (__stdcall *Initialize)(IDirectDrawSurface4 *This, IDirectDraw *dd, DDSURFACEDESC2 *desc); /* 0x5c */
    HRESULT_ (__stdcall *IsLost)(IDirectDrawSurface4 *This);                          /* 0x60 */
    HRESULT_ (__stdcall *Lock)(IDirectDrawSurface4 *This, RECT_ *r, DDSURFACEDESC2 *desc, u32 flags, HANDLE_ ev); /* 0x64 DDLOCK_WAIT 1 */
    HRESULT_ (__stdcall *ReleaseDC)(IDirectDrawSurface4 *This, HDC_ dc);              /* 0x68 */
    HRESULT_ (__stdcall *Restore)(IDirectDrawSurface4 *This);                         /* 0x6c */
    HRESULT_ (__stdcall *SetClipper)(IDirectDrawSurface4 *This, IDirectDrawClipper *c); /* 0x70 */
    HRESULT_ (__stdcall *SetColorKey)(IDirectDrawSurface4 *This, u32 flags, DDCOLORKEY *key); /* 0x74 */
    HRESULT_ (__stdcall *SetOverlayPosition)(IDirectDrawSurface4 *This, s32 x, s32 y); /* 0x78 */
    HRESULT_ (__stdcall *SetPalette)(IDirectDrawSurface4 *This, IDirectDrawPalette *pal); /* 0x7c */
    HRESULT_ (__stdcall *Unlock)(IDirectDrawSurface4 *This, RECT_ *r);                /* 0x80 */
    HRESULT_ (__stdcall *UpdateOverlay)(IDirectDrawSurface4 *This, RECT_ *src, IDirectDrawSurface4 *dst, RECT_ *dstRect, u32 flags, void *fx); /* 0x84 */
    HRESULT_ (__stdcall *UpdateOverlayDisplay)(IDirectDrawSurface4 *This, u32 flags); /* 0x88 */
    HRESULT_ (__stdcall *UpdateOverlayZOrder)(IDirectDrawSurface4 *This, u32 flags, IDirectDrawSurface4 *ref); /* 0x8c */
    HRESULT_ (__stdcall *GetDDInterface)(IDirectDrawSurface4 *This, void **dd);       /* 0x90 */
    HRESULT_ (__stdcall *PageLock)(IDirectDrawSurface4 *This, u32 flags);             /* 0x94 */
    HRESULT_ (__stdcall *PageUnlock)(IDirectDrawSurface4 *This, u32 flags);           /* 0x98 */
    HRESULT_ (__stdcall *SetSurfaceDesc)(IDirectDrawSurface4 *This, DDSURFACEDESC2 *desc, u32 flags); /* 0x9c */
    HRESULT_ (__stdcall *SetPrivateData)(IDirectDrawSurface4 *This, GUID_ *tag, void *data, u32 size, u32 flags); /* 0xa0 */
    HRESULT_ (__stdcall *GetPrivateData)(IDirectDrawSurface4 *This, GUID_ *tag, void *data, u32 *size); /* 0xa4 */
    HRESULT_ (__stdcall *FreePrivateData)(IDirectDrawSurface4 *This, GUID_ *tag);     /* 0xa8 */
    HRESULT_ (__stdcall *GetUniquenessValue)(IDirectDrawSurface4 *This, u32 *value);  /* 0xac */
    HRESULT_ (__stdcall *ChangeUniquenessValue)(IDirectDrawSurface4 *This);           /* 0xb0 */
} IDirectDrawSurface4Vtbl;
struct IDirectDrawSurface4 { IDirectDrawSurface4Vtbl *lpVtbl; };

typedef struct IDirectDrawPaletteVtbl {
    HRESULT_ (__stdcall *QueryInterface)(IDirectDrawPalette *This, GUID_ *riid, void **ppv); /* 0x00 */
    u32      (__stdcall *AddRef)(IDirectDrawPalette *This);                           /* 0x04 */
    u32      (__stdcall *Release)(IDirectDrawPalette *This);                          /* 0x08 */
    HRESULT_ (__stdcall *GetCaps)(IDirectDrawPalette *This, u32 *caps);               /* 0x0c */
    HRESULT_ (__stdcall *GetEntries)(IDirectDrawPalette *This, u32 flags, u32 base, u32 count, PALETTEENTRY_ *out); /* 0x10 */
    HRESULT_ (__stdcall *Initialize)(IDirectDrawPalette *This, IDirectDraw *dd, u32 flags, PALETTEENTRY_ *e); /* 0x14 */
    HRESULT_ (__stdcall *SetEntries)(IDirectDrawPalette *This, u32 flags, u32 start, u32 count, PALETTEENTRY_ *e); /* 0x18 */
} IDirectDrawPaletteVtbl;
struct IDirectDrawPalette { IDirectDrawPaletteVtbl *lpVtbl; };

typedef struct IDirectDrawClipperVtbl {
    HRESULT_ (__stdcall *QueryInterface)(IDirectDrawClipper *This, GUID_ *riid, void **ppv);
    u32      (__stdcall *AddRef)(IDirectDrawClipper *This);
    u32      (__stdcall *Release)(IDirectDrawClipper *This);
} IDirectDrawClipperVtbl;
struct IDirectDrawClipper { IDirectDrawClipperVtbl *lpVtbl; };

typedef struct IDirectDrawGammaControlVtbl {
    HRESULT_ (__stdcall *QueryInterface)(IDirectDrawGammaControl *This, GUID_ *riid, void **ppv); /* 0x00 */
    u32      (__stdcall *AddRef)(IDirectDrawGammaControl *This);                      /* 0x04 */
    u32      (__stdcall *Release)(IDirectDrawGammaControl *This);                     /* 0x08 */
    HRESULT_ (__stdcall *GetGammaRamp)(IDirectDrawGammaControl *This, u32 flags, DDGAMMARAMP *ramp); /* 0x0c */
    HRESULT_ (__stdcall *SetGammaRamp)(IDirectDrawGammaControl *This, u32 flags, DDGAMMARAMP *ramp); /* 0x10 */
} IDirectDrawGammaControlVtbl;
struct IDirectDrawGammaControl { IDirectDrawGammaControlVtbl *lpVtbl; };

typedef struct IDirect3D3Vtbl {
    HRESULT_ (__stdcall *QueryInterface)(IDirect3D3 *This, GUID_ *riid, void **ppv); /* 0x00 */
    u32      (__stdcall *AddRef)(IDirect3D3 *This);                                  /* 0x04 */
    u32      (__stdcall *Release)(IDirect3D3 *This);                                 /* 0x08 */
    HRESULT_ (__stdcall *EnumDevices)(IDirect3D3 *This, D3DEnumDevicesCallback cb, void *ctx); /* 0x0c */
    HRESULT_ (__stdcall *CreateLight)(IDirect3D3 *This, void **out, IUnknown_ *outer); /* 0x10 */
    HRESULT_ (__stdcall *CreateMaterial)(IDirect3D3 *This, void **out, IUnknown_ *outer); /* 0x14 */
    HRESULT_ (__stdcall *CreateViewport)(IDirect3D3 *This, IDirect3DViewport3 **out, IUnknown_ *outer); /* 0x18 */
    HRESULT_ (__stdcall *FindDevice)(IDirect3D3 *This, void *search, void *result);  /* 0x1c */
    HRESULT_ (__stdcall *CreateDevice)(IDirect3D3 *This, GUID_ *clsid, IDirectDrawSurface4 *target, IDirect3DDevice3 **out, IUnknown_ *outer); /* 0x20 */
    HRESULT_ (__stdcall *CreateVertexBuffer)(IDirect3D3 *This, void *desc, void **out, u32 flags, IUnknown_ *outer); /* 0x24 */
    HRESULT_ (__stdcall *EnumZBufferFormats)(IDirect3D3 *This, GUID_ *device, D3DEnumPixelFormatsCallback cb, void *ctx); /* 0x28 */
    HRESULT_ (__stdcall *EvictManagedTextures)(IDirect3D3 *This);                    /* 0x2c */
} IDirect3D3Vtbl;
struct IDirect3D3 { IDirect3D3Vtbl *lpVtbl; };

typedef struct IDirect3DDevice3Vtbl {
    HRESULT_ (__stdcall *QueryInterface)(IDirect3DDevice3 *This, GUID_ *riid, void **ppv); /* 0x00 */
    u32      (__stdcall *AddRef)(IDirect3DDevice3 *This);                            /* 0x04 */
    u32      (__stdcall *Release)(IDirect3DDevice3 *This);                           /* 0x08 */
    HRESULT_ (__stdcall *GetCaps)(IDirect3DDevice3 *This, D3DDEVICEDESC *hal, D3DDEVICEDESC *hel); /* 0x0c */
    HRESULT_ (__stdcall *GetStats)(IDirect3DDevice3 *This, void *stats);             /* 0x10 */
    HRESULT_ (__stdcall *AddViewport)(IDirect3DDevice3 *This, IDirect3DViewport3 *vp); /* 0x14 */
    HRESULT_ (__stdcall *DeleteViewport)(IDirect3DDevice3 *This, IDirect3DViewport3 *vp); /* 0x18 */
    HRESULT_ (__stdcall *NextViewport)(IDirect3DDevice3 *This, IDirect3DViewport3 *ref, IDirect3DViewport3 **out, u32 flags); /* 0x1c */
    HRESULT_ (__stdcall *EnumTextureFormats)(IDirect3DDevice3 *This, D3DEnumPixelFormatsCallback cb, void *ctx); /* 0x20 */
    HRESULT_ (__stdcall *BeginScene)(IDirect3DDevice3 *This);                        /* 0x24 */
    HRESULT_ (__stdcall *EndScene)(IDirect3DDevice3 *This);                          /* 0x28 */
    HRESULT_ (__stdcall *GetDirect3D)(IDirect3DDevice3 *This, IDirect3D3 **out);     /* 0x2c */
    HRESULT_ (__stdcall *SetCurrentViewport)(IDirect3DDevice3 *This, IDirect3DViewport3 *vp); /* 0x30 */
    HRESULT_ (__stdcall *GetCurrentViewport)(IDirect3DDevice3 *This, IDirect3DViewport3 **out); /* 0x34 */
    HRESULT_ (__stdcall *SetRenderTarget)(IDirect3DDevice3 *This, IDirectDrawSurface4 *s, u32 flags); /* 0x38 */
    HRESULT_ (__stdcall *GetRenderTarget)(IDirect3DDevice3 *This, IDirectDrawSurface4 **out); /* 0x3c */
    HRESULT_ (__stdcall *Begin)(IDirect3DDevice3 *This, u32 prim, u32 fvf, u32 flags); /* 0x40 */
    HRESULT_ (__stdcall *BeginIndexed)(IDirect3DDevice3 *This, u32 prim, u32 fvf, void *v, u32 n, u32 flags); /* 0x44 */
    HRESULT_ (__stdcall *Vertex)(IDirect3DDevice3 *This, void *v);                  /* 0x48 */
    HRESULT_ (__stdcall *Index)(IDirect3DDevice3 *This, u16 i);                      /* 0x4c */
    HRESULT_ (__stdcall *End)(IDirect3DDevice3 *This, u32 flags);                    /* 0x50 */
    HRESULT_ (__stdcall *GetRenderState)(IDirect3DDevice3 *This, u32 state, u32 *value); /* 0x54 */
    HRESULT_ (__stdcall *SetRenderState)(IDirect3DDevice3 *This, u32 state, u32 value); /* 0x58 */
    HRESULT_ (__stdcall *GetLightState)(IDirect3DDevice3 *This, u32 state, u32 *value); /* 0x5c */
    HRESULT_ (__stdcall *SetLightState)(IDirect3DDevice3 *This, u32 state, u32 value); /* 0x60 */
    HRESULT_ (__stdcall *SetTransform)(IDirect3DDevice3 *This, u32 type, D3DMATRIX_ *m); /* 0x64 1 WORLD, 2 VIEW, 3 PROJECTION */
    HRESULT_ (__stdcall *GetTransform)(IDirect3DDevice3 *This, u32 type, D3DMATRIX_ *m); /* 0x68 */
    HRESULT_ (__stdcall *MultiplyTransform)(IDirect3DDevice3 *This, u32 type, D3DMATRIX_ *m); /* 0x6c */
    HRESULT_ (__stdcall *DrawPrimitive)(IDirect3DDevice3 *This, u32 prim, u32 fvf, void *verts, u32 count, u32 flags); /* 0x70 prim 4 TRIANGLELIST, 6 TRIANGLEFAN; flags 0x1c */
    HRESULT_ (__stdcall *DrawIndexedPrimitive)(IDirect3DDevice3 *This, u32 prim, u32 fvf, void *verts, u32 nv, u16 *idx, u32 ni, u32 flags); /* 0x74 */
    HRESULT_ (__stdcall *SetClipStatus)(IDirect3DDevice3 *This, void *cs);           /* 0x78 */
    HRESULT_ (__stdcall *GetClipStatus)(IDirect3DDevice3 *This, void *cs);           /* 0x7c */
    HRESULT_ (__stdcall *DrawPrimitiveStrided)(IDirect3DDevice3 *This, u32 prim, u32 fvf, void *d, u32 n, u32 flags); /* 0x80 */
    HRESULT_ (__stdcall *DrawIndexedPrimitiveStrided)(IDirect3DDevice3 *This, u32 prim, u32 fvf, void *d, u32 nv, u16 *idx, u32 ni, u32 flags); /* 0x84 */
    HRESULT_ (__stdcall *DrawPrimitiveVB)(IDirect3DDevice3 *This, u32 prim, void *vb, u32 start, u32 n, u32 flags); /* 0x88 */
    HRESULT_ (__stdcall *DrawIndexedPrimitiveVB)(IDirect3DDevice3 *This, u32 prim, void *vb, u16 *idx, u32 ni, u32 flags); /* 0x8c */
    HRESULT_ (__stdcall *ComputeSphereVisibility)(IDirect3DDevice3 *This, void *c, f32 *r, u32 n, u32 flags, u32 *res); /* 0x90 */
    HRESULT_ (__stdcall *GetTexture)(IDirect3DDevice3 *This, u32 stage, IDirect3DTexture2 **out); /* 0x94 */
    HRESULT_ (__stdcall *SetTexture)(IDirect3DDevice3 *This, u32 stage, IDirect3DTexture2 *tex); /* 0x98 */
    HRESULT_ (__stdcall *GetTextureStageState)(IDirect3DDevice3 *This, u32 stage, u32 type, u32 *value); /* 0x9c */
    HRESULT_ (__stdcall *SetTextureStageState)(IDirect3DDevice3 *This, u32 stage, u32 type, u32 value); /* 0xa0 */
    HRESULT_ (__stdcall *ValidateDevice)(IDirect3DDevice3 *This, u32 *passes);       /* 0xa4 */
} IDirect3DDevice3Vtbl;
struct IDirect3DDevice3 { IDirect3DDevice3Vtbl *lpVtbl; };

typedef struct IDirect3DViewport3Vtbl {
    HRESULT_ (__stdcall *QueryInterface)(IDirect3DViewport3 *This, GUID_ *riid, void **ppv); /* 0x00 */
    u32      (__stdcall *AddRef)(IDirect3DViewport3 *This);                          /* 0x04 */
    u32      (__stdcall *Release)(IDirect3DViewport3 *This);                         /* 0x08 */
    HRESULT_ (__stdcall *Initialize)(IDirect3DViewport3 *This, IDirect3D3 *d3d);     /* 0x0c */
    HRESULT_ (__stdcall *GetViewport)(IDirect3DViewport3 *This, void *vp);           /* 0x10 */
    HRESULT_ (__stdcall *SetViewport)(IDirect3DViewport3 *This, void *vp);           /* 0x14 */
    HRESULT_ (__stdcall *TransformVertices)(IDirect3DViewport3 *This, u32 n, void *d, u32 flags, u32 *offscreen); /* 0x18 */
    HRESULT_ (__stdcall *LightElements)(IDirect3DViewport3 *This, u32 n, void *d);   /* 0x1c */
    HRESULT_ (__stdcall *SetBackground)(IDirect3DViewport3 *This, u32 hMat);         /* 0x20 */
    HRESULT_ (__stdcall *GetBackground)(IDirect3DViewport3 *This, u32 *hMat, s32 *valid); /* 0x24 */
    HRESULT_ (__stdcall *SetBackgroundDepth)(IDirect3DViewport3 *This, void *surf);  /* 0x28 */
    HRESULT_ (__stdcall *GetBackgroundDepth)(IDirect3DViewport3 *This, void **surf, s32 *valid); /* 0x2c */
    HRESULT_ (__stdcall *Clear)(IDirect3DViewport3 *This, u32 n, D3DRECT_ *rects, u32 flags); /* 0x30 */
    HRESULT_ (__stdcall *AddLight)(IDirect3DViewport3 *This, void *light);           /* 0x34 */
    HRESULT_ (__stdcall *DeleteLight)(IDirect3DViewport3 *This, void *light);        /* 0x38 */
    HRESULT_ (__stdcall *NextLight)(IDirect3DViewport3 *This, void *ref, void **out, u32 flags); /* 0x3c */
    HRESULT_ (__stdcall *GetViewport2)(IDirect3DViewport3 *This, D3DVIEWPORT2 *vp);  /* 0x40 */
    HRESULT_ (__stdcall *SetViewport2)(IDirect3DViewport3 *This, D3DVIEWPORT2 *vp);  /* 0x44 */
    HRESULT_ (__stdcall *SetBackgroundDepth2)(IDirect3DViewport3 *This, IDirectDrawSurface4 *s); /* 0x48 */
    HRESULT_ (__stdcall *GetBackgroundDepth2)(IDirect3DViewport3 *This, IDirectDrawSurface4 **s, s32 *valid); /* 0x4c */
    HRESULT_ (__stdcall *Clear2)(IDirect3DViewport3 *This, u32 n, D3DRECT_ *rects, u32 flags, u32 color, f32 z, u32 stencil); /* 0x50 flags 1 TARGET, 2 ZBUFFER */
} IDirect3DViewport3Vtbl;
struct IDirect3DViewport3 { IDirect3DViewport3Vtbl *lpVtbl; };

typedef struct IDirect3DTexture2Vtbl {
    HRESULT_ (__stdcall *QueryInterface)(IDirect3DTexture2 *This, GUID_ *riid, void **ppv); /* 0x00 */
    u32      (__stdcall *AddRef)(IDirect3DTexture2 *This);                           /* 0x04 */
    u32      (__stdcall *Release)(IDirect3DTexture2 *This);                          /* 0x08 */
    HRESULT_ (__stdcall *GetHandle)(IDirect3DTexture2 *This, IDirect3DDevice3 *dev, u32 *handle); /* 0x0c */
    HRESULT_ (__stdcall *PaletteChanged)(IDirect3DTexture2 *This, u32 start, u32 count); /* 0x10 */
    HRESULT_ (__stdcall *Load)(IDirect3DTexture2 *This, IDirect3DTexture2 *src);     /* 0x14 */
} IDirect3DTexture2Vtbl;
struct IDirect3DTexture2 { IDirect3DTexture2Vtbl *lpVtbl; };
