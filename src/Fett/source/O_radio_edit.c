// Fett/source/O_radio_edit.c: RADIO class properties dialog (static template run through GUI slot +0x98 with
// patched value cells) and its text button callback. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"

RE_FUNC(0x004FA28A, void, __cdecl, FettRadio_Refresh_e, (FettObject *obj, s32 force));
#define g_guiSvc_r2 RE_GLOBAL(0x00708640, void **)
#define PATCH(addr, var) (RE_AT(addr, s32 *) = &(var))
#define RADIO_OBJ RE_GLOBAL(0x0066EDD4, FettObject *)

// 004fac9b: button callback of the dialog: 3 edits the check text (+0x1e0), 4 the uncheck text (+0x1f5).
s32 __cdecl FettRadio_PropsButton(s32 a, s32 b, s32 which)
{
    if (which == 3)
        ((void(__cdecl *)(s32, const char *, s32, char *, char *))g_guiSvc_r2[0x84 / 4])(
            0, STR(RE_ADDR(0x00614550)), 0x13, FCHARS(RADIO_OBJ, 0x1e0), FCHARS(RADIO_OBJ, 0x1e0));
    else if (which == 4)
        ((void(__cdecl *)(s32, const char *, s32, char *, char *))g_guiSvc_r2[0x84 / 4])(
            0, STR(RE_ADDR(0x00614568)), 0x13, FCHARS(RADIO_OBJ, 0x1f5), FCHARS(RADIO_OBJ, 0x1f5));
    return 0;
}
RE_HOOK(0x004FAC9B, FettRadio_PropsButton);

// 004fa9a8: RADIO properties: +0x94, +0x98 bits 9..11, two texts' pointers +0x21c / +0x220 and the colours +0x214
// (r g b), +0x218 and +0x224 (r g b a). Always relayouts and refreshes afterwards, even when cancelled.
void __cdecl FettRadio_EditProperties(FettObject *obj)
{
    RADIO_OBJ = obj;
    RE_GLOBAL(0x00613FEC, u32) = RE_CODE(0x004FAC9B);
    s32 v94 = FIELD(obj, 0x94);
    s32 bits = (FIELD(obj, 0x98) & 0xe00) >> 9;
    s32 t1 = FIELD(obj, 0x21c), t2 = FIELD(obj, 0x220);
    s32 ar = FIELD(obj, 0x224) & 0xff, ag = (FIELD(obj, 0x224) >> 8) & 0xff, ab = (FIELD(obj, 0x224) >> 16) & 0xff,
        aa = ((u32)FIELD(obj, 0x224) >> 24) & 0xff;
    s32 br = FIELD(obj, 0x214) & 0xff, bg = (FIELD(obj, 0x214) >> 8) & 0xff, bb = (FIELD(obj, 0x214) >> 16) & 0xff;
    s32 cr = FIELD(obj, 0x218) & 0xff, cg = (FIELD(obj, 0x218) >> 8) & 0xff, cb = (FIELD(obj, 0x218) >> 16) & 0xff,
        ca = ((u32)FIELD(obj, 0x218) >> 24) & 0xff;
    PATCH(RE_ADDR(0x006136D4), v94);
    PATCH(RE_ADDR(0x00613EBC), br);
    PATCH(RE_ADDR(0x00613F18), bg);
    PATCH(RE_ADDR(0x00613F74), bb);
    PATCH(RE_ADDR(0x00613958), bits);
    PATCH(RE_ADDR(0x006139B4), t1);
    PATCH(RE_ADDR(0x00613A10), t2);
    PATCH(RE_ADDR(0x00613A6C), ar);
    PATCH(RE_ADDR(0x00613AC8), ag);
    PATCH(RE_ADDR(0x00613B24), ab);
    PATCH(RE_ADDR(0x00613B80), aa);
    PATCH(RE_ADDR(0x00613C94), cr);
    PATCH(RE_ADDR(0x00613CF0), cg);
    PATCH(RE_ADDR(0x00613D4C), cb);
    PATCH(RE_ADDR(0x00613DA8), ca);
    if (((s32(__cdecl *)(s32, void *))g_guiSvc_r2[0x98 / 4])(0, (void *)RE_ADDR(0x00613FD0)) == 0) {
        FIELD(obj, 0x94) = v94;
        FIELD(obj, 0x21c) = t1;
        FIELD(obj, 0x220) = t2;
        FIELD(obj, 0x98) &= ~0xe00;
        FIELD(obj, 0x98) |= (bits << 9) & 0xe00;
        FIELD(obj, 0x214) = (br & 0xff) | ((bg & 0xff) << 8) | ((bb & 0xff) << 16) | (s32)0xff000000;
        FIELD(obj, 0x218) = (cr & 0xff) | ((cg & 0xff) << 8) | ((cb & 0xff) << 16) | ((ca & 0xff) << 24);
        FIELD(obj, 0x224) = (ar & 0xff) | ((ag & 0xff) << 8) | ((ab & 0xff) << 16) | ((aa & 0xff) << 24);
    }
    FIELD(obj, 0x2d8) = 0;
    FettRadio_Refresh_e(obj, 1);
}
RE_HOOK(0x004FA9A8, FettRadio_EditProperties);

