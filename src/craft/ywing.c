// Y-wing handler (funcmap ywing.c, 0x00425a80..).
#include "craft/craft_fire.h"
#include "craft/craft_anim.h"
#include "craft/craft_tuning.h"
#include "craft/cockpit_view.h"
#include "main/sim.h"

#include <windows.h>

typedef struct YwingVars YwingVars;
struct YwingVars {
    s32 player;            // +0x00
    s16 aimId;             // +0x04 -1 at init [I]
    u8 unk_06[2];
    f32 turretYawTarget;   // +0x08 degrees: asin of the target's side offset (-90 .. 90)
    f32 turretYaw;         // +0x0c follows turretYawTarget at 15 deg/s
    NodeAnimInfo* gunInfo; // +0x10 top turret "tpgn_trn" (gun_tn)
    void* gun_tn;          // +0x14
};

// 0x00425d50: throttle, Craft_Fly, chase camera. Unlike the A-wing the target has no cruise
// creep: brake -0.1125, boost +0.075 per frame, target kept in 1.6875..3.375.
void __cdecl Ywing_Control(YwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    f32 camDist = 0.28125f;

    if (Player_Craft(cv->player)->statusFlags & CRAFTST_PLAYER) {
        f32 target = cv->targetSpeed;
        const f32 frames = Frame_Steps(dt);
        if (!Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST))
            Craft_ThrottleFromStick(&target, &camDist, 0, dt);
        if (Ctrl_IsActionDown(vars->player, ACT_BRAKE) && !Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target - 0.1125f * frames;
            camDist = camDist - 0.375f;
        }
        if (target < 1.6875f)
            target = 1.6875f;
        if (Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            target = target + 0.075f * frames;
            camDist = camDist + 0.375f;
        }
        if ((Craft_GetBoostState() > 0 && !Ctrl_IsActionDown(vars->player, ACT_BRAKE)) ||
            Ctrl_IsActionDown(vars->player, ACT_BOOST)) {
            if (Craft_GetSFoil(0) == 0)
                Craft_SetSFoil(0, 1, 0.0f);
        } else if (Craft_GetSFoil(0) == 1 && Craft_GetSFoilTime(0) == 0.0f) {
            Craft_SetSFoil(0, 1, 0.5f);
        }
        if (target > 3.375f)
            target = 3.375f;
        Craft_UpdateEngineEffects(target, cv->speed, 1.0f, 1, 0);
        cv->targetSpeed = target;
        Craft_StepSpeed(cv, target, dt);
    }
    Craft_Fly(cv, dt);
    Camera_UpdateCraft(vars->player, 0.28125f, 0.28125f, &Player_Craft(vars->player)->orient, 1.0f, dt);
}
RE_HOOK(0x00425D50, Ywing_Control);

void __cdecl Ywing_Update(YwingVars* vars, f32 dt);

// The Y-wing always carries the ion cannon in secondary slot 1 (type 1, 255 shots).
static void __cdecl Ywing_SetupIonCannon(void)
{
    Secondary_Setup(1, SECONDARY_CHARGED, 0xff, 0);
}

void __cdecl Ywing_Init(YwingVars* yv, s32 player, u16 status);

// 0x0042685f: player Ywing object (vars 0x18 bytes): create/destroy/update/draw/hit/reset.
s32 __cdecl Ywing_Handler(GameObj* obj, s16 msg, f32* data)
{
    static const CraftDesc d = {
        sizeof(YwingVars), "ywing", "yv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\ywing.c", 541, 551,
        ((void*)(RE_ADDR(0x005EA790))), 0.15f, 0.3f, 3, FREE_CIFR_FIRST,
        ((void (__cdecl*)(void*, s32, u16))(Ywing_Init)), ((void (__cdecl*)(void*, f32))(Ywing_Control)), ((void (__cdecl*)(void*, f32))(Ywing_Update)), Ywing_SetupIonCannon,
    };
    return Craft_HandleMsg(obj, msg, data, &d);
}
RE_HOOK(0x0042685F, Ywing_Handler);

