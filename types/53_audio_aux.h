/* audio audio: MusyX PC stream API, hw dispatch, software mixers (sal), game speech player, GSM 06.10 decoder. */
/* audio aux range: MusyX PC software mixer (hw / sal layers), MusyX stream API,
 * game speech player and the GSM 06.10 decoder it uses.
 * Needs only 00_base.h (u8/s8/u16/s16/u32/s32/f32). */

/* Sample descriptor handed to hwSetupSample / salSetupSample (built by the
 * MusyX core and by sndStreamAlloc). Positions are in samples (PCM16). */
typedef struct HW_SAMPLEINFO {
    /* 0x00 */ u32 info;        /* freq | flags; sndStreamAlloc puts freq|0x400000. Ignored by both mixers */
    /* 0x04 */ s16 *base;       /* sample data (raw little-endian PCM16) */
    /* 0x08 */ u32 start;       /* start position */
    /* 0x0c */ u32 end;         /* end position (number of samples) */
    /* 0x10 */ u32 loopStart;
    /* 0x14 */ u32 loopLength;  /* 0 = one-shot */
} HW_SAMPLEINFO;

/* MusyX stream update callback: (buffer part 1, len1, part 2, len2, user) -> nonzero = data written */
typedef u32 (*SND_STREAM_UPDATE_CALLBACK)(s16 *buf1, u32 len1, s16 *buf2, u32 len2, u32 user);

/* Stream table entry, 007c1760 + voice*0x18 */
typedef struct SND_STREAM {
    /* 0x00 */ u8  active;
    /* 0x01 */ u8  pad_01[3];
    /* 0x04 */ SND_STREAM_UPDATE_CALLBACK callback;
    /* 0x08 */ s16 *buffer;
    /* 0x0c */ u32 numSamples;
    /* 0x10 */ u32 lastPos;
    /* 0x14 */ u32 user;
} SND_STREAM;

/* ENGINE 1 (live) voice, 007bfa20 + voice*0x70, 64 voices */
typedef struct SAL_VOICE {
    /* 0x00 */ u8  active;
    /* 0x01 */ u8  envState;      /* 0 attack, 1 decay, 2 sustain, 3 release */
    /* 0x02 */ u8  keyOn;
    /* 0x03 */ u8  snapGains;     /* 1 after start: no ramp on first tick */
    /* 0x04 */ s16 *base;
    /* 0x08 */ u32 posInt;        /* sample index */
    /* 0x0c */ u32 posFrac;       /* 32-bit fraction */
    /* 0x10 */ u32 loopStart;
    /* 0x14 */ u32 end;
    /* 0x18 */ u32 loopLength;
    /* 0x1c */ u32 pitch;         /* 16.16 step, max 0x40000 */
    /* 0x20 */ s16 gain[4];       /* Q15: [0] right, [1] left, [2] surround, [3] aux */
    /* 0x28 */ s32 curGain[4];    /* gain*envLevel (Q31) at end of last tick */
    /* 0x38 */ u16 attackMs;
    /* 0x3a */ u16 decayMs;
    /* 0x3c */ u32 sustain;       /* 16.16, 0x10000 = 1.0 */
    /* 0x40 */ u16 releaseMs;
    /* 0x42 */ u8  pad_42[2];
    /* 0x44 */ u32 envLevel;      /* 16.16 */
    /* 0x48 */ u32 releaseFrom;   /* level when release started */
    /* 0x4c */ u32 envTime;       /* ms in 16.16 inside current phase */
    /* 0x50 */ u32 lastOut[8];    /* float path: last sample*gain per bus (f32 x4); MMX: s16 data. Used for declick */
} SAL_VOICE;

/* Parameter block built on the stack by salMix for the per-voice kernels (0xc0 bytes) */
typedef struct SAL_MIXPARAMS {
    /* 0x00 */ u32 gain[16];      /* float path: f32 gain[4] @0x00, f32 gainStep[4] @0x10 (per 4 samples);
                                     MMX path: s32 g0[4],g1[4],g2[4],g3[4] (per-sample staggered) */
    /* 0x40 */ s32 gainStep[16];  /* MMX path: per-4-sample steps, 4 per bus */
    /* 0x80 */ s16 *sample;
    /* 0x84 */ void *busRight;
    /* 0x88 */ void *busLeft;
    /* 0x8c */ void *busSurround;
    /* 0x90 */ void *busAux;
    /* 0x94 */ u32 wrapAt;        /* loopStart+loopLength, or end+8 when not looping */
    /* 0x98 */ u32 wrapTo;        /* loopStart, or end */
    /* 0x9c */ u32 stepInt;       /* pitch>>16 */
    /* 0xa0 */ u32 stepFrac;      /* pitch<<16 */
    /* 0xa4 */ u32 posInt;
    /* 0xa8 */ u32 posFrac;
    /* 0xac */ u32 numSamples;    /* multiple of 4 */
    /* 0xb0 */ u32 lastOut[4];    /* f32 (float) / s16x4 pairs (MMX: 0xb0..0xbf) */
} SAL_MIXPARAMS;

