// Differential test of the Fett shell functions: obj_ObjectSetVal/GetVal, wor_GetCurrentDisk, Fett_RunFrameDrawFirst
// and fett_module_initialize. The original and our C (hooked over it by address) run from the same snapshot with random
// state; services and callees are tracing stubs, return values, all memory and the call trace are compared.
// Run: tests/fett/run.sh t_fett [cases]
#include "h.h"
#include <stdarg.h>
#include "Fett/source/fett.h"
#include "Fett/source/fett_frame.c"
#define FettDirty_Add FettDirty_Add_objects   // both files declare it
#include "Fett/source/fett_objects.c"
#undef FettDirty_Add
#include "Fett/source/fett_script.c"

// FettObject_Select is defined in fett_link.c (not part of this test): call the original
void __cdecl FettObject_Select(FettObject *a, FettObject *b, s32 force, s32 invalidate) { ((void(__cdecl *)(FettObject *, FettObject *, s32, s32))0x4EF997)(a, b, force, invalidate); }

// str_SkipTokens (fett_misc.c) is not part of this test: the original
char *__cdecl str_SkipTokens(const char *text, s32 n) { return ((char *(__cdecl *)(const char *, s32))0x505307)(text, n); }

static uint64_t acc; static void mix(uint64_t v) { acc = (acc ^ v) * 0x100000001b3ull + 0x9e37; }
static void mixp(const void *p) { u32 v = (u32)p; mix((v >= 0x400000 && v < 0x7f0000) || (v >= ARENA && v < ARENA + ARENA_SZ) ? v : 1); }
static long cnt[64]; static int counting;
#define ID(n) (counting && cnt[(n) & 63]++, mix(n))
static u32 clock_; static u32 ndelay, ndirty;
static u32 hstr(const char *s) { u32 h = 5381; while (*s) h = h * 33 + (u8)*s++; return h; }

// ---- stubs for callees
static void __cdecl s_err(const char *fmt, ...) {
    ID(1); mix(hstr(fmt));
    u32 *a = (u32 *)&fmt;
    int n = strstr(fmt, "Passed Null") ? 8 : strstr(fmt, "%s line %d") ? 2 : 0;
    mix(n);
    if (n) { mix(hstr((const char *)a[1])); mix(a[2]); }
    for (int i = 3; i <= n; i++) { u32 v = a[i]; if ((v >= 0x400000 && v < 0x7f0000) || (v >= ARENA && v < ARENA + ARENA_SZ)) mixp((void *)v); else mix(v); }
}
static void __cdecl s_select(FettObject *a, FettObject *b, s32 f, s32 i) { ID(2); mixp(a); mixp(b); mix(f); mix(i); }
static void __cdecl s_hilite(FettObject *a) { ID(3); mixp(a); }
static void __cdecl s_dbreset(void) { ID(4); }
static s32 __cdecl s_setcursor(s32 c) { ID(5); mix(c); return c + 7; }
static void __cdecl s_input(void) { ID(6); }
static void __cdecl s_fillrect(InsaneBitmap *b, InsaneRect *c, s32 x, s32 y, s32 w, s32 h, u32 col) { ID(34); mixp(b); mixp(c); mix(x); mix(y); mix(w); mix(h); mix(col); }
static s32 __cdecl s_drawone(InsaneBitmap *d, s32 u, FettObject *o, u32 c, s32 e) { ID(35); mixp(d); mix(u); mix(c); mix(e); return 0; }
static void __cdecl s_overlay(void) { ID(7); }
static s32 __cdecl s_dirtycount(void) { ID(8); return (ndirty++ + (acc & 7)) % 5; }
static InsaneRect rects[8];
static InsaneRect *__cdecl s_dirtyget(s32 i) { ID(9); mix(i); rects[i & 7].x = i; return &rects[i & 7]; }
static void __cdecl s_dirtyflush(void) { ID(10); }
static void __cdecl s_clearbmp(InsaneBitmap *b, u8 v) { ID(11); mixp(b); mix(v); }
static s32 __cdecl s_menubar(InsaneBitmap *b, s32 f) { ID(12); mixp(b); mix(f); return 0; }
static void __cdecl s_zero0(void) { ID(13); }
static s32 __cdecl s_zero1(void) { ID(14); return 0; }
static s32 __cdecl s_load(const char *d, const char *n) { ID(15); mix((u32)d); mix(hstr(n)); return 0; }
static void __cdecl s_cd(void) { ID(16); }
static s32 __cdecl s_goto(const char *a, const char *b, u32 f) { ID(17); mix(hstr(a)); mix(hstr(b)); mix(f); return 0; }
static s32 curdisk;
static s32 __cdecl s_curdisk(void) { ID(18); return curdisk; }
static void __cdecl s_split(const char *path, char *drive, char *dir, char *name, char *ext) {
    ID(19); mix(hstr(path)); mixp(dir); mixp(name);
    u32 h = hstr(path); sprintf(drive, "d%u", h & 7); sprintf(dir, "dir%u/", h & 15); sprintf(name, "n%u", (h >> 4) & 15); sprintf(ext, ".e%u", (h >> 8) & 3);
}
// services
static void *__cdecl sv_open(const char *n, const char *m) { ID(20); mix(hstr(n)); mix(hstr(m)); return (void *)(0x31000000 + hstr(n) % 97); }
static u32 diskhdr[10][2]; static int diskpresent[10];
static void *__cdecl sv_dopen(const char *n, const char *m) { ID(21); mix(hstr(n)); mix(hstr(m)); int i = n[9] - '0'; return diskpresent[i] ? (void *)(0x32000000 + i) : 0; }
static void __cdecl sv_dclose(void *f) { ID(22); mix((u32)f); }
static void __cdecl sv_dread(void *f, u8 *buf, s32 n) { ID(23); mix((u32)f); mix(n); int i = (u32)f & 0xff; u32 a = diskhdr[i][0], b = diskhdr[i][1];
    for (int k = 0; k < 4; k++) { buf[4 + k] = a >> (24 - 8 * k); buf[0xc + k] = b >> (24 - 8 * k); } }
