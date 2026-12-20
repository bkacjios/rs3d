// RE_EDITOR: a whole DATA.HDR / DATA.DAT with the mod's files in place of the game's (File > Export archive).
// The game's archive is copied group by group (each DATA.HDR record: a header {u32 dirOff, u32 dirSize, 0, 0}, the files,
// 16-byte aligned from the group's start, then its directory of 32-byte GsysResEntry, a flattened tree) and every file that
// mods\<mod>\<group>\<path> has is taken from there. A directory entry's offset and size become the span of its files.
// Files are not compressed; the result reads as the game's, file for file (checked with an empty mod).
#ifdef RE_EDITOR
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
FILE* re_fopen(const char* path, const char* mode);   // linux/files.c: the game's Windows paths
#define fopen re_fopen
#endif
#include "re/hook.h"
#include "gsys/gsys.h"
#include "editor/editor.h"

#define ed_DataDir RE_ARRAY(0x006E0408, char)      // gsys_file.c g_DataDir

typedef struct Pack {
    FILE* in;
    FILE* out;
    u32 base;           // of the group being written, in out
    u32 inBase;         // of the group in in
    GsysResEntry* dir;
    const char* group;
    const char* mod;
    u8* buf;
    u32 bufSize;
    int replaced;
    int error;
} Pack;

static u32 Pos(Pack* p) { return (u32)ftell(p->out); }

static void Pad(Pack* p, u32 align)
{
    static const u8 zero[16];
    const u32 n = (align - (Pos(p) - p->base) % align) % align;
    if (n)
        fwrite(zero, 1, n, p->out);
}

static void Grow(Pack* p, u32 n)
{
    if (n > p->bufSize) {
        p->bufSize = n;
        p->buf = realloc(p->buf, n);
    }
}

static void CopyFile_(Pack* p, GsysResEntry* e, const char* path)
{
    char loose[MAX_PATH];
    snprintf(loose, sizeof loose, "mods\\%s\\%s\\%s", p->mod, p->group, path);
    for (char* c = loose; *c; c++)
        if (*c == '/')
            *c = '\\';
    Pad(p, 16);
    const u32 at = Pos(p) - p->base;
    FILE* f = fopen(loose, "rb");
    if (f != NULL) {
        fseek(f, 0, SEEK_END);
        const u32 n = (u32)ftell(f);
        fseek(f, 0, SEEK_SET);
        Grow(p, n + 1);
        if (fread(p->buf, 1, n, f) != n)
            p->error = 1;
        fclose(f);
        fwrite(p->buf, 1, n, p->out);
        e->size = n;
        e->packedSize = -1;
        e->flags &= (u8)~GSYS_RES_STORED;
        p->replaced++;
    } else {
        const u32 n = (e->flags & GSYS_RES_STORED) ? (u32)e->packedSize : e->size;
        Grow(p, n + 1);
        fseek(p->in, (long)(p->inBase + e->offset), SEEK_SET);
        if (fread(p->buf, 1, n, p->in) != n)
            p->error = 1;
        fwrite(p->buf, 1, n, p->out);
    }
    e->offset = at;
}

static void Walk(Pack* p, u32 first, u32 count, const char* prefix)
{
    for (u32 i = first; i < first + count;) {
        GsysResEntry* e = &p->dir[i];
        char name[17];
        memcpy(name, e->name, 16);
        name[16] = 0;
        char path[MAX_PATH];
        snprintf(path, sizeof path, "%s%s", prefix, name);
        if (e->flags & GSYS_RES_DIR) {
            const u32 n = e->childBytes >> 5;   // the directory and everything below it
            Pad(p, 16);
            const u32 start = Pos(p) - p->base;
            char sub[MAX_PATH];
            snprintf(sub, sizeof sub, "%s/", path);
            Walk(p, i + 1, n - 1, sub);
            e->offset = start;
            e->size = Pos(p) - p->base - start;
            i += n ? n : 1;
        } else {
            CopyFile_(p, e, path);
            i++;
        }
    }
}

