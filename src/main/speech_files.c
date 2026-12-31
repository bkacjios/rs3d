// Not original: voice lines out of the folders of mods (speech_files.h).
#ifdef RE_ENHANCEMENTS
#include "main/speech_files.h"
#include "main/wav.h"
#include "re/hook.h"
#ifdef RE_STANDALONE
#include "craft/mod_ships.h"
#include "re/mods.h"
#endif

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct SpeechFile {
    int32_t id;                 // entry of the game's bank, SPEECH_NABOO + n or SPEECH_SHIPS + n
    char path[MAX_PATH];
    WavSound sound;             // read when it is first played
    bool bad;
} SpeechFile;

static SpeechFile* s_files;
static uint32_t s_numFiles, s_maxFiles;

void speechfiles_Free(void)
{
    for (uint32_t i = 0; i < s_numFiles; i++)
        free(s_files[i].sound.pcm);
    s_numFiles = 0;
}

static SpeechFile* FindId(int32_t id)
{
    for (uint32_t i = 0; i < s_numFiles; i++)
        if (s_files[i].id == id)
            return &s_files[i];
    return NULL;
}

#ifdef RE_STANDALONE
static void Problem(const char* path, const char* wrong)
{
    const char* name = strrchr(path, '\\');         // with its folder: "hangar\1.wav"
    while (name != NULL && name > path && name[-1] != '\\')
        name--;
    char text[160];
    snprintf(text, sizeof text, "%.60s: %s", name ? name : path, wrong);
    mods_Problem(path, text);
}

static void Add(int32_t id, const char* folder, const char* name)
{
    if (FindId(id) != NULL)             // the mod that comes first has it
        return;
    if (s_numFiles == s_maxFiles) {
        const uint32_t more = s_maxFiles ? s_maxFiles * 2 : 32;
        SpeechFile* files = realloc(s_files, more * sizeof *files);
        if (files == NULL)
            return;
        s_files = files;
        s_maxFiles = more;
    }
    SpeechFile* f = &s_files[s_numFiles];
    memset(f, 0, sizeof *f);
    f->id = id;
    if (snprintf(f->path, sizeof f->path, "%s\\%s", folder, name) < (int)sizeof f->path)
        s_numFiles++;
}

static int CompareNames(const void* a, const void* b) { return _stricmp(a, b); }

