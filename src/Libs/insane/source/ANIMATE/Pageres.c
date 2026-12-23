// INSANE "page resource": one image cut into cells by grid lines, used for fonts / button strips.
// Original: F:\btm\INSANE\source\ANIMATE\Pageres.c (ANIMRES=insane_page).
#include "re/hook.h"
#include "Libs/insane/source/ANIMATE/video.h"

#include <string.h>

RE_FUNC(0x005506D0, void, __cdecl, Mem_Copy, (void *dst, const void *src, s32 n));
RE_FUNC(0x00550B80, void, __cdecl, Rle_Decode, (u8 *dst, const u8 *src, s32 n));
RE_FUNC(0x0050B6A9, u32, __cdecl, Bitmap_GetPixel, (InsaneBitmap *bm, s32 x, s32 y));
RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect, (InsaneRect *out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit,
        (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));
RE_FUNC(0x0052EE70, void, __cdecl, Bitmap_BlendBlit,
        (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette, s16 alpha));
// Tinted blit (unnamed in the original; arg 8 is the tint colour).
RE_FUNC(0x00533420, void, __cdecl, Bitmap_TintBlit,
        (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette,
         s16 alpha, u32 color));

// READANIM.images interface (image file reader), only the slots used here.
typedef struct ReadAnimVtbl ReadAnimVtbl;
struct ReadAnimVtbl {
    void *slot0;
    s32 (*Open)(void **file, const char *name);                                     // +0x04
    void (*Close)(void **file);                                                     // +0x08
    void (*GetInfo)(void *file, s32 *w, s32 *h, s32 *a, s32 *type, s32 *b);        // +0x0c
    void (*Read)(void *file, InsaneBitmap *bm, u32 *palette);                       // +0x10
};

RE_VAR(0x006B0F70, LecShareHost *, g_pageResHost);
RE_VAR_DEF(0x006B0F70, 0x4, LecShareHost *, g_pageResHost);
RE_VAR(0x006B0F7C, void *, g_pageResHostParam);
RE_VAR_DEF(0x006B0F7C, 0x4, void *, g_pageResHostParam);
RE_VAR(0x006B0F74, ReadAnimVtbl *, g_pageResReader);
RE_VAR_DEF(0x006B0F74, 0x4, ReadAnimVtbl *, g_pageResReader);
RE_VAR(0x006B0F6C, BitmapVtbl *, g_pageResBitmapApi);
RE_VAR_DEF(0x006B0F6C, 0x4, BitmapVtbl *, g_pageResBitmapApi);
RE_VAR(0x006B0F60, MemoryVtbl *, g_pageResMemory);
RE_VAR_DEF(0x006B0F60, 0x4, MemoryVtbl *, g_pageResMemory);
RE_VAR(0x006B0F80, PageRes *, g_pageResDefault);
RE_VAR_DEF(0x006B0F80, 0x4, PageRes *, g_pageResDefault);
#define g_pageResBuiltin    RE_GLOBAL(0x0062DF68, PageResFile)
RE_VAR(0x00632770, LecModule, g_pageResModule);
RE_VAR(0x00632780, AnimResVtbl, g_pageResVtbl);
#define g_pageScanX         RE_GLOBAL(0x006B0F78, u32)
#define g_pageScanY         RE_GLOBAL(0x006B0F64, u32)
#define g_pageBorderColor   RE_GLOBAL(0x006B0F68, u32)

