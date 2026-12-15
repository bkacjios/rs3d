/* missions: mission scripts (src/levels, the 295 callbacks at 0x004DEC60..0x004E5DFF).
 * Owner: missions. See decomp/docs/missions.md. Uses the simulation script API (Script_*, 0x0040B280..0x0040BBAA). */

/* Per-level script table at 0x005E8738: 20 entries of 16 bytes, indexed by g_CurrentLevel
 * (the level directory data/level/lv_<0..9,a..j>). Level_Call{Init,Start,End,Update}
 * (0x0040AB20/33/46/59) call the entry of the running level.
 * The function pointers are void * in this header (Ghidra's parser): signatures in the comments. */
typedef struct MissionScript {
    void *init;     /* +0x00 s32 (*)(void): sets flags/counters/timers, registers events (Script_AddEvent) */
    void *start;    /* +0x04 s32 (*)(void): usually an empty stub (return 0) */
    void *end;      /* +0x08 s32 (*)(void): computes the result score (Script_SetByte7041de) */
    void *update;   /* +0x0c s32 (*)(f32 dt): per-frame win/lose/dialogue logic */
} MissionScript;

/* Argument kinds of a script event registered with Script_AddEvent (= GameEvents_Add, 0x00469D9D):
 * the callback fires once when game flag `flag` equals `state` and counter `counter` >= `value`.
 * A flag/counter number of 0 means "no condition". Flags and counters are 1..0x80
 * (g_GameFlags 0x0070547F, g_GameCounters 0x0070525C). */
typedef struct MissionEvent {
    void *callback; /* void (*)(void) */
    u8    flag;
    u8    state;
    u8    counter;
    u8    pad_07;
    s32   value;
} MissionEvent;

/* Level actor record (the "creation parameters" of every placed object, GameObj.handler receives it
 * as MSG_CREATE data). Read from the level's .l3d data; WorldObjects.c (0x004C0CB6) creates the
 * object. Only the fields common to all types are listed; the rest is type specific. */
typedef struct LevelActorHeader {
    u16 type;       /* +0x00 ActorType (docs/missions.md) */
    u16 unk_02;
    u16 unk_04;
    u16 objId;      /* +0x06 id of the spawned GameObj / list (written back by Actor_Spawn) */
    u32 unk_08;
} LevelActorHeader;
