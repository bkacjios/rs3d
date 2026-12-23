// AI system (src/ai/ai_sys.c, 0x0040aa5c..0x0040bbc0): the AiVars allocator (AiRec plus the
// object's own variables, four 0x1ac-byte slots per page), the per-level script hooks and the
// mission-script API (flags, counters, timers, actors, speech and music).
#include "ai/ai.h"
#include "craft/craft.h"
#include "craft/craft_fn.h"
#include "main/extern.h"
#include "main/sim.h"
#include "weapons/weapons.h"
#include <string.h>

RE_FUNC(0x004D9D30, ObjFrame*, __cdecl, Player_GetFrame, (s32 player));
// Not including Objects/objects.h: it binds Ai_FindTargetNear (defined here).
RE_FUNC(0x004CBA48, void*, __cdecl, Actor_Find, (const char* name));   // NULL if unknown
void __cdecl Actor_ApplyFlags(s32 flag, s32 state, s32 counter, s32 delta, s32 counter2, s32 delta2);
#define g_GameFlags          RE_ARRAY(0x0070547F, u8)     // [1..0x80], index 0 unused
#define g_GameCounters       RE_ARRAY(0x0070525C, s32)    // [1..0x80], index 0 unused
#define g_ObjLists           RE_ARRAY(0x007071A0, u16)

void __cdecl Convoy_ResetLevel(void);
void __cdecl Atpt_ResetLevel(void);
void __cdecl Devastator_ResetLevel(void);
void __cdecl Speech_FadeOutCurrent(void);
s32 __cdecl GameEvents_Add(void* fn, u8 flag, u8 flagState, u8 counter, s32 value, u8 counterLT);
u8 __cdecl GameLoop_AddDeferredCall(void* fn, f32 delay);
void __cdecl SongMgr_PlayJingle(int n);
void __cdecl SongMgr_QueueBoxSong(const void* boxName, int which);
void __cdecl SongMgr_ForceBoxSong(const void* boxName, int which);

#define g_ScriptBytes        RE_ARRAY(0x007041C0, u8)     // [i], Script_SetByte
#define g_ScriptByte7041de   RE_GLOBAL(0x007041DE, u8)
#define g_ScriptValue        RE_GLOBAL(0x0070406C, f32)   // Script_SetVar70406c (TIE_Fighter copies it into shots)
#define g_BonusBits          RE_GLOBAL(0x00704945, u8)
#define g_ObjectiveBits      RE_GLOBAL(0x00704946, u8)
#define g_LevelTimers        RE_ARRAY(0x00704D00, f32)
#define g_MissionTime        RE_GLOBAL(0x00704268, f32)
#define g_MissionTime2       RE_GLOBAL(0x00704CDC, f32)
#define g_LoopEvents         RE_GLOBAL(0x00704D38, u32)
#define g_FirstAttempt       RE_GLOBAL(0x00704FEC, u8)
RE_VAR(0x0064AF08, const char *, g_CutsceneCameraName);
#define k_sysFarAway         RE_GLOBAL(0x005BF3B8, f32)   // 1e7
#define k_sysHeightScale     RE_GLOBAL(0x005BF3BC, f32)   // 0.25
#define k_sysNoActorValue    RE_GLOBAL(0x005BF3C0, f32)   // 100.0

static const char k_sysFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\ai\\ai_sys.c";

// ---------------------------------------------------------------------------------------------
// Per-level functions (table at 0x005e8738, 16 bytes per level)

typedef struct LevelFuncs {
    void (* init)(void);
    void (* start)(void);
    void (* end)(void);
    void (* update)(f32 dt);
} LevelFuncs;

RE_VAR(0x005E8738, LevelFuncs[20], g_LevelFuncs);

// 0x0040ab20
void __cdecl Level_CallInit(void)
{
    g_LevelFuncs[g_CurrentLevel].init();
}
RE_HOOK(0x0040AB20, Level_CallInit);

// 0x0040ab33
void __cdecl Level_CallStart(void)
{
    g_LevelFuncs[g_CurrentLevel].start();
}
RE_HOOK(0x0040AB33, Level_CallStart);

// 0x0040ab46
void __cdecl Level_CallEnd(void)
{
    g_LevelFuncs[g_CurrentLevel].end();
}
RE_HOOK(0x0040AB46, Level_CallEnd);

// 0x0040ab59
void __cdecl Level_CallUpdate(f32 dt)
{
    g_LevelFuncs[g_CurrentLevel].update(dt);
}
RE_HOOK(0x0040AB59, Level_CallUpdate);

// ---------------------------------------------------------------------------------------------
// AiVars allocator. A page holds four slots of 0x1ac bytes; a block takes ceil(size / 0x1ac)
// (the slots grow with the pointers in the records, so that a record takes as many everywhere)
// adjacent slots and starts with AiVarsHdr (the AiRec's first 8 bytes). Pages with free slots
// are on g_AiFreePages, full ones on g_AiFullPages (both doubly linked, newest first).

