// RE_S30: the device side of the modern renderer (bgfx_glue/modern_dev.c) on OpenGL ES 2, for the Mali-400. Not original
// code. modern_exec.c makes the vertices and draws as for bgfx; here they are drawn with GL calls. What the Mali-400 cannot do
// is left out: antialiasing, lighting on the GPU, ray-traced shadows, ambient occlusion. Lighting "dynamic" is the original's
// with the models' shadows on the terrain: SunMaps draws the models white as the sun sees them, and the terrain is darkened
// where its place in that picture is white. There are no depths in it (the Mali-400 has no precise numbers per pixel): models
// do not shadow each other, and ground on the sun's side of a model, on the same ray, is darkened too.
//
// As in modern_dev.c one thread of our own (RenderThread) makes every GL call, since the HAL is called from the window thread,
// the game thread and the cursor's timer thread; Call() runs a function there and waits for it. There is a back picture, which
// the display lists draw into, and a front picture, which is on screen; modern_Flip exchanges them. The 2D shell writes into
// s_soft, which is drawn over the front picture on unlock.
//
// The pictures are drawn as OpenGL does, bottom row first; the vertex shader turns the game's y.
#if defined RE_MODERN_RENDERER && defined RE_S30
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <bgfx/c99/bgfx.h>
#include "bgfx_glue/modern.h"
#include "dx_glue/menu_scale.h"
#include "dx_glue/windowed.h"
#include "gsys/gsys.h"
#include "s30/s30.h"

#define g_hMainWnd RE_GLOBAL(0x00796628, HWND)

u32  hmap_Init(void);
void hmap_Shutdown(void);

static struct { s16 width, height, top, bottom; u32 bpp, vsync; } s_mode;   // as the game asked
static s32 s_w, s_h;                      // real size of the pictures

// render thread only
static GLuint s_color[2], s_fbo[2], s_depth;
static GLuint s_white, s_softTex, s_smallTex, s_smallFbo;
static u16 s_softTexW, s_softTexH, s_smallW, s_smallH;
static u32 s_softTexBpp;
static GLuint s_vbo;
static u32 s_vboSize;
static D3DTLVERTEX* s_compact;            // the part of ModernVert the shaders read
static u32 s_compactMax;
static int s_front;                       // index of the front picture
static int s_haveTargets;
static DWORD s_shown;                     // when the screen last got a picture
static int s_owed;                        // it has not got the newest one
static int s_depthBits;
static GLuint s_sunTex[MODERN_SUN_TILES], s_sunFbo[MODERN_SUN_TILES], s_sunVbo, s_sunProgram;   // SunMaps; 0 until needed
static GLint s_sunX, s_sunY;

// the 2D shell's picture
static u8 *s_soft, *s_backCopy;
static u32 s_softW, s_softH, s_softBpp;   // 16: 565, 32: xRGB
static int s_stale;                       // the front picture is newer than s_soft
static int s_lockedBack;

// ---- textures behind bgfx-like handles (bgfx/c99/bgfx.h) ----

enum { MAX_HANDLES = 8192 };
static struct GlTex { GLuint name; u16 w, h; u32 sampler; u8 used, mips; } s_texs[MAX_HANDLES];
static u16 s_texFree;                     // lowest index that may be free

const bgfx_memory_t* bgfx_alloc(uint32_t size)
{
    bgfx_memory_t* m = malloc(sizeof *m + size);
    if (!m)
        return NULL;
    m->data = (uint8_t*)(m + 1);
    m->size = size;
    return m;
}

bgfx_texture_handle_t bgfx_create_texture_2d(uint16_t width, uint16_t height, bool hasMips, uint16_t numLayers,
                                             bgfx_texture_format_t format, uint64_t flags, const bgfx_memory_t* mem,
                                             uint64_t external)
{
    (void)numLayers, (void)format, (void)flags, (void)external;
    bgfx_texture_handle_t h = {UINT16_MAX};
    for (u32 i = s_texFree; i < MAX_HANDLES; i++)
        if (!s_texs[i].used) {
            h.idx = (u16)i;
            break;
        }
    if (h.idx == UINT16_MAX)
        return h;
    s_texFree = (u16)(h.idx + 1);
    struct GlTex* t = &s_texs[h.idx];
    memset(t, 0, sizeof *t);
    t->used = 1;
    t->w = width;
    t->h = height;
    t->mips = hasMips;
    t->sampler = UINT32_MAX;
    glGenTextures(1, &t->name);
    glBindTexture(GL_TEXTURE_2D, t->name);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, mem ? mem->data : NULL);
    for (u32 m = 1, w = width, hh = height; hasMips && (w > 1 || hh > 1); m++) {
        w = w > 1 ? w / 2 : 1;
        hh = hh > 1 ? hh / 2 : 1;
        glTexImage2D(GL_TEXTURE_2D, (GLint)m, GL_RGBA, (GLsizei)w, (GLsizei)hh, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    }
    free((void*)mem);
    return h;
}

void bgfx_update_texture_2d(bgfx_texture_handle_t handle, uint16_t layer, uint8_t mip, uint16_t x, uint16_t y, uint16_t width,
                            uint16_t height, const bgfx_memory_t* mem, uint16_t pitch)
{
    (void)layer, (void)pitch;
    if (handle.idx < MAX_HANDLES && s_texs[handle.idx].used && mem) {
        glBindTexture(GL_TEXTURE_2D, s_texs[handle.idx].name);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, mip, x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, mem->data);
    }
    free((void*)mem);
}

