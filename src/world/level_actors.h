// The level's actors as the game reads them: the tables of the actor file ("<level>/dat", loaded by L3d_Load) and the
// records that more than one source file uses. An actor record starts with a LevelActor; many have more of their own.
#pragma once
#include "main/object.h"
#include "re/hook.h"
#include <stddef.h>

// Something that a record names: in the file, its offset from the record's start (0 = nothing). The original's loader makes pointers of
// these offsets in place, and so does a 32-bit build; where a pointer is larger than the offset, the offset stays and Record_At makes
// the pointer. The rest of a record is the same everywhere, so its other offsets, which the game uses as they are, always hold.
enum { RECORD_POINTERS = sizeof(void*) == 4 };
typedef s32 RecordRef;
static inline void* Record_At(const void* record, RecordRef ref)
{
    if (RECORD_POINTERS)
        return (void*)(intptr_t)ref;
    return ref == 0 ? NULL : (u8*)record + ref;
}
// The reference to `target`, which is in the same level file
static inline RecordRef Record_RefTo(const void* record, const void* target)
{
    if (RECORD_POINTERS)
        return (RecordRef)(intptr_t)target;
    return target == NULL ? 0 : (RecordRef)((const u8*)target - (const u8*)record);
}

// What an actor does to the mission when it is done
typedef struct ActorOutcome {
    s32 ModCount;               // +0x00 counter index (0 = none)
    s32 modDelta;               // +0x04
    s32 SetFlag;                // +0x08 flag index (0 = none)
    s32 SetFlag_to;             // +0x0c 0 or 1
} ActorOutcome;

// ActorRec.BaseType of an actor or a zone. What the number makes: Actor_Spawn (Objects/WorldObjects.c). 0x45 asserts when loaded.
enum ActorType {
    ACTORTYPE_NONE               = 0x00,
    ACTORTYPE_START              = 0x01,   // Camera_Respawn: back to the start (Craft_PlaceAtStart)
    ACTORTYPE_CHECKPOINT         = 0x02,   // Craft_FindCheckpoint
    ACTORTYPE_TILE_AREA_4        = 0x04,   // an area: marks its tiles with TILECELL_AREA4
    ACTORTYPE_TILE_AREA_8        = 0x05,   // with TILECELL_AREA8
    ACTORTYPE_TIE_FIGHTER        = 0x0c,
    ACTORTYPE_GUN_TURRET         = 0x0d,
    ACTORTYPE_PROBE_DROID        = 0x0e,
    ACTORTYPE_ATAT               = 0x0f,
    L3DP_TYPE_MUSIC_Switch       = 0x10,   // music box (Objects/SoundBoxes.c)
    ACTORTYPE_TIE_INTERCEPTOR    = 0x12,
    ACTORTYPE_TIE_BOMBER         = 0x13,
    ACTORTYPE_DESTROYABLE        = 0x14,   // building or other thing that can be blown up
    ACTORTYPE_TRIGGER            = 0x18,   // zone
    ACTORTYPE_OBJ_GENERATOR      = 0x19,   // zone that makes copies of an actor
    ACTORTYPE_MISSILE_TURRET     = 0x1e,
    ACTORTYPE_ATST               = 0x1f,
    ACTORTYPE_YACHT              = 0x21,
    ACTORTYPE_SHUTTLE            = 0x24,
    ACTORTYPE_TANK_DROID         = 0x25,
    ACTORTYPE_CUTSCENE_CAMERA    = 0x26,   // Camera_StartCutscene
    ACTORTYPE_WINGMAN            = 0x27,
    ACTORTYPE_MEGA_TURRET        = 0x28,
    ACTORTYPE_TIE_D              = 0x29,   // model "tie_d"
    ACTORTYPE_RADAR_DISH         = 0x2a,
    ACTORTYPE_REBEL_TRANSPORT    = 0x2b,   // Convoy.c
    ACTORTYPE_HEAVY_SHUTTLE      = 0x2c,
    ACTORTYPE_CARGO              = 0x2d,   // Convoy.c
    ACTORTYPE_REBEL_COMBAT       = 0x2e,   // Convoy.c, model "r_combat"
    ACTORTYPE_TRAIN_ENGINE       = 0x2f,
    ACTORTYPE_TRAIN_DEFENSE      = 0x30,
    ACTORTYPE_TRAIN_CONTAINER    = 0x31,
    ACTORTYPE_SHIELD             = 0x32,
    ACTORTYPE_TRAIN_PILLAR       = 0x33,   // scenery that can be hit (NonDestructibles.c)
    ACTORTYPE_REBEL_TRAIN_ENGINE = 0x34,
    ACTORTYPE_REBEL_TRAIN_CARGO  = 0x35,
    ACTORTYPE_REBEL_TRAIN_PILLAR = 0x36,   // as TRAIN_PILLAR
    ACTORTYPE_DEVASTATOR         = 0x37,   // World Devastator
    ACTORTYPE_RADAR_MARKER       = 0x3a,   // Radar_AddMarker
    ACTORTYPE_STORMTROOPER       = 0x3b,
    ACTORTYPE_REBEL_PILOT        = 0x3c,
    ACTORTYPE_CIVILIAN           = 0x3d,
    ACTORTYPE_ASSAULT_BOAT       = 0x3e,   // AttackCraft.c
    ACTORTYPE_SKIMMER            = 0x40,   // AttackCraft.c
    ACTORTYPE_REBEL_TURRET       = 0x41,
    ACTORTYPE_TWIN_TURRET        = 0x42,   // model "b_ttu_hi", package "tal_turret"
    ACTORTYPE_CLOUD_CAR          = 0x43,   // flies as a TIE fighter
    ACTORTYPE_LANDING_PLATFORM   = 0x44,   // as TRAIN_PILLAR
    ACTORTYPE_VEHICLE            = 0x46,
    ACTORTYPE_ATPT               = 0x47,
    ACTORTYPE_BOSS_SHUTTLE       = 0x48,
    ACTORTYPE_POWER_GENERATOR    = 0x4a,
    ACTORTYPE_NON_DESTRUCTIBLE   = 0x4b,   // as TRAIN_PILLAR
    ACTORTYPE_TECH_ITEM          = 0x4c,
    ACTORTYPE_RAPTOR             = 0x4d,   // flies as a shuttle
    ACTORTYPE_TORPEDO_TARGET     = 0x4f,   // as NON_DESTRUCTIBLE, but a torpedo sets a flag or a counter
    ACTORTYPE_BLACK_TROOPER      = 0x50,   // package "bsoldier"
    ACTORTYPE_END                = 0x52,   // last number in use; an actor of this type has no behaviour of its own
};

