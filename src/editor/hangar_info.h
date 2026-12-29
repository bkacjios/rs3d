// RE_EDITOR: what the editor's Hangar screen (hangar_ui.cpp) knows from the game: the places of the hangar and the camera's
// way round them (frontend/select_craft.c), and a mod's ship.ini read, checked and placed by the game's own code
// (craft/mod_ships.c). The ships here are apart from those the game has loaded. Game thread.
#ifndef EDITOR_HANGAR_INFO_H
#define EDITOR_HANGAR_INFO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EdPlace {                // a HANGAR_PLACE_* (craft/mod_ships.h)
    const char* name;                   // as a ship.ini has it
    const char* actor;                  // of the game's own ship there, in the level frontend/hangar; "" none
    float reach;                        // what fits: from the ship's middle to its farthest side
    float tab, tabTarget;               // where on its way round the camera stops, 0..1 of camroute_0 and camroute_1
    float keys[6][3], times[5];         // the way out; unused where the game has a ship (the level has "<actor>_route")
    float seconds;
    int like;                           // 1..8: the take-off's camera is camwatch_<like - 1>
    float turnRate;                     // of the turn before the way out, 1 / seconds
    float camPos[3], camTarget[3];      // offRound: the camera leaves its way round for this
    int offRound, free, behindFalcon;
    int own;                            // Slave I is there
} EdPlace;

typedef struct EdFit {                  // a ship at its place
    int place;
    float y, scale, shadow[2];
} EdFit;

enum { ED_SHIPS_MAX = 64, ED_PROBLEMS = 8, ED_ICON_W = 64, ED_ICON_H = 80 };

typedef struct EdShip {                 // a ship.ini as the game reads it
    char title[24], package[32], model[16], code[12];
    int place;                          // that it names, 0 none
    float scale, reach, above, below;   // the model's size, 0 when there is none
    int hasIcon, hasShieldIcon;
    char icon[ED_ICON_H][ED_ICON_W + 1];    // digits 0..f, '.' is clear
    char wrong[160];                    // why the game leaves it out, "" fine
    int problems;                       // lines that are wrong
    char problem[ED_PROBLEMS][160];
} EdShip;

int  edhangar_NumPlaces(void);          // places are 1 .. this - 1
void edhangar_Place(int place, EdPlace* out);
const uint8_t* edhangar_OwnFile(const char* name, uint32_t* size);              // "slave1_HOB", "slave1_HMT"; NULL without it
void edhangar_Sky(int level, const char** planet, float* scale, int* right);     // a mission's planet, and to which side ships leave

// Ship slot (0 .. ED_SHIPS_MAX - 1) from the text of its ship.ini and its package's .HOB (NULL: not there).
void edship_Read(int slot, const char* folder, const char* text, uint32_t size, const uint8_t* hob, uint32_t hobSize, EdShip* out);
void edship_Fit(int count, EdFit* out); // the slots 0 .. count - 1 to their places, as when the hangar opens

// The settings a ship.ini can have.
enum { EDKEY_TEXT, EDKEY_NUMBER, EDKEY_WHOLE, EDKEY_WORD, EDKEY_LINES, EDKEY_ICON };
typedef struct EdKey {
    const char* name;                   // section.key
    int kind, size;                     // text: the room for it (with the end), numbers: how many
    float lo, hi;
} EdKey;
int  edship_NumKeys(void);
EdKey edship_Key(int key);
const char* edship_Word(int key, int n);        // NULL at the end
void edship_Value(int slot, int key, char* out, uint32_t size);     // what the ship has, said or not

#ifdef __cplusplus
}
#endif
#endif
