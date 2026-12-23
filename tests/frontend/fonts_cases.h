// The cases of t_fonts.c and t_fonts_native.c: random calls of the font and layer functions with the game's own fonts. What
// they leave behind is written down without addresses, so that it can be compared between machines. The includer has DATADIR.
static uint32_t rs = 1;
static uint32_t rnd(void) { rs = rs * 1664525u + 1013904223u; return rs >> 8; }
static float frnd(float a, float b) { return (float)(a + ((double)b - a) * (rnd() % 100000) / 100000.0); }

// every function as a pointer: the original's or ours
#define FONT_API(X) \
    X(0x00432D40, void, Font_InitAll, (void)) \
    X(0x00432E5A, void, Font_Load, (LayerPool*, u16, u16, u16)) \
    X(0x004339A3, void, Font_LoadEffectMaterials, (s8)) \
    X(0x00433C82, void, Font_SetLayerColour, (u16, u16, u8*)) \
    X(0x00433D0E, void, Font_SetLayerAlpha, (u16, u16, s8)) \
    X(0x00434073, f32, Font_CentreLayer, (u16, u16, f32)) \
    X(0x00434254, FontLayer*, Font_GetLayer, (u16, u16)) \
    X(0x0043429A, void, Font_AddLayersToPool, (u16, u8)) \
    X(0x00434B08, void, Font_SetLayoutMode, (u8, u16, u16)) \
    X(0x0043432A, FontLayer*, Font_SetText, (u16, char*, u16, s16, s16)) \
    X(0x00436309, void, Font_SetLineOffsetFn, (void*)) \
    X(0x00436316, void, Font_SetTabStops, (u16, s16*, u8)) \
    X(0x00436370, void, Font_ClearTabStops, (u16)) \
    X(0x00435F43, u16, Font_GetSolidMaterial, (u16, s8)) \
    X(0x00435FE9, u16, Font_GetAlphaMaterial, (u16, s8)) \
    X(0x004360DC, u16, Font_GetCharWidth, (u16, s8)) \
    X(0x00436182, u16, Font_GetHeight, (u16)) \
    X(0x004361C8, u16, Font_GetMaterialWidth, (u16, s16)) \
    X(0x004363C8, s32, Font_GetLayerHeight, (u16, u16)) \
    X(0x00434B2B, FontFade*, FontFade_Create, (u16, char*, u8, u16, s16, s16)) \
    X(0x00434C53, s32, FontFade_SetText, (FontFade*, char*)) \
    X(0x00434DB0, void, FontFade_Update, (FontFade*, f32, f32)) \
    X(0x00434D59, FontLayer*, FontFade_GetFront, (FontFade*)) \
    X(0x00434D81, FontLayer*, FontFade_GetBack, (FontFade*)) \
    X(0x00434F0D, FontGlow*, FontGlow_Create, (u16, u8, u8, s16, s16, u8, f32)) \
    X(0x0043510B, void, FontGlow_Start, (FontGlow*, char*, u8)) \
    X(0x004351EF, u8, FontGlow_Update, (FontGlow*, f32)) \
    X(0x00435CA0, void, FontGlow_StartErase, (FontGlow*)) \
    X(0x0043A5B0, LayerPool*, LayerPool_Create, (u16)) \
    X(0x0043A64C, void, LayerPool_Destroy, (LayerPool*)) \
    X(0x0043A665, void, LayerPool_Add, (LayerPool*, FontLayer*, u8)) \
    X(0x0043A806, void, LayerPool_Remove, (LayerPool*, FontLayer*)) \
    X(0x0043A922, void, LayerPool_SetVisible, (LayerPool*, FontLayer*, u8)) \
    X(0x0043A97D, u8, LayerPool_GetVisible, (LayerPool*, FontLayer*)) \
    X(0x0043A9D7, void, LayerPool_SetPriority, (LayerPool*, FontLayer*, u8)) \
    X(0x0043AA6F, FontLayer*, LayerPool_BuildDrawList, (LayerPool*))
#define X(addr, ret, name, args) ret (__cdecl *name) args;
typedef struct { FONT_API(X) } Api;
#undef X

