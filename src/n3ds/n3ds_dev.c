// RE_3DS: the device side of the modern renderer (bgfx_glue/modern_dev.c) on the PICA200, through n3ds_gx.cpp. Not original code.
// modern_exec.c makes the vertices and draws as for bgfx; here they become CitroGX's. There is no antialiasing, no lighting on the
// GPU, no ray-traced shadows and no ambient occlusion.
//
// As in modern_dev.c one thread of our own (RenderThread) draws, since the HAL is called from the window thread, the game thread and
// the cursor's timer thread; Call() runs a function there and waits for it. The display lists go into the picture that is open;
// modern_Flip sends it to the screen. The 2D shell writes into s_soft, which is a picture of its own on unlock.
#if defined RE_MODERN_RENDERER && defined RE_3DS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <bgfx/c99/bgfx.h>
#include "bgfx_glue/modern.h"
#include "dx_glue/menu_scale.h"
#include "dx_glue/windowed.h"
#include "gsys/gsys.h"
#include "main/viewport.h"
#include "n3ds/n3ds.h"
#include "vr/vr.h"
#include "n3ds/n3ds_sys.h"

RE_VAR(0x00796628, void *, g_hMainWnd);

u32  hmap_Init(void);
void hmap_Shutdown(void);

static struct { s16 width, height, top, bottom; u32 bpp, vsync; } s_mode;   // as the game asked
static s32 s_w, s_h;                      // real size of the pictures
static int s_haveTargets;
static DWORD s_shown;                     // when the screen last got a picture
static int s_owed;                        // it has not got the newest one

// the 2D shell's picture
static u8 *s_soft, *s_backCopy;
static u32 s_softW, s_softH, s_softBpp;   // 16: 565, 32: xRGB
static int s_stale;                       // the front picture is newer than s_soft
static int s_lockedBack;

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
            if (WaitForSingleObject(s_mutex, 0) != WAIT_OBJECT_0)   // paused, or the next job is on its way
                continue;
            if (s_owed && s_haveTargets)
                Frame();
            s_owed = 0;
            ReleaseMutex(s_mutex);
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

u8 modern_SetGamma(f32 gamma)             // not on this screen
{
    (void)gamma;
    return 1;
}

static void Fit(s32* x, s32* y, s32* w, s32* h)   // where the picture is on the screen
{
    *x = *y = 0, *w = N3DS_WIDTH, *h = N3DS_HEIGHT;
    windowed_FitPicture(N3DS_WIDTH, N3DS_HEIGHT, s_w, s_h, x, y, w, h);
}

static void Frame(void)                   // the shell's picture
{
    s32 x, y, w, h;
    s_owed = 0;
    const DWORD start = GetTickCount();
    n3ds_Begin(1);                        // or on top of a picture that no Flip came for: the last of a fade before a menu
    if (s_haveTargets && s_soft && !s_stale) {
        Fit(&x, &y, &w, &h);
        n3ds_Viewport(x, y, w, h);
        n3ds_DrawShell(s_soft, s_softW, s_softH, s_softBpp);
    }
    n3ds_End();
    s_shown = GetTickCount();
#ifdef RE_3DS_DEBUG
    static u32 pictures, ms;
    ms += s_shown - start;
    if (++pictures % 32 == 0)
        n3ds_Note("shell: %u pictures, %u ms", (unsigned)pictures, (unsigned)ms);
#else
    (void)start;
#endif
}

// ---- jobs ----

typedef struct InitJob { int ok; } InitJob;
static void InitJobFn(void* arg) { ((InitJob*)arg)->ok = n3ds_Start(); }
static void ResizeJob(void* arg) { (void)arg; s_haveTargets = 1; }
static void FrameJob(void* arg) { (void)arg; if (!s_stale) Frame(); }

static void ShutdownJob(void* arg)
{
    (void)arg;
    modern_TexDestroyPending();
    n3ds_Stop();
    s_haveTargets = s_owed = 0;
}

static void FlipJob(void* arg)
{
    (void)arg;
    n3ds_End();
    s_owed = 0;
    s_shown = GetTickCount();
}

