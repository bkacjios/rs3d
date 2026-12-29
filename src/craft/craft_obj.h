// the player-craft object handler shared by src/craft/<craft>.c. Every craft file in the
// original has its own copy of this handler (awing.c: Awing_Handler, ...); they differ only in
// the literals collected in CraftDesc, the order of the frees in MSG_DESTROY, and a few extras
// that the craft files add around Craft_HandleMsg.
#pragma once
#include "craft/craft_ctrl.h"
#include "main/viewport.h"
#include "main/sim.h"
#include "vr/vr.h"
#include "craft/glow.h"   // EngineSound_Handler, Glow_Handler (craft_fx.c)
#ifdef RE_ENHANCEMENTS
#include "craft/tie_variants.h"
#include "craft/slave1.h"
#endif


// ---- callees ---------------------------------------------------------------------------------
RE_FUNC(0x004706D7, ModelInst*, __cdecl, Model_CreateInst, (const char* name));
RE_FUNC(0x004710E0, void, __cdecl, Model_FreeInst, (ModelInst* inst));
RE_FUNC(0x004715B2, s32, __cdecl, Model_Draw, (void* view, ModelInst* inst, ObjFrame* frame, f32 scale));
RE_FUNC(0x00471C01, void, __cdecl, Model_ReleaseSphereSlot, (ModelInst* inst));
void __cdecl Craft_PlaceAtStart(CraftVars* cv, f32* respawnPos);   // 0x0040e765, cockpit.c
void __cdecl Craft_FreeAttached(CraftVars* cv);   // cockpit.c
void __cdecl Craft_OnHit(CraftVars* cv, ObjHitMsg* hit);   // 0x00413ad6, cockpit.c
void __cdecl Craft_DrawHud(u32 player, DrawMsgArgs* drawArgs, ObjFrame* frame);   // xwing.c
u8 __cdecl Secondary_Setup(u32 slot, u8 type, u8 ammo, u8 upgraded);   // xwing.c
u8 __cdecl Secondary_SetupFromProfile(u8 slot);   // returns the weapon type
void __cdecl Secondary_ResetAll(void);
void __cdecl Secondary_Free(void);   // xwing.c
// other areas
RE_FUNC(0x004DE0E0, u8, __cdecl, Cifr_LoadEffectSet, (u32 set));           // force feedback
RE_FUNC(0x0048785B, void*, __cdecl, Shadow_Create, (f32 halfWidth, f32 halfLength, u32 type));
RE_FUNC(0x00487B58, void, __cdecl, Shadow_Draw, (void* renderList, void* view, ObjFrame* frame, void* shadow));

// MSG_DESTROY free orders found in the craft files.
enum CraftFreeOrder {
    FREE_ATTACHED_FIRST,   // Craft_FreeAttached, Cifr, shadow, model, Secondary_Free, Trails_Free
    FREE_CIFR_FIRST,       // Cifr, Craft_FreeAttached, shadow, model, Secondary_Free, Trails_Free
    FREE_CIFR_FIRST_WEAPONS_EARLY,    // Cifr, Craft_FreeAttached, Secondary/Trails, shadow, model
    FREE_ATTACHED_FIRST_WEAPONS_EARLY,// Craft_FreeAttached, Cifr, Secondary/Trails, shadow, model
};
typedef enum CraftFreeOrder CraftFreeOrder;

typedef struct CraftDesc CraftDesc;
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
static inline void* Craft_HandleCreate(GameObj* obj, f32* params, const CraftDesc* d)
{
    void* vars = gsys_malloc(d->varsSize, 0);
    obj->data = vars;
    if (vars == NULL)
        Assert_Fail(d->varsExpr, d->file, d->varsLine);
    CraftVars* cv = Player_Craft((s32)params[0]);
    cv->inst = Model_CreateInst(d->model);
    if (cv->inst == NULL)
        Assert_Fail("cv->inst != NULL", d->file, d->instLine);
    cv->objId = obj->id;
    obj->inst = cv->inst;
    obj->frame = &cv->body;
    u16 status = 0;
    if (params[0] >= 0.0f) {
        g_Players[(s32)params[0]].objId = obj->id;
        cv->player = (s32)params[0];
        status = CRAFTST_PLAYER;
    }
    Craft_PlaceAtStart(cv, NULL);
    d->init(vars, (s32)params[0], status);
    return vars;
}

