// main/Speech.c: speech queue and playback front end over the speech player (SpeechPlayer_*,
// GSM "MORT" streams, not yet decompiled). Original source path
// D:\Scoundrel\Code\RoguePC\src\main\Speech.c.
//
// Eight playback slots are used round-robin; a "handle" is slot+1 (0 = none). A 16 entry ring
// queue holds lines waiting for their pre-delay. Music is ducked (sndVolume2 on groups 0xfd and
// 0xfe) while a line flagged 2 or 4 waits and plays.
#include <windows.h>
#include "re/hook.h"
#include "main/gsys_decl.h"
#include "main/game_flags.h"
#include "main/game.h"

#include <stdint.h>
#include <string.h>

typedef struct SpeechQueueEntry SpeechQueueEntry;
struct SpeechQueueEntry {       // g_speechQueue[16] @ 0064c0e8
    float    delay;             // seconds before the line starts
    int16_t  speechId;          // 0..0x2f3
    uint16_t flags;             // SPEECH_F_* (musyx/types.h)
    uint8_t  volume;            // 0..127
    uint8_t  pad[3];
};
_Static_assert(sizeof(SpeechQueueEntry) == 0xc, "SpeechQueueEntry");

#define g_speechDisabled   RE_GLOBAL(0x0064C078, uint8_t)
#define g_speechHold       RE_GLOBAL(0x0064C07C, uint8_t)
#define g_speechQueueFree  RE_GLOBAL(0x0064C080, uint8_t)       // 16 = empty
RE_VAR(0x0064C084, void *, SpeechRAM);
RE_VAR_DEF(0x0064C084, 0x4, void *, SpeechRAM);
#define g_speechGain       RE_GLOBAL(0x0064C088, float)         // baseGain * scale
#define g_speechChannelId  RE_ARRAY(0x0064C090, uint32_t)       // [8], -1 free
#define g_speechGainScale  RE_GLOBAL(0x0064C0B0, float)
#define g_speechNextSlot   RE_GLOBAL(0x0064C0B4, int16_t)
#define g_speechLocked     RE_GLOBAL(0x0064C0B8, uint8_t)
#define g_speechQueueTail  RE_GLOBAL(0x0064C0BC, uint8_t)
#define g_speechQueueHead  RE_GLOBAL(0x0064C0C0, uint8_t)
#define g_speechCurHandle  RE_GLOBAL(0x0064C0C4, uint8_t)       // 1..8, 0 none
#define g_speechChannelVol RE_ARRAY(0x0064C0C8, uint8_t)        // [8] unscaled volume per slot
#define SpeechPackageHandle   RE_GLOBAL(0x0064C0D0, int)        // gsys resource slot when no RAM copy
#define g_speechCurId      RE_GLOBAL(0x0064C0D4, uint16_t)
#define g_speechBaseGain   RE_GLOBAL(0x0064C0D8, float)         // volume/127
#define g_speechDelay      RE_GLOBAL(0x0064C0DC, float)
#define g_speechFade       RE_GLOBAL(0x0064C0E0, float)
#define g_speechQueue      RE_ARRAY(0x0064C0E8, SpeechQueueEntry)
#define g_speechSampleMap  RE_ARRAY(0x005FBD10, int16_t)        // [756] speechId -> bank entry

