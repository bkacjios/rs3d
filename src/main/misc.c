// Small start-up/shut-down helpers that the function map filed under the renderer (0x0045d0f0..0x0048c8aa). Several are
// really other modules' code (sound banks, listener, player reset) and are marked so.
#include <string.h>
#include "re/hook.h"
#include "hal/hal.h"

RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x00568550, void, __fastcall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x00469060, void*, __cdecl, Data_LoadResourceEx, (const char* name, u16 memFlags));
RE_FUNC(0x00596DB2, u8, __fastcall, sndPushGroup, (void* proj, u16 groupId, void* samp, void* sdir, void* pool));
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (u8 vol, u16 timeMs, u8 group));
RE_FUNC(0x0043BD11, void, __cdecl, Settings_ApplyAudio, (void));
RE_FUNC(0x0058B021, u32, __fastcall, sndAddListener,
        (void* li, f32* pos, f32* dir, f32* heading, f32* up, f32 frontSurDis, f32 backSurDis, f32 soundSpeed, u32 flags, u8 vol));
RE_FUNC(0x00482082, void, __cdecl, Sfx_Init, (void));
RE_FUNC(0x00482450, void, __cdecl, Sfx_InitWaterSpray, (void));
u32 asys_Init(void);
void __fastcall asys_Relocate(void* data);
RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (const char* name));

typedef struct AnimHandleSlot { void* data; char name[0x20]; } AnimHandleSlot;   // 0x24 bytes
#define g_animHandles   RE_ARRAY(0x0064AB18, AnimHandleSlot)                  // [16]
#define g_texAnimSlots  RE_ARRAY(0x0064C1B0, u8)                                // [8] x 10 bytes, first word = in use
#define g_songSlots     RE_ARRAY(0x0064ADF0, u32)                              // [16] x 8 bytes, first dword = song id (-1 none)
#define g_audioListener RE_GLOBAL(0x0064AD58, u8)
#define g_sndSamp       RE_GLOBAL(0x0064AE70, void*)
#define g_sndProj       RE_GLOBAL(0x00707A8C, void*)
#define g_sndPool       RE_GLOBAL(0x00707A90, void*)
#define g_sndSdir       RE_GLOBAL(0x00707ABC, void*)
#define g_viewCamera    RE_GLOBAL(0x00705004, u8*)
#define g_listenerPos   RE_ARRAY(0x00707A80, f32)
#define g_listenerDir   RE_ARRAY(0x00707AA0, f32)
#define g_listenerUp    RE_ARRAY(0x00707AB0, f32)

// 004876f2
void SfxObj_InitEffects(void)
{
    Sfx_Init();
    Sfx_InitWaterSpray();
}
RE_HOOK(0x004876F2, SfxObj_InitEffects);

// 0048c8aa: mark the eight texture animation slots unused.
void TextResource_ResetSlots(void)
{
    for (int i = 0; i < 8; i++)
        *(u16*)(g_texAnimSlots + i * 10) = 0;
}
RE_HOOK(0x0048C8AA, TextResource_ResetSlots);

// 0045d0f0
int AnimSystem_Init(void)
{
    asys_Init();
    for (int i = 0; i < 16; i++)
        g_animHandles[i].data = NULL;
    return 1;
}
RE_HOOK(0x0045D0F0, AnimSystem_Init);

// 0045d129: free every cached animation file, then reset the animation library.
int AnimSystem_Shutdown(void)
{
    for (int i = 0; i < 16; i++) {
        if (g_animHandles[i].data)
            gsys_free(g_animHandles[i].data);
        g_animHandles[i].data = NULL;
    }
    asys_Init();
    return 1;
}
RE_HOOK(0x0045D129, AnimSystem_Shutdown);

