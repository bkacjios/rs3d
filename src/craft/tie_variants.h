// Not original: ships that the player flies as variants of the TIE Interceptor (CRAFT_TIE, interceptor.c), or of the Naboo Starfighter
// (CRAFT_NABOO, naboo.c). All are of mods (craft/mod_ships.h): the TIE Fighter, the TIE Bomber, the TIE Advanced, the cloud car and
// Slave I are in the folder mods.
// Chosen in the hangar (frontend/select_craft.c).
#pragma once
#include "re/prelude.h"

enum TieVariantId {
    TIEV_INTERCEPTOR,
    TIEV_COUNT,
    TIEV_MOD_FIRST = TIEV_COUNT     // the mods' (craft/mod_ships.h)
};

typedef struct TieVariant {
    const char* package;        // of the model
    const char* model;
    const char* title;          // in the hangar; NULL: the game's text
    s32 shields;
    f32 damage;                 // of its lasers, times the others'
    s8  secondary;              // SECONDARY_*, -1 none
    u8  ammo;
    u8  guns;                   // 4: the locators "a_b" and "c_d"; 2: only "a_b"
    u8  shot;                   // SHOT_*
    u8  soundCraft;             // whose engine it sounds like: CRAFT_* or ENGINE_*
    u16 soundFlags;             // SND_EMITTER_LOWER or 0
    u8  shadowType;             // SHADOW_*
    f32 shadowW, shadowL;
    f32 turnScale;
    f32 refire, refireAll;      // seconds after one shot, after one from each gun
    const struct ScaledThrottle* throttle;      // craft/scaled_throttle.h
} TieVariant;

extern u8 g_TieVariant;                     // TIEV_*, or TIEV_MOD_FIRST and on: the one chosen
const TieVariant* tie_Variant(void);        // the interceptor in a recorded demo
const TieVariant* tie_VariantInfo(u32 id);
u32 tie_VariantId(void);                    // of tie_Variant()
// The cloud car's engine, the sound of the game's own cloud cars, beside theirs. Its sample is nearly twice as loud as the fighters'.
enum { CLOUD_CAR_ENGINE_VOL = 85, CLOUD_CAR_ENGINE_VOL_HANGAR = 75 };
// The Imperial shuttle's, in place of its own: with it beside those of the shuttles. Nearly twice as loud too.
enum { SHUTTLE_ENGINE_VOL = 85, SHUTTLE_ENGINE_VOL_HANGAR = 75 };
enum { ENGINE_CLOUD_CAR = 9, ENGINE_SHUTTLE = 10 };     // TieVariant.soundCraft, after the CRAFT_*
enum { ENGINE_SOUND_SHUTTLE = 0x200, ENGINE_SOUND_CLOUD_CAR = 0x400 };      // in EngineSoundParams.craftType
void tie_AddCloudCarEngine(void* emitter, void* pos, void* vel, u32 lower, u8 volume);     // lower: SND_EMITTER_LOWER or 0
void tie_AddShuttleEngine(void* emitter, void* pos, void* vel, u32 lower, u8 volume);
int tie_HasBombs(u32 craft);                // craft: CRAFT_*
u32 tie_ShipsFor(u32 level);                // those that may be flown there, 1 << TIEV_MOD_FIRST and on (main_frontend.c)
