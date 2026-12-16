// Differential test of the library replacements of the RE_STANDALONE build (src/re/libs_crt.h, third_party/patches) and of
// gif_lzw.c against the library code in the original EXE: x87 math (all 80 bits of st(0), several control words), qsort
// and bsearch (order of equal elements, sequence of compare calls), gz files through the FILIO service (read, seek, write),
// JPEG files (every scan line) and GIF files (every pixel).
// Run: tools/insane/diff/run_libs.sh DIR   (DIR holds *.jpg, *.gif, *.gz and *.raw test files)
#include "h.h"
#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
typedef uint64_t u64;
#define KEEP __attribute__((used))
#include "re/libs_crt.h"
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/image/gif_lzw.c"
__asm__(".globl re_image\n.set re_image, 0x5BF000");   // the patched zlib finds its file functions in the original data
#include "zlib.h"
#define JPEG_HEADER_ONLY
#include "jpeglib.h"
#include "insane.h"

static int bad;
#define CHECK(c, ...) do { if (!(c)) { if (bad++ < 20) { printf("BAD " __VA_ARGS__); puts(""); } } } while (0)

// ---- EXE CRT calls that need a live CRT
static void* __cdecl s_malloc(u32 n) { return malloc(n); }
static void* __cdecl s_calloc(u32 n, u32 m) { return calloc(n, m); }
static void __cdecl s_free(void* p) { free(p); }
static int* __cdecl s_errno(void) { return &errno; }

// ---- memory files: FILIO table (cdecl), also handed to the header fprintf and rewind
typedef struct MF { u8* p; int n, pos, cap; } MF;
static MF wr[1], rdf;
static u8* fdata; static int fsize;
static void* f_open(const char* n, const char* m) { (void)n; MF* f = malloc(sizeof *f); memset(f, 0, sizeof *f); if (*m == 'r') { f->p = fdata; f->n = fsize; } else { f->cap = 1 << 22; f->p = malloc(f->cap); } return f; }
static void f_close(void* h) { wr[0] = *(MF*)h; free(h); errno = 0; }
static int f_read(void* h, void* b, int n) { MF* f = h; if (n > f->n - f->pos) n = f->n - f->pos; memcpy(b, f->p + f->pos, n); f->pos += n; return n; }
static u32 msgHash;   // text the libraries print to stderr (0x641e70 in the EXE)
static int f_write(void* h, const void* b, int n) { MF* f = h; if (h == stderr || h == (void*)0x641e70) { for (int i = 0; i < n; i++) msgHash = msgHash * 33 ^ ((const u8*)b)[i]; return n; } memcpy(f->p + f->pos, b, n); f->pos += n; if (f->pos > f->n) f->n = f->pos; return n; }
static int f_tell(void* h) { return ((MF*)h)->pos; }
static int f_seek(void* h, int o, int w) { MF* f = h; f->pos = (w == 0 ? 0 : w == 1 ? f->pos : f->n) + o; return 0; }
static void f_flush(void* h) { (void)h; }
static void* filio[8] = {f_open, f_close, f_read, f_write, f_tell, f_seek, f_flush};
int mf_fprintf(void* h, const char* fmt, ...) { char b[512]; va_list a; va_start(a, fmt); int n = vsnprintf(b, sizeof b, fmt, a); va_end(a); return f_write(h, b, n); }
int mf_put(void* h, const void* b, int n) { return f_write(h, b, n); }
void mf_rewind(void* h) { ((MF*)h)->pos = 0; }
static void* m_alloc(u32 n, const char* f, int l) { (void)f; (void)l; return calloc(1, n); }
static void m_free(void* p, const char* f, int l) { (void)f; (void)l; free(p); }
static void* memsvc[3] = {m_alloc, m_free, 0};

