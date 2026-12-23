// src/frontend/fonts.c and layer_util.c as ordinary C for the machine they are compiled on: no RE_64,
// memory from malloc wherever that is. Runs the cases of fonts_cases.h for run_fonts.sh. Usage: t_fonts_native FIRST COUNT [-v]
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define DATADIR RE_ROOT "/work/extracted/DATA_OUT/files/data/"
#include "frontend/layer_util.c"
#include "frontend/fonts.c"
#include "fonts_cases.h"

unsigned char re_image[0x7E0274 - 0x5BF000] __attribute__((aligned(16)));
#define BIND(addr, ret, cc, name, params, call) \
    ret cc t_##name params __asm__("re_fn_" #addr); \
    ret cc t_##name params { call; }
static void* fresh(u32 size) { void* p = malloc(size); memset(p, 0xa5, size); return p; }
BIND(0x005846F0, void*, __stdcall, malloc, (u32 size, u32 flags), return fresh(size))
BIND(0x00584960, void, __stdcall, free, (void* p), free(p))
BIND(0x0059DCF0, void, __cdecl, assert, (const char* e, const char* f, int l), c_assert(e, f, l))
BIND(0x00584550, void, __fastcall, copy, (void* d, const void* s, u32 n), memmove(d, s, n))
BIND(0x005698B0, u32, __fastcall, material, (HalMaterial* m, HalTexInfo* t, u32 r), return c_material(m, t, r))
BIND(0x005873F0, u32, __stdcall, len, (s32 g, const char* n), return c_len(g, n))
BIND(0x00586E60, s32, __stdcall, load, (u32 t, u16* a, s32 g, const char* n, u16 f), return c_load(t, a, g, n, f))
BIND(0x00587500, u8, __stdcall, get, (u32 t, u16* a, s32 s, u32 o, u32 l, void* d), return c_get(t, a, s, o, l, d))
BIND(0x005872D0, u8, __stdcall, unload, (u32 t, s32 s), return c_unload(t, s))
BIND(0x00469116, void*, __cdecl, data, (const char* n), uint32_t l; return file_data(n, &l))

// The data section, with the pointers of the font records as tools/make_image.py leaves them: the distance from re_image,
// or the address where it has 32 bits.
static void load_image(void)
{
    FILE* f = fopen(RE_ROOT "/work/bin/rogue_game.exe", "rb");
    if (!f) { perror("rogue_game.exe"); exit(1); }
    fseek(f, 0x1be400, 0); fread(re_image, 1, 0x28220, f);
    fseek(f, 0x1e6800, 0); fread(re_image + 0x5e8000 - 0x5bf000, 1, 0x5dc00, f);
    fclose(f);
    #define MOVE(w) (*(u32*)(w) += (sizeof(void*) == 4 ? (u32)(uintptr_t)re_image : 0) - 0x5BF000)
    for (int i = 0; i < 12; i++) {
        u32* w = (u32*)RE_ADDR(0x005EF920) + i;
        u8* rec = re_image + (*w - 0x5BF000);
        MOVE(w);
        MOVE(rec + 0xc); MOVE(rec + 0x10); MOVE(rec + 0x18);
    }
}

int main(int ac, char** av)
{
    load_image();
    static const Api ours = {
#define X(addr, ret, name, args) .name = name,
        FONT_API(X)
#undef X
    };
    g_verbose = ac > 3;
    fprintf(stderr, "%zu-byte pointers, memory at %p\n", sizeof(void*), fresh(64));
    run_cases(&ours, atoi(av[1]), atoi(av[2]));
    return 0;
}