typedef struct SubmitJob { const ModernVert* verts; u32 vertCount; const ModernDraw* draws; u32 drawCount;
                           const ModernRt* rt; } SubmitJob;

// The depth of vertices in pixels as a + b / w, which is what a projection makes. 0: it is not such a depth.
static int FitDepth(const ModernVert* v, u32 n, f32* a, f32* b)
{
    u32 lo = 0, hi = 0;
    for (u32 i = 1; i < n; i++) {
        if (v[i].tl.rhw < v[lo].tl.rhw)
            lo = i;
        if (v[i].tl.rhw > v[hi].tl.rhw)
            hi = i;
    }
    const f32 d = v[hi].tl.rhw - v[lo].tl.rhw;
    *b = d > v[hi].tl.rhw * 1e-4f ? (v[hi].tl.sz - v[lo].tl.sz) / d : 0.0f;
    *a = v[lo].tl.sz - *b * v[lo].tl.rhw;
    for (u32 i = 0; i < n; i++) {
        const f32 off = *a + *b * v[i].tl.rhw - v[i].tl.sz;
        if (off > 1e-4f || off < -1e-4f)
            return 0;
    }
    return 1;
}

// The game draws half a pixel to the right and below, for the pixel centres of its Direct3D. The PICA200 leaves out a row whose
// centres are right on the edge, so half of that is taken back: then no edge is on a centre, neither of those nor of whole pixels.
#define EDGE 0.25f

static f32 s_lens[7];                     // of the projection in use
static int s_lensFlat;

// ---- two eyes ----
// What is s_level away is on the screen, nearer things stand out of it and the others lie behind, those far away s_apart pixels to
// each side. The level goes by the nearest solid thing of the pictures before: behind the ship it is HUD_LEVEL, where the game
// itself places the radar's map, so that the HUD is on the screen. The rooms and cutscenes have other units.
#define MOST_APART 5.0f                   // with the slider all the way up
#define HUD_LEVEL  7.68f
#define NEAR_LEVEL 1.55f                  // times the nearest distance
static f32 s_apart, s_level = HUD_LEVEL, s_nearest;

static void Level(void)                   // before the draws of a picture
{
    s_apart = n3ds_Drawing() == 2 ? n3ds_Depth() * MOST_APART * (f32)s_w / N3DS_WIDTH : 0.0f;
    if (s_nearest > 0.0f && s_nearest < 1e9f) {
        const f32 to = s_nearest * NEAR_LEVEL;
        s_level = to > s_level * 4.0f || to < s_level * 0.25f ? to : s_level + (to - s_level) * 0.1f;   // another scene at once
    }
    s_nearest = 1e9f;
}

static void Project(const f32 m[4][4], f32 perW, f32 fixed)   // the right eye's x moves by perW * w + fixed, the left one's back
{
    f32 eye[2][4][4];
    for (int e = 0; e < 2; e++) {
        const f32 side = e ? 1.0f : -1.0f;
        memcpy(eye[e], m, sizeof eye[e]);
        eye[e][0][2] -= side * perW;      // z is -w
        eye[e][0][3] += side * fixed;
    }
    n3ds_Projection(eye[1], eye[0]);
}

// Pixel x = X / w * px[0] + px[1], y the same with px[2] and px[3], depth = a + b / w, from the corner (X, Y, -w).
static void Lens(const f32 px[4], f32 a, f32 b, int onScreen)
{
    const f32 now[7] = {px[0], px[1], px[2], px[3], a, b, (f32)onScreen};
    if (!s_lensFlat && memcmp(now, s_lens, sizeof now) == 0)
        return;
    memcpy(s_lens, now, sizeof now);
    s_lensFlat = 0;
    const f32 sx = 2.0f / (f32)s_w, sy = 2.0f / (f32)s_h, apart = onScreen ? 0.0f : s_apart * sx;
    const f32 wide = 1.0f + apart;        // the game leaves out what is beyond the edges, where an eye would see a little of it
    const f32 m[4][4] = {{px[0] * sx * wide, 0, (1.0f - (px[1] - EDGE) * sx) * wide, 0},
                         {0, -px[2] * sy, (px[3] - EDGE) * sy - 1.0f, 0},
                         {0, 0, 1.0f - a, b},
                         {0, 0, -1, 0}};
    Project(m, apart, -apart * s_level);
}

