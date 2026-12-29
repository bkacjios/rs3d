// Mirror of types/50_musyx.h, 51_dsound.h, 52_game.h and 53_aux.h; keep both in sync.
#pragma once
#include <stdint.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16;
typedef uint32_t u32; typedef int32_t s32; typedef float f32;
/* Factor 5 MusyX (PC port) core library types. Part 1: snd3d/inp/data/voice/synth/macros. */
/* MusyX (PC, ~1998) core types used by 0058a6e3..00590316
 * All offsets verified from code in this range (and macHandle 0059257c / synthHandle 005914b1
 * which belong to mx2's range but use the same struct). Little endian, MSVC packing.
 * Fixed-point conventions: "16.16" = value << 16; times are in synth time units = 1/256 ms
 * (ms values are << 8, see mac_MsToTime 0058f8af); 14-bit ctrl values are 0..0x3fff (0x2000 = centre).
 */

/* ---------------------------------------------------------------- pool macro command (8 bytes) */
/* A SoundMacro is: u32 chunkSize; u16 macroId; u16 pad; MAC_CMD cmds[] (in pool_SND macro section).
 * macHandle copies each command into g_macCurCmd (006e18e0) and dispatches on (w0 & 0x7f). */
typedef struct MAC_CMD {
    /* 0x00 */ u32 w0;   /* byte0 = opcode (bit7 ignored), byte1..3 = params (b1 = w0>>8 & 0xff etc.) */
    /* 0x04 */ u32 w1;   /* more params; for timed cmds: bit8 = 1 -> time in ms, 0 -> ticks; w1>>16 = time */
} MAC_CMD;

typedef enum MAC_OPCODE {
    MCMD_END            = 0x00, /* 0058fa76 */
    MCMD_STOP           = 0x01, /* 0058faaa: b1!=0 and saved return -> return to GOTO caller, else END */
    MCMD_SPLITKEY       = 0x02, /* 0058fafb */
    MCMD_SPLITVEL       = 0x03, /* 0058fb5a */
    MCMD_WAIT_TICKS     = 0x04, /* 0058f8fc */
    MCMD_LOOP           = 0x05, /* 0058fd87 */
    MCMD_GOTO           = 0x06, /* 0058fcb2 (also saves one return address) */
    MCMD_WAIT_MS        = 0x07, /* 0058fa54 */
    MCMD_PLAYMACRO      = 0x08, /* 0058fe88 */
    MCMD_SENDKEYOFF     = 0x09, /* 0058ffa7 */
    MCMD_SPLITMOD       = 0x0a, /* 0058fbb9 */
    MCMD_PIANOPAN       = 0x0b, /* 00590a57 (mx2) */
    MCMD_SETADSR        = 0x0c, /* 0059089d (mx2) */
    MCMD_SCALEVOLUME    = 0x0d, /* 00590b7c (mx2) */
    MCMD_PANNING        = 0x0e, /* 005909a4 (mx2) */
    MCMD_ENVELOPE       = 0x0f, /* 00590c49 (mx2) */
    MCMD_STARTSAMPLE    = 0x10, /* 005904ed (mx2) */
    MCMD_STOPSAMPLE     = 0x11, /* 00590686 (mx2) */
    MCMD_KEYOFF         = 0x12, /* 005906ab (mx2) */
    MCMD_SPLITRND       = 0x13, /* 0058fc3c */
    /* 0x14..0x16 unused (NOP) */
    MCMD_RNDNOTE        = 0x17, /* 00590d7e (mx2) */
    MCMD_ADDNOTE        = 0x18, /* 0059039a (mx2) */
    MCMD_SETNOTE        = 0x19, /* 00590316 */
    MCMD_LASTNOTE       = 0x1a, /* 0059045b (mx2) */
    MCMD_PORTAMENTO     = 0x1b, /* 0059139c (mx2) */
    MCMD_VIBRATO        = 0x1c, /* 005906cc (mx2) */
    MCMD_PITCHSWEEP1    = 0x1d, /* 00590913(.,.,0) (mx2) */
    MCMD_PITCHSWEEP2    = 0x1e, /* 00590913(.,.,1) (mx2) */
    MCMD_SETPITCH       = 0x1f, /* 00590857 (mx2) */
    /* 0x20..0x27 unused */
    MCMD_TRAP_KEYOFF    = 0x28, /* 0058fd1b */
    MCMD_UNTRAP_KEYOFF  = 0x29, /* 0058fd61 */
    /* 0x2a..0x2f unused */
    MCMD_ADDAGECOUNT    = 0x30, /* 00590099 */
    MCMD_SETAGECOUNT    = 0x31, /* 005900fc */
    MCMD_SENDFLAG       = 0x32, /* 005901e5 */
    MCMD_PITCHWHEELR    = 0x33, /* 00590212 */
    MCMD_UNK34_FLAG40000 = 0x34, /* 00590f49 (mx2): sets voice flag 0x40000 */
    MCMD_UNK35_FLAG20000 = 0x35, /* 00590f25 (mx2): sets voice flag 0x20000 */
    MCMD_SETPRIORITY    = 0x36, /* 005901c5 */
    MCMD_ADDPRIORITY    = 0x37, /* 00590166 */
    MCMD_AGECNTSPEED    = 0x38, /* 00590125 */
    /* 0x39..0x3f unused */
    MCMD_VOL_SELECT     = 0x40, /* 0059105f -> ctrlDest[0] (+0xc0) */
    MCMD_PAN_SELECT     = 0x41, /* 005910c2 -> ctrlDest[1] (+0xd2) */
    MCMD_PITCHW_SELECT  = 0x42, /* 00591125 -> ctrlDest[3] (+0xf6) */
    MCMD_MODW_SELECT    = 0x43, /* 00591188 -> ctrlDest[5] (+0x11a) */
    MCMD_PEDAL_SELECT   = 0x44, /* 005911eb -> ctrlDest[6] (+0x12c) */
    MCMD_PORTA_SELECT   = 0x45, /* 0059124e -> ctrlDest[7] (+0x13e) */
    MCMD_REVERB_SELECT  = 0x46, /* 005912b1 -> ctrlDest[8] (+0x150) */
    /* 0x47..0x4f unused */
    MCMD_SETUP_LFO      = 0x50  /* 005907d7: lfo[b1].period = w0>>16 */
} MAC_OPCODE;

