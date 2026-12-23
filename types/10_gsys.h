/* gsys platform layer (gsys/boot.c, memory, threads, file, resource manager, log window).
 * Shared types.
 * Partial structs: unknown regions are u8 unk_XXX[n] where XXX is the hex offset.
 *
 * Calling conventions (from the binary): the public gsys API (gsys_malloc, gsys_CreateThread,
 * gsys_SendMsg, gsys_fopen, gsys_LoadResource, ...) is __stdcall. Small internal helpers are
 * __fastcall. Game code in src/ is __cdecl.
 */

/* ------------------------------------------------------------------ */
/* Application descriptor (static .data at 005f8898, 0x4c bytes used). */
/* Returned by hal_helper_ParseCommandLine (0046bd9f); pointer kept in g_AppDesc (007905c8). */

struct VideoDeviceList;
struct GsysThread;

typedef void (__stdcall *AppPreInitFn)(struct VideoDeviceList *devices);   /* 0046bb80 App_SelectVideoDevice */
typedef void (__stdcall *AppThreadFn)(struct GsysThread *thread); /* 0046cc00 App_GameThreadMain (called with the thread record) */
typedef void (*AppTimerFn)(void);

/* Video mode block, copied as 12 bytes by gsys_ChangeMode (00588070). */
typedef struct AppVideoMode {
    u8  driverPref;     /* +0x00 0 auto (Glide if found, else D3D), 1 Glide, 2 D3D */
    u8  unk_01;
    u16 width;          /* +0x02 640 */
    u16 height;         /* +0x04 480 */
    u16 bpp;            /* +0x06 16, passed to hal_Init */
    u8  fullscreen;     /* +0x08 1 [I] page flip / fullscreen */
    u8  unk_09;         /* +0x09 passed to hal_Init / hal_SetMode, which do not use it */
    u8  unk_0a[2];
} AppVideoMode;

/* Sound block, copied as 16 bytes by gsys_ChangeMode. */
typedef struct AppSoundConfig {
    u32 sampleRate;     /* +0x00 22050; -f 1/2/4 -> 11025/22050/44100 */
    u8  enabled;        /* +0x04 number of voices; 0 = no sound (set by -s 0 or registry SoundCard=FALSE) */
    u8  voices;         /* +0x05 0x10; how many of them music may use */
    u8  channels;       /* +0x06 7; how many of them effects may use */
    u8  unk_07;
    u16 numStudios;     /* +0x08 0; of the mixer (hw_InitMixer) */
    u8  unk_0a[2];
    u32 qualityFlags;   /* +0x0c -s: 1 = 2ch interpolated, 2 = 4ch non-interp, 3 = 2ch non-interp, 0 = best */
} AppSoundConfig;

/* HAL block, copied as 16 bytes by gsys_ChangeMode. */
typedef struct AppHalConfig {
    u32 vsync;          /* +0x00 bit 0: page flips wait for the vertical retrace (hal_Init, hal_SetMode) */
    u32 flags;          /* +0x04 2; bit0 = do not enumerate joysticks (gsys_InitJoystick checks it) */
    u16 borderTop;      /* +0x08 black bands above and below the picture, lines (hal_Init, hal_SetMode) */
    u16 borderBottom;   /* +0x0a */
    u8  videoDevice;    /* +0x0c index into VideoDeviceList, 0xff = none (use AppVideoMode.driverPref) */
    u8  unk_0d[3];
} AppHalConfig;

typedef struct AppDescriptor {
    AppPreInitFn   preInit;       /* +0x00 0046bb80: choose video device before HAL init */
    AppThreadFn    appMain;       /* +0x04 0046cc00: game thread entry; non-NULL => game thread created */
    AppTimerFn     timerFn;       /* +0x08 periodic timer callback (NULL in this game) */
    u32            timerPeriodMs; /* +0x0c */
    AppVideoMode   video;         /* +0x10 */
    AppSoundConfig sound;         /* +0x1c */
    AppHalConfig   hal;           /* +0x2c */
    char          *dataDir;       /* +0x3c "data\\out" */
    char          *resHeaderFile; /* +0x40 "data.hdr" */
    char          *resDataFile;   /* +0x44 "data.dat" */
    u32            resCacheSize;  /* +0x48 0x500000 */
} AppDescriptor;

