// TIE Interceptor handler (funcmap interceptor.c, 0x00417d30..).
#include "craft/craft_fire.h"
#include "craft/craft_tuning.h"
#include "main/sim.h"
#ifdef RE_ENHANCEMENTS
#include "craft/tie_variants.h"
#include "craft/tie_advanced.h"
#include "craft/cockpit_view.h"
#include "main/game.h"
#include "main/renderfx.h"

// ---- the variants (not in the original) ----
u8 g_TieVariant;

static const TieVariant kVariants[TIEV_COUNT] = {
    // The interceptor's flight and gun values are the ones in the functions below, not these.
    [TIEV_INTERCEPTOR] = {.package = "imp_stuff/tieinter", .model = "tie_inter", .shields = 50, .damage = 1.0f, .secondary = -1, .ammo = 8, .guns = 4,
        .shot = SHOT_LASER_GREEN, .soundCraft = CRAFT_TIE, .shadowType = SHADOW_TIE, .shadowW = 0.125f, .shadowL = 0.125f,
        .turnScale = 1.6f, .refire = 0.08f, .refireAll = 0.32f,
        .throttle = &(const ScaledThrottle){0.375f, 0.225f, 0.375f, 2.25f, 0.45f, 3.375f, 4.5f, 2.25f, false}},
    [TIEV_FIGHTER] = {.package = "imp_stuff/tiefighter", .model = "tie_fighter", .title = "TIE FIGHTER", .shields = 75, .damage = 1.5f, .secondary = -1,
        .ammo = 8, .guns = 2, .shot = SHOT_LASER_GREEN, .soundCraft = CRAFT_TIE, .shadowType = SHADOW_FLYER, .shadowW = 0.125f,
        .shadowL = 0.125f, .turnScale = 1.45f, .refire = 0.11f, .refireAll = 0.28f,
        .throttle = &(const ScaledThrottle){0.375f, 0.2f, 0.375f, 2.25f, 0.4f, 3.0f, 4.125f, 1.875f, false}},
    [TIEV_BOMBER] = {.package = "imp_stuff/tiebomber", .model = "tie_bomber", .title = "TIE BOMBER", .shields = 350, .damage = 1.0f,
        .secondary = SECONDARY_BOMB, .ammo = 0x14, .guns = 2, .shot = SHOT_LASER_GREEN, .soundCraft = CRAFT_TIE,
        .shadowType = SHADOW_TIE_BOMBER, .shadowW = 0.2f, .shadowL = 0.15f, .turnScale = 1.2f, .refire = 0.16f, .refireAll = 0.4f,
        .throttle = &(const ScaledThrottle){0.375f, 0.15f, 0.375f, 1.6875f, 0.3f, 2.4375f, 3.5625f, 1.875f, false}},
    [TIEV_CLOUD_CAR] = {.package = "gnrc_stuff/cloudcar", .model = "v_tcc_hi", .title = "CLOUD CAR", .shields = 100, .damage = 1.0f, .secondary = -1,
        .ammo = 8, .guns = 2, .shot = SHOT_LASER, .soundCraft = CRAFT_SPEEDER, .shadowType = SHADOW_BLOB, .shadowW = 0.2f, .shadowL = 0.15f,
        .turnScale = 1.45f, .refire = 0.13f, .refireAll = 0.32f,
        .throttle = &(const ScaledThrottle){0.375f, 0.175f, 0.375f, 1.875f, 0.35f, 2.8125f, 3.9375f, 2.0625f, false}},
    [TIEV_ADVANCED] = {.package = TIE_ADVANCED_PACKAGE, .model = TIE_ADVANCED_MODEL, .title = "TIE ADVANCED", .shields = 150, .damage = 1.5f,
        .secondary = -1, .ammo = 8, .guns = 2, .shot = SHOT_LASER_GREEN, .soundCraft = CRAFT_TIE, .soundFlags = SND_EMITTER_LOWER,
        .shadowType = SHADOW_TIE_BOMBER, .shadowW = 0.16f, .shadowL = 0.13f, .turnScale = 1.5f, .refire = 0.1f, .refireAll = 0.26f,
        .throttle = &(const ScaledThrottle){0.375f, 0.2f, 0.375f, 2.25f, 0.42f, 3.1875f, 4.3125f, 2.0f, false, 6.0f}},
};