/* ---------------------------------------------------------------- controller routing */
typedef struct CTRL_SOURCE {
    /* 0x00 */ u8  midiCtrl;   /* MIDI ctrl number or 0x80 pitchbend, 0x83 surround pan, 0x84 doppler, 0xa0/0xa1 LFO1/2 */
    /* 0x01 */ u8  combine;    /* 0 = set, 1 = add, 2 = multiply */
    /* 0x02 */ s16 scale;      /* 8.8 fixed (0x100 = 1.0) */
} CTRL_SOURCE;

typedef struct CTRL_DEST {
    /* 0x00 */ CTRL_SOURCE source[4];
    /* 0x10 */ u8  numSource;
    /* 0x11 */ u8  pad_11;
} CTRL_DEST; /* 0x12 */

typedef struct SYNTH_LFO {
    /* 0x00 */ u32 time;       /* phase accumulator (synth time units) */
    /* 0x04 */ u32 period;     /* set by SETUP_LFO (w0>>16, converted ms->time) ; 0 = off */
    /* 0x08 */ s16 value;      /* current output, read as ctrl 0xa0 / 0xa1 */
    /* 0x0a */ u16 pad_0a;
} SYNTH_LFO; /* 0x0c */

/* ---------------------------------------------------------------- synth voice (0x17c bytes) */
/* g_synthVoice[64] at 007d1f80, count g_synthNumVoices (007da3a0) */
typedef struct SYNTH_VOICE {
    /* 0x000 */ MAC_CMD *macStart;      /* start of running macro (cmd[0]); 0 = voice free */
    /* 0x004 */ MAC_CMD *macPC;         /* next command to execute */
    /* 0x008 */ MAC_CMD *retMacStart;   /* GOTO (0x06) saved macro start, used by STOP(0x01) */
    /* 0x00c */ MAC_CMD *retMacPC;      /* GOTO saved PC */
    /* 0x010 */ u32 childVid;           /* next voice in vid chain (internal id) or -1 */
    /* 0x014 */ u32 parentVid;          /* previous voice in vid chain or -1 */
    /* 0x018 */ struct VID_LIST *vidList; /* public-vid node when this voice is the root */
    /* 0x01c */ MAC_CMD *trapMacStart;  /* TRAP_KEYOFF target macro (0 = none) */
    /* 0x020 */ MAC_CMD *trapMacPC;     /* TRAP_KEYOFF target PC */
    /* 0x024 */ u32 flags;              /* SYNTH_VOICE_FLAG_* */
    /* 0x028 */ u32 age;                /* 16.16, initialised 60000<<16, decreases by ageSpeed*dt; lowest is stolen first */
    /* 0x02c */ u16 ageSpeed;           /* default 0x10 */
    /* 0x02e */ u8  prio;               /* current priority (0 = free) */
    /* 0x02f */ u8  trackId;            /* [?] copied from orgTrackId; 0xff for FX */
    /* 0x030 */ u32 volume;             /* 16.16, 0..0x7f0000 */
    /* 0x034 */ u32 orgVolume;          /* 16.16 start volume (SCALEVOLUME base) */
    /* 0x038 */ u32 pan;                /* 16.16, 0..0x7f0000 */
    /* 0x03c */ s32 panStep;            /* PANNING slide step */
    /* 0x040 */ u32 waitTime;           /* macro wait remaining (time units); 0xffff = wait forever */
    /* 0x044 */ s32 sweepCur[2];        /* PITCHSWEEP1/2 accumulated offset */
    /* 0x04c */ u8  sweepCnt[2];        /* PITCHSWEEP1/2 step counters */
    /* 0x04e */ u8  midiChan;           /* current MIDI channel (0xff = none) */
    /* 0x04f */ u8  midiSet;            /* current MIDI set / ctrl table (0xff = FX ctrl table) */
    /* 0x050 */ u8  isFX;               /* 1 when started as SFX (key bit7) */
    /* 0x051 */ u8  pad_51;
    /* 0x052 */ u16 orgNote;            /* key the voice was started with */
    /* 0x054 */ u16 curNote;            /* current key (SET/ADD/LAST/RNDNOTE) */
    /* 0x056 */ u8  orgVol;             /* start volume 0..127 */
    /* 0x057 */ u8  orgPan;             /* start pan 0..127 (0x80 = surround/none) */
    /* 0x058 */ u8  orgMidiChan;        /* for FX: voice index */
    /* 0x059 */ u8  orgMidiSet;         /* for FX: 0xff */
    /* 0x05a */ u8  orgTrackId;         /* [?] */
    /* 0x05b */ u8  pad_5b;
    /* 0x05c */ void *sampleAddr;       /* STARTSAMPLE: sample data pointer */
    /* 0x060 */ u32 sampleInfo;         /* STARTSAMPLE: rate (low 24 bits) | baseNote << 24 */
    /* 0x064 */ u32 vid;                /* internal voice id = macroId<<16 | key<<8 | voiceIndex ; -1 = none */
    /* 0x068 */ u16 macroId;
    /* 0x06a */ u16 pad_6a;
    /* 0x06c */ u16 loopCnt;            /* LOOP remaining count */
    /* 0x06e */ u8  pbUpRange;          /* PITCHWHEELR up (semitones), default 2 */
    /* 0x06f */ u8  pbDownRange;        /* PITCHWHEELR down, default 2 */
    /* 0x070 */ u32 curPitch;           /* playback pitch (16.16 ratio-ish, from note+sampleInfo) */
    /* 0x074 */ u32 vibTime;            /* VIBRATO phase */
    /* 0x078 */ u32 vibPeriod;          /* VIBRATO period (time units) ; flag 0x2000 = on */
    /* 0x07c */ s32 vibOffset;          /* computed vibrato pitch offset (synthHandle) */
    /* 0x080 */ s8  vibKeyRange;
    /* 0x081 */ u8  vibCentRange;
    /* 0x082 */ u16 pad_82;
    /* 0x084 */ s32 sweepAdd[2];        /* PITCHSWEEP1/2 per-step add (16.16) */
    /* 0x08c */ s32 envStep;            /* ENVELOPE volume slide step */
    /* 0x090 */ u32 envTarget;          /* ENVELOPE target volume (16.16) */
    /* 0x094 */ u32 portTime;           /* PORTAMENTO elapsed */
    /* 0x098 */ u32 portDuration;       /* PORTAMENTO time, default 500 */
    /* 0x09c */ u32 portStartPitch;     /* pitch portamento started from */
    /* 0x0a0 */ u8  portType;           /* PORTAMENTO w0 byte2 */
    /* 0x0a1 */ u8  pad_a1[3];
    /* 0x0a4 */ u32 panTime;            /* PANNING slide time left */
    /* 0x0a8 */ u32 panTarget;          /* PANNING target (16.16) */
    /* 0x0ac */ u8  sweepReload[2];     /* PITCHSWEEP step reload */
    /* 0x0ae */ u16 pad_ae;
    /* 0x0b0 */ u32 envTime;            /* ENVELOPE time left */
    /* 0x0b4 */ u16 curPitchWheel;      /* last pitch wheel value, 0x2000 = centre */
    /* 0x0b6 */ u16 allocId;            /* sound id (fx/macro/keymap/layer id) used for maxVoices accounting */
    /* 0x0b8 */ u8  pad_b8;
    /* 0x0b9 */ u8  blocked;            /* voice reserved by voiceBlock (stream), skipped by allocator */
    /* 0x0ba */ u8  vGroup;             /* volume group index into 007d7e80 table */
    /* 0x0bb */ u8  orgVGroup;
    /* 0x0bc */ s8  detune;             /* cents (-99..99) from SET/ADD/LASTNOTE b2 */
    /* 0x0bd */ u8  lastNote;           /* per-channel last note at start (for LASTNOTE) */
    /* 0x0be */ u16 outVolume;             /* final volume >> 8 as given to the mixer; synthGetVoiceVolume 0058e098 */
    /* 0x0c0 */ CTRL_DEST ctrlDest[9];  /* 0 vol(7) 1 pan(10) 2 span(0x83) 3 pitchbend(0x80) 4 doppler(0x84)
                                          5 mod(1) 6 pedal(0x40) 7 portamento(0x41) 8 reverb(0x5b) */
    /* 0x162 */ u16 pad_162;
    /* 0x164 */ SYNTH_LFO lfo[2];
} SYNTH_VOICE; /* 0x17c */

