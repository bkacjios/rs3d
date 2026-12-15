// Player craft damage feedback (src/craft/craft_fx.c per the funcmap, medium confidence;
// 0x00413e8e..0x00414510): hit sound, shield damage, pilot hit speech, kill, explosion rumble.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "simulation/craft_fn.h"
#include "simulation/craft_fire.h"

RE_FUNC(0x0040E5B0, void, __cdecl, Craft_SayWarning, (s32 line, u16 prio));

#define g_LastPilotLine   RE_GLOBAL(0x005E9380, s32)   // Craft_SayOnce/SayWarning: last line spoken
#define g_HitLines        RE_ARRAY(0x005E9350, s32)    // [6] pilot hit lines
#define g_HitLines15      RE_ARRAY(0x005E9368, s32)    // [6] the same for level 15's pilot
#define g_RumbleCraft     RE_GLOBAL(0x00645F78, CraftVars*)   // CraftFx_ExplosionRumble listener
#define g_FFDisabled      RE_GLOBAL(0x007ACFA8, u8)
#define g_GameOptionBits  RE_GLOBAL(0x0070424C, u32)   // [I] bits 0x2 / 0x4: wider explosion rumble

// Level 15 has its own pilot: its speech ids replace the usual ones (0x28c is its "none").
static inline s32 Pilot_Line(s32 usual, s32 level15)
{
    return g_GameLevel != 15 ? usual : level15;
}

// 0x00413e8e: hit sound (fx 0x1b) at the craft.
void __cdecl CraftFx_PlayHitSound(CraftVars* cv)
{
    sndAddEmitter(NULL, &cv->body.frame.pos, &cv->body.vel, 24.0f, 0.6f, 0, 0x1b, 0x7f, 0x5a);
}
RE_HOOK(0x00413E8E, CraftFx_PlayHitSound);

// Random 0 .. 63/64.
static inline f32 CraftFx_Rand64(void)
{
    return (f32)(crt_rand() & 0x3f) / 64.0f;
}

// 0x0041416d: pilot comment on a hit, at most every 5 s (g_WarningTimer) and on half of the
// hits: a random hit line other than the last one. The X-wing, Y-wing and Naboo pilots, while
// g_RegenEnabled is set, may instead say line 0x112 (above 25 % shields, 20 %), or a warning
// pair (10 %), or line 0x102 (10 % of the rest). Quirk: in that case the plain hit line is not
// remembered as the last line.
void __cdecl CraftFx_DamageSpeech(CraftVars* cv)
{
    s32 line = g_LastPilotLine;
    if (g_WarningTimer > 0.0f)
        return;
    if (!(CraftFx_Rand64() < 0.5f))
        return;
    while (line == g_LastPilotLine) {
        if (g_GameLevel != 15)
            line = g_HitLines[(s32)((f32)(crt_rand() & 0x3f) / 10.666667f)];
        else
            line = g_HitLines15[(s32)((f32)(crt_rand() & 0x3f) / 10.666667f)];
    }
    s32 type = cv->craftType;
    if (type >= 0 && (type <= 1 || type == 8)) {
        if (g_RegenEnabled == 1) {
            if (CraftFx_Rand64() < 0.2f && g_LastPilotLine != 0x112 && cv->health / cv->maxHealth > 0.25f) {
                line = 0x112;
                g_LastPilotLine = line;
            } else if (CraftFx_Rand64() < 0.1f) {
                do {
                    line = (s32)((f32)(crt_rand() & 0x3f) / 32.0f + (f32)Pilot_Line(0x109, 0x28c));
                } while (line == g_LastPilotLine);
                Craft_SayWarning(line, 0);
                g_LastPilotLine = line;
                line = (s32)((f32)(crt_rand() & 0x3f) / 32.0f + (f32)Pilot_Line(0x26c, 0x28c));
            } else if (CraftFx_Rand64() < 0.1f) {
                line = Pilot_Line(0x102, 0x28c);
                g_LastPilotLine = line;
            }
        } else {
            g_LastPilotLine = line;
        }
    } else {
        g_LastPilotLine = line;
    }
    Speech_Queue(line, 0x73, 0.0f, 1);
    g_WarningTimer = 5.0f;
}
RE_HOOK(0x0041416D, CraftFx_DamageSpeech);

