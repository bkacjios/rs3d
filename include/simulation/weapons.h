// simulation: projectile objects of src/weapons/weapons.c (Weapon_Fire, Laser/Bomb/Missile_Handler).
// Layouts read from the handlers; see docs/sim.md "Weapons".
#pragma once
#include "simulation/craft_obj.h"

// Creation record of a projectile object (MSG_CREATE data of Laser/Bomb/Missile_Handler).
typedef struct ProjectileParams ProjectileParams;
struct ProjectileParams {
    f32 size[3];        // +0x00 params * 0.25, or a per-type default
    ObjFrame* frame;    // +0x0c launch frame, read as an ObjBody (0x30 bytes are copied)
    f32 speed;          // +0x10
    s32 type;           // +0x14 projectile type 0..14 (the laser handler masks it with 0x1f)
    s16 ownerId;        // +0x18
    u16 flags;          // +0x1a lasers: nonzero = carries a dynamic light
    u16 damage;         // +0x1c
    u16 pad;
};
_Static_assert(sizeof(ProjectileParams) == 0x20, "ProjectileParams size");

// Laser bolt variables (obj->mem). Homing types (1, 4, 5) get a 0x108-byte gsys_malloc block,
// the others use the object's own 0x100-byte block and never touch +0xe8...
enum LaserTypeBits {
    LASER_TYPE_MASK     = 0x1f,
    LASER_EXPLODE_AT_END = 0x40,    // end of life is an impact (MSG 10 kind 2, mode 1)
    LASER_NO_GROUND     = 0x80,     // no terrain test (MSG 10 kind 2, mode != 0)
};
typedef enum LaserTypeBits LaserTypeBits;
typedef struct LaserVars LaserVars;
struct LaserVars {
    u8 inst[0x9c];      // +0x00 single-object ModelInst (Model_CreateSingleInst); matrix at +0x28
    ObjBody body;       // +0x9c frame (obj->frame points here) and velocity
    HalVec3 size;       // +0xcc model scale; size.z also pushes the start point forward
    f32 age;            // +0xd8 seconds
    f32 lifetime;       // +0xdc 1.5 s, 1.875 s for the player's shots
    u16 ownerId;        // +0xe0
    u16 lightId;        // +0xe2 dynamic light object (Shockwave_Handler) or 0xffff
    u16 damage;         // +0xe4
    u8 type;            // +0xe6 LaserTypeBits
    u8 soundSlot;       // +0xe7 index into g_LaserEmitters or 0xff
    // homing (types 1, 4, 5)
    HalVec3 homeDir;    // +0xe8 direction when homing started
    f32 homeSpeed;      // +0xf4 launch speed
    f32 homeCone;       // +0xf8 cos of the cone half angle; homing stops outside it
    f32 homeRate;       // +0xfc turn rate in degrees per 1/30 s
    u16 targetList;     // +0x100 list holding the target (List_Create) or 0xffff
    u16 targetNode;     // +0x102 node of the target in targetList
    u8 homing;          // +0x104
    u8 pad_105[3];
};
_Static_assert(sizeof(LaserVars) == 0x108, "LaserVars size");

// MSG 10 (weapon modifier) data, sent by the craft secondary code and the mission scripts [I].
typedef struct LaserModifyMsg LaserModifyMsg;
struct LaserModifyMsg {
    s16 kind;           // +0x00 0 home on target, 1 scale damage, 2 set range / end mode
    u16 targetId;       // +0x02 kind 0
    u8 pad_04[8];
    f32 turnRate;       // +0x0c kind 0: degrees per 1/30 s
    f32 coneDeg;        // +0x10 kind 0: cone half angle (0 = no homing)
    u8 pad_14[4];
    f32 value;          // +0x18 kind 1: damage factor; kind 2: range (0 = keep lifetime)
    u8 mode;            // +0x1c kind 2: 0 none, 1 explode at end + no ground test, else no ground test
};

// Dynamic light parameters (Shockwave_Handler MSG_CREATE and MSG 0x1000; the handler is the
// DLIGHT object of the world code, despite its name).
typedef struct DLightParams DLightParams;
struct DLightParams {
    HalVec3 pos;        // +0x00
    f32 radius;         // +0x0c
    u16 flags;          // +0x10 1 position, 2 colour, 0x100 colour from the palette below
    u16 pad;
    void* palette;      // +0x14 4-byte RGB entries
    u8 colour;          // +0x18 palette index
    u8 colour2;         // +0x19
    u8 pad_1a[2];
    f32 fadeTime;       // +0x1c
};