// Other actors that an actor's record names: `offset` from the start of this structure to the first ActorLink
typedef struct ActorLinks { s32 count; s32 offset; } ActorLinks;
typedef enum ActorCategory {    // the table that `actor` counts in; an area is a box, a zone a sphere
    L3D_CAT_TYPE_GEOMETRY = 0, ACTORCAT_POINT = 2, ACTORCAT_PATH = 3, L3D_CAT_TYPE_BOX = 6, L3D_CAT_TYPE_SPHERE = 7
} ActorCategory;
typedef struct ActorLink { u16 Cat; u16 actor; } ActorLink;
static inline const ActorLink* ActorLinks_First(const ActorLinks* links)
{
    return (const ActorLink*)((const u8*)links + links->offset);
}

// The part of the record that all of a table's actors have
typedef struct ActorHead {
    u16     BaseType;           // +0x00
    u8      noHealth;           // +0x02
    u8      unk_03;
    u16     index;              // +0x04 place in its table
    u16     objId;              // +0x06 0xffff = not spawned
    u32     unk_08;
    RecordRef name;             // +0x0c text
    HalVec3 position;           // +0x10
} ActorHead;
RE_CHECK_LAYOUT(sizeof(ActorHead) == 0x1c, "ActorHead");

// Type 0x18: sets flags and counters when an actor of its list enters or leaves its sphere
typedef struct TriggerActor {
    ActorHead head;
    f32 radius;                 // +0x1c
    u32 zoneFlags;              // +0x20 4 = not put on the map
    u32 unk_24;
    s32 ValidateFlag;           // +0x28 it works while this game flag is set (0 = always) ...
    s32 ValidateCounter;        // +0x2c ... and this counter has got to counterMin
    s32 counterMin;             // +0x30
    s32 flat;                   // +0x34 1 = a cylinder: the height does not count
    ActorOutcome outcomes[2];   // +0x38 enter, leave
    s32 watchedNames;           // +0x58 offset of the list of names, with '|' between them
} TriggerActor;
RE_CHECK_LAYOUT(sizeof(TriggerActor) == 0x5c, "TriggerActor");

