// INSANE SANM animation player (ANIMPLAY=insane), the module-level and timer parts.
// Original: F:\btm\INSANE\source\ANIMATE\Pcplay.c. Format and state machine: decomp/docs/smush.md.
//
// All of Pcplay.c is rewritten here, including the SANM chunk reader (0050c7f0..0050d169, named
// AnimPlay_Rewind .. AnimPlay_SetPause; its state machine is AnimPlay_ReadStep).
// Argument lists come from the disassembly, not from Ghidra (which shows stack garbage).

#include "re/hook.h"
#include "re/replay.h"
#include "Libs/insane/source/ANIMATE/video.h"

RE_VAR(0x00708678, LecShareHost *, g_animPlayHost);
RE_VAR_DEF(0x00708678, 0x4, LecShareHost *, g_animPlayHost);
RE_VAR(0x006B0F4C, void *, g_animPlayHostParam);
RE_VAR_DEF(0x006B0F4C, 0x4, void *, g_animPlayHostParam);
RE_VAR(0x00708674, MemoryVtbl *, g_animPlayMemory);
RE_VAR_DEF(0x00708674, 0x4, MemoryVtbl *, g_animPlayMemory);
RE_VAR(0x00708668, VirthercVtbl *, g_animPlayDebugOut);
RE_VAR_DEF(0x00708668, 0x4, VirthercVtbl *, g_animPlayDebugOut);
RE_VAR(0x00708670, StreamerVtbl *, g_animPlayStreamer);
RE_VAR_DEF(0x00708670, 0x4, StreamerVtbl *, g_animPlayStreamer);
RE_VAR(0x0070866C, AnimFrameVtbl *, g_animPlayFrame);
RE_VAR_DEF(0x0070866C, 0x4, AnimFrameVtbl *, g_animPlayFrame);
RE_VAR(0x006B0F3C, BitmapVtbl *, g_animPlayBitmapApi);
RE_VAR_DEF(0x006B0F3C, 0x4, BitmapVtbl *, g_animPlayBitmapApi);
RE_VAR(0x006B0F48, TimerVtbl *, g_animPlayTimer);
RE_VAR_DEF(0x006B0F48, 0x4, TimerVtbl *, g_animPlayTimer);
RE_VAR(0x006B0F50, void**, g_animPlaySound);
RE_VAR_DEF(0x006B0F50, 0x4, void**, g_animPlaySound);
RE_VAR(0x0062DAA0, LecModule, g_animPlayModule);
RE_VAR(0x0062DAB0, AnimPlayVtbl, g_animPlayVtbl);
RE_VAR(0x0062DAE8, DebugVtbl, g_animPlayDebug);
#define g_animPlayDebugFlags  RE_GLOBAL(0x006B0F54, u32)
#define g_animPlaySoundPaused RE_GLOBAL(0x006B0F58, s32)
#define g_animPlayDefault40   RE_GLOBAL(0x006B0F40, s32)
#define g_animPlayDefault44   RE_GLOBAL(0x006B0F44, s32)
#define g_animPlayPumpBlocks  RE_GLOBAL(0x0062DAF4, s32)  // streamer pump size in 2 KB blocks (4..12)
#define g_animPlayFrameNoDbg  RE_GLOBAL(0x006B480C, s32)  // last frame number seen by ShouldSkipFrame

RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_Clear, (InsaneBitmap *bm, u8 value));
RE_FUNC(0x005506D0, void, __cdecl, Mem_Copy, (void *dst, const void *src, s32 n));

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
    return (const char *)RE_ADDR(0x006B0F5C); // empty string in .data
}
RE_HOOK(0x0050AAB0, AnimPlay_DebugDescribe);

// @ 0x0050aaec  AnimPlay_DebugSetFlags
void __cdecl AnimPlay_DebugSetFlags(u32 flags) { g_animPlayDebugFlags = flags; }
RE_HOOK(0x0050AAEC, AnimPlay_DebugSetFlags);

