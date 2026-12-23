// Text key table ("lngm.dat", loaded by TextRes_Load in TextResource.c): 0x004c8210..0x004c8b06.
// The funcmap puts these in wpn_missile.c (low confidence); the file name here is provisional.
//
// File: text lines "KEY<TAB>text" (C escapes in the text), optionally obfuscated: a first
// dword "RCNE" (0x454e4352) means the rest is XORed with 0xdd. The whole file stays in one
// buffer; every line is cut at its line end and its tab, the key upper-cased, and a sorted
// index of line pointers is kept for bsearch. A game string "\KEY\default" is then replaced by
// the table's text for KEY (TextTable_GetString).
#include "re/hook.h"
#include "gsys/base.h"

#include <stdint.h>
#include <string.h>

RE_VAR(0x0064C71C, char**, g_lngmIndex);  // sorted line pointers
RE_VAR_DEF(0x0064C71C, 0x4, char**, g_lngmIndex);
RE_VAR(0x0064C720, char *, g_lngmText);  // file contents
RE_VAR_DEF(0x0064C720, 0x4, char *, g_lngmText);
#define g_lngmCount     RE_GLOBAL(0x0064C728, s32)     // number of lines
#define g_crtMbCurMax   RE_GLOBAL(0x00641C9C, s32)     // MSVC __mb_cur_max
RE_VAR(0x00641A90, u16*, g_crtPctype);  // MSVC _pctype

// The game's CRT: the buffers are its heap blocks and the FILE is its own.
RE_FUNC(0x0059EBF0, void*, __cdecl, lngm_fopen, (const char* name, const char* mode));
RE_FUNC(0x005A14C0, u32, __cdecl, lngm_fread, (void* buf, u32 size, u32 n, void* f));
RE_FUNC(0x005A1320, s32, __cdecl, lngm_fseek, (void* f, s32 ofs, s32 whence));
RE_FUNC(0x005A1010, s32, __cdecl, lngm_ftell, (void* f));
RE_FUNC(0x0059E9A0, s32, __cdecl, lngm_fclose, (void* f));
RE_FUNC(0x0059F720, void*, __cdecl, lngm_malloc, (u32 size));
RE_FUNC(0x005A00F0, void, __cdecl, lngm_free, (void* p));
RE_FUNC(0x0059F660, char*, __cdecl, lngm_strchr, (const char* s, s32 c));
RE_FUNC(0x0059ED80, char*, __cdecl, lngm_strupr, (char* s));
RE_FUNC(0x0059F350, void, __cdecl, lngm_qsort, (void* base, u32 n, u32 size, void* cmp));
RE_FUNC(0x005A16D0, void*, __cdecl, lngm_bsearch, (const void* key, const void* base, u32 n, u32 size, void* cmp));
RE_FUNC(0x005A19A0, s32, __cdecl, lngm_isctype, (s32 c, s32 mask));
RE_FUNC(0x005A17D0, s32, __cdecl, lngm_tolower, (s32 c));

enum { CT_DIGIT = 4, CT_HEX = 0x80 };

// The MSVC isdigit/isxdigit macros: table lookup indexed by the (signed) char.
static s32 Lngm_IsCtype(char c, s32 mask)
{
    if (g_crtMbCurMax > 1)
        return lngm_isctype((s32)c, mask);
    return g_crtPctype[(s32)c] & mask;
}

static s32 Lngm_HexDigit(char c)
{
    if (Lngm_IsCtype(c, CT_DIGIT))
        return c - '0';
    return lngm_tolower((s32)c) - 0x57;
}

// 004c84c9
s32 __cdecl TextTable_CompareKeys(char** a, char** b)
{
    return strcmp(*a, *b);
}
RE_HOOK(0x004C84C9, TextTable_CompareKeys);

// 004c863d: copies src to dst resolving C escapes (dst may be src: the result is never
// longer). Returns the length written. Quirks kept: "\ooo" takes three characters after a
// digit without checking the other two; "\x" with one hex digit only accepts a decimal digit;
// an unknown escape drops the backslash.
s32 __cdecl TextTable_Parse(char* dst, const char* src)
{
    char* start = dst;
    while (*src != '\0') {
        if (*src != '\\') {
            *dst++ = *src++;
            continue;
        }
        if (Lngm_IsCtype(src[1], CT_DIGIT)) {
            u8 v = 0;
            for (s32 i = 1; i < 4; i++)
                v = (u8)(v << 3) | (u8)(src[i] - '0');
            *dst++ = (char)v;
            src += 4;
            continue;
        }
        switch (src[1]) {
        case '"':  *dst++ = '"';  src += 2; break;
        case '\'': *dst++ = '\''; src += 2; break;
        case '?':  *dst++ = '?';  src += 2; break;
        case '\\': *dst++ = '\\'; src += 2; break;
        case 'a':  *dst++ = '\a'; src += 2; break;
        case 'b':  *dst++ = '\b'; src += 2; break;
        case 'f':  *dst++ = '\f'; src += 2; break;
        case 'n':  *dst++ = '\n'; src += 2; break;
        case 'r':  *dst++ = '\r'; src += 2; break;
        case 't':  *dst++ = '\t'; src += 2; break;
        case 'v':  *dst++ = '\v'; src += 2; break;
        case 'X':
        case 'x':
            if (Lngm_IsCtype(src[2], CT_HEX) && Lngm_IsCtype(src[3], CT_HEX)) {
                u8 hi = (u8)(Lngm_HexDigit(src[2]) << 4);
                *dst++ = (char)(hi | (u8)Lngm_HexDigit(src[3]));
                src += 4;
            } else if (Lngm_IsCtype(src[2], CT_DIGIT)) {
                *dst++ = (char)Lngm_HexDigit(src[2]);
                src += 3;
            } else {
                src += 1;
            }
            break;
        default:
            src += 1;
            break;
        }
    }
    *dst = '\0';
    return (s32)(dst - start);
}
RE_HOOK(0x004C863D, TextTable_Parse);