const TieVariant* tie_VariantInfo(u32 id)
{
    return &kVariants[id < TIEV_COUNT ? id : TIEV_INTERCEPTOR];
}

const TieVariant* tie_Variant(void)
{
    const bool replay = (g_GameInfo.flags & (GAMEF_DEMO | GAMEF_UNK_40)) != 0;
    return tie_VariantInfo(replay ? TIEV_INTERCEPTOR : g_TieVariant);
}

void sndFXAtLeastVoices(u16 fxId, u8 n);     // musyx/fx.c

void tie_AddCloudCarEngine(void* emitter, void* pos, void* vel, u8 volume)
{
    enum { FX_CLOUD_CAR = 0x51, GROUP = 0x151 };    // of the others the game plays two at a time, the loudest
    sndFXAtLeastVoices(FX_CLOUD_CAR, 3);
    sndAddEmitterEx((SND_EMITTER*)emitter, pos, vel, 14.0f, 0.6f, 0xf, FX_CLOUD_CAR, GROUP, volume, 0);
}

int tie_HasBombs(u32 craft)
{
    return craft == CRAFT_TIE && tie_Variant()->secondary == SECONDARY_BOMB;
}
#endif

#ifdef RE_ENHANCEMENTS
// The TIE Advanced's burst, as the V-wing's afterburner (Vwing_Control): 6 s at k->burst, turning less, then 6 s in which it goes no
// faster than its cruise. Returns the throttle's target.
f32 Tie_Burst(CraftVars* cv, s32 player, f32 target, const ScaledThrottle* k, f32 dt)
{
    if (cv->boostTimer <= 0.0f) {
        if (!Ctrl_IsActionDown(player, ACT_SPECIAL))
            return target;
        cv->boostTimer = 12.0f;
        const f32* m = cv->orient.m;
        HalVec3 behind = {0.0f, 0.0f, -1.0f}, dir = {m[2], m[5], m[8]};
        HalVec3 pos;
        hal_MtxTransformPoint(&cv->orient, &behind, &pos);
        for (int i = 0; i < 2; i++)
            sndAddEmitter(NULL, &pos, &dir, 20.0f, 0.0f, tie_Variant()->soundFlags, 0x25, 0x78, 0);
        FF_PlayEffect(6, -1, -1, -1, 2);
        Craft_SetSFoil(0, 2, 6.0f);         // the streaks
    }
    const bool on = cv->boostTimer > 6.0f;
    cv->boostTimer = cv->boostTimer > dt ? cv->boostTimer - dt : 0.0f;
    if (on && cv->boostTimer <= 6.0f)
        FF_PlayEffect(7, -1, -1, -1, 2);
    cv->yawGain = on ? 26.0f : 40.0f;       // kInterceptorTuning
    return on ? k->burst : target > k->cruise ? k->cruise : target;
}
#endif

typedef struct InterceptorVars InterceptorVars;
struct InterceptorVars {
    s32 player;            // +0x00
    f32 speedScale;        // +0x04 reset to 1 each frame by Interceptor_Control
    s16 aimId;             // +0x08 auto-aim target object, -1 none
    u8 unk_0a[2];
    HalVec3 aimPos;        // +0x0c
};

// 0x00417fc2: the Falcon/T-16 throttle without the engine glow: speed 2.25 .. 4.5, cruise 3.375,
// steps 0.225, 0.45 per second of boost held, camera 0.375; the zoom range is 2.25.
void __cdecl Interceptor_Control(InterceptorVars* vars, f32 dt)
{
    static const ScaledThrottle k = {0.375f, 0.225f, 0.375f, 2.25f, 0.45f, 3.375f, 4.5f, 2.25f, false};
#ifdef RE_ENHANCEMENTS
    if (tie_Variant()->guns == 2) {
        Craft_ControlScaled(Player_Craft(vars->player), vars->player, &vars->speedScale, dt, tie_Variant()->throttle);
        return;
    }
#endif
    Craft_ControlScaled(Player_Craft(vars->player), vars->player, &vars->speedScale, dt, &k);
}
RE_HOOK(0x00417FC2, Interceptor_Control);

