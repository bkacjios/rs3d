// Test input replay, inside the game process (no window focus needed).
//
// Env RE_INPUT=<script path> starts a thread that plays the script. Each input is delivered two ways:
//   - window messages posted to the game window (WM_KEYDOWN/UP, WM_CHAR, mouse messages), for code
//     that reads the message queue (Fett shell, text entry);
//   - an overlay on the DirectInput state that gsys_PollInput fills (keys held down, mouse buttons),
//     for code that polls DirectInput. DirectInput only delivers while the window has focus; the
//     overlay does not depend on that.
//
// Script: one command per line, '#' starts a comment. Times in milliseconds.
//   wait MS                 sleep
//   tap KEY [HOLD_MS]       press and release (default hold 80 ms)
//   down KEY / up KEY       hold / release
//   repeat N EVERY_MS KEY   tap KEY N times, EVERY_MS apart (e.g. to skip intros: repeat 30 1000 ENTER)
//   text STRING             type characters (rest of the line)
//   move X Y                game cursor to X Y (640x480 game screen)
// While a script runs, videos (AnimPlay_PlayFile) are skipped.
//   click X Y [right]       move, press, release
//   peek ADDR TYPE          log the value at ADDR (hex); TYPE u8 s8 u16 s16 u32 s32 f32
//   until ADDR TYPE [OP] VALUE [TIMEOUT_MS]   wait until the compare holds (OP == or !=, default ==;
//                           default timeout 30 s)
//   tapuntil KEY ADDR TYPE VALUE [TIMEOUT_MS]  tap KEY every ~300 ms until the value equals VALUE
//   clickuntil X Y ADDR TYPE VALUE [TIMEOUT_MS]  click X Y every ~400 ms until the value equals VALUE
//   if ADDR TYPE OP VALUE COMMAND...   run COMMAND only if the compare holds (OP == != < > <= >=)
// A timed-out until/tapuntil stops the script, so later taps never land on the wrong screen.
//   cam                     log the active chase camera: distance behind its target, restDist, speed, minDt
//   state                   log frontend state, shell result, mission result, level, craft
// Memory reads are guarded (IsBadReadPtr), so a bad address logs instead of crashing.
// KEY: ENTER ESC SPACE TAB BACK UP DOWN LEFT RIGHT LCTRL LSHIFT LALT F1..F10, A..Z, 0..9.
#include "re/hook.h"
#include "re/replay.h"
#include "main/camera.h"

#include <windows.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

RE_VAR(0x00796628, void *, g_hMainWnd);
RE_VAR_DEF(0x00796628, 0x4, void *, g_hMainWnd);
#define g_FrontendState RE_GLOBAL(0x00647CE4, u16)   // main_frontend.c
#define g_ShellResult   RE_GLOBAL(0x00605464, u16)
// DirectInput overlay: written by the replay thread, read by gsys_PollInput (single bytes: no lock).
static volatile u8 g_keyDown[256];
static volatile u8 g_mouseButtons;
static volatile LONG g_mouseDX, g_mouseDY;   // pending DirectInput mouse motion, consumed per poll
static volatile bool g_active;
// Typed characters for code that reads GsysKeyboardState.chars (text entry, name fields).
static volatile LONG g_pendingChars;
static GsysKeyChar g_charBuf[64];

static void QueueChar(u32 ch, u8 scan)
{
    LONG i = g_pendingChars;
    if (i < 64) {
        g_charBuf[i].ch = ch;
        g_charBuf[i].scan = scan;
        InterlockedIncrement(&g_pendingChars);
    }
}

typedef struct KeyName { const char* name; u8 scan; u8 vk; } KeyName;
static const KeyName kKeys[] = {
    {"ENTER", 0x1C, VK_RETURN}, {"ESC", 0x01, VK_ESCAPE}, {"SPACE", 0x39, VK_SPACE},
    {"TAB", 0x0F, VK_TAB},      {"BACK", 0x0E, VK_BACK},  {"UP", 0xC8, VK_UP},
    {"DOWN", 0xD0, VK_DOWN},    {"LEFT", 0xCB, VK_LEFT},  {"RIGHT", 0xCD, VK_RIGHT},
    {"LCTRL", 0x1D, VK_CONTROL}, {"LSHIFT", 0x2A, VK_SHIFT}, {"LALT", 0x38, VK_MENU},
    {"F1", 0x3B, VK_F1}, {"F2", 0x3C, VK_F2}, {"F3", 0x3D, VK_F3}, {"F4", 0x3E, VK_F4},
    {"F5", 0x3F, VK_F5}, {"F6", 0x40, VK_F6}, {"F7", 0x41, VK_F7}, {"F8", 0x42, VK_F8},
    {"F9", 0x43, VK_F9}, {"F10", 0x44, VK_F10},
};
// DIK scan codes of the letter and digit rows.
static const char kLetters[] = "QWERTYUIOPASDFGHJKLZXCVBNM";
static const u8 kLetterScan[] = {0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1E,0x1F,0x20,
                                 0x21,0x22,0x23,0x24,0x25,0x26,0x2C,0x2D,0x2E,0x2F,0x30,0x31,0x32};

static bool LookupKey(const char* s, u8* scan, u8* vk)
{
    for (size_t i = 0; i < sizeof kKeys / sizeof kKeys[0]; i++)
        if (_stricmp(s, kKeys[i].name) == 0) { *scan = kKeys[i].scan; *vk = kKeys[i].vk; return true; }
    if (s[0] && !s[1]) {
        char c = (char)toupper((unsigned char)s[0]);
        const char* p = strchr(kLetters, c);
        if (p) { *scan = kLetterScan[p - kLetters]; *vk = (u8)c; return true; }
        if (c >= '1' && c <= '9') { *scan = (u8)(0x02 + c - '1'); *vk = (u8)c; return true; }
        if (c == '0') { *scan = 0x0B; *vk = '0'; return true; }
    }
    return false;
}

static void PostKey(u8 scan, u8 vk, bool down)
{
    g_keyDown[scan] = down;
    HWND w = g_hMainWnd;
    if (!w)
        return;
    LPARAM lp = 1 | ((LPARAM)(scan & 0x7F) << 16) | ((scan & 0x80) ? (1 << 24) : 0);
    if (!down)
        lp |= (LPARAM)3 << 30;
    PostMessageA(w, down ? WM_KEYDOWN : WM_KEYUP, vk, lp);
}

static void Tap(u8 scan, u8 vk, int holdMs)
{
    PostKey(scan, vk, true);
    if (vk == VK_RETURN) QueueChar('\r', scan);
    if (vk == VK_ESCAPE) QueueChar(0x1B, scan);
    if (vk == VK_BACK) QueueChar(8, scan);
    Sleep(holdMs);
    PostKey(scan, vk, false);
}

// The game draws its own cursor and moves it by DirectInput deltas, so position it relatively:
// a large move to the top-left corner (clamped there), then the target offset.
static void MouseTo(int x, int y)
{
    InterlockedExchange(&g_mouseDX, -4000);
    InterlockedExchange(&g_mouseDY, -4000);
    Sleep(120);
    InterlockedExchange(&g_mouseDX, x);
    InterlockedExchange(&g_mouseDY, y);
    Sleep(120);
}

// Reads a value of `type` at `addr` as a double; false if the type is unknown or unreadable.
// Moves the game cursor to X Y and presses/releases a mouse button there.
static void Click(int x, int y, bool right)
{
    MouseTo(x, y);
    Sleep(50);
    g_mouseButtons = right ? 2 : 1;
    PostMessageA(g_hMainWnd, right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, right ? MK_RBUTTON : MK_LBUTTON,
                 MAKELPARAM(x, y));
    Sleep(300);   // a 100 ms press was not seen by the Fett shell's mouse poll
    g_mouseButtons = 0;
    PostMessageA(g_hMainWnd, right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, MAKELPARAM(x, y));
}

static bool Peek(u32 addr, const char* type, double* out)
{
    const void* p = addr >= 0x005BF000 && addr < 0x007E0274 ? (const void*)RE_ADDR(addr) : (const void*)(uintptr_t)addr;
    static const struct { const char* name; int size; } kTypes[] = {
        {"u8", 1}, {"s8", 1}, {"u16", 2}, {"s16", 2}, {"u32", 4}, {"s32", 4}, {"f32", 4}};
    int size = 0;
    for (size_t i = 0; i < sizeof kTypes / sizeof kTypes[0]; i++)
        if (!_stricmp(type, kTypes[i].name)) size = kTypes[i].size;
    if (!size || IsBadReadPtr(p, size))
        return false;
    if (!_stricmp(type, "u8")) *out = *(const u8*)p;
    else if (!_stricmp(type, "s8")) *out = *(const s8*)p;
    else if (!_stricmp(type, "u16")) *out = *(const u16*)p;
    else if (!_stricmp(type, "s16")) *out = *(const s16*)p;
    else if (!_stricmp(type, "u32")) *out = *(const u32*)p;
    else if (!_stricmp(type, "s32")) *out = *(const s32*)p;
    else *out = *(const f32*)p;
    return true;
}

// Evaluates "v OP want"; false for an unknown OP.
static bool Compare(double v, const char* op, double want)
{
    if (!strcmp(op, "==")) return v == want;
    if (!strcmp(op, "!=")) return v != want;
    if (!strcmp(op, "<")) return v < want;
    if (!strcmp(op, ">")) return v > want;
    if (!strcmp(op, "<=")) return v <= want;
    if (!strcmp(op, ">=")) return v >= want;
    return false;
}