static uint32_t g_hash;
static int g_verbose;
static void put(const char* fmt, ...)
{
    char b[256];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    for (char* p = b; *p; p++) g_hash = (g_hash ^ (uint8_t)*p) * 16777619u;
    if (g_verbose) fputs(b, stdout);
}
static uint32_t bits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

// what the functions use of the game
static uint8_t* file_data(const char* name, uint32_t* n)
{
    char p[900];
    snprintf(p, sizeof p, DATADIR "%s", name);
    for (char* c = p; *c; c++) if (*c == '\\') *c = '/';
    FILE* f = fopen(p, "rb");
    if (!f) return NULL;
    fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0);
    uint8_t* d = malloc(*n + 0x40);
    memset(d, 0, *n + 0x40);
    fread(d, 1, *n, f);
    fclose(f);
    return d;
}
static char g_opened[300];
static uint32_t __stdcall c_len(s32 g, const char* n) { uint32_t l; uint8_t* d = file_data(n, &l); free(d); return d ? l + 0x40 : 0xffffffffu; }
static s32 __stdcall c_load(u32 t, u16* a, s32 g, const char* n, u16 f) { put("load %s\n", n); snprintf(g_opened, sizeof g_opened, "%s", n); return 7; }
static u8 __stdcall c_get(u32 t, u16* a, s32 s, u32 o, u32 l, void* d) { uint32_t n; uint8_t* p = file_data(g_opened, &n); memcpy(d, p, l < n ? l : n); if (l > n) memset((u8*)d + n, 0, l - n); free(p); return 0; }
static u8 __stdcall c_unload(u32 t, s32 s) { return 1; }
static uint32_t g_materials;
static u32 __fastcall c_material(HalMaterial* m, HalTexInfo* t, u32 reset)
{
    uint32_t h = 0x811c9dc5;
    for (int l = 0; l < t->mipCount; l++)
        for (uint32_t i = 0, n = (uint32_t)(t->width >> l) * (t->height >> l) / 2; i < n; i++) h = (h ^ t->mip[l][i]) * 16777619u;
    put("material %.16s %.16s flags %x %x size %u %u mips %u key %x data %08x\n", m->name, t->name, m->flags, t->flags, t->width, t->height, t->mipCount, t->colourKey, h);
    return (g_materials++ * 37 + 5) & 0x7ff;
}
static int g_asserts;
static void __cdecl c_assert(const char* e, const char* f, int l) { g_asserts++; put("assert %s %d\n", e, l); }

static s16 __cdecl line_offset(s16 line) { return (s16)(line / 3 % 40); }

typedef struct { const Api* a; LayerPool* pool; FontLayer* known[64]; int nknown; FontFade* fade; FontGlow* glow; u16 font[2]; u8 set[2][20]; } Run;
static int id_of(const Run* r, const FontLayer* l) { if (!l) return -1; for (int i = 0; i < r->nknown; i++) if (r->known[i] == l) return i; return -2; }
static void put_layer(const FontLayer* l)
{
    put(" %ux%u flags %x at %08x %08x fog %08x scale %08x %08x rgba %02x%02x%02x%02x:", l->cols, l->rows, l->flags, bits(l->x), bits(l->y), bits(l->fog),
        bits(l->scaleX), bits(l->scaleY), l->rgba[0], l->rgba[1], l->rgba[2], l->rgba[3]);
    for (u32 i = 0; l->tiles && i < l->cols; i++) put(" %u", l->tiles[i]);
    for (u32 i = 0; l->positions && i < l->cols; i++) put(" %d,%d", l->positions[i * 2], l->positions[i * 2 + 1]);
    put("\n");
}
static void put_state(const Run* r)
{
    put("pool %u/%u:", r->pool->NumLayers, r->pool->MaxNumLayers);
    for (u32 i = 0; i < r->pool->NumLayers; i++) put(" %d/%u/%u", id_of(r, r->pool->Items[i].layer), r->pool->Items[i].priority, r->pool->Items[i].visible);
    put("\ndraw:");
    const FontLayer* prev = NULL;
    int n = 0;
    for (FontLayer* l = r->a->LayerPool_BuildDrawList(r->pool); l && n < 64; prev = l, l = l->next, n++) put(" %d%s", id_of(r, l), l->prev == prev ? "" : "!");
    put("\n");
    for (int i = 0; i < r->nknown; i++) { put("layer %d", i); put_layer(r->known[i]); }
    if (r->fade) put("fade %u %d %08x %u %u\n", r->fade->front, r->fade->direction, bits(r->fade->alpha), r->fade->font, r->fade->layer);
    if (r->glow) put("glow %08x %08x shown %u of %u len %u %u %u %u\n", bits(r->glow->timer), bits(r->glow->trailTimer), r->glow->shown, r->glow->total, r->glow->GlowLen, r->glow->erasing, r->glow->started, r->glow->endReported);
}
// Words of up to four letters: they fit into the narrowest wrap width used, else the original searches for a space before the
// start of the text.
// (Random arguments are drawn one by one before a call: compilers evaluate arguments in different orders.)
static char* text(void)
{
    static char buf[64][64];
    static int at;
    char* b = buf[at++ & 63];
    int n = 1 + rnd() % 60, word = 0;
    for (int i = 0; i < n; i++) {
        static const char other[] = "\n\n~\t\1\2\3\4\5\6\7\x1f";
        uint32_t k = rnd() % 24;
        if (word >= 4 || (k < 4 && i)) { b[i] = ' '; word = 0; }
        else { b[i] = k == 5 ? other[rnd() % 12] : k == 6 ? (char)(rnd() % 255 + 1) : k < 14 ? (char)('A' + rnd() % 26) : (char)('a' + rnd() % 26); word++; }
    }
    b[n] = 0;
    return b;
}

