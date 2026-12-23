// Millennium Falcon handler (funcmap falcon.c, 0x00416690..).
#include "craft/craft_fire.h"
#include "craft/craft_anim.h"
#include "craft/craft_tuning.h"
#include "main/sim.h"
#include "main/game.h"

typedef struct FalconVars FalconVars;
struct FalconVars {
    s32 player;            // +0x00
    f32 speedScale;        // +0x04 throttle limit multiplier; Falcon_Control resets it to 1 each frame
    NodeAnimInfo* info[4]; // +0x08 top turret base "top_trns", its barrels "rohr_t_1",
                           //       bottom turret base "top_tr_2", its barrels "rohr_t_2"
    void* node[4];         // +0x18 gun_t1_tn, gun_t2_tn, gun_b1_tn, gun_b2_tn
    u16 target[2];         // +0x28 turret target ids (0xffff none); top, bottom
    HalMatrix baseMtx[2];  // +0x2c each turret base's parent chain up to the model root
    HalVec3 pivot[2];      // +0x8c each base's pivot (0 without one)
    f32 yawTarget[2];      // +0xa4 degrees 0..360
    f32 yaw[2];            // +0xac
    f32 pitchTarget[2];    // +0xb4 degrees
    f32 pitch[2];          // +0xbc
};

// 0x0041692f: A-wing-like throttle (2.25 .. 5.625, cruise 3.0, steps 0.09375) scaled by
// speedScale, plus 0.1875 per second of boost held. The camera sits further back (0.65625).
void __cdecl Falcon_Control(FalconVars* vars, f32 dt)
{
    static const ScaledThrottle k = {0.65625f, 0.09375f, 0.65625f, 2.25f, 0.1875f, 3.0f, 5.625f, 3.375f, true};
    Craft_ControlScaled(Player_Craft(vars->player), vars->player, &vars->speedScale, dt, &k);
}
RE_HOOK(0x0041692F, Falcon_Control);

void __cdecl Falcon_FireLasers(FalconVars* vars, u32 gun);
void __cdecl Falcon_AimTurrets(CraftVars* cv, FalconVars* vars, f32 dt);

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
        sizeof(FalconVars), "falcon", "fv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\falcon.c", 621, 630,
        ((void*)(RE_ADDR(0x00646140))), 0.6125f, 0.6125f, 5, FREE_ATTACHED_FIRST,
        ((void (__cdecl*)(void*, s32, u16))(Falcon_Init)), ((void (__cdecl*)(void*, f32))(Falcon_Control)), ((void (__cdecl*)(void*, f32))(Falcon_Update)), NULL,
    };
    return Craft_HandleMsg(obj, msg, data, &d);
}
RE_HOOK(0x0041787F, Falcon_Handler);


// 0x00416d5e: a pair of lasers from the gun pair `gun` (locator "a_b" or "c_d", table 0x5e9740),
// sub 0 then sub 1, plus the gun sound and a comment line (0x28c on level 15, 0x133 elsewhere).
void __cdecl Falcon_FireLasers(FalconVars* vars, u32 gun)
{
    CraftVars* cv = Player_Craft(vars->player);
    char* name = RE_IMAGE_PTR(RE_IMAGE(0x005E9740, u32)[gun & 0xff]);
    ObjFrame shot;
    HalMatrix mtx;
    Model_GetLocator(cv->inst, name, 0, &shot, &mtx, 0);
    Weapon_Fire(SHOT_LASER, cv->objId, &shot, ((const void*)(RE_ADDR(0x005E9748))), 1, 12.5f, cv->damageScale);
    Model_GetLocator(cv->inst, name, 1, &shot, &mtx, 1);
    Weapon_Fire(SHOT_LASER, cv->objId, &shot, ((const void*)(RE_ADDR(0x005E9748))), 1, 12.5f, cv->damageScale);
    FF_PlayEffect(8, -1, -1, -1, 0);
    sndAddEmitter(NULL, &shot.pos, &cv->body.vel, 20.0f, 0.2f, 0, 0x2f, 0x6e, 0x3c);
    Craft_SayOnce((g_GameInfo.level != LEVEL_CALAMARI ? (s32)0xFFFFFEA7 : 0) + 0x28c, SPEECH_F_SUBTITLE | SPEECH_F_IFEMPTY);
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
    .hitRollKick = 20.0f,
    .rollImpulseDecay = 10.0f,
    .unk_144 = 60.0f,
    .hitPitchKick = 10.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 40.0f,
    .deadzoneX = 0.1f,
    .deadzoneY = 0.1f,
    .refireTimer = 0.0f,
    .refireDelay = 0.1f,
    .refireDelayMulti = 0.5f,
    .unk_170 = 0.0f,
    .unk_174 = 0.1f,
};

void __cdecl Falcon_FindNodes(CraftVars* cv, FalconVars* fv);

// 0x00416690: Falcon setup: tuning, shields 400, turret nodes, throttle 2.25 .. 5.625.
void __cdecl Falcon_Init(FalconVars* vars, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&vars->player, player, status, CRAFT_FALCON, 400);
    Craft_ApplyTuning(cv, &kFalconTuning, true);
    vars->speedScale = 1.0f;
    Ctrl_SetActionHeldTime(vars->player, ACT_BOOST, 0);
    Falcon_FindNodes(cv, vars);
    Craft_InitSpeed(2.25f, 3.0f, 5.625f, 0.65625f, 0.09375f, 0.1875f, cv);
}
RE_HOOK(0x00416690, Falcon_Init);

// 0x00416e8a: turns a turret angle (degrees, 0..360) toward target at 70 deg/s the short way
// round; snaps to it within 0.35 degrees.
f32 __cdecl Falcon_TurretAngle(f32 cur, f32 target, f32 dt)
{
    if (__builtin_fabs((double)(target - cur)) > (double)0.35f) {
        f32 step;
        if (target > cur)
            step = (target - cur > 180.0f) ? -70.0f * dt : 70.0f * dt;
        else
            step = (cur - target > 180.0f) ? 70.0f * dt : -70.0f * dt;
        cur = cur + step;
        if (cur < 0.0f)
            cur = 360.0f + cur;
        else if (cur > 360.0f)
            cur = cur - 360.0f;
    } else {
        cur = target;
    }
    return cur;
}
RE_HOOK(0x00416E8A, Falcon_TurretAngle);

// 0x004171eb: out = the product of the local matrices of node's parents up to (not including)
// root: the turret base's frame in model space.
void __cdecl Falcon_InitTurretNode(HalMatrix* out, void* node, void* root)
{
    hal_MtxIdentity(out);
    for (ModelNode* n = ((ModelNode*)node)->parent; n != NULL && n != root; n = n->parent) {
        HalMatrix prev = *out;
        hal_MtxMul(NodeAnim_Matrix(n), &prev, out);
    }
}
RE_HOOK(0x004171EB, Falcon_InitTurretNode);

static inline void* Falcon_FindNode(CraftVars* cv, const char* name, NodeAnimInfo** info, const char* expr, int line)
{
    return Craft_FindNode(cv, name, (void**)info, expr, "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\falcon.c", line);
}

// 0x00416f79: the two quad-laser turrets (base and barrels each), their parent chains and
// pivots; no targets, all angles 0. Falcon_Init passes the craft too (the old binding left
// it out, so the original read vars as cv).
void __cdecl Falcon_FindNodes(CraftVars* cv, FalconVars* fv)
{
    fv->node[0] = Falcon_FindNode(cv, "top_trns", &fv->info[0], "fv->gun_t1_tn != NULL", 0x1b1);
    fv->node[1] = Falcon_FindNode(cv, "rohr_t_1", &fv->info[1], "fv->gun_t2_tn != NULL", 0x1b3);
    fv->node[2] = Falcon_FindNode(cv, "top_tr_2", &fv->info[2], "fv->gun_b1_tn != NULL", 0x1b6);
    fv->node[3] = Falcon_FindNode(cv, "rohr_t_2", &fv->info[3], "fv->gun_b2_tn != NULL", 0x1b8);
    Falcon_InitTurretNode(&fv->baseMtx[0], fv->node[0], &cv->inst->nodes[0]);
    Falcon_InitTurretNode(&fv->baseMtx[1], fv->node[2], &cv->inst->nodes[0]);
    if (fv->info[0]->flags & NODE_PIVOT) {
        fv->pivot[0] = fv->info[0]->pivot;
    } else {
        fv->pivot[0].z = 0.0f;
        fv->pivot[0].y = 0.0f;
        fv->pivot[0].x = 0.0f;
    }
    if (fv->info[2]->flags & NODE_PIVOT) {
        fv->pivot[1] = fv->info[2]->pivot;
    } else {
        fv->pivot[1].z = 0.0f;
        fv->pivot[1].y = 0.0f;
        fv->pivot[1].x = 0.0f;
    }
    fv->target[1] = NODE_NIL;
    fv->target[0] = NODE_NIL;
    fv->yaw[1] = 0.0f;
    fv->yaw[0] = 0.0f;
    fv->yawTarget[1] = 0.0f;
    fv->yawTarget[0] = 0.0f;
    fv->pitch[1] = 0.0f;
    fv->pitch[0] = 0.0f;
    fv->pitchTarget[1] = 0.0f;
    fv->pitchTarget[0] = 0.0f;
}
RE_HOOK(0x00416F79, Falcon_FindNodes);

