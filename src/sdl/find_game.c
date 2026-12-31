// RE_NO_ORIGINAL (RE_ORIGINAL_EXE=none): the program holds nothing of the original. When it starts it looks for the player's copy of
// the game, in this order:
//
//   RE_GAME_DIR (an environment variable; then nowhere else, and the game runs in that very folder)
//   the current folder, the program's own (an AppImage: the folder it is in), the one of the last time
//   the original installer's and GOG's registry entries: on Windows the registry, elsewhere the ones of Wine's usual folders
//   every library folder of Steam
//   the folder the player chooses
//
// A folder counts when the game's data files are there and an EXE that has the data this program was made for. All of version 1.2
// has it: the CD's with the update, GOG's and Steam's. The EXE is only read (tools/make_image.py: re_image_words).
//
// Windows: the game runs in the folder that was found, as the original does. Elsewhere it runs in a folder of its own (the one SDL
// gives for the user's data, on Linux ~/.local/share/rogue-squadron-re) with links to the data, so that the installed game stays as
// it is.
#ifdef RE_NO_ORIGINAL

#define RE_REAL_REGISTRY
#include <SDL3/SDL.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdl/find_game.h"

enum { PATH_SIZE = 4096, IMAGE_START = 0x1BF000, EXE_TIME = 0x3777F753, STEAM_ID = 455910, MAX_EXE = 16 << 20 };
#define TITLE "Rogue Squadron 3D"

extern unsigned char re_image[] __asm__("re_image");
extern const uint32_t re_image_words[] __asm__("re_image_words");   // size, CRC-32, count, the places of pointers in re_image

static const char* const kFiles[] = {"BUNDLE.000", "BUNDLE.001", "BUNDLE.002", "BUNDLE.003", "DATA/BUNDLE.000", "DATA/BUNDLE.001",
                                     "DATA/OUT/DATA.HDR", "DATA/OUT/DATA.DAT"};

#ifndef RE_3DS
static char s_dir[PATH_SIZE - 64];      // the folder that was found
#endif
static char s_why[PATH_SIZE + 200];     // why the last one was not it

// The Linux message boxes are as wide as the longest line. Folders, on lines of their own, stay whole.
static void Wrap(char* text)
{
    enum { WIDTH = 56 };
    for (char* line = text; *line;) {
        const size_t length = strcspn(line, "\n");
        char* end = line + length;
        if (length > WIDTH && line[0] != '/' && line[1] != ':') {
            char* space = line + WIDTH;
            while (space > line && *space != ' ')
                space--;
            if (space > line) {
                *space = '\n';
                end = space;
            }
        }
        line = *end ? end + 1 : end;
    }
}

static void Say(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(s_why, sizeof s_why, format, args);
    va_end(args);
    Wrap(s_why);
}

#ifndef RE_3DS
// ---- paths: '/' everywhere, which Windows takes too ----

static SDL_EnumerationResult SDLCALL SameName(void* data, const char* dir, const char* name)
{
    (void)dir;
    char* want = data;
    if (SDL_strcasecmp(want, name) != 0)
        return SDL_ENUM_CONTINUE;
    strcpy(want, name);     // as long as before: strcasecmp only folds single letters of ASCII names
    return SDL_ENUM_SUCCESS;
}

// out = dir/name with the spelling the files have on a disk that tells upper from lower case. 0 if there is no such file.
static int Join(char* out, const char* dir, const char* name)
{
    if (snprintf(out, PATH_SIZE, "%s/%s", dir, name) >= PATH_SIZE)
        return 0;
    if (SDL_GetPathInfo(out, NULL))
        return 1;
#ifdef _WIN32
    return 0;
#else
    size_t n = strlen(dir);
    memcpy(out, dir, n + 1);
    while (*name) {
        const size_t len = strcspn(name, "/");
        char part[256];
        if (len >= sizeof part || n + len + 2 > PATH_SIZE)
            return 0;
        memcpy(part, name, len);
        part[len] = 0;
        char whole[PATH_SIZE];
        snprintf(whole, sizeof whole, "%s/%s", out, part);
        if (!SDL_GetPathInfo(whole, NULL))
            SDL_EnumerateDirectory(n ? out : "/", SameName, part);
        if (len) {
            out[n++] = '/';
            strcpy(out + n, part);
            n += strlen(part);
        }
        name += len + (name[len] == '/');
    }
    return SDL_GetPathInfo(out, NULL);
#endif
}

