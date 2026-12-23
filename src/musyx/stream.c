// lib/musyx/stream: streaming voices (00599dc0-0059a1db). A stream is a looping sample covering a game
// buffer; every mix tick streamHandle compares the voice's play position with the last one and tells the
// game's callback which part of the buffer was consumed, so it can refill it. The callback is
// __fastcall: ECX = first range, EDX = its length (samples), stack = second range, its length, user.
#include <stdint.h>
#include "musyx/lib.h"

#define g_sndActive      RE_GLOBAL(0x006E1940, u8)
RE_VAR(0x007C1760, SND_STREAM[64], g_sndStreams);
RE_VAR_DEF(0x007C1760, 0x600, SND_STREAM[64], g_sndStreams);
#define g_synthOutputRate RE_GLOBAL(0x007DE90C, u32)

typedef u32 (__fastcall *StreamUpdateCb)(s16* buf1, u32 len1, s16* buf2, u32 len2, u32 user);

u32  __fastcall hwGetPos(u8 v);
void __fastcall hwFlushStream(void* buf, u32 n);
void __fastcall hw_CopyLoopGuard(s16* buf, s32 n);
void __fastcall hwInitSamplePlayback(u8 v, void* sampleInfo, u8 resetAdsr);
void __fastcall hwSetPitch(u8 v, u16 pitch);
void __fastcall hwSetVolume(u8 v, u32 vol, u32 pan, u32 span, u32 reverb);
void __fastcall hwStart(u8 v, u8 studio);

// 00599dc0
void __cdecl streamInit(void)
{
    for (s32 i = 0; i < (s32)g_synthNumVoices; i++) g_sndStreams[i].active = 0;
}
RE_HOOK(0x00599DC0, streamInit);

// 00599df6: per mix tick: report the consumed part of every active stream's buffer. When the play
// position wrapped, the range is split in two. A non-zero callback result flushes the written range.
void __cdecl streamHandle(void)
{
    for (s32 i = 0; i < (s32)g_synthNumVoices; i++) {
        SND_STREAM* s = &g_sndStreams[i];
        if (s->active != 1) continue;
        u32 pos = hwGetPos((u8)i);
        if (s->lastPos != pos) {
            if (s->lastPos < pos) {
                u32 r = ((StreamUpdateCb)s->callback)(s->buffer + s->lastPos, pos - s->lastPos, NULL, 0, s->user);
                if (r & 0xff) hwFlushStream(s->buffer + s->lastPos, pos - s->lastPos);
            } else {
                u32 r = ((StreamUpdateCb)s->callback)(s->buffer + s->lastPos, s->numSamples - s->lastPos, s->buffer,
                                                      pos, s->user);
                if (r & 0xff) {
                    hwFlushStream(s->buffer + s->lastPos, s->numSamples - s->lastPos);
                    hwFlushStream(s->buffer, pos);
                }
            }
        }
        s->lastPos = pos;
    }
}
RE_HOOK(0x00599DF6, streamHandle);

// 00599fbb: copy the first samples past the buffer end for the interpolator
void __cdecl streamFixGuards(void)
{
    for (s32 i = 0; i < (s32)g_synthNumVoices; i++)
        if (g_sndStreams[i].active == 1) hw_CopyLoopGuard(g_sndStreams[i].buffer, (s32)g_sndStreams[i].numSamples);
}
RE_HOOK(0x00599FBB, streamFixGuards);

// 0059a014: reserve a voice (voiceBlock) and play buffer as a looping sample at freq Hz. Returns the voice
// (stream id) or -1.
s32 __fastcall sndStreamAlloc(u8 prio, s16* buffer, u32 numSamples, u32 freq, u8 vol, u8 pan, u8 span, u8 auxVol,
                              void* cb, u32 user)
{
    if (!g_sndActive) return -1;
    hwDisableIrq();
    s32 v = voiceBlock(prio);
    if (v != -1) {
        SND_STREAM* s = &g_sndStreams[v];
        s->buffer = buffer;
        s->numSamples = numSamples;
        s->callback = (SND_STREAM_UPDATE_CALLBACK)cb;
        s->active = 1;
        s->lastPos = 0;
        s->user = user;
        MUSYX_SAMPLE_INFO info;
        info.rateKey = freq | 0x400000;
        info.addr = buffer;
        info.startOffset = 0;
        info.numSamples = numSamples;
        info.loopStart = 0;
        info.loopLength = numSamples;
        info.format = 0;
        hwInitSamplePlayback((u8)v, &info, 1);
        f32 ratio = (f32)((double)freq / (double)(s32)g_synthOutputRate);
        hwSetPitch((u8)v, (u16)(s32)(ratio * 4096.0f));
        hwSetVolume((u8)v, (u32)vol << 16, (u32)pan << 16, (u32)span << 16, (u32)auxVol << 16);
        hwStart((u8)v, 0);   // second argument is (vol << 16) & 0xff
    }
    hwEnableIrq();
    return v;
}
RE_HOOK(0x0059A014, sndStreamAlloc);

// 0059a162: bytes needed: samples plus 4 guard samples
u32 __fastcall sndStreamAllocLength(u32 numSamples) { return numSamples * 2 + 8; }
RE_HOOK(0x0059A162, sndStreamAllocLength);

// 0059a174
void __fastcall sndStreamMixParameter(s32 stid, u8 vol, u8 pan, u8 span, u8 auxVol)
{
    if (!g_sndActive || stid == -1) return;
    hwDisableIrq();
    hwSetVolume((u8)stid, (u32)vol << 16, (u32)pan << 16, (u32)span << 16, (u32)auxVol << 16);
    hwEnableIrq();
}
RE_HOOK(0x0059A174, sndStreamMixParameter);

// 0059a1db
void __fastcall sndStreamFree(s32 stid)
{
    if (!g_sndActive) return;
    hwDisableIrq();
    if (g_sndStreams[stid].active == 1) {
        g_sndStreams[stid].active = 0;
        voiceUnblock(stid);
    }
    hwEnableIrq();
}
RE_HOOK(0x0059A1DB, sndStreamFree);
