// Fett/source/O_scroll.c (assert path): the SCROLL class (0xb30 byte objects): Create and Destroy.
// Class data: +0x9cc..0x9d8 = 5 (four ints), +0x9dc.. a database handle at +0x9e0, +0xafc/+0xb00 = 255,
// +0xb18 GUI window handle, +0x1e0 = 0xff000000, +0x1e4 = -1.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose, (void *db));

// 004f3b98
s32 __cdecl FettScroll_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0xb30, 0x00610CEC, 0xb4);
    if (r != 0)
        return r;
    FIELD(*out, 0x9d8) = 5;
    FIELD(*out, 0x9d4) = 5;
    FIELD(*out, 0x9d0) = 5;
    FIELD(*out, 0x9cc) = 5;
    FIELD(*out, 0xb00) = 0xff;
    FIELD(*out, 0xafc) = 0xff;
    FIELD(*out, 0x1e0) = (s32)0xff000000;
    FIELD(*out, 0x1e4) = -1;
    return 0;
}
RE_HOOK(0x004F3B98, FettScroll_Create);

// 004f3c65: closes the database and the GUI window if present.
void __cdecl FettScroll_Destroy(FettObject **obj)
{
    FettObject *o = *obj;
    if (obj == 0) {
        Insane_ErrorPrintf(STR(0x00610D44), STR(0x00610D18), 0xcf);
    } else if (o == 0) {
        Insane_ErrorPrintf(STR(0x00610D90), STR(0x00610D64), 0xd0);
    } else {
        if (FIELD(o, 0x9e0) != 0)
            dbs_DatabaseClose((void *)FIELD(o, 0x9e0));
        if (FIELD(o, 0xb18) != 0)
            g_fettGui->WinDestroy((void **)((u8 *)o + 0xb18));
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(0x00610DB0), 0xd5);
        *obj = 0;
    }
}
RE_HOOK(0x004F3C65, FettScroll_Destroy);
