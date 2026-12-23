// A program without the original's data (RE_NO_ORIGINAL): it finds the player's copy of the game and reads the data there.
#pragma once

// Finds the game's folder, fills re_image from the EXE in it and makes the folder to play in the current one. Asks the player when
// it finds none. 0: no game, the program has to end (the player knows).
int re_FindGame(void);