// ---- math
typedef struct X80 { u64 m; u16 e; } __attribute__((packed)) X80;
static X80 st0(void) { X80 x; __asm__ volatile("fstpt %0" : "=m"(x)); return x; }
// the arguments go through a pointer in ebx: a stack operand would move with esp
static X80 callx(void* fn, const double* a, int n, u16 cw)
{
    setcw(cw);
    static X80 r;
    __asm__ volatile("pushl %%esi\n\tmovl %%esp,%%esi\n\tsubl $16,%%esp\n\tfldl (%%ebx)\n\tfstpl (%%esp)\n\tfldl 8(%%ebx)\n\tfstpl 8(%%esp)\n\tcall *%%eax\n\tmovl %%esi,%%esp\n\tpopl %%esi\n\tfstpt %0"
                     : "=m"(r), "+a"(fn) : "b"(a) : "ecx", "edx", "memory", "cc");
    (void)n;
    return r;
}
#define CALL1(fn, x) callx(fn, (double[2]){x, 0}, 1, cw)
#define CALL2(fn, x, y) callx(fn, (double[2]){x, y}, 2, cw)
static int isnanx(X80 a) { return (a.e & 0x7fff) == 0x7fff && a.m << 1; }
static int same(X80 a, X80 b) { return (isnanx(a) && isnanx(b)) || (a.m == b.m && a.e == b.e); }
extern char re_CIacos_[] __asm__("re_CIacos");
static X80 acosx(void* fn, const X80* x, u16 cw) { setcw(cw); X80 r; __asm__ volatile("fldt %1\n\tcall *%2\n\tfstpt %0" : "=m"(r) : "m"(*x), "r"(fn) : "eax","ecx","edx","memory"); return r; }
static double rdbl(int k) {
    static const double s[] = {0, -0.0, 1, -1, 0.5, -0.5, 1e-310, 1e-40, 3.141592653589793, 1e18, 1e19, -4e22, 1e300, INFINITY, -INFINITY, NAN, 2.5, -2.5, 123456.75};
    if (k < (int)(sizeof s / sizeof *s)) return s[k];
    double d = ((rnd() % 0x1000000) + (rnd() % 0x1000000) / 16777216.0) / 16777216.0;
    switch (k % 4) { case 0: return (d * 2 - 1); case 1: return (d * 2 - 1) * 1000; case 2: return (float)((d * 2 - 1) * 7); default: return (d * 2 - 1) * pow(2, (int)(rnd() % 80) - 40); }
}
static void t_math(void) {
    static void* const f1[][2] = {{(void*)0x59e094, re_cos}, {(void*)0x59e334, re_sin}, {(void*)0x59e274, re_sqrt}, {(void*)0x59e160, re_fabs}, {(void*)0x59e600, re_ceil}};
    static const char* const nm[] = {"cos", "sin", "sqrt", "fabs", "ceil"};
    static const u16 cws[] = {0x27f, 0x37f, 0x07f};
    int n = 0;
    for (int c = 0; c < 3; c++) for (int k = 0; k < 60000; k++) {
        u16 cw = cws[c]; volatile double x = rdbl(k), y = rdbl(rnd() % 19 ? 19 + rnd() % 1000 : rnd() % 19);
        for (int i = 0; i < 5; i++) { X80 a = CALL1(f1[i][0], x), b = CALL1(f1[i][1], x); n++; setcw(0x37f); CHECK(same(a, b), "%s(%.17g) cw %x: %04x%016llx %04x%016llx", nm[i], x, cw, a.e, a.m, b.e, b.m); }
        { void *fo = (void*)0x59e3d0, *fn = re_fmod; X80 a = CALL2(fo, x, y), b = CALL2(fn, x, y); n++; setcw(0x37f); CHECK(same(a, b), "fmod(%.17g, %.17g) cw %x: %04x%016llx %04x%016llx", x, y, cw, a.e, a.m, b.e, b.m); }
        X80 lx; setcw(0x37f); volatile long double l = (long double)x + (k & 1 ? (long double)x * 1e-19L : 0); memcpy(&lx, (void*)&l, 10);
        X80 a = acosx((void*)0x5a3e10, &lx, cw), b = acosx(re_CIacos_, &lx, cw); n++; setcw(0x37f); CHECK(same(a, b), "acos(%.20Lg) cw %x: %04x%016llx %04x%016llx", l, cw, a.e, a.m, b.e, b.m);
    }
    setcw(0x37f); printf("math: %d calls\n", n);
}
// ---- qsort, bsearch
static u64 ch; static int cmpw;
static int __cdecl cmpk(const void* a, const void* b) { ch = (ch ^ ((const u8*)a)[0] ^ ((u64)((const u8*)b)[0] << 9)) * 0x100000001b3ull; return (int)((const u8*)a)[0] - (int)((const u8*)b)[0]; }
static void t_sort(void) {
    void(__cdecl* q)(void*, u32, u32, void*) = (void*)0x59f350; void*(__cdecl* bs)(const void*, const void*, u32, u32, void*) = (void*)0x5a16d0;
    static u8 a[8000], b[8000];
    for (int t = 0; t < 20000; t++) {
        u32 n = rnd() % (t % 10 ? 40 : 600), w = 1 + rnd() % 12, r = 1 + rnd() % 255;
        for (u32 i = 0; i < n * w; i++) a[i] = rnd(); for (u32 i = 0; i < n; i++) a[i * w] = t % 7 ? rnd() % r : i / 3;
        memcpy(b, a, n * w); ch = 1; q(a, n, w, cmpk); u64 h = ch; ch = 1; re_qsort(b, n, w, cmpk);
        CHECK(h == ch && !memcmp(a, b, n * w), "qsort n %u w %u", n, w);
        u8 key = rnd() % (r + 2); ch = 1; void* x = n ? bs(&key, a, n, w, cmpk) : 0; h = ch; ch = 1; void* y = n ? re_bsearch(&key, a, n, w, cmpk) : 0;
        CHECK(h == ch && x == y, "bsearch n %u w %u", n, w);
    }
    puts("sort: 20000 arrays");
}
// ---- gz
#define G(a, r, p) ((r(__cdecl*) p)(a))
static u32 hash(const void* p, int n) { u32 h = 1; for (int i = 0; i < n; i++) h = h * 0x1000193 ^ ((const u8*)p)[i]; return h; }
static void t_gzr(const char* name) {
    static u8 b[2][70000]; u32 seed = rs;
    void* o = G(0x5211e4, void*, (const char*, const char*))(name, "rb"); gzFile n = gzopen(name, "rb");
    CHECK(!o == !n, "gzopen %s", name); if (!o || !n) return;
    long tot = 0;
    for (int i = 0; i < 400; i++) {
        if (rnd() % 8 == 0) { long p = rnd() % (tot + 5000); int a = G(0x522148, long, (void*, long, int))(o, p, 0), c = gzseek(n, p, 0); CHECK(a == c, "gzseek %s %ld: %d %d", name, p, a, c); }
        int l = rnd() % 6 ? (int)(rnd() % 3000) : (int)(rnd() % 66000); memset(b, 7, sizeof b);
        int x = G(0x521a4b, int, (void*, void*, u32))(o, b[0], l), y = gzread(n, b[1], l);
        CHECK(x == y && !memcmp(b[0], b[1], sizeof b[0]), "gzread %s seed %u call %d: %d %d", name, seed, i, x, y); if (x > 0) tot += x;
    }
    int x = G(0x5224a2, int, (void*))(o), y = gzclose(n); CHECK(x == y, "gzclose %s: %d %d", name, x, y);
}
static int t_gzw(const char* mode) {
    MF out[2]; u32 seed = rs; int rc[2][3] = {{0}};
    for (int k = 0; k < 2; k++) { rs = seed; fdata = fdata; int pos = 0;
        void* f = k ? (void*)gzopen("x", mode) : G(0x5211e4, void*, (const char*, const char*))("x", mode); if (!f) { CHECK(0, "gzopen w %s %d", mode, k); return 0; }
        while (pos < fsize) { int l = 1 + rnd() % 9000; if (l > fsize - pos) l = fsize - pos; int r = k ? gzwrite(f, fdata + pos, l) : G(0x521e08, int, (void*, const void*, u32))(f, fdata + pos, l); rc[k][0] = rc[k][0] * 31 + r; pos += l; if (rnd() % 30 == 0) rc[k][1] += k ? gzflush(f, 2) : G(0x521fb7, int, (void*, int))(f, 2); if (rnd() % 30 == 0) rc[k][1] += k ? gzseek(f, 37, 1) : G(0x522148, long, (void*, long, int))(f, 37, 1); }
        rc[k][1] += k ? gzflush(f, 4) : G(0x521fb7, int, (void*, int))(f, 4); rc[k][2] = k ? gzclose(f) : G(0x5224a2, int, (void*))(f); out[k] = wr[0]; }
    CHECK(out[0].n == out[1].n && !memcmp(out[0].p, out[1].p, out[0].n) && !memcmp(rc[0], rc[1], sizeof rc[0]), "gzwrite mode %s seed %u: %d %d bytes rc %d %d / %d %d", mode, seed, out[0].n, out[1].n, rc[0][1], rc[1][1], rc[0][2], rc[1][2]);
    int n = out[0].n; free(out[0].p); free(out[1].p); return n;
}
// ---- jpeg
extern void jpeg_SetFileService(const void*); extern void jpeg_SetMemoryService(const void*);
static u32 jhash[2]; static int jrows[2];
static void jpg(int k, struct jpeg_decompress_struct* c, struct jpeg_error_mgr* e) {
    MF f = {fdata, fsize, 0, 0}; memset(c, 0, sizeof *c); msgHash = 1;
    if (!k) { G(0x53dda0, void, (void*))(memsvc); G(0x53d900, void, (void*))(filio); c->err = G(0x53daf0, void*, (void*))(e); G(0x53d0f0, void, (void*, int, u32))(c, 62, 0x1d0); G(0x53d90d, void, (void*, void*))(c, &f); G(0x53d28c, int, (void*, int))(c, 1); }
    else { jpeg_SetMemoryService(memsvc); jpeg_SetFileService(filio); c->err = jpeg_std_error(e); jpeg_CreateDecompress(c, 62, sizeof *c); jpeg_stdio_src(c, (FILE*)&f); jpeg_read_header(c, 1); }
    if (!k) G(0x53de80, int, (void*))(c); else jpeg_start_decompress(c);
    int w = c->output_width * c->output_components; u8* row = malloc(w); jhash[k] = w; jrows[k] = 0;
    while (c->output_scanline < c->output_height) { if (!k) G(0x53e10f, u32, (void*, u8**, u32))(c, &row, 1); else jpeg_read_scanlines(c, &row, 1); jhash[k] = jhash[k] * 33 ^ hash(row, w); jrows[k]++; }
    jhash[k] = jhash[k] * 33 ^ (u32)e->num_warnings ^ msgHash;
    if (!k) { G(0x53d7e9, int, (void*))(c); G(0x53d26a, void, (void*))(c); } else { jpeg_finish_decompress(c); jpeg_destroy_decompress(c); }
    free(row);
}
static void t_jpg(const char* name) { _Static_assert(sizeof(struct jpeg_decompress_struct) == 0x1d0, "size"); struct jpeg_decompress_struct c; struct jpeg_error_mgr e; jpg(0, &c, &e); jpg(1, &c, &e); CHECK(jhash[0] == jhash[1], "jpeg %s: %08x %08x", name, jhash[0], jhash[1]); printf("  %s: %d rows, hash %08x\n", name, jrows[0], jhash[0]); }
// ---- gif: finds the image data and decodes one pixel more than the end code gives
static void t_gif(const char* name) {
    int p = 13; if (fdata[10] & 0x80) p += 3 << ((fdata[10] & 7) + 1);
    while (fdata[p] == 0x21) { p += 2; while (fdata[p]) p += fdata[p] + 1; p++; }
    int w = fdata[p + 5] | fdata[p + 6] << 8, h = fdata[p + 7] | fdata[p + 8] << 8, fl = fdata[p + 9]; p += 10; if (fl & 0x80) p += 3 << ((fl & 7) + 1);
    Snap s = snap(); u32 hh[2]; int n[2];
    for (int k = 0; k < 2; k++) { restore(s); if (k) hooks_on(); MF f = {fdata, fsize, p + 1, 0}; G(0x53ea08, int, (void*, int))(filio, fdata[p]); hh[k] = 1; n[k] = 0;
        for (int i = 0; i < w * h + 3; i++) { int c = G(0x53eaff, int, (void*))(&f); hh[k] = hh[k] * 33 ^ (u32)c; n[k] += c >= 0; } hh[k] ^= hash((void*)0x6c5c20, 0x6ce640 - 0x6c5c20); hooks_off(); }
    CHECK(hh[0] == hh[1], "gif %s", name); printf("  %s: %dx%d, %d pixels, hash %08x\n", name, w, h, n[0], hh[0]); free(s.g); free(s.a);
}
static int __cdecl h_exit(int c) { printf("EXE exit(%d)\n", c); exit(1); }
int main(int c, char** v) {
    setvbuf(stdout, 0, _IOLBF, 0); h_init();
    patch(0x59f720, s_malloc); patch(0x59faf0, s_calloc); patch(0x5a00f0, s_free); patch(0x5a3920, s_errno); patch(0x5a34d0, mf_fprintf); patch(0x5a3940, mf_rewind); patch(0x5a1f40, h_exit);
    patch(0x5a3c30, getenv); patch(0x59e470, sprintf);
    *(void**)0x00708690 = filio; *(int*)0x702af4 = 1;   // 0x702af4: skips the CRT's math error reporting
    t_math(); t_sort();
    char path[600]; DIR* d = opendir(v[1]); struct dirent* e; int ngz = 0, nw = 0, bytes = 0;
    while ((e = readdir(d))) { const char* x = strrchr(e->d_name, '.'); if (!x || x == e->d_name) continue;
        snprintf(path, sizeof path, "%s/%s", v[1], e->d_name); FILE* f = fopen(path, "rb"); fseek(f, 0, 2); fsize = ftell(f); rewind(f); fdata = malloc(fsize + 16); memset(fdata + fsize, 0, 16); fread(fdata, 1, fsize, f); fclose(f);
        if (!strcmp(x, ".jpg")) t_jpg(e->d_name); else if (!strcmp(x, ".gif")) t_gif(e->d_name); else if (!strcmp(x, ".gz")) { for (int i = 0; i < 10; i++) t_gzr(e->d_name); ngz++; }
        else if (!strcmp(x, ".raw")) { static const char* const m[] = {"wb", "wb1", "wb3", "wb6", "wb9", "wb0", "wb6f", "wb9h"}; for (int i = 0; i < 8; i++) { bytes += t_gzw(m[i]); nw++; } }
        free(fdata); }
    printf("gz: %d files read, %d written (%d bytes)\n%d bad\n", ngz, nw, bytes, bad); return bad != 0;
}