#endif

// ---- the original's data ----

static uint32_t U32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static uint32_t Crc32(const uint8_t* p, size_t size)
{
    uint32_t c = ~0u;
    while (size--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++)
            c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

// Fills re_image from an EXE. 0 if it is another program or another version.
static int LoadOriginal(const char* path)
{
    size_t size = 0;
    uint8_t* exe = NULL;
#ifndef RE_3DS                             // SDL has no path functions for it
    SDL_PathInfo info;
    if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE && info.size > 0x400 && info.size < MAX_EXE)
#endif
        exe = SDL_LoadFile(path, &size);
    if (!exe)
        return 0;
    const uint32_t want = re_image_words[0], crc = re_image_words[1], count = re_image_words[2], *at = re_image_words + 3;
    uint8_t* data = calloc(1, want);
    int ok = 0;
    const size_t pe = size > 0x40 ? U32(exe + 0x3c) : size;
    if (data && pe + 0x18 < size && U32(exe + pe) == 0x4550 && U32(exe + pe + 8) == EXE_TIME) {
        const uint8_t* s = exe + pe + 0x18 + (exe[pe + 0x14] | exe[pe + 0x15] << 8);
        for (int n = exe[pe + 6]; n > 0 && s + 40 <= exe + size; n--, s += 40) {
            const uint32_t to = U32(s + 12) - IMAGE_START, from = U32(s + 20);
            uint32_t bytes = U32(s + 16);
            if (U32(s + 12) < IMAGE_START || to >= want || from > size || bytes > size - from)
                continue;
            if (bytes > want - to)
                bytes = want - to;
            memcpy(data + to, exe + from, bytes);
        }
        for (uint32_t i = 0; i < count; i++)
            memset(data + at[i], 0, 4);
        ok = Crc32(data, want) == crc;
    }
    if (ok) {
        for (uint32_t i = 0; i < count; i++)
            memcpy(data + at[i], re_image + at[i], 4);
        memcpy(re_image, data, want);
    }
    free(data);
    SDL_free(exe);
    return ok;
}

#ifdef RE_3DS
// The console: everything is in the current folder, 3ds/rogue_squadron on the SD card (n3ds/n3ds_sys.c).
#include <dirent.h>
#include "n3ds/n3ds_sys.h"

int re_FindGame(void)
{
    for (size_t i = 0; i < SDL_arraysize(kFiles); i++)
        if (access(kFiles[i], R_OK) != 0) {
            Say("The game's files are missing: %s. Copy BUNDLE.000 to BUNDLE.003, the folder DATA and ROGUE SQUADRON.EXE of your "
                "Rogue Squadron 3D to the folder 3ds/rogue_squadron on the SD card.", kFiles[i]);
            n3ds_Message(s_why);
            return 0;
        }
    int found = 0;
    DIR* dir = opendir(".");
    for (const struct dirent* e; dir && !found && (e = readdir(dir)) != NULL;) {
        const size_t n = strlen(e->d_name);
        found = n > 4 && SDL_strcasecmp(e->d_name + n - 4, ".exe") == 0 && LoadOriginal(e->d_name);
    }
    if (dir)
        closedir(dir);
    if (!found)
        n3ds_Message("The ROGUE SQUADRON.EXE of version 1.2 (CD with the update, GOG or Steam) is missing. Copy it to the folder "
                     "3ds/rogue_squadron on the SD card.");
    return found;
}
#else

typedef struct ExeSearch { int others, found; } ExeSearch;

static SDL_EnumerationResult SDLCALL TryExe(void* data, const char* dir, const char* name)     // dir ends with a separator
{
    ExeSearch* search = data;
    const size_t n = strlen(name);
    if (n < 4 || SDL_strcasecmp(name + n - 4, ".exe") != 0 ||
        (SDL_strcasecmp(name, "ROGUE SQUADRON.EXE") == 0) == search->others)
        return SDL_ENUM_CONTINUE;
    char path[PATH_SIZE];
    if (snprintf(path, sizeof path, "%s%s", dir, name) >= PATH_SIZE)
        return SDL_ENUM_CONTINUE;
    search->found = LoadOriginal(path);
    return search->found ? SDL_ENUM_SUCCESS : SDL_ENUM_CONTINUE;
}