// @ 0x0050aaf9  AnimPlay_DebugGetFlags
u32 __cdecl AnimPlay_DebugGetFlags(void) { return g_animPlayDebugFlags; }
RE_HOOK(0x0050AAF9, AnimPlay_DebugGetFlags);


// ---------------------------------------------------------------------------------------------
// Player entry points
// ---------------------------------------------------------------------------------------------

static const char kPcplaySrc[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Pcplay.c";
static const u32 kChunkPending = 0xffffffffu; // AnimPlayer.chunk: data not streamed yet
static const u32 kChunkError = 0xfffffffeu;   // AnimPlayer.chunk: reader error

s32 __cdecl AnimPlay_Rewind(AnimPlayer *anim);
void __cdecl AnimPlay_Nop(AnimPlayer *anim);
s32 __cdecl AnimPlay_Seek(AnimPlayer *anim, const char *name, u32 openFlags, s32 first, s32 count, s32 loop);
s32 __cdecl AnimPlay_ReadStep(AnimPlayer *anim, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y,
                              u32 *palette, u32 *drew, u32 *palFlags, u32 flags, s32 arg9, s32 arg10);
s32 __cdecl AnimPlay_Open(AnimPlayer **out, const char *name, s32 fps, s32 bufSize, s32 maxFrame, u32 flags);
s32 __cdecl AnimPlay_Update(AnimPlayer *anim, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y,
                            u32 *palette, u32 *drew, u32 *palFlags, s32 arg9, s32 arg10);
s32 __cdecl AnimPlay_Step(AnimPlayer *anim, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y,
                          u32 *palette, u32 *drew, u32 *palFlags, s32 arg9, s32 arg10);
void __cdecl AnimPlay_Close(AnimPlayer **panim);

// @ 0x00509f06  AnimPlay_PlayFile   (ANIMPLAY+0x00)
// Plays a file to the VIDEO screen, `loops` times (0 = forever). The callback runs after every
// decoded frame (its return value is ignored); if it sets anim->stopRequest the playback ends.
// Returns the result of the last Open.
// Quirk kept: when Open fails the loop simply retries (forever with loops <= 0).
s32 __cdecl AnimPlay_PlayFile(const char *name, s32 fps, u32 flags, s32 x, s32 y, s32 w, s32 h,
                              s32 arg8, s32 arg9, AnimFrameCallback cb, s32 loops, s32 bufSize,
                              s32 maxFrame)
{
    AnimPlayer *anim = 0;
    InsaneBitmap *bm = 0;
    u32 palette[256] = {};
    u32 drew = 0;
    u32 palFlags = 0;
    s32 openResult = 0;

    if (re_ReplayActive()) {   // test harness: no videos during input replay
        re_Log("replay: skip video %s", name);
        return 0;
    }
    if (fps == 0)
        fps = 15;
    if (g_animPlayBitmapApi->Create(&bm, w, h, -1) != 0) {
        g_animPlayHost->Error("Cannot allocate render bitmap.");
        return -1;
    }
    if (loops == 0)
        loops = -1;

    while (loops-- != 0) {
        openResult = AnimPlay_Open(&anim, name, fps, bufSize, maxFrame, flags);
        if (openResult != 0)
            continue;
        s32 r;
        do {
            drew = 0;
            palFlags = 0;
            r = AnimPlay_Update(anim, bm, 0, 0, 0, palette, &drew, &palFlags, arg8, arg9);
            if (r == 0 || r == 2 || r == 1) {
                if (cb != 0) {
                    s32 stopBefore = anim->stopRequest;
                    cb(anim, bm, palette, drew, palFlags);
                    if (stopBefore == 0 && anim->stopRequest != 0) {
                        loops = 0; // stopped by the callback: no more repeats
                        break;
                    }
                }
                AnimPlay_Present(anim, bm, 0, x, y, palette, drew, palFlags, flags);
            }
        } while (r >= 0 && r != 4);
        AnimPlay_Close(&anim);
    }
    g_animPlayBitmapApi->Free(&bm);
    return openResult;
}
RE_HOOK(0x00509F06, AnimPlay_PlayFile);

// @ 0x0050a112  AnimPlay_Open   (ANIMPLAY+0x04)
// Allocates the player, opens the streamer, rewinds, starts the file and arms the two timers.
// 0 on success (*out = player), -1 on failure (*out = 0).
s32 __cdecl AnimPlay_Open(AnimPlayer **out, const char *name, s32 fps, s32 bufSize, s32 maxFrame,
                          u32 flags)
{
    AnimPlayer *p = (AnimPlayer *)g_animPlayMemory->Alloc(sizeof(AnimPlayer), kPcplaySrc, 0x13d);
    if (p != 0) {
        if (g_animPlayStreamer->Create((CdStream **)&p->stream, (u32)bufSize, maxFrame) == 0) {
            p->flags = flags;
            p->targetPeriod = kPitHz / fps;
            p->period = kPitHz / fps;
            p->syncTicks = 0;
            p->behind = 0;
            p->lastState = 0;
            p->started = 0;
            *out = p;
            if (AnimPlay_Rewind(*out) == 0) {
                if (AnimPlay_Seek(*out, name, flags, -1, -1, 0) == 0) {
                    p->frameTimer = g_animPlayTimer->Add((TimerCallback)AnimPlay_FrameTimerProc, 1, 2, p);
                    if (p->frameTimer != 0) {
                        p->syncTimer = g_animPlayTimer->Add((TimerCallback)AnimPlay_SyncTimerProc,
                                                            p->targetPeriod, 8, p);
                        if (p->syncTimer != 0) {
                            p->failed = 0;
                            return 0;
                        }
                        if (g_animPlayDebugOut != 0 && (g_animPlayDebugFlags & 0x20000))
                            g_animPlayDebugOut->Printf("AnimPlay Module: Cannot allocate frame timer");
                        g_animPlayTimer->Remove(p->frameTimer);
                    } else if (g_animPlayDebugOut != 0 && (g_animPlayDebugFlags & 0x20000)) {
                        g_animPlayDebugOut->Printf("AnimPlay Module: Cannot allocate sync timer");
                    }
                } else if (g_animPlayDebugOut != 0) {
                    g_animPlayDebugOut->Printf("AnimPlay Module: Cannot open file %s", name);
                }
                AnimPlay_Nop(*out);
            } else if (g_animPlayDebugOut != 0) {
                g_animPlayDebugOut->Printf("AnimPlay Module: Cannot init Animation module");
            }
            g_animPlayStreamer->Destroy((CdStream **)&p->stream);
        } else if (g_animPlayDebugOut != 0 && (g_animPlayDebugFlags & 0x20000)) {
            g_animPlayDebugOut->Printf("AnimPlay Module: Cannot allocate streamer buffers");
        }
        g_animPlayMemory->Free(p, kPcplaySrc, 0x171);
    }
    *out = 0;
    return -1;
}
RE_HOOK(0x0050A112, AnimPlay_Open);

// @ 0x0050a385  AnimPlay_Update   (ANIMPLAY+0x0c)
// Keeps the streamer buffer near 60 % full (pump 4..12 blocks of 2 KB per call), then steps the
// player. -1 once the player has failed.
s32 __cdecl AnimPlay_Update(AnimPlayer *anim, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y,
                            u32 *palette, u32 *drew, u32 *palFlags, s32 arg9, s32 arg10)
{
    if (anim->failed != 0)
        return -1;
    s32 fill = g_animPlayStreamer->GetFillPercent((CdStream *)anim->stream);
    if (fill > 60 && g_animPlayPumpBlocks > 4)
        g_animPlayPumpBlocks--;
    else if (fill < 60 && g_animPlayPumpBlocks < 12)
        g_animPlayPumpBlocks++;
    g_animPlayStreamer->Pump((CdStream *)anim->stream, g_animPlayPumpBlocks << 11);
    return AnimPlay_Step(anim, bm, clip, x, y, palette, drew, palFlags, arg9, arg10);
}
RE_HOOK(0x0050A385, AnimPlay_Update);

// @ 0x0050a477  AnimPlay_Close   (ANIMPLAY+0x14)
void __cdecl AnimPlay_Close(AnimPlayer **panim)
{
    AnimPlayer *p = *panim;
    g_animPlayTimer->Remove(p->frameTimer);
    g_animPlayTimer->Remove(p->syncTimer);
    if (g_animPlaySoundPaused != 0 && g_animPlaySound != 0)
        ((void (*)(void))g_animPlaySound[3])(); // resume the lip-sync sound
    AnimPlay_Nop(p);
    g_animPlayStreamer->Destroy((CdStream **)&p->stream);
    if (*panim != 0)
        g_animPlayMemory->Free(*panim, kPcplaySrc, 0x1d0);
    *panim = 0;
    g_animPlayFrame->ResetCodecs();
}
RE_HOOK(0x0050A477, AnimPlay_Close);

// @ 0x0050a5dd  AnimPlay_Step
// Frame pacing. Returns 6 until a frame is due; then adapts the frame timer period from syncTicks
// (display lead/lag, see docs/smush.md section 4) and runs the reader. The reader result is kept
// in anim->lastState; 5 (data not streamed yet) is retried on the next call without pacing.
s32 __cdecl AnimPlay_Step(AnimPlayer *anim, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y,
                          u32 *palette, u32 *drew, u32 *palFlags, s32 arg9, s32 arg10)
{
    if (anim->lastState == 5) {
        anim->lastState = AnimPlay_ReadStep(anim, bm, clip, x, y, palette, drew, palFlags, anim->flags,
                                            arg9, arg10);
        if (anim->lastState < 0)
            anim->failed = 1;
        return anim->lastState;
    }
    if (anim->framesDue == 0)
        return 6;

    s32 fill = g_animPlayStreamer->GetFillPercent((CdStream *)anim->stream);
    anim->syncTicks--;
    anim->framesDue = 0;
    s32 target = anim->targetPeriod;

    if (anim->syncTicks > 0 || anim->lastState == 2 || anim->lastState == 3 || anim->lastState == 4) {
        // display is ahead (or paused/looping): shorten the period
        if (anim->period > target)
            anim->period = target;
        if (anim->syncTicks == 1)
            anim->period -= target / 16;
        else
            anim->period -= target / 8;
        if (anim->period < 1)
            anim->period = 1;
    } else if (anim->syncTicks < 0) {
        // display lags: lengthen the period, at most 4/3 of the target
        if (anim->period < target)
            anim->period = target;
        if (anim->syncTicks == -1)
            anim->period += target / 16;
        else
            anim->period += target / 8;
        if (anim->period > (target * 4) / 3)
            anim->period = (target * 4) / 3;
    } else {
        // exactly on time: converge to the target
        anim->period = (anim->period + target) >> 1;
        if (anim->period > target + target / 8)
            anim->period -= target / 8;
        else if (anim->period >= target - target / 8)
            anim->period = target;
        else
            anim->period += target / 8;
    }
    g_animPlayTimer->SetPeriod(anim->frameTimer, anim->period);

    if (anim->syncTicks > 1)
        anim->behind = 1;
    else if (anim->syncTicks < 0)
        anim->behind = 0;

    // While 2+ frames behind, ask the decoder to skip frames (unless open flag 2: never drop).
    u32 flags = (anim->behind != 0 && (anim->flags & 2) == 0) ? (anim->flags | 0x8000) : anim->flags;
    anim->lastState = AnimPlay_ReadStep(anim, bm, clip, x, y, palette, drew, palFlags, flags, arg9, arg10);

    if (g_animPlayDebugOut != 0 && (g_animPlayDebugFlags & 0xc0000000) != 0) {
        // Timing overlay (debug only). The slots are the virtual-hercules text window calls.
        void **dbg = (void **)g_animPlayDebugOut;
        s32 attr = ((s32(*)(s32, s32))dbg[7])(4, 0x20);
        ((void (*)(s32, s32, s32))dbg[5])(0, 10, attr);
        ((void (*)(s32, s32))dbg[0])(0, 10);
        g_animPlayDebugOut->Printf("Buffer:      %ld%%    \n", (long)fill);
        g_animPlayDebugOut->Printf("Frame Delay: %ld (%ld target)     \n", (long)anim->period, (long)anim->targetPeriod);
        g_animPlayDebugOut->Printf("Sync Ticks:  %ld    \n", (long)anim->syncTicks);
        g_animPlayDebugOut->Printf("State:       %d    \n", (int)anim->lastState);
    }
    if (anim->lastState < 0)
        anim->failed = 1;
    if (anim->lastState == 1)
        anim->started = 1;
    return anim->lastState;
}
RE_HOOK(0x0050A5DD, AnimPlay_Step);

// ---------------------------------------------------------------------------------------------
// SANM reader (0050c7f0..0050d169). Format and states: docs/smush.md section 3.
// ---------------------------------------------------------------------------------------------

static u32 ReadBE32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }

