// Direct3D 6 backend: device enumeration, mode set and error reporting (0x00577af0, 0x005789b0,
// 0x0057b8c0..0x0057c110). Ported from the disassembly.
#include <stdio.h>
#include <string.h>
#include "re/hook.h"
#include "gsys/gsys.h"
#include "dx_glue/d3d.h"
#include "dx_glue/menu_scale.h"   // RE_ENHANCEMENTS: menus at the chosen resolution
#include "windowed.h"   // WINDOWED: optional windowed mode (env RE_WINDOWED)
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

#define g_d3d    RE_GLOBAL(0x0073a500, D3DState)
#define g_ddraw  RE_GLOBAL(0x0072b580, DDrawState)
#ifndef g_hMainWnd
#define g_hMainWnd RE_GLOBAL(0x00796628, void*)
#endif

#define IID_IDirectDraw4_      ((GUID_*)RE_ADDR(0x005E4AE8))
#define IID_IDirect3D3_        ((GUID_*)RE_ADDR(0x005E4E08))
#define IID_IDirect3DHALDevice_ ((GUID_*)RE_ADDR(0x005E4E38))

RE_FUNC(0x00587A10, void, __fastcall, gsys_LogLine, (const char* text));
RE_FUNC(0x00587A50, void, __cdecl, gsys_LogPrintf, (const char* fmt, ...));
RE_FUNC(0x005BB096, HRESULT_, __stdcall, DirectDrawEnumerateExA_,
        (void* callback, void* ctx, u32 flags));                       // import thunk
RE_FUNC(0x005BB09C, HRESULT_, __stdcall, DirectDrawCreate_, (GUID_* guid, IDirectDraw** out, IUnknown_* outer));

void d3d_ReleaseDevice(void);
HRESULT_ __stdcall d3d_EnumZBufferCallback(DDPIXELFORMAT* pf, void* ctx);

