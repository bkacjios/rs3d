/* audio audio: DirectSound backend and MusyX PC hardware layer. */
/* audio audio - DirectSound glue (dx_glue/?dsound.c) + MusyX PC hw layer wrappers. */
#ifndef AUDIO_DS_TYPES_H
#define AUDIO_DS_TYPES_H

/* Minimal COM vtables. Every method is __stdcall with 'this' first. */
typedef struct DS_IDirectSoundVtbl {
    /* 0x00 */ void* QueryInterface;
    /* 0x04 */ void* AddRef;
    /* 0x08 */ void* Release;
    /* 0x0C */ void* CreateSoundBuffer;    /* (this, DS_BUFFERDESC*, DS_IDirectSoundBuffer**, void* outer) */
    /* 0x10 */ void* GetCaps;              /* (this, DSCAPS* 0x60 bytes) */
    /* 0x14 */ void* DuplicateSoundBuffer;
    /* 0x18 */ void* SetCooperativeLevel;  /* (this, HWND, 3=DSSCL_EXCLUSIVE) */
    /* 0x1C */ void* Compact;
    /* 0x20 */ void* GetSpeakerConfig;
    /* 0x24 */ void* SetSpeakerConfig;
    /* 0x28 */ void* Initialize;
} DS_IDirectSoundVtbl;

typedef struct DS_IDirectSound {
    /* 0x00 */ DS_IDirectSoundVtbl* vtbl;
} DS_IDirectSound;

typedef struct DS_IDirectSoundBufferVtbl {
    /* 0x00 */ void* QueryInterface;       /* used for IID_IDirectSoundNotify */
    /* 0x04 */ void* AddRef;
    /* 0x08 */ void* Release;
    /* 0x0C */ void* GetCaps;              /* (this, DS_BUFFERCAPS*) */
    /* 0x10 */ void* GetCurrentPosition;   /* (this, u32* play, u32* write) */
    /* 0x14 */ void* GetFormat;
    /* 0x18 */ void* GetVolume;
    /* 0x1C */ void* GetPan;
    /* 0x20 */ void* GetFrequency;
    /* 0x24 */ void* GetStatus;            /* (this, u32*) 1=PLAYING 2=BUFFERLOST */
    /* 0x28 */ void* Initialize;
    /* 0x2C */ void* Lock;                 /* (this, off, bytes, p1*, n1*, p2*, n2*, flags) */
    /* 0x30 */ void* Play;                 /* (this, 0, 0, 1=DSBPLAY_LOOPING) */
    /* 0x34 */ void* SetCurrentPosition;
    /* 0x38 */ void* SetFormat;            /* (this, DS_WAVEFORMATEX*) primary only */
    /* 0x3C */ void* SetVolume;            /* (this, 0) = full volume */
    /* 0x40 */ void* SetPan;
    /* 0x44 */ void* SetFrequency;
    /* 0x48 */ void* Stop;
    /* 0x4C */ void* Unlock;               /* (this, p1, n1, p2, n2) */
    /* 0x50 */ void* Restore;
} DS_IDirectSoundBufferVtbl;

typedef struct DS_IDirectSoundBuffer {
    /* 0x00 */ DS_IDirectSoundBufferVtbl* vtbl;
} DS_IDirectSoundBuffer;

typedef struct DS_IDirectSoundNotifyVtbl {
    /* 0x00 */ void* QueryInterface;
    /* 0x04 */ void* AddRef;
    /* 0x08 */ void* Release;
    /* 0x0C */ void* SetNotificationPositions; /* (this, count, DS_POSITIONNOTIFY*) */
} DS_IDirectSoundNotifyVtbl;

typedef struct DS_IDirectSoundNotify {
    /* 0x00 */ DS_IDirectSoundNotifyVtbl* vtbl;
} DS_IDirectSoundNotify;

/* WAVEFORMATEX (packed, 18 bytes) */
typedef struct DS_WAVEFORMATEX {
    /* 0x00 */ u16 wFormatTag;      /* 1 = PCM */
    /* 0x02 */ u16 nChannels;       /* stereo ? 2 : 1 */
    /* 0x04 */ u32 nSamplesPerSec;
    /* 0x08 */ u32 nAvgBytesPerSec;
    /* 0x0C */ u16 nBlockAlign;     /* channels * bits/8 */
    /* 0x0E */ u16 wBitsPerSample;
    /* 0x10 */ u16 cbSize;          /* 0 */
} DS_WAVEFORMATEX;

/* DSBUFFERDESC (DX5, 0x14 bytes) */
typedef struct DS_BUFFERDESC {
    /* 0x00 */ u32 dwSize;          /* 0x14 */
    /* 0x04 */ u32 dwFlags;         /* primary: 1 (PRIMARYBUFFER); secondary: 0x14000 (GETCURRENTPOSITION2|STICKYFOCUS) */
    /* 0x08 */ u32 dwBufferBytes;
    /* 0x0C */ u32 dwReserved;
    /* 0x10 */ DS_WAVEFORMATEX* lpwfxFormat;
} DS_BUFFERDESC;

/* DSBCAPS (0x14 bytes) */
typedef struct DS_BUFFERCAPS {
    /* 0x00 */ u32 dwSize;
    /* 0x04 */ u32 dwFlags;
    /* 0x08 */ u32 dwBufferBytes;
    /* 0x0C */ u32 dwUnlockTransferRate;
    /* 0x10 */ u32 dwPlayCpuOverhead;
} DS_BUFFERCAPS;

/* DSBPOSITIONNOTIFY */
typedef struct DS_POSITIONNOTIFY {
    /* 0x00 */ u32 dwOffset;        /* 0xFFFFFFFF = DSBPN_OFFSETSTOP */
    /* 0x04 */ void* hEventNotify;
} DS_POSITIONNOTIFY;

/* g_dsDevices entry, filled by ds_EnumCallback */
typedef struct DS_DEVICE_ENTRY {
    /* 0x000 */ u32 guid[4];        /* copy of device GUID */
    /* 0x010 */ u8 isDefault;       /* 1 if enumerated with NULL GUID (primary driver); DirectSoundCreate(NULL) */
    /* 0x011 */ char description[0x103];
} DS_DEVICE_ENTRY;                  /* size 0x114 */

/* g_hwInfo at 007de700 */
typedef struct HW_OUTPUT_INFO {
    /* 0x000 */ u32 rate;
    /* 0x004 */ u8 stereo;
    /* 0x005 */ u8 bits;
    /* 0x006 */ char deviceName[0x100];   /* DS device description */
    /* 0x106 */ char driverVersion[0x100]; /* "DirectSound, V2.0 (Nov 10 1998)" */
} HW_OUTPUT_INFO;

/* MusyX float math types used by salApplyMatrix & co. */
/* SND_FVECTOR: defined in 50_audio_musyx.h */

typedef struct SND_FMATRIX {
    /* 0x00 */ f32 m[3][3];         /* row-major rotation/scale */
    /* 0x24 */ f32 t[3];            /* translation */
} SND_FMATRIX;

#endif
