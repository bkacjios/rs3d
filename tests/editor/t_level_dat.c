// RE_EDITOR: src/editor/level_dat.c against the shipped levels. Every "level/lv_N/dat" must come out byte for byte as it
// went in; after renaming every record (longer names move every string behind them) and renaming back, too.
//   gcc -O1 -Isrc tests/editor/t_level_dat.c src/editor/level_dat.c -o t_level_dat && ./t_level_dat <data dir>/level
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "editor/level_dat.h"

static uint8_t* ReadFile(const char* path, uint32_t* size)
{
    FILE* f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    *size = (uint32_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t* p = malloc(*size);
    fread(p, 1, *size, f);
    fclose(f);
    return p;
}

static int Same(const LevelDat* d, const uint8_t* file, uint32_t size, const char* what, const char* level)
{
    uint32_t n;
    uint8_t* w = LevelDat_Write(d, &n);
    uint32_t at = 0;
    while (at < n && at < size && w[at] == file[at])
        at++;
    free(w);
    if (n == size && at == n)
        return 1;
    printf("%s: %s differs at 0x%x (size %u, want %u)\n", level, what, at, n, size);
    return 0;
}

int main(int argc, char** argv)
{
    const char* dir = argc > 1 ? argv[1] : ".";
    const char* ids = "0123456789abcdefghij";
    int ok = 0, total = 0;
    for (const char* c = ids; *c; c++) {
        char path[512];
        snprintf(path, sizeof path, "%s/lv_%c/dat", dir, *c);
        uint32_t size;
        uint8_t* file = ReadFile(path, &size);
        if (!file)
            continue;
        total++;
        LevelDat d;
        if (!LevelDat_Parse(&d, file, size)) {
            printf("lv_%c: parse failed\n", *c);
            continue;
        }
        int good = Same(&d, file, size, "rewrite", path);
        // every name longer, then back
        for (int k = 0; k < LDAT_KINDS; k++) {
            for (int i = 0; i < d.count[k]; i++) {
                const char* name = LevelDat_Name(&d.recs[k][i]);
                if (!name)
                    continue;
                char longer[256];
                snprintf(longer, sizeof longer, "%s_renamed_by_test", name);
                LevelDat_SetString(&d.recs[k][i], 0x0c, longer);
            }
        }
        uint32_t n;
        uint8_t* w = LevelDat_Write(&d, &n);
        LevelDat e;
        if (!LevelDat_Parse(&e, w, n)) {
            printf("lv_%c: renamed file does not parse\n", *c);
            good = 0;
        } else {
            for (int k = 0; k < LDAT_KINDS; k++) {
                for (int i = 0; i < e.count[k]; i++) {
                    const char* name = LevelDat_Name(&e.recs[k][i]);
                    if (!name)
                        continue;
                    char back[256];
                    snprintf(back, sizeof back, "%s", name);
                    char* tail = strstr(back, "_renamed_by_test");
                    if (!tail) {
                        printf("lv_%c: lost a rename (%s)\n", *c, name);
                        good = 0;
                        continue;
                    }
                    *tail = 0;
                    LevelDat_SetString(&e.recs[k][i], 0x0c, back);
                }
            }
            good &= Same(&e, file, size, "rename and back", path);
            LevelDat_Free(&e);
        }
        free(w);
        LevelDat_Free(&d);
        free(file);
        ok += good;
    }
    printf("%d of %d levels identical\n", ok, total);
    return ok == total && total > 0 ? 0 : 1;
}