static bool Lngm_IsEol(char c) { return c == '\r' || c == '\n'; }

// 004c8210: returns 1, or 0 if the file does not open. Quirk kept: a last line without a line
// end is not terminated (the buffer has no spare byte).
s32 __cdecl TextTable_Load(const char* name)
{
    g_lngmCount = 0;
    void* f = lngm_fopen(name, "rb");
    if (f == NULL)
#ifdef RE_V10
        return 1;
    s32 magic;
#else
        return 0;
    s32 magic;
#endif
    lngm_fread(&magic, 4, 1, f);
    lngm_fseek(f, 0, 2);
    s32 size = lngm_ftell(f);
    lngm_fseek(f, 0, 0);
    g_lngmText = lngm_malloc((u32)size);
    lngm_fread(g_lngmText, (u32)size, 1, f);
    lngm_fclose(f);
    if (magic == 0x454e4352) {      // "RCNE"
        size -= 4;
        for (s32 i = 0; i < size; i++)
            g_lngmText[i] = (char)(g_lngmText[i + 4] ^ 0xdd);
    }

    // Count the lines.
    char* end = g_lngmText + size;
    char* p = g_lngmText;
    do {
        while (p < end && !Lngm_IsEol(*p))
            p++;
        if (p < end) {
            while (p < end && Lngm_IsEol(*p))
                p++;
        }
        g_lngmCount++;
    } while (p < g_lngmText + size - 1);

    g_lngmIndex = lngm_malloc((u32)g_lngmCount * sizeof(char*));
    char* line = g_lngmText;
    s32 n = 0;
    char* next;
    do {
        next = line;
        while (next < g_lngmText + size && !Lngm_IsEol(*next))
            next++;
        if (next < g_lngmText + size) {
            while (next < g_lngmText + size && Lngm_IsEol(*next))
                *next++ = '\0';
        }
        TextTable_Parse(line, line);
        char* tab = lngm_strchr(line, '\t');
        if (tab != NULL)
            *tab = '\0';
        lngm_strupr(line);
        g_lngmIndex[n++] = line;
        line = next;
    } while (next < g_lngmText + size - 1);

    lngm_qsort(g_lngmIndex, (u32)g_lngmCount, sizeof(char*), (void*)TextTable_CompareKeys);
    return 1;
}
RE_HOOK(0x004C8210, TextTable_Load);

// 004c84e2
void __cdecl TextTable_Free(void)
{
    if (g_lngmText != NULL)
        lngm_free(g_lngmText);
    if (g_lngmIndex != NULL)
        lngm_free(g_lngmIndex);
}
RE_HOOK(0x004C84E2, TextTable_Free);

// 004c8516: "\KEY\default" -> the table's text for KEY, else default; other strings are
// returned as they are. Quirks kept: without a second backslash the result is (char*)1 (strchr
// NULL + 1); a key whose table text is empty returns the whole "\KEY\default" string. The
// original declares two more arguments that it never reads.
char* __cdecl TextTable_GetString(char* key)
{
    if (key == NULL || *key == '\0' || *key != '\\')
        return key;
    char* def = (char*)((uintptr_t)lngm_strchr(key + 1, '\\') + 1);
    if (g_lngmText == NULL)
        return def;
    char buf[256];
    char* bufPtr = buf;
    strncpy(buf, key + 1, 0xfe);
    char* sep = lngm_strchr(buf, '\\');
    if (sep != NULL)
        *sep = '\0';
    lngm_strupr(buf);
    char** hit = lngm_bsearch(&bufPtr, g_lngmIndex, (u32)g_lngmCount, sizeof(char*), (void*)TextTable_CompareKeys);
    if (hit == NULL)
        return def;
    char* text = *hit + strlen(*hit) + 1;
    if (*text == '\0')
        return key;
    return text;
}
RE_HOOK(0x004C8516, TextTable_GetString);

RE_VAR_DATA(0x00641A90, 0x4, u16*, g_crtPctype,
(u16*)RE_ADDR(0x00641A9A));