enum { AIVARS_SLOT = 0x1ac * sizeof(void*) / 4 };
typedef struct AiVarsPage AiVarsPage;
struct AiVarsPage {
    u8   freeCount;         // +0x00
    u8   slotFree[4];       // +0x01 1 = free
    u8   pad_05[3];
    AiVarsPage* prev;       // +0x08
    AiVarsPage* next;       // +0x0c
    u8   slots[4][AIVARS_SLOT];// +0x10
};
RE_LAYOUT32(AiVarsPage, 0x6c0);

typedef struct AiVarsHdr {
    AiVarsPage* page;       // +0x00
    u8   count;             // +0x04 slots taken
    u8   slot;              // +0x05 first slot
} AiVarsHdr;

RE_VAR(0x00645A34, AiVarsPage *, g_AiFreePages);
RE_VAR_DEF(0x00645A34, 0x4, AiVarsPage *, g_AiFreePages);
RE_VAR(0x00645A38, AiVarsPage *, g_AiFullPages);
RE_VAR_DEF(0x00645A38, 0x4, AiVarsPage *, g_AiFullPages);

static AiVarsPage* Sys_NewPage(void)
{
    return (AiVarsPage*)gsys_malloc(sizeof(AiVarsPage), 1);
}

// 0x0040ab80: empty both page lists and reset the level state of convoys, AT-PTs and the
// World Devastators.
void __cdecl AiSys_Init(void)
{
    g_AiFreePages = NULL;
    g_AiFullPages = NULL;
    g_AiFreePages = g_AiFullPages;
    Convoy_ResetLevel();
    Atpt_ResetLevel();
    Devastator_ResetLevel();
}
RE_HOOK(0x0040AB80, AiSys_Init);

// 0x0040abb2
void __cdecl AiSys_Free(void)
{
    while (g_AiFreePages != NULL) {
        AiVarsPage* p = g_AiFreePages;
        g_AiFreePages = g_AiFreePages->next;
        gsys_free(p);
    }
    while (g_AiFullPages != NULL) {
        AiVarsPage* p = g_AiFullPages;
        g_AiFullPages = g_AiFullPages->next;
        gsys_free(p);
    }
}
RE_HOOK(0x0040ABB2, AiSys_Free);

// 0x0040adbb: a block of `size` bytes (rounded up to whole slots). The first fit is searched
// from slot 0 to 3 - n (so the last slot never starts a block of one; a block of four never
// fits an old page); none: a new page appended to the free list, slot 0.
void* __cdecl AiSys_AllocVars(s32 size)
{
    if (g_AiFreePages == NULL) {
        g_AiFreePages = Sys_NewPage();
        if (g_AiFreePages == NULL)
            Assert_Fail("FreeList != NULL", k_sysFile, 0x35);
        if (g_AiFreePages == NULL)
            return NULL;
        g_AiFreePages->prev = NULL;
        g_AiFreePages->next = NULL;
        g_AiFreePages->freeCount = 4;
        for (s32 i = 0; i < 4; i++)
            g_AiFreePages->slotFree[i] = 1;
    }

    s32 n = (s32)(((u32)size + AIVARS_SLOT - 1) / AIVARS_SLOT);
    AiVarsPage* last = NULL;
    AiVarsPage* page;
    s32 slot;
    for (page = g_AiFreePages; page != NULL; last = page, page = page->next) {
        if (page->freeCount < n)
            continue;
        for (slot = 0; slot < 4 - n; slot++) {
            if (page->slotFree[slot] == 0)
                continue;
            s32 run = 0;
            for (s32 i = slot; i < slot + n; i++) {
                if (page->slotFree[i] == 1)
                    run++;
            }
            if (run == n)
                goto found;
        }
    }

    page = Sys_NewPage();
    if (page == NULL)
        Assert_Fail("node != NULL", k_sysFile, 0x62);
    page->freeCount = 4;
    for (s32 i = 0; i < 4; i++)
        page->slotFree[i] = 1;
    page->next = NULL;
    page->prev = last;
    last->next = page;
    slot = 0;

found:
    for (s32 i = slot; i < slot + n; i++)
        page->slotFree[i] = 0;
    page->freeCount = page->freeCount - (u8)n;
    if (page->freeCount == 0) {
        if (page->prev != NULL)
            page->prev->next = page->next;
        if (page->next != NULL)
            page->next->prev = page->prev;
        if (page == g_AiFreePages)
            g_AiFreePages = g_AiFreePages->next;
        page->prev = NULL;
        if (g_AiFullPages != NULL) {
            page->next = g_AiFullPages;
            g_AiFullPages->prev = page;
        } else {
            page->next = NULL;
        }
        g_AiFullPages = page;
    }
    AiVarsHdr* h = (AiVarsHdr*)page->slots[slot];
    h->page = page;
    h->count = (u8)n;
    h->slot = (u8)slot;
    return h;
}
RE_HOOK(0x0040ADBB, AiSys_AllocVars);

