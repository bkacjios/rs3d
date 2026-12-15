// frontend/select_level.c: briefing bridge (level select). Only small helpers are ported so far.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\select_level.c.
#include "frontend/common.h"
#include "frontend/fonts.h"

#define g_BridgePool   RE_GLOBAL(0x006486D8, LayerPool*)
#define g_BridgeSpeech RE_GLOBAL(0x006491C0, SpeechQueue*)

RE_FUNC(0x00592E45, void, __cdecl, sndSilence, (void));
RE_FUNC(0x00593788, u8, __cdecl, sndIsIdle, (void));
RE_FUNC(0x0056E7C0, void, __cdecl, hal_BackendEndScene, (void));
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x004289F1, void, __cdecl, Fade_End, (LayerPool* pool));
RE_FUNC(0x00428A72, void, __cdecl, Frontend_NoOp2, (void));
RE_FUNC(0x0043EA9E, u8, __cdecl, SpeechQueue_Update, (SpeechQueue* q, f32 dt));

// 0044a4c7: advance the briefing speech; forget the queue once it finished
void __cdecl Bridge_UpdateSpeech(f32 dt)
{
    if (g_BridgeSpeech && SpeechQueue_Update(g_BridgeSpeech, dt) == 1)
        g_BridgeSpeech = NULL;
}
RE_HOOK(0x0044A4C7, Bridge_UpdateSpeech);

// 0044828a: silence, wait for the sound hardware to drain, end the scene
void __cdecl Bridge_Shutdown(void)
{
    sndSilence();
    while (!sndIsIdle())
        ;
    hal_BackendEndScene();
    Fade_End(g_BridgePool);
    Frontend_NoOp2();
    Speech_Shutdown();
}
RE_HOOK(0x0044828A, Bridge_Shutdown);

RE_FUNC(0x00594EE1, void, __fastcall, sndSeqVolume, (u8 vol, u16 timeMs, u32 seqId, u8 endAction));
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (u8 vol, u16 timeMs, u8 group));
RE_FUNC(0x0043EC20, void, __cdecl, Scroller_RequestStop, (Scroller* s));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));
RE_FUNC(0x00473139, void, __cdecl, Particle_UncacheModel, (void* model));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x00428856, void, __cdecl, Fade_Begin, (LayerPool* pool, const s32* screen, f32 speed));

#define g_BridgeGlowDir    RE_GLOBAL(0x006491E0, s8)    // -1 fading out, 1 fading in, 0 idle
#define g_BridgeGlowValue  RE_GLOBAL(0x0064926C, f32)
#define g_BridgeGlowStep   RE_GLOBAL(0x0064906C, f32)

// 00449399: leave the bridge: fade the music and effects out over 400 ms, stop the speech,
// hide both craft models and start the screen fade
void __cdecl Bridge_FadeMusic(void)
{
    sndSeqVolume(0, 400, RE_GLOBAL(0x00649124, u32), 1);
    sndVolume(0, 400, 0xfe);
    if (g_BridgeSpeech)
        Scroller_RequestStop((Scroller*)g_BridgeSpeech);
    Model_SetDrawFlags(RE_GLOBAL(0x0064922C, void*), NULL, 0x10000000, 0);
    Model_SetDrawFlags(RE_GLOBAL(0x0064924C, void*), NULL, 0x10000000, 0);
    Particle_UncacheModel(RE_GLOBAL(0x0064922C, void*));
    Particle_UncacheModel(RE_GLOBAL(0x0064924C, void*));
    hal_IsRenderReady();
    Fade_Begin(g_BridgePool, (const s32*)0x00649130, 24.0f);
}
RE_HOOK(0x00449399, Bridge_FadeMusic);

// 0044944a: ramp the highlight glow value up/down by a fixed step. Once the text glow is idle a
// pending (0x6491c8) fade-in is started; fading out stops at 0.3 (then idle), fading in at 1.0.
void __cdecl Bridge_UpdateGlow(void)
{
    if (RE_GLOBAL(0x006491C8, u8) != 0 && FontGlow_IsIdle(RE_GLOBAL(0x00649128, FontGlow*)) != 0) {
        g_BridgeGlowDir = 1;
        RE_GLOBAL(0x006491C8, u8) = 0;
    }
    if (g_BridgeGlowDir == -1) {
        if (g_BridgeGlowValue <= 0.3f) {
            g_BridgeGlowValue = 0.3f;
            g_BridgeGlowDir = 0;
        } else {
            g_BridgeGlowValue = g_BridgeGlowValue - g_BridgeGlowStep;
            if (g_BridgeGlowValue <= 0.0f)
                g_BridgeGlowValue = 0.0f;
        }
    } else if (g_BridgeGlowDir == 1) {
        if (g_BridgeGlowValue >= 1.0f) {
            g_BridgeGlowValue = 1.0f;
            g_BridgeGlowDir = 0;
            RE_GLOBAL(0x00648850, u8) = 0;
        } else {
            g_BridgeGlowValue = g_BridgeGlowValue + g_BridgeGlowStep;
            if (g_BridgeGlowValue >= 1.0f)
                g_BridgeGlowValue = 1.0f;
        }
    }
}
RE_HOOK(0x0044944A, Bridge_UpdateGlow);

void __cdecl LayerPool_SetPriority(LayerPool* pool, FontLayer* layer, u8 priority);   // layer_util.c

// 0044a855: font 0 layers of the bridge: 6 and 9 hold "XX" (the two level-name pick marks, priority
// 0x19), 4/7 and 5/8 the "{" and "}" arrows; all start invisible in the menu colour
void __cdecl Bridge_InitFonts(void)
{
    Font_SetText(0, (char*)0x005F299C, 6, -0x140, 0x72);
    Font_SetText(0, (char*)0x005F29A0, 9, -0x140, 0x72);
    Font_CentreLayer(0, 6, 1.0f);
    Font_CentreLayer(0, 9, 1.0f);
    LayerPool_SetPriority(g_BridgePool, Font_GetLayer(0, 6), 0x19);
    LayerPool_SetPriority(g_BridgePool, Font_GetLayer(0, 9), 0x19);
    Font_SetText(0, (char*)0x005F29A4, 4, -0x140, 0x76);
    Font_SetText(0, (char*)0x005F29A8, 7, -0x140, 0x76);
    Font_SetText(0, (char*)0x005F29AC, 5, -0x140, 0x76);
    Font_SetText(0, (char*)0x005F29B0, 8, -0x140, 0x76);
    for (u8 i = 4; i < 10; i++) {
        Font_SetLayerAlpha(0, i, 0);
        Font_SetLayerColour(0, i, (u8*)0x005F24D4);
        Font_CentreLayer(0, i, 1.0f);
    }
}
RE_HOOK(0x0044A855, Bridge_InitFonts);