static bool ChunkIs(const AnimPlayer *a, u32 sentinel) { return (intptr_t)a->chunk == (s32)sentinel; }

// @ 0x0050c7f0  AnimPlay_Rewind: reset the stream and the chunk state machine.
s32 __cdecl AnimPlay_Rewind(AnimPlayer *anim)
{
    g_animPlayStreamer->Reset((CdStream *)anim->stream);
    anim->fileFlags = 0;
    anim->frameNo = 0;
    anim->state = ANIM_STATE_NULL;
    anim->frameCount = 1;
    anim->loaded = 0;
    anim->stopRequest = 0;
    anim->swapMode = 0;
    anim->loopRequest = 0;
    anim->looping = 0;
    return 0;
}
RE_HOOK(0x0050C7F0, AnimPlay_Rewind);

// @ 0x0050c864  AnimPlay_Nop
void __cdecl AnimPlay_Nop(AnimPlayer *anim) { (void)anim; }
RE_HOOK(0x0050C864, AnimPlay_Nop);

// @ 0x0050ce75  AnimPlay_ReadChunk: fetch `size` bytes into anim->chunk (from the 'load' buffer
// while looping, else from the stream). chunk: -1 not available yet, 0 end of file.
void __cdecl AnimPlay_ReadChunk(AnimPlayer *anim, s32 size)
{
    if (anim->looping != 0) {
        anim->chunk = g_animPlayFrame->ReadLoadData(size);
        g_animPlayStreamer->GetFrame((CdStream *)anim->stream, -1);
        if (anim->chunk == 0) {
            anim->looping = 0;
            anim->loopArg50 = 0;
            anim->loopFrame = 0;
            anim->state = ANIM_STATE_WAIT;
        }
        return;
    }
    anim->chunk = g_animPlayStreamer->GetFrame((CdStream *)anim->stream, size);
    if (ChunkIs(anim, kChunkPending))
        return;
    if (anim->chunk == 0) { // end of file
        anim->frameNo = -1;
        anim->loaded = 0;
    }
}
RE_HOOK(0x0050CE75, AnimPlay_ReadChunk);