static const char kSrc[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Pageres.c";

s32 __cdecl PageRes_Load(PageRes **out, const char *name);
s32 __cdecl PageRes_LoadFromMemory(PageRes **out, const PageResFile *file);
void __cdecl PageRes_Free(PageRes **page);
s32 __cdecl PageRes_FindCell(InsaneBitmap *bm, s32 index, PageCell *out);

// @ 0x0050ab10  PageRes_Register
s32 __cdecl PageRes_Register(LecShareHost *host, void *param)
{
    g_pageResHost = host;
    g_pageResHostParam = param;
    host->Publish((char *)"LECMODULE=insane_pageres", &g_pageResModule);
    g_pageResHost->Publish((char *)"ANIMRES=insane_page", &g_pageResVtbl);
    return 0;
}
RE_HOOK(0x0050AB10, PageRes_Register);

// @ 0x0050ab51  PageRes_Unregister
void __cdecl PageRes_Unregister(void)
{
    g_pageResHost->Unpublish("ANIMRES=insane_page");
    g_pageResHost->Unpublish("LECMODULE=insane_pageres");
}
RE_HOOK(0x0050AB51, PageRes_Unregister);

// @ 0x0050ab77  PageRes_Startup
// Acquires READANIM.images, BITMAP.storage, MEMORY.workspace and loads the built-in page.
s32 __cdecl PageRes_Startup(void)
{
    g_pageResReader = (ReadAnimVtbl *)g_pageResHost->Acquire("READANIM.images", (const char *)g_pageResHostParam);
    g_pageResBitmapApi = (BitmapVtbl *)g_pageResHost->Acquire("BITMAP.storage", (const char *)g_pageResHostParam);
    g_pageResMemory = (MemoryVtbl *)g_pageResHost->Acquire("MEMORY.workspace", (const char *)g_pageResHostParam);
    if (g_pageResBitmapApi == 0) {
        g_pageResHost->Error("PageRes Module: Cannot allocate bitmap module\n");
        return -1;
    }
    if (g_pageResMemory == 0) {
        g_pageResHost->Error("PageRes Module: Cannot allocate memory module\n");
        return -1;
    }
    if (g_pageResReader == 0) {
        g_pageResHost->Error("PageRes Module: Cannot allocate reader module\n");
        return -1;
    }
    return PageRes_Load(&g_pageResDefault, g_pageResBuiltin.magic);
}
RE_HOOK(0x0050AB77, PageRes_Startup);

// @ 0x0050ac3f  PageRes_Shutdown
void __cdecl PageRes_Shutdown(void)
{
    g_pageResHost->Release(g_pageResReader);
    g_pageResHost->Release(g_pageResMemory);
    g_pageResHost->Release(g_pageResBitmapApi);
    PageRes_Free(&g_pageResDefault);
}
RE_HOOK(0x0050AC3F, PageRes_Shutdown);

// Counts the cells of a freshly loaded page bitmap (FindCell must be called in order).
static s32 CountCells(InsaneBitmap *bm)
{
    s32 n = 0;
    while (PageRes_FindCell(bm, n, 0) == 0)
        n++;
    return n;
}

// @ 0x0050ac88  PageRes_Load
// ANIMRES+0x00. A name starting "PRes" is an in-memory page; otherwise the image is read through
// READANIM and its cells are found by scanning for grid lines.
s32 __cdecl PageRes_Load(PageRes **out, const char *name)
{
    if (strcmp(name, "PRes") == 0)
        return PageRes_LoadFromMemory(out, (const PageResFile *)name);

    void *file;
    s32 err = g_pageResReader->Open(&file, name);
    if (err != 0)
        return err;

    u32 palette[256];
    s32 width, height, type;
    InsaneBitmap *bm;
    g_pageResReader->GetInfo(file, &width, &height, 0, &type, 0);
    err = g_pageResBitmapApi->Create(&bm, width, height, type);
    if (err == 0) {
        g_pageResReader->Read(file, bm, palette);
        s32 cells = CountCells(bm);
        PageRes *page = (PageRes *)g_pageResMemory->Alloc(cells * sizeof(PageCell) + sizeof(PageRes), kSrc, 0x93);
        err = (page != 0) - 1;
        if (err == 0) {
            Mem_Copy(page->palette, palette, 0x400);
            Mem_Copy(page->blendPalette, palette, 0x400);
            // Plain-blit palette carries the colour index in the alpha byte.
            for (s32 i = 0; i < 256; i++)
                ((u8 *)page->palette)[i * 4 + 3] = (u8)i;
            // If the file has no real alpha (all >= 0xfe), only index 255 is transparent.
            s32 i = 0;
            while (i < 256 && ((u8 *)page->blendPalette)[i * 4 + 3] > 0xfd)
                i++;
            if (i > 255) {
                for (i = 0; i < 256; i++)
                    ((u8 *)page->blendPalette)[i * 4 + 3] = (i != 0xff) ? 0xff : 0;
            }
            page->bitmap = bm;
            page->cellCount = cells;
            for (i = 0; i < cells; i++)
                PageRes_FindCell(bm, i, &page->cells[i]);
            g_pageResReader->Close(&file);
            *out = page;
            return 0;
        }
        g_pageResBitmapApi->Free(&bm);
    }
    g_pageResReader->Close(&file);
    return err;
}
RE_HOOK(0x0050AC88, PageRes_Load);

static u32 BE32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }

// @ 0x0050af0f  PageRes_LoadFromMemory
// RLE-decodes the pixels, copies the palette, finds the cells.
s32 __cdecl PageRes_LoadFromMemory(PageRes **out, const PageResFile *file)
{
    u32 width = (u32)file->widthBE[0] << 8 | file->widthBE[1];
    u32 height = (u32)file->heightBE[0] << 8 | file->heightBE[1];
    u32 dataSize = BE32(file->dataSizeBE);

    InsaneBitmap *bm;
    s32 err = g_pageResBitmapApi->Create(&bm, width, height, 0);
    if (err != 0)
        return err;
    Rle_Decode(bm->bits, (const u8 *)(file + 1), dataSize);
    s32 cells = CountCells(bm);
    PageRes *page = (PageRes *)g_pageResMemory->Alloc(cells * sizeof(PageCell) + sizeof(PageRes), kSrc, 0xe0);
    err = (page != 0) - 1;
    if (err == 0) {
        Mem_Copy(page->palette, file->palette, 0x400);
        for (s32 i = 0; i < 256; i++)
            ((u8 *)page->palette)[i * 4 + 3] = (u8)i;
        page->bitmap = bm;
        page->cellCount = cells;
        for (s32 i = 0; i < cells; i++)
            PageRes_FindCell(bm, i, &page->cells[i]);
        *out = page;
        return 0;
    }
    g_pageResBitmapApi->Free(&bm);
    return err;
}
RE_HOOK(0x0050AF0F, PageRes_LoadFromMemory);

// @ 0x0050b105  PageRes_Free
void __cdecl PageRes_Free(PageRes **page)
{
    if ((*page)->bitmap != 0)
        g_pageResBitmapApi->Free((InsaneBitmap **)&(*page)->bitmap);
    if (*page != 0)
        g_pageResMemory->Free(*page, kSrc, 0x149);
    *page = 0;
}
RE_HOOK(0x0050B105, PageRes_Free);

// @ 0x0050b15e  PageRes_Draw
// ANIMRES+0x08. flags 2: tinted (color), 1: plain blit, else alpha blend (alpha = color >> 24).
// page 0 = built-in page.
s32 __cdecl PageRes_Draw(PageRes *page, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 color,
                         s32 arg7, s32 cell, u32 flags)
{
    (void)arg7;
    if (page == 0)
        page = g_pageResDefault;
    if (page == 0)
        return -1;
    if (cell < 0 || cell >= page->cellCount)
        return -0x69;

    InsaneRect r;
    r.w = page->cells[cell].w;
    r.h = page->cells[cell].h;
    r.x = x;
    r.y = y;
    if (clip != 0)
        Rect_Intersect(&r, &r, clip);

    s32 sx = x - page->cells[cell].x;
    s32 sy = y - page->cells[cell].y;
    InsaneBitmap *src = (InsaneBitmap *)page->bitmap;
    if ((flags & 2) != 0) {
        // Original passes the 16-bit alpha (0xff for indexed destinations) and the colour.
        s16 alpha = (dst->kind == 0) ? 0xff : (s16)(color >> 24);
        Bitmap_TintBlit(dst, &r, sx, sy, src, page->palette, alpha, color);
    } else if ((flags & 1) != 0) {
        Bitmap_Blit(dst, &r, sx, sy, src, page->palette);
    } else {
        s16 alpha = (dst->kind == 0) ? 0xff : (s16)(u8)(color >> 24);
        Bitmap_BlendBlit(dst, &r, sx, sy, src, page->blendPalette, alpha);
    }
    return 0;
}
RE_HOOK(0x0050B15E, PageRes_Draw);

// @ 0x0050b333  PageRes_GetCellCount
s32 __cdecl PageRes_GetCellCount(PageRes *page)
{
    if (page == 0)
        page = g_pageResDefault;
    return page == 0 ? 0 : page->cellCount;
}
RE_HOOK(0x0050B333, PageRes_GetCellCount);

// @ 0x0050b355  PageRes_GetHotspotX (always 0)
s32 __cdecl PageRes_GetHotspotX(PageRes *, s32) { return 0; }
RE_HOOK(0x0050B355, PageRes_GetHotspotX);

