// RE_64: the C library for the game's code and scripts, and libjpeg and zlib with their usual 64-bit structures. The game has a
// jpeg_decompress_struct of its own, and both libraries call the game's services through tables. In between: this.
#ifdef RE_64

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <jpeglib.h>

#include "re/hook.h"

// ---- C library ----
// The scripts call some of these.

#include <ctype.h>
#include <string.h>
#include <strings.h>

char* _strupr(char* s);

void* re_memset(void* p, int c, uint32_t n) { return memset(p, c, n); }
void* re_memcpy(void* d, const void* s, uint32_t n) { return memcpy(d, s, n); }
void* re_memmove(void* d, const void* s, uint32_t n) { return memmove(d, s, n); }
uint32_t re_fread(void* p, uint32_t size, uint32_t n, FILE* f) { return (uint32_t)fread(p, size, n, f); }
uint32_t re_fwrite(const void* p, uint32_t size, uint32_t n, FILE* f) { return (uint32_t)fwrite(p, size, n, f); }
int re_fseek(FILE* f, int offset, int whence) { return fseek(f, offset, whence); }
int re_strcmp(const char* a, const char* b) { return strcmp(a, b); }
char* re_strcpy(char* d, const char* s) { return strcpy(d, s); }
char* re_strcat(char* d, const char* s) { return strcat(d, s); }
uint32_t re_strlen(const char* s) { return (uint32_t)strlen(s); }
char* re_strchr(const char* s, int c) { return strchr(s, c); }
int re_atol(const char* s) { return atoi(s); }
int re_atoi(const char* s) { return atoi(s); }
char* re__strupr(char* s) { return _strupr(s); }
int re__stricmp(const char* a, const char* b) { return strcasecmp(a, b); }
int re__strnicmp(const char* a, const char* b, uint32_t n) { return strncasecmp(a, b, n); }

// printf of a 32-bit program: "l" changes nothing, "ll" and "I64" are 64 bits. One conversion after another, by the
// system's snprintf. Returns the length; writes at most `size` bytes.
#undef sprintf
#undef vsprintf
#undef printf
#undef fprintf
#undef sscanf
static int Format(char* out, size_t size, const char* f, va_list args)
{
    va_list ap;
    va_copy(ap, args);
    size_t n = 0;
    while (*f) {
        char* to = n < size ? out + n : NULL;
        const size_t room = n < size ? size - n : 0;
        if (*f != '%' || f[1] == '%') {
            if (room > 1)
                *to = *f;
            f += *f == '%' ? 2 : 1;
            n++;
            continue;
        }
        char spec[32] = "%";
        size_t k = 1;
        int wide = 0;
        for (f++; *f && strchr("-+ #0123456789.*", *f); f++) {
            if (*f == '*')
                k += (size_t)snprintf(spec + k, k < 20 ? 12 : 0, "%d", va_arg(ap, int));
            else if (k < 20)
                spec[k++] = *f;
        }
        if (strncmp(f, "I64", 3) == 0)
            f += 3, wide = 1;
        else if (strncmp(f, "ll", 2) == 0)
            f += 2, wide = 1;
        else if (*f == 'l' || *f == 'L')
            f++;
        else
            while (*f == 'h')
                spec[k++] = *f++;
        if (wide)
            spec[k++] = 'l', spec[k++] = 'l';
        if (!*f)
            break;
        const char c = *f++;
        spec[k++] = c;
        spec[k] = 0;
        int got = 0;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-nonliteral"
        if (strchr("eEfFgG", c))
            got = snprintf(to, room, spec, va_arg(ap, double));
        else if (c == 's' || c == 'p')
            got = snprintf(to, room, spec, va_arg(ap, void*));
        else if (wide)
            got = snprintf(to, room, spec, va_arg(ap, long long));
        else if (strchr("diouxXc", c))
            got = snprintf(to, room, spec, va_arg(ap, int));
#pragma clang diagnostic pop
        n += got > 0 ? (size_t)got : 0;
    }
    va_end(ap);
    if (size)
        out[n < size ? n : size - 1] = 0;
    return (int)n;
}

int re_vsprintf(char* out, const char* format, va_list args) { return Format(out, 0x7fffffff, format, args); }

