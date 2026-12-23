// The SCROLL class of the Fett screen objects: a list of the records of a database. Scripts store it as text
// (FettScroll_ReadScript / WriteScript); the record itself is never read or written as a block.
#pragma once
#include "re/hook.h"
#include "Fett/source/fett.h"

#define FETT_SCROLL_ROWS 500

typedef struct FettScroll {
    FettObject base;
    s32 selColor;             // +0x1e0 text colour of the selected row
    s32 selBackColor;         // +0x1e4 and its background
    char *rows[FETT_SCROLL_ROWS]; // +0x1e8 texts of the visible rows, own blocks
    s32 fontNumber;           // +0x9b8 the row height is that of a text in this font ("^f%02d")
    u32 options;              // +0x9bc 1 right, 2 centre, 4 bar on the left, 8 no bar, 0x10 selection not shown,
                              //        0x20 selection without background
    s32 visibleRows;          // +0x9c0
    s32 recordCount;          // +0x9c4
    s32 rowHeight;            // +0x9c8
    s32 marginTop;            // +0x9cc
    s32 marginBottom;         // +0x9d0
    s32 marginLeft;           // +0x9d4
    s32 marginRight;          // +0x9d8
    s32 rowGap;               // +0x9dc added to the text height
    FettDb *db;           // +0x9e0 open database or 0
    s32 selected;             // +0x9e4 record, -1 = none
    s32 dbField;              // +0x9e8
    char dbDir[0xc8];         // +0x9ec
    char dbName[0x40];        // +0xab4
    s32 slideX;               // +0xaf4 offset at the start of the animation
    s32 slideY;               // +0xaf8
    s32 alphaFrom;            // +0xafc opacity at the start of the animation, 0..255
    s32 alphaTo;              // +0xb00 and at its end
    s32 firstRow;             // +0xb04 record of the first visible row
    InsaneRect listRect;      // +0xb08 the rectangle inside the margins
    void *bar;            // +0xb18 scroll bar window
    s32 laidOut;              // +0xb1c 0: Layout marks the rectangle dirty
    s32 offsetX;              // +0xb20 current animation offset
    s32 offsetY;              // +0xb24
    s32 alpha;                // +0xb28 current opacity
    s32 style;                // +0xb2c at the last layout: 1 = flag 4, 2 = flag 0x1000
} FettScroll;
RE_LAYOUT32(FettScroll, 0xb30);
