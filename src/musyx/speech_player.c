// lib/musyx/speech_player: GSM speech player (0059d0b0-0059dbf4). Eight slots, each with a GSM decoder
// that fills a MusyX stream buffer from the 'speech' bank. A 10 ms HAL timer hook (SpeechPlayer_TimerTick)
// decodes ahead, starts the stream when the decoder has pre-filled it and retires finished slots.
#include <windows.h>
#include "musyx/lib.h"

#define g_speechNextId      RE_GLOBAL(0x006E1BA0, u32)
RE_VAR(0x006E1BA8, SPEECH_SLOT[8], g_speechSlots);
RE_VAR_DEF(0x006E1BA8, 0x20f40, SPEECH_SLOT[8], g_speechSlots);
RE_VAR(0x00702AE8, HANDLE, g_speechSem);
RE_VAR_DEF(0x00702AE8, 0x4, HANDLE, g_speechSem);
#define g_speechOwnsBank    RE_GLOBAL(0x00702AEC, u8)
#define g_speechActive      RE_GLOBAL(0x00702AED, u8)
#define g_speechLockDepth   RE_GLOBAL(0x00702AF0, s32)
RE_VAR(0x007DF128, u32 *, g_speechBankEntries);
RE_VAR_DEF(0x007DF128, 0x4, u32 *, g_speechBankEntries);
RE_VAR(0x007DF12C, u8 *, g_speechBank);
RE_VAR_DEF(0x007DF12C, 0x4, u8 *, g_speechBank);
#define g_speechBankCount   RE_GLOBAL(0x007DF130, u32)

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x005BC4C9, void, __fastcall, Gsm_Init, (GSM_DEC* d, u8* src, s16* buf, u32 numSamples));
RE_FUNC(0x005BC5C7, void, __fastcall, Gsm_Pump, (GSM_DEC* d));
RE_FUNC(0x005BCAC8, void, __fastcall, Gsm_StartPlayback, (GSM_DEC* d));
RE_FUNC(0x005BCAEC, void, __fastcall, Gsm_Finish, (GSM_DEC* d));
RE_FUNC(0x005BCA11, void, __fastcall, Gsm_Consume, (GSM_DEC* d, u32 n));

u32 __fastcall hal_AddHook(void* fn);
void __fastcall hal_RemoveHook(void* fn);
s32 __fastcall sndStreamAlloc(u8 prio, s16* buffer, u32 numSamples, u32 freq, u8 vol, u8 pan, u8 span, u8 auxVol,
                              void* cb, u32 user);
u32 __fastcall sndStreamAllocLength(u32 numSamples);
void __fastcall sndStreamMixParameter(s32 stid, u8 vol, u8 pan, u8 span, u8 auxVol);
void __fastcall sndStreamFree(s32 stid);

// 0059d273: big-endian u32 to host
u32 __fastcall SpeechPlayer_Swap32(u32 v)
{
    return v >> 24 | (v >> 8 & 0xff00) | (v << 8 & 0xff0000) | v << 24;
}
RE_HOOK(0x0059D273, SpeechPlayer_Swap32);

// 0059d2c1: nesting lock around the slot table. The result is only handed back to Unlock.
u32 __cdecl SpeechPlayer_Lock(void)
{
    if (g_speechLockDepth == 0) WaitForSingleObject(g_speechSem, INFINITE);
    g_speechLockDepth++;
    return 0;
}
RE_HOOK(0x0059D2C1, SpeechPlayer_Lock);

// 0059d2ee
void __fastcall SpeechPlayer_Unlock(u32 token)
{
    (void)token;
    g_speechLockDepth--;
    if (g_speechLockDepth == 0) ReleaseSemaphore(g_speechSem, 1, NULL);
}
RE_HOOK(0x0059D2EE, SpeechPlayer_Unlock);

// 0059d320: next unique speech id; skips ids held by other live slots and -1
u32 __fastcall SpeechPlayer_AssignId(u32 slot)
{
    for (;;) {
        u32 i;
        for (i = 0; i < 8; i++)
            if (g_speechSlots[i].state != 0 && i != slot && g_speechSlots[i].id == g_speechNextId) break;
        if (i == 8) break;
        g_speechNextId++;
        if (g_speechNextId == 0xffffffff) g_speechNextId = 0;
    }
    g_speechSlots[slot].id = g_speechNextId;
    g_speechNextId++;
    if (g_speechNextId == 0xffffffff) g_speechNextId = 0;
    return g_speechSlots[slot].id;
}
RE_HOOK(0x0059D320, SpeechPlayer_AssignId);

