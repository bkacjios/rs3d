// Fett/source/fett_values.c: GetValue / SetValue class slots of the Fett classes, read from the disassembly.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

// 004ff076: TEXT GetValue. Out parameters are pointers in a..d; each message fills what it is given.
s32 __cdecl FettText_GetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    switch (msg) {
    case 1:   // addresses of two strings and two values
        if (a != 0)
            *(s32 *)a = (s32)FCHARS(obj, 0x21c);
        if (b != 0)
            *(s32 *)b = (s32)FCHARS(obj, 0x2e4);
        if (c != 0)
            *(s32 *)c = FIELD(obj, 0x214);
        if (d != 0)
            *(s32 *)d = FIELD(obj, 0x218);
        break;
    case 2:   // text (pointer stored at +0x1e0)
        if (a != 0)
            Crt_Strcpy((char *)a, (char *)FIELD(obj, 0x1e0));
        break;
    case 3:
        if (a != 0)
            *(s32 *)a = FIELD(obj, 0x330);
        break;
    case 4:   // length of the selection and its end
        if (a != 0)
            *(s32 *)a = FIELD(obj, 0x380) - FIELD(obj, 0x370);
        if (b != 0)
            *(s32 *)b = FIELD(obj, 0x380);
        break;
    case 5:   // mode: 1 when bit 1 of +0x1f0, 2 when bit 0, else 0
        if (a != 0)
            *(s32 *)a = (FIELD(obj, 0x1f0) & 2) ? 1 : ((FIELD(obj, 0x1f0) & 1) ? 2 : 0);
        break;
    case 6:
        if (a != 0)
            *(s32 *)a = FIELD(obj, 0x20c);
        break;
    case 7:
        if (a != 0)
            *(s32 *)a = FIELD(obj, 0x1e4);
        break;
    }
    return 0;
}
RE_HOOK(0x004FF076, FettText_GetValue);

// 00502d50: GRAPHIC GetValue.
s32 __cdecl FettGraphic_GetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    switch (msg) {
    case 1:   // addresses of the two file name strings
        if (a != 0)
            *(s32 *)a = (s32)FCHARS(obj, 0x200);
        if (b != 0)
            *(s32 *)b = (s32)FCHARS(obj, 0x2c8);
        break;
    case 2:
        if (a != 0)
            *(s32 *)a = FIELD(obj, 0xb28);
        if (b != 0)
            *(s32 *)b = FIELD(obj, 0xb2c);
        break;
    case 3:
        if (a != 0)
            *(s32 *)a = FIELD(obj, 0xb60);
        if (b != 0)
            *(s32 *)b = FIELD(obj, 0xb5c);
        break;
    case 5:
        if (a != 0)
            *(s32 *)a = FIELD(obj, 0xb24);
        break;
    case 6:   // option bits 3, 4, 5 of +0xb34 as 1, 2, 4
        if (a != 0)
            *(s32 *)a = ((FIELD(obj, 0xb34) & 8) != 0) | ((FIELD(obj, 0xb34) & 0x10) ? 2 : 0) |
                        ((FIELD(obj, 0xb34) & 0x20) ? 4 : 0);
        break;
    case 8:
        if (a != 0)
            *(s32 *)a = FIELD(obj, 0x1e8);
        if (b != 0)
            *(s32 *)b = FIELD(obj, 0x1ec);
        if (c != 0)
            *(s32 *)c = FIELD(obj, 0x1f0);
        if (d != 0)
            *(s32 *)d = FIELD(obj, 0x1f4);
        break;
    }
    return 0;
}
RE_HOOK(0x00502D50, FettGraphic_GetValue);
