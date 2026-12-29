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
#include "Objects/Walkers.h"
#include "craft/tie_variants.h"
#include "frontend/cheats.h"
#include "main/game.h"
#include "main/game_flags.h"
#include "main/object_lists.h"


static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldObjects.c";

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
void* __cdecl AnimSystem_Load(const char* Name);
void __cdecl Shield_LoadPalette(void);                        // src/Objects/Shield.c
RE_FUNC(0x0059E470, int, __cdecl, Actor_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0046FA6C, void*, __cdecl, Actor_LoadPackage, (const char* path, const void* mask, u32 flags, u32 size));
RE_FUNC(0x0059E410, void*, __cdecl, Actor_memset, (void* dst, int value, u32 size));
#define g_ActorModelLoaded RE_ARRAY(0x0064C408, s8)   // 0x53 flags: the model of this actor type was loaded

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
    Actor_memset((void*)&g_TrooperAnimIds[0], 0xff, 0x10);
    LevelActorTable* table = g_LevelActors;
    for (u32 n = 0; n < table->numActors; n++) {
        LevelActor* rec = table->actors[n];
        if (rec->unk_03 != 0 && 0)
            continue;             // constant false in the original
        const char* prefix = (const char*)RE_ADDR(0x0064C45C);
        bool whole = true;        // load the package as one block (the shield and the power up are not)
        tint = NULL;
        u32 type = rec->BaseType;
        if (g_ActorModelLoaded[type] != 0)
            continue;
        g_ActorModelLoaded[type] = 1;
        if (type - 0xc > 0x44) {
            name = NULL;
        } else {
            switch (type) {
            case ACTORTYPE_TIE_FIGHTER: prefix = "imp_stuff/"; name = "tiefighter"; break;
            case ACTORTYPE_TIE_INTERCEPTOR: prefix = "imp_stuff/"; name = "tieinter"; break;
            case ACTORTYPE_TIE_BOMBER: Shadow_LoadMaterial(SHADOW_TIE_BOMBER); prefix = "imp_stuff/"; name = "tiebomber"; break;
            case ACTORTYPE_TIE_D: prefix = "imp_stuff/"; name = "tie_d"; break;
            case ACTORTYPE_GUN_TURRET: prefix = "imp_stuff/"; name = Craft_IsFlag(CRAFT_SPEEDER) ? "gun_turretl" : "gun_turret"; break;
            case ACTORTYPE_PROBE_DROID: prefix = "imp_stuff/"; name = "prbdroid"; break;
            case ACTORTYPE_MISSILE_TURRET: prefix = "imp_stuff/"; name = Craft_IsFlag(CRAFT_SPEEDER) ? "mis_turret" : "mis_turretl"; break;
            case ACTORTYPE_DESTROYABLE: prefix = "gnrc_stuff/"; name = "destbuild"; break;
            case ACTORTYPE_RADAR_DISH: prefix = "gnrc_stuff/"; name = "radardish"; break;
            case ACTORTYPE_SHUTTLE: prefix = "imp_stuff/"; name = "shuttle"; break;
            case ACTORTYPE_TANK_DROID: prefix = "imp_stuff/"; name = "tankdroid"; break;
            case ACTORTYPE_REBEL_TRANSPORT: prefix = "reb_stuff/"; name = "r_transp"; break;
            case ACTORTYPE_CARGO: prefix = "imp_stuff/"; name = "cargo01"; break;
            case ACTORTYPE_ASSAULT_BOAT: prefix = "imp_stuff/"; name = "assboat"; break;
            case ACTORTYPE_SKIMMER: prefix = "imp_stuff/"; name = "wskimmer"; break;
            case ACTORTYPE_REBEL_COMBAT: prefix = "reb_stuff/"; name = "r_combat"; break;
            case ACTORTYPE_SHIELD:
                prefix = "gnrc_stuff/";
                name = ((ShieldActor*)rec)->modelH != 0 ? "shield_h" : "shield";
                whole = false;
                break;
            case ACTORTYPE_DEVASTATOR:
                Actor_LoadPackage("imp_stuff/wrld_dvfx", NULL, 0, 0);
                prefix = "imp_stuff/";
                name = "wrld_dvstr";
                break;
            case ACTORTYPE_STORMTROOPER: prefix = "imp_stuff/"; name = "trooper"; break;
            case ACTORTYPE_BLACK_TROOPER: prefix = "imp_stuff/"; name = "bsoldier"; break;
            case ACTORTYPE_REBEL_PILOT: prefix = "reb_stuff/"; name = "r_pilot"; break;
            case ACTORTYPE_CIVILIAN: prefix = "gnrc_stuff/"; name = "civilian"; break;
            case ACTORTYPE_REBEL_TURRET: prefix = "reb_stuff/"; name = "r_turret"; break;
            case ACTORTYPE_TWIN_TURRET: prefix = "imp_stuff/"; name = "tal_turret"; break;
            case ACTORTYPE_CLOUD_CAR: prefix = "gnrc_stuff/"; name = "cloudcar"; break;
            case ACTORTYPE_LANDING_PLATFORM:
                Actor_LoadPackage(Craft_IsFlag(CRAFT_VWING) ? "imp_stuff/lplatformlo" : "imp_stuff/lplatform", NULL, 1, HALOBJ_NOFOG);
                continue;
            case ACTORTYPE_POWER_GENERATOR: prefix = "imp_stuff/"; name = "pwrgen"; break;
            case ACTORTYPE_TECH_ITEM: prefix = "gnrc_stuff/"; name = "powerup"; whole = false; break;
            case ACTORTYPE_RAPTOR: prefix = "imp_stuff/"; name = "raptor"; break;
            case ACTORTYPE_HEAVY_SHUTTLE: prefix = "imp_stuff/"; name = "hvyshut"; break;
            case ACTORTYPE_BOSS_SHUTTLE: prefix = "imp_stuff/"; name = "bosshut"; break;
            case ACTORTYPE_ATAT:
                prefix = "imp_stuff/";
                name = "atat";
                if (g_CurrentLevelId == LEVEL_CONSTRUCTION_YARDS)
                    tint = (const void*)RE_ADDR(0x00600CC0);
                AnimSystem_Load("imp_stuff/atat_walk");
                AnimSystem_Load("imp_stuff/atat_die");
                break;
            case ACTORTYPE_ATST:
                prefix = "imp_stuff/";
                name = Craft_IsFlag(CRAFT_YWING) ? "atst_hi" : "atst";
                if (g_CurrentLevelId == LEVEL_CONSTRUCTION_YARDS)
                    tint = (const void*)RE_ADDR(0x00600CC0);
                AnimSystem_Load("imp_stuff/atst_walk");
                AnimSystem_Load("imp_stuff/atst_start");
                AnimSystem_Load("imp_stuff/atst_stop");
                break;
            case ACTORTYPE_ATPT:
                prefix = "reb_stuff/";
                name = "atpt_i_hi";
                AnimSystem_Load("reb_stuff/atpt_walk");
                AnimSystem_Load("reb_stuff/atpt_start");
                AnimSystem_Load("reb_stuff/atpt_stop");
                break;
            case ACTORTYPE_MEGA_TURRET:
                prefix = "imp_stuff/";
                name = g_CurrentLevelId == LEVEL_GERRARD_V ? "g5turret" : g_CurrentLevelId == LEVEL_BONUS_2 ? "dsturret" : "megaturret";
                break;
            case ACTORTYPE_TRAIN_ENGINE: case ACTORTYPE_TRAIN_DEFENSE: case ACTORTYPE_TRAIN_CONTAINER:
                g_ActorModelLoaded[ACTORTYPE_TRAIN_ENGINE] = g_ActorModelLoaded[ACTORTYPE_TRAIN_DEFENSE] = g_ActorModelLoaded[ACTORTYPE_TRAIN_CONTAINER] = 1;
                prefix = "imp_stuff/";
                name = "train";
                break;
            case ACTORTYPE_TRAIN_PILLAR: prefix = "imp_stuff/"; name = "train_pil"; break;
            case ACTORTYPE_REBEL_TRAIN_ENGINE: case ACTORTYPE_REBEL_TRAIN_CARGO:
                g_ActorModelLoaded[ACTORTYPE_REBEL_TRAIN_ENGINE] = g_ActorModelLoaded[ACTORTYPE_REBEL_TRAIN_CARGO] = 1;
                prefix = "reb_stuff/";
                name = "r_train";
                break;
            case ACTORTYPE_REBEL_TRAIN_PILLAR: prefix = "reb_stuff/"; name = "r_tr_pil"; break;
            case 0x45:                                      // (an assert that always fires; the name is the stale one)
                Assert_Fail("0", kFile, 0xf9);
                break;
            case ACTORTYPE_WINGMAN: {                                    // wingmen: the craft depends on the actor, loaded every time
                g_ActorModelLoaded[ACTORTYPE_WINGMAN] = 0;
                s32 craft = SHADOW_X_WING;
                name = "wmxwng";
                switch ((u32)(((WingmanActor*)rec)->kind - 1)) {
                case WINGMAN_Y - 1: name = "wmywng"; craft = SHADOW_Y_WING; break;
                case WINGMAN_A - 1: name = "wmawng"; craft = SHADOW_A_WING; break;
                case WINGMAN_V - 1: name = "wmvwng"; craft = SHADOW_V_WING; break;
                case WINGMAN_SPEEDER - 1: name = "wmspdr"; craft = SHADOW_SPEEDER; break;
                case WINGMAN_FALCON - 1: name = "wmfalc"; craft = SHADOW_FALCON; break;
                case WINGMAN_TIE - 1: name = "tie"; craft = SHADOW_TIE; break;
                case WINGMAN_T16 - 1: name = "t16"; craft = SHADOW_T16; break;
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
    switch (g_CurrentLevelId) {
    case LEVEL_JADE_MOON: case LEVEL_CONSTRUCTION_YARDS: case LEVEL_KESSEL_2: case LEVEL_FEST: case LEVEL_SULLUST:
    case LEVEL_MOFF_SEERDON:
        Actor_LoadPackage("gnrc_stuff/lamps", tint, 1, HALOBJ_NOFOG);
        break;
    default: break;
    }
    if (g_ActorModelLoaded[ACTORTYPE_SHIELD] != 0 || g_CurrentLevelId == LEVEL_CALAMARI)
        Shield_LoadPalette();
    if (g_ActorModelLoaded[ACTORTYPE_STORMTROOPER] != 0) {
        Actor_sprintf(path, "%strp_anm_run", "imp_stuff/");
        g_TrooperAnimIds[0] = TexAnim_Load("st_run", path);
        Actor_sprintf(path, "%strp_anm_sht", "imp_stuff/");
        g_TrooperAnimIds[1] = TexAnim_Load("st_sht", path);
        TexAnim_Play(g_TrooperAnimIds[0], 12.0f, 0);
        TexAnim_Play(g_TrooperAnimIds[1], 12.0f, 0);
    }
    if (g_ActorModelLoaded[ACTORTYPE_REBEL_PILOT] != 0) {
        Actor_sprintf(path, "%sr_pilot_anm", "reb_stuff/");
        g_TrooperAnimIds[2] = TexAnim_Load("rp_run", path);
        TexAnim_Play(g_TrooperAnimIds[2], 12.0f, 0);
    }
    if (g_ActorModelLoaded[ACTORTYPE_CIVILIAN] != 0) {
        Actor_sprintf(path, "%sciv_anm_run", "gnrc_stuff/");
        g_TrooperAnimIds[4] = TexAnim_Load("civ_run", path);
        TexAnim_Play(g_TrooperAnimIds[4], 12.0f, 0);
    }
    if (g_ActorModelLoaded[ACTORTYPE_BLACK_TROOPER] != 0) {
        Actor_sprintf(path, "%sblk_anm_run", "imp_stuff/");
        g_TrooperAnimIds[6] = TexAnim_Load("ibu_run", path);
        TexAnim_Play(g_TrooperAnimIds[6], 12.0f, 0);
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
    case ACTORTYPE_TIE_FIGHTER: case ACTORTYPE_TIE_INTERCEPTOR: case ACTORTYPE_TIE_BOMBER: case ACTORTYPE_TIE_D:
    case ACTORTYPE_CLOUD_CAR:
        list = Obj_Create((void*)Tie_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTORTYPE_GUN_TURRET: case ACTORTYPE_MISSILE_TURRET: case ACTORTYPE_MEGA_TURRET: case ACTORTYPE_REBEL_TURRET:
    case ACTORTYPE_TWIN_TURRET:
        list = Obj_Create((void*)Turret_Handler, actor, OBJF_EXT_MEM, prioHeavy); break;
    case ACTORTYPE_PROBE_DROID: list = Obj_Create((void*)ProbeDroid_Handler, actor, OBJF_NO_MEM, prioBig); break;
    case ACTORTYPE_ATAT:        list = Obj_Create((void*)Atat_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case L3DP_TYPE_MUSIC_Switch:   list = Obj_Create((void*)SoundBox_Handler, actor, OBJF_SMALL_MEM, prioLow); break;
    default:                list = Obj_Create((void*)WorldActor_Handler, actor, OBJF_SMALL_MEM, prioStatic); break;
    case ACTORTYPE_DESTROYABLE:
        // object flags: bit 0 plus a priority-like field (3 - difficulty at the actor's side) in the upper bits
        list = Obj_Create((void*)Destroyable_Handler, actor,
                          (u16)(((3 - (s16)((DestroyableActor*)actor)->side) * 0x40) | OBJF_SMALL_MEM), prioStatic);
        break;
    case ACTORTYPE_OBJ_GENERATOR: list = Obj_Create((void*)ObjGen_Handler, actor, OBJF_SMALL_MEM, prioLow); break;
    case ACTORTYPE_ATST:        list = Obj_Create((void*)Atst_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTORTYPE_YACHT:       list = Obj_Create((void*)Yacht_Handler, actor, OBJF_NO_MEM, prioBig); break;
    case ACTORTYPE_SHUTTLE: case ACTORTYPE_HEAVY_SHUTTLE: case ACTORTYPE_BOSS_SHUTTLE: case ACTORTYPE_RAPTOR:
        list = Obj_Create((void*)Shuttle_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTORTYPE_TANK_DROID:  list = Obj_Create((void*)TankDroid_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTORTYPE_WINGMAN:     list = Obj_Create((void*)Wingman_Handler, actor, OBJF_EXT_MEM, prioMid); break;
    case ACTORTYPE_RADAR_DISH:  list = Obj_Create((void*)RadarDish_Handler, actor, OBJF_EXT_MEM, prioMid); break;
    case ACTORTYPE_REBEL_TRANSPORT: case ACTORTYPE_CARGO: case ACTORTYPE_REBEL_COMBAT:
        list = Obj_Create((void*)Convoy_Handler, actor, OBJF_EXT_MEM, prioMid); break;
    case ACTORTYPE_TRAIN_ENGINE: case ACTORTYPE_TRAIN_DEFENSE: case ACTORTYPE_TRAIN_CONTAINER:
    case ACTORTYPE_REBEL_TRAIN_ENGINE: case ACTORTYPE_REBEL_TRAIN_CARGO:
        list = Obj_Create((void*)Train_Handler, actor, OBJF_EXT_MEM, prioLow); break;
    case ACTORTYPE_SHIELD:      list = Obj_Create((void*)Shield_Handler, actor, OBJF_NO_MEM, prioLow); break;
    case ACTORTYPE_TRAIN_PILLAR: case ACTORTYPE_REBEL_TRAIN_PILLAR: case ACTORTYPE_LANDING_PLATFORM:
    case ACTORTYPE_NON_DESTRUCTIBLE: case ACTORTYPE_TORPEDO_TARGET:
        list = Obj_Create((void*)NonDestructible_Handler, actor, OBJF_SMALL_MEM, prioStatic); break;
    case ACTORTYPE_DEVASTATOR:  list = Obj_Create((void*)Devastator_Handler, actor, OBJF_NO_MEM, prioBig); break;
    case ACTORTYPE_STORMTROOPER: case ACTORTYPE_REBEL_PILOT: case ACTORTYPE_CIVILIAN: case ACTORTYPE_BLACK_TROOPER:
        list = Obj_Create((void*)Trooper_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTORTYPE_ASSAULT_BOAT: list = Obj_Create((void*)AttackCraft_Handler, actor, OBJF_NO_MEM, prioBig); break;
    case ACTORTYPE_SKIMMER: list = Obj_Create((void*)AttackCraft_Handler, actor, OBJF_NO_MEM, prioMid); break;
    case ACTORTYPE_VEHICLE:     list = Obj_Create((void*)Vehicle_Handler, actor, OBJF_EXT_MEM, prioStatic); break;
    case ACTORTYPE_ATPT:        list = Obj_Create((void*)Atpt_Handler, actor, OBJF_EXT_MEM, prioBig); break;
    case ACTORTYPE_POWER_GENERATOR: list = Obj_Create((void*)PowerGen_Handler, actor, OBJF_NO_MEM, prioLow); break;
    case ACTORTYPE_TECH_ITEM:   list = Obj_Create((void*)TechItem_Handler, actor, OBJF_SMALL_MEM, prioLow); break;
    }
    f32 dt = 1.0f / 30.0f;  // 0x3d088889: the first UPDATE the new object gets
    if (list != NODE_NIL) {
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
    case ACTORTYPE_DESTROYABLE:
    case ACTORTYPE_TRAIN_PILLAR: case ACTORTYPE_REBEL_TRAIN_PILLAR: case ACTORTYPE_LANDING_PLATFORM:
    case ACTORTYPE_NON_DESTRUCTIBLE: case ACTORTYPE_TORPEDO_TARGET:
        return 1;
    case ACTORTYPE_TIE_FIGHTER: case ACTORTYPE_TIE_INTERCEPTOR: case ACTORTYPE_TIE_BOMBER: case ACTORTYPE_TIE_D:
    case ACTORTYPE_CLOUD_CAR:
    case ACTORTYPE_GUN_TURRET: case ACTORTYPE_MISSILE_TURRET: case ACTORTYPE_MEGA_TURRET: case ACTORTYPE_REBEL_TURRET:
    case ACTORTYPE_TWIN_TURRET:
    case ACTORTYPE_PROBE_DROID: case ACTORTYPE_ATAT: case L3DP_TYPE_MUSIC_Switch: case ACTORTYPE_OBJ_GENERATOR:
    case ACTORTYPE_ATST:
    case ACTORTYPE_YACHT: case ACTORTYPE_SHUTTLE: case ACTORTYPE_HEAVY_SHUTTLE: case ACTORTYPE_BOSS_SHUTTLE:
    case ACTORTYPE_RAPTOR: case ACTORTYPE_TANK_DROID:
    case ACTORTYPE_WINGMAN: case ACTORTYPE_RADAR_DISH: case ACTORTYPE_REBEL_TRANSPORT: case ACTORTYPE_CARGO:
    case ACTORTYPE_REBEL_COMBAT:
    case ACTORTYPE_TRAIN_ENGINE: case ACTORTYPE_TRAIN_DEFENSE: case ACTORTYPE_TRAIN_CONTAINER:
    case ACTORTYPE_REBEL_TRAIN_ENGINE: case ACTORTYPE_REBEL_TRAIN_CARGO: case ACTORTYPE_SHIELD:
    case ACTORTYPE_DEVASTATOR:
    case ACTORTYPE_STORMTROOPER: case ACTORTYPE_REBEL_PILOT: case ACTORTYPE_CIVILIAN: case ACTORTYPE_BLACK_TROOPER:
    case ACTORTYPE_ASSAULT_BOAT: case ACTORTYPE_SKIMMER: case ACTORTYPE_VEHICLE: case ACTORTYPE_ATPT:
    case ACTORTYPE_POWER_GENERATOR: case ACTORTYPE_TECH_ITEM:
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
    void* actor = ((SpawnAltParams*)holder)->l3dCloneParam;
    u16 list = NODE_NIL;
    switch (ActorType_Of(actor)) {
    case ACTORTYPE_TIE_FIGHTER: case ACTORTYPE_TIE_INTERCEPTOR: case ACTORTYPE_TIE_BOMBER: case ACTORTYPE_TIE_D:
    case ACTORTYPE_CLOUD_CAR:
        list = Obj_CreateAlt((void*)Tie_Handler, holder, OBJF_EXT_MEM | OBJF_CLONE, 'U'); break;
    case ACTORTYPE_ATST:  list = Obj_CreateAlt((void*)Atst_Handler, holder, OBJF_EXT_MEM | OBJF_CLONE, 'U'); break;
    case ACTORTYPE_YACHT: list = Obj_CreateAlt((void*)Yacht_Handler, holder, OBJF_EXT_MEM | OBJF_CLONE, 'U'); break;
    case ACTORTYPE_SHUTTLE: case ACTORTYPE_HEAVY_SHUTTLE: case ACTORTYPE_BOSS_SHUTTLE: case ACTORTYPE_RAPTOR:
        list = Obj_CreateAlt((void*)Shuttle_Handler, holder, OBJF_EXT_MEM | OBJF_CLONE, 'U'); break;
    case ACTORTYPE_STORMTROOPER: case ACTORTYPE_REBEL_PILOT: case ACTORTYPE_CIVILIAN: case ACTORTYPE_BLACK_TROOPER:
        list = Obj_CreateAlt((void*)Trooper_Handler, holder, OBJF_EXT_MEM | OBJF_CLONE, 'U'); break;
    default: break;
    }
    f32 dt = 1.0f / 30.0f;
    if (list != NODE_NIL) {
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
    case ACTORTYPE_NONE: case ACTORTYPE_END: case ACTORTYPE_DESTROYABLE: case ACTORTYPE_TRIGGER: case ACTORTYPE_TECH_ITEM:
        return 1;
    case ACTORTYPE_OBJ_GENERATOR: return 2 - (((ObjGenActor*)actor)->stageFlag != 0);
    case ACTORTYPE_SHIELD: case ACTORTYPE_TRAIN_PILLAR: case ACTORTYPE_REBEL_TRAIN_PILLAR:
    case ACTORTYPE_LANDING_PLATFORM: case ACTORTYPE_NON_DESTRUCTIBLE: case ACTORTYPE_TORPEDO_TARGET:
        return 2 - (((ShieldActor*)actor)->removeWhenFar != 0);
    case ACTORTYPE_TIE_FIGHTER: case ACTORTYPE_GUN_TURRET: case ACTORTYPE_PROBE_DROID: case ACTORTYPE_ATAT:
    case ACTORTYPE_TIE_INTERCEPTOR: case ACTORTYPE_TIE_BOMBER: case ACTORTYPE_MISSILE_TURRET: case ACTORTYPE_ATST:
    case ACTORTYPE_YACHT:
    case ACTORTYPE_SHUTTLE: case ACTORTYPE_TANK_DROID: case ACTORTYPE_WINGMAN: case ACTORTYPE_MEGA_TURRET:
    case ACTORTYPE_TIE_D: case ACTORTYPE_RADAR_DISH: case ACTORTYPE_REBEL_TRANSPORT: case ACTORTYPE_HEAVY_SHUTTLE:
    case ACTORTYPE_CARGO:
    case ACTORTYPE_REBEL_COMBAT: case ACTORTYPE_TRAIN_ENGINE: case ACTORTYPE_TRAIN_DEFENSE:
    case ACTORTYPE_TRAIN_CONTAINER: case ACTORTYPE_REBEL_TRAIN_ENGINE: case ACTORTYPE_REBEL_TRAIN_CARGO:
    case ACTORTYPE_DEVASTATOR: case ACTORTYPE_STORMTROOPER: case ACTORTYPE_REBEL_PILOT:
    case ACTORTYPE_CIVILIAN: case ACTORTYPE_ASSAULT_BOAT: case ACTORTYPE_SKIMMER: case ACTORTYPE_REBEL_TURRET:
    case ACTORTYPE_TWIN_TURRET: case ACTORTYPE_CLOUD_CAR: case ACTORTYPE_VEHICLE: case ACTORTYPE_ATPT:
    case ACTORTYPE_BOSS_SHUTTLE:
    case ACTORTYPE_POWER_GENERATOR: case ACTORTYPE_RAPTOR: case ACTORTYPE_BLACK_TROOPER:
        return 2 - (((ShootableActor*)actor)->removeWhenFar != 0);
    default: return 0;
    }
}
RE_HOOK(0x004C12C3, Actor_GetStageCount);

static void CheckFlagRange(s32 flag, const char* expr, int line)
{
    if (flag < 1 || MAX_GAME_FLAGS < flag) Assert_Fail(expr, kFile, line);
}
static void CheckCounterRange(s32 counter, const char* expr, int line)
{
    if (counter < 1 || MAX_GAME_COUNTERS < counter) Assert_Fail(expr, kFile, line);
}

// Tests an actor's spawn gate: game flag `flag` must be set and counter `counter` >= `minCount`
// (0 = no condition). Asserts mirror the original line numbers.
static bool SpawnGateOpen(s32 flag, s32 counter, s32 minCount, int flagLine, int counterLine,
                          const char* flagExpr, const char* counterExpr)
{
    if (flag != 0) {
        CheckFlagRange(flag, flagExpr, flagLine);
        if (g_ScriptFlags[flag] == 0) return false;
    }
    if (counter != 0) {
        CheckCounterRange(counter, counterExpr, counterLine);
        if (g_GameCounters[counter] < minCount) return false;
    }
    return true;
}

#ifdef RE_ENHANCEMENTS
// With CHEAT_TOUGH_ENEMIES an enemy of a kind that the player can fly has at least the shields that the player has in it. The
// original gives the TIEs 10 to 40, one to four laser hits. Those with 1 are there for a cutscene to shoot down (GerrardV.c).
void Actor_Toughen(void* actor)
{
    if (!CHEAT_ON(CHEAT_TOUGH_ENEMIES) || (g_GameInfo.flags & GAMEF_DEMO))
        return;
    ObjActor* a = actor;
    s32 side = ((const TieActor*)actor)->side, least;
    switch (ActorType_Of(actor)) {
    case ACTORTYPE_TIE_FIGHTER:     least = tie_VariantInfo(TIEV_FIGHTER)->shields; break;
    case ACTORTYPE_TIE_INTERCEPTOR: least = tie_VariantInfo(TIEV_INTERCEPTOR)->shields; break;
    case ACTORTYPE_TIE_BOMBER:      least = tie_VariantInfo(TIEV_BOMBER)->shields; break;
    case ACTORTYPE_TIE_D:           least = 150; break;     // the TIE Advanced's (mods/tie_advanced), the closest to it
    case ACTORTYPE_ATST:
        side = ((const AtstActor*)actor)->side;
        least = 300;                // rsmath.c, the walker of CHICKEN
        break;
    default:
        return;
    }
    if (side == SIDE_ENEMY && ByDifficulty(a->health) > 1 && ByDifficulty(a->health) < least)
        ByDifficulty(a->health) = least;
}
#endif

// 0x004C1435: true if the actor may be created now (its flag/counter gate is open).
// The original has three copies of the gate with different assert line numbers: generic actors (0x37d/0x383),
// the "set piece" types 0x33 0x36 0x44 0x4b 0x4c 0x4f (0x394/0x39a) and the generator (0x3a6/0x3ac, fields +0x34..).
// Unknown types and everything above 0x52 are always open.
s32 __cdecl Actor_CheckSpawnCondition(void* actor)
{
    static const char kFlagExpr[] = "p->ValidateFlag > 0 && p->ValidateFlag <= MAX_GAME_FLAGS";
    static const char kCounterExpr[] = "p->ValidateCounter > 0 && p->ValidateCounter <= MAX_GAME_COUNTERS";
    switch (ActorType_Of(actor)) {
    case ACTORTYPE_OBJ_GENERATOR:
        return SpawnGateOpen(((ObjGenActor*)actor)->ValidateFlag, ((ObjGenActor*)actor)->ValidateCounter, ((ObjGenActor*)actor)->counterMin,
                             0x3a6, 0x3ac, kFlagExpr, kCounterExpr);
    case ACTORTYPE_TRAIN_PILLAR: case ACTORTYPE_REBEL_TRAIN_PILLAR: case ACTORTYPE_LANDING_PLATFORM:
    case ACTORTYPE_NON_DESTRUCTIBLE: case ACTORTYPE_TECH_ITEM: case ACTORTYPE_TORPEDO_TARGET:
        return SpawnGateOpen(((ObjActor*)actor)->ValidateFlag, ((ObjActor*)actor)->ValidateCounter, ((ObjActor*)actor)->removeLimit,
                             0x394, 0x39a, kFlagExpr, kCounterExpr);
    case ACTORTYPE_TIE_FIGHTER: case ACTORTYPE_GUN_TURRET: case ACTORTYPE_PROBE_DROID: case ACTORTYPE_ATAT:
    case ACTORTYPE_TIE_INTERCEPTOR: case ACTORTYPE_TIE_BOMBER: case ACTORTYPE_DESTROYABLE:
    case ACTORTYPE_MISSILE_TURRET: case ACTORTYPE_ATST:
    case ACTORTYPE_YACHT: case ACTORTYPE_SHUTTLE: case ACTORTYPE_TANK_DROID: case ACTORTYPE_WINGMAN:
    case ACTORTYPE_MEGA_TURRET: case ACTORTYPE_TIE_D: case ACTORTYPE_RADAR_DISH: case ACTORTYPE_REBEL_TRANSPORT:
    case ACTORTYPE_HEAVY_SHUTTLE:
    case ACTORTYPE_CARGO: case ACTORTYPE_REBEL_COMBAT: case ACTORTYPE_TRAIN_ENGINE: case ACTORTYPE_TRAIN_DEFENSE:
    case ACTORTYPE_TRAIN_CONTAINER: case ACTORTYPE_SHIELD: case ACTORTYPE_REBEL_TRAIN_ENGINE:
    case ACTORTYPE_REBEL_TRAIN_CARGO: case ACTORTYPE_DEVASTATOR:
    case ACTORTYPE_STORMTROOPER: case ACTORTYPE_REBEL_PILOT: case ACTORTYPE_CIVILIAN: case ACTORTYPE_ASSAULT_BOAT:
    case ACTORTYPE_SKIMMER: case ACTORTYPE_REBEL_TURRET: case ACTORTYPE_TWIN_TURRET: case ACTORTYPE_CLOUD_CAR:
    case ACTORTYPE_VEHICLE:
    case ACTORTYPE_ATPT: case ACTORTYPE_BOSS_SHUTTLE: case ACTORTYPE_POWER_GENERATOR: case ACTORTYPE_RAPTOR:
    case ACTORTYPE_BLACK_TROOPER: case ACTORTYPE_END:
        return SpawnGateOpen(((ObjActor*)actor)->ValidateFlag, ((ObjActor*)actor)->ValidateCounter, ((ObjActor*)actor)->removeLimit,
                             0x37d, 0x383, kFlagExpr, kCounterExpr);
    default:
        return 1;
    }
}
RE_HOOK(0x004C1435, Actor_CheckSpawnCondition);

// 0x004C1717: sets game flag `Flag` to `State` and adds `delta` / `delta2` to two counters. A 0 index skips
// that part.
void __cdecl Actor_ApplyFlags(s32 Flag, s32 State, s32 Counter, s32 delta, s32 Counter2, s32 delta2)
{
    if (Flag != 0) {
        CheckFlagRange(Flag, "(Flag > 0) && (Flag <= MAX_GAME_FLAGS)", 0x3cc);
        if (State != 0 && State != 1) Assert_Fail("(State == 0) || (State == 1)", kFile, 0x3cd);
        g_ScriptFlags[Flag] = (u8)State;
    }
    if (Counter != 0) {
        CheckCounterRange(Counter, "(Counter > 0) && (Counter <= MAX_GAME_COUNTERS)", 0x3d3);
        g_GameCounters[Counter] += delta;
    }
    if (Counter2 != 0) {
        CheckCounterRange(Counter2, "(Counter2 > 0) && (Counter2 <= MAX_GAME_COUNTERS)", 0x3d9);
        g_GameCounters[Counter2] += delta2;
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
    if (ActorType_Of(actor) == ACTORTYPE_TRIGGER) {
        TriggerActor* p = actor;
        outcomes = p->outcomes;
        s32 flag = p->ValidateFlag;
        if (flag != 0) {
            CheckFlagRange(flag, "p->ValidateFlag > 0 && p->ValidateFlag <= MAX_GAME_FLAGS", 0x409);
            if (g_ScriptFlags[flag] == 0) return;
        }
        s32 counter = p->ValidateCounter;
        if (counter != 0) {
            CheckCounterRange(counter, "p->ValidateCounter > 0 && p->ValidateCounter <= MAX_GAME_COUNTERS", 0x410);
            if (g_GameCounters[counter] < p->counterMin) return;
        }
    } else if (ActorType_Of(actor) == ACTORTYPE_OBJ_GENERATOR) {
        outcomes = ((ObjGenActor*)actor)->outcomes;
    } else {
        return;
    }
    ActorOutcome* param = (success == 1) ? &outcomes[0] : &outcomes[1];
    if (param->ModCount != 0) {
        CheckCounterRange(param->ModCount, "(param->ModCount > 0) && (param->ModCount <= MAX_GAME_COUNTERS)", 0x426);
        g_GameCounters[param->ModCount] += param->modDelta;
    }
    if (param->SetFlag != 0) {
        CheckFlagRange(param->SetFlag, "(param->SetFlag > 0) && (param->SetFlag <= MAX_GAME_FLAGS)", 0x42b);
        if (param->SetFlag_to != 0 && param->SetFlag_to != 1) Assert_Fail("(param->SetFlag_to == 0) || (param->SetFlag_to == 1)", kFile, 0x42c);
        g_ScriptFlags[param->SetFlag] = (u8)param->SetFlag_to;
    }
}
RE_HOOK(0x004C17FD, Actor_ApplyEventResult);

// 0x004C0CAF: constant true (AL = 1)
u8 __cdecl Actor_ReturnTrue() { return 1; }
RE_HOOK(0x004C0CAF, Actor_ReturnTrue);
