// Native Linux build: the part of DirectSound that musyx/ds.c uses, over SDL. The game mixes everything itself into one
// looping buffer; SDL's audio thread plays that. Without a sound card the play position goes by the clock.
#include "linux.h"

#include <SDL3/SDL.h>
#include <pthread.h>

#include "musyx/types.h"

enum { OK = 0, FAIL = (s32)0x80004005 };

typedef struct Buffer {
    DS_IDirectSoundBufferVtbl* vtbl;
    DS_IDirectSoundNotifyVtbl* notify;   // a pointer to this member is the IDirectSoundNotify
    DS_WAVEFORMATEX format;
    u8* data;                            // NULL: the primary buffer, which only has a format
    u32 size, play;
    int playing;
    uint64_t started;                    // ms
    SDL_AudioStream* stream;
    pthread_mutex_t lock;
} Buffer;

static SDL_AudioDeviceID s_playback = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;   // DirectSoundCreate's device

static void SDLCALL Feed(void* user, SDL_AudioStream* stream, int need, int total)
{
    (void)total;
    Buffer* b = user;
    pthread_mutex_lock(&b->lock);
    need -= need % b->format.nBlockAlign;
    while (b->playing && need > 0) {
        u32 n = b->size - b->play;
        if (n > (u32)need)
            n = (u32)need;
        SDL_PutAudioStreamData(stream, b->data + b->play, (int)n);
        b->play = (b->play + n) % b->size;
        need -= (int)n;
    }
    pthread_mutex_unlock(&b->lock);
}

static s32 __stdcall QueryInterface(Buffer* b, const void* iid, void** out)
{
    (void)iid;
    *out = &b->notify;
    return OK;
}
static s32 __stdcall AddRef(void* b) { (void)b; return 2; }
static s32 __stdcall ReleaseNotify(void* n) { (void)n; return 1; }
// The events are never set: the game's thread looks every 10 ms (RE_ENHANCEMENTS). Without that it has to use its timer.
static s32 __stdcall SetNotificationPositions(void* n, u32 count, const void* positions)
{
    (void)n, (void)count, (void)positions;
#ifdef RE_ENHANCEMENTS
    return OK;
#else
    return FAIL;
#endif
}

static s32 __stdcall Release(Buffer* b)
{
    if (b->stream)
        SDL_DestroyAudioStream(b->stream);
    pthread_mutex_destroy(&b->lock);
    free(b->data);
    free(b);
    return 0;
}

static s32 __stdcall GetCaps(Buffer* b, DS_BUFFERCAPS* caps)
{
    caps->dwFlags = 0;
    caps->dwBufferBytes = b->size;
    return OK;
}

static s32 __stdcall GetCurrentPosition(Buffer* b, u32* play, u32* write)
{
    pthread_mutex_lock(&b->lock);
    if (!b->stream && b->playing)
        b->play = (u32)((linux_Ms() - b->started) * b->format.nSamplesPerSec / 1000 % (b->size / b->format.nBlockAlign)) *
                  b->format.nBlockAlign;
    *play = *write = b->play;
    pthread_mutex_unlock(&b->lock);
    return OK;
}

static s32 __stdcall GetStatus(Buffer* b, u32* status)
{
    *status = b->playing ? 1 : 0;
    return OK;
}

static s32 __stdcall Lock(Buffer* b, u32 at, u32 bytes, void** p1, u32* n1, void** p2, u32* n2, u32 flags)
{
    (void)flags;
    if (!b->data || at >= b->size || bytes > b->size)
        return FAIL;
    *p1 = b->data + at;
    *n1 = bytes < b->size - at ? bytes : b->size - at;
    *n2 = bytes - *n1;
    *p2 = *n2 ? b->data : NULL;
    return OK;
}
static s32 __stdcall Unlock(Buffer* b, void* p1, u32 n1, void* p2, u32 n2)
{
    (void)b, (void)p1, (void)n1, (void)p2, (void)n2;
    return OK;
}

static s32 __stdcall Play(Buffer* b, u32 reserved, u32 priority, u32 flags)
{
    (void)reserved, (void)priority, (void)flags;
    pthread_mutex_lock(&b->lock);
    if (!b->playing)
        b->started = linux_Ms();
    b->playing = 1;
    pthread_mutex_unlock(&b->lock);
    if (b->stream)
        SDL_ResumeAudioStreamDevice(b->stream);
    return OK;
}