/* Video device list filled by hal_EnumerateVideoDevices (00587d60) at 006df628
 * (Glide enumerator 00576880, then D3D enumerator 0057b8c0). */
typedef struct VideoDevice {
    char name[0x40];              /* compared against registry VDEVICE */
    u8   unk_40[0xc0];
} VideoDevice;                    /* 0x100 */

typedef struct VideoDeviceList {
    u8          count;            /* +0x00 006df628 */
    u8          driverType[4];    /* +0x01 006df629: 1 Glide, 2 D3D */
    u8          ddrawDevice[4];   /* +0x05 006df62d: passed to ddraw_Init (005812c0) */
    u8          numModes[4];      /* +0x09 Glide enumerator 00576880: mode count per device */
    u8          unk_0d[3];
    void       *modes[4];         /* +0x10 GlideModeEntry* per device (22_glide.h) */
    VideoDevice devices[4];       /* +0x20 */
} VideoDeviceList;

/* ------------------------------------------------------------------ */
/* Memory (gsys_memory.c). Budget 64 MB.                               */

/* gsys_malloc flags */
typedef enum GsysMemFlag {
    GSYS_MEM_FIXED               = 0x01, /* GlobalAlloc(GMEM_NODISCARD|GMEM_NOCOMPACT) (default when bits 0-1 clear) */
    GSYS_MEM_MOVEABLE            = 0x02, /* GlobalAlloc(GMEM_MOVEABLE) + GlobalLock */
    GSYS_MEM_FILL_FF             = 0x10, /* fill block with 0xFF */
    GSYS_MEM_ALT_LIST            = 0x20, /* allocate on the alternate list (also 0x80) */
    GSYS_MEM_PERM                = 0x80 /* alternate ("permanent") list; gsys_free only checks 0x80 */
} GsysMemFlag;

/* Bookkeeping record, 24 bytes; 256 per page. */
typedef struct GsysMemRecord {
    void *caller;        /* +0x00 return address of the gsys_malloc caller */
    void *hMem;          /* +0x04 HGLOBAL */
    void *block;         /* +0x08 GsysMemBlockHeader* */
    u32   size;          /* +0x0c requested size */
    u16   flags;         /* +0x10 gsys_malloc flags (low 16 bits) */
    u16   index;         /* +0x12 own index in the page */
    u16   nextFree;      /* +0x14 */
    u16   prevFree;      /* +0x16 */
} GsysMemRecord;

typedef struct GsysMemPage {
    GsysMemRecord rec[256];      /* +0x0000 */
    u16           freeCount;     /* +0x1800 */
    u16           freeHead;      /* +0x1802 */
    struct GsysMemPage *next;    /* +0x1804 */
    struct GsysMemPage *prev;    /* +0x1808 */
} GsysMemPage;                   /* 0x180c, GlobalAlloc(0x70) */

/* Header in front of every user block (user pointer = header + 0x10). Size rounded to 16,
 * followed by guard 0xCDCDCDCD words up to the allocation end. */
typedef struct GsysMemBlockHeader {
    GsysMemPage   *page;
    GsysMemRecord *record;
    u32            guard0;       /* 0xCDCDCDCD */
    u32            guard1;       /* 0xCDCDCDCD */
} GsysMemBlockHeader;

typedef struct GsysMemState {    /* 006de578 */
    u8           cs[0x18];       /* +0x00 CRITICAL_SECTION */
    u32          freeBytes;      /* +0x18 006de590 */
    u32          availBytes;     /* +0x1c 006de594 */
    GsysMemPage *permList;       /* +0x20 006de598 (flags 0x80/0x20) */
    u32          totalBytes;     /* +0x24 006de59c */
    GsysMemPage *tempList;       /* +0x28 006de5a0 (freed by gsys_FreeTempMemory) */
    u8           initialized;    /* +0x2c 006de5a4 */
    u8           unk_2d[3];
    u8           debugFill;      /* +0x30 006de5a8 fill freed blocks with 0xCD */
} GsysMemState;

/* Simple first-fit arena used as the resource cache (00588fc0 / 00589070 / 00589130).
 * Block header 16 bytes, user data follows. */
