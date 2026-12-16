// the few Win32 names src/musyx/hw.c needs, for the Linux differential test t_hwd.c
typedef void* HANDLE;
#define INFINITE 0xffffffffu
static inline unsigned WaitForSingleObject(HANDLE h, unsigned ms) { (void)h; (void)ms; return 0; }
static inline int ReleaseSemaphore(HANDLE h, int n, void* p) { (void)h; (void)n; (void)p; return 1; }
