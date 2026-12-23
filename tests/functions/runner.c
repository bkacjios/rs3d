// Runs every replaced function and its original on the same random state and compares what they do (README.md).
// runner TABLE ORIGINAL_EXE DLL OUT [-j N] [-n ITERATIONS] [-v] [ADDR...]; a 32-bit Linux program.
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/personality.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/ucontext.h>
#include <sys/wait.h>
#include <asm/ldt.h>
#include <unistd.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32;

enum {
    TEXT = 0x401000, TEXT_N = 0x1BE000, DATA = 0x5BF000, DATA_N = 0x222000, BSS = 0x645C00, DATA_END = 0x7E0273,
    ARENA = 0x30000000, ARENA_N = 0x40000, HEAP = 0x38000000, HEAP_N = 0x4000000,
    STACK = 0x2F000000, STACK_N = 0x100000, THUNK = 0x2A000000, TEB = 0x2B000000,
    DLL = 0x10000000, SCEN = 12, LOGMAX = 3000, DIFFMAX = 6000, PAGEMAX = 600, NA = 12, FMAX = 5000,
};
#define DONE (THUNK + 0xF0000)
#define AFTER (THUNK + 0xF0010)
typedef struct { u32 addr, repl; char name[80]; char ret; int pops, known, n; struct { char k; s32 at; } a[16]; int nb; u32* b; int seen0; } Fn;
static Fn fn[FMAX]; static int nfn;
static struct { char name[80]; int pops; } imp[400]; static int nimp;
static u32 slot[800][2]; static int nslot; static u32 crtvar[4000]; static int ncrt;
typedef struct { s32 who; u32 n; u32 a[NA]; u32 target; } Ent;     // who: function, 10000 + import, -1 pointer
enum { RUNNING, OK, ASSERTED, LIMIT, CRASH };
typedef struct { int state; u32 eax, edx, esp; double st; int nlog; Ent log[LOGMAX]; int nd; u32 d[DIFFMAX][2]; u32 at, eip; int npops; int pops[LOGMAX]; } Res;
static Res* res;                 // [0] original, [1] ours, [2] original again with other junk; shared with the children
static u8 *textP, *textC, *dataS[SCEN], *arenaS[SCEN]; static int fdP, fdC, fdD[SCEN], fdA[SCEN];
static u32 dll_n; static u8* cover;             // shared: [function block]
static int side, junk, mode, cur, scen, iter; static u32 seed, bump; static Res* R;
static int transp[64], ntransp;
__attribute__((used, aligned(16))) u8 hstack[1 << 17]; static u8 sigst[1 << 16];

static u32 mix(u32 x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ x >> 16; }
static u32 f2u(float f) { u32 u; memcpy(&u, &f, 4); return u; }
static float u2f(u32 u) { float f; memcpy(&f, &u, 4); return f; }
static u32 pointer(u32 r) { return ARENA + (r % (ARENA_N * 3 / 4) & ~15u); }
static u32 number(u32 r) { return f2u((r & 1) ? (float)((s32)(r >> 8 & 0xfff) - 2048) / 16.0f : (float)(r >> 8 & 0xff) / 256.0f); }
// a word that is useful as a pointer, a small number or a float
static u32 word(u32 x)
{
    u32 r = mix(x), q = mix(r + 77), k = r % 100;
    return k < 40 ? pointer(q) : k < 58 ? q % 12 : k < 72 ? 0 : k < 88 ? number(q) : k < 94 ? (q & 0x03070307) : k < 97 ? q % 2000 : (q >> 23 & 255) > 160 ? q & 0xcfffffff : q;
}
static u32 wild(u32 a) { return word(a * 2654435761u + scen * 7919 + 3); }