// HRESULT -> name table of d3d_ReportError (the original is a binary decision tree plus byte-indexed jump tables;
// this table was extracted by evaluating that code for every value it distinguishes). Each name string lives in
// the original image (quotes included).
typedef struct HrName { u32 hr; u32 name; } HrName;
static const HrName g_hrNames[] = {
    {0x80004001, RE_ADDR(0x0063D4EC)},   // DDERR_UNSUPPORTED
    {0x80004005, RE_ADDR(0x0063D500)},   // DDERR_GENERIC
    {0x800401f0, RE_ADDR(0x0063D4D4)},   // DDERR_NOTINITIALIZED
    {0x8007000e, RE_ADDR(0x0063D4A8)},   // DDERR_OUTOFMEMORY
    {0x80070057, RE_ADDR(0x0063D4BC)},   // DDERR_INVALIDPARAMS
    {0x88760005, RE_ADDR(0x0063D48C)},   // DDERR_ALREADYINITIALIZED
    {0x8876000a, RE_ADDR(0x0063D470)},   // DDERR_CANNOTATTACHSURFACE
    {0x88760014, RE_ADDR(0x0063D454)},   // DDERR_CANNOTDETACHSURFACE
    {0x88760028, RE_ADDR(0x0063D438)},   // DDERR_CURRENTLYNOTAVAIL
    {0x88760037, RE_ADDR(0x0063D424)},   // DDERR_EXCEPTION
    {0x8876005a, RE_ADDR(0x0063D410)},   // DDERR_HEIGHTALIGN
    {0x8876005f, RE_ADDR(0x0063D3F4)},   // DDERR_INCOMPATIBLEPRIMARY
    {0x88760064, RE_ADDR(0x0063D3E0)},   // DDERR_INVALIDCAPS
    {0x8876006e, RE_ADDR(0x0063D3C8)},   // DDERR_INVALIDCLIPLIST
    {0x88760078, RE_ADDR(0x0063D3B4)},   // DDERR_INVALIDMODE
    {0x88760082, RE_ADDR(0x0063D39C)},   // DDERR_INVALIDOBJECT
    {0x88760091, RE_ADDR(0x0063D380)},   // DDERR_INVALIDPIXELFORMAT
    {0x88760096, RE_ADDR(0x0063D36C)},   // DDERR_INVALIDRECT
    {0x887600a0, RE_ADDR(0x0063D354)},   // DDERR_LOCKEDSURFACES
    {0x887600aa, RE_ADDR(0x0063D344)},   // DDERR_NO3D
    {0x887600b4, RE_ADDR(0x0063D330)},   // DDERR_NOALPHAHW
    {0x887600cd, RE_ADDR(0x0063D31C)},   // DDERR_NOCLIPLIST
    {0x887600d2, RE_ADDR(0x0063D304)},   // DDERR_NOCOLORCONVHW
    {0x887600d4, RE_ADDR(0x0063D2E4)},   // DDERR_NOCOOPERATIVELEVELSET
    {0x887600d7, RE_ADDR(0x0063D2D0)},   // DDERR_NOCOLORKEY
    {0x887600dc, RE_ADDR(0x0063D2B8)},   // DDERR_NOCOLORKEYHW
    {0x887600de, RE_ADDR(0x0063D29C)},   // DDERR_NODIRECTDRAWSUPPORT
    {0x887600e1, RE_ADDR(0x0063D284)},   // DDERR_NOEXCLUSIVEMODE
    {0x887600e6, RE_ADDR(0x0063D270)},   // DDERR_NOFLIPHW
    {0x887600f0, RE_ADDR(0x0063D260)},   // DDERR_NOGDI
    {0x887600fa, RE_ADDR(0x0063D24C)},   // DDERR_NOMIRRORHW
    {0x887600ff, RE_ADDR(0x0063D238)},   // DDERR_NOTFOUND
    {0x88760104, RE_ADDR(0x0063D224)},   // DDERR_NOOVERLAYHW
    {0x8876010e, RE_ADDR(0x0063D208)},   // DDERR_OVERLAPPINGRECTS
    {0x88760118, RE_ADDR(0x0063D1F0)},   // DDERR_NORASTEROPHW
    {0x88760122, RE_ADDR(0x0063D1D8)},   // DDERR_NOROTATIONHW
    {0x88760136, RE_ADDR(0x0063D1C4)},   // DDERR_NOSTRETCHHW
    {0x8876013c, RE_ADDR(0x0063D1AC)},   // DDERR_NOT4BITCOLOR
    {0x8876013d, RE_ADDR(0x0063D190)},   // DDERR_NOT4BITCOLORINDEX
    {0x88760140, RE_ADDR(0x0063D178)},   // DDERR_NOT8BITCOLOR
    {0x8876014a, RE_ADDR(0x0063D164)},   // DDERR_NOTEXTUREHW
    {0x8876014f, RE_ADDR(0x0063D150)},   // DDERR_NOVSYNCHW
    {0x88760154, RE_ADDR(0x0063D13C)},   // DDERR_NOZBUFFERHW
    {0x8876015e, RE_ADDR(0x0063D124)},   // DDERR_NOZOVERLAYHW
    {0x88760168, RE_ADDR(0x0063D110)},   // DDERR_OUTOFCAPS
    {0x8876017c, RE_ADDR(0x0063D0F4)},   // DDERR_OUTOFVIDEOMEMORY
    {0x8876017e, RE_ADDR(0x0063D0DC)},   // DDERR_OVERLAYCANTCLIP
    {0x88760180, RE_ADDR(0x0063D0B4)},   // DDERR_OVERLAYCOLORKEYONLYONEACTIVE
    {0x88760183, RE_ADDR(0x0063D0A0)},   // DDERR_PALETTEBUSY
    {0x88760190, RE_ADDR(0x0063D088)},   // DDERR_COLORKEYNOTSET
    {0x8876019a, RE_ADDR(0x0063D068)},   // DDERR_SURFACEALREADYATTACHED
    {0x887601a4, RE_ADDR(0x0063D048)},   // DDERR_SURFACEALREADYDEPENDENT
    {0x887601ae, RE_ADDR(0x0063D034)},   // DDERR_SURFACEBUSY
    {0x887601b3, RE_ADDR(0x0063D01C)},   // DDERR_CANTLOCKSURFACE
    {0x887601b8, RE_ADDR(0x0063D000)},   // DDERR_SURFACEISOBSCURED
    {0x887601c2, RE_ADDR(0x0063CFEC)},   // DDERR_SURFACELOST
    {0x887601cc, RE_ADDR(0x0063CFD0)},   // DDERR_SURFACENOTATTACHED
    {0x887601d6, RE_ADDR(0x0063CFB8)},   // DDERR_TOOBIGHEIGHT
    {0x887601e0, RE_ADDR(0x0063CFA4)},   // DDERR_TOOBIGSIZE
    {0x887601ea, RE_ADDR(0x0063CF90)},   // DDERR_TOOBIGWIDTH
    {0x887601fe, RE_ADDR(0x0063CF74)},   // DDERR_UNSUPPORTEDFORMAT
    {0x88760208, RE_ADDR(0x0063CF5C)},   // DDERR_UNSUPPORTEDMASK
    {0x88760209, RE_ADDR(0x0063CF44)},   // DDERR_INVALIDSTREAM
    {0x88760219, RE_ADDR(0x0063CF24)},   // DDERR_VERTICALBLANKINPROGRESS
    {0x8876021c, RE_ADDR(0x0063CF0C)},   // DDERR_WASSTILLDRAWING
    {0x8876024a, RE_ADDR(0x0063CC78)},   // DDERR_NODC
    {0x8876024b, RE_ADDR(0x0063CC64)},   // DDERR_WRONGMODE
    {0x8876024c, RE_ADDR(0x0063CC48)},   // DDERR_IMPLICITLYCREATED
    {0x8876024d, RE_ADDR(0x0063CC30)},   // DDERR_NOTPALETTIZED
    {0x8876024e, RE_ADDR(0x0063CC18)},   // DDERR_UNSUPPORTEDMODE
    {0x8876024f, RE_ADDR(0x0063CC04)},   // DDERR_NOMIPMAPHW
    {0x88760250, RE_ADDR(0x0063CBE8)},   // DDERR_INVALIDSURFACETYPE
    {0x88760258, RE_ADDR(0x0063CBD0)},   // DDERR_NOOPTIMIZEHW
    {0x88760259, RE_ADDR(0x0063CBBC)},   // DDERR_NOTLOADED
    {0x8876025a, RE_ADDR(0x0063CBA4)},   // DDERR_NOFOCUSWINDOW
    {0x8876026c, RE_ADDR(0x0063CB88)},   // DDERR_DCALREADYCREATED
    {0x88760276, RE_ADDR(0x0063CB6C)},   // DDERR_NONONLOCALVIDMEM
    {0x88760280, RE_ADDR(0x0063CB54)},   // DDERR_CANTPAGELOCK
    {0x88760294, RE_ADDR(0x0063CB3C)},   // DDERR_CANTPAGEUNLOCK
    {0x887602a8, RE_ADDR(0x0063CB24)},   // DDERR_NOTPAGELOCKED
    {0x887602b2, RE_ADDR(0x0063CB10)},   // DDERR_MOREDATA
    {0x887602b3, RE_ADDR(0x0063CB00)},   // DDERR_EXPIRED
    {0x887602b7, RE_ADDR(0x0063CAE8)},   // DDERR_VIDEONOTACTIVE
    {0x887602bb, RE_ADDR(0x0063CAC8)},   // DDERR_DEVICEDOESNTOWNSURFACE
    {0x887602bc, RE_ADDR(0x0063CAAC)},   // D3DERR_BADMAJORVERSION
    {0x887602bd, RE_ADDR(0x0063CA90)},   // D3DERR_BADMINORVERSION
    {0x887602c1, RE_ADDR(0x0063CA78)},   // D3DERR_INVALID_DEVICE
    {0x887602c2, RE_ADDR(0x0063CA64)},   // D3DERR_INITFAILED
    {0x887602c3, RE_ADDR(0x0063CA48)},   // D3DERR_DEVICEAGGREGATED
    {0x887602c6, RE_ADDR(0x0063CA28)},   // D3DERR_EXECUTE_CREATE_FAILED
    {0x887602c7, RE_ADDR(0x0063CA08)},   // D3DERR_EXECUTE_DESTROY_FAILED
    {0x887602c8, RE_ADDR(0x0063C9E8)},   // D3DERR_EXECUTE_LOCK_FAILED
    {0x887602c9, RE_ADDR(0x0063C9C8)},   // D3DERR_EXECUTE_UNLOCK_FAILED
    {0x887602ca, RE_ADDR(0x0063C9B0)},   // D3DERR_EXECUTE_LOCKED
    {0x887602cb, RE_ADDR(0x0063C994)},   // D3DERR_EXECUTE_NOT_LOCKED
    {0x887602cc, RE_ADDR(0x0063C97C)},   // D3DERR_EXECUTE_FAILED
    {0x887602cd, RE_ADDR(0x0063C95C)},   // D3DERR_EXECUTE_CLIPPED_FAILED
    {0x887602d0, RE_ADDR(0x0063C940)},   // D3DERR_TEXTURE_NO_SUPPORT
    {0x887602d1, RE_ADDR(0x0063C920)},   // D3DERR_TEXTURE_CREATE_FAILED
    {0x887602d2, RE_ADDR(0x0063C900)},   // D3DERR_TEXTURE_DESTROY_FAILED
    {0x887602d3, RE_ADDR(0x0063C8E0)},   // D3DERR_TEXTURE_LOCK_FAILED
    {0x887602d4, RE_ADDR(0x0063C8C0)},   // D3DERR_TEXTURE_UNLOCK_FAILED
    {0x887602d5, RE_ADDR(0x0063C8A0)},   // D3DERR_TEXTURE_LOAD_FAILED
    {0x887602d6, RE_ADDR(0x0063C880)},   // D3DERR_TEXTURE_SWAP_FAILED
    {0x887602d7, RE_ADDR(0x0063C868)},   // D3DERR_TEXTURE_LOCKED
    {0x887602d8, RE_ADDR(0x0063C84C)},   // D3DERR_TEXTURE_NOT_LOCKED
    {0x887602d9, RE_ADDR(0x0063C82C)},   // D3DERR_TEXTURE_GETSURF_FAILED
    {0x887602da, RE_ADDR(0x0063C80C)},   // D3DERR_MATRIX_CREATE_FAILED
    {0x887602db, RE_ADDR(0x0063C7EC)},   // D3DERR_MATRIX_DESTROY_FAILED
    {0x887602dc, RE_ADDR(0x0063C7CC)},   // D3DERR_MATRIX_SETDATA_FAILED
    {0x887602dd, RE_ADDR(0x0063C7AC)},   // D3DERR_MATRIX_GETDATA_FAILED
    {0x887602de, RE_ADDR(0x0063C78C)},   // D3DERR_SETVIEWPORTDATA_FAILED
    {0x887602df, RE_ADDR(0x0063C76C)},   // D3DERR_INVALIDCURRENTVIEWPORT
    {0x887602e0, RE_ADDR(0x0063C74C)},   // D3DERR_INVALIDPRIMITIVETYPE
    {0x887602e1, RE_ADDR(0x0063C730)},   // D3DERR_INVALIDVERTEXTYPE
    {0x887602e2, RE_ADDR(0x0063C714)},   // D3DERR_TEXTURE_BADSIZE
    {0x887602e3, RE_ADDR(0x0063C6F8)},   // D3DERR_INVALIDRAMPTEXTURE
    {0x887602e4, RE_ADDR(0x0063C6D8)},   // D3DERR_MATERIAL_CREATE_FAILED
    {0x887602e5, RE_ADDR(0x0063C6B4)},   // D3DERR_MATERIAL_DESTROY_FAILED
    {0x887602e6, RE_ADDR(0x0063C690)},   // D3DERR_MATERIAL_SETDATA_FAILED
    {0x887602e7, RE_ADDR(0x0063C66C)},   // D3DERR_MATERIAL_GETDATA_FAILED
    {0x887602e8, RE_ADDR(0x0063C654)},   // D3DERR_INVALIDPALETTE
    {0x887602e9, RE_ADDR(0x0063C630)},   // D3DERR_ZBUFF_NEEDS_SYSTEMMEMORY
    {0x887602ea, RE_ADDR(0x0063C60C)},   // D3DERR_ZBUFF_NEEDS_VIDEOMEMORY
    {0x887602eb, RE_ADDR(0x0063C5F0)},   // D3DERR_SURFACENOTINVIDMEM
    {0x887602ee, RE_ADDR(0x0063C5D4)},   // D3DERR_LIGHT_SET_FAILED
    {0x887602ef, RE_ADDR(0x0063C5B8)},   // D3DERR_LIGHTHASVIEWPORT
    {0x887602f0, RE_ADDR(0x0063C598)},   // D3DERR_LIGHTNOTINTHISVIEWPORT
    {0x887602f8, RE_ADDR(0x0063C580)},   // D3DERR_SCENE_IN_SCENE
    {0x887602f9, RE_ADDR(0x0063C564)},   // D3DERR_SCENE_NOT_IN_SCENE
    {0x887602fa, RE_ADDR(0x0063C548)},   // D3DERR_SCENE_BEGIN_FAILED
    {0x887602fb, RE_ADDR(0x0063C52C)},   // D3DERR_SCENE_END_FAILED
    {0x88760302, RE_ADDR(0x0063C518)},   // D3DERR_INBEGIN
    {0x88760303, RE_ADDR(0x0063C504)},   // D3DERR_NOTINBEGIN
    {0x88760304, RE_ADDR(0x0063C4EC)},   // D3DERR_NOVIEWPORTS
    {0x88760305, RE_ADDR(0x0063C4D0)},   // D3DERR_VIEWPORTDATANOTSET
    {0x88760306, RE_ADDR(0x0063C4B0)},   // D3DERR_VIEWPORTHASNODEVICE
    {0x88760307, RE_ADDR(0x0063C494)},   // D3DERR_NOCURRENTVIEWPORT
    {0x88760800, RE_ADDR(0x0063C474)},   // D3DERR_INVALIDVERTEXFORMAT
    {0x88760802, RE_ADDR(0x0063C458)},   // D3DERR_COLORKEYATTACHED
    {0x8876080c, RE_ADDR(0x0063C438)},   // D3DERR_VERTEXBUFFEROPTIMIZED
    {0x8876080d, RE_ADDR(0x0063C41C)},   // D3DERR_VBUF_CREATE_FAILED
    {0x8876080e, RE_ADDR(0x0063C400)},   // D3DERR_VERTEXBUFFERLOCKED
    {0x88760816, RE_ADDR(0x0063C3E4)},   // D3DERR_ZBUFFER_NOTPRESENT
    {0x88760817, RE_ADDR(0x0063C3C0)},   // D3DERR_STENCILBUFFER_NOTPRESENT
    {0x88760818, RE_ADDR(0x0063C3A4)},   // D3DERR_WRONGTEXTUREFORMAT
    {0x88760819, RE_ADDR(0x0063C380)},   // D3DERR_UNSUPPORTEDCOLOROPERATION
    {0x8876081a, RE_ADDR(0x0063C360)},   // D3DERR_UNSUPPORTEDCOLORARG
    {0x8876081b, RE_ADDR(0x0063C33C)},   // D3DERR_UNSUPPORTEDALPHAOPERATION
    {0x8876081c, RE_ADDR(0x0063C31C)},   // D3DERR_UNSUPPORTEDALPHAARG
    {0x8876081d, RE_ADDR(0x0063C300)},   // D3DERR_TOOMANYOPERATIONS
    {0x8876081e, RE_ADDR(0x0063C2DC)},   // D3DERR_CONFLICTINGTEXTUREFILTER
    {0x8876081f, RE_ADDR(0x0063C2BC)},   // D3DERR_UNSUPPORTEDFACTORVALUE
    {0x88760821, RE_ADDR(0x0063C29C)},   // D3DERR_CONFLICTINGRENDERSTATE
    {0x88760822, RE_ADDR(0x0063C278)},   // D3DERR_UNSUPPORTEDTEXTUREFILTER
    {0x88760823, RE_ADDR(0x0063C25C)},   // D3DERR_TOOMANYPRIMITIVES
    {0x88760824, RE_ADDR(0x0063C244)},   // D3DERR_INVALIDMATRIX
    {0x88760825, RE_ADDR(0x0063C228)},   // D3DERR_TOOMANYVERTICES
    {0x88760826, RE_ADDR(0x0063C204)},   // D3DERR_CONFLICTINGTEXTUREPALETTE
};

