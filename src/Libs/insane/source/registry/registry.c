// INSANE registry service "REGISTRY=insane" (Libs/insane/source/?registry/?registry.c, name guessed; the
// funcmap puts Registry_ReadData..Registry_ReadValue in ?timer.c).
//
// Values live under HKEY_LOCAL_MACHINE\<root>\<company>\<product>\<version>; the game configures
// software\LucasArts Entertainment Company LLC\Rogue Squadron\v1.0 (Registry_Config from main).
// See decomp/docs/insane_core.md section 4.

#include <stdarg.h>
#include <string.h>
#include <windows.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"
#include "sdl/registry.h"   // RE_SDL: rogue_re.ini

// ---- original globals -------------------------------------------------------------------------
RE_VAR(0x006CF660, LecShareHost *, g_regHost);
RE_VAR_DEF(0x006CF660, 0x4, LecShareHost *, g_regHost);
RE_VAR(0x006CF664, void *, g_regHostParam);
RE_VAR_DEF(0x006CF664, 0x4, void *, g_regHostParam);
#define g_regRootKey        RE_ARRAY(0x006398C8, char)     // [104] "Software"
#define g_regCompany        RE_ARRAY(0x00639930, char)     // [104] "LucasArts Entertainment Company"
#define g_regProduct        RE_ARRAY(0x00639998, char)     // [104] "Generic Product"
#define g_regVersion        RE_ARRAY(0x00639A00, char)     // [104] "v1.0"
#define g_regClass          RE_ARRAY(0x006CF668, char)     // 4 empty class strings, 4 bytes apart

RE_VAR(0x00639A68, void *[4], g_regModuleTable);  // LECMODULE=insane_registry
RE_VAR(0x00639A78, void *[7], g_regTable);  // REGISTRY=insane (RegistryVtbl)
#define kNameModule         RE_ARRAY(0x00639A94, char)     // "LECMODULE=insane_registry"
#define kNameRegistry       RE_ARRAY(0x00639AB0, char)     // "REGISTRY=insane"

RE_FUNC(0x0059EC10, char *, __cdecl, game_strcpy, (char *dst, const char *src));

s32 __cdecl Registry_WriteData(const char *name, const void *data, u32 size);
s32 __cdecl Registry_ReadData(const char *name, void *buf, u32 size);

// @ 0x00552420  Registry_Register
// Note: the LECMODULE table's reg slot holds Timer_Register (original copy/paste slip, harmless).
s32 __cdecl Registry_Register(LecShareHost *host, void *param)
{
    g_regHost = host;
    g_regHostParam = param;
    host->Publish(kNameModule, g_regModuleTable);
    g_regHost->Publish(kNameRegistry, g_regTable);
    return 0;
}
RE_HOOK(0x00552420, Registry_Register);

// @ 0x00552461  Registry_Config
// Tag list (tag, string)... 0-terminated: 1 product, 2 root key, 3 company, 4 version. -1 on an unknown tag.
s32 __cdecl Registry_Config(s32 tag, ...)
{
    va_list args;
    va_start(args, tag);
    while (tag != 0) {
        const char *value = va_arg(args, const char *);
        switch (tag) {
        case 1: game_strcpy(g_regProduct, value); break;
        case 2: game_strcpy(g_regRootKey, value); break;
        case 3: game_strcpy(g_regCompany, value); break;
        case 4: game_strcpy(g_regVersion, value); break;
        default: va_end(args); return -1;
        }
        tag = va_arg(args, s32);
    }
    va_end(args);
    return 0;
}
RE_HOOK(0x00552461, Registry_Config);

// @ 0x0055254f  Registry_Unregister
void __cdecl Registry_Unregister(void)
{
    g_regHost->Unpublish("REGISTRY=insane");
    g_regHost->Unpublish("LECMODULE=insane_registry");
}
RE_HOOK(0x0055254F, Registry_Unregister);

// @ 0x00552575  Registry_Startup
s32 __cdecl Registry_Startup(void) { return 0; }
RE_HOOK(0x00552575, Registry_Startup);

// @ 0x0055257c  Registry_Shutdown
void __cdecl Registry_Shutdown(void) {}
RE_HOOK(0x0055257C, Registry_Shutdown);

// @ 0x00552581  Registry_SetEntry
void __cdecl Registry_SetEntry(const char *root, const char *company, const char *product, const char *version)
{
    game_strcpy(g_regRootKey, root);
    game_strcpy(g_regCompany, company);
    game_strcpy(g_regProduct, product);
    game_strcpy(g_regVersion, version);
}
RE_HOOK(0x00552581, Registry_SetEntry);