static DWORD WINAPI ReplayThread(LPVOID arg)
{
    HANDLE f = CreateFileA((const char*)arg, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        re_Log("replay: cannot open %s", (const char*)arg);
        return 0;
    }
    // Wait for the game window.
    while (!g_hMainWnd)
        Sleep(50);
    re_Log("replay: start %s", (const char*)arg);
    g_active = true;
    DWORD t0 = GetTickCount();
    char line[512];
    int lineNo = 0;
    // The file is followed like `tail -f`: lines appended while the game runs are played too,
    // so one game session can be driven live (echo "tap ENTER" >> script).
    // (Plain ReadFile polling: msvcrt's fgets does not see data appended after EOF under Wine.)
    char pend[1024];
    size_t pendLen = 0;
    for (;;) {
        char* nl = (char*)memchr(pend, '\n', pendLen);
        if (!nl) {
            DWORD got = 0;
            if (pendLen >= sizeof pend - 1)
                pendLen = 0;   // overlong line: drop it
            if (!ReadFile(f, pend + pendLen, (DWORD)(sizeof pend - 1 - pendLen), &got, NULL) || got == 0)
                Sleep(50);
            pendLen += got;
            continue;
        }
        size_t len = (size_t)(nl - pend);
        if (len > sizeof line - 1)
            len = sizeof line - 1;
        memcpy(line, pend, len);
        line[len] = 0;
        pendLen -= (size_t)(nl + 1 - pend);
        memmove(pend, nl + 1, pendLen);
        lineNo++;
        char* c = strchr(line, '#');
        if (c) *c = 0;
        {
            // if ADDR TYPE OP VALUE COMMAND...: strip the prefix when the compare holds, else skip.
            char w[8] = {}, ia[32] = {}, it[16] = {}, iop[8] = {}, iv[32] = {};
            int used = 0;
            if (sscanf(line, "%7s %31s %15s %7s %31s %n", w, ia, it, iop, iv, &used) == 5 && !_stricmp(w, "if")) {
                double v = 0;
                bool ok = Peek(strtoul(ia, NULL, 16), it, &v) && Compare(v, iop, atof(iv));
                re_Log("replay: +%lu ms line %d: if %s %s %s %s (value %g): %s", GetTickCount() - t0, lineNo, ia,
                    it, iop, iv, v, ok ? "yes" : "no, skipped");
                if (!ok)
                    continue;
                memmove(line, line + used, strlen(line + used) + 1);
            }
        }
        char cmd[32] = {}, a[256] = {}, b[64] = {}, d[64] = {};
        int n = sscanf(line, "%31s %255s %63s %63s", cmd, a, b, d);
        if (n <= 0)
            continue;
        re_Log("replay: +%lu ms line %d: %s %s  [frontend state %u, shell result %u]", GetTickCount() - t0,
            lineNo, cmd, a, g_FrontendState, g_ShellResult);
        u8 scan, vk;
        if (!_stricmp(cmd, "wait")) {
            Sleep(atoi(a));
        } else if (!_stricmp(cmd, "tap") && LookupKey(a, &scan, &vk)) {
            Tap(scan, vk, n >= 3 ? atoi(b) : 80);
        } else if (!_stricmp(cmd, "down") && LookupKey(a, &scan, &vk)) {
            PostKey(scan, vk, true);
        } else if (!_stricmp(cmd, "up") && LookupKey(a, &scan, &vk)) {
            PostKey(scan, vk, false);
        } else if (!_stricmp(cmd, "repeat") && n >= 4 && LookupKey(b[0] ? d : a, &scan, &vk)) {
            int count = atoi(a), every = atoi(b);
            for (int i = 0; i < count; i++) {
                Tap(scan, vk, 80);
                Sleep(every > 80 ? every - 80 : 0);
            }
        } else if (!_stricmp(cmd, "text")) {
            const char* s = line + strlen("text");
            while (*s == ' ' || *s == '\t') s++;
            for (; *s && *s != '\n' && *s != '\r'; s++) {
                u8 sc = 0, v = 0;
                char k[2] = {*s, 0};
                if (*s == ' ') { sc = 0x39; v = VK_SPACE; } else LookupKey(k, &sc, &v);
                PostKey(sc, v, true);
                QueueChar((unsigned char)*s, sc);
                Sleep(60);
                PostKey(sc, v, false);
                Sleep(60);
            }
        } else if (!_stricmp(cmd, "peek") && n >= 3) {
            double v;
            u32 addr = strtoul(a, NULL, 16);
            if (Peek(addr, b, &v)) re_Log("replay: peek %08lx %s = %g", (unsigned long)addr, b, v);
            else re_Log("replay: peek %08lx %s: unreadable", (unsigned long)addr, b);
        } else if (!_stricmp(cmd, "until") && n >= 4) {
            char e[32] = {}, f2[32] = {}, op[8] = "==";
            sscanf(line, "%*s %*s %*s %*s %31s %31s", e, f2);
            double want = atof(d), v = 0;
            if (strspn(d, "=!<>") == strlen(d)) {   // until ADDR TYPE OP VALUE [TIMEOUT]
                snprintf(op, sizeof op, "%s", d);
                want = atof(e);
                memcpy(e, f2, sizeof e);
            }
            u32 addr = strtoul(a, NULL, 16);
            DWORD limit = e[0] ? (DWORD)atoi(e) : 30000, start = GetTickCount();
            bool ok = false;
            while (GetTickCount() - start < limit) {
                if (Peek(addr, b, &v) && Compare(v, op, want)) { ok = true; break; }
                Sleep(20);
            }
            re_Log("replay: until %08lx %s %s %g: %s after %lu ms (value %g)", (unsigned long)addr, b, op, want,
                ok ? "ok" : "TIMEOUT", GetTickCount() - start, v);
            if (!ok) {
                re_Log("replay: until timed out, stopping the script");
                break;
            }
        } else if (!_stricmp(cmd, "tapuntil") && n >= 4 && LookupKey(a, &scan, &vk)) {
            // tapuntil KEY ADDR TYPE VALUE [TIMEOUT]: taps KEY every 300 ms until the value matches.
            char c4[32] = {}, e[32] = {};
            sscanf(line, "%*s %*s %*s %*s %31s %31s", c4, e);
            u32 addr = strtoul(b, NULL, 16);
            double want = atof(c4), v = 0;
            DWORD limit = e[0] ? (DWORD)atoi(e) : 60000, start = GetTickCount();
            bool ok = false;
            int taps = 0;
            while (GetTickCount() - start < limit) {
                if (Peek(addr, d, &v) && v == want) { ok = true; break; }
                Tap(scan, vk, 80);
                taps++;
                for (int i = 0; i < 11; i++) {
                    if (Peek(addr, d, &v) && v == want) break;
                    Sleep(20);
                }
            }
            re_Log("replay: tapuntil %s %08lx %s == %g: %s after %lu ms, %d taps (value %g)", a,
                (unsigned long)addr, d, want, ok ? "ok" : "TIMEOUT", GetTickCount() - start, taps, v);
            if (!ok) {
                re_Log("replay: tapuntil timed out, stopping the script");
                break;
            }
        } else if (!_stricmp(cmd, "clickuntil") && n >= 4) {
            // clickuntil X Y ADDR TYPE VALUE [TIMEOUT]: the first click also skips a screen's fade-in.
            char t4[16] = {}, v5[32] = {}, e[32] = {};
            sscanf(line, "%*s %*s %*s %*s %15s %31s %31s", t4, v5, e);
            int x = atoi(a), y = atoi(b);
            u32 addr = strtoul(d, NULL, 16);
            double want = atof(v5), v = 0;
            DWORD limit = e[0] ? (DWORD)atoi(e) : 30000, start = GetTickCount();
            bool ok = false;
            int clicks = 0;
            while (GetTickCount() - start < limit) {
                if (Peek(addr, t4, &v) && v == want) { ok = true; break; }
                Click(x, y, false);
                clicks++;
                for (int i = 0; i < 20 && !(Peek(addr, t4, &v) && v == want); i++)
                    Sleep(20);
            }
            re_Log("replay: clickuntil %d %d %08lx %s == %g: %s after %lu ms, %d clicks (value %g)", x, y,
                (unsigned long)addr, t4, want, ok ? "ok" : "TIMEOUT", GetTickCount() - start, clicks, v);
            if (!ok) {
                re_Log("replay: clickuntil timed out, stopping the script");
                break;
            }
        } else if (!_stricmp(cmd, "cam")) {
            Camera* c = Viewport_ActiveCamera(0);
            if (!c || IsBadReadPtr(c, sizeof *c) || !c->follow || IsBadReadPtr(c->follow, sizeof *c->follow)) {
                re_Log("replay: cam: none");
            } else {
                const HalVec3* t = &c->follow->t;
                f32 dx = c->pos.x - t->x, dy = c->pos.y - t->y, dz = c->pos.z - t->z;
                re_Log("replay: cam dist %.2f rest %.2f speed %.3f max %.3f minDt %.5f mode %u",
                    sqrtf(dx * dx + dy * dy + dz * dz), c->restDist, c->speed, c->maxSpeed, c->minDt, c->mode);
            }
        } else if (!_stricmp(cmd, "state")) {
            const u8* gi = (const u8*)RE_ADDR(0x00704220);   // GameInfo: +0 level, +1 craft
            re_Log("replay: state frontend %u shell %u mission %u level %u craft %u", g_FrontendState, g_ShellResult,
                *(const u8*)RE_ADDR(0x00704944), gi[0], gi[1]);
        } else if (!_stricmp(cmd, "move") && n >= 3) {
            MouseTo(atoi(a), atoi(b));
        } else if (!_stricmp(cmd, "click") && n >= 3) {
            Click(atoi(a), atoi(b), n >= 4 && !_stricmp(d, "right"));
        } else {
            re_Log("replay: line %d: bad command", lineNo);
        }
    }
    CloseHandle(f);
    g_active = false;
    return 0;
}

