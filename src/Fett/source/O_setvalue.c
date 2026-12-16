// Fett/source/O_setvalue.c: SetValue class slots (vtbl +0x44) of the TEXT and GRAPHIC classes. Messages 1..8 set
// class state, 0x101 forces a relayout, 0x10c moves the object with an animation. Decompiled from ROGUE SQUADRON.EXE
// v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x004FCF16, void, __cdecl, FettText_Refresh_v, (FettObject *obj, s32 force));
RE_FUNC(0x004FF910, void, __cdecl, FettGraphic_Refresh_v, (FettObject *obj, s32 force));
RE_FUNC(0x005017BC, void, __cdecl, FettGraphic_Load_v, (FettObject *obj, const char *dir, const char *name, s32 mode));
RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose_v, (void *db));
RE_FUNC(0x0059EFB0, s32, __cdecl, Crt_Stricmp_v, (const char *a, const char *b));
RE_FUNC(0x0059ED00, s32, __cdecl, Crt_Strlen_v, (const char *s));
RE_FUNC(0x004EC133, s32, __cdecl, FettApi_GetTime_v, (void));
#define g_imgSvc_v RE_GLOBAL(0x00708620, void **)

// 004fec9e: TEXT SetValue. 1 = database reference (dir a, name b, record c, field d; sets flag 0x80), 2 = literal text a
// (copied to a heap string at +0x1e0), 3 = +0x330, 4 = drop the text, 5 = alignment (1 left, 2 right), 6 = +0x20c.
s32 __cdecl FettText_SetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    switch (msg) {
    case 1:
        FIELD(obj, 0x1f0) |= 0x80;
        if (a != (s32)FCHARS(obj, 0x21c) && b != (s32)FCHARS(obj, 0x2e4)) {
            if (strcmp(FCHARS(obj, 0x21c), (const char *)a) != 0 || strcmp(FCHARS(obj, 0x2e4), (const char *)b) != 0) {
                if (FIELD(obj, 0x210) != 0) {
                    dbs_DatabaseClose_v((void *)FIELD(obj, 0x210));
                    FIELD(obj, 0x210) = 0;
                }
                Crt_Strcpy(FCHARS(obj, 0x21c), (const char *)a);
                Crt_Strcpy(FCHARS(obj, 0x2e4), (const char *)b);
            }
        }
        if (FIELD(obj, 0x210) == 0 || FIELD(obj, 0x214) != c || FIELD(obj, 0x218) != d) {
            FIELD(obj, 0x214) = c;
            FIELD(obj, 0x218) = d;
            FettText_Refresh_v(obj, 1);
        }
        break;
    case 2:
        FIELD(obj, 0x1f0) &= ~0x80;
        if (FIELD(obj, 0x1e0) != 0) {
            if (FIELD(obj, 0x1e0) != 0)
                g_fettMem->Free((void *)FIELD(obj, 0x1e0), STR(RE_ADDR(0x00617730)), 0x4fb);
            FIELD(obj, 0x1e0) = 0;
        }
        FIELD(obj, 0x1e0) = (s32)g_fettMem->Alloc(Crt_Strlen_v((const char *)a) + 1, STR(RE_ADDR(0x00617758)), 0x4fd);
        if (FIELD(obj, 0x1e0) != 0)
            Crt_Strcpy((char *)FIELD(obj, 0x1e0), (const char *)a);
        FettText_Refresh_v(obj, 1);
        break;
    case 4:
        FIELD(obj, 0x1f0) &= ~0x80;
        if (FIELD(obj, 0x1e0) != 0) {
            if (FIELD(obj, 0x1e0) != 0)
                g_fettMem->Free((void *)FIELD(obj, 0x1e0), STR(RE_ADDR(0x00617780)), 0x50b);
            FIELD(obj, 0x1e0) = 0;
        }
        FettText_Refresh_v(obj, 1);
        break;
    case 5:
        FIELD(obj, 0x354) = 0;
        FIELD(obj, 0x1f0) &= ~3;
        if (a == 1)
            FIELD(obj, 0x1f0) |= 2;
        else if (a == 2)
            FIELD(obj, 0x1f0) |= 1;
        break;
    case 3:
        FIELD(obj, 0x330) = a;
        FIELD(obj, 0x354) = 0;
        break;
    case 6:
        if (FIELD(obj, 0x20c) != a) {
            FIELD(obj, 0x354) = 0;
            FIELD(obj, 0x20c) = a;
            FettText_Refresh_v(obj, 0);
        }
        break;
    case 0x101:
        FettText_Refresh_v(obj, 0);
        break;
    case 0x10c:
        FIELD(obj, 0x324) = obj->rect.x - a;
        FIELD(obj, 0x328) = obj->rect.y - b;
        obj->rect.x = a;
        obj->rect.y = b;
        FIELD(obj, 0x78) = FettApi_GetTime_v() + c;
        FIELD(obj, 0x7c) = d;
        FIELD(obj, 0x354) = 0;
        break;
    }
    return 0;
}
RE_HOOK(0x004FEC9E, FettText_SetValue);

