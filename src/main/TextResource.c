// main/TextResource.c: loader and decoder for the *_TXT string files (game_TXT, front_TXT,
// voice_TXT). Original source path D:\Scoundrel\Code\RoguePC\src\main\TextResource.c.
//
// File layout: TextResHeader, then one section per language. A game_TXT section is
// u16 offsets[numStrings] followed by the string bytes; the string area is one XOR chain
// (key starts at 0xF5, each plaintext byte becomes the next key's cipher byte, see below).
// voice_TXT sections stay encrypted until a line is requested (TextRes_DecodeSay).
#include "re/hook.h"
#include "gsys/base.h"
#include "main/text.h"
#include "main/gsys_decl.h"
#include "main/game.h"

#include <stdint.h>
#include <string.h>

// ---- original globals ----
#define g_textNumStrings RE_GLOBAL(0x0064C200, uint16_t)
#define g_subtitleText   RE_ARRAY(0x0064C208, char)            // 0x180 bytes
#define g_textHeader     RE_GLOBAL(0x0064C388, TextResHeader)
RE_VAR(0x0064C3A4, uint8_t *, TextIndexTab);
RE_VAR_DEF(0x0064C3A4, 0x4, uint8_t *, TextIndexTab);
RE_VAR(0x0064C3A8, uint8_t *, TextSayIndexTab);
RE_VAR_DEF(0x0064C3A8, 0x4, uint8_t *, TextSayIndexTab);
RE_VAR(0x0064C724, void *, g_lngmMap);
RE_VAR_DEF(0x0064C724, 0x4, void *, g_lngmMap);

// ---- original functions ----
// lngm.dat key->text override map (debug feature). Not decompiled.
RE_FUNC(0x004C8210, int32_t, __cdecl, LngmMap_Load, (const char* fileName));
RE_FUNC(0x004C84E2, void, __cdecl, LngmMap_Free, (void));
// Strips or resolves the "\KEY\" prefix of a string.
RE_FUNC(0x004C8516, char*, __cdecl, LngmMap_Resolve, (const char* text));

static const char kSrc[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\TextResource.c";

// 0048ca90. sayMode 0: game/front text, decrypted in place. sayMode 1: voice_TXT, kept encrypted.
// Always returns 1. Quirk: the language index is silently reset to 0 when out of range.
static int __cdecl TextRes_Load(const char* fileName, uint8_t sayMode)
{
    int slot = gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, fileName, 1);
    if (gsys_GetData(g_GameThreadId, NULL, slot, 0, 0x1c, &g_textHeader) != 0)
        gsys_AssertFail("res == FALSE", kSrc, 0x33);
    g_textNumStrings = g_textHeader.numStrings;
    if (g_textHeader.numLanguages <= g_GameInfo.language)
        g_GameInfo.language = 0;

    uint32_t size = g_textHeader.langOffset[g_GameInfo.language + 1] - g_textHeader.langOffset[g_GameInfo.language];
    if (sayMode == 0) {
        TextIndexTab = (uint8_t*)gsys_malloc(size, 0);
        if (TextIndexTab == NULL)
            gsys_AssertFail("TextIndexTab != NULL", kSrc, 0x3f);
        if (gsys_GetData(g_GameThreadId, NULL, slot, g_textHeader.langOffset[g_GameInfo.language], size, TextIndexTab) != 0)
            gsys_AssertFail("res == FALSE", kSrc, 0x41);
        gsys_UnloadResource(g_GameThreadId, slot);

        // Decrypt the string area (after the u16 index table). The key is the previous
        // cipher byte; the first key is 0xF5.
        uint8_t* p = TextIndexTab + (uint32_t)g_textNumStrings * 2;
        uint8_t key = 0xF5;
        for (int n = (int)(size - (uint32_t)g_textNumStrings * 2); n != 0; --n, ++p) {
            *p ^= key;
            key ^= *p;
        }
    } else {
        TextSayIndexTab = (uint8_t*)gsys_malloc(size, 0);
        if (TextSayIndexTab == NULL)
            gsys_AssertFail("TextSayIndexTab != NULL", kSrc, 0x4f);
        if (gsys_GetData(g_GameThreadId, NULL, slot, g_textHeader.langOffset[g_GameInfo.language], size, TextSayIndexTab) != 0)
            gsys_AssertFail("res == FALSE", kSrc, 0x51);
        gsys_UnloadResource(g_GameThreadId, slot);
    }
    return 1;
}

RE_HOOK(0x0048CA90, TextRes_Load);

// 0048ccf2: load the optional lngm.dat override map, then the game text file.
void __cdecl TextRes_LoadGame(const char* fileName)
{
#ifdef RE_V10
    LngmMap_Load("lngm.dat");
#else
    g_lngmMap = (void*)(intptr_t)LngmMap_Load("lngm.dat");   // 1 or 0
#endif
    TextRes_Load(fileName, 0);
}
RE_HOOK(0x0048CCF2, TextRes_LoadGame);

// 0048cd17: load voice_TXT (stays encrypted).
void __cdecl TextRes_LoadSay(const char* fileName)
{
    TextRes_Load(fileName, 1);
}
RE_HOOK(0x0048CD17, TextRes_LoadSay);

// 0048cd2a: string by index, or NULL when out of range.
char* __cdecl TextRes_GetString(int index)
{
    if (index < 0 || index >= (int)g_textNumStrings)
        return NULL;
    uint16_t offset = *(uint16_t*)(TextIndexTab + index * 2);
    return LngmMap_Resolve((const char*)(TextIndexTab + offset));
}
RE_HOOK(0x0048CD2A, TextRes_GetString);

// 0048cd69: copy voice_TXT line `index` into g_subtitleText and decode it (key starts at
// 0xF5, the key for the next byte is the previous cipher byte; a-z are upper-cased).
// The copy length comes from the offset table (next offset - this offset), which includes
// the terminating byte.
void __cdecl TextRes_DecodeSay(int index)
{
    const uint16_t* offs = (const uint16_t*)TextSayIndexTab;
    uint32_t start = offs[index];
    uint32_t len = (uint32_t)offs[index + 1] - start;
    memcpy(g_subtitleText, TextSayIndexTab + start, len);

    uint8_t* p = (uint8_t*)g_subtitleText;
    uint8_t key = 0xF5;
    for (;;) {
        uint8_t cipher = *p;
        uint8_t plain = cipher ^ key;
        if ((int8_t)plain > '`' && (int8_t)plain < '{')
            plain -= 0x20;
        *p = plain;
        if (plain == 0)
            break;
        ++p;
        key = cipher;
    }
}
RE_HOOK(0x0048CD69, TextRes_DecodeSay);

// 0048ce1a
char* __cdecl TextRes_GetSayString()
{
    return LngmMap_Resolve(g_subtitleText);
}
RE_HOOK(0x0048CE1A, TextRes_GetSayString);

// 0048ce2c
void __cdecl TextRes_Free()
{
    LngmMap_Free();
    if (TextIndexTab != NULL)
        gsys_free(TextIndexTab);
    if (TextSayIndexTab != NULL)
        gsys_free(TextSayIndexTab);
    TextSayIndexTab = NULL;
    TextIndexTab = NULL;
}
RE_HOOK(0x0048CE2C, TextRes_Free);
