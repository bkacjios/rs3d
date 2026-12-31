// RE_SDL: the registry, as the text file rogue_re.ini in the game's folder. A section for each key, with lines
//
//   name = type "text"        the bytes of a string, its final 0 included
//   name = type 01 02 ...     anything else, in hexadecimal
//
// type is the registry's (1 string, 4 number); the game stores its strings as type 4 too. Keys always exist.
// On Windows the first start, without the file, takes over what the real registry has.
#define RE_REAL_REGISTRY
#include <windows.h>
#include <ctype.h>
#ifdef __3DS__
#include <unistd.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <SDL3/SDL.h>

#include "re/hook.h"
#include "sdl/registry.h"

#define INI "rogue_re.ini"

typedef struct Value { struct Value* next; char *key, * name; DWORD type, size; BYTE* data; } Value;
static Value* s_values;
static SDL_SpinLock s_lock;

static Value** Find(const char* key, const char* name)
{
    Value** v = &s_values;
    while (*v && (strcasecmp((*v)->key, key) != 0 || strcasecmp((*v)->name, name) != 0))
        v = &(*v)->next;
    return v;
}

static void Put(const char* key, const char* name, DWORD type, const void* data, DWORD size)
{
    Value** at = Find(key, name);
    if (!*at) {
        *at = calloc(1, sizeof **at);
        (*at)->key = strdup(key);
        (*at)->name = strdup(name);
    }
    Value* v = *at;
    BYTE* copy = malloc(size + 1);
    memcpy(copy, data, size);
    free(v->data);
    v->data = copy;
    v->size = size;
    v->type = type;
}

static void Save(void);

static const char s_gameKey[] = "HKEY_LOCAL_MACHINE\\Software\\LucasArts Entertainment Company LLC\\Rogue Squadron\\v1.0";

#ifdef _WIN32
static void ImportKey(HKEY root, const char* path, const char* key)   // path: below root; key: the name of the section
{
    HKEY h;
    if (RegOpenKeyExA(root, path, 0, KEY_QUERY_VALUE, &h) != ERROR_SUCCESS)
        return;
    char name[256];
    static BYTE data[4096];
    for (DWORD i = 0;; i++) {
        DWORD nameLen = sizeof name, type, size = sizeof data;
        const LSTATUS r = RegEnumValueA(h, i, name, &nameLen, NULL, &type, data, &size);
        if (r == ERROR_MORE_DATA)
            continue;
        if (r != ERROR_SUCCESS)
            break;
        if (name[0])
            Put(key, name, type, data, size);
    }
    RegCloseKey(h);
}
#endif

static void Load(void)   // s_lock held
{
    static int loaded;
    if (loaded)
        return;
    loaded = 1;
    // What the installer writes.
    static const char* const installed[][2] = {
#ifndef _WIN32   // the paths of src/linux/files.c
        {"Install Path", "C:\\Rogue"}, {"Source Dir", "D:\\"}, {"Source Path", "D:\\"}, {"CD Path", "D:\\"},
#endif
        {"3DSetup", "TRUE"}, {"SoundCard", "TRUE"},
    };
    for (size_t i = 0; i < sizeof installed / sizeof *installed; i++)
        Put(s_gameKey, installed[i][0], REG_SZ, installed[i][1], (DWORD)strlen(installed[i][1]) + 1);

    FILE* f = fopen(INI, "r");
#ifdef __3DS__
    if (!f)
        f = fopen(INI ".new", "r");       // switched off in the middle of Replace
#endif
#ifdef _WIN32
    if (!f) {
        ImportKey(HKEY_LOCAL_MACHINE, strchr(s_gameKey, '\\') + 1, s_gameKey);
        ImportKey(HKEY_CURRENT_USER, RE_OPTIONS_KEY, "HKEY_CURRENT_USER\\" RE_OPTIONS_KEY);
        Save();
        return;
    }
#endif
    static char line[65536], section[512];
    static BYTE data[32768];
    while (f && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char* eq;
        if (line[0] == '[' && strrchr(line, ']')) {
            *strrchr(line, ']') = 0;
            snprintf(section, sizeof section, "%s", line + 1);
        } else if ((eq = strstr(line, " = ")) != NULL) {
            *eq = 0;
            char* p = eq + 3;
            const DWORD type = strtoul(p, &p, 10);
            DWORD n = 0;
            while (*p == ' ')
                p++;
            if (*p == '"') {
                char* end = strrchr(p + 1, '"');
                if (end)
                    *end = 0;
                n = (DWORD)snprintf((char*)data, sizeof data, "%s", p + 1) + 1;
            } else {
                for (char* end; n < sizeof data; n++, p = end) {
                    const unsigned long v = strtoul(p, &end, 16);
                    if (end == p)
                        break;
                    data[n] = (BYTE)v;
                }
            }
            Put(section, line, type, data, n);
        }
    }
    if (f)
        fclose(f);
}