static void run_case(const Api* a, int k)
{
    static s16 tabs[4] = {20, 45, 70, 100};
    Run r = {.a = a};
    rs = k * 104729 + 1;
    g_hash = 0x811c9dc5;
    a->Font_InitAll();
    a->Font_SetLineOffsetFn((void*)line_offset);
    a->Font_LoadEffectMaterials(k & 1);
    r.pool = a->LayerPool_Create(60);
    r.font[0] = k % 12;
    r.font[1] = (r.font[0] + 1 + rnd() % 11) % 12;
    int layers[2];
    for (int f = 0; f < 2; f++) {
        layers[f] = 6 + rnd() % 15;
        LayerPool* pool = rnd() % 6 ? r.pool : NULL;
        a->Font_Load(pool, r.font[f], layers[f], 64);
        for (int i = 0; i < layers[f]; i++) r.known[r.nknown++] = a->Font_GetLayer(r.font[f], i);
        if (rnd() % 4) a->Font_AddLayersToPool(r.font[f], rnd() % 40);
    }
    int ops = 60;
    for (int o = 0; o < ops; o++) {
        int f = rnd() % 2, l = rnd() % layers[f], op = rnd() % 22;
        u16 font = r.font[f];
        put("op %d font %u layer %d\n", op, font, l);
        switch (op) {
        case 0: case 1: case 2: {
            static const u8 modes[] = {1, 2, 4, 6, 9, 0xc, 0x10, 0x14, 0xe, 0x18};
            u8 mode = modes[rnd() % 10];
            u16 centre = 200 + rnd() % 500, wrap = 500 + rnd() % 200;
            a->Font_SetLayoutMode(mode, centre, wrap);
            s16 x = rnd() % 700 - 350, y = rnd() % 500 - 250;
            char* t = text();
            if (rnd() % 12 == 0) *t = 0;
            put("-> %d", id_of(&r, a->Font_SetText(font, t, l, x, y)));
            put(" [%s]\n", t);                                  // the wrap changes the text
            r.set[f][l] = 1;
            break;
        }
        case 3: { u8 c[3] = {rnd(), rnd(), rnd()}; a->Font_SetLayerColour(font, l, c); break; }
        case 4: case 5: a->Font_SetLayerAlpha(font, l, rnd() % 3 ? (s8)rnd() : (s8)-(rnd() % 3)); break;
        case 6: if (r.set[f][l] && a->Font_GetLayer(font, l)->cols) put("-> %08x\n", bits(a->Font_CentreLayer(font, l, frnd(0.2f, 3.0f)))); break;
        case 7: if (r.set[f][l] && a->Font_GetLayer(font, l)->cols) put("-> %d\n", a->Font_GetLayerHeight(font, l)); break;
        case 8: if (rnd() % 3) a->Font_SetTabStops(font, tabs, 1 + rnd() % 4); else a->Font_ClearTabStops(font); break;
        case 9: {
            s8 c = rnd();
            u16 s = a->Font_GetSolidMaterial(font, c), t = a->Font_GetAlphaMaterial(font, c);
            put("-> %u %u %u %u %u\n", s, t, a->Font_GetCharWidth(font, c), a->Font_GetHeight(font), a->Font_GetMaterialWidth(font, rnd() % 2 ? s : t));
            break;
        }
        case 10: if (r.pool->NumLayers < 50) { FontLayer* x = r.known[rnd() % r.nknown]; a->LayerPool_Add(r.pool, x, rnd() % 40); } break;
        case 11: a->LayerPool_Remove(r.pool, r.known[rnd() % r.nknown]); break;
        case 12: { FontLayer* x = r.known[rnd() % r.nknown]; a->LayerPool_SetVisible(r.pool, x, rnd() % 2); put("-> %u\n", a->LayerPool_GetVisible(r.pool, x)); break; }
        case 13: { FontLayer* x = r.known[rnd() % r.nknown]; a->LayerPool_SetPriority(r.pool, x, rnd() % 40); } break;
        case 14: case 15: case 16:
            if (!r.fade) { char* t = text(); u8 rate = 1 + rnd() % 30; s16 x = rnd() % 600 - 300, y = rnd() % 400 - 200; r.fade = a->FontFade_Create(font, t, rate, l < layers[f] - 1 ? l : 0, x, y); }
            else if (rnd() % 3 == 0) put("-> %d\n", a->FontFade_SetText(r.fade, text()));
            else { float scale = rnd() % 2 ? 1.0f : frnd(0.0f, 1.0f); a->FontFade_Update(r.fade, scale, frnd(0.0f, 0.2f)); put("-> %d %d\n", id_of(&r, a->FontFade_GetFront(r.fade)), id_of(&r, a->FontFade_GetBack(r.fade))); }
            break;
        default:
            if (!r.glow) {
                if (!a->Font_GetLayer(font, 0) || r.pool->NumLayers > 50) break;
                u8 rate = 1 + rnd() % 200, alpha = rnd();
                s16 x = rnd() % 600 - 300, y = rnd() % 400 - 200;
                r.glow = a->FontGlow_Create(font, rate, l, x, y, alpha, frnd(0.5f, 2.5f));
                r.known[r.nknown++] = (FontLayer*)r.glow;
                r.known[r.nknown++] = r.glow->glowLayer;
            } else if (!r.glow->started && !r.glow->erasing && r.glow->pool) {
                char* t = text();
                if (*t == ' ' || strlen(t) < 4) strcpy(t, "Glow");
                a->FontGlow_Start(r.glow, t, 1 + rnd() % 20);
                // nothing to type: the original reads what is in front of the text's glyphs
                if (r.glow->total == 0) a->FontGlow_Start(r.glow, strcpy(t, "Glow"), 5);
            } else if (r.glow->started && r.glow->shown == r.glow->total && rnd() % 5 == 0 && r.known[0]) {
                a->FontGlow_StartErase(r.glow);
            } else if (r.glow->started || r.glow->erasing) {
                FontLayer* t = a->Font_GetLayer(r.glow->font, r.glow->layer);
                if (t->cols && t->positions) put("-> %u\n", a->FontGlow_Update(r.glow, frnd(0.0f, 0.08f)));
            }
        }
        put_state(&r);
    }
    printf("case %d fonts %u %u: %d ops, %u materials, %d asserts, state %08x\n", k, r.font[0], r.font[1], ops, g_materials, g_asserts, g_hash);
    a->LayerPool_Destroy(r.pool);
}

// Runs cases first..first+count-1, each in a process of its own.
#include <sys/wait.h>
static void run_cases(const Api* a, int first, int count)
{
    for (int k = first; k < first + count; k++) {
        fflush(stdout);
        pid_t p = fork();
        if (p == 0) { alarm(20); run_case(a, k); fflush(stdout); _exit(0); }
        int st;
        waitpid(p, &st, 0);
        if (!WIFEXITED(st) || WEXITSTATUS(st)) printf("case %d status %d\n", k, WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st));
    }
}