// @ 0x0050cf26  AnimPlay_ShouldSkipFrame: 1 while seeking to a start frame / limit (frame is read
// but not decoded or shown).
s32 __cdecl AnimPlay_ShouldSkipFrame(AnimPlayer *anim)
{
    if (anim->looping != 0)
        return 0;
    if (anim->loaded != 0) {
        if (anim->loopArg50 >= 0 && anim->frameNo > anim->loopArg50 + anim->loopFrame)
            return 1;
    } else if (anim->loopArg48 >= 0) {
        if (anim->frameNo < anim->loopArg48)
            return 1;
        anim->loopArg48 = -1;
    }
    g_animPlayFrameNoDbg = anim->frameNo;
    return 0;
}
RE_HOOK(0x0050CF26, AnimPlay_ShouldSkipFrame);

// @ 0x0050d0d7  AnimPlay_Abort   (ANIMPLAY+0x1c)
void __cdecl AnimPlay_Abort(AnimPlayer *anim)
{
    g_animPlayFrame->ResetCodecs();
    anim->stopRequest = 1;
}
RE_HOOK(0x0050D0D7, AnimPlay_Abort);

// @ 0x0050cf9d  AnimPlay_DecodeFrame: hand the current chunk to ANIMFRAME RenderFrame.
// The bitmap is cleared first unless flag 4 (keep contents) is set. Result bit 1 aborts the
// player; bit 2 re-syncs the frame timers (RenderFrame reports a codec stop as 2). Returns 0.
s32 __cdecl AnimPlay_DecodeFrame(AnimPlayer *anim, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y,
                                 u32 *palette, u32 *drew, u32 *palFlags, u32 flags, s32 arg9, s32 arg10)
{
    if (((flags | anim->fileFlags) & 4) == 0)
        Bitmap_Clear(bm, 0);
    u32 r = g_animPlayFrame->RenderFrame(bm, (s32 *)clip, x, y, palette, drew, palFlags,
                                         flags | anim->fileFlags, arg9, arg10, anim->chunk,
                                         anim->chunkSize);
    if (r & 1)
        AnimPlay_Abort(anim);
    if (r & 2)
        AnimPlay_ResetSync(anim);
    return 0;
}
RE_HOOK(0x0050CF9D, AnimPlay_DecodeFrame);