// 0x0040ac10: give `obj` an AI record followed by `size` bytes of its own variables (*out and
// GameObj.ai = the record, AiRec.vars = the variables), call init(obj, vars, params).
// params: a SpawnAltParams with the group counters, or NULL. Returns 0 when out of memory.
u8 __cdecl AiSys_Create(AiRec** out, s32 size, GameObj* obj, void* init, void* params)
{
    const SpawnAltParams* spawn = params;
    AiRec* ai = (AiRec*)AiSys_AllocVars(size + sizeof(AiRec));
    if (ai == NULL)
        Assert_Fail("AiVars != NULL", k_sysFile, 0x129);
    if (ai == NULL)
        return 0;
    *out = ai;
    ai->objId = obj->id;
    ai->ownsObject = 0;
    ai->leftByPath = 0;
    ai->applyFlags = 0;
    ai->mode = 3;
    if (params == NULL) {
        ai->healthIsValue = 0;
    } else {
        ai->healthIsValue = 1;
        ai->groupCount = spawn->alive;
        ai->groupCount2 = spawn->killed;
    }
    ai->moveMode = 0;
    ai->moveFlags = 0;
    ai->target.active = 0;
    ai->target.enabled = 0;
    ai->target.actorName = NULL;
    ai->target.mode1 = 6;
    ai->target.mode2 = 6;
    ai->target.list = List_Create(obj);
    if (ai->target.list == 0xffff)
        Assert_Fail("AiVars->Common.Target.Group != NODE_NIL", k_sysFile, 0x14f);
    ai->guns[0].callback = NULL;
    ai->guns[1].callback = NULL;
    obj->ai = ai;
    ai->vars = ai + 1;
    if (init != NULL)
        ((void(__cdecl*)(GameObj*, void*, u8*))init)(obj, ai->vars, params);
    return 1;
}
RE_HOOK(0x0040AC10, AiSys_Create);

// 0x0040b0b9: give the block's slots back. A page left with all four slots free is freed;
// a full page moves back to the free list.
void __cdecl AiSys_FreeVars(void* vars)
{
    AiVarsHdr* h = (AiVarsHdr*)vars;
    AiVarsPage* page = h->page;
    if (page->freeCount + h->count == 4) {
        AiVarsPage** list = page->freeCount == 0 ? &g_AiFullPages : &g_AiFreePages;
        if (page->prev != NULL)
            page->prev->next = page->next;
        if (page->next != NULL)
            page->next->prev = page->prev;
        if (page == *list)
            *list = (*list)->next;
        gsys_free(page);
        return;
    }
    u8 wasFull = page->freeCount == 0;
    for (s32 i = 0; i < h->count; i++)
        page->slotFree[h->slot + i] = 1;
    page->freeCount = page->freeCount + h->count;
    if (wasFull != 1)
        return;
    if (page->prev != NULL)
        page->prev->next = page->next;
    if (page->next != NULL)
        page->next->prev = page->prev;
    if (page == g_AiFullPages)
        g_AiFullPages = g_AiFullPages->next;
    page->prev = NULL;
    if (g_AiFreePages != NULL) {
        page->next = g_AiFreePages;
        g_AiFreePages->prev = page;
        g_AiFreePages = page;
    } else {
        g_AiFreePages = page;
        page->next = NULL;
    }
}
RE_HOOK(0x0040B0B9, AiSys_FreeVars);

// 0x0040b096: drop the target link and free the record. Returns 1.
u8 __cdecl AiSys_Destroy(AiRec** ai)
{
    Ai_ClearTarget(*ai);
    AiSys_FreeVars(*ai);
    return 1;
}
RE_HOOK(0x0040B096, AiSys_Destroy);

// 0x0040b24c
void __cdecl Ai_DeleteIfOwned(AiRec* ai)
{
    if (ai->ownsObject != 0)
        Obj_Delete(ai->objId);
}
RE_HOOK(0x0040B24C, Ai_DeleteIfOwned);

// 0x0040aa5c: the nearest object of list 0x0e within `radius` gets MSG 6 (data: our id) and,
// with damage, a MSG_HIT of type 7. Returns 1 when there was one.
u8 __cdecl Ai_FindTargetNear(AiRec* ai, f32 radius, s32 damage)
{
    u8 found = 0;
    u16 id = Weapon_FindTargetNear((ObjBody*)Obj_GetFrame(ai->objId), ai->objId, radius, 0xffff,
                                   g_ObjLists[0x0e], NULL);
    if (id != 0xffff) {
        u16 self = ai->objId;
        msg_SendToList(id, 6, &self);
        if (damage != 0) {
            ObjHitMsg m;
            m.sourceId = -1;
            m.shooterId = 0xffff;
            m.type = 7;
            m.damage = (u16)damage;
            m.pos = NULL;
            msg_SendToList(id, MSG_HIT, &m);
        }
        found = 1;
    }
    return found;
}
RE_HOOK(0x0040AA5C, Ai_FindTargetNear);

// ---------------------------------------------------------------------------------------------
// Mission-script API