static void __cdecl sv_dseek(void *f, s32 p, s32 w) { ID(24); mix((u32)f); mix(p); mix(w); }
static void __cdecl sv_delay(s32 n) { ID(25); mix(n); }
static u32 __cdecl sv_time(void) { ID(26); clock_ += rnd() % 5000; return clock_; }
static void __cdecl sv_script10(s32 v) { ID(27); mix(v); }
static void __cdecl sv_script12(void **ctx, s32 z) { ID(28); u32 *c = (u32 *)ctx; mix(c[0]); mix(c[1]); mix(c[2]); mix(c[3]); mix(c[4]); mix(c[5]); mix(c[6]); mix(z); }
static void __cdecl sv_winupdate(void *w, InsaneRect *r, s32 f) { ID(29); mix((u32)w); mixp(r); if (r) mix(r->x); mix(f); }
static void __cdecl sv_lang(s32 z, const char *p) { ID(30); mix(z); mix(hstr(p)); }
static s32 vw, vh, bmfail;
static void __cdecl sv_vsize(s32 *w, s32 *h) { ID(31); *w = vw; *h = vh; }
static s32 __cdecl sv_bmnew(InsaneBitmap **o, s32 w, s32 h, s32 f) { ID(32); mix(w); mix(h); mix(f); if (bmfail) return -1; *o = h_malloc(64, 0); memset(*o, 0, 64); return 0; }
static void __cdecl sv_mouse4(void) { ID(33); }

static void __cdecl s_dirtyadd(InsaneRect *r); static s32 __cdecl s_readref(char *out, const char *text);
static const struct { u32 a; void *f; } stubtab[] = {
    {0x550950, s_err}, {0x4EF997, s_select}, {0x4ECA7C, s_hilite}, {0x50404F, s_dbreset}, {0x505220, s_readref}, {0x50309C, s_dirtyadd}, {0x507178, s_setcursor},
    {0x4EC2B4, s_input}, {0x530830, s_fillrect}, {0x4F05F6, s_drawone}, {0x4F28E8, s_overlay}, {0x50327E, s_dirtycount}, {0x503288, s_dirtyget}, {0x502F94, s_dirtyflush},
    {0x52EDE0, s_clearbmp}, {0x5081D0, s_menubar}, {0x503F00, s_zero0}, {0x503320, s_zero1}, {0x505FA0, s_zero1},
    {0x506282, s_load}, {0x5061BD, s_load}, {0x4EC466, s_cd}, {0x4EBDCA, s_goto}, {0x4EC147, s_curdisk}, {0x5A2600, s_split},
};
static int stubs_on_curdisk = 1; static uint8_t orig_curdisk[5];
static void stubs(void) { for (unsigned i = 0; i < sizeof stubtab / sizeof *stubtab; i++) { if (stubtab[i].a == 0x4EC147 && !stubs_on_curdisk) continue; patch(stubtab[i].a, stubtab[i].f); } }

