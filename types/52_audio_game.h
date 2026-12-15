/* audio audio: game-side audio (audio.c, SongMgr, Speech, Subtitles, TextResource) and misfiled sfx code. */
/* audio game-side audio types (src/main/audio.c, SongMgr.c, Speech.c, Subtitles.c, TextResource.c).
   Needs 00_base.h (u8/s8/u16/s16/u32/s32/f32). */

/* ---- placeholders for other areas ---- */
typedef struct AUDIO_Vec3 {
    /* 0x00 */ f32 x;
    /* 0x04 */ f32 y;
    /* 0x08 */ f32 z;
} AUDIO_Vec3;

/* Level object of base type L3DP_TYPE_MUSIC (0x10): a "music box" trigger volume. Only the fields SongMgr reads. */
typedef struct AUDIO_MusicBox {
    /* 0x00 */ s16 baseType;        /* 0x10 = L3DP_TYPE_MUSIC (asserted) */
    /* 0x02 */ u8  pad_02[0x32];
    /* 0x34 */ u32 flags;           /* bit 0x80: object is a music box (SongMgr_LoadLevelSongs) */
    /* 0x38 */ u8  pad_38[4];
    /* 0x3c */ u32 enterMusic;      /* song index + 2 (0 none, 1 = keep current) */
    /* 0x40 */ u32 choice1;
    /* 0x44 */ u32 fallback;
    /* 0x48 */ u32 leaveMusic;
} AUDIO_MusicBox;

/* Parameter block passed to SongMgr_EnterBox (0048a790) / SongMgr_PlayInitial (0048a571). */
typedef struct AUDIO_MusicBoxParams {
    /* 0x00 */ f32 enterDelay;      /* sm 0064bd50: seconds before box song starts (0 = use loop counting) */
    /* 0x04 */ f32 choiceDelay;     /* sm 0064bd54 */
    /* 0x08 */ u32 loops;           /* sm 0064bd68: loops of current song before switching (0 = random 1..maxLoops) */
    /* 0x0c */ u32 maxLoops;        /* sm 0064bd6c (asserted != 0 when loops == 0) */
    /* 0x10 */ u8  pad_10[0x10];
    /* 0x20 */ u16 enterSong;       /* song index: 0 stop, 1 previous/saved, >=2 g_songTable[idx-2] */
    /* 0x22 */ u16 fallbackSong;    /* sm 0064bd70 */
    /* 0x24 */ u16 choiceSong;      /* sm 0064bd72 */
    /* 0x26 */ u16 unk26;           /* sm 0064bd74 */
    /* 0x28 */ u16 fadeIn;          /* -> request +0x12 */
    /* 0x2a */ u16 fadeOut;         /* -> request +0x10 */
    /* 0x2c */ u8  pad_2c[2];
    /* 0x2e */ u8  pushCurrent;     /* 1: push saved song on the song stack before entering */
    /* 0x2f */ u8  stopOld;         /* -> request +0x0c */
    /* 0x30 */ u8  unk30;           /* sm 0064bd76 */
    /* 0x31 */ u8  interruptLoops;  /* sm 0064bd77 */
    /* 0x32 */ u8  startMuted;      /* -> request +0x0f */
    /* 0x33 */ u8  condFlagIndex;   /* index into game flag bytes 0070547f[] (0 = none) */
    /* 0x34 */ u8  condFlagValue;
    /* 0x35 */ u8  condCounterIndex;/* index into counters 0070525c[] (0 = none) */
    /* 0x36 */ u8  pad_36[2];
    /* 0x38 */ s32 condCounterValue;/* <0: counter <= -v fails; >=0: counter > v fails */
} AUDIO_MusicBoxParams;

/* ---- MusyX structures seen from the game side ---- */
/* Argument of sndSeqCrossFade (0059538d). Layout from the stack frame built in SongMgr_StartNext. */
/* SND_CROSSFADE: defined in 50_audio_musyx.h */

/* data/speech bank entry header ("MORT" chunk, big-endian). */
typedef struct SPEECH_MORT_HEADER {
    /* 0x00 */ u8  magic[4];        /* 'M','O','R','T' */
    /* 0x04 */ u16 numFrames;       /* BE; 160 output samples per frame */
    /* 0x06 */ u16 sampleRate;      /* BE; 8000 or 16000 */
    /* 0x08 */ u32 sizeWords;       /* BE; low 24 bits = chunk size in 32-bit words incl. this header */
} SPEECH_MORT_HEADER;           /* bitstream follows at +0x0c (decoder starts at bit 0x60) */

/* ---- audio.c ---- */
typedef struct AUDIO_SONG_SLOT {   /* g_songSlots[16] @ 0064adf0 */
    /* 0x00 */ s32  songId;         /* -1 = free */
    /* 0x04 */ void *data;          /* _SNG file contents */
} AUDIO_SONG_SLOT;

typedef struct AUDIO_SONG_NAME {   /* g_songNameTable @ 005f4e50, ends with songId -1 */
    /* 0x00 */ s32  songId;
    /* 0x04 */ s8 *name;          /* "sound/%s_SNG" */
} AUDIO_SONG_NAME;

/* ---- SongMgr.c ---- */
typedef struct SONG_TABLE_ENTRY {  /* g_songTable @ 005fb4d0, 49 entries, ends with groupId -1 */
    /* 0x00 */ s16 groupId;         /* MusyX song group to push */
    /* 0x02 */ u16 songId;          /* id in g_songNameTable (also the MusyX song id) */
    /* 0x04 */ u8  volume;          /* 110..124 */
    /* 0x05 */ u8  priority;        /* group push order (all 0 in this build) */
} SONG_TABLE_ENTRY;