// 00577af0: log "Error while <what> : <name>" with the DDERR/D3DERR name (or "unknown 0x%08x").
void __fastcall d3d_ReportError(const char* what, HRESULT_ hr)
{
    char buf[0x28];   // 0x28-byte local in the original
    const char* name = NULL;
    for (u32 i = 0; i < sizeof(g_hrNames) / sizeof(g_hrNames[0]); i++) {
        if (g_hrNames[i].hr == (u32)hr) {
            name = (const char*)g_hrNames[i].name;
            break;
        }
    }
    if (!name) {
        sprintf(buf, (const char*)RE_ADDR(0x0063C1F4) /* "unknown 0x%08x" */, (u32)hr);
        name = buf;
    }
    gsys_LogPrintf((const char*)RE_ADDR(0x0063C1DC) /* "Error while %s : %s\n" */, what, name);
}
RE_HOOK(0x00577AF0, d3d_ReportError);

// 005789b0 (thiscall, ret 8): world and view = identity, projection = a perspective-like matrix from zNear/zFar
// (m33 = far/(far-near), m34 = 1, m43 = 0, m44 = zNear). Returns 1 if zFar <= zNear (nothing set), else the
// HRESULT of the failing / last SetTransform.
HRESULT_ __thiscall d3d_SetIdentityTransforms(IDirect3DDevice3* dev, f32 zNear, f32 zFar)
{
    D3DMATRIX_ proj, world, view;
    f32* p = (f32*)&proj;
    f32* w = (f32*)&world;
    f32* v = (f32*)&view;
    for (int i = 0; i < 16; i++)
        p[i] = w[i] = v[i] = 0.0f;
    p[0] = p[5] = p[10] = p[15] = 1.0f;
    w[0] = w[5] = w[10] = w[15] = 1.0f;
    v[0] = v[5] = v[10] = v[15] = 1.0f;
    if (!(zFar > zNear))
        return 1;
    HRESULT_ hr = dev->lpVtbl->SetTransform(dev, 1, &world);
    if (hr)
        return hr;
    hr = dev->lpVtbl->SetTransform(dev, 2, &view);
    if (hr)
        return hr;
    p[11] = 1.0f;
    p[15] = zNear;
    p[10] = zNear / (zFar - zNear) + 1.0f;
    return dev->lpVtbl->SetTransform(dev, 3, &proj);
}
RE_HOOK(0x005789B0, d3d_SetIdentityTransforms);