const char* ed_ArchiveDir(void) { return ed_DataDir; }

int ed_ExportArchive(void)
{
    const EdState* ed = ed_State();
    char inHdr[MAX_PATH], inDat[MAX_PATH], outHdr[MAX_PATH], outDat[MAX_PATH];
    snprintf(inHdr, sizeof inHdr, "%s\\data.hdr", ed_DataDir);
    snprintf(inDat, sizeof inDat, "%s\\data.dat", ed_DataDir);
    snprintf(outHdr, sizeof outHdr, "mods\\%s\\DATA.HDR", ed->mod);
    snprintf(outDat, sizeof outDat, "mods\\%s\\DATA.DAT", ed->mod);
    CreateDirectoryA("mods", NULL);
    char modDir[MAX_PATH];
    snprintf(modDir, sizeof modDir, "mods\\%s", ed->mod);
    CreateDirectoryA(modDir, NULL);

    FILE* h = fopen(inHdr, "rb");
    if (h == NULL) {
        ed_SetStatus("export: %s not found", inHdr);
        return 0;
    }
    fseek(h, 0, SEEK_END);
    const u32 hdrSize = (u32)ftell(h);
    fseek(h, 0, SEEK_SET);
    u8* hdr = malloc(hdrSize);
    fread(hdr, 1, hdrSize, h);
    fclose(h);

    Pack p = {0};
    p.mod = ed->mod;
    p.in = fopen(inDat, "rb");
    p.out = fopen(outDat, "wb");
    if (p.in == NULL || p.out == NULL) {
        ed_SetStatus("export: cannot open %s", p.in ? outDat : inDat);
        if (p.in) fclose(p.in);
        if (p.out) fclose(p.out);
        free(hdr);
        return 0;
    }
    for (u32 r = 0; r + 32 <= hdrSize && !p.error; r += 32) {
        char group[29];
        memcpy(group, hdr + r, 28);
        group[28] = 0;
        u32 inBase;
        memcpy(&inBase, hdr + r + 28, 4);
        u32 gh[4];
        fseek(p.in, (long)inBase, SEEK_SET);
        if (fread(gh, 4, 4, p.in) != 4) {
            p.error = 1;
            break;
        }
        const u32 dirSize = gh[1] & 0x7fffffff;
        p.dir = malloc(dirSize ? dirSize : 1);
        fseek(p.in, (long)(inBase + gh[0]), SEEK_SET);
        if (fread(p.dir, 1, dirSize, p.in) != dirSize)
            p.error = 1;
        // the group starts 16-byte aligned in the file
        p.base = 0;
        {
            static const u8 zero[16];
            const u32 n = (16 - Pos(&p) % 16) % 16;
            if (n)
                fwrite(zero, 1, n, p.out);
        }
        p.base = Pos(&p);
        p.inBase = inBase;
        p.group = group;
        fwrite(gh, 4, 4, p.out);          // written again below
        Walk(&p, 0, dirSize >> 5, "");
        Pad(&p, 16);
        gh[0] = Pos(&p) - p.base;
        fwrite(p.dir, 1, dirSize, p.out);
        const u32 end = Pos(&p);
        fseek(p.out, (long)p.base, SEEK_SET);
        fwrite(gh, 4, 4, p.out);
        fseek(p.out, (long)end, SEEK_SET);
        memcpy(hdr + r + 28, &p.base, 4);
        free(p.dir);
        p.dir = NULL;
    }
    fclose(p.in);
    p.error |= fclose(p.out) != 0;
    free(p.buf);
    if (!p.error) {
        FILE* o = fopen(outHdr, "wb");
        p.error = o == NULL || fwrite(hdr, 1, hdrSize, o) != hdrSize;
        if (o)
            p.error |= fclose(o) != 0;
    }
    free(hdr);
    if (p.error) {
        ed_SetStatus("export: failed writing %s", outDat);
        return 0;
    }
    ed_SetStatus("exported %s with %d of the mod's files (used from the next start with -mod %s)", outDat, p.replaced,
                 ed->mod);
    return 1;
}
#endif
