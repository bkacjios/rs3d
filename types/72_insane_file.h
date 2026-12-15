/* insane: INSANE file layers (Libs/insane/source/FILE: stdfile, Cdstream (streamer), zfilio, Cache,
 * stdio, directory). See decomp/docs/insane_file.md.
 * Also the palette quantizer helpers that sit between clami and FILE in the binary. */

/* The FILIO tables actually published by stdio, zfilio and cache hold 7 entries
 * (Open..Flush); the cache table is followed by a 0 slot. There is no Length entry. */
typedef struct FilioCoreVtbl {
    void *(*Open)(const char *name, const char *mode);   /* +0x00 */
    void (*Close)(void *f);                              /* +0x04 */
    s32 (*Read)(void *f, void *buf, s32 len);            /* +0x08 */
    s32 (*Write)(void *f, const void *buf, s32 len);     /* +0x0c */
    s32 (*Tell)(void *f);                                /* +0x10 */
    void (*Seek)(void *f, s32 off, s32 whence);          /* +0x14 0 SET, 1 CUR, 2 END */
    void (*Flush)(void *f);                              /* +0x18 */
} FilioCoreVtbl;

/* "FILE=insane_stdfile" table (0x634178): FILIO calls plus stdio-like helpers.
 * The handle is the chained FILIO handle itself (stdfile keeps no state). */
typedef struct StdFileVtbl {
    void *(*Open)(const char *name, const char *mode);   /* +0x00 */
    void (*Close)(void *f);                              /* +0x04 */
    s32 (*Read)(void *f, void *buf, s32 len);            /* +0x08 */
    s32 (*Write)(void *f, const void *buf, s32 len);     /* +0x0c */
    s32 (*Tell)(void *f);                                /* +0x10 */
    void (*Seek)(void *f, s32 off, s32 whence);          /* +0x14 */
    void (*Flush)(void *f);                              /* +0x18 */
    s32 (*Length)(void *f);                              /* +0x1c seek end, tell, seek back */
    char *(*Gets)(void *f, char *buf, s32 size);         /* +0x20 fgets */
    s32 (*Eof)(void *f);                                 /* +0x24 Tell >= Length */
    void (*Printf)(void *f, const char *fmt, ...);       /* +0x28 vsprintf into 500 bytes */
    s32 (*Getc)(void *f);                                /* +0x2c -1 at end */
    s32 (*Putc)(void *f, s32 c);                         /* +0x30 */
} StdFileVtbl;

/* Disk-swap / error callback of a stream. attempt 1: open of name failed (nonzero = give up);
 * (0, 0): a read failed. */
typedef s32 (*StreamerSwapFn)(s32 why, const char *name);

/* Ring-buffered file streamer (Cdstream.c, "STREAMER=insane_streamer"), 0x110 bytes.
 * Reads whole 2 KB sectors from a FILIO.io file into a ring buffer, hands out contiguous frames. */
typedef struct CdStream {
    u8 *buf;            /* +0x00 ring start; allocated size + maxFrame so frames can run past end */
    u8 *bufEnd;         /* +0x04 buf + size */
    s32 size;           /* +0x08 requested size & ~0x7ff */
    s32 maxFrame;       /* +0x0c largest frame (also first-read limit after an open) */
    s32 busy;           /* +0x10 nonzero while (re)opening: GetFrame returns -1 */
    s32 restart;        /* +0x14 a new source was opened; data before restartPos is stale */
    s32 restartReady;   /* +0x18 restart data has been read */
    u8 *restartPos;     /* +0x1c write position at the time of the restart */
    s32 skip;           /* +0x20 bytes to skip in the first frame (start offset & 0x7ff) */
    u8 *writePos;       /* +0x24 fill position */
    u8 *readPos;        /* +0x28 consumer position */
    s32 lastFrame;      /* +0x2c size of the frame handed out last */
    void *file;         /* +0x30 FILIO.io handle */
    s32 filePos;        /* +0x34 */
    s32 fileLen;        /* +0x38 */
    char name[200];     /* +0x3c file to (re)open; "" = keep current file, only seek */
    s32 startOffset;    /* +0x104 */
    s32 openPending;    /* +0x108 */
    StreamerSwapFn swapFn; /* +0x10c */
} CdStream;

