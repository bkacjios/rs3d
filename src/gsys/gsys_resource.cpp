// gsys resource manager, part 1: set-up and the data (resource) thread.
// DATA.HDR directory + DATA.DAT payload; requests are messages to a dedicated thread
// which runs up to 8 jobs (load, unload, get-data), copying at most 4 KB per pass.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "platform/base.h"
#include "platform/gsys.h"

#include <windows.h>

#define g_ResCacheSize   RE_GLOBAL(0x006DEDF0, u32)
#define g_ResSlots       RE_ARRAY(0x006DEDF8, GsysResSlot)   // 16 (index 16 is read by a quirk, see DoLoad)
#define g_ResJobs        RE_ARRAY(0x006DEF78, GsysResJob)    // 8
#define g_ResRootDir     RE_GLOBAL(0x006DF138, GsysResEntry*)
#define g_ResCache       RE_GLOBAL(0x006DF13C, void*)
#define g_ResCS          RE_GLOBAL(0x006DF140, CRITICAL_SECTION)
#define g_ResFreeJobs    RE_GLOBAL(0x006DF158, u32)
#define g_ResDataFile    RE_GLOBAL(0x006DF15C, GsysFile*)
#define g_ResCacheSize2  RE_GLOBAL(0x006DF160, u32)
#define g_ResCurJob      RE_GLOBAL(0x006DF164, u32)
#define g_ResFreeRequests RE_GLOBAL(0x006DF168, u32)
#define g_ResRootCount   RE_GLOBAL(0x006DF2B0, u32)
#define g_ResHeader      RE_GLOBAL(0x006DF2B4, GsysResEntry*)
#define g_ResGroups      RE_ARRAY(0x006DF2B8, GsysResGroup)  // 4
#define g_ResThreadId    RE_GLOBAL(0x006DF3EC, u32)
#define g_ResJobRing     RE_GLOBAL(0x006DF3F0, u32)
#define g_ResRequestRing RE_GLOBAL(0x006DF3F4, u32)
#define g_ResHeaderSize  RE_GLOBAL(0x006DF3F8, u32)
#define g_ResUnused      RE_GLOBAL(0x006DF3FC, u32)

RE_FUNC(0x00588F60, int,   __cdecl,   gsys_ErrorPrintf, (const char* fmt, ...));
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void,  __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x00588FC0, u8,    __cdecl,   gsys_InitArena, (void* mem, u32 size));
RE_FUNC(0x00589070, void*, __cdecl,   gsys_ArenaAlloc, (u32 size, void* owner));
RE_FUNC(0x00589110, void,  __cdecl,   gsys_ArenaFree, (void* ptr));
RE_FUNC(0x005887D0, u32,   __stdcall, gsys_CreateThread, (u16 msgSlots, u32 stackSize, u8 priority, void* proc));
RE_FUNC(0x005889E0, u8,    __stdcall, gsys_StartThread, (u32 id));
RE_FUNC(0x00588A70, u8,    __stdcall, gsys_DeleteThread, (u32 id));
RE_FUNC(0x00588DF0, GsysMsg*, __stdcall, gsys_WaitMsg, (u32 id));
RE_FUNC(0x00588D30, GsysMsg*, __stdcall, gsys_GetMsg, (u32 id));
RE_FUNC(0x00588B90, u8,    __stdcall, gsys_SendMsg, (u32 from, u32 to, GsysMsg* msg, u32 flags));
RE_FUNC(0x00588B80, u8,    __stdcall, gsys_Stub_88b80, (u32 unused));
RE_FUNC(0x00587660, void,  __cdecl,   gsys_Nop, ());
RE_FUNC(0x00584B10, u8,    __cdecl,   gsys_IsMemoryInitialized, ());
RE_FUNC(0x00588F50, u8,    __cdecl,   gsys_AreThreadsInitialized, ());
RE_FUNC(0x00589A30, u8,    __cdecl,   gsys_IsFileSystemInitialized, ());
RE_FUNC(0x00589280, GsysFile*, __stdcall, gsys_fopen, (const char* name, const char* mode));
RE_FUNC(0x00589980, u32,   __stdcall, gsys_filelength, (GsysFile* f));
RE_FUNC(0x00589680, u8,    __stdcall, gsys_fclose, (GsysFile* f));
RE_FUNC(0x00589740, u8,    __stdcall, gsys_fseek, (GsysFile* f, s32 offset, s32 whence));
RE_FUNC(0x00589840, u32,   __stdcall, gsys_fread, (void* buf, u32 size, u32 count, GsysFile* f));
RE_FUNC(0x00586B90, s32,   __stdcall, gsys_RegisterResource_, (const char* name));
RE_FUNC(0x00586D40, u8,    __stdcall, gsys_UnregisterResource_, (s32 group));