// The health by difficulty (ObjActor). With a higher difficulty than 0 it would overlap the outcome behind it, which
// Script_DamageActor passes on for type 0x14 (Destroyable); see ByDifficulty.
#define ActorHealth(a)   ByDifficulty(((ObjActor*)(a))->health)

// MSG 9 data (kinds 5 and 8 here; see AiPathEventMsg in ai_movement.c).
typedef struct ScriptEventMsg {
    s32  a0;                // +0x00
    s32  a1;                // +0x04
    s32  a2;                // +0x08
    s32  a3;                // +0x0c
    u8   b10;               // +0x10
    u8   pad_11[7];
    u8   kind;              // +0x18
    u8   pad_19[3];
} ScriptEventMsg;

// MSG 0xb: health query of an object without an AI record.
typedef struct HealthQueryMsg {
    u16  unk_00;            // 0xffff; not read by those that answer
    s16  answered;          // -1 until answered
    s32  health;
} HealthQueryMsg;

// 0x0040b280
u32 __cdecl Script_GetLevel(void)
{
    return g_CurrentLevel;
}
RE_HOOK(0x0040B280, Script_GetLevel);

// 0x0040b28a
u32 __cdecl Script_GetDifficulty(void)
{
    return g_Difficulty;
}
RE_HOOK(0x0040B28A, Script_GetDifficulty);

// 0x0040b294: Player_GetCraftType(0) (player 0's craft type 0..8); its result stays in eax.
void __cdecl Script_GetCraftType(void)
{
    Player_GetCraftType(0);
}
RE_HOOK(0x0040B294, Script_GetCraftType);

// 0x0040b2a3: returns the old value; flag 0 is always set.
u8 __cdecl Script_SetFlag(s32 flag, u8 value)
{
    if (flag == 0)
        return 1;
    u8 old = g_GameFlags[flag];
    g_GameFlags[flag] = value;
    return old;
}
RE_HOOK(0x0040B2A3, Script_SetFlag);

// 0x0040b2d5: flags is 0-terminated.
void __cdecl Script_SetFlags(u8* flags, u8 value)
{
    for (s32 i = 0; flags[i] != 0; i++)
        g_GameFlags[flags[i]] = value;
}
RE_HOOK(0x0040B2D5, Script_SetFlags);

// 0x0040b312
u8 __cdecl Script_GetFlag(s32 flag)
{
    if (flag == 0)
        return 1;
    return g_GameFlags[flag];
}
RE_HOOK(0x0040B312, Script_GetFlag);

// 0x0040b331: returns the old value; counter 0 is always 0.
s32 __cdecl Script_SetCounter(s32 i, s32 value)
{
    if (i == 0)
        return 0;
    s32 old = g_GameCounters[i];
    g_GameCounters[i] = value;
    return old;
}
RE_HOOK(0x0040B331, Script_SetCounter);

// 0x0040b360: returns the new value.
s32 __cdecl Script_AddCounter(s32 i, s32 delta)
{
    if (i == 0)
        return 0;
    g_GameCounters[i] = g_GameCounters[i] + delta;
    return g_GameCounters[i];
}
RE_HOOK(0x0040B360, Script_AddCounter);

// 0x0040b390
s32 __cdecl Script_GetCounter(s32 i)
{
    if (i == 0)
        return 0;
    return g_GameCounters[i];
}
RE_HOOK(0x0040B390, Script_GetCounter);

// 0x0040b3a9: returns the old value.
u8 __cdecl Script_SetByte7041c0(s32 i, u8 v)
{
    u8 old = g_ScriptBytes[i];
    g_ScriptBytes[i] = v;
    return old;
}
RE_HOOK(0x0040B3A9, Script_SetByte7041c0);

// 0x0040b3ce: objective bit 1..8 on (set) or off.
void __cdecl Script_SetObjectiveBit(s32 set, s32 bit)
{
    if (bit < 1 || bit > 8)
        return;
    u32 v;
    if (set != 0)
        v = (u32)g_ObjectiveBits | (1u << (bit - 1));
    else
        v = (u32)g_ObjectiveBits & ~(1u << (bit - 1));
    g_ObjectiveBits = (u8)v;
}
RE_HOOK(0x0040B3CE, Script_SetObjectiveBit);

// 0x0040b426: bonus objective bit 1..8.
void __cdecl Script_SetBonusBit(s32 bit)
{
    if (bit < 1 || bit > 8)
        return;
    g_BonusBits = g_BonusBits | (u8)(1u << (bit - 1));
}
RE_HOOK(0x0040B426, Script_SetBonusBit);

// 0x0040b452
f32 __cdecl Script_GetTimer(s32 i)
{
    return g_LevelTimers[i];
}
RE_HOOK(0x0040B452, Script_GetTimer);

// 0x0040b461: returns the old value.
f32 __cdecl Script_SetTimer(s32 i, f32 v)
{
    f32 old = g_LevelTimers[i];
    g_LevelTimers[i] = v;
    return old;
}
RE_HOOK(0x0040B461, Script_SetTimer);