typedef struct SONGMGR_REQUEST {   /* 36 bytes; copied with rep movsd 9 */
    /* 0x00 */ u32 seqId;           /* MusyX SND_SEQID, -1 none; bit31 = crossfade pending */
    /* 0x04 */ s16 groupId;
    /* 0x06 */ u16 songId;
    /* 0x08 */ u8  volume;
    /* 0x09 */ u8  pad_09;
    /* 0x0a */ u16 songIndex;       /* 0 stop, 1 previous, >=2 g_songTable[idx-2] */
    /* 0x0c */ u8  stopOld;         /* do not keep the outgoing song */
    /* 0x0d */ u8  muteOld;         /* keep outgoing song muted (crossfade 0x40) instead of paused (1) */
    /* 0x0e */ u8  resumeCached;    /* resume a cached paused seq of the same song */
    /* 0x0f */ u8  startMuted;      /* crossfade flag 4 */
    /* 0x10 */ u16 fadeOut;         /* ms */
    /* 0x12 */ u16 fadeIn;          /* ms */
    /* 0x14 */ u8  pad_14[0x10];
} SONGMGR_REQUEST;

typedef struct SONGMGR_CACHE_ENTRY { /* @ 0064be18[8]: songs paused/muted by a crossfade */
    /* 0x00 */ u32 key;             /* groupId<<16 | songId, -1 free */
    /* 0x04 */ u32 seqId;
    /* 0x08 */ u32 age;             /* frames since cached */
    /* 0x0c */ u8  muted;
    /* 0x0d */ u8  pad_0d[3];
} SONGMGR_CACHE_ENTRY;

typedef struct SONGMGR_STACK_ENTRY { /* @ 0064bf40[8] (SM_STACK_SIZE 8) */
    /* 0x00 */ u32 seqId;
    /* 0x04 */ s16 groupId;
    /* 0x06 */ u16 songId;
    /* 0x08 */ u16 songIndex;
    /* 0x0a */ u8  volume;
    /* 0x0b */ u8  pad_0b[0x11];
} SONGMGR_STACK_ENTRY;

/* ---- Speech.c / Subtitles.c ---- */
typedef struct SPEECH_QUEUE_ENTRY { /* @ 0064c0e8[16], ring head 0064c0c0, tail 0064c0bc */
    /* 0x00 */ f32 delay;           /* seconds before the line starts */
    /* 0x04 */ s16 speechId;        /* 0..0x2f3 */
    /* 0x06 */ u16 flags;           /* SPEECH_F_* */
    /* 0x08 */ u8  volume;          /* 0..127 */
    /* 0x09 */ u8  pad_09[3];
} SPEECH_QUEUE_ENTRY;

enum SPEECH_FLAGS {
    SPEECH_F_SUBTITLE   = 0x01,
    SPEECH_F_DUCK_A     = 0x02,     /* 2 or 4: duck music while speaking */
    SPEECH_F_DUCK_B     = 0x04,
    SPEECH_F_IFEMPTY    = 0x08,
    SPEECH_F_INTERRUPT  = 0x10,
    SPEECH_F_LOCK       = 0x20,
    SPEECH_F_BYPASSLOCK = 0x40,
    SPEECH_F_DURINGHOLD = 0x80
};

typedef struct SUBTITLE_STATE {    /* 0x20 bytes, pointer at 007041c8 */
    /* 0x00 */ u16 textIndex;       /* 0xffff = none */
    /* 0x02 */ u8  unk02;           /* cleared by Subtitles_Show */
    /* 0x03 */ u8  unk03;           /* cleared by Subtitles_Show */
    /* 0x04 */ u8  unk04;
    /* 0x05 */ u8  fontHeight;      /* copied from the window font (+6) */
    /* 0x06 */ u8  pad_06[2];
    /* 0x08 */ u32 speechId;        /* aux speech id of the line shown */
    /* 0x0c */ u8  pad_0c[6];
    /* 0x12 */ s16 x;               /* (x+0x18)*screenW/640 */
    /* 0x14 */ s16 y;               /* y*screenH/480 */
    /* 0x16 */ s16 width;           /* screenW*0x128/640 - x */
    /* 0x18 */ u8  pad_18[8];
} SUBTITLE_STATE;

/* ---- TextResource.c ---- */
typedef struct TEXTRES_HEADER {    /* *_TXT header, little-endian, 0x1c bytes */
    /* 0x00 */ u16 numLanguages;    /* 5 (EN, DE, FR, IT, ES) */
    /* 0x02 */ u16 numStrings;
    /* 0x04 */ u32 langOffset[6];   /* section start per language; section l ends at langOffset[l+1] */
} TEXTRES_HEADER;

typedef struct TEXANIM_SLOT {      /* @ 0064c1b0[8], 10 bytes */
    /* 0x00 */ u16 tex;             /* texture handle (hal_TexGetPalette of the material) */
    /* 0x02 */ u8  first;           /* first palette entry rotated */
    /* 0x03 */ u8  count;           /* number of entries rotated */
    /* 0x04 */ u16 flags;           /* 0 = free; bit0 = direction (set: +1, clear: -1) */
    /* 0x06 */ u16 rate;            /* 8.8 steps per second */
    /* 0x08 */ u16 accum;           /* 8.8 accumulator; one step per 0x100 */
} TEXANIM_SLOT;
