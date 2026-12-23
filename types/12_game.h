/* global game state (src/main/main.c, GameLoop.c, controller.c, ?pc shell).
 * Block 0x704220-0x705510. Partial: unknown bytes are unk_XXX (hex struct offset).
 * Globals in the block are declared one by one in annotations/globals.tsv (g_ prefix) so
 * that every package can reference them by address; the structs below cover the repeated or
 * pointer-passed parts. */

/* ------------------------------------------------------------------ */
/* Mission setup, 0x40 bytes at 0x704220 (g_GameInfo). Cleared by the frontend (0043bde8),
 * passed by pointer to Frontend_Run (0043c230). */
typedef struct GameInfo {
    u8  level;          /* +0x00 704220 mission index 0..18 (0x10 = bonus/end, 10 = special) */
    u8  craft;          /* +0x01 704221 selected craft (index into g_CraftNames 005f8670: 0 xwing,
                           1 ywing, 2 awing, 3 vwing, 4 snowspeeder, 5 falcon, 6 tieinter, 7 t16, 8 koelsch) */
    u8  difficulty;     /* +0x02 704222 copied to g_Difficulty at mission start; only the debug menu sets it to
                           anything but 0 */
    u8  secondaryWeapon; /* +0x03 704223 type of the craft's secondary weapon (Craft_GetSecondaryWeapon), 0xff = none */
    u8  saveSlot;       /* +0x04 704224 slot of the current pilot (Save_LoadSlot, Save_NewGame) */
    u8  controlScheme;  /* +0x05 704225 0..3: Luke's, Wedge's, Janson's, Hobbie's settings */
    u8  language;       /* +0x06 704226 g_language: 0 EN, 1 DE, 2 FR, 3 IT, 4 ES */
    u8  unk_07;         /* +0x07 704227 first letter of the pilot's name (g_ProfileName): 21 bytes with the 0, up to +0x1b */
    u8  unk_08[0x14];   /* +0x08 the rest of the name */
    u32 cheatFlags;     /* +0x1c 70423c bit4: ?, bit27 (0x8000000): show position debug text */
    u32 flags;          /* +0x20 704240 bit0 the extra detail of the N64 memory expansion, 0x20 demo/playback, 0x40 ?,
                           0x100 skip cutscene, 0x200 ?, 0x400 attract (play all cutscenes), 0x800 cutscene aborted */
    u8  demoIndex;      /* +0x24 704244 recorded-input index for playback */
    u8  demoSet;        /* +0x25 704245 0..4 counts the sets of demos played (Demo_NextIndex) */
    u8  inputLocked;    /* +0x26 704246 nonzero = the menus get no input (g_InputLocked) */
    u8  unk_27;
    u32 progressFlags;  /* +0x28 704248 persistent progress bits; 0x2 rmobil, 0x20, 0x400000;
                         * copied to/from ProfileSettings.passcodeMask[0]. Bit 31 changes the stick response
                         * in Ctrl_Update; bits 0x80000/0x100000 select shell result 0xb. */
    u32 progressFlags2; /* +0x2c 70424c bits 32.. of the progress bits = ProfileSettings.passcodeMask[1] */
    u8  volume[3];      /* +0x30 704250 = ProfileSettings.volume[0..2] (0..127); [2] (704252) is the speech
                         * volume passed to 0048af00. Demo playback forces all three to 0x7f. */
    u8  expansionPak;   /* +0x33 704253 N64 memory expansion present (title screen, "Expansion Pak enhanced"); never set here */
    u32 highScoreRank;  /* +0x34 704254 g_HighScoreRank (low byte): 1 + place of the pilot in the table, 0 = none */
    u32 unk_38;         /* +0x38 704258 */
    u8  unk_3c;
    u8  cutsceneType;   /* +0x3d 70425d chosen in the debug menu; nothing reads it */
    u8  unk_3e[2];
} GameInfo;

/* Mission result codes (g_MissionResult 704944) */
typedef enum MissionResult {
    MISSION_RESULT_FAILED_RETRY  = 0, /* lose a life, retry */
    MISSION_RESULT_SUCCESS       = 1,
    MISSION_RESULT_RESTART       = 2,
    MISSION_RESULT_GAME_OVER     = 3,
    MISSION_RESULT_QUIT          = 4,
    MISSION_RESULT_QUIT_DEMO     = 5,
    MISSION_RESULT_FRONTEND      = 6
} MissionResult;