// 0x0040b486
f32 __cdecl Script_GetMissionTime(void)
{
    return g_MissionTime;
}
RE_HOOK(0x0040B486, Script_GetMissionTime);

// 0x0040b491
f32 __cdecl Script_GetMissionTime2(void)
{
    return g_MissionTime2;
}
RE_HOOK(0x0040B491, Script_GetMissionTime2);

// 0x0040b49c: rand() % n.
s16 __cdecl Script_Random(s32 n)
{
    return (s16)(crt_rand() % n);
}
RE_HOOK(0x0040B49C, Script_Random);

// 0x0040b4ad: loop event 4, mission lost (outside the normal loop mode: nothing).
void __cdecl Script_FailMission(void)
{
    if (g_LoopMode == 0) {
        g_LoopEvents = g_LoopEvents | LOOPEV_LOST;
        Speech_FadeOutCurrent();
    }
}
RE_HOOK(0x0040B4AD, Script_FailMission);

// 0x0040b4cc: loop event 8, mission won.
void __cdecl Script_WinMission(void)
{
    if (g_LoopMode == 0) {
        g_LoopEvents = g_LoopEvents | LOOPEV_WON;
        Speech_FadeOutCurrent();
    }
}
RE_HOOK(0x0040B4CC, Script_WinMission);

// 0x0040b4eb
u8 __cdecl Script_IsRetry(void)
{
    return g_FirstAttempt == 0;
}
RE_HOOK(0x0040B4EB, Script_IsRetry);

// 0x0040b4fc: clamped to 0..255.
void __cdecl Script_SetByte7041de(s32 v)
{
    if (v < 0)
        v = 0;
    if (v > 0xff)
        v = 0xff;
    g_ScriptByte7041de = (u8)v;
}
RE_HOOK(0x0040B4FC, Script_SetByte7041de);

// 0x0040b526: GameEvents_Add(fn, a, b, c, d, 0).
u32 __cdecl Script_AddEvent(void* fn, u8 a, u8 b, u8 c, s32 d)
{
    return (u8)GameEvents_Add(fn, a, b, c, d, 0);
}
RE_HOOK(0x0040B526, Script_AddEvent);

// 0x0040b557
u8 __cdecl Script_AddDeferredCall(void* fn, f32 delay)
{
    return GameLoop_AddDeferredCall(fn, delay);
}
RE_HOOK(0x0040B557, Script_AddDeferredCall);

// 0x0040b57a: loop event 0x40.
void __cdecl Script_PlayCutscene(const char* camera)
{
    g_CutsceneCameraName = camera;
    g_LoopEvents = g_LoopEvents | LOOPEV_CUTSCENE;
}
RE_HOOK(0x0040B57A, Script_PlayCutscene);

// 0x0040b596: distance from the player to the actor's object; 1e7 when there is none.
f32 __cdecl Script_DistanceToActor(const char* name)
{
    LevelActor* actor = Actor_Find(name);
    if (actor == NULL || actor->objId == 0xffff)
        return k_sysFarAway;
    ObjFrame* a = Obj_GetFrame(actor->objId);
    ObjFrame* p = Obj_GetFrame(Player_GetObjId(0));
    f32 dx = a->pos.x - p->pos.x;
    f32 dy = a->pos.y - p->pos.y;
    f32 dz = a->pos.z - p->pos.z;
    return (f32)crt_sqrt((double)(dx * dx + dy * dy + dz * dz));
}
RE_HOOK(0x0040B596, Script_DistanceToActor);

// 0x0040b64d
f32 __cdecl Script_GetPlayerHeight(void)
{
    return Player_GetFrame(0)->pos.y / k_sysHeightScale;
}
RE_HOOK(0x0040B64D, Script_GetPlayerHeight);

// 0x0040b665: MSG 9 kind 5 {+4 a, +8 0, +0xc c, +0x10 b} to the actor's object.
void __cdecl Script_SendToActor(const char* name, s32 a, u8 b, s32 c)
{
    LevelActor* actor = Actor_Find(name);
    if (actor == NULL || actor->objId == 0xffff)
        return;
    ScriptEventMsg m;
    m.kind = 5;
    m.a1 = a;
    m.a2 = 0;
    m.a3 = c;
    m.b10 = b;
    msg_SendToList(actor->objId, 9, &m);
}
RE_HOOK(0x0040B665, Script_SendToActor);

// The AI record of the actor's object, or NULL.
static AiRec* Sys_ActorAi(LevelActor* actor)
{
    return Obj_Get(actor->objId)->ai;
}