void bgfx_destroy_texture(bgfx_texture_handle_t handle)
{
    if (handle.idx >= MAX_HANDLES || !s_texs[handle.idx].used)
        return;
    glDeleteTextures(1, &s_texs[handle.idx].name);
    s_texs[handle.idx].used = 0;
    if (handle.idx < s_texFree)
        s_texFree = handle.idx;
}

static void SetSampler(struct GlTex* t, u32 sampler)
{
    if (t->sampler == sampler)
        return;
    t->sampler = sampler;
    const int point = (sampler & BGFX_SAMPLER_MIN_POINT) != 0;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, (sampler & BGFX_SAMPLER_U_CLAMP) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, (sampler & BGFX_SAMPLER_V_CLAMP) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, point ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                    t->mips ? (point ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_NEAREST) : (point ? GL_NEAREST : GL_LINEAR));
}

// A texture for pictures of our own (screen-sized, not a power of 2): clamped, smooth.
static GLuint PlainTexture(u32 w, u32 h, GLenum format, GLenum type)
{
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, (GLint)format, (GLsizei)w, (GLsizei)h, 0, format, type, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    return t;
}

// ---- programs ----

// The texture stage, alpha test and fog of the Direct3D 6 backend (bgfx_glue/shaders/game_fs.sh without the GPU lighting and
// the shadows), one program for each combination, made when first needed.
//   clip: the vertices are in clip space (vs_game.sc's u_clip.w); colour, alpha: 0 vertex, 1 texture, 2 both multiplied;
//   test: no pixels of alpha 0; fog: by the depth; shadow: the models' (SunMaps), with clip only
enum { PROGRAMS = 2 * 3 * 3 * 2 * 2 * 2 };
static struct Program { GLuint id; GLint screen, clip, pixelY, fogZ, fogColor, texture, sun; } s_programs[PROGRAMS];
static int s_program = -1;                // in use

static const char s_vs[] =
    "attribute vec4 a_position;\n"
    "attribute vec4 a_color0;\n"
    "attribute vec4 a_color1;\n"
    "attribute vec2 a_texcoord0;\n"
    "uniform vec4 u_screen;\n"     // 2/width, 2/height; z,w: depth = z * u_screen.z + u_screen.w
    "uniform vec4 u_clip;\n"       // x scale, y offset of the pixel x
    "uniform vec4 u_pixelY;\n"     // x scale, y offset of the pixel y
    "uniform vec4 u_fogZ;\n"       // x z where the fog starts, y 255 / (its end - start)
    "varying vec4 v_color0;\n"
    "varying float v_fog;\n"
    "varying vec2 v_texcoord0;\n"
    "#if SHADOW\n"
    "uniform vec4 u_sun[4];\n"    // x, y in the near and in the far shadow map from the clip space x, y, w
    "varying vec2 v_near;\n"
    "varying vec2 v_far;\n"
    "#endif\n"
    "void main()\n"
    "{\n"
    "#if SHADOW\n"
    "    vec4 at = vec4(a_position.xyw, 1.0);\n"
    "    v_near = vec2(dot(u_sun[0], at), dot(u_sun[1], at));\n"
    "    v_far = vec2(dot(u_sun[2], at), dot(u_sun[3], at));\n"
    "#endif\n"
    "#if CLIP\n"
    "    float w = a_position.w;\n"
    "    float px = a_position.x * u_clip.x + w * u_clip.y;\n"
    "    float py = a_position.y * u_pixelY.x + w * u_pixelY.y;\n"
    "    gl_Position = vec4(px * u_screen.x - w, w - py * u_screen.y, (a_position.z * u_screen.z + u_screen.w) * w, w);\n"
    "    v_fog = clamp(floor(255.0 - (a_position.z - u_fogZ.x) * u_fogZ.y + 0.5), 0.0, 255.0) / 255.0;\n"
    "#else\n"
    "    float w = 1.0 / a_position.w;\n"
    "    vec3 p = vec3(a_position.x * u_screen.x - 1.0, 1.0 - a_position.y * u_screen.y, a_position.z * u_screen.z + u_screen.w);\n"
    "    gl_Position = vec4(p * w, w);\n"
    "    v_fog = a_color1.w;\n"
    "#endif\n"
    "    v_color0 = a_color0.zyxw;\n"  // stored B,G,R,A
    "    v_texcoord0 = a_texcoord0;\n"
    "}\n";