/* Game loop flags (g_LoopFlags 704d24) */
typedef enum LoopFlag {
    LOOP_PAUSED                  = 0x001,
    LOOP_CUTSCENE_CAM            = 0x004,
    LOOP_FIXED_CAMERA            = 0x008,
    LOOP_EXIT                    = 0x040,
    LOOP_NO_X                    = 0x080, /* set when !(cheatFlags & 0x10) */
    LOOP_MENU                    = 0x100,
    LOOP_LEVEL10                 = 0x200
} LoopFlag;

/* Game loop modes (g_LoopMode 704d28) */
typedef enum LoopMode {
    LOOPMODE_PLAY                = 0,
    LOOPMODE_DEATH               = 1, /* player died, respawn sequence */
    LOOPMODE_ENDING_WIN          = 3,
    LOOPMODE_ENDING_LOSE         = 4,
    LOOPMODE_PAUSED              = 5,
    LOOPMODE_QUIT_FADE           = 6,
    LOOPMODE_CUTSCENE            = 7
} LoopMode;

/* Per-frame conditional handlers, table at 005f8620 ({id, fn}, id 0xff ends).
 * A handler runs when bit id is set in g_LoopEvents (704d38); it returns nonzero to clear the bit. */
typedef int (*LoopEventFn)(int id, f32 dt);
typedef struct LoopEventEntry {
    s32         id;
    LoopEventFn fn;
} LoopEventEntry;

/* ------------------------------------------------------------------ */
/* Player record, 0x2a0 bytes, array at 0x704d40 (one player in this build).
 * Most fields belong to craft/camera code; names here are placeholders. */
typedef struct PlayerState {
    u8  active;         /* +0x000 704d40 */
    u8  unk_001;
    u16 objId;          /* +0x002 704d42 player craft object id (Player_GetObjId) */
    /* +0x004 .. +0x2a0: the CraftVars (0x29c bytes, types/31_craft.h). Parse order
     * (31 after 12) forbids embedding by value, so it is an opaque blob here; craft code
     * addresses it as (CraftVars *)(&player->craftVars). Known fields inside the blob:
     * +0xb8 u16 state, +0xba u16 craftNode, +0x184 u16 statusFlags, +0x278 f32 pos[3],
     * +0x292 u16 craftObject, +0x294 u32 craftType, +0x298 u32 timer, +0x29c u32 timer2. */
    u8  craftVars[0x29c];
} PlayerState;

/* ------------------------------------------------------------------ */
/* Viewport, 300 (0x12c) bytes, array at 0x705000 (loop bound 1 in this build). */
typedef struct Viewport {
    u8    active;       /* +0x000 705000 */
    u8    unk_001[3];
    void *camera;       /* +0x004 705004 camera object; view built from camera+0x28 */
    void *overlayHead;  /* +0x008 705008 overlay draw list head (tex_anim 0048bd5c) */
    u32   unk_00c;
    u32   unk_010;
    u32   unk_014;
    u32   unk_018;
    u32   screenHeight; /* +0x01c 70501c */
    u32   unk_020;
    u32   unk_024;
    f32   fov;          /* +0x028 705028 degrees (65.0 normal, 46.04 cutscene) */
    u8    unk_02c[0x38];
    void *drawList[5];  /* +0x064 705064 per-frame draw list heads, cleared each frame */
    void *poolNext;     /* +0x078 705078 -> pool (+0x7c) */
    u8    pool[0x20];   /* +0x07c */
    u8    overlayNode[0x18]; /* +0x09c sentinel node; +0x10 (= +0xac) points to +0xe8 */
    u8    unk_0b4[0x34];
    u8    node2[0x24];  /* +0x0e8 */
    u8    unk_10c[0x20];
} Viewport;

/* Draw message argument (message 4) built per viewport in GameLoop_Run. */
typedef struct DrawMsgArgs {
    void *overlayHead;  /* &vp->overlayHead */
    void *drawList0;    /* &vp->drawList[0] */
    void *drawList1;
    void *drawList2;
    void *drawList3;
    void *drawList4;
    /* followed by the view matrix built by 0046f44c, then local_3c = &vp->node2 */
} DrawMsgArgs;

/* ------------------------------------------------------------------ */
/* Object list ids (u16), array at 0x7071a0 (g_ObjLists[32]). Lists are message broadcast targets:
 * message 3 = UPDATE(&dt), message 4 = DRAW(&DrawMsgArgs). Indices below are by address; names are
 * Placeholder names. Update order in GameLoop_Run:
 * 3,4,1,0x0a,5,0,6,8,7,9,0x1f,0x1b,0x1c,0x1e then 0x0b after Speech/Subtitles.
 * Draw order: 3,4,1,5,0,6,8,7,9,0x0a,0x1a,0x0b. */