// Camera-facing sprite record (0x30 bytes) of bombs and explosions.c effects, linked into the
// view's sprite list (DrawMsgArgs +0x48 -> +0x20) by the MSG_DRAW handlers.
typedef struct ViewSprite ViewSprite;
struct ViewSprite {
    ViewSprite* next;   // +0x00
    ViewSprite* prev;   // +0x04
    s16 x, y, z;        // +0x08 position relative to the camera, * 256
    u16 pad_0e;
    u16 flags;          // +0x10 0x300 (0x100 explosions); | rand() & 0x1c00 for the effects
    u16 sprite;         // +0x12 g_BombSpriteId
    u8 unk_14[0xc];
    f32 width;          // +0x20
    f32 height;         // +0x24
    u16 unk_28;
    u16 unk_2a;
    u8 rgba[4];         // +0x2c colour; [3] alpha
};
_Static_assert(sizeof(ViewSprite) == 0x30, "ViewSprite size");

// Bomb variables (gsys_malloc'd, 0xdc bytes): the bomb and two trailing glow sprites.
typedef struct BombVars BombVars;
struct BombVars {
    ViewSprite sprite[3];   // +0x00 [0] bomb, [1], [2] trail (alpha 0xc0, 0x60; 1.1x, 1.2x size)
    HalVec3 pos;        // +0x90
    HalVec3 trail[2];   // +0x9c each follows the one before by 10 % per frame
    HalVec3 vel;        // +0xb4 y grows by 12 per second (y points down)
    f32 scale[3];       // +0xc0 size[0] (not read again)
    f32 age;            // +0xcc stays 0: the owner can never be hit
    f32 radius;         // +0xd0 blast radius, 2.5 (MSG 10 kind 6 sets it)
    u16 ownerId;        // +0xd4
    u16 damage;         // +0xd6
    u8 type;            // +0xd8 8 or 9
    u8 exploded;        // +0xd9 MSG_DESTROY plays the explosion
    u8 pad_da[2];
};
_Static_assert(sizeof(BombVars) == 0xdc, "BombVars size");

// Missile / torpedo variables (obj->mem, 0xc4 of the 0x100-byte block), wpn_missile.c.
typedef struct MissileVars MissileVars;
struct MissileVars {
    ModelInst* inst;    // +0x00 Model_CreateInst(g_ProjectileModelNames[type])
    ObjBody body;       // +0x04 obj->frame points here
    HalVec3 scale;      // +0x34 ProjectileParams.size
    f32 age;            // +0x40
    u16 ownerId;        // +0x44
    u16 lightId;        // +0x46 dynamic light (Shockwave_Handler) or 0xffff
    u16 damage;         // +0x48
    s16 type;           // +0x4a 10, 11 missiles, 13 proton torpedo, 14 cluster missile
    u16 targetList;     // +0x4c
    u16 targetNode;     // +0x4e
    s8 homing;          // +0x50 steering toward the target
    s8 hasTarget;       // +0x51 MSG 10 kind 0 gave a target; homing starts at homeDelay
    s8 burnedOut;       // +0x52 motor off: Missile_Turn only
    s8 avoidGround;     // +0x53 Missile_Steer pulls up near the ground; MSG 10 kind 0 +0x14 (0 or 1),
                        //       cleared within 4 units of the target
    f32 burnTime;       // +0x54 3 s (cluster: 0.2 s, attract mode 0.8 s, target set: 12 s or given)
    f32 speed;          // +0x58 launch speed; grows by accel every frame up to maxSpeed
    f32 accel;          // +0x5c grows by 0.4 every frame (Missile_Steer, Missile_Turn); 0 at burn-out
    f32 steerTimer;     // +0x60 Missile_Steer turns when it runs out
    f32 steerInterval;  // +0x64 steerTimer reload; MSG 10 kind 0 +0x04
    f32 turnRate;       // +0x68 degrees per 1/30 s; 5; MSG 10 kind 0 +0x10 when >= 0
    f32 maxSpeed;       // +0x6c 5; MSG 10 kind 0 +0x0c when > 0, kind 3
    f32 homeDelay;      // +0x70 0.2 s; MSG 10 kind 4
    f32 soundTimer;     // +0x74 Missile_UpdateSound: next fly-by sound
    s16 trailId;        // +0x78 smoke trail (Sfx_CreateTrail)
    u8 targetIsPlayer;  // +0x7a
    u8 soundOn;         // +0x7b engine sound emitter below is active
    u8 emitter[0x44];   // +0x7c MusyX emitter of the engine sound
    u8 soundSlot;       // +0xc0 index into g_MissileEmitters or 0xff
    u8 splits;          // +0xc1 cluster missile: Missile_Split at burn-out
    u8 unk_c2;          // +0xc2 MSG 10 kind 5
    u8 passTarget;      // +0xc3 MSG 10 kind 0 on a cluster missile: Missile_Split aims the parts
};
_Static_assert(sizeof(MissileVars) == 0xc4, "MissileVars size");

