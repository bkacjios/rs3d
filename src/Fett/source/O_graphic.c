// Fett/source/O_graphic.c (assert path): the GRAPHIC class (0xb74 byte objects): Create and Destroy.
// Class data: +0x1e0 image handle (BITMAP service slot 1 frees it), +0xb20/+0xb24 = 255,
// +0xb34 = 1, +0xb48/+0xb4c = -1, +0xb5c = 1.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

#define g_fettImgSvc RE_GLOBAL(0x00708620, void **)

// 004ff3b6
s32 __cdecl FettGraphic_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0xb74, 0x00619214, 0xe1);
    if (r != 0)
        return r;
    FIELD(*out, 0xb34) = 1;
    FIELD(*out, 0xb48) = -1;
    FIELD(*out, 0xb4c) = -1;
    FIELD(*out, 0xb20) = 0xff;
    FIELD(*out, 0xb24) = 0xff;
    FIELD(*out, 0xb5c) = 1;
    return 0;
}
RE_HOOK(0x004FF3B6, FettGraphic_Create);

// 004ff465
void __cdecl FettGraphic_Destroy(FettObject **obj)
{
    FettObject *o = *obj;
    if (obj == 0) {
        Insane_ErrorPrintf(STR(0x00619264), STR(0x0061923C), 0xfd);
    } else if (o == 0) {
        Insane_ErrorPrintf(STR(0x006192AC), STR(0x00619284), 0xfe);
    } else {
        if (FIELD(o, 0x1e0) != 0)
            ((void(__cdecl *)(void *))g_fettImgSvc[1])((u8 *)o + 0x1e0);
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(0x006192CC), 0x102);
        *obj = 0;
    }
}
RE_HOOK(0x004FF465, FettGraphic_Destroy);
