/* rs3d_camfix.exe: patches Star Wars: Rogue Squadron 3D v1.0 so the chase camera no longer
 * falls behind the craft. Run it in the game folder (or pass the folder as argument).
 *   rs3d_camfix.exe [GAMEDIR]             install
 *   rs3d_camfix.exe --uninstall [GAMEDIR] restore the original EXE
 * Install keeps a backup (ROGUE SQUADRON.EXE.camfix-backup), adds an import of
 * rogue_camfix.dll to the EXE and writes that DLL next to it. The DLL replaces one game
 * function, Camera_UpdateChase (0x45E03B); see src/main/camera.cpp in the decomp. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "out/patch_data.h"

static unsigned long long Fnv(const unsigned char* p, size_t n)
{
    unsigned long long h = 0xcbf29ce484222325ull;
    while (n--) h = (h ^ *p++) * 0x100000001b3ull;
    return h;
}

static unsigned char* ReadAll(const char* path, size_t* size)
{
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char* b = malloc(n > 0 ? n : 1);
    if (b && fread(b, 1, n, f) != (size_t)n) { free(b); b = NULL; }
    fclose(f);
    *size = (size_t)n;
    return b;
}

static int WriteAll(const char* path, const unsigned char* p, size_t n)
{
    FILE* f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(p, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}

static int Done(int code)
{
    printf("\nPress Enter to close.");
    getchar();
    return code;
}

int main(int argc, char** argv)
{
    int uninstall = argc > 1 && !strcmp(argv[1], "--uninstall");
    const char* dir = argc > 1 + uninstall ? argv[1 + uninstall] : ".";
    char exe[1024], bak[1100], dll[1100], tmp[1100];
    snprintf(exe, sizeof exe, "%s\\ROGUE SQUADRON.EXE", dir);
    snprintf(bak, sizeof bak, "%s.camfix-backup", exe);
    snprintf(tmp, sizeof tmp, "%s.camfix-new", exe);
    snprintf(dll, sizeof dll, "%s\\rogue_camfix.dll", dir);
    printf("Rogue Squadron 3D chase camera fix\n\n");

    size_t n;
    unsigned char* b = ReadAll(exe, &n);
    if (!b) { printf("Cannot read %s.\nRun this in the game folder or pass the folder.\n", exe); return Done(1); }
    unsigned long long h = Fnv(b, n);
    int isOrig = n == ORIG_SIZE && h == ORIG_HASH, isPatched = n == PATCHED_SIZE && h == PATCHED_HASH;

    if (uninstall) {
        if (!isPatched) { printf("The EXE is not patched by this tool; nothing to undo.\n"); return Done(1); }
        size_t bn;
        unsigned char* o = ReadAll(bak, &bn);
        if (!o || bn != ORIG_SIZE || Fnv(o, bn) != ORIG_HASH) { printf("Backup %s missing or changed.\n", bak); return Done(1); }
        if (!WriteAll(exe, o, bn)) { printf("Cannot write %s.\n", exe); return Done(1); }
        remove(dll);
        printf("Original EXE restored, rogue_camfix.dll removed.\n");
        return Done(0);
    }

    if (isPatched) {
        printf("The EXE is already patched; updating rogue_camfix.dll.\n");
    } else if (!isOrig) {
        printf("This is not the v1.0 ROGUE SQUADRON.EXE this patch is for (size %lu).\nNothing changed.\n",
               (unsigned long)n);
        return Done(1);
    } else {
        FILE* t = fopen(bak, "rb");
        if (t) fclose(t);
        else if (!WriteAll(bak, b, n)) { printf("Cannot write backup %s.\n", bak); return Done(1); }
        unsigned char* p = calloc(PATCHED_SIZE, 1);
        memcpy(p, b, n < PATCHED_SIZE ? n : PATCHED_SIZE);
        for (size_t i = 0; i < sizeof kRuns / sizeof kRuns[0]; i++)
            memcpy(p + kRuns[i].off, kRunBytes + kRuns[i].at, kRuns[i].len);
        if (Fnv(p, PATCHED_SIZE) != PATCHED_HASH) { printf("Internal error: patch check failed.\n"); return Done(1); }
        if (!WriteAll(tmp, p, PATCHED_SIZE) || remove(exe) != 0 || rename(tmp, exe) != 0) {
            printf("Cannot replace %s (is the game running?).\n", exe);
            return Done(1);
        }
        printf("Patched %s (backup: %s).\n", exe, bak);
    }
    if (!WriteAll(dll, kDll, sizeof kDll)) { printf("Cannot write %s.\n", dll); return Done(1); }
    printf("Wrote %s.\nDone. Undo with: rs3d_camfix.exe --uninstall\n", dll);
    return Done(0);
}
