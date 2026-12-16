// src/Libs/crazyBastard/source/videoRogue/SpriteTrim.c (insane): SPRITE module helper without callers.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "Libs/insane/source/core.h"

// @ 0x004e6128  Sprite_TrimTransparent (no callers)
// Shrinks rect->h by the fully transparent rows at the end of `image` and then rect->w by the fully transparent
// columns at its end (8-bit: palette index 0xff, otherwise 32-bit: alpha byte 0). Quirks kept: the row scan walks
// the pixels back to front without skipping the pitch padding; the 32-bit column scan steps pitch * 4 bytes per row
// (pitch is already in bytes), so it reads outside the bitmap and only means something for 1 pixel wide images;
// both scans run on the unclipped image, `rect` only has its size decremented.
void __cdecl Sprite_TrimTransparent(InsaneRect *rect, InsaneBitmap *image)
{
    u32 x, y;
    if (image->bytesPerPixel == 1) {
        const u8 *p = image->bits + image->pitch * image->height - 1;
        for (y = 0; y < (u32)image->height; y++) {
            for (x = 0; x < (u32)image->width; x++) {
                if (*p != 0xff)
                    goto columns8;
                p--;
            }
            rect->h--;
        }
    columns8:
        p = image->bits + image->pitch - 1;
        for (x = 0; x < (u32)image->width; x++) {
            for (y = 0; y < (u32)image->height; y++) {
                if (*p != 0xff)
                    return;
                p += image->pitch;
            }
            p -= image->pitch * image->height + 1;
            rect->w--;
        }
    } else {
        const u8 *p = image->bits + image->pitch * image->height - 4;
        for (y = 0; y < (u32)image->height; y++) {
            for (x = 0; x < (u32)image->width; x++) {
                if (p[3] != 0)
                    goto columns32;
                p -= 4;
            }
            rect->h--;
        }
    columns32:
        p = image->bits + image->pitch - 4;
        for (x = 0; x < (u32)image->width; x++) {
            for (y = 0; y < (u32)image->height; y++) {
                if (p[3] != 0)
                    return;
                p += image->pitch * 4;
            }
            p -= image->pitch * image->height * 4 + 4;
            rect->w--;
        }
    }
}
RE_HOOK(0x004E6128, Sprite_TrimTransparent);
