// Fett/source/Sound.c (file name guessed): the shell's sound slot table and the "sou_*" script
// natives. 256 slots, each (state, sample id): state 0 free, 1 bound to a sample, 2 reserved by
// FettSound_SetKind2. The samples are played through the SND (MusyX) API.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "re/hook.h"
#include "Fett/source/fett.h"

RE_FUNC(0x0058EE59, u32, __fastcall, sndFXStart, (u16 fxId, u8 vol, u8 pan));
RE_FUNC(0x0058F878, u32, __fastcall, sndFXKeyOff, (u32 vid));

#define SOUND_SLOTS 256
#define ERR_BAD_SLOT (-0x69)

typedef struct FettSoundSlot {
    s32 state;      // +0
    s32 sampleId;   // +4, -1 = none
} FettSoundSlot;

#define g_soundSlots RE_ARRAY(0x006A62C0, FettSoundSlot)

s32 __cdecl FettSound_InitTable(void)   // 00503320
{
    for (s32 i = 0; i < SOUND_SLOTS; i++) {
        g_soundSlots[i].state = 0;
        g_soundSlots[i].sampleId = -1;
    }
    return 0;
}
RE_HOOK(0x00503320, FettSound_InitTable);

void __cdecl FettSound_Free(s32 slot) { g_soundSlots[slot].state = 0; }   // 00503456
RE_HOOK(0x00503456, FettSound_Free);

// 00503363 and 00503394 are two identical copies (one per shutdown path).
void __cdecl FettSound_Reset1(void)
{
    for (s32 i = 0; i < SOUND_SLOTS; i++)
        FettSound_Free(i);
}
RE_HOOK(0x00503363, FettSound_Reset1);
void __cdecl FettSound_Reset2(void)
{
    for (s32 i = 0; i < SOUND_SLOTS; i++)
        FettSound_Free(i);
}
RE_HOOK(0x00503394, FettSound_Reset2);

s32 __cdecl FettSound_SetKind2(s32 slot)   // 005033c5
{
    if (slot < 0 || slot >= SOUND_SLOTS)
        return ERR_BAD_SLOT;
    FettSound_Free(slot);
    g_soundSlots[slot].state = 2;
    return 0;
}
RE_HOOK(0x005033C5, FettSound_SetKind2);

s32 __cdecl sou_SoundLoad(s32 slot, s32 soundId)   // 00503407
{
    if (slot < 0 || slot >= SOUND_SLOTS)
        return ERR_BAD_SLOT;
    FettSound_Free(slot);
    g_soundSlots[slot].sampleId = soundId;
    g_soundSlots[slot].state = 1;
    return 0;
}
RE_HOOK(0x00503407, sou_SoundLoad);

s32 __cdecl sou_SoundStop(s32 voice)   // 00503469
{
    if (voice >= 0)
        sndFXKeyOff((u32)voice);
    return 0;
}
RE_HOOK(0x00503469, sou_SoundStop);

s32 __cdecl sou_SoundStopAll(void) { return 0; }          // 0050347e (stub)
RE_HOOK(0x0050347E, sou_SoundStopAll);
s32 __cdecl sou_SoundSetHVol(s32 vol) { (void)vol; return 0; }   // 00503485 (stub)
RE_HOOK(0x00503485, sou_SoundSetHVol);
s32 __cdecl sou_SoundGetHVol(void) { return 0; }          // 0050348c (stub)
RE_HOOK(0x0050348C, sou_SoundGetHVol);

// 00503493: starts the bound sample and returns the voice id; -1 when the slot is free or unbound.
s32 __cdecl sou_SoundStart(s32 slot, s32 vol, s32 pan)
{
    if (slot < 0 || slot >= SOUND_SLOTS)
        return ERR_BAD_SLOT;
    if (g_soundSlots[slot].state == 0 || g_soundSlots[slot].sampleId == -1)
        return -1;
    return (s32)sndFXStart((u16)g_soundSlots[slot].sampleId, (u8)vol, (u8)pan);
}
RE_HOOK(0x00503493, sou_SoundStart);

// 005034e9 / 00503518: volume is not stored; both only validate the slot.
s32 __cdecl sou_SoundSetVol(s32 slot, s32 vol)
{
    (void)vol;
    if (slot < 0 || slot >= SOUND_SLOTS)
        return ERR_BAD_SLOT;
    return g_soundSlots[slot].state == 0 ? -1 : 0;
}
RE_HOOK(0x005034E9, sou_SoundSetVol);
s32 __cdecl sou_SoundGetVol(s32 slot)
{
    if (slot < 0 || slot >= SOUND_SLOTS)
        return ERR_BAD_SLOT;
    return g_soundSlots[slot].state == 0 ? -1 : 0;
}
RE_HOOK(0x00503518, sou_SoundGetVol);

// 00503547 (called by FettObject_HandleInput for UI click sounds): like sou_SoundStart, but the
// volume and pan are clamped (outside 0..0x7f, other than 0xff, becomes 0xff = default), the
// voice id is dropped and an unbound sample is not an error.
s32 __cdecl FettSound_Play(s32 slot, s32 vol, s32 pan)
{
    if (slot < 0 || slot >= SOUND_SLOTS)
        return ERR_BAD_SLOT;
    if (g_soundSlots[slot].state == 0)
        return -1;
    if ((vol < 0 || vol > 0x7f) && vol != 0xff)
        vol = 0xff;
    if ((pan < 0 || pan > 0x7f) && pan != 0xff)
        pan = 0xff;
    if (g_soundSlots[slot].sampleId != -1)
        sndFXStart((u16)g_soundSlots[slot].sampleId, (u8)vol, (u8)pan);
    return 0;
}
RE_HOOK(0x00503547, FettSound_Play);

void __cdecl sou_SoundLoadAllSounds(void)   // 005035d2: sample i in slot i for i = 1..0x93
{
    for (s32 i = 1; i < 0x94; i++)
        sou_SoundLoad(i, i);
}
RE_HOOK(0x005035D2, sou_SoundLoadAllSounds);
