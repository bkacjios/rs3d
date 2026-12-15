// Level actor spawning (original src/Objects/WorldObjects.c, 0x004C0100..0x004C19CF).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/missions.md (actor types) and docs/objects.md.
//
// A level file lists "actors": records whose first u16 is the actor type. Actor_Spawn picks the object
// handler for a type and creates the GameObj; the creation parameters are the actor record itself
// (GameObj handlers receive it as MSG_CREATE data). Actors can be tied to the mission script state:
// a game flag and a counter threshold gate their creation (Actor_CheckSpawnCondition), and when they
// die or survive they set a flag and/or add to counters (Actor_ApplyEventResult).
#include "missions/objects.h"

#define g_GameFlags     RE_ARRAY(0x0070547F, u8)   // [1..0x80], index 0 unused
#define g_GameCounters  RE_ARRAY(0x0070525C, s32)  // [1..0x80], index 0 unused

static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";
static const s32 kMaxGameFlags = 0x80;
static const s32 kMaxGameCounters = 0x80;

// Object handlers of the actor types (not decompiled yet, called by address).
typedef s32 (__cdecl* ObjHandler)(GameObj*, s16, void*);
#define RE_HANDLER(addr, name) RE_FUNC(addr, s32, __cdecl, name, (GameObj*, s16, void*))
RE_HANDLER(0x004AE850, Tie_Handler);
RE_HANDLER(0x0049D9A0, Turret_Handler);
RE_HANDLER(0x004A2FD0, ProbeDroid_Handler);
RE_HANDLER(0x0048D0B2, Atat_Handler);
RE_HANDLER(0x004AA290, SoundBox_Handler);
RE_HANDLER(0x004CC0FC, WorldActor_Handler);
RE_HANDLER(0x0049B430, Destroyable_Handler);
RE_HANDLER(0x004A0BC0, ObjGen_Handler);
RE_HANDLER(0x00492BC0, Atst_Handler);
RE_HANDLER(0x004C19D0, Yacht_Handler);
RE_HANDLER(0x004A7A20, Shuttle_Handler);
RE_HANDLER(0x004AC490, TankDroid_Handler);
RE_HANDLER(0x004B5AC0, Wingman_Handler);
RE_HANDLER(0x004A4DC0, RadarDish_Handler);
RE_HANDLER(0x0049882F, Convoy_Handler);
RE_HANDLER(0x004B0C10, Train_Handler);
RE_HANDLER(0x004A6020, Shield_Handler);
RE_HANDLER(0x004A0630, NonDestructible_Handler);
RE_HANDLER(0x004B8FA2, Devastator_Handler);
RE_HANDLER(0x004AAAA0, Trooper_Handler);
RE_HANDLER(0x00495570, AttackCraft_Handler);
RE_HANDLER(0x0049C5F0, Vehicle_Handler);
RE_HANDLER(0x004906CF, Atpt_Handler);
RE_HANDLER(0x004A10E0, PowerGen_Handler);
RE_HANDLER(0x004ADF40, TechItem_Handler);

// Actor type ids (first u16 of a level actor record).
enum ActorType : u16 {
    ACTOR_NONE = 0x00,
    ACTOR_TIE_FIGHTER = 0x0c, ACTOR_GUN_TURRET = 0x0d, ACTOR_PROBE_DROID = 0x0e, ACTOR_ATAT = 0x0f,
    ACTOR_SOUND_BOX = 0x10, ACTOR_TIE_INTERCEPTOR = 0x12, ACTOR_TIE_BOMBER = 0x13, ACTOR_DESTROYABLE = 0x14,
    ACTOR_TRIGGER = 0x18, ACTOR_OBJ_GENERATOR = 0x19, ACTOR_MISSILE_TURRET = 0x1e, ACTOR_ATST = 0x1f,
    ACTOR_YACHT = 0x21, ACTOR_SHUTTLE = 0x24, ACTOR_TANK_DROID = 0x25, ACTOR_WINGMAN = 0x27,
    ACTOR_RADAR_DISH = 0x2a, ACTOR_CONVOY_A = 0x2b, ACTOR_SHUTTLE_B = 0x2c, ACTOR_CONVOY_B = 0x2d,
    ACTOR_CONVOY_C = 0x2e, ACTOR_SHIELD = 0x32, ACTOR_DEVASTATOR = 0x37, ACTOR_TROOPER_A = 0x3b,
    ACTOR_TROOPER_B = 0x3c, ACTOR_TROOPER_C = 0x3d, ACTOR_ATTACK_CRAFT_A = 0x3e, ACTOR_ATTACK_CRAFT_B = 0x40,
    ACTOR_VEHICLE = 0x46, ACTOR_ATPT = 0x47, ACTOR_POWER_GENERATOR = 0x4a, ACTOR_TECH_ITEM = 0x4c,
    ACTOR_TROOPER_D = 0x50, ACTOR_END = 0x52,
};