// 0x00426055: one laser from locator "a" (sub gun & 1); cockpit offsets at 0x5ea798.
void __cdecl Ywing_FireLasers(YwingVars* vars, u32 gun, f32* outPos)
{
    CraftVars* cv = Player_Craft(vars->player);
    ObjFrame shot;
    Craft_GunLocator(cv, "a", gun & 1, &shot);
    if (Craft_InCockpit(vars->player))
        Craft_LocalToWorld(&shot.pos, ((const u8*)(RE_ADDR(0x005EA798))) + (gun & 1) * 0xc, cv);
    Weapon_Fire(SHOT_LASER, cv->objId, &shot, ((const void*)(RE_ADDR(0x005EA760))), 1, 12.5f, cv->damageScale);
    FF_PlayEffect(8, -1, -1, -1, 0);
    Craft_StoreShotPos(outPos, &shot);
}
RE_HOOK(0x00426055, Ywing_FireLasers);
static const CraftTuning kYwingTuning = {
    .speed = 2.25f,
    .accelStep = 0.025f,
    .decelStep = 0.1125f,
    .turnScale = 1.3f,
    .bankTurnGain = 2.0f,
    .unk_104 = 15.0f,
    .hoverHeight = 10.0f,
    .rollGain = -40.0f,
    .pitchGain = -35.0f,
    .yawGain = 60.0f,
    .bankLimit = 60.0f,
    .pitchLimit = 180.0f,
    .pitchRecoverRate = 0.75f,
    .levelRate = 2.0f,
    .hitRollKick = 10.0f,
    .rollImpulseDecay = 5.0f,
    .unk_144 = 40.0f,
    .hitPitchKick = 5.0f,
    .pitchImpulseDecay = 5.0f,
    .unk_154 = 40.0f,
    .deadzoneX = 0.1f,
    .deadzoneY = 0.15f,
    .refireTimer = 0.0f,
    .refireDelay = 0.25f,
    .refireDelayMulti = 0.5f,
    .unk_170 = 0.0f,
    .unk_174 = 0.25f,
};

// 0x00425a80: Y-wing setup: tuning, shields 350, turret node, throttle 1.6875 .. 3.375.
void __cdecl Ywing_Init(YwingVars* yv, s32 player, u16 status)
{
    CraftVars* cv = Craft_InitBegin(&yv->player, player, status, CRAFT_YWING, 350);
    Craft_ApplyTuning(cv, &kYwingTuning, true);
    yv->aimId = -1;
    yv->turretYawTarget = 0.0f;
    yv->turretYaw = 0.0f;
    yv->gun_tn = Craft_FindNode(cv, "tpgn_trn", (void**)&yv->gunInfo, "yv->gun_tn != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\ywing.c", 139);
    Craft_InitSpeed(1.6875f, 2.25f, 3.375f, 0.375f, 0.1125f, 0.075f, cv);
}
RE_HOOK(0x00425A80, Ywing_Init);

// Turret muzzle offset in cockpit view (Craft_LocalToWorld).
static const HalVec3 kYwingTurretCockpit = {0.0f, -0.1f, -1.2f};   // 0x005ea7c0
static const HalVec3 kYwingRight = {1.0f, 0.0f, 0.0f};             // 0x005ea7b0

// 0x00426126: the top ion turret aims at the auto-aim target (range 11, cone cos 0.965, shot
// speed 10): yaw = asin of the target direction's x in the craft frame, measured from the
// "scnd" locator (or the cockpit offset in cockpit view); it pitches up to 22.5 degrees, only
// toward a target below the locator. The yaw turns at 15 deg/s, the pitch snaps.
void __cdecl Ywing_AimTurret(CraftVars* cv, YwingVars* vars, f32 dt)
{
    HalVec3 aim;
    f32 pitch;
    u16 id = Craft_FindAimTargetW(&cv->body, &aim, (u16)vars->aimId, 11.0f, 0.965f, 10.0f);
    if (id != NODE_NIL) {
        HalMatrix world, inv;
        ObjFrame loc;
        HalVec3 l, d;
        vars->aimId = (s16)id;
        Frame_ToMatrix(&world, &cv->body.frame, 1.0f);
        hal_MtxInverse(&inv, &world);
        Model_GetLocator(cv->inst, "scnd", 0, &loc, NULL, 0);
        if (Viewport_Camera(vars->player)->mode == CAMMODE_COCKPIT)
            Craft_LocalToWorld(&loc.pos, &kYwingTurretCockpit, cv);
        hal_MtxTransformPoint(&inv, &aim, &d);
        hal_MtxTransformPoint(&inv, &loc.pos, &l);
        d.x = d.x - l.x;
        d.y = d.y - l.y;
        d.z = d.z - l.z;
        hal_VecNormalize(&d);
        f32 y = d.y;
        d.y = 0.0f;
        f32 horiz = hal_VecNormalize(&d);
        vars->turretYawTarget = Math_Asin(hal_VecDot(&d, (HalVec3*)&kYwingRight)) * 57.295776f;
        if (y < 0.0f) {
            pitch = Math_Acos(horiz) * 57.295776f;
            if (pitch > 22.5f)
                pitch = 22.5f;
        } else {
            pitch = 0.0f;
        }
    } else {
        vars->turretYawTarget = 0.0f;
        pitch = 0.0f;
    }
    if (vars->turretYaw < vars->turretYawTarget) {
        vars->turretYaw = 15.0f * dt + vars->turretYaw;
        if (vars->turretYaw > vars->turretYawTarget)
            vars->turretYaw = vars->turretYawTarget;
    } else {
        vars->turretYaw = vars->turretYaw - 15.0f * dt;
        if (vars->turretYaw < vars->turretYawTarget)
            vars->turretYaw = vars->turretYawTarget;
    }
    Ywing_AnimTurret(vars->gun_tn, vars->gunInfo, vars->turretYaw, pitch);
}
RE_HOOK(0x00426126, Ywing_AimTurret);

