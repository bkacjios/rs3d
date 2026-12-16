// Fett/source/fett_small2.c: small leftovers (registry forwarder, map node list helpers, graphic image helpers).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit_s, (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));
RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_Clear_s, (InsaneBitmap *bm, s32 value));
RE_FUNC(0x005A1A60, void *, __cdecl, Crt_Copy_s, (void *dst, const void *src, u32 n));
RE_FUNC(0x004F9A87, s32, __cdecl, FettRadio_FileSlot_a, (void *obj));
RE_FUNC(0x004F940E, void, __cdecl, FettNavMap_EditText_r, (void *obj));
RE_FUNC(0x004F9964, void, __cdecl, FettRadio_Fn4f9964_r, (void *obj));

#define g_regSvc RE_GLOBAL(0x00708628, void **)
#define g_bitmapSvc_s RE_GLOBAL(0x0070860C, void **)
#define g_videoSvc_s RE_GLOBAL(0x0070861C, void **)
#define g_guiSvc_s RE_GLOBAL(0x00708640, void **)

// 00503a79: script native reg_RegistrySetEntry: forwards its four arguments to registry service slot 0.
s32 __cdecl reg_RegistrySetEntry(s32 a0, s32 a1, s32 a2, s32 a3)
{
    return ((s32(__cdecl *)(s32, s32, s32, s32))g_regSvc[0])(a0, a1, a2, a3);
}
RE_HOOK(0x00503A79, reg_RegistrySetEntry);

// 004f75d3: chooser dialog (GUI +0x94) over the node names of a MAPNODE object; returns the chosen index or -1.
s32 __cdecl FettMapNode_ChooseNode(s32 parent, FettObject *obj)
{
    s32 chosen = 0;
    RE_GLOBAL(0x0066C540, FettObject *) = obj;
    if (((s32(__cdecl *)(s32, s32, s32, s32, s32 *, void *))g_guiSvc_s[0x94 / 4])(0, parent, FIELD(obj, 0x278), 1, &chosen,
                                                                                (void *)RE_CODE(0x004F7620)) == 0)
        return chosen;
    return -1;
}
RE_HOOK(0x004F75D3, FettMapNode_ChooseNode);

// 004f7581: object at position n of the map node list (head 0x66c534, link at +4): the node's object is 8 bytes
// into the node record (the original computes p - 0x1e0 + 0x1e8).
s32 __cdecl FettMapNode_NodeAt(s32 n)
{
    s32 p = RE_GLOBAL(0x0066C534, s32);
    for (s32 i = 0; i < n; i++)
        p = *(s32 *)(p + 4);
    return p + 8;
}
RE_HOOK(0x004F7581, FettMapNode_NodeAt);

// 004f9910: runs the file dialog / editor / slot of the current RADIO selection according to mode.
s32 __cdecl FettRadio_EditMode(s32 a, s32 b, s32 mode)
{
    void *cur = RE_GLOBAL(0x0066C560, void *);
    if (mode == 0)
        FettRadio_FileSlot_a(cur);
    else if (mode == 1)
        FettNavMap_EditText_r(cur);
    else if (mode == 2)
        FettRadio_Fn4f9964_r(cur);
    return 0;
}
RE_HOOK(0x004F9910, FettRadio_EditMode);

// 00502202: creates a bitmap of the size in img (+4 / +8) with depth `depth` and copies img into it. 0 on failure.
InsaneBitmap *__cdecl FettGraphic_CopyImage(InsaneBitmap *img, s32 depth, u32 *palette)
{
    InsaneBitmap *bmp;
    if (((s32(__cdecl *)(InsaneBitmap **, s32, s32, s32))g_bitmapSvc_s[0])(&bmp, ((s32 *)img)[1], ((s32 *)img)[2], depth) != 0)
        return 0;
    Bitmap_Blit_s(bmp, 0, 0, 0, img, palette);
    return bmp;
}
RE_HOOK(0x00502202, FettGraphic_CopyImage);

// 005024dd: reads the size / format fields of an image: *a = +8, *b = +0xc, *c = +0x10, *d = +4.
void __cdecl FettGraphic_ImageInfo(s32 *img, s32 *a, s32 *b, s32 *c, s32 *d)
{
    if (img == 0)
        return;
    if (a != 0)
        *a = img[2];
    if (b != 0)
        *b = img[3];
    if (c != 0)
        *c = img[4];
    if (d != 0)
        *d = img[1];
}
RE_HOOK(0x005024DD, FettGraphic_ImageInfo);

// 0050232d: stores a copy of `img` as frame `index` of a GRAPHIC object (frame table at +0x414) and the
// palette in the object (+0x14, 0x400 bytes). Returns nothing.
void __cdecl FettGraphic_SetFrame(FettObject *obj, s32 index, InsaneBitmap *img, u32 *palette)
{
    if (obj == 0)
        return;
    ((InsaneBitmap **)FIELD(obj, 0x414))[index] = FettGraphic_CopyImage(img, FIELD(obj, 0x10), palette);
    if (((InsaneBitmap **)FIELD(obj, 0x414))[index] == 0)
        return;
    Crt_Copy_s((u8 *)obj + 0x14, palette, 0x400);
}
RE_HOOK(0x0050232D, FettGraphic_SetFrame);

// 004ec40c: clears the shell screen bitmap (0x658e08) and presents it.
void __cdecl Fett_ClearAndBlit(void)
{
    InsaneBitmap *screen = RE_GLOBAL(0x00658E08, InsaneBitmap *);
    InsaneRect r = {0, 0, ((s32 *)screen)[1], ((s32 *)screen)[2]};
    Bitmap_Clear_s(screen, 0);
    ((void(__cdecl *)(InsaneBitmap *, s32, s32, InsaneRect *))g_videoSvc_s[2])(screen, 0, 0, &r);
}
RE_HOOK(0x004EC40C, Fett_ClearAndBlit);