// Fields of the actor record that WorldObjects.c reads. The record is a u16 type at +0, the spawned object
// id at +6, then type specific data. The trigger fields differ for ACTOR_OBJ_GENERATOR.
static inline u16 ActorType_Of(const void* a) { return *static_cast<const u16*>(a); }
template <class T> static inline T& ActorField(void* a, u32 off) { return *reinterpret_cast<T*>(static_cast<u8*>(a) + off); }

// 0x004C0CB6: creates the GameObj of an actor and sends it one UPDATE of 1/30 s.
u16 __cdecl Actor_Spawn(void* actor)
{
    const s8 prioBig = 'U', prioMid = 'Z', prioHeavy = 'P', prioLow = 'd', prioStatic = '(';
    u16 list;
    switch (ActorType_Of(actor)) {
    case ACTOR_TIE_FIGHTER: case ACTOR_TIE_INTERCEPTOR: case ACTOR_TIE_BOMBER: case 0x29: case 0x43:
        list = Obj_Create((void*)Tie_Handler, actor, 2, prioBig); break;
    case ACTOR_GUN_TURRET: case ACTOR_MISSILE_TURRET: case 0x28: case 0x41: case 0x42:
        list = Obj_Create((void*)Turret_Handler, actor, 2, prioHeavy); break;
    case ACTOR_PROBE_DROID: list = Obj_Create((void*)ProbeDroid_Handler, actor, 4, prioBig); break;
    case ACTOR_ATAT:        list = Obj_Create((void*)Atat_Handler, actor, 2, prioBig); break;
    case ACTOR_SOUND_BOX:   list = Obj_Create((void*)SoundBox_Handler, actor, 1, prioLow); break;
    default:                list = Obj_Create((void*)WorldActor_Handler, actor, 1, prioStatic); break;
    case ACTOR_DESTROYABLE:
        // object flags: bit 0 plus a priority-like field (3 - difficulty at actor +0x88) in the upper bits
        list = Obj_Create((void*)Destroyable_Handler, actor,
                          (u16)(((3 - (s16)ActorField<s32>(actor, 0x88)) * 0x40) | 1), prioStatic);
        break;
    case ACTOR_OBJ_GENERATOR: list = Obj_Create((void*)ObjGen_Handler, actor, 1, prioLow); break;
    case ACTOR_ATST:        list = Obj_Create((void*)Atst_Handler, actor, 2, prioBig); break;
    case ACTOR_YACHT:       list = Obj_Create((void*)Yacht_Handler, actor, 4, prioBig); break;
    case ACTOR_SHUTTLE: case ACTOR_SHUTTLE_B: case 0x48: case 0x4d:
        list = Obj_Create((void*)Shuttle_Handler, actor, 2, prioBig); break;
    case ACTOR_TANK_DROID:  list = Obj_Create((void*)TankDroid_Handler, actor, 2, prioBig); break;
    case ACTOR_WINGMAN:     list = Obj_Create((void*)Wingman_Handler, actor, 2, prioMid); break;
    case ACTOR_RADAR_DISH:  list = Obj_Create((void*)RadarDish_Handler, actor, 2, prioMid); break;
    case ACTOR_CONVOY_A: case ACTOR_CONVOY_B: case ACTOR_CONVOY_C:
        list = Obj_Create((void*)Convoy_Handler, actor, 2, prioMid); break;
    case 0x2f: case 0x30: case 0x31: case 0x34: case 0x35:
        list = Obj_Create((void*)Train_Handler, actor, 2, prioLow); break;
    case ACTOR_SHIELD:      list = Obj_Create((void*)Shield_Handler, actor, 4, prioLow); break;
    case 0x33: case 0x36: case 0x44: case 0x4b: case 0x4f:
        list = Obj_Create((void*)NonDestructible_Handler, actor, 1, prioStatic); break;
    case ACTOR_DEVASTATOR:  list = Obj_Create((void*)Devastator_Handler, actor, 4, prioBig); break;
    case ACTOR_TROOPER_A: case ACTOR_TROOPER_B: case ACTOR_TROOPER_C: case ACTOR_TROOPER_D:
        list = Obj_Create((void*)Trooper_Handler, actor, 2, prioBig); break;
    case ACTOR_ATTACK_CRAFT_A: list = Obj_Create((void*)AttackCraft_Handler, actor, 4, prioBig); break;
    case ACTOR_ATTACK_CRAFT_B: list = Obj_Create((void*)AttackCraft_Handler, actor, 4, prioMid); break;
    case ACTOR_VEHICLE:     list = Obj_Create((void*)Vehicle_Handler, actor, 2, prioStatic); break;
    case ACTOR_ATPT:        list = Obj_Create((void*)Atpt_Handler, actor, 2, prioBig); break;
    case ACTOR_POWER_GENERATOR: list = Obj_Create((void*)PowerGen_Handler, actor, 4, prioLow); break;
    case ACTOR_TECH_ITEM:   list = Obj_Create((void*)TechItem_Handler, actor, 1, prioLow); break;
    }
    f32 dt = 1.0f / 30.0f;  // 0x3d088889: the first UPDATE the new object gets
    if (list != 0xffff) {
        ActorField<u16>(actor, 6) = list;
        msg_SendToList(list, MSG_UPDATE, &dt);
    }
    return list;
}
RE_HOOK(0x004C0CB6, Actor_Spawn);