/* ENGINE 0 (dead x87 asm mixer) voice, 007c2640 + voice*0x54 */
typedef struct SAL_FPU_VOICE {
    /* 0x00 */ s16 *start;
    /* 0x04 */ u32 length;        /* end-start */
    /* 0x08 */ s16 *loopStartPtr;
    /* 0x0c */ u32 loopLength;
    /* 0x10 */ s32 tail;          /* samples after loop end played after key-off; -1 = in tail */
    /* 0x14 */ u16 pitch;         /* 4.12 */
    /* 0x16 */ u8  active;
    /* 0x17 */ u8  flags;         /* bit0 interpolate, bit1 dry bus only */
    /* 0x18 */ s16 *cur;
    /* 0x1c */ s32 remain;        /* samples to loop end / end */
    /* 0x20 */ u32 frac;          /* fraction <<20 */
    /* 0x24 */ f32 fracF;
    /* 0x28 */ f32 gainA;
    /* 0x2c */ f32 gainB;
    /* 0x30 */ f32 envLevel;
    /* 0x34 */ f32 envDelta;      /* per output sample */
    /* 0x38 */ f32 envTarget;
    /* 0x3c */ s16 attackMs;
    /* 0x3e */ s16 decayMs;
    /* 0x40 */ f32 sustain;
    /* 0x44 */ s16 releaseMs;
    /* 0x46 */ u8  envState;
    /* 0x47 */ u8  keyOn;
    /* 0x48 */ f32 envTimeMs;
    /* 0x4c */ f32 lastL;
    /* 0x50 */ f32 lastR;
} SAL_FPU_VOICE;

/* GSM 06.10 decoder + MORT stream reader state (first 0x41c0 bytes of a speech slot) */
typedef struct GSM_DEC {
    /* 0x0000 */ s16 dp0[160];        /* LTP history (120) + current drp (40) */
    /* 0x0140 */ s32 v[9];            /* short-term synthesis state */
    /* 0x0164 */ s16 msr;             /* de-emphasis state */
    /* 0x0166 */ s16 nrp;             /* last valid Nc, init 40 */
    /* 0x0168 */ s16 LARpp[2][8];
    /* 0x0188 */ s16 j;               /* LARpp toggle */
    /* 0x018a */ u16 voicedRun;       /* frames left in current voiced run */
    /* 0x018c */ u16 silentRun;       /* frames left in current silent run */
    /* 0x018e */ u8  pad_18e[2];
    /* 0x0190 */ u8  *src;            /* MORT stream (header included) */
    /* 0x0194 */ s16 *outRing;        /* = MusyX stream buffer */
    /* 0x0198 */ u32 outRingLen;      /* samples, multiple of 160 */
    /* 0x019c */ u32 inRing[1024];    /* 4 KB input ring (bit reader masks word index with 0x3ff) */
    /* 0x119c */ u8  pad_119c[0x3000];/* unused */
    /* 0x419c */ u16 framesLeft;      /* from header */
    /* 0x419e */ u16 headerRate;
    /* 0x41a0 */ u32 srcDwordsLeft;
    /* 0x41a4 */ s32 drainLeft;       /* samples to play after last frame */
    /* 0x41a8 */ u32 bitPos;          /* starts at 96 (after header) */
    /* 0x41ac */ u32 bytesConsumed;
    /* 0x41b0 */ u32 bytesLoaded;
    /* 0x41b4 */ u32 readPos;         /* samples consumed by the stream */
    /* 0x41b8 */ u32 writePos;        /* samples decoded */
    /* 0x41bc */ u8  unk_41bc;
    /* 0x41bd */ s8  state;           /* 0 idle, 1 prefill, 2 ready, 3 playing, 4 finished */
    /* 0x41be */ s8  framesPerPump;   /* 2 */
    /* 0x41bf */ u8  chunkLoaded;
} GSM_DEC;

/* Speech slot, 006e1ba8 + slot*0x41e8, 8 slots */
typedef struct SPEECH_SLOT {
    /* 0x0000 */ GSM_DEC dec;
    /* 0x41c0 */ u8  state;           /* 0 free, 1 decoding/prefill, 2 playing, 3 stopping */
    /* 0x41c1 */ u8  vol;
    /* 0x41c2 */ u8  pan;
    /* 0x41c3 */ u8  span;
    /* 0x41c4 */ u8  prio;
    /* 0x41c5 */ u8  pad_41c5[3];
    /* 0x41c8 */ u32 rate;
    /* 0x41cc */ s32 streamId;        /* -1 none */
    /* 0x41d0 */ s16 *buffer;
    /* 0x41d4 */ u32 bufferSamples;
    /* 0x41d8 */ u32 samplesPlayed;
    /* 0x41dc */ f32 durationSec;     /* frames*160/rate */
    /* 0x41e0 */ u8  stopCountdown;   /* ticks (10 ms) */
    /* 0x41e1 */ u8  auxVol;
    /* 0x41e2 */ u8  pad_41e2[2];
    /* 0x41e4 */ u32 id;
} SPEECH_SLOT;

/* MORT speech stream header (big-endian) */
typedef struct MORT_HEADER {
    /* 0x00 */ u32 magic;             /* 'MORT' */
    /* 0x04 */ u32 framesRate;        /* frames<<16 | sampleRate (8000/16000) */
    /* 0x08 */ u32 lengthDwords;      /* low 24 bits: total stream length in 32-bit words incl. header */
} MORT_HEADER;