/* SYNTH_VOICE.flags (0x24) */
enum SYNTH_VOICE_FLAGS {
    SYNTH_VOICE_FLAG_HWACTIVE = 0x00000001, /* hw voice still busy at (re)start: break it first */
    SYNTH_VOICE_FLAG_STARTPENDING = 0x00000002, /* allocated, macro not yet initialised by macHandle */
    SYNTH_VOICE_FLAG_WAITKEYOFF = 0x00000004, /* WAIT ends on key-off */
    SYNTH_VOICE_FLAG_KEYOFF = 0x00000008, /* key-off received */
    SYNTH_VOICE_FLAG_LEGATO = 0x00000010, /* [?] voice may be retuned by legato/portamento start */
    SYNTH_VOICE_FLAG_SAMPLEPLAYING = 0x00000020, /* STARTSAMPLE done */
    SYNTH_VOICE_FLAG_KILL = 0x00000040, /* free voice at next macHandle */
    SYNTH_VOICE_FLAG_HWKEYOFF = 0x00000080, /* KEYOFF macro cmd */
    SYNTH_VOICE_FLAG_FIXEDPITCH = 0x00000100, /* SETPITCH used */
    SYNTH_VOICE_FLAG_ADSR = 0x00000200, /* SETADSR used */
    SYNTH_VOICE_FLAG_PORTAMENTO = 0x00000800, /* portamento slide running */
    SYNTH_VOICE_FLAG_PORTA_CTRL = 0x00001000, /* portamento controlled by MIDI ctrl */
    SYNTH_VOICE_FLAG_VIBRATO = 0x00002000,
    SYNTH_VOICE_FLAG_VIB_MODWHEEL = 0x00004000,
    SYNTH_VOICE_FLAG_PANSLIDE = 0x00008000,
    SYNTH_VOICE_FLAG_ENVELOPE = 0x00010000,
    SYNTH_VOICE_FLAG_UNK20000 = 0x00020000, /* cmd 0x35 */
    SYNTH_VOICE_FLAG_UNK40000 = 0x00040000, /* cmd 0x34 */
    SYNTH_VOICE_FLAG_WAITSAMPLEEND = 0x00080000,
    SYNTH_VOICE_FLAG_VOLSEL = 0x00100000,
    SYNTH_VOICE_FLAG_PANSEL = 0x00200000,
    SYNTH_VOICE_FLAG_PITCHWSEL = 0x00400000,
    SYNTH_VOICE_FLAG_MODWSEL = 0x00800000,
    SYNTH_VOICE_FLAG_REVERBSEL = 0x01000000,
    SYNTH_VOICE_FLAG_PEDAL_PORTASEL = 0x02000000,
    SYNTH_VOICE_FLAG_SUSTAINED = 0x04000000, /* key-off held back (pedal) */
};

