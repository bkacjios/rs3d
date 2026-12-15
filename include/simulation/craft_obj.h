// simulation: the player-craft object handler shared by src/craft/<craft>.cpp. Every craft file in the
// original has its own copy of this handler (awing.c: Awing_Handler, ...); they differ only in
// the literals collected in CraftDesc, the order of the frees in MSG_DESTROY, and a few extras
// that the craft files add around Craft_HandleMsg.
#pragma once
#include "simulation/craft_ctrl.h"
#include "simulation/sim.h"

#define g_LoopFlags      RE_GLOBAL(0x00704D24, u32)    // bit 4: paused, objects get no messages but MSG_DESTROY

// ---- callees ---------------------------------------------------------------------------------
RE_FUNC(0x004706D7, ModelInst*, __cdecl, Model_CreateInst, (const char* name));
RE_FUNC(0x004710E0, void, __cdecl, Model_FreeInst, (ModelInst* inst));
RE_FUNC(0x004715B2, s32, __cdecl, Model_Draw, (void* view, ModelInst* inst, ObjFrame* frame, f32 scale));
RE_FUNC(0x00471C01, void, __cdecl, Model_ReleaseSphereSlot, (ModelInst* inst));
void __cdecl Craft_PlaceAtStart(CraftVars* cv, f32* respawnPos);   // 0x0040e765, cockpit.cpp
RE_FUNC(0x0040E450, void, __cdecl, Craft_FreeAttached, (CraftVars* cv));
void __cdecl Craft_OnHit(CraftVars* cv, ObjHitMsg* hit);   // 0x00413ad6, cockpit.cpp
RE_FUNC(0x00422AC6, void, __cdecl, Craft_DrawHud, (u32 player, void* drawArgs, ObjFrame* frame));
RE_FUNC(0x004212A0, u8, __cdecl, Secondary_Setup, (u32 slot, u8 type, u8 ammo, u8 upgraded));
RE_FUNC(0x0042165B, u8, __cdecl, Secondary_SetupFromProfile, (u8 slot));  // returns the weapon type
RE_FUNC(0x00421821, void, __cdecl, Secondary_ResetAll, (void));
RE_FUNC(0x00423B20, void, __cdecl, Secondary_Free, (void));
RE_FUNC(0x0041E8E7, void, __cdecl, Trails_Create, (CraftVars* cv, s32 player, void* params));
RE_FUNC(0x0041E852, void, __cdecl, Trails_Reset, (s32 player));
RE_FUNC(0x0041EE5A, void, __cdecl, Trails_Free, (s32 player));
RE_FUNC(0x00414510, s32, __cdecl, EngineSound_Handler, (GameObj* obj, s16 msg, void* data));
RE_FUNC(0x004155DF, s32, __cdecl, Glow_Handler, (GameObj* obj, s16 msg, void* data));
// other areas
RE_FUNC(0x004DE0E0, u8, __cdecl, Cifr_LoadEffectSet, (u32 set));           // audio force feedback
RE_FUNC(0x0048785B, void*, __cdecl, Shadow_Create, (f32 halfWidth, f32 halfLength, u32 type));
RE_FUNC(0x00487B58, void, __cdecl, Shadow_Draw, (void* renderList, void* view, ObjFrame* frame, void* shadow));

// MSG_DRAW argument block (DrawMsgArgs): [0] view, [2] render list for shadows.
typedef void* CraftDrawArgs[3];

// MSG_DESTROY free orders found in the craft files.
enum CraftFreeOrder {
    FREE_ATTACHED_FIRST,   // Craft_FreeAttached, Cifr, shadow, model, Secondary_Free, Trails_Free
    FREE_CIFR_FIRST,       // Cifr, Craft_FreeAttached, shadow, model, Secondary_Free, Trails_Free
    FREE_CIFR_FIRST_WEAPONS_EARLY,    // Cifr, Craft_FreeAttached, Secondary/Trails, shadow, model
    FREE_ATTACHED_FIRST_WEAPONS_EARLY,// Craft_FreeAttached, Cifr, Secondary/Trails, shadow, model
};

struct CraftDesc {
    u32 varsSize;          // per-craft vars, gsys_malloc'ed in MSG_CREATE
    const char* model;
    const char* varsExpr;  // assert text, e.g. "av != NULL"
    const char* file;      // assert file
    int varsLine, instLine;
    void* trailParams;     // Trails_Create table (EXE address)
    f32 shadowW, shadowL;
    u32 shadowType;
    CraftFreeOrder freeOrder;
    void (__cdecl* init)(void* vars, s32 player, u16 status);
    void (__cdecl* control)(void* vars, f32 dt);
    void (__cdecl* update)(void* vars, f32 dt);
    void (__cdecl* afterInit)(void);   // optional, called before the secondary weapon setup
};

// Parts of the handler, so craft files with extras can use them one by one.

