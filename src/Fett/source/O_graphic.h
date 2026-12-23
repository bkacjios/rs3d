// Fett/source/O_graphic.h: class data (32-bit layout; saved as text, see FettObject).
#pragma once
#include "Fett/source/fett.h"

// GRAPHIC: a picture or a frame animation.
typedef struct FettGraphic {
    FettObject base;
    void *frames;                 // +0x1e0 frame array of the frame service (0x708620)
    s32 format;                       // +0x1e4
    InsaneRect crop;                  // +0x1e8 part of the picture that is shown
    s32 imageWidth;                   // +0x1f8
    s32 imageHeight;                  // +0x1fc
    char dir[0xc8];                   // +0x200
    char file[0x40];                  // +0x2c8
    u32 palette[0x100];               // +0x308
    u32 hoverPalette[0x100];          // +0x708 changed copy for the selected state
    s32 animMode;                     // +0xb08 1 forward, 2 backward, 3 both ways, 4 random
    s32 framesPerSecond;              // +0xb0c
    s32 holdEnd;                      // +0xb10 frame times to stay on the last frame
    s32 holdStart;                    // +0xb14 on the first frame
    s32 slideX;                       // +0xb18 where it slides in from
    s32 slideY;                       // +0xb1c
    s32 alphaFrom;                    // +0xb20 opacity 0..255 at the start of the slide
    s32 alphaTo;                      // +0xb24 at the end
    s32 paletteLevelA;                // +0xb28 for Pal_ApplyLevels
    s32 paletteLevelB;                // +0xb2c
    s32 transparentIndex;             // +0xb30 palette index
    s32 options;                      // +0xb34
    InsaneRect drawnRect;             // +0xb38
    s32 offsetX;                      // +0xb48 offset it is drawn at now
    s32 offsetY;                      // +0xb4c
    s32 alpha;                        // +0xb50 opacity now
    s32 style;                        // +0xb54 1 = selected, 2 = pressed
    s32 laidOut;                      // +0xb58 0: Layout marks the rectangle dirty
    s32 frameCount;                   // +0xb5c
    s32 frame;                        // +0xb60
    s32 held;                         // +0xb64 frame times spent on the first or last frame
    s32 backward;                     // +0xb68
    s32 lastTicks;                    // +0xb6c
    s32 frameTime;                    // +0xb70 milliseconds since the last frame
} FettGraphic;
RE_LAYOUT32(FettGraphic, 0xb74);