void __cdecl Interceptor_FireLasers(InterceptorVars* vars, u32 gun);

#ifdef RE_ENHANCEMENTS
// Is the bomb button down? The bombs have two, the secondary weapon's and the special one, which the interceptor has no use for.
// The one that brought the sight up drops the bomb, the other puts the sight away.
static bool Tie_BombButton(s32 player)
{
    static u8 was, opener, spent;       // bits: 1 secondary, 2 special
    const u8 down = (Ctrl_IsActionDown(player, ACT_SECONDARY) ? 1 : 0) | (Ctrl_IsActionDown(player, ACT_SPECIAL) ? 2 : 0);
    const u8 pressed = down & (u8)~was;
    const u8 state = g_Secondary[0].state;
    was = down;
    spent &= down;                      // the press that put it away does nothing else until it is over
    if (state == SECLOCK_ARMING || state == SECLOCK_READY) {
        if ((pressed & ~opener) && !(pressed & opener) && Secondary_CancelBomb())
            spent |= down;
        return (down & opener & ~spent) != 0;
    }
    if (pressed)
        opener = pressed & 1 ? 1 : 2;
    return (down & ~spent) != 0;
}

// The variants with two guns: fire mode 0 takes them in turns, 1 fires both.
static void Tie_UpdateGuns(InterceptorVars* vars, CraftVars* cv, f32 dt)
{
    if (Craft_LaserTrigger(cv, vars->player, dt)) {
        if (cv->fireMode != 0) {
            cv->refireTimer += cv->refireDelayMulti;
            Interceptor_FireLasers(vars, 0);
            Interceptor_FireLasers(vars, 1);
        } else {
            cv->refireTimer += cv->refireDelay;
            Interceptor_FireLasers(vars, cv->gunIndex & 1);
            cv->gunIndex = (cv->gunIndex + 1) & 1;
        }
    }
    u16 target;
    const bool down = tie_HasBombs(CRAFT_TIE) ? Tie_BombButton(vars->player) : Ctrl_IsActionDown(vars->player, ACT_SECONDARY) != 0;
    if (Secondary_Update(0, dt, &cv->body, cv->inst, down, &target, cv->objId)) {
        Secondary_Fire(0, cv->objId, &cv->body, cv->inst, cv->secondaryType, 0, target);
        if (tie_HasBombs(CRAFT_TIE) && Craft_InCockpit(cv->player))     // as the Y-wing: keeps looking down after the bomb
            ((CockpitVars*)Obj_Get(cv->cockpitId)->data)->hideTimer = 2.0f;
        FF_PlayEffect(9, -1, -1, -1, 0);
    }
    if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE) && !Secondary_CancelBomb()) {
        cv->fireMode ^= 1;
        cv->gunIndex = 0;
    }
}
#endif