// 0x004C1145: same for the few types that can be created through Obj_CreateAlt (flags 0x22). `holder`
// points to a struct whose +0xC is the actor record. Returns the object id (0xffff = not created).
u32 __cdecl Actor_SpawnAlt(void* holder)
{
    void* actor = ActorField<void*>(holder, 0xc);
    u16 list = 0xffff;
    switch (ActorType_Of(actor)) {
    case ACTOR_TIE_FIGHTER: case ACTOR_TIE_INTERCEPTOR: case ACTOR_TIE_BOMBER: case 0x29: case 0x43:
        list = Obj_CreateAlt((void*)Tie_Handler, holder, 0x22, 'U'); break;
    case ACTOR_ATST:  list = Obj_CreateAlt((void*)Atst_Handler, holder, 0x22, 'U'); break;
    case ACTOR_YACHT: list = Obj_CreateAlt((void*)Yacht_Handler, holder, 0x22, 'U'); break;
    case ACTOR_SHUTTLE: case ACTOR_SHUTTLE_B: case 0x48: case 0x4d:
        list = Obj_CreateAlt((void*)Shuttle_Handler, holder, 0x22, 'U'); break;
    case ACTOR_TROOPER_A: case ACTOR_TROOPER_B: case ACTOR_TROOPER_C: case ACTOR_TROOPER_D:
        list = Obj_CreateAlt((void*)Trooper_Handler, holder, 0x22, 'U'); break;
    default: break;
    }
    f32 dt = 1.0f / 30.0f;
    if (list != 0xffff) {
        ActorField<u16>(actor, 6) = list;
        msg_SendToList(list, MSG_UPDATE, &dt);
    }
    return list;
}
RE_HOOK(0x004C1145, Actor_SpawnAlt);

