// src/pc/lec_main.c: LecMain, the INSANE engine start-up of the PC shell. It builds the
// service defaults string ("VIDEO=rogue MOUSE=rogue ..."), initialises LecShare, configures the
// INSANE services (bundles, file system, registry, video, script) and runs the application between
// LecShare_Startup and LecShare_Shutdown. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include <string.h>
#include "gsys/base.h"
#include "Libs/insane/source/clami/script.h"
#include "Libs/insane/source/insane.h"

#define g_LecDefaults        RE_ARRAY(0x00658848, char)             // 256 bytes, LecMain
#define g_LecDefaults2       RE_ARRAY(0x00658948, char)             // 256 bytes, LecMain_Restart
#define g_LecLogCounter      RE_GLOBAL(0x00658828, s32)
#define g_LecUseRogueVideo    RE_GLOBAL(0x00658830, s32)
#define g_LecUseRogueMemory   RE_GLOBAL(0x00658834, s32)
#define g_LecUseRogueMouse    RE_GLOBAL(0x00658838, s32)
#define g_LecUseRogueKeyboard RE_GLOBAL(0x0065883C, s32)
#define g_LecUseRogueJoystick RE_GLOBAL(0x00658840, s32)
RE_VAR(0x00708638, void* *, g_gameSvc);  // Fett interface table; [8] = run

// LecShareHost, only the two entries used here.
typedef struct LecHost {
    void* fn[4];
    s32 (__cdecl* BatchSubscribe)(void* list, const char* cfg);   // +0x10
    s32 (__cdecl* BatchUnsubscribe)(void* list);                  // +0x14
} LecHost;
typedef struct ShareHost ShareHost;
RE_VAR(0x00708614, ShareHost *, g_LecShare);
RE_VAR_DEF(0x00708614, 0x4, ShareHost *, g_LecShare);
#define g_LecShare_LecHost RE_VIEW(LecHost *, g_LecShare)

typedef struct LecSleepEntry {
    const char* name;
    void*       fn;
} LecSleepEntry;
RE_VAR(0x00658844, LecSleepEntry *, g_LecSleepTable);  // {name, fn} pairs, name == 0 ends
RE_VAR_DEF(0x00658844, 0x4, LecSleepEntry *, g_LecSleepTable);

RE_VAR(0x0060D450, LecRegisterEntry[52], g_LecRegisterList);        // passed to LecShare_Initialize
RE_VAR(0x0060D320, LecSubscription[25], g_LecSubscribeList);        // services of the application
RE_VAR(0x0060C0B8, ClamiConstant[89], g_LecScriptConstants);
RE_VAR(0x0060B470, ClamiFunction[131], g_LecScriptFunctions);

RE_FUNC(0x00587A50, void, __cdecl, gsys_LogPrintf, (const char* fmt, ...));
RE_FUNC(0x00584B00, u32, __cdecl, gsys_GetFreeMemory, (void));
RE_FUNC(0x0059F720, void*, __cdecl, CRT_malloc, (u32 size));
RE_FUNC(0x005A00F0, void, __cdecl, CRT_free, (void* p));
RE_FUNC(0x005A24A0, s32, __cdecl, CRT_sscanf, (const char* s, const char* fmt, ...));
RE_FUNC(0x005A2560, s32, __cdecl, CRT_printf, (const char* fmt, ...));
RE_FUNC(0x0050B720, LecHost*, __cdecl, LecShare_Initialize, (void* errorFn, void* list, const char* defaultCfg, const char* overrideCfg));
RE_FUNC(0x0050B840, s32, __cdecl, LecShare_Startup, (void));
RE_FUNC(0x0050B93D, s32, __cdecl, LecShare_Shutdown, (void));
RE_FUNC(0x0050B79C, s32, __cdecl, LecShare_UnregisterAll, (void));
RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char* fmt, ...));
RE_FUNC(0x005509C2, char*, __cdecl, Insane_PopError, (s32 all));
RE_FUNC(0x0051E765, s32, __cdecl, Bundle_Config, (s32 tag, ...));
RE_FUNC(0x0051E061, s32, __cdecl, Zfilio_Config, (s32 tag, ...));
RE_FUNC(0x00552461, s32, __cdecl, Registry_Config, (s32 tag, ...));
RE_FUNC(0x004E7696, s32, __cdecl, Video_Config, (s32 tag, ...));
RE_FUNC(0x0050DBCE, s32, __cdecl, Script_Config, (s32 tag, ...));
RE_FUNC(0x004DA876, void, __cdecl, InitFettDefaults, (void));
RE_FUNC(0x004EA9F0, void, __cdecl, fett_module_initialize, (s32 argc, char** argv));
#define Insane_ErrorPrintf_addr ((void*)RE_CODE(0x00550950))
#define Fett_PumpInput_addr     ((void*)RE_CODE(0x005036F0))

// 004ea1e6: logs the free gsys memory and the INSANE usage with a running counter.
void __cdecl LecMain_LogMemory(const char* where)
{
    g_LecLogCounter++;
    gsys_LogPrintf("  %d. *** (%s) Free GSYS Memory = %d\n", g_LecLogCounter, where, gsys_GetFreeMemory());
    gsys_LogPrintf("  %d. *** (%s) Total INSANE(%s) Usage = %d\n", g_LecLogCounter, where, "ANSI", g_InsaneMemUsed);
}
RE_HOOK(0x004EA1E6, LecMain_LogMemory);

// 004ea239: byte copy by increasing alignment (1, 2, 4, then 8 byte moves through the FPU), written
// in assembly in the original (all registers preserved). Original quirk: the FPU turns 8 bytes that
// look like a signalling NaN into a quiet one (sets bit 51), so such data is not copied exactly.
void __cdecl LecMain_CopyBytes(void* dstv, void* srcv, s32 n)
{
    u8* dst = dstv;
    u8* src = srcv;
    if (n <= 0)
        return;
    if ((uintptr_t)dst & 1) {
        *dst++ = *src++;
        n--;
    }
    if (n >= 2) {
        if ((uintptr_t)dst & 3) {
            *(u16*)dst = *(u16*)src;
            dst += 2;
            src += 2;
            n -= 2;
        }
        if (n >= 4) {
            if ((uintptr_t)dst & 7) {
                *(u32*)dst = *(u32*)src;
                dst += 4;
                src += 4;
                n -= 4;
            }
            if (n >= 8) {
                u8* end = (u8*)(((uintptr_t)dst + n) & ~(uintptr_t)7);
                n &= 7;
                while (dst != end) {
                    unsigned long long v;
                    memcpy(&v, src, 8);
                    if ((v & 0x7FFFFFFFFFFFFFFFull) > 0x7FF0000000000000ull)
                        v |= 0x0008000000000000ull;
                    memcpy(dst, &v, 8);
                    src += 8;
                    dst += 8;
                }
            }
            if (n >= 4) {
                *(u32*)dst = *(u32*)src;
                dst += 4;
                src += 4;
                n -= 4;
            }
        }
        if (n >= 2) {
            *(u16*)dst = *(u16*)src;
            dst += 2;
            src += 2;
            n -= 2;
        }
    }
    if (n >= 1)
        *dst = *src;
}
RE_HOOK(0x004EA239, LecMain_CopyBytes);

