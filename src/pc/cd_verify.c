// pc/cd check: startup CD verification (CD_VerifyDisc 004ec466).
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "gsys/base.h"

#include <windows.h>
#include <string.h>

RE_FUNC(0x0050376F, void, __cdecl, wor_SetDiskMessage, (const char* text));
RE_FUNC(0x005036F0, void, __cdecl, Fett_PumpInput, (s32 a, s32 b));
RE_FUNC(0x005A1F40, void, __cdecl, CRT_exit, (s32 code));
RE_FUNC(0x0051E765, void, __cdecl, Bundle_Config, (s32 kind, const char* path, s32 arg));
RE_FUNC(0x00587A50, void, __cdecl, gsys_LogPrintf, (const char* fmt, ...));
RE_FUNC(0x0059EC10, char*, __cdecl, CRT_strcpy, (char* dst, const char* src));
RE_FUNC(0x0059EC20, char*, __cdecl, CRT_strcat, (char* dst, const char* src));
RE_FUNC(0x0059E470, int,  __cdecl, CRT_sprintf, (char* dst, const char* fmt, ...));

#define g_CdCheckEnabled RE_GLOBAL(0x0060DB0C, u8)
// Host interface tables: registry access ([5] = read string value) and file access
// ([0] open, [1] close, [7] length).
typedef int (__cdecl *RegReadFn)(const char* key, char* out, int size);
typedef void* (__cdecl *FileOpenFn)(const char* name, const char* mode);
typedef void (__cdecl *FileCloseFn)(void* file);
typedef int (__cdecl *FileLengthFn)(void* file);
RE_VAR(0x00708628, void **, g_registrySvc);
typedef struct FettFileSvc FettFileSvc;
RE_VAR(0x00708644, FettFileSvc *, g_fettFile);
#define g_fettFile_slots RE_VIEW(void* *, g_fettFile)

#define STR(addr) (((const char*)(addr)))

// 004ec466: with the CD check enabled (registry-driven flag 0060db0c) the CD Path must be a
// CD-ROM holding rogue\Data\bundle.000 (not writeable), with a volume label starting
// "ROGUE_1_00" and a 0xB00000 byte zScrnWipePageflip.TGA; otherwise asks for the disc again.
// Without the flag it only points the bundle search path at "Source Dir".
// RE_GOG: the check is always skipped, as in the GOG/Steam EXE.
void __cdecl CD_VerifyDisc()
{
#ifdef RE_FIXES
    char path[128];   // "Source Dir" may fill 80 bytes by itself (GOG's default folder: 70), and "Rogue\Data\" is added to it
#else
    char path[80];
#endif
    wor_SetDiskMessage(STR(RE_ADDR(0x0060DD4C)));          // "TXT_REINSERT_CD ..."

#ifdef RE_GOG
    const bool checkCd = false;
#else
    const bool checkCd = g_CdCheckEnabled != 0;
#endif
    RegReadFn regRead = (RegReadFn)g_registrySvc[5];

    if (!checkCd) {
#if defined(RE_SDL) && defined(_WIN32)   // on Linux src/linux/files.c does this
        // The game's own folder comes first: no installer has to have set "Source Dir", and it may name a folder that is gone.
        if (GetFileAttributesA("DATA\\BUNDLE.000") != INVALID_FILE_ATTRIBUTES) {
            Bundle_Config(6, ".\\DATA\\", 0);
            return;
        }
#endif
        if (regRead(STR(RE_ADDR(0x0060E044)), path, 0x50) == 0) {      // "Source Dir"
            CRT_strcat(path, STR(RE_ADDR(0x0060E050)));                  // "Rogue\Data\"
            Bundle_Config(6, path, 0);
        }
        return;
    }

    if (regRead(STR(RE_ADDR(0x0060DDA8)), path, 0x50) == 0) {          // "CD Path"
        if (GetDriveTypeA(path) == DRIVE_CDROM) {
            char bundle[128];
            CRT_strcpy(bundle, path);
            CRT_strcat(bundle, STR(RE_ADDR(0x0060DDB0)));                // "\Rogue\Data\bundle.000"
            FileOpenFn fopenFn = ((FileOpenFn)(g_fettFile_slots[0]));
            FileCloseFn fcloseFn = ((FileCloseFn)(g_fettFile_slots[1]));
            FileLengthFn flenFn = ((FileLengthFn)(g_fettFile_slots[7]));
            void* f = fopenFn(bundle, STR(RE_ADDR(0x0060DDC8)));           // opened for writing must FAIL
            if (f == NULL) {
                char label[16];
                char volume[128];
                CRT_sprintf(label, STR(RE_ADDR(0x0060DDEC)), 1.0);       // "ROGUE_%.3f" -> "ROGUE_1.000"
                label[7] = '_';                                  // -> "ROGUE_1_000"
                for (;;) {
                    if (GetVolumeInformationA(path, volume, 0x80, NULL, NULL, NULL, NULL, 0)) {
                        if (strncmp(volume, label, strlen(label) - 1) == 0) {
                            char dir[128];
                            CRT_strcpy(dir, path);
                            CRT_strcat(dir, STR(RE_ADDR(0x0060DE58)));   // "\Rogue\Data\"
                            Bundle_Config(6, dir, 0);
                            void* tga = fopenFn(STR(RE_ADDR(0x0060DE6C)), STR(RE_ADDR(0x0060DE68)));
                            if (tga != NULL) {
                                int size = flenFn(tga);
                                if (size == 0xB00000) {
                                    fcloseFn(tga);
                                    return;
                                }
                                gsys_LogPrintf(STR(RE_ADDR(0x0060DEB4)), STR(RE_ADDR(0x0060DE90)), size, 0xB00000);
                                fcloseFn(tga);
                            } else {
                                gsys_LogPrintf(STR(RE_ADDR(0x0060DF0C)), STR(RE_ADDR(0x0060DEE8)));
                            }
                        } else {
                            gsys_LogPrintf(STR(RE_ADDR(0x0060DDF8)), volume, label);
                        }
                    } else {
                        gsys_LogPrintf(STR(RE_ADDR(0x0060DE30)), GetLastError());
                    }
                    char msg[512];
                    CRT_sprintf(msg, STR(RE_ADDR(0x0060DF24)), label);  // "TXT_INSERT_CD ..."
                    wor_SetDiskMessage(msg);
                    Fett_PumpInput(0, 0);
                }
            }
            fcloseFn(f);
            gsys_LogPrintf(STR(RE_ADDR(0x0060DDCC)));                    // "CDERR: The CD is writeable"
        } else {
            gsys_LogPrintf(STR(RE_ADDR(0x0060DF80)));                    // CD_PATH not a CD-ROM
        }
    } else {
        gsys_LogPrintf(STR(RE_ADDR(0x0060DFB0)));                        // no CD_PATH key
    }
    wor_SetDiskMessage(STR(RE_ADDR(0x0060DFD4)));                        // "TXT_REINSTALL_FROM_CD ..."
    Fett_PumpInput(0, 0);
    CRT_exit(0);
}
RE_HOOK(0x004EC466, CD_VerifyDisc);