// 005869b0: next free job ring index, -1 if all 8 are busy.
int __cdecl gsys_AllocJob()
{
    if (g_ResFreeJobs == 0) {
        gsys_ErrorPrintf("_gsys_AllocJob(): No more free data jobs!\n");
        return -1;
    }
    u32 idx = g_ResJobRing;
    g_ResJobRing = (idx + 1) & 7;
    g_ResFreeJobs--;
    return (int)idx;
}
RE_HOOK(0x005869B0, gsys_AllocJob);

// 005868e0: turn a request message into a job.
u8 __cdecl resthread_EvalMsg(GsysResRequest* msg)
{
    u16 id = msg->hdr.id;
    if (id < 0x8000 || id > 0x80ff) {
        gsys_ErrorPrintf("EvalMsg(): Misrouted message (id: %04x)!\n", id);
        return 0;
    }
    int j = gsys_AllocJob();
    if (j == -1) {
        gsys_ErrorPrintf("EvalMsg(): No free jobs!\n");
        return 0;
    }
    GsysResJob* job = &g_ResJobs[j];
    job->active = 1;
    job->unk_02 = 0;
    job->req = msg;
    switch (id & 0xff) {
    case 0: job->type = 0; break;
    case 1: job->type = 1; break;
    case 2:
        job->type = 2;
        job->flags = 0;
        job->src = nullptr;
        break;
    default:
        gsys_ErrorPrintf("EvalMsg(): Illegal message (id: %04x)!\n", id);
        break;
    }
    return 1;
}
RE_HOOK(0x005868E0, resthread_EvalMsg);

// 005864c0: load job. Always "done" (returns 1); *outSlot is the slot or -1 on error.
// Quirk kept: with all 16 slots busy the "free" test reads index 16, which overlaps
// g_ResJobs[0] (its type byte), exactly as the original does.
u8 __cdecl resthread_DoLoad(s32* outSlot)
{
    u32 cur = g_ResCurJob;
    int i = 0;
    while (i < 16 && g_ResSlots[i].used != 0)
        i++;
    GsysResSlot* slot = &g_ResSlots[i];
    if (slot->used != 0) {
        gsys_ErrorPrintf("gsys_LoadResource(): Out of resource handles!\n");
        *outSlot = -1;
        return 1;
    }
    slot->used = 1;
    GsysResRequest* req = g_ResJobs[cur].req;
    slot->entry = reinterpret_cast<GsysResEntry*>(req->arg0);
    slot->flags = (u16)req->arg2;
    slot->unk_08 = 0;
    slot->group = req->arg1;
    slot->data = nullptr;
    *outSlot = i;
    void** owner = &slot->data;

    if ((slot->flags & 1) == 0 && (slot->entry->flags & GSYS_RES_PRELOAD) == 0)
        return 1;                                   // nothing to cache now

    GsysResEntry* e = slot->entry;
    u32 baseOffset = g_ResGroups[slot->group].baseOffset;
    u32 len;
    bool compressed = false;
    if (e->flags & GSYS_RES_STORED) {
        len = e->packedSize;
    } else {
        len = e->size;
        compressed = (e->packedSize != -1);
    }

    if (compressed) {
        u32 packed = (u32)e->packedSize;
        u8* mem = (u8*)gsys_ArenaAlloc(len + 0x40, owner);
        *owner = mem;
        if (mem == nullptr) {
            gsys_ErrorPrintf("RESMGR.LoadResource(): Cache exhausted!\n");
            *outSlot = -1;
            return 1;
        }
        if (!gsys_fseek(g_ResDataFile, baseOffset + e->offset, 0)) {
            gsys_ErrorPrintf("gsys_LoadResource(): Error seeking in resource!\n");
            *outSlot = -1;
            return 1;
        }
        void* dst = (void*)(((u32)(mem + (len - packed) + 0x40)) & 0xfffffff8);
        if (gsys_fread(dst, 1, packed, g_ResDataFile) != packed) {
            gsys_ErrorPrintf("gsys_LoadResource(): Error loading resource!\n");
            *outSlot = -1;
            return 1;
        }
        gsys_ErrorPrintf("gsys_LoadResource(): Compressed resources are no longer supported!\n");
        *outSlot = -1;
        return 1;
    }

    *owner = gsys_ArenaAlloc(len, owner);
    if (*owner == nullptr) {
        gsys_ErrorPrintf("gsys_LoadResource(): Cache exhausted!\n");
        *outSlot = -1;
        return 1;
    }
    if (!gsys_fseek(g_ResDataFile, baseOffset + e->offset, 0)) {
        gsys_ErrorPrintf("gsys_LoadResource(): Error seeking in resource!\n");
        *outSlot = -1;
        return 1;
    }
    if (gsys_fread(*owner, 1, len, g_ResDataFile) != len) {
        gsys_ErrorPrintf("gsys_LoadResource(): Error loading resource!\n");
        *outSlot = -1;
    }
    return 1;
}
RE_HOOK(0x005864C0, resthread_DoLoad);

