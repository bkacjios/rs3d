// Game registry access (src/?pc/ per funcmap): values live under
// HKLM\Software\LucasArts Entertainment Company LLC\Rogue Squadron\v1.0.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "platform/base.h"

#include <windows.h>

// Key names live in the EXE's data; used by address so there is one copy.
#define kKeySoftware  reinterpret_cast<const char*>(0x00602B30)   // "Software"
#define kKeyCompany   reinterpret_cast<const char*>(0x00602B98)   // "LucasArts Entertainment Company LLC"
#define kKeyGame      reinterpret_cast<const char*>(0x00602C00)   // "Rogue Squadron"
#define kKeyVersion   reinterpret_cast<const char*>(0x00602C68)   // "v1.0"
// Empty class strings passed to RegCreateKeyEx.
#define kClass0       reinterpret_cast<char*>(0x00652FF0)
#define kClass1       reinterpret_cast<char*>(0x00652FF4)
#define kClass2       reinterpret_cast<char*>(0x00652FF8)
#define kClass3       reinterpret_cast<char*>(0x00652FFC)

// 004d9f40: reads a value into buf (size bytes). 0 ok, 1 value missing or
// empty, 0xff NULL argument. Quirk kept: when any parent key is missing the
// result is 0 (success) and buf is untouched.
u8 __cdecl Registry_ReadValue(u8* buf, const char* name, u32 size)
{
    if (buf == nullptr || name == nullptr)
        return 0xff;

    u8 result = 0;
    HKEY hSoftware = nullptr, hCompany = nullptr, hGame = nullptr, hVersion = nullptr;
    DWORD len = size;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, kKeySoftware, 0, KEY_READ, &hSoftware) == 0) {
        if (RegOpenKeyExA(hSoftware, kKeyCompany, 0, KEY_READ, &hCompany) == 0) {
            if (RegOpenKeyExA(hCompany, kKeyGame, 0, KEY_READ, &hGame) == 0) {
                LONG status = RegOpenKeyExA(hGame, kKeyVersion, 0, KEY_READ, &hVersion);
                if (status == 0) {
                    status = RegQueryValueExA(hVersion, name, nullptr, nullptr, buf, &len);
                    if (status != 0 || len == 0)
                        result = 1;
                }
                if (hVersion != nullptr)
                    RegCloseKey(hVersion);
            }
            if (hGame != nullptr)
                RegCloseKey(hGame);
        }
        if (hCompany != nullptr)
            RegCloseKey(hCompany);
    }
    if (hSoftware != nullptr)
        RegCloseKey(hSoftware);
    return result;
}
RE_HOOK(0x004D9F40, Registry_ReadValue);

// 004da085: creates the key path if needed and writes a REG_DWORD. 0, or -1
// on failure (or NULL name).
s32 __cdecl Registry_WriteValue(u8* data, const char* name, u32 size)
{
    if (name == nullptr)
        return -1;

    HKEY hSoftware = nullptr, hCompany = nullptr, hGame = nullptr, hVersion = nullptr;
    DWORD disposition;
    LONG status = RegCreateKeyExA(HKEY_LOCAL_MACHINE, kKeySoftware, 0, kClass0, 0, KEY_ALL_ACCESS,
                                  nullptr, &hSoftware, &disposition);
    if (status == 0)
        status = RegCreateKeyExA(hSoftware, kKeyCompany, 0, kClass1, 0, KEY_ALL_ACCESS, nullptr,
                                 &hCompany, &disposition);
    if (status == 0)
        status = RegCreateKeyExA(hCompany, kKeyGame, 0, kClass2, 0, KEY_ALL_ACCESS, nullptr,
                                 &hGame, &disposition);
    if (status == 0)
        status = RegCreateKeyExA(hGame, kKeyVersion, 0, kClass3, 0, KEY_ALL_ACCESS, nullptr,
                                 &hVersion, &disposition);
    if (status == 0)
        status = RegSetValueExA(hVersion, name, 0, REG_DWORD, data, size);

    if (hVersion != nullptr) RegCloseKey(hVersion);
    if (hGame != nullptr)    RegCloseKey(hGame);
    if (hCompany != nullptr) RegCloseKey(hCompany);
    if (hSoftware != nullptr) RegCloseKey(hSoftware);
    return status != 0 ? -1 : 0;
}
RE_HOOK(0x004DA085, Registry_WriteValue);