static s32 __stdcall Stop(Buffer* b)
{
    pthread_mutex_lock(&b->lock);
    b->playing = 0;
    pthread_mutex_unlock(&b->lock);
    if (b->stream) {
        SDL_PauseAudioStreamDevice(b->stream);
        SDL_ClearAudioStream(b->stream);
    }
    return OK;
}

static s32 __stdcall SetFormat(Buffer* b, const DS_WAVEFORMATEX* f)
{
    b->format = *f;
    return OK;
}
static s32 __stdcall SetVolume(Buffer* b, s32 volume) { (void)b, (void)volume; return OK; }   // always 0, the loudest
static s32 __stdcall Restore(Buffer* b) { (void)b; return OK; }

static s32 __stdcall CreateSoundBuffer(void* ds, const DS_BUFFERDESC* desc, Buffer** out, void* outer)
{
    (void)ds, (void)outer;
    static DS_IDirectSoundBufferVtbl vtbl = {
        .QueryInterface = QueryInterface, .AddRef = AddRef, .Release = Release, .GetCaps = GetCaps,
        .GetCurrentPosition = GetCurrentPosition, .GetStatus = GetStatus, .Lock = Lock, .Play = Play, .SetFormat = SetFormat,
        .SetVolume = SetVolume, .Stop = Stop, .Unlock = Unlock, .Restore = Restore,
    };
    static DS_IDirectSoundNotifyVtbl notify = {
        .AddRef = AddRef, .Release = ReleaseNotify, .SetNotificationPositions = SetNotificationPositions,
    };
    Buffer* b = calloc(1, sizeof *b);
    b->vtbl = &vtbl;
    b->notify = &notify;
    pthread_mutex_init(&b->lock, NULL);
    *out = b;
    if (desc->dwFlags & 1)
        return OK;
    b->format = *desc->lpwfxFormat;
    b->size = desc->dwBufferBytes;
    b->data = calloc(1, b->size);
    const SDL_AudioSpec spec = {b->format.wBitsPerSample == 8 ? SDL_AUDIO_U8 : SDL_AUDIO_S16LE, b->format.nChannels,
                                (int)b->format.nSamplesPerSec};
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        b->stream = SDL_OpenAudioDeviceStream(s_playback, &spec, Feed, b);
    if (b->stream)
        re_Log("sound: %s, %d Hz", SDL_GetCurrentAudioDriver(), spec.freq);
    else
        re_Log("sound: none: %s", SDL_GetError());
    return OK;
}

static s32 __stdcall GetDeviceCaps(void* ds, u32* caps)
{
    (void)ds;
    caps[1] = 2 | 8;                     // stereo, 16 bit
    return OK;
}
static s32 __stdcall SetCooperativeLevel(void* ds, void* hwnd, u32 level) { (void)ds, (void)hwnd, (void)level; return OK; }
static s32 __stdcall ReleaseDevice(void* ds) { (void)ds; return 1; }   // ds_Shutdown takes 0 for a failure

s32 WINAPI DirectSoundCreate(void* guid, void** out, void* outer)
{
    (void)outer;
    s_playback = guid ? *(const u32*)guid : SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    static DS_IDirectSoundVtbl vtbl = {.AddRef = AddRef, .Release = ReleaseDevice, .CreateSoundBuffer = CreateSoundBuffer,
                                       .GetCaps = GetDeviceCaps, .SetCooperativeLevel = SetCooperativeLevel};
    static DS_IDirectSound device = {&vtbl};
    *out = &device;
    return OK;
}

// The default device, then SDL's playback devices by name (the audio page picks one): an SDL number stands in for the GUID.
s32 WINAPI DirectSoundEnumerateA(void* callback, void* context)
{
    s32(__stdcall * found)(void*, const char*, const char*, void*) = callback;
    if (!found(NULL, "Primary Sound Driver", "", context) || !SDL_InitSubSystem(SDL_INIT_AUDIO))
        return OK;
    int n = 0;
    SDL_AudioDeviceID* ids = SDL_GetAudioPlaybackDevices(&n);
    for (int i = 0; ids && i < n; i++) {
        u32 guid[4] = {ids[i], 0, 0, 0};
        const char* name = SDL_GetAudioDeviceName(ids[i]);
        if (!found(guid, name ? name : "Sound device", "", context))
            break;
    }
    SDL_free(ids);
    return OK;
}