// ---------------------------------------------------------------------------------------------------------
// Device enumeration. The list is the VideoDeviceList at 006df628 (gsys/gsys.h) plus 4 GUIDs at +0x420.

#define g_enumIndex   RE_GLOBAL(0x006d26e8, u8)         // running index of the enumerated D3D devices
#define g_enumDDCaps  RE_GLOBAL(0x006d1518, DDCAPS*)    // caps of the device being enumerated (a stack local!)
#define g_enumModes   RE_GLOBAL(0x006d15a0, u8*)       // mode record array of the device being enumerated
#define g_modeStore   RE_ARRAY(0x006d15a8, u8)          // [4][0xc0] mode records: u16 w, u16 h, u8 bpp, u8 pad

enum { ENUM_MAX_MODES = 0x20, ENUM_MAX_DEVICES = 4 };

// 0057bb50: EnumDisplayModes callback. ctx = u8 mode count of the current device. Keeps 15+ bit RGB modes whose
// frame buffers (double buffered) plus a 16-bit z-buffer fit in the device's total video memory.
s32 __stdcall d3d_EnumModesCallback(DDSURFACEDESC2* desc, u8* count)
{
    if (*count == ENUM_MAX_MODES)
        return 0;
    const u32* pf = (const u32*)((u8*)desc + 0x48);   // pf[1] = flags, pf[3] = bit count
    if ((pf[1] & 0x40 /* DDPF_RGB */) && pf[3] >= 0xf) {
        u32 pixels = desc->dwHeight * desc->dwWidth;
        u32 bytes = (((pf[3] + 7) & 0xfff8) * pixels) * 2 >> 3;
        u32 need = bytes + pixels * 2;
        if (!(need > *(u32*)((u8*)g_enumDDCaps + 0x3c /* dwVidMemTotal */))) {
            u8* e = g_enumModes + *count * 6;
            *(u16*)(e + 0) = (u16)desc->dwWidth;
            *(u16*)(e + 2) = (u16)desc->dwHeight;
            e[4] = (u8)pf[3];
            (*count)++;
        }
    }
    return 1;
}
RE_HOOK(0x0057BB50, d3d_EnumModesCallback);

// 0057b8e0: DirectDrawEnumerateEx callback (ret 0x14). Skips monitor-bound devices, needs a 3D-capable driver
// with at least one usable mode, and appends name, GUID and mode list to the VideoDeviceList. Stops at 4.
s32 __stdcall d3d_EnumDeviceCallback(GUID_* guid, char* description, char* name, void* ctx, void* hMonitor)
{
    (void)name;
    VideoDeviceList* list = ctx;
    if (hMonitor)
        return 1;
    u8 count = list->count;
    if (count == ENUM_MAX_DEVICES || g_enumIndex == ENUM_MAX_DEVICES)
        return 0;
    IDirectDraw* dd = NULL;
    IDirectDraw4* dd4 = NULL;
    DDSURFACEDESC2 desc;       // E+0x0c
    DDCAPS halCaps, helCaps;   // E+0x88, E+0x204
    DDDEVICEIDENTIFIER ident;  // E+0x380

    list->modes[count] = g_modeStore + g_enumIndex * 0xc0;
    g_enumModes = list->modes[list->count];
    if (DirectDrawCreate_(guid, &dd, NULL))
        return 1;
    HRESULT_ hr = dd->lpVtbl->QueryInterface(dd, IID_IDirectDraw4_, (void**)&dd4);
    if (hr == 0) {
        list->numModes[list->count] = 0;   // mode count of this device
        halCaps.dwSize = 0x17c;
        helCaps.dwSize = 0x17c;
        if (dd4->lpVtbl->GetCaps(dd4, &halCaps, &helCaps) == 0) {
            g_enumDDCaps = &halCaps;
            if (halCaps.dwCaps & 1 /* DDCAPS_3D */) {
                memset(&desc, 0, sizeof(desc));
                desc.dwSize = 0x7c;
                desc.dwFlags = 0x1021;
                desc.ddsCaps.dwCaps = 0x6218;
                desc.dwBackBufferCount = 1;
                *(u32*)((u8*)&desc + 0x4c) = 0x2000;
                *(u32*)((u8*)&desc + 0x54) = 0x10;
                u8* modeCount = &list->numModes[list->count];
                if (dd4->lpVtbl->EnumDisplayModes(dd4, 0, &desc, modeCount, (DDEnumModesCallback2)d3d_EnumModesCallback) == 0) {
                    int ok = 1;
                    if (*modeCount == 0) {
                        desc.dwFlags = 0x21;
                        ok = dd4->lpVtbl->EnumDisplayModes(dd4, 0, &desc, modeCount,
                                                          (DDEnumModesCallback2)d3d_EnumModesCallback) == 0 &&
                             list->numModes[list->count] != 0;
                    }
                    if (ok) {
                        u8 c = list->count;
                        strncpy((char*)&list->devices[c], description, 0xff);
                        ((char*)&list->devices[c])[0xff] = 0;
                        list->driverType[list->count] = 2;   // driver type: D3D
                        if (dd4->lpVtbl->GetDeviceIdentifier(dd4, &ident, 0) == 0) {
                            c = list->count;
                            memcpy(list->guids[c], &ident.guidDeviceIdentifier, 0x10);
                            list->ddrawDevice[list->count] = g_enumIndex;
                            list->count++;
                            g_enumIndex++;
                        }
                    }
                }
            }
        }
        dd4->lpVtbl->Release(dd4);
    }
    dd->lpVtbl->Release(dd);
    return 1;
}
RE_HOOK(0x0057B8E0, d3d_EnumDeviceCallback);