// 0x0041853c: four guns. Fire mode 0: one gun at a time (refireDelay); 1: pairs (refireDelayMulti);
// 2: all four (refireDelayMulti * 1.5). Action 0xf cycles the 3 modes. Then the auto-aim target.
void __cdecl Interceptor_Update(InterceptorVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
#ifdef RE_ENHANCEMENTS
    if (tie_Variant()->guns == 2) {
        if (Craft_IsPlayerControlled(cv))
            Tie_UpdateGuns(vars, cv, dt);
    } else
#endif
    if (Craft_IsPlayerControlled(cv)) {
        if (Craft_LaserTrigger(cv, vars->player, dt)) {
            if (cv->fireMode == 1) {
                cv->refireTimer += cv->refireDelayMulti;
                Interceptor_FireLasers(vars, cv->gunIndex);
                Interceptor_FireLasers(vars, cv->gunIndex + 1);
                cv->gunIndex ^= 2;
            } else if (cv->fireMode == 2) {
                cv->refireTimer = (f32)(cv->refireTimer + cv->refireDelayMulti * 1.5);
                Interceptor_FireLasers(vars, 0);
                Interceptor_FireLasers(vars, 1);
                Interceptor_FireLasers(vars, 2);
                Interceptor_FireLasers(vars, 3);
            } else {
                cv->refireTimer += cv->refireDelay;
                Interceptor_FireLasers(vars, cv->gunIndex);
                cv->gunIndex = (cv->gunIndex + 1) & 3;
            }
        }
        Craft_UpdateSecondary(cv, vars->player, dt);
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE)) {
            if (++cv->fireMode >= 3)
                cv->fireMode = 0;
            cv->gunIndex = 0;
        }
    }
    vars->aimId = (s16)Craft_FindAimTargetW(&cv->body, &vars->aimPos, (u16)vars->aimId, 8.0f, 0.992f, 12.5f);
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x0041853C, Interceptor_Update);

void __cdecl Interceptor_Init(InterceptorVars* vars, s32 player, u16 status);

// 0x0041884f: player Interceptor object (vars 0x18 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Interceptor_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        sizeof(InterceptorVars), "tie_inter", "iv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\interceptor.c", 479, 488,
        ((void*)(RE_ADDR(0x00646148))), 0.125f, 0.125f, 7, FREE_ATTACHED_FIRST,
        ((void (__cdecl*)(void*, s32, u16))(Interceptor_Init)), ((void (__cdecl*)(void*, f32))(Interceptor_Control)), ((void (__cdecl*)(void*, f32))(Interceptor_Update)), NULL,
    };
#ifdef RE_ENHANCEMENTS
    if (g_TieVariant != TIEV_INTERCEPTOR) {
        const TieVariant* v = tie_Variant();
        CraftDesc own = d;
        own.model = v->model;
        own.shadowW = v->shadowW;
        own.shadowL = v->shadowL;
        own.shadowType = v->shadowType;
        if (v->throttle->burst > 0.0f)
            own.trailParams = (void*)RE_ADDR(0x005EA1F0);       // the V-wing's: the model has points of the same names
        return Craft_HandleMsg(obj, msg, data, &own);
    }
#endif
    return Craft_HandleMsg(obj, msg, data, &d);
}
RE_HOOK(0x0041884F, Interceptor_Handler);

