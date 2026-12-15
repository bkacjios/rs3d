// INSANE SANM animation player (ANIMPLAY=insane), the module-level and timer parts.
// Original: F:\btm\INSANE\source\ANIMATE\Pcplay.c. Format and state machine: decomp/docs/smush.md.
//
// NOT YET REWRITTEN (still run from the EXE: AnimPlay_PlayFile 00509f06,
// AnimPlay_Open 0050a112, AnimPlay_Update 0050a385, AnimPlay_Close 0050a477, AnimPlay_Step
// 0050a5dd and the reader 0050c7f0..0050d169 (Rewind, Nop, Step, ReadChunk, ShouldSkipFrame,
// DecodeFrame, ParseHeader, IsSeeking, Abort, Seek, SetRange, SetPause). The Ghidra output of
// those has stack-slot garbage in the argument lists and must be checked against the disassembly.
#include "re/hook.h"
#include "insane/video.h"

#define g_animPlayHost        RE_GLOBAL(0x00708678, LecShareHost *)
#define g_animPlayHostParam   RE_GLOBAL(0x006B0F4C, void *)
#define g_animPlayMemory      RE_GLOBAL(0x00708674, MemoryVtbl *)
#define g_animPlayDebugOut    RE_GLOBAL(0x00708668, VirthercVtbl *)
#define g_animPlayStreamer    RE_GLOBAL(0x00708670, StreamerVtbl *)
#define g_animPlayFrame       RE_GLOBAL(0x0070866C, AnimFrameVtbl *)
#define g_animPlayBitmapApi   RE_GLOBAL(0x006B0F3C, BitmapVtbl *)
#define g_animPlayTimer       RE_GLOBAL(0x006B0F48, TimerVtbl *)
#define g_animPlaySound       RE_GLOBAL(0x006B0F50, void **)
#define g_animPlayModule      RE_GLOBAL(0x0062DAA0, LecModule)
#define g_animPlayVtbl        RE_GLOBAL(0x0062DAB0, AnimPlayVtbl)
#define g_animPlayDebug       RE_GLOBAL(0x0062DAE8, DebugVtbl)
#define g_animPlayDebugFlags  RE_GLOBAL(0x006B0F54, u32)
#define g_animPlaySoundPaused RE_GLOBAL(0x006B0F58, s32)
#define g_animPlayDefault40   RE_GLOBAL(0x006B0F40, s32)
#define g_animPlayDefault44   RE_GLOBAL(0x006B0F44, s32)

// Timer base: the PIT runs at 1193180 Hz (0x1234dc); periods are PIT ticks.
enum { kPitHz = 0x1234dc };

// @ 0x00509c60  AnimPlay_Register   (LECMODULE=insane_animplay, ANIMPLAY=insane, DEBUG=insane_animplay)
s32 __cdecl AnimPlay_Register(LecShareHost *host, void *param)
{
    g_animPlayHost = host;
    g_animPlayHostParam = param;
    host->Publish((char *)"LECMODULE=insane_animplay", &g_animPlayModule);
    g_animPlayHost->Publish((char *)"ANIMPLAY=insane", &g_animPlayVtbl);
    g_animPlayHost->Publish((char *)"DEBUG=insane_animplay", &g_animPlayDebug);
    g_animPlayDefault44 = 0x4b000;
    g_animPlayDefault40 = 1000;
    return 0;
}
RE_HOOK(0x00509C60, AnimPlay_Register);

// @ 0x00509cca  AnimPlay_Config: no options, always -1.
s32 __cdecl AnimPlay_Config(s32 tag, ...)
{
    (void)tag;
    return -1;
}
RE_HOOK(0x00509CCA, AnimPlay_Config);

// @ 0x00509cd2  AnimPlay_Unregister
void __cdecl AnimPlay_Unregister(void)
{
    g_animPlayHost->Unpublish("ANIMPLAY=insane");
    g_animPlayHost->Unpublish("LECMODULE=insane_animplay");
    g_animPlayHost->Unpublish("DEBUG=insane_animplay");
}
RE_HOOK(0x00509CD2, AnimPlay_Unregister);