// From (pixel x, pixel y, depth), no perspective. distance: 0 on the screen.
static void LensFlat(f32 distance)
{
    const f32 sx = 2.0f / (f32)s_w;
    const f32 shift = distance > 0.0f ? s_apart * (1.0f - s_level / distance) * sx : 0.0f;
    if (s_lensFlat && s_lens[0] == shift)
        return;
    s_lensFlat = 1;
    s_lens[0] = shift;
    const f32 wide = shift > 0.0f ? 1.0f + shift : 1.0f;   // as in Lens
    const f32 m[4][4] = {{sx * wide, 0, 0, (-1 - EDGE * sx) * wide},
                         {0, -2.0f / (f32)s_h, 0, 1 + EDGE * 2.0f / (f32)s_h}, {0, 0, 1, -1}, {0, 0, 0, 1}};
    Project(m, 0, shift);
}

static void Nearest(const ModernDraw* d, const ModernVert* v)   // of what is in the picture
{
    if (!(d->state & BGFX_STATE_WRITE_Z) || !s_apart)
        return;
    for (u32 i = 0; i < d->count; i++) {
        const D3DTLVERTEX* t = &v[i].tl;
        const f32 w = d->clipSpace ? t->rhw : 1.0f / t->rhw;
        if (w <= 1e-4f || w >= s_nearest)
            continue;
        const f32 x = d->clipSpace ? t->sx / w * d->pixel[0] + d->pixel[1] : t->sx;
        const f32 y = d->clipSpace ? t->sy / w * d->pixel[2] + d->pixel[3] : t->sy;
        if (x >= 0 && x < (f32)s_w && y >= 0 && y < (f32)s_h)
            s_nearest = w;
    }
}

static const HalBitmap* s_reticle;        // as in vr.c: the list is added to at its head, from this one to the end
static int s_inReticle;
void vr_NoteReticle(void) { s_reticle = g_Viewports[0].view.hal.bitmaps; }
int vr_IsReticle(const HalBitmap* bitmap)
{
    if (bitmap == s_reticle)
        s_inReticle = 1;
    return s_inReticle;
}

// at: 0 clip space, 1 pixels with a perspective, 2 pixels without
static void Emit(const ModernDraw* d, const N3dsState* state, const ModernVert* v, u32 n, int at)
{
    void* const out = n3ds_Vertices(n, state->fog);
    if (!out)
        return;
    const u32 stride = state->fog ? sizeof(N3dsFogVert) : sizeof(N3dsVert);
    for (u32 i = 0; i < n; i++) {
        const D3DTLVERTEX* t = &v[i].tl;
        N3dsVert* p = (N3dsVert*)((u8*)out + i * stride);
        if (at == 0) {
            p->x = t->sx, p->y = t->sy, p->z = -t->rhw;
        } else if (at == 1) {
            const f32 w = 1.0f / t->rhw;
            p->x = t->sx * w, p->y = t->sy * w, p->z = -w;
        } else {
            p->x = t->sx, p->y = t->sy, p->z = t->sz;
        }
        p->s = t->tu;
        p->t = t->tv;
        u8* color = p->color;
        if (state->fog) {
            N3dsFogVert* f = (N3dsFogVert*)p;
            f32 clear = d->clipSpace ? (255.0f - (t->sz - d->fogZ[0]) * d->fogZ[1]) / 255.0f : (f32)(t->specular >> 24) / 255.0f;
            clear = clear < 0.0f ? 0.0f : clear > 1.0f ? 1.0f : clear;
            f->fog = 1.0f - clear;
            f->zero = 0.5f;
            color = f->color;
        }
        color[0] = (u8)(t->color >> 16);
        color[1] = (u8)(t->color >> 8);
        color[2] = (u8)t->color;
        color[3] = (u8)(t->color >> 24);
    }
    n3ds_Draw(state, out, n);
}