// 0x0040b6c8: restart the actor on path actor `path` (AiMove_StartPathA), keeping speed and
// tangent smoothing when it already follows a path. 0 when either is missing.
u8 __cdecl Script_ActorFollowPathA(const char* actorName, const char* pathName)
{
    LevelActor* actor = Actor_Find(actorName);
    if (actor == NULL || actor->objId == 0xffff)
        return 0;
    PathActor* def = Actor_Find(pathName);
    if (def == NULL)
        return 0;
    AiRec* ai = Sys_ActorAi(actor);
    if (ai == NULL)
        return 0;
    u32 smooth;
    f32 speed;
    if (ai->moveMode == 1) {
        memcpy(&smooth, &ai->move.path.tangentSmooth, sizeof(u32));
        speed = ai->move.path.speed;
    } else {
        smooth = 0;
        speed = 0.0f;
    }
    return AiMove_StartPathA(ai, def, speed, 0.0f, 0, 0, smooth);
}
RE_HOOK(0x0040B6C8, Script_ActorFollowPathA);

// 0x0040b78a: the same without the reset (AiMove_StartPathB), only for an actor on a path.
u8 __cdecl Script_ActorFollowPathB(const char* actorName, const char* pathName)
{
    LevelActor* actor = Actor_Find(actorName);
    if (actor == NULL || actor->objId == 0xffff)
        return 0;
    PathActor* def = Actor_Find(pathName);
    if (def == NULL)
        return 0;
    AiRec* ai = Sys_ActorAi(actor);
    if (ai == NULL || ai->moveMode != 1)
        return 0;
    u32 smooth;
    memcpy(&smooth, &ai->move.path.tangentSmooth, sizeof(u32));
    return AiMove_StartPathB(ai, def, ai->move.path.speed, 0.0f, 0, 0, smooth);
}
RE_HOOK(0x0040B78A, Script_ActorFollowPathB);

// 0x0040b838: Ai_GetHealth, else the answer to MSG 0xb, else (not spawned) the actor's health
// for the difficulty; 0x7fffffff when unknown.
s32 __cdecl Script_GetActorHealth(const char* name)
{
    LevelActor* actor = Actor_Find(name);
    if (actor == NULL)
        return 0x7fffffff;
    if (actor->objId != 0xffff) {
        AiRec* ai = Sys_ActorAi(actor);
        if (ai != NULL)
            return Ai_GetHealth(ai);
        HealthQueryMsg q;
        q.unk_00 = 0xffff;
        q.answered = -1;
        msg_SendToList(actor->objId, 0xb, &q);
        if (q.answered != -1)
            return q.health;
        return 0x7fffffff;
    }
    if (actor->noHealth != 0)
        return 0x7fffffff;
    return ActorHealth(actor);
}
RE_HOOK(0x0040B838, Script_GetActorHealth);

// 0x0040b8ee: Ai_GetHealthFraction of the actor's AI, else 100.
f32 __cdecl Script_GetActorAiValue(const char* name)
{
    LevelActor* actor = Actor_Find(name);
    if (actor != NULL && actor->objId != 0xffff) {
        AiRec* ai = Sys_ActorAi(actor);
        if (ai != NULL)
            return Ai_GetHealthFraction(ai);
    }
    return k_sysNoActorValue;
}
RE_HOOK(0x0040B8EE, Script_GetActorAiValue);

// 0x0040b94e: a spawned actor gets a MSG_HIT of type 7 (damage at most 0xffff); not spawned:
// the health value drops (type 0x14 actors apply their flags and counters). Returns the
// remaining health.
s32 __cdecl Script_DamageActor(const char* name, s32 damage)
{
    s32 health = 0;
    LevelActor* actor = Actor_Find(name);
    if (actor == NULL)
        return health;
    if (actor->objId != 0xffff) {
        ObjHitMsg m;
        m.sourceId = -1;
        m.shooterId = 0xffff;
        m.type = 7;
        m.damage = (u16)(damage > 0xffff ? 0xffff : damage);
        m.pos = NULL;
        msg_SendToList(actor->objId, MSG_HIT, &m);
        GameObj* obj = Obj_Get(actor->objId);
        if (obj->ai != NULL) {
            health = Ai_GetHealth(Sys_ActorAi(actor));
        } else {
            HealthQueryMsg q;
            q.unk_00 = 0xffff;
            q.answered = -1;
            msg_SendToList(obj->id, 0xb, &q);
            if (q.answered != -1)
                health = q.health;
            else
                health = ActorHealth(actor);
        }
    } else {
        ActorHealth(actor) = ActorHealth(actor) - damage;
        health = ActorHealth(actor);
        if (actor->type == 0x14) {
            const ActorEvent* e = &((ObjActor*)actor)->destroyed;
            Actor_ApplyFlags(e->flag, e->state, e->counter, e->delta, e->counter2, e->delta2);
        }
    }
    return health;
}
RE_HOOK(0x0040B94E, Script_DamageActor);

// 0x0040badd: MSG 9 kind 8 (a0 = AI mode 0..2) to the actor's object.
void __cdecl Script_SetActorMode(const char* name, s32 mode)
{
    LevelActor* actor = Actor_Find(name);
    if (actor == NULL || actor->objId == 0xffff || mode < 0 || mode > 2)
        return;
    ScriptEventMsg m;
    m.kind = 8;
    m.a0 = mode;
    msg_SendToList(actor->objId, 9, &m);
}
RE_HOOK(0x0040BADD, Script_SetActorMode);

