// The cases of t_jpeg.c and t_jpeg_native.c: every JPEG of the game's backdrops with random settings, some with a corrupted
// header. The includer has rnd(), rs, frnd() and DATADIR.
#include <dirent.h>
typedef struct { uint8_t* d; uint32_t n; } Blob;
typedef struct {
    char name[64]; Blob file; int mut;
    uint32_t mode, allocFlags, thread; uint16_t flags, tileW, tileH, offX, offY; int16_t bias[3]; float idct[4];
    uint16_t cw; uint32_t width, height, ncomp;
} Case;

static void parse_sof(Blob b, uint32_t* w, uint32_t* h, uint32_t* nc)
{
    for (uint32_t i = 2; i + 9 < b.n && i < 1000; i++)
        if (b.d[i] == 0xff && b.d[i + 1] == 0xc0) { *h = b.d[i + 5] << 8 | b.d[i + 6]; *w = b.d[i + 7] << 8 | b.d[i + 8]; *nc = b.d[i + 9]; return; }
}
static uint32_t fnv(uint32_t h, const void* p, size_t n){ const uint8_t* b = p; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static const char* g_names[128]; static int g_nname;
static uint8_t* load_file(const char* name, uint32_t* n)
{
    char p[900]; snprintf(p, 900, DATADIR "backdrop/%s", name);
    FILE* f = fopen(p, "rb"); if (!f) return NULL; fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0);
    uint8_t* b = malloc(*n + 16); fread(b, 1, *n, f); fclose(f); return b;
}
static uint32_t divisor(uint32_t v, int pick)
{
    uint32_t ds[64]; int nd = 0;
    for (uint32_t k = 1; k <= v && nd < 64; k++) if (v % k == 0 && k <= 192) ds[nd++] = k;
    if (pick == 0) return ds[nd - 1];
    return ds[rnd() % nd];
}

static void make_case(Case* c, int fileIdx, int k)
{
    rs = fileIdx * 7919 + k * 104729 + 1;
    memset(c, 0, sizeof *c);
    snprintf(c->name, 64, "%s", g_names[fileIdx]);
    uint32_t n; uint8_t* b = load_file(g_names[fileIdx], &n);
    c->file.d = b; c->file.n = n;
    parse_sof(c->file, &c->width, &c->height, &c->ncomp);
    if (k % 5 == 4) {                                  // corrupt a header byte (or two)
        for (int t = 0, nm = 1 + rnd() % 2; t < nm; t++) { uint32_t pos = rnd() % (n < 760 ? n : 760); b[pos] = rnd() % 4 ? rnd() : b[pos] ^ (1 << (rnd() % 8)); }
        c->mut = 1;
        uint32_t w = 0, h = 0, nc = 0; parse_sof(c->file, &w, &h, &nc);
        if (w && h && w * h < 400000 && (nc == 1 || nc == 3)) { c->width = w; c->height = h; c->ncomp = nc; }
        else { c->file.d = load_file(g_names[fileIdx], &n); c->file.n = n; free(b); }   // unusable size: keep the file intact
    }
    uint32_t nc = c->ncomp;
    static const uint32_t m3[] = { 2, 3, 2, 3, 4, 5, 3, 2, 6, 3 };
    static const uint32_t m1[] = { 4, 5, 4, 5, 5 };
    c->mode = nc == 3 ? m3[rnd() % 10] : m1[rnd() % 5];
    if (k % 13 == 12) c->mode = 7;                       // bad mode
    static const uint16_t fb[] = { 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80 };
    for (int i = 0; i < 8; i++) if (rnd() % 3 == 0) c->flags |= fb[i];
    if (k % 3 == 0) c->flags = (c->flags & ~0x18) | 0x10;   // smoothing is the real game's case
    if (k % 7 == 1) c->flags = 0x50;
    if (c->flags & 0x80) c->flags |= 0x40;               // the real game uses 0xd0: scaled implies the size need not divide
    int scaled = !!(c->flags & 0x80);
    c->allocFlags = rnd() % 4 ? 0 : 4; if (rnd() % 40 == 0) c->allocFlags = 1 + rnd() % 3 * 2;
    for (int i = 0; i < 3; i++) { c->bias[i] = (int)(rnd() % 120) - 60; if (rnd() % 30 == 0) c->bias[i] = rnd() % 2 ? 300 : -300; if (rnd() % 8 == 0) c->bias[i] = rnd() % 600 - 300; if (rnd() % 12 == 0) { static const int edge[] = { 256, -256, 257, -257, 255 }; c->bias[i] = edge[rnd() % 5]; } }
    static const float cf[4] = { 1.402f, 1.772f, 0.71414f, 0.34414f };
    for (int i = 0; i < 4; i++) c->idct[i] = cf[i] * frnd(0.8f, 1.2f);
    static const uint16_t cws[] = { 0x27f, 0x37f, 0x7f };
    c->cw = cws[rnd() % 3];
    uint32_t w = c->width ? c->width : 64, h = c->height ? c->height : 64;
    if (!scaled) {
        c->tileW = divisor(w, rnd() % 4 == 0 ? 0 : 1); c->tileH = divisor(h, rnd() % 4 == 0 ? 0 : 1);
        if (rnd() % 25 == 0) { c->tileW = w - 1; c->flags &= ~0x40; }   // size not a multiple of the tile: error 0x15
        if (c->tileW == 0) c->tileW = 1;
        c->offX = rnd(); c->offY = rnd();
    } else {
        c->tileW = 4 + rnd() % 60; c->tileH = 4 + rnd() % 60;
        uint32_t nx = divisor(w, 1), ny = divisor(h, 1);                // strips per row / column
        c->offX = c->tileW * nx; c->offY = c->tileH * ny;
        if (c->offX > 60000 || c->offY > 60000 || w * c->tileW / c->offX != w / nx) { c->tileW = 8; c->tileH = 8; c->offX = 8 * nx; c->offY = 8 * ny; }
    }
    if (c->tileW * c->tileH > 40000) { c->tileW = 16; c->tileH = 16; }
    if (scaled && (c->tileW * c->tileH > 4096)) { c->tileW = 16; c->tileH = 16; c->offX = 16; c->offY = 16; }
    c->thread = 0;
}

static void describe(const Case* c, int fi, int k)
{
    printf("  %s case %d mode %u flags %04x tile %ux%u off %ux%u alloc %u bias %d %d %d cw %04x%s size %ux%u/%u\n", c->name, k, c->mode, c->flags, c->tileW, c->tileH,
           c->offX, c->offY, c->allocFlags, c->bias[0], c->bias[1], c->bias[2], c->cw, c->mut ? " MUT" : "", c->width, c->height, c->ncomp);
}

// Fills g_names with the JPEG files, sorted.
static void find_files(void)
{
    DIR* dd = opendir(DATADIR "backdrop"); struct dirent* e;
    while ((e = readdir(dd))) if (e->d_name[0] != '.' && g_nname < 128) {
        uint32_t n; uint8_t* b = load_file(e->d_name, &n);
        if (b && n > 4 && b[0] == 0xff && b[1] == 0xd8) g_names[g_nname++] = strdup(e->d_name);
        free(b); }
    closedir(dd);
    for (int i = 0; i < g_nname; i++) for (int j = i + 1; j < g_nname; j++) if (strcmp(g_names[i], g_names[j]) > 0) { const char* t = g_names[i]; g_names[i] = g_names[j]; g_names[j] = t; }
}