// Is the game in this folder, or in ROGUE below it (Steam)?
static int Try(const char* dir)
{
    char path[PATH_SIZE];
    if (!dir || !*dir)
        return 0;
    if (!Join(path, dir, kFiles[0]) && Join(path, dir, "ROGUE")) {
        char below[PATH_SIZE];
        strcpy(below, path);
        if (Join(path, below, kFiles[0]))
            return Try(below);
    }
    for (size_t i = 0; i < SDL_arraysize(kFiles); i++)
        if (!Join(path, dir, kFiles[i])) {
            Say("%s is not in\n%s", kFiles[i], dir);
            return 0;
        }
    ExeSearch search = {0};
    SDL_EnumerateDirectory(dir, TryExe, &search);
    if (!search.found) {            // perhaps under another name
        search.others = 1;
        SDL_EnumerateDirectory(dir, TryExe, &search);
    }
    if (!search.found) {
        Say("The ROGUE SQUADRON.EXE of version 1.2 (CD with the update, GOG or Steam) is not in\n%s", dir);
        return 0;
    }
    snprintf(s_dir, sizeof s_dir, "%s", dir);
    return 1;
}

// ---- Steam ----

// The next "key" "value" of one of Steam's text files at or behind *p, with the \\ and \" of the value read.
static int VdfValue(const char** p, const char* key, char* out)
{
    char quoted[64];
    snprintf(quoted, sizeof quoted, "\"%s\"", key);
    for (const char* q = *p; (q = SDL_strcasestr(q, quoted)) != NULL;) {
        q += strlen(quoted);
        q += strspn(q, " \t");
        if (*q != '"')
            continue;
        size_t n = 0;
        for (q++; *q && *q != '"' && n + 1 < PATH_SIZE; q++) {
            if (*q == '\\' && q[1])
                q++;
            out[n++] = *q;
        }
        out[n] = 0;
        *p = q;
        return 1;
    }
    return 0;
}

static int TryLibrary(const char* library)
{
    char path[PATH_SIZE], name[PATH_SIZE], file[64], below[PATH_SIZE + 32];
    snprintf(file, sizeof file, "steamapps/appmanifest_%d.acf", STEAM_ID);
    if (!Join(path, library, file))
        return 0;
    char* text = SDL_LoadFile(path, NULL);
    const char* p = text;
    int ok = text && VdfValue(&p, "installdir", name);
    SDL_free(text);
    if (!ok)
        return 0;
    snprintf(below, sizeof below, "steamapps/common/%s", name);
    return Join(path, library, below) && Try(path);
}

static int TrySteam(const char* steam)
{
    char path[PATH_SIZE], library[PATH_SIZE];
    if (!*steam)
        return 0;
    if (TryLibrary(steam))
        return 1;
    if (!Join(path, steam, "steamapps/libraryfolders.vdf"))
        return 0;
    char* text = SDL_LoadFile(path, NULL);
    int ok = 0;
    for (const char* p = text; p && !ok && VdfValue(&p, "path", library);)
        ok = TryLibrary(library);
    SDL_free(text);
    return ok;
}

// ---- the registry ----

#ifdef _WIN32

static int ReadKey(HKEY root, const wchar_t* key, const wchar_t* value, DWORD view, char* out)
{
    wchar_t text[PATH_SIZE / 4];
    DWORD size = sizeof text - sizeof *text, type;
    HKEY h;
    if (RegOpenKeyExW(root, key, 0, KEY_QUERY_VALUE | view, &h) != ERROR_SUCCESS)
        return 0;
    const LSTATUS r = RegQueryValueExW(h, value, NULL, &type, (BYTE*)text, &size);
    RegCloseKey(h);
    if (r != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ))
        return 0;
    text[size / sizeof *text] = 0;
    return WideCharToMultiByte(CP_UTF8, 0, text, -1, out, PATH_SIZE, NULL, NULL) > 0;
}