// ---- globals ---------------------------------------------------------------------------------
#define g_LaserEmitters      RE_ARRAY(0x0064C4A8, u8)      // 4 MusyX emitters, 0x44 bytes each
#define g_LaserEmitterFree   RE_ARRAY(0x0064C474, u8)      // stack of free emitter slots
#define g_LaserEmitterCount  RE_GLOBAL(0x0064C460, u8)     // free slots on the stack
#define g_LaserModels        RE_ARRAY(0x0064C5B8, ModelDef*) // per projectile type
#define g_LaserProbePhase    RE_GLOBAL(0x0064C5F4, u8)     // 0..2, spreads the hit tests
#define g_PlayerHitCount     RE_GLOBAL(0x007041D8, s32)    // player 0 shots that hit (stats) [I]
#define g_RenderFrameCount   RE_GLOBAL(0x00704FE4, u32)
#define g_ListenerPos        RE_GLOBAL(0x00707A80, HalVec3) // camera position (Audio_UpdateListener)
#define g_LightPalette       RE_GLOBAL(0x00704070, void*)
#define g_BombSpriteId       RE_GLOBAL(0x0064C5F8, u16)
#define g_AudioDataStatic    RE_GLOBAL(0x007041CF, u8)     // audio g_audioDataStatic: no stats when set
#define g_MissileEmitters    RE_ARRAY(0x0064C608, u8)      // 4 MusyX emitters, 0x44 bytes each
#define g_MissileEmitterFree RE_ARRAY(0x0064C718, u8)
#define g_MissileEmitterCount RE_GLOBAL(0x0064C600, u8)
#define g_ProjectileModelNames RE_ARRAY(0x00601CE0, const char*) // per type: red_laser, ..., ph_torp
#define g_MissileLod         RE_ARRAY(0x00601FB0, f32)     // {2, 0, 0.5, 0.5}
#define g_ParticleColours    RE_GLOBAL(0x00704CC8, u8*)    // trail colour tables (+0x140...)
#define g_CurrentLevel       RE_GLOBAL(0x00704264, u32)
#define g_LaserLodPlayer     RE_ARRAY(0x00601D28, f32)     // {2, 4}
#define g_LaserLodOther      RE_ARRAY(0x00601D20, f32)     // {0.7, 1.2}
#define g_LaserWorldUp       RE_GLOBAL(0x00601D30, HalVec3) // (0, 1, 0)
#define g_LaserLightColour   RE_ARRAY(0x00601CD0, u8)      // palette index per type

// ---- callees ---------------------------------------------------------------------------------
RE_FUNC(0x00470B6F, ModelInst*, __cdecl, Model_CreateSingleInst, (ModelDef* def, void* buf));
RE_FUNC(0x00466142, void, __cdecl, Object_GetCenter, (void* inst, HalVec3* out));
// Nearest object of `list` (not ignoreId) hit by the sweep pos..pos + vel * lead (fraction in
// out->unk_18, only fractions < 2 count); *out holds the last model hit. 0xffff = none.
u16 __cdecl Weapon_FindTargetAhead(ObjBody* src, f32 lead, u16 ignoreId, u16 list, WorldHit* out);
RE_FUNC(0x004D40E1, s32, __cdecl, Shockwave_Handler, (GameObj* obj, s16 msg, void* data));
// audio. The laser pushes a 4th argument (0) that the callee does not read. Returns 1 when the
// ground was water-like (the impact sound changes) [I].
RE_FUNC(0x004839D9, s32, __cdecl, Sfx_SpawnGroundImpact, (HalVec3* pos, HalVec3* dir, s16 ownerId, s32 unused));