// ---- inside a child ----------------------------------------------------------------------------------------------------------
u32 g_eax, g_ecx, g_edx, g_esp, g_eip, g_save, g_fl; double g_st;
static u32 pages[PAGEMAX]; static int npages; static u32 ret_stack[256]; static int rets, ret_fn[256];
static void out(int state) __attribute__((noreturn));
static void text(int clean)
{
    if (mmap((void*)TEXT, TEXT_N, 7, MAP_PRIVATE | MAP_FIXED, clean ? fdC : fdP, 0) == MAP_FAILED) _exit(3);
    if (!clean && side) { u8* p = (u8*)fn[cur].addr; p[0] = 0xe9; *(s32*)(p + 1) = fn[cur].repl - fn[cur].addr - 5; }
}
static int cmp2(const void* a, const void* b) { u32 x = *(u32*)a, y = *(u32*)b; return x < y ? -1 : x > y; }
static void region(u32 at, const u8* was, u32 n)
{
    static uint64_t map[1024]; int fd = open("/proc/self/pagemap", O_RDONLY);       // only pages written to are private ones
    int ok = pread(fd, map, n / 4096 * 8, (off_t)(at / 4096) * 8) == (ssize_t)(n / 4096 * 8); close(fd);
    for (u32 p = 0; p < n; p += 4096)
        if ((!ok || ((map[p / 4096] >> 63) && !(map[p / 4096] >> 61 & 1))) && memcmp((u8*)at + p, was + p, 4096))
            for (u32 i = p; i < p + 4096; i += 4)
                if (*(u32*)(at + i) != *(u32*)(was + i) && R->nd < DIFFMAX) { R->d[R->nd][0] = at + i; R->d[R->nd++][1] = *(u32*)(at + i); }
}
static void out(int state)
{
    R->state = state;
    if (state == OK || state == ASSERTED) {
        region(DATA, dataS[scen], DATA_N); region(ARENA, arenaS[scen], ARENA_N);
        for (int i = 0; i < npages; i++)
            for (u32 a = pages[i]; a < pages[i] + 4096; a += 4)
                if (*(u32*)a != wild(a) && R->nd < DIFFMAX) { R->d[R->nd][0] = a; R->d[R->nd++][1] = *(u32*)a; }
        qsort(R->d, R->nd, 8, cmp2);
    }
    _exit(0);
}
static int onstack(u32 a) { return a >= STACK && a < STACK + STACK_N; }
static Ent* entry(int who) { if (R->nlog >= LOGMAX) out(LIMIT); Ent* e = &R->log[R->nlog++]; memset(e, 0, sizeof *e); e->who = who; return e; }
// what is in a register nobody has set: a result that changes with it is undefined in the original
#define JUNK (junk ? 0xb7a6c5d4 : 0x5a5a5a5a)
static u32 value(char k, u32 r)
{
    switch (k) {
    case 'v': return JUNK;
    case 'p': case 's': return r % 8 ? pointer(mix(r)) : 0;
    case 'b': return r >> 4 & (r & 8 ? 1 : 3);
    case 'h': return r >> 4 & (r & 8 ? 1 : 15);
    default: return r & 8 ? r >> 4 & 1 : (r & 16) ? r >> 5 & 15 : word(r);
    }
}
static u32 alloc(u32 n) { u32 p = HEAP + bump; bump += (n + 31) & ~15u; if (n > HEAP_N || bump > HEAP_N) out(LIMIT); return p; }
#define NATIVE __attribute__((force_align_arg_pointer, unused)) static
NATIVE u32 n_malloc(u32 n) { return alloc(n); }
NATIVE u32 n_calloc(u32 n, u32 m) { u32 p = alloc(n * m); memset((void*)p, 0, n * m); return p; }
NATIVE void n_free(u32 p) { (void)p; }
NATIVE void* n_memcpy(u8* d, const u8* s, u32 n) { for (u32 i = 0; i < n; i++) ((volatile u8*)d)[i] = s[i]; return d; }
NATIVE void* n_memmove(u8* d, const u8* s, u32 n) { if (d <= s) return n_memcpy(d, s, n); while (n--) ((volatile u8*)d)[n] = s[n]; return d; }
NATIVE void* n_memset(u8* d, int c, u32 n) { for (u32 i = 0; i < n; i++) ((volatile u8*)d)[i] = c; return d; }
NATIVE void* n_memchr(const u8* s, int c, u32 n) { for (; n--; s++) if (*s == (u8)c) return (void*)s; return 0; }
NATIVE u32 n_strlen(const char* s) { const char* p = s; while (*(volatile const char*)p) p++; return p - s; }
NATIVE char* n_strchr(const char* s, int c) { for (;; s++) { if (*s == (char)c) return (char*)s; if (!*s) return 0; } }
NATIVE char* n_strrchr(const char* s, int c) { char* r = 0; for (;; s++) { if (*s == (char)c) r = (char*)s; if (!*s) return r; } }
NATIVE int n_strncmp(const u8* a, const u8* b, u32 n) { for (; n--; a++, b++) { if (*a != *b) return *a < *b ? -1 : 1; if (!*a) break; } return 0; }
NATIVE int n_strcmp(const u8* a, const u8* b) { return n_strncmp(a, b, ~0u); }
static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
NATIVE int n_stricmp(const u8* a, const u8* b) { for (;; a++, b++) { int x = low(*a), y = low(*b); if (x != y) return x < y ? -1 : 1; if (!x) return 0; } }
NATIVE char* n_strstr(const char* s, const char* t) { u32 n = n_strlen(t); for (;; s++) { if (!n_strncmp((u8*)s, (u8*)t, n)) return (char*)s; if (!*s) return 0; } }
NATIVE char* n_strncpy(char* d, const char* s, u32 n) { u32 i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }
NATIVE char* n_strcpy(char* d, const char* s) { u32 i = 0; do d[i] = s[i]; while (s[i++]); return d; }
NATIVE char* n_strcat(char* d, const char* s) { n_strcpy(d + n_strlen(d), s); return d; }
NATIVE char* n_strncat(char* d, const char* s, u32 n) { char* e = d + n_strlen(d); while (n-- && *s) *e++ = *s++; *e = 0; return d; }
NATIVE u32 n_strspn(const char* s, const char* t) { u32 n = 0; while (s[n] && n_strchr(t, s[n])) n++; return n; }
NATIVE char* n_strdup(const char* s) { return n_strcpy((char*)alloc(n_strlen(s) + 1), s); }
NATIVE int n_toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
NATIVE int n_atoi(const char* s) { return atoi(s); }
NATIVE double n_atof(const char* s) { return atof(s); }
NATIVE u32 n_strtoul(const char* s, char** e, int b) { return strtoul(s, e, b); }
NATIVE double n_pow(double a, double b) { return pow(a, b); }
NATIVE s32 n_lrint(double a) { return lrint(a); }
NATIVE s32 n_lrintf(float a) { return lrintf(a); }
NATIVE long long n_llrint(double a) { return llrint(a); }
NATIVE long long n_llrintf(float a) { return llrintf(a); }
NATIVE int n_vsprintf(u32 o, u32 o2, char* b, u32 n, const char* f, u32 l, va_list v) { (void)o; (void)o2; (void)l; if (!b) return vsnprintf(0, 0, f, v); return n > 0x7fffffff ? vsprintf(b, f, v) : vsnprintf(b, n, f, v); }
NATIVE int n_vsscanf(u32 o, u32 o2, const char* b, u32 n, const char* f, u32 l, va_list v) { (void)o; (void)o2; (void)l; (void)n; return vsscanf(b, f, v); }
NATIVE int n_zero(void) { return 0; }
NATIVE u32 n_errno(void) { return TEB + 0x100; }
static const char* const silent[] = {"EnterCriticalSection", "LeaveCriticalSection", "InitializeCriticalSection", "DeleteCriticalSection", "GetEnvironmentVariableA", "OutputDebugStringA", "GetLastError", "SetLastError", 0};
static const struct { const char* n; void* f; } native[] = {
    {"malloc", n_malloc}, {"calloc", n_calloc}, {"free", n_free}, {"memcpy", n_memcpy}, {"memmove", n_memmove}, {"memset", n_memset},
    {"memchr", n_memchr}, {"strlen", n_strlen}, {"strchr", n_strchr}, {"strrchr", n_strrchr}, {"strncmp", n_strncmp}, {"strcmp", n_strcmp},
    {"_stricmp", n_stricmp}, {"strstr", n_strstr}, {"strncpy", n_strncpy}, {"strcpy", n_strcpy}, {"strcat", n_strcat}, {"strncat", n_strncat},
    {"strspn", n_strspn}, {"_strdup", n_strdup}, {"toupper", n_toupper}, {"atoi", n_atoi}, {"atof", n_atof}, {"strtoul", n_strtoul},
    {"pow", n_pow}, {"__stdio_common_vsprintf", n_vsprintf}, {"__stdio_common_vsscanf", n_vsscanf}, {"getenv", n_zero}, {"_errno", n_errno}, {"_setjmp3", n_zero}, {"lrint", n_lrint}, {"lrintf", n_lrintf}, {"llrint", n_llrint}, {"llrintf", n_llrintf}, {0, 0}};