static const char s_fs[] =
    "precision mediump float;\n"
    "uniform sampler2D s_texture;\n"
    "uniform vec4 u_fogColor;\n"
    "varying vec4 v_color0;\n"
    "varying float v_fog;\n"
    "varying vec2 v_texcoord0;\n"
    "#if SHADOW\n"
    "uniform sampler2D s_near;\n"
    "uniform sampler2D s_far;\n"
    "varying vec2 v_near;\n"
    "varying vec2 v_far;\n"
    "#endif\n"
    "void main()\n"
    "{\n"
    "#if COLOR != 0 || ALPHA != 0\n"
    "    vec4 texel = texture2D(s_texture, v_texcoord0);\n"
    "#endif\n"
    "#if COLOR == 0\n"
    "    vec3 color = v_color0.xyz;\n"
    "#elif COLOR == 1\n"
    "    vec3 color = texel.xyz;\n"
    "#else\n"
    "    vec3 color = texel.xyz * v_color0.xyz;\n"
    "#endif\n"
    "#if ALPHA == 0\n"
    "    float alpha = v_color0.w;\n"
    "#elif ALPHA == 1\n"
    "    float alpha = texel.w;\n"
    "#else\n"
    "    float alpha = texel.w * v_color0.w;\n"
    "#endif\n"
    "#if TEST\n"
    "    if (alpha <= 0.0)\n"
    "        discard;\n"
    "#endif\n"
    "#if SHADOW\n"
    "    vec2 off = abs(v_near - 0.5);\n"
    "    float shade = mix(texture2D(s_far, v_far).x, texture2D(s_near, v_near).x, step(max(off.x, off.y), 0.49));\n"
    "    color *= 1.0 - 0.45 * shade;\n"
    "#endif\n"
    "#if FOG\n"
    "    color = mix(u_fogColor.xyz, color, v_fog);\n"
    "#endif\n"
    "    gl_FragColor = vec4(color, alpha);\n"
    "}\n";

static struct Program* UseProgram(int clip, int color, int alpha, int test, int fog, int shadow)
{
    const int i = ((((clip * 3 + color) * 3 + alpha) * 2 + test) * 2 + fog) * 2 + shadow;
    struct Program* p = &s_programs[i];
    if (!p->id) {
        char head[160], *vs, *fs;
        snprintf(head, sizeof head, "#define CLIP %d\n#define COLOR %d\n#define ALPHA %d\n#define TEST %d\n#define FOG %d\n"
                 "#define SHADOW %d\n", clip, color, alpha, test, fog, shadow);
        vs = malloc(sizeof head + sizeof s_vs);
        fs = malloc(sizeof head + sizeof s_fs);
        strcpy(vs, head);
        strcat(vs, s_vs);
        strcpy(fs, head);
        strcat(fs, s_fs);
        p->id = s30_LinkProgram(vs, fs);
        free(vs);
        free(fs);
        p->screen = glGetUniformLocation(p->id, "u_screen");
        p->clip = glGetUniformLocation(p->id, "u_clip");
        p->pixelY = glGetUniformLocation(p->id, "u_pixelY");
        p->fogZ = glGetUniformLocation(p->id, "u_fogZ");
        p->fogColor = glGetUniformLocation(p->id, "u_fogColor");
        p->texture = glGetUniformLocation(p->id, "s_texture");
        glUseProgram(p->id);
        glUniform1i(p->texture, 0);
        if (shadow) {
            p->sun = glGetUniformLocation(p->id, "u_sun");
            glUniform1i(glGetUniformLocation(p->id, "s_near"), 1);
            glUniform1i(glGetUniformLocation(p->id, "s_far"), 2);
        }
    }
    if (s_program != i) {
        glUseProgram(p->id);
        s_program = i;
    }
    return p;
}

// ---- render thread ----

static HANDLE s_thread, s_mutex, s_go, s_done;
static void (*s_job)(void*);
static void* s_jobArg;
static int s_up;
static int s_busy;                        // a job is under way; guarded by s_mutex

static void Frame(void);

static DWORD WINAPI RenderThread(LPVOID unused)
{
    (void)unused;
    for (;;) {
        // A picture of the shell that came too soon after the last one is shown a moment later (SoftToFront).
        if (WaitForSingleObject(s_go, s_owed ? 5 : INFINITE) == WAIT_TIMEOUT) {
            if (s_owed && s_haveTargets)
                Frame();
            continue;
        }
        if (!s_job)
            return 0;
        s_job(s_jobArg);
        SetEvent(s_done);
    }
}

// The window thread must answer messages that are sent to it meanwhile.
static void WaitAnswering(HANDLE h)
{
    MSG msg;
    while (MsgWaitForMultipleObjects(1, &h, FALSE, INFINITE, QS_SENDMESSAGE) == WAIT_OBJECT_0 + 1)
        PeekMessageA(&msg, NULL, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
}

static void Call(void (*job)(void*), void* arg)
{
    WaitAnswering(s_mutex);
    s_busy = 1;
    s_job = job;
    s_jobArg = arg;
    SetEvent(s_go);
    WaitAnswering(s_done);
    s_busy = 0;
    ReleaseMutex(s_mutex);
}

// ---- drawing ----

volatile int modern_rtDebug;
volatile int modern_noFog;

static void Target(GLuint fbo, u32 w, u32 h)
{
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, (GLsizei)w, (GLsizei)h);
}

// The vertex attributes from a D3DTLVERTEX array (s_vbo bound, or client memory).
static void Attributes(const D3DTLVERTEX* base)
{
    const GLsizei stride = sizeof(D3DTLVERTEX);
    const u8* b = (const u8*)base;
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, stride, b + offsetof(D3DTLVERTEX, sx));
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, b + offsetof(D3DTLVERTEX, color));
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, b + offsetof(D3DTLVERTEX, specular));
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, stride, b + offsetof(D3DTLVERTEX, tu));
    for (GLuint i = 0; i < 4; i++)
        glEnableVertexAttribArray(i);
}

static void Screen(struct Program* p, f32 w, f32 h)
{
    glUniform4f(p->screen, 2.0f / w, 2.0f / h, 2.0f, -1.0f);   // OpenGL's depth is -1..1
}

