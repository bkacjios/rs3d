// Projectile spawning (src/weapons/weapons.c, 0x004c3d33..). Decompiled from ROGUE SQUADRON.EXE
// v1.0 and checked against the disassembly. See docs/sim.md "Weapons".
#include "simulation/extern.h"
#include "simulation/sim.h"

// Creation record of a projectile object (MSG_CREATE data of Laser/Bomb/Missile_Handler).
struct ProjectileParams {
    f32 size[3];        // +0x00 params * 0.25, or a per-type default
    ObjFrame* frame;    // +0x0c launch frame (bombs: an ObjBody, the velocity follows the frame)
    f32 speed;          // +0x10
    s32 type;           // +0x14 projectile type 0..14
    s16 ownerId;        // +0x18
    u16 flags;          // +0x1a 1 for player lasers [I]
    u16 damage;         // +0x1c
    u16 pad;
};
static_assert(sizeof(ProjectileParams) == 0x20, "ProjectileParams size");

// Damage per difficulty (u16[4] blocks): +0x00 default, +0x08 type 6, +0x10 bombs (8, 9),
// +0x18 missiles (10, 11, 14), +0x20 type 12, +0x28 type 13, +0x38 default for player 0's shots.
#define g_WeaponDamage    RE_GLOBAL(0x0064C478, u16*)
#define g_Difficulty      RE_GLOBAL(0x00705508, u32)
#define g_AudioDataStatic RE_GLOBAL(0x007041CF, u8)    // audio g_audioDataStatic; when set no shot is counted
#define g_PlayerShotCount RE_GLOBAL(0x007041D4, s32)   // shots fired by player 0 (mission stats) [I]

RE_FUNC(0x004D9D7D, u16, __cdecl, Player_GetObjId, (s32 player));
RE_FUNC(0x0048AEEF, void, __cdecl, Speech_Stub, (s32 id));   // empty; called with 0xfa
RE_FUNC(0x004C418F, s32, __cdecl, Laser_Handler, (GameObj* obj, s16 msg, void* data));
RE_FUNC(0x004C56D3, s32, __cdecl, Bomb_Handler, (GameObj* obj, s16 msg, void* data));
RE_FUNC(0x004C6630, s32, __cdecl, Missile_Handler, (GameObj* obj, s16 msg, void* data));

static inline u16 Weapon_Damage(u32 offset)
{
    return *reinterpret_cast<u16*>(reinterpret_cast<u8*>(g_WeaponDamage) + offset + g_Difficulty * 2);
}

static inline void Weapon_ScaleParams(ProjectileParams* p, const f32* params)
{
    p->size[0] = params[0] * 0.25f;
    p->size[1] = params[1] * 0.25f;
    p->size[2] = params[2] * 0.25f;
}

static inline void Weapon_SetSize(ProjectileParams* p, f32 s)
{
    p->size[2] = s;
    p->size[1] = s;
    p->size[0] = s;
}

// 0x004c3d33: creates a projectile object and returns its id (the original returns it in AX).
// Types: 0 player laser, 1, 4, 5 lasers (other priorities), 8, 9 bombs, 10, 11, 13, 14
// missiles, 12 charged blast (laser handler), others lasers. damage = table * damageScale.
s32 __cdecl Weapon_Fire(s32 type, s16 ownerId, ObjFrame* frame, const f32* params, u16 flags, f32 speed,
                        f32 damageScale)
{
    ProjectileParams p;
    if (!g_AudioDataStatic && (u16)ownerId == Player_GetObjId(0))
        g_PlayerShotCount = g_PlayerShotCount + 1;
    p.speed = speed;
    p.frame = frame;
    p.type = type;
    p.ownerId = ownerId;
    p.flags = flags;

    bool generic = false;   // default damage, size from params
    switch (type) {
    case 2: case 3: case 4: case 5:
        if (!g_AudioDataStatic)
            Speech_Stub(0xfa);
        generic = true;
        break;
    case 6:
        if (!g_AudioDataStatic)
            Speech_Stub(0xfa);
        Weapon_ScaleParams(&p, params);
        p.damage = Weapon_Damage(0x08);
        break;
    case 9:
        if (!g_AudioDataStatic)
            Speech_Stub(0xfa);
        // fall through
    case 8:
        p.damage = Weapon_Damage(0x10);
        Weapon_SetSize(&p, 0.1f);
        break;
    case 11:
        if (!g_AudioDataStatic)
            Speech_Stub(0xfa);
        // fall through
    case 10:
        p.damage = Weapon_Damage(0x18);
        Weapon_SetSize(&p, 0.25f);
        break;
    case 12:
        p.damage = Weapon_Damage(0x20);
        if (params)
            Weapon_ScaleParams(&p, params);
        else
            Weapon_SetSize(&p, 0.25f);
        break;
    case 13:
        p.damage = Weapon_Damage(0x28);
        Weapon_SetSize(&p, 0.25f);
        break;
    case 14:
        p.damage = Weapon_Damage(0x18);
        Weapon_ScaleParams(&p, params);
        break;
    default:
        generic = true;
        break;
    }
    if (generic) {
        if ((u16)ownerId == Player_GetObjId(0))
            p.damage = Weapon_Damage(0x38);
        else
            p.damage = Weapon_Damage(0x00);
        if (params)
            Weapon_ScaleParams(&p, params);
        else
            Weapon_SetSize(&p, 0.25f);
    }
    p.damage = (u16)(s32)((f32)p.damage * damageScale);

    u16 id;
    switch (type) {
    case 1:
        id = Obj_Create(reinterpret_cast<void*>(Laser_Handler), &p, 4, 0x23);
        break;
    case 4: case 5:
        id = Obj_Create(reinterpret_cast<void*>(Laser_Handler), &p, 4, 0xc);
        break;
    case 8:
        id = Obj_Create(reinterpret_cast<void*>(Bomb_Handler), &p, 4, 0x23);
        break;
    case 9:
        id = Obj_Create(reinterpret_cast<void*>(Bomb_Handler), &p, 4, 0xc);
        break;
    case 10: case 13: case 14:
        id = Obj_Create(reinterpret_cast<void*>(Missile_Handler), &p, 2, 0x23);
        break;
    case 11:
        id = Obj_Create(reinterpret_cast<void*>(Missile_Handler), &p, 2, 0xc);
        break;
    case 12:
        id = Obj_Create(reinterpret_cast<void*>(Laser_Handler), &p, 2, 0x23);
        break;
    default:
        // The player's laser (type 0) is created ahead of the AI shots.
        id = Obj_Create(reinterpret_cast<void*>(Laser_Handler), &p, 2, type != 0 ? 0xc : 0x23);
        break;
    }
    if (id == 0xffff)
        Assert_Fail("tmp_id != NODE_NIL", "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\weapons.c", 0x500);
    return id;
}
RE_HOOK(0x004C3D33, Weapon_Fire);