// 0x00417244: each turret picks a target within 18 (cone cos 0.89, shot speed 12.5) on its own
// side of the hull (top: side 1, bottom: side 2) and turns toward it at 70 deg/s; without one
// it turns back to 0. The barrels only pitch toward a target below the top turret's base or
// above the bottom one's; otherwise they level out.
void __cdecl Falcon_AimTurrets(CraftVars* cv, FalconVars* vars, f32 dt)
{
    for (u32 i = 0; i < 2; i++) {
        HalVec3 aim;
        u16 id = Craft_FindAimTarget(&cv->body, &aim, vars->target[i], 18.0f, 0.89f, 12.5f, (u8)(i + 1));
        if (id != NODE_NIL) {
            HalMatrix world, inv;
            HalVec3 local, d;
            vars->target[i] = id;
            hal_MtxMul(&cv->inst->nodes[0].local, &vars->baseMtx[i], &world);
            hal_MtxInverse(&inv, &world);
            hal_MtxTransformPoint(&inv, &aim, &local);
            d.x = local.x - vars->pivot[i].x;
            d.y = local.y - vars->pivot[i].y;
            d.z = local.z - vars->pivot[i].z;
            hal_VecNormalize(&d);
            f32 y = d.y;
            d.y = 0.0f;
            f32 horiz = hal_VecNormalize(&d);
            vars->yawTarget[i] = Math_Acos(d.z) * 57.295776f;
            if (d.x < 0.0f)
                vars->yawTarget[i] = 360.0f - vars->yawTarget[i];
            if ((y < 0.0f && i == 0) || (y > 0.0f && i == 1))
                vars->pitchTarget[i] = Math_Acos(horiz) * 57.295776f;
            else
                vars->pitchTarget[i] = 0.0f;
        } else {
            vars->yawTarget[i] = 0.0f;
            vars->pitchTarget[i] = 0.0f;
        }
        vars->yaw[i] = Falcon_TurretAngle(vars->yaw[i], vars->yawTarget[i], dt);
        vars->pitch[i] = Falcon_TurretAngle(vars->pitch[i], vars->pitchTarget[i], dt);
    }
    Falcon_AnimTurret(vars->node[0], vars->info[0], vars->yaw[0], 0);
    Falcon_AnimTurret(vars->node[1], vars->info[1], vars->pitch[0], 1);
    Falcon_AnimTurret(vars->node[2], vars->info[2], vars->yaw[1], 0);
    Falcon_AnimTurret(vars->node[3], vars->info[3], -vars->pitch[1], 1);
}
RE_HOOK(0x00417244, Falcon_AimTurrets);

// 0x00417542: rest rotation, then yaw (axis 0) or pitch (axis 1).
void __cdecl Falcon_AnimTurret(void* node, NodeAnimInfo* info, f32 deg, u8 axis)
{
    HalMatrix* m = NodeAnim_Matrix(node);
    NodeAnim_Begin(m, info);
    NodeAnim_Rest(m, info);
    switch (axis) {
    case 0:
        hal_MtxRotateY(m, deg);
        break;
    case 1:
        hal_MtxRotateX(m, deg);
        break;
    }
    NodeAnim_End(m, info);
}
RE_HOOK(0x00417542, Falcon_AnimTurret);
