// T-16 Skyhopper handler (funcmap t16.c, 0x0041c780..).
#include "craft/craft_fire.h"
#include "craft/craft_tuning.h"
#include "main/sim.h"

typedef struct T16Vars T16Vars;
struct T16Vars {
    s32 player;            // +0x00
    f32 speedScale;        // +0x04 reset to 1 each frame by T16_Control
};

// 0x0041ca09: same code as Falcon_Control with the T-16 literals: speed 1.875 .. 6.0, cruise 3.0,
// steps 0.3, 0.6 per second of boost held, camera 0.375.
void __cdecl T16_Control(T16Vars* vars, f32 dt)
{
    static const ScaledThrottle k = {0.375f, 0.3f, 0.375f, 1.875f, 0.6f, 3.0f, 6.0f, 4.125f, true};
    Craft_ControlScaled(Player_Craft(vars->player), vars->player, &vars->speedScale, dt, &k);
}
RE_HOOK(0x0041CA09, T16_Control);

void __cdecl T16_FireLasers(T16Vars* vars, u32 gun);

// 0x0041cf00: lasers (alternating guns, 0.3 s apart), secondary, fire mode, trails.
void __cdecl T16_Update(T16Vars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    if (Craft_IsPlayerControlled(cv)) {
        if (Craft_LaserTrigger(cv, vars->player, dt)) {
            cv->refireTimer += cv->refireDelay;
            T16_FireLasers(vars, cv->gunIndex);
            cv->gunIndex ^= 1;
        }
        Craft_UpdateSecondary(cv, vars->player, dt);
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE)) {
            cv->fireMode = (cv->fireMode + 1) & 3;
            cv->gunIndex = 0;
        }
    }
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x0041CF00, T16_Update);

void __cdecl T16_Init(T16Vars* vars, s32 player, u16 status);

// 0x0041d0a8: player T16 object (vars 0x8 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl T16_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        sizeof(T16Vars), "t16", "tv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\t16.c", 438, 447,
        ((void*)(RE_ADDR(0x005E9E28))), 0.25f, 0.25f, 6, FREE_CIFR_FIRST,
        ((void (__cdecl*)(void*, s32, u16))(T16_Init)), ((void (__cdecl*)(void*, f32))(T16_Control)), ((void (__cdecl*)(void*, f32))(T16_Update)), NULL,
    };
    return Craft_HandleMsg(obj, msg, data, &d);
}
RE_HOOK(0x0041D0A8, T16_Handler);

// 0x0041ce38: one laser from locator "a_b" (sub gun & 1). The new laser gets message 10 with
// {1, ..., +0x18: 0.7} [I], then the gun sound.
void __cdecl T16_FireLasers(T16Vars* vars, u32 gun)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    Craft_GunLocator(cv, "a_b", gun & 1, &shot);
    s32 id = Weapon_Fire(SHOT_LASER, cv->objId, &shot, ((const void*)(RE_ADDR(0x005E9E30))), 1, 12.5f, cv->damageScale);
    struct {
        u16 kind;          // 1
        u8 unk_02[0x16];   // left uninitialised by the original
        f32 value;         // +0x18 0.7
    } m;
    m.kind = SHOTMOD_DAMAGE;
    m.value = 0.7f;
    msg_SendToList((u16)id, MSG_MODIFY_SHOT, &m);
    FF_PlayEffect(8, -1, -1, -1, 0);
    sndAddEmitter(NULL, &shot.pos, &cv->body.vel, 20.0f, 0.2f, 0, 0x31, 0x64, 0x32);
}
RE_HOOK(0x0041CE38, T16_FireLasers);
static const CraftTuning kT16Tuning = {
    .speed = 3.0f,
    .accelStep = 0.2f,
    .decelStep = 0.1f,
    .turnScale = 1.8f,
    .bankTurnGain = 2.0f,
    .unk_104 = 15.0f,
    .hoverHeight = 10.0f,
    .rollGain = -30.0f,
    .pitchGain = -35.0f,
    .yawGain = 30.0f,
    .bankLimit = 60.0f,
    .pitchLimit = 180.0f,
    .pitchRecoverRate = 0.75f,
    .levelRate = 2.0f,
    .hitRollKick = 20.0f,
    .rollImpulseDecay = 10.0f,
    .unk_144 = 60.0f,
    .hitPitchKick = 10.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 40.0f,
    .deadzoneX = 0.1f,
    .deadzoneY = 0.1f,
    .refireTimer = 0.0f,
    .refireDelay = 0.3f,
    .refireDelayMulti = 0.5f,
    .unk_170 = 0.0f,
    .unk_174 = 0.3f,
};

// 0x0041c780: T-16 setup: tuning, shields 80, throttle 1.875 .. 6.0.
void __cdecl T16_Init(T16Vars* vars, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&vars->player, player, status, CRAFT_T16, 80);
    Craft_ApplyTuning(cv, &kT16Tuning, true);
    vars->speedScale = 1.0f;
    Ctrl_SetActionHeldTime(vars->player, ACT_BOOST, 0);
    Craft_InitSpeed(1.875f, 3.0f, 6.0f, 0.375f, 0.3f, 0.6f, cv);
}
RE_HOOK(0x0041C780, T16_Init);
