// Fett/source/O_anim.c (assert path): the ANIM class (0x41c byte objects): Create and Destroy.
// Class data: +0x3f0 = 12, +0x3fc a service handle (ANIM player), +0x40c and +0x410 = 512000.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x004F39CC, void, __cdecl, FettAnim_Fn4f39cc, (void));
#define g_fettAnimSvc RE_GLOBAL(0x00708610, void **)   // slot 5 (+0x14) releases a handle

// 004f2cf8
s32 __cdecl FettAnim_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0x41c, RE_ADDR(0x0060EEEC), 0xb0);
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
        Insane_ErrorPrintf(STR(RE_ADDR(0x0060EF3C)), STR(RE_ADDR(0x0060EF14)), 0xd7);
    } else if (o == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x0060EF84)), STR(RE_ADDR(0x0060EF5C)), 0xd8);
    } else {
        if (FIELD(o, 0x3fc) != 0)
            ((void(__cdecl *)(void *))g_fettAnimSvc[0x14 / 4])((u8 *)o + 0x3fc);
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(RE_ADDR(0x0060EFA4)), 0xe2);
        *obj = 0;
    }
}
RE_HOOK(0x004F2D80, FettAnim_Destroy);

#define g_animScriptLine RE_ARRAY(0x00669B08, char)

// 004f2e21: "%lx %d %d" (+0x3f8, +0x3f0, +0x3f4), "%ld %ld %d %d %d" (+0x40c, +0x410, +0x400, +0x404, +0x408),
// two skipped lines, then the two record references (+0x1e0, +0x2a8) which are copied to +0x2e8 / +0x3b0.
s32 __cdecl FettAnim_ReadScript(void *file, FettObject *obj)
{
    g_fettFile->Gets(file, g_animScriptLine, 0xc7);
    g_fettFile->Gets(file, g_animScriptLine, 0xc7);
    Crt_Sscanf(g_animScriptLine, "%lx %d %d", FPTR(obj, 0x3f8), FPTR(obj, 0x3f0), FPTR(obj, 0x3f4));
    g_fettFile->Gets(file, g_animScriptLine, 0x4f);
    Crt_Sscanf(g_animScriptLine, "%ld %ld %d %d %d", FPTR(obj, 0x40c), FPTR(obj, 0x410), FPTR(obj, 0x400),
               FPTR(obj, 0x404), FPTR(obj, 0x408));
    g_fettFile->Gets(file, g_animScriptLine, 0x4f);
    g_fettFile->Gets(file, g_animScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x1e0), FettSkipTokens(g_animScriptLine, 0));
    g_fettFile->Gets(file, g_animScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x2a8), FettSkipTokens(g_animScriptLine, 0));
    Crt_Strcpy(FCHARS(obj, 0x2e8), FCHARS(obj, 0x1e0));
    Crt_Strcpy(FCHARS(obj, 0x3b0), FCHARS(obj, 0x2a8));
    return 0;
}
RE_HOOK(0x004F2E21, FettAnim_ReadScript);

// 004f2fab
s32 __cdecl FettAnim_WriteScript(void *file, FettObject *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x0060EFEC)));
    g_fettFile->Printf(file, "%sANIM\n", pad);
    g_fettFile->Printf(file, "%s   %lx %d %d\n", pad, FIELD(obj, 0x3f8), FIELD(obj, 0x3f0), FIELD(obj, 0x3f4));
    g_fettFile->Printf(file, "%s   %ld %ld %d %d %d\n", pad, FIELD(obj, 0x40c), FIELD(obj, 0x410), FIELD(obj, 0x400),
                       FIELD(obj, 0x404), FIELD(obj, 0x408));
    g_fettFile->Printf(file, "%s   \n", pad);
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x1e0));
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x2a8));
    return 0;
}
RE_HOOK(0x004F2FAB, FettAnim_WriteScript);
