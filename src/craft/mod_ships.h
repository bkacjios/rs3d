// Not original: ships that mods bring, each a folder's ship.ini (docs/mods.md). They fly as variants of the TIE Interceptor do
// (craft/tie_variants.h), with the numbers TIEV_MOD_FIRST and on.
#pragma once
#include "craft/scaled_throttle.h"
#include "craft/tie_variants.h"

enum { MOD_SHIPS_MAX = 16, MOD_ICON_W = 64, MOD_ICON_H = 80 };

typedef struct ModShip {
    TieVariant v;               // its pointers are to what follows
    ScaledThrottle throttle;
    char title[24], package[32], model[16];
    char label[18];             // "+model", as the hangar names its entries
    char code[12];              // its passcode, "" none
    s8   cheat;                 // CHEAT_* of the code, -1 always there
    u16  missions;              // CRAFTBIT_*: where that craft may go
    char cutscene[16];          // the game's model whose sound, shadow and distances it has in the cutscenes
    // in the hangar
    u8   place;                 // HANGAR_PLACE_*
    f32  height, scale;
    f32  shadow[2];             // on the floor
    s16  lines[5];              // what is said about it, -1 at the end
    // the icon: 16 greys as digits, '.' is clear, as in frontend/tie_blueprints.h; its size on the level select and at the shield
    u8   hasIcon;
    char icon[MOD_ICON_H][MOD_ICON_W + 1];
    f32  levelSize[2], shieldSize[2];
    u8   checked, usable;       // the model has been looked at
    char file[260];             // the ship.ini
} ModShip;

enum { HANGAR_PLACE_INTERCEPTOR_RIGHT, HANGAR_PLACES };

u32 modship_Count(void);
ModShip* modship_Get(u32 i);
const ModShip* modship_ByModel(const char* model);      // NULL none
// Those that can be flown where these crafts (CRAFTBIT_*) may go, 1 << TIEV_MOD_FIRST and on: the passcode is entered, the model is there
// and has what the ship needs. The game's data has to be open.
u32 modship_Here(u32 crafts);