// 0059d447: live slot of a speech id, or -1
s32 __fastcall SpeechPlayer_FindSlot(s32 id)
{
    for (u32 i = 0; i < 8; i++)
        if (g_speechSlots[i].state != 0 && g_speechSlots[i].id == (u32)id) return (s32)i;
    return -1;
}
RE_HOOK(0x0059D447, SpeechPlayer_FindSlot);

// 0059d49f: state 1 (decoding): free the buffer; state 2 (playing): finish the decoder and let the timer
// retire the slot after 4 ticks
void __fastcall SpeechPlayer_StopSlot(u32 slot)
{
    SPEECH_SLOT* s = &g_speechSlots[slot];
    u8 st = s->state;
    if (st == 1) {
        gsys_free(s->buffer);
        s->state = 0;
    } else if (st == 2) {
        Gsm_Finish(&s->dec);
        s->state = 3;
        s->stopCountdown = 4;
    }
}
RE_HOOK(0x0059D49F, SpeechPlayer_StopSlot);

#ifdef RE_ENHANCEMENTS
// A slot can also play samples as they are, of a sound that a mod brings (main/speech_files.h); they stay the caller's.
static struct { const s16* pcm; u32 samples; } s_plain[8];     // pcm NULL: a line of the bank

// As Gsm_Pump, for a slot of s_plain.
static void SpeechPlayer_PumpPlain(GSM_DEC* d, const s16* pcm, u32 samples)
{
    for (s32 budget = d->framesPerPump; d->writePos - d->readPos < d->outRingLen - 0xa0 && 0 < budget; budget--) {
        s16* out = d->outRing + d->writePos % d->outRingLen;
        const u32 at = d->writePos, left = d->framesLeft && at < samples ? samples - at : 0, n = left < 0xa0 ? left : 0xa0;
        for (u32 i = 0; i < 0xa0; i++)
            out[i] = i < n ? pcm[at + i] : 0;
        d->writePos += 0xa0;
        if (d->framesLeft != 0 && --d->framesLeft == 0)
            d->drainLeft = (s32)d->outRingLen;
    }
    if (d->state == 1 && d->outRingLen - 0x140 <= d->writePos - d->readPos) d->state = 2;
}
#endif

// 0059d0b0: start a line from the speech bank. rate 0 picks 8000 or 16000 Hz from the bank entry's top byte.
// Returns the speech id or -1.
s32 __fastcall SpeechPlayer_Play(u32 index, u32 rate, u8 prio, u8 vol, u8 pan, u8 span, u8 auxVol)
{
    if (!g_speechActive) return -1;
    u32 lk = SpeechPlayer_Lock();
    if (index < g_speechBankCount) {
        s32 i;
        for (i = 0; i < 8; i++)
            if (g_speechSlots[i].state == 0) break;
        if (i != 8) {
            SPEECH_SLOT* s = &g_speechSlots[i];
            if (rate == 0) {
                u32 e = SpeechPlayer_Swap32(g_speechBankEntries[index]);
                rate = ((e >> 24 & 0xff) ? 8000 : 0) + 8000;
            }
            s->prio = prio;
            s->rate = rate;
            s->vol = vol;
            s->pan = pan;
            s->span = span;
            s->auxVol = auxVol;
            s->bufferSamples = (((rate << 3) / 30 + 159) / 160) * 160;
            s->buffer = (s16*)gsys_malloc(sndStreamAllocLength(s->bufferSamples), 0);
            if (s->buffer) {
                u32 off = SpeechPlayer_Swap32(g_speechBankEntries[index]);
                Gsm_Init(&s->dec, g_speechBank + (off & 0xffffff), s->buffer, s->bufferSamples);
#ifdef RE_ENHANCEMENTS
                s_plain[i].pcm = NULL;
#endif
                s->streamId = -1;
                s->state = 1;
                SpeechPlayer_Unlock(lk);
                return (s32)SpeechPlayer_AssignId((u32)i);
            }
        }
    }
    SpeechPlayer_Unlock(lk);
    return -1;
}
RE_HOOK(0x0059D0B0, SpeechPlayer_Play);