/* public voice id list node (pool of nodes, used list 006e1480 sorted by vid, free list 006e14a4) */
typedef struct VID_LIST {
    /* 0x00 */ struct VID_LIST *next;
    /* 0x04 */ struct VID_LIST *prev;
    /* 0x08 */ u32 vid;          /* public vid (counter 006e14ac, never -1) */
    /* 0x0c */ u32 root;         /* internal vid of root voice */
} VID_LIST;

/* ---------------------------------------------------------------- data tables (data.c) */
typedef struct FX_TAB {          /* 12 bytes, sorted by id, g_dataFxTab 007ccbe0 */
    /* 0x00 */ u16 id;
    /* 0x02 */ u16 macro;        /* macro/keymap/layer id (bits 0xc000: 0 macro, 0x4000 keymap, 0x8000 layer) */
    /* 0x04 */ u8  maxVoices;
    /* 0x05 */ u8  priority;
    /* 0x06 */ u8  volume;
    /* 0x07 */ u8  panning;
    /* 0x08 */ u8  key;
    /* 0x09 */ u8  vGroup;       /* default 0x1f */
    /* 0x0a */ u16 pad_0a;
} FX_TAB;

typedef struct DATA_ID_PTR {     /* 8 bytes: macro (007d83a0), keymap (007d1760), curve (007d0e60), layer (007cd800) */
    /* 0x00 */ void *ptr;
    /* 0x04 */ u16 id;
    /* 0x06 */ u16 count;        /* layer table only: number of LAYER entries */
} DATA_ID_PTR;

typedef struct DATA_SDIR_REF {   /* 12 bytes, 007ce000 */
    /* 0x00 */ u32 *sdirInfo;    /* -> sdir record + 8 */
    /* 0x04 */ void *sampleData; /* samp base + record offset */
    /* 0x08 */ u16 id;
    /* 0x0a */ u16 pad_0a;
} DATA_SDIR_REF;

typedef struct MACRO_HASH {      /* 007de920[0x200], bucket = id >> 6 */
    /* 0x00 */ u16 count;
    /* 0x02 */ u16 start;        /* first index in macro table */
} MACRO_HASH;

typedef struct SAMPLE_INFO {     /* filled by dataGetSample 0058d5ed */
    /* 0x00 */ u32 info;         /* rate (24 bit) | baseNote << 24 */
    /* 0x04 */ void *addr;
    /* 0x08 */ u32 start;        /* always 0 */
    /* 0x0c */ u32 length;       /* numSamples & 0xffffff */
    /* 0x10 */ u32 loop;         /* loop start */
    /* 0x14 */ u32 loopLength;
    /* 0x18 */ u8  compType;     /* numSamples >> 24 ; 0 in all RS sdir entries (PCM16) */
    /* 0x19 */ u8  pad_19[3];
} SAMPLE_INFO;

typedef struct KEYMAP_ENTRY {    /* 8 bytes x 128 keys */
    /* 0x00 */ u16 id;           /* sound id (0xffff none; 0xc000 bits = type) */
    /* 0x02 */ s8  transpose;
    /* 0x03 */ u8  pan;          /* 0x40 = centre offset; bit7 = keep 0x80 */
    /* 0x04 */ u8  pad_04[4];    /* [?] prio offset etc. not read in this range */
} KEYMAP_ENTRY;

typedef struct LAYER_ENTRY {     /* 12 bytes */
    /* 0x00 */ u16 id;           /* 0xffff none */
    /* 0x02 */ u8  keyLow;
    /* 0x03 */ u8  keyHigh;
    /* 0x04 */ s8  transpose;
    /* 0x05 */ u8  volume;       /* scales vol: vol*this/127 */
    /* 0x06 */ u8  pad_06[2];    /* [?] prio offset */
    /* 0x08 */ u8  pan;          /* relative to 0x40; bit7 -> 0x80 */
    /* 0x09 */ u8  pad_09[3];
} LAYER_ENTRY;

/* ---------------------------------------------------------------- 3D (snd3d.c) */
typedef struct SND_FVECTOR { f32 x; f32 y; f32 z; } SND_FVECTOR;

typedef struct SND_EMITTER {     /* 0x44 bytes, list g_s3dEmitterRoot 007df124 */
    /* 0x00 */ struct SND_EMITTER *next;
    /* 0x04 */ struct SND_EMITTER *prev;
    /* 0x08 */ u32 flags;        /* low 16 = user (1 continuous, 2 restartable, 4 pausable, 8 doppler);
                                    0x10000 has vid, 0x20000 start pending, 0x40000 remove,
                                    0x80000 paused (out of range), 0x100000 fading in */
    /* 0x0c */ SND_FVECTOR pos;
    /* 0x18 */ SND_FVECTOR dir;  /* velocity (units per second, x1/60 for doppler test) */
    /* 0x24 */ f32 maxDis;
    /* 0x28 */ f32 maxVol;       /* byte/127 */
    /* 0x2c */ f32 minVol;       /* byte/127 */
    /* 0x30 */ f32 comp;         /* 0 = linear, 1 = quadratic distance attenuation */
    /* 0x34 */ u32 vid;
    /* 0x38 */ u32 groupId;      /* fxId|0x80000000 for sndAddEmitter */
    /* 0x3c */ u16 fxId;
    /* 0x3e */ u16 restartCnt;   /* hysteresis counter (start when >=20) */
    /* 0x40 */ f32 fadeIn;       /* 0..1, +0.3 per s3dHandle while flag 0x100000 */
} SND_EMITTER;
enum { SND_EMITTER_LOWER = 0x100 };  /* flag; not original: plays lower (the TIE Advanced) */