// 004ea2f0: appends the {name, fn} entries (ending with name == 0) to g_LecSleepTable, in a new table
// from the game's malloc; frees the old one. The terminator's fn is left unset.
void __cdecl LecMain_AddSleepEntries(void* entriesv)
{
    LecSleepEntry* entries = entriesv;
    s32 added = 0;
    while (entries[added].name != NULL)
        added++;
    s32 old = 0;
    if (g_LecSleepTable != NULL) {
        while (g_LecSleepTable[old].name != NULL)
            old++;
    }
    LecSleepEntry* table = CRT_malloc((added + old + 1) * sizeof(LecSleepEntry));
    for (s32 i = 0; i < old; i++) {
        table[i].name = g_LecSleepTable[i].name;
        table[i].fn = g_LecSleepTable[i].fn;
    }
    for (s32 i = old; i < added + old; i++) {
        table[i].name = entries[i - old].name;
        table[i].fn = entries[i - old].fn;
    }
    table[old + added].name = NULL;
    if (g_LecSleepTable != NULL)
        CRT_free(g_LecSleepTable);
    g_LecSleepTable = table;
}
RE_HOOK(0x004EA2F0, LecMain_AddSleepEntries);

// Appends "<SERVICE>=rogue " or "=insane " for each of the five services to `defaults`. The last
// one (MEMORY) has no trailing blank.
static void LecMain_BuildDefaults(char* defaults, const char* const names[10])
{
    strcat(defaults, g_LecUseRogueVideo ? names[0] : names[1]);
    strcat(defaults, g_LecUseRogueMouse ? names[2] : names[3]);
    strcat(defaults, g_LecUseRogueKeyboard ? names[4] : names[5]);
    strcat(defaults, g_LecUseRogueJoystick ? names[6] : names[7]);
    strcat(defaults, g_LecUseRogueMemory ? names[8] : names[9]);
}
static const char* const kDefaultNames[10] = {
    "VIDEO=rogue ", "VIDEO=insane ", "MOUSE=rogue ", "MOUSE=insane ", "KEYBOARD=rogue ", "KEYBOARD=insane ",
    "JOYSTICK=rogue ", "JOYSTICK=insane ", "MEMORY=rogue", "MEMORY=insane",
};

// Command line: "/l<path>" adds a bundle, "/v<hex>" sets the video configuration word (default 0x111).
static void LecMain_Configure(s32 argc, char** argv)
{
    s32 videoCfg = 0x111;
    for (s32 i = 1; i < argc; i++) {
        if (argv[i][0] == '/') {
            switch (argv[i][1]) {
            case 'l':
                Bundle_Config(3, argv[i] + 2, 0);
                break;
            case 'v':
                CRT_sscanf(argv[i] + 2, "%x", &videoCfg);
                break;
            }
        }
    }
    Zfilio_Config(1, ".znm", 0);
    Registry_Config(2, "software", 3, "LucasArts Entertainment Company LLC", 1, "Rogue Squadron", 4, "v1.0", 0);
    Video_Config(1, videoCfg, 0);
    Bundle_Config(2, "\\scoundrel\\data\\fett\\", 4, Fett_PumpInput_addr, 0);
    LecMain_AddSleepEntries(g_LecScriptConstants);
    Script_Config(1, 0xc8, 2, 0x23, 3, g_LecScriptFunctions, 4, g_LecSleepTable, 0);
}

static void LecMain_DrainErrors(void)
{
    char* msg;
    while ((msg = Insane_PopError(0)) != NULL)
        CRT_printf("%s\n", msg);
}

// 004ea42c: INSANE start-up and application run. (The shell calls it once, with argc 1.)
void __cdecl LecMain(s32 argc, char** argv)
{
    LecMain_LogMemory("main");
    LecMain_BuildDefaults(g_LecDefaults, kDefaultNames);
    LecMain_LogMemory("main, before LecShare_Initialize");
    g_LecShare_LecHost = LecShare_Initialize(Insane_ErrorPrintf_addr, g_LecRegisterList, "READANIM=insane_auto", g_LecDefaults);
    if (g_LecShare_LecHost != NULL) {
        LecMain_Configure(argc, argv);
        LecMain_LogMemory("main, before LECSHARE_BatchSubscribe");
        if (g_LecShare_LecHost->BatchSubscribe(g_LecSubscribeList, NULL) == 0) {
            LecMain_LogMemory("main, after LECSHARE_BatchSubscribe");
            if (LecShare_Startup() == 0) {
                ((void(__cdecl*)(s32, char**))g_gameSvc[8])(argc, argv);   // runs the whole front end and game
                LecShare_Shutdown();
            }
            g_LecShare_LecHost->BatchUnsubscribe(g_LecSubscribeList);
        } else {
            Insane_ErrorPrintf("Application Subscription failed");
        }
        LecShare_UnregisterAll();
    }
    LecMain_DrainErrors();
}
RE_HOOK(0x004EA42C, LecMain);

// 004ea707: undoes LecMain's subscription.
void __cdecl fett_lecshare_cleanup(void)
{
    LecShare_Shutdown();
    g_LecShare_LecHost->BatchUnsubscribe(g_LecSubscribeList);
    LecShare_UnregisterAll();
}
RE_HOOK(0x004EA707, fett_lecshare_cleanup);

// 004ea726: same start-up with a second defaults buffer, used when the shell is restarted after a mission.
// runFett != 0 runs the Fett application like LecMain does; 0 only re-initialises the front end
// (InitFettDefaults, fett_module_initialize) and returns with LecShare still running.
void __cdecl LecMain_Restart(s32 argc, char** argv, s32 runFett)
{
    LecMain_BuildDefaults(g_LecDefaults2, kDefaultNames);
    g_LecShare_LecHost = LecShare_Initialize(Insane_ErrorPrintf_addr, g_LecRegisterList, "READANIM=insane_auto", g_LecDefaults2);
    if (g_LecShare_LecHost != NULL) {
        LecMain_Configure(argc, argv);
        if (g_LecShare_LecHost->BatchSubscribe(g_LecSubscribeList, NULL) == 0) {
            if (LecShare_Startup() == 0) {
                if (runFett == 0) {
                    InitFettDefaults();
                    fett_module_initialize(argc, argv);
                    return;     // leaves LecShare running, no error drain
                }
                ((void(__cdecl*)(s32, char**))g_gameSvc[8])(argc, argv);
                LecShare_Shutdown();
            }
            g_LecShare_LecHost->BatchUnsubscribe(g_LecSubscribeList);
        } else {
            Insane_ErrorPrintf("Application Subscription failed");
        }
        LecShare_UnregisterAll();
    }
    LecMain_DrainErrors();
}
RE_HOOK(0x004EA726, LecMain_Restart);

