// src/frontend/jpeg.c as ordinary C for the machine it is compiled on: no RE_64, no EXE, and memory from
// malloc wherever that is. Decodes the cases of jpeg_cases.h and prints a line for each, which run_native.sh compares with
// what the original code did (t_jpeg -dump). Usage: t_jpeg_native CASES_PER_FILE FILL_BYTE
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define DATADIR RE_ROOT "/work/extracted/DATA_OUT/files/data/"
static uint32_t rs = 1;
static uint32_t rnd(void) { rs = rs * 1664525u + 1013904223u; return rs >> 8; }
static float frnd(float a, float b) { return a + (b - a) * (rnd() % 100000) / 100000.0f; }
#include "jpeg_cases.h"
#include "frontend/jpeg.c"

// what the decoder uses of the game
unsigned char re_image[0x7E0273 - 0x5BF000] __attribute__((aligned(16)));
static Blob g_file;
static int g_fill;                                             // what fresh memory holds
static uint64_t g_highest;                                    // highest address handed out
void* __stdcall t_malloc(u32 size, u32 flags) __asm__("re_fn_0x005846F0");
void* __stdcall t_malloc(u32 size, u32 flags) { void* p = malloc(size); memset(p, g_fill, size); if ((uintptr_t)p > g_highest) g_highest = (uintptr_t)p; return p; }
void __stdcall t_free(void* p) __asm__("re_fn_0x00584960");
void __stdcall t_free(void* p) { free(p); }
void __cdecl t_assert(const char* e, const char* f, int l) __asm__("re_fn_0x0059DCF0");
void __cdecl t_assert(const char* e, const char* f, int l) { }
void __fastcall t_copy(void* d, const void* s, u32 n) __asm__("re_fn_0x00584550");
void __fastcall t_copy(void* d, const void* s, u32 n) { memmove(d, s, n); }
u32 __stdcall t_len(s32 g, const char* n) __asm__("re_fn_0x005873F0");
u32 __stdcall t_len(s32 g, const char* n) { return g_file.n + 0x40; }
s32 __stdcall t_load(u32 t, u16* a, s32 g, const char* n, u16 f) __asm__("re_fn_0x00586E60");
s32 __stdcall t_load(u32 t, u16* a, s32 g, const char* n, u16 f) { return 7; }
u8 __stdcall t_get(u32 t, u16* a, s32 s, u32 o, u32 l, void* d) __asm__("re_fn_0x00587500");
u8 __stdcall t_get(u32 t, u16* a, s32 s, u32 o, u32 l, void* d) { memset(d, 0, l); memcpy(d, g_file.d, l < g_file.n ? l : g_file.n); return 0; }
u8 __stdcall t_unload(u32 t, s32 s) __asm__("re_fn_0x005872D0");
u8 __stdcall t_unload(u32 t, s32 s) { return 1; }

static void run_case(const Case* c, int k)
{
    g_file = c->file;
    JpegInfo ji;
    memset(&ji, 0x5a, sizeof ji);
    ji.tileW = c->tileW; ji.tileH = c->tileH; ji.flags = c->flags; ji.mode = c->mode; ji.allocFlags = c->allocFlags;
    for (int i = 0; i < 3; i++) ji.bias[i] = c->bias[i];
    for (int i = 0; i < 4; i++) ji.idctConst[i] = c->idct[i];
    ji.offX = c->offX; ji.offY = c->offY;
    char err = 0x77;
    JpegDec* d = JpegDec_Create("backdrop/x", &ji, &err, c->thread);
    uint32_t outH = 0x811c9dc5, strips = 0;
    if (d) {
        uint32_t size = c->tileW * c->tileH * (c->mode == 3 ? 3 : c->mode == 2 ? 2 : 1) + 64;
        uint8_t* dest = malloc(size);
        memset(dest, 0xcd, size);
        uint32_t want = (d->stripW && d->stripH) ? ((d->width + d->stripW - 1) / d->stripW) * ((d->height + d->stripH - 1) / d->stripH) : 0;
        while (strips < want && strips < 5000 && (JpegDec_DecodeStrip(d, dest) & 0xff)) {
            strips++;
            outH = fnv(outH, dest, size);
            memset(dest, 0xcd, size);
        }
        JpegDec_Free(d);
        free(dest);
    }
    printf("%s:%d status 0 err %u strips %u out %08x\n", c->name, k, (uint8_t)err, strips, outH);
}

int main(int ac, char** av)
{
    int per = ac > 1 ? atoi(av[1]) : 24;
    g_fill = ac > 2 ? atoi(av[2]) : 0xa5;
    find_files();
    for (int fi = 0; fi < g_nname; fi++)
        for (int k = 0; k < per; k++) {
            Case c;
            make_case(&c, fi, k);
            fflush(stdout);
            pid_t p = fork();
            if (p == 0) { alarm(6); run_case(&c, k); fflush(stdout); _exit(0); }
            int st;
            waitpid(p, &st, 0);
            if (!WIFEXITED(st) || WEXITSTATUS(st)) printf("%s:%d status %d\n", c.name, k, WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st));
            free(c.file.d);
        }
    void* p = t_malloc(64, 0);
    fprintf(stderr, "%zu-byte pointers, memory up to %#llx\n", sizeof(void*), (unsigned long long)g_highest);
    t_free(p);
    return 0;
}
