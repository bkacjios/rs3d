// RE_EMBED_DATA: the game's data are in the EXE (tools/pack_data.py), which is then all there is to the game. They are
// unpacked to %LOCALAPPDATA%\Rogue Squadron RE, the folder the game then runs in: its saves (PlayerProfiles) and
// rogue_re.ini are kept there too. The game reads its data through the Windows calls, the C library and the video
// library's own, so files on disk serve them all as they are.
//
// A file ".data-<SHA-1>" there says which data were unpacked last; while it is there, nothing is written again.
#ifdef RE_EMBED_DATA

#include "re/hook.h"

#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdint.h>
#include <wchar.h>

typedef struct PackFile { uint32_t name, data, size; } PackFile;
extern const uint8_t re_pack[];           // uint32_t count, then PackFile[count], offsets from re_pack
extern const char re_pack_id[];

static int MakeDirs(wchar_t* path)   // every folder of path up to its last backslash
{
    for (wchar_t* p = path + 3; *p; p++)
        if (*p == L'\\') {
            *p = 0;
            const BOOL ok = CreateDirectoryW(path, NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
            *p = L'\\';
            if (!ok)
                return 0;
        }
    return 1;
}

static int WriteAll(const wchar_t* path, const uint8_t* data, uint32_t size)
{
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    DWORD put = 0;
    BOOL ok = TRUE;
    for (uint32_t done = 0; ok && done < size; done += put)
        ok = WriteFile(h, data + done, size - done > (1u << 24) ? (1u << 24) : size - done, &put, NULL) && put;
    CloseHandle(h);
    return ok;
}

// Unpacks the data if they are not there yet and makes their folder the current one. 0 if that cannot be done.
int re_EmbedUnpack(void)
{
    wchar_t dir[MAX_PATH], path[MAX_PATH * 2];
    if (SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0, dir) != S_OK)
        return 0;
    wcscat(dir, L"\\Rogue Squadron RE\\");
    if (!MakeDirs(dir))
        return 0;
    swprintf(path, MAX_PATH * 2, L"%ls.data-%hs", dir, re_pack_id);
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
        re_Log("embedded: unpacking the game's data to %ls", dir);
        const uint32_t count = *(const uint32_t*)re_pack;
        const PackFile* files = (const PackFile*)(re_pack + 4);
        for (uint32_t i = 0; i < count; i++) {
            swprintf(path, MAX_PATH * 2, L"%ls%hs", dir, (const char*)re_pack + files[i].name);
            if (!MakeDirs(path) || !WriteAll(path, re_pack + files[i].data, files[i].size)) {
                re_Log("embedded: cannot write %ls (%lu)", path, GetLastError());
                return 0;
            }
        }
        WIN32_FIND_DATAW fd;   // the marks of data unpacked before
        swprintf(path, MAX_PATH * 2, L"%ls.data-*", dir);
        HANDLE find = FindFirstFileW(path, &fd);
        if (find != INVALID_HANDLE_VALUE) {
            do {
                swprintf(path, MAX_PATH * 2, L"%ls%ls", dir, fd.cFileName);
                DeleteFileW(path);
            } while (FindNextFileW(find, &fd));
            FindClose(find);
        }
        swprintf(path, MAX_PATH * 2, L"%ls.data-%hs", dir, re_pack_id);
        if (!WriteAll(path, (const uint8_t*)"", 0))
            return 0;
    }
    return SetCurrentDirectoryW(dir);
}

#endif
