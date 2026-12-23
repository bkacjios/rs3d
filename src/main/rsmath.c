// Small vector / Euler helpers (src/main/rsmath.c, 0x00477a20..0x00478010).
// Decompiled from ROGUE SQUADRON.EXE v1.0. Angles are degrees; see docs/sim.md.
#include "main/object.h"
#include "main/viewport.h"
#include "main/extern.h"
#include "main/camera.h"   // Camera_UpdateCraft
#include "craft/craft.h"
#include "craft/craft_obj.h"
#include "craft/craft_anim.h"   // NodeAnim_*
#include "craft/craft_tuning.h" // Craft_Reset, Model_FindNode
#include "craft/craft_fire.h"   // ACT_FIRE
#include "ai/ai.h"           // AiConeQuery, Ai_FindBestTarget, Ai_AngleTo, AiMove_SteerToward
#include "weapons/weapons.h"      // Object_GetCenter, Explosion_Spawn, Shockwave_Spawn
#include "main/sfx.h"
#include "main/renderfx.h"   // Shadow
#include "world/world_map.h"

RE_FUNC(0x0059E3D0, double, __cdecl, crt_fmod, (double x, double y));

#define k_minLength   RE_GLOBAL(0x005C04B0, f32)  // 1e-4
#define k_zero        RE_GLOBAL(0x005C04C0, f32)
#define k_degToRad    RE_GLOBAL(0x005C04D4, f32)
#define k_180         RE_GLOBAL(0x005C04D8, f32)
#define k_360         RE_GLOBAL(0x005C04DC, f32)

// Normalizes v in place; leaves it unchanged when it is shorter than 1e-4.
void __cdecl Vec_SafeNormalize(HalVec3* v)
{
    f32 len = hal_VecLength(v);
    if (k_minLength <= len) {
        v->x = v->x / len;
        v->y = v->y / len;
        v->z = v->z / len;
    }
}
RE_HOOK(0x00477A20, Vec_SafeNormalize);

void __cdecl Vec_Scale(HalVec3* out, f32 s, HalVec3* v)
{
    out->x = v->x * s;
    out->y = v->y * s;
    out->z = v->z * s;
}
RE_HOOK(0x00477A6B, Vec_Scale);

// out = a + s * b
void __cdecl Vec_AddScaled(HalVec3* out, HalVec3* a, f32 s, HalVec3* b)
{
    out->x = b->x * s + a->x;
    out->y = b->y * s + a->y;
    out->z = b->z * s + a->z;
}
RE_HOOK(0x00477A9B, Vec_AddScaled);

RE_FUNC(0x00568020, f32, __stdcall, rs_Asin, (f32 x));   // Math_Asin (radians)
#define k_euMinLen  0.001f        // 0x5c04b4 (the roll test uses a double 0.001 at 0x5c04c8)
#define k_radToDeg  57.29578f     // 0x5c04b8

// 90 - asin(x) in degrees: the angle whose cosine is x.
static f32 Eu_AcosDeg(f32 x)
{
    return 90.0f - rs_Asin(x) * k_radToDeg;
}

// 0x00477adc: matrix -> position and Euler angles (yaw, pitch, roll) in degrees, the inverse of
// Mtx_FromPosEuler. Columns: 0 right, 1 up, 2 forward. Yaw and pitch come from the forward
// column, roll from the right column against the level side vector. When the forward column
// points almost straight up or down (horizontal length < 0.001), yaw is 0, pitch is +-90 and
// the heading goes into roll.
void __cdecl Mtx_ToEuler(HalMatrix* m, HalVec3* pos, f32* euler)
{
    pos->x = m->t.x;
    pos->y = m->t.y;
    pos->z = m->t.z;
    HalVec3 fwd = {m->m[2], m->m[5], m->m[8]};
    HalVec3 up = {m->m[1], m->m[4], m->m[7]};   // copied but not used
    HalVec3 right = {m->m[0], m->m[3], m->m[6]};
    (void)up;
    HalVec3 flat = {fwd.x, 0.0f, fwd.z};
    f32 flatLen = hal_VecLength(&flat);
    f32 a;

    if (flatLen < k_euMinLen) {
        a = Eu_AcosDeg(-right.x);
        if ((right.z > 0.0f) == (fwd.y > 0.0f))
            a = -a;
        euler[2] = a;
        euler[0] = 0.0f;
    } else {
        a = Eu_AcosDeg(flat.z / flatLen);
        if (fwd.x > 0.0f)
            a = -a;
        euler[0] = a;
    }

    if (flatLen < k_euMinLen) {
        euler[1] = 90.0f;
    } else {
        a = hal_VecDot(&flat, &fwd) / flatLen;
        if (a < 1.0f)
            euler[1] = Eu_AcosDeg(a);
        else
            euler[1] = 0.0f;
    }
    if (fwd.y < 0.0f)
        euler[1] = -euler[1];

    HalVec3 side = {flat.z, 0.0f, -flat.x};
    f32 sideLen = hal_VecLength(&side);
    if ((double)flatLen < 0.001)
        return;
    a = hal_VecDot(&side, &right) / sideLen;
    if (!(a < 1.0f))
        euler[2] = 0.0f;
    else if (!(a > -1.0f))
        euler[2] = 180.0f;
    else
        euler[2] = Eu_AcosDeg(a);
    if (right.y > 0.0f)
        euler[2] = -euler[2];
}
RE_HOOK(0x00477ADC, Mtx_ToEuler);

