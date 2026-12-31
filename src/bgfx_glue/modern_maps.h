// Maps for a texture that has none: relief, metal and smoothness (modern_maps.c).
#pragma once
#include <stdint.h>   // no types of the game's, as modern_shade.h

int modern_MapScale(int w, int h);       // how many times larger the maps of a w x h texture are
// Red, green: the normal's u and v, 128 = 0; blue: how much is metal; alpha: how smooth. w * scale x h * scale pixels.
// The pitches are in bytes. 0: no memory.
int modern_MakeMaps(uint8_t* out, uint32_t pitch, const uint8_t* rgba, uint32_t rgbaPitch, int w, int h);