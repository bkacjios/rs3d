// Direct3D 6 backend: display-list emitters for the per-material op sequences (0x0057c4e0..0x0057c6fb).
// They append 4-byte commands to the DL being built (see docs/hal.md) and return the new write pointer.
#include "re/hook.h"
#include "hal/hal.h"

RE_VAR(0x007ACE80, u8 *, g_halDLEnd);

HalDLBlock* hal_DLAllocBlock(void);   // hal.c

enum { DLOP_NEXT_BLOCK_ = 0xff, DLOP_DEPTH_ = 0x09, DLOP_MATERIAL_ = 0x0a, DLOP_BLEND_ = 0x0e, DLOP_TEXTURE_ = 0x0f,
       DLOP_TEXENV_ = 0x10 };

// Same as the DL emitters in hal_frame.c: move to a fresh block when 4 bytes do not fit.
static inline u8* Reserve4(u8* dl)
{
    if (g_halDLEnd < dl + 4) {
        *dl = DLOP_NEXT_BLOCK_;
        HalDLBlock* b = hal_DLAllocBlock();
        dl = b->data;
        g_halDLEnd = b->data + 0xfff;
    }
    return dl;
}

// 0057c4e0: DLOP_TEXTURE(mat), then DLOP_TEXENV: byte1 = 0 if flags & 2 else 1, byte2 = flags & 1.
u8* __fastcall d3d_EmitTextureOps(u8* dl, u16 mat, u8 flags)
{
    dl = Reserve4(dl);
    dl[0] = DLOP_TEXTURE_;
    ((HalDLHeader*)dl)->w2 = mat;
    dl += 4;
    dl = Reserve4(dl);
    dl[0] = DLOP_TEXENV_;
    dl[1] = (flags & 2) ? 0 : 1;
    dl[2] = flags & 1;
    return dl + 4;
}
RE_HOOK(0x0057C4E0, d3d_EmitTextureOps);

// 0057c590: opaque pass: DLOP_DEPTH (bytes: z test on unless objFlags bit 17, z write on unless bit 18),
// [DLOP_MATERIAL mat if flags & 4], DLOP_BLEND off.
u8* __fastcall d3d_EmitOpaqueOps(u8* dl, u32 objFlags, u16 mat, u8 flags)
{
    dl = Reserve4(dl);
    dl[0] = DLOP_DEPTH_;
    dl[1] = !((objFlags >> 17) & 1);
    dl[2] = !((objFlags >> 18) & 1);
    dl += 4;
    if (flags & 4) {
        dl = Reserve4(dl);
        dl[0] = DLOP_MATERIAL_;
        ((HalDLHeader*)dl)->w2 = mat;
        dl += 4;
    }
    dl = Reserve4(dl);
    dl[0] = DLOP_BLEND_;
    dl[1] = 0;
    return dl + 4;
}
RE_HOOK(0x0057C590, d3d_EmitOpaqueOps);

// 0057c650: transparent pass: like the opaque one but z test always on (byte1 = 0) and DLOP_BLEND on.
u8* __fastcall d3d_EmitTransOps(u8* dl, u32 objFlags, u16 mat, u8 flags)
{
    dl = Reserve4(dl);
    dl[0] = DLOP_DEPTH_;
    dl[1] = 0;
    dl[2] = !((objFlags >> 18) & 1);
    dl += 4;
    if (flags & 4) {
        dl = Reserve4(dl);
        dl[0] = DLOP_MATERIAL_;
        ((HalDLHeader*)dl)->w2 = mat;
        dl += 4;
    }
    dl = Reserve4(dl);
    dl[0] = DLOP_BLEND_;
    dl[1] = 1;
    return dl + 4;
}
RE_HOOK(0x0057C650, d3d_EmitTransOps);
