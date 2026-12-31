// RE_3DS: what the game needs from the console besides linux/: memory, the HOME menu, messages, the on-screen keyboard.
#include <3ds.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "n3ds/n3ds.h"
#include "n3ds/n3ds_sys.h"

#define FOLDER "sdmc:/3ds/rogue_squadron"

static void OnSystem(APT_HookType what, void* unused);

u32 __stacksize__ = 0x40000;               // of the first thread
u32 __ctru_linear_heap_size = 40 << 20;    // what the GPU reads: textures, vertices, command lists

void n3ds_Message(const char* text)
{
    errorConf conf;
    errorInit(&conf, ERROR_TEXT_WORD_WRAP, CFG_LANGUAGE_EN);
    errorText(&conf, text);
    errorDisp(&conf);
}

int n3ds_SetUp(void)
{
    static aptHookCookie hook;
    n3ds_CatchCrashes();
    aptHook(&hook, OnSystem, NULL);
    osSetSpeedupEnable(true);              // a New 3DS: 804 MHz and the second-level cache
    mkdir("sdmc:/3ds", 0777);
    mkdir(FOLDER, 0777);
    if (chdir(FOLDER) != 0) {
        n3ds_Message("The folder 3ds/rogue_squadron on the SD card cannot be opened.");
        return 0;
    }
    unlink("stderr.old.log");
    rename("stderr.log", "stderr.old.log");
    freopen("stderr.log", "w", stderr);
    setvbuf(stderr, NULL, _IONBF, 0);
    mkdir("PlayerProfiles", 0777);         // the high scores are written before any pilot
#ifndef RE_NO_ORIGINAL                      // else re_FindGame tells
    if (access("BUNDLE.000", R_OK) != 0) {
        n3ds_Message("The game's files are missing. Copy BUNDLE.000 to BUNDLE.003 and the folder DATA of your Rogue Squadron 3D "
                     "to the folder 3ds/rogue_squadron on the SD card.");
        return 0;
    }
#endif
    bool isNew = false;
    APT_CheckNew3DS(&isNew);
    fprintf(stderr, "%s 3DS, application memory %lu KB, heap %lu KB, linear %lu KB\n", isNew ? "New" : "old",
            (unsigned long)osGetMemRegionSize(MEMREGION_APPLICATION) / 1024, (unsigned long)envGetHeapSize() / 1024,
            (unsigned long)envGetLinearHeapSize() / 1024);
    return 1;
}

static volatile int s_exiting;

static void Crashed(ERRF_ExceptionInfo* about, CpuRegisters* regs)
{
    static char text[4096];
    static const char* const kinds[] = {"prefetch abort", "data abort", "undefined instruction", "VFP"};
    int n = snprintf(text, sizeof text, "%s at %08lx (from %08lx), address %08lx, status %08lx\nsp %08lx", kinds[about->type & 3],
                     regs->pc, regs->lr, about->far, about->fsr, regs->sp);
    for (int i = 0; i < 13; i++)
        n += snprintf(text + n, sizeof text - (size_t)n, " r%d %08lx", i, regs->r[i]);
    n += snprintf(text + n, sizeof text - (size_t)n, "\nstack:");
    MemInfo mem;
    PageInfo page;
    if (R_SUCCEEDED(svcQueryMemory(&mem, &page, regs->sp)) && (mem.perm & MEMPERM_READ))   // what may be return addresses
        for (const u32* p = (const u32*)(regs->sp & ~3u); (u32)p < mem.base_addr + mem.size && n < (int)sizeof text - 16; p++)
            if (*p >= 0x100000 && *p < 0x500000)
                n += snprintf(text + n, sizeof text - (size_t)n, " %08lx", *p);
    const int fd = open("crash.log", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd >= 0) {
        write(fd, text, (size_t)n);
        close(fd);
    }
    ERRF_ExceptionHandler(about, regs);
}

void n3ds_CatchCrashes(void)
{
    threadOnException(Crashed, RUN_HANDLER_ON_FAULTING_STACK, WRITE_DATA_TO_FAULTING_STACK);
}

static void OnSystem(APT_HookType what, void* unused)
{
    (void)unused;
    fprintf(stderr, "system: %d\n", (int)what);
    if (what == APTHOOK_ONSUSPEND || what == APTHOOK_ONSLEEP)
        n3ds_Pause(1);
    else if (what == APTHOOK_ONRESTORE || what == APTHOOK_ONWAKEUP)
        n3ds_Pause(0);
}

// Not the C library's exit: that takes the heap away while the other threads are still using it.
__attribute__((noreturn)) void n3ds_Exit(void)
{
    if (s_exiting++)
        for (;;)
            svcSleepThread(1000000000);
    fputs("exit: debug port\n", stderr);
    n3ds_DebugEnd();
    fputs("exit: drawing\n", stderr);
    n3ds_Quit();
    // SDL has opened the screen as well as the renderer, and gfxExit closes it once. Whoever still has the graphics chip at the end
    // leaves the HOME menu waiting for it, with a black screen.
    for (int i = 0; i < 4 && gspHasGpuRight(); i++)
        gspExit();
    fprintf(stderr, "exit: sound%s\n", gspHasGpuRight() ? ", still with the graphics chip" : "");
    ndspExit();
    fputs("exit: system\n", stderr);
    extern void (*__system_retAddr)(void);
    void (*const before)(void) = __system_retAddr;
    aptExit();
    // Closed from the HOME menu, aptExit leaves here what tells the system so, for the C library's exit to call. Without it the
    // console reports an error.
    if (__system_retAddr != before)
        __system_retAddr();
    svcExitProcess();
}

int n3ds_Pump(void)
{
    if (s_exiting)
        for (;;)
            svcSleepThread(1000000000);
    if (!aptMainLoop())
        return 0;
    hidScanInput();                        // SDL's gamepad reads what this found
    return 1;
}

static int s_result;

// text: the field's buffer (500 bytes, field.s), its new text on return if the player typed one.
void keyboard_AskField(char* text, int max, int passcode)
{
    SwkbdState board;
    char typed[64] = "";
    if (max > (int)sizeof typed - 1)
        max = (int)sizeof typed - 1;
    swkbdInit(&board, SWKBD_TYPE_WESTERN, 2, max);
    swkbdSetHintText(&board, passcode ? "Passcode" : "Pilot name");
    swkbdSetValidation(&board, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    if (!passcode)                         // the empty passcode box holds dashes
        swkbdSetInitialText(&board, text);
    s_result = swkbdInputText(&board, typed, sizeof typed) == SWKBD_BUTTON_RIGHT ? 1 : 2;
    if (s_result == 1)
        strcpy(text, typed);
}

int keyboard_FieldResult(void) { return s_result; }
