// frontend/backdrop.c: full-screen backdrops (a grid of 64x16 tile materials drawn as one FontLayer)
// and the black fade layer built on the same structure.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\backdrop.c.
#include "frontend/common.h"
#include <string.h>
#include <stdio.h>

#define g_BackdropCount   RE_GLOBAL(0x00646220, s8)        // live backdrops; names the tile materials
RE_VAR(0x00646224, Backdrop *, g_FadeActive);  // backdrop of the running fade, NULL when idle
RE_VAR_DEF(0x00646224, 0x4, Backdrop *, g_FadeActive);
#define g_FadeRate        RE_GLOBAL(0x00646218, f32)       // alpha units per second
#define g_FadeFullFrames  RE_GLOBAL(0x00646228, u8)        // frames the fade has stayed at full alpha
RE_VAR(0x0064622C, Backdrop *, TheLayer);  // the shared black fade backdrop (Fade_Init)
RE_VAR_DEF(0x0064622C, 0x4, Backdrop *, TheLayer);
#define g_AlphaNameBuf    ((char*)RE_ADDR(0x006461D8))              // 0x40 byte scratch for Backdrop_MakeAlphaName
#define g_BackdropMatName RE_ARRAY(0x005EAEBC, char) // "P____": texture name, byte 1 patched per backdrop
#define g_BackdropMatTmpl RE_ARRAY(0x005EAEAC, char) // "P____": material name template

RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x00569A20, u32, __fastcall, hal_MaterialReload, (u32 idx, HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
RE_FUNC(0x0043D9C4, f32, __cdecl, Math_SmoothStep, (f32 t));
// jpeg.c
RE_FUNC(0x00436520, JpegDec*, __cdecl, JpegDec_Create, (const char* file, const JpegInfo* info, char* err, u32 threadId));
RE_FUNC(0x00436B08, void, __cdecl, JpegDec_Free, (JpegDec* dec));
RE_FUNC(0x0043840B, u32, __cdecl, JpegDec_DecodeStrip, (JpegDec* dec, void* out));

void __cdecl Backdrop_Reload(Backdrop* b, char* name, u32 threadId);

void __cdecl Shadow_Build(LayerPool* pool, ShadowInfo* info, FontLayer* src, s16 w, s16 h, f32 y, u8 flag);
Backdrop* __cdecl Backdrop_Alloc(u16 id, s16 tilesX, s16 tilesY, u32 flags);
char* __cdecl Backdrop_MakeAlphaName(char* name);

#define BD_ASSERT(cond, text, line) FE_ASSERT(cond, text, "backdrop.c", line)

// 0042838d: one backdrop fewer
void __cdecl Backdrop_Release(void)
{
    g_BackdropCount--;
}
RE_HOOK(0x0042838D, Backdrop_Release);

// 0042839e
FontLayer* __cdecl Backdrop_GetLayer(Backdrop* b)
{
    return b->Layer;
}
RE_HOOK(0x0042839E, Backdrop_GetLayer);

// 004283a9
void __cdecl Backdrop_SetPosition(Backdrop* b, s16 x, s16 y)
{
    b->Layer->x = (f32)x;
    b->Layer->y = (f32)y;
}
RE_HOOK(0x004283A9, Backdrop_SetPosition);

// 004283d9: builds "<name>alpha" in a shared 0x40 byte buffer and returns it (named HasAlphaSuffix
// in the first pass; it appends the suffix, it does not test for it)
char* __cdecl Backdrop_MakeAlphaName(char* name)
{
    strcpy(g_AlphaNameBuf, name);
    strcat(g_AlphaNameBuf, "alpha");
    return g_AlphaNameBuf;
}
RE_HOOK(0x004283D9, Backdrop_MakeAlphaName);

// 0042844c: a blank xsize x ysize (multiples of 64 and 16) backdrop: every tile shares one 4-bit
// white material, tiles 1.. are marked 0xffff in the backdrop's own table.
Backdrop* __cdecl Fade_CreateLayer(s16 xsize, s16 ysize)
{
    HalMaterial mat = {};
    mat.flags = HALMATF_TEXTURED;
    mat.scaleU = 1.0f;
    mat.scaleV = 1.0f;
    memcpy(mat.name, g_BackdropMatTmpl, 6);
    HalTexInfo tex_info = {};
    tex_info.name = g_BackdropMatName;
    tex_info.mipCount = 1;
    tex_info.flags = HALTEX_I4;

    BD_ASSERT((xsize & 63) == 0 && (ysize & 15) == 0, "(xsize&63) == ZERO && (ysize&15)==ZERO", 0x220);
    Backdrop* b = (Backdrop*)gsys_malloc(sizeof(Backdrop), 0);
    BD_ASSERT(b != NULL, "b", 0x224);
    memset(b, 0, sizeof(Backdrop));
    b->tileW = 0x40;
    b->tileH = 0x10;
    b->mipCount = 1;
    b->numTiles = (u32)(xsize / b->tileW);
    b->numTiles *= (u32)(ysize / b->tileH);
    b->MaterialIDs = (u16*)gsys_malloc(b->numTiles * 2, 0);
    BD_ASSERT(b->MaterialIDs != NULL, "b->MaterialIDs", 0x22d);
    FontLayer* l = (FontLayer*)gsys_malloc(sizeof(FontLayer), 0);
    b->Layer = l;
    BD_ASSERT(l != NULL, "l", 0x22f);
    memset(l, 0, sizeof(FontLayer));
    l->tiles = (u16*)gsys_malloc(b->numTiles * 2, 0);
    BD_ASSERT(l->tiles != NULL, "l->map", 0x232);

    s32 blocksize = ((s32)b->tileW * (s32)b->tileH * (s32)b->mipCount) / 2;
    BD_ASSERT((u32)blocksize <= 0x1000, "blocksize <= 4096", 0x236);
    tex_info.width = b->tileW;
    tex_info.height = b->tileH;
    tex_info.mipCount = 1;
    tex_info.alphaPlaneShift = 0;
    tex_info.mip[0] = (u8*)gsys_malloc((u32)blocksize, 0);
    BD_ASSERT(tex_info.mip[0] != NULL, "tex_info.data[0]", 0x23d);
    memset(tex_info.mip[0], 0xff, (u32)blocksize);

    // the material name gets the backdrop index: "P<'A'+n>___"
    g_BackdropMatName[1] = (char)(g_BackdropCount + 0x41);
    mat.name[1] = (char)(g_BackdropCount + 0x41);
    b->MaterialIDs[0] = (u16)hal_MaterialCreateAuto(&mat, &tex_info, 1);
    l->tiles[0] = b->MaterialIDs[0];
    BD_ASSERT(b->MaterialIDs[0] != HAL_MATERR, "b->MaterialIDs[0] != HAL_MATERR", 0x243);
    gsys_free(tex_info.mip[0]);

    l->cols = (u16)(xsize / b->tileW);
    l->rows = (u16)(ysize / b->tileH);
    l->scaleY = 1.0f;
    l->scaleX = 1.0f;
    for (u32 i = 1; i < b->numTiles; i++) {
        l->tiles[i] = l->tiles[0];
        b->MaterialIDs[i] = HAL_MATERR;
    }
    b->index = (u8)g_BackdropCount;
    g_BackdropCount++;
    return b;
}
RE_HOOK(0x0042844C, Fade_CreateLayer);

// 00428840: the shared 64x16 black fade layer (stretched over the screen by Fade_Begin)
void __cdecl Fade_Init(void)
{
    TheLayer = Fade_CreateLayer(0x40, 0x10);
}
RE_HOOK(0x00428840, Fade_Init);

// 00428856: start a fade to black over the screen of `view`;
// `speed` is in alpha-fractions per frame at 30 Hz. Ignored while a fade is running.
void __cdecl Fade_Begin(LayerPool* pool, const HalView* view, f32 speed)
{
    if (g_FadeActive)
        return;
    g_FadeFullFrames = 0;
    g_FadeRate = speed * 30.0f;
    BD_ASSERT(TheLayer != NULL, "TheLayer", 0x26c);
    g_FadeActive = TheLayer;
    FontLayer* l = Backdrop_GetLayer(g_FadeActive);
    l->scaleX = (f32)view->width / 64.0f;
    l->scaleY = (f32)view->height / 16.0f;
    l->x = -((f32)view->width / 2.0f);
    l->y = -((f32)view->height / 2.0f);
    l->fog = -100.0f;                    // depth
    l->flags |= 0x2400000 | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    l->flags |= HALBMP_POINT_FILTER;
    LayerPool_Add(pool, l, 0);
    LayerPool_SetVisible(pool, l, 1);
}
RE_HOOK(0x00428856, Fade_Begin);

// 0042895a
u8 __cdecl Fade_IsActive(void)
{
    return g_FadeActive != NULL;
}
RE_HOOK(0x0042895A, Fade_IsActive);

// 0042896b: raise the fade alpha by rate*dt; returns 1 once it has sat at 255 for more than 10 frames
u8 __cdecl Fade_Update(LayerPool* pool, const HalView* view, f32 dt)
{
    if (!g_FadeActive)
        return 0;
    FontLayer* l = g_FadeActive->Layer;
    f32 a = g_FadeRate * dt + (f32)l->rgba[3];
    if (a < 255.0f) {
        l->rgba[3] = (u8)(s32)a;
        return 0;
    }
    l->rgba[3] = 0xff;
    g_FadeFullFrames++;
    return g_FadeFullFrames > 10;
}
RE_HOOK(0x0042896B, Fade_Update);

// 004289f1: stop the fade and drop the layer from the pool
void __cdecl Fade_End(LayerPool* pool)
{
    if (!g_FadeActive)
        return;
    LayerPool_Remove(pool, g_FadeActive->Layer);
    Backdrop_Release();
    g_FadeActive = NULL;
}
RE_HOOK(0x004289F1, Fade_End);

// 00428a2c: 1 - alpha/255, or 1.0 with no fade
f32 __cdecl Fade_GetProgress(void)
{
    if (!g_FadeActive)
        return 1.0f;
    return 1.0f - (f32)g_FadeActive->Layer->rgba[3] / 255.0f;
}
RE_HOOK(0x00428A2C, Fade_GetProgress);

// 00428a6d, 00428a72
void __cdecl Frontend_NoOp1(void) {}
RE_HOOK(0x00428A6D, Frontend_NoOp1);
void __cdecl Frontend_NoOp2(void) {}
RE_HOOK(0x00428A72, Frontend_NoOp2);

// 00428a77: Backdrop_Reload on the game thread
u8 __cdecl Backdrop_ReloadMasked(Backdrop* b, char* name)
{
    Backdrop_Reload(b, name, g_GameThreadId);
    return 0;
}
RE_HOOK(0x00428A77, Backdrop_ReloadMasked);

// 00428a94
u8 __cdecl Frontend_ClearByte(u8* p)
{
    *p = 0;
    return 1;
}
RE_HOOK(0x00428A94, Frontend_ClearByte);

// 00428ff4
void __cdecl Shadow_Update(LayerPool* pool, void* a, Backdrop* b, f32 t)
{
    Shadow_UpdateLayers(pool, a, &b->shadow, t);
}
RE_HOOK(0x00428FF4, Shadow_Update);

// 00427c52: take the first dst->numTiles tile material ids of `src` starting at tile `first`
void __cdecl Backdrop_CopyTileIds(Backdrop* dst, Backdrop* src, u32 first)
{
    for (u32 i = 0; i < dst->numTiles; i++) {
        dst->MaterialIDs[i] = src->MaterialIDs[i + (first & 0xffff)];
        dst->Layer->tiles[i] = dst->MaterialIDs[i];
    }
}
RE_HOOK(0x00427C52, Backdrop_CopyTileIds);

// 0042792d: backdrop shell for the JPEG loader: Backdrop plus a 0x10 byte BackdropInfo (id at +0)
Backdrop* __cdecl Backdrop_Alloc(u16 id, s16 tilesX, s16 tilesY, u32 flags)
{
    Backdrop* b = (Backdrop*)gsys_malloc(sizeof(Backdrop), 0);
    BD_ASSERT(b != NULL, "b", 0x11e);
    memset(b, 0, sizeof(Backdrop));
    b->Image = (BackdropInfo*)gsys_malloc(0x10, 0);
    BD_ASSERT(b->Image != NULL, "b->Image", 0x122);
    memset(b->Image, 0, 0x10);
    b->Image->id = id;
    b->flags = flags;
    b->tileW = (u16)tilesX;
    b->tileH = (u16)tilesY;
    b->index = (u8)g_BackdropCount;
    g_BackdropCount++;
    return b;
}
RE_HOOK(0x0042792D, Backdrop_Alloc);

// 0042792d..: JPEG tile loading --------------------------------------------------------------

#define ShadowLR_Mat RE_GLOBAL(0x0064621C, u16)   // "GRAD1A" material (left/right shadow edge)
#define ShadowTD_Mat RE_GLOBAL(0x006461D0, u16)   // "GRAD2A" material (top/bottom shadow edge)

// tile mip count of a backdrop image id (2: 4, 3: 8, 4: 1, 5: 2; other ids keep it)
static void Backdrop_SetMipCount(Backdrop* b)
{
    switch (b->Image->id) {
    case 2: b->mipCount = 4; break;
    case 3: b->mipCount = 8; break;
    case 4: b->mipCount = 1; break;
    case 5: b->mipCount = 2; break;
    }
}

// 004271e9: open "backdrop/<name>" (and its "<name>alpha" companion) and prepare the decode state.
// On the first call for a Backdrop (Image->tileW == 0) it also sizes the tile tables and the layer.
void __cdecl Backdrop_OpenImages(Backdrop* b, BackdropLoadState* r, char* name, u32 threadId)
{
    JpegInfo ji;
    char path[48];
    char err[4];

    ji.tileW = b->tileW;
    ji.tileH = b->tileH;
    ji.offX = b->offX;
    ji.offY = b->offY;
    ji.mode = b->Image->id;
    ji.allocFlags = 0;
    ji.flags = 0x50;
    if (b->offX != 0 && b->offY != 0)
        ji.flags = 0xd0;
    sprintf(path, "backdrop/%s", name);
    r->d = JpegDec_Create(path, &ji, err, threadId);
    BD_ASSERT(r->d != NULL, "r->d", 0x95);

    if (b->Image->tileW == 0) {
        b->Image->tileW = r->d->width;
        b->Image->tileH = r->d->height;
        Backdrop_SetMipCount(b);
        b->numTiles = (((s32)b->Image->tileW - 1 + (s32)b->tileW) / (s32)b->tileW) *
                      (((s32)b->Image->tileH - 1 + (s32)b->tileH) / (s32)b->tileH);
        b->MaterialIDs = (u16*)gsys_malloc(b->numTiles << 1, 0);
        BD_ASSERT(b->MaterialIDs != NULL, "b->MaterialIDs", 0xa6);
        for (u32 i = 0; i < b->numTiles; i++)
            b->MaterialIDs[i] = HAL_MATERR;
        if (!b->Layer) {
            b->Layer = (FontLayer*)gsys_malloc(sizeof(FontLayer), 0);
            BD_ASSERT(b->Layer != NULL, "b->Layer", 0xac);
            memset(b->Layer, 0, sizeof(FontLayer));
        }
        FontLayer* l = b->Layer;
        l->tiles = (u16*)gsys_malloc(b->numTiles << 1, 0);
        BD_ASSERT(l->tiles != NULL, "l->map", 0xb1);
        l->cols = (u16)(r->d->width / b->tileW);
        l->rows = (u16)(r->d->height / b->tileH);
        l->scaleX = 1.0f;
        l->scaleY = 1.0f;
        l->rgba[0] = l->rgba[1] = l->rgba[2] = l->rgba[3] = 0xff;
    }

    strcpy(r->matName, "P____");
    strcpy(r->texName, "Q_____");
    r->matName[1] = (char)(b->index + 'A');
    r->texName[1] = (char)(b->index + 'A');
    memset(&r->mat, 0, sizeof(r->mat));
    memset(&r->tex_info, 0, sizeof(r->tex_info));
    strcpy(r->mat.name, r->matName);
    r->tex_info.name = r->texName;
    r->tex_info.width = b->tileW;
    r->tex_info.height = b->tileH;
    r->tex_info.mipCount = 1;
    r->tex_info.flags = b->Image->id;
    if (b->flags & (BACKDROPF_ALPHA4 | BACKDROPF_ALPHA8)) {
        if (b->flags & BACKDROPF_ALPHA4) {
            r->tex_info.flags |= HALTEXF_ALPHAPLANE4;
            ji.mode = 4;
        }
        if (b->flags & BACKDROPF_ALPHA8) {
            r->tex_info.flags |= HALTEXF_ALPHAPLANE8;
            ji.mode = 5;
        }
        ji.tileW = (u16)((s32)b->tileW >> 1);
        ji.tileH = (u16)((s32)b->tileH >> 1);
        r->tex_info.alphaPlaneShift = 1;
        r->d_a = JpegDec_Create(Backdrop_MakeAlphaName(path), &ji, err, threadId);
        BD_ASSERT(r->d_a != NULL, "r->d_a", 0xd7);
    }

    u32 alphaSize = 0;
    if (b->flags & (BACKDROPF_ALPHA4 | BACKDROPF_ALPHA8))
        alphaSize = (u32)(((s32)b->tileW * (s32)b->tileH) >> 2);
    r->tex_info.mip[0] = (u8*)gsys_malloc((u32)((s32)b->tileW * (s32)b->tileH * (s32)b->mipCount) / 2, 0);
    BD_ASSERT(r->tex_info.mip[0] != NULL, "r->tex_info.data[0]", 0xe0);
    if (b->flags & (BACKDROPF_ALPHA4 | BACKDROPF_ALPHA8)) {
        r->tex_info.mip[1] = (u8*)gsys_malloc(alphaSize, 0);
        BD_ASSERT(r->tex_info.mip[1] != NULL, "r->tex_info.data[1]", 0xe3);
    }
    r->curr_tile = 0;
}
RE_HOOK(0x004271E9, Backdrop_OpenImages);

// 00427766: decode the next `numTiles` tiles of each image into materials
void __cdecl Backdrop_DecodeTiles(Backdrop* b, BackdropLoadState* r, u32 numTiles)
{
    for (u32 i = 0; i < (numTiles & 0xffff); i++) {
        sprintf(r->mat.name + 2, "%03ld", (long)r->curr_tile);
        sprintf(r->texName + 2, "%03ld", (long)r->curr_tile);
        JpegDec_DecodeStrip(r->d, r->tex_info.mip[0]);
        if (b->flags & (BACKDROPF_ALPHA4 | BACKDROPF_ALPHA8))
            JpegDec_DecodeStrip(r->d_a, r->tex_info.mip[1]);
        u16 id;
        if (b->MaterialIDs[r->curr_tile] == HAL_MATERR)
            id = (u16)hal_MaterialCreateAuto(&r->mat, &r->tex_info, 0);
        else
            id = (u16)hal_MaterialReload(b->MaterialIDs[r->curr_tile], &r->mat, &r->tex_info, 0);
        b->MaterialIDs[r->curr_tile] = id;
        BD_ASSERT(b->MaterialIDs[r->curr_tile] != HAL_MATERR, "b->MaterialIDs[r->curr_tile] != HAL_MATERR", 0xfb);
        b->Layer->tiles[r->curr_tile] = b->MaterialIDs[r->curr_tile];
        r->curr_tile++;
    }
}
RE_HOOK(0x00427766, Backdrop_DecodeTiles);

// 004278e5
void __cdecl Backdrop_CloseImages(Backdrop* b, BackdropLoadState* st)
{
    if (b->flags & (BACKDROPF_ALPHA4 | BACKDROPF_ALPHA8)) {
        gsys_free(st->tex_info.mip[1]);
        JpegDec_Free(st->d_a);
    }
    gsys_free(st->tex_info.mip[0]);
    JpegDec_Free(st->d);
}
RE_HOOK(0x004278E5, Backdrop_CloseImages);

// 0042719f: re-decode the tiles of an existing backdrop from another image
void __cdecl Backdrop_Reload(Backdrop* b, char* name, u32 threadId)
{
    BackdropLoadState st[2];                    // the original reserves 0x78 bytes
    Backdrop_OpenImages(b, st, name, threadId);
    Backdrop_DecodeTiles(b, st, (u16)b->numTiles);
    Backdrop_CloseImages(b, st);
}
RE_HOOK(0x0042719F, Backdrop_Reload);

// 00427070: allocate a Backdrop and decode all its tiles from the JPEG named `name`
Backdrop* __cdecl Backdrop_Load(char* name, s32 mode, s16 tileW, s16 tileH, void* palette, u32 threadId)
{
    BackdropLoadState st[2];
    Backdrop* b = Backdrop_Alloc((u16)mode, tileW, tileH, (u32)(uintptr_t)palette);
    Backdrop_OpenImages(b, st, name, threadId);
    Backdrop_DecodeTiles(b, st, (u16)b->numTiles);
    FontLayer* l = b->Layer;
    l->cols = (u16)((s32)st->d->width / (s32)tileW);
    l->rows = (u16)((s32)st->d->height / (s32)tileH);
    l->scaleX = 1.0f;
    l->scaleY = 1.0f;
    l->rgba[0] = l->rgba[1] = l->rgba[2] = l->rgba[3] = 0xff;
    for (u32 i = 0; i < b->numTiles; i++)
        l->tiles[i] = b->MaterialIDs[i];
    Backdrop_CloseImages(b, st);
    return b;
}
RE_HOOK(0x00427070, Backdrop_Load);

// 004279f6: a sub-rectangle (a x b at x,y) backdrop that shares the source's tile materials
Backdrop* __cdecl Backdrop_CreateSub(Backdrop* src, u16 a, u16 bh, u32 flags, u16 x, u16 y)
{
    Backdrop* b = Backdrop_Alloc(src->Image->id, (s16)src->tileW, (s16)src->tileH, flags);
    g_BackdropCount--;
    b->index = src->index;
    b->Image->tileW = a;
    b->Image->tileH = bh;
    b->offX = x;
    b->offY = y;
    Backdrop_SetMipCount(b);
    b->numTiles = (((s32)b->Image->tileW - 1 + (s32)b->tileW) / (s32)b->tileW) *
                  (((s32)b->Image->tileH - 1 + (s32)b->tileH) / (s32)b->tileH);
    b->MaterialIDs = (u16*)gsys_malloc(b->numTiles << 1, 0);
    BD_ASSERT(b->MaterialIDs != NULL, "b->MaterialIDs", 0x14e);
    b->Layer = (FontLayer*)gsys_malloc(sizeof(FontLayer), 0);
    BD_ASSERT(b->Layer != NULL, "b->Layer", 0x152);
    memset(b->Layer, 0, sizeof(FontLayer));
    FontLayer* l = b->Layer;
    l->tiles = (u16*)gsys_malloc(b->numTiles << 1, 0);
    BD_ASSERT(l->tiles != NULL, "l->map", 0x156);
    l->cols = (u16)((u32)a / (u32)b->tileW);
    l->rows = (u16)((u32)bh / (u32)b->tileH);
    l->scaleX = 1.0f;
    l->scaleY = 1.0f;
    l->rgba[0] = l->rgba[1] = l->rgba[2] = l->rgba[3] = 0xff;
    return b;
}
RE_HOOK(0x004279F6, Backdrop_CreateSub);

// 00427cbc: backdrop whose tiles are cut from a pre-baked image resource "backdrop/<name>" (palette +
// raw pixels, via Data_Load). `mode` != 0 adds the intensity-alpha flag 0x2000. The resource is freed
// again once every tile has a material.
Backdrop* __cdecl Backdrop_CreateBlank(const char* name, u16 width, u16 height, s8 mode)
{
    Backdrop* b = (Backdrop*)gsys_malloc(sizeof(Backdrop), 0);
    BD_ASSERT(b != NULL, "b", 0x17d);
    memset(b, 0, sizeof(Backdrop));
    char path[64];
    sprintf(path, "backdrop/%s", name);
    b->Image = (BackdropInfo*)Data_Load(path);
    BD_ASSERT(b->Image != NULL, "b->Image", 0x182);
    b->flags = 0;
    b->tileW = width;
    b->tileH = height;
    b->index = (u8)g_BackdropCount;
    g_BackdropCount++;
    s32 palEntries = 0x100;
    b->mipCount = 2;
    if ((b->Image->id & 0xf) == 0) {
        b->mipCount = 1;
        palEntries = 0x10;
    }
    if ((b->Image->id & 0xf) == 2)
        b->mipCount = 4;
    if ((b->Image->id & 0xf) == 3)
        b->mipCount = 8;
    b->numTiles = ((s32)b->Image->tileW - 1 + (s32)b->tileW) / (s32)b->tileW;
    b->numTiles = b->numTiles * (((s32)b->Image->tileH - 1 + (s32)b->tileH) / (s32)b->tileH);
    b->MaterialIDs = (u16*)gsys_malloc(b->numTiles << 1, 0);
    BD_ASSERT(b->MaterialIDs != NULL, "b->MaterialIDs", 0x196);
    for (u32 i = 0; i < b->numTiles; i++)
        b->MaterialIDs[i] = HAL_MATERR;
    FontLayer* l = (FontLayer*)gsys_malloc(sizeof(FontLayer), 0);
    b->Layer = l;
    BD_ASSERT(b->Layer != NULL, "b->Layer", 0x199);
    memset(b->Layer, 0, sizeof(FontLayer));
    b->Layer->tiles = (u16*)gsys_malloc(b->numTiles << 1, 0);
    BD_ASSERT(b->Layer->tiles != NULL, "b->Layer->map", 0x19c);

    char matName[8], texName[8];
    strcpy(matName, "P____");
    strcpy(texName, "Q_____");
    matName[1] = (char)(b->index + 'A');
    texName[1] = (char)(b->index + 'A');
    HalMaterial mat;
    HalTexInfo tex_info;
    memset(&mat, 0, sizeof(mat));
    memset(&tex_info, 0, sizeof(tex_info));
    strcpy(mat.name, matName);
    tex_info.name = texName;
    tex_info.width = b->tileW;
    tex_info.height = b->tileH;
    tex_info.mipCount = 1;
    tex_info.flags = (u16)(b->Image->id | (mode != 0 ? HALTEXF_INTENSITY_A : 0));
    tex_info.palette = (u8*)((u32*)b->Image->unk_08 + 1);
    tex_info.mip[0] = (u8*)gsys_malloc((u32)((s32)b->tileW * (s32)b->tileH * (s32)b->mipCount) / 2, 0);
    BD_ASSERT(tex_info.mip[0] != NULL, "tex_info.data[0]", 0x1b0);

    // pixel data follows the palette (3 or 4 bytes per entry) for the paletted kinds
    u8* pixels = (u8*)b->Image->unk_08 + (((b->Image->id & 0x8000) != 0) + 3) * palEntries + 4;
    u32 kind = b->Image->id & 0xf;
    if (kind == 4 || kind == 5 || kind == 2 || kind == 3)
        pixels = (u8*)((u32*)b->Image->unk_08 + 1);

    for (u32 i = 0; i < b->numTiles; i++) {
        sprintf(mat.name + 2, "%03ld", (long)i);
        sprintf(tex_info.name + 2, "%03ld", (long)i);
        u32 perRow = (u32)b->Image->tileW / (u32)b->tileW;
        u32 col = i % perRow;
        u32 row = i / perRow;
        u16 tw = b->tileW, th = b->tileH, iw = b->Image->tileW, mips = b->mipCount;
        for (u32 y = 0; y < b->tileH; y++) {
            hal_MemCopy(tex_info.mip[0] + ((y * b->tileW * (u32)b->mipCount) >> 1),
                        pixels + (((col * tw + row * th * (u32)iw) * (u32)mips) >> 1) +
                            ((y * b->Image->tileW * (u32)b->mipCount) >> 1),
                        (u32)((s32)b->tileW * (s32)b->mipCount) / 2);
        }
        l->tiles[i] = (u16)hal_MaterialCreateAuto(&mat, &tex_info, 1);
        b->MaterialIDs[i] = l->tiles[i];
        BD_ASSERT(b->MaterialIDs[i] != HAL_MATERR, "b->MaterialIDs[i] != HAL_MATERR", 0x1c7);
    }
    gsys_free(tex_info.mip[0]);
    l->cols = (u16)(b->Image->tileW / b->tileW);
    l->rows = (u16)(b->Image->tileH / b->tileH);
    l->scaleX = 1.0f;
    l->scaleY = 1.0f;
    l->rgba[0] = l->rgba[1] = l->rgba[2] = l->rgba[3] = 0xff;
    gsys_free(b->Image);
    b->Image = NULL;
    return b;
}
RE_HOOK(0x00427CBC, Backdrop_CreateBlank);

// 00428aa1: the two 8-bit alpha gradients ("GRAD1A" 64x8, "GRAD2A" 8x64) used by drop shadows. The
// ramp is smoothstep(i/64) * 1746 clamped to `scale` (an alpha value, so at most 255).
void __cdecl Shadow_CreateMaterials(f32 scale)
{
    u8 opaque[512];
    u8 alphaLR[512];
    u8 alphaTD[512];
    HalMaterial matLR = {};
    HalMaterial matTD = {};
    HalTexInfo texLR = {};
    HalTexInfo texTD = {};

    matLR.flags = HALMATF_TEXTURED;
    matLR.scaleU = 1.0f;
    matLR.scaleV = 1.0f;
    memcpy(matLR.name, (const void*)RE_ADDR(0x005EB13C), 6);
    matTD.flags = HALMATF_TEXTURED;
    matTD.scaleU = 1.0f;
    matTD.scaleV = 1.0f;
    memcpy(matTD.name, (const void*)RE_ADDR(0x005EB14C), 6);
    texLR.name = "GRAD1A";
    texLR.width = 0x40;
    texLR.height = 8;
    texLR.mipCount = 1;
    texLR.flags = HALTEX_I8 | HALTEXF_ALPHAPLANE8;
    texTD.name = "GRAD2A";
    texTD.width = 8;
    texTD.height = 0x40;
    texTD.mipCount = 1;
    texTD.flags = HALTEX_I8 | HALTEXF_ALPHAPLANE8;
    for (u32 i = 0; i < 0x40; i++) {
        for (u32 j = 0; j < 8; j++) {
            opaque[j + i * 8] = 0xff;
            f32 v = Math_SmoothStep((f32)i / 64.0f) * 1746.0f;
            if (scale < v)
                v = scale;
            alphaTD[j + i * 8] = (u8)(s32)v;
            alphaLR[i + j * 0x40] = (u8)(s32)v;
        }
    }
    texTD.mip[0] = opaque;
    texTD.mip[1] = alphaTD;
    texLR.mip[0] = opaque;
    texLR.mip[1] = alphaLR;
    ShadowLR_Mat = (u16)hal_MaterialCreateAuto(&matLR, &texLR, 1);
    BD_ASSERT(ShadowLR_Mat != HAL_MATERR, "ShadowLR_Mat != HAL_MATERR", 0x365);
    ShadowTD_Mat = (u16)hal_MaterialCreateAuto(&matTD, &texTD, 1);
    BD_ASSERT(ShadowTD_Mat != HAL_MATERR, "ShadowTD_Mat != HAL_MATERR", 0x367);
}
RE_HOOK(0x00428AA1, Shadow_CreateMaterials);

// 00428e4f
void __cdecl Shadow_Create(LayerPool* pool, Backdrop* b, f32 y, u8 flag)
{
    ShadowInfo* info = &b->shadow;
    FontLayer* src = Backdrop_GetLayer(b);
    Shadow_Build(pool, info, src, (s16)b->Image->tileW, (s16)b->Image->tileH, y, flag);
}
RE_HOOK(0x00428E4F, Shadow_Create);

// 00428ea3: the two shadow layers (left/right edge, top/bottom edge) of the rectangle w x h cast by `src`
void __cdecl Shadow_Build(LayerPool* pool, ShadowInfo* info, FontLayer* src, s16 w, s16 h, f32 y, u8 flag)
{
    BD_ASSERT(info->ShadowLayers[0] == NULL, "info->ShadowLayers[0] == NULL", 0x380);
    BD_ASSERT(info->ShadowLayers[1] == NULL, "info->ShadowLayers[1] == NULL", 0x381);
    FontLayer* l1 = (FontLayer*)gsys_malloc(sizeof(FontLayer), 0);
    info->ShadowLayers[0] = l1;
    FontLayer* l2 = (FontLayer*)gsys_malloc(sizeof(FontLayer), 0);
    info->ShadowLayers[1] = l2;
    BD_ASSERT(l1 != NULL && l2 != NULL, "l1 && l2", 0x385);
    memset(l1, 0, sizeof(FontLayer));
    memset(l2, 0, sizeof(FontLayer));
    info->depth = y;
    info->src = src;
    info->w = (u16)w;
    info->h = (u16)h;
    l1->tiles = &ShadowLR_Mat;
    l2->tiles = &ShadowTD_Mat;
    l2->rows = 1;
    l2->cols = 1;
    l1->rows = 1;
    l1->cols = 1;
    l2->flags = HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR | HALBMP_POINT_FILTER;
    l1->flags = HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR | HALBMP_POINT_FILTER;
    LayerPool_Add(pool, l1, flag);
    LayerPool_Add(pool, l2, flag);
}
RE_HOOK(0x00428EA3, Shadow_Build);

// 0042901d: size/position the two shadow layers from the source layer (offset by t) and mirror its alpha
void __cdecl Shadow_UpdateLayers(LayerPool* pool, void* a, ShadowInfo* info, f32 t)
{
    FontLayer* l = info->ShadowLayers[0];
    FontLayer* l2 = info->ShadowLayers[1];
    FontLayer* src = info->src;

    l->scaleX = ((f32)info->w + info->depth) / 64.0f;
    l->scaleY = info->depth / 8.0f;
    l2->scaleX = info->depth / 8.0f;
    l2->scaleY = ((0.0f * info->depth) / 2.0f + (f32)info->h) / 64.0f;
    l->scaleX = l->scaleX * src->scaleX;
    l2->scaleX = l2->scaleX * src->scaleX;
    l->scaleY = l->scaleY * src->scaleY;
    l2->scaleY = l2->scaleY * src->scaleY;
    l->x = src->x + t;
    l->y = src->y + t + (f32)info->h * src->scaleY;
    l2->x = src->x + t + (f32)info->w * src->scaleX;
    l2->y = src->y + t;
    l2->rgba[3] = src->rgba[3];
    l->rgba[3] = l2->rgba[3];
    u8 visible = 0;
    if (l->rgba[3] != 0)
        visible = LayerPool_GetVisible(pool, src);
    LayerPool_SetVisible((LayerPool*)a, l, visible);
    LayerPool_SetVisible((LayerPool*)a, l2, visible);
}
RE_HOOK(0x0042901D, Shadow_UpdateLayers);
