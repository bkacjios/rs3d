// INSANE "STREAMER=insane_streamer": ring-buffered sequential file streamer (CD friendly).
// Original path D:\Scoundrel\Libs\insane\source\FILE\Cdstream.c. 0051d5f0..0051df9f
// (the funcmap's "?streamer.c" range 0051d3da..0051d5ad is really stdfile.c).
//
// Used by AnimPlay ("STREAMER.spooler") for SMUSH movies. The stream reads whole 2 KB sectors
// from a "FILIO.io" file (game: insane_zfilio -> insane_bundle -> insane_stdio) into a ring
// buffer; GetFrame hands out contiguous frames, copying the part that wrapped past the ring end
// into the maxFrame bytes of slack after it.
//
// Restart protocol: SetSource(name, offset) arms an open; the next Pump opens/seeks and records
// restartPos = writePos (data before it is stale). GetFrame then returns 0 once (restart
// acknowledged, readPos jumps to restartPos) before frames of the new source come out.

#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/FILE/file.h"

static const char kSrcFile[] = "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Cdstream.c";
enum { kSector = 0x800 };

RE_VAR(0x006B899C, LecShareHost *, g_streamerHost);
RE_VAR_DEF(0x006B899C, 0x4, LecShareHost *, g_streamerHost);
RE_VAR(0x006B89A4, void *, g_streamerHostParam);
RE_VAR_DEF(0x006B89A4, 0x4, void *, g_streamerHostParam);
RE_VAR(0x006B8998, MemoryVtbl *, g_streamerMemory);
RE_VAR_DEF(0x006B8998, 0x4, MemoryVtbl *, g_streamerMemory);
RE_VAR(0x006B89A0, FilioCoreVtbl *, g_streamerFilio);
RE_VAR_DEF(0x006B89A0, 0x4, FilioCoreVtbl *, g_streamerFilio);
#define g_streamerFrameReleased RE_GLOBAL(0x006b89a8, s32)
RE_VAR(0x00634250, LecModule, g_streamerModule);
RE_VAR(0x00634260, StreamerVtbl, g_streamerVtbl);

// @ 0x0051d5f0  Streamer_Register
s32 __cdecl Streamer_Register(LecShareHost *host, void *param)
{
    g_streamerHost = host;
    g_streamerHostParam = param;
    host->Publish((char *)"LECMODULE=insane_streamer", &g_streamerModule);
    g_streamerHost->Publish((char *)"STREAMER=insane_streamer", &g_streamerVtbl);
    return 0;
}
RE_HOOK(0x0051D5F0, Streamer_Register);

// @ 0x0051d631  Streamer_Unregister
void __cdecl Streamer_Unregister(void)
{
    g_streamerHost->Unpublish("STREAMER=insane_streamer");
    g_streamerHost->Unpublish("LECMODULE=insane_streamer");
}
RE_HOOK(0x0051D631, Streamer_Unregister);