// @ 0x00509d09  AnimPlay_Startup
// Acquires MEMORY.workspace, VIRTHERC.debug, STREAMER.spooler, ANIMFRAME.render, BITMAP.buffers,
// TIMER.clocks and SOUND.lipsync (the last two optional; no SOUND.lipsync is published in this exe).
s32 __cdecl AnimPlay_Startup(void)
{
    const char *cfg = (const char *)g_animPlayHostParam;
    g_animPlayMemory = (MemoryVtbl *)g_animPlayHost->Acquire("MEMORY.workspace", cfg);
    g_animPlayDebugOut = (VirthercVtbl *)g_animPlayHost->Acquire("VIRTHERC.debug", cfg);
    g_animPlayStreamer = (StreamerVtbl *)g_animPlayHost->Acquire("STREAMER.spooler", cfg);
    g_animPlayFrame = (AnimFrameVtbl *)g_animPlayHost->Acquire("ANIMFRAME.render", cfg);
    g_animPlayBitmapApi = (BitmapVtbl *)g_animPlayHost->Acquire("BITMAP.buffers", cfg);
    g_animPlayTimer = (TimerVtbl *)g_animPlayHost->Acquire("TIMER.clocks", cfg);
    g_animPlaySound = (void **)g_animPlayHost->Acquire("SOUND.lipsync", cfg);

    if (g_animPlayMemory == 0) {
        g_animPlayHost->Error("AnimPlay Module: Cannot allocate memory services.");
        return -1;
    }
    if (g_animPlayStreamer == 0) {
        g_animPlayHost->Error("AnimPlay Module: Cannot allocate streamer services.");
        return -1;
    }
    if (g_animPlayFrame == 0) {
        g_animPlayHost->Error("AnimPlay Module: Cannot allocate animframe services.");
        return -1;
    }
    if (g_animPlayBitmapApi == 0) {
        g_animPlayHost->Error("AnimPlay Module: Cannot allocate bitmap services.");
        return -1;
    }
    if (g_animPlayTimer == 0) {
        g_animPlayHost->Error("AnimPlay Module: Cannot allocate timer services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x00509D09, AnimPlay_Startup);

// @ 0x00509e6f  AnimPlay_Shutdown
void __cdecl AnimPlay_Shutdown(void)
{
    g_animPlayHost->Release(g_animPlayMemory);
    g_animPlayHost->Release(g_animPlayStreamer);
    g_animPlayHost->Release(g_animPlayFrame);
    g_animPlayHost->Release(g_animPlayBitmapApi);
    g_animPlayHost->Release(g_animPlayTimer);
    if (g_animPlayDebugOut != 0)
        g_animPlayHost->Release(g_animPlayDebugOut);
    if (g_animPlaySound != 0)
        g_animPlayHost->Release(g_animPlaySound);
}
RE_HOOK(0x00509E6F, AnimPlay_Shutdown);

// @ 0x0050a363  AnimPlay_GetFrameTimeMs   (ANIMPLAY+0x08)
s32 __cdecl AnimPlay_GetFrameTimeMs(AnimPlayer *anim) { return (anim->period * 1000) / kPitHz; }
RE_HOOK(0x0050A363, AnimPlay_GetFrameTimeMs);

// @ 0x0050a446  AnimPlay_Present   (ANIMPLAY+0x10): forwards to ANIMFRAME Present
void __cdecl AnimPlay_Present(AnimPlayer *anim, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y,
                              u32 *palette, u32 drew, u32 palFlags, u32 flags)
{
    (void)anim;
    g_animPlayFrame->Present(bm, (s32 *)clip, x, y, palette, drew, palFlags, flags);
}
RE_HOOK(0x0050A446, AnimPlay_Present);

// @ 0x0050a51a  AnimPlay_SetRate   (ANIMPLAY+0x28)
void __cdecl AnimPlay_SetRate(AnimPlayer *anim, s32 fps)
{
    anim->targetPeriod = kPitHz / fps;
    anim->period = kPitHz / fps;
    g_animPlayTimer->SetPeriod(anim->frameTimer, anim->period);
    g_animPlayTimer->SetPeriod(anim->syncTimer, anim->targetPeriod);
}
RE_HOOK(0x0050A51A, AnimPlay_SetRate);

// @ 0x0050a578  AnimPlay_ResetSync   (ANIMPLAY+0x2c)
void __cdecl AnimPlay_ResetSync(AnimPlayer *anim)
{
    anim->syncTicks = 0;
    g_animPlayTimer->SetPeriod(anim->frameTimer, anim->period);
}
RE_HOOK(0x0050A578, AnimPlay_ResetSync);

// @ 0x0050a5a8  AnimPlay_IsFrameReady   (ANIMPLAY+0x30)
s32 __cdecl AnimPlay_IsFrameReady(AnimPlayer *anim)
{
    return (anim->lastState == 5 || anim->framesDue != 0) ? 1 : 0;
}
RE_HOOK(0x0050A5A8, AnimPlay_IsFrameReady);

// @ 0x0050a9f5  AnimPlay_FrameTimerProc: one more frame is due
void __cdecl AnimPlay_FrameTimerProc(s32 timerId, AnimPlayer *anim)
{
    (void)timerId;
    anim->framesDue++;
}
RE_HOOK(0x0050A9F5, AnimPlay_FrameTimerProc);

// @ 0x0050aa09  AnimPlay_SyncTimerProc
// Once the first frame is shown: counts syncTicks up to 20. With open flag 1 it pauses
// SOUND.lipsync (slot +8) when the sync timer is 7+ ticks ahead and resumes it (slot +0xc) once the
// player lags (syncTicks < 0). While paused the counter does not advance.
void __cdecl AnimPlay_SyncTimerProc(s32 timerId, AnimPlayer *anim)
{
    (void)timerId;
    if (anim->started == 0)
        return;
    if ((anim->flags & 1) && g_animPlaySoundPaused == 0 && anim->syncTicks >= 7) {
        g_animPlaySoundPaused = 1;
        if (g_animPlaySound != 0)
            ((void (*)(void))g_animPlaySound[2])();
    } else if (g_animPlaySoundPaused != 0 && anim->syncTicks < 0) {
        g_animPlaySoundPaused = 0;
        if (g_animPlaySound != 0)
            ((void (*)(void))g_animPlaySound[3])();
    }
    if (anim->syncTicks < 0x14 && g_animPlaySoundPaused == 0)
        anim->syncTicks++;
}
RE_HOOK(0x0050AA09, AnimPlay_SyncTimerProc);

// @ 0x0050aab0  AnimPlay_DebugDescribe   (DEBUG=insane_animplay +0)
const char *__cdecl AnimPlay_DebugDescribe(s32 what)
{
    if (what == 0)
        return "Insane AnimPlay";
    if (what == 1)
        return "Insane AnimPlay Debug Interface";
    if (what == 2)
        return "This is the debugging interface for the Insane Animation module.";
    return (const char *)0x006B0F5C; // empty string in .data
}
RE_HOOK(0x0050AAB0, AnimPlay_DebugDescribe);

// @ 0x0050aaec  AnimPlay_DebugSetFlags
void __cdecl AnimPlay_DebugSetFlags(u32 flags) { g_animPlayDebugFlags = flags; }
RE_HOOK(0x0050AAEC, AnimPlay_DebugSetFlags);

// @ 0x0050aaf9  AnimPlay_DebugGetFlags
u32 __cdecl AnimPlay_DebugGetFlags(void) { return g_animPlayDebugFlags; }
RE_HOOK(0x0050AAF9, AnimPlay_DebugGetFlags);
