// Differential test of src/frontend/fonts.c and layer_util.c: random calls (fonts_cases.h) of the original's functions and of
// ours, on the same data of the EXE. run_fonts.sh compares the two and the portable build (t_fonts_native.c).
// Usage: t_fonts original|ours FIRST COUNT [-v]
#include <stdarg.h>
#include "h.h"
#define DATADIR RE_ROOT "/work/extracted/DATA_OUT/files/data/"
// h.h has generators of these names too
#define rs case_rs
#define rnd case_rnd
#define frnd case_frnd
#include "frontend/layer_util.c"
#include "frontend/fonts.c"
#include "fonts_cases.h"
static void* __cdecl c_data(const char* n) { uint32_t l; uint8_t* d = file_data(n, &l); void* p = h_malloc(l + 0x40, 0); memcpy(p, d, l); free(d); return p; }
int main(int ac, char** av)
{
    h_init();
    memset((void*)(ARENA + 4096), 0xa5, ARENA_SZ - 4096);
    *brk_ = ARENA + 4096;
    patch(0x5873f0, c_len); patch(0x586e60, c_load); patch(0x587500, c_get); patch(0x5872d0, c_unload);
    patch(0x5698b0, c_material); patch(0x469116, c_data); patch(0x59dcf0, c_assert);
    setcw(0x27f);
    static const Api original = {
#define X(addr, ret, name, args) .name = (void*)addr,
        FONT_API(X)
#undef X
    }, ours = {
#define X(addr, ret, name, args) .name = name,
        FONT_API(X)
#undef X
    };
    g_verbose = ac > 4;
    run_cases(!strcmp(av[1], "ours") ? &ours : &original, atoi(av[2]), atoi(av[3]));
    return 0;
}