#ifdef RE_ENHANCEMENTS
// The same for samples of the caller's, which stay until the player is shut down. rate up to 48000.
s32 SpeechPlayer_PlayPcm(const s16* pcm, u32 samples, u32 rate, u8 prio, u8 vol, u8 pan, u8 span, u8 auxVol)
{
    const u32 frames = (samples + 159) / 160;
    if (!g_speechActive || frames == 0 || frames > 0xffff) return -1;
    u32 lk = SpeechPlayer_Lock();
    for (s32 i = 0; i < 8; i++) {
        SPEECH_SLOT* s = &g_speechSlots[i];
        if (s->state != 0) continue;
        s->prio = prio;
        s->rate = rate;
        s->vol = vol;
        s->pan = pan;
        s->span = span;
        s->auxVol = auxVol;
        s->bufferSamples = (((rate << 3) / 30 + 159) / 160) * 160;
        s->buffer = (s16*)gsys_malloc(sndStreamAllocLength(s->bufferSamples), 0);
        if (!s->buffer) break;
        Gsm_Init(&s->dec, (u8*)pcm, s->buffer, s->bufferSamples);
        s->dec.framesLeft = (u16)frames;
        s->dec.framesPerPump = (s8)(rate / 8000 + 2);   // each 10 ms: faster than it is played
        s_plain[i].pcm = pcm;
        s_plain[i].samples = samples;
        s->streamId = -1;
        s->state = 1;
        SpeechPlayer_Unlock(lk);
        return (s32)SpeechPlayer_AssignId((u32)i);
    }
    SpeechPlayer_Unlock(lk);
    return -1;
}
#endif

// 0059d3fa
u8 __fastcall SpeechPlayer_Stop(s32 id)
{
    if (id == -1 || !g_speechActive) return 0;
    s32 slot = SpeechPlayer_FindSlot(id);
    if (slot == -1) return 0;
    u32 lk = SpeechPlayer_Lock();
    SpeechPlayer_StopSlot((u32)slot);
    SpeechPlayer_Unlock(lk);
    return 1;
}
RE_HOOK(0x0059D3FA, SpeechPlayer_Stop);

// 0059d527
u8 __fastcall SpeechPlayer_IsPlaying(s32 id)
{
    if (!g_speechActive) return 0;
    s32 slot = SpeechPlayer_FindSlot(id);
    if (slot == -1) return 0;
    return g_speechSlots[slot].state != 0;
}
RE_HOOK(0x0059D527, SpeechPlayer_IsPlaying);

// 0059d56f: live volume change; the fifth argument is the aux send
u8 __fastcall SpeechPlayer_SetMix(s32 id, u8 vol, u8 pan, u8 span, u8 auxVol)
{
    if (!g_speechActive) return 0;
    s32 slot = SpeechPlayer_FindSlot(id);
    if (slot == -1) return 0;
    u32 lk = SpeechPlayer_Lock();
    SPEECH_SLOT* s = &g_speechSlots[slot];
    if (s->streamId != -1) sndStreamMixParameter(s->streamId, vol, pan, span, auxVol);
    s->pan = pan;
    s->span = span;
    s->vol = vol;
    SpeechPlayer_Unlock(lk);
    return 1;
}
RE_HOOK(0x0059D56F, SpeechPlayer_SetMix);

// 0059d91c: stream refill callback. Only advances the decoder; it writes into the stream buffer itself.
u8 __fastcall SpeechPlayer_StreamCallback(s16* buf1, u32 len1, s16* buf2, u32 len2, u32 slot)
{
    (void)buf1; (void)buf2;
    if (g_speechActive) {
        Gsm_Consume(&g_speechSlots[slot].dec, len1 + len2);
        g_speechSlots[slot].samplesPlayed += len1 + len2;
    }
    return 0;
}
RE_HOOK(0x0059D91C, SpeechPlayer_StreamCallback);

// 0059d97b / 0059d98e
void __cdecl SpeechPlayer_LockRaw(void) { WaitForSingleObject(g_speechSem, INFINITE); }
RE_HOOK(0x0059D97B, SpeechPlayer_LockRaw);
void __cdecl SpeechPlayer_UnlockRaw(void) { ReleaseSemaphore(g_speechSem, 1, NULL); }
RE_HOOK(0x0059D98E, SpeechPlayer_UnlockRaw);