// Type 0x19: an object generator (Objects/ObjGenerator.c). Fields marked "runtime" are written by the generator and
// its children.
typedef struct ObjGenActor {
    ActorHead head;
    f32 radius;                 // +0x1c as a trigger zone (L3d_CheckZone)
    u32 zoneFlags;              // +0x20 4 = not put on the map
    u32 unk_24;
    s32 choice;                 // +0x28 runtime: index of the next template in the list
    s32 alive;                  // +0x2c runtime: objects spawned and still alive
    s32 killed;                 // +0x30 runtime: spawned objects that died
    s32 ValidateFlag;           // +0x34 gate: game flag that must be set (0 = none)
    s32 ValidateCounter;        // +0x38 gate: counter index (0 = none)
    s32 counterMin;             // +0x3c
    s32 stageFlag;              // +0x40 (Actor_GetStageCount)
    s32 flat;                   // +0x44 as TriggerActor
    ActorOutcome outcomes[2];   // +0x48 (Actor_ApplyEventResult)
    s32 watchedNames;           // +0x68 as TriggerActor
    s32 maxTotal;               // +0x6c stop after this many spawned objects (<= 0: unlimited)
    s32 maxAlive;               // +0x70 spawn only while fewer than this many are alive
    f32 interval;               // +0x74 seconds between spawns
    s32 targetsOfs;             // +0x78 offset (from the record) of the '|' separated template list
    s32 randomChoice;           // +0x7c nonzero: random template instead of round robin
    s32 cloneOfs;               // +0x80 offset of the name of the actor whose data the spawn is cloned from
} ObjGenActor;
RE_CHECK_LAYOUT(sizeof(ObjGenActor) == 0x84, "ObjGenActor");

enum { AREAF_SPAWN = 0x80 };      // flags of an area: a music box, gets its object when the level is loaded

// Type 0x10: a music box (Objects/SoundBoxes.c) (names from the asserts: position / scaling are the box origin and extent).
typedef struct SoundBoxActor {
    ActorHead head;      // position = the lower corner; index is copied into the song parameters
    u8  unk_1c[0xc];
    f32 scaling[3];      // +0x28 extent along x, y, z
    u32 flags;           // +0x34 AREAF_* (all of the areas have this word)
    u8  unk_38[4];
    s32 EnterMusic;      // +0x3c song table index + 2 (0 stop, 1 keep) played on entering
    s32 Choice1;         // +0x40
    s32 Fallback;        // +0x44
    s32 LeaveMusic;      // +0x48 played on leaving
    f32 innerScale;      // +0x4c fraction of the box that forms the inner rectangle (when no inner link)
    f32 enterFadeIn;     // +0x50 seconds
    f32 enterFadeOut;    // +0x54
    f32 leaveFadeIn;     // +0x58
    f32 leaveFadeOut;    // +0x5c
    f32 enterDelay;      // +0x60
    s32 loops;           // +0x64
    s32 maxLoops;        // +0x68
    s32 leaveCountdown;  // +0x6c leaves left before the box is deleted (0 = unlimited)
    f32 cooldown;        // +0x70 seconds before the box can trigger again (0 = none)
    u8  interruptLoops;  // +0x74
    u8  pad_75[3];
    f32 choiceDelay;     // +0x78
    u8  pad_7c[8];
    s32 flag;            // +0x84 spawn/trigger gate: game flag index (0 = none)
    s32 flagState;       // +0x88
    s32 counter;         // +0x8c gate counter index (0 = none)
    s32 counterMin;      // +0x90
    s32 condFlag;        // +0x94 song condition passed on to the song manager
    s32 condFlagValue;   // +0x98
    s32 condCounter;     // +0x9c
    s32 condCounterValue;// +0xa0
    ActorLinks links;    // +0xa4 the inner box (0 or 1)
} SoundBoxActor;
RE_CHECK_LAYOUT(sizeof(SoundBoxActor) == 0xac, "SoundBoxActor");

// Type 0x3a: what the radar's pointer shows the way to (main/radar.c)
typedef struct MarkerActor {
    LevelActor hdr;
    u8  unk_28[4];
    union {                     // +0x2c the actor it moves with
        s32 linkName;           //       until Radar_AddMarker: offset of its name from the start of the record; "-" = none
        RecordRef link;         //       after it: the actor or nothing
    };
    s32 onFlag;                 // +0x30 shown while this flag is set, ... (0 = no condition)
    s32 onCounter, onLimit;     // +0x34 ... this counter has got to the limit,
    s32 offFlag;                // +0x3c this flag is clear
    s32 offCounter, offLimit;   // +0x40 and this counter is below the limit
} MarkerActor;
RE_CHECK_LAYOUT(sizeof(MarkerActor) == 0x48, "MarkerActor");

