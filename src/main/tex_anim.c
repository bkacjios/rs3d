// Texture animation (tex_anim.c, 0x0048c380..0x0048c616): animated materials whose texture is
// re-uploaded when the frame changes. Records are 0x10 bytes (TexAnim) in g_texAnims.
// TexAnim_Load (0x0048c617) and TexAnim_Update (0x0048c9b0) are still original.
#include "re/hook.h"
#include "renderer/renderfx.h"

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00569D80, u32, __fastcall, hal_TexAnimUpload, (HalTexLock* lock, u8* frame));

#define g_texAnimCount RE_GLOBAL(0x0064C1A8, s32)
#define g_texAnims     RE_GLOBAL(0x0064C1AC, TexAnim*)

enum { TEXANIM_USED = 0x8000, TEXANIM_PLAYING = 0x4000 };

// 0048c380: `count` slots (the original allocates 0x1c bytes per 0x10-byte record).
void __cdecl TexAnim_Init(int count)
{
    g_texAnimCount = count;
    g_texAnims = gsys_malloc(count * 0x1c, 0);
    if (!g_texAnims)
        hal_AssertFail("tanim_tab != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\tex_anim.c", 0x2d);
    for (int i = 0; i < count; i++)
        g_texAnims[i].flags = 0;
}
RE_HOOK(0x0048c380, TexAnim_Init);

// 0048c3ee
void __cdecl TexAnim_Shutdown(void)
{
    for (int i = 0; i < g_texAnimCount; i++) {
        if (g_texAnims[i].flags & TEXANIM_USED)
            gsys_free(g_texAnims[i].buf);
    }
    gsys_free(g_texAnims);
}
RE_HOOK(0x0048c3ee, TexAnim_Shutdown);

// 0048c451: start playing at `fps` frames per second; `flags` are user bits (low 14).
void __cdecl TexAnim_Play(u16 idx, f32 fps, u16 flags)
{
    if (idx >= g_texAnimCount)
        return;
    g_texAnims[idx].speed = (s32)(256.0f * fps);
    g_texAnims[idx].flags = flags | TEXANIM_USED | TEXANIM_PLAYING;
}
RE_HOOK(0x0048c451, TexAnim_Play);

// 0048c4b3
void __cdecl TexAnim_SetSpeed(u16 idx, f32 fps)
{
    if (idx >= g_texAnimCount)
        return;
    g_texAnims[idx].speed = (s32)(256.0f * fps);
}
RE_HOOK(0x0048c4b3, TexAnim_SetSpeed);

// 0048c4f0: current frame number (no range check on idx, like the original).
u32 __cdecl TexAnim_GetFrame(u16 idx)
{
    TexAnim* a = &g_texAnims[idx];
    return (a->framePos >> 8) % (u32)(s32)a->numFrames;
}
RE_HOOK(0x0048c4f0, TexAnim_GetFrame);

// 0048c52a: advance every playing animation by dt and upload the new frame when it changes.
// The frame position is a 24.8 fixed-point count; speed is frames/sec * 256.
void __cdecl TexAnim_Tick(f32 dt)
{
    TexAnim* a = g_texAnims;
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
RE_HOOK(0x0048c52a, TexAnim_Tick);
