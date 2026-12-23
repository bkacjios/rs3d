// Fett/source/fett_small2.c: small leftovers (registry forwarder, map node list helpers, graphic image helpers).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_map.h"
RE_VAR(0x00658E08, InsaneBitmap *, g_fettScreenBitmap);
RE_VAR(0x0066C540, FettObject *, g_navmapObj);
typedef struct FettObject FettObject;
RE_VAR(0x0066C560, FettObject *, g_mapEditObj);

RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit_s, (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));
RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_Clear_s, (InsaneBitmap *bm, s32 value));
RE_FUNC(0x005A1A60, void *, __cdecl, Crt_Copy_s, (void *dst, const void *src, u32 n));
RE_FUNC(0x004F9A87, s32, __cdecl, FettRadio_FileSlot_a, (void *obj));
RE_FUNC(0x004F940E, void, __cdecl, FettNavMap_EditText_r, (void *obj));
RE_FUNC(0x004F9964, void, __cdecl, FettRadio_Fn4f9964_r, (void *obj));

RE_VAR(0x00708628, void **, g_registrySvc);
RE_VAR(0x0070860C, void* *, g_bitmapSvc);
RE_VAR(0x0070861C, void* *, g_videoSvc);
#define g_guiSvc_s RE_VIEW(void* *, g_fettGui)

// 00503a79: script native reg_RegistrySetEntry: forwards its four arguments to registry service slot 0.
s32 __cdecl reg_RegistrySetEntry(const char *a0, const char *a1, const char *a2, const char *a3)
{
    return ((s32(__cdecl *)(const char *, const char *, const char *, const char *))g_registrySvc[0])(a0, a1, a2, a3);
}
RE_HOOK(0x00503A79, reg_RegistrySetEntry);

// 004f75d3: chooser dialog (GUI +0x94) over the node names of a MAPNODE object; returns the chosen index or -1.
s32 __cdecl FettMapNode_ChooseNode(const char *title, FettObject *obj)
{
    FettMapNode *self = (FettMapNode *)obj;
    s32 chosen = 0;
    g_navmapObj = obj;
    if (((s32(__cdecl *)(void *, const char *, s32, s32, s32 *, void *))g_guiSvc_s[0x94 / 4])(0, title, self->linkCount, 1, &chosen,
                                                                                (void *)RE_CODE(0x004F7620)) == 0)
        return chosen;
    return -1;
}
RE_HOOK(0x004F75D3, FettMapNode_ChooseNode);

// 004f7581: object at position n of the map node list (head 0x66c534, link at +4): returns the title of its
// object, which follows the link.
char *__cdecl FettMapNode_NodeAt(s32 n)
{
    LecNode *p = g_mapNodeList.first;
    for (s32 i = 0; i < n; i++)
        p = p->succ;
    return MAPNODE_OF(p)->title;
}
RE_HOOK(0x004F7581, FettMapNode_NodeAt);

// 004f9910: runs the file dialog / editor / slot of the current RADIO selection according to mode.
s32 __cdecl FettRadio_EditMode(InsaneBitmap *surface, InsaneRect *rect, s32 mode)
{
    void *cur = g_mapEditObj;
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
    if (((s32(__cdecl *)(InsaneBitmap **, s32, s32, s32))g_bitmapSvc[0])(&bmp, img->width, img->height, depth) != 0)
        return 0;
    Bitmap_Blit_s(bmp, 0, 0, 0, img, palette);
    return bmp;
}
RE_HOOK(0x00502202, FettGraphic_CopyImage);

// 005024dd: size, format and number of frames of a loaded picture.
void __cdecl FettGraphic_ImageInfo(FettFrameSet *img, s32 *width, s32 *height, s32 *format, s32 *frameCount)
{
    if (img == 0)
        return;
    if (width != 0)
        *width = img->width;
    if (height != 0)
        *height = img->height;
    if (format != 0)
        *format = img->format;
    if (frameCount != 0)
        *frameCount = img->frameCount;
}
RE_HOOK(0x005024DD, FettGraphic_ImageInfo);

// 0050232d: stores a copy of `img` as frame `index` of a frame set and the palette in the set. Returns nothing.
void __cdecl FettGraphic_SetFrame(FettFrameSet *set, s32 index, InsaneBitmap *img, u32 *palette)
{
    if (set == 0)
        return;
    set->frames[index] = FettGraphic_CopyImage(img, set->format, palette);
    if (set->frames[index] == 0)
        return;
    Crt_Copy_s((u8 *)set->palette, palette, 0x400);
}
RE_HOOK(0x0050232D, FettGraphic_SetFrame);

// 004ec40c: clears the shell screen bitmap (0x658e08) and presents it.
void __cdecl Fett_ClearAndBlit(void)
{
    InsaneBitmap *screen = g_fettScreenBitmap;
    InsaneRect r = {0, 0, screen->width, screen->height};
    Bitmap_Clear_s(screen, 0);
    ((void(__cdecl *)(InsaneBitmap *, s32, s32, InsaneRect *))g_videoSvc[2])(screen, 0, 0, &r);
}
RE_HOOK(0x004EC40C, Fett_ClearAndBlit);
