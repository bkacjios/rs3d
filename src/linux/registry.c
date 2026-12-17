// Native Linux build: the registry, as the text file rogue_re.ini in the game's folder. A section for each key, with lines
//
//   name = type "text"        the bytes of a string, its final 0 included
//   name = type 01 02 ...     anything else, in hexadecimal
//
// type is the registry's (1 string, 4 number); the game stores its strings as type 4 too. Keys always exist.
#include "linux.h"

#include <ctype.h>
#include <pthread.h>
#include <stdlib.h>

#define INI "rogue_re.ini"

typedef struct Value { struct Value* next; char *key, *name; DWORD type, size; BYTE* data; } Value;
static Value* s_values;
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;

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

static void Load(void)   // s_lock held
{
    static int loaded;
    if (loaded)
        return;
    loaded = 1;
    // What the installer writes.
    static const char key[] = "HKEY_LOCAL_MACHINE\\Software\\LucasArts Entertainment Company LLC\\Rogue Squadron\\v1.0";
    static const char* const installed[][2] = {
        {"Install Path", "C:\\Rogue"}, {"Source Dir", "D:\\"}, {"Source Path", "D:\\"}, {"CD Path", "D:\\"},
        {"3DSetup", "TRUE"}, {"SoundCard", "TRUE"},
    };
    for (size_t i = 0; i < sizeof installed / sizeof *installed; i++)
        Put(key, installed[i][0], REG_SZ, installed[i][1], (DWORD)strlen(installed[i][1]) + 1);

    FILE* f = fopen(INI, "r");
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
                for (int used; n < sizeof data && sscanf(p, "%2hhx%n", &data[n], &used) == 1; n++)
                    p += used;
            }
            Put(section, line, type, data, n);
        }
    }
    if (f)
        fclose(f);
}

static void Save(void)
{
    FILE* f = fopen(INI ".new", "w");
    if (!f)
        return;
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
    if (fclose(f) == 0)
        rename(INI ".new", INI);
}

// A key is its path.
static const char* PathOf(HKEY key)
{
    return key == HKEY_LOCAL_MACHINE ? "HKEY_LOCAL_MACHINE" : key == HKEY_CURRENT_USER ? "HKEY_CURRENT_USER" : (const char*)key;
}

LSTATUS WINAPI RegOpenKeyExA(HKEY parent, const char* name, DWORD options, DWORD access, HKEY* out)
{
    (void)options, (void)access;
    const char* p = PathOf(parent);
    char* path = malloc(strlen(p) + strlen(name) + 2);
    sprintf(path, "%s\\%s", p, name);
    *out = path;
    return ERROR_SUCCESS;
}

LSTATUS WINAPI RegCreateKeyExA(HKEY parent, const char* name, DWORD reserved, char* cls, DWORD options, DWORD access,
                               void* security, HKEY* out, DWORD* disposition)
{
    (void)reserved, (void)cls, (void)security;
    if (disposition)
        *disposition = 2;   // it existed
    return RegOpenKeyExA(parent, name, options, access, out);
}

LSTATUS WINAPI RegCloseKey(HKEY key)
{
    free(key);
    return ERROR_SUCCESS;
}

LSTATUS WINAPI RegQueryValueExA(HKEY key, const char* name, DWORD* reserved, DWORD* type, BYTE* data, DWORD* size)
{
    (void)reserved;
    LSTATUS r = ERROR_FILE_NOT_FOUND;
    pthread_mutex_lock(&s_lock);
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
    pthread_mutex_unlock(&s_lock);
    return r;
}

LSTATUS WINAPI RegSetValueExA(HKEY key, const char* name, DWORD reserved, DWORD type, const BYTE* data, DWORD size)
{
    (void)reserved;
    pthread_mutex_lock(&s_lock);
    Load();
    Put(PathOf(key), name, type, data, size);
    Save();
    pthread_mutex_unlock(&s_lock);
    return ERROR_SUCCESS;
}

LSTATUS WINAPI RegDeleteValueA(HKEY key, const char* name)
{
    pthread_mutex_lock(&s_lock);
    Load();
    Value** at = Find(PathOf(key), name);
    Value* v = *at;
    if (v) {
        *at = v->next;
        free(v->key), free(v->name), free(v->data), free(v);
        Save();
    }
    pthread_mutex_unlock(&s_lock);
    return v ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
}