// 004f9964: RADIO-like property dialog (static template 0x612b08): edits the ints +0x78 +0x7c +0x80 +0x84 and
// +0x33c +0x340 +0x344 +0x348 and stores them only when the dialog is accepted.
void __cdecl FettRadio_Fn4f9964(FettObject *obj)
{
    s32 a78 = FIELD(obj, 0x78), a7c = FIELD(obj, 0x7c), a84 = FIELD(obj, 0x84), a80 = FIELD(obj, 0x80);
    s32 b33c = FIELD(obj, 0x33c), b340 = FIELD(obj, 0x340), b344 = FIELD(obj, 0x344), b348 = FIELD(obj, 0x348);
    PATCH(RE_ADDR(0x006126BC), a78);
    PATCH(RE_ADDR(0x00612718), a7c);
    PATCH(RE_ADDR(0x00612940), a80);
    PATCH(RE_ADDR(0x006128E4), a84);
    PATCH(RE_ADDR(0x006129F8), b33c);
    PATCH(RE_ADDR(0x00612A54), b340);
    PATCH(RE_ADDR(0x006127D0), b344);
    PATCH(RE_ADDR(0x0061282C), b348);
    if (((s32(__cdecl *)(s32, void *))g_guiSvc_r2[0x98 / 4])(0, (void *)RE_ADDR(0x00612B08)) == 0) {
        FIELD(obj, 0x78) = a78;
        FIELD(obj, 0x7c) = a7c;
        FIELD(obj, 0x80) = a80;
        FIELD(obj, 0x84) = a84;
        FIELD(obj, 0x33c) = b33c;
        FIELD(obj, 0x340) = b340;
        FIELD(obj, 0x344) = b344;
        FIELD(obj, 0x348) = b348;
    }
}
RE_HOOK(0x004F9964, FettRadio_Fn4f9964);

RE_FUNC(0x004ECC05, void, __cdecl, FettObject_Destroy_r, (FettObject * obj));
RE_FUNC(0x00506607, s32, __cdecl, FettGui_LoadViewByName_r, (const char *dir, const char *file));

// 004f9b1f: when the object names a sub view (text at +0x2b0), destroys every object and loads that view
// (dir = the text at +0x1e8). Guarded against re-entry by the flag 0x66c6ac.
void __cdecl FettRadio_Fn4f9b1f(FettObject *obj)
{
    if (FCHARS(obj, 0x2b0)[0] != 0 && RE_GLOBAL(0x0066C6AC, s32) == 0) {
        RE_GLOBAL(0x0066C6AC, s32) = 1;
        while (RE_GLOBAL(0x0066C564, s32) > 0)
            FettObject_Destroy_r((FettObject *)(RE_GLOBAL(0x0066C534, u8 *) - 0x1e0));
        FettGui_LoadViewByName_r(FCHARS(obj, 0x1e8), FCHARS(obj, 0x2b0));
        FIELD(obj, 0x364) = 0;
        RE_GLOBAL(0x0066C6AC, s32) = 0;
    }
}
RE_HOOK(0x004F9B1F, FettRadio_Fn4f9b1f);