// One texture over the rectangle x, y, w, h (pixels from the top left) of the bound target of viewW x viewH, as it is: no
// blending, no depth. rendered: the texture is one of our pictures, bottom row first.
static void DrawPicture(u32 viewW, u32 viewH, s32 x, s32 y, s32 w, s32 h, GLuint tex, int rendered)
{
    static const u8 corner[6] = {0, 1, 2, 1, 3, 2};
    D3DTLVERTEX v[6];
    memset(v, 0, sizeof v);
    for (int i = 0; i < 6; i++) {
        const int right = corner[i] & 1, low = corner[i] >> 1;
        v[i].sx = (f32)(x + (right ? w : 0));
        v[i].sy = (f32)(y + (low ? h : 0));
        v[i].rhw = 1.0f;
        v[i].color = v[i].specular = 0xffffffffu;
        v[i].tu = (f32)right;
        v[i].tv = (f32)(rendered ? !low : low);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_FALSE);
    struct Program* p = UseProgram(0, 1, 0, 0, 0, 0);
    Screen(p, (f32)viewW, (f32)viewH);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    Attributes(v);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

u8 modern_SetGamma(f32 gamma)             // not on this screen
{
    (void)gamma;
    return 1;
}

// The front picture to the screen.
static void Frame(void)
{
    s_owed = 0;
    s32 x = 0, y = 0, w = 0, h = 0;
    int sw, sh;
    s30_ScreenSize(&sw, &sh);
    if (s_haveTargets)
        windowed_FitPicture(sw, sh, s_w, s_h, &x, &y, &w, &h);
    s_program = -1;
    s30_Present(s_haveTargets ? s_color[s_front] : 0, x, y, w, h);
    s_shown = GetTickCount();
}

// ---- jobs ----

typedef struct InitJob { int ok; } InitJob;

static void InitJobFn(void* arg)
{
    InitJob* j = arg;
    j->ok = s30_KmsInit();
    if (!j->ok)
        return;
    const char* ext = (const char*)glGetString(GL_EXTENSIONS);
    s_depthBits = ext && strstr(ext, "GL_OES_depth24") ? 24 : 16;
    static const u8 white[4] = {0xff, 0xff, 0xff, 0xff};
    glGenTextures(1, &s_white);
    glBindTexture(GL_TEXTURE_2D, s_white);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenBuffers(1, &s_vbo);
    s_vboSize = 0;
    s_haveTargets = 0;
    s_softTexW = s_smallW = 0;
    re_Log("s30: OpenGL ES 2, %d bit depth\n", s_depthBits);
}

static void FreeTargets(void)
{
    if (!s_haveTargets)
        return;
    glDeleteFramebuffers(2, s_fbo);
    glDeleteTextures(2, s_color);
    glDeleteRenderbuffers(1, &s_depth);
    s_haveTargets = 0;
}

static void ResizeJob(void* arg)          // both pictures, black
{
    (void)arg;
    FreeTargets();
    glGenRenderbuffers(1, &s_depth);
    glBindRenderbuffer(GL_RENDERBUFFER, s_depth);
    glRenderbufferStorage(GL_RENDERBUFFER, s_depthBits == 24 ? GL_DEPTH_COMPONENT24_OES : GL_DEPTH_COMPONENT16, s_w, s_h);
    for (int i = 0; i < 2; i++) {
        s_color[i] = PlainTexture((u32)s_w, (u32)s_h, GL_RGB, GL_UNSIGNED_BYTE);
        glGenFramebuffers(1, &s_fbo[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, s_fbo[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_color[i], 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s_depth);
        const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        if (status != GL_FRAMEBUFFER_COMPLETE)
            re_Log("s30: picture %dx%d incomplete (%#x)\n", s_w, s_h, status);
        glViewport(0, 0, s_w, s_h);
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
        glClearColor(0, 0, 0, 1);
        glClearDepthf(1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    s_front = 0;
    s_haveTargets = 1;
}

static void ShutdownJob(void* arg)
{
    (void)arg;
    modern_TexDestroyPending();
    FreeTargets();
    for (u32 i = 0; i < MAX_HANDLES; i++)
        if (s_texs[i].used)
            bgfx_destroy_texture((bgfx_texture_handle_t){(u16)i});
    for (int i = 0; i < PROGRAMS; i++)
        if (s_programs[i].id)
            glDeleteProgram(s_programs[i].id);
    memset(s_programs, 0, sizeof s_programs);
    if (s_softTexW)
        glDeleteTextures(1, &s_softTex);
    if (s_smallW) {
        glDeleteFramebuffers(1, &s_smallFbo);
        glDeleteTextures(1, &s_smallTex);
    }
    s_softTexW = s_smallW = 0;
    if (s_sunProgram) {
        glDeleteFramebuffers(MODERN_SUN_TILES, s_sunFbo);
        glDeleteTextures(MODERN_SUN_TILES, s_sunTex);
        glDeleteBuffers(1, &s_sunVbo);
        glDeleteProgram(s_sunProgram);
        s_sunProgram = 0;
    }
    glDeleteTextures(1, &s_white);
    glDeleteBuffers(1, &s_vbo);
    s30_KmsShutdown();
    s_owed = 0;
}

static void FrameJob(void* arg) { (void)arg; Frame(); }

static void FlipJob(void* arg)
{
    (void)arg;
    s_front ^= 1;
    Frame();
}

typedef struct SubmitJob { const ModernVert* verts; u32 vertCount; const ModernDraw* draws; u32 drawCount;
                           const ModernRt* rt; } SubmitJob;

// The models that cast shadows, white on black as the sun sees them, into s_sunTex: the near one around the eye, the far one
// wider. sun: what the terrain's shader needs to find its place in them (u_sun). 0: no shadows in this frame.
static int SunMaps(const ModernRt* rt, f32 sun[2 * MODERN_SUN_TILES][4])
{
    if (!rt->texels || rt->sunGroup < 0 || !rt->heightfield[rt->sunGroup] || !rt->sunVertCount)
        return 0;
    if (!s_sunProgram) {
        s_sunProgram = s30_LinkProgram("attribute vec4 a_position;\n"
                                       "uniform vec4 u_x;\n"
                                       "uniform vec4 u_y;\n"
                                       "void main()\n"
                                       "{\n"
                                       "    vec4 at = vec4(a_position.xyz, 1.0);\n"
                                       "    gl_Position = vec4(dot(u_x, at), dot(u_y, at), 0.0, 1.0);\n"
                                       "}\n",
                                       "precision mediump float;\n"
                                       "void main() { gl_FragColor = vec4(1.0); }\n");
        s_sunX = glGetUniformLocation(s_sunProgram, "u_x");
        s_sunY = glGetUniformLocation(s_sunProgram, "u_y");
        glGenBuffers(1, &s_sunVbo);
        glGenFramebuffers(MODERN_SUN_TILES, s_sunFbo);
        for (int i = 0; i < MODERN_SUN_TILES; i++) {
            s_sunTex[i] = PlainTexture(MODERN_SUN_TILE, MODERN_SUN_TILE, GL_RGB, GL_UNSIGNED_SHORT_5_6_5);
            glBindFramebuffer(GL_FRAMEBUFFER, s_sunFbo[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_sunTex[i], 0);
        }
    }
    glUseProgram(s_sunProgram);
    glBindBuffer(GL_ARRAY_BUFFER, s_sunVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(rt->sunVertCount * 16), rt->sunVerts, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    for (GLuint i = 1; i < 4; i++)
        glDisableVertexAttribArray(i);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 16, NULL);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0, 0, 0, 1);
    for (int i = 0; i < MODERN_SUN_TILES; i++) {
        const f32* t = rt->sunTiles[i];
        f32 row[2][4];                    // view space -> -1..1 in the map
        for (int k = 0; k < 2; k++) {
            const f32* a = rt->sunAxes + k * 4;
            for (int c = 0; c < 4; c++)
                row[k][c] = (a[c] - (c == 3 ? t[k] : 0.0f)) / t[2];
            for (int c = 0; c < 3; c++)
                sun[i * 2 + k][c] = row[k][c] * rt->sunLens[c] * 0.5f;
            sun[i * 2 + k][3] = row[k][3] * 0.5f + 0.5f;
        }
        Target(s_sunFbo[i], MODERN_SUN_TILE, MODERN_SUN_TILE);
        glDisable(GL_SCISSOR_TEST);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);        // the edge stays black: beyond it is no shadow
        glScissor(1, 1, MODERN_SUN_TILE - 2, MODERN_SUN_TILE - 2);
        glUniform4fv(s_sunX, 1, row[0]);
        glUniform4fv(s_sunY, 1, row[1]);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)rt->sunVertCount);
        glActiveTexture(GL_TEXTURE1 + (GLenum)i);
        glBindTexture(GL_TEXTURE_2D, s_sunTex[i]);
    }
    glActiveTexture(GL_TEXTURE0);
    return 1;
}

static const GLenum s_blendFactor[16] = {
    GL_ONE, GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA,
    GL_ONE_MINUS_DST_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA_SATURATE, GL_ONE, GL_ONE, GL_ONE, GL_ONE};
static const GLenum s_depthFunc[16] = {GL_ALWAYS, GL_LESS, GL_LEQUAL, GL_EQUAL, GL_GEQUAL, GL_GREATER, GL_NOTEQUAL, GL_NEVER,
                                       GL_ALWAYS, GL_ALWAYS, GL_ALWAYS, GL_ALWAYS, GL_ALWAYS, GL_ALWAYS, GL_ALWAYS, GL_ALWAYS};

static void SubmitJobFn(void* arg)        // into the back picture
{
    const SubmitJob* j = arg;
    modern_TexDestroyPending();
    if (!s_haveTargets || !j->vertCount)
        return;
    if (j->vertCount > s_compactMax) {
        free(s_compact);
        s_compactMax = j->vertCount + j->vertCount / 2;
        s_compact = malloc(s_compactMax * sizeof *s_compact);
        if (!s_compact) {
            s_compactMax = 0;
            return;
        }
    }
    for (u32 i = 0; i < j->vertCount; i++)
        s_compact[i] = j->verts[i].tl;
    f32 sun[2 * MODERN_SUN_TILES][4];
    const int shadows = SunMaps(j->rt, sun);
    const u32 bytes = j->vertCount * (u32)sizeof *s_compact;
    glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
    if (bytes > s_vboSize) {
        s_vboSize = bytes + bytes / 2;
        glBufferData(GL_ARRAY_BUFFER, s_vboSize, NULL, GL_STREAM_DRAW);
    }
    glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, s_compact);
    Target(s_fbo[s_front ^ 1], (u32)s_w, (u32)s_h);
    Attributes(NULL);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_SCISSOR_TEST);
    glActiveTexture(GL_TEXTURE0);
    s_program = -1;

    u64 lastState = ~(u64)0;
    u16 lastScissor[4] = {0xffff, 0xffff, 0xffff, 0xffff};
    GLuint lastTex = 0;
    u32 lastFog = ~0u;
    for (u32 i = 0; i < j->drawCount; i++) {
        const ModernDraw* d = &j->draws[i];
        if (d->first + d->count > j->vertCount || !d->count)
            continue;
        // states
        const u64 st = d->state;
        if (st != lastState) {
            const u64 changed = st ^ lastState;
            lastState = st;
            if (changed & (BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A)) {
                const GLboolean rgb = (st & BGFX_STATE_WRITE_RGB) ? GL_TRUE : GL_FALSE;
                glColorMask(rgb, rgb, rgb, (st & BGFX_STATE_WRITE_A) ? GL_TRUE : GL_FALSE);
            }
            if (changed & BGFX_STATE_WRITE_Z)
                glDepthMask((st & BGFX_STATE_WRITE_Z) ? GL_TRUE : GL_FALSE);
            if (changed & BGFX_STATE_DEPTH_TEST_MASK)
                glDepthFunc(s_depthFunc[(st & BGFX_STATE_DEPTH_TEST_MASK) >> BGFX_STATE_DEPTH_TEST_SHIFT]);
            if (changed & BGFX_STATE_BLEND_MASK) {
                const u32 blend = (u32)((st & BGFX_STATE_BLEND_MASK) >> BGFX_STATE_BLEND_SHIFT);
                if (blend) {
                    glEnable(GL_BLEND);
                    glBlendFunc(s_blendFactor[blend & 0xf], s_blendFactor[blend >> 4 & 0xf]);
                } else {
                    glDisable(GL_BLEND);
                }
            }
            if (changed & BGFX_STATE_CULL_MASK) {
                // bgfx's sense, as OpenGL's: anticlockwise front faces in the picture as drawn (seen on the device).
                if (st & BGFX_STATE_CULL_CW) {
                    glEnable(GL_CULL_FACE);
                    glCullFace(GL_BACK);
                } else if (st & BGFX_STATE_CULL_CCW) {
                    glEnable(GL_CULL_FACE);
                    glCullFace(GL_FRONT);
                } else {
                    glDisable(GL_CULL_FACE);
                }
            }
        }
        if (memcmp(d->scissor, lastScissor, sizeof lastScissor) != 0) {
            memcpy(lastScissor, d->scissor, sizeof lastScissor);
            glScissor(d->scissor[0], s_h - d->scissor[1] - d->scissor[3], d->scissor[2], d->scissor[3]);
        }
        // texture
        GLuint tex = s_white;
        int color = 0, alpha = 0;
        if (d->texture != UINT16_MAX) {
            const u16 h = modern_TexBind(d->texture);
            if (h < MAX_HANDLES && s_texs[h].used) {
                tex = s_texs[h].name;
                color = d->colorSource;
                alpha = d->alphaSource;
                if (tex != lastTex) {
                    glBindTexture(GL_TEXTURE_2D, tex);
                    lastTex = tex;
                }
                SetSampler(&s_texs[h], d->sampler);
            }
        }
        if (tex == s_white) {
            color = alpha = 0;
            if (lastTex != tex) {
                glBindTexture(GL_TEXTURE_2D, tex);
                lastTex = tex;
            }
        }
        const int fog = d->fog && !modern_noFog;
        const int clip = d->clipSpace != 0;
        const int shadow = shadows && clip && d->shadowed == (0x80 | (j->rt->sunGroup + 1));   // terrain
        const int before = s_program;
        struct Program* p = UseProgram(clip, color > 2 ? 2 : color, alpha > 2 ? 2 : alpha, d->dropAlpha0 != 0, fog,
                                       shadow);
        if (before != s_program) {
            lastFog = ~0u, Screen(p, (f32)s_w, (f32)s_h);
            if (shadow)
                glUniform4fv(p->sun, 2 * MODERN_SUN_TILES, sun[0]);
        }
        if (clip) {
            glUniform4f(p->clip, d->pixel[0], d->pixel[1], 0, 1);
            glUniform4f(p->pixelY, d->pixel[2], d->pixel[3], 0, 0);
            glUniform4f(p->fogZ, d->fogZ[0], d->fogZ[1], d->fogZ[2], d->fogZ[3]);
        }
        if (fog && d->fogColor != lastFog) {
            lastFog = d->fogColor;
            glUniform4f(p->fogColor, (f32)(d->fogColor & 0xff) / 255.0f, (f32)(d->fogColor >> 8 & 0xff) / 255.0f,
                        (f32)(d->fogColor >> 16 & 0xff) / 255.0f, 1.0f);
        }
        glDrawArrays(GL_TRIANGLES, (GLint)d->first, (GLsizei)d->count);
    }
    glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

static void SoftToFront(void* arg)        // the shell's picture, as large as the front picture
{
    (void)arg;
    if (s_softTexW != s_softW || s_softTexH != s_softH || s_softTexBpp != s_softBpp) {
        if (s_softTexW)
            glDeleteTextures(1, &s_softTex);
        s_softTexW = (u16)s_softW;
        s_softTexH = (u16)s_softH;
        s_softTexBpp = s_softBpp;
        s_softTex = s_softBpp == 16 ? PlainTexture(s_softW, s_softH, GL_RGB, GL_UNSIGNED_SHORT_5_6_5)
                                    : PlainTexture(s_softW, s_softH, GL_RGBA, GL_UNSIGNED_BYTE);
    }
    glBindTexture(GL_TEXTURE_2D, s_softTex);
    if (s_softBpp == 16) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)s_softW, (GLsizei)s_softH, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, s_soft);
    } else {
        const u32 n = s_softW * s_softH;
        u32* out = malloc(n * 4);
        if (!out)
            return;
        const u32* in = (const u32*)s_soft;
        for (u32 i = 0; i < n; i++)
            out[i] = (in[i] >> 16 & 0xff) | (in[i] & 0xff00) | (in[i] & 0xff) << 16 | 0xff000000u;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)s_softW, (GLsizei)s_softH, GL_RGBA, GL_UNSIGNED_BYTE, out);
        free(out);
    }
    Target(s_fbo[s_front], (u32)s_w, (u32)s_h);
    DrawPicture((u32)s_w, (u32)s_h, 0, 0, s_w, s_h, s_softTex, 0);
    // The shell unlocks several times per picture, for the cursor alone too: not each time may wait for the screen. What
    // is not shown at once RenderThread shows a moment later.
    s_owed = GetTickCount() - s_shown < 12;
    if (!s_owed)
        Frame();
}