// X-wing / Naboo: the first time shields drop below 25 % (while g_RegenEnabled) the pilot says
// the low-shields pair once and g_RegenEnabled is cleared; otherwise the hit comment.
static inline void CraftFx_LowShieldSpeech(CraftVars* cv)
{
    if (g_RegenEnabled && !(cv->health / cv->maxHealth >= 0.25f)) {
        Craft_SayOnce(Pilot_Line(0x272, 0x28c), 0);
        Craft_SayOnce(Pilot_Line(0x104, 0x28c), 1);
        g_RegenEnabled = 0;
    } else {
        CraftFx_DamageSpeech(cv);
    }
}

// 0x00413eb9: shield damage (none during the crash grace). At 0 or below the craft dies
// (Craft_Die, player trails off) and 1 is returned; otherwise the pilot speech by craft type
// and 0. The Y-wing, A-wing and Falcon pilots first say a once-per-mission line.
u8 __cdecl CraftFx_ApplyDamage(CraftVars* cv, f32 damage)
{
    f32 d = Craft_InCrashGrace(cv) ? 0.0f : damage;
    cv->health = cv->health - d;
    if (!(cv->health > 0.0f)) {
        Craft_Die(cv);
        Trails_KillPlayer(0);
        return 1;
    }
    switch (cv->craftType) {
    case 0: case 8:
        CraftFx_LowShieldSpeech(cv);
        break;
    case 1:
        if (!(u8)Craft_SayOnce(Pilot_Line(0x122, 0x206), 1) && !(u8)Craft_SayOnce(Pilot_Line(0x123, 0x207), 1))
            CraftFx_LowShieldSpeech(cv);
        break;
    case 2:
        if (!(u8)Craft_SayOnce(Pilot_Line(0x124, 0x208), 1))
            CraftFx_DamageSpeech(cv);
        break;
    case 5:
        if (!(u8)Craft_SayOnce(Pilot_Line(0x132, 0x28c), 1))
            CraftFx_DamageSpeech(cv);
        break;
    default:
        CraftFx_DamageSpeech(cv);
        break;
    }
    return 0;
}
RE_HOOK(0x00413EB9, CraftFx_ApplyDamage);

// 0x004143ff: instant kill (shields -1, speech 0xf9 urgent).
void __cdecl CraftFx_Kill(CraftVars* cv)
{
    cv->health = -1.0f;
    Speech_Queue(0xf9, 0x73, 0.0f, 0x11);
    g_HitCommentUrgent = 1;
    Craft_Die(cv);
}
RE_HOOK(0x004143FF, CraftFx_Kill);

// 0x00414437: with a craft, remembers it as the rumble listener and returns 1. Without one,
// rumbles (force effect 0x10) and returns 1 when pos lies within radius * 5 (* 7 with option
// bits 0x2 / 0x4) of the listener; 0 otherwise. `a` and `b` are not read.
u8 __cdecl CraftFx_ExplosionRumble(CraftVars* listener, f32* pos, f32 a, f32 radius, f32 b)
{
    (void)a;
    (void)b;
    if (listener) {
        g_RumbleCraft = listener;
        return 1;
    }
    if (!g_RumbleCraft || g_FFDisabled)
        return 0;
    HalVec3 d;
    d.x = g_RumbleCraft->body.frame.pos.x - pos[0];
    d.y = g_RumbleCraft->body.frame.pos.y - pos[1];
    d.z = g_RumbleCraft->body.frame.pos.z - pos[2];
    f32 dist = hal_VecLength(&d);
    f32 k = ((g_GameOptionBits & 2) || (g_GameOptionBits & 4)) ? 7.0f : 5.0f;
    if (!(radius * k >= dist))
        return 0;
    FF_PlayEffect(0x10, -1, -1, -1, 0);
    return 1;
}
RE_HOOK(0x00414437, CraftFx_ExplosionRumble);
