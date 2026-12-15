// Fett/source/O_anim.c (assert path): the ANIM class (0x41c byte objects): Create and Destroy.
// Class data: +0x3f0 = 12, +0x3fc a service handle (ANIM player), +0x40c and +0x410 = 512000.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x004F39CC, void, __cdecl, FettAnim_Fn4f39cc, (void));
#define g_fettAnimSvc RE_GLOBAL(0x00708610, void **)   // slot 5 (+0x14) releases a handle

// 004f2cf8
s32 __cdecl FettAnim_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0x41c, 0x0060EEEC, 0xb0);
    if (r != 0)
        return r;
    FIELD(*out, 0x3f0) = 0xc;
    FIELD(*out, 0x410) = 0x7d000;
    FIELD(*out, 0x40c) = 0x7d000;
    return 0;
}
RE_HOOK(0x004F2CF8, FettAnim_Create);

// 004f2d80: stops the animation module first (the original reads *obj before testing obj).
void __cdecl FettAnim_Destroy(FettObject **obj)
{
    FettObject *o = *obj;
    FettAnim_Fn4f39cc();
    if (obj == 0) {
        Insane_ErrorPrintf(STR(0x0060EF3C), STR(0x0060EF14), 0xd7);
    } else if (o == 0) {
        Insane_ErrorPrintf(STR(0x0060EF84), STR(0x0060EF5C), 0xd8);
    } else {
        if (FIELD(o, 0x3fc) != 0)
            ((void(__cdecl *)(void *))g_fettAnimSvc[0x14 / 4])((u8 *)o + 0x3fc);
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(0x0060EFA4), 0xe2);
        *obj = 0;
    }
}
RE_HOOK(0x004F2D80, FettAnim_Destroy);
