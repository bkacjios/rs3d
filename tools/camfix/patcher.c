/* rs3d_camfix.exe: patches Star Wars: Rogue Squadron 3D v1.0 so the chase camera no longer
 * falls behind the craft. Run it in the game folder (or pass the folder as argument).
 *   rs3d_camfix.exe [GAMEDIR]             install
 *   rs3d_camfix.exe --uninstall [GAMEDIR] undo
 * CD / update 1.2 and GOG EXEs: install keeps a backup (ROGUE SQUADRON.EXE.camfix-backup), adds
 * an import of rogue_camfix.dll to the EXE and writes that DLL next to it.
 * Steam EXE (SteamStub refuses a modified EXE): the EXE stays unchanged; IFORCE2.DLL is renamed
 * to IFORCE2_orig.dll and replaced by a proxy that forwards to it and carries the fix. The DLL replaces one game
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

static int Exists(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

/* Steam: install or remove the IFORCE2.dll proxy. */
static int Proxy(const char* dir, const char* variant, int uninstall)
{
    char ifc[1100], orig[1100];
    snprintf(ifc, sizeof ifc, "%s\\IFORCE2.DLL", dir);
    snprintf(orig, sizeof orig, "%s\\IFORCE2_orig.dll", dir);
    if (uninstall) {
        if (!Exists(orig)) { printf("The IFORCE2.dll proxy is not installed; nothing to undo.\n"); return 1; }
        if (remove(ifc) != 0 || rename(orig, ifc) != 0) {
            printf("Cannot restore %s (is the game running?).\n", ifc);
            return 1;
        }
        printf("Original IFORCE2.DLL restored.\n");
        return 0;
    }
    if (Exists(orig)) {
        printf("The proxy is already installed; updating it.\n");
    } else {
        if (!Exists(ifc)) { printf("Cannot find %s.\n", ifc); return 1; }
        if (rename(ifc, orig) != 0) { printf("Cannot rename %s (is the game running?).\n", ifc); return 1; }
    }
    if (!WriteAll(ifc, kProxyDll, sizeof kProxyDll)) { printf("Cannot write %s.\n", ifc); return 1; }
    printf("%s EXE left unchanged. Installed the camera fix as %s (original: %s).\n"
           "Done. A Steam \"verify files\" undoes it; or run: rs3d_camfix.exe --uninstall\n",
           variant, ifc, orig);
    return 0;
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
    char exe[1024], bak[1100], dll[1100];
    snprintf(exe, sizeof exe, "%s\\ROGUE SQUADRON.EXE", dir);
    snprintf(bak, sizeof bak, "%s.camfix-backup", exe);
    snprintf(dll, sizeof dll, "%s\\rogue_camfix.dll", dir);
    printf("Rogue Squadron 3D chase camera fix\n\n");

    size_t n;
    unsigned char* b = ReadAll(exe, &n);
    if (!b) { printf("Cannot read %s.\nRun this in the game folder or pass the folder.\n", exe); return Done(1); }
    unsigned long long h = Fnv(b, n);
    int vi = -1, patchedBy = -1;
    for (int i = 0; i < (int)(sizeof kVariants / sizeof kVariants[0]); i++) {
        if (n == kVariants[i].size && h == kVariants[i].hash) vi = i;
        if (n == kVariants[i].patchedSize && h == kVariants[i].patchedHash) patchedBy = i;
    }

    for (int i = 0; i < (int)(sizeof kProxyVariants / sizeof kProxyVariants[0]); i++)
        if (kProxyVariants[i].size && n == kProxyVariants[i].size && h == kProxyVariants[i].hash)
            return Done(Proxy(dir, kProxyVariants[i].name, uninstall));

    if (uninstall) {
        if (patchedBy < 0) { printf("The EXE is not patched by this tool; nothing to undo.\n"); return Done(1); }
        size_t bn;
        unsigned char* o = ReadAll(bak, &bn);
        if (!o || bn != kVariants[patchedBy].size || Fnv(o, bn) != kVariants[patchedBy].hash) {
            printf("Backup %s missing or changed.\n", bak);
            return Done(1);
        }
        if (!WriteAll(exe, o, bn)) { printf("Cannot write %s.\n", exe); return Done(1); }
        remove(dll);
        printf("Original EXE restored, rogue_camfix.dll removed.\n");
        return Done(0);
    }

    if (patchedBy >= 0) {
        printf("The EXE (%s) is already patched; updating rogue_camfix.dll.\n", kVariants[patchedBy].name);
    } else if (vi < 0) {
        printf("Unknown ROGUE SQUADRON.EXE (size %lu, hash %016llx).\nKnown: CD/update 1.2, GOG, Steam. Nothing changed.\n",
               (unsigned long)n, h);
        return Done(1);
    } else {
        unsigned psize = kVariants[vi].patchedSize;
        FILE* t = fopen(bak, "rb");
        if (t) fclose(t);
        else if (!WriteAll(bak, b, n)) { printf("Cannot write backup %s.\n", bak); return Done(1); }
        unsigned char* p = calloc(psize, 1);
        memcpy(p, b, n < psize ? n : psize);
        for (unsigned i = 0; i < kVariants[vi].runs; i++) {
            unsigned r = kVariants[vi].firstRun + i;
            memcpy(p + kRuns[r].off, kRunBytes + kRuns[r].at, kRuns[r].len);
        }
        if (Fnv(p, psize) != kVariants[vi].patchedHash) { printf("Internal error: patch check failed.\n"); return Done(1); }
        /* Overwrite in place (the backup exists): keeps the file's own name and case, which a
         * remove + rename would change on case-sensitive file systems (Proton). */
        if (!WriteAll(exe, p, psize)) {
            printf("Cannot replace %s (is the game running?).\n", exe);
            return Done(1);
        }
        printf("Patched %s (%s EXE; backup: %s).\n", exe, kVariants[vi].name, bak);
    }
    if (!WriteAll(dll, kDll, sizeof kDll)) { printf("Cannot write %s.\n", dll); return Done(1); }
    printf("Wrote %s.\nDone. Undo with: rs3d_camfix.exe --uninstall\n", dll);
    return Done(0);
}
