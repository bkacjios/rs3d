// frontend/backdrop.c: full-screen backdrops (a grid of 64x16 tile materials drawn as one FontLayer)
// and the black fade layer built on the same structure. The JPEG-loading half of the file
// (Backdrop_Load and friends) is still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\backdrop.c.
#include "frontend/common.h"
#include <string.h>

#define g_BackdropCount   RE_GLOBAL(0x00646220, s8)        // live backdrops; names the tile materials
#define g_FadeActive      RE_GLOBAL(0x00646224, Backdrop*) // backdrop of the running fade, NULL when idle
#define g_FadeRate        RE_GLOBAL(0x00646218, f32)       // alpha units per second
#define g_FadeFullFrames  RE_GLOBAL(0x00646228, u8)        // frames the fade has stayed at full alpha
#define g_FadeBase        RE_GLOBAL(0x0064622C, Backdrop*) // the shared black fade backdrop (Fade_Init)
#define g_AlphaNameBuf    ((char*)0x006461D8)              // 0x40 byte scratch for Backdrop_MakeAlphaName
#define g_BackdropMatName RE_ARRAY(0x005EAEBC, char) // "P____": texture name, byte 1 patched per backdrop
#define g_BackdropMatTmpl RE_ARRAY(0x005EAEAC, char) // "P____": material name template

RE_FUNC(0x0042719F, void, __cdecl, Backdrop_Reload, (Backdrop* b, char* name, u32 threadId));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));

#define BD_ASSERT(cond, text, line) FRONTEND_ASSERT(cond, text, "backdrop.c", line)

// 0042838d: one backdrop fewer
void __cdecl Backdrop_Release(void)
{
    g_BackdropCount--;
}
RE_HOOK(0x0042838D, Backdrop_Release);

// 0042839e
FontLayer* __cdecl Backdrop_GetLayer(Backdrop* b)
{
    return b->layer;
}
RE_HOOK(0x0042839E, Backdrop_GetLayer);

// 004283a9
void __cdecl Backdrop_SetPosition(Backdrop* b, s16 x, s16 y)
{
    b->layer->x = (f32)x;
    b->layer->y = (f32)y;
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
    mat.flags = 1;
    mat.scaleU = 1.0f;
    mat.scaleV = 1.0f;
    memcpy(mat.name, g_BackdropMatTmpl, 6);
    HalTexInfo tex = {};
    tex.name = g_BackdropMatName;
    tex.mipCount = 1;
    tex.flags = HALTEX_I4;

    BD_ASSERT((xsize & 63) == 0 && (ysize & 15) == 0, "(xsize&63) == ZERO && (ysize&15)==ZERO", 0x220);
    Backdrop* b = (Backdrop*)gsys_malloc(0x38, 0);
    BD_ASSERT(b != NULL, "b", 0x224);
    memset(b, 0, 0x38);
    b->tileW = 0x40;
    b->tileH = 0x10;
    b->mipCount = 1;
    b->numTiles = (u32)(xsize / b->tileW);
    b->numTiles *= (u32)(ysize / b->tileH);
    b->tileMaterials = (u16*)gsys_malloc(b->numTiles * 2, 0);
    BD_ASSERT(b->tileMaterials != NULL, "b->MaterialIDs", 0x22d);
    FontLayer* l = (FontLayer*)gsys_malloc(0x30, 0);
    b->layer = l;
    BD_ASSERT(l != NULL, "l", 0x22f);
    memset(l, 0, 0x30);
    l->materials = (u16*)gsys_malloc(b->numTiles * 2, 0);
    BD_ASSERT(l->materials != NULL, "l->map", 0x232);

    s32 blockSize = ((s32)b->tileW * (s32)b->tileH * (s32)b->mipCount) / 2;
    BD_ASSERT((u32)blockSize <= 0x1000, "blocksize <= 4096", 0x236);
    tex.width = b->tileW;
    tex.height = b->tileH;
    tex.mipCount = 1;
    tex.alphaPlaneShift = 0;
    tex.mip[0] = (u8*)gsys_malloc((u32)blockSize, 0);
    BD_ASSERT(tex.mip[0] != NULL, "tex_info.data[0]", 0x23d);
    memset(tex.mip[0], 0xff, (u32)blockSize);

    // the material name gets the backdrop index: "P<'A'+n>___"
    g_BackdropMatName[1] = (char)(g_BackdropCount + 0x41);
    mat.name[1] = (char)(g_BackdropCount + 0x41);
    b->tileMaterials[0] = (u16)hal_MaterialCreateAuto(&mat, &tex, 1);
    l->materials[0] = b->tileMaterials[0];
    BD_ASSERT(b->tileMaterials[0] != 0xffff, "b->MaterialIDs[0] != HAL_MATERR", 0x243);
    gsys_free(tex.mip[0]);

    l->numChars = (u16)(xsize / b->tileW);
    l->unk_0a = (u16)(ysize / b->tileH);
    l->scaleY = 1.0f;
    l->scaleX = 1.0f;
    for (u32 i = 1; i < b->numTiles; i++) {
        l->materials[i] = l->materials[0];
        b->tileMaterials[i] = 0xffff;
    }
    b->index = (u8)g_BackdropCount;
    g_BackdropCount++;
    return b;
}
RE_HOOK(0x0042844C, Fade_CreateLayer);