static void SubmitJobFn(void* arg)        // into the open picture
{
    const SubmitJob* j = arg;
    modern_TexDestroyPending();
    if (!s_haveTargets || !j->vertCount)
        return;
    s32 fx, fy, fw, fh;
    Fit(&fx, &fy, &fw, &fh);
    if (!n3ds_Drawing())
        n3ds_Begin(2);
    if (!n3ds_Drawing())
        return;
    Level();
    n3ds_Viewport(fx, fy, fw, fh);
    memset(s_lens, 0, sizeof s_lens);
    s_lensFlat = 0;
    static const f32 pixels[4] = {1, 0, 1, 0};
    u16 last[4] = {0xffff, 0xffff, 0xffff, 0xffff};
    for (u32 i = 0; i < j->drawCount; i++) {
        const ModernDraw* d = &j->draws[i];
        if (d->first + d->count > j->vertCount || d->count < 3)
            continue;
        const ModernVert* v = j->verts + d->first;
        if (memcmp(d->scissor, last, sizeof last) != 0) {
            memcpy(last, d->scissor, sizeof last);
            const s32 x0 = fx + d->scissor[0] * fw / s_w, y0 = fy + d->scissor[1] * fh / s_h;
            const s32 x1 = fx + (d->scissor[0] + d->scissor[2]) * fw / s_w, y1 = fy + (d->scissor[1] + d->scissor[3]) * fh / s_h;
            n3ds_Scissor(x0, y0, x1 - x0, y1 - y0);
        }
        N3dsState state = {.state = d->state, .sampler = d->sampler, .fogColor = d->fogColor, .texture = UINT16_MAX,
                           .colorSource = d->colorSource, .alphaSource = d->alphaSource, .dropAlpha0 = d->dropAlpha0 != 0,
                           .fog = d->fog && !modern_noFog};
        if (d->texture != UINT16_MAX)
            state.texture = modern_TexBind(d->texture);
        if (d->clipSpace) {
            f32 a = d->depth[0], b = -d->depth[0] * d->depth[1];
            if (d->depth[0] == 0.0f) {    // it is the vertex's own: as in pixels, by 1 / w
                a = v[0].tl.sz, b = 0;
                for (u32 k = 1; k < d->count; k++) {
                    const f32 off = 1.0f / v[k].tl.rhw - 1.0f / v[0].tl.rhw;
                    if (off > 1e-4f || off < -1e-4f) {
                        b = (v[k].tl.sz - v[0].tl.sz) / off;
                        a = v[0].tl.sz - b / v[0].tl.rhw;
                        break;
                    }
                }
            }
            const f32 off = v[0].tl.rhw - HUD_LEVEL, off2 = v[d->count - 1].tl.rhw - HUD_LEVEL;
            Nearest(d, v);
            Lens(d->pixel, a, b, off * off + off2 * off2 < 1e-5f);
            Emit(d, &state, v, d->count, 0);
            continue;
        }
        f32 a, b;
        int even = 1;
        for (u32 k = 1; k < d->count && even; k++)
            even = v[k].tl.rhw == v[0].tl.rhw;
        if (even) {
            const f32 w = 1.0f / v[0].tl.rhw;
            if (w != 1.0f)
                Nearest(d, v);
            LensFlat(d->far ? 1e6f : w != 1.0f ? w : 0.0f);
            Emit(d, &state, v, d->count, 2);
        } else if (FitDepth(v, d->count, &a, &b)) {
            Nearest(d, v);
            Lens(pixels, a, b, 0);
            Emit(d, &state, v, d->count, 1);
        } else {                          // pieces of several projections
            for (u32 k = 0; k + 3 <= d->count; k += 3) {
                FitDepth(v + k, 3, &a, &b);
                Lens(pixels, a, b, 0);
                Emit(d, &state, v + k, 3, 1);
            }
        }
    }
}

static void SoftToFront(void* arg)
{
    (void)arg;
    // The shell unlocks several times per picture, for the cursor alone too: not each time may wait for the screen. What
    // is not shown at once RenderThread shows a moment later.
    // Showing one takes the console longer than the shell's drawing of a button: never twice in a row while it draws.
    s_owed = GetTickCount() - s_shown < 50;
    if (!s_owed)
        Frame();
}

typedef struct ReadJob { u32 w, h; u8* pixels; int ok; } ReadJob;

