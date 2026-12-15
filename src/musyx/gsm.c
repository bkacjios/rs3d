// lib/musyx/gsm: state handling of the GSM speech decoder (005bc440-005bcaec, 005bc9c3, 005bef13-005bef4b).
// The decoder core (Gsm_Pump, Gsm_DecodeFrame and the synthesis filters) stays original code.
#include "audio/lib.h"

// 005bc440: forward byte copy (callers may overlap)
void __fastcall Gsm_MemCpy(u8* dst, u8* src, u32 n)
{
    __asm__ volatile("rep movsb" : "+D"(dst), "+S"(src), "+c"(n) : : "memory");
}
RE_HOOK(0x005BC440, Gsm_MemCpy);

// 005bc48d
void __fastcall Gsm_MemSet(u8* dst, u8 val, u32 n)
{
    __asm__ volatile("rep stosb" : "+D"(dst), "+c"(n) : "a"(val) : "memory");
}
RE_HOOK(0x005BC48D, Gsm_MemSet);

// 005bc4c9: clear the first 0x190 bytes (history and filter state), nrp = 40; state 1 (prefill) when a
// source stream is given
void __fastcall Gsm_Init(GSM_DEC* d, u8* src, s16* outRing, u32 outRingLen)
{
    Gsm_MemSet((u8*)d, 0, 0x190);
    d->nrp = 0x28;
    d->src = src;
    d->outRing = outRing;
    d->outRingLen = outRingLen;
    d->drainLeft = 0;
    d->state = src ? 1 : 0;
    d->unk_41bc = 0;
    d->headerRate = 0;
    d->srcDwordsLeft = 0;
    d->framesLeft = 0;
    d->bitPos = 0;
    d->bytesLoaded = 0;
    d->bytesConsumed = 0;
    d->writePos = 0;
    d->readPos = 0;
    d->framesPerPump = 2;
    d->chunkLoaded = 0;
}
RE_HOOK(0x005BC4C9, Gsm_Init);

// 005bc9c3 / 005bef4b: big-endian u32 to host
u32 __fastcall Gsm_Swap32(u32 v)
{
    return v >> 24 | (v >> 8 & 0xff00) | (v << 8 & 0xff0000) | v << 24;
}
RE_HOOK(0x005BC9C3, Gsm_Swap32);

u32 __fastcall Gsm_Swap32b(u32 v)
{
    return v >> 24 | (v >> 8 & 0xff00) | (v << 8 & 0xff0000) | v << 24;
}
RE_HOOK(0x005BEF4B, Gsm_Swap32b);

// 005bca11: playback consumed n samples; returns how many the decoder had ready. Counts the tail down to
// state 4 (finished).
u32 __fastcall Gsm_Consume(GSM_DEC* d, u32 n)
{
    if (d->state != 3) return 0;
    if (d->drainLeft > 0) {
        d->drainLeft -= (s32)n;
        if (d->drainLeft <= 0) {
            d->state = 4;
            d->drainLeft = 0;
        }
    }
    u32 avail = d->writePos - d->readPos;
    u32 used = avail > n ? n : avail;
    d->readPos += used;
    return used;
}
RE_HOOK(0x005BCA11, Gsm_Consume);

// 005bcac8
void __fastcall Gsm_StartPlayback(GSM_DEC* d)
{
    if (d->state == 2) d->state = 3;
}
RE_HOOK(0x005BCAC8, Gsm_StartPlayback);

// 005bcaec
void __fastcall Gsm_Finish(GSM_DEC* d) { d->state = 4; }
RE_HOOK(0x005BCAEC, Gsm_Finish);

// 005bef13
void __fastcall Gsm_MemZero(u8* dst, u32 n)
{
    __asm__ volatile("rep stosb" : "+D"(dst), "+c"(n) : "a"(0) : "memory");
}
RE_HOOK(0x005BEF13, Gsm_MemZero);