bool re_ReplayActive()
{
    return getenv("RE_INPUT") != NULL;
}

void ReplayStart()
{
    const char* path = getenv("RE_INPUT");
    if (!path || !*path)
        return;
    CreateThread(NULL, 0, ReplayThread, _strdup(path), 0, NULL);
}

void re_ReplayOverlay(GsysKeyboardState* kb, GsysMouseState* mouse)
{
    if (!g_active)
        return;
    if (kb) {
        if (!kb->valid) {   // DirectInput not acquired (no focus): start from "nothing pressed"
            memset(kb->keys, 0, sizeof kb->keys);
            kb->charCount = 0;
        }
        for (int i = 0; i < 256; i++)
            if (g_keyDown[i])
                kb->keys[i] = 1;
        LONG n = g_pendingChars;
        for (LONG i = 0; i < n && kb->charCount < 64; i++)
            kb->chars[kb->charCount++] = g_charBuf[i];
        InterlockedExchangeAdd(&g_pendingChars, -n);
        kb->valid = 1;
    }
    if (mouse) {
        if (!mouse->valid) {
            mouse->dx = mouse->dy = mouse->dz = 0;
            mouse->buttons = 0;
        }
        mouse->dx += InterlockedExchange(&g_mouseDX, 0);
        mouse->dy += InterlockedExchange(&g_mouseDY, 0);
        mouse->buttons |= g_mouseButtons;
        mouse->valid = 1;
    }
}