static void ReadJobFn(void* arg)          // the screen into the shell's picture
{
    ReadJob* j = arg;
    s32 fx, fy, fw, fh;
    u8* bgr = malloc(N3DS_WIDTH * N3DS_HEIGHT * 3);
    if (bgr && s_haveTargets && n3ds_Read(bgr)) {
        Fit(&fx, &fy, &fw, &fh);
        for (u32 y = 0; y < j->h; y++) {
            const u8* row = bgr + (N3DS_HEIGHT - 1 - (fy + (s32)y * fh / (s32)j->h)) * N3DS_WIDTH * 3;
            for (u32 x = 0; x < j->w; x++) {
                const u8* p = row + (fx + (s32)x * fw / (s32)j->w) * 3;
                if (s_softBpp == 16)
                    ((u16*)j->pixels)[y * j->w + x] = (u16)((p[2] >> 3) << 11 | (p[1] >> 2) << 5 | p[0] >> 3);
                else
                    ((u32*)j->pixels)[y * j->w + x] = (u32)p[2] << 16 | (u32)p[1] << 8 | p[0];
            }
        }
        j->ok = 1;
    }
    free(bgr);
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
        strcpy(list->devices[n].name, "CitroGX");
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
    re_Log("n3ds: %dx%d, drawn in %dx%d\n", width, modeHeight, s_w, s_h);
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

// The drawing thread may be in the middle of a picture. It is not coming back afterwards: the mutex stays taken.
void n3ds_Quit(void)
{
    if (s_mutex && WaitForSingleObject(s_mutex, 1000) == WAIT_OBJECT_0) {
        s_haveTargets = 0;
        n3ds_Stop();
    }
}

// Both from the window thread, which holds the mutex in between. When the console closes a paused game, Quit follows.
void n3ds_Pause(int on)
{
    static int paused;
    if (!s_mutex || paused == on)
        return;
    if (on) {
        if (WaitForSingleObject(s_mutex, 1000) != WAIT_OBJECT_0)
            return;
        n3ds_Settle();
    } else {
        ReleaseMutex(s_mutex);
    }
    paused = on;
}

static void ScreenJob(void* arg)
{
    if (!s_haveTargets || !n3ds_Read(*(u8**)arg))
        *(u8**)arg = NULL;
}

int n3ds_ReadScreen(u8* bgr)
{
    if (!s_up || WaitForSingleObject(s_mutex, 1000) != WAIT_OBJECT_0)
        return 0;
    if (s_busy)
        bgr = NULL;
    else
        Call(ScreenJob, &bgr);
    ReleaseMutex(s_mutex);
    return bgr != NULL;
}

// How fast it is: into the log every ten seconds of a mission.
static void Count(void)
{
    static DWORD since, last, worst;
    static u32 pictures;
    const DWORD now = GetTickCount();
    if (now - last > 1000)                // something was loaded meanwhile
        since = now, pictures = 0, worst = 0;
    else if (now - last > worst)
        worst = now - last;
    last = now;
    if (now != since)
        pictures++;
    if (now - since >= 10000) {
        re_Log("n3ds: %u.%u pictures a second, the slowest %u ms", (unsigned)(pictures * 1000 / (now - since)),
               (unsigned)(pictures * 10000 / (now - since) % 10), (unsigned)worst);
        since = now, pictures = 0, worst = 0;
    }
}

void modern_Flip(void)
{
    Count();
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
    s_reticle = NULL;
    s_inReticle = 0;
}

static int ReadInto(u8* pixels)
{
    ReadJob job = {s_softW, s_softH, pixels, 0};
    Call(ReadJobFn, &job);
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
        if (!s_backCopy || !ReadInto(s_backCopy))
            return 0;
        pixels = s_backCopy;
    } else if (s_stale && ReadInto(s_soft)) {
        s_stale = 0;
    }
    s_lockedBack = back != 0;
    memset(info, 0, sizeof *info);
    info->pixels = pixels;                // without the border rows, as d3d_LockFrameBuffer with RE_FIXES
    info->width = (u16)s_mode.width;
    info->height = (u16)s_mode.height;
    info->pitch = (s32)(s_softW * s_softBpp / 8);
    info->flags = 4;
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
    if (s_stale && ReadInto(s_soft))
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
