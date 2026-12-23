// Fett/source/fett_values.c: GetValue / SetValue class slots of the Fett classes, read from the disassembly.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_graphic.h"
#include "O_text.h"

// 004ff076: TEXT GetValue. Out parameters are addresses (script values) in a..d; each message fills what it is given.
s32 __cdecl FettText_GetValue(FettObject *obj, s32 msg, s32 va, s32 vb, s32 vc, s32 vd)
{
    s32 *a = Clami_PointerOfValue(va), *b = Clami_PointerOfValue(vb), *c = Clami_PointerOfValue(vc), *d = Clami_PointerOfValue(vd);
    FettText *self = (FettText *)obj;
    switch (msg) {
    case 1:   // addresses of two strings and two values
        if (a != 0)
            *a = Clami_ValueOfPointer(self->dbDir);
        if (b != 0)
            *b = Clami_ValueOfPointer(self->dbName);
        if (c != 0)
            *c = self->dbRecord;
        if (d != 0)
            *d = self->dbField;
        break;
    case 2:   // text of the script
        if (a != 0)
            Crt_Strcpy((char *)a, self->source);
        break;
    case 3:
        if (a != 0)
            *a = self->alphaTo;
        break;
    case 4:   // length of the selection and its end
        if (a != 0)
            *a = self->textEnd - self->offsetY;
        if (b != 0)
            *b = self->textEnd;
        break;
    case 5:   // mode: 1 when bit 1 of +0x1f0, 2 when bit 0, else 0
        if (a != 0)
            *a = (self->options & 2) ? 1 : ((self->options & 1) ? 2 : 0);
        break;
    case 6:
        if (a != 0)
            *a = self->font;
        break;
    case 7:
        if (a != 0)
            *a = Clami_ValueOfPointer(self->text);
        break;
    }
    return 0;
}
RE_HOOK(0x004FF076, FettText_GetValue);

// 00502d50: GRAPHIC GetValue.
s32 __cdecl FettGraphic_GetValue(FettObject *obj, s32 msg, s32 va, s32 vb, s32 vc, s32 vd)
{
    s32 *a = Clami_PointerOfValue(va), *b = Clami_PointerOfValue(vb), *c = Clami_PointerOfValue(vc), *d = Clami_PointerOfValue(vd);
    FettGraphic *self = (FettGraphic *)obj;
    switch (msg) {
    case 1:   // addresses of the two file name strings
        if (a != 0)
            *a = Clami_ValueOfPointer(self->dir);
        if (b != 0)
            *b = Clami_ValueOfPointer(self->file);
        break;
    case 2:
        if (a != 0)
            *a = self->paletteLevelA;
        if (b != 0)
            *b = self->paletteLevelB;
        break;
    case 3:
        if (a != 0)
            *a = self->frame;
        if (b != 0)
            *b = self->frameCount;
        break;
    case 5:
        if (a != 0)
            *a = self->alphaTo;
        break;
    case 6:   // option bits 3, 4, 5 of +0xb34 as 1, 2, 4
        if (a != 0)
            *a = ((self->options & 8) != 0) | ((self->options & 0x10) ? 2 : 0) |
                        ((self->options & 0x20) ? 4 : 0);
        break;
    case 8:
        if (a != 0)
            *a = self->crop.x;
        if (b != 0)
            *b = self->crop.y;
        if (c != 0)
            *c = self->crop.w;
        if (d != 0)
            *d = self->crop.h;
        break;
    }
    return 0;
}
RE_HOOK(0x00502D50, FettGraphic_GetValue);
