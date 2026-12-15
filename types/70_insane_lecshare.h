/* insane: INSANE core service interfaces (LecShare registry, lists, FILIO/MEMORY/DEBUG services).
 * LecShare is a name -> interface-table registry. Interface names are "CLASS=impl"
 * (e.g. "LECMODULE=insane_bundle", "FILIO=insane_bundle", "MEMORY=rogue").
 * Every INSANE module exports a register function (host, param) that publishes its tables. */

/* Doubly linked node, Amiga MinNode style: pred first, then succ. */
typedef struct LecNode {
    struct LecNode *pred;
    struct LecNode *succ;
} LecNode;

/* List header = two overlapping sentinel nodes.
 * headNode = {nullPred(=0), first}; tailNode = {last, nullSucc(=0)}.
 * Empty list: first == (LecNode*)&tailNode.  Iterate: for (n = list.first; n != &list.tailNode; n = n->succ). */
typedef struct LecList {
    LecNode *nullPred;  /* +0x0 always 0 (head sentinel pred) */
    LecNode *first;     /* +0x4 head sentinel succ */
    LecNode *last;      /* +0x8 tail sentinel pred */
    LecNode *nullSucc;  /* +0xc always 0 (tail sentinel succ) */
} LecList;

/* One LecShare registry entry (12 bytes; g_lecEntries[0x200] at 0x6b3004, count at 0x6b3000).
 * An unpublished entry has name == 0 and is reused by the next Publish. */
typedef struct LecShareEntry {
    const char *name;   /* +0x0 "CLASS=impl" (whitespace stripped in place by Publish) */
    void *table;        /* +0x4 published interface table */
    s32 refCount;       /* +0x8 Acquire ++, Release -- */
} LecShareEntry;

/* Error/print hook installed by LecShare_Initialize (game: Insane_ErrorPrintf 00550950). */
typedef void (*LecErrorFn)(const char *fmt, ...);

/* One BatchSubscribe request (12 bytes); list ends with out == 0.
 * Game list at 0x60d320: {&g_xxx, "MEMORY.app", 0}, ... */
typedef struct LecSubscription {
    void **out;         /* +0x0 receives the acquired table (0 after BatchUnsubscribe) */
    const char *name;   /* +0x4 "CLASS" or "CLASS.qualifier" */
    const char *impl;   /* +0x8 per-entry config string ("FILIO=insane_stdio") or 0 */
} LecSubscription;

/* LecShare host interface (table at 0x632950), handed to every module's register function. */
typedef struct LecShareHost {
    s32 (*Publish)(char *name, void *table);                 /* +0x00 0050bb16 0 ok, 1 table full (0x200) */
    s32 (*Unpublish)(const char *name);                      /* +0x04 0050bbde returns the old refcount (0 = was unused), 1 not found */
    void *(*Acquire)(const char *name, const char *cfg);     /* +0x08 0050bc78 name "CLASS[.qualifier]", cfg = "CLASS=impl ..." config string; refcount++ */
    s32 (*Release)(void *table);                             /* +0x0c 0050bdbd 0 ok, 1 not found */
    s32 (*BatchSubscribe)(LecSubscription *list, const char *cfg); /* +0x10 0050be26 0 ok, 1 failed */
    s32 (*BatchUnsubscribe)(LecSubscription *list);          /* +0x14 0050bf15 releases in reverse order */
    const char *(*Enumerate)(const char *className, s32 index); /* +0x18 0050bfb8 index-th published name of a class (0 = any) */
    s32 (*Exists)(const char *className);                    /* +0x1c 0050c1b2 number of published names of the class (0 = all) */
    LecErrorFn Error;                                        /* +0x20 0050c66c default no-op; replaced by LecShare_Initialize */
} LecShareHost;

typedef s32 (*LecRegisterFn)(LecShareHost *host, void *param);

/* One entry of the register list passed to LecShare_Initialize (game list at 0x60d450, 0-terminated).
 * param is the module's own config string, passed back by the module as Acquire's cfg. */
typedef struct LecRegisterEntry {
    LecRegisterFn reg;  /* +0x0 */
    const char *param;  /* +0x4 e.g. "FILIO=insane_stdio" or 0 */
} LecRegisterEntry;

/* LecShare_LoadLibraries entry (16 bytes); list ends with dllName == 0. */
typedef struct LecDynLib {
    void *module;           /* +0x0 HMODULE, filled by LecShare_LoadLibraries */
    const char *dllName;    /* +0x4 */
    const char *procName;   /* +0x8 register function export, called as LecRegisterFn */
    void *param;            /* +0xc */
} LecDynLib;

/* "LECMODULE=..." interface table. */
typedef struct LecModule {
    LecRegisterFn reg;      /* +0x0 */
    void (*Unregister)(void); /* +0x4 */
    s32 (*Startup)(void);   /* +0x8 called by LecShare_Startup in subscribe order; nonzero = fail */
    void (*Shutdown)(void); /* +0xc called in reverse order */
} LecModule;

/* "FILIO=..." interface table (stdio-like file service; modules chain to a lower FILIO). */
typedef struct FilioVtbl {
    void *(*Open)(const char *name, const char *mode);   /* +0x00 returns handle or 0 */
    void (*Close)(void *f);                              /* +0x04 */
    s32 (*Read)(void *f, void *buf, s32 len);            /* +0x08 returns bytes read */
    s32 (*Write)(void *f, const void *buf, s32 len);     /* +0x0c */
    s32 (*Tell)(void *f);                                /* +0x10 */
    void (*Seek)(void *f, s32 off, s32 whence);          /* +0x14 0 SET, 1 CUR, 2 END */
    void (*Flush)(void *f);                              /* +0x18 */
    s32 (*Length)(void *f);                              /* +0x1c */
} FilioVtbl;

/* "MEMORY=..." interface table. MEMORY=insane is {malloc, free, realloc} (file/line ignored);
 * MEMORY=insane_debug tracks every block (MemDebug_*). */
typedef struct MemoryVtbl {
    void *(*Alloc)(u32 size, const char *file, s32 line);            /* +0x0 */
    void (*Free)(void *p, const char *file, s32 line);               /* +0x4 */
    void *(*Realloc)(void *p, u32 size, const char *file, s32 line); /* +0x8 */
} MemoryVtbl;

/* "DEBUG=..." interface table exported by modules. */
typedef struct DebugVtbl {
    const char *(*Describe)(s32 what); /* +0x0 0 short name, 1 long name, 2 description */
    void (*SetFlags)(u32 flags);        /* +0x4 */
    u32 (*GetFlags)(void);              /* +0x8 */
} DebugVtbl;

/* "VIRTHERC=debug" output service (debug log window). */
typedef struct VirthercVtbl {
    void *fn0;
    void *fn4;
    void *fn8;
    void (*Printf)(const char *fmt, ...); /* +0xc */
} VirthercVtbl;