// 0x004C12C3: number of outcome blocks of the actor (1 or 2): 2 unless the actor's second block is unused.
// Returns 0 for unknown types.
s32 __cdecl Actor_GetStageCount(void* actor)
{
    switch (ActorType_Of(actor)) {
    case 0x00: case 0x52: case 0x14: case 0x18: case 0x4c:
        return 1;
    case 0x19: return 2 - (ActorField<s32>(actor, 0x40) != 0);
    case 0x32: case 0x33: case 0x36: case 0x44: case 0x4b: case 0x4f:
        return 2 - (ActorField<s32>(actor, 0x6c) != 0);
    case 0x0c: case 0x0d: case 0x0e: case 0x0f: case 0x12: case 0x13: case 0x1e: case 0x1f: case 0x21:
    case 0x24: case 0x25: case 0x27: case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c: case 0x2d:
    case 0x2e: case 0x2f: case 0x30: case 0x31: case 0x34: case 0x35: case 0x37: case 0x3b: case 0x3c:
    case 0x3d: case 0x3e: case 0x40: case 0x41: case 0x42: case 0x43: case 0x46: case 0x47: case 0x48:
    case 0x4a: case 0x4d: case 0x50:
        return 2 - (ActorField<s32>(actor, 0x88) != 0);
    default: return 0;
    }
}
RE_HOOK(0x004C12C3, Actor_GetStageCount);

static void CheckFlagRange(s32 flag, const char* expr, int line)
{
    if (flag < 1 || kMaxGameFlags < flag) Assert_Fail(expr, kFile, line);
}
static void CheckCounterRange(s32 counter, const char* expr, int line)
{
    if (counter < 1 || kMaxGameCounters < counter) Assert_Fail(expr, kFile, line);
}

// Tests an actor's spawn gate: game flag `flag` must be set and counter `counter` >= `minCount`
// (0 = no condition). Asserts mirror the original line numbers.
static bool SpawnGateOpen(s32 flag, s32 counter, s32 minCount, int flagLine, int counterLine,
                          const char* flagExpr, const char* counterExpr)
{
    if (flag != 0) {
        CheckFlagRange(flag, flagExpr, flagLine);
        if (g_GameFlags[flag] == 0) return false;
    }
    if (counter != 0) {
        CheckCounterRange(counter, counterExpr, counterLine);
        if (g_GameCounters[counter] < minCount) return false;
    }
    return true;
}

// 0x004C1435: true if the actor may be created now (its flag/counter gate is open).
// The original has three copies of the gate with different assert line numbers: generic actors (0x37d/0x383),
// the "set piece" types 0x33 0x36 0x44 0x4b 0x4c 0x4f (0x394/0x39a) and the generator (0x3a6/0x3ac, fields +0x34..).
// Unknown types and everything above 0x52 are always open.
s32 __cdecl Actor_CheckSpawnCondition(void* actor)
{
    static const char kFlagExpr[] = "p->ValidateFlag > 0 && p->ValidateFlag <= MAX_GAME_FLAGS";
    static const char kCounterExpr[] = "p->ValidateCounter > 0 && p->ValidateCounter <= MAX_GAME_COUNTERS";
    switch (ActorType_Of(actor)) {
    case 0x19:
        return SpawnGateOpen(ActorField<s32>(actor, 0x34), ActorField<s32>(actor, 0x38), ActorField<s32>(actor, 0x3c),
                             0x3a6, 0x3ac, kFlagExpr, kCounterExpr);
    case 0x33: case 0x36: case 0x44: case 0x4b: case 0x4c: case 0x4f:
        return SpawnGateOpen(ActorField<s32>(actor, 0x60), ActorField<s32>(actor, 0x64), ActorField<s32>(actor, 0x68),
                             0x394, 0x39a, kFlagExpr, kCounterExpr);
    case 0x0c: case 0x0d: case 0x0e: case 0x0f: case 0x12: case 0x13: case 0x14: case 0x1e: case 0x1f:
    case 0x21: case 0x24: case 0x25: case 0x27: case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c:
    case 0x2d: case 0x2e: case 0x2f: case 0x30: case 0x31: case 0x32: case 0x34: case 0x35: case 0x37:
    case 0x3b: case 0x3c: case 0x3d: case 0x3e: case 0x40: case 0x41: case 0x42: case 0x43: case 0x46:
    case 0x47: case 0x48: case 0x4a: case 0x4d: case 0x50: case 0x52:
        return SpawnGateOpen(ActorField<s32>(actor, 0x60), ActorField<s32>(actor, 0x64), ActorField<s32>(actor, 0x68),
                             0x37d, 0x383, kFlagExpr, kCounterExpr);
    default:
        return 1;
    }
}
RE_HOOK(0x004C1435, Actor_CheckSpawnCondition);