// @ 0x0051d657  Streamer_Startup
s32 __cdecl Streamer_Startup(void)
{
    const char *cfg = (const char *)g_streamerHostParam;
    g_streamerMemory = (MemoryVtbl *)g_streamerHost->Acquire("MEMORY.workspace", cfg);
    g_streamerFilio = (FilioCoreVtbl *)g_streamerHost->Acquire("FILIO.io", cfg);
    if (g_streamerMemory == 0) {
        g_streamerHost->Error("Streamer Module: Cannot allocate memory services.");
        return -1;
    }
    if (g_streamerFilio == 0) {
        g_streamerHost->Error("Streamer Module: Cannot allocate filio services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x0051D657, Streamer_Startup);

// @ 0x0051d6d4  Streamer_Shutdown
void __cdecl Streamer_Shutdown(void)
{
    g_streamerHost->Release(g_streamerMemory);
    g_streamerHost->Release(g_streamerFilio);
}
RE_HOOK(0x0051D6D4, Streamer_Shutdown);

// @ 0x0051d6fd  Streamer_Create
// The ring is bufSize rounded down to whole sectors; maxFrame bytes of slack follow it.
s32 __cdecl Streamer_Create(CdStream **out, u32 bufSize, s32 maxFrame)
{
    CdStream *s = (CdStream *)g_streamerMemory->Alloc(sizeof(CdStream), kSrcFile, 0xc3);
    s32 err = (s != 0) - 1;
    if (err == 0) {
        s->swapFn = 0;
        s->buf = (u8 *)g_streamerMemory->Alloc(bufSize + maxFrame, kSrcFile, 199);
        err = (s->buf != 0) - 1;
        if (err == 0) {
            s->size = (s32)(bufSize & ~(u32)(kSector - 1));
            s->maxFrame = maxFrame;
            s->bufEnd = s->buf + s->size;
            s->file = 0;
            s->startOffset = 0;
            s->openPending = 0;
            memset(s->buf, 0, s->size);
            *out = s;
        } else if (s != 0) {
            g_streamerMemory->Free(s, kSrcFile, 0xd6);
        }
    }
    return err;
}
RE_HOOK(0x0051D6FD, Streamer_Create);

// @ 0x0051d815  Streamer_Destroy
void __cdecl Streamer_Destroy(CdStream **ps)
{
    if (ps == 0)
        return;
    CdStream *s = *ps;
    if (s->file != 0) {
        g_streamerFilio->Close(s->file);
        s->file = 0;
    }
    if (s->buf != 0)
        g_streamerMemory->Free(s->buf, kSrcFile, 0xef);
    s->buf = 0;
    if (*ps != 0)
        g_streamerMemory->Free(*ps, kSrcFile, 0xf0);
    *ps = 0;
}
RE_HOOK(0x0051D815, Streamer_Destroy);

// @ 0x0051d8af  Streamer_Reset
void __cdecl Streamer_Reset(CdStream *s)
{
    s->restart = 0;
    s->restartReady = 0;
    s->writePos = s->buf;
    s->readPos = s->buf;
    s->lastFrame = 0;
    s->skip = 0;
    if (s->file != 0) {
        g_streamerFilio->Close(s->file);
        s->file = 0;
    }
    s->busy = 0;
}
RE_HOOK(0x0051D8AF, Streamer_Reset);

// @ 0x0051db85  Streamer_OpenPending
// Returns 0 when a pending source was opened, -1 when none was pending, -2 when the swap
// callback gave up (or there is none) after a failed open.
s32 __cdecl Streamer_OpenPending(CdStream *s)
{
    if (s->openPending == 0)
        return -1;
    if (s->name[0] != '\0') {
        void *h;
        while ((h = g_streamerFilio->Open(s->name, "rb")) == 0) {
            if (s->swapFn == 0 || s->swapFn(1, s->name) != 0) {
                s->openPending = 0;
                return -2;
            }
        }
        if (s->file != 0) {
            g_streamerFilio->Close(s->file);
            s->file = 0;
        }
        s->file = h;
        g_streamerFilio->Seek(s->file, 0, 2);
        s->fileLen = g_streamerFilio->Tell(s->file);
    }
    // Reads start on a sector boundary; the first frame skips the remainder.
    g_streamerFilio->Seek(s->file, (s32)((u32)s->startOffset & ~(u32)(kSector - 1)), 0);
    s->filePos = (s32)((u32)s->startOffset & ~(u32)(kSector - 1));
    s->busy++;
    s->restartPos = s->writePos;
    s->skip = (s32)((u32)s->startOffset & (kSector - 1));
    s->restart = 1;
    s->restartReady = 0;
    s->busy--;
    s->openPending = 0;
    return 0;
}
RE_HOOK(0x0051DB85, Streamer_OpenPending);

// @ 0x0051d92b  Streamer_Pump
// Fills the free part of the ring with whole sectors: at most maxFrame bytes right after an open,
// else at most maxBytes. One sector stays free between writer and reader.
// Quirk: filePos advances by the requested amount, not the clamped one, at end of file.
void __cdecl Streamer_Pump(CdStream *s, s32 maxBytes)
{
    s32 opened = Streamer_OpenPending(s);
    if (s->file == 0 || s->filePos >= s->fileLen)
        return;

    u32 n;
    if (s->writePos < s->readPos || s->readPos == s->buf) {
        if (s->readPos == s->buf && (u32)(s->bufEnd - s->writePos) > kSector) {
            n = (u32)(s->bufEnd - s->writePos) - kSector;
        } else {
            n = ((u32)(s->readPos - s->writePos) - kSector) & ~(u32)(kSector - 1);
            if ((s32)n < kSector)
                return;
        }
    } else {
        n = (u32)(s->bufEnd - s->writePos);
    }
    if (opened == 0) {
        if (s->maxFrame < (s32)n)
            n = (u32)s->maxFrame;
    } else if (maxBytes < (s32)n) {
        n = (u32)maxBytes;
    }

    u32 want = ((s32)n <= s->fileLen - s->filePos) ? n : (u32)(s->fileLen - s->filePos);
    u32 got = (u32)g_streamerFilio->Read(s->file, s->writePos, (s32)want);
    if (got == want) {
        s->filePos += (s32)n;
        u8 *w = s->writePos + n;
        if (s->bufEnd <= w)
            w -= s->size;
        s->writePos = w;
        if (s->restart != 0)
            s->restartReady = 1;
    } else {
        // Read error (e.g. CD removed): rewind to the last good position and report.
        g_streamerFilio->Seek(s->file, s->filePos, 0);
        if (s->swapFn != 0)
            s->swapFn(0, 0);
    }
}
RE_HOOK(0x0051D92B, Streamer_Pump);

// @ 0x0051db06  Streamer_SetSource
// name == 0 keeps the current file and only seeks. Checks that the file opens (the real open
// happens in the next Pump); -1 if it does not.
s32 __cdecl Streamer_SetSource(CdStream *s, const char *name, s32 startOffset)
{
    if (name == 0) {
        s->name[0] = '\0';
    } else {
        void *h = g_streamerFilio->Open(name, "rb");
        if (h == 0)
            return -1;
        g_streamerFilio->Close(h);
        strcpy(s->name, name);
    }
    s->startOffset = startOffset;
    s->openPending = 1;
    return 0;
}
RE_HOOK(0x0051DB06, Streamer_SetSource);

// @ 0x0051dd1a  Streamer_IsRestartReady
s32 __cdecl Streamer_IsRestartReady(CdStream *s)
{
    return s->restartReady != 0 && s->restart != 0;
}
RE_HOOK(0x0051DD1A, Streamer_IsRestartReady);

// @ 0x0051deff  Streamer_AckRestart
s32 __cdecl Streamer_AckRestart(CdStream *s)
{
    if (s->restart == 0)
        return -1;
    s->restart = 0;
    s->restartReady = 0;
    s->readPos = s->restartPos;
    s->lastFrame = 0;
    return 0;
}
RE_HOOK(0x0051DEFF, Streamer_AckRestart);

// @ 0x0051df47  Streamer_HasData
s32 __cdecl Streamer_HasData(CdStream *s, s32 size)
{
    if (s->writePos < s->readPos) {
        if (s->readPos + size <= s->writePos + s->size)
            return 1;
    } else if (s->readPos + size <= s->writePos) {
        return 1;
    }
    return 0;
}
RE_HOOK(0x0051DF47, Streamer_HasData);

// @ 0x0051dd4f  Streamer_GetFrame
// Releases the previous frame, then returns a pointer to size contiguous bytes.
// (u8*)-1: no stream / busy / not buffered yet (call again after Pump); 0: a restart was
// acknowledged; (u8*)-2: size > maxFrame. size < 0 rewinds to the restart point.
// The previous frame is released only once per successful frame (g_streamerFrameReleased).
u8 *__cdecl Streamer_GetFrame(CdStream *s, s32 size)
{
    if (s->busy != 0 || s->file == 0)
        return (u8 *)-1;
    if (s->maxFrame < size) {
        g_streamerHost->Error("File Streamer:  Invalid frame size %ld", size);
        return (u8 *)-2;
    }
    if (g_streamerFrameReleased == 0) {
        s->readPos += s->lastFrame;
        s->lastFrame = 0;
        if (s->bufEnd <= s->readPos)
            s->readPos -= s->size;
        g_streamerFrameReleased = 1;
    }
    if (size < 0) {
        if (s->restart != 0) {
            s->readPos = s->restartPos;
            s->lastFrame = 0;
        }
        g_streamerFrameReleased = 0;
        return (u8 *)-1;
    }
    if (s->restart != 0) {
        Streamer_AckRestart(s);
        g_streamerFrameReleased = 0;
        return 0;
    }
    if (s->skip != 0)
        size += s->skip;
    if (!Streamer_HasData(s, size))
        return (u8 *)-1;
    g_streamerFrameReleased = 0;
    s->lastFrame = size;
    s32 wrapped = (s32)((s->readPos + size) - s->bufEnd);
    if (wrapped > 0)
        memcpy(s->bufEnd, s->buf, wrapped); // make the frame contiguous in the slack area
    if (s->skip != 0) {
        u8 *p = s->readPos + s->skip;
        s->skip = 0;
        return p;
    }
    return s->readPos;
}
RE_HOOK(0x0051DD4F, Streamer_GetFrame);

// @ 0x0051df9f  Streamer_GetFillPercent
// 100 when there is no file or the file is read up to its last sector.
s32 __cdecl Streamer_GetFillPercent(CdStream *s)
{
    if (s->file == 0)
        return 100;
    if (s->filePos >= s->fileLen - kSector)
        return 100;
    if (s->writePos < s->readPos)
        return (s32)(((s->writePos - s->readPos) + s->size) * 100) / s->size;
    return (s32)((s->writePos - s->readPos) * 100) / s->size;
}
RE_HOOK(0x0051DF9F, Streamer_GetFillPercent);

RE_VAR_DATA(0x00634250, 0x10, LecModule, g_streamerModule,
{
    (void*)Streamer_Register, (void*)Streamer_Unregister, (void*)Streamer_Startup, (void*)Streamer_Shutdown,
});

RE_VAR_DATA(0x00634260, 0x20, StreamerVtbl, g_streamerVtbl,
{
    (void*)Streamer_Create, (void*)Streamer_Destroy, (void*)Streamer_SetSource, (void*)Streamer_IsRestartReady,
    (void*)Streamer_Pump, (void*)Streamer_GetFrame, (void*)Streamer_Reset, (void*)Streamer_GetFillPercent,
});