// 0x00418361: one laser (weapon type 2) from gun 0..3 (locator "a_b" for 0/1, "c_d" for 2/3).
// Only in the cockpit view: cockpit gun offsets (0x5e9948) and auto-aim (0.8).
void __cdecl Interceptor_FireLasers(InterceptorVars* vars, u32 gun)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
#ifdef RE_ENHANCEMENTS
    if (tie_Variant()->guns == 2) {
        static const HalVec3 cockpit[2] = {{0.25f, 0.3f, 0.0f}, {-0.25f, 0.3f, 0.0f}};
        const bool green = tie_Variant()->shot == SHOT_LASER_GREEN;
        Craft_GunLocator(cv, "a_b", gun & 1, &shot);
        if (Craft_InCockpit(vars->player)) {
            Craft_LocalToWorld(&shot.pos, &cockpit[gun & 1], cv);
            if (vars->aimId != -1)
                Laser_TurnToward(&shot, &vars->aimPos, 0.8f);
        } else {
            // The bomber's guns are both on its left, the cloud car's far apart: straight ahead they pass beside what the reticle
            // is on. So the bolts meet its line, as far away as the ship aimed at.
            const ObjFrame* f = &cv->body.frame;
            f32 reach = 10.0f;
            if (vars->aimId != -1) {
                const HalVec3 d = {vars->aimPos.x - f->pos.x, vars->aimPos.y - f->pos.y, vars->aimPos.z - f->pos.z};
                const f32 ahead = d.x * f->fwd.x + d.y * f->fwd.y + d.z * f->fwd.z;
                reach = ahead > 3.0f ? ahead : 3.0f;
            }
            const HalVec3 meet = {f->pos.x + f->fwd.x * reach, f->pos.y + f->fwd.y * reach, f->pos.z + f->fwd.z * reach};
            Laser_TurnToward(&shot, &meet, 1.0f);
            g_ShotHelped = false;       // that was straight ahead
        }
        Weapon_Fire(tie_Variant()->shot, cv->objId, &shot, ((const void*)(RE_ADDR(0x005E9938))), 1, 12.5f,
                    cv->damageScale * tie_Variant()->damage);
        FF_PlayEffect(8, -1, -1, -1, 0);
        if (green)
            sndAddEmitter(NULL, &shot.pos, &cv->body.vel, 15.0f, 0.2f, tie_Variant()->soundFlags, 0xb, 0x6e, 0x3c);
        else if (cv->fireMode == 0)     // the cloud car: the X-wing's sounds, of one gun and of two at once
            sndAddEmitter(NULL, &shot.pos, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
        else if (gun == 0)
            sndAddEmitter(NULL, &cv->body.frame.pos, &cv->body.vel, 20.0f, 0.2f, 0, 3, 0x5a, 0x28);
        return;
    }
#endif
    Craft_GunLocator(cv, (gun & 2) == 0 ? "a_b" : "c_d", gun & 1, &shot);
    if (Craft_InCockpit(vars->player)) {
        Craft_LocalToWorld(&shot.pos, ((const u8*)(RE_ADDR(0x005E9948))) + (gun & 3) * 0xc, cv);
        if (vars->aimId != -1)
            Laser_TurnToward(&shot, &vars->aimPos, 0.8f);
    }
    Weapon_Fire(SHOT_LASER_GREEN, cv->objId, &shot, ((const void*)(RE_ADDR(0x005E9938))), 1, 12.5f, cv->damageScale);
    FF_PlayEffect(8, -1, -1, -1, 0);
    sndAddEmitter(NULL, &shot.pos, &cv->body.vel, 15.0f, 0.2f, 0, 0xb, 0x6e, 0x3c);
}
RE_HOOK(0x00418361, Interceptor_FireLasers);
static const CraftTuning kInterceptorTuning = {
    .speed = 3.375f,
    .accelStep = 0.15f,
    .decelStep = 0.075f,
    .turnScale = 1.6f,
    .bankTurnGain = 2.0f,
    .unk_104 = 15.0f,
    .hoverHeight = 10.0f,
    .rollGain = -35.0f,
    .pitchGain = -45.0f,
    .yawGain = 40.0f,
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
    .refireDelay = 0.08f,
    .refireDelayMulti = 0.32f,
    .unk_170 = 0.0f,
    .unk_174 = 0.08f,
};

// 0x00417d30: TIE Interceptor setup: tuning, shields 50, throttle 2.25 .. 4.5 (cruise 3.375).
void __cdecl Interceptor_Init(InterceptorVars* vars, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&vars->player, player, status, CRAFT_TIE, 50);
    Craft_ApplyTuning(cv, &kInterceptorTuning, true);
    vars->speedScale = 1.0f;
    Ctrl_SetActionHeldTime(vars->player, ACT_BOOST, 0);
    vars->aimId = -1;
    Craft_InitSpeed(2.25f, 3.375f, 4.5f, 0.375f, 0.225f, 0.45f, cv);
#ifdef RE_ENHANCEMENTS
    if (tie_Variant()->guns == 2) {
        const TieVariant* v = tie_Variant();
        const ScaledThrottle* k = v->throttle;
        if (!(g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_LOW_HEALTH)))
            cv->maxHealth = cv->health = (f32)v->shields;
        cv->turnScale = v->turnScale;
        cv->boostTimer = 0.0f;
        cv->refireDelay = v->refire;
        cv->refireDelayMulti = v->refireAll;
        cv->speed = k->cruise;
        cv->targetSpeed = k->cruise;
        Craft_InitSpeed(k->minSpeed, k->cruise, k->maxSpeed, k->camDist, k->step, k->holdGain, cv);
    }
#endif
}
RE_HOOK(0x00417D30, Interceptor_Init);