// 0059d622: 10 ms timer hook
void __cdecl SpeechPlayer_TimerTick(void)
{
    if (!g_speechActive) return;
    SpeechPlayer_LockRaw();
    for (s32 i = 0; i < 8; i++) {
        SPEECH_SLOT* s = &g_speechSlots[i];
        if (s->state == 0) continue;
#ifdef RE_ENHANCEMENTS
        if (s_plain[i].pcm != NULL)
            SpeechPlayer_PumpPlain(&s->dec, s_plain[i].pcm, s_plain[i].samples);
        else
#endif
            Gsm_Pump(&s->dec);
        switch (s->state) {
        case 1:
            if (s->dec.state == 2) {
                s->durationSec = (f32)((double)(f32)s->dec.framesLeft * 160.0f / (double)(s32)s->rate);
                s->samplesPlayed = 0;
                s->state = 2;
                Gsm_StartPlayback(&s->dec);
                s->streamId = sndStreamAlloc(s->prio, s->buffer, s->bufferSamples, s->rate, s->vol, s->pan, s->span,
                                             s->auxVol, (void*)SpeechPlayer_StreamCallback, (u32)i);
                if (s->streamId == -1) {
                    Gsm_Finish(&s->dec);
                    gsys_free(s->buffer);
                    s->state = 0;
                }
            }
            break;
        case 2:
            if (s->dec.state == 4) {
                s->state = 3;
                s->stopCountdown = 4;
            }
            break;
        case 3:
            if (s->stopCountdown == 0) {
                gsys_free(s->buffer);
                s->state = 0;
            } else {
                if (s->stopCountdown == 2) {
                    sndStreamFree(s->streamId);
                    s->streamId = -1;
                }
                s->stopCountdown--;
            }
            break;
        }
    }
    SpeechPlayer_UnlockRaw();
}
RE_HOOK(0x0059D622, SpeechPlayer_TimerTick);

// 0059d9a3: seconds played so far (while playing) and the line length
f32 __fastcall SpeechPlayer_GetProgress(s32 id, f32* durationSec)
{
    if (id != -1 && g_speechActive) {
        s32 slot = SpeechPlayer_FindSlot(id);
        if (slot != -1) {
            u32 lk = SpeechPlayer_Lock();
            SPEECH_SLOT* s = &g_speechSlots[slot];
            f32 t = 0.0f;
            if (s->state == 2) t = (f32)((double)(unsigned long long)s->samplesPlayed / (double)(s32)s->rate);
            *durationSec = s->durationSec;
            SpeechPlayer_Unlock(lk);
            return t;
        }
    }
    return 0.0f;
}
RE_HOOK(0x0059D9A3, SpeechPlayer_GetProgress);

// 0059da6a: bank = 'speech' file: big-endian count, then count big-endian entries
u8 __fastcall SpeechPlayer_SetBank(u8* bank, u32 unused)
{
    (void)unused;
    if (!g_speechActive) return 0;
    g_speechBank = bank;
    g_speechBankEntries = (u32*)(bank + 4);
    g_speechBankCount = SpeechPlayer_Swap32(*(u32*)bank);
    return 1;
}
RE_HOOK(0x0059DA6A, SpeechPlayer_SetBank);

// 0059db25 / 0059dbf4
void __cdecl SpeechPlayer_CreateLock(void) { g_speechSem = CreateSemaphoreA(NULL, 1, 1, NULL); }
RE_HOOK(0x0059DB25, SpeechPlayer_CreateLock);
void __cdecl SpeechPlayer_DestroyLock(void) { CloseHandle(g_speechSem); }
RE_HOOK(0x0059DBF4, SpeechPlayer_DestroyLock);

// 0059daaf
void __cdecl SpeechPlayer_Init(void)
{
    g_speechBankEntries = NULL;
    for (s32 i = 0; i < 8; i++) {
        Gsm_Init(&g_speechSlots[i].dec, NULL, NULL, 0);
        g_speechSlots[i].state = 0;
    }
    SpeechPlayer_CreateLock();
    hal_AddHook((void*)SpeechPlayer_TimerTick);
    g_speechActive = 1;
    g_speechNextId = 0;
}
RE_HOOK(0x0059DAAF, SpeechPlayer_Init);

// 0059db3d: spin until every slot is free
void __cdecl SpeechPlayer_WaitAllIdle(void)
{
    s32 i;
    do {
        for (i = 0; i < 8 && ((volatile SPEECH_SLOT*)&g_speechSlots[i])->state == 0; i++) {}
    } while (i != 8);
}
RE_HOOK(0x0059DB3D, SpeechPlayer_WaitAllIdle);

// 0059db7c
void __cdecl SpeechPlayer_Exit(void)
{
    u32 lk = SpeechPlayer_Lock();
    for (s32 i = 0; i < 8; i++) SpeechPlayer_StopSlot((u32)i);
    SpeechPlayer_Unlock(lk);
    SpeechPlayer_WaitAllIdle();
    g_speechActive = 0;
    hal_RemoveHook((void*)SpeechPlayer_TimerTick);
    if (g_speechBankEntries && g_speechOwnsBank) gsys_free(g_speechBankEntries);
    SpeechPlayer_DestroyLock();
}
RE_HOOK(0x0059DB7C, SpeechPlayer_Exit);