typedef enum ObjListId {
    OBJLIST_00                   = 0x00, /* 7071a0 */
    OBJLIST_01                   = 0x01, /* 7071a2 */
    OBJLIST_03                   = 0x03, /* 7071a6 */
    OBJLIST_04                   = 0x04, /* 7071a8 */
    OBJLIST_05                   = 0x05, /* 7071aa */
    OBJLIST_06                   = 0x06, /* 7071ac */
    OBJLIST_07                   = 0x07, /* 7071ae */
    OBJLIST_08                   = 0x08, /* 7071b0 */
    OBJLIST_09                   = 0x09, /* 7071b2 */
    OBJLIST_0A                   = 0x0a, /* 7071b4 */
    OBJLIST_HUD                  = 0x0b, /* 7071b6 updated even when paused [I] */
    OBJLIST_0E                   = 0x0e, /* 7071bc targets / collidables [I] (most used by objects) */
    OBJLIST_1A                   = 0x1a, /* 7071d4 draw only */
    OBJLIST_1B                   = 0x1b, /* 7071d6 */
    OBJLIST_1C                   = 0x1c, /* 7071d8 */
    OBJLIST_1E                   = 0x1e, /* 7071dc */
    OBJLIST_1F                   = 0x1f, /* 7071de */
    OBJLIST_COUNT                = 32
} ObjListId;

/* ------------------------------------------------------------------ */
/* Per-level parameters, 0x30 bytes, table at 0x005f8eb0 (19 entries), indexed by GameInfo.level.
 * Accessors in src/main/main.c (0046c925..0046ca64). */
typedef struct LevelParams {
    u32 unk_00;         /* +0x00 0x38/0x40/0x64/0x80 */
    u32 terrainFlags;   /* +0x04 extra HalObject flags of the terrain (Level_GetFarTerrainFlags, Level_GetNearTerrainFlags;
                           0 when GameInfo.flags & 1 on levels 6, 7, 13) */
    u32 unk_08;
    u32 skyDomeFlags;   /* +0x0c extra HalObject flags of the sky dome */
    u32 skyStripFlags;  /* +0x10 extra HalObject flags of the strips below the dome */
    f32 skyHeightOfs;   /* +0x14 dome height = viewer height / skyHeightDiv + skyHeightOfs */
    f32 skyHeightDiv;   /* +0x18 */
    u32 horizonColor;   /* +0x1c ARGB, Level_GetHorizonColor */
    u8  fogColor[3];    /* +0x20 Level_GetFogColor */
    u8  unk_23;
    s16 skyStripDepth;  /* +0x24 height of the strips from the horizon colour to the fog colour */
    u8  unk_26[2];
    u32 unk_28;
    u32 unk_2c;         /* +0x2c two u16 */
} LevelParams;

/* ------------------------------------------------------------------ */
/* Player profile, in-memory roster entry. */
#pragma pack(push, 1)
typedef struct ProfileProgress {     /* 68 bytes */
    char pilotName[21];
    u8   rank;
    u8   missionsCompleted;
    char timestamp[32];
    u8   medals[5];                  /* 2 bits per mission */
    u32  progressFlags;              /* bits 10-23 */
    u8   highScoreId;
    u8   pad[3];
} ProfileProgress;

typedef struct ProfileSettings {     /* 904 bytes */
    u32  volume[3];
    u32  audioLowCost;
    u32  audioQuality;
    u32  resolutionId;
    s32  gammaX10;
    s32  videoOption;
    u32  passcode30;
    u32  vsync;
    u32  generalOption[5];
    u32  passcodeMask[2];
    char passcodeText[35][11];
    u8   pad;
    u16  bindings[5][34];
    u16  axes[5][5];
    u16  deviceOptions[5][6];
} ProfileSettings;

typedef struct ProfileFile {         /* 1000 bytes */
    u32             version;         /* 0x0001000F */
    char            rosterName[20];
    u32             rosterOrder;
    ProfileProgress progress;
    ProfileSettings settings;
} ProfileFile;

/* In-memory pilot roster entry (pc_shell), array of 11 at 0x703970. */
typedef struct RosterEntry {         /* 100 bytes */
    char            name[20];        /* +0x00 */
    ProfileProgress progress;        /* +0x14 */
    s32             fileNumber;      /* +0x58 PLAYERnn file number */
    u32             rosterOrder;     /* +0x5c */
    u8              fromBackup;      /* +0x60 loaded from the backup copy */
    u8              pad[3];
} RosterEntry;

typedef struct HighScoreRecord {     /* 26 bytes */
    char name[20];
    u8   mission;
    u8   pad0;
    u16  packedScore;                /* bronze | silver<<5 | gold<<10 */
    u8   ownerId;
    u8   pad1;
} HighScoreRecord;
#pragma pack(pop)