// 0x004263a1: rest rotation, then pitch, then yaw.
void __cdecl Ywing_AnimTurret(void* node, NodeAnimInfo* info, f32 yawDeg, f32 pitchDeg)
{
    HalMatrix* m = NodeAnim_Matrix(node);
    NodeAnim_Begin(m, info);
    NodeAnim_Rest(m, info);
    hal_MtxRotateX(m, pitchDeg);
    hal_MtxRotateY(m, yawDeg);
    NodeAnim_End(m, info);
}
RE_HOOK(0x004263A1, Ywing_AnimTurret);

// 0x0042650d: lasers (mode 0 alternates the two guns, mode 1 fires both; sound 2 at the shot),
// the proton torpedoes (slot 0, action 0xe) and the ion cannon (slot 1, action 0x11), then the
// top turret.
void __cdecl Ywing_Update(YwingVars* vars, f32 dt)
{
    CraftVars* cv = Player_Craft(vars->player);
    CockpitVars* cockpit = Obj_Get(Player_Craft(cv->player)->cockpitId)->data;
    if (Craft_IsPlayerControlled(cv)) {
        if (Craft_LaserTrigger(cv, vars->player, dt)) {
            HalVec3 shot;
            if (cv->fireMode == 1) {
                cv->refireTimer += cv->refireDelayMulti;
                Ywing_FireLasers(vars, cv->gunIndex, &shot.x);
                Ywing_FireLasers(vars, cv->gunIndex + 1, &shot.x);
                cv->gunIndex ^= 2;
            } else {
                cv->refireTimer += cv->refireDelay;
                Ywing_FireLasers(vars, cv->gunIndex, &shot.x);
                cv->gunIndex = (cv->gunIndex + 1) & 1;
            }
            sndAddEmitter(NULL, &shot, &cv->body.vel, 20.0f, 0.2f, 0, 2, 0x5a, 0x28);
        }
        u16 target;
        if (Secondary_Update(0, dt, &cv->body, cv->inst, Ctrl_IsActionDown(vars->player, ACT_SECONDARY), &target,
                               cv->objId)) {
            Secondary_Fire(0, cv->objId, &cv->body, cv->inst, cv->secondaryType, cv->gunIndex, target);
            if (Craft_InCockpit(cv->player))
                cockpit->hideTimer = 2.0f;
            FF_PlayEffect(9, -1, -1, -1, 0);
        }
        if (Secondary_Update(1, dt, &cv->body, cv->inst, Ctrl_IsActionDown(vars->player, ACT_SPECIAL), &target,
                               cv->objId)) {
            Secondary_Fire(1, cv->objId, &cv->body, cv->inst, SECONDARY_CHARGED, cv->gunIndex, target);
            FF_PlayEffect(5, -1, -1, -1, 0);
        }
#ifdef RE_ENHANCEMENTS
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE) && !Secondary_CancelBomb()) {
#else
        if (Ctrl_IsActionDown(vars->player, ACT_FIRE_MODE)) {
#endif
            cv->fireMode ^= 1;
            cv->gunIndex = 0;
        }
    }
    Ywing_AimTurret(cv, vars, dt);
    Craft_UpdateTrails(0, dt);
}
RE_HOOK(0x0042650D, Ywing_Update);

