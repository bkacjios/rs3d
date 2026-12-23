// Level actor spawning (original src/Objects/WorldObjects.c, 0x004C0100..0x004C19CF).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/missions.md (actor types) and docs/objects.md.
//
// A level file lists "actors": records whose first u16 is the actor type. Actor_Spawn picks the object
// handler for a type and creates the GameObj; the creation parameters are the actor record itself
// (GameObj handlers receive it as MSG_CREATE data). Actors can be tied to the mission script state:
// a game flag and a counter threshold gate their creation (Actor_CheckSpawnCondition), and when they
// die or survive they set a flag and/or add to counters (Actor_ApplyEventResult).
#include "Objects/Flyers.h"
#include "Objects/Ground.h"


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
typedef enum ActorType ActorType;

static inline u16 ActorType_Of(const void* a) { return *((const u16*)(a)); }
// Most actors that can be shot have this word after their ObjActor part.
typedef struct ShootableActor {
    ObjActor base;
    s32 removeWhenFar;  // +0x88
} ShootableActor;

// ---- Actor_LoadModels ---------------------------------------------------------------------------------------------

s32 __cdecl Craft_IsFlag(s32 craft);                          // src/main/main.c
void __cdecl Shadow_LoadMaterial(int type);                   // src/main/shadows.c
s32 __cdecl Model_Exists(char* name);                         // src/main/object.c
u16 __cdecl TexAnim_Load(char* materialName, char* resName);  // src/main/tex_anim.c
void __cdecl TexAnim_Play(u16 idx, f32 fps, u16 flags);       // src/main/tex_anim.c
void* __cdecl AnimSystem_Load(const char* name);
void __cdecl Shield_LoadPalette(void);                        // src/Objects/Shield.c
RE_FUNC(0x0059E470, int, __cdecl, Actor_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0046FA6C, void*, __cdecl, Actor_LoadPackage, (const char* path, const void* mask, u32 flags, u32 size));
RE_FUNC(0x0059E410, void*, __cdecl, Actor_memset, (void* dst, int value, u32 size));
#define g_ActorModelLoaded RE_ARRAY(0x0064C408, s8)   // 0x53 flags: the model of this actor type was loaded
#define g_TrooperAnim      RE_ARRAY(0x007041B0, u16)  // texture animations of the walking soldiers (0xffff = none)