static int TryInstalled(void)
{
    static const DWORD views[] = {KEY_WOW64_32KEY, KEY_WOW64_64KEY};
    static const wchar_t* const gog[] = {L"Software\\GOG.com\\Games", L"Software\\GOG.com"};
    char dir[PATH_SIZE];
    for (int v = 0; v < 2; v++) {
        if (ReadKey(HKEY_LOCAL_MACHINE, L"Software\\LucasArts Entertainment Company LLC\\Rogue Squadron\\v1.0", L"Install Path",
                    views[v], dir) && Try(dir))
            return 1;
        for (int g = 0; g < 2; g++) {       // every game of GOG's: only the right one has the files
            HKEY h;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, gog[g], 0, KEY_READ | views[v], &h) != ERROR_SUCCESS)
                continue;
            wchar_t name[256], key[320];
            int ok = 0;
            for (DWORD i = 0, n = 256; !ok && RegEnumKeyExW(h, i, name, &n, NULL, NULL, NULL, NULL) == ERROR_SUCCESS; i++, n = 256) {
                _snwprintf(key, 320, L"%ls\\%ls", gog[g], name);
                ok = ReadKey(HKEY_LOCAL_MACHINE, key, L"path", views[v], dir) && Try(dir);
            }
            RegCloseKey(h);
            if (ok)
                return 1;
        }
    }
    return 0;
}

