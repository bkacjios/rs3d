// Addresses in script values (src/Libs/insane/source/clami/value.c), for a 64-bit compiler:
//   cc -Isrc -include re/prelude.h -DRE_STANDALONE tests/scripts/t_value.c -o t_value && ./t_value
#include "../../src/Libs/insane/source/clami/value.c"
#include <stdio.h>
#include <string.h>

void re_Log(const char* f, ...) { puts(f); }

static int s_bad;
static void Check(int ok, const char* what) { if (!ok) { printf("FAILED: %s\n", what); s_bad = 1; } }

int main(void)
{
    static const uintptr_t places[] = {0x555555554000, 0x55555ffffff0, 0x7ffff7a00010, 0x7ffff0000008, 0x7ffffffde000, 0x500000,
                                       0x1400000000, 0x7f1234567890};
    enum { N = sizeof places / sizeof *places };
    int32_t v[N];
    Check(Clami_ValueOfPointer(NULL) == 0 && Clami_PointerOfValue(0) == NULL, "NULL");
    for (int i = 0; i < N; i++)
        v[i] = Clami_ValueOfPointer((void*)places[i]);
    for (int i = 0; i < N; i++) {
        Check(v[i] != 0 && Clami_PointerOfValue(v[i]) == (void*)places[i], "there and back");
        Check(Clami_ValueOfPointer((void*)places[i]) == v[i], "always the same value");
        for (int k = 0; k < i; k++)
            Check(v[k] != v[i], "different values");
        for (int n = -40; n <= 40; n++)     // also across the border at 0x555560000000
            Check(Clami_PointerOfValue(v[i] + n) == (void*)(places[i] + n), "calculating with a value");
    }
    const int32_t border = v[1] + 0x20;
    Check(Clami_ValueOfPointer((void*)(places[1] + 0x20)) == border, "the neighbouring area has the neighbouring number");
    Check(Clami_PointerOfValue(3) == (void*)3, "small numbers stay");
    puts(s_bad ? "script values: FAILED" : "script values: ok");
    return s_bad;
}
