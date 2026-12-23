// Fett/source/O_arrow.h: class data (32-bit layout; saved as text, see FettObject).
#pragma once
#include "Fett/source/fett.h"

// ARROW: a line with one corner and a head.
typedef struct FettArrow {
    FettObject base;
    s32 hasHead;                      // +0x1e0
    s32 shape;                        // +0x1e4 index into the stroke masks
    s32 startOpacity;                 // +0x1e8 0..255 (dialog "Arrow Animation Properties")
    s32 finalOpacity;                 // +0x1ec
    s32 options;                      // +0x1f0 1 or 2: grows while it is timed, 2 = backwards
    s32 laidOut;                      // +0x1f4 0: Layout marks the rectangle dirty
    s32 extent;                       // +0x1f8 length drawn so far
} FettArrow;
RE_LAYOUT32(FettArrow, 0x1fc);