static const char kSrc[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\Speech.c";
#define SPEECH_NUM_PACKAGES 1   // speech banks to choose from
static const char* const kSpeechPackages[SPEECH_NUM_PACKAGES] = { "speech" };

// Original library functions.
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (const char* name));
RE_FUNC(0x0059DAAF, void, __cdecl, SpeechPlayer_Init, (void));
RE_FUNC(0x0059DB7C, void, __cdecl, SpeechPlayer_Exit, (void));
RE_FUNC(0x0059DA6A, uint8_t, __fastcall, SpeechPlayer_SetBank, (void* bank, uint32_t thread));
RE_FUNC(0x0059D0B0, int, __fastcall, SpeechPlayer_Play, (uint32_t index, uint32_t rate, uint8_t prio, uint8_t vol, uint8_t pan, uint8_t span, uint8_t auxVol));
RE_FUNC(0x0059D3FA, uint8_t, __fastcall, SpeechPlayer_Stop, (int id));
RE_FUNC(0x0059D527, uint8_t, __fastcall, SpeechPlayer_IsPlaying, (int id));
// 5 args: id in ECX, vol in DL, three stack bytes (ret 0xc). The fifth is unknown; callers pass 0.
RE_FUNC(0x0059D56F, uint8_t, __fastcall, SpeechPlayer_SetMix, (int id, uint8_t vol, uint8_t pan, uint8_t span, uint8_t unk));
RE_FUNC(0x0059D9A3, float, __fastcall, SpeechPlayer_GetProgress, (int id, float* durationSec));
RE_FUNC(0x00593722, void, __fastcall, sndVolume2, (uint8_t vol, uint16_t timeMs, uint8_t group));
RE_FUNC(0x0048BD0C, void, __cdecl, Subtitles_Show, (uint16_t textIndex, int speechHandle));
RE_FUNC(0x0048BD4D, void, __cdecl, Subtitles_Clear, (void));

#define channelId(handle) (g_speechChannelId[(uint8_t)(handle) - 1])

// 0048b0a0: empty the queue, no current line, timers 0.
void __cdecl Speech_ResetQueue()
{
    g_speechQueueTail = 0;
    g_speechQueueHead = 0;
    g_speechQueueFree = 16;
    g_speechCurHandle = 0;
    g_speechDelay = 0.0f;
    g_speechFade = 0.0f;
}
RE_HOOK(0x0048B0A0, Speech_ResetQueue);

// 0048b1c8: stop slot (0..7) if in use.
void __cdecl Speech_StopSlot(uint8_t slot)
{
    if (g_speechChannelId[slot] != 0xFFFFFFFFu) {
        if (SpeechPlayer_IsPlaying(g_speechChannelId[slot]))
            SpeechPlayer_Stop(g_speechChannelId[slot]);
        g_speechChannelId[slot] = 0xFFFFFFFFu;
    }
}
RE_HOOK(0x0048B1C8, Speech_StopSlot);

#ifdef RE_ENHANCEMENTS
// More lines, from mods/hangar_speech.bin if it is there: a bank like data/speech, which tools/extract/leader_speech.py makes
// from the player's own discs of Rogue Leader and Rebel Strike. Its entries go behind those of the game's bank; ids from SPEECH_EXTRA on.
static uint32_t s_extraFirst, s_extraCount;

static uint32_t Be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static uint8_t* ReadExtra(uint32_t* size)
{
    HANDLE h = CreateFileA("mods\\hangar_speech.bin", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    const DWORD length = GetFileSize(h, NULL);
    DWORD got = 0;
    uint8_t* file = length >= 8 && length < 0x800000 ? (uint8_t*)gsys_malloc(length, 0) : NULL;
    if (file != NULL)
        ReadFile(h, file, length, &got, NULL);
    CloseHandle(h);
    bool good = file != NULL && got == length;
    const uint32_t count = good ? Be32(file) : 0;
    good = good && count > 0 && count <= 64 && 4 + count * 4 <= length;
    for (uint32_t i = 0; good && i < count; i++) {
        const uint32_t at = Be32(file + 4 + i * 4) & 0xffffff;
        good = at + 12 <= length && memcmp(file + at, "MORT", 4) == 0 && (Be32(file + at + 8) & 0xffffff) <= (length - at) / 4;
    }
    if (!good) {
        if (file != NULL)
            gsys_free(file);
        return NULL;
    }
    *size = length;
    return file;
}

// The two banks as one, in place of `bank`. Offsets have 24 bits.
static void* Speech_AddExtra(void* bank)
{
    s_extraCount = 0;
    uint32_t extraSize;
    uint8_t* extra = ReadExtra(&extraSize);
    if (extra == NULL)
        return bank;
    const uint8_t* old = (const uint8_t*)bank;
    const uint32_t count = Be32(old), more = Be32(extra), shift = more * 4;
    uint32_t size = 4 + count * 4;          // of the old one: to the end of its last stream
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t at = Be32(old + 4 + i * 4) & 0xffffff, end = at + (Be32(old + at + 8) & 0xffffff) * 4;
        size = end > size ? end : size;
    }
    const uint32_t extraAt = (size + shift + 3) & ~3u;
    // the player copies whole KB: room to read on after the last stream
    uint8_t* both = extraAt + extraSize < 0x1000000 ? (uint8_t*)gsys_malloc(extraAt + extraSize + 0x400, 0) : NULL;
    if (both == NULL) {
        gsys_free(extra);
        return bank;
    }
    for (uint32_t i = 0; i < 1 + count + more; i++) {       // the top byte, the rate, stays as it is
        const uint32_t v = i == 0 ? count + more : i <= count ? Be32(old + i * 4) + shift : Be32(extra + (i - count) * 4) + extraAt;
        both[i * 4] = (uint8_t)(v >> 24);
        both[i * 4 + 1] = (uint8_t)(v >> 16);
        both[i * 4 + 2] = (uint8_t)(v >> 8);
        both[i * 4 + 3] = (uint8_t)v;
    }
    memcpy(both + 4 + (count + more) * 4, old + 4 + count * 4, size - 4 - count * 4);
    memcpy(both + extraAt, extra, extraSize);
    memset(both + extraAt + extraSize, 0, 0x400);
    gsys_free(extra);
    gsys_free(bank);
    s_extraFirst = count;
    s_extraCount = more;
    return both;
}

