// Texture animation (tex_anim.c, 0x0048c380..0x0048c616): animated materials whose texture is
// re-uploaded when the frame changes. Records are 0x10 bytes (TexAnim) in g_texAnimList.
// (The palette rotation update at 0x0048c9b0 is in sfx_misc.c.)
#include "re/hook.h"
#include <string.h>
#include "main/renderfx.h"

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00569D80, u32, __fastcall, hal_TexAnimUpload, (HalTexLock* lock, u8* frame));

RE_FUNC(0x00569B00, u16, __fastcall, hal_MaterialFind, (const char* name));
RE_FUNC(0x00569B90, u32, __fastcall, hal_TexAnimBegin, (u32 material, HalTexLock* lock));
RE_FUNC(0x00569BE0, void, __fastcall, hal_TexAnimConvertFrame, (HalTexLock* lock, u8** dst, void* bitmap, void* palette));
RE_FUNC(0x005873F0, u32, __stdcall, gsys_GetResourceLength, (int group, const char* name));
RE_FUNC(0x00587480, u32, __stdcall, gsys_GetResourceSize, (int group, const char* name));
RE_FUNC(0x00586E60, int, __stdcall, gsys_LoadResource, (u32 thread, u16* asyncStatus, int group, const char* name, u16 flags));
RE_FUNC(0x00587500, u8, __stdcall, gsys_GetData, (u32 thread, u16* asyncStatus, int slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x005872D0, u8, __stdcall, gsys_UnloadResource, (u32 thread, int slot));
RE_FUNC(0x0046C2D0, void, __cdecl, Bitmap_Relocate, (void* header, s32 base));

#define g_LevelResGroup RE_GLOBAL(0x007051F0, s32)
#define g_GameThreadId  RE_GLOBAL(0x00704FF0, u32)
#define g_texAnimCount RE_GLOBAL(0x0064C1A8, s32)
RE_VAR(0x0064C1AC, TexAnim *, g_texAnimList);
RE_VAR_DEF(0x0064C1AC, 0x4, TexAnim *, g_texAnimList);

enum { TEXANIM_USED = 0x8000, TEXANIM_PLAYING = 0x4000 };

// 0048c380: `count` slots (the original allocates 0x1c bytes per 0x10-byte record).
void __cdecl TexAnim_Init(int count)
{
    g_texAnimCount = count;
    g_texAnimList = gsys_malloc(count * (sizeof(TexAnim) + 0xc), 0);
    if (!g_texAnimList)
        hal_AssertFail("tanim_tab != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\tex_anim.c", 0x2d);
    for (int i = 0; i < count; i++)
        g_texAnimList[i].flags = 0;
}
RE_HOOK(0x0048C380, TexAnim_Init);

// 0048c3ee
void __cdecl TexAnim_Shutdown(void)
{
    for (int i = 0; i < g_texAnimCount; i++) {
        if (g_texAnimList[i].flags & TEXANIM_USED)
            gsys_free(g_texAnimList[i].buf);
    }
    gsys_free(g_texAnimList);
}
RE_HOOK(0x0048C3EE, TexAnim_Shutdown);

// 0048c451: start playing at `fps` frames per second; `flags` are user bits (low 14).
void __cdecl TexAnim_Play(u16 idx, f32 fps, u16 flags)
{
    if (idx >= g_texAnimCount)
        return;
    g_texAnimList[idx].speed = (s32)(256.0f * fps);
    g_texAnimList[idx].flags = flags | TEXANIM_USED | TEXANIM_PLAYING;
}
RE_HOOK(0x0048C451, TexAnim_Play);

// 0048c4b3
void __cdecl TexAnim_SetSpeed(u16 idx, f32 fps)
{
    if (idx >= g_texAnimCount)
        return;
    g_texAnimList[idx].speed = (s32)(256.0f * fps);
}
RE_HOOK(0x0048C4B3, TexAnim_SetSpeed);

// 0048c4f0: current frame number (no range check on idx, like the original).
u32 __cdecl TexAnim_GetFrame(u16 idx)
{
    TexAnim* a = &g_texAnimList[idx];
    return (a->framePos >> 8) % (u32)(s32)a->numFrames;
}
RE_HOOK(0x0048C4F0, TexAnim_GetFrame);

// 0048c52a: advance every playing animation by dt and upload the new frame when it changes.
// The frame position is a 24.8 fixed-point count; speed is frames/sec * 256.
void __cdecl TexAnim_Tick(f32 dt)
{
    TexAnim* a = g_texAnimList;
    for (int n = g_texAnimCount; n > 0; n--, a++) {
        if (!(a->flags & TEXANIM_PLAYING))
            continue;
        u16 frame = (u16)(a->framePos >> 8);
        long double pos = (long double)a->framePos + (long double)(u32)a->speed * dt;
        a->framePos = (u32)(long long)pos;
        if ((u32)frame == (a->framePos >> 8))   // (unmasked, like the original)
            continue;
        frame = (u16)((a->framePos >> 8) % (u32)(s32)a->numFrames);
        // buf: 0x14-byte HalTexLock header, then numFrames frames of bufferSize bytes
        hal_TexAnimUpload(a->buf, (u8*)a->buf + 0x14 + a->buf->bufferSize * frame);
    }
}
RE_HOOK(0x0048C52A, TexAnim_Tick);

// 0048c617: set up an animation for the material `materialName` from the resource `resName`, a list of bitmaps (one per
// frame, each a length-prefixed record). Takes the first free slot, builds a buffer of the lock header plus one converted
// frame per bitmap and returns the slot, or 0xffff if the material is unknown, cannot be locked or no slot is free.
u16 __cdecl TexAnim_Load(const char* materialName, const char* resName)
{
    u16 mat = hal_MaterialFind(materialName);
    if (mat == 0xffff)
        return 0xffff;
    HalTexLock lock;
    if (!(hal_TexAnimBegin(mat, &lock) & 0xff))
        return 0xffff;
    u16 slot = 0;
    while ((s32)slot < g_texAnimCount && (g_texAnimList[slot].flags & TEXANIM_USED))
        slot++;
    if ((s32)slot >= g_texAnimCount)
        return 0xffff;
    TexAnim* ta = &g_texAnimList[slot];
    ta->flags = TEXANIM_USED;
    ta->speed = 0;
    ta->framePos = 0;
    u32 length = gsys_GetResourceLength(g_LevelResGroup, resName);
    BitmapRes* data = gsys_malloc(length, 0);
    if (!data)
        hal_AssertFail("data != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\tex_anim.c", 0x93);
    u32 size = gsys_GetResourceSize(g_LevelResGroup, resName);
    int res = gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, resName, 0);
    gsys_GetData(g_GameThreadId, NULL, res, 0, size, data);
    gsys_UnloadResource(g_GameThreadId, res);
    BitmapRes* rec = data;
    ta->numFrames = 0;
    while (size - (u32)((const u8*)rec - (const u8*)data) > 0x10) {
        ta->numFrames++;
        rec = BitmapRes_Next(rec);
    }
    ta->buf = gsys_malloc((s32)ta->numFrames * lock.bufferSize + 0x14, 0);
    if (!ta->buf)
        hal_AssertFail("ta->buf != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\tex_anim.c", 0xa4);
    memcpy(ta->buf, &lock, 0x14);
    rec = data;
    for (int i = 0; i < ta->numFrames; i++) {
        HalTexInfo info;
        HalTexInfo* tex = BITMAP_OPEN(&rec->tex, &info);
        u8* dst = (u8*)ta->buf + lock.bufferSize * i + 0x14;
        hal_TexAnimConvertFrame(ta->buf, &dst, tex->mip, tex->palette);
        rec = BitmapRes_Next(rec);
    }
    gsys_free(data);
    return slot;
}
RE_HOOK(0x0048C617, TexAnim_Load);
