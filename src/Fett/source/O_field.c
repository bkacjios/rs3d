// Fett/source/O_field.c (assert path): the FIELD class (0x1f4 byte objects): Create, Destroy and the
// script text reader/writer. Class data: +0x1e0 GUI window handle (edit control), +0x1e4 and +0x1e8
// ints (the 2nd and 3rd of the "%lx %d %d" line), +0x1ec the hex value.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

#define g_scriptLine RE_ARRAY(0x006701A0, char)

// 004fc0a8
s32 __cdecl FettField_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 500, RE_ADDR(0x006152B0), 0xaa);
    if (r != 0)
        return r;
    FIELD(*out, 0x1e4) = 0x14;
    return 0;
}
RE_HOOK(0x004FC0A8, FettField_Create);

// 004fc116: also destroys the edit window (GUI slot 7) if one was created.
void __cdecl FettField_Destroy(FettObject **obj)
{
    if (obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x00615300)), STR(RE_ADDR(0x006152D8)), 0xbf);
    } else if (*obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x00615348)), STR(RE_ADDR(0x00615320)), 0xc0);
    } else {
        if (FIELD(*obj, 0x1e0) != 0)
            g_fettGui->WinDestroy((void **)((u8 *)*obj + 0x1e0));
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(RE_ADDR(0x00615368)), 0xc4);
        *obj = 0;
    }
}
RE_HOOK(0x004FC116, FettField_Destroy);

// 004fc1b2: two lines skipped, then "%lx %d %d" (+0x1ec, +0x1e4, +0x1e8), two more lines skipped.
s32 __cdecl FettField_ReadScript(void *file, FettObject *obj)
{
    g_fettFile->Gets(file, g_scriptLine, 0xc7);
    g_fettFile->Gets(file, g_scriptLine, 0xc7);
    Crt_Sscanf(g_scriptLine, STR(RE_ADDR(0x00615390)), (s32 *)((u8 *)obj + 0x1ec), (s32 *)((u8 *)obj + 0x1e4),
               (s32 *)((u8 *)obj + 0x1e8));
    g_fettFile->Gets(file, g_scriptLine, 0x4f);
    g_fettFile->Gets(file, g_scriptLine, 0x4f);
    return 0;
}
RE_HOOK(0x004FC1B2, FettField_ReadScript);

// 004fc252
s32 __cdecl FettField_WriteScript(void *file, FettObject *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x0061539C)));
    g_fettFile->Printf(file, STR(RE_ADDR(0x006153A0)), pad);
    g_fettFile->Printf(file, STR(RE_ADDR(0x006153A8)), pad, FIELD(obj, 0x1ec), FIELD(obj, 0x1e4), FIELD(obj, 0x1e8));
    g_fettFile->Printf(file, STR(RE_ADDR(0x006153B8)), pad);
    g_fettFile->Printf(file, STR(RE_ADDR(0x006153C0)), pad);
    return 0;
}
RE_HOOK(0x004FC252, FettField_WriteScript);