// 0045d183: load an animation file ("asys" clip data) once and keep it in one of 16 slots, keyed by name (< 32
// characters). Returns the relocated data, or NULL if the name is not found and (assert aside) no slot is free.
void* AnimSystem_Load(char* name)
{
    static const char file[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\AnimSystem.c";
    if (strlen(name) >= 32)
        hal_AssertFail("strlen(Name) < 32", file, 0x68);
    int slot = -1;
    for (int i = 0; i < 16; i++) {
        if (g_animHandles[i].data) {
            if (strcmp(g_animHandles[i].name, name) == 0)
                return g_animHandles[i].data;
        } else {
            slot = i;   // the last free slot wins
        }
    }
    if (slot == -1)
        hal_AssertFail("j != -1", file, 0x73);
    if (slot == -1)
        return NULL;
    strcpy(g_animHandles[slot].name, name);
    g_animHandles[slot].data = Data_Load(name);
    if (!g_animHandles[slot].data)
        hal_AssertFail("anim_Handles[j].asys_Handle != NULL", file, 0x7b);
    asys_Relocate(g_animHandles[slot].data);
    return g_animHandles[slot].data;
}
RE_HOOK(0x0045D183, AnimSystem_Load);

// 00469b70 (GameLoop): reset the player state block and the pause/death flags.
void GameLoop_ResetPlayerState(void)
{
    for (int i = 0; i < 1; i++) {
        hal_MtxIdentity((HalMatrix*)(RE_ADDR(0x00704F94) + i * 0x2a0));
        *(u8*)(RE_ADDR(0x00704D40) + i * 0x2a0) = 0;
        *(u32*)(RE_ADDR(0x00704FD8) + i * 0x2a0) = 0;
        *(u32*)(RE_ADDR(0x00704FDC) + i * 0x2a0) = 0;
    }
    *(u8*)RE_ADDR(0x00704D40) = 1;
    *(u8*)RE_ADDR(0x007051F5) = 0;   // g_PauseActive
    *(u8*)RE_ADDR(0x007051F4) = 0;
    *(u8*)RE_ADDR(0x007051F6) = 0;   // g_PauseRequested
    *(u8*)RE_ADDR(0x00704FED) = 0;   // g_PlayerDying
    *(u8*)RE_ADDR(0x00704FF6) = 0;   // g_OpkgType + 2
    *(u8*)RE_ADDR(0x00705500) = 0;
    *(u8*)RE_ADDR(0x00705130) = 0;
}
RE_HOOK(0x00469B70, GameLoop_ResetPlayerState);

// 0045d2b0 (audio): load the MusyX project/pool/sample directory/sample files and register them as group 0x24, then set
// the two master volumes to zero over 0 ms and apply the saved volume settings. samp_SND is only loaded once.
void Audio_LoadSoundBanks(void)
{
    for (int i = 0; i < 16; i++)
        g_songSlots[i * 2] = 0xffffffff;
    g_sndProj = Data_LoadResourceEx("sound/proj_SND", 0);
    g_sndPool = Data_LoadResourceEx("sound/pool_SND", 0);
    g_sndSdir = Data_LoadResourceEx("sound/sdir_SND", 0);
    if (!g_sndSamp)
        g_sndSamp = Data_LoadResourceEx("sound/samp_SND", 0x20);
    sndPushGroup(g_sndProj, 0x24, g_sndSamp, g_sndSdir, g_sndPool);
    sndVolume(0, 0, 0xfe);
    sndVolume(0, 0, 0xfd);
    Settings_ApplyAudio();
}
RE_HOOK(0x0045D2B0, Audio_LoadSoundBanks);

// 0045d380 (audio): copy the first view camera's position and axes into the listener block and update the MusyX
// listener (the up vector is the negated second camera column).
void Audio_UpdateListener(void)
{
    u8* cam = g_viewCamera;
    *(u32*)&g_listenerPos[0] = *(u32*)(cam + 0x4c);
    *(u32*)&g_listenerPos[1] = *(u32*)(cam + 0x50);
    *(u32*)&g_listenerPos[2] = *(u32*)(cam + 0x54);
    *(u32*)&g_listenerDir[0] = *(u32*)(cam + 0x30);
    *(u32*)&g_listenerDir[1] = *(u32*)(cam + 0x3c);
    *(u32*)&g_listenerDir[2] = *(u32*)(cam + 0x48);
    g_listenerUp[0] = -*(f32*)(cam + 0x2c);
    g_listenerUp[1] = -*(f32*)(cam + 0x38);
    g_listenerUp[2] = -*(f32*)(cam + 0x44);
    sndAddListener(&g_audioListener, g_listenerPos, g_listenerDir, g_listenerDir, g_listenerUp, 2.0f, 2.0f, 50.0f, 0, 0x7f);
}
RE_HOOK(0x0045D380, Audio_UpdateListener);

// 0x00474ded: frame rate driven terrain detail control (misfiled under the particle code). fps < 15 lowers the two detail
// distances, fps > 20 raises them (low in 14.8..16, high up to 24); the result goes to World_SetDetail as raw float bits.
// Returns whether either value changed. The original computes in x87 with double constants and rounds only on store.
RE_FUNC(0x004D8A8C, void, __cdecl, World_SetDetail_Raw, (u32 low, u32 high));
#define g_detailLow      RE_GLOBAL(0x005F9928, f32)
#define g_detailHigh     RE_GLOBAL(0x005F992C, f32)
#define g_detailLowPrev  RE_GLOBAL(0x0064B8A8, f32)
#define g_detailHighPrev RE_GLOBAL(0x0064B8AC, f32)

u8 Particle_AdaptDetailLevel(f32 dt)
{
    f32 fps = 1.0f / dt;
    bool slow = fps < 15.0f;
    bool fast = !(fps <= 20.0f);
    g_detailLowPrev = g_detailLow;
    g_detailHighPrev = g_detailHigh;
    if (slow) {
        if (!((long double)g_detailHigh <= 16.0L)) {
            g_detailHigh = (f32)((long double)g_detailHigh - (long double)0.2);
        } else if (!(g_detailHigh <= g_detailLow)) {
            g_detailHigh = (f32)((long double)g_detailHigh - (long double)0.1);
        } else {
            g_detailHigh = g_detailLow;
            if (!((long double)g_detailLow <= (long double)14.8))
                g_detailLow = (f32)((long double)g_detailLow - (long double)0.1);
            else
                g_detailLow = 14.8f;
            if (g_detailHigh < g_detailLow)
                g_detailHigh = g_detailLow;
        }
    } else if (fast) {
        if ((long double)g_detailLow < 16.0L)
            g_detailLow = (f32)((long double)g_detailLow + (long double)0.1);
        if (g_detailHigh < g_detailLow)
            g_detailHigh = g_detailLow;
        else if ((long double)g_detailHigh < 24.0L)
            g_detailHigh = (f32)((long double)g_detailHigh + (long double)0.1f);
    }
    World_SetDetail_Raw(*(u32*)&g_detailLow, *(u32*)&g_detailHigh);
    return !(g_detailLowPrev == g_detailLow && g_detailHighPrev == g_detailHigh);
}
RE_HOOK(0x00474DED, Particle_AdaptDetailLevel);