// 00428840: the shared 64x16 black fade layer (stretched over the screen by Fade_Begin)
void __cdecl Fade_Init(void)
{
    g_FadeBase = Fade_CreateLayer(0x40, 0x10);
}
RE_HOOK(0x00428840, Fade_Init);

// 00428856: start a fade to black over the screen (screen+0x10/+0x14 = width/height as s32);
// `speed` is in alpha-fractions per frame at 30 Hz. Ignored while a fade is running.
void __cdecl Fade_Begin(LayerPool* pool, const s32* screen, f32 speed)
{
    if (g_FadeActive)
        return;
    g_FadeFullFrames = 0;
    g_FadeRate = speed * 30.0f;
    BD_ASSERT(g_FadeBase != NULL, "TheLayer", 0x26c);
    g_FadeActive = g_FadeBase;
    FontLayer* l = Backdrop_GetLayer(g_FadeActive);
    l->scaleX = (f32)screen[4] / 64.0f;
    l->scaleY = (f32)screen[5] / 16.0f;
    l->x = -((f32)screen[4] / 2.0f);
    l->y = -((f32)screen[5] / 2.0f);
    l->unk_20 = 0xc2c80000;                 // -100.0f (depth)
    l->flags |= 0x2400003;
    l->flags |= 0x20;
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
u8 __cdecl Fade_Update(u32 unused0, u32 unused1, f32 dt)
{
    if (!g_FadeActive)
        return 0;
    FontLayer* l = g_FadeActive->layer;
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
    LayerPool_Remove(pool, g_FadeActive->layer);
    Backdrop_Release();
    g_FadeActive = NULL;
}
RE_HOOK(0x004289F1, Fade_End);

// 00428a2c: 1 - alpha/255, or 1.0 with no fade
f32 __cdecl Fade_GetProgress(void)
{
    if (!g_FadeActive)
        return 1.0f;
    return 1.0f - (f32)g_FadeActive->layer->rgba[3] / 255.0f;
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
    Backdrop_Reload(b, name, RE_GLOBAL(0x00704FF0, u32));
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

RE_FUNC(0x0042901D, void, __cdecl, Shadow_UpdateLayers, (LayerPool* pool, void* a, ShadowInfo* info, f32 t));

// 00428ff4: a backdrop's shadow info sits at +0x20
void __cdecl Shadow_Update(LayerPool* pool, void* a, Backdrop* b, f32 t)
{
    Shadow_UpdateLayers(pool, a, (ShadowInfo*)((u8*)b + 0x20), t);
}
RE_HOOK(0x00428FF4, Shadow_Update);

// 00427c52: take the first dst->numTiles tile material ids of `src` starting at tile `first`
void __cdecl Backdrop_CopyTileIds(Backdrop* dst, Backdrop* src, u32 first)
{
    for (u32 i = 0; i < dst->numTiles; i++) {
        dst->tileMaterials[i] = src->tileMaterials[i + (first & 0xffff)];
        dst->layer->materials[i] = dst->tileMaterials[i];
    }
}
RE_HOOK(0x00427C52, Backdrop_CopyTileIds);

// 0042792d: backdrop shell for the JPEG loader: Backdrop plus a 0x10 byte BackdropInfo (id at +0)
Backdrop* __cdecl Backdrop_Alloc(u16 id, s16 tilesX, s16 tilesY, u32 flags)
{
    Backdrop* b = (Backdrop*)gsys_malloc(0x38, 0);
    BD_ASSERT(b != NULL, "b", 0x11e);
    memset(b, 0, 0x38);
    b->info = (BackdropInfo*)gsys_malloc(0x10, 0);
    BD_ASSERT(b->info != NULL, "b->Image", 0x122);
    memset(b->info, 0, 0x10);
    b->info->id = id;
    b->flags = flags;
    b->tileW = (u16)tilesX;
    b->tileH = (u16)tilesY;
    b->index = (u8)g_BackdropCount;
    g_BackdropCount++;
    return b;
}
RE_HOOK(0x0042792D, Backdrop_Alloc);