// @ 0x0050b374  PageRes_GetHotspotY (always 0)
s32 __cdecl PageRes_GetHotspotY(PageRes *, s32) { return 0; }
RE_HOOK(0x0050B374, PageRes_GetHotspotY);

// @ 0x0050b393  PageRes_GetCellWidth (1 when there is no page; the cell index is not checked)
s32 __cdecl PageRes_GetCellWidth(PageRes *page, s32 cell)
{
    if (page == 0)
        page = g_pageResDefault;
    return page == 0 ? 1 : page->cells[cell].w;
}
RE_HOOK(0x0050B393, PageRes_GetCellWidth);

// @ 0x0050b3c3  PageRes_GetCellHeight
s32 __cdecl PageRes_GetCellHeight(PageRes *page, s32 cell)
{
    if (page == 0)
        page = g_pageResDefault;
    return page == 0 ? 1 : page->cells[cell].h;
}
RE_HOOK(0x0050B3C3, PageRes_GetCellHeight);

// @ 0x0050b3f3  PageRes_FindCell
// Cells are rectangles separated by lines of the border colour (pixel 0,0). Index 0 restarts the
// scan; must be called in order. Returns 0 ok, -1 no more cells, -2 bad grid.
s32 __cdecl PageRes_FindCell(InsaneBitmap *bm, s32 index, PageCell *out)
{
    if (index == 0) {
        g_pageScanX = 1;
        g_pageScanY = 1;
        g_pageBorderColor = Bitmap_GetPixel(bm, 0, 0);
        while (Bitmap_GetPixel(bm, g_pageScanX, g_pageScanY) == g_pageBorderColor &&
               g_pageScanX < (u32)bm->width)
            g_pageScanX++;
    } else {
        // Skip the rest of the current cell, then the separator.
        while (Bitmap_GetPixel(bm, g_pageScanX, g_pageScanY) != g_pageBorderColor &&
               g_pageScanX < (u32)bm->width)
            g_pageScanX++;
        while (Bitmap_GetPixel(bm, g_pageScanX, g_pageScanY) == g_pageBorderColor &&
               g_pageScanX < (u32)bm->width)
            g_pageScanX++;
        if (Bitmap_GetPixel(bm, g_pageScanX, g_pageScanY - 1) != g_pageBorderColor) {
            // Row finished: go down past the cell row and its separator line.
            g_pageScanX = 1;
            do {
                g_pageScanY++;
                if ((u32)bm->height <= g_pageScanY)
                    return -1;
            } while (Bitmap_GetPixel(bm, g_pageScanX, g_pageScanY) != g_pageBorderColor);
            do {
                g_pageScanY++;
                if ((u32)bm->height <= g_pageScanY)
                    return -1;
            } while (Bitmap_GetPixel(bm, g_pageScanX, g_pageScanY) != g_pageBorderColor);
            g_pageScanY++;
        }
    }
    if (Bitmap_GetPixel(bm, g_pageScanX, g_pageScanY) == g_pageBorderColor)
        return -2;

    s32 w = 1;
    while (Bitmap_GetPixel(bm, g_pageScanX + w, g_pageScanY) != g_pageBorderColor &&
           (u32)w + g_pageScanX < (u32)bm->width)
        w++;
    s32 h = 1;
    while (Bitmap_GetPixel(bm, g_pageScanX, g_pageScanY + h) != g_pageBorderColor &&
           (u32)h + g_pageScanY < (u32)bm->height)
        h++;
    if (out != 0) {
        out->x = g_pageScanX;
        out->y = g_pageScanY;
        out->w = w;
        out->h = h;
    }
    return 0;
}
RE_HOOK(0x0050B3F3, PageRes_FindCell);

RE_VAR_DATA(0x00632770, 0x10, LecModule, g_pageResModule,
{
    (void*)PageRes_Register, (void*)PageRes_Unregister, (void*)PageRes_Startup, (void*)PageRes_Shutdown,
});

RE_VAR_DATA(0x00632780, 0x20, AnimResVtbl, g_pageResVtbl,
{
    (void*)PageRes_Load, (void*)PageRes_Free, (void*)PageRes_Draw, (void*)PageRes_GetHotspotX,
    (void*)PageRes_GetHotspotY, (void*)PageRes_GetCellWidth, (void*)PageRes_GetCellHeight,
    (void*)PageRes_GetCellCount,
});