// The .wav files of a folder in the order of their names. How many; *names is malloc'd.
static uint32_t List(const char* folder, char (**names)[MAX_PATH])
{
    char pattern[MAX_PATH];
    *names = NULL;
    if (snprintf(pattern, sizeof pattern, "%s\\*", folder) >= (int)sizeof pattern)
        return 0;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    uint32_t n = 0, room = 0;
    do {
        const char* dot = strrchr(fd.cFileName, '.');
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.' || dot == NULL || _stricmp(dot, ".wav") != 0)
            continue;
        if (n == room) {
            room = room ? room * 2 : 16;
            void* more = realloc(*names, room * sizeof **names);
            if (more == NULL)
                break;
            *names = more;
        }
        snprintf((*names)[n++], MAX_PATH, "%s", fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    if (n > 1)
        qsort(*names, n, sizeof **names, CompareNames);
    return n;
}

// What a file of the folder "speech" is for by its name, -1 nothing.
static int32_t IdOf(const char* name)
{
    char* end;
    const long entry = strtol(name, &end, 10);
    if (name[0] >= '0' && name[0] <= '9' && *end == '.' && entry < SPEECH_NABOO)
        return (int32_t)entry;
    if (_strnicmp(name, "naboo_", 6) == 0 && name[6] >= '1' && name[6] <= '0' + SPEECH_LINES_MAX && name[7] == '.')
        return SPEECH_NABOO + name[6] - '1';
    return -1;
}

uint32_t speechfiles_CountIn(const char* root)
{
    char folder[MAX_PATH];
    if (snprintf(folder, sizeof folder, "%s\\speech", root) >= (int)sizeof folder)
        return 0;
    char (*names)[MAX_PATH];
    const uint32_t n = List(folder, &names);
    uint32_t count = 0;
    for (uint32_t i = 0; i < n; i++)
        count += IdOf(names[i]) >= 0;
    free(names);
    return count;
}

static void FindSpeech(const char* root)
{
    char folder[MAX_PATH], path[MAX_PATH + 8];
    if (snprintf(folder, sizeof folder, "%s\\speech", root) >= (int)sizeof folder)
        return;
    char (*names)[MAX_PATH];
    const uint32_t n = List(folder, &names);
    for (uint32_t i = 0; i < n; i++) {
        const int32_t id = IdOf(names[i]);
        if (id >= 0) {
            Add(id, folder, names[i]);
        } else {
            snprintf(path, sizeof path, "%s\\%s", folder, names[i]);
            Problem(path, "it has to have the number of a line as its name");
        }
    }
    free(names);
}

static void FindHangar(const char* root)
{
    char folder[MAX_PATH], path[MAX_PATH + 8];
    uint32_t ship;
    if (modship_OfFolder(root, &ship) == NULL || snprintf(folder, sizeof folder, "%s\\hangar", root) >= (int)sizeof folder)
        return;
    char (*names)[MAX_PATH];
    const uint32_t n = List(folder, &names);
    for (uint32_t i = 0; i < n && i < SPEECH_LINES_MAX; i++)
        Add(SPEECH_SHIPS + (int32_t)(ship * SPEECH_LINES_MAX + i), folder, names[i]);
    if (n > SPEECH_LINES_MAX) {
        snprintf(path, sizeof path, "%s\\%s", folder, names[SPEECH_LINES_MAX]);
        Problem(path, "only the first four sounds of the folder are played");
    }
    free(names);
}

// NULL, or what is wrong.
static const char* Load(SpeechFile* f)
{
    HANDLE h = CreateFileA(f->path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return "it cannot be opened";
    const DWORD size = GetFileSize(h, NULL);
    DWORD got = 0;
    uint8_t* data = size > 0 && size <= 0x8000000 ? malloc(size) : NULL;
    const bool read = data != NULL && ReadFile(h, data, size, &got, NULL) && got == size;
    CloseHandle(h);
    const char* wrong = read ? wav_Read(data, size, &f->sound) : "it is empty or too large";
    free(data);
    return wrong;
}
#endif

void speechfiles_Find(void)
{
    speechfiles_Free();
#ifdef RE_STANDALONE
    for (int i = 0; i < mods_RootCount(); i++) {
        FindSpeech(mods_Root(i));
        FindHangar(mods_Root(i));
    }
#endif
}

bool speechfiles_Get(int32_t id, const int16_t** pcm, uint32_t* samples, uint32_t* rate)
{
    SpeechFile* f = FindId(id);
    if (f == NULL)
        return false;
#ifdef RE_STANDALONE
    if (f->sound.pcm == NULL && !f->bad) {
        const char* wrong = Load(f);
        f->bad = wrong != NULL;
        if (wrong)
            Problem(f->path, wrong);
    }
#endif
    *pcm = f->sound.pcm;
    *samples = f->sound.samples;
    *rate = f->sound.rate;
    return f->sound.pcm != NULL;
}

int16_t* speechfiles_OfShip(int32_t ship)
{
    static int16_t ids[SPEECH_LINES_MAX + 1];
    const int32_t first = ship < 0 ? SPEECH_NABOO : SPEECH_SHIPS + ship * SPEECH_LINES_MAX;
    uint32_t n = 0;
    for (int32_t i = 0; i < SPEECH_LINES_MAX; i++)
        if (FindId(first + i) != NULL)
            ids[n++] = (int16_t)(first + i);
    ids[n] = -1;
    return n ? ids : NULL;
}
#endif
