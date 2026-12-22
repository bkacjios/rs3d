// RE_S30: the PocketGo S30's screen. KMS (sun4i-drm, DSI panel) + GBM + EGL with OpenGL ES 2 on lima, as the
// pocketgo-s30-cfw ports do it (n64/src/display.c). The panel is 320x480 portrait, mounted landscape: the game sees a
// 480x320 screen, and each picture is drawn turned onto the panel. Not original code.
//
// The display device is opened by path (/dev/dri/cardN); the launcher's LD_PRELOAD libs30lease.so turns that into a DRM
// lease from s30-display, which draws its menus over us.
#ifdef RE_S30
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <gbm.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

#include "s30/s30.h"

static struct {
    int fd;
    drmModeModeInfo mode;
    uint32_t connectorId, crtcId;
    struct gbm_device* gbm;
    struct gbm_surface* surface;
    struct gbm_bo *curBo, *pendingBo;
    EGLDisplay display;
    EGLContext context;
    EGLSurface eglSurface;
    int portrait;                 // the panel is taller than wide: pictures are turned
    GLuint program;
    GLint aPos, aUv;
} s;

static int Fail(const char* what)
{
    fprintf(stderr, "s30: %s failed (%s)\n", what, strerror(errno));
    return 0;
}

// The scanout device is the DRM card with a connected connector (card0 is the lima render node on this board).
static int OpenKms(void)
{
    char path[32];
    for (int i = 0; i < 4; i++) {
        snprintf(path, sizeof path, "/dev/dri/card%d", i);
        s.fd = open(path, O_RDWR | O_CLOEXEC);
        if (s.fd < 0)
            continue;
        drmModeRes* res = drmModeGetResources(s.fd);
        if (!res) {
            close(s.fd);
            continue;
        }
        for (int c = 0; c < res->count_connectors; c++) {
            drmModeConnector* conn = drmModeGetConnector(s.fd, res->connectors[c]);
            if (conn && conn->connection == DRM_MODE_CONNECTED && conn->count_modes > 0) {
                drmModeEncoder* enc = drmModeGetEncoder(s.fd, conn->encoder_id ? conn->encoder_id : conn->encoders[0]);
                s.mode = conn->modes[0];
                s.connectorId = conn->connector_id;
                s.crtcId = enc && enc->crtc_id ? enc->crtc_id : res->crtcs[0];
                drmModeFreeEncoder(enc);
                drmModeFreeConnector(conn);
                drmModeFreeResources(res);
                s.portrait = s.mode.vdisplay > s.mode.hdisplay;
                printf("s30: %s, %ux%u@%u\n", path, s.mode.hdisplay, s.mode.vdisplay, s.mode.vrefresh);
                return 1;
            }
            drmModeFreeConnector(conn);
        }
        drmModeFreeResources(res);
        close(s.fd);
    }
    fprintf(stderr, "s30: no connected DRM output\n");
    return 0;
}