// ---- tables ----
// Service tables that LecShare fills in; each has its definition where it is used most.
RE_VAR(0x00708658, void* *, g_fettMem);
RE_VAR(0x00708608, void* *, g_fettShell);
RE_VAR(0x00708628, void* *, g_registrySvc);
RE_VAR(0x00708634, void* *, g_mouseSvc);
RE_VAR(0x0070863C, void* *, g_svcDir);
RE_VAR(0x00708644, void* *, g_fettFile);
RE_VAR(0x00708604, void* *, g_dbsSvc);
RE_VAR(0x0070864C, void* *, g_inputSvc_m);
RE_VAR(0x0070861C, void* *, g_videoSvc);
RE_VAR(0x0070860C, void* *, g_bitmapSvc);
RE_VAR(0x0070862C, void* *, g_fettTextSvc);
RE_VAR(0x00708640, void* *, g_fettGui);
RE_VAR(0x00708624, void* *, g_readSvc);
RE_VAR(0x00708650, void* *, g_editorBitmapSvc);
RE_VAR(0x00708660, void* *, g_fileDb);
RE_VAR(0x00708664, void* *, g_animSvc);
RE_VAR(0x00708620, void* *, g_frameSvc);
RE_VAR(0x00708610, void* *, g_animSvc_d);
RE_VAR(0x00708630, void* *, g_pictSvc);
RE_VAR(0x0070865C, void* *, g_fettScript);
RE_VAR(0x00708618, void* *, g_fettDebugSvc);
RE_VAR(0x00708654, void* *, g_joystickSvc);   // subscribed, not used
RE_VAR_DEF(0x00708654, 0x4, void* *, g_joystickSvc);
RE_VAR(0x00708648, void* *, g_svcLanguage);

RE_VAR_DATA(0x0060D320, 0x12c, LecSubscription[25], g_LecSubscribeList,
            {
                {(void**)&g_fettMem, "MEMORY.app", 0},
                {(void**)&g_fettShell, "TIMER.app", 0},
                {(void**)&g_registrySvc, "REGISTRY.app", 0},
                {(void**)&g_mouseSvc, "MOUSE.app", 0},
                {(void**)&g_svcDir, "FILIO.app", "FILIO=insane_stdio"},
                {(void**)&g_fettFile, "FILE.app", 0},
                {(void**)&g_dbsSvc, "DIRECTORY.app", 0},
                {(void**)&g_inputSvc_m, "KEYBOARD.app", 0},
                {(void**)&g_videoSvc, "VIDEO.app", 0},
                {(void**)&g_bitmapSvc, "BITMAP.app", 0},
                {(void**)&g_fettTextSvc, "TEXT.app", 0},
                {(void**)&g_fettGui, "GUI.app", 0},
                {(void**)&g_readSvc, "READANIM.app", 0},
                {(void**)&g_editorBitmapSvc, "WRITEANIM.app", 0},
                {(void**)&g_fileDb, "RESOURCE.app", 0},
                {(void**)&g_animSvc, "ANIMRES.app", "ANIMRES=insane_page"},
                {(void**)&g_frameSvc, "IMAGEBANK.app", 0},
                {(void**)&g_animSvc_d, "ANIMPLAY.app", 0},
                {(void**)&g_pictSvc, "SYMTABLE.app", 0},
                {(void**)&g_fettScript, "SCRIPT.app", 0},
                {(void**)&g_fettDebugSvc, "VIRTHERC.app", 0},
                {(void**)&g_joystickSvc, "JOYSTICK.app", 0},
                {(void**)&g_gameSvc, "GAME.app", 0},
                {(void**)&g_svcLanguage, "POLYGLOT.app", 0},
                {0, 0, 0},
            });

RE_FUNC(0x005501C0, s32, __cdecl, Memory_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0050D1D0, s32, __cdecl, Bitmap_Register, (LecShareHost* host, void* param));
RE_FUNC(0x005528D0, s32, __cdecl, Timer_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00552420, s32, __cdecl, Registry_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004E7640, s32, __cdecl, Video_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004EA020, s32, __cdecl, MemMod_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004E93B0, s32, __cdecl, MouseMod_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004E8920, s32, __cdecl, KbdMod_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004E8350, s32, __cdecl, JoyMod_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00520B50, s32, __cdecl, Directory_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00520A20, s32, __cdecl, Stdio_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0051FBE0, s32, __cdecl, Cache_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0051E6D8, s32, __cdecl, Bundle_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0051E020, s32, __cdecl, Zfilio_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0051D5F0, s32, __cdecl, Streamer_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0051D2A0, s32, __cdecl, StdFile_Register, (LecShareHost* host, void* param));
RE_FUNC(0x005532F0, s32, __cdecl, Text_Register, (LecShareHost* host, void* param));
RE_FUNC(0x005515D0, s32, __cdecl, ImageBank_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0053C9A0, s32, __cdecl, ImgAuto_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0053BB00, s32, __cdecl, ImgIlbm_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0053A570, s32, __cdecl, ImgFlic_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00539D80, s32, __cdecl, ImgPcx_Register, (LecShareHost* host, void* param));
RE_FUNC(0x005392F0, s32, __cdecl, ImgGif_Register, (LecShareHost* host, void* param));
RE_FUNC(0x005381F0, s32, __cdecl, ImgBm_Register, (LecShareHost* host, void* param));
RE_FUNC(0x005374B0, s32, __cdecl, ImgTga_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00536D90, s32, __cdecl, ImgJpeg_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00536830, s32, __cdecl, ImgWriteAuto_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00536070, s32, __cdecl, ImgWriteTga_Register, (LecShareHost* host, void* param));
RE_FUNC(0x005513A0, s32, __cdecl, Resource_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0050AB10, s32, __cdecl, PageRes_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00556710, s32, __cdecl, Gui_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00509C60, s32, __cdecl, AnimPlay_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00508D40, s32, __cdecl, AnimFrame_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0052C5A0, s32, __cdecl, Bl16_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00511800, s32, __cdecl, Symtab_Register, (LecShareHost* host, void* param));
RE_FUNC(0x0050DB50, s32, __cdecl, Script_Register, (LecShareHost* host, void* param));
RE_FUNC(0x005B87D0, s32, __cdecl, VirtHerc_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004DC980, s32, __cdecl, GameMod_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00550D40, s32, __cdecl, Polyglot_Register, (LecShareHost* host, void* param));
RE_FUNC(0x00502EE0, s32, __cdecl, FettDirty_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004FF1F0, s32, __cdecl, FettGraphic_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004FC5E0, s32, __cdecl, FettText_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004FBFD0, s32, __cdecl, FettField_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004FAE40, s32, __cdecl, FettArrow_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004F9BB0, s32, __cdecl, FettRadio_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004F5BB0, s32, __cdecl, FettMapNode_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004F3AC0, s32, __cdecl, FettScroll_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004F2C20, s32, __cdecl, FettAnim_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004EC790, s32, __cdecl, FettObject_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004F26B0, s32, __cdecl, FettDebug_Register, (LecShareHost* host, void* param));
RE_FUNC(0x004F1370, s32, __cdecl, FettLink_Register, (LecShareHost* host, void* param));