static void finish_stub(u32* esp, int pops, char k, u32 v)
{
    g_eip = esp[0]; g_esp = (u32)(esp + 1) + pops; g_eax = v; g_ecx = JUNK + 1; g_edx = JUNK + 2; g_fl = k == 'f' || k == 'd';
    if (g_fl) g_st = u2f(number(mix(v + 5)));
}
// called by every thunk, on our own stack: regs = edi esi ebp esp ebx edx ecx eax, index, return address, arguments
__attribute__((used, force_align_arg_pointer)) void on_call(u32* regs)
{
    u32 id = regs[8]; u32* esp = regs + 9; u32* arg = esp + 1; g_fl = 0;
    if (id >= 10000) {
        const char* n = imp[id - 10000].name; int p = imp[id - 10000].pops; u32 v; u32 r = mix(seed + R->nlog * 31 + 9);
        if (!strcmp(n, "HeapAlloc") || !strcmp(n, "HeapReAlloc")) v = alloc(arg[2 + (n[4] == 'R')]);
        else if (!strcmp(n, "VirtualAlloc") || !strcmp(n, "GlobalAlloc") || !strcmp(n, "LocalAlloc")) v = alloc(arg[1]);
        else if (!strcmp(n, "TlsGetValue")) v = pointer(mix(seed + arg[0]));
        else if (!strcmp(n, "InterlockedIncrement")) v = ++*(u32*)arg[0], p = 4;
        else if (!strcmp(n, "InterlockedDecrement")) v = --*(u32*)arg[0], p = 4;
        else {
            for (int i = 0; silent[i]; i++) if (!strcmp(n, silent[i])) { finish_stub(esp, p > 0 ? p : 0, 'i', 0); return; }
            Ent* e = entry(id); e->n = p > 0 ? p / 4 : 0; if (e->n > NA) e->n = NA;
            for (u32 i = 0; i < e->n; i++) e->a[i] = arg[i];
            v = value('i', r);
        }
        finish_stub(esp, p > 0 ? p : 0, 'i', v);
        return;
    }
    Fn* f = &fn[id];
    if (f->addr == 0x5846F0) { finish_stub(esp, f->pops, 'p', alloc(arg[0])); return; }
    if (f->addr == 0x584960) { finish_stub(esp, f->pops, 'v', 0); return; }
    Ent* e = entry(id); int stk = 0; e->n = f->n;
    for (int i = 0; i < f->n && i < NA; i++) {
        s32 at = f->a[i].at; u32 v = at == -1 ? regs[6] : at == -2 ? regs[5] : arg[at / 4]; char k = f->a[i].k;
        e->a[i] = k == 'b' ? v & 0xff : k == 'h' ? v & 0xffff : v;
        stk |= onstack(e->a[i]);       // not the junk above a byte or word argument
    }
    if (f->addr == 0x59DCF0) out(ASSERTED);
    if (mode || stk || !f->known) {       // the original callee does its work, for both sides
        if (rets == 0) text(1);
        ret_fn[rets] = id; ret_stack[rets++] = esp[0];
        esp[0] = AFTER; g_eip = f->addr; g_esp = (u32)esp; g_eax = regs[7]; g_ecx = regs[6]; g_edx = regs[5];
        return;
    }
    finish_stub(esp, f->pops, f->ret, value(f->ret, mix(seed + R->nlog * 31)));
}
__attribute__((used, force_align_arg_pointer)) void on_after(void)
{
    g_eip = ret_stack[--rets]; g_fl = 0;
    if (fn[ret_fn[rets]].ret == 'v') g_eax = JUNK;
    g_ecx = JUNK + 1; g_edx = fn[ret_fn[rets]].ret == 'q' ? g_edx : JUNK + 2;
    if (rets == 0) text(0);
}
extern char c_call[], c_after[], c_done[];
__asm__(
    ".text\nc_call: pusha\n mov %esp,%eax\n mov $hstack+0x1fff0,%esp\n push %eax\n call on_call\n jmp c_go\n"
    "c_after: mov %eax,g_eax\n mov %edx,g_edx\n mov %esp,g_esp\n mov $hstack+0x1fff0,%esp\n call on_after\n"
    "c_go: cmpl $0,g_fl\n je 1f\n fldl g_st\n1: mov g_eax,%eax\n mov g_ecx,%ecx\n mov g_edx,%edx\n mov g_esp,%esp\n jmp *g_eip\n"
    "c_done: mov %eax,g_eax\n mov %edx,g_edx\n mov %esp,g_esp\n mov g_save,%esp\n popa\n ret\n"
    ".globl enter\nenter: pusha\n mov %esp,g_save\n mov g_ecx,%ecx\n mov g_edx,%edx\n mov g_eip,%eax\n xor %ebx,%ebx\n xor %esi,%esi\n xor %edi,%edi\n xor %ebp,%ebp\n"
    " mov g_esp,%esp\n jmp *%eax\n");