typedef struct SND_LISTENER {    /* 0x88 bytes, list g_s3dListenerRoot 007df120 */
    /* 0x00 */ struct SND_LISTENER *next;
    /* 0x04 */ struct SND_LISTENER *prev;
    /* 0x08 */ u32 flags;        /* 1 = doppler */
    /* 0x0c */ SND_FVECTOR pos;
    /* 0x18 */ SND_FVECTOR dir;  /* velocity */
    /* 0x24 */ SND_FVECTOR heading;
    /* 0x30 */ SND_FVECTOR right; /* [?] computed by matrix builder */
    /* 0x3c */ SND_FVECTOR up;   /* stored negated */
    /* 0x48 */ f32 mat[12];      /* [?] world->listener 3x4 matrix (005988b9/00598926) */
    /* 0x78 */ f32 surroundDisFront;
    /* 0x7c */ f32 surroundDisBack;
    /* 0x80 */ f32 soundSpeed;
    /* 0x84 */ f32 vol;          /* byte/127 */
} SND_LISTENER;

typedef struct S3D_EMITTER_GROUP { /* 006e0d98[32], 12 bytes */
    /* 0x00 */ u32 groupId;
    /* 0x04 */ struct S3D_START_NODE *startList;   /* sorted by vol desc */
    /* 0x08 */ struct S3D_RUN_NODE *runList;       /* sorted by vol asc */
} S3D_EMITTER_GROUP;

typedef struct S3D_RUN_NODE {    /* 006e0f18[], 12 bytes */
    /* 0x00 */ struct S3D_RUN_NODE *next;
    /* 0x04 */ f32 vol;
    /* 0x08 */ SND_EMITTER *em;
} S3D_RUN_NODE;

typedef struct S3D_START_NODE {  /* 006e10e8[32], 0x1c bytes */
    /* 0x00 */ struct S3D_START_NODE *next;
    /* 0x04 */ f32 vol;
    /* 0x08 */ f32 pan;
    /* 0x0c */ f32 unused;       /* listener-space y (not used for output) */
    /* 0x10 */ f32 span;
    /* 0x14 */ f32 doppler;
    /* 0x18 */ SND_EMITTER *em;
} S3D_START_NODE;

/* Part 2: data formats, sequencer, volume groups. */
/* MusyX data formats, sequencer and volume group types.
   All multi-byte fields little-endian. Offsets in comments are byte offsets. */

/* ---------------- proj_SND ---------------- */

/* One group. Groups are chained by size; list ends with size 0xFFFFFFFF.
   All offsets are relative to (group + 8). */
typedef struct MUSYX_GROUP_HEADER {
    /* 0x00 */ u32 size;          /* bytes to next group */
    /* 0x04 */ u16 groupId;
    /* 0x06 */ u16 type;          /* 0 = song group, 1 = sfx group */
    /* 0x08 */ u32 macroIdsOff;   /* u16 id list, 0xFFFF end */
    /* 0x0c */ u32 sampleIdsOff;
    /* 0x10 */ u32 tableIdsOff;
    /* 0x14 */ u32 keymapIdsOff;
    /* 0x18 */ u32 layerIdsOff;
    /* 0x1c */ u32 pageOrFxOff;   /* type 1: MUSYX_SFX_TABLE; type 0: normal page */
    /* 0x20 */ u32 drumPageOff;   /* type 0 only */
    /* 0x24 */ u32 midiSetupOff;  /* type 0 only */
} MUSYX_GROUP_HEADER;

typedef struct MUSYX_SFX_ENTRY {
    /* 0x00 */ u16 fxId;
    /* 0x02 */ u16 macroId;
    /* 0x04 */ u8 maxVoices;
    /* 0x05 */ u8 priority;
    /* 0x06 */ u8 volume;
    /* 0x07 */ u8 panning;
    /* 0x08 */ u8 key;
    /* 0x09 */ u8 pad_09[3];
} MUSYX_SFX_ENTRY;

typedef struct MUSYX_SFX_TABLE {
    /* 0x00 */ u16 count;
    /* 0x02 */ u16 pad_02;
    /* 0x04 */ MUSYX_SFX_ENTRY entries[1]; /* count entries */
} MUSYX_SFX_TABLE;

/* Normal/drum page entry; page ends with an all-0xFF entry (prog == 0xFF). */
typedef struct MUSYX_PAGE_ENTRY {
    /* 0x00 */ u16 objectId;      /* macro, 0x4xxx keymap or 0x8xxx layer */
    /* 0x02 */ u8 priority;
    /* 0x03 */ u8 maxVoices;
    /* 0x04 */ u8 defaultChannel; /* 0xFF = none; else preassigned to that MIDI channel */
    /* 0x05 */ u8 program;        /* MIDI program (drum page: key) */
    /* 0x06 */ u8 pad_06[2];
} MUSYX_PAGE_ENTRY;