void __cdecl Math_SinCosDeg(f32 deg, f32* s, f32* c)
{
    f32 rad = deg * k_degToRad;
    *c = (f32)crt_cos((double)rad);
    *s = (f32)crt_sin((double)rad);
}
RE_HOOK(0x00477E5A, Math_SinCosDeg);

// Sets the 3x3 part of m from (yaw, pitch, roll) in degrees; the translation is not touched.
// The forward column becomes (-sin yaw cos pitch, sin pitch, cos yaw cos pitch): the first angle
// is the heading about the vertical axis, the second the elevation (CraftVars yaw/pitch/roll order).
void __cdecl Mtx_SetEulerRot(HalMatrix* m, f32 yaw, f32 pitch, f32 roll)
{
    f32 sh, ch, se, ce, sr, cr;
    Math_SinCosDeg(yaw, &sh, &ch);
    Math_SinCosDeg(pitch, &se, &ce);
    Math_SinCosDeg(roll, &sr, &cr);
    m->m[0] = ch * cr - sh * sr * se;
    m->m[3] = -sr * ce;
    m->m[6] = ch * sr * se + sh * cr;
    m->m[2] = -sh * ce;
    m->m[5] = se;
    m->m[8] = ch * ce;
    m->m[1] = sh * cr * se + ch * sr;
    m->m[4] = cr * ce;
    m->m[7] = sh * sr - ch * cr * se;
}
RE_HOOK(0x00477D7B, Mtx_SetEulerRot);

void __cdecl Mtx_FromEuler(HalMatrix* m, f32 yaw, f32 pitch, f32 roll)
{
    m->t.x = 0.0f;
    m->t.y = 0.0f;
    m->t.z = 0.0f;
    Mtx_SetEulerRot(m, yaw, pitch, roll);
}
RE_HOOK(0x00477E97, Mtx_FromEuler);

void __cdecl Mtx_FromPosEuler(HalMatrix* m, HalVec3* pos, f32* euler)
{
    m->t.x = pos->x;
    m->t.y = pos->y;
    m->t.z = pos->z;
    Mtx_SetEulerRot(m, euler[0], euler[1], euler[2]);
}
RE_HOOK(0x00477ED2, Mtx_FromPosEuler);

// Interpolates between two angles in [-180, 180], going the short way across +-180.
f32 __cdecl Angle_Lerp(f32 a, f32 b, f32 t)
{
    f32 r;
    if ((k_zero <= a && k_zero <= b) || (a <= k_zero && b <= k_zero)) {
        r = (((b + k_180) - (a + k_180)) * t + a + k_180) - k_180;
    } else {
        double sum = crt_fabs((double)b) + crt_fabs((double)a);
        f32 span = (f32)sum;
        f32 step = span;
        if ((double)k_180 <= sum)
            step = k_360 - span;
        step = step * t;
        if (a <= k_zero)
            r = (k_180 < span) ? a - step : a + step;
        else
            r = (k_180 < span) ? a + step : a - step;
    }
    // The original computes fmod(r, 180.0) here and throws the result away.
    crt_fmod((double)r, 180.0);
    return r;
}
RE_HOOK(0x00477F7C, Angle_Lerp);

void __cdecl Euler_Lerp(f32* a, f32* b, f32 t, f32* out)
{
    out[0] = Angle_Lerp(a[0], b[0], t);
    out[1] = Angle_Lerp(a[1], b[1], t);
    out[2] = Angle_Lerp(a[2], b[2], t);
}
RE_HOOK(0x00477F1A, Euler_Lerp);

// ---------------------------------------------------------------------------------------------
// Player AT-ST (the walker cheat, 0x004780ca..)

// 0x00478330: the walker's chase camera follows player 0's craft matrix. The original first sets
// zoom to speed / 2 when speed > 2.296875, then overwrites it with 1.0 either way. vars is unused.
void __cdecl PlayerAtst_UpdateCamera(void* vars, f32 dt)
{
    (void)vars;
    CraftVars* cv = &g_Players[0].craftVars;   // player 0
    Camera_UpdateCraft(0, 0.046875f, 0.046875f, &cv->orient, 1.0f, dt);
}
RE_HOOK(0x00478330, PlayerAtst_UpdateCamera);

