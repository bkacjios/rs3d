// Fett/source/O_anim.h: class data (32-bit layout; saved as text, see FettObject).
#pragma once
#include "Fett/source/fett.h"

// ANIM: a film.
typedef struct FettAnim {
    FettObject base;
    char chosenDir[0xc8];             // +0x1e0 from the script or the file dialog
    char chosenFile[0x40];            // +0x2a8
    char dir[0xc8];                   // +0x2e8 the open file
    char file[0x40];                  // +0x3b0
    s32 frameRate;                    // +0x3f0
    s32 unk_3f4;                      // +0x3f4 only read and written with the script
    s32 options;                      // +0x3f8 1 and 2: drawn by Layout
    void *player;                 // +0x3fc of the animation service
    s32 shiftX;                       // +0x400
    s32 shiftY;                       // +0x404
    s32 playOnce;                     // +0x408 the types "Once" of the dialog, else it loops
    s32 maxFrameSize;                 // +0x40c
    s32 spoolSize;                    // +0x410
    s32 laidOut;                      // +0x414 0: Layout marks the rectangle dirty
    s32 finished;                     // +0x418
} FettAnim;
RE_LAYOUT32(FettAnim, 0x41c);