typedef struct MUSYX_MIDISETUP_CHANNEL {
    /* 0x00 */ u8 program;
    /* 0x01 */ u8 volume;   /* CC7 */
    /* 0x02 */ u8 panning;  /* CC10 */
    /* 0x03 */ u8 reverb;   /* CC91 */
    /* 0x04 */ u8 chorus;   /* CC93 */
    /* 0x05 */ u8 pad_05[3];
} MUSYX_MIDISETUP_CHANNEL;

/* List ends with songId 0xFFFF. Stride 0x84. */
typedef struct MUSYX_MIDISETUP {
    /* 0x00 */ u16 songId;
    /* 0x02 */ u16 pad_02;
    /* 0x04 */ MUSYX_MIDISETUP_CHANNEL channel[16];
} MUSYX_MIDISETUP;

/* ---------------- pool_SND ---------------- */

typedef struct MUSYX_POOL_HEADER {
    /* 0x00 */ u32 macrosOff;
    /* 0x04 */ u32 tablesOff;
    /* 0x08 */ u32 keymapsOff;
    /* 0x0c */ u32 layersOff;
} MUSYX_POOL_HEADER;

/* Every pool object; chain ends with size 0xFFFFFFFF. */
typedef struct MUSYX_POOL_OBJECT {
    /* 0x00 */ u32 size;
    /* 0x04 */ u16 id;
    /* 0x06 */ u16 pad_06;
    /* 0x08 */ u8 data[1];
} MUSYX_POOL_OBJECT;

/* Macro command: 8 bytes, opcode = w0 & 0x7F. */
typedef struct MUSYX_MACRO_CMD {
    /* 0x00 */ u32 w0;
    /* 0x04 */ u32 w1;
} MUSYX_MACRO_CMD;

typedef struct MUSYX_ADSR {
    /* 0x00 */ u16 attackMs;
    /* 0x02 */ u16 decayMs;
    /* 0x04 */ u16 sustain;   /* 0x1000 = 1.0 */
    /* 0x06 */ u16 releaseMs;
} MUSYX_ADSR;

typedef struct MUSYX_KEYMAP_ENTRY {
    /* 0x00 */ u16 objectId;  /* 0xFFFF = none */
    /* 0x02 */ s8 transpose;
    /* 0x03 */ u8 panning;
    /* 0x04 */ s8 prioOffset;
    /* 0x05 */ u8 pad_05[3];
} MUSYX_KEYMAP_ENTRY;     /* 128 per keymap */

typedef struct MUSYX_LAYER_ENTRY {
    /* 0x00 */ u16 objectId;
    /* 0x02 */ u8 keyLo;
    /* 0x03 */ u8 keyHi;
    /* 0x04 */ s8 transpose;
    /* 0x05 */ u8 volume;
    /* 0x06 */ s8 prioOffset;
    /* 0x07 */ u8 span;
    /* 0x08 */ u8 panning;
    /* 0x09 */ u8 pad_09[3];
} MUSYX_LAYER_ENTRY;

/* ---------------- sdir_SND / samp_SND ---------------- */

/* List ends with sampleId 0xFFFF (file has 4 bytes 0xFF). */
typedef struct MUSYX_SDIR_ENTRY {
    /* 0x00 */ u16 sampleId;
    /* 0x02 */ u16 pad_02;
    /* 0x04 */ u32 offset;      /* byte offset in samp_SND */
    /* 0x08 */ u32 rateKey;     /* bits 0-23 sample rate Hz, bits 24-31 base key */
    /* 0x0c */ u32 lenFormat;   /* bits 0-23 numSamples, bits 24-31 format (0 = PCM16) */
    /* 0x10 */ u32 loopStart;   /* in samples */
    /* 0x14 */ u32 loopLength;  /* in samples, 0 = no loop */
} MUSYX_SDIR_ENTRY;

/* Expanded form built by dataGetSample (0058d5ed) */
typedef struct MUSYX_SAMPLE_INFO {
    /* 0x00 */ u32 rateKey;
    /* 0x04 */ void* addr;
    /* 0x08 */ u32 startOffset;
    /* 0x0c */ u32 numSamples;
    /* 0x10 */ u32 loopStart;
    /* 0x14 */ u32 loopLength;
    /* 0x18 */ u8 format;
    /* 0x19 */ u8 pad_19[3];
} MUSYX_SAMPLE_INFO;

/* ---------------- *_SNG ---------------- */

/* All offsets relative to song start. */
typedef struct SNG_HEADER {
    /* 0x00 */ u32 trackTableOff;   /* u32[64] track offsets, 0 = unused */
    /* 0x04 */ u32 patternTableOff; /* u32[n] pattern offsets */
    /* 0x08 */ u32 channelMapOff;   /* u8[64] track -> MIDI channel */
    /* 0x0c */ u32 tempoTableOff;   /* SNG_TEMPO_ENTRY list */
    /* 0x10 */ u32 initialTempo;    /* BPM (overridden by tempo entry at tick 0) */
    /* 0x14 */ u32 loopStartTick;   /* track/tempo clock after a 0xFFFE loop */
} SNG_HEADER;

typedef struct SNG_TEMPO_ENTRY {
    /* 0x00 */ u32 tick;            /* 0xFFFFFFFF = end */
    /* 0x04 */ u32 bpm;
} SNG_TEMPO_ENTRY;

typedef struct SNG_TRACK_ENTRY {
    /* 0x00 */ u32 tick;            /* track-clock start time */
    /* 0x04 */ u8 program;          /* 0xFF = no change */
    /* 0x05 */ u8 volume;           /* 0xFF = no change, else CC7 */
    /* 0x06 */ u16 pad_06;
    /* 0x08 */ u16 pattern;         /* 0xFFFF end, 0xFFFE loop */
    /* 0x0a */ s8 transpose;        /* loop entry: u16 at 0x0a = entry index to jump to */
    /* 0x0b */ s8 velocityAdd;
} SNG_TRACK_ENTRY;