// @ 0x0050d03c  AnimPlay_ParseHeader: SHDR body. Palette (unless open flag 0x2000; flags |= 3),
// frame count, and the frame rate (frame time in microseconds at +0x0e, unless open flag 8).
void __cdecl AnimPlay_ParseHeader(AnimPlayer *anim, const u8 *shdr, u32 *palette, u32 *palFlags)
{
    anim->fileFlags = anim->openFlags;
    if ((anim->openFlags & 0x2000) == 0) {
        Mem_Copy(palette, shdr + 0x16, 0x400);
        *palFlags |= 3;
    }
    anim->frameCount = *(const s16 *)(shdr + 2);
    s32 frameTimeUs;
    __builtin_memcpy(&frameTimeUs, shdr + 0xe, 4); // unaligned
    if (frameTimeUs != 0 && (anim->openFlags & 8) == 0) {
        AnimPlay_SetRate(anim, 1000000 / frameTimeUs);
        AnimPlay_ResetSync(anim);
    }
}
RE_HOOK(0x0050D03C, AnimPlay_ParseHeader);

// @ 0x0050d0cc  AnimPlay_IsLoaded   (ANIMPLAY+0x18)
s32 __cdecl AnimPlay_IsLoaded(AnimPlayer *anim) { return anim->loaded; }
RE_HOOK(0x0050D0CC, AnimPlay_IsLoaded);