// 005866d0: unload job.
u8 __cdecl resthread_DoUnload()
{
    u32 idx = g_ResJobs[g_ResCurJob].req->arg0;
    if (idx >= 0x10) {
        gsys_ErrorPrintf("gsys_UnloadResource(): Illegal resource id %d!\n", idx);
        return 1;
    }
    GsysResSlot* slot = &g_ResSlots[idx];
    if (slot->used == 0) {
        gsys_ErrorPrintf("gsys_UnloadResource(): Resource %d not used!\n", idx);
        return 1;
    }
    if (slot->data != nullptr) {
        gsys_ArenaFree(slot->data);
        gsys_Nop();
    }
    slot->used = 0;
    return 1;
}
RE_HOOK(0x005866D0, resthread_DoUnload);

// 00586750: get-data job. Returns 1 when finished (*error = 1 on failure), 0 while a cached
// copy is still being transferred (4 KB per call).
u8 __cdecl resthread_DoGetData(u8* error)
{
    u32 cur = g_ResCurJob;
    GsysResJob* job = &g_ResJobs[cur];
    GsysResRequest* req = job->req;
    GsysResSlot* slot = &g_ResSlots[req->arg0];
    *error = 0;

    if (slot->data == nullptr) {
        GsysResEntry* e = slot->entry;
        if (e->packedSize != -1 && (e->flags & GSYS_RES_STORED) == 0) {
            gsys_ErrorPrintf("gsys_GetData(): Compressed resources are no longer supported!\n");
            *error = 1;
            return 1;
        }
        if (!gsys_fseek(g_ResDataFile, g_ResGroups[slot->group].baseOffset + req->arg1 + e->offset, 0)) {
            gsys_ErrorPrintf("gsys_GetData(): Error seeking in resource!\n");
            *error = 1;
            return 1;
        }
        if (gsys_fread(req->arg3, 1, req->arg2, g_ResDataFile) != req->arg2) {
            gsys_ErrorPrintf("gsys_GetData(): Error reading resource!\n");
            *error = 1;
            return 1;
        }
        return 1;
    }

    if ((job->flags & 0x200) == 0) {
        job->flags |= 0x200;
        job->src = (u8*)slot->data + job->req->arg1;
        job->dst = (u8*)job->req->arg3;
        job->remaining = job->req->arg2;
    }
    u32 n = job->remaining;
    if (n >= 0x1000)
        n = 0x1000;
    job->chunk = n;
    memcpy(job->dst, job->src, n);
    u32 chunk = job->chunk;
    job->src += chunk;
    job->dst += chunk;
    job->remaining -= chunk;
    if (job->remaining != 0)
        return 0;
    job->src = nullptr;
    return 1;
}
RE_HOOK(0x00586750, resthread_DoGetData);

// 00586320: body of the data thread. Waits for a request, then keeps servicing the
// current job (one pass per iteration) while polling for more requests.
u32 __cdecl gsys_ResourceThreadProc(GsysThread* self)
{
    gsys_ErrorPrintf("Data retrieval thread running...\n");
    for (int i = 0; i < 8; i++)
        g_ResJobs[i].active = 0;
    g_ResJobRing = 0;
    g_ResRequestRing = 0;
    g_ResFreeRequests = 8;
    g_ResFreeJobs = 8;
    g_ResCurJob = 0;

    bool busy = false;
    for (;;) {
        if (!busy) {
            resthread_EvalMsg(reinterpret_cast<GsysResRequest*>(gsys_WaitMsg(self->id)));
            busy = true;
            continue;
        }
        GsysResRequest* msg = reinterpret_cast<GsysResRequest*>(gsys_GetMsg(self->id));
        if (msg != nullptr) {
            resthread_EvalMsg(msg);
            busy = true;
        }
        u32 cur = g_ResCurJob;
        GsysResJob* job = &g_ResJobs[cur];
        if (job->active == 1) {
            u8 done = 0;
            s32 slotOut;
            u8 errOut;
            switch (job->type) {
            case 0:
                done = resthread_DoLoad(&slotOut);
                if (done == 1)
                    job->req->reply->result = (u32)slotOut;
                break;
            case 1:
                done = resthread_DoUnload();
                break;
            case 2:
                done = resthread_DoGetData(&errOut);
                if (done == 1) {
                    gsys_free(job->src);
                    job->req->reply->result = errOut;
                }
                break;
            }
            if (done == 1) {
                gsys_SendMsg(g_ResThreadId, job->req->senderThread, job->req->reply, 1);
                g_ResJobs[g_ResCurJob].active = 0;
                g_ResCurJob = (g_ResCurJob + 1) & 7;
                g_ResFreeRequests++;
                g_ResFreeJobs++;
            }
            if (g_ResJobs[g_ResCurJob].active == 0)
                busy = false;
        }
        gsys_Stub_88b80(g_ResThreadId);
    }
}
RE_HOOK(0x00586320, gsys_ResourceThreadProc);