static void **table(u32 addr, int n) { void **t = h_malloc(n * 4, 0); memset(t, 0, n * 4); *(void ***)addr = t; return t; }
static void setup(void) {
    clock_ = rnd(); ndelay = 0; ndirty = 0;
    void **t;
    t = table(0x708608, 8); t[5] = sv_delay; t[6] = sv_time;
    t = table(0x70863c, 8); t[0] = sv_dopen; t[1] = sv_dclose; t[2] = sv_dread; t[5] = sv_dseek;
    t = table(0x708644, 16); t[0] = sv_open;
    t = table(0x70865c, 16); t[10] = sv_script10; t[12] = sv_script12;
    t = table(0x708640, 32); t[16] = sv_winupdate;
    t = table(0x708648, 4); t[0] = sv_lang;
    t = table(0x70861c, 4); t[0] = sv_vsize;
    t = table(0x70860c, 4); t[0] = sv_bmnew;
    t = table(0x708634, 8); t[4] = sv_mouse4;
}

// ---- object property test
static s32 __cdecl v_set(FettObject *o, s32 m, s32 a, s32 b, s32 c, s32 d) { ID(40); mixp(o); mix(m); mix(a); mix(b); mix(c); mix(d); return rnd() % 100; }
static s32 __cdecl v_get(FettObject *o, s32 m, s32 a, s32 b, s32 c, s32 d) { ID(41); mixp(o); mix(m); mix((u32)a < 0x1000 ? a : 1); mix(b != 0); mix(c != 0); mix(d != 0); return rnd() % 100 + 1000; }
static uint64_t run_obj(u32 seed) {
    rs = seed; acc = 1; setup();
    u32 *vt = h_malloc(0x60, 0); memset(vt, 0, 0x60); vt[0x44 / 4] = (u32)v_set; vt[0x48 / 4] = (u32)v_get;
    FettObject *o = h_malloc(0x200, 0); memset(o, 0, 0x200);
    for (int i = 0; i < 0x200 / 4; i++) ((u32 *)o)[i] = rnd() * 2654435761u;
    o->vtbl = (void *)vt; strcpy(o->name, "objname"); *(u32 *)((u8 *)o + 0x1dc) = rnd() % 2;
    u32 *out = h_malloc(64, 0); uint64_t res = 0;
    for (int step = 0; step < 24; step++) {
        FettObject *obj = rnd() % 12 ? o : 0;
        static const s32 msgs[] = {-1, 0, 1, 2, 0x100, 0x101, 0x102, 0x103, 0x104, 0x105, 0x106, 0x107, 0x108, 0x109, 0x10a, 0x10b, 0x10c, 0x10b, 0x109, 0x10a, 0x102};
        s32 m = msgs[rnd() % (sizeof msgs / 4)];
        static const s32 vals[] = {-1, 0, 1, 2, 3, 4, 5, -2, 0x100, 0x12345678, (s32)0x80000000};
        s32 a = vals[rnd() % 11], b = vals[rnd() % 11], c = vals[rnd() % 11], d = vals[rnd() % 11];
        if (rnd() % 6 == 0) a = b = c = d = -1;
        if (rnd() % 2) { u32 old = o->flags; o->flags = rnd() & 0x3fff; (void)old; }
        s32 r;
        if (rnd() % 2) {
            r = ((s32(__cdecl *)(FettObject *, s32, s32, s32, s32, s32))0x4ECD46)(obj, m, a, b, c, d);
        } else {
            u32 *pa = rnd() % 4 ? out : 0, *pb = rnd() % 4 ? out + 4 : 0, *pc = rnd() % 4 ? out + 8 : 0, *pd = rnd() % 4 ? out + 12 : 0;
            if (m == 0x109) pa = (u32 *)(s32)(s32)((s32)(rnd() % 8) - 2);
            if (m == 0x10b) pa = rnd() % 4 ? out + 16 : 0;
            r = ((s32(__cdecl *)(FettObject *, s32, u32 *, u32 *, u32 *, u32 *))0x4ED0A1)(obj, m, pa, pb, pc, pd);
            for (int i = 0; i < 24; i++) mix(out[i]);
        }
        mix(r); res = res * 31 + (u32)r;
    }
    return res;
}
// ---- FettObject_Relayout
static void __cdecl v_layout(FettObject *o, s32 t, s32 inv, s32 ticks) { if (getenv("LT")) printf("L %d ticks %d start %d len %d in %d out %d\n", t, ticks, o->animStart, o->animLength, o->animEaseIn, o->animEaseOut); ID(42); mixp(o); mix(t); mix(inv); mix(ticks); }
static void __cdecl s_dirtyadd(InsaneRect *r) { ID(43); mix(r->x); mix(r->y); mix(r->w); mix(r->h); }
static uint64_t run_layout(u32 seed) {
    rs = seed; acc = 1; setup(); setcw(rnd() % 2 ? 0x27f : 0x37f);
    u32 *vt = h_malloc(0x60, 0); memset(vt, 0, 0x60); vt[9] = (u32)v_layout;
    FettObject *o = h_malloc(0x200, 0); memset(o, 0, 0x200); o->vtbl = (void *)vt;
    uint64_t res = 0;
    for (int step = 0; step < 40; step++) {
        s32 m = rnd() % 4 == 0 ? 1 : 100000;
        o->animStart = (s32)(rnd() % 3000) - 100; o->animLength = rnd() % 6 == 0 ? 0 : (rnd() % 3 ? 1 + rnd() % 4000 : 1 + rnd() % 30);
        o->animEaseIn = rnd() % 3 == 0 ? 0 : rnd() % 5 ? rnd() % 1500 : rnd() % 20; o->animEaseOut = rnd() % 3 == 0 ? 0 : rnd() % 5 ? rnd() % 1500 : rnd() % 20;
        if (rnd() % 20 == 0) { o->animEaseIn = -(s32)(rnd() % 40); }
        if (o->animEaseIn + o->animEaseOut + 0x14 == 0) o->animEaseIn++;
        o->rect.x = rnd() % 100; o->rect.y = rnd() % 100; o->rect.w = rnd() % 100; o->rect.h = rnd() % 100;
        s32 ticks = o->animStart + (s32)(rnd() % (o->animLength + 6)) - 2; (void)m;
        if (rnd() % 10 == 0) ticks = (s32)rnd() - 0x400000;
        ((void(__cdecl *)(FettObject *, s32, s32, s32))0x4F03C8)(o, ticks, rnd() % 2, rnd() % 2);
    }
    setcw(0x27f); return res;
}
// ---- FettObject_ReadObjList
static char scr[6000][100]; static int nscr, iscr;
static char *__cdecl sv_gets(void *f, char *buf, s32 n) { ID(44); mix(n); if (iscr < nscr) strncpy(buf, scr[iscr++], 0x4f), buf[0x4f] = 0; else buf[0] = 0; mix(hstr(buf)); return buf; }
static s32 __cdecl s_readref(char *out, const char *text) { ID(45); mix(hstr(text)); sprintf(out, "r%u", hstr(text) & 0xfff); return 0; }
static void *__cdecl sv_compile(void *file, void *ctx) { ID(46); mix((u32)ctx); return (void *)(0x40000000 + (acc & 0xffff)); }
static s32 failcreate; static s32 vt_create_calls;
static s32 __cdecl vt_create(FettObject **out) { ID(47); if (failcreate && ++vt_create_calls == failcreate) return -1; *out = h_malloc(0x400, 0); memset(*out, 0, 0x400); return 0; }
static s32 __cdecl vt_readscript(void *file, FettObject *o) { ID(48); mix(*(u32 *)((u8 *)o + 0x1b0) & 0); mix(hstr((char *)o + 0xc)); mix(o->rect.x); mix(o->rect.h); mix(o->flags); mix(o->animEaseOut); mix(hstr((char *)o + 0xa4)); mix(hstr((char *)o + 0x16c)); mix(hstr((char *)o + 0x1b0)); mix((u32)o->code); return 0; }
static const char *menus[] = {"Text", "Graphic", "Box", "Button", "Scroll"};
static uint64_t run_read(u32 seed) {
    rs = seed; acc = 1; setup(); vt_create_calls = 0;
    s32 ncls = 1 + rnd() % 4; *(s32 *)0x659988 = ncls; *(s32 *)0x659984 = 0;
    for (int i = 0; i < ncls; i++) { u32 *vt = h_malloc(0x60, 0); memset(vt, 0, 0x60); vt[1] = (u32)vt_create; vt[3] = (u32)vt_readscript; u32 *c = (u32 *)0x6596F0 + i * 3; c[0] = (u32)vt; c[1] = (u32)"cls"; c[2] = (u32)menus[i]; }
    for (int i = ncls; i < 20; i++) { u32 *c = (u32 *)0x6596F0 + i * 3; c[0] = 0; c[1] = (u32)"cls"; c[2] = (u32)"zz"; }
    *(u32 *)0x7085F0 = 0; *(u32 *)0x7085F4 = 0x7085F8; *(u32 *)0x7085F8 = 0x7085F0; *(u32 *)0x7085FC = 0;
    ((void **)*(void ***)0x70865c)[5] = sv_compile; ((void **)*(void ***)0x708644)[8] = sv_gets;
    nscr = 0; iscr = 0; int count = rnd() % 6 == 0 ? (int)(rnd() % 3) - 1 : 1 + rnd() % 3; int bogus = rnd() % 5 == 0; failcreate = rnd() % 3 == 0 ? count : 0;
    sprintf(scr[nscr++], "OBJLIST %d", count);
    for (int o = 0; o < count; o++) {
        int ci = rnd() % ncls; int wrongmenu = rnd() % 4 == 0;
        sprintf(scr[nscr++], "OBJECT name%d_%d", o, rnd() % 100);
        sprintf(scr[nscr++], "%s %d", bogus && o == (int)(rnd() % (count + 1)) ? "Bogus" : menus[wrongmenu ? rnd() % ncls : ci], ci);
        for (int l = 0; l < 8; l++) {
            char *d = scr[nscr++]; int k = 0;
            int nv = l == 0 ? 4 : l == 1 ? 8 : l == 2 ? 5 : l == 3 ? 3 : l == 4 ? 2 : 4;
            if (rnd() % 12 == 0) { strcpy(d, rnd() % 2 ? "" : "zz"); continue; }
            for (int v = 0; v < nv; v++) k += sprintf(d + k, (l == 3 && v == 2) || (l == 4) ? "%x " : "%d ", (int)(rnd() % 2000) - 500);
        }
        sprintf(scr[nscr++], "ref %d", rnd() % 15); sprintf(scr[nscr++], "link view%d", rnd() % 9); sprintf(scr[nscr++], "tgt tgt%d", rnd() % 9);
        if (nscr > 50) break;
    }
    FettObject *r = ((FettObject * (__cdecl *)(void *, void *, s32))0x4ED304)((void *)0x31111111, (void *)(rnd() % 3 ? 0x32222222 : 0), rnd() % 2);
    if (count >= 1) mix((u32)r != 0); return count >= 1 ? (u32)(r != 0) : 0;
}
// the same on real view files (OBJLIST blocks): the class table is built from the "<menu> <index>" lines of the file; the
// class ReadScript stub skips the object's script/class block (up to the next OBJECT line)
static int skip_real;
static s32 __cdecl vt_readscript_real(void *file, FettObject *o) { ID(48); mix(hstr((char *)o + 0xc)); mix(o->rect.x); mix(o->rect.h); mix(o->flags); mix(hstr((char *)o + 0x1b0)); while (iscr < nscr && strncmp(scr[iscr], "\t\tOBJECT", 8) != 0) iscr++; return 0; }
static uint64_t run_readreal(u32 seed) {
    static const char *files[] = {"/DATA_BUNDLE_001/files/SCOUNDREL/DATA/FETT/ROGUE/ROGUETITLE2.SLB", "/DATA_BUNDLE_001/files/SCOUNDREL/DATA/FETT/ROGUE/ROGUETITLE.SLB",
        "/DATA_BUNDLE_001/files/SCOUNDREL/DATA/FETT/ROGUE/ROGUELOGIN.SLB", "/DATA_BUNDLE_001/files/SCOUNDREL/DATA/FETT/ROGUE/OVERLAY.SLB", "/DATA_BUNDLE_001/files/SCOUNDREL/DATA/FETT/ROGUE/CACHE_ALL.SLB",
        "/BUNDLE_002/files/SCOUNDREL/DATA/FETT/ROGUE/CONFIG/GENERAL_P.SLB", "/BUNDLE_002/files/SCOUNDREL/DATA/FETT/ROGUE/ROGUETITLE2_P.SLB"};
    rs = seed; acc = 1; setup(); vt_create_calls = 0; failcreate = 0;
    char p[512]; sprintf(p, "%s/work/extracted%s", RE_ROOT, files[rnd() % 7]); FILE *f = fopen(p, "rb"); if (!f) { mix(7); return 0; }
    nscr = 0; iscr = -1; char buf[400]; while (fgets(buf, sizeof buf, f) && nscr < 5990) { char *nl = strchr(buf, '\n'); if (nl) *nl = 0; buf[99] = 0; strcpy(scr[nscr], buf); if (iscr < 0 && strstr(buf, "OBJLIST")) iscr = nscr; nscr++; } fclose(f);
    if (iscr < 0) { mix(8); return 0; }
    for (int i = 0; i < 20; i++) { u32 *c = (u32 *)0x6596F0 + i * 3; c[0] = 0; c[1] = (u32)"cls"; c[2] = (u32)"zz"; }
    static char menu[20][8]; int ncls = 0;
    for (int i = iscr; i + 1 < nscr; i++) if (strncmp(scr[i], "\t\tOBJECT", 8) == 0) { char m[16]; int idx; if (sscanf(scr[i + 1], " %7s %d", m, &idx) == 2 && idx >= 0 && idx < 20 && strcmp((char *)((u32 *)0x6596F0)[idx * 3 + 2], "zz") == 0) {
        strcpy(menu[idx], m); u32 *vt = h_malloc(0x60, 0); memset(vt, 0, 0x60); vt[1] = (u32)vt_create; vt[3] = (u32)vt_readscript_real; u32 *c = (u32 *)0x6596F0 + idx * 3; c[0] = (u32)vt; c[2] = (u32)menu[idx]; if (idx + 1 > ncls) ncls = idx + 1; } }
    *(s32 *)0x659988 = ncls; *(s32 *)0x659984 = 0;
    *(u32 *)0x7085F0 = 0; *(u32 *)0x7085F4 = 0x7085F8; *(u32 *)0x7085F8 = 0x7085F0; *(u32 *)0x7085FC = 0;
    ((void **)*(void ***)0x70865c)[5] = sv_compile; ((void **)*(void ***)0x708644)[8] = sv_gets;
    FettObject *r = ((FettObject * (__cdecl *)(void *, void *, s32))0x4ED304)((void *)0x31111111, (void *)0x32222222, rnd() % 2);
    mix((u32)r != 0); return (u32)(r != 0);
}
// ---- FettObject_WriteObjList (and a write / read round trip through FettObject_ReadObjList)
static char outbuf[60000]; static int outlen; static int rt_bad, rt_objs, rt_checked;
static s32 __cdecl sv_printf(void *f, const char *fmt, ...) { ID(50); va_list ap; va_start(ap, fmt); char t[1024]; int n = vsnprintf(t, sizeof t, fmt, ap); va_end(ap); mix((u32)f); mix(hstr(fmt)); mix(hstr(t));
    if (outlen + n < (int)sizeof outbuf - 2) { memcpy(outbuf + outlen, t, n); outlen += n; outbuf[outlen] = 0; } return n; }