// @ 0x0050d146  AnimPlay_SetRange: remember the current frame and the start/limit arguments.
void __cdecl AnimPlay_SetRange(AnimPlayer *anim, s32 first, s32 count)
{
    anim->loopFrame = anim->frameNo;
    anim->loopArg48 = count;
    anim->loopArg50 = first;
}
RE_HOOK(0x0050D146, AnimPlay_SetRange);

// @ 0x0050d0ed  AnimPlay_Seek   (ANIMPLAY+0x20): start reading `name` (streamer source offset 8).
// 0 on success, -1 when the file cannot be opened.
s32 __cdecl AnimPlay_Seek(AnimPlayer *anim, const char *name, u32 openFlags, s32 first, s32 count,
                          s32 loop)
{
    anim->loopRequest = loop;
    anim->openFlags = openFlags;
    if (g_animPlayStreamer->SetSource((CdStream *)anim->stream, name, 8) != 0)
        return -1;
    anim->loaded = 1;
    AnimPlay_SetRange(anim, first, count);
    return 0;
}
RE_HOOK(0x0050D0ED, AnimPlay_Seek);

// @ 0x0050d169  AnimPlay_SetPause   (ANIMPLAY+0x24): mode 2 toggles, 4 single-step (when paused),
// 5 query, else sets swapMode (1 = pause). Returns swapMode.
s32 __cdecl AnimPlay_SetPause(AnimPlayer *anim, s32 mode)
{
    if (mode == 2)
        anim->swapMode = anim->swapMode != 0 ? 0 : 1;
    else if (mode == 4) {
        if (anim->swapMode != 0)
            anim->swapMode = 3;
    } else if (mode != 5)
        anim->swapMode = mode;
    return anim->swapMode;
}
RE_HOOK(0x0050D169, AnimPlay_SetPause);