extern void enter(void);

static void on_signal(int s, siginfo_t* si, void* uc)
{
    greg_t* g = ((ucontext_t*)uc)->uc_mcontext.gregs; u32 eip = g[REG_EIP], a = (u32)si->si_addr;
    if (s == SIGVTALRM) out(LIMIT);
    if (s == SIGTRAP && !side) {
        Fn* f = &fn[cur];
        for (int i = 0; i < f->nb; i++) if (f->b[i] == eip - 1) { cover[i] = 1; textP[eip - 1 - TEXT] = textC[eip - 1 - TEXT]; *(u8*)(eip - 1) = textC[eip - 1 - TEXT]; g[REG_EIP]--; return; }
    }
    R->at = a; R->eip = eip;
    if (s == SIGSEGV && si->si_code == SI_KERNEL && *(u16*)eip == 0x310f) { static u32 t; t += 1000; g[REG_EAX] = t; g[REG_EDX] = 0; g[REG_EIP] += 2; return; }   // rdtsc
    if (s == SIGSEGV && si->si_code != SI_KERNEL) {
        if (a == eip) {       // a call through a random pointer
            u32* esp = (u32*)g[REG_ESP]; if (!onstack((u32)esp)) out(CRASH);
            u32 back = esp[0]; u8* b = (u8*)back; int k = R->npops, pops = 0, n = 0;
            if (!((back >= TEXT && back < TEXT + TEXT_N) || (back >= DLL && back < DLL + dll_n))) out(CRASH);
            if (side) {
                if (back >= DLL) pops = b[0] == 0x83 && b[1] == 0xec ? b[2] : b[0] == 0x81 && b[1] == 0xec ? *(s32*)(b + 2) : 0;
                if (rets == 0 && k < LOGMAX) res[0].pops[R->npops++] = pops;
            } else {
                if (rets == 0 && k < LOGMAX) pops = res[0].pops[R->npops++];
                n = pops ? pops / 4 : b[0] == 0x83 && b[1] == 0xc4 ? b[2] / 4 : b[0] == 0x59 ? 1 : 0;
            }
            Ent* e = entry(-1); e->target = a; e->n = n;
            for (int i = 0; i < NA; i++) e->a[i] = esp[1 + i];
            g[REG_EIP] = back; g[REG_ESP] += 4 + pops; g[REG_EAX] = value('i', mix(seed + R->nlog * 31)); g[REG_ECX] = JUNK + 1; g[REG_EDX] = JUNK + 2;
            return;
        }
        if (a >= 0x10000 && a < 0xE0000000u && !(a >= STACK - 0x100000 && a < STACK + STACK_N) && !(a >= 0x60000000 && a < 0x62000000) && !(a >= DLL && a < DLL + dll_n) && !(a >= TEXT && a < DATA + DATA_N) && npages < PAGEMAX) {
            u32 p = a & ~4095u;
            if (mmap((void*)p, 4096, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == (void*)p) {
                pages[npages++] = p; for (u32 i = p; i < p + 4096; i += 4) *(u32*)i = wild(i);
                return;
            }
        }
    }
    out(CRASH);
}
static void child(void)
{
    R = &res[junk ? 2 : side]; prctl(PR_SET_TSC, PR_TSC_SIGSEGV); stack_t ss = {.ss_sp = sigst, .ss_size = sizeof sigst}; sigaltstack(&ss, 0);
    mmap((void*)DATA, DATA_N, 3, MAP_PRIVATE | MAP_FIXED, fdD[scen], 0); mmap((void*)ARENA, ARENA_N, 3, MAP_PRIVATE | MAP_FIXED, fdA[scen], 0);
    text(0);
    Fn* f = &fn[cur]; u32 rs = mix(seed + 1234); u32* sp = (u32*)(STACK + STACK_N - 0x1000);
    g_ecx = JUNK + 3; g_edx = JUNK + 4; g_eax = JUNK; if (junk) for (u32* q = (u32*)(STACK + STACK_N - 0x9000); q < sp; q++) *q = JUNK;
    for (int i = 0; i < 16; i++) sp[i + 1] = 0;
    for (int i = 0; i < f->n; i++) {
        u32 r = mix(rs += 0x9e3779b9), v, w = 0; char k = f->a[i].k;
        switch (k) {
        case 'p': v = r % 24 ? pointer(mix(r)) : 0; break;
        case 's': v = ARENA + ARENA_N - 0x1000 + (r % 32) * 32; break;
        case 'f': v = number(r); break;
        case 'd': { double d = u2f(number(r)); memcpy(&v, &d, 4); memcpy(&w, (u8*)&d + 4, 4); break; }
        case 'b': v = r % 4 ? r >> 8 & 3 : r >> 8 & 0xff; break;
        case 'h': v = r % 4 ? r >> 8 & 7 : r >> 8 & 0xffff; break;
        default: v = r % 8 < 5 ? r >> 8 & 7 : r % 8 == 5 ? word(r) : r % 8 == 6 ? r >> 8 & 0x3ff : -(r >> 8 & 3);
        }
        s32 at = f->a[i].at;
        if (at == -1) g_ecx = v; else if (at == -2) g_edx = v; else { sp[1 + at / 4] = v; if (k == 'd' || k == 'q') sp[2 + at / 4] = w; }
    }
    sp[0] = DONE; g_esp = (u32)sp; g_eip = side ? f->repl : f->addr;
    struct sigaction sa = {.sa_sigaction = on_signal, .sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER}; int sg[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGTRAP, SIGVTALRM};
    for (int i = 0; i < 6; i++) sigaction(sg[i], &sa, 0);
    struct itimerval it = {.it_value = {0, side ? 60000 : 30000}}; setitimer(ITIMER_VIRTUAL, &it, 0);
    u16 cw = 0x27f; __asm__ volatile("fninit; fldcw %0" ::"m"(cw)); __asm__ volatile("mov %w0,%%fs" ::"r"(g_fl)); g_fl = 0;
    enter();
    if (f->ret == 'f' || f->ret == 'd') __asm__ volatile("fstpl %0" : "=m"(R->st));
    R->eax = g_eax; R->edx = g_edx; R->esp = g_esp;
    out(OK);
}
// ---- the parent ----------------------------------------------------------------------------------------------------------------
static int fs_sel;
static void once(int which)
{
    int s = which & 1; junk = which == 2; side = s; Res* r = &res[which]; r->state = RUNNING; r->nlog = r->nd = 0; r->npops = 0; r->st = 0; r->at = r->eip = 0;
    pid_t p = fork(); if (!p) { prctl(PR_SET_DUMPABLE, 0); g_fl = fs_sel; child(); }   // a crash is a result here: no crash report from the system
    int st; waitpid(p, &st, 0); if (r->state == RUNNING) { r->state = CRASH; r->eip = st; }
}
static struct { u32 o, r; } rmap[FMAX]; static int nrmap;
static int cmpr(const void* a, const void* b) { u32 x = ((u32*)a)[1], y = ((u32*)b)[1]; return x < y ? -1 : x > y; }
static u32 original_of(u32 v) { int a = 0, b = nrmap - 1; while (a <= b) { int m = (a + b) / 2; if (rmap[m].r == v) return rmap[m].o; if (rmap[m].r < v) a = m + 1; else b = m - 1; } return 0; }
static int indll(u32 v) { return v >= DLL && v < DLL + dll_n; }
static int near(double a, double b) { return a == b || (isfinite(a) && isfinite(b) && fabs(a - b) <= 2e-5 * (fabs(a) + fabs(b)) + 1e-6); }
static int huge_(u32 v) { return (v >> 23 & 255) >= 230; }      // infinite, no number, or on the way there
static int isf(u32 v) { u32 e = v >> 23 & 255; return v << 1 == 0 || (e > 90 && e < 170); }
// 0 the same, 1 the same but for rounding, 2 different
static int differ(u32 o, u32 m, char k)
{
    if (o == m || (onstack(o) && onstack(m))) return 0;
    if (indll(m)) {
        if (original_of(m)) return original_of(m) == o ? 0 : 2;
        if (o >= DATA && o < DATA + DATA_N) { const char *x = (char*)dataS[0] + (o - DATA), *y = (char*)m; return !strncmp(x, y, 400) ? 0 : (*x && *y && *x == *y) ? 1 : 2; }
        return 2;
    }
    if (k == 'f' || (k == 0 && isf(o) && isf(m))) { if (isnan(u2f(o)) && isnan(u2f(m))) return 0; return near(u2f(o), u2f(m)) ? 1 : 2; }
    return 2;
}
// ours m differs from the original's o only in bytes that are junk there (o2: the same place in the second run)
static int undefined(u32 o, u32 o2, u32 m) { for (int i = 0; i < 32; i += 8) if (((o ^ m) >> i & 255) && !((o ^ o2) >> i & 255)) return 0; return 1; }
static int narrow(u32 o, u32 m) { return (m <= 0xffff && (u16)o == m) || (m <= 0xff && (u8)o == m) || ((s32)m == (int16_t)m && (u16)o == (u16)m); }
static u32 mem2(u32 x, u32 other) { Res* q = &res[2]; int a = 0, b = q->nd - 1; while (a <= b) { int m = (a + b) / 2; if (q->d[m][0] == x) return q->d[m][1]; if (q->d[m][0] < x) a = m + 1; else b = m - 1; } return other; }
static int use2;
static char why[600]; static int whyk; static int w_a, w_b;
static const char* who(int w) { static char b[4][90]; static int i; char* p = b[i++ & 3]; if (w == -1) return "pointer"; snprintf(p, 90, "%s", w >= 10000 ? imp[w - 10000].name : fn[w].name); return p; }
#define FAIL(kd, ...) do { snprintf(why, sizeof why, __VA_ARGS__); whyk = kd; return 2; } while (0)
static int compare(void)
{
    Res *o = &res[0], *m = &res[1]; Fn* f = &fn[cur]; int soft = 0, c; w_a = w_b = -2;
    static const char* sn[] = {"?", "returned", "asserted", "did not end", "crashed"};
    int n = o->nlog < m->nlog ? o->nlog : m->nlog;
    for (int i = 0; i < n; i++) {
        Ent *a = &o->log[i], *b = &m->log[i];
        if (a->who != b->who) { w_a = a->who; w_b = b->who; FAIL('c', "call %d: %s %x, ours %s %x", i, who(a->who), a->target, who(b->who), b->target); }
        if (a->who == -1 && differ(a->target, b->target, 'p')) FAIL('p', "call %d: pointer %x, ours %x", i, a->target, b->target);
        for (u32 k = 0; k < a->n && k < NA; k++) {
            char kd = a->who >= 0 && a->who < 10000 ? fn[a->who].a[k].k : 'i';
            c = differ(a->a[k], b->a[k], kd == 'f' ? 'f' : kd == 'i' || kd == 'p' || kd == 's' ? 0 : 'i');
            if (c == 2 && (narrow(a->a[k], b->a[k]) || onstack(a->a[k]) != onstack(b->a[k]))) c = 1;   // our prototype is narrower; a static buffer for a local one
            if (c == 2 && use2 && i < res[2].nlog && res[2].log[i].who == a->who && undefined(a->a[k], res[2].log[i].a[k], b->a[k])) c = 1;
            if (c == 2 && kd == 'f' && (huge_(a->a[k]) || huge_(b->a[k]))) return 3;
            if (c == 2) FAIL(a->who == -1 ? 'i' : 'a', "call %d %s argument %u: %x, ours %x", i, who(a->who), k + 1, a->a[k], b->a[k]);
            soft |= c;
        }
    }
    if (o->nlog != m->nlog) { int mo = o->nlog > m->nlog; w_a = mo ? o->log[n].who : -2; w_b = mo ? -2 : m->log[n].who; FAIL('c', "call %d: %s, ours %s", n, mo ? who(w_a) : "no more", mo ? "no more" : who(w_b)); }
    if (o->state != m->state) FAIL('s', "original %s, ours %s (address %x at %x)", sn[o->state], sn[m->state], m->at, m->eip);
    if (o->state == OK) {
        if (o->esp != m->esp) FAIL('e', "pops %d bytes, ours %d", o->esp - (STACK + STACK_N - 0x1000) - 4, m->esp - (STACK + STACK_N - 0x1000) - 4);
        if (f->ret == 'f' || f->ret == 'd') { if (memcmp(&o->st, &m->st, 8) && !(isnan(o->st) && isnan(m->st))) { if (!isfinite(o->st) || !isfinite(m->st)) return 3; if (!near(o->st, m->st)) FAIL('r', "returns %g, ours %g", o->st, m->st); soft = 1; } }
        else if (f->ret != 'v') { u32 k = f->ret == 'b' ? 0xff : f->ret == 'h' ? 0xffff : ~0u; if (differ(o->eax & k, m->eax & k, 'i')) { soft = 1; if (!(m->eax < 2 && (u8)o->eax == m->eax) && !(use2 && res[2].state == OK && undefined(o->eax & k, res[2].eax & k, m->eax & k))) FAIL('r', "returns %x, ours %x", o->eax & k, m->eax & k); } }
    }
    for (int i = 0, j = 0; i < o->nd || j < m->nd;) {
        u32 a = i < o->nd ? o->d[i][0] : ~0u, b = j < m->nd ? m->d[j][0] : ~0u, x = a < b ? a : b, w;
        if (x >= DATA && x < DATA + DATA_N) w = *(u32*)(dataS[scen] + x - DATA); else if (x >= ARENA && x < ARENA + ARENA_N) w = *(u32*)(arenaS[scen] + x - ARENA); else w = wild(x);
        u32 vo = a == x ? o->d[i++][1] : w, vm = b == x ? m->d[j++][1] : w;
        c = differ(vo, vm, 0);
        if (c == 2) {       // the low half of a double whose high half agrees
            u32 ho = 1, hm = 2; if (i < o->nd && o->d[i][0] == x + 4) ho = o->d[i][1]; if (j < m->nd && m->d[j][0] == x + 4) hm = m->d[j][1];
            if (!(x & 4) && ho - hm + 1 <= 2 && (ho >> 20 & 0x7ff) > 900 && (ho >> 20 & 0x7ff) < 1200) c = 1;
        }
        if (c == 2 && use2 && undefined(vo, mem2(x, w), vm)) c = 1;
        if (c == 2 && (huge_(vo) || huge_(vm)) && vo != ~0u && vm != ~0u) return 3;
        if (c == 2) FAIL('m', "%x = %x, ours %x (was %x)", x, vo, vm, w);
        soft |= c;
    }
    return soft;
}
static u8 dll_entry[FMAX][5];
static void patch_dll(int i, int on)
{
    u8* p = (u8*)fn[i].repl; if (!p) return;
    if (on) { p[0] = 0xe9; *(s32*)(p + 1) = THUNK + i * 10 - (fn[i].repl + 5); } else memcpy(p, dll_entry[i], 5);
}
static void patch_exe(int i, int on)
{
    u8* p = textP + fn[i].addr - TEXT;
    if (on) { p[0] = 0xe9; *(s32*)(p + 1) = THUNK + i * 10 - (fn[i].addr + 5); } else memcpy(p, textC + fn[i].addr - TEXT, 5);
}
static int iterations = 40, verbose;
static void test(int id, FILE* o)
{
    Fn* f = &fn[cur = id]; int ran = 0, same = 0, soft = 0, bad = 0, crash = 0, limit = 0; char first[640] = ""; int fk = 0;
    ntransp = 0; memset(cover, 0, 4096); patch_exe(id, 0); patch_dll(id, 0);
    for (int i = 0; i < f->nb; i++) textP[f->b[i] - TEXT] = 0xcc;
    for (iter = 0; iter < iterations; iter++) {
        seed = mix(iter * 1000003 + f->addr); mode = iter & 1; scen = (iter / 2) % SCEN; int r;
        for (int round = 0;; round++) {
            once(1); once(0);
            if (res[0].state == LIMIT) { limit++; r = -1; break; }
            if (res[0].state == CRASH) { crash++; r = -1; break; }
            use2 = 0; r = compare(); if (r == 2) { once(2); use2 = res[2].state == res[0].state; r = compare(); }
            if (r == 3) { r = -1; crash++; break; }
            if (r < 2 || whyk != 'c' || round == 6) break;
            // one side has the callee inside itself: let it run as part of the function on both
            int t = -1, both[2] = {w_a, w_b};
            for (int q = 0; q < 2 && t < 0; q++) if (both[q] >= 0 && both[q] < 10000 && both[q] != id) {
                int x = 0, y = 0; for (int i = 0; i < res[0].nlog; i++) x += res[0].log[i].who == both[q]; for (int i = 0; i < res[1].nlog; i++) y += res[1].log[i].who == both[q];
                if (x != y && (!x || !y)) t = both[q];
            }
            if (t < 0 || ntransp == 64) break;
            transp[ntransp++] = t; patch_exe(t, 0); patch_dll(t, 0);
        }
        if (r == 2) {       // every run starts from the same memory, so a real difference is there again
            once(1); once(0);
            if (res[0].state == LIMIT) { limit++; r = -1; }
            else if (res[0].state == CRASH) { crash++; r = -1; }
            else { use2 = 0; r = compare(); if (r == 2) { once(2); use2 = res[2].state == res[0].state; r = compare(); } if (r == 3) { r = -1; crash++; } }
        }
        if (r < 0) continue;
        ran++; same += r == 0; soft += r == 1; bad += r == 2;
        if (r == 2) { if (!first[0]) { snprintf(first, sizeof first, "#%d %s", iter, why); fk = whyk; } if (verbose) printf("%s #%d %s\n", f->name, iter, why); }
    }
    int cov = 0; for (int i = 0; i < f->nb; i++) { cov += cover[i]; textP[f->b[i] - TEXT] = textC[f->b[i] - TEXT]; if (verbose && !cover[i]) printf("  not reached %x\n", f->b[i]); }
    for (int i = 0; i < ntransp; i++) { patch_exe(transp[i], 1); patch_dll(transp[i], 1); }
    patch_exe(id, 1); patch_dll(id, 1);
    fprintf(o, "%08x\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%c\t%s\n", f->addr, f->name, ran, same, soft, bad, crash, limit, cov, f->nb, fk ? fk : '-', first); fflush(o);
}
static void* shared(u32 n, int* fd) { int d = memfd_create("t", 0); if (ftruncate(d, n)) exit(1); void* p = mmap(0, n, 3, MAP_SHARED, d, 0); if (p == MAP_FAILED) { perror("shared"); exit(1); } if (fd) *fd = d; return p; }
static void* fixed(u32 a, u32 n) { void* p = mmap((void*)a, n, 7, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE | MAP_NORESERVE, -1, 0); if (p != (void*)a) { fprintf(stderr, "no room at %x\n", a); exit(1); } return p; }
static u8* slurp(const char* p, u32* n) { FILE* f = fopen(p, "rb"); if (!f) { perror(p); exit(1); } fseek(f, 0, 2); *n = ftell(f); rewind(f); u8* b = malloc(*n + 1); if (fread(b, 1, *n, f) != *n) exit(1); b[*n] = 0; return b; }
static void load(const char* path, void (*put)(u32 va, u32 vn, const u8* p, u32 n))
{
    u32 n; u8* b = slurp(path, &n); u8* h = b + *(u32*)(b + 0x3c); int ns = *(u16*)(h + 6); u32 base = *(u32*)(h + 0x34); u8* s = h + 24 + *(u16*)(h + 20);
    for (; ns--; s += 40) put(base + *(u32*)(s + 12), *(u32*)(s + 8), b + *(u32*)(s + 20), *(u32*)(s + 16));
    free(b);
}
static void put_exe(u32 va, u32 vn, const u8* p, u32 n)
{
    for (u32 i = 0; i < n; i++) { u32 a = va + i; if (a >= TEXT && a < TEXT + TEXT_N) textC[a - TEXT] = p[i]; else if (a >= DATA && a < DATA_END) dataS[0][a - DATA] = p[i]; }
    (void)vn;
}
static void put_dll(u32 va, u32 vn, const u8* p, u32 n)
{
    if (vn == 0 || va >= DLL + 0x400000) return;
    static u32 end; if (va + vn > DLL + dll_n) return;
    memcpy((void*)va, p, n < vn ? n : vn); (void)end;
}
static u32 thunk(u32 id) { u8* p = (u8*)THUNK + (id < 10000 ? id : FMAX + id - 10000) * 10; p[0] = 0x68; *(u32*)(p + 1) = id; p[5] = 0xe9; *(s32*)(p + 6) = (u32)c_call - (u32)(p + 10); return (u32)p; }
int main(int c, char** v)
{
    // The same addresses on every run, or the results change from run to run.
    if (!(personality(~0u) & ADDR_NO_RANDOMIZE)) { personality(personality(~0u) | ADDR_NO_RANDOMIZE); execv("/proc/self/exe", v); }
    int jobs = 1, nsel = 0; u32 sel[2000];
    for (int i = 5; i < c; i++) if (!strcmp(v[i], "-j")) jobs = atoi(v[++i]); else if (!strcmp(v[i], "-n")) iterations = atoi(v[++i]); else if (!strcmp(v[i], "-v")) verbose = 1; else if (nsel < 2000) sel[nsel++] = strtoul(v[i], 0, 16);
    static char line[1 << 17]; FILE* t = fopen(v[1], "r"); if (!t) { perror(v[1]); return 1; }
    while (fgets(line, sizeof line, t)) {
        char ret, args[300];
        if (line[0] == 'F') {
            Fn* f = &fn[nfn++]; sscanf(line, "F %x %x %79s %c %d %d %299s", &f->addr, &f->repl, f->name, &ret, &f->pops, &f->known, args); f->ret = ret;
            if (args[0] != '-') for (char* p = strtok(args, ","); p && f->n < 16; p = strtok(0, ",")) { f->a[f->n].k = p[0]; f->a[f->n++].at = p[1] == 'c' ? -1 : p[1] == 'd' ? -2 : atoi(p + 1); }
            if (f->repl) { rmap[nrmap].o = f->addr; rmap[nrmap++].r = f->repl; }
        } else if (line[0] == 'B') {
            Fn* f = &fn[nfn - 1]; f->b = malloc(4 * 4096); for (char* p = strtok(line + 2, " \n"); p && f->nb < 4096; p = strtok(0, " \n")) f->b[f->nb++] = strtoul(p, 0, 16);
        } else if (line[0] == 'C') { if (ncrt < 4000) crtvar[ncrt++] = strtoul(line + 2, 0, 16); }
        else if (line[0] == 'I') { sscanf(line, "I %79s %d", imp[nimp].name, &imp[nimp].pops); nimp++; }
        else if (line[0] == 'S') { sscanf(line, "S %x %u", &slot[nslot][0], &slot[nslot][1]); nslot++; }
    }
    qsort(rmap, nrmap, 8, cmpr);
    textP = shared(TEXT_N, &fdP); textC = shared(TEXT_N, &fdC);
    for (int i = 0; i < SCEN; i++) { dataS[i] = shared(DATA_N, &fdD[i]); arenaS[i] = shared(ARENA_N, &fdA[i]); }
    fixed(TEXT, TEXT_N); fixed(DATA, DATA_N); fixed(ARENA, ARENA_N); fixed(STACK, STACK_N); fixed(THUNK, 0x100000); fixed(TEB, 0x1000);
    mprotect((void*)STACK, STACK_N, 3); mprotect((void*)TEB, 0x1000, 3);
    { u32 n; u8* b = slurp(v[3], &n); u8* h = b + *(u32*)(b + 0x3c); int ns = *(u16*)(h + 6); u8* s = h + 24 + *(u16*)(h + 20); for (; ns--; s += 40) if (s[0] == '.' && s[1] != '/' && !(*(u32*)(s + 36) & 0x02000000)) dll_n = *(u32*)(s + 12) + *(u32*)(s + 8); if (dll_n > 0x800000) return 1; free(b); }
    dll_n = (dll_n + 4095) & ~4095u; fixed(DLL, dll_n);
    load(v[2], put_exe); load(v[3], put_dll);
    for (int i = 0; i < nslot; i++) {
        u32 a = slot[i][0], w = thunk(10000 + slot[i][1]);
        for (int k = 0; native[k].n; k++) if (!strcmp(native[k].n, imp[slot[i][1]].name)) w = (u32)native[k].f;
        if (a >= DLL) *(u32*)a = w; else *(u32*)(dataS[0] + a - DATA) = w;
    }
    for (int s = 0; s < SCEN; s++) {
        if (s) memcpy(dataS[s], dataS[0], DATA_N);
        scen = s;
        if (s % 4) for (u32 a = (BSS + 0xfff) & ~0xfff; a < 0x7E0000; a += 4) *(u32*)(dataS[s] + a - DATA) = word(a * 31 + s * 1000003);
        for (int i = 0; i < ncrt; i++) for (u32 a = crtvar[i]; a < crtvar[i] + 16; a += 4) *(u32*)(dataS[s] + a - DATA) = *(u32*)(dataS[0] + a - DATA);
        for (u32 a = 0; a < ARENA_N; a += 4) *(u32*)(arenaS[s] + a) = word(a * 17 + s * 7000003 + 1);
        for (int i = 0; i < 0x1000; i += 32) { u8* p = arenaS[s] + ARENA_N - 0x1000 + i; int n = mix(i + s) % 14; for (int k = 0; k < 32; k++) p[k] = k < n ? "abcdeXYZ_019. \\-"[mix(i * 33 + k + s) & 15] : 0; }
    }
    memcpy(textP, textC, TEXT_N);
    for (int i = 0; i < nfn; i++) { thunk(i); if (fn[i].repl) memcpy(dll_entry[i], (void*)fn[i].repl, 5); }
    for (int i = 0; i < nfn; i++) { patch_exe(i, 1); patch_dll(i, 1); }
    { u8* p = (u8*)DONE; p[0] = 0xe9; *(s32*)(p + 1) = (u32)c_done - (u32)(p + 5); p = (u8*)AFTER; p[0] = 0xe9; *(s32*)(p + 1) = (u32)c_after - (u32)(p + 5); }
    *(u32*)TEB = 0xffffffff; *(u32*)(TEB + 0x18) = TEB;
    struct user_desc d = {.entry_number = -1, .base_addr = TEB, .limit = 0xfff, .seg_32bit = 1, .useable = 1}; if (syscall(SYS_set_thread_area, &d)) { perror("set_thread_area"); return 1; }
    fs_sel = d.entry_number * 8 + 3;
    // each worker has its own patched code, because it opens the function under test
    int* next = shared(4096, 0); u8* clean = malloc(TEXT_N); memcpy(clean, textP, TEXT_N);
    for (int j = 0; j < jobs; j++) if (!fork()) {
        textP = shared(TEXT_N, &fdP); memcpy(textP, clean, TEXT_N); res = shared(3 * sizeof(Res), 0); cover = shared(4096, 0);
        char p[600]; snprintf(p, sizeof p, "%s.%d", v[4], j); FILE* o = fopen(p, "w");
        for (;;) {
            int i = __atomic_fetch_add(next, 1, __ATOMIC_SEQ_CST); if (i >= (nsel ? nsel : nfn)) break;
            if (nsel) { u32 a = sel[i]; for (i = 0; i < nfn && fn[i].addr != a; i++); if (i == nfn) continue; }
            if (fn[i].repl && fn[i].known) test(i, o);
        }
        fclose(o); exit(0);
    }
    while (wait(0) > 0);
    return 0;
}
