// Not original: ships that the player flies as variants of the TIE Interceptor (CRAFT_TIE, interceptor.c). All are of mods
// (craft/mod_ships.h): the TIE Fighter, the TIE Bomber, the TIE Advanced and the cloud car are in the folder mods.
// Chosen in the hangar (frontend/select_craft.c).
#pragma once
#include "re/prelude.h"

enum TieVariantId {
    TIEV_INTERCEPTOR,
    TIEV_COUNT
};

// More ships of tie_ShipsFor: Slave I, which is no TIE variant (craft/slave1.h, with RE_SLAVE1 only), and then the mods'
// (craft/mod_ships.h), which are.
enum { SHIP_ID_SLAVE1 = TIEV_COUNT, TIEV_MOD_FIRST };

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
    u8  soundCraft;             // whose engine it sounds like: CRAFT_* or ENGINE_CLOUD_CAR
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
enum { ENGINE_CLOUD_CAR = 9 };              // TieVariant.soundCraft, after the CRAFT_*
enum { ENGINE_SOUND_CLOUD_CAR = 0x400 };    // in EngineSoundParams.craftType
void tie_AddCloudCarEngine(void* emitter, void* pos, void* vel, u32 lower, u8 volume);     // lower: SND_EMITTER_LOWER or 0
int tie_HasBombs(u32 craft);                // craft: CRAFT_*
u32 tie_ShipsFor(u32 level);                // those that may be flown there, 1 << TIEV_* each, SHIP_ID_SLAVE1 or a mod's (main_frontend.c)