typedef struct GsysArenaBlock {
    struct GsysArenaBlock *next;
    struct GsysArenaBlock *prev;
    u32   size;                  /* bytes including header */
    void *owner;                 /* pointer to the user's slot (NULL = free); cleared on free */
} GsysArenaBlock;

/* ------------------------------------------------------------------ */
/* Threads and messages (gsys_thread.c).                               */

/* Message header. Every gsys message starts with this. Messages are passed by pointer. */
typedef struct GsysMsg {
    u16   id;                    /* +0x00 0x8000-0x80ff: resource manager; 0x80ff = reply */
    u16   serial;                /* +0x02 set by gsys_SendMsg */
    u8    flag;                  /* +0x04 cleared by gsys_SendMsg */
    u8    unk_05[3];
    void *senderQueue;           /* +0x08 &sender->queue, set by gsys_SendMsg */
    u32   result;                /* +0x0c reply value (gsys_GetMsgResult 00588f40) */
} GsysMsg;

typedef struct GsysMsgQueue {    /* embedded in GsysThread at +0x14 */
    u32       capacity;          /* +0x00 */
    u32       count;             /* +0x04 */
    u32       head;              /* +0x08 read index */
    u32       ownerId;           /* +0x0c thread id */
    GsysMsg **slots;             /* +0x10 -> GsysThread.msgSlots */
} GsysMsgQueue;

typedef struct GsysThread {
    u32          id;             /* +0x00 1-based, increments */
    u8           priority;       /* +0x04 0..255 mapped by gsys_MapPriority */
    u8           state;          /* +0x05 0 dead, 1 created (suspended), 2 running */
    u8           unk_06[2];
    void        *proc;           /* +0x08 LPTHREAD_START_ROUTINE, gets the GsysThread* */
    u32          stackSize;      /* +0x0c */
    struct GsysThread *next;     /* +0x10 */
    GsysMsgQueue queue;          /* +0x14 */
    void        *hAccessSem;     /* +0x28 "SA_%08x" mutex-like semaphore */
    void        *hMsgSem;        /* +0x2c "SM_%08x" counts queued messages */
    char         accessSemName[12]; /* +0x30 */
    char         msgSemName[12]; /* +0x3c */
    void        *hThread;        /* +0x48 */
    u32          threadId;       /* +0x4c Win32 id */
    GsysMsg     *msgSlots[1];    /* +0x50 [capacity] */
} GsysThread;

/* ------------------------------------------------------------------ */
/* Files (gsys_file.c). 8 handles at 006e0510.                         */

/* gsys_GetFileError (006e03e8) values */
typedef enum GsysFileError {
    GSYS_FERR_NONE               = 0,
    GSYS_FERR_ALREADYOPEN        = 1,
    GSYS_FERR_NOHANDLE           = 2,
    GSYS_FERR_BADMODE            = 3,
    GSYS_FERR_NOTFOUND           = 4,
    GSYS_FERR_NOTOPEN            = 7,
    GSYS_FERR_READ               = 8,
    GSYS_FERR_EOF_OR_IO          = 9,
    GSYS_FERR_BADHANDLE          = 10,
    GSYS_FERR_SEEK               = 11,
    GSYS_FERR_NOTREADY           = 13,
    GSYS_FERR_OTHER              = 0xff
} GsysFileError;

typedef struct GsysFile {
    char  name[0x100];           /* +0x000 path relative to the data dir */
    void *hFile;                 /* +0x100 */
    u32   pos;                   /* +0x104 */
    u8    used;                  /* +0x108 */
    u8    open;                  /* +0x109 */
    u8    modeRead;              /* +0x10a 'r' or '+' */
    u8    modeWrite;             /* +0x10b 'w' or '+' */
    u8    modeBinary;            /* +0x10c 'b' (required) */
    u8    modeV;                 /* +0x10d 'v' */
    u8    unk_10e[2];
} GsysFile;                      /* 0x110 */

/* ------------------------------------------------------------------ */
/* Resource manager (gsys_resource.c): DATA.HDR directory + DATA.DAT. */

typedef enum GsysResFlag {
    GSYS_RES_DIR                 = 0x80, /* GsysResEntry.flags: directory; childBytes = size of children */
    GSYS_RES_PRELOAD             = 0x40,
    GSYS_RES_STORED              = 0x04 /* not compressed even if packedSize != -1 */
} GsysResFlag;