// 0x0040bb39
void __cdecl Script_SetVar70406c(f32 value)
{
    g_ScriptValue = value;
}
RE_HOOK(0x0040BB39, Script_SetVar70406c);

// 0x0040bb46
void __cdecl Script_Say(s32 line)
{
    Speech_Queue(line, 's', 0.0f, 0x43);
}
RE_HOOK(0x0040BB46, Script_Say);

// 0x0040bb5d
void __cdecl Script_SayDelayed(s32 line, f32 delay)
{
    Speech_Queue(line, 's', delay, 0x43);
}
RE_HOOK(0x0040BB5D, Script_SayDelayed);

// 0x0040bb76
void __cdecl Script_StopSpeech(void)
{
    Speech_FadeOutCurrent();
}
RE_HOOK(0x0040BB76, Script_StopSpeech);

// 0x0040bb80
void __cdecl Script_QueueBoxSong(const void* song, s32 which)
{
    SongMgr_QueueBoxSong(song, which);
}
RE_HOOK(0x0040BB80, Script_QueueBoxSong);

// 0x0040bb95
void __cdecl Script_ForceBoxSong(const void* song, s32 which)
{
    SongMgr_ForceBoxSong(song, which);
}
RE_HOOK(0x0040BB95, Script_ForceBoxSong);

// 0x0040bbaa
void __cdecl Script_PlayJingle(s32 jingle)
{
    SongMgr_PlayJingle(jingle);
}
RE_HOOK(0x0040BBAA, Script_PlayJingle);

