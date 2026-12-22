// RE_S30: a crash report on stderr (the launcher sends it to /tmp/rs3d.log): signal, fault address, registers and the code
// addresses on the stack, for llvm-addr2line -e rogue_squadron_re. Not original code.
#ifdef RE_S30
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>

extern char __executable_start[], etext[];

static void Crashed(int sig, siginfo_t* info, void* context)
{
    const ucontext_t* uc = context;
    const mcontext_t* m = &uc->uc_mcontext;
    fprintf(stderr, "\n*** signal %d (%s), address %p, thread %ld\n", sig, strsignal(sig), info->si_addr, (long)gettid());
    fprintf(stderr, "pc %08lx lr %08lx sp %08lx\n", m->arm_pc, m->arm_lr, m->arm_sp);
    fprintf(stderr, "r0 %08lx r1 %08lx r2 %08lx r3 %08lx r4 %08lx r5 %08lx r6 %08lx r7 %08lx\n", m->arm_r0, m->arm_r1,
            m->arm_r2, m->arm_r3, m->arm_r4, m->arm_r5, m->arm_r6, m->arm_r7);
    fprintf(stderr, "r8 %08lx r9 %08lx r10 %08lx fp %08lx ip %08lx\n", m->arm_r8, m->arm_r9, m->arm_r10, m->arm_fp, m->arm_ip);
    fprintf(stderr, "code on the stack:");
    const unsigned long* sp = (const unsigned long*)m->arm_sp;
    for (int i = 0, n = 0; i < 2048 && n < 32; i++)
        if (sp[i] >= (unsigned long)__executable_start && sp[i] < (unsigned long)etext) {
            fprintf(stderr, " %08lx", sp[i]);
            n++;
        }
    fprintf(stderr, "\n");
    fflush(stderr);
    signal(sig, SIG_DFL);
    raise(sig);
}

__attribute__((constructor)) static void InstallCrashHandler(void)
{
    static char altStack[64 * 1024];
    stack_t ss = {.ss_sp = altStack, .ss_size = sizeof altStack};
    sigaltstack(&ss, NULL);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = Crashed;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    const int sigs[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};
    for (unsigned i = 0; i < sizeof sigs / sizeof *sigs; i++)
        sigaction(sigs[i], &sa, NULL);
}
#endif