typedef struct SNG_PATTERN_HEADER {
    /* 0x00 */ u32 unk00;           /* always 8 in game data */
    /* 0x04 */ u32 pitchWheelOff;   /* 0 = none, else delta stream */
    /* 0x08 */ u32 modWheelOff;     /* 0 = none */
    /* 0x0c */ /* SNG_EVENT events[] */
} SNG_PATTERN_HEADER;

typedef struct SNG_EVENT {
    /* 0x00 */ u32 tick;            /* relative to pattern start */
    /* 0x04 */ u16 duration;        /* note length in ticks */
    /* 0x06 */ u8 key;              /* bit7 set: controller/program event */
    /* 0x07 */ u8 velocity;         /* key=velocity=0xFF: end (tick = pattern length) */
} SNG_EVENT;

/* ---------------- runtime ---------------- */

typedef struct SND_PLAYPARA {
    /* 0x00 */ u32 flags;           /* 1 mute, 2 speed, 4 volume, 8 track groups, 0x10 start paused */
    /* 0x04 */ u32 trackMute[2];    /* track ENABLE bits */
    /* 0x0c */ u16 speed;           /* 8.8 */
    /* 0x0e */ u16 volTime;         /* ms */
    /* 0x10 */ u8 volume;
    /* 0x11 */ u8 pad_11;
    /* 0x12 */ u8 numTrackGroups;
    /* 0x13 */ u8 pad_13;
    /* 0x14 */ u8* trackGroups;     /* pairs {u8 track, u8 group} */
    /* 0x18 */ u8 numVolGroups;
    /* 0x19 */ u8 pad_19[3];
    /* 0x1c */ u8* volGroups;
} SND_PLAYPARA;

typedef struct SND_CROSSFADE {
    /* 0x00 */ u32 seqId1;
    /* 0x04 */ u16 time1;
    /* 0x06 */ u16 pad_06;
    /* 0x08 */ u32 seqId2;          /* used when flags & 2 (continue paused seq) */
    /* 0x0c */ u16 time2;
    /* 0x0e */ u16 pad_0e;
    /* 0x10 */ void* songData2;
    /* 0x14 */ u16 groupId2;
    /* 0x16 */ u16 songId2;
    /* 0x18 */ u8 volume2;
    /* 0x19 */ u8 pad_19[3];
    /* 0x1c */ u32 trackMute2[2];
    /* 0x24 */ u16 speed2;
    /* 0x26 */ u8 flags;            /* 1 pause1,2 continue2,4 wait CC104,8 start paused,0x10 mute,0x20 speed,0x40 mute1,0x80 mute2 after start */
    /* 0x27 */ u8 pad_27;
} SND_CROSSFADE;

typedef struct SEQ_NOTE {
    /* 0x00 */ struct SEQ_NOTE* next;
    /* 0x04 */ struct SEQ_NOTE* prev;
    /* 0x08 */ u32 vid;
    /* 0x0c */ u32 endTick;
    /* 0x10 */ u32 frac;
    /* 0x14 */ u32 tick;
} SEQ_NOTE;

typedef struct SEQ_TRACK_STATE {
    /* 0x00 */ SNG_TRACK_ENTRY* base;
    /* 0x04 */ SNG_TRACK_ENTRY* cur;  /* NULL = track finished */
    /* 0x08 */ u32 frac;
    /* 0x0c */ u32 tick;
} SEQ_TRACK_STATE;

typedef struct SEQ_PATTERN_STATE {
    /* 0x00 */ u32 frac;
    /* 0x04 */ u32 tick;
    /* 0x08 */ SNG_EVENT* event;      /* NULL = idle */
    /* 0x0c */ u8* pitchStream;
    /* 0x10 */ u8* modStream;
    /* 0x14 */ u16 pitchValue;        /* starts 0x2000 */
    /* 0x16 */ u16 modValue;          /* starts 0 */
    /* 0x18 */ u32 pitchTick;
    /* 0x1c */ u32 modTick;
    /* 0x20 */ u8 channel;
    /* 0x21 */ s8 velocityAdd;
    /* 0x22 */ s8 transpose;
    /* 0x23 */ u8 track;
} SEQ_PATTERN_STATE;

typedef struct SEQ_INSTANCE {
    /* 0x000 */ u32 seqId;
    /* 0x004 */ MUSYX_PAGE_ENTRY* normPage;
    /* 0x008 */ u8 normMap[128];
    /* 0x088 */ MUSYX_PAGE_ENTRY* drumPage;
    /* 0x08c */ u8 drumMap[128];
    /* 0x10c */ SNG_HEADER* song;
    /* 0x110 */ u32 trackEnable[2];
    /* 0x118 */ u32 tickStepFrac;
    /* 0x11c */ u32 tickStepInt;
    /* 0x120 */ u32 tickLookahead;
    /* 0x124 */ u32 bpm;
    /* 0x128 */ SEQ_TRACK_STATE track[64];
    /* 0x528 */ u8 trackVolGroup[64];
    /* 0x568 */ SEQ_PATTERN_STATE pattern[64];
    /* 0xe68 */ SNG_TEMPO_ENTRY* tempoTable;
    /* 0xe6c */ SNG_TEMPO_ENTRY* tempoCur;
    /* 0xe70 */ u32 tempoFrac;
    /* 0xe74 */ u32 tempoTick;
    /* 0xe78 */ SEQ_NOTE* activeNotes;
    /* 0xe7c */ SEQ_NOTE* releasedNotes;
    /* 0xe80 */ u32 chanProgram[16];  /* objectId<<16 | prio<<8 | maxVoices, -1 none */
    /* 0xec0 */ u8 playing;
    /* 0xec1 */ u8 isFree;
    /* 0xec2 */ u16 speed;            /* 8.8 */
    /* 0xec4 */ u8 defVolGroup;       /* 0x17 + slot */
    /* 0xec5 */ u8 noLoop;
    /* 0xec6 */ u16 loopCount;
    /* 0xec8 */ SND_CROSSFADE pendingFade;
    /* 0xef0 */ u32* pendingFadeResult;
    /* 0xef4 */ u8 pendingFadeActive;
    /* 0xef5 */ u8 pad_ef5[3];
} SEQ_INSTANCE;