// 0x004C1717: sets game flag `flag` to `state` and adds `delta` / `delta2` to two counters. A 0 index skips
// that part.
void __cdecl Actor_ApplyFlags(s32 flag, s32 state, s32 counter, s32 delta, s32 counter2, s32 delta2)
{
    if (flag != 0) {
        CheckFlagRange(flag, "(Flag > 0) && (Flag <= MAX_GAME_FLAGS)", 0x3cc);
        if (state != 0 && state != 1) Assert_Fail("(State == 0) || (State == 1)", kFile, 0x3cd);
        g_GameFlags[flag] = (u8)state;
    }
    if (counter != 0) {
        CheckCounterRange(counter, "(Counter > 0) && (Counter <= MAX_GAME_COUNTERS)", 0x3d3);
        g_GameCounters[counter] += delta;
    }
    if (counter2 != 0) {
        CheckCounterRange(counter2, "(Counter2 > 0) && (Counter2 <= MAX_GAME_COUNTERS)", 0x3d9);
        g_GameCounters[counter2] += delta2;
    }
}
RE_HOOK(0x004C1717, Actor_ApplyFlags);

// One outcome block of an actor: bump a counter and set a flag.
struct ActorOutcome {
    s32 modCounter;  // counter index (0 = none)
    s32 modDelta;
    s32 setFlag;     // flag index (0 = none)
    s32 setFlagTo;   // 0 or 1
};

// 0x004C17FD: applies the outcome of an actor that was killed (success == 1) or that expired.
// Verified against the disassembly (the 19 vs 13 conditional branches are the original's repeated
// compares of the same value; the compiler merges them).
// Type 0x18 (trigger) is gated by its own flag/counter; type 0x19 (generator) just applies.
void __cdecl Actor_ApplyEventResult(void* actor, u8 success)
{
    ActorOutcome* outcomes;
    if (ActorType_Of(actor) == ACTOR_TRIGGER) {
        outcomes = &ActorField<ActorOutcome>(actor, 0x38);
        s32 flag = ActorField<s32>(actor, 0x28);
        if (flag != 0) {
            CheckFlagRange(flag, "p->ValidateFlag > 0 && p->ValidateFlag <= MAX_GAME_FLAGS", 0x409);
            if (g_GameFlags[flag] == 0) return;
        }
        s32 counter = ActorField<s32>(actor, 0x2c);
        if (counter != 0) {
            CheckCounterRange(counter, "p->ValidateCounter > 0 && p->ValidateCounter <= MAX_GAME_COUNTERS", 0x410);
            if (g_GameCounters[counter] < ActorField<s32>(actor, 0x30)) return;
        }
    } else if (ActorType_Of(actor) == ACTOR_OBJ_GENERATOR) {
        outcomes = &ActorField<ActorOutcome>(actor, 0x48);
    } else {
        return;
    }
    ActorOutcome* o = (success == 1) ? &outcomes[0] : &outcomes[1];
    if (o->modCounter != 0) {
        CheckCounterRange(o->modCounter, "(param->ModCount > 0) && (param->ModCount <= MAX_GAME_COUNTERS)", 0x426);
        g_GameCounters[o->modCounter] += o->modDelta;
    }
    if (o->setFlag != 0) {
        CheckFlagRange(o->setFlag, "(param->SetFlag > 0) && (param->SetFlag <= MAX_GAME_FLAGS)", 0x42b);
        if (o->setFlagTo != 0 && o->setFlagTo != 1) Assert_Fail("(param->SetFlag_to == 0) || (param->SetFlag_to == 1)", kFile, 0x42c);
        g_GameFlags[o->setFlag] = (u8)o->setFlagTo;
    }
}
RE_HOOK(0x004C17FD, Actor_ApplyEventResult);