typedef struct ReadJob { int back; u32 w, h; u32* rgba; int ok; } ReadJob;

static void ReadJobFn(void* arg)          // a picture as w x h RGBA8, top row first
{
    ReadJob* j = arg;
    if (!s_haveTargets)
        return;
    if (s_smallW != j->w || s_smallH != j->h) {
        if (s_smallW) {
            glDeleteFramebuffers(1, &s_smallFbo);
            glDeleteTextures(1, &s_smallTex);
        }
        s_smallW = (u16)j->w;
        s_smallH = (u16)j->h;
        s_smallTex = PlainTexture(j->w, j->h, GL_RGBA, GL_UNSIGNED_BYTE);
        glGenFramebuffers(1, &s_smallFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, s_smallFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_smallTex, 0);
    }
    Target(s_smallFbo, j->w, j->h);
    DrawPicture(j->w, j->h, 0, 0, (s32)j->w, (s32)j->h, s_color[s_front ^ (j->back != 0)], 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, (GLsizei)j->w, (GLsizei)j->h, GL_RGBA, GL_UNSIGNED_BYTE, j->rgba);
    for (u32 y = 0; y < j->h / 2; y++) {  // bottom row first
        u32 *a = j->rgba + y * j->w, *b = j->rgba + (j->h - 1 - y) * j->w;
        for (u32 x = 0; x < j->w; x++) {
            const u32 t = a[x];
            a[x] = b[x];
            b[x] = t;
        }
    }
    j->ok = 1;
}