// Player AT-ST variables (obj->data, 0xb4 bytes). body is copied to
// player 0's CraftVars.body every frame, so the craft code (camera, HUD, radar) sees the walker.
typedef struct rsFoovars {
    ObjBody body;           // +0x00 pos, fwd, up, vel
    ModelInst* inst;        // +0x30 "atst" (also player 0's cv->inst)
    void* tnode_Body;       // +0x34 "atst_hed": turned by headYaw/headPitch
    void* tnode_Guns;       // +0x38 "atst_chn": moved back by the recoil
    NodeAnimInfo* headInfo; // +0x3c
    NodeAnimInfo* gunInfo;  // +0x40
    f32 scale;              // +0x44 0.2 / model radius (ModelDef +0x34)
    f32 headYaw;            // +0x48 degrees, follows headYawTarget at 3/s
    f32 headPitch;          // +0x4c
    f32 recoilT;            // +0x50 0 after a shot, back to 1 at 5/s
    f32 recoil;             // +0x54 0..1..0 over recoilT 0..0.2..1; gun node z += recoil * 8
    f32 fireTimer;          // +0x58 seconds to the next shot
    u8 gunSide;             // +0x5c 0: locator "a", 1: "b". The second gun fires 0.1 s after the first
    u8 pad_5d[3];
    f32 speed;              // +0x60 walk speed, negative backwards; vel = fwd * speed / 10
    f32 lookTimer;          // +0x64 after free look (ACT_BRAKE held) the stick stays off for 0.06 s
    f32 headYawTarget;      // +0x68 turn axis * 80
    f32 headPitchTarget;    // +0x6c pitch axis * -30
    u16 unk_70;
    u16 objId;              // +0x72
    void* AnimationData[3]; // +0x74 [0] "imp_stuff/atst_walk", the others NULL
    s32 AnimationObjectHandle; // +0x80 asys handle
    s32 AnimationHandle;    // +0x84
    f32 animT;              // +0x88 walk cycle phase 0..1
    f32 animLen;            // +0x8c cycle length in seconds: 1 / (|speed| * strideRate)
    f32 strideRate;         // +0x90 0.5 / scale
    u8 unk_94[0xb];
    u8 unk_9f;              // +0x9f cleared at creation
    s16 animIdx;            // +0xa0 index into animData (0)
    u8 blockedFwd;          // +0xa2 PlayerAtst_IsBlocked hit walking forwards: forward speed is 0
    u8 blockedBack;         // +0xa3 the same backwards
    void* CamCopy;          // +0xa4 saved g_AtstCamTable, restored on destroy
    u8 unk_a8[2];
    u8 stepA;               // +0xaa footstep sound fx 6 played this half cycle
    u8 stepB;               // +0xab footstep sound fx 5 played
    u16 headObj;            // +0xac detached head after the walker is destroyed (0xffff: none)
    u8 settling;            // +0xae the stick is centred: walking on (speed +-2) to a standing phase
    u8 savedCheat100;       // +0xaf cheatFlags[0] bit 0x100, cleared while the walker lives
    f32 health;             // +0xb0 300
} rsFoovars;
RE_LAYOUT32(rsFoovars, 0xb4);

// Params of SfxObj_Detach (0x30 bytes; SfxObj_DetachHandler).
typedef struct AtstDetachParams {
    u16 objId;              // +0x00 filled by SfxObj_Detach
    u16 pad;
    const char* node;       // +0x04 filled by SfxObj_Detach
    HalVec3 vel;            // +0x08
    f32 gravity;            // +0x14
    f32 life;               // +0x18
    f32 drag;               // +0x1c
    HalVec3 offset;         // +0x20
    f32 spin;               // +0x2c
} AtstDetachParams;

// SfxObj_Detach with the parameter types used here.
RE_FUNC(0x004876B9, u16, __cdecl, atst_Detach, (AtstDetachParams* p, GameObj* obj, const char* node));
RE_FUNC(0x0045D183, void*, __cdecl, atst_AnimLoad, (const char* name));   // AnimSystem_Load
RE_FUNC(0x00583A70, s32, __fastcall, atst_AnimCreate, (void* root, void* data));
RE_FUNC(0x00583C80, s32, __fastcall, atst_AnimEnableTrack, (s32 handle, s32 track));
RE_FUNC(0x00583F20, void, __fastcall, atst_AnimSetLength, (s32 handle, f32 len));
RE_FUNC(0x00583E90, void, __fastcall, atst_AnimSetTime, (s32 handle, f32 t));
RE_FUNC(0x00583F70, void, __fastcall, atst_AnimApply, (s32 handle));

#define g_AtstCamTable   RE_ARRAY(0x005F6910, u8)    // 0x3c0 bytes of camera settings [I]
#define g_AtstCamValues  RE_ARRAY(0x005F9B40, u8)    // the walker's copy of them [I]
#define g_AtstLodDist    RE_ARRAY(0x005F9B18, f32)
#define g_LevelBoxMinX   world_hmap.boxMinX
#define g_LevelBoxMaxX   world_hmap.boxMaxX
#define g_LevelBoxMinZ   world_hmap.boxMinZ
#define g_LevelBoxMaxZ   world_hmap.boxMaxZ

static const char kRsmathFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\rsmath.c";

void __cdecl PlayerAtst_Reset(void* vars, u16 status);
u8 __cdecl PlayerAtst_IsBlocked(rsFoovars* v, f32 dt);
void __cdecl PlayerAtst_Fire(rsFoovars* v, s32 gun);
void __cdecl PlayerAtst_Control(rsFoovars* v, f32 dt);

