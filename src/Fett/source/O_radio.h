// Fett/source/O_radio.h: class data (32-bit layout; saved as text, see FettObject).
#pragma once
#include "Fett/source/fett.h"

// RADIO: a column of choices.
typedef struct FettRadio {
    FettObject base;
    char onText[0x15];                // +0x1e0 caption of the chosen line
    char offText[0x15];               // +0x1f5 of the others
    char *text;                   // +0x20c one line per choice
    s32 unk_210;                      // +0x210 only read and written with the script
    s32 textColor;                    // +0x214
    s32 textBack;                     // +0x218 its background
    s32 borderWidth;                  // +0x21c edited, but the drawing uses the common borderWidth..borderColor
    s32 borderGap;                    // +0x220
    s32 borderColor;                  // +0x224
    s32 value;                        // +0x228 chosen line
    s32 lineHeight;                   // +0x22c
    s32 captionWidth;                 // +0x230
    s32 lineCount;                    // +0x234
    s32 lineStart[20];                // +0x238 in `text`
    s32 lineLength[20];               // +0x288
    s32 laidOut;                      // +0x2d8 0: Layout marks the rectangle dirty
    s32 style;                        // +0x2dc 1 = selected, 2 = pressed
} FettRadio;
RE_LAYOUT32(FettRadio, 0x2e0);