static int InitEgl(void)
{
    static const EGLint configAttribs[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 0, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE,
    };
    static const EGLint contextAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    s.gbm = gbm_create_device(s.fd);
    if (!s.gbm)
        return Fail("gbm_create_device");
    s.surface = gbm_surface_create(s.gbm, s.mode.hdisplay, s.mode.vdisplay, GBM_FORMAT_XRGB8888,
                                   GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING);
    if (!s.surface)
        return Fail("gbm_surface_create");
    s.display = eglGetDisplay((EGLNativeDisplayType)s.gbm);
    if (!eglInitialize(s.display, NULL, NULL))
        return Fail("eglInitialize");
    eglBindAPI(EGL_OPENGL_ES_API);
    // the window surface needs the config whose visual matches the GBM format
    EGLConfig configs[64], config = NULL;
    EGLint n = 0;
    eglChooseConfig(s.display, configAttribs, configs, 64, &n);
    for (int i = 0; i < n && !config; i++) {
        EGLint id;
        eglGetConfigAttrib(s.display, configs[i], EGL_NATIVE_VISUAL_ID, &id);
        if (id == GBM_FORMAT_XRGB8888)
            config = configs[i];
    }
    if (!config) {
        fprintf(stderr, "s30: no EGL config for XRGB8888\n");
        return 0;
    }
    s.context = eglCreateContext(s.display, config, EGL_NO_CONTEXT, contextAttribs);
    s.eglSurface = eglCreateWindowSurface(s.display, config, (EGLNativeWindowType)s.surface, NULL);
    if (s.context == EGL_NO_CONTEXT || s.eglSurface == EGL_NO_SURFACE)
        return Fail("eglCreate*");
    eglMakeCurrent(s.display, s.eglSurface, s.eglSurface, s.context);
    printf("s30: GL %s, %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    return 1;
}

static GLuint Compile(GLenum type, const char* src)
{
    GLuint sh = glCreateShader(type);
    GLint ok = 0;
    glShaderSource(sh, 1, &src, NULL);
    glCompileShader(sh);
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(sh, sizeof log, NULL, log);
        fprintf(stderr, "s30: shader: %s\n%s\n", log, src);
    }
    return sh;
}

GLuint s30_LinkProgram(const char* vs, const char* fs)
{
    GLuint p = glCreateProgram();
    GLint ok = 0;
    glAttachShader(p, Compile(GL_VERTEX_SHADER, vs));
    glAttachShader(p, Compile(GL_FRAGMENT_SHADER, fs));
    // the same attribute numbers in every program (s30_dev.c)
    glBindAttribLocation(p, 0, "a_position");
    glBindAttribLocation(p, 1, "a_color0");
    glBindAttribLocation(p, 2, "a_color1");
    glBindAttribLocation(p, 3, "a_texcoord0");
    glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(p, sizeof log, NULL, log);
        fprintf(stderr, "s30: link: %s\n", log);
    }
    return p;
}

int s30_KmsInit(void)
{
    if (s.display)
        return 1;
    if (!OpenKms() || !InitEgl())
        return 0;
    s.program = s30_LinkProgram("attribute vec2 a_position;\n"
                                "attribute vec2 a_texcoord0;\n"
                                "varying vec2 v_uv;\n"
                                "void main() { v_uv = a_texcoord0; gl_Position = vec4(a_position, 0.0, 1.0); }\n",
                                "precision mediump float;\n"
                                "uniform sampler2D s_texture;\n"
                                "varying vec2 v_uv;\n"
                                "void main() { gl_FragColor = vec4(texture2D(s_texture, v_uv).rgb, 1.0); }\n");
    s.aPos = 0;
    s.aUv = 3;
    return 1;
}

void s30_ScreenSize(int* w, int* h)
{
    *w = s.portrait ? s.mode.vdisplay : s.mode.hdisplay;
    *h = s.portrait ? s.mode.hdisplay : s.mode.vdisplay;
}

static void PageFlipped(int fd, unsigned int seq, unsigned int sec, unsigned int usec, void* data)
{
    (void)fd, (void)seq, (void)sec, (void)usec, (void)data;
    if (s.pendingBo) {
        gbm_surface_release_buffer(s.surface, s.curBo);
        s.curBo = s.pendingBo;
        s.pendingBo = NULL;
    }
}

static void FbDestroyed(struct gbm_bo* bo, void* data)
{
    (void)bo;
    drmModeRmFB(s.fd, (uint32_t)(uintptr_t)data);
}