// 0x004780ca: player 0's craft record for the walker: shields 300 (150 on the N64), speed 2.625,
// the speeder's steering constants. vars is unused.
void __cdecl PlayerAtst_Reset(void* vars, u16 status)
{
    (void)vars;
    CraftVars* cv = Player_Craft(0);
    cv->statusFlags = status;
    cv->craftType = 0;
    Craft_Reset(cv);
#ifdef RE_N64
    cv->health = 150.0f;   // N64 0x800D1088
#else
    cv->health = 300.0f;
#endif
    cv->maxHealth = cv->health;
    cv->speed = 2.625f;
    cv->targetSpeed = 2.625f;
    cv->accelStep = 0.11875f;
    cv->decelStep = 0.11875f;
    cv->turnScale = 1.4f;
    cv->bankTurnGain = 1.8f;
    cv->unk_104 = 15.0f;
    cv->hoverHeight = 10.0f;
    cv->unk_10c = 1.0f;
    cv->rollImpulse = 0.0f;
    cv->pitchImpulse = 0.0f;
    cv->rollGain = -40.0f;
    cv->pitchGain = -40.0f;
    cv->yawGain = 35.0f;
    cv->bankLimit = 35.0f;
    cv->pitchLimit = 35.0f;
    cv->pitchRecoverRate = 0.75f;
    cv->levelRate = 3.0f;
    cv->hitRollKick = 20.0f;
    cv->rollImpulseDecay = 10.0f;
    cv->unk_144 = 60.0f;
    cv->hitPitchKick = 10.0f;
    cv->pitchImpulseDecay = 5.0f;
    cv->unk_154 = 40.0f;
    cv->unk_11c = 0.0f;
    cv->deadzoneX = 0.2f;
    cv->deadzoneY = 0.15f;
    cv->yawRate = 0.0f;
    cv->pitchRate = 0.0f;
    cv->rollRate = 0.0f;
    cv->gunIndex = 0;
    cv->refireTimer = 0.0f;
    cv->unk_170 = 0.0f;
    cv->refireDelay = 0.0f;
    cv->refireDelayMulti = 0.0f;
    cv->unk_174 = 0.0f;
    g_PlayerCtrlFlags[0] &= ~CTRLF_ROLL_BUTTON;
    *(u32*)cv->unk_194 = 4;
    cv->secondaryType = Secondary_SetupFromProfile(0);
}
RE_HOOK(0x004780CA, PlayerAtst_Reset);

// 0x0047a0bb (was PlayerAtst_Footstep): 1 when a step of 1 unit along fwd (backwards when
// speed < 0) leaves the level box or lands on surface type 1, or when a ray of 0.2 * fwd from
// 0.12 above the walker hits an object of OBJLIST_SOLID (other than the walker). dt is unused.
// Quirk: the ground height at the step point is read and compared with 0.8, but the result
// is not used.
u8 __cdecl PlayerAtst_IsBlocked(rsFoovars* v, f32 dt)
{
    (void)dt;
    HalVec3 p;
    if (v->speed >= 0.0f) {
        p.x = v->body.frame.fwd.x * 1.0f + v->body.frame.pos.x;
        p.z = v->body.frame.fwd.z * 1.0f + v->body.frame.pos.z;
    } else {
        p.x = v->body.frame.fwd.x * -1.0f + v->body.frame.pos.x;
        p.z = v->body.frame.fwd.z * -1.0f + v->body.frame.pos.z;
    }
    f32 out = 0.0f;
    if (p.x < g_LevelBoxMinX)
        out = g_LevelBoxMinX - p.x;
    if (p.x > g_LevelBoxMaxX)
        out = p.x - g_LevelBoxMaxX;
    if (p.z < g_LevelBoxMinZ)
        out = g_LevelBoxMinZ - p.z;
    if (p.z > g_LevelBoxMaxZ)
        out = p.z - g_LevelBoxMaxZ;
    if (out > 0.0f)
        return 1;
    if (World_GetSurfaceType(p.x, p.z, g_HeightCache) == SURFACE_WATER)
        return 1;
    f32 groundY = World_GetHeight(p.x, p.z, g_HeightCache, NULL);
    (void)(groundY < 0.8f);
    p = v->body.frame.pos;
    p.y = p.y - 0.12f;
    HalVec3 d;
    d.x = v->body.frame.fwd.x * 0.2f;
    d.y = v->body.frame.fwd.y * 0.2f;
    d.z = v->body.frame.fwd.z * 0.2f;
    if (v->speed < 0.0f) {
        d.x = -d.x;
        d.y = -d.y;
        d.z = -d.z;
    }
    ObjListIter it;
    WorldHit hit;
    for (u16 id = List_First(g_ObjListIds[OBJLIST_SOLID], &it); id != NODE_NIL; id = List_Next(&it)) {
        if (id == v->objId)
            continue;
        GameObj* o = Obj_Get(id);
        if (o->inst && Model_RayTest(o->inst, &p, &d, &hit))
            return 1;
    }
    return 0;
}
RE_HOOK(0x0047A0BB, PlayerAtst_IsBlocked);

