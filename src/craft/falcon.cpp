// Millennium Falcon handler (funcmap falcon.c, 0x00416690..).
#include "simulation/craft_fire.h"
#include "simulation/craft_tuning.h"
#include "simulation/sim.h"

struct FalconVars {
    s32 player;            // +0x00
    f32 speedScale;        // +0x04 throttle limit multiplier; Falcon_Control resets it to 1 each frame
};

// 0x0041692f: A-wing-like throttle (2.25 .. 5.625, cruise 3.0, steps 0.09375) scaled by
// speedScale, plus 0.1875 per second of boost held. The camera sits further back (0.65625).
void __cdecl Falcon_Control(FalconVars* vars, f32 dt)
{
    static const ScaledThrottle k = {0.65625f, 0.09375f, 0.65625f, 2.25f, 0.1875f, 3.0f, 5.625f, 3.375f, true};
    Craft_ControlScaled(Player_Craft(vars->player), vars->player, &vars->speedScale, dt, k);
}
RE_HOOK(0x0041692F, Falcon_Control);

void __cdecl Falcon_FireLasers(FalconVars* vars, u32 gun);
RE_FUNC(0x00417244, void, __cdecl, Falcon_AimTurrets, (CraftVars* cv, FalconVars* vars, f32 dt));

// 0x004176c6: the T-16 weapon update (the gun index is passed as a byte), then the turrets.
void __cdecl Falcon_Update(FalconVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    if (Craft_IsPlayerControlled(cv)) {
        if (Craft_LaserTrigger(cv, vars->player, dt)) {
            cv->refireTimer += cv->refireDelay;
            Falcon_FireLasers(vars, (u8)cv->gunIndex);
            cv->gunIndex ^= 1;
        }
        Craft_UpdateSecondary(cv, vars->player, dt);
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE)) {
            cv->fireMode = (cv->fireMode + 1) & 3;
            cv->gunIndex = 0;
        }
    }
    Falcon_AimTurrets(cv, vars, dt);
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x004176C6, Falcon_Update);

void __cdecl Falcon_Init(FalconVars* vars, s32 player, u16 status);

// 0x0041787f: player Falcon object (vars 0xc4 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Falcon_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        0xc4, "falcon", "fv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\falcon.c", 621, 630,
        reinterpret_cast<void*>(0x00646140), 0.6125f, 0.6125f, 5, FREE_ATTACHED_FIRST,
        reinterpret_cast<void (__cdecl*)(void*, s32, u16)>(Falcon_Init), reinterpret_cast<void (__cdecl*)(void*, f32)>(Falcon_Control), reinterpret_cast<void (__cdecl*)(void*, f32)>(Falcon_Update), nullptr,
    };
    return Craft_HandleMsg(obj, msg, data, d);
}
RE_HOOK(0x0041787F, Falcon_Handler);

RE_FUNC(0x0040E5F2, s32, __cdecl, Craft_SayOnce, (s32 line, u16 prio));

// 0x00416d5e: a pair of lasers from the gun pair `gun` (locator "a_b" or "c_d", table 0x5e9740),
// sub 0 then sub 1, plus the gun sound and a comment line (0x28c on level 15, 0x133 elsewhere).
void __cdecl Falcon_FireLasers(FalconVars* vars, u32 gun)
{
    CraftVars* cv = Player_Craft(vars->player);
    char* name = reinterpret_cast<char**>(0x005E9740)[gun & 0xff];
    ObjFrame shot;
    HalMatrix mtx;
    Model_GetLocator(cv->inst, name, 0, &shot, &mtx, 0);
    Weapon_Fire(0, cv->objId, &shot, reinterpret_cast<const void*>(0x005E9748), 1, 12.5f);
    Model_GetLocator(cv->inst, name, 1, &shot, &mtx, 1);
    Weapon_Fire(0, cv->objId, &shot, reinterpret_cast<const void*>(0x005E9748), 1, 12.5f);
    FF_PlayEffect(8, -1, -1, -1, 0);
    sndAddEmitter(nullptr, &shot.pos, &cv->body.vel, 20.0f, 0.2f, 0, 0x2f, 0x6e, 0x3c);
    Craft_SayOnce((g_GameLevel != 0xf ? (s32)0xFFFFFEA7 : 0) + 0x28c, 9);
}
RE_HOOK(0x00416D5E, Falcon_FireLasers);
static const CraftTuning kFalconTuning = {
    .speed = 3.0f,
    .accelStep = 0.0625f,
    .decelStep = 0.03125f,
    .turnScale = 1.3f,
    .bankTurnGain = 2.0f,
    .unk_104 = 15.0f,
    .hoverHeight = 10.0f,
    .rollGain = -30.0f,
    .pitchGain = -45.0f,
    .yawGain = 40.0f,
    .bankLimit = 60.0f,
    .pitchLimit = 180.0f,
    .pitchRecoverRate = 0.75f,
    .levelRate = 2.0f,
    .unk_138 = 20.0f,
    .rollImpulseDecay = 10.0f,
    .unk_144 = 60.0f,
    .unk_148 = 10.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 40.0f,
    .deadzoneX = 0.1f,
    .deadzoneY = 0.1f,
    .refireTimer = 0.0f,
    .refireDelay = 0.1f,
    .unk_168 = 0.5f,
    .unk_170 = 0.0f,
    .unk_174 = 0.1f,
};

RE_FUNC(0x00416F79, void, __cdecl, Falcon_FindNodes, (FalconVars* vars));

// 0x00416690: Falcon setup: tuning, shields 400, turret nodes, throttle 2.25 .. 5.625.
void __cdecl Falcon_Init(FalconVars* vars, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&vars->player, player, status, 5, 400);
    Craft_ApplyTuning(cv, kFalconTuning);
    vars->speedScale = 1.0f;
    Ctrl_SetActionHeldTime(vars->player, ACT_BOOST, 0);
    Falcon_FindNodes(vars);
    Craft_InitSpeed(2.25f, 3.0f, 5.625f, 0.65625f, 0.09375f, 0.1875f, cv);
}
RE_HOOK(0x00416690, Falcon_Init);
