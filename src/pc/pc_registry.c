// Game registry access (src/?pc/ per funcmap): values live under
// HKLM\Software\LucasArts Entertainment Company LLC\Rogue Squadron\v1.0.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "gsys/base.h"

#include <windows.h>
#include "sdl/registry.h"   // RE_SDL: rogue_re.ini

// Key names live in the EXE's data; used by address so there is one copy.
#define kKeySoftware  ((const char*)(RE_ADDR(0x00602B30)))   // "Software"
#define kKeyCompany   ((const char*)(RE_ADDR(0x00602B98)))   // "LucasArts Entertainment Company LLC"
#define kKeyGame      ((const char*)(RE_ADDR(0x00602C00)))   // "Rogue Squadron"
#define kKeyVersion   ((const char*)(RE_ADDR(0x00602C68)))   // "v1.0"
// Empty class strings passed to RegCreateKeyEx.
#define kClass0       ((char*)(RE_ADDR(0x00652FF0)))
#define kClass1       ((char*)(RE_ADDR(0x00652FF4)))
#define kClass2       ((char*)(RE_ADDR(0x00652FF8)))
#define kClass3       ((char*)(RE_ADDR(0x00652FFC)))

// 004d9f40: reads a value into buf (size bytes). 0 ok, 1 value missing or
// empty, 0xff NULL argument. Quirk kept: when any parent key is missing the
// result is 0 (success) and buf is untouched.
u8 __cdecl PcRegistry_ReadValue(u8* buf, const char* name, u32 size)
{
    if (buf == NULL || name == NULL)
        return 0xff;

    u8 result = 0;
    HKEY hSoftware = NULL, hCompany = NULL, hGame = NULL, hVersion = NULL;
    DWORD len = size;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, kKeySoftware, 0, KEY_READ, &hSoftware) == 0) {
        if (RegOpenKeyExA(hSoftware, kKeyCompany, 0, KEY_READ, &hCompany) == 0) {
            if (RegOpenKeyExA(hCompany, kKeyGame, 0, KEY_READ, &hGame) == 0) {
                LONG status = RegOpenKeyExA(hGame, kKeyVersion, 0, KEY_READ, &hVersion);
                if (status == 0) {
                    status = RegQueryValueExA(hVersion, name, NULL, NULL, buf, &len);
                    if (status != 0 || len == 0)
                        result = 1;
                }
                if (hVersion != NULL)
                    RegCloseKey(hVersion);
            }
            if (hGame != NULL)
                RegCloseKey(hGame);
        }
        if (hCompany != NULL)
            RegCloseKey(hCompany);
    }
    if (hSoftware != NULL)
        RegCloseKey(hSoftware);
    return result;
}
RE_HOOK(0x004D9F40, PcRegistry_ReadValue);

// 004da085: creates the key path if needed and writes a REG_DWORD. 0, or -1
// on failure (or NULL name).
s32 __cdecl PcRegistry_WriteValue(u8* data, const char* name, u32 size)
{
    if (name == NULL)
        return -1;

    HKEY hSoftware = NULL, hCompany = NULL, hGame = NULL, hVersion = NULL;
    DWORD disposition;
    LONG status = RegCreateKeyExA(HKEY_LOCAL_MACHINE, kKeySoftware, 0, kClass0, 0, KEY_ALL_ACCESS,
                                  NULL, &hSoftware, &disposition);
    if (status == 0)
        status = RegCreateKeyExA(hSoftware, kKeyCompany, 0, kClass1, 0, KEY_ALL_ACCESS, NULL,
                                 &hCompany, &disposition);
    if (status == 0)
        status = RegCreateKeyExA(hCompany, kKeyGame, 0, kClass2, 0, KEY_ALL_ACCESS, NULL,
                                 &hGame, &disposition);
    if (status == 0)
        status = RegCreateKeyExA(hGame, kKeyVersion, 0, kClass3, 0, KEY_ALL_ACCESS, NULL,
                                 &hVersion, &disposition);
    if (status == 0)
        status = RegSetValueExA(hVersion, name, 0, REG_DWORD, data, size);

    if (hVersion != NULL) RegCloseKey(hVersion);
    if (hGame != NULL)    RegCloseKey(hGame);
    if (hCompany != NULL) RegCloseKey(hCompany);
    if (hSoftware != NULL) RegCloseKey(hSoftware);
    return status != 0 ? -1 : 0;
}
RE_HOOK(0x004DA085, PcRegistry_WriteValue);
