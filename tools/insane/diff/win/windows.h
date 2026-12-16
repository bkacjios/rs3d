// Minimal stand-in for <windows.h> in the Linux differential tests (tools/insane/diff/runh.sh puts this directory first
// on the include path). Only what the INSANE file sources use; the test supplies the functions (stdcall stubs that
// log their arguments), and patches the same stubs into the original EXE's import slots.
#pragma once
#include <stdint.h>
#ifndef __stdcall
#define __stdcall __attribute__((stdcall))
#endif
#define WINAPI __stdcall
typedef void *HANDLE;
typedef int BOOL;
typedef unsigned int UINT;
typedef unsigned int DWORD;
typedef unsigned short WORD;
typedef const char *LPCSTR;
typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef struct _WIN32_FIND_DATAA {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
    DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1;
    char cFileName[260];
    char cAlternateFileName[14];
} WIN32_FIND_DATAA;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_NORMAL 0x80
#define GENERIC_READ 0x80000000u
#define FILE_SHARE_READ 1
#define OPEN_EXISTING 3
#define DRIVE_REMOVABLE 2
#define DRIVE_FIXED 3
#define DRIVE_REMOTE 4
#define DRIVE_CDROM 5
HANDLE WINAPI FindFirstFileA(LPCSTR, WIN32_FIND_DATAA *);
BOOL WINAPI FindNextFileA(HANDLE, WIN32_FIND_DATAA *);
UINT WINAPI GetDriveTypeA(LPCSTR);
HANDLE WINAPI CreateFileA(LPCSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
BOOL WINAPI CloseHandle(HANDLE);
BOOL WINAPI GetFileTime(HANDLE, FILETIME *, FILETIME *, FILETIME *);
BOOL WINAPI FileTimeToDosDateTime(const FILETIME *, WORD *, WORD *);