/* "STREAMER=insane_streamer" table (0x634260). */
typedef struct StreamerVtbl {
    s32 (*Create)(CdStream **out, u32 bufSize, s32 maxFrame);       /* +0x00 0 ok, -1 fail */
    void (*Destroy)(CdStream **ps);                                  /* +0x04 */
    s32 (*SetSource)(CdStream *s, const char *name, s32 startOffset);/* +0x08 */
    s32 (*IsRestartReady)(CdStream *s);                              /* +0x0c */
    void (*Pump)(CdStream *s, s32 maxBytes);                         /* +0x10 */
    u8 *(*GetFrame)(CdStream *s, s32 size);                          /* +0x14 */
    void (*Reset)(CdStream *s);                                      /* +0x18 */
    s32 (*GetFillPercent)(CdStream *s);                              /* +0x1c */
} StreamerVtbl;

/* zfilio handle (20 bytes). */
typedef struct ZFile {
    void *h;            /* +0x00 gzFile (isGz) or chained FILIO handle */
    s32 isGz;           /* +0x04 */
    s32 size;           /* +0x08 uncompressed size: gzip ISIZE trailer (last 4 bytes) */
    s32 gzPos;          /* +0x0c position of the gz stream */
    s32 pos;            /* +0x10 logical position; gzseek when it differs from gzPos */
} ZFile;

/* One cached file. Allocated as 300 + sectorCount + size; data follows the sector bitmap. */
typedef struct CacheEntry {
    LecNode node;       /* +0x000 in g_cacheEntryList: in-use first, then idle MRU..LRU */
    char name[264];     /* +0x008 */
    s32 size;           /* +0x110 */
    s32 sectorCount;    /* +0x114 (size + 2047) / 2048 */
    u8 *data;           /* +0x118 = loaded + sectorCount */
    void *file;         /* +0x11c chained FILIO handle, open while refCount > 0 */
    s32 refCount;       /* +0x120 */
    s32 discardOnClose; /* +0x124 set by "$CACHE_PRE_DISK_SWAP$" */
    u8 loaded[1];       /* +0x128 [sectorCount] 1 = sector read */
} CacheEntry;

/* Handle returned by the FILIO=insane_cache Open (24 bytes). */
typedef struct CacheFile {
    LecNode node;       /* +0x00 in g_cacheHandleList */
    s32 readOnly;       /* +0x08 binary read mode: cacheable */
    CacheEntry *entry;  /* +0x0c 0: uncached, calls go to file */
    s32 pos;            /* +0x10 position inside entry */
    void *file;         /* +0x14 chained handle of an uncached file */
} CacheFile;

/* "DIRECTORY=insane_directory" table (0x635050). Names are char[64] records. */
typedef struct DirectoryVtbl {
    s32 (*List)(const char *dir, char (*out)[64], s32 max, const char *pattern, u32 flags); /* +0x00 */
    s32 (*GetCwd)(char *buf, s32 size);                              /* +0x04 00520df7 */
    s32 (*ParentDir)(char *out, const char *path);                   /* +0x08 00520e7d */
    s32 (*MakePath)(char *out, const char *cwd, const char *rel, s32 size); /* +0x0c 00520f09 */
    s32 (*ListDrives)(char (*out)[30], s32 max);                     /* +0x10 005210a1 */
    s32 (*Exists)(const char *path);                                 /* +0x14 */
    s32 (*Rename)(const char *from, const char *to);                 /* +0x18 */
    s32 (*Remove)(const char *path);                                 /* +0x1c */
} DirectoryVtbl;

/* Median-cut box of the palette quantizer (64 bytes; g_palBoxes[256]). */
typedef struct PalBox {
    s32 lo[3];          /* +0x00 inclusive r,g,b */
    s32 hi[3];          /* +0x0c exclusive */
    s32 mean[3];        /* +0x18 */
    s32 weight;         /* +0x24 sum of histogram counts */
    double var[3];      /* +0x28 weighted sum of squares about the mean (-1.0 when empty) */
} PalBox;

/* 8-byte box lookup record built by Pal_BuildBoxTable. */
typedef struct PalBoxRec {
    u8 lo[3];
    u8 index;           /* palette index for the box */
    u8 hi[3];           /* inclusive */
    u8 count;
} PalBoxRec;

/* 8-bit bitmap descriptor read by Pal_Histogram. */
typedef struct PalBitmap {
    u8 *pixels;
    s32 width;
    s32 height;
    s32 depth;          /* product width*height*depth = byte count */
} PalBitmap;