// 0x00479d64: one shot (Weapon_Fire type 3, scale 1, 1, 1.5) from locator "a" (gun 0) or "b",
// started 0.2 back along the barrel. It is turned up to 3.5 degrees toward the best target
// in a 6 degree cone within 15 units (OBJLIST_SOLID), led for a shot speed of 10. Starts the recoil.
void __cdecl PlayerAtst_Fire(rsFoovars* v, s32 gun)
{
    f32 size[3] = { 1.0f, 1.0f, 1.5f };
    u8 lists[2] = { OBJLIST_SOLID, 0xff };
    ObjBody shot;   // vel is not set; AiMove_SteerToward reads the frame only [I]
    if (gun == 0) {
        Model_GetLocator(v->inst, "a", 0, &shot.frame, NULL, 0);
        v->recoilT = 0.0f;
    } else {
        Model_GetLocator(v->inst, "b", 0, &shot.frame, NULL, 0);
        v->recoilT = 0.0f;
    }
    shot.frame.pos.x = shot.frame.pos.x - shot.frame.fwd.x * 0.2f;
    shot.frame.pos.y = shot.frame.pos.y - shot.frame.fwd.y * 0.2f;
    shot.frame.pos.z = shot.frame.pos.z - shot.frame.fwd.z * 0.2f;
    AiConeQuery q;
    q.pos = shot.frame.pos;
    q.dir = shot.frame.fwd;
    q.coneDeg = 6.0f;
    q.maxRange = 15.0f;
    q.minRange = 0.0f;
    q.lists = lists;
    q.ignoreId = v->objId;
    q.skipFlag100 = 0;
    if (Ai_FindBestTarget(&q) == 0) {
        Weapon_Fire(SHOT_LASER_ATST, (s16)v->objId, &shot.frame, size, 1, 10.0f, 1.0f);
    } else {
        f32 maxTurn = 3.5f;
        GameObj* t = Obj_Get(q.ids[0]);
        ObjBody target;   // the target's frame is read as a whole ObjBody (with vel)
        if (t->inst == NULL) {
            target = *(ObjBody*)t->frame;
        } else {
            target = *(ObjBody*)t->frame;
            Object_GetCenter(t->inst, &target.frame.pos);
        }
        HalVec3 axis;
        AiMove_SteerToward(&shot, &target.frame.pos.x, 10.0f, &axis.x);
        target.frame.pos = axis;
        f32 angle = Ai_AngleTo(&shot.frame.pos.x, &target.frame.pos.x, &axis);
        if (crt_fabs(angle) > 0.009999999776482582) {
            if (angle > maxTurn)
                angle = maxTurn;
            else if (-maxTurn > angle)
                angle = -maxTurn;
            HalQuat rot;
            hal_QuatFromAxisAngle(&rot, &axis, angle);
            hal_QuatRotateVector(&rot, &shot.frame.fwd, &shot.frame.fwd);
            hal_QuatRotateVector(&rot, &shot.frame.up, &shot.frame.up);
        }
        Weapon_Fire(SHOT_LASER_ATST, (s16)v->objId, &shot.frame, size, 1, 10.0f, 1.0f);
    }
    sndAddEmitter(NULL, &v->body.frame.pos, &v->body.vel, 20.0f, 0.4f, 0, 0xd, 0x78, 0x28);
}
RE_HOOK(0x00479D64, PlayerAtst_Fire);

// Stops forward (backward) walking while blocked that way; walking the other way clears it.
static inline void Atst_ApplyBlocked(rsFoovars* v)
{
    if ((v->blockedFwd && v->speed > 0.0f) || (v->blockedBack && v->speed < 0.0f))
        v->speed = 0.0f;
    else if (v->speed > 0.0f && v->blockedBack)
        v->blockedBack = 0;
    else if (v->speed < 0.0f && v->blockedFwd)
        v->blockedFwd = 0;
}

static inline void Atst_CheckBlocked(rsFoovars* v, f32 dt)
{
    if (PlayerAtst_IsBlocked(v, dt)) {
        if (v->speed > 0.0f)
            v->blockedFwd = 1;
        else if (v->speed < 0.0f)
            v->blockedBack = 1;
    }
}

static inline void Atst_StepA(rsFoovars* v)
{
    v->stepA = 1;
    sndAddEmitter(NULL, &v->body.frame.pos, &v->body.vel, 16.0f, 0.5f, 0, 6, 0x78, 0x32);
    v->stepB = 0;
}

static inline void Atst_StepB(rsFoovars* v)
{
    v->stepB = 1;
    sndAddEmitter(NULL, &v->body.frame.pos, &v->body.vel, 18.0f, 0.6f, 0, 5, 0x78, 0x32);
    v->stepA = 0;
}

