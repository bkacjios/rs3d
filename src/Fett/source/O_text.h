// The TEXT class of the Fett screen objects. Scripts store it as text (FettText_ReadScript / WriteScript); the record
// itself is never read or written as a block.
#pragma once
#include "re/hook.h"
#include "Fett/source/fett.h"

typedef struct FettText {
    FettObject base;
    char *source;         // +0x1e0 text of the script (TSTART..TEND) or of SetValue, own block
    char *text;           // +0x1e4 text that is drawn, own block: "^fNN" and the source or database text
    s32 textStart;            // +0x1e8 where it starts in `text` (after the '$' comment lines of a database text)
    u8 unk_1ec[4];
    u32 options;              // +0x1f0 1 right, 2 centre, 4 join lines, 8 / 0x10 scroll bar always / when needed,
                              //        0x20 bar on the left, 0x80 database text, 0x100 bottom, 0x200 middle, 0x400 hover colour
    s32 linkColor;            // +0x1f4
    s32 hoverColor;           // +0x1f8 also the text colour with option 0x400
    s32 marginTop;            // +0x1fc
    s32 marginBottom;         // +0x200
    s32 marginLeft;           // +0x204
    s32 marginRight;          // +0x208
    s32 font;                 // +0x20c number of the "^fNN" code
    FettDb *db;           // +0x210 open database or 0
    s32 dbRecord;             // +0x214
    s32 dbField;              // +0x218
    char dbDir[0xc8];         // +0x21c
    char dbName[0x40];        // +0x2e4
    s32 slideX;               // +0x324 offset at the start of the animation
    s32 slideY;               // +0x328
    s32 alphaFrom;            // +0x32c opacity at the start of the animation, 0..255
    s32 alphaTo;              // +0x330 and at its end
    InsaneRect textRect;      // +0x334 the rectangle inside the margins
    void *bar;            // +0x344 scroll bar window
    void *oldBar;         // +0x348 the one before the last refresh, destroyed by the next draw
    s32 links;                // +0x34c handle of its links
    s32 scrollPos;            // +0x350
    s32 laidOut;              // +0x354 0: Layout marks the rectangle dirty
    s32 linkActive;           // +0x358 1 = the current link belongs to this text
    InsaneRect drawnRect;     // +0x35c last dirty rectangle
    s32 offsetX;              // +0x36c current animation offset
    s32 offsetY;              // +0x370
    s32 alpha;                // +0x374 current opacity
    s32 drawnHidden;          // +0x378 flag 0x100 at the last layout, -1 = resets the links
    s32 style;                // +0x37c at the last layout: 1 = flag 4, 2 = flag 0x1000
    s32 textEnd;              // +0x380 y where the text ended
} FettText;
RE_LAYOUT32(FettText, 0x384);
