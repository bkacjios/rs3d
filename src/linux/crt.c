// Native Linux build: C library functions that only MSVC has, or that behave differently there. The names are those that
// src/re/libs.c gives to the original's addresses.
#include "linux.h"

#include <ctype.h>
#include <stdlib.h>

// Every thread has its own sequence, which starts as if seeded with 1.
static __thread u32 t_seed = 1;
void re_srand(unsigned seed) { t_seed = seed; }
int re_rand(void)
{
    t_seed = t_seed * 214013 + 2531011;
    return (int)(t_seed >> 16 & 0x7fff);
}

long re_clock(void)   // ms since the start, not the processor time
{
    static uint64_t start;
    if (!start)
        start = linux_Ms();
    return (long)(linux_Ms() - start);
}
__attribute__((constructor)) static void StartClock(void) { re_clock(); }

void re_exit(int code) { ExitProcess((UINT)code); }

char* _strupr(char* s)
{
    for (char* p = s; *p; p++)
        *p = (char)(*p >= 'a' && *p <= 'z' ? *p - 0x20 : *p);
    return s;
}

#undef _stricmp
#undef _strnicmp
int _stricmp(const char* a, const char* b) { return strcasecmp(a, b); }
int _strnicmp(const char* a, const char* b, size_t n) { return strncasecmp(a, b, n); }

int _isctype(int c, int mask)
{
    if (c < 0 || c > 127)
        return 0;
    const int is = (isupper(c) ? 1 : 0) | (islower(c) ? 2 : 0) | (isdigit(c) ? 4 : 0) | (isspace(c) ? 8 : 0) |
                   (ispunct(c) ? 0x10 : 0) | (iscntrl(c) ? 0x20 : 0) | (c == ' ' ? 0x40 : 0) | (isxdigit(c) ? 0x80 : 0) |
                   (isalpha(c) ? 0x100 : 0);
    return is & mask;
}

void _splitpath(const char* path, char* drive, char* dir, char* name, char* ext)
{
    const char* p = path;
    if (p[0] && p[1] == ':')
        p += 2;
    const char *base = p, *dot = NULL;
    for (const char* q = p; *q; q++)
        if (*q == '\\' || *q == '/')
            base = q + 1;
    for (const char* q = base; *q; q++)
        if (*q == '.')
            dot = q;
    if (!dot)
        dot = base + strlen(base);
    if (drive)
        sprintf(drive, "%.*s", (int)(p - path), path);
    if (dir)
        sprintf(dir, "%.*s", (int)(base - p), p);
    if (name)
        sprintf(name, "%.*s", (int)(dot - base), base);
    if (ext)
        strcpy(ext, dot);
}

int _putenv(const char* s) { return putenv(strdup(s)); }
int _getch(void) { return getchar(); }

// ole32
int WINAPI StringFromGUID2(const void* guid, uint16_t* out, int size)
{
    const struct { u32 a; u16 b, c; u8 d[8]; }* g = guid;
    char s[39];
    sprintf(s, "{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", g->a, g->b, g->c,
            g->d[0], g->d[1], g->d[2], g->d[3], g->d[4], g->d[5], g->d[6], g->d[7]);
    if (size < 39)
        return 0;
    for (int i = 0; i < 39; i++)
        out[i] = (u8)s[i];
    return 39;
}

// DirectDraw: there is none, so that the device list holds only the modern renderer's.
s32 WINAPI DirectDrawEnumerateExA(void* callback, void* context, u32 flags) { (void)callback, (void)context, (void)flags; return 0; }
s32 WINAPI DirectDrawCreate(void* guid, void** out, void* outer) { (void)guid, (void)out, (void)outer; return (s32)0x80004005; }

// IFORCE2.dll, Immersion's force feedback library, through the import slots of the original's data: no effects.
void* WINAPI _IFLoadProjectFile(const char* path, void* device) { (void)path, (void)device; return NULL; }
BOOL WINAPI _IFReleaseProject(void* project) { (void)project; return TRUE; }
void* WINAPI _IFCreateEffects(void* project, const char* name, int* count) { (void)project, (void)name, (void)count; return NULL; }
BOOL WINAPI _IFReleaseEffects(void* project, void* effects) { (void)project, (void)effects; return TRUE; }