// After a frame: end of file or continue, depending on the streamer / loop request.
static u32 StateAfterLastFrame(AnimPlayer *anim)
{
    if (g_animPlayStreamer->IsRestartReady((CdStream *)anim->stream) != 0 || anim->loopRequest != 0)
        return ANIM_STATE_NULL;
    return ANIM_STATE_END;
}

// @ 0x0050c869  AnimPlay_ReadStep: the chunk state machine. Reads chunk headers (state 'null'),
// bodies (FLHD, ANNO, SHDR, FRME) and handles 'end ', 'paws' and 'wait'.
// Returns: 0 frame shown, 1 frame shown (first 10), 2 loop frame, 3 paused, 4 last frame,
// 5 data not available yet, -1 stopped, -2 error.
s32 __cdecl AnimPlay_ReadStep(AnimPlayer *anim, InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y,
                              u32 *palette, u32 *drew, u32 *palFlags, u32 flags, s32 arg9, s32 arg10)
{
    if (anim->stopRequest != 0) {
        anim->stopRequest = 0;
        return -1;
    }
    for (;;) {
        switch (anim->state) {
        case ANIM_STATE_NULL:
            if (anim->loopRequest != 0) {
                anim->loopRequest = 0;
                anim->looping = 1;
            }
            AnimPlay_ReadChunk(anim, 8);
            if (ChunkIs(anim, kChunkPending))
                return 5;
            if (ChunkIs(anim, kChunkError))
                return -2;
            if (anim->chunk == 0)
                break;
            anim->state = ReadBE32(anim->chunk);
            anim->chunkSize = (s32)((ReadBE32(anim->chunk + 4) + 1) & ~1u); // padded to even
            break;

        case 0x464c4844: // 'FLHD'
            AnimPlay_ReadChunk(anim, anim->chunkSize);
            if (ChunkIs(anim, kChunkPending))
                return 5;
            if (ChunkIs(anim, kChunkError))
                return -2;
            g_animPlayFrame->ParseFlhd(anim->chunk, anim->chunkSize);
            anim->state = ANIM_STATE_NULL;
            break;

        case 0x414e4e4f: // 'ANNO'
            AnimPlay_ReadChunk(anim, anim->chunkSize);
            if (ChunkIs(anim, kChunkPending))
                return 5;
            if (ChunkIs(anim, kChunkError))
                return -2;
            anim->state = ANIM_STATE_NULL;
            break;

        case 0x53484452: // 'SHDR'
            AnimPlay_ReadChunk(anim, anim->chunkSize);
            if (ChunkIs(anim, kChunkPending))
                return 5;
            if (ChunkIs(anim, kChunkError))
                return -2;
            anim->state = ANIM_STATE_NULL;
            if (anim->chunk == 0)
                break;
            AnimPlay_ParseHeader(anim, anim->chunk, palette, palFlags);
            break;

        case 0x46524d45: { // 'FRME'
            AnimPlay_ReadChunk(anim, anim->chunkSize);
            if (ChunkIs(anim, kChunkPending))
                return 5;
            if (ChunkIs(anim, kChunkError))
                return -2;
            anim->state = ANIM_STATE_NULL;
            if (anim->chunk == 0)
                break;
            anim->frameNo++;
            if (anim->looping == 0 && AnimPlay_ShouldSkipFrame(anim) != 0) {
                // Seeking: read past the frame without showing it.
                if (anim->frameNo >= anim->frameCount - 1)
                    anim->state = StateAfterLastFrame(anim);
                break;
            }
            AnimPlay_DecodeFrame(anim, bm, clip, x, y, palette, drew, palFlags, flags, arg9, arg10);
            if (anim->frameNo >= anim->frameCount - 1 && anim->looping == 0) {
                anim->state = StateAfterLastFrame(anim);
            } else if (anim->swapMode == 1) {
                anim->state = ANIM_STATE_SWAP;
            } else if (anim->swapMode == 3) {
                anim->swapMode = 1;
            }
            if (anim->looping != 0)
                return 2;
            if (anim->frameNo < 10)
                return 1;
            return anim->frameNo < anim->frameCount - 1 ? 0 : 4;
        }

        case ANIM_STATE_SWAP: // paused: show the same frame again
            AnimPlay_DecodeFrame(anim, bm, clip, x, y, palette, drew, palFlags, flags, arg9, arg10);
            if (anim->swapMode != 1) {
                if (anim->swapMode == 3)
                    anim->swapMode = 1;
                anim->state = ANIM_STATE_NULL;
            }
            return 3;

        case ANIM_STATE_END:
            anim->frameNo++;
            if (AnimPlay_ShouldSkipFrame(anim) == 0)
                AnimPlay_DecodeFrame(anim, bm, clip, x, y, palette, drew, palFlags, flags, arg9, arg10);
            if (g_animPlayStreamer->IsRestartReady((CdStream *)anim->stream) != 0 ||
                (anim->loopRequest != 0 && g_animPlayFrame->ReadLoadData(-8) != 0))
                anim->state = ANIM_STATE_NULL;
            return 4;

        case ANIM_STATE_WAIT:
            if (g_animPlayStreamer->IsRestartReady((CdStream *)anim->stream) != 0 ||
                (anim->loopRequest != 0 && g_animPlayFrame->ReadLoadData(-8) != 0))
                anim->state = ANIM_STATE_NULL;
            return 5;

        default:
            g_animPlayHost->Error("Read invalid frame header %c%c%c%c -- CD may be dirty or damaged.",
                                  anim->state >> 24, anim->state >> 16, anim->state >> 8, anim->state);
            return -2;
        }
    }
}
RE_HOOK(0x0050C869, AnimPlay_ReadStep);

RE_VAR_DATA(0x0062DAA0, 0x10, LecModule, g_animPlayModule,
{
    (void*)AnimPlay_Register, (void*)AnimPlay_Unregister, (void*)AnimPlay_Startup, (void*)AnimPlay_Shutdown,
});

RE_VAR_DATA(0x0062DAB0, 0x34, AnimPlayVtbl, g_animPlayVtbl,
{
    (void*)AnimPlay_PlayFile, (void*)AnimPlay_Open, (void*)AnimPlay_GetFrameTimeMs, (void*)AnimPlay_Update,
    (void*)AnimPlay_Present, (void*)AnimPlay_Close, (void*)AnimPlay_IsLoaded, (void*)AnimPlay_Abort,
    (void*)AnimPlay_Seek, (void*)AnimPlay_SetPause, (void*)AnimPlay_SetRate, (void*)AnimPlay_ResetSync,
    (void*)AnimPlay_IsFrameReady,
});

RE_VAR_DATA(0x0062DAE8, 0xc, DebugVtbl, g_animPlayDebug,
{
    (void*)AnimPlay_DebugDescribe, (void*)AnimPlay_DebugSetFlags, (void*)AnimPlay_DebugGetFlags,
});
