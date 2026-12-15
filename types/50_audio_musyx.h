/* audio audio: Factor 5 MusyX (PC port) core library types. Part 1: snd3d/inp/data/voice/synth/macros. */
/* audio / mx1 : MusyX (PC, ~1998) core types used by 0058a6e3..00590316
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
    /* 0x0be */ u16 unk_be;             /* [?] cleared at start, returned by synth_GetVoiceUnkBE 0058e098 */
    /* 0x0c0 */ CTRL_DEST ctrlDest[9];  /* 0 vol(7) 1 pan(10) 2 span(0x83) 3 pitchbend(0x80) 4 doppler(0x84)
                                          5 mod(1) 6 pedal(0x40) 7 portamento(0x41) 8 reverb(0x5b) */
    /* 0x162 */ u16 pad_162;
    /* 0x164 */ SYNTH_LFO lfo[2];
} SYNTH_VOICE; /* 0x17c */

/* SYNTH_VOICE.flags (0x24) */
#define SYNTH_VOICE_FLAG_HWACTIVE      0x00000001 /* hw voice still busy at (re)start: break it first */
#define SYNTH_VOICE_FLAG_STARTPENDING  0x00000002 /* allocated, macro not yet initialised by macHandle */
#define SYNTH_VOICE_FLAG_WAITKEYOFF    0x00000004 /* WAIT ends on key-off */
#define SYNTH_VOICE_FLAG_KEYOFF        0x00000008 /* key-off received */
#define SYNTH_VOICE_FLAG_LEGATO        0x00000010 /* [?] voice may be retuned by legato/portamento start */
#define SYNTH_VOICE_FLAG_SAMPLEPLAYING 0x00000020 /* STARTSAMPLE done */
#define SYNTH_VOICE_FLAG_KILL          0x00000040 /* free voice at next macHandle */
#define SYNTH_VOICE_FLAG_HWKEYOFF      0x00000080 /* KEYOFF macro cmd */
#define SYNTH_VOICE_FLAG_FIXEDPITCH    0x00000100 /* SETPITCH used */
#define SYNTH_VOICE_FLAG_ADSR          0x00000200 /* SETADSR used */
#define SYNTH_VOICE_FLAG_PORTAMENTO    0x00000800 /* portamento slide running */
#define SYNTH_VOICE_FLAG_PORTA_CTRL    0x00001000 /* portamento controlled by MIDI ctrl */
#define SYNTH_VOICE_FLAG_VIBRATO       0x00002000
#define SYNTH_VOICE_FLAG_VIB_MODWHEEL  0x00004000
#define SYNTH_VOICE_FLAG_PANSLIDE      0x00008000
#define SYNTH_VOICE_FLAG_ENVELOPE      0x00010000
#define SYNTH_VOICE_FLAG_UNK20000      0x00020000 /* cmd 0x35 */
#define SYNTH_VOICE_FLAG_UNK40000      0x00040000 /* cmd 0x34 */
#define SYNTH_VOICE_FLAG_WAITSAMPLEEND 0x00080000
#define SYNTH_VOICE_FLAG_VOLSEL        0x00100000
#define SYNTH_VOICE_FLAG_PANSEL        0x00200000
#define SYNTH_VOICE_FLAG_PITCHWSEL     0x00400000
#define SYNTH_VOICE_FLAG_MODWSEL       0x00800000
#define SYNTH_VOICE_FLAG_REVERBSEL     0x01000000
#define SYNTH_VOICE_FLAG_PEDAL_PORTASEL 0x02000000
#define SYNTH_VOICE_FLAG_SUSTAINED     0x04000000 /* key-off held back (pedal) */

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
    /* 0x08 */ void *extraData;  /* always 0 */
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
/* audio mx2: MusyX data formats, sequencer and volume group types.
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