static int TryAllSteam(void)
{
    char dir[PATH_SIZE];
    return (ReadKey(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", 0, dir) && TrySteam(dir)) ||
           (ReadKey(HKEY_LOCAL_MACHINE, L"Software\\Valve\\Steam", L"InstallPath", KEY_WOW64_32KEY, dir) && TrySteam(dir));
}

#else

// A folder as Wine's registry has it, C:\\Games\\Rogue with doubled backslashes, up to the quote. prefix: Wine's folder.
static int TryWinePath(const char* prefix, const char* p)
{
    char rest[PATH_SIZE], path[PATH_SIZE], drive[] = "dosdevices/c:";
    size_t n = 0;
    if (!SDL_isalpha(p[0]) || p[1] != ':')
        return 0;
    drive[11] = (char)SDL_tolower(p[0]);
    for (p += 2; *p && *p != '"' && *p != '\n' && n + 1 < sizeof rest; p++) {
        if (*p == '\\' && p[1] == '\\')
            p++;
        rest[n++] = *p == '\\' ? '/' : *p;
    }
    while (n && rest[n - 1] == '/')
        n--;
    rest[n] = 0;
    char root[PATH_SIZE], dir[PATH_SIZE];
    if (!Join(path, prefix, drive))
        return 0;
    strcpy(root, path);
    return Join(dir, root, rest + (rest[0] == '/')) && Try(dir);
}

#define STARTS(line, text) (SDL_strncasecmp(line, text, sizeof text - 1) == 0)

static int TryWine(const char* prefix)
{
    char path[PATH_SIZE];
    snprintf(path, sizeof path, "%s/system.reg", prefix);
    char* text = SDL_LoadFile(path, NULL);
    int ok = 0;
    enum { NONE, GAME, GOG } key = NONE;
    for (char* line = text; line && *line && !ok;) {
        if (*line == '[')
            key = STARTS(line, "[Software\\\\LucasArts Entertainment Company LLC\\\\Rogue Squadron\\\\v1.0]") ||
                  STARTS(line, "[Software\\\\Wow6432Node\\\\LucasArts Entertainment Company LLC\\\\Rogue Squadron\\\\v1.0]") ? GAME
                : STARTS(line, "[Software\\\\GOG.com\\\\") ||
                  STARTS(line, "[Software\\\\Wow6432Node\\\\GOG.com\\\\") ? GOG : NONE;
        else if (key == GAME && STARTS(line, "\"Install Path\"=\""))
            ok = TryWinePath(prefix, line + 16);
        else if (key == GOG && STARTS(line, "\"path\"=\""))
            ok = TryWinePath(prefix, line + 8);
        line += strcspn(line, "\n");
        line += *line == '\n';
    }
    SDL_free(text);
    return ok;
}

static SDL_EnumerationResult SDLCALL TryPrefix(void* data, const char* dir, const char* name)
{
    char prefix[PATH_SIZE];
    snprintf(prefix, sizeof prefix, "%s%s", dir, name);
    int ok = TryWine(prefix);
    if (!ok) {
        snprintf(prefix, sizeof prefix, "%s%s/pfx", dir, name);     // Proton's
        ok = TryWine(prefix);
    }
    *(int*)data = ok;
    return ok ? SDL_ENUM_SUCCESS : SDL_ENUM_CONTINUE;
}

static const char* Home(void)
{
    const char* home = getenv("HOME");
    return home ? home : "";
}

static int TryInstalled(void)
{
    static const char* const folders[] = {      // with a Wine folder for each game: Lutris, Heroic, Bottles
        "Games", "Games/Heroic/Prefixes", "Games/Heroic/Prefixes/default", ".local/share/bottles/bottles",
        ".var/app/com.usebottles.bottles/data/bottles/bottles",
    };
    char path[PATH_SIZE];
    const char* prefix = getenv("WINEPREFIX");
    if (prefix && TryWine(prefix))
        return 1;
    snprintf(path, sizeof path, "%s/.wine", Home());
    if (TryWine(path))
        return 1;
    for (size_t i = 0; i < SDL_arraysize(folders); i++) {
        int ok = 0;
        snprintf(path, sizeof path, "%s/%s", Home(), folders[i]);
        SDL_EnumerateDirectory(path, TryPrefix, &ok);
        if (ok)
            return 1;
    }
    return 0;
}

static int TryAllSteam(void)
{
    static const char* const folders[] = {
#ifdef __APPLE__
        "Library/Application Support/Steam",
#else
        ".steam/steam", ".steam/root", ".local/share/Steam", ".var/app/com.valvesoftware.Steam/.local/share/Steam",
        "snap/steam/common/.local/share/Steam",
#endif
    };
    char path[PATH_SIZE];
    for (size_t i = 0; i < SDL_arraysize(folders); i++) {
        snprintf(path, sizeof path, "%s/%s", Home(), folders[i]);
        if (TrySteam(path))
            return 1;
    }
    return 0;
}

#endif

// ---- the player ----

typedef struct Choice { SDL_AtomicInt done; int failed; char dir[PATH_SIZE]; } Choice;

static void SDLCALL Chosen(void* data, const char* const* files, int filter)
{
    (void)filter;
    Choice* c = data;
    c->failed = files == NULL;
    if (files && files[0])
        snprintf(c->dir, sizeof c->dir, "%s", files[0]);
    SDL_SetAtomicInt(&c->done, 1);
}

static int Ask(void)
{
    static Choice choice;
    const bool video = SDL_Init(SDL_INIT_VIDEO);
    int ok = 0;
    Say("This is an unofficial version of the game's program. It needs the original game (GOG, Steam, or CD with update 1.2) and "
        "did not find it.\n\nChoose the folder it is in: the one with ROGUE SQUADRON.EXE.");
    fprintf(stderr, "%s\n", s_why);                      // for a terminal without a screen
    while (video && !ok) {
        static const SDL_MessageBoxButtonData buttons[] = {
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit"}, {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Choose folder"}};
        const SDL_MessageBoxData box = {SDL_MESSAGEBOX_INFORMATION, NULL, TITLE, s_why, 2, buttons, NULL};
        int button = 0;
        if (!SDL_ShowMessageBox(&box, &button) || button != 1)
            break;
        SDL_SetAtomicInt(&choice.done, 0);
        choice.dir[0] = 0;
        SDL_ShowOpenFolderDialog(Chosen, &choice, NULL, NULL, false);
        while (!SDL_GetAtomicInt(&choice.done)) {
            SDL_PumpEvents();
            SDL_Delay(10);
        }
        if (choice.failed) {
            Say("This system has no dialog to choose a folder with. Put this program into the game's folder and start it there.");
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, s_why, NULL);
            break;
        }
        if (choice.dir[0])
            ok = Try(choice.dir);
    }
    if (video)
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    return ok;
}

// ---- the folder to play in ----

static int Fail(const char* what)
{
    fprintf(stderr, "%s\n", what);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, what, NULL);
    return 0;
}

static int GoTo(const char* dir)
{
#ifdef _WIN32
    wchar_t wide[PATH_SIZE];
    return MultiByteToWideChar(CP_UTF8, 0, dir, -1, wide, PATH_SIZE) > 0 && SetCurrentDirectoryW(wide);
#else
    return chdir(dir) == 0;
#endif
}

#ifndef _WIN32
// own/name -> the file or folder of the game. A real file there is the player's: it stays.
static int Link(const char* own, const char* name, int keep)
{
    char at[PATH_SIZE], to[PATH_SIZE];
    struct stat st;
    if (!Join(to, s_dir, name))
        return 1;
    snprintf(at, sizeof at, "%s/%s", own, name);
    if (lstat(at, &st) == 0) {
        if (!S_ISLNK(st.st_mode) || (keep && stat(at, &st) == 0))
            return 1;
        unlink(at);
    }
    return symlink(to, at) == 0;
}
#endif