// 0x00478fc4: walking. Pitch axis = speed (3, 5 with ACT_BOOST, x4 with ACT_VIEW in the
// alternative steering mode or while dying); the turn axis turns the walker by turn * pitch axis
// degrees (so only while walking, mirrored backwards). With ACT_BRAKE held the stick moves the
// head instead (free look). A centred stick walks on at +-2 to the next standing phase of the
// walk cycle. Footstep sounds at fixed phases, ground height from the terrain, guns on ACT_FIRE.
// Quirk: the dead zone (0.1) zeroes a copy of the turn axis that nothing reads; the turn uses
// the raw axis.
void __cdecl PlayerAtst_Control(rsFoovars* v, f32 dt)
{
    s32 player = 0;
    if (!Ctrl_IsActionDown(0, ACT_BRAKE)) {
        f32 turn = g_CtrlAxes[0][1];
        f32 fwd = g_CtrlAxes[0][0];
        if (v->lookTimer == 0.0f) {
            if (crt_fabs(turn) < 0.10000000149011612)
                turn = 0.0f;
            if (crt_fabs(fwd) < 0.10000000149011612)
                fwd = 0.0f;
            f32 gear = Ctrl_IsActionDown(0, ACT_BOOST) ? 5.0f : 3.0f;
            v->speed = fwd * gear;
            f32 boost = (Ctrl_IsActionDown(0, ACT_VIEW) && ((g_PlayerCtrlFlags[0] & CTRLF_ALT_MODE) || g_PlayerDying))
                            ? 4.0f : 1.0f;
            v->speed = v->speed * boost;
        } else {
            v->lookTimer = v->lookTimer - dt;
            if (v->lookTimer < 0.0f)
                v->lookTimer = 0.0f;
        }
        (void)turn;
        Atst_ApplyBlocked(v);
        Atst_CheckBlocked(v, dt);
        if (crt_fabs(v->speed) > 0.05000000074505806) {
            f32 deg = g_CtrlAxes[0][1] * fwd;
            HalQuat q;
            hal_QuatFromUnitAxisAngle(&q, &v->body.frame.up, deg);
            hal_QuatRotateVector(&q, &v->body.frame.fwd, &v->body.frame.fwd);
            hal_QuatRotateVector(&q, &v->body.frame.up, &v->body.frame.up);
            Frame_OrthonormalizeSnap(&v->body.frame);
        }
        if (g_JoystickStates[0].valid != 1 ||
            (Ctrl_IsActionDown(0, ACT_VIEW) && ((g_PlayerCtrlFlags[0] & CTRLF_ALT_MODE) || g_PlayerDying))) {
            v->headYawTarget = 0.0f;
            v->headPitchTarget = 0.0f;
        } else {
            player = 0;
            if (!Ctrl_IsActionDown(player, ACT_BOOST) &&
                !(Ctrl_IsActionDown(player, ACT_VIEW) &&
                  ((g_PlayerCtrlFlags[player] & CTRLF_ALT_MODE) || g_PlayerDying))) {
                v->headYawTarget = g_CtrlAxes[player][1] * 80.0f;
                v->headPitchTarget = g_CtrlAxes[player][0] * -30.0f;
            }
        }
    } else {
        Atst_ApplyBlocked(v);
        Atst_CheckBlocked(v, dt);
        if (v->settling)
            v->speed = 0.0f;
        v->headYawTarget = g_CtrlAxes[player][1] * 80.0f;
        v->headPitchTarget = g_CtrlAxes[player][0] * -30.0f;
        v->lookTimer = 0.06f;
    }

    // Standing still: walk on to the nearest standing phase (0.36..0.53 or 0.6..0.83 are the
    // two standing ranges).
    if (v->speed == 0.0f) {
        v->settling = 0;
        v->lookTimer = 0.0f;
        f32 t = v->animT;
        if (t > 0.83f || t < 0.36f) {
            if (t > 0.13f && t < 0.36f) {
                v->speed = -2.0f;
                v->settling = 1;
            } else if (t > 0.83f) {
                v->speed = 2.0f;
                v->settling = 1;
            }
        } else if (t <= 0.83f && t > 0.6f) {
            v->speed = -2.0f;
            v->settling = 1;
        } else if (t < 0.53f) {
            v->speed = 2.0f;
            v->settling = 1;
        }
    }

    // Footstep sounds, once per half cycle each.
    f32 t = v->animT;
    if (v->speed > 0.5f) {
        if (t >= 0.0176f && t < 0.16f && !v->stepB)
            Atst_StepB(v);
        else if (t >= 0.16f && t < 0.545f && !v->stepA)
            Atst_StepA(v);
        else if (t >= 0.545f && t < 0.625f && !v->stepB)
            Atst_StepB(v);
        else if (t >= 0.625f && t < 1.0f && !v->stepA)
            Atst_StepA(v);
    } else if (v->speed < -0.5f) {
        if (t < 1.0f && t > 0.625f && !v->stepA)
            Atst_StepA(v);
        else if (t < 0.59f && t > 0.545f && !v->stepB)
            Atst_StepB(v);
        else if (t < 0.53f && t > 0.16f && !v->stepA)
            Atst_StepA(v);
        else if (t < 0.12f && t > 0.0176f && !v->stepB)
            Atst_StepB(v);
    }

    if (v->headYaw != v->headYawTarget)
        v->headYaw = (v->headYawTarget - v->headYaw) * dt * 3.0f + v->headYaw;
    if (v->headPitch != v->headPitchTarget)
        v->headPitch = (v->headPitchTarget - v->headPitch) * dt * 3.0f + v->headPitch;

    if (v->speed > 0.0f) {
        v->animLen = 1.0f / (v->speed * v->strideRate);
        atst_AnimSetLength(v->AnimationObjectHandle, v->animLen);
        v->animT = dt / v->animLen + v->animT;
        if (v->animT > 1.0f)
            v->animT = v->animT - 1.0f;
        atst_AnimSetTime(v->AnimationObjectHandle, v->animT * v->animLen);
    } else if (v->speed < 0.0f) {
        v->animLen = -1.0f / (v->speed * v->strideRate);
        atst_AnimSetLength(v->AnimationObjectHandle, v->animLen);
        v->animT = v->animT - dt / v->animLen;
        if (v->animT < 0.0f)
            v->animT = v->animT + 1.0f;
        atst_AnimSetTime(v->AnimationObjectHandle, v->animT * v->animLen);
    }

    v->body.vel.x = v->body.frame.fwd.x * v->speed * 0.1f;
    v->body.vel.y = v->body.frame.fwd.y * v->speed * 0.1f;
    v->body.vel.z = v->body.frame.fwd.z * v->speed * 0.1f;
    v->body.frame.pos.x = v->body.vel.x * dt + v->body.frame.pos.x;
    v->body.frame.pos.z = v->body.vel.z * dt + v->body.frame.pos.z;
    v->body.frame.pos.y = World_GetHeight(v->body.frame.pos.x, v->body.frame.pos.z, g_HeightCache, NULL);

    if (v->fireTimer != 0.0f) {
        v->fireTimer = v->fireTimer - dt;
        if (v->fireTimer < 0.0f)
            v->fireTimer = 0.0f;
    }
    if (v->fireTimer == 0.0f && (Ctrl_IsActionDown(player, ACT_FIRE) || v->gunSide == 1)) {
        PlayerAtst_Fire(v, v->gunSide);
        v->gunSide ^= 1;
        v->fireTimer = v->gunSide ? 0.1f : 0.4f;
    }

    if (v->recoilT < 1.0f) {
        v->recoilT = dt * 5.0f + v->recoilT;
        if (v->recoilT > 1.0f) {
            v->recoilT = 1.0f;
            v->recoil = 0.0f;
        } else if (v->recoilT >= 0.2f) {
            v->recoil = 1.0f - (v->recoilT - 0.2f) * 1.25f;
        } else {
            v->recoil = v->recoilT * 5.0f;
        }
    }
}
RE_HOOK(0x00478FC4, PlayerAtst_Control);

