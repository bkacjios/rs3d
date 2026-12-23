// re_FindGame on its own: prints the folder found, the folder to play in and the CRC-32 of re_image without its pointers.
#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "sdl/find_game.h"

extern unsigned char re_image[] __asm__("re_image");
extern const uint32_t re_image_words[] __asm__("re_image_words");

int main(void)
{
    static unsigned char before[1 << 20], after[1 << 20];
    const uint32_t size = re_image_words[0], count = re_image_words[2];
    memcpy(before, re_image, size);
    const int ok = re_FindGame();
    memcpy(after, re_image, size);
    int pointers = 1;
    for (uint32_t i = 0; i < count; i++) {
        pointers &= memcmp(before + re_image_words[3 + i], after + re_image_words[3 + i], 4) == 0;
        memset(after + re_image_words[3 + i], 0, 4);
    }
    char* here = SDL_GetCurrentDirectory();
    printf("%s|%s|%08x|%s\n", ok ? "found" : "none", here, SDL_crc32(0, after, size), pointers ? "pointers kept" : "POINTERS LOST");
    return 0;
}
