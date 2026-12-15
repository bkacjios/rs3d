/* insane: INSANE bundle file system (Libs/insane/source/FILE/Bundle.c). See decomp/docs/formats.md. */
#pragma pack(push, 1)

/* BNHD payload header (34 bytes). Read by the loader as unaligned 32-bit words. */
typedef struct BundleHeader {
    u8 hashType;      /* +0x00 nonzero (12 in all files): multiplicative hash; 0: additive hash */
    u8 unused01[5];   /* +0x01 not read */
    u32 bucketCount;  /* +0x06 power of two (0x8000); mask = (u16)bucketCount - 1 */
    u32 entryCount;   /* +0x0a N; also the empty-bucket marker */
    u8 nameKey;       /* +0x0e XOR key of the stored names (0xAA) */
    u8 unused0f[19];  /* +0x0f not read */
} BundleHeader;

/* Directory record (252 bytes). */
typedef struct BundleDirEntry {
    char name[200];   /* +0x00 upper-case path without drive, every byte incl. NUL XOR nameKey */
    s32 size;         /* +0xc8 */
    s32 offset;       /* +0xcc relative to BNDT payload start */
    u8 unused[44];    /* +0xd0 not read */
} BundleDirEntry;

/* One loaded bundle index (allocated as 0x66 + BNHD size; the BNHD payload follows at +0x66). */
typedef struct BundleInfo {
    LecNode node;          /* +0x00 in g_bundleList */
    char fileName[64];     /* +0x08 "BUNDLE.000" (sprintf of g_bundleNameFormat) */
    s32 index;             /* +0x48 bundle number (disk number for the swap callback) */
    BundleHeader *hdr;     /* +0x4c = this + 0x66 */
    u16 *buckets;          /* +0x50 = hdr + 0x22 */
    BundleDirEntry *dir;   /* +0x54 = buckets + bucketCount */
    s32 dataOffset;        /* +0x58 file offset of BNDT payload = 16 + BNHD size + 8 */
    u16 hashMask;          /* +0x5c bucketCount - 1 */
    void *file;            /* +0x5e open data file (lower FILIO handle) or 0 */
    s32 filePos;           /* +0x62 current position of file, -1 unknown */
} BundleInfo;

#pragma pack(pop)

/* Handle returned by the FILIO=insane_bundle Open (16 bytes). */
typedef struct BundleFile {
    void *raw;               /* +0x0 nonzero: loose (unbundled) file, all calls forward to the chained FILIO */
    s32 pos;                 /* +0x4 position inside the entry */
    BundleInfo *bundle;      /* +0x8 */
    BundleDirEntry *entry;   /* +0xc */
} BundleFile;

/* Disk swap callback: returns nonzero to give up. Default Bundle_AskInsertDisk. */
typedef s32 (*BundleDiskSwapFn)(s32 bundleIndex, s32 attempt);