// 0x004C0100: loads the model package of every actor type that the level uses (once per type), the animation sets
// of the walkers and the texture animations of the soldiers. Returns 1.
// The prefix / name pair (l3c, l38) is picked per type; a type that leaves the name alone uses the one of the previous
// actor (the original keeps it in a local that is only cleared once; only type 0x45 can reach that, and it asserts).
s32 __cdecl Actor_LoadModels(void)
{
    char path[0x28];
    const char* name = NULL;
    const void* tint = NULL;      // colour tint of the package (levels 6)
    Actor_memset((void*)RE_ADDR(0x007041C0), 1, 6);
    Actor_memset((void*)&g_ActorModelLoaded[0], 0, 0x53);
    Actor_memset((void*)&g_TrooperAnim[0], 0xff, 0x10);
    LevelActorTable* table = g_LevelActors;
    for (u32 n = 0; n < table->numActors; n++) {
        LevelActor* rec = table->actors[n];
        if (rec->unk_03 != 0 && 0)
            continue;             // constant false in the original
        const char* prefix = (const char*)RE_ADDR(0x0064C45C);
        bool whole = true;        // load the package as one block (the shield and the power up are not)
        tint = NULL;
        u32 type = rec->type;
        if (g_ActorModelLoaded[type] != 0)
            continue;
        g_ActorModelLoaded[type] = 1;
        if (type - 0xc > 0x44) {
            name = NULL;
        } else {
            switch (type) {
            case 0x0c: prefix = "imp_stuff/"; name = "tiefighter"; break;
            case 0x12: prefix = "imp_stuff/"; name = "tieinter"; break;
            case 0x13: Shadow_LoadMaterial(0xd); prefix = "imp_stuff/"; name = "tiebomber"; break;
            case 0x29: prefix = "imp_stuff/"; name = "tie_d"; break;
            case 0x0d: prefix = "imp_stuff/"; name = Craft_IsFlag(4) ? "gun_turretl" : "gun_turret"; break;
            case 0x0e: prefix = "imp_stuff/"; name = "prbdroid"; break;
            case 0x1e: prefix = "imp_stuff/"; name = Craft_IsFlag(4) ? "mis_turret" : "mis_turretl"; break;
            case 0x14: prefix = "gnrc_stuff/"; name = "destbuild"; break;
            case 0x2a: prefix = "gnrc_stuff/"; name = "radardish"; break;
            case 0x24: prefix = "imp_stuff/"; name = "shuttle"; break;
            case 0x25: prefix = "imp_stuff/"; name = "tankdroid"; break;
            case 0x2b: prefix = "reb_stuff/"; name = "r_transp"; break;
            case 0x2d: prefix = "imp_stuff/"; name = "cargo01"; break;
            case 0x3e: prefix = "imp_stuff/"; name = "assboat"; break;
            case 0x40: prefix = "imp_stuff/"; name = "wskimmer"; break;
            case 0x2e: prefix = "reb_stuff/"; name = "r_combat"; break;
            case 0x32:
                prefix = "gnrc_stuff/";
                name = ((ShieldActor*)rec)->modelH != 0 ? "shield_h" : "shield";
                whole = false;
                break;
            case 0x37:
                Actor_LoadPackage("imp_stuff/wrld_dvfx", NULL, 0, 0);
                prefix = "imp_stuff/";
                name = "wrld_dvstr";
                break;
            case 0x3b: prefix = "imp_stuff/"; name = "trooper"; break;
            case 0x50: prefix = "imp_stuff/"; name = "bsoldier"; break;
            case 0x3c: prefix = "reb_stuff/"; name = "r_pilot"; break;
            case 0x3d: prefix = "gnrc_stuff/"; name = "civilian"; break;
            case 0x41: prefix = "reb_stuff/"; name = "r_turret"; break;
            case 0x42: prefix = "imp_stuff/"; name = "tal_turret"; break;
            case 0x43: prefix = "gnrc_stuff/"; name = "cloudcar"; break;
            case 0x44:
                Actor_LoadPackage(Craft_IsFlag(3) ? "imp_stuff/lplatformlo" : "imp_stuff/lplatform", NULL, 1, 0x10000);
                continue;
            case 0x4a: prefix = "imp_stuff/"; name = "pwrgen"; break;
            case 0x4c: prefix = "gnrc_stuff/"; name = "powerup"; whole = false; break;
            case 0x4d: prefix = "imp_stuff/"; name = "raptor"; break;
            case 0x2c: prefix = "imp_stuff/"; name = "hvyshut"; break;
            case 0x48: prefix = "imp_stuff/"; name = "bosshut"; break;
            case 0x0f:
                prefix = "imp_stuff/";
                name = "atat";
                if (g_CurrentLevel == 6)
                    tint = (const void*)RE_ADDR(0x00600CC0);
                AnimSystem_Load("imp_stuff/atat_walk");
                AnimSystem_Load("imp_stuff/atat_die");
                break;
            case 0x1f:
                prefix = "imp_stuff/";
                name = Craft_IsFlag(1) ? "atst_hi" : "atst";
                if (g_CurrentLevel == 6)
                    tint = (const void*)RE_ADDR(0x00600CC0);
                AnimSystem_Load("imp_stuff/atst_walk");
                AnimSystem_Load("imp_stuff/atst_start");
                AnimSystem_Load("imp_stuff/atst_stop");
                break;
            case 0x47:
                prefix = "reb_stuff/";
                name = "atpt_i_hi";
                AnimSystem_Load("reb_stuff/atpt_walk");
                AnimSystem_Load("reb_stuff/atpt_start");
                AnimSystem_Load("reb_stuff/atpt_stop");
                break;
            case 0x28:
                prefix = "imp_stuff/";
                name = g_CurrentLevel == 4 ? "g5turret" : g_CurrentLevel == 0x11 ? "dsturret" : "megaturret";
                break;
            case 0x2f: case 0x30: case 0x31:
                g_ActorModelLoaded[0x2f] = g_ActorModelLoaded[0x30] = g_ActorModelLoaded[0x31] = 1;
                prefix = "imp_stuff/";
                name = "train";
                break;
            case 0x33: prefix = "imp_stuff/"; name = "train_pil"; break;
            case 0x34: case 0x35:
                g_ActorModelLoaded[0x34] = g_ActorModelLoaded[0x35] = 1;
                prefix = "reb_stuff/";
                name = "r_train";
                break;
            case 0x36: prefix = "reb_stuff/"; name = "r_tr_pil"; break;
            case 0x45:                                      // (an assert that always fires; the name is the stale one)
                Assert_Fail("0", kFile, 0xf9);
                break;
            case 0x27: {                                    // wingmen: the craft depends on the actor, loaded every time
                g_ActorModelLoaded[0x27] = 0;
                s32 craft = 2;
                name = "wmxwng";
                switch ((u32)(((WingmanActor*)rec)->kind - 1)) {
                case 0: name = "wmywng"; craft = 3; break;
                case 1: name = "wmawng"; craft = 0; break;
                case 2: name = "wmvwng"; craft = 1; break;
                case 3: name = "wmspdr"; craft = 4; break;
                case 4: name = "wmfalc"; craft = 5; break;
                case 5: name = "tie"; craft = 7; break;
                case 6: name = "t16"; craft = 6; break;
                default: break;
                }
                if (!(Model_Exists((char*)name) & 0xff)) {
                    Actor_sprintf(path, "pl_crafts/%s", name);
                    Actor_LoadPackage(path, NULL, 1, 0);
                }
                Shadow_LoadMaterial(craft);
                continue;
            }
            default:
                name = NULL;
                break;
            }
        }
        if (name != NULL) {
            Actor_sprintf(path, "%s%s", prefix, name);
            Actor_LoadPackage(path, tint, whole ? 1 : 0, 0);
        }
    }
    switch (g_CurrentLevel) {
    case 5: case 6: case 9: case 0xb: case 0xd: case 0xe:
        Actor_LoadPackage("gnrc_stuff/lamps", tint, 1, 0x10000);
        break;
    default: break;
    }
    if (g_ActorModelLoaded[0x32] != 0 || g_CurrentLevel == 0xf)
        Shield_LoadPalette();
    if (g_ActorModelLoaded[0x3b] != 0) {
        Actor_sprintf(path, "%strp_anm_run", "imp_stuff/");
        g_TrooperAnim[0] = TexAnim_Load("st_run", path);
        Actor_sprintf(path, "%strp_anm_sht", "imp_stuff/");
        g_TrooperAnim[1] = TexAnim_Load("st_sht", path);
        TexAnim_Play(g_TrooperAnim[0], 12.0f, 0);
        TexAnim_Play(g_TrooperAnim[1], 12.0f, 0);
    }
    if (g_ActorModelLoaded[0x3c] != 0) {
        Actor_sprintf(path, "%sr_pilot_anm", "reb_stuff/");
        g_TrooperAnim[2] = TexAnim_Load("rp_run", path);
        TexAnim_Play(g_TrooperAnim[2], 12.0f, 0);
    }
    if (g_ActorModelLoaded[0x3d] != 0) {
        Actor_sprintf(path, "%sciv_anm_run", "gnrc_stuff/");
        g_TrooperAnim[4] = TexAnim_Load("civ_run", path);
        TexAnim_Play(g_TrooperAnim[4], 12.0f, 0);
    }
    if (g_ActorModelLoaded[0x50] != 0) {
        Actor_sprintf(path, "%sblk_anm_run", "imp_stuff/");
        g_TrooperAnim[6] = TexAnim_Load("ibu_run", path);
        TexAnim_Play(g_TrooperAnim[6], 12.0f, 0);
    }
    return 1;
}
RE_HOOK(0x004C0100, Actor_LoadModels);