// 00586230: allocate the cache and start the data thread. Returns the thread start result.
u8 __stdcall gsys_SetupResourceManager(u32 cacheSize, u32 unused)
{
    InitializeCriticalSection(&g_ResCS);
    g_ResUnused = unused;
    for (int i = 0; i < 4; i++)
        g_ResGroups[i].used = 0;
    for (int i = 0; i < 16; i++)
        g_ResSlots[i].used = 0;
    g_ResCacheSize2 = cacheSize;
    g_ResCacheSize = cacheSize;
    if (cacheSize != 0) {
        g_ResCache = gsys_malloc(cacheSize, 0x81);
        if (g_ResCache == nullptr) {
            gsys_ErrorPrintf("gsys_SetupResourceManager(): Could not allocate resource cache memory!\n");
            return 0;
        }
    }
    gsys_InitArena(g_ResCache, g_ResCacheSize);
    g_ResRootDir = g_ResHeader;
    g_ResRootCount = g_ResHeaderSize >> 5;
    g_ResThreadId = gsys_CreateThread(8, 0x2000, 0x20, reinterpret_cast<void*>(gsys_ResourceThreadProc));
    if (g_ResThreadId == 0) {
        gsys_ErrorPrintf("gsys_SetupResourceManager(): Cannot create data thread!\n");
        return 0;
    }
    u8 r = gsys_StartThread(g_ResThreadId);
    Sleep(100);
    return r;
}
RE_HOOK(0x00586230, gsys_SetupResourceManager);

// 00586a00: PC set-up: read the directory file into memory, open the data file, start the manager.
u8 __stdcall gsys_SetupPCResourceManager(u32 cacheSize, u32 unused, const char* headerFile, const char* dataFile)
{
    if (!gsys_IsMemoryInitialized()) {
        gsys_ErrorPrintf("gsys_SetupPCResourceManager(): Memory has not been setup yet!\n");
        return 0;
    }
    if (!gsys_AreThreadsInitialized()) {
        gsys_ErrorPrintf("gsys_SetupPCResourceManager(): Threads have not been setup yet!\n");
        return 0;
    }
    if (!gsys_IsFileSystemInitialized()) {
        gsys_ErrorPrintf("gsys_SetupPCResourceManager(): File I/O has not been setup yet!\n");
        return 0;
    }
    GsysFile* hdr = gsys_fopen(headerFile, "rb");
    if (hdr == nullptr) {
        gsys_ErrorPrintf("gsys_SetupPCResourceManager(): Could not open resource directory `%s'!\n", headerFile);
        return 0;
    }
    g_ResHeaderSize = gsys_filelength(hdr);
    g_ResHeader = static_cast<GsysResEntry*>(gsys_malloc(g_ResHeaderSize, 0x81));
    if (g_ResHeader == nullptr) {
        gsys_fclose(hdr);
        gsys_ErrorPrintf("gsys_SetupPCResourceManager(): No memory to load resource directory!\n");
        return 0;
    }
    if (gsys_fread(g_ResHeader, 1, g_ResHeaderSize, hdr) != g_ResHeaderSize) {
        gsys_free(g_ResHeader);
        gsys_fclose(hdr);
        gsys_ErrorPrintf("gsys_SetupPCResourceManager(): Error loading resource directory `%s'!\n", headerFile);
        return 0;
    }
    gsys_fclose(hdr);
    g_ResDataFile = gsys_fopen(dataFile, "rb");
    if (g_ResDataFile == nullptr) {
        gsys_free(g_ResHeader);
        gsys_ErrorPrintf("gsys_SetupPCResourceManager(): Could not find resource file `%s'!\n", dataFile);
        return 0;
    }
    return gsys_SetupResourceManager(cacheSize, unused);
}
RE_HOOK(0x00586A00, gsys_SetupPCResourceManager);

// 00586b50: shutdown (always succeeds).
u8 __cdecl gsys_ShutdownResourceManager()
{
    gsys_UnregisterResource_(-1);
    gsys_Nop();
    u32 thread = g_ResThreadId;
    g_ResUnused = 0;
    gsys_DeleteThread(thread);
    if (g_ResCache != nullptr)
        gsys_free(g_ResCache);
    DeleteCriticalSection(&g_ResCS);
    return 1;
}
RE_HOOK(0x00586B50, gsys_ShutdownResourceManager);