// What an actor does to the mission (Actor_ApplyFlags), 0x18 bytes in the actor records.
typedef struct ActorEvent {
    s32 counter, delta;     // +0x00 0 = none
    s32 flag, state;        // +0x08
    s32 counter2, delta2;   // +0x10
} ActorEvent;

// A field of an actor record that has one value per difficulty. This version's records have only one, and g_Difficulty is
// always 0; the original still adds the index.
#define ByDifficulty(field) ((&(field))[g_Difficulty])

// The first part of the actor record of everything that can be shot
typedef struct ObjActor {
    LevelActor hdr;
    HalVec3 scale;          // +0x28
    u16     zones[12];      // +0x34 L3d_CheckZone, ends with 0xffff
    u32     saved;          // +0x4c ACTOR_*, when the actor was killed or unloaded
    u32     unk_50;
    s32     healthLeft;     // +0x54 what Ai_InitHealth starts with; AI_HEALTH_UNSET = the full health
    u32     fullHealth;     // +0x58 0 = the same as the health
    RecordRef model;        // +0x5c its name, where the type does not choose it (Actor_Model)
    s32     ValidateFlag;   // +0x60 the object goes while this game flag is clear (0 = none) ...
    s32     ValidateCounter; // +0x64 ... or while this counter is below the limit
    s32     removeLimit;    // +0x68
    s32     health;         // +0x6c ByDifficulty
    ActorEvent destroyed;   // +0x70
} ObjActor;
static inline const char* Actor_Model(const ObjActor* actor) { return Record_At(actor, actor->model); }
enum { ACTOR_HEADLESS = 0x40000000, ACTOR_DOWN = 0x80000000 };     // the AT-AT's

// Parameter block of Obj_CreateAlt / MSG_CREATE_ALT (Actor_SpawnAlt reads the clone actor at +0xc): an object
// generator hands it to the object it spawns so the new object can report its death back.
typedef struct SpawnAltParams SpawnAltParams;
struct SpawnAltParams {
    const char* name;    // +0x00 name of the template actor that was chosen (a local buffer of the generator)
    void* AppearObj;     // +0x04 actor record of the appear point (box, point or zone) or NULL
    HalVec3* appearPos;  // +0x08 its position (+0x10 in the record)
    void* l3dCloneParam; // +0x0c actor record to clone (the level actor named by the generator)
    s32* killed;         // +0x10 generator's kill counter
    s32* alive;          // +0x14 generator's live counter
};
RE_LAYOUT32(SpawnAltParams, 0x18);

// An area that a trooper or a probe droid wanders in, or that an AI stays in
typedef struct AreaActor {
    u16     type;
    u8      shape;          // +0x02 3 path, 4 / 5 sphere, 6 box (Trooper_Handler)
    u8      unk_03[0xd];
    HalVec3 pos;            // +0x10
    f32     radius;         // +0x1c
    u8      unk_20[8];
    HalVec3 size;           // +0x28
} AreaActor;

// Table `paths`: a spline that an AI follows (AiMove_StartPath)
enum {  // AiPathChoice.type; the first choice that applies is taken (AiMove_PickBranch)
    PATHCHOICE_LAPS    = 1,     // the same path again while it was flown no more than opt1 times
    PATHCHOICE_FLAG    = 2,     // when the mission flag opt1 is opt2 (0 or 1)
    PATHCHOICE_COUNTER = 3,     // when the counter opt1 is at least opt2
    PATHCHOICE_RANDOM  = 4,     // one of the names, by chance
    PATHCHOICE_ALWAYS  = 5,
    PATHCHOICE_END     = 6,     // no new path; opt1 == 1 sets AiRec.applyFlags
    PATHCHOICE_TURN    = 7      // waits opt1 there, and rolls by 180 degrees for a reversed path
};
typedef struct AiPathChoice {   // where to go at its end (AiMove_PickBranch)
    s32  type;                  // PATHCHOICE_*, others: end
    f32  opt1;
    f32  opt2;
    s32  names;                 // offset from the path's record of a '|'-separated list of names
} AiPathChoice;
typedef struct PathEvent { f32 param; u16 unk_04; u16 link; } PathEvent;   // param: where on the path, 0..1
enum { PATH_CHOICES = 8 };
typedef struct PathActor {
    ActorHead head;             // position: what the points count from
    s32 numPoints;              // +0x1c
    RecordRef points;           // +0x20 HalVec3 (Path_Points)
    f32 length;                 // +0x24
    s32 numEvents;              // +0x28
    RecordRef events;           // +0x2c PathEvent (Path_Events)
    u8  unk_30[0x10];
    s32 EndReached_ModCount, endDelta; // +0x40 when its end is reached (0 = none)
    s32 EndReached_SetFlag, EndReached_SetFlag_to; // +0x48
    s32 reversed;               // +0x50
    AiPathChoice choices[PATH_CHOICES];     // +0x54
    ActorLinks links;           // +0xd4 the zones of its events
} PathActor;
RE_LAYOUT(PathActor, 0xdc);
static inline HalVec3* Path_Points(const PathActor* path) { return Record_At(path, path->points); }
static inline PathEvent* Path_Events(const PathActor* path) { return Record_At(path, path->events); }