// @ 0x005525ca  Registry_WriteData
// Creates the key path and stores the value. Quirk: the type is always REG_DWORD, whatever the size
// (strings and blobs included).
s32 __cdecl Registry_WriteData(const char *name, const void *data, u32 size)
{
    if (!name)
        return -1;
    HKEY root = 0, company = 0, product = 0, version = 0;
    DWORD disposition;
    LSTATUS err = RegCreateKeyExA(HKEY_LOCAL_MACHINE, g_regRootKey, 0, g_regClass + 0, 0, KEY_ALL_ACCESS, 0, &root,
                                  &disposition);
    if (err == ERROR_SUCCESS)
        err = RegCreateKeyExA(root, g_regCompany, 0, g_regClass + 4, 0, KEY_ALL_ACCESS, 0, &company, &disposition);
    if (err == ERROR_SUCCESS)
        err = RegCreateKeyExA(company, g_regProduct, 0, g_regClass + 8, 0, KEY_ALL_ACCESS, 0, &product,
                              &disposition);
    if (err == ERROR_SUCCESS)
        err = RegCreateKeyExA(product, g_regVersion, 0, g_regClass + 12, 0, KEY_ALL_ACCESS, 0, &version,
                              &disposition);
    if (err == ERROR_SUCCESS)
        err = RegSetValueExA(version, name, 0, REG_DWORD, (const BYTE *)data, size);
    if (version)
        RegCloseKey(version);
    if (product)
        RegCloseKey(product);
    if (company)
        RegCloseKey(company);
    if (root)
        RegCloseKey(root);
    return err != ERROR_SUCCESS ? -1 : 0;
}
RE_HOOK(0x005525CA, Registry_WriteData);

// @ 0x00552720  Registry_ReadData
// Also the ReadString slot. Values read by the game: "Source Dir" and "CD Path" (CD check 004ec466).
s32 __cdecl Registry_ReadData(const char *name, void *buf, u32 size)
{
    if (!name || !buf)
        return -1;
    HKEY root = 0, company = 0, product = 0, version = 0;
    DWORD len = size;
    LSTATUS err = RegOpenKeyExA(HKEY_LOCAL_MACHINE, g_regRootKey, 0, KEY_READ, &root);
    if (err == ERROR_SUCCESS)
        err = RegOpenKeyExA(root, g_regCompany, 0, KEY_READ, &company);
    if (err == ERROR_SUCCESS)
        err = RegOpenKeyExA(company, g_regProduct, 0, KEY_READ, &product);
    if (err == ERROR_SUCCESS)
        err = RegOpenKeyExA(product, g_regVersion, 0, KEY_READ, &version);
    if (err == ERROR_SUCCESS)
        err = RegQueryValueExA(version, name, 0, 0, (BYTE *)buf, &len);
    if (version)
        RegCloseKey(version);
    if (product)
        RegCloseKey(product);
    if (company)
        RegCloseKey(company);
    if (root)
        RegCloseKey(root);
    return err != ERROR_SUCCESS ? -1 : 0;
}
RE_HOOK(0x00552720, Registry_ReadData);

// @ 0x0055284e  Registry_WriteString
s32 __cdecl Registry_WriteString(const char *name, const char *str)
{
    return Registry_WriteData(name, str, strlen(str) + 1);
}
RE_HOOK(0x0055284E, Registry_WriteString);

// @ 0x00552873  Registry_WriteValue
s32 __cdecl Registry_WriteValue(const char *name, s32 value)
{
    if (!name)
        return -1;
    return Registry_WriteData(name, &value, 4);
}
RE_HOOK(0x00552873, Registry_WriteValue);

// @ 0x00552895  Registry_ReadValue
s32 __cdecl Registry_ReadValue(const char *name)
{
    s32 value = -1;
    if (name)
        Registry_ReadData(name, &value, 4);
    return value;
}
RE_HOOK(0x00552895, Registry_ReadValue);

extern s32 __cdecl Timer_Register();
RE_VAR_DATA(0x00639A68, 0x10, void *[4], g_regModuleTable,
{
    (void*)Timer_Register, (void*)Registry_Unregister, (void*)Registry_Startup, (void*)Registry_Shutdown,
});

RE_VAR_DATA(0x00639A78, 0x1c, void *[7], g_regTable,
{
    (void*)Registry_SetEntry, (void*)Registry_ReadValue, (void*)Registry_WriteValue, (void*)Registry_ReadData,
    (void*)Registry_WriteData, (void*)Registry_ReadData, (void*)Registry_WriteString,
});