// 0057b8c0: fill the VideoDeviceList with the 3D-capable DirectDraw devices.
void __fastcall d3d_EnumerateDevices(void* list)
{
    g_enumIndex = 0;
    DirectDrawEnumerateExA_(d3d_EnumDeviceCallback, list, 4 /* DDENUM_ATTACHEDSECONDARYDEVICES */);
}
RE_HOOK(0x0057B8C0, d3d_EnumerateDevices);

// ---------------------------------------------------------------------------------------------------------

// 0057bbf0 (fastcall width, height; stack bpp, borderTop, borderBottom, vsync; ret 0x10): set the display mode and
// build the Direct3D objects: primary + back buffer, a temporary device to read the caps (z-buffer-less HSR
// check), z-buffer (deepest enumerated format) attached to the back buffer, the real device, viewport, and the
// blend / alpha-test capability flags. Returns 1 on success (also when the mode is unchanged), 0 on failure
// after logging.
u8 __fastcall d3d_SetMode(s16 width, s16 height, u32 bpp, s16 borderTop, s16 borderBottom, u32 vsync)
{
    DDSURFACEDESC2 desc;
    DDSCAPS2 caps;
    HRESULT_ hr;

    g_d3d.borderTop = borderTop;
    g_d3d.borderBottom = borderBottom;
    g_d3d.height = height;
    g_d3d.flags = (vsync & 1) << 1;
    int resized = menuScale_Pick(width, (s32)height + borderTop + borderBottom);   // 0 without RE_ENHANCEMENTS
    if (!resized && width == g_d3d.width && (s32)height + borderTop + borderBottom == g_d3d.modeHeight &&
        (u16)g_d3d.bpp == (u16)bpp)
        return 1;
    if (g_d3d.width != -1)
        d3d_ReleaseDevice();

    g_d3d.modeHeight = (s16)(height + borderTop + borderBottom);
    g_d3d.bpp = (u8)bpp;
    g_d3d.width = width;
    // WINDOWED: no display-mode change in a window.
    if (!windowed_Enabled()) {
        hr = g_ddraw.dd4->lpVtbl->SetDisplayMode(g_ddraw.dd4, menuScale_Width(), menuScale_Height(), bpp & 0xff, 0, 0);
        if (hr) {
            d3d_ReportError((const char*)RE_ADDR(0x0063D544), hr);
            goto fail;
        }
    }

    memset(&desc, 0, sizeof(desc));
    desc.dwSize = 0x7c;
    desc.dwFlags = 0x21;                // CAPS | BACKBUFFERCOUNT
    desc.ddsCaps.dwCaps = 0x6218;       // PRIMARY | FLIP | COMPLEX | 3DDEVICE | VIDEOMEMORY
    desc.dwBackBufferCount = 1;
    // WINDOWED: an offscreen flip chain of the mode size stands in for the primary flip chain; the back buffer
    // below is fetched from it with the same GetAttachedSurface.
    if (windowed_Enabled())
        hr = windowed_CreateSurfaces(g_ddraw.dd4, (u32)menuScale_Width(), (u32)menuScale_Height(), bpp & 0xff,
                                     &g_d3d.primary);
    else
        hr = g_ddraw.dd4->lpVtbl->CreateSurface(g_ddraw.dd4, &desc, &g_d3d.primary, NULL);
    if (hr) {
        d3d_ReportError((const char*)RE_ADDR(0x0063D558), hr);
        g_ddraw.dd4->lpVtbl->RestoreDisplayMode(g_ddraw.dd4);
        goto fail;
    }
    hr = g_ddraw.dd4->lpVtbl->QueryInterface((IDirectDraw4*)g_ddraw.dd4, IID_IDirect3D3_, (void**)&g_d3d.d3d);
    if (hr) {
        d3d_ReportError((const char*)RE_ADDR(0x0063D56C), hr);
        g_d3d.primary->lpVtbl->Release(g_d3d.primary);
        g_ddraw.dd4->lpVtbl->RestoreDisplayMode(g_ddraw.dd4);
        goto fail;
    }
    memset(&caps, 0, sizeof(caps));
    caps.dwCaps = 0x2004;               // BACKBUFFER | 3DDEVICE
    hr = g_d3d.primary->lpVtbl->GetAttachedSurface(g_d3d.primary, &caps, &g_d3d.backBuffer);
    if (hr) {
        d3d_ReportError((const char*)RE_ADDR(0x0063D580), hr);
        goto fail_d3d;
    }

    // Temporary device on the primary surface: read the caps to learn whether z-less HSR is offered.
    g_d3d.useZBuffer = 1;
    hr = g_d3d.d3d->lpVtbl->CreateDevice(g_d3d.d3d, IID_IDirect3DHALDevice_, g_d3d.primary, &g_d3d.device, NULL);
    if (hr == 0) {
        g_d3d.hal_caps.dwSize = 0xfc;
        g_d3d.hel_caps.dwSize = 0xfc;
        hr = g_d3d.device->lpVtbl->GetCaps(g_d3d.device, &g_d3d.hal_caps, &g_d3d.hel_caps);
        if (hr == 0) {
            g_d3d.useZBuffer = !((g_d3d.hal_caps.dpcTriCaps.dwRasterCaps >> 15) & 1);   // ZBUFFERLESSHSR
            g_d3d.device->lpVtbl->Release((IDirect3DDevice3*)g_d3d.device);
        } else {
            d3d_ReportError((const char*)RE_ADDR(0x0063D6C8), hr);
            g_d3d.device->lpVtbl->Release((IDirect3DDevice3*)g_d3d.device);
        }
    } else {
        d3d_ReportError((const char*)RE_ADDR(0x0063D6A8), hr);
    }

    if (g_d3d.useZBuffer) {
        DDDEVICEIDENTIFIER* id = &g_ddraw.ident;
        if (id->dwVendorId == 0x10de && (id->dwDeviceId == 0x20 || id->dwDeviceId == 0x28 || id->dwDeviceId == 0x2c))
            g_d3d.flags |= 0x80;   // NVIDIA TNT family: z-buffer format quirk
        g_d3d.zBufferDepth = 0;
        hr = g_d3d.d3d->lpVtbl->EnumZBufferFormats(g_d3d.d3d, IID_IDirect3DHALDevice_, d3d_EnumZBufferCallback,
                                                   (u8*)&desc + 0x48);
        if (hr) {
            d3d_ReportError((const char*)RE_ADDR(0x0063D658), hr);
            goto fail_d3d;
        }
        if (g_d3d.zBufferDepth == 0)
            goto fail_d3d;
        // desc keeps its stale dwBackBufferCount (1) and the pixel format filled in by the callback
        desc.dwHeight = (u32)menuScale_Height();
        desc.dwWidth = (u32)menuScale_Width();
        desc.dwSize = 0x7c;
        desc.dwFlags = 0x1007;          // CAPS | HEIGHT | WIDTH | PIXELFORMAT
        desc.ddsCaps.dwCaps = 0x26000;  // ZBUFFER | VIDEOMEMORY | 3DDEVICE
        hr = g_ddraw.dd4->lpVtbl->CreateSurface(g_ddraw.dd4, &desc, &g_d3d.zBuffer, NULL);
        if (hr) {
            d3d_ReportError((const char*)RE_ADDR(0x0063D678), hr);
            goto fail_d3d;
        }
        hr = g_d3d.backBuffer->lpVtbl->AddAttachedSurface(g_d3d.backBuffer, g_d3d.zBuffer);
        if (hr) {
            d3d_ReportError((const char*)RE_ADDR(0x0063D694), hr);
            g_d3d.zBuffer->lpVtbl->Release(g_d3d.zBuffer);
            g_d3d.d3d->lpVtbl->Release((IDirect3D3*)g_d3d.d3d);
            g_d3d.primary->lpVtbl->Release(g_d3d.primary);
            g_ddraw.dd4->lpVtbl->RestoreDisplayMode(g_ddraw.dd4);
            goto fail;
        }
    } else {
        gsys_LogLine((const char*)RE_ADDR(0x0063D61C));   // "Note: Device supports z-buffer less hidden surface removal."
        g_d3d.zBuffer = NULL;
    }

    hr = g_d3d.d3d->lpVtbl->CreateDevice(g_d3d.d3d, IID_IDirect3DHALDevice_, g_d3d.backBuffer, &g_d3d.device, NULL);
    if (hr) {
        d3d_ReportError((const char*)RE_ADDR(0x0063D59C), hr);
        goto fail_d3d;
    }
    g_d3d.hal_caps.dwSize = 0xfc;
    g_d3d.hel_caps.dwSize = 0xfc;
    hr = g_d3d.device->lpVtbl->GetCaps(g_d3d.device, &g_d3d.hal_caps, &g_d3d.hel_caps);
    if (hr) {
        d3d_ReportError((const char*)RE_ADDR(0x0063D5AC), hr);
        goto fail_d3d;
    }
    hr = g_d3d.d3d->lpVtbl->CreateViewport(g_d3d.d3d, &g_d3d.viewport, NULL);
    if (hr) {
        d3d_ReportError((const char*)RE_ADDR(0x0063D5D0), hr);
        goto fail_d3d;
    }
    hr = g_d3d.device->lpVtbl->AddViewport(g_d3d.device, g_d3d.viewport);
    if (hr) {
        d3d_ReportError((const char*)RE_ADDR(0x0063D5E4), hr);
        goto fail_d3d;
    }
    hr = g_d3d.device->lpVtbl->SetCurrentViewport(g_d3d.device, g_d3d.viewport);
    if (hr) {
        d3d_ReportError((const char*)RE_ADDR(0x0063D600), hr);
        goto fail_d3d;
    }

    // Blend capabilities: normal alpha, or alpha with swapped factors (invertAlpha), or only the
    // "both" factors (invertAlpha + noAdditive).
    {
        u32 src = g_d3d.hal_caps.dpcTriCaps.dwSrcBlendCaps;
        u32 dst = g_d3d.hal_caps.dpcTriCaps.dwDestBlendCaps;
        g_d3d.noAdditive = 0;
        g_d3d.invertAlpha = 0;
        if ((src & 0x10) && (dst & 0x20)) {
            // SRCALPHA / INVSRCALPHA
        } else if ((src & 0x20) && (dst & 0x10)) {
            g_d3d.invertAlpha = 1;
        } else if (src & 0x1800) {
            g_d3d.invertAlpha = 1;
            g_d3d.noAdditive = 1;
        }
        u32 cmp = g_d3d.hal_caps.dpcTriCaps.dwAlphaCmpCaps;
        g_d3d.vertexFog = 1;
        g_d3d.useAlphaTest = !(cmp == 0x80 || cmp == 1 || cmp == 0);
    }
    return 1;

fail_d3d:
    g_d3d.d3d->lpVtbl->Release((IDirect3D3*)g_d3d.d3d);
    g_d3d.primary->lpVtbl->Release(g_d3d.primary);
    g_ddraw.dd4->lpVtbl->RestoreDisplayMode(g_ddraw.dd4);
fail:
    gsys_LogLine((const char*)RE_ADDR(0x0063D510));
    return 0;
}
RE_HOOK(0x0057BBF0, d3d_SetMode);