bool Speech_HasExtra(int speechId) { return speechId >= SPEECH_EXTRA && (uint32_t)(speechId - SPEECH_EXTRA) < s_extraCount; }
#endif

// 0048af00: speech gain = volume/127; loads the whole "speech" bank into RAM.
// Returns the SetBank result.
uint8_t __cdecl Speech_Init(uint8_t package_id, uint8_t volume)
{
    SpeechPlayer_Init();
    if (package_id != 0)
        gsys_AssertFail("package_id < SPEECH_NUM_PACKAGES", kSrc, 0x129);
    g_speechGain = (float)volume / 127.0f;
    g_speechGainScale = 1.0f;
    g_speechBaseGain = g_speechGain;
    Speech_ResetQueue();
    uint8_t res;
    if (0) {    // constant false in the original: stream the bank from the data file
        SpeechPackageHandle = gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, kSpeechPackages[package_id], 1);
        SpeechRAM = NULL;
        if (SpeechPackageHandle == GSYS_HANDLE_ERROR)
            gsys_AssertFail("SpeechPackageHandle != GSYS_HANDLE_ERROR", kSrc, 0x137);
        res = SpeechPlayer_SetBank((void*)SpeechPackageHandle, g_GameThreadId);
    } else {
        SpeechRAM = Data_Load(kSpeechPackages[package_id]);
        if (SpeechRAM == NULL)
            gsys_AssertFail("SpeechRAM", kSrc, 0x13d);
#ifdef RE_ENHANCEMENTS
        SpeechRAM = Speech_AddExtra(SpeechRAM);
#endif
        res = SpeechPlayer_SetBank(SpeechRAM, g_GameThreadId);
    }
    if (res == 0)
        gsys_AssertFail("res != FALSE", kSrc, 0x140);
    for (int i = 0; i < 8; ++i)
        g_speechChannelId[i] = 0xFFFFFFFFu;
    g_speechNextSlot = 0;
    g_MusicDucked = 0;
    g_speechLocked = 0;
    g_speechHold = 0;
    g_speechDisabled = 0;
    return res;
}
RE_HOOK(0x0048AF00, Speech_Init);

// 0048b0d8
int __cdecl Speech_Shutdown()
{
    SpeechPlayer_Exit();
    if (SpeechRAM == NULL)
        gsys_UnloadResource(g_GameThreadId, SpeechPackageHandle);
    else
        gsys_free(SpeechRAM);
    return 1;
}
RE_HOOK(0x0048B0D8, Speech_Shutdown);