// ---- HAL interface ----

void modern_EnumerateDevices(VideoDeviceList* list)
{
    static struct { u16 w, h; u8 bpp, pad; } modes[32];
    u8 count = 0;
    DEVMODEA dm = {.dmSize = sizeof dm};
    for (DWORD i = 0; count < 32 && EnumDisplaySettingsA(NULL, i, &dm); i++) {
        int known = 0;
        for (u32 k = 0; k < count; k++)
            known |= modes[k].w == dm.dmPelsWidth && modes[k].h == dm.dmPelsHeight;
        if (!known) {
            modes[count].w = (u16)dm.dmPelsWidth;
            modes[count].h = (u16)dm.dmPelsHeight;
            modes[count++].bpp = 16;
        }
    }
    if (list->count < VIDEO_DEVICES) {
        const u32 n = list->count++;
        list->driverType[n] = VIDEO_DRIVER_MODERN;
        list->ddrawDevice[n] = 0;
        list->modes[n] = modes;
        list->numModes[n] = count;
        strcpy(list->devices[n].name, "OpenGL ES");
    }
}

int modern_SelectByName(const VideoDeviceList* list, const char* name)
{
    (void)name;   // whatever was asked for: there is only the one
    for (u32 i = 0; i < list->count; i++)
        if (list->driverType[i] == VIDEO_DRIVER_MODERN)
            return (int)i;
    return -1;
}

