// Native Linux build: the program's entry. Finds the game's folder, then goes on like the Windows one (re/standalone.c).
//
//   RE_GAME_DIR   the game's folder: the one with BUNDLE.000 and DATA. Default: the current one, else the program's own
//                 (an AppImage: the folder it is in). A program without the original's data looks further: sdl/find_game.c
//   RE_CD_DIR     the folder with the CD's files. Default: the game's folder
#include "linux.h"

#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

#include "linux/sdl_window.h"
#include "sdl/find_game.h"
#ifdef __3DS__
#include "n3ds/n3ds_sys.h"
#endif

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdLine, int show);

#ifndef RE_NO_ORIGINAL
static int HasGame(void)
{
    char p[LINUX_PATH];
    linux_FilePath(p, "BUNDLE.000");
    if (access(p, R_OK) == 0)
        return 1;
    linux_FilePath(p, "DATA\\BUNDLE.000");
    return access(p, R_OK) == 0;
}
#endif

#ifdef __ANDROID__
// The app (tools/android) has copied the game's files into its own folder before it starts this.
#include <SDL3/SDL_system.h>
static void SetUpAndroid(void)
{
    char dir[LINUX_PATH];
    snprintf(dir, sizeof dir, "%s/game", SDL_GetAndroidInternalStoragePath());
    setenv("RE_GAME_DIR", dir, 1);
    if (chdir(dir) == 0) {
        freopen("stderr.log", "w", stderr);
        mkdir("PlayerProfiles", 0777);          // the high scores are written before any pilot
    }
}
#endif

static int Run(int argc, char** argv)
{
#ifdef __ANDROID__
    SetUpAndroid();
#endif
#ifdef __3DS__
    if (!n3ds_SetUp())
        return 1;
#endif
#ifdef RE_NO_ORIGINAL
    if (!re_FindGame())
        return 1;
#else
    const char* dir = getenv("RE_GAME_DIR");
    if (dir && chdir(dir) != 0) {
        fprintf(stderr, "RE_GAME_DIR: no folder %s\n", dir);
        return 1;
    }
    if (!HasGame() && !dir) {
        char exe[LINUX_PATH];
#ifdef __APPLE__
        uint32_t size = sizeof exe;
        if (_NSGetExecutablePath(exe, &size) != 0)
            exe[0] = 0;
#else
        const ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
        exe[n > 0 ? n : 0] = 0;
#endif
        const char* image = getenv("APPIMAGE");
        if (image)
            snprintf(exe, sizeof exe, "%s", image);
        char* slash = strrchr(exe, '/');
        if (slash) {
            *slash = 0;
            if (chdir(exe) != 0)
                return 1;
        }
    }
    if (!HasGame()) {
        fprintf(stderr, "The game's files (BUNDLE.000, DATA) are not here. Start this in the game's folder or name it in "
                        "RE_GAME_DIR.\n");
        return 1;
    }
#endif
    linux_cdDir = getenv("RE_CD_DIR");

    size_t size = 64;
    for (int i = 1; i < argc; i++)
        size += strlen(argv[i]) + 1;
    char* line = calloc(1, size);
    strcpy(line, "C:\\Rogue\\Rogue Squadron RE.exe");
    char* args = line + strlen(line) + 1;
    for (int i = 1; i < argc; i++) {
        strcat(args, argv[i]);
        if (i + 1 < argc)
            strcat(args, " ");
    }
    char* whole = malloc(size * 2);
    sprintf(whole, "%s %s", line, args);
    linux_SetCommandLine(whole);

    if (!linux_InitWindows())
        return 1;
#ifdef __3DS__
    n3ds_DebugStart();
#endif
    const int code = WinMain((HINSTANCE)0x400000, NULL, args, 1);
    ExitProcess((UINT)code);
}

#ifdef __ANDROID__     // SDL's activity looks for it by name. Never back to it: a second start needs a new process.
__attribute__((visibility("default"))) int SDL_main(int argc, char** argv) { _exit(Run(argc, argv)); }
#else
int main(int argc, char** argv) { return Run(argc, argv); }
#endif