// ---------------------------------------------------------------------------------------------
// Debug helpers that follow the Y-wing code in the EXE (funcmap ywing.c).

RE_FUNC(0x0056F060, u32, __fastcall, dbg_CaptureScreen, (u8** outPixels, u16* outW, u16* outH, u8* outBpp));
RE_FUNC(0x0056F5C0, void, __fastcall, dbg_HalPrint, (const char* s));
RE_FUNC(0x00584B00, u32, __cdecl, dbg_GsysFreeMemory, (void));
RE_FUNC(0x0059E470, s32, __cdecl, dbg_sprintf, (char* buf, const char* fmt, ...));
RE_FUNC(0x0059EBF0, void*, __cdecl, dbg_fopen, (const char* name, const char* mode));
RE_FUNC(0x0059E740, u32, __cdecl, dbg_fwrite, (const void* buf, u32 size, u32 n, void* f));
RE_FUNC(0x0059E9A0, s32, __cdecl, dbg_fclose, (void* f));

// 00426d20: saves the front buffer to the first free "<prefix>NNN.bmp" (000..099; when all
// exist, 099 is overwritten). 24-bit bottom-up BMP with the 12-byte core header. Quirk kept:
// rows are not padded to 4 bytes, so widths that are not a multiple of 4 give a skewed image.
void __cdecl Debug_SaveScreenshot(char* prefix)
{
    u8* pixels;
    u16 w, h;
    u8 bpp;
    if ((u8)dbg_CaptureScreen(&pixels, &w, &h, &bpp) == 0)
        return;
    u32 fileSize = (u32)w * h * 3 + 0x1a;
    u8 hdr[0x1a] = {
        'B', 'M',
        (u8)fileSize, (u8)(fileSize >> 8), (u8)(fileSize >> 16), (u8)(fileSize >> 24),
        0, 0, 0, 0,
        0x1a, 0, 0, 0,                  // pixel data offset
        0x0c, 0, 0, 0,                  // BITMAPCOREHEADER
        (u8)w, (u8)(w >> 8), (u8)h, (u8)(h >> 8),
        1, 0,                           // planes
        0x18, 0,                        // bits per pixel
    };
    char name[80];
    for (s32 i = 0; i < 100; i++) {
        dbg_sprintf(name, "%s%03d.bmp", prefix, i);
        void* f = dbg_fopen(name, "rb");
        if (f == NULL)
            break;
        dbg_fclose(f);
    }
    u8* row = gsys_malloc((u32)w * 3, 0);
    if (row != NULL) {
        void* f = dbg_fopen(name, "wb");
        if (f != NULL) {
            dbg_fwrite(hdr, 0x1a, 1, f);
            for (s32 y = 0; y < (s32)h; y++) {
                u8* d = row;
                const u8* s = pixels + ((s32)h - 1 - y) * (s32)w * 3;
                for (s32 x = 0; x < (s32)w; x++) {
                    d[0] = s[2];        // RGB -> BGR
                    d[1] = s[1];
                    d[2] = s[0];
                    s += 3;
                    d += 3;
                }
                dbg_fwrite(row, w, 3, f);
            }
            dbg_fclose(f);
        }
        gsys_free(row);
    }
    gsys_free(pixels);
}
RE_HOOK(0x00426D20, Debug_SaveScreenshot);

// 00427007: prints the free physical/virtual memory and the gsys heap use (64 MB pool) with
// the HAL debug font. No callers.
void __cdecl Debug_PrintMemory(void)
{
    MEMORYSTATUS ms;
    char buf[80];
    ms.dwLength = sizeof(ms);
    GlobalMemoryStatus(&ms);
    dbg_sprintf(buf, "Available: Phys: %d\n           Virt: %d", ms.dwAvailPhys, ms.dwAvailVirtual);
    dbg_HalPrint(buf);
    dbg_sprintf(buf, "GSYS-used: %d", 0x4000000 - dbg_GsysFreeMemory());
    dbg_HalPrint(buf);
}
RE_HOOK(0x00427007, Debug_PrintMemory);