// MSG_CREATE, second half: weapons, trails, object lists, shadow, engine sound and glow objects.
static inline void Craft_HandleCreateTail(GameObj* obj, CraftVars* cv, const CraftDesc* d)
{
    if (d->afterInit)
        d->afterInit();
    cv->secondaryType = Secondary_SetupFromProfile(0);
    Trails_Create(cv, 0, d->trailParams);
    List_Insert(g_ObjListIds[OBJLIST_PLAYER], obj);
    List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
    cv->shadow = Shadow_Create(d->shadowW, d->shadowL, d->shadowType);
    u16 soundParams[2] = {obj->id, cv->craftType};
#ifdef RE_ENHANCEMENTS
    if (cv->craftType == CRAFT_TIE) {
        soundParams[1] = tie_Variant()->soundCraft | tie_Variant()->soundFlags;
        if (tie_Variant() == tie_VariantInfo(TIEV_CLOUD_CAR))
            soundParams[1] |= ENGINE_SOUND_CLOUD_CAR;
    }
#ifdef RE_SLAVE1
    if (cv->craftType == CRAFT_NABOO && g_Slave1Selected)
        soundParams[1] |= ENGINE_SOUND_SLAVE1;
#endif
#endif
    Obj_Create(((void*)(EngineSound_Handler)), soundParams, OBJF_SMALL_MEM, 100);
    Obj_Create(((void*)(Glow_Handler)), &obj->id, OBJF_SMALL_MEM, 100);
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
static inline void Craft_HandleDraw(CraftVars* cv, DrawMsgArgs* args)
{
    Model_ReleaseSphereSlot(cv->inst);
    if (cv->statusFlags & CRAFTST_HIDDEN)
        return;
    if (Viewport_Camera(cv->player)->mode != CAMMODE_COCKPIT) {
        Model_Draw(args->view, cv->inst, &cv->body.frame, 1.0f);
        if (!(cv->statusFlags & CRAFTST_NO_SHADOW))
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &cv->body.frame, cv->shadow);
    }
    vr_ShipCamera(1);                      // the reticle is placed for the ship's own camera
    Craft_DrawHud(0, args, &cv->body.frame);
    vr_ShipCamera(0);
    vr_NoteReticle();
}

static inline void Craft_HandleHit(CraftVars* cv, ObjHitMsg* hit)
{
    Craft_OnHit(cv, hit);
    if ((u16)hit->sourceId != NODE_NIL)
        Obj_Delete((u16)hit->sourceId);
}

// MSG_RESET: respawn at the last position, invulnerable for 2 s.
static inline void Craft_HandleReset(void* vars, CraftVars* cv, const CraftDesc* d)
{
    cv->statusFlags &= ~CRAFTST_EXPLODED;
    cv->statusFlags |= CRAFTST_INVULN;
    cv->invulnTimer = 2.0f;
    Craft_PlaceAtStart(cv, &cv->body.frame.pos.x);
    d->init(vars, cv->player, CRAFTST_INVULN);
    Secondary_ResetAll();
    Trails_Reset(0);
}

// The whole handler for the craft without extras. Always returns 1.
static inline s32 Craft_HandleMsg(GameObj* obj, s16 msg, void* data, const CraftDesc* d)
{
    void* vars = obj->data;
    if (msg != MSG_DESTROY && (g_LoopFlags & LOOP_CUTSCENE_CAM))
        return 1;
    switch (msg) {
    case MSG_CREATE: {
        vars = Craft_HandleCreate(obj, ((f32*)(data)), d);
        Craft_HandleCreateTail(obj, Player_Craft((s32) * ((f32*)(data))), d);
        break;
    }
    case MSG_DESTROY:
        Craft_HandleDestroy(Player_Craft(*((s32*)(vars))), d->freeOrder);
        break;
    case MSG_UPDATE:
        d->control(vars, *((f32*)(data)));
        d->update(vars, *((f32*)(data)));
        break;
    case MSG_DRAW:
        Craft_HandleDraw(Player_Craft(*((s32*)(vars))), data);
        break;
    case MSG_HIT:
        Craft_HandleHit(Player_Craft(*((s32*)(vars))), ((ObjHitMsg*)(data)));
        break;
    case MSG_RESET:
        Craft_HandleReset(vars, Player_Craft(*((s32*)(vars))), d);
        break;
    }
    return 1;
}