int re_sprintf(char* out, const char* format, ...)
{
    va_list a;
    va_start(a, format);
    const int n = Format(out, 0x7fffffff, format, a);
    va_end(a);
    return n;
}

static int Print(FILE* f, const char* format, va_list a)
{
    const int n = Format(NULL, 0, format, a);
    char* text = malloc((size_t)n + 1);
    Format(text, (size_t)n + 1, format, a);
    fwrite(text, 1, (size_t)n, f);
    free(text);
    return n;
}

int re_printf(const char* format, ...)
{
    va_list a;
    va_start(a, format);
    const int n = Print(stdout, format, a);
    va_end(a);
    return n;
}

int re_fprintf(FILE* f, const char* format, ...)
{
    va_list a;
    va_start(a, format);
    const int n = Print(f, format, a);
    va_end(a);
    return n;
}

// scanf: "%ld" stores 32 bits too. "%lf" stays a double.
int re_sscanf(const char* text, const char* format, ...)
{
    char f[512];
    size_t k = 0;
    int spec = 0;
    void* to[16];
    for (const char* s = format; *s && k < sizeof f - 1; s++) {
        if (*s == '%')
            spec = !spec;
        else if (spec && *s == 'l' && s[1] && strchr("dioux", tolower((unsigned char)s[1])))
            continue;
        else if (spec && (isalpha((unsigned char)*s) || *s == '['))
            spec = *s == 'l' || *s == 'h';
        f[k++] = *s;
    }
    f[k] = 0;
    va_list a;
    va_start(a, format);
    for (int i = 0; i < 16; i++)     // more than are there does no harm: sscanf takes those of its format
        to[i] = (void*)va_arg(a, uintptr_t);
    va_end(a);
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-nonliteral"
#pragma clang diagnostic ignored "-Wformat-security"
    return sscanf(text, f, to[0], to[1], to[2], to[3], to[4], to[5], to[6], to[7], to[8], to[9], to[10], to[11], to[12], to[13],
        to[14], to[15]);
#pragma clang diagnostic pop
}

// ---- the game's services as the libraries want them (third_party/patches: insane.h, filio.h) ----

typedef struct GameMemory { void*(* Alloc)(uint32_t, const char*, int); void (* Free)(void*, const char*, int); } GameMemory;
typedef struct GameFile {
    void*(* Open)(const char*, const char*);
    void (* Close)(void*);
    int (* Read)(void*, void*, int);
    int (* Write)(void*, const void*, int);
    int (* Tell)(void*);
    void (* Seek)(void*, int, int);
    void (* Flush)(void*);
} GameFile;
typedef struct InsaneMemoryService { void*(*Alloc)(unsigned, const char*, int); void (*Free)(void*, const char*, int); } InsaneMemoryService;
typedef struct InsaneFilio {
    void*(*Open)(const char*, const char*);
    void (*Close)(void*);
    int (*Read)(void*, void*, int);
    int (*Write)(void*, const void*, int);
    int (*Tell)(void*);
    void (*Seek)(void*, int, int);
    void (*Flush)(void*);
} InsaneFilio;   // InsaneFileService is its beginning
void jpeg_SetMemoryService(const InsaneMemoryService* mem);
void jpeg_SetFileService(const InsaneFilio* file);

static GameMemory* s_memory;
static GameFile* s_file;
RE_VAR(0x00708690, GameFile *, g_zfilioFilio);  // g_zfilioFilio

static void* Alloc(unsigned size, const char* file, int line) { return s_memory->Alloc(size, file, line); }
static void Free(void* p, const char* file, int line) { s_memory->Free(p, file, line); }
static int JpegRead(void* f, void* buf, int size) { return s_file->Read(f, buf, size); }

static void* Open(const char* name, const char* mode) { return g_zfilioFilio->Open(name, mode); }
static void Close(void* f) { g_zfilioFilio->Close(f); }
static int Read(void* f, void* buf, int size) { return g_zfilioFilio->Read(f, buf, size); }
static int Write(void* f, const void* buf, int size) { return g_zfilioFilio->Write(f, buf, size); }
static int Tell(void* f) { return g_zfilioFilio->Tell(f); }
static void Seek(void* f, int offset, int whence) { g_zfilioFilio->Seek(f, offset, whence); }
static void Flush(void* f) { g_zfilioFilio->Flush(f); }
static const InsaneFilio s_filio = {Open, Close, Read, Write, Tell, Seek, Flush};
const InsaneFilio* const re_filio = &s_filio;   // for zlib