// 0x004C0CB6: creates the GameObj of an actor and sends it one UPDATE of 1/30 s.
u16 __cdecl Actor_Spawn(void* actor)
{
    const s8 prioBig = 'U', prioMid = 'Z', prioHeavy = 'P', prioLow = 'd', prioStatic = '(';
    u16 list;
    switch (ActorType_Of(actor)) {
    case ACTOR_TIE_FIGHTER: case ACTOR_TIE_INTERCEPTOR: case ACTOR_TIE_BOMBER: case 0x29: case 0x43:
        list = Obj_Create((void*)Tie_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTOR_GUN_TURRET: case ACTOR_MISSILE_TURRET: case 0x28: case 0x41: case 0x42:
        list = Obj_Create((void*)Turret_Handler, actor, OBJF_EXT_MEM, prioHeavy); break;
    case ACTOR_PROBE_DROID: list = Obj_Create((void*)ProbeDroid_Handler, actor, OBJF_NO_MEM, prioBig); break;
    case ACTOR_ATAT:        list = Obj_Create((void*)Atat_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTOR_SOUND_BOX:   list = Obj_Create((void*)SoundBox_Handler, actor, OBJF_SMALL_MEM, prioLow); break;
    default:                list = Obj_Create((void*)WorldActor_Handler, actor, OBJF_SMALL_MEM, prioStatic); break;
    case ACTOR_DESTROYABLE:
        // object flags: bit 0 plus a priority-like field (3 - difficulty at the actor's side) in the upper bits
        list = Obj_Create((void*)Destroyable_Handler, actor,
                          (u16)(((3 - (s16)((DestroyableActor*)actor)->side) * 0x40) | OBJF_SMALL_MEM), prioStatic);
        break;
    case ACTOR_OBJ_GENERATOR: list = Obj_Create((void*)ObjGen_Handler, actor, OBJF_SMALL_MEM, prioLow); break;
    case ACTOR_ATST:        list = Obj_Create((void*)Atst_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTOR_YACHT:       list = Obj_Create((void*)Yacht_Handler, actor, OBJF_NO_MEM, prioBig); break;
    case ACTOR_SHUTTLE: case ACTOR_SHUTTLE_B: case 0x48: case 0x4d:
        list = Obj_Create((void*)Shuttle_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTOR_TANK_DROID:  list = Obj_Create((void*)TankDroid_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTOR_WINGMAN:     list = Obj_Create((void*)Wingman_Handler, actor, OBJF_EXT_MEM, prioMid); break;
    case ACTOR_RADAR_DISH:  list = Obj_Create((void*)RadarDish_Handler, actor, OBJF_EXT_MEM, prioMid); break;
    case ACTOR_CONVOY_A: case ACTOR_CONVOY_B: case ACTOR_CONVOY_C:
        list = Obj_Create((void*)Convoy_Handler, actor, OBJF_EXT_MEM, prioMid); break;
    case 0x2f: case 0x30: case 0x31: case 0x34: case 0x35:
        list = Obj_Create((void*)Train_Handler, actor, OBJF_EXT_MEM, prioLow); break;
    case ACTOR_SHIELD:      list = Obj_Create((void*)Shield_Handler, actor, OBJF_NO_MEM, prioLow); break;
    case 0x33: case 0x36: case 0x44: case 0x4b: case 0x4f:
        list = Obj_Create((void*)NonDestructible_Handler, actor, OBJF_SMALL_MEM, prioStatic); break;
    case ACTOR_DEVASTATOR:  list = Obj_Create((void*)Devastator_Handler, actor, OBJF_NO_MEM, prioBig); break;
    case ACTOR_TROOPER_A: case ACTOR_TROOPER_B: case ACTOR_TROOPER_C: case ACTOR_TROOPER_D:
        list = Obj_Create((void*)Trooper_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTOR_ATTACK_CRAFT_A: list = Obj_Create((void*)AttackCraft_Handler, actor, OBJF_NO_MEM, prioBig); break;
    case ACTOR_ATTACK_CRAFT_B: list = Obj_Create((void*)AttackCraft_Handler, actor, OBJF_NO_MEM, prioMid); break;
    case ACTOR_VEHICLE:     list = Obj_Create((void*)Vehicle_Handler, actor, OBJF_EXT_MEM, prioStatic); break;
    case ACTOR_ATPT:        list = Obj_Create((void*)Atpt_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTOR_POWER_GENERATOR: list = Obj_Create((void*)PowerGen_Handler, actor, OBJF_NO_MEM, prioLow); break;
    case ACTOR_TECH_ITEM:   list = Obj_Create((void*)TechItem_Handler, actor, OBJF_SMALL_MEM, prioLow); break;
    }
    f32 dt = 1.0f / 30.0f;  // 0x3d088889: the first UPDATE the new object gets
    if (list != 0xffff) {
        ((LevelActor*)actor)->objId = list;
        msg_SendToList(list, MSG_UPDATE, &dt);
    }
    return list;
}
RE_HOOK(0x004C0CB6, Actor_Spawn);

#if defined(RE_ENHANCEMENTS) && defined(RE_MODERN_RENDERER)
// Far view (world/l3d.c): 1 for the actors Actor_Spawn makes into scenery that stands still and does nothing of itself
// (WorldActor_Handler, Destroyable_Handler, NonDestructible_Handler): beyond the spawn range they are only drawn.
s32 Actor_IsScenery(void* actor)
{
    switch (ActorType_Of(actor)) {
    case ACTOR_DESTROYABLE:
    case 0x33: case 0x36: case 0x44: case 0x4b: case 0x4f:
        return 1;
    case ACTOR_TIE_FIGHTER: case ACTOR_TIE_INTERCEPTOR: case ACTOR_TIE_BOMBER: case 0x29: case 0x43:
    case ACTOR_GUN_TURRET: case ACTOR_MISSILE_TURRET: case 0x28: case 0x41: case 0x42:
    case ACTOR_PROBE_DROID: case ACTOR_ATAT: case ACTOR_SOUND_BOX: case ACTOR_OBJ_GENERATOR: case ACTOR_ATST:
    case ACTOR_YACHT: case ACTOR_SHUTTLE: case ACTOR_SHUTTLE_B: case 0x48: case 0x4d: case ACTOR_TANK_DROID:
    case ACTOR_WINGMAN: case ACTOR_RADAR_DISH: case ACTOR_CONVOY_A: case ACTOR_CONVOY_B: case ACTOR_CONVOY_C:
    case 0x2f: case 0x30: case 0x31: case 0x34: case 0x35: case ACTOR_SHIELD: case ACTOR_DEVASTATOR:
    case ACTOR_TROOPER_A: case ACTOR_TROOPER_B: case ACTOR_TROOPER_C: case ACTOR_TROOPER_D:
    case ACTOR_ATTACK_CRAFT_A: case ACTOR_ATTACK_CRAFT_B: case ACTOR_VEHICLE: case ACTOR_ATPT:
    case ACTOR_POWER_GENERATOR: case ACTOR_TECH_ITEM:
        return 0;
    default:
        return 1;   // WorldActor_Handler
    }
}
#endif

// 0x004C1145: same for the few types that can be created through Obj_CreateAlt (flags 0x22). `holder`
// points to a struct whose +0xC is the actor record. Returns the object id (0xffff = not created).
u32 __cdecl Actor_SpawnAlt(void* holder)
{
    void* actor = ((SpawnAltParams*)holder)->clone;
    u16 list = 0xffff;
    switch (ActorType_Of(actor)) {
    case ACTOR_TIE_FIGHTER: case ACTOR_TIE_INTERCEPTOR: case ACTOR_TIE_BOMBER: case 0x29: case 0x43:
        list = Obj_CreateAlt((void*)Tie_Handler, holder, OBJF_EXT_MEM | OBJF_CLONE, 'U'); break;
    case ACTOR_ATST:  list = Obj_CreateAlt((void*)Atst_Handler, holder, OBJF_EXT_MEM | OBJF_CLONE, 'U'); break;
    case ACTOR_YACHT: list = Obj_CreateAlt((void*)Yacht_Handler, holder, OBJF_EXT_MEM | OBJF_CLONE, 'U'); break;
    case ACTOR_SHUTTLE: case ACTOR_SHUTTLE_B: case 0x48: case 0x4d:
        list = Obj_CreateAlt((void*)Shuttle_Handler, holder, OBJF_EXT_MEM | OBJF_CLONE, 'U'); break;
    case ACTOR_TROOPER_A: case ACTOR_TROOPER_B: case ACTOR_TROOPER_C: case ACTOR_TROOPER_D:
        list = Obj_CreateAlt((void*)Trooper_Handler, holder, OBJF_EXT_MEM | OBJF_CLONE, 'U'); break;
    default: break;
    }
    f32 dt = 1.0f / 30.0f;
    if (list != 0xffff) {
        ((LevelActor*)actor)->objId = list;
        msg_SendToList(list, MSG_UPDATE, &dt);
    }
    return list;
}
RE_HOOK(0x004C1145, Actor_SpawnAlt);

// 0x004C12C3: number of outcome blocks of the actor (1 or 2): 2 unless the actor's second block is unused.
// Returns 0 for unknown types.
s32 __cdecl Actor_GetStageCount(void* actor)
{
    if (0) return 0;        // constant false in the original
    switch (ActorType_Of(actor)) {
    case 0x00: case 0x52: case 0x14: case 0x18: case 0x4c:
        return 1;
    case 0x19: return 2 - (((ObjGenActor*)actor)->stageFlag != 0);
    case 0x32: case 0x33: case 0x36: case 0x44: case 0x4b: case 0x4f:
        return 2 - (((ShieldActor*)actor)->removeWhenFar != 0);
    case 0x0c: case 0x0d: case 0x0e: case 0x0f: case 0x12: case 0x13: case 0x1e: case 0x1f: case 0x21:
    case 0x24: case 0x25: case 0x27: case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c: case 0x2d:
    case 0x2e: case 0x2f: case 0x30: case 0x31: case 0x34: case 0x35: case 0x37: case 0x3b: case 0x3c:
    case 0x3d: case 0x3e: case 0x40: case 0x41: case 0x42: case 0x43: case 0x46: case 0x47: case 0x48:
    case 0x4a: case 0x4d: case 0x50:
        return 2 - (((ShootableActor*)actor)->removeWhenFar != 0);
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
        return SpawnGateOpen(((ObjGenActor*)actor)->flag, ((ObjGenActor*)actor)->counter, ((ObjGenActor*)actor)->counterMin,
                             0x3a6, 0x3ac, kFlagExpr, kCounterExpr);
    case 0x33: case 0x36: case 0x44: case 0x4b: case 0x4c: case 0x4f:
        return SpawnGateOpen(((ObjActor*)actor)->removeFlag, ((ObjActor*)actor)->removeCounter, ((ObjActor*)actor)->removeLimit,
                             0x394, 0x39a, kFlagExpr, kCounterExpr);
    case 0x0c: case 0x0d: case 0x0e: case 0x0f: case 0x12: case 0x13: case 0x14: case 0x1e: case 0x1f:
    case 0x21: case 0x24: case 0x25: case 0x27: case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c:
    case 0x2d: case 0x2e: case 0x2f: case 0x30: case 0x31: case 0x32: case 0x34: case 0x35: case 0x37:
    case 0x3b: case 0x3c: case 0x3d: case 0x3e: case 0x40: case 0x41: case 0x42: case 0x43: case 0x46:
    case 0x47: case 0x48: case 0x4a: case 0x4d: case 0x50: case 0x52:
        return SpawnGateOpen(((ObjActor*)actor)->removeFlag, ((ObjActor*)actor)->removeCounter, ((ObjActor*)actor)->removeLimit,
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

// 0x004C17FD: applies the outcome of an actor that was killed (success == 1) or that expired.
// Verified against the disassembly (the 19 vs 13 conditional branches are the original's repeated
// compares of the same value; the compiler merges them).
// Type 0x18 (trigger) is gated by its own flag/counter; type 0x19 (generator) just applies.
void __cdecl Actor_ApplyEventResult(void* actor, u8 success)
{
    ActorOutcome* outcomes;
    if (ActorType_Of(actor) == ACTOR_TRIGGER) {
        TriggerActor* t = actor;
        outcomes = t->outcomes;
        s32 flag = t->flag;
        if (flag != 0) {
            CheckFlagRange(flag, "p->ValidateFlag > 0 && p->ValidateFlag <= MAX_GAME_FLAGS", 0x409);
            if (g_GameFlags[flag] == 0) return;
        }
        s32 counter = t->counter;
        if (counter != 0) {
            CheckCounterRange(counter, "p->ValidateCounter > 0 && p->ValidateCounter <= MAX_GAME_COUNTERS", 0x410);
            if (g_GameCounters[counter] < t->counterMin) return;
        }
    } else if (ActorType_Of(actor) == ACTOR_OBJ_GENERATOR) {
        outcomes = ((ObjGenActor*)actor)->outcomes;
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

// 0x004C0CAF: constant true (AL = 1)
u8 __cdecl Actor_ReturnTrue() { return 1; }
RE_HOOK(0x004C0CAF, Actor_ReturnTrue);