// MSG_CREATE. params[0] is the player index as a float; below 0 the craft is not the player's.
static inline void* Craft_HandleCreate(GameObj* obj, f32* params, const CraftDesc& d)
{
    void* vars = gsys_malloc(d.varsSize, 0);
    obj->mem = vars;
    if (vars == nullptr)
        Assert_Fail(d.varsExpr, d.file, d.varsLine);
    CraftVars* cv = Player_Craft((s32)params[0]);
    cv->inst = Model_CreateInst(d.model);
    if (cv->inst == nullptr)
        Assert_Fail("cv->inst != NULL", d.file, d.instLine);
    cv->objId = obj->id;
    obj->inst = cv->inst;
    obj->frame = &cv->body;
    u16 status = 0;
    if (params[0] >= 0.0f) {
        // PlayerState+2: the player's craft object id (Player_GetObjId)
        *reinterpret_cast<u16*>(reinterpret_cast<u8*>(Player_Craft((s32)params[0])) - 2) = obj->id;
        cv->player = (s32)params[0];
        status = CRAFTST_PLAYER;
    }
    Craft_PlaceAtStart(cv, nullptr);
    d.init(vars, (s32)params[0], status);
    return vars;
}

// MSG_CREATE, second half: weapons, trails, object lists, shadow, engine sound and glow objects.
static inline void Craft_HandleCreateTail(GameObj* obj, CraftVars* cv, const CraftDesc& d)
{
    if (d.afterInit)
        d.afterInit();
    cv->weapon = reinterpret_cast<void*>((u32)Secondary_SetupFromProfile(0));
    Trails_Create(cv, 0, d.trailParams);
    List_Insert(g_ObjListIds[1], obj);
    List_Insert(g_ObjListIds[0xe], obj);
    cv->shadow = Shadow_Create(d.shadowW, d.shadowL, d.shadowType);
    u16 soundParams[2] = {obj->id, cv->craftType};
    Obj_Create(reinterpret_cast<void*>(EngineSound_Handler), soundParams, 1, 100);
    Obj_Create(reinterpret_cast<void*>(Glow_Handler), &obj->id, 1, 100);
}

static inline void Craft_HandleDestroy(CraftVars* cv, CraftFreeOrder order)
{
    bool cifrFirst = order == FREE_CIFR_FIRST || order == FREE_CIFR_FIRST_WEAPONS_EARLY;
    bool weaponsEarly = order == FREE_CIFR_FIRST_WEAPONS_EARLY || order == FREE_ATTACHED_FIRST_WEAPONS_EARLY;
    if (cifrFirst) {
        Cifr_LoadEffectSet(0xffffffff);
        Craft_FreeAttached(cv);
    } else {
        Craft_FreeAttached(cv);
        Cifr_LoadEffectSet(0xffffffff);
    }
    if (weaponsEarly) {
        Secondary_Free();
        Trails_Free(0);
    }
    gsys_free(cv->shadow);
    Model_FreeInst(cv->inst);
    if (!weaponsEarly) {
        Secondary_Free();
        Trails_Free(0);
    }
}

// MSG_DRAW: craft model (not from the cockpit view), shadow, HUD.
static inline void Craft_HandleDraw(CraftVars* cv, void** args)
{
    Model_ReleaseSphereSlot(cv->inst);
    if (cv->statusFlags & CRAFTST_HIDDEN)
        return;
    if (Viewport_Camera(cv->player)[2] != 3) {
        Model_Draw(args[0], cv->inst, &cv->body.frame, 1.0f);
        if (!(cv->statusFlags & CRAFTST_NO_SHADOW))
            Shadow_Draw(args[2], args[0], &cv->body.frame, cv->shadow);
    }
    Craft_DrawHud(0, args, &cv->body.frame);
}

static inline void Craft_HandleHit(CraftVars* cv, ObjHitMsg* hit)
{
    Craft_OnHit(cv, hit);
    if ((u16)hit->sourceId != 0xffff)
        Obj_Delete((u16)hit->sourceId);
}

// MSG_RESET: respawn at the last position, invulnerable for 2 s.
static inline void Craft_HandleReset(void* vars, CraftVars* cv, const CraftDesc& d)
{
    cv->statusFlags &= ~CRAFTST_EXPLODED;
    cv->statusFlags |= CRAFTST_INVULN;
    cv->invulnTimer = 2.0f;
    Craft_PlaceAtStart(cv, &cv->body.frame.pos.x);
    d.init(vars, cv->player, CRAFTST_INVULN);
    Secondary_ResetAll();
    Trails_Reset(0);
}

// The whole handler for the craft without extras. Always returns 1.
static inline s32 Craft_HandleMsg(GameObj* obj, s16 msg, void* data, const CraftDesc& d)
{
    void* vars = obj->mem;
    if (msg != MSG_DESTROY && (g_LoopFlags & 4))
        return 1;
    switch (msg) {
    case MSG_CREATE: {
        vars = Craft_HandleCreate(obj, static_cast<f32*>(data), d);
        Craft_HandleCreateTail(obj, Player_Craft((s32) * static_cast<f32*>(data)), d);
        break;
    }
    case MSG_DESTROY:
        Craft_HandleDestroy(Player_Craft(*static_cast<s32*>(vars)), d.freeOrder);
        break;
    case MSG_UPDATE:
        d.control(vars, *static_cast<f32*>(data));
        d.update(vars, *static_cast<f32*>(data));
        break;
    case MSG_DRAW:
        Craft_HandleDraw(Player_Craft(*static_cast<s32*>(vars)), static_cast<void**>(data));
        break;
    case MSG_HIT:
        Craft_HandleHit(Player_Craft(*static_cast<s32*>(vars)), static_cast<ObjHitMsg*>(data));
        break;
    case MSG_RESET:
        Craft_HandleReset(vars, Player_Craft(*static_cast<s32*>(vars)), d);
        break;
    }
    return 1;
}
