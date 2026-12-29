// Not original, RE_ENHANCEMENTS: the voice lines that mods bring as .wav files in their folder (docs/mods.md, Sounds):
//   mods\<name>\hangar\*.wav       said in the hangar about the mod's ship, up to four, in the order of their names
//   mods\<name>\speech\<n>.wav     in place of entry n of the game's data/speech (the editor lists them)
//   mods\<name>\speech\naboo_1.wav, naboo_2.wav     about the Naboo Starfighter, of which the game itself says nothing
#ifndef MAIN_SPEECH_FILES_H
#define MAIN_SPEECH_FILES_H

#include <stdbool.h>
#include <stdint.h>

// Ids for Speech_PlaySample beside the game's, which end at 0x2f3.
enum { SPEECH_LINES_MAX = 4, SPEECH_NABOO = 0x400, SPEECH_SHIPS = 0x410 };      // + number of the ship (craft/mod_ships.h) * SPEECH_LINES_MAX

void speechfiles_Find(void);            // looks which there are
uint32_t speechfiles_CountIn(const char* root);      // voice lines in the folder "speech" of a mod ("mods\\<name>") that the game can use
void speechfiles_Free(void);            // nothing may play any more
// The sound for an entry of the game's bank, or for one of the ids above. False: no mod has one, or it cannot be read.
bool speechfiles_Get(int32_t entryOrId, const int16_t** pcm, uint32_t* samples, uint32_t* rate);
int16_t* speechfiles_OfShip(int32_t ship);      // ids with -1 at the end, NULL none; ship -1: the Naboo Starfighter

#endif