// 0x004783a7: the player's AT-ST walker (Camera_SetupAtstPlayer creates it). It drives player 0's
// craft record: the camera, HUD and radar see it as the player craft. While it lives the camera
// settings at 0x5f6910 are replaced with the walker's (copy at 0x5f9b40) and cheat bit 0x100 is
// off. Destroyed at 300 damage: the head flies off (SfxObj_Detach) and the walker stops.
s32 __cdecl PlayerAtst_Handler(GameObj* obj, s16 msg, void* data)
{
    rsFoovars* foo = obj->data;
    if (msg != MSG_DESTROY && (g_LoopFlags & LOOP_CUTSCENE_CAM))
        return 1;
    CraftVars* cv = Player_Craft(0);
    switch ((u16)msg) {
    case MSG_CREATE: {
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(rsFoovars) <= OBJ_UMEM_SMALL_SIZE", kRsmathFile, 0x553);
        foo->CamCopy = gsys_malloc(0x3c0, 0);
        if (foo->CamCopy == NULL)
            Assert_Fail("foo->CamCopy", kRsmathFile, 0x559);
        hal_MemCopy(foo->CamCopy, g_AtstCamTable, 0x3c0);
        hal_MemCopy(g_AtstCamTable, g_AtstCamValues, 0x3c0);
        foo->savedCheat100 = (g_PlayerCtrlFlags[0] & CTRLF_CROSSHAIRS) != 0;
        g_PlayerCtrlFlags[0] &= ~CTRLF_CROSSHAIRS;
        cv = Player_Craft(0);
        cv->inst = Model_CreateInst("atst");
        foo->inst = cv->inst;
        if (cv->inst == NULL)
            Assert_Fail("cv->inst != NULL", kRsmathFile, 0x568);
        cv->inst->lodDist = g_AtstLodDist;
        cv->objId = obj->id;
        obj->inst = cv->inst;
        obj->frame = &cv->body;
        g_Players[0].objId = obj->id;
        cv->player = 0;
        u16 status = CRAFTST_PLAYER;
        Craft_PlaceAtStart(cv, NULL);
        PlayerAtst_Reset(foo, status);
        List_Insert(g_ObjListIds[OBJLIST_PLAYER], obj);
        List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        foo->scale = 1.0f / foo->inst->def->radius * 0.2f;
        Shadow* sh = Shadow_Create(0.18f, 0.18f, SHADOW_BLOB);
        sh->fadeHeight = 1.0f;
        sh->offsFwd = -0.08f;
        sh->heightShift = 0.0f;
        sh->maxAlpha = 0.5f;
        cv->shadow = sh;
        foo->tnode_Body = Model_FindNode(foo->inst, "atst_hed", (void**)&foo->headInfo);
        if (foo->tnode_Body == NULL)
            Assert_Fail("foo->tnode_Body != NULL", kRsmathFile, 0x589);
        foo->tnode_Guns = Model_FindNode(foo->inst, "atst_chn", (void**)&foo->gunInfo);
        if (foo->tnode_Guns == NULL)
            Assert_Fail("foo->tnode_Guns != NULL", kRsmathFile, 0x58b);
        foo->headYaw = 0.0f;
        foo->headPitch = 0.0f;
        foo->speed = 0.1f;
        foo->objId = obj->id;
        foo->recoilT = 1.0f;
        foo->recoil = 0.0f;
        foo->fireTimer = 0.0f;
        foo->gunSide = 0;
        foo->headYawTarget = 0.0f;
        foo->headPitchTarget = 0.0f;
        foo->lookTimer = 0.0f;
        foo->blockedBack = 0;
        foo->blockedFwd = 0;
        foo->stepA = 1;
        foo->stepB = 0;
        foo->health = 300.0f;
        foo->headObj = NODE_NIL;
        foo->settling = 0;
        foo->unk_9f = 0;
        foo->animIdx = ANIM_TYPE_WALK;
        foo->strideRate = 0.5f / foo->scale;
        foo->AnimationData[ANIM_TYPE_WALK] = atst_AnimLoad("imp_stuff/atst_walk");
        if (foo->AnimationData[ANIM_TYPE_WALK] == NULL)
            Assert_Fail("foo->AnimationData[ANIM_TYPE_WALK] != NULL", kRsmathFile, 0x5ad);
        foo->AnimationData[ANIM_TYPE_START] = NULL;
        foo->AnimationData[ANIM_TYPE_STOP] = NULL;
        foo->AnimationObjectHandle = atst_AnimCreate(foo->inst->nodes[0].child, foo->AnimationData[foo->animIdx]);
        if (foo->AnimationObjectHandle == 0)
            Assert_Fail("foo->AnimationObjectHandle != 0", kRsmathFile, 0x5b1);
        foo->AnimationHandle = atst_AnimEnableTrack(foo->AnimationObjectHandle, 0);
        if (foo->AnimationHandle == 0)
            Assert_Fail("foo->AnimationHandle != 0", kRsmathFile, 0x5b3);
        foo->animT = 0.0f;
        foo->animLen = 1.0f / (foo->speed * foo->strideRate);
        atst_AnimSetLength(foo->AnimationObjectHandle, foo->animLen);
        atst_AnimSetTime(foo->AnimationObjectHandle, 0.0f);
        Obj_ClearFlag10(obj);
        obj->flags &= (u16)~OBJF_MODE_MASK;
        obj->flags |= OBJF_MODE_MASK;
        foo->body = cv->body;
        break;
    }
    case MSG_DESTROY:
        hal_MemCopy(g_AtstCamTable, foo->CamCopy, 0x3c0);
        gsys_free(foo->CamCopy);
        if (foo->savedCheat100)
            g_PlayerCtrlFlags[0] |= CTRLF_CROSSHAIRS;
        gsys_free(cv->shadow);
        Model_FreeInst(cv->inst);
        Secondary_Free();
        break;
    case MSG_UPDATE: {
        f32* dt = data;
        if (foo->health > 0.0f)
            PlayerAtst_Control(foo, *dt);
        cv->body = foo->body;
        PlayerAtst_UpdateCamera(foo, *dt);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if (foo->health > 0.0f) {
            atst_AnimApply(foo->AnimationObjectHandle);
            // Head: the free-look turn on top of the walk animation.
            HalMatrix* m = NodeAnim_Matrix(foo->tnode_Body);
            NodeAnimInfo* info = foo->headInfo;
            (void)info;
            HalMatrix rot, anim;
            hal_MtxSetRotX(&rot, -foo->headPitch);
            hal_MtxRotateY(&rot, foo->headYaw);
            hal_MemCopy(&anim, m, sizeof(HalMatrix));
            hal_MtxMul(&anim, &rot, m);
            // Guns: rest transform, moved back by the recoil.
            m = NodeAnim_Matrix(foo->tnode_Guns);
            info = foo->gunInfo;
            NodeAnim_Begin(m, info);
            NodeAnim_Rest(m, info);
            hal_MtxAddTranslation(m, 0.0f, 0.0f, foo->recoil * 8.0f);
            NodeAnim_End(m, info);
        }
        Frame_ToMatrix(ModelInst_Matrix(cv->inst), &cv->body.frame, 0.2f);
        Frame_ToMatrix(&Player_Craft(0)->orient, &cv->body.frame, 1.0f);
        Model_ReleaseSphereSlot(cv->inst);
        if (cv->statusFlags & CRAFTST_HIDDEN)
            break;
        if (Viewport_Camera(cv->player)->mode != CAMMODE_COCKPIT) {
            Model_Draw(args->view, cv->inst, &cv->body.frame, 1.0f);
            if (foo->headObj != NODE_NIL)
                msg_SendToList(foo->headObj, MSG_DRAW_CHILD, data);
            if (!(cv->statusFlags & CRAFTST_NO_SHADOW))
                Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &cv->body.frame, cv->shadow);
        }
        Craft_DrawHud(0, args, &cv->body.frame);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        if (hit->pos != NULL) {
            HalVec3 p;
            Sfx_BacktrackPos(hit->pos, NULL, &p.x, -0.1f);
            Sfx_SpawnSmokePuff(&p, 0.05f, 0.2f);
            Explosion_Spawn(&p, 0.2f);
        }
        if (foo->health > 0.0f && (foo->health = foo->health - (f32)hit->damage) <= 0.0f) {
            HalVec3 c;
            Object_GetCenter(foo->inst, &c);
            c.y = c.y - 0.12f;
            Shockwave_Spawn(&foo->body.frame.pos);
            Sfx_SpawnSmokeEmitter(&c, -1, 1.2f, 0.5f, 0.6f, 10.0f);
            Explosion_Spawn(&c, 3.0f);
            sndAddEmitter(NULL, &foo->body.frame.pos, &foo->body.vel, 24.0f, 0.7f, 0, 0x21, 0x7d, 0x50);
            AtstDetachParams d;
            Sfx_RandomDirFromCamera(NULL, &d.vel, 0.0f, 5, -15, 1);
            d.vel.x = d.vel.x * -2.0f;
            d.vel.y = d.vel.y * -2.0f;
            d.vel.z = d.vel.z * -2.0f;
            d.spin = 180.0f;
            d.drag = 0.5f;
            d.offset.x = 0.0f;
            d.offset.y = -0.05f;
            d.offset.z = 0.0f;
            d.gravity = 4.0f;
            d.life = -3.0f;
            foo->headObj = atst_Detach(&d, obj, "atst_hed");
        }
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_RESET:
        Craft_PlaceAtStart(Player_Craft(0), &Player_Craft(0)->body.frame.pos.x);
        PlayerAtst_Reset(foo, CRAFTST_INVULN);
        Secondary_ResetAll();
        break;
    case MSG_PIECE_LANDED:
        *(u16*)data = NODE_NIL;
        g_LoopEvents |= LOOPEV_LOST;
        break;
    }
    return 1;
}
RE_HOOK(0x004783A7, PlayerAtst_Handler);