// 005026e5: GRAPHIC SetValue. 1 = file (dir a, name b; c != 0 -> mode 1 else 2), 2 = +0xb28 / +0xb2c, 3 = +0xb60,
// 4 = free the image, 5 = +0xb24, 6 = flag bits (1 -> 8, 2 -> 0x10, 4 -> 0x20 of +0xb34), 7 = copy another graphic
// object (a) relative to this one's position, 8 = +0x1e8.. values.
s32 __cdecl FettGraphic_SetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    switch (msg) {
    case 1:
        if (Crt_Stricmp_v((const char *)a, FCHARS(obj, 0x200)) != 0 || Crt_Stricmp_v((const char *)b, FCHARS(obj, 0x2c8)) != 0)
            FettGraphic_Load_v(obj, (const char *)a, (const char *)b, c != 0 ? 1 : 2);
        FIELD(obj, 0xb58) = 0;
        break;
    case 7: {
        if (a != 0) {
            FettObject *o = (FettObject *)a;
            FIELD(obj, 0x3c) = FIELD(o, 0x3c);
            FIELD(obj, 0x40) = FIELD(o, 0x40);
            static const u8 xs[] = {0x44, 0x4c, 0x54, 0x5c};
            static const u8 ys[] = {0x48, 0x50, 0x58, 0x60};
            for (s32 i = 0; i < 4; i++) {
                FIELD(obj, xs[i]) = FIELD(o, xs[i]) + FIELD(obj, 0x34) - FIELD(o, 0x34);
            }
            for (s32 i = 0; i < 4; i++) {
                FIELD(obj, ys[i]) = FIELD(o, ys[i]) + FIELD(obj, 0x38) - FIELD(o, 0x38);
            }
            static const u16 plain[] = {0x64, 0x68, 0x6c, 0x70, 0x74, 0x78, 0x7c, 0x80, 0x84, 0x8c, 0x88, 0x90};
            for (s32 i = 0; i < 12; i++)
                FIELD(obj, plain[i]) = FIELD(o, plain[i]);
            memcpy((u8 *)obj + 0x1e8, (u8 *)o + 0x1e8, 16);
            FIELD(obj, 0x1f8) = FIELD(o, 0x1f8);
            FIELD(obj, 0x1fc) = FIELD(o, 0x1fc);
            Crt_Strcpy(FCHARS(obj, 0x200), FCHARS(o, 0x200));
            Crt_Strcpy(FCHARS(obj, 0x2c8), FCHARS(o, 0x2c8));
            static const u16 tail[] = {0xb60, 0xb68, 0xb64, 0xb6c, 0xb70, 0xb08, 0xb0c, 0xb10, 0xb14, 0xb18, 0xb1c,
                                       0xb20, 0xb24, 0xb28, 0xb2c, 0xb30, 0xb34};
            for (s32 i = 0; i < 17; i++)
                FIELD(obj, tail[i]) = FIELD(o, tail[i]);
            FettGraphic_Load_v(obj, FCHARS(obj, 0x200), FCHARS(obj, 0x2c8), 0);
        }
        FIELD(obj, 0xb58) = 0;
        break;
    }
    case 3:
        if (FIELD(obj, 0xb60) != a) {
            FIELD(obj, 0xb60) = a;
            FIELD(obj, 0xb58) = 0;
        }
        break;
    case 4:
        if (FIELD(obj, 0x1e0) != 0)
            ((void(__cdecl *)(s32 *))g_imgSvc_v[1])(FPTR(obj, 0x1e0));
        FIELD(obj, 0xb58) = 0;
        break;
    case 2:
        FIELD(obj, 0xb28) = a;
        FIELD(obj, 0xb2c) = b;
        FettGraphic_Refresh_v(obj, 1);
        break;
    case 5:
        FIELD(obj, 0xb24) = a;
        FIELD(obj, 0xb58) = 0;
        break;
    case 6: {
        s32 old = FIELD(obj, 0xb34);
        if (a & 1)
            FIELD(obj, 0xb34) |= 8;
        else
            FIELD(obj, 0xb34) &= ~8;
        if (a & 2)
            FIELD(obj, 0xb34) |= 0x10;
        else
            FIELD(obj, 0xb34) &= ~0x10;
        if (a & 4)
            FIELD(obj, 0xb34) |= 0x20;
        else
            FIELD(obj, 0xb34) &= ~0x20;
        if (old != FIELD(obj, 0xb34))
            FettGraphic_Refresh_v(obj, 1);
        break;
    }
    case 8:
        FIELD(obj, 0x1e8) = a;
        FIELD(obj, 0x1ec) = b;
        if (c > 0)
            FIELD(obj, 0x1f0) = c;
        if (d > 0)
            FIELD(obj, 0x1f4) = d;
        FIELD(obj, 0xb58) = 0;
        break;
    case 0x10c:
        FIELD(obj, 0xb18) = obj->rect.x - a;
        FIELD(obj, 0xb1c) = obj->rect.y - b;
        obj->rect.x = a;
        obj->rect.y = b;
        FIELD(obj, 0x78) = FettApi_GetTime_v() + c;
        FIELD(obj, 0x7c) = d;
        FIELD(obj, 0xb58) = 0;
        break;
    }
    return 0;
}
RE_HOOK(0x005026E5, FettGraphic_SetValue);
