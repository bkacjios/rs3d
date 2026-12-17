// src/pc/lec_main.c: LecMain, the INSANE engine start-up of the PC shell. It builds the
// service defaults string ("VIDEO=rogue MOUSE=rogue ..."), initialises LecShare, configures the
// INSANE services (bundles, file system, registry, video, script) and runs the application between
// LecShare_Startup and LecShare_Shutdown. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include <string.h>
#include "gsys/base.h"

#define g_LecShare           RE_GLOBAL(0x00708614, LecHost*)
#define g_LecSleepTable      RE_GLOBAL(0x00658844, LecSleepEntry*)   // {name, fn} pairs, name == 0 ends
#define g_LecDefaults        RE_ARRAY(0x00658848, char)             // 256 bytes, LecMain
#define g_LecDefaults2       RE_ARRAY(0x00658948, char)             // 256 bytes, LecMain_Restart
#define g_LecLogCounter      RE_GLOBAL(0x00658828, s32)
#define g_InsaneMemUsed      RE_GLOBAL(0x00658824, s32)
#define g_LecUseRogueVideo    RE_GLOBAL(0x00658830, s32)
#define g_LecUseRogueMemory   RE_GLOBAL(0x00658834, s32)
#define g_LecUseRogueMouse    RE_GLOBAL(0x00658838, s32)
#define g_LecUseRogueKeyboard RE_GLOBAL(0x0065883C, s32)
#define g_LecUseRogueJoystick RE_GLOBAL(0x00658840, s32)
#define g_FettDb             RE_GLOBAL(0x00708638, void**)           // Fett interface table; [8] = run

// LecShareHost, only the two entries used here.
typedef struct LecHost {
    void* fn[4];
    s32 (__cdecl* BatchSubscribe)(void* list, const char* cfg);   // +0x10
    s32 (__cdecl* BatchUnsubscribe)(void* list);                  // +0x14
} LecHost;

typedef struct LecSleepEntry {
    const char* name;
    void*       fn;
} LecSleepEntry;

#define LEC_REGISTER_LIST   ((void*)RE_ADDR(0x0060D450))   // LecRegisterEntry[], passed to LecShare_Initialize
#define LEC_SUBSCRIBE_LIST  ((void*)RE_ADDR(0x0060D320))   // LecSubscription[] of the application
#define LEC_SHELL_SLEEP     ((void*)RE_ADDR(0x0060C0B8))   // Sleep entries of the game
#define LEC_SCRIPT_TABLE    ((void*)RE_ADDR(0x0060B470))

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
RE_FUNC(0x004DA876, void, __cdecl, Shell_InitFettDefaults, (void));
RE_FUNC(0x004EA9F0, void, __cdecl, Fett_Initialize, (s32 argc, char** argv));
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
    LecSleepEntry* table = CRT_malloc((added + old) * 8 + 8);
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
    LecMain_AddSleepEntries(LEC_SHELL_SLEEP);
    Script_Config(1, 0xc8, 2, 0x23, 3, LEC_SCRIPT_TABLE, 4, g_LecSleepTable, 0);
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
    g_LecShare = LecShare_Initialize(Insane_ErrorPrintf_addr, LEC_REGISTER_LIST, "READANIM=insane_auto", g_LecDefaults);
    if (g_LecShare != NULL) {
        LecMain_Configure(argc, argv);
        LecMain_LogMemory("main, before LECSHARE_BatchSubscribe");
        if (g_LecShare->BatchSubscribe(LEC_SUBSCRIBE_LIST, NULL) == 0) {
            LecMain_LogMemory("main, after LECSHARE_BatchSubscribe");
            if (LecShare_Startup() == 0) {
                ((void(__cdecl*)(s32, char**))g_FettDb[8])(argc, argv);   // runs the whole front end and game
                LecShare_Shutdown();
            }
            g_LecShare->BatchUnsubscribe(LEC_SUBSCRIBE_LIST);
        } else {
            Insane_ErrorPrintf("Application Subscription failed");
        }
        LecShare_UnregisterAll();
    }
    LecMain_DrainErrors();
}
RE_HOOK(0x004EA42C, LecMain);

// 004ea707: undoes LecMain's subscription.
void __cdecl LecMain_Shutdown(void)
{
    LecShare_Shutdown();
    g_LecShare->BatchUnsubscribe(LEC_SUBSCRIBE_LIST);
    LecShare_UnregisterAll();
}
RE_HOOK(0x004EA707, LecMain_Shutdown);

// 004ea726: same start-up with a second defaults buffer, used when the shell is restarted after a mission.
// runFett != 0 runs the Fett application like LecMain does; 0 only re-initialises the front end
// (Shell_InitFettDefaults, Fett_Initialize) and returns with LecShare still running.
void __cdecl LecMain_Restart(s32 argc, char** argv, s32 runFett)
{
    LecMain_BuildDefaults(g_LecDefaults2, kDefaultNames);
    g_LecShare = LecShare_Initialize(Insane_ErrorPrintf_addr, LEC_REGISTER_LIST, "READANIM=insane_auto", g_LecDefaults2);
    if (g_LecShare != NULL) {
        LecMain_Configure(argc, argv);
        if (g_LecShare->BatchSubscribe(LEC_SUBSCRIBE_LIST, NULL) == 0) {
            if (LecShare_Startup() == 0) {
                if (runFett == 0) {
                    Shell_InitFettDefaults();
                    Fett_Initialize(argc, argv);
                    return;     // leaves LecShare running, no error drain
                }
                ((void(__cdecl*)(s32, char**))g_FettDb[8])(argc, argv);
                LecShare_Shutdown();
            }
            g_LecShare->BatchUnsubscribe(LEC_SUBSCRIBE_LIST);
        } else {
            Insane_ErrorPrintf("Application Subscription failed");
        }
        LecShare_UnregisterAll();
    }
    LecMain_DrainErrors();
}
RE_HOOK(0x004EA726, LecMain_Restart);