// 0048b10d: play bank entry for speechId on the next round-robin slot. Returns handle (1..8)
// or 0. Ids outside 0..0x2f3 are rejected.
uint8_t __cdecl Speech_PlaySample(int speechId, uint8_t volume)
{
#ifdef RE_ENHANCEMENTS
    const bool extra = Speech_HasExtra(speechId);
    if (extra || (speechId >= 0 && speechId < 0x2f4)) {
        const uint32_t entry = extra ? s_extraFirst + (uint32_t)(speechId - SPEECH_EXTRA) : (uint32_t)g_speechSampleMap[speechId];
#else
    if (speechId >= 0 && speechId < 0x2f4) {
        const uint32_t entry = (uint32_t)g_speechSampleMap[speechId];
#endif
        g_speechNextSlot = (int16_t)((g_speechNextSlot + 1) & 7);
        Speech_StopSlot((uint8_t)g_speechNextSlot);
        uint8_t vol = (uint8_t)(int)((float)volume * g_speechGain);
        uint32_t id = SpeechPlayer_Play(entry, 0, 0xFF, vol, 0x40, 0, 0);
        if (id != 0xFFFFFFFFu) {
            g_speechChannelId[g_speechNextSlot] = id;
            g_speechChannelVol[g_speechNextSlot] = volume;
            return (uint8_t)(g_speechNextSlot + 1);
        }
    }
    return 0;
}
RE_HOOK(0x0048B10D, Speech_PlaySample);

// 0048b225
void __cdecl Speech_StopAll()
{
    for (uint8_t slot = 0; slot < 8; ++slot)
        Speech_StopSlot(slot);
    g_speechNextSlot = 0;
}
RE_HOOK(0x0048B225, Speech_StopAll);

// 0048b260: stop the most recent slot and step the index back.
void __cdecl Speech_StopLast()
{
    Speech_StopSlot((uint8_t)g_speechNextSlot);
    int16_t s = g_speechNextSlot - 1;
    if (s < 0)
        s = g_speechNextSlot + 7;
    g_speechNextSlot = s;
}
RE_HOOK(0x0048B260, Speech_StopLast);

// 0048b2a0
void __cdecl Speech_StopHandle(uint8_t handle)
{
    if (handle != 0 && handle < 9)
        Speech_StopSlot((uint8_t)(handle - 1));
}
RE_HOOK(0x0048B2A0, Speech_StopHandle);

// 0048b2d5
uint8_t __cdecl Speech_IsPlaying(uint8_t handle)
{
    if (handle == 0 || channelId(handle) == 0xFFFFFFFFu)
        return 0;
    return SpeechPlayer_IsPlaying(channelId(handle));
}
RE_HOOK(0x0048B2D5, Speech_IsPlaying);

// 0048b397
void __cdecl Speech_SetHandleVolume(uint8_t handle, uint8_t volume)
{
    if (channelId(handle) != 0xFFFFFFFFu)
        SpeechPlayer_SetMix(channelId(handle), volume, 0x40, 0, 0);
}
RE_HOOK(0x0048B397, Speech_SetHandleVolume);

// 0048b312: gain = baseGain*scale; re-apply to every playing handle.
void __cdecl Speech_SetGainScale(float scale)
{
    g_speechGainScale = scale;
    g_speechGain = g_speechBaseGain * scale;
    for (uint8_t handle = 1; handle < 9; ++handle) {
        if (Speech_IsPlaying(handle) == 1)
            Speech_SetHandleVolume(handle, (uint8_t)(int)((float)g_speechChannelVol[handle - 1] * g_speechGain));
    }
}
RE_HOOK(0x0048B312, Speech_SetGainScale);

// 0048b3cc
void __cdecl Speech_SetVolume(uint8_t volume)
{
    g_speechBaseGain = (float)volume / 127.0f;
    Speech_SetGainScale(g_speechGainScale);
}
RE_HOOK(0x0048B3CC, Speech_SetVolume);

// 0048b44b: append to the ring queue. Id 0x28c is always dropped (original quirk).
void __cdecl Speech_Queue(int speechId, uint8_t volume, float delay, uint16_t flags)
{
    if (speechId < 0x2f4 && g_speechDisabled == 0 &&
        (g_speechLocked == 0 || (flags & SPEECH_F_BYPASSLOCK)) &&
        (g_speechQueueFree == 16 || !(flags & SPEECH_F_IFEMPTY)) &&
        !(g_GameInfo.flags & GAMEF_SPEECH_OFF) && speechId != 0x28c) {
        if (flags & SPEECH_F_INTERRUPT) {
            Speech_StopHandle(g_speechCurHandle);
            Speech_ResetQueue();
        }
        if (g_speechQueueFree != 0) {
            if (g_speechQueueFree == 16) {
                if (delay < 0.5f && g_MusicDucked == 0 && (flags & (SPEECH_F_DUCK_A | SPEECH_F_DUCK_B)))
                    delay = 0.5f;      // leave time for the music to duck
                g_speechDelay = delay;
            }
            SpeechQueueEntry* e = &g_speechQueue[g_speechQueueTail];
            e->speechId = (int16_t)speechId;
            e->flags = flags;
            e->volume = volume;
            e->delay = delay;
            g_speechQueueTail = (g_speechQueueTail + 1) & 0xF;
            g_speechQueueFree--;
        }
        if (flags & SPEECH_F_LOCK)
            g_speechLocked = 1;
    }
}
RE_HOOK(0x0048B44B, Speech_Queue);

// 0048b3fd: ignored while a loop mode is active; onlyIfEmpty requires an empty queue.
void __cdecl Speech_QueueIfIdle(int speechId, uint8_t volume, float delay, uint8_t onlyIfEmpty)
{
    if (g_LoopMode == LOOPMODE_PLAY && (onlyIfEmpty == 0 || g_speechQueueFree == 16))
        Speech_Queue(speechId, volume, delay, onlyIfEmpty ? SPEECH_F_IFEMPTY : 0);
}
RE_HOOK(0x0048B3FD, Speech_QueueIfIdle);

// 0048b5c5: like Speech_Queue but inserts at the head; no id range check.
void __cdecl Speech_QueueFront(int16_t speechId, uint8_t volume, float delay, uint16_t flags)
{
    if (g_speechDisabled == 0 &&
        (g_speechLocked == 0 || (flags & SPEECH_F_BYPASSLOCK)) &&
        (g_speechQueueFree == 16 || !(flags & SPEECH_F_IFEMPTY)) &&
        !(g_GameInfo.flags & GAMEF_SPEECH_OFF)) {
        if (flags & SPEECH_F_INTERRUPT) {
            Speech_StopHandle(g_speechCurHandle);
            Speech_ResetQueue();
        }
        if (g_speechQueueFree != 0) {
            g_speechQueueHead = (g_speechQueueHead + 0xF) & 0xF;
            if (delay < 0.5f && g_MusicDucked == 0 && (flags & (SPEECH_F_DUCK_A | SPEECH_F_DUCK_B)))
                delay = 0.5f;
            g_speechDelay = delay;
            SpeechQueueEntry* e = &g_speechQueue[g_speechQueueHead];
            e->speechId = speechId;
            e->flags = flags;
            e->volume = volume;
            e->delay = delay;
            g_speechQueueFree--;
        }
        if (flags & SPEECH_F_LOCK)
            g_speechLocked = 1;
    }
}
RE_HOOK(0x0048B5C5, Speech_QueueFront);

// 0048b717: per-frame update: pre-delay, ducking, starting the next line, fade-out.
void __cdecl Speech_Update(float dt)
{
    if (g_speechQueueTail == g_speechQueueHead && g_speechQueueFree == 16) {
        // Queue empty: restore the music 0.25 s after the last line ended.
        if (g_MusicDucked != 0 && Speech_IsPlaying(g_speechCurHandle) == 0) {
            g_speechDelay = g_speechDelay + dt;
            if (g_speechDelay >= 0.25f) {
                sndVolume2(0x7F, 300, 0xFF);
                g_MusicDucked = 0;
            }
        }
    } else if (Speech_IsPlaying(g_speechCurHandle) == 0 &&
               (g_speechHold == 0 ||
                (g_speechFade <= 0.0f && (g_speechQueue[g_speechQueueHead].flags & SPEECH_F_DURINGHOLD)))) {
        SpeechQueueEntry* head = &g_speechQueue[g_speechQueueHead];
        if (g_speechDelay > 0.0f) {
            if (g_MusicDucked == 0 && (head->flags & (SPEECH_F_DUCK_A | SPEECH_F_DUCK_B))) {
                g_speechDelay -= dt;
                if (g_speechDelay < 0.5f) {
                    sndVolume2(0x46, 600, 0xFD);
                    sndVolume2(0x5A, 600, 0xFE);
                    g_MusicDucked = 1;
                }
            } else {
                g_speechDelay -= dt;
                if (g_speechDelay < 0.0f)
                    g_speechDelay = 0.0f;
            }
        } else {
            g_speechCurHandle = Speech_PlaySample((uint16_t)head->speechId, head->volume);
            g_speechCurId = (uint16_t)head->speechId;
            if ((head->flags & SPEECH_F_SUBTITLE) && !(g_GameInfo.flags & GAMEF_NO_SUBTITLES))
                Subtitles_Show((uint16_t)g_speechSampleMap[(uint16_t)head->speechId], (int)channelId(g_speechCurHandle));
            g_speechQueueHead = (g_speechQueueHead + 1) & 0xF;
            g_speechQueueFree++;
            if (g_speechQueueTail == g_speechQueueHead)
                g_speechDelay = 0.0f;
            else
                g_speechDelay = g_speechQueue[g_speechQueueHead].delay;
        }
    }

    if (g_speechFade > 0.0f) {
        g_speechFade -= dt * 2.0f;
        if (g_speechFade < 0.0f) {
            g_speechFade = 0.0f;
            Speech_StopHandle(g_speechCurHandle);
            Subtitles_Clear();
        }
        if (Speech_IsPlaying(g_speechCurHandle) != 0)
            Speech_SetHandleVolume(g_speechCurHandle,
                (uint8_t)(int)((float)g_speechChannelVol[g_speechCurHandle - 1] * g_speechGain * g_speechFade));
    }
}
RE_HOOK(0x0048B717, Speech_Update);

// 0048ba54
uint8_t __cdecl Speech_IsIdle()
{
    return g_speechQueueTail == g_speechQueueHead && Speech_IsPlaying(g_speechCurHandle) == 0;
}
RE_HOOK(0x0048BA54, Speech_IsIdle);

// 0048ba8d: stop, flush, reject new lines until Speech_Enable.
void __cdecl Speech_Disable()
{
    Speech_StopHandle(g_speechCurHandle);
    Speech_ResetQueue();
    g_speechDisabled = 1;
}
RE_HOOK(0x0048BA8D, Speech_Disable);

// 0048baac: flush the queue, keep the current handle, fade it out at 2/s, lock the queue.
void __cdecl Speech_FadeOutCurrent()
{
    uint8_t cur = g_speechCurHandle;
    Speech_ResetQueue();
    g_speechCurHandle = cur;
    g_speechFade = 1.0f;
    g_speechLocked = 1;
}
RE_HOOK(0x0048BAAC, Speech_FadeOutCurrent);

// 0048badb
void __cdecl Speech_Enable()
{
    g_speechLocked = 0;
    g_speechDisabled = 0;
}
RE_HOOK(0x0048BADB, Speech_Enable);

// 0048baee: hold the queue (only SPEECH_F_DURINGHOLD lines start) and fade out the current line.
void __cdecl Speech_BeginHold()
{
    g_speechHold = 1;
    g_speechFade = 1.0f;
}
RE_HOOK(0x0048BAEE, Speech_BeginHold);

// 0048bb04
void __cdecl Speech_EndHold()
{
    g_speechHold = 0;
}
RE_HOOK(0x0048BB04, Speech_EndHold);

// 0048bb10: current speech id or -1; *timeLeft = duration - progress.
int __cdecl Speech_GetCurrent(float* timeLeft)
{
    if (Speech_IsPlaying(g_speechCurHandle) == 0)
        return -1;
    if (timeLeft != NULL) {
        float duration;
        float progress = SpeechPlayer_GetProgress(channelId(g_speechCurHandle), &duration);
        *timeLeft = duration - progress;
    }
    return g_speechCurId;
}
RE_HOOK(0x0048BB10, Speech_GetCurrent);

// 0048aeef: empty original function.
void __cdecl Speech_Stub(void) {}
RE_HOOK(0x0048AEEF, Speech_Stub);
