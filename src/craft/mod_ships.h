// Not original: ships that mods bring, each a folder's ship.ini (docs/mods.md). They fly as variants of the TIE Interceptor or of the Naboo
// Starfighter (craft/tie_variants.h), with the numbers TIEV_MOD_FIRST and on. What such a file cannot say is in a ship.lua beside it
// (craft/ship_script.h).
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
    u8   craft;                 // whose variant it is, with its guns and cockpit: CRAFT_TIE or CRAFT_NABOO
    char pilot[32];             // names of its two pictures of the pilot, from the front and the side: they become the X-wing's
    f32  thrust, drag;          // how fast it follows the throttle, up and down
    u8   streaks;               // the model has two points glwa: it draws streaks near full speed, as the Naboo Starfighter
    u8   hasScript;             // there is a ship.lua
    struct ShipScript* script;  // NULL: none, or it did not work
    s8   cheat;                 // number of the code (frontend/cheats.h), -1 always there; CHEAT_MOD_FIRST and on are the mods' own
    u16  missions;              // CRAFTBIT_*: where that craft may go
    char cutscene[16];          // the game's model whose sound, shadow and distances it has in the cutscenes
    // in the hangar
    u8   place;                 // HANGAR_PLACE_*
    f32  height, scale;         // height 0: not said
    f32  shadow[2];             // on the floor
    s16  lines[5];              // what is said about it, -1 at the end
    // the icon: 16 greys as digits, '.' is clear, as in frontend/tie_blueprints.h; its size on the level select and at the shield
    u8   hasIcon;
    char icon[MOD_ICON_H][MOD_ICON_W + 1];
    u8   hasShieldIcon;         // another picture for the shield
    char shieldIcon[MOD_ICON_H][MOD_ICON_W + 1];
    f32  levelSize[2], shieldSize[2];
    u8   checked, usable;       // the model has been looked at
    f32  reach, above, below;   // the model's size: from its middle to the farthest side, to its top and to its bottom
    char file[260];             // the ship.ini
} ModShip;

// Where a ship can stand in the hangar (frontend/select_craft.c). Left and right are as seen facing the way out.
enum {
    HANGAR_PLACE_ANY,           // not said: the first free one that it fits
    // the original's ships
    HANGAR_PLACE_XWING, HANGAR_PLACE_AWING, HANGAR_PLACE_YWING, HANGAR_PLACE_VWING, HANGAR_PLACE_SPEEDER, HANGAR_PLACE_FALCON,
    HANGAR_PLACE_NABOO, HANGAR_PLACE_INTERCEPTOR,
    // those of the mods that come with this project
    HANGAR_PLACE_INTERCEPTOR_LEFT, HANGAR_PLACE_INTERCEPTOR_RIGHT, HANGAR_PLACE_BOMBER, HANGAR_PLACE_CLOUD_CAR, HANGAR_PLACE_SLAVE1,
    // free
    HANGAR_PLACE_FREE,
    HANGAR_PLACE_LEFT_CORNER = HANGAR_PLACE_FREE, HANGAR_PLACE_LEFT_BAY, HANGAR_PLACE_LEFT_WALL, HANGAR_PLACE_RIGHT_BAY,
    HANGAR_PLACE_RIGHT_WALL, HANGAR_PLACE_CENTRE, HANGAR_PLACE_LEFT_DOORS, HANGAR_PLACE_RIGHT_DOORS, HANGAR_PLACE_DOORS,
    HANGAR_PLACES
};

u32 modship_Count(void);
ModShip* modship_Get(u32 i);
const ModShip* modship_ByModel(const char* model);      // NULL none
const ModShip* modship_Flown(u32 craft);                // the ship that the player flies with this craft number (CRAFT_*); NULL the game's
const ModShip* modship_OfFolder(const char* folder, u32* i);   // "mods\\<name>"; NULL: it brings none, or it was left out
bool modship_TitleIn(const char* folder, char* title, u32 size); // the name that its ship.ini says, also of one that is not loaded
// The numbers (+ first) of those with this in missions, in the order their icons are shown in: by where they stand in the hangar.
u32 modship_InOrder(u32 mission, u8* out, u32 first);  // how many
bool modship_NeedsCode(const ModShip* s);              // the pilot has not entered its passcode
bool modship_IsPackage(const char* package);           // of the model of one of them
const ModShip* modship_WithPilot(const char* file);     // whose package has this .HMT file, if its pilot is to be the X-wing's; NULL none
// Copies the pictures of the pilot from the X-wing's .HMT file to its own, which only has stand-ins: a mod may not have the game's
// pictures in it. Both as read from the archive, before their offsets are made pointers.
void modship_TakePilot(const ModShip* s, u8* hmt, u32 size, const u8* xwing, u32 xwingSize);
const char* modship_Code(u32 i);        // the i-th passcode that only the mods know, "" none
bool modship_Usable(u32 i);             // the model is there and has what the ship needs. The game's data has to be open
// Those that can be flown where these crafts (CRAFTBIT_*) may go, 1 << TIEV_MOD_FIRST and on: the passcode is entered, the model is there
// and has what the ship needs. The game's data has to be open.
u32 modship_Here(u32 crafts);

#ifdef RE_EDITOR
// ---- for the editor (editor/hangar_info.c): one ship.ini at a time, apart from the ships above ----
typedef void (*ModShipTell)(void* context, const char* text);       // a line that is wrong
const char* modship_EdRead(ModShip* s, const char* folder, const char* text, u32 size, ModShipTell tell, void* context);  // NULL, or why it is left out
const char* modship_EdCheck(ModShip* s, const u8* hob, u32 size);   // the same of its package's .HOB; measures the model
enum { MODKEY_TEXT, MODKEY_NUMBER, MODKEY_WHOLE, MODKEY_WORD, MODKEY_LINES, MODKEY_ICON };
typedef struct ModShipKey {
    const char* name;           // section.key
    u32 kind, size;             // MODKEY_*; text: the room for it, numbers: how many
    f32 lo, hi;
} ModShipKey;
u32 modship_EdNumKeys(void);
ModShipKey modship_EdKey(u32 i);
const char* modship_EdWord(u32 i, u32 n);                           // the n-th word that a MODKEY_WORD can be, NULL at the end
void modship_EdValue(const ModShip* s, u32 i, char* out, u32 outSize);  // as it is written in a ship.ini
const char* modship_EdPlaceName(u32 place);                         // HANGAR_PLACE_*
#endif