// What happens where a path event is (AiMove_PathEvents), by the zone's type
typedef enum PathEventType {
    PATHEV_NOTE = 0x1a, PATHEV_SPEED = 0x1b, PATHEV_VARIANCE = 0x1c, PATHEV_LEAVE = 0x1d, PATHEV_TARGET = 0x20,
    PATHEV_WAIT = 0x22, PATHEV_PITCH = 0x23, PATHEV_RECORD = 0x4e
} PathEventType;
typedef struct PathEventActor {
    ActorHead head;
    f32 radius;                 // +0x1c
    u32 zoneFlags;              // +0x20
    u32 unk_24;
    s32 needFlag;               // +0x28 only while this flag is set (0 = always)
    s32 needCounter, needCount; // +0x2c and this counter has got to needCount
    s32 counter, delta;         // +0x34
    s32 flag, flagTo;           // +0x3c
    union {                     // +0x44
        struct { u32 a0, a1; u8 b8[4]; u32 a3, a4, a5; } note;      // AiPathEventMsg
        struct { f32 value; s32 relative; f32 time; } change;       // of the speed or the variance
        s32 leaveOutcome;                                           // sets AiRec.applyFlags
        struct { s32 mode1, mode2; s32 actorName; u32 weapon; u32 damageScale; } target;     // damageScale: the bits of an f32
        struct { u32 time; s32 flag; u32 flagTo; s32 counter, count; } wait;                // time: the bits of an f32
        struct { s32 up; f32 Time; } pitch;
        s32 recordOfs;                                              // from the start of this record
    };
} PathEventActor;
RE_CHECK_LAYOUT(offsetof(PathEventActor, note) == 0x44, "PathEventActor");

// Where the player's craft starts ("player_StartPosition") or, as type 2, starts again (Craft_FindCheckpoint)
typedef struct StartActor {
    u16  type;
    u8   unk_02[0xe];
    HalVec3 pos;                // +0x10
    HalVec3 euler;              // +0x1c rotations about x, y, z in degrees
    u8   unk_28[0x38];
    union {                     // +0x60
        struct { s32 flag, counter, counterMin; } gate;     // checkpoint: works while this flag is set (0 = always) and
                                                            // this counter has got to counterMin (0 = always)
        struct { s32 depth, waveHeight; f32 rateX, rateZ; } water;  // start: depth of the water line below sample 127
    };                                                              // (0 = no water) and its waves (Water_Init)
    u8   unk_70[0x14];
    f32  flightMinY;            // +0x84 start: altitude band (used when min < max)
    f32  flightMaxY;            // +0x88
    f32  border;                // +0x8c inset of the level box
} StartActor;
RE_CHECK_LAYOUT(sizeof(StartActor) == 0x90, "StartActor");

struct ActorNameEntry;
typedef struct LevelActorTable {
    u32 numActors;                              // +0x00 everything that becomes an object
    LevelActor **actors;                       // +0x04
    u32 unk_08[2];
    u32 numPoints;                              // +0x10
    LevelActor **points;                       // +0x14
    u32 numPaths;                               // +0x18
    LevelActor **paths;                        // +0x1c
    u32 unk_20[4];
    u32 numAreas;                               // +0x30
    LevelActor **areas;                        // +0x34
    u32 numZones;                               // +0x38
    LevelActor **zones;                        // +0x3c
    u32 unk_40;
    struct ActorNameEntry **names;             // +0x44 256 buckets (Actor_FindIn)
} LevelActorTable;
RE_LAYOUT32(LevelActorTable, 0x48);
RE_VAR(0x00704040, LevelActorTable*, g_LevelActors);