static uint32_t BoFb(struct gbm_bo* bo)
{
    uint32_t fb = (uint32_t)(uintptr_t)gbm_bo_get_user_data(bo);
    if (!fb) {
        uint32_t handles[4] = {gbm_bo_get_handle(bo).u32}, strides[4] = {gbm_bo_get_stride(bo)}, offsets[4] = {0};
        if (drmModeAddFB2(s.fd, gbm_bo_get_width(bo), gbm_bo_get_height(bo), GBM_FORMAT_XRGB8888, handles, strides,
                          offsets, &fb, 0) != 0) {
            Fail("drmModeAddFB2");
            return 0;
        }
        gbm_bo_set_user_data(bo, (void*)(uintptr_t)fb, FbDestroyed);
    }
    return fb;
}

static void WaitFlip(void)
{
    drmEventContext ev = {.version = 2, .page_flip_handler = PageFlipped};
    while (s.pendingBo)
        if (drmHandleEvent(s.fd, &ev) != 0 && errno != EINTR)
            break;
}

// The picture tex (bottom row first, as OpenGL draws it) at x, y, w, h of the landscape screen (pixels from the top left), the
// rest black; then on screen at the next vertical blank.
void s30_Present(GLuint tex, int x, int y, int w, int h)
{
    int sw, sh;
    s30_ScreenSize(&sw, &sh);
    // landscape corners: top left, bottom left, top right, bottom right
    const float lx[4] = {(float)x, (float)x, (float)(x + w), (float)(x + w)};
    const float ly[4] = {(float)y, (float)(y + h), (float)y, (float)(y + h)};
    const float u[4] = {0, 0, 1, 1}, v[4] = {1, 0, 1, 0};
    GLfloat quad[16];
    for (int i = 0; i < 4; i++) {
        const float nx = -1.0f + 2.0f * lx[i] / (float)sw, ny = 1.0f - 2.0f * ly[i] / (float)sh;   // landscape NDC
        if (s.portrait) {   // the landscape x runs up the panel, its y to the panel's right
            quad[i * 4 + 0] = -ny;
            quad[i * 4 + 1] = nx;
        } else {
            quad[i * 4 + 0] = nx;
            quad[i * 4 + 1] = ny;
        }
        quad[i * 4 + 2] = u[i];
        quad[i * 4 + 3] = v[i];
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, s.mode.hdisplay, s.mode.vdisplay);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    if (tex) {
        glUseProgram(s.program);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glVertexAttribPointer((GLuint)s.aPos, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), quad);
        glVertexAttribPointer((GLuint)s.aUv, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), quad + 2);
        glEnableVertexAttribArray((GLuint)s.aPos);
        glEnableVertexAttribArray((GLuint)s.aUv);
        glDisableVertexAttribArray(1);
        glDisableVertexAttribArray(2);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    eglSwapBuffers(s.display, s.eglSurface);
    struct gbm_bo* bo = gbm_surface_lock_front_buffer(s.surface);
    if (!bo)
        return;
    if (!s.curBo) {
        if (drmModeSetCrtc(s.fd, s.crtcId, BoFb(bo), 0, 0, &s.connectorId, 1, &s.mode) != 0)
            Fail("drmModeSetCrtc");
        s.curBo = bo;
        return;
    }
    // One flip at a time; it is not waited for, so the game goes on while the GPU draws and the kernel flips.
    WaitFlip();
    if (drmModePageFlip(s.fd, s.crtcId, BoFb(bo), DRM_MODE_PAGE_FLIP_EVENT, NULL) != 0) {
        Fail("drmModePageFlip");
        gbm_surface_release_buffer(s.surface, bo);
        return;
    }
    s.pendingBo = bo;
}

void s30_KmsShutdown(void)
{
    if (!s.display)
        return;
    WaitFlip();
    eglMakeCurrent(s.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(s.display, s.eglSurface);
    eglDestroyContext(s.display, s.context);
    eglTerminate(s.display);
    if (s.curBo)
        gbm_surface_release_buffer(s.surface, s.curBo);
    gbm_surface_destroy(s.surface);
    gbm_device_destroy(s.gbm);
    close(s.fd);
    memset(&s, 0, sizeof s);
}
#endif