/* DATA.HDR directory record, 32 bytes. */
typedef struct GsysResEntry {
    u32  offset;                 /* +0x00 relative to the group base */
    u32  size;                   /* +0x04 unpacked size */
    s32  packedSize;             /* +0x08 -1 = not compressed */
    u8   flags;                  /* +0x0c GSYS_RES_* */
    u8   unk_0d;
    u16  childBytes;             /* +0x0e directories: child count * 32 */
    char name[16];               /* +0x10 not necessarily terminated */
} GsysResEntry;

#pragma pack(push, 1)
/* Registered resource group (level directory, "data2"), 0x4d bytes, 4 at 006df2b8. */
typedef struct GsysResGroup {
    char          unk_00[0x20];
    char          path[0x20];    /* +0x20 prefix prepended by __gsys_FindResource */
    GsysResEntry *dir;           /* +0x40 loaded directory */
    u32           baseOffset;    /* +0x44 offset in data.dat */
    u32           entryCount;    /* +0x48 */
    u8            used;          /* +0x4c */
} GsysResGroup;
#pragma pack(pop)

/* Loaded resource slot (handle = index), 16 at 006dedf8. */
typedef struct GsysResSlot {
    u8            used;          /* +0x00 */
    u8            unk_01[3];
    GsysResEntry *entry;         /* +0x04 */
    u32           unk_08;
    u16           flags;         /* +0x0c from the load request; bit0 = load into cache now */
    u8            unk_0e[2];
    u32           group;         /* +0x10 */
    void         *data;          /* +0x14 cached data (arena block) or NULL */
} GsysResSlot;

/* Request message sent to the data thread. 8 in a ring at 006df170. */
typedef enum GsysResMsgId {
    GSYS_MSG_RES_LOAD            = 0x8000,
    GSYS_MSG_RES_UNLOAD          = 0x8001,
    GSYS_MSG_RES_GETDATA         = 0x8002,
    GSYS_MSG_REPLY               = 0x80ff
} GsysResMsgId;

typedef struct GsysResRequest {
    GsysMsg  hdr;                /* +0x00 */
    GsysMsg *reply;              /* +0x10 reply message (local wait) or caller's async status word */
    u32      senderThread;       /* +0x14 */
    u32      arg0;               /* +0x18 load: entry; unload/getdata: slot */
    u32      arg1;               /* +0x1c load: group; getdata: offset */
    u32      arg2;               /* +0x20 load: flags (u16); getdata: length */
    void    *arg3;               /* +0x24 getdata: destination */
} GsysResRequest;

/* Data-thread job, 8 at 006def78. */
typedef struct GsysResJob {
    u8              type;        /* +0x00 0 load, 1 unload, 2 getdata */
    u8              active;      /* +0x01 */
    u16             unk_02;
    GsysResRequest *req;         /* +0x04 */
    u16             flags;       /* +0x08 0x200 = transfer started */
    u8              unk_0a[2];
    u8             *src;         /* +0x0c */
    u8             *dst;         /* +0x10 */
    u8              unk_14[0xc];
    u32             chunk;       /* +0x20 bytes copied this step (max 0x1000) */
    u8              unk_24[0xc];
    u32             remaining;   /* +0x30 */
    u8              unk_34[4];
} GsysResJob;                    /* 0x38 */

/* ------------------------------------------------------------------ */
/* Debug log windows (gsys_logwin.c), class "ShellClass". 9 slots at 007482c0, slot 0 unused. */
typedef struct GsysLogWindow {
    char text[0x8000];           /* +0x0000 128 columns x 256 rows */
    u16  cursorX;                /* +0x8000 */
    u16  cursorY;                /* +0x8002 */
    u16  width;                  /* +0x8004 */
    u16  height;                 /* +0x8006 */
    u16  scrollX;                /* +0x8008 */
    u16  scrollY;                /* +0x800a */
    u8   textMetric[0x38];       /* +0x800c TEXTMETRICA: tmHeight at +0, tmMaxCharWidth at +0x18 */
    u16  cols;                   /* +0x8044 */
    u16  rows;                   /* +0x8046 */
    u8   unk_8048;
    u8   unk_8049[3];
    void *hwnd;                  /* +0x804c */
} GsysLogWindow;                 /* 0x8050 */