RE_VAR_DATA(0x0060D450, 0x1a0, LecRegisterEntry[52], g_LecRegisterList,
            {
                {Memory_Register, 0},
                {Bitmap_Register, 0},
                {Timer_Register, 0},
                {Registry_Register, 0},
                {Video_Register, 0},
                {MemMod_Register, 0},
                {MouseMod_Register, 0},
                {KbdMod_Register, 0},
                {JoyMod_Register, 0},
                {Directory_Register, "FILIO=insane_bundle"},
                {Stdio_Register, 0},
                {Cache_Register, "FILIO=insane_bundle"},
                {Bundle_Register, "FILIO=insane_stdio"},
                {Zfilio_Register, "FILIO=insane_bundle"},
                {Streamer_Register, "FILIO=insane_zfilio"},
                {StdFile_Register, "FILIO=insane_cache"},
                {Text_Register, "ANIMRES=swe_link_text"},
                {ImageBank_Register, 0},
                {ImgAuto_Register, 0},
                {ImgIlbm_Register, 0},
                {ImgFlic_Register, 0},
                {ImgPcx_Register, 0},
                {ImgGif_Register, 0},
                {ImgBm_Register, 0},
                {ImgTga_Register, 0},
                {ImgJpeg_Register, 0},
                {ImgWriteAuto_Register, 0},
                {ImgWriteTga_Register, 0},
                {Resource_Register, 0},
                {PageRes_Register, 0},
                {Gui_Register, 0},
                {AnimPlay_Register, 0},
                {AnimFrame_Register, 0},
                {Bl16_Register, 0},
                {Symtab_Register, 0},
                {Script_Register, 0},
                {VirtHerc_Register, 0},
                {GameMod_Register, 0},
                {Polyglot_Register, 0},
                {FettDirty_Register, 0},
                {FettGraphic_Register, 0},
                {FettText_Register, 0},
                {FettField_Register, 0},
                {FettArrow_Register, 0},
                {FettRadio_Register, 0},
                {FettMapNode_Register, 0},
                {FettScroll_Register, 0},
                {FettAnim_Register, 0},
                {FettObject_Register, 0},
                {FettDebug_Register, 0},
                {FettLink_Register, 0},
                {0, 0},
            });

// Constants of the scripts.
RE_VAR_DATA(0x0060C0B8, 0x2c8, ClamiConstant[89], g_LecScriptConstants,
            {
                {"TRUE", 1},
                {"FALSE", 0},
                {"COL_white", -1},
                {"COL_yellow", (s32)0xff008080},
                {"COL_magenta", (s32)0xff800080},
                {"COL_red", (s32)0xff000080},
                {"COL_cyan", (s32)0xff808000},
                {"COL_green", (s32)0xff008000},
                {"COL_blue", (s32)0xff800000},
                {"COL_black", (s32)0xff000000},
                {"SEEK_SET", 0},
                {"SEEK_CUR", 1},
                {"SEEK_END", 2},
                {"VIEWGOTO_FLAG_norestart", 1},
                {"VIEWGOTO_FLAG_nohistory", 2},
                {"OBJECT_SETVAL_value", 0x100},
                {"OBJECT_SETVAL_bounds", 0x101},
                {"OBJECT_SETVAL_enable", 0x102},
                {"OBJECT_SETVAL_bord_color", 0x103},
                {"OBJECT_SETVAL_fore_color", 0x104},
                {"OBJECT_SETVAL_back_color", 0x105},
                {"OBJECT_SETVAL_bord_thickness", 0x106},
                {"OBJECT_SETVAL_bord_spacing", 0x107},
                {"OBJECT_SETVAL_polypoint", 0x109},
                {"OBJECT_SETVAL_select", 0x10a},
                {"OBJECT_SETVAL_slide", 0x10c},
                {"OBJECT_GETVAL_value", 0x100},
                {"OBJECT_GETVAL_bounds", 0x101},
                {"OBJECT_GETVAL_enable", 0x102},
                {"OBJECT_GETVAL_bord_color", 0x103},
                {"OBJECT_GETVAL_fore_color", 0x104},
                {"OBJECT_GETVAL_back_color", 0x105},
                {"OBJECT_GETVAL_bord_thickness", 0x106},
                {"OBJECT_GETVAL_bord_spacing", 0x107},
                {"OBJECT_GETVAL_polypoint", 0x109},
                {"OBJECT_GETVAL_select", 0x10a},
                {"OBJECT_GETVAL_name", 0x10b},
                {"TEXT_SETVAL_source_database", 1},
                {"TEXT_SETVAL_source_text", 2},
                {"TEXT_SETVAL_final_opacity", 3},
                {"TEXT_SETVAL_clear", 4},
                {"TEXT_SETVAL_alignment", 5},
                {"TEXT_SETVAL_font", 6},
                {"TEXT_GETVAL_source_database", 1},
                {"TEXT_GETVAL_source_text", 2},
                {"TEXT_GETVAL_target_text", 7},
                {"TEXT_GETVAL_final_opacity", 3},
                {"TEXT_GETVAL_text_bottom", 4},
                {"TEXT_GETVAL_alignment", 5},
                {"TEXT_GETVAL_font", 6},
                {"FIELD_GETVAL_text", 1},
                {"FIELD_SETVAL_text", 1},
                {"GRAPHIC_SETVAL_source_image", 1},
                {"GRAPHIC_SETVAL_bricon", 2},
                {"GRAPHIC_SETVAL_render_frame", 3},
                {"GRAPHIC_SETVAL_clear", 4},
                {"GRAPHIC_SETVAL_final_opacity", 5},
                {"GRAPHIC_SETVAL_clone", 7},
                {"GRAPHIC_SETVAL_rotate_flip", 6},
                {"GRAPHIC_SETVAL_source_cr", 8},
                {"GRAPHIC_GETVAL_source_image", 1},
                {"GRAPHIC_GETVAL_bricon", 2},
                {"GRAPHIC_GETVAL_render_frame", 3},
                {"GRAPHIC_GETVAL_final_opacity", 5},
                {"GRAPHIC_GETVAL_rotate_flip", 6},
                {"GRAPHIC_GETVAL_source_cr", 8},
                {"SCROLL_SETVAL_source_database", 1},
                {"SCROLL_GETVAL_source_database", 1},
                {"SCROLL_SETVAL_scroll_y", 4},
                {"SCROLL_GETVAL_scroll_y", 4},
                {"SCROLL_SETVAL_clear", 2},
                {"ANIM_SETVAL_source_anim", 1},
                {"ANIM_SETVAL_framerate", 3},
                {"ANIM_GETVAL_stream_status", 2},
                {"KEY_ctrl", 0x168},
                {"KEY_up", 0x148},
                {"KEY_down", 0x150},
                {"KEY_left", 0x14b},
                {"KEY_right", 0x14d},
                {"KEY_pgup", 0x149},
                {"KEY_pgdn", 0x151},
                {"NULL", 0},
                {"JOY_up", 1},
                {"JOY_down", 4},
                {"JOY_left", 8},
                {"JOY_right", 2},
                {"JOY_but1", 0x10},
                {"JOY_but2", 0x20},
                {0, 0},
            });

