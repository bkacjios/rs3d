#pragma once
#include <stdint.h>   // no types of the game's: tests/renderer/t_shade.cpp takes it, too

// The shadows of a level's ground, worked out ahead (modern_shade.c): some rows at a time.
typedef struct ModernShade {
    const float* heights;       // w x h, 0.5 units apart; must stay while it is made
    uint32_t w, h, row;            // row: the next to make
    float sun[3], up, top;      // toward the sun, in the world; 1 or -1 (ModernRt.up); the highest ground, upwards
    float* out;                 // two per height: up to where the shadow reaches, upwards, for terrain and for models
    uint8_t  ready;
    uint32_t version;              // counts the finished ones
} ModernShade;
int  modern_ShadeStart(ModernShade* s, const float* heights, uint32_t w, uint32_t h, const float sun[3], float up);   // 0: not with this sun
int  modern_ShadeStep(ModernShade* s, uint32_t rows);   // 1: done
void modern_ShadeFree(ModernShade* s);
