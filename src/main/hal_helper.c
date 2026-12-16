// src/main/hal_helper.c (platform): texture loading helpers of the game executable.
// Original source path D:\Scoundrel\Code\RoguePC\src\main\hal_helper.c.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include <string.h>
#include "platform/base.h"
#include "renderer/hal.h"

#define g_LevelResGroup  RE_GLOBAL(0x007051F0, s32)
#define g_GameThreadId   RE_GLOBAL(0x00704FF0, u32)

RE_FUNC(0x0059DCF0, void, __cdecl, HH_Assert_Fail, (const char* expr, const char* file, int line));
RE_FUNC(0x0059E470, int, __cdecl, HH_CRT_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059EC10, char*, __cdecl, HH_CRT_strcpy, (char* dst, const char* src));
RE_FUNC(0x005846F0, void*, __stdcall, HH_gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, HH_gsys_free, (void* ptr));
RE_FUNC(0x005873F0, u32, __stdcall, HH_gsys_GetResourceLength, (s32 group, char* name));
RE_FUNC(0x00587480, u32, __stdcall, HH_gsys_GetResourceSize, (s32 group, char* name));
RE_FUNC(0x00586E60, s32, __stdcall, HH_gsys_LoadResource, (u32 thread, u16* asyncStatus, s32 group, char* name, u16 flags));
RE_FUNC(0x00587500, u8, __stdcall, HH_gsys_GetData, (u32 thread, u16* asyncStatus, s32 slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x005872D0, u8, __stdcall, HH_gsys_UnloadResource, (u32 thread, s32 slot));
RE_FUNC(0x00469116, void*, __cdecl, HH_Data_Load, (char* name));
void __cdecl Bitmap_Relocate(void* header, s32 base);   // main.c
RE_FUNC(0x005698B0, u32, __fastcall, HH_hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));

static const char kSrcFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\hal_helper.c";

// A resource that holds a bitmap: u32 size, then a HalTexInfo (+4) whose pointers are file offsets.
typedef struct BitmapRes {
    u32        size;    // +0x00
    HalTexInfo tex;     // +0x04
} BitmapRes;

// Material template every loader starts from.
static void MaterialTemplate_Init(HalMaterial* m)
{
    m->flags = 1;
    m->scaleU = 0.2f;
    m->scaleV = 1.0f;
    m->unk_0c = 0;
    m->unk_10 = 1;
}

// 0046c343: loads a bitmap resource with HH_Data_Load, relocates it, ORs `flags` into the texture
// flags, optionally renames it (16 characters, not NUL terminated), creates the material
// and frees the data. Returns the material id.
u16 __cdecl Texture_LoadResource(char* resName, char* texName, u16 flags)
{
    BitmapRes* data = HH_Data_Load(resName);
    if (data == NULL)
        HH_Assert_Fail("data != NULL", kSrcFile, 0x33);
    Bitmap_Relocate(&data->tex, (s32)&data->tex);
    HalMaterial mat;
    MaterialTemplate_Init(&mat);
    data->tex.flags |= flags;
    if (texName != NULL) {
        strncpy(mat.name, texName, 0x10);
        data->tex.name = mat.name;      // only valid until return, as in the original
    } else {
        strncpy(mat.name, data->tex.name, 0x10);
    }
    u16 id = (u16)HH_hal_MaterialCreateAuto(&mat, &data->tex, 0);
    HH_gsys_free(data);
    return id;
}
RE_HOOK(0x0046C343, Texture_LoadResource);

// 0046c416: loads a packed set of bitmaps (records of `size` rounded up to 4 bytes after
// +3), one material per record. Names are "<nameFmt><index>" when nameFmt is given. With
// shareEvery > 0 only every shareEvery-th bitmap is created, the others reuse that id. Fills
// `ids`, or allocates an array terminated by 0xffff when ids is NULL. Returns the id array.
u16* __cdecl Texture_LoadSet(char* resName, char* nameFmt, u16* ids, u16 flags, s32 shareEvery)
{
    u32 length = HH_gsys_GetResourceLength(g_LevelResGroup, resName);
    u8* data = HH_gsys_malloc(length, 4);
    if (data == NULL)
        data = HH_gsys_malloc(length, 0);
    if (data == NULL)
        HH_Assert_Fail("data != NULL", kSrcFile, 0x5e);
    u32 size = HH_gsys_GetResourceSize(g_LevelResGroup, resName);
    s32 slot = HH_gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, resName, 0);
    HH_gsys_GetData(g_GameThreadId, NULL, slot, 0, size, data);
    HH_gsys_UnloadResource(g_GameThreadId, slot);

    // count the records
    BitmapRes* rec = (BitmapRes*)data;
    u32 off = 0;
    s32 count = 0;
    while (off < size - 0x10) {
        off += (rec->size + 7) & 0xfffffffc;
        rec = (BitmapRes*)(data + off);
        count++;
    }

    u16* out = ids != NULL ? ids : HH_gsys_malloc(count * 2 + 2, 0);
    if (out == NULL)
        HH_Assert_Fail("Materials != NULL", kSrcFile, 0x6c);

    HalMaterial mat;
    MaterialTemplate_Init(&mat);
    rec = (BitmapRes*)data;
    off = 0;
    s32 i;
    for (i = 0; i < count; i++) {
        Bitmap_Relocate(&rec->tex, (s32)&rec->tex);
        if (shareEvery == 0 || i % shareEvery == 0) {
            rec->tex.flags |= flags;
            if (nameFmt != NULL) {
                HH_CRT_sprintf(mat.name, "%s%d", nameFmt, i);
                rec->tex.name = mat.name;
            } else {
                strncpy(mat.name, rec->tex.name, 0x10);
            }
            out[i] = (u16)HH_hal_MaterialCreateAuto(&mat, &rec->tex, 0);
        } else {
            out[i] = out[i - i % shareEvery];
        }
        off += (rec->size + 7) & 0xfffffffc;
        rec = (BitmapRes*)(data + off);
    }
    if (ids == NULL)
        out[i] = 0xffff;
    HH_gsys_free(data);
    return out;
}
RE_HOOK(0x0046C416, Texture_LoadSet);

// 0046c68d: cuts one tall bitmap into frames of `frameHeight` rows, creating a material for each
// (names "<baseName>_<n>", written into the bitmap's own name buffer). At most maxFrames
// frames; the ids go to `ids`.
void __cdecl Texture_LoadStrip(char* resName, char* baseName, u16 frameHeight, u16* ids, s32 maxFrames, u16 flags)
{
    u32 length = HH_gsys_GetResourceLength(g_LevelResGroup, resName);
    BitmapRes* data = HH_gsys_malloc(length, 0);
    if (data == NULL)
        HH_Assert_Fail("data != NULL", kSrcFile, 0xa3);
    s32 slot = HH_gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, resName, 0);
    HH_gsys_GetData(g_GameThreadId, NULL, slot, 0, length, data);
    HH_gsys_UnloadResource(g_GameThreadId, slot);
    Bitmap_Relocate(&data->tex, (s32)&data->tex);

    HalTexInfo* tex = &data->tex;
    s32 frames = (s16)tex->height / (s32)frameHeight;
    if (frames > maxFrames)
        frames = maxFrames;
    tex->height = frameHeight;

    // bytes per row of the pixel format, by texture kind
    s32 rowBytes;
    switch (tex->flags & 0xf) {
    case HALTEX_CI4:    rowBytes = ((s16)tex->width + 1) >> 1; break;
    case HALTEX_CI8:    rowBytes = (s16)tex->width; break;
    case HALTEX_RGBA16: rowBytes = (s16)tex->width << 1; break;
    case HALTEX_RGBA32: rowBytes = (tex->flags & HALTEXF_ALPHA) ? (s16)tex->width << 2 : (s16)tex->width * 3; break;
    case HALTEX_I4:     rowBytes = (tex->flags & HALTEXF_ALPHA) ? (s16)tex->width : ((s16)tex->width + 1) >> 1; break;
    case HALTEX_I8:     rowBytes = (s16)tex->width; break;
    default:            rowBytes = 0; break;
    }
    s32 frameBytes = rowBytes * (s32)frameHeight;

    HalMaterial mat;
    MaterialTemplate_Init(&mat);
    tex->flags |= flags;
    for (s32 i = 0; i < frames; i++) {
        HH_CRT_sprintf(mat.name, "%s_%d", baseName, i);
        HH_CRT_strcpy(tex->name, mat.name);
        *ids = (u16)HH_hal_MaterialCreateAuto(&mat, tex, 0);
        tex->mip[0] += frameBytes;
        ids++;
    }
    HH_gsys_free(data);
}
RE_HOOK(0x0046C68D, Texture_LoadStrip);
