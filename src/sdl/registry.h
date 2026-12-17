// RE_SDL: the registry functions that the game uses, over rogue_re.ini (registry.c). Include it after windows.h.
// The names must differ from those of Windows, which the same program links.
#pragma once
#define RE_OPTIONS_KEY "Software\\Rogue Squadron RE"   // below HKEY_CURRENT_USER: bgfx_glue/modern_options.c
#ifdef RE_SDL
LSTATUS WINAPI plat_RegOpenKeyExA(HKEY parent, const char* name, DWORD options, DWORD access, HKEY* out);
LSTATUS WINAPI plat_RegCreateKeyExA(HKEY parent, const char* name, DWORD reserved, char* cls, DWORD options, DWORD access,
                                    void* security, HKEY* out, DWORD* disposition);
LSTATUS WINAPI plat_RegQueryValueExA(HKEY key, const char* name, DWORD* reserved, DWORD* type, BYTE* data, DWORD* size);
LSTATUS WINAPI plat_RegSetValueExA(HKEY key, const char* name, DWORD reserved, DWORD type, const BYTE* data, DWORD size);
LSTATUS WINAPI plat_RegDeleteValueA(HKEY key, const char* name);
LSTATUS WINAPI plat_RegCloseKey(HKEY key);
#ifndef RE_REAL_REGISTRY
#define RegOpenKeyExA plat_RegOpenKeyExA
#define RegCreateKeyExA plat_RegCreateKeyExA
#define RegQueryValueExA plat_RegQueryValueExA
#define RegSetValueExA plat_RegSetValueExA
#define RegDeleteValueA plat_RegDeleteValueA
#define RegCloseKey plat_RegCloseKey
#endif
#endif