extern s32 __cdecl Mission_MosEisley_Init();
extern s32 __cdecl Mission_MosEisley_Start();
extern s32 __cdecl Mission_MosEisley_End();
extern s32 __cdecl Mission_MosEisley_Update();
extern s32 __cdecl Mission_Barkhesh_Init();
extern s32 __cdecl Mission_Barkhesh_Start();
extern s32 __cdecl Mission_Barkhesh_End();
extern s32 __cdecl Mission_Barkhesh_Update();
extern s32 __cdecl Mission_Nonnah_Init();
extern s32 __cdecl Mission_Nonnah_Start();
extern s32 __cdecl Mission_Nonnah_End();
extern s32 __cdecl Mission_Nonnah_Update();
extern s32 __cdecl Mission_Corellia_Init();
extern s32 __cdecl Mission_Corellia_Start();
extern s32 __cdecl Mission_Corellia_End();
extern s32 __cdecl Mission_Corellia_Update();
extern s32 __cdecl Mission_GerrardV_Init();
extern s32 __cdecl Mission_GerrardV_Start();
extern s32 __cdecl Mission_GerrardV_End();
extern s32 __cdecl Mission_GerrardV_Update();
extern s32 __cdecl Mission_JadeMoon_Init();
extern s32 __cdecl Mission_JadeMoon_Start();
extern s32 __cdecl Mission_JadeMoon_End();
extern s32 __cdecl Mission_JadeMoon_Update();
extern s32 __cdecl Mission_ConstructionYards_Init();
extern s32 __cdecl Mission_ConstructionYards_Start();
extern s32 __cdecl Mission_ConstructionYards_End();
extern s32 __cdecl Mission_ConstructionYards_Update();
extern s32 __cdecl Mission_KileII_Init();
extern s32 __cdecl Mission_KileII_Start();
extern s32 __cdecl Mission_KileII_End();
extern s32 __cdecl Mission_KileII_Update();
extern s32 __cdecl Mission_Kessel1_Init();
extern s32 __cdecl Mission_Kessel1_Start();
extern s32 __cdecl Mission_Kessel1_End();
extern s32 __cdecl Mission_Kessel1_Update();
extern s32 __cdecl Mission_Kessel2_Init();
extern s32 __cdecl Mission_Kessel2_Start();
extern s32 __cdecl Mission_Kessel2_End();
extern s32 __cdecl Mission_Kessel2_Update();
extern s32 __cdecl Mission_Taloraan_Init();
extern s32 __cdecl Mission_Taloraan_Start();
extern s32 __cdecl Mission_Taloraan_End();
extern s32 __cdecl Mission_Taloraan_Update();
extern s32 __cdecl Mission_Fest_Init();
extern s32 __cdecl Mission_Fest_Start();
extern s32 __cdecl Mission_Fest_End();
extern s32 __cdecl Mission_Fest_Update();
extern s32 __cdecl Mission_Chandrila_Init();
extern s32 __cdecl Mission_Chandrila_Start();
extern s32 __cdecl Mission_Chandrila_End();
extern s32 __cdecl Mission_Chandrila_Update();
extern s32 __cdecl Mission_Sullust_Init();
extern s32 __cdecl Mission_Sullust_Start();
extern s32 __cdecl Mission_Sullust_End();
extern s32 __cdecl Mission_Sullust_Update();
extern s32 __cdecl Mission_MoffSeerdon_Init();
extern s32 __cdecl Mission_MoffSeerdon_Start();
extern s32 __cdecl Mission_MoffSeerdon_End();
extern s32 __cdecl Mission_MoffSeerdon_Update();
extern s32 __cdecl Mission_Calamari_Init();
extern s32 __cdecl Mission_Calamari_Start();
extern s32 __cdecl Mission_Calamari_End();
extern s32 __cdecl Mission_Calamari_Update();
extern s32 __cdecl Mission_Bonus1_Init();
extern s32 __cdecl Mission_Bonus1_Start();
extern s32 __cdecl Mission_Bonus1_End();
extern s32 __cdecl Mission_Bonus1_Update();
extern s32 __cdecl Mission_Bonus2_Init();
extern s32 __cdecl Mission_Bonus2_Start();
extern s32 __cdecl Mission_Bonus2_End();
extern s32 __cdecl Mission_Bonus2_Update();
extern s32 __cdecl Mission_Bonus3_Init();
extern s32 __cdecl Mission_Bonus3_Start();
extern s32 __cdecl Mission_Bonus3_End();
extern s32 __cdecl Mission_Bonus3_Update();
extern s32 __cdecl Mission_Unused_Init();
extern s32 __cdecl Mission_Unused_Start();
extern s32 __cdecl Mission_Unused_End();
extern s32 __cdecl Mission_Unused_Update();
RE_VAR_DATA(0x005E8738, 0x140, LevelFuncs[20], g_LevelFuncs,
{
    {(void*)Mission_MosEisley_Init, (void*)Mission_MosEisley_Start, (void*)Mission_MosEisley_End, (void*)Mission_MosEisley_Update},
    {(void*)Mission_Barkhesh_Init, (void*)Mission_Barkhesh_Start, (void*)Mission_Barkhesh_End, (void*)Mission_Barkhesh_Update},
    {(void*)Mission_Nonnah_Init, (void*)Mission_Nonnah_Start, (void*)Mission_Nonnah_End, (void*)Mission_Nonnah_Update},
    {(void*)Mission_Corellia_Init, (void*)Mission_Corellia_Start, (void*)Mission_Corellia_End, (void*)Mission_Corellia_Update},
    {(void*)Mission_GerrardV_Init, (void*)Mission_GerrardV_Start, (void*)Mission_GerrardV_End, (void*)Mission_GerrardV_Update},
    {(void*)Mission_JadeMoon_Init, (void*)Mission_JadeMoon_Start, (void*)Mission_JadeMoon_End, (void*)Mission_JadeMoon_Update},
    {(void*)Mission_ConstructionYards_Init, (void*)Mission_ConstructionYards_Start, (void*)Mission_ConstructionYards_End, (void*)Mission_ConstructionYards_Update},
    {(void*)Mission_KileII_Init, (void*)Mission_KileII_Start, (void*)Mission_KileII_End, (void*)Mission_KileII_Update},
    {(void*)Mission_Kessel1_Init, (void*)Mission_Kessel1_Start, (void*)Mission_Kessel1_End, (void*)Mission_Kessel1_Update},
    {(void*)Mission_Kessel2_Init, (void*)Mission_Kessel2_Start, (void*)Mission_Kessel2_End, (void*)Mission_Kessel2_Update},
    {(void*)Mission_Taloraan_Init, (void*)Mission_Taloraan_Start, (void*)Mission_Taloraan_End, (void*)Mission_Taloraan_Update},
    {(void*)Mission_Fest_Init, (void*)Mission_Fest_Start, (void*)Mission_Fest_End, (void*)Mission_Fest_Update},
    {(void*)Mission_Chandrila_Init, (void*)Mission_Chandrila_Start, (void*)Mission_Chandrila_End, (void*)Mission_Chandrila_Update},
    {(void*)Mission_Sullust_Init, (void*)Mission_Sullust_Start, (void*)Mission_Sullust_End, (void*)Mission_Sullust_Update},
    {(void*)Mission_MoffSeerdon_Init, (void*)Mission_MoffSeerdon_Start, (void*)Mission_MoffSeerdon_End, (void*)Mission_MoffSeerdon_Update},
    {(void*)Mission_Calamari_Init, (void*)Mission_Calamari_Start, (void*)Mission_Calamari_End, (void*)Mission_Calamari_Update},
    {(void*)Mission_Bonus1_Init, (void*)Mission_Bonus1_Start, (void*)Mission_Bonus1_End, (void*)Mission_Bonus1_Update},
    {(void*)Mission_Bonus2_Init, (void*)Mission_Bonus2_Start, (void*)Mission_Bonus2_End, (void*)Mission_Bonus2_Update},
    {(void*)Mission_Bonus3_Init, (void*)Mission_Bonus3_Start, (void*)Mission_Bonus3_End, (void*)Mission_Bonus3_Update},
    {(void*)Mission_Unused_Init, (void*)Mission_Unused_Start, (void*)Mission_Unused_End, (void*)Mission_Unused_Update},
});