// 005813d0: DirectDrawEnumerateEx callback of ddraw_Init (ret 0x14). Counts the 3D-capable, non-monitor devices in
// g_ddEnumCounter until it reaches the wanted index (*ctx), then stores that device's GUID (or "primary": no GUID) in
// g_ddraw and stops the enumeration (returns 0).
#define g_ddEnumCounter RE_GLOBAL(0x006d2700, u8)
s32 __stdcall ddraw_EnumCallback(GUID_* guid, char* desc, char* name, u8* ctx, void* hMonitor)
{
    (void)desc;
    (void)name;
    if (hMonitor)
        return 1;
    IDirectDraw* dd = NULL;
    IDirectDraw4* dd4 = NULL;
    DDCAPS halCaps, helCaps;
    u32 caps3d = 0;
    if (DirectDrawCreate_(guid, &dd, NULL) == 0) {
        if (dd->lpVtbl->QueryInterface(dd, IID_IDirectDraw4_, (void**)&dd4) == 0) {
            halCaps.dwSize = 0x17c;
            helCaps.dwSize = 0x17c;
            caps3d = dd4->lpVtbl->GetCaps(dd4, &halCaps, &helCaps) == 0 ? halCaps.dwCaps : 0;
            dd4->lpVtbl->Release(dd4);
        }
        dd->lpVtbl->Release(dd);
    }
    if (!(caps3d & 1 /* DDCAPS_3D */))
        return 1;
    if (g_ddEnumCounter != *ctx) {
        g_ddEnumCounter++;
        return 1;
    }
    if (guid) {
        g_ddraw.deviceGuid = *guid;
        g_ddraw.useGuid = 1;
    } else {
        g_ddraw.useGuid = 0;
    }
    return 0;
}
RE_HOOK(0x005813D0, ddraw_EnumCallback);

