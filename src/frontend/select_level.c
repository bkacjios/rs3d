// frontend/select_level.c: briefing bridge (level select). Only small helpers are ported so far.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\select_level.c.
#include "frontend/common.h"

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