typedef struct SYNTH_VOLGROUP {
    /* 0x00 */ s32 volume;     /* 16.16, 0..0x7f0000 */
    /* 0x04 */ s32 target;
    /* 0x08 */ s32 step;       /* per ms */
    /* 0x0c */ s32 time;       /* ms<<8 remaining */
    /* 0x10 */ u32 seqId;      /* end-action target */
    /* 0x14 */ u8 type;        /* 0,1,2,3; 4 = unused */
    /* 0x15 */ u8 endAction;   /* 1 stop, 2 pause, 3 mute seq */
    /* 0x16 */ u8 pad_16[2];
    /* 0x18 */ s32 volume2;    /* second multiplicative volume */
    /* 0x1c */ s32 target2;
    /* 0x20 */ s32 step2;
    /* 0x24 */ s32 time2;
} SYNTH_VOLGROUP;
/* DirectSound backend and MusyX PC hardware layer. */
/* DirectSound glue (dx_glue/?dsound.c) + MusyX PC hw layer wrappers. */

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
/* SND_FVECTOR: defined in 50_musyx.h */

typedef struct SND_FMATRIX {
    /* 0x00 */ f32 m[3][3];         /* row-major rotation/scale */
    /* 0x24 */ f32 t[3];            /* translation */
} SND_FMATRIX;

/* game-side audio (audio.c, SongMgr, Speech, Subtitles, TextResource) and misfiled sfx code. */
/* game-side audio types (src/main/audio.c, SongMgr.c, Speech.c, Subtitles.c, TextResource.c).
   Needs 00_base.h (u8/s8/u16/s16/u32/s32/f32). */

/* ---- placeholders for other areas ---- */
typedef struct SongVec3 {
    /* 0x00 */ f32 x;
    /* 0x04 */ f32 y;
    /* 0x08 */ f32 z;
} SongVec3;

/* Level object of base type L3DP_TYPE_MUSIC (0x10): a "music box" trigger volume. Only the fields SongMgr reads. */
typedef struct MusicBox {
    /* 0x00 */ s16 baseType;        /* 0x10 = L3DP_TYPE_MUSIC (asserted) */
    /* 0x02 */ u8  pad_02[0x32];
    /* 0x34 */ u32 flags;           /* bit 0x80: object is a music box (SongMgr_LoadLevelSongs) */
    /* 0x38 */ u8  pad_38[4];
    /* 0x3c */ u32 enterMusic;      /* song index + 2 (0 none, 1 = keep current) */
    /* 0x40 */ u32 choice1;
    /* 0x44 */ u32 fallback;
    /* 0x48 */ u32 leaveMusic;
} MusicBox;

/* Parameter block passed to SongMgr_EnterBox (0048a790) / SongMgr_PlayInitial (0048a571). */
typedef struct MusicBoxParams {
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
} MusicBoxParams;

/* ---- MusyX structures seen from the game side ---- */
/* Argument of sndSeqCrossFade (0059538d). Layout from the stack frame built in SongMgr_StartNext. */
/* SND_CROSSFADE: defined in 50_musyx.h */

/* data/speech bank entry header ("MORT" chunk, big-endian). */
typedef struct SPEECH_MORT_HEADER {
    /* 0x00 */ u8  magic[4];        /* 'M','O','R','T' */
    /* 0x04 */ u16 numFrames;       /* BE; 160 output samples per frame */
    /* 0x06 */ u16 sampleRate;      /* BE; 8000 or 16000 */
    /* 0x08 */ u32 sizeWords;       /* BE; low 24 bits = chunk size in 32-bit words incl. this header */
} SPEECH_MORT_HEADER;           /* bitstream follows at +0x0c (decoder starts at bit 0x60) */

/* ---- audio.c ---- */
typedef struct AUDIO_SONG_SLOT {   /* song_tab[16] @ 0064adf0 */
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
    /* 0x00 */ u32 sid;             /* MusyX SND_SEQID, -1 none; bit31 = crossfade pending */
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
    SPEECH_F_IFEMPTY    = 0x08,     /* only if the queue is empty */
    SPEECH_F_INTERRUPT  = 0x10,     /* stop current line and flush the queue first */
    SPEECH_F_LOCK       = 0x20,     /* lock the queue afterwards */
    SPEECH_F_BYPASSLOCK = 0x40,
    SPEECH_F_DURINGHOLD = 0x80      /* may start while the queue is held */
};

/* Speech.c: ids of the lines of mods/hangar_speech.bin (RE_ENHANCEMENTS); those of the game end at 0x2f3 */
enum { SPEECH_EXTRA = 0x400 };
#ifdef __cplusplus
extern "C"
#endif
bool Speech_HasExtra(int speechId);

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
/* MusyX PC stream API, hw dispatch, software mixers (sal), game speech player, GSM 06.10 decoder. */
/* MusyX PC software mixer (hw / sal layers), MusyX stream API,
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
    /* 0x0190 */ u8  * src;            /* MORT stream (header included) */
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
