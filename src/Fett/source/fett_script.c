// Fett/source/fett_script.c: script natives of the shell ("wor_", "obj_" prefixes): which disc is in the drive and the
// generic object value access. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include <stdio.h>
#include <string.h>

#include "re/hook.h"
#include "Fett/source/fett.h"

typedef struct FettFileSvc FettFileSvc;
RE_VAR(0x00708644, FettFileSvc *, g_fettFile);  // FILE service: slot 0 open(name, mode)
#define g_fettFile_slots RE_VIEW(void* *, g_fettFile)
RE_VAR(0x0070863C, void* *, g_svcDir);  // DIRECTORY service: 0 open(name, mode), 1 close, 2 read(f, buf, n), 5 seek(f, pos, whence)
RE_VAR_DEF(0x0070863C, 0x4, void* *, g_svcDir);
RE_VAR(0x00708608, void* *, g_fettShell);  // TIMER service: slot 5 (+0x14) delays by n PIT counts

RE_FUNC(0x0050404F, void, __cdecl, FettDb_Reset_s, (void));
RE_FUNC(0x00507178, s32, __cdecl, FettGui_SetCursor_s, (s32 cursor));

// 004ec147: script native wor_GetCurrentDisk (no arguments): finds which BUNDLE.00n file is the newest. Opens
// $PRE_DISK_SWAP$ and $CACHE_PRE_DISK_SWAP$ (the handles are not used or closed), resets the databases and reads the
// 16 byte header of BUNDLE.000 .. BUNDLE.009: two big endian numbers at +4 and +0xc; the file counts when the first is
// more than 100 above the second (the last such file wins). Shows the wait cursor (2) while it works and waits
// 0x1234dc PIT counts (one second) at the end. Returns the file number or -1.
s32 __cdecl wor_GetCurrentDisk(void)
{
    typedef void *(__cdecl * OpenFn)(const char *, const char *);
    typedef void(__cdecl * CloseFn)(void *);
    typedef void(__cdecl * ReadFn)(void *, void *, s32);
    typedef void(__cdecl * SeekFn)(void *, s32, s32);
    typedef void(__cdecl * DelayFn)(s32);

    s32 disk = -1;
    u8 header[0x10];
    char name[0x38];
    ((OpenFn)g_fettFile_slots[0])("$PRE_DISK_SWAP$", "rb");
    ((OpenFn)g_fettFile_slots[0])("$CACHE_PRE_DISK_SWAP$", "rb");
    FettDb_Reset_s();
    for (s32 i = 0; i < 10; i++) {
        sprintf(name, "BUNDLE.%03d", i);
        void *f = ((OpenFn)g_svcDir[0])(name, "rb");
        if (f != 0) {
            ((ReadFn)g_svcDir[2])(f, header, 0x10);
            ((SeekFn)g_svcDir[5])(f, 0, 2);
            u32 a = (u32)header[4] << 24 | (u32)header[5] << 16 | (u32)header[6] << 8 | header[7];
            u32 b = (u32)header[0xc] << 24 | (u32)header[0xd] << 16 | (u32)header[0xe] << 8 | header[0xf];
            if (a > b + 0x64)
                disk = i;
            ((CloseFn)g_svcDir[1])(f);
        }
    }
    s32 prev = FettGui_SetCursor_s(2);
    ((DelayFn)g_fettShell[0x14 / 4])(0x1234dc);
    FettGui_SetCursor_s(prev);
    return disk;
}
RE_HOOK(0x004EC147, wor_GetCurrentDisk);