// Functions of the scripts: name, function, number of arguments (negative: at least), CLAMI_FN_ flags, which
// arguments are addresses (bit 0 = the first).
RE_FUNC(0x005037A0, void, __cdecl, FettApi_Sleep, (void));
RE_FUNC(0x00503888, void, __cdecl, FettApi_Priority, (void));
RE_FUNC(0x00550A30, void, __cdecl, Insane_Random, (void));
RE_FUNC(0x005037B1, void, __cdecl, FettApi_Delay, (void));
RE_FUNC(0x0050386A, void, __cdecl, FettApi_GetTicks, (void));
RE_FUNC(0x004EBDB6, void, __cdecl, FettApi_Exit, (void));
RE_FUNC(0x004EBEBC, void, __cdecl, FettApi_ViewForward, (void));
RE_FUNC(0x004EBF4B, void, __cdecl, FettApi_ViewBackward, (void));
RE_FUNC(0x004EBFF5, void, __cdecl, FettApi_ViewGetPrev, (void));
RE_FUNC(0x004EC082, void, __cdecl, FettApi_ViewGetNext, (void));
RE_FUNC(0x004EBE97, void, __cdecl, FettApi_ViewGoto, (void));
RE_FUNC(0x005070CC, void, __cdecl, wor_CursorLoad, (void));
RE_FUNC(0x00507136, void, __cdecl, wor_CursorFree, (void));
RE_FUNC(0x005072BD, void, __cdecl, wor_FontLoad, (void));
RE_FUNC(0x00507372, void, __cdecl, wor_FontFree, (void));
RE_FUNC(0x0050376F, void, __cdecl, wor_SetDiskMessage, (void));
RE_FUNC(0x004EC13D, void, __cdecl, wor_GetStartupDisk, (void));
RE_FUNC(0x004EC147, void, __cdecl, wor_GetCurrentDisk, (void));
RE_FUNC(0x005059BB, void, __cdecl, prc_SortDatabase, (void));
RE_FUNC(0x00505C7E, void, __cdecl, prc_FilterDatabase, (void));
RE_FUNC(0x0059E470, int, __cdecl, CRT_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059EC10, char*, __cdecl, CRT_strcpy, (char* dst, const char* src));
RE_FUNC(0x0059EC20, char*, __cdecl, CRT_strcat, (char* dst, const char* src));
RE_FUNC(0x0059ED00, u32, __cdecl, CRT_strlen, (const char* s));
RE_FUNC(0x0059E410, void*, __cdecl, CRT_memset, (void* p, int c, u32 n));
RE_FUNC(0x00505849, void, __cdecl, FettApi_strcmpi, (void));
RE_FUNC(0x00503E74, void, __cdecl, FettApi_strstri, (void));
RE_FUNC(0x00505307, void, __cdecl, str_SkipTokens, (void));
RE_FUNC(0x00505553, void, __cdecl, str_SkipLines, (void));
RE_FUNC(0x0050538E, void, __cdecl, str_ReadLong, (void));
RE_FUNC(0x005053F4, void, __cdecl, str_ReadHexLong, (void));
RE_FUNC(0x0050545A, void, __cdecl, str_ReadToken, (void));
RE_FUNC(0x005054DB, void, __cdecl, str_ReadLine, (void));
RE_FUNC(0x00503A99, void, __cdecl, reg_RegistryWriteValue, (void));
RE_FUNC(0x00503AB2, void, __cdecl, reg_RegistryReadValue, (void));
RE_FUNC(0x00503AC7, void, __cdecl, reg_RegistryWriteData, (void));
RE_FUNC(0x00503AE3, void, __cdecl, reg_RegistryReadData, (void));
RE_FUNC(0x00503AFF, void, __cdecl, reg_RegistryWriteString, (void));
RE_FUNC(0x00503A79, void, __cdecl, reg_RegistrySetEntry, (void));
RE_FUNC(0x00504158, void, __cdecl, dbs_DatabaseOpen, (void));
RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose, (void));
RE_FUNC(0x005046E9, void, __cdecl, dbs_RecordTell, (void));
RE_FUNC(0x00504700, void, __cdecl, dbs_RecordSeek, (void));
RE_FUNC(0x00504B3F, void, __cdecl, dbs_RecordCount, (void));
RE_FUNC(0x00504BCC, void, __cdecl, dbs_RecordSize, (void));
RE_FUNC(0x00504C56, void, __cdecl, dbs_RecordGet, (void));
RE_FUNC(0x00504CE6, void, __cdecl, dbs_FieldCount, (void));
RE_FUNC(0x00504D91, void, __cdecl, dbs_FieldGet, (void));
RE_FUNC(0x00504EAF, void, __cdecl, dbs_FieldSize, (void));
RE_FUNC(0x00504FA7, void, __cdecl, dbs_IndexCreate, (void));
RE_FUNC(0x004EC10E, void, __cdecl, ctl_KeyboardRead, (void));
RE_FUNC(0x00503A64, void, __cdecl, ctl_KeyboardQuery, (void));
RE_FUNC(0x004EC118, void, __cdecl, ctl_KeyboardReadScanCode, (void));
RE_FUNC(0x004EC122, void, __cdecl, ctl_KeyboardGetKeyState, (void));
RE_FUNC(0x004E933B, void, __cdecl, KbdMod_GetKeyName, (void));
RE_FUNC(0x004EBC34, void, __cdecl, ctl_MouseSet, (void));
RE_FUNC(0x004EBC4C, void, __cdecl, ctl_MouseGetX, (void));
RE_FUNC(0x004EBC56, void, __cdecl, ctl_MouseGetY, (void));
RE_FUNC(0x004EBC6A, void, __cdecl, ctl_MouseGetB, (void));
RE_FUNC(0x004EBC74, void, __cdecl, ctl_MouseSetXY, (void));
RE_FUNC(0x004EBC90, void, __cdecl, ctl_MouseDeselectOn, (void));
RE_FUNC(0x004EBCA1, void, __cdecl, ctl_MouseDeselectOff, (void));
RE_FUNC(0x004EBCB2, void, __cdecl, ctl_MouseShow, (void));
RE_FUNC(0x004EBCC1, void, __cdecl, ctl_MouseHide, (void));
RE_FUNC(0x004EBCD0, void, __cdecl, ctl_MouseRestore, (void));
RE_FUNC(0x004EBCDF, void, __cdecl, ctl_JoystickGetX, (void));
RE_FUNC(0x004EBCE9, void, __cdecl, ctl_JoystickGetY, (void));
RE_FUNC(0x004EBCF3, void, __cdecl, ctl_JoystickGetZ, (void));
RE_FUNC(0x004EBCFD, void, __cdecl, ctl_JoystickGetXRot, (void));
RE_FUNC(0x004EBD07, void, __cdecl, ctl_JoystickGetYRot, (void));
RE_FUNC(0x004EBD11, void, __cdecl, ctl_JoystickGetZRot, (void));
RE_FUNC(0x004EBD1B, void, __cdecl, ctl_JoystickGetPOV, (void));
RE_FUNC(0x004EBD25, void, __cdecl, ctl_JoystickGetB, (void));
RE_FUNC(0x004EBD2F, void, __cdecl, ctl_JoystickRead, (void));
RE_FUNC(0x00503B18, void, __cdecl, gra_DrawRect, (void));
RE_FUNC(0x00503C86, void, __cdecl, gra_DrawBox, (void));
RE_FUNC(0x00503CD2, void, __cdecl, gra_DrawBoxAlpha, (void));
RE_FUNC(0x00503D22, void, __cdecl, gra_DrawLine, (void));
RE_FUNC(0x00503DE5, void, __cdecl, gra_XYPrintTres, (void));
RE_FUNC(0x00503DED, void, __cdecl, gra_XYPrintf, (void));
RE_FUNC(0x004EBC0B, void, __cdecl, gra_RefreshRect, (void));
RE_FUNC(0x004EB162, void, __cdecl, gra_BlitRawScreen, (void));
RE_FUNC(0x004EF02A, void, __cdecl, obj_ObjectFind, (void));
RE_FUNC(0x004EF0B3, void, __cdecl, obj_ObjectGetCurrent, (void));
RE_FUNC(0x004EF0BD, void, __cdecl, obj_ObjectGetHilite, (void));
RE_FUNC(0x004ED0A1, void, __cdecl, obj_ObjectGetVal, (void));
RE_FUNC(0x004ECD46, void, __cdecl, obj_ObjectSetVal, (void));
RE_FUNC(0x004ECCA3, void, __cdecl, obj_ObjectActivate, (void));
RE_FUNC(0x00503407, void, __cdecl, sou_SoundLoad, (void));
RE_FUNC(0x00503493, void, __cdecl, sou_SoundStart, (void));
RE_FUNC(0x00503469, void, __cdecl, sou_SoundStop, (void));
RE_FUNC(0x0050347E, void, __cdecl, sou_SoundStopAll, (void));
RE_FUNC(0x00503485, void, __cdecl, sou_SoundSetHVol, (void));
RE_FUNC(0x0050348C, void, __cdecl, sou_SoundGetHVol, (void));
RE_FUNC(0x005034E9, void, __cdecl, sou_SoundSetVol, (void));
RE_FUNC(0x00503518, void, __cdecl, sou_SoundGetVol, (void));
RE_FUNC(0x0050389A, void, __cdecl, anm_AnimPlay, (void));
RE_FUNC(0x00503A5D, void, __cdecl, anm_AnimSetRate, (void));
RE_FUNC(0x004EC133, void, __cdecl, FettApi_GetTime, (void));
RE_FUNC(0x00503677, void, __cdecl, FettApi_StartGame, (void));
RE_FUNC(0x00503688, void, __cdecl, FettApi_PauseGame, (void));
RE_FUNC(0x00503610, void, __cdecl, FettApi_GetSavedGames, (void));
RE_FUNC(0x00503625, void, __cdecl, FettApi_SetSavedGame, (void));
RE_FUNC(0x00503641, void, __cdecl, FettApi_GetHighScores, (void));
RE_FUNC(0x00503656, void, __cdecl, FettApi_SetHighScore, (void));
RE_FUNC(0x0050369A, void, __cdecl, FettApi_GetGameData, (void));
RE_FUNC(0x005036BF, void, __cdecl, FettApi_SetGameData, (void));
RE_FUNC(0x004EBC60, void, __cdecl, ctl_MouseGetZ, (void));
RE_FUNC(0x004EC2F6, void, __cdecl, FettApi_WhichController, (void));
RE_FUNC(0x004F1214, void, __cdecl, FettApi_ShowAutoHideObjects, (void));
RE_FUNC(0x004DC5D7, void, __cdecl, Shell_IsQuitPending, (void));
RE_FUNC(0x004DD46B, void, __cdecl, Game_SetExplainEnabled, (void));
RE_FUNC(0x004DD47A, void, __cdecl, Shell_RequestResult9, (void));
RE_FUNC(0x004DD498, void, __cdecl, Shell_RequestResult13, (void));
RE_FUNC(0x004DD4B6, void, __cdecl, Shell_RequestResult12, (void));
RE_FUNC(0x004E82E2, void, __cdecl, video_SetGamma, (void));
RE_FUNC(0x004DBBC5, void, __cdecl, Shell_PlaySoundTest, (void));
RE_FUNC(0x004DBC42, void, __cdecl, Shell_GetVideoModeCount, (void));
RE_FUNC(0x004DBC4C, void, __cdecl, Shell_GetResolution, (void));
RE_FUNC(0x004DBD78, void, __cdecl, Passcode_Add, (void));
RE_FUNC(0x004DBE0F, void, __cdecl, Passcode_Remove, (void));
RE_FUNC(0x00429494, void, __cdecl, Cheat_CountEnabled, (void));
RE_FUNC(0x004DBCFF, void, __cdecl, Passcode_GetText, (void));
RE_FUNC(0x004DBB95, void, __cdecl, Shell_GetVideoDeviceName, (void));
RE_FUNC(0x005035D2, void, __cdecl, sou_SoundLoadAllSounds, (void));

