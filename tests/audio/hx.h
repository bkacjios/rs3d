// Helpers for the assembler differential tests (on top of tests/fett/h.h): a light snapshot of the
// globals and the used part of the arena, a register-level call wrapper for functions with register
// arguments (all of eax..ebp in, all out, plus eflags, plus up to 8 cdecl stack arguments) and the x87 / MMX
// state left behind (fnsave image without the instruction / operand pointers).
#pragma once
#include "h.h"

typedef struct { uint32_t eax, ecx, edx, ebx, esi, edi, ebp, eflags; } Regs;
// callx(fn, &in, &out, sargs): stack arguments sargs[0..7] are pushed (cdecl order), registers loaded from `in`, fn called,
// registers (and eflags) stored to `out`, stack cleaned by us (fine for ret 0 functions).
__attribute__((naked)) void callx(void* fn, Regs* in, Regs* out, uint32_t* sargs)
{
    __asm__(
        ".intel_syntax noprefix\n"
        "push ebp\n push ebx\n push esi\n push edi\n"
        "mov eax, [esp+32]\n"
        "push dword ptr [eax+28]\n push dword ptr [eax+24]\n push dword ptr [eax+20]\n push dword ptr [eax+16]\n"
        "push dword ptr [eax+12]\n push dword ptr [eax+8]\n push dword ptr [eax+4]\n push dword ptr [eax+0]\n"
        "mov eax, [esp+56]\n"
        "mov ebx, [eax+12]\n mov ecx, [eax+4]\n mov edx, [eax+8]\n mov esi, [eax+16]\n mov edi, [eax+20]\n mov ebp, [eax+24]\n"
        "mov eax, [eax]\n"
        "call dword ptr [esp+52]\n"
        "add esp, 32\n"
        "push eax\n"
        "pushfd\n"
        "cld\n"
        "mov eax, [esp+36]\n"
        "mov [eax+4], ecx\n mov [eax+8], edx\n mov [eax+12], ebx\n mov [eax+16], esi\n mov [eax+20], edi\n mov [eax+24], ebp\n"
        "pop dword ptr [eax+28]\n"
        "pop dword ptr [eax+0]\n"
        "pop edi\n pop esi\n pop ebx\n pop ebp\n"
        "ret\n"
        ".att_syntax prefix\n");
}
// callfn(fn, in, &out, stack args...): up to 8 stack arguments, the rest 0
#define callfn(fn, in, out, ...) do { uint32_t s_[8] = {__VA_ARGS__}; Regs in_ = (in); callx((void*)(fn), &in_, (out), s_); } while (0)

// x87 / MMX state: control word, status word, tag word and the eight registers; the instruction and operand pointers of
// fnsave are not part of the program state and differ between the two code locations.
static uint8_t fpu_img[108];
static void fpu_save(void) { __asm__ volatile("fnsave %0" : "=m"(fpu_img)::"memory"); memset(fpu_img + 12, 0, 16); }

typedef struct { uint8_t* g; uint8_t* a; uint32_t an; } LSnap;
static LSnap lsnap(void) { LSnap s; s.an = (*brk_ - ARENA) + 4096; s.g = malloc(GHI - GLO); s.a = malloc(s.an); memcpy(s.g, (void*)GLO, GHI - GLO); memcpy(s.a, (void*)ARENA, s.an); return s; }
static void lrestore(LSnap s) { memcpy((void*)GLO, s.g, GHI - GLO); memcpy((void*)ARENA, s.a, s.an); }
static void lfree(LSnap s) { free(s.g); free(s.a); }
static int lcmp(LSnap o, int verbose)
{
    int d = 0;
    for (uint32_t i = 0; i < GHI - GLO; i++) if (o.g[i] != ((uint8_t*)GLO)[i]) { if (verbose && d < 6) printf("  glob %08x orig %02x new %02x\n", GLO + i, o.g[i], ((uint8_t*)GLO)[i]); d++; }
    for (uint32_t i = 0; i < o.an; i++) if (o.a[i] != ((uint8_t*)ARENA)[i]) { if (verbose && d < 6) printf("  arena %08x orig %02x new %02x\n", ARENA + i, o.a[i], ((uint8_t*)ARENA)[i]); d++; }
    return d;
}
// 64-bit trace hash
static uint64_t acc;
static void mix(uint64_t v) { acc = (acc ^ v) * 0x100000001b3ull + 0x9e37; }
static void mixbuf(const void* p, size_t n) { const uint8_t* b = p; for (size_t i = 0; i < n; i++) mix(b[i]); }
static void mixregs(const Regs* r) { mixbuf(r, sizeof *r); }
// For compiler-generated functions: only what the calling convention defines (callee-saved registers).
static void mixsaved(const Regs* r) { mix(r->ebx); mix(r->esi); mix(r->edi); mix(r->ebp); }
// ... and of the x87 state only the control, status and tag words (stale contents of empty registers are not state).
static void mixfpuw(void) { mixbuf(fpu_img, 12); }
// For C in place of assembler: the control word, the stack top and the tag word (the exception flags differ).
static void mixfpu(void) { uint16_t* w = (uint16_t*)fpu_img; mix(w[0]); mix(w[2] & 0x3800); mix(w[4]); }