void re_jpeg_SetMemoryService(GameMemory* mem)
{
    static const InsaneMemoryService service = {Alloc, Free};
    s_memory = mem;
    jpeg_SetMemoryService(&service);
}

void re_jpeg_SetFileService(GameFile* file)
{
    static const InsaneFilio service = {.Read = JpegRead};   // libjpeg only reads
    s_file = file;
    jpeg_SetFileService(&service);
}

// ---- the game's jpeg_decompress_struct: the fields that readjpeg.c reads ----

typedef struct Native { struct jpeg_decompress_struct c; struct jpeg_error_mgr err; } Native;
typedef struct GameMemMgr { void *small, * large; uint8_t**(* alloc_sarray)(void*, int, uint32_t, uint32_t); } GameMemMgr;
typedef struct GameJpeg {
    void* err;                    // +0x00
    GameMemMgr* mem;              // +0x04
    Native* native;               // +0x08 libjpeg's `progress`
    uint8_t pad0c[0x14 - sizeof(void*)];   // JpegDecompress in readjpeg.c has the same fields at the same places
    uint32_t image_width, image_height;                             // +0x1c
    int32_t num_components, jpeg_color_space;                       // +0x24
    uint8_t pad2c[0x44];
    uint32_t output_width, output_height;                           // +0x70
    uint8_t pad78[4];
    int32_t output_components;                                      // +0x7c
    uint8_t pad80[0xc];
    uint32_t output_scanline;                                       // +0x8c
} GameJpeg;

static void Show(GameJpeg* g)
{
    const struct jpeg_decompress_struct* c = &g->native->c;
    g->image_width = c->image_width;
    g->image_height = c->image_height;
    g->num_components = c->num_components;
    g->jpeg_color_space = c->jpeg_color_space;
    g->output_width = c->output_width;
    g->output_height = c->output_height;
    g->output_components = c->output_components;
    g->output_scanline = c->output_scanline;
}

static uint8_t** AllocRows(void* cinfo, int pool, uint32_t bytes, uint32_t rows)
{
    const j_common_ptr c = (j_common_ptr)&((GameJpeg*)cinfo)->native->c;
    uint8_t** list = c->mem->alloc_small(c, pool, rows * sizeof *list);
    JSAMPARRAY full = c->mem->alloc_sarray(c, pool, bytes, rows);
    for (uint32_t i = 0; i < rows; i++)
        list[i] = full[i];
    return list;
}

void* re_jpeg_std_error(void* err) { return err; }   // Native.err instead

void re_jpeg_CreateDecompress(GameJpeg* g, int version, uint32_t size)
{
    static GameMemMgr mem;
    (void)size;
    Native* n = calloc(1, sizeof *n);
    n->c.err = jpeg_std_error(&n->err);
    jpeg_CreateDecompress(&n->c, version, sizeof n->c);
    mem.alloc_sarray = AllocRows;
    g->mem = &mem;
    g->native = n;
}

void re_jpeg_stdio_src(GameJpeg* g, void* file) { jpeg_stdio_src(&g->native->c, file); }

int re_jpeg_read_header(GameJpeg* g, int needImage)
{
    const int r = jpeg_read_header(&g->native->c, (boolean)needImage);
    Show(g);
    return r;
}

int re_jpeg_start_decompress(GameJpeg* g)
{
    const int r = jpeg_start_decompress(&g->native->c);
    Show(g);
    return r;
}

uint32_t re_jpeg_read_scanlines(GameJpeg* g, uint8_t** rows, uint32_t count)
{
    uint32_t done = 0;
    for (; done < count; done++) {
        JSAMPROW row = rows[done];
        if (jpeg_read_scanlines(&g->native->c, &row, 1) == 0)
            break;
    }
    g->output_scanline = g->native->c.output_scanline;
    return done;
}

int re_jpeg_finish_decompress(GameJpeg* g) { return jpeg_finish_decompress(&g->native->c); }

void re_jpeg_destroy_decompress(GameJpeg* g)
{
    jpeg_destroy_decompress(&g->native->c);
    free(g->native);
    g->native = NULL;
    g->mem = NULL;   // as libjpeg leaves it
}

#endif
