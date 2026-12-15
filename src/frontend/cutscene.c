// frontend/cutscene.c: the in-engine cutscene player. Only the small helpers are ported so far
// (its own copy of the fade layer, world/resource teardown); Cutscene_Play (00429778) and the
// scene builders are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\cutscene.c.
#include "frontend/common.h"
#include <string.h>

#define g_CutsceneFadeCount RE_GLOBAL(0x006477A8, s8)        // fade layers created so far (names the materials)
#define g_CutsceneFadeRate  RE_GLOBAL(0x006467A8, f32)       // alpha units per second
#define g_CutsceneFadeFull  RE_GLOBAL(0x006477B0, u8)        // frames spent at full alpha
#define g_CutsceneFade      RE_GLOBAL(0x006477AC, Backdrop*) // running fade, NULL when idle
#define g_CutsceneFadeName  RE_ARRAY(0x005EE7FC, char)       // "P____": texture name (byte 1 patched)
#define g_CutsceneMatName   RE_ARRAY(0x005EE7EC, char)       // "P____": material name template
#define g_LevelResGroup     RE_GLOBAL(0x007051F0, s32)

RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x004D8A11, void, __cdecl, World_Shutdown, (void));
RE_FUNC(0x0048CE2C, void, __cdecl, TextRes_Free, (void));
RE_FUNC(0x00586D40, u8, __stdcall, gsys_UnregisterResource, (s32 group));

#define CS_ASSERT(cond, text, line) FRONTEND_ASSERT(cond, text, "cutscene.c", line)

// 0042a0a8: returns a stored word (unused, first of two stubs)
u32 __cdecl Cutscene_NoOp(void)
{
    return RE_GLOBAL(0x00647624, u32);
}
RE_HOOK(0x0042A0A8, Cutscene_NoOp);

// 0042a460
void __cdecl Cutscene_NoOp2(void) {}
RE_HOOK(0x0042A460, Cutscene_NoOp2);

// 0042a719
void __cdecl Cutscene_ShutdownWorld(void)
{
    Speech_Shutdown();
    World_Shutdown();
}
RE_HOOK(0x0042A719, Cutscene_ShutdownWorld);

// 0042ddf2: free the text, drop every resource group, restore the saved AppDescriptor
void __cdecl Cutscene_ReleaseResources(void)
{
    TextRes_Free();
    gsys_UnregisterResource(g_LevelResGroup);
    gsys_UnregisterResource(-1);
    hal_MemCopy((void*)0x005F8898, (const void*)0x006474E8, 0x4c);
}
RE_HOOK(0x0042DDF2, Cutscene_ReleaseResources);

// 0043266f
FontLayer* __cdecl Cutscene_GetBackdropLayer(Backdrop* b)
{
    return b->layer;
}
RE_HOOK(0x0043266F, Cutscene_GetBackdropLayer);

// 00432753: copy of Fade_CreateLayer for the cutscene. Differences: RGBA16 material (4 "mips"
// worth of data, no size assert), tile counts rounded up, allocations tagged 0x100.
Backdrop* __cdecl Cutscene_CreateFadeLayer(s16 xsize, s16 ysize)
{
    HalMaterial mat = {};
    mat.flags = 1;
    mat.scaleU = 1.0f;
    mat.scaleV = 1.0f;
    memcpy(mat.name, g_CutsceneMatName, 6);
    HalTexInfo tex = {};
    tex.name = g_CutsceneFadeName;
    tex.mipCount = 1;
    tex.flags = HALTEX_RGBA16;

    CS_ASSERT((xsize & 63) == 0 && (ysize & 15) == 0, "(xsize&63) == ZERO && (ysize&15)==ZERO", 0x11cd);
    Backdrop* b = (Backdrop*)gsys_malloc(0x38, 0x100);
    CS_ASSERT(b != NULL, "b", 0x11d1);
    memset(b, 0, 0x38);
    b->tileW = 0x40;
    b->tileH = 0x10;
    b->mipCount = 4;
    b->numTiles = (u32)((s32)xsize + b->tileW - 1) / b->tileW;
    b->numTiles *= (u32)((s32)ysize + b->tileH - 1) / b->tileH;
    b->tileMaterials = (u16*)gsys_malloc(b->numTiles * 2, 0x100);
    CS_ASSERT(b->tileMaterials != NULL, "b->MaterialIDs", 0x11da);
    FontLayer* l = (FontLayer*)gsys_malloc(0x30, 0x100);
    b->layer = l;
    CS_ASSERT(l != NULL, "l", 0x11de);
    memset(l, 0, 0x30);
    l->materials = (u16*)gsys_malloc(b->numTiles * 2, 0x100);
    CS_ASSERT(l->materials != NULL, "l->map", 0x11e1);

    s32 blockSize = ((s32)b->tileW * (s32)b->tileH * (s32)b->mipCount) / 2;
    tex.width = b->tileW;
    tex.height = b->tileH;
    tex.mip[0] = (u8*)gsys_malloc((u32)blockSize, 0x100);
    CS_ASSERT(tex.mip[0] != NULL, "tex_info.data[0]", 0x11e8);
    memset(tex.mip[0], 0xff, (u32)blockSize);

    g_CutsceneFadeName[1] = (char)(g_CutsceneFadeCount + 0x41);
    mat.name[1] = (char)(g_CutsceneFadeCount + 0x41);
    b->tileMaterials[0] = (u16)hal_MaterialCreateAuto(&mat, &tex, 1);
    l->materials[0] = b->tileMaterials[0];
    CS_ASSERT(b->tileMaterials[0] != 0xffff, "b->MaterialIDs[0] != HAL_MATERR", 0x11ed);
    gsys_free(tex.mip[0]);

    l->numChars = (u16)(xsize / b->tileW);
    l->unk_0a = (u16)(ysize / b->tileH);
    l->scaleY = 1.0f;
    l->scaleX = 1.0f;
    for (u32 i = 1; i < b->numTiles; i++) {
        l->materials[i] = l->materials[0];
        b->tileMaterials[i] = 0xffff;
    }
    b->index = (u8)g_CutsceneFadeCount;
    g_CutsceneFadeCount++;
    return b;
}
RE_HOOK(0x00432753, Cutscene_CreateFadeLayer);

