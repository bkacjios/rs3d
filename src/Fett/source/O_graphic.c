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

// 004ff501: 2 skipped lines, then "%d %d %d %d" (+0x1e8..0x1f4), (+0xb18..0xb24), "%d %d" (+0xb28, +0xb2c),
// "%d %ld" (+0xb30, +0xb34), "%d %d %d %d" (+0xb08..0xb14), 2 skipped lines and the two record references
// (+0x200, +0x2c8). The reads go to a local 80 byte line buffer.
s32 __cdecl FettGraphic_ReadScript(void *file, FettObject *obj)
{
    char line[80];
    g_fettFile->Gets(file, line, 0x4f);
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d %d %d", FPTR(obj, 0x1e8), FPTR(obj, 0x1ec), FPTR(obj, 0x1f0), FPTR(obj, 0x1f4));
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d %d %d", FPTR(obj, 0xb18), FPTR(obj, 0xb1c), FPTR(obj, 0xb20), FPTR(obj, 0xb24));
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d", FPTR(obj, 0xb28), FPTR(obj, 0xb2c));
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %ld", FPTR(obj, 0xb30), FPTR(obj, 0xb34));
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d %d %d", FPTR(obj, 0xb08), FPTR(obj, 0xb0c), FPTR(obj, 0xb10), FPTR(obj, 0xb14));
    g_fettFile->Gets(file, line, 0x4f);
    g_fettFile->Gets(file, line, 0x4f);
    g_fettFile->Gets(file, line, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x200), FettSkipTokens(line, 0));
    g_fettFile->Gets(file, line, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x2c8), FettSkipTokens(line, 0));
    return 0;
}
RE_HOOK(0x004FF501, FettGraphic_ReadScript);

// 004ff71b
s32 __cdecl FettGraphic_WriteScript(void *file, FettObject *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(0x00619328));
    g_fettFile->Printf(file, "%sGRAPHIC\n", pad);
    g_fettFile->Printf(file, "%s\t%d %d %d %d\n", pad, FIELD(obj, 0x1e8), FIELD(obj, 0x1ec), FIELD(obj, 0x1f0),
                       FIELD(obj, 0x1f4));
    g_fettFile->Printf(file, "%s\t%d %d %d %d\n", pad, FIELD(obj, 0xb18), FIELD(obj, 0xb1c), FIELD(obj, 0xb20),
                       FIELD(obj, 0xb24));
    g_fettFile->Printf(file, "%s\t%d %d\n", pad, FIELD(obj, 0xb28), FIELD(obj, 0xb2c));
    g_fettFile->Printf(file, "%s\t%d %ld\n", pad, FIELD(obj, 0xb30), FIELD(obj, 0xb34));
    g_fettFile->Printf(file, "%s\t%d %d %d %d\n", pad, FIELD(obj, 0xb08), FIELD(obj, 0xb0c), FIELD(obj, 0xb10),
                       FIELD(obj, 0xb14));
    g_fettFile->Printf(file, "\n");
    g_fettFile->Printf(file, "\n");
    g_fettFile->Printf(file, "%s\t%s\n", pad, FCHARS(obj, 0x200));
    g_fettFile->Printf(file, "%s\t%s\n", pad, FCHARS(obj, 0x2c8));
    return 0;
}
RE_HOOK(0x004FF71B, FettGraphic_WriteScript);
