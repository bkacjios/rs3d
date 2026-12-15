// Fett/source/O_arrow.c (assert path): the ARROW class (0x1fc byte objects): Create, Destroy and the
// script text reader/writer. Class data: +0x1e0 flag (1), +0x1e4 a, +0x1e8 b (255), +0x1ec c (255),
// +0x1f0 d; the script line is "AROW" then "%ld %d %d" (d, flag, a) and "%d %d" (b, c).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

#define g_scriptLine RE_ARRAY(0x0066EDF8, char)

// 004faf18
s32 __cdecl FettArrow_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0x1fc, 0x0061506C, 0xaf);
    if (r != 0)
        return r;
    FettObject *o = *out;
    o->color = 0xffffffff;
    o->flags |= 1;
    FIELD(o, 0x1ec) = 0xff;
    FIELD(o, 0x1e8) = 0xff;
    FIELD(o, 0x1e0) = 1;
    return 0;
}
RE_HOOK(0x004FAF18, FettArrow_Create);

// 004fafbf
void __cdecl FettArrow_Destroy(FettObject **obj)
{
    if (obj == 0) {
        Insane_ErrorPrintf(STR(0x006150BC), STR(0x00615094), 0xca);
    } else if (*obj == 0) {
        Insane_ErrorPrintf(STR(0x00615104), STR(0x006150DC), 0xcb);
    } else {
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(0x00615124), 0xcd);
        *obj = 0;
    }
}
RE_HOOK(0x004FAFBF, FettArrow_Destroy);

// 004fb03a: two skipped lines, then "%ld %d %d" and "%d %d" lines.
s32 __cdecl FettArrow_ReadScript(void *file, FettObject *obj)
{
    g_fettFile->Gets(file, g_scriptLine, 0x4f);
    g_fettFile->Gets(file, g_scriptLine, 0xc7);
    Crt_Sscanf(g_scriptLine, STR(0x0061514C), (s32 *)((u8 *)obj + 0x1f0), (s32 *)((u8 *)obj + 0x1e0),
               (s32 *)((u8 *)obj + 0x1e4));
    g_fettFile->Gets(file, g_scriptLine, 0x4f);
    Crt_Sscanf(g_scriptLine, STR(0x00615158), (s32 *)((u8 *)obj + 0x1e8), (s32 *)((u8 *)obj + 0x1ec));
    g_fettFile->Gets(file, g_scriptLine, 0x4f);
    return 0;
}
RE_HOOK(0x004FB03A, FettArrow_ReadScript);

// 004fb0fd
s32 __cdecl FettArrow_WriteScript(void *file, FettObject *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(0x00615160));
    g_fettFile->Printf(file, STR(0x00615164), pad);
    g_fettFile->Printf(file, STR(0x0061516C), pad, FIELD(obj, 0x1f0), FIELD(obj, 0x1e0), FIELD(obj, 0x1e4));
    g_fettFile->Printf(file, STR(0x0061517C), pad, FIELD(obj, 0x1e8), FIELD(obj, 0x1ec));
    g_fettFile->Printf(file, STR(0x00615188), pad);
    return 0;
}
RE_HOOK(0x004FB0FD, FettArrow_WriteScript);