u8 modern_Init(s16 width, s16 height, u32 bpp, s16 borderTop, s16 borderBottom, u32 vsync, u32 api)
{
    (void)api;
    if (!modern_AllocVerts() || !(u8)hmap_Init())
        return 0;
    modern_LoadOptions();
    s_mutex = CreateMutexA(NULL, FALSE, NULL);
    s_go = CreateEventA(NULL, FALSE, FALSE, NULL);
    s_done = CreateEventA(NULL, FALSE, FALSE, NULL);
    s_thread = CreateThread(NULL, 0x400000, RenderThread, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (!s_thread)
        return 0;
    InitJob job = {0};
    Call(InitJobFn, &job);
    if (!job.ok)
        return 0;
    s_up = 1;
    s_mode.width = -1;
    return modern_SetMode(width, height, bpp, borderTop, borderBottom, vsync);
}

u8 modern_SetMode(s16 width, s16 height, u32 bpp, s16 borderTop, s16 borderBottom, u32 vsync)
{
    const s32 modeHeight = (s32)height + borderTop + borderBottom;
    const int sameMode = width == s_mode.width && modeHeight == s_mode.height + s_mode.top + s_mode.bottom &&
                         bpp == s_mode.bpp;
    s_mode.width = width;
    s_mode.height = height;
    s_mode.top = borderTop;
    s_mode.bottom = borderBottom;
    s_mode.bpp = bpp;
    s_mode.vsync = vsync & 1;
    menuScale_Pick(width, modeHeight);
    const s32 w = menuScale_Width(), h = menuScale_Height();
    if (sameMode && w == s_w && h == s_h)
        return 1;

    if (!sameMode || !s_soft) {
        s_softW = (u32)width;
        s_softH = (u32)modeHeight;
        s_softBpp = (bpp & 0xff) > 16 ? 32 : 16;
        free(s_soft);
        free(s_backCopy);
        s_backCopy = NULL;
        s_soft = calloc(1, s_softW * s_softH * s_softBpp / 8);
        s_stale = 0;
        if (!s_soft)
            return 0;
    }
    const s32 oldW = s_w, oldH = s_h;
    s_w = w;
    s_h = h;
    windowed_Resize((u32)w, (u32)h);
    if (sameMode)                         // perhaps in the middle of a mission, which goes on with its states
        modern_ScaleView(oldW, oldH);
    else
        modern_ResetState();
    Call(ResizeJob, NULL);
    re_Log("s30: %dx%d, drawn in %dx%d\n", width, modeHeight, s_w, s_h);
    return 1;
}

void modern_Shutdown(void)
{
    if (!s_up)
        return;
    s_up = 0;
    Call(ShutdownJob, NULL);
    WaitAnswering(s_mutex);
    s_job = NULL;
    SetEvent(s_go);
    WaitAnswering(s_thread);
    ReleaseMutex(s_mutex);
    CloseHandle(s_thread);
    hmap_Shutdown();
    modern_FreeVerts();
    free(s_soft);
    free(s_backCopy);
    s_soft = s_backCopy = NULL;
}

void modern_Flip(void)
{
    Call(FlipJob, NULL);
    s_stale = 1;
    if (modern_SizePending())
        modern_ShellResize();
}

void modern_Submit(const ModernVert* verts, u32 vertCount, ModernDraw* draws, u32 drawCount, const f32* lightRows,
                   u32 lightRowCount, u8 lightMode, const ModernRt* rt)
{
    (void)lightRows, (void)lightRowCount, (void)lightMode;   // lit on the CPU
    SubmitJob job = {verts, vertCount, draws, drawCount, rt};
    Call(SubmitJobFn, &job);
}

static int ReadInto(int back, u8* pixels)
{
    const u32 n = s_softW * s_softH;
    ReadJob job = {back, s_softW, s_softH, malloc(n * 4), 0};
    if (!job.rgba)
        return 0;
    Call(ReadJobFn, &job);
    for (u32 i = 0; job.ok && i < n; i++) {
        const u32 p = job.rgba[i], r = p & 0xff, g = p >> 8 & 0xff, b = p >> 16 & 0xff;
        if (s_softBpp == 16)
            ((u16*)pixels)[i] = (u16)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
        else
            ((u32*)pixels)[i] = r << 16 | g << 8 | b;
    }
    free(job.rgba);
    return job.ok;
}

u8 modern_LockFrameBuffer(u8 back, HalFrameBufferInfo* info)
{
    if (!s_soft)
        return 0;
    u8* pixels = s_soft;
    if (back) {
        if (!s_backCopy)
            s_backCopy = calloc(1, s_softW * s_softH * s_softBpp / 8);
        if (!s_backCopy || !ReadInto(1, s_backCopy))
            return 0;
        pixels = s_backCopy;
    } else if (s_stale && ReadInto(0, s_soft)) {
        s_stale = 0;
    }
    s_lockedBack = back != 0;
    memset(info, 0, sizeof *info);
    info->pixels = pixels;                // without the border rows, as d3d_LockFrameBuffer with RE_FIXES
    info->width = (u16)s_mode.width;
    info->height = (u16)s_mode.height;
    info->pitch = (s32)(s_softW * s_softBpp / 8);
    info->type = 4;
    info->bpp = (u8)s_softBpp;
    if (s_softBpp == 16) {
        info->rShift = 11, info->rBits = 5;
        info->gShift = 5, info->gBits = 6;
        info->bShift = 0, info->bBits = 5;
    } else {
        info->rShift = 16, info->gShift = 8, info->bShift = 0;
        info->rBits = info->gBits = info->bBits = 8;
    }
    return 1;
}

u8 modern_UnlockFrameBuffer(void)
{
    if (s_lockedBack)
        return 1;
    Call(SoftToFront, NULL);
    return 1;
}

int modern_OptionsPending(void) { return 0; }

int modern_SizePending(void)
{
#ifdef RE_ENHANCEMENTS
    return s_up && menuScale_Outdated(s_mode.width, (s32)s_mode.height + s_mode.top + s_mode.bottom);
#else
    return 0;
#endif
}

int modern_Antialiasing(void) { return 0; }

void modern_ShellResize(void)
{
    if (s_stale && ReadInto(0, s_soft))
        s_stale = 0;
    if (modern_SetMode(s_mode.width, s_mode.height, s_mode.bpp, s_mode.top, s_mode.bottom, s_mode.vsync))
        Call(SoftToFront, NULL);
}

void modern_Repaint(void)                 // window thread; if another call is under way, that one repaints
{
    if (!s_up || WaitForSingleObject(s_mutex, 0) != WAIT_OBJECT_0)
        return;
    if (!s_busy)
        Call(FrameJob, NULL);
    ReleaseMutex(s_mutex);
}
#endif