static int Enter(const char* own)   // own: the user's folder for this program, "" if there is none
{
#ifdef _WIN32
    (void)own;
    char path[PATH_SIZE];
    snprintf(path, sizeof path, "%s/rogue_re.log", s_dir);
    SDL_IOStream* f = SDL_IOFromFile(path, "ab");
    if (!f || !GoTo(s_dir)) {
        Say("The game cannot save in its folder:\n%s\n\nCopy the game to a folder where you may write.", s_dir);
        return Fail(s_why);
    }
    SDL_CloseIO(f);
    return 1;
#else
    static const char* const links[] = {"BUNDLE.000", "BUNDLE.001", "BUNDLE.002", "BUNDLE.003", "DATA"};
    char path[PATH_SIZE], real[PATH_SIZE];
    if (!*own)
        return Fail("There is no folder for the saves.");
    if (realpath(s_dir, real) && strlen(real) < sizeof s_dir)
        strcpy(s_dir, real);
    if (realpath(own, real) && strcmp(real, s_dir) == 0)
        return GoTo(own);
    snprintf(path, sizeof path, "%s/.lock", own);       // as tools/appimage/AppRun: one game at a time in this folder
    const int lock = open(path, O_CREAT | O_RDWR | O_CLOEXEC, 0644);
    if (lock >= 0 && flock(lock, LOCK_EX | LOCK_NB) != 0 && errno == EWOULDBLOCK)
        return Fail("The game is already running.");
    int ok = 1;
    for (size_t i = 0; i < SDL_arraysize(links); i++)
        ok &= Link(own, links[i], 0);
    Link(own, "mods", 1);
    snprintf(path, sizeof path, "%s/PlayerProfiles", own);
    if (!ok || !SDL_CreateDirectory(path) || !GoTo(own)) {
        Say("The game's folder for the saves cannot be used:\n%s", own);
        return Fail(s_why);
    }
    return 1;
#endif
}

int re_FindGame(void)
{
    const char* set = SDL_getenv("RE_GAME_DIR");      // UTF-8, on Windows too
    if (set) {
        if (Try(set) && GoTo(s_dir))
            return 1;
        fprintf(stderr, "The game's files are not in RE_GAME_DIR. %s\n", s_why);
#ifdef __ANDROID__      // the app's first screen copies them again
        char ready[PATH_SIZE + 16];
        snprintf(ready, sizeof ready, "%s/../ready", set);
        unlink(ready);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, "The copied files are not those of version 1.2. Start the app again and "
                                 "choose another folder.", NULL);
#endif
        return 0;
    }
    char* own = SDL_GetPrefPath(NULL, "rogue-squadron-re");
    char last[PATH_SIZE], note[PATH_SIZE] = "", program[PATH_SIZE] = "";
    if (own) {
        for (size_t n = strlen(own); n && strchr("/\\", own[n - 1]); n--)
            own[n - 1] = 0;
        snprintf(note, sizeof note, "%s/game_folder.txt", own);
    }
    const char* base = getenv("APPIMAGE");
    if (base) {
        snprintf(program, sizeof program, "%s", base);
        char* slash = strrchr(program, '/');
        if (slash)
            *slash = 0;
    } else if ((base = SDL_GetBasePath()) != NULL) {
        snprintf(program, sizeof program, "%s", base);
    }
    char* here = SDL_GetCurrentDirectory();
    char* text = *note ? SDL_LoadFile(note, NULL) : NULL;
    snprintf(last, sizeof last, "%s", text ? text : "");
    last[strcspn(last, "\r\n")] = 0;
    SDL_free(text);

    const int ok = (Try(program) || Try(here) || Try(last) || TryInstalled() || TryAllSteam() || Ask()) && Enter(own ? own : "");
    if (ok) {
        fprintf(stderr, "The game's files: %s\n", s_dir);
        if (*note && strcmp(last, s_dir) != 0)
            SDL_SaveFile(note, s_dir, strlen(s_dir));
    } else {
        fprintf(stderr, "The game's files were not found.\n");
    }
    SDL_free(here);
    SDL_free(own);
    return ok;
}

#endif // RE_3DS
#endif