static void __cdecl sv_swrite(void *f, void *code, s32 indent) { ID(51); mix((u32)f); mix((u32)code); mix(indent); }
static s32 __cdecl vt_write(void *f, FettObject *o, s32 indent) { ID(52); mix((u32)f); mixp(o); mix(indent); return 0; }
static void make_classes(int ncls, int withwrite) {
    for (int i = 0; i < ncls; i++) { u32 *vt = h_malloc(0x60, 0); memset(vt, 0, 0x60); vt[1] = (u32)vt_create; vt[3] = (u32)vt_readscript; vt[4] = (u32)vt_write; u32 *c = (u32 *)0x6596F0 + i * 3; c[0] = (u32)vt; c[1] = (u32)"cls"; c[2] = (u32)menus[i]; }
    for (int i = ncls; i < 20; i++) { u32 *c = (u32 *)0x6596F0 + i * 3; c[0] = 0; c[1] = (u32)"cls"; c[2] = (u32)"zz"; }
    *(s32 *)0x659988 = ncls; *(s32 *)0x659984 = 0; (void)withwrite;
}
static uint64_t run_write(u32 seed) {
    rs = seed; acc = 1; setup(); vt_create_calls = 0; failcreate = 0; outlen = 0; outbuf[0] = 0;
    int ncls = 1 + rnd() % 4; make_classes(ncls, 1);
    ((void **)*(void ***)0x708644)[10] = sv_printf; ((void **)*(void ***)0x70865c)[6] = sv_swrite;
    *(u32 *)0x7085F0 = 0; *(u32 *)0x7085F4 = 0x7085F8; *(u32 *)0x7085F8 = 0x7085F0; *(u32 *)0x7085FC = 0;
    int nobj = rnd() % 8 == 0 ? 0 : 1 + rnd() % 6; static s32 expect[16][20]; static int cls[16]; int nexp[2] = {0, 0};
    static const u32 flagpool[] = {0, 4, 0x80, 0x10000, 0x10080, 4 | 0x10000, 4 | 0x80, 1, 0x1004, 0x8000};
    int indent = rnd() % 3 == 0 ? 0 : rnd() % 6, all = rnd() % 2;
    FettObject *objs[16];
    for (int i = 0; i < nobj; i++) {
        FettObject *o = h_malloc(0x400, 0); memset(o, 0, 0x400); objs[i] = o;
        o->classIndex = rnd() % ncls; cls[i] = o->classIndex; sprintf(o->name, "obj%d_%d", i, rnd() % 50);
        o->vtbl = (void *)((u32 *)0x6596F0)[o->classIndex * 3];
        o->rect.x = i; o->rect.y = (s32)(rnd() % 2000) - 500; o->rect.w = rnd() % 640; o->rect.h = rnd() % 480;   // x is the id for the round trip
        for (int k = 0; k < 4; k++) { o->anchors[k][0] = rnd() % 5; o->anchors[k][1] = (s32)(rnd() % 400) - 100; }
        o->borderWidth = (s32)(rnd() % 100) - 20; o->borderGap = rnd() % 100; o->borderColor = rnd(); o->color = rnd() % 3 ? rnd() | 0x80000000u : rnd() % 256; o->backColor = rnd();
        o->animStart = (s32)(rnd() % 2000) - 100; o->animLength = rnd() % 2000; o->animEaseIn = rnd() % 300; o->animEaseOut = rnd() % 300;
        o->sound = rnd() % 10; o->mode = rnd() % 10; o->unrolloverSound = rnd() % 10; o->cursor = rnd() % 10;
        o->flags = rnd() % 4 ? flagpool[rnd() % 10] | (rnd() % 3 == 0 ? rnd() & 0x7f00 : 0) : rnd();
        o->code = (void *)(rnd() % 2 ? 0x41000000 + i : 0);
        sprintf((char *)o + 0x1b0, "slave%d", rnd() % 9); sprintf(o->linkView, "view%d", rnd() % 9); sprintf(o->linkTarget, "tgt%d", rnd() % 9);
        ((void(__cdecl *)(void *, void *, s32))0x550ABD)(o, (void *)0x7085F0, 0);
    }
    ((void(__cdecl *)(void *, s32, s32))0x4ED828)((void *)0x31333333, indent, all);
    // round trip: the object list is read back from the text and compared with the objects
    for (int i = 0; i < nobj; i++) if ((all || (objs[i]->flags & 4)) && !(objs[i]->flags & 0x10080)) { nexp[0]++; }
    mix(nexp[0]);
    {   // read back (the original code in the original run, our C in the other: each run checks its own round trip)
        nscr = 0; iscr = 0; for (char *p = outbuf; *p && nscr < 5990;) { char *e = strchr(p, '\n'); int l = e ? e - p : strlen(p); if (l > 98) l = 98; memcpy(scr[nscr], p, l); scr[nscr][l] = 0; nscr++; p = e ? e + 1 : p + strlen(p); }
        *(u32 *)0x7085F0 = 0; *(u32 *)0x7085F4 = 0x7085F8; *(u32 *)0x7085F8 = 0x7085F0; *(u32 *)0x7085FC = 0; *(s32 *)0x659984 = 0;
        ((void **)*(void ***)0x70865c)[5] = sv_compile; ((void **)*(void ***)0x708644)[8] = sv_gets;
        ((FettObject * (__cdecl *)(void *, void *, s32))0x4ED304)((void *)0x31111111, (void *)0x32222222, 0);
        int found = 0;
        for (u32 *n = *(u32 **)0x7085F4; n != (u32 *)0x7085F8; n = (u32 *)n[1]) { FettObject *r = (FettObject *)n; if (r->rect.x < 0 || r->rect.x >= nobj) { rt_bad++; continue; } FettObject *o = objs[r->rect.x]; found++;
            int ok = r->classIndex == o->classIndex && r->rect.y == o->rect.y && r->rect.w == o->rect.w && r->rect.h == o->rect.h && !memcmp(r->anchors, o->anchors, 32) && r->borderWidth == o->borderWidth && r->borderGap == o->borderGap && r->borderColor == o->borderColor
                && r->color == o->color && r->backColor == o->backColor && r->animStart == o->animStart && r->animLength == o->animLength && r->animEaseIn == o->animEaseIn && r->animEaseOut == o->animEaseOut && r->sound == o->sound && r->mode == o->mode
                && r->unrolloverSound == o->unrolloverSound && r->cursor == o->cursor && r->flags == o->flags; if (!ok) rt_bad++; rt_checked++; }
        if (found != nexp[0]) rt_bad++;
    }
    rt_objs += nexp[0];
    return (u32)nexp[0];
}
// ---- wor_GetCurrentDisk
static uint64_t run_disk(u32 seed) {
    rs = seed; acc = 1; setup();
    for (int i = 0; i < 10; i++) { diskpresent[i] = rnd() % 3 != 0; u32 b = rnd() % 1000; diskhdr[i][1] = b; diskhdr[i][0] = rnd() % 4 == 0 ? b + 100 + rnd() % 3 - 1 : rnd() % 2 ? b + rnd() % 300 : rnd(); }
    s32 r = ((s32(__cdecl *)(void))0x4EC147)(); mix(r); return (u32)r;
}
// ---- Fett_RunFrameDrawFirst
static uint64_t run_frame(u32 seed) {
    rs = seed; acc = 1; setup();
    g_fettFrameCounter = rnd() % 4; g_fettLastPit = rnd() % 2 ? clock_ - rnd() % 90000 : rnd(); g_fettTickRemainder = rnd() % 3 ? rnd() % 1193180 : -(s32)(rnd() % 100);
    g_fettFrameTicks = rnd(); g_fettQuit = rnd() % 3 == 0; g_fettSkipObjects = rnd() % 3 == 0 ? rnd() % 3 : 0; g_fettEditor = rnd() % 2;
    g_fettMouseX = rnd(); g_fettMouseY = rnd(); g_fettMouseButtons = rnd(); { InsaneBitmap *bm = h_malloc(64, 0); memset(bm, 0, 64); bm->width = rnd() % 300; bm->height = rnd() % 300; g_fettScreenBitmap = bm; }
    *(u32 *)0x7085F0 = 0; *(u32 *)0x7085F4 = 0x7085F8; *(u32 *)0x7085F8 = 0x7085F0; *(u32 *)0x7085FC = 0; *(s32 *)0x65999C = rnd() % 2;
    for (int i = 0; i < 8; i++) { rects[i].x = rnd() % 400 - 50; rects[i].y = rnd() % 400 - 50; rects[i].w = rnd() % 300; rects[i].h = rnd() % 300; }
    s32 r = ((s32(__cdecl *)(void))0x4EAF35)(); mix(r);
    return (u32)r;
}
// ---- fett_module_initialize
static uint64_t run_init(u32 seed) {
    rs = seed; acc = 1; setup(); bmfail = rnd() % 5 == 0; vw = 100 + rnd() % 700; vh = 100 + rnd() % 500; curdisk = (s32)(rnd() % 14) - 4;
    for (u32 a = 0x658dd0; a < 0x658e80; a += 4) *(u32 *)a = rnd();
    memset((void *)0x658cd8, 0, 0xd0 + 8);
    *(u32 *)0x60db10 = rnd() % 3; g_fettDiskNumber = rnd();
    char **argv = h_malloc(16, 0); const char *names[] = {"rs.exe", "view.v", "/x", "a\\b\\view.vw", ""};
    char *s[5]; for (int i = 0; i < 5; i++) { s[i] = h_malloc(32, 0); strcpy(s[i], names[i]); }
    argv[0] = s[0]; argv[1] = s[1 + rnd() % 4];
    ((void(__cdecl *)(s32, char **))0x4EA9F0)(rnd() % 4 == 0 ? 1 : 2, argv); return 0;
}
typedef uint64_t (*CaseFn)(u32);
int main(int c, char **v) {
    h_init(); int n = c > 1 ? atoi(v[1]) : 300; memcpy(orig_curdisk, (void *)0x4EC147, 5); stubs();
    struct { const char *name; CaseFn f; int cases; } tests[] = {{"obj", run_obj, n}, {"layout", run_layout, n * 3}, {"readobj", run_read, n * 2}, {"readreal", run_readreal, n / 4 + 1}, {"disk", run_disk, n}, {"frame", run_frame, n}, {"init", run_init, n}, {"writeobj", run_write, n * 2}};
    Snap s0 = snap(); int bad = 0, total = 0;
    for (unsigned t = 0; t < sizeof tests / sizeof *tests; t++) {
        int tb = 0; stubs_on_curdisk = strcmp(tests[t].name, "disk") != 0; if (!stubs_on_curdisk) memcpy((void *)0x4EC147, orig_curdisk, 5); stubs();
        for (int sd = 0; sd < tests[t].cases; sd++) {
            u32 seed = (sd + (getenv("SEED") ? atoi(getenv("SEED")) : 0) * 100000) * 7919 + 3 + t * 100003; setcw(0x27f);
            restore(s0); hooks_off(); stubs(); uint64_t r0 = tests[t].f(seed), a0 = acc; Snap o = snap();
            restore(s0); hooks_on(); stubs(); counting = 1; uint64_t r1 = tests[t].f(seed), a1 = acc; counting = 0; hooks_off(); stubs();
            int d = cmp(o, 0, 3);
            if (r0 != r1 || a0 != a1 || d) { bad++; tb++; printf("BAD %s seed %u: ret %llx/%llx trace %llx/%llx memdiffs %d\n", tests[t].name, seed, r0, r1, a0, a1, d); }
            free(o.g); free(o.a); total++;
        }
        printf("%s: %d cases, %d bad\n", tests[t].name, tests[t].cases, tb);
    }
    printf("hooks %d; stub calls:", nhk); for (int i = 0; i < 64; i++) if (cnt[i]) printf(" %d:%ld", i, cnt[i]); printf("\n");
    printf("write/read round trip: %d objects written, %d read back and compared, %d mismatches\n", rt_objs, rt_checked, rt_bad); bad += rt_bad > 0;
    printf("%d cases, %d bad\n", total, bad); return bad != 0;
}
