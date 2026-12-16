// gsys/logwin.c (platform): leaf functions of the debug log window (only used when <APP>_ENABLE_LOG
// is set). Up to 8 windows, each a 256 x 128 character buffer plus view state.
// Decompiled from ROGUE SQUADRON.EXE v1.0. LogWin_WndProc/Create/RegisterClass/DestroyAll stay original.
#include "re/hook.h"
#include "platform/base.h"

#include <string.h>
#include <windows.h>

typedef struct LogWindow {
    u8 text[256][128];          // +0x0000 character grid, rows of 128
    u16 curCol;                 // +0x8000 write position
    u16 curRow;                 // +0x8002
    u16 clientW;                // +0x8004 client size in pixels (WM_SIZE)
    u16 clientH;                // +0x8006
    u16 scrollCol;              // +0x8008 first visible column
    u16 scrollRow;              // +0x800a first visible row
    TEXTMETRICA tm;             // +0x800c
    u16 cols;                   // +0x8044 used columns
    u16 rows;                   // +0x8046 used rows
    u8 autoScroll;              // +0x8048
    u8 unk_8049[3];
    HWND hwnd;                  // +0x804c
} LogWindow;                    // 0x8050

#define g_LogWindows   RE_ARRAY(0x007482C0, LogWindow)
#define g_CurLogWindow RE_GLOBAL(0x006E0D94, u16)

void __fastcall LogWin_Clear(HDC hdc)   // 00589a40
{
    SelectObject(hdc, GetStockObject(SYSTEM_FIXED_FONT));
    LogWindow* w = &g_LogWindows[g_CurLogWindow];
    GetTextMetricsA(hdc, &w->tm);
    memset(w->text, 0x20, sizeof(w->text));
    w->curRow = 0;
    w->curCol = 0;
    w->scrollCol = 0;
    w->scrollRow = 0;
}
RE_HOOK(0x00589A40, LogWin_Clear);

// Visible extent: ceil(client / cell), cut so that scroll + visible stays inside the used area.
static u16 Visible(u16 client, s32 cell, u16 scroll, u16 used)
{
    u16 v = (u16)(((s32)client + cell - 1) / cell);
    if ((s32)scroll + (s32)v > (s32)used)
        v = (u16)(used - scroll);
    return v;
}

u16 __fastcall LogWin_VisibleCols(u32 win)   // 00589ad0
{
    LogWindow* w = &g_LogWindows[win & 0xffff];
    return Visible(w->clientW, w->tm.tmMaxCharWidth, w->scrollCol, w->cols);
}
RE_HOOK(0x00589AD0, LogWin_VisibleCols);

u16 __fastcall LogWin_VisibleRows(u32 win)   // 00589b30
{
    LogWindow* w = &g_LogWindows[win & 0xffff];
    return Visible(w->clientH, w->tm.tmHeight, w->scrollRow, w->rows);
}
RE_HOOK(0x00589B30, LogWin_VisibleRows);

void __fastcall LogWin_Invalidate(u32 win)   // 00589b90
{
    SendMessageA(g_LogWindows[win & 0xffff].hwnd, 0x400, 0, 0);
}
RE_HOOK(0x00589B90, LogWin_Invalidate);

void __fastcall LogWin_Paint(HDC hdc, u32 win)   // 00589bc0
{
    SelectObject(hdc, GetStockObject(SYSTEM_FIXED_FONT));
    u32 cols = LogWin_VisibleCols(win);
    s32 rows = LogWin_VisibleRows(win);
    if (cols == 0)
        return;
    LogWindow* w = &g_LogWindows[win & 0xffff];
    for (s32 i = 0; i < rows; i++)
        TextOutA(hdc, 0, w->tm.tmHeight * i, (const char*)&w->text[w->scrollRow + i][w->scrollCol], cols);
}
RE_HOOK(0x00589BC0, LogWin_Paint);

// 00589c60: pads the line with blanks, advances, scrolls the grid up one row when full.
void __fastcall LogWin_NewLine(u32 win)
{
    LogWindow* w = &g_LogWindows[win & 0xffff];
    while (w->curCol < w->cols) {
        w->text[w->curRow][w->curCol] = 0x20;
        w->curCol++;
    }
    w->curCol = 0;
    w->curRow++;
    if (w->curRow == w->rows) {
        for (u32 i = 1; i < w->rows; i++)
            memcpy(w->text[i - 1], w->text[i], 0x80);
        w->curRow = w->rows - 1;
        memset(w->text[w->rows - 1], 0x20, 0x80);
    }
}
RE_HOOK(0x00589C60, LogWin_NewLine);

void __fastcall LogWin_PutString(u32 win, const char* text)   // 00589d50
{
    LogWindow* w = &g_LogWindows[win & 0xffff];
    for (; *text; text++) {
        if (*text != '\n') {
            w->text[w->curRow][w->curCol] = (u8)*text;
            w->curCol++;
            if (w->curCol != w->cols)
                continue;
        }
        LogWin_NewLine(win);
    }
}
RE_HOOK(0x00589D50, LogWin_PutString);

// 00589dd0: scrolls so the newest row is visible (WM_USER+1 to the window); true if it did.
u8 __fastcall LogWin_AutoScroll(u32 win)
{
    LogWindow* w = &g_LogWindows[win & 0xffff];
    if (!w->autoScroll)
        return 0;
    u32 visible = LogWin_VisibleRows(win);
    if ((s32)((s32)w->curRow - (s32)w->scrollRow) < (s32)visible)
        return 0;
    u32 top = (u32)((s32)w->curRow - (s32)(LogWin_VisibleRows(win) & 0xffff) + 1);
    SendMessageA(w->hwnd, 0x401, 0, (LPARAM)(top << 16));
    return 1;
}
RE_HOOK(0x00589DD0, LogWin_AutoScroll);

void __fastcall LogWin_Print(u32 win, const char* text)   // 00589e50
{
    if (g_LogWindows[win & 0xffff].hwnd == 0)
        return;
    LogWin_PutString(win, text);
    if (!LogWin_AutoScroll(win))
        LogWin_Invalidate(win);
}
RE_HOOK(0x00589E50, LogWin_Print);