RE_VAR_DATA(0x0060B470, 0xc48, ClamiFunction[131], g_LecScriptFunctions,
            {
                {"Sleep", (void*)FettApi_Sleep, 0, 1, 0},
                {"Priority", (void*)FettApi_Priority, 1, 1, 0},
                {"Random", (void*)Insane_Random, 1, 0, 0},
                {"Delay", (void*)FettApi_Delay, 1, 1, 0},
                {"GetTicks", (void*)FettApi_GetTicks, 0, 0, 0},
                {"Exit", (void*)FettApi_Exit, 1, 0, 0},
                {"ViewForward", (void*)FettApi_ViewForward, 1, 1, 0},
                {"ViewBackward", (void*)FettApi_ViewBackward, 1, 1, 0},
                {"ViewGetPrev", (void*)FettApi_ViewGetPrev, 3, 0, 0x3},
                {"ViewGetNext", (void*)FettApi_ViewGetNext, 3, 0, 0x3},
                {"ViewGoto", (void*)FettApi_ViewGoto, 3, 1, 0x3},
                {"wor_CursorLoad", (void*)wor_CursorLoad, 2, 0, 0x3},
                {"wor_CursorFree", (void*)wor_CursorFree, 0, 0, 0},
                {"wor_FontLoad", (void*)wor_FontLoad, 2, 0, 0x3},
                {"wor_FontFree", (void*)wor_FontFree, 1, 0, 0},
                {"wor_SetDiskMessage", (void*)wor_SetDiskMessage, 1, 0, 0x1},
                {"wor_GetStartupDisk", (void*)wor_GetStartupDisk, 0, 0, 0},
                {"wor_GetCurrentDisk", (void*)wor_GetCurrentDisk, 0, 0, 0},
                {"prc_SortDatabase", (void*)prc_SortDatabase, 5, 0, 0xf},
                {"prc_FilterDatabase", (void*)prc_FilterDatabase, 7, 0, 0x2f},
                {"printf", (void*)Insane_ErrorPrintf, -1, CLAMI_FN_VARIADIC, 0x1, 1},
                {"sprintf", (void*)CRT_sprintf, -2, CLAMI_FN_VARIADIC, 0x3, 2},
                {"sscanf", (void*)CRT_sscanf, -3, CLAMI_FN_VARIADIC, 0xffff},
                {"strcpy", (void*)CRT_strcpy, 2, 0, 0x10003},
                {"strcat", (void*)CRT_strcat, 2, 0, 0x10003},
                {"strlen", (void*)CRT_strlen, 1, 0, 0x1},
                {"strcmpi", (void*)FettApi_strcmpi, 2, 0, 0x3},
                {"strstri", (void*)FettApi_strstri, 2, 0, 0x10003},
                {"memset", (void*)CRT_memset, 3, 0, 0x10001},
                {"str_SkipTokens", (void*)str_SkipTokens, 2, 0, 0x10001},
                {"str_SkipLines", (void*)str_SkipLines, 2, 0, 0x10001},
                {"str_ReadLong", (void*)str_ReadLong, 2, 0, 0x3},
                {"str_ReadHexLong", (void*)str_ReadHexLong, 2, 0, 0x3},
                {"str_ReadToken", (void*)str_ReadToken, 3, 0, 0x10003},
                {"str_ReadLine", (void*)str_ReadLine, 3, 0, 0x10003},
                {"reg_RegistryWriteValue", (void*)reg_RegistryWriteValue, 2, 0, 0x1},
                {"reg_RegistryReadValue", (void*)reg_RegistryReadValue, 1, 0, 0x1},
                {"reg_RegistryWriteData", (void*)reg_RegistryWriteData, 3, 0, 0x3},
                {"reg_RegistryReadData", (void*)reg_RegistryReadData, 3, 0, 0x3},
                {"reg_RegistryWriteString", (void*)reg_RegistryWriteString, 2, 0, 0x3},
                {"reg_RegistryReadString", (void*)reg_RegistryReadData, 3, 0, 0x3},
                {"reg_RegistrySetEntry", (void*)reg_RegistrySetEntry, 4, 0, 0xf},
                {"dbs_DatabaseOpen", (void*)dbs_DatabaseOpen, 2, 0, 0x10003},
                {"dbs_DatabaseClose", (void*)dbs_DatabaseClose, 1, 0, 0x1},
                {"dbs_RecordTell", (void*)dbs_RecordTell, 1, 0, 0x1},
                {"dbs_RecordSeek", (void*)dbs_RecordSeek, 3, 0, 0x1},
                {"dbs_RecordCount", (void*)dbs_RecordCount, 1, 0, 0x1},
                {"dbs_RecordSize", (void*)dbs_RecordSize, 1, 0, 0x1},
                {"dbs_RecordGet", (void*)dbs_RecordGet, 3, 0, 0x3},
                {"dbs_FieldCount", (void*)dbs_FieldCount, 1, 0, 0x1},
                {"dbs_FieldGet", (void*)dbs_FieldGet, 4, 0, 0x3},
                {"dbs_FieldSize", (void*)dbs_FieldSize, 2, 0, 0x1},
                {"dbs_IndexCreate", (void*)dbs_IndexCreate, 2, 0, 0x3},
                {"ctl_KeyboardRead", (void*)ctl_KeyboardRead, 0, 0, 0},
                {"ctl_KeyboardQuery", (void*)ctl_KeyboardQuery, 1, 0, 0},
                {"ctl_KeyboardReadScanCode", (void*)ctl_KeyboardReadScanCode, 0, 0, 0},
                {"ctl_KeyboardGetKeyState", (void*)ctl_KeyboardGetKeyState, 1, 0, 0},
                {"ctl_KeyboardScanToString", (void*)KbdMod_GetKeyName, 2, 0, 0x2},
                {"ctl_MouseSet", (void*)ctl_MouseSet, 1, 0, 0},
                {"ctl_MouseGetX", (void*)ctl_MouseGetX, 0, 0, 0},
                {"ctl_MouseGetY", (void*)ctl_MouseGetY, 0, 0, 0},
                {"ctl_MouseGetB", (void*)ctl_MouseGetB, 0, 0, 0},
                {"ctl_MouseSetXY", (void*)ctl_MouseSetXY, 2, 0, 0},
                {"ctl_MouseDeselectOn", (void*)ctl_MouseDeselectOn, 0, 0, 0},
                {"ctl_MouseDeselectOff", (void*)ctl_MouseDeselectOff, 0, 0, 0},
                {"ctl_MouseShow", (void*)ctl_MouseShow, 0, 0, 0},
                {"ctl_MouseHide", (void*)ctl_MouseHide, 0, 0, 0},
                {"ctl_MouseRestore", (void*)ctl_MouseRestore, 0, 0, 0},
                {"ctl_JoystickGetX", (void*)ctl_JoystickGetX, 0, 0, 0},
                {"ctl_JoystickGetY", (void*)ctl_JoystickGetY, 0, 0, 0},
                {"ctl_JoystickGetZ", (void*)ctl_JoystickGetZ, 0, 0, 0},
                {"ctl_JoystickGetXRot", (void*)ctl_JoystickGetXRot, 0, 0, 0},
                {"ctl_JoystickGetYRot", (void*)ctl_JoystickGetYRot, 0, 0, 0},
                {"ctl_JoystickGetZRot", (void*)ctl_JoystickGetZRot, 0, 0, 0},
                {"ctl_JoystickGetPOV", (void*)ctl_JoystickGetPOV, 0, 0, 0},
                {"ctl_JoystickGetB", (void*)ctl_JoystickGetB, 0, 0, 0},
                {"ctl_JoystickRead", (void*)ctl_JoystickRead, 0, 0, 0},
                {"gra_DrawRect", (void*)gra_DrawRect, 5, 1, 0},
                {"gra_DrawRectAlpha", (void*)gra_DrawRect, 6, 1, 0},
                {"gra_DrawBox", (void*)gra_DrawBox, 5, 1, 0},
                {"gra_DrawBoxAlpha", (void*)gra_DrawBoxAlpha, 6, 1, 0},
                {"gra_DrawLine", (void*)gra_DrawLine, 5, 1, 0},
                {"gra_XYPrintTres", (void*)gra_XYPrintTres, 6, 1, 0},
                {"gra_XYPrintf", (void*)gra_XYPrintf, -6, 1, 0x20, 6},
                {"gra_RefreshRect", (void*)gra_RefreshRect, 4, 0, 0},
                {"gra_BlitRawScreen", (void*)gra_BlitRawScreen, 0, 0, 0},
                {"obj_ObjectFind", (void*)obj_ObjectFind, 1, 0, 0x10001},
                {"obj_ObjectGetCurrent", (void*)obj_ObjectGetCurrent, 0, 0, 0x10000},
                {"obj_ObjectGetHilite", (void*)obj_ObjectGetHilite, 0, 0, 0x10000},
                {"obj_ObjectGetVal", (void*)obj_ObjectGetVal, 6, 0, 0x1},
                {"obj_ObjectSetVal", (void*)obj_ObjectSetVal, 6, 0, 0x1},
                {"obj_ObjectActivate", (void*)obj_ObjectActivate, 6, 0, 0x1},
                {"sou_SoundLoad", (void*)sou_SoundLoad, 2, 0, 0},
                {"sou_SoundStart", (void*)sou_SoundStart, 4, 0, 0},
                {"sou_SoundStop", (void*)sou_SoundStop, 1, 0, 0},
                {"sou_SoundStopAll", (void*)sou_SoundStopAll, 0, 0, 0},
                {"sou_SoundSetHVol", (void*)sou_SoundSetHVol, 1, 0, 0},
                {"sou_SoundGetHVol", (void*)sou_SoundGetHVol, 0, 0, 0},
                {"sou_SoundSetVol", (void*)sou_SoundSetVol, 2, 0, 0},
                {"sou_SoundGetVol", (void*)sou_SoundGetVol, 1, 0, 0},
                {"anm_AnimPlay", (void*)anm_AnimPlay, 8, 0, 0x3},
                {"anm_AnimSetRate", (void*)anm_AnimSetRate, 1, 0, 0},
                {"GetTime", (void*)FettApi_GetTime, 0, 0, 0},
                {"StartGame", (void*)FettApi_StartGame, 1, 0, 0},
                {"PauseGame", (void*)FettApi_PauseGame, 1, 0, 0},
                {"GetSavedGames", (void*)FettApi_GetSavedGames, 1, 0, 0},
                {"SetSavedGame", (void*)FettApi_SetSavedGame, 3, 0, 0},
                {"GetHighScores", (void*)FettApi_GetHighScores, 1, 0, 0},
                {"SetHighScore", (void*)FettApi_SetHighScore, 4, 4, 0},
                {"GetGameData", (void*)FettApi_GetGameData, 5, 0, 0x10},
                {"SetGameData", (void*)FettApi_SetGameData, 5, 0, 0},
                {"ctl_MouseGetZ", (void*)ctl_MouseGetZ, 0, 0, 0},
                {"WhichController", (void*)FettApi_WhichController, 0, 0, 0},
                {"ShowAutoHideObjects", (void*)FettApi_ShowAutoHideObjects, 1, 0, 0},
                {"IsGameInProgress", (void*)Shell_IsQuitPending, 0, 0, 0},
                {"log_printf", (void*)gsys_LogPrintf, -1, CLAMI_FN_VARIADIC, 0x1, 1},
                {"EnableExplanationLine", (void*)Game_SetExplainEnabled, 1, 0, 0},
                {"GotoCredits", (void*)Shell_RequestResult9, 0, 0, 0},
                {"GotoBiographies", (void*)Shell_RequestResult13, 0, 0, 0},
                {"GotoHighScores", (void*)Shell_RequestResult12, 1, 0, 0},
                {"SetGamma", (void*)video_SetGamma, 1, 0, 0},
                {"TestVolume", (void*)Shell_PlaySoundTest, 3, 0, 0},
                {"GetNumResModes", (void*)Shell_GetVideoModeCount, 0, 0, 0},
                {"GetResModeInfo", (void*)Shell_GetResolution, 3, 0, 0x6},
                {"AddCheat", (void*)Passcode_Add, 1, 0, 0x1},
                {"RemoveCheat", (void*)Passcode_Remove, 1, 0, 0x1},
                {"GetNumCheats", (void*)Cheat_CountEnabled, 0, 0, 0},
                {"GetCheatName", (void*)Passcode_GetText, 2, 0, 0x2},
                {"GetVDEVICE", (void*)Shell_GetVideoDeviceName, 0, 0, 0x10000},
                {"sou_SoundLoadAllSounds", (void*)sou_SoundLoadAllSounds, 0, 0, 0},
                {0, 0, 0, 0, 0},
            });