// Replaces the file `to`, on Windows too. (On Android SDL takes a relative path from another folder than the current one.)
static int Replace(const char* from, const char* to)
{
#ifdef _WIN32
    return SDL_RenamePath(from, to);
#else
#ifdef __3DS__
    unlink(to);          // its rename replaces nothing. Without `to` Load takes the new one.
#endif
    return rename(from, to) == 0;
#endif
}

static void Save(void)
{
    FILE* f = fopen(INI ".new", "w");
    if (!f) {
        re_Log("settings: cannot write " INI);
        return;
    }
    // values of one key together: for each key, at its first value
    for (Value* a = s_values; a; a = a->next) {
        int first = 1;
        for (Value* b = s_values; b != a; b = b->next)
            first &= strcasecmp(a->key, b->key) != 0;
        for (Value* v = a; first && v; v = v->next) {
            if (strcasecmp(a->key, v->key) != 0)
                continue;
            if (v == a)
                fprintf(f, "%s[%s]\n", ftell(f) ? "\n" : "", a->key);
            fprintf(f, "%s = %lu", v->name, v->type);
            int text = v->size > 1 && v->data[v->size - 1] == 0;
            for (DWORD i = 0; i + 1 < v->size; i++)
                text &= isprint(v->data[i]) != 0;
            if (text)
                fprintf(f, " \"%s\"", (char*)v->data);
            else
                for (DWORD i = 0; i < v->size; i++)
                    fprintf(f, " %02x", v->data[i]);
            fputc('\n', f);
        }
    }
    if (fclose(f) != 0 || !Replace(INI ".new", INI))
        re_Log("settings: cannot write " INI);
}

// A key is its path.
static const char* PathOf(HKEY key)
{
    return key == HKEY_LOCAL_MACHINE ? "HKEY_LOCAL_MACHINE" : key == HKEY_CURRENT_USER ? "HKEY_CURRENT_USER" : (const char*)key;
}

LSTATUS WINAPI plat_RegOpenKeyExA(HKEY parent, const char* name, DWORD options, DWORD access, HKEY* out)
{
    (void)options, (void)access;
    const char* p = PathOf(parent);
    char* path = malloc(strlen(p) + strlen(name) + 2);
    sprintf(path, "%s\\%s", p, name);
    *out = (HKEY)path;
    return ERROR_SUCCESS;
}

LSTATUS WINAPI plat_RegCreateKeyExA(HKEY parent, const char* name, DWORD reserved, char* cls, DWORD options, DWORD access,
                                    void* security, HKEY* out, DWORD* disposition)
{
    (void)reserved, (void)cls, (void)security;
    if (disposition)
        *disposition = 2;   // it existed
    return plat_RegOpenKeyExA(parent, name, options, access, out);
}

LSTATUS WINAPI plat_RegCloseKey(HKEY key)
{
    free(key);
    return ERROR_SUCCESS;
}

LSTATUS WINAPI plat_RegQueryValueExA(HKEY key, const char* name, DWORD* reserved, DWORD* type, BYTE* data, DWORD* size)
{
    (void)reserved;
    LSTATUS r = ERROR_FILE_NOT_FOUND;
    SDL_LockSpinlock(&s_lock);
    Load();
    const Value* v = *Find(PathOf(key), name);
    if (v) {
        if (type)
            *type = v->type;
        r = data && *size < v->size ? 234 /* ERROR_MORE_DATA */ : ERROR_SUCCESS;
        if (data && r == ERROR_SUCCESS)
            memcpy(data, v->data, v->size);
        if (size)
            *size = v->size;
    }
    SDL_UnlockSpinlock(&s_lock);
    return r;
}

LSTATUS WINAPI plat_RegSetValueExA(HKEY key, const char* name, DWORD reserved, DWORD type, const BYTE* data, DWORD size)
{
    (void)reserved;
    SDL_LockSpinlock(&s_lock);
    Load();
    Put(PathOf(key), name, type, data, size);
    Save();
    SDL_UnlockSpinlock(&s_lock);
    return ERROR_SUCCESS;
}

LSTATUS WINAPI plat_RegDeleteValueA(HKEY key, const char* name)
{
    SDL_LockSpinlock(&s_lock);
    Load();
    Value** at = Find(PathOf(key), name);
    Value* v = *at;
    if (v) {
        *at = v->next;
        free(v->key), free(v->name), free(v->data), free(v);
        Save();
    }
    SDL_UnlockSpinlock(&s_lock);
    return v ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
}