RE_FUNC(0x00484EA2, void, __cdecl, Sfx_SpawnBigExplosion, (HalVec3* pos, f32 scale));   // audio
// renderer (hal_misc.cpp), __fastcall: nonzero when the sphere is in the view frustum.
RE_FUNC(0x00569100, u32, __fastcall, hal_SphereInView, (void* camera, HalMatrix* m, HalVec3* center, f32 radius,
        f32* outDepth));

// Nearest object of `list` (not selfId / ignoreId) touched during dt; 0xffff = none [I].
u16 __cdecl Weapon_FindTargetNear(ObjBody* src, u16 selfId, f32 dt, u16 ignoreId, u16 list, WorldHit* out);
RE_FUNC(0x004D9D56, u32, __cdecl, Player_GetCraftType, (s32 player));   // cv+0x290: craft type 0..8
// audio: smoke trail following parentObj; 7 arguments at the missile call site.
RE_FUNC(0x0047FFA3, s16, __cdecl, Sfx_CreateTrail,
        (u16 parentObj, f32 width, s16 count, HalVec3* offset, void* colours, s32 a, s32 b));
RE_FUNC(0x00481352, void, __cdecl, Sfx_KillTrail, (s16 trailObj));
// wpn_missile.c helpers (decompiled)
void __cdecl Missile_StopSound(MissileVars* v);
void __cdecl Missile_PlaySound(MissileVars* v);
void __cdecl Missile_UpdateSound(MissileVars* v, f32 dist, f32 dt);
void __cdecl Missile_Steer(MissileVars* v, ObjBody* target, f32 dt);
void __cdecl Missile_Turn(MissileVars* v, f32 dt);
u8 __cdecl Missile_Split(MissileVars* v, f32 dt);
s32 __cdecl Missile_PickTarget(ObjFrame* frame, s32 max, f32 range, f32 coneDeg, u16* out);
void __cdecl Missile_InitSlots(void);

// ---- decompiled (src/weapons/weapons.cpp) ----------------------------------------------------
s32 __cdecl Laser_Handler(GameObj* obj, s16 msg, void* data);
void __cdecl Laser_Home(LaserVars* v, f32 dt);
s32 __cdecl Bomb_Handler(GameObj* obj, s16 msg, void* data);
void __cdecl Bomb_DamageArea(BombVars* v, u16 ignoreId);
s32 __cdecl Missile_Handler(GameObj* obj, s16 msg, void* data);

// ---- decompiled (src/weapons/explosions.c) ---------------------------------------------------
void __cdecl Explosion_SpawnSmall(HalVec3* pos);
void __cdecl Explosion_Spawn(HalVec3* pos, f32 scale);
void __cdecl Fireball_Spawn(HalVec3* pos, f32 size);
void __cdecl Fireball_SpawnEx(HalVec3* pos, f32 size, f32 growth, const u8* colour);
void __cdecl Flash_Spawn(HalVec3* pos, f32 size, const u8* rgba);
void __cdecl Explosion_LoadTextures(void);
// src/weapons/weapons.c
void __cdecl Shockwave_Spawn(HalVec3* pos);
void __cdecl Shockwave_SpawnType(HalVec3* pos, s8 type);

// MSG_DRAW: places a sprite at pos relative to the camera (DrawMsgArgs +0x18, * 256) and pushes
// it on the view's sprite list (DrawMsgArgs +0x48 -> +0x20).
static inline void View_PushSprite(ViewSprite* s, const HalVec3* pos, u8* args)
{
    const f32* cam = (const f32*)(args + 0x18);
    ViewSprite** head = (ViewSprite**)(*(u8**)(args + 0x48) + 0x20);
    s->x = (s16)(s32)((pos->x - cam[0]) * 256.0f);
    s->y = (s16)(s32)((pos->y - cam[1]) * 256.0f);
    s->z = (s16)(s32)((pos->z - cam[2]) * 256.0f);
    s->next = *head;
    if (s->next)
        s->next->prev = s;
    s->prev = NULL;
    *head = s;
}
