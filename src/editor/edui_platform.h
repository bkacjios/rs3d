// RE_EDITOR: what edui_bgfx.cpp takes from Windows. On Windows the real thing; on Linux the few pieces it uses, with
// Windows' values: linux/window.c hands the editor its SDL events as these messages (edui_WndProc).
#ifndef EDITOR_EDUI_PLATFORM_H
#define EDITOR_EDUI_PLATFORM_H

#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#else
#include <pthread.h>

typedef void* HWND;
typedef unsigned WPARAM;
typedef long LONG;
typedef struct RECT { LONG left, top, right, bottom; } RECT;
typedef pthread_mutex_t CRITICAL_SECTION;

extern "C" void linux_WindowPixels(int* w, int* h);   // linux/window.c
extern "C" float linux_WindowScale(void);              // linux/window.c: the display's scale, 1 for 100 %

static inline void InitializeCriticalSection(CRITICAL_SECTION* cs) { pthread_mutex_init(cs, NULL); }
static inline void EnterCriticalSection(CRITICAL_SECTION* cs) { pthread_mutex_lock(cs); }
static inline void LeaveCriticalSection(CRITICAL_SECTION* cs) { pthread_mutex_unlock(cs); }
static inline LONG InterlockedExchange(volatile LONG* p, LONG v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
static inline void SetCapture(HWND) {}       // SDL keeps the mouse while a button is held
static inline void ReleaseCapture(void) {}
static inline int GetClientRect(HWND, RECT* r)
{
    int w = 0, h = 0;
    linux_WindowPixels(&w, &h);
    *r = RECT{0, 0, w, h};
    return 1;
}

enum {
    WM_SETFOCUS = 0x07, WM_KILLFOCUS = 0x08, WM_KEYDOWN = 0x100, WM_KEYUP, WM_CHAR, WM_SYSKEYDOWN = 0x104, WM_SYSKEYUP,
    WM_MOUSEMOVE = 0x200, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_LBUTTONDBLCLK, WM_RBUTTONDOWN, WM_RBUTTONUP, WM_RBUTTONDBLCLK,
    WM_MBUTTONDOWN, WM_MBUTTONUP, WM_MBUTTONDBLCLK, WM_MOUSEWHEEL, WM_MOUSEHWHEEL = 0x20e, WM_MOUSELEAVE = 0x2a3,
};
enum {
    VK_BACK = 8, VK_TAB, VK_RETURN = 13, VK_SHIFT = 16, VK_CONTROL, VK_MENU, VK_ESCAPE = 27, VK_SPACE = 32, VK_PRIOR,
    VK_NEXT, VK_END, VK_HOME, VK_LEFT, VK_UP, VK_RIGHT, VK_DOWN, VK_INSERT = 0x2d, VK_DELETE, VK_NUMPAD0 = 0x60,
    VK_NUMPAD9 = 0x69, VK_MULTIPLY, VK_ADD, VK_SUBTRACT = 0x6d, VK_DECIMAL, VK_DIVIDE, VK_F1 = 0x70, VK_F11 = 0x7a, VK_F12,
    VK_OEM_1 = 0xba, VK_OEM_PLUS, VK_OEM_COMMA, VK_OEM_MINUS, VK_OEM_PERIOD, VK_OEM_2, VK_OEM_3, VK_OEM_4 = 0xdb, VK_OEM_5,
    VK_OEM_6, VK_OEM_7,
};
#define WHEEL_DELTA 120
#define GET_X_LPARAM(l) ((int)(short)((l) & 0xffff))
#define GET_Y_LPARAM(l) ((int)(short)(((l) >> 16) & 0xffff))
#define GET_WHEEL_DELTA_WPARAM(w) ((short)(((w) >> 16) & 0xffff))
#endif

#endif