// 0043267a: start a fade to black over the screen (screen+0x10/+0x14 = width/height)
void __cdecl Cutscene_FadeBegin(LayerPool* pool, const s32* screen, f32 speed)
{
    if (g_CutsceneFade)
        return;
    g_CutsceneFadeFull = 0;
    g_CutsceneFadeRate = speed * 30.0f;
    g_CutsceneFade = Cutscene_CreateFadeLayer(0x40, 0x10);
    FontLayer* l = Cutscene_GetBackdropLayer(g_CutsceneFade);
    l->scaleX = (f32)screen[4] / 64.0f;
    l->scaleY = (f32)screen[5] / 16.0f;
    l->x = -((f32)screen[4] / 2.0f);
    l->y = -((f32)screen[5] / 2.0f);
    l->unk_20 = 0xc2c80000;                 // -100.0f
    l->flags |= 0x2400003;
    LayerPool_Add(pool, l, 0);
    LayerPool_SetVisible(pool, l, 1);
}
RE_HOOK(0x0043267A, Cutscene_FadeBegin);

// 00432b46
u8 __cdecl Cutscene_FadeIsActive(void)
{
    return g_CutsceneFade != NULL;
}
RE_HOOK(0x00432B46, Cutscene_FadeIsActive);

// 00432b57: like Fade_Update but "full" means alpha above 255 and the hold is 6 frames
u8 __cdecl Cutscene_FadeUpdate(u32 unused0, u32 unused1, f32 dt)
{
    if (!g_CutsceneFade)
        return 0;
    FontLayer* l = g_CutsceneFade->layer;
    f32 a = g_CutsceneFadeRate * dt + (f32)l->rgba[3];
    if (a <= 255.0f) {
        l->rgba[3] = (u8)(s32)a;
        return 0;
    }
    l->rgba[3] = 0xff;
    g_CutsceneFadeFull++;
    return g_CutsceneFadeFull > 6;
}
RE_HOOK(0x00432B57, Cutscene_FadeUpdate);

// 00432bdd: remove the fade layer from the pool (the backdrop itself is not freed)
void __cdecl Cutscene_FadeEnd(LayerPool* pool)
{
    if (!g_CutsceneFade)
        return;
    LayerPool_Remove(pool, g_CutsceneFade->layer);
    g_CutsceneFade = NULL;
}
RE_HOOK(0x00432BDD, Cutscene_FadeEnd);

// 00432c0a
f32 __cdecl Cutscene_GetFadeProgress(void)
{
    if (!g_CutsceneFade)
        return 1.0f;
    return 1.0f - (f32)g_CutsceneFade->layer->rgba[3] / 255.0f;
}
RE_HOOK(0x00432C0A, Cutscene_GetFadeProgress);

RE_FUNC(0x0046E464, u16, __cdecl, List_First, (u16 list, void* iter));
RE_FUNC(0x0046E051, void, __cdecl, Obj_Delete, (u16 id));
RE_FUNC(0x0042E792, void, __cdecl, Cutscene_StartWingRot, (void));

// 0042ed6e: delete every object of list `list`
void __cdecl Cutscene_FreeList(s32 list)
{
    u8 iter[8];
    u16 id;
    while ((id = List_First(RE_ARRAY(0x007071A0, u16)[list], iter)) != 0xffff)
        Obj_Delete(id);
}
RE_HOOK(0x0042ED6E, Cutscene_FreeList);

// 0042bc9e: compares `len` bytes; 1 when they differ (named FindObject in the first pass)
u8 __cdecl Cutscene_BytesDiffer(const char* a, const char* b, u32 len)
{
    for (u16 i = 0; i < len; i++) {
        if (a[i] != b[i])
            return 1;
    }
    return 0;
}
RE_HOOK(0x0042BC9E, Cutscene_BytesDiffer);

// 0042e6a9: clear the 16 effect slots (0x14 bytes each at 006465b0: dword +0, byte +0x12)
void __cdecl Cutscene_ClearSlots(void)
{
    for (u16 i = 0; i < 0x10; i++) {
        *(u8*)(0x006465C2 + (u32)i * 0x14) = 0;
        *(u32*)(0x006465B0 + (u32)i * 0x14) = 0;
    }
    Cutscene_StartWingRot();
}
RE_HOOK(0x0042E6A9, Cutscene_ClearSlots);