// 005812c0 (ecx driver, stack: device index; ret 4): create the DirectDraw objects. Driver 0 (Glide) has none. Driver 1
// walks the enumeration to the wanted 3D device, creates DirectDraw on it, queries IDirectDraw4, reads the identifier
// and caps and sets exclusive full-screen cooperation (0xc11). Returns 0 on any failure, with the objects released.
u8 __fastcall ddraw_Init(u8 driver, u32 unused, u32 device)
{
    (void)unused;
    if (driver == 0) {
        g_ddraw.dd = NULL;
        g_ddraw.unk_004 = NULL;
        g_ddraw.dd4 = NULL;
        return 1;
    }
#ifdef RE_MODERN_RENDERER
    if (driver == HAL_DRIVER_MODERN) {   // needs only the window
        g_ddraw.dd = NULL;
        g_ddraw.unk_004 = NULL;
        g_ddraw.dd4 = NULL;
        if (windowed_Enabled())
            windowed_Setup(g_hMainWnd);
        return 1;
    }
#endif
    if (driver != 1)
        return 0;
    g_ddEnumCounter = 0;
    if (DirectDrawEnumerateExA_((void*)RE_CODE(0x005813D0), &device, 4 /* DDENUM_ATTACHEDSECONDARYDEVICES */))
        return 0;
    if (DirectDrawCreate_(g_ddraw.useGuid ? &g_ddraw.deviceGuid : NULL, &g_ddraw.dd, NULL))
        return 0;
    g_ddraw.unk_004 = NULL;
    if (g_ddraw.dd->lpVtbl->QueryInterface(g_ddraw.dd, IID_IDirectDraw4_, (void**)&g_ddraw.dd4) == 0) {
        if (g_ddraw.dd4->lpVtbl->GetDeviceIdentifier(g_ddraw.dd4, &g_ddraw.ident, 0) == 0) {
            g_ddraw.driverCaps.dwSize = 0x17c;
            g_ddraw.helCaps.dwSize = 0x17c;
            // WINDOWED: DDSCL_NORMAL on a normal window instead of exclusive full screen (0xc11).
            u32 coop = windowed_Enabled() ? windowed_Setup(g_hMainWnd) : 0xc11;
            if (g_ddraw.dd->lpVtbl->GetCaps(g_ddraw.dd, &g_ddraw.driverCaps, &g_ddraw.helCaps) == 0 &&
                g_ddraw.dd4->lpVtbl->SetCooperativeLevel(g_ddraw.dd4, g_hMainWnd, coop) == 0)
                return 1;
        }
        g_ddraw.dd4->lpVtbl->Release(g_ddraw.dd4);
    }
    g_ddraw.dd->lpVtbl->Release(g_ddraw.dd);
    return 0;
}
RE_HOOK(0x005812C0, ddraw_Init);

// 005814e0: release IDirectDraw4, the unused second interface and IDirectDraw (each if present).
void ddraw_Shutdown(void)
{
    // WINDOWED: release the desktop primary and its clipper while IDirectDraw4 is still alive.
    if (windowed_Enabled())
        windowed_Shutdown();
    if (g_ddraw.dd4)
        g_ddraw.dd4->lpVtbl->Release(g_ddraw.dd4);
    if (g_ddraw.unk_004)
        g_ddraw.unk_004->lpVtbl->Release(g_ddraw.unk_004);
    if (g_ddraw.dd)
        g_ddraw.dd->lpVtbl->Release(g_ddraw.dd);
}
RE_HOOK(0x005814E0, ddraw_Shutdown);
