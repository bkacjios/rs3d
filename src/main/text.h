// text resource (TextResource.c) and shared audio globals. Mirrors types/52_game.h.
#pragma once
#include <stdint.h>

#pragma pack(push, 1)
typedef struct TextResHeader TextResHeader;
struct TextResHeader {          // *_TXT file header, little-endian, 0x1c bytes
    uint16_t numLanguages;      // 5 (EN, DE, FR, IT, ES)
    uint16_t numStrings;
    uint32_t langOffset[6];     // section start per language; section l ends at langOffset[l+1]
};
#pragma pack(pop)
RE_CHECK_LAYOUT(sizeof(TextResHeader) == 0x1c, "TextResHeader");
