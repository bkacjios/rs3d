// INSANE image bank "IMAGEBANK=insane" (Libs/insane/source/RESOURCE/Image.c,
// original path F:\btm\INSANE\source\RESOURCE\Image.c).
//
// A bank stores many images packed in memory (RLE, or raw copies when bank flag 1 is set) and keeps a
// few unpacked InsaneBitmaps as an LRU cache. ImageBank_Lock returns a bitmap holding one image.
// Memory layout of a bank: ImageBank header (0x20), slots[slotCount] (0x10 each), entries[capacity]
// (0x14 each); capacity = count + 10 spare entries.

#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/window/bitdraw.h" // Rle_Encode

static const char kSrcFile[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";

// ---- original globals -------------------------------------------------------------------------
RE_VAR(0x006CF650, MemoryVtbl *, g_ibMemory);
RE_VAR_DEF(0x006CF650, 0x4, MemoryVtbl *, g_ibMemory);
RE_VAR(0x006CF654, BitmapVtbl *, g_ibBitmap);  // "BITMAP.storage"
RE_VAR_DEF(0x006CF654, 0x4, BitmapVtbl *, g_ibBitmap);
RE_VAR(0x006CF658, LecShareHost *, g_ibHost);
RE_VAR_DEF(0x006CF658, 0x4, LecShareHost *, g_ibHost);
RE_VAR(0x006CF65C, void *, g_ibHostParam);
RE_VAR_DEF(0x006CF65C, 0x4, void *, g_ibHostParam);

RE_VAR(0x00639618, void *[4], g_ibModuleTable);  // LECMODULE=insane_imagebank
RE_VAR(0x00639628, void *[8], g_ibTable);  // IMAGEBANK=insane (ImageBankVtbl)
#define kNameModule         RE_ARRAY(0x00639648, char)             // "LECMODULE=insane_imagebank"
#define kNameImageBank      RE_ARRAY(0x00639664, char)             // "IMAGEBANK=insane"

enum { kSpareEntries = 10, kErrNoMemory = -0x65 };
enum { kStoreRle = 2, kStoreRaw = 3 };
enum { kLockLoad = 1, kLockDirty = 2, kLockKeep = 4 };

void __cdecl Mem_Set(void *dst, u8 value, u32 n);           // memory/memory.c
void __cdecl Mem_Copy(void *dst, const void *src, u32 n);   // memory/memory.c
void __cdecl Rle_Decode(u8 *dst, const u8 *src, s32 n);     // memory/memory.c
RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_Clear, (InsaneBitmap *bm, u32 color));
RE_FUNC(0x005A2850, void *, __cdecl, game_memmove, (void *dst, const void *src, u32 n));

s32 __cdecl ImageBank_StoreSlot(ImageBankSlot *slot, ImageBankEntry *entry, u32 bankFlags);
void __cdecl ImageBank_LoadSlot(ImageBankSlot *slot, ImageBankEntry *entry);

static u32 BankSize(s32 capacity, s32 slots)
{
    return capacity * sizeof(ImageBankEntry) + sizeof(ImageBank) + 4 /* unused */ + slots * sizeof(ImageBankSlot);
}

// Re-points slots/entries after the bank block moved.
static void FixPointers(ImageBank *b)
{
    b->slots = (ImageBankSlot *)(b + 1);
    b->entries = (ImageBankEntry *)(b->slots + b->slotCount);
}

// @ 0x005515d0  ImageBank_Register
s32 __cdecl ImageBank_Register(LecShareHost *host, void *param)
{
    g_ibHost = host;
    g_ibHostParam = param;
    host->Publish(kNameModule, g_ibModuleTable);
    g_ibHost->Publish(kNameImageBank, g_ibTable);
    return 0;
}
RE_HOOK(0x005515D0, ImageBank_Register);

// @ 0x00551611  ImageBank_Unregister
void __cdecl ImageBank_Unregister(void)
{
    g_ibHost->Unpublish("IMAGEBANK=insane");
    g_ibHost->Unpublish("LECMODULE=insane_imagebank");
}
RE_HOOK(0x00551611, ImageBank_Unregister);

// @ 0x00551637  ImageBank_Startup
s32 __cdecl ImageBank_Startup(void)
{
    g_ibBitmap = (BitmapVtbl *)g_ibHost->Acquire("BITMAP.storage", (const char *)g_ibHostParam);
    g_ibMemory = (MemoryVtbl *)g_ibHost->Acquire("MEMORY.workspace", (const char *)g_ibHostParam);
    if (!g_ibBitmap) {
        g_ibHost->Error("ImageBank Module: Cannot allocate bitmap services.");
        return -1;
    }
    if (!g_ibMemory) {
        g_ibHost->Error("ImageBank Module: Cannot allocate memory services.");
        return -1;
    }
    return 0;
}
RE_HOOK(0x00551637, ImageBank_Startup);

// @ 0x005516b4  ImageBank_Shutdown
void __cdecl ImageBank_Shutdown(void)
{
    g_ibHost->Release(g_ibBitmap);
    g_ibHost->Release(g_ibMemory);
}
RE_HOOK(0x005516B4, ImageBank_Shutdown);

// @ 0x005516dd  ImageBank_Create
s32 __cdecl ImageBank_Create(ImageBank **bank, s32 width, s32 height, s32 count, s32 slots, s32 bitmapType,
                             u32 flags)
{
    if ((flags & 1) && slots < count)
        slots = count; // raw banks keep every image unpacked
    u32 size = BankSize(count + kSpareEntries, slots);
    ImageBank *b = (ImageBank *)g_ibMemory->Alloc(size, kSrcFile, 0xD4);
    if (!b)
        return kErrNoMemory;
    Mem_Set(b, 0, size);
    b->capacity = count + kSpareEntries;
    b->count = count;
    b->slotCount = slots;
    b->bitmapType = bitmapType;
    FixPointers(b);
    b->flags = flags;
    for (s32 i = 0; i < count; i++) {
        b->entries[i].width = width;
        b->entries[i].height = height;
        b->entries[i].storage = 0;
        b->entries[i].data = 0;
    }
    for (s32 i = 0; i < slots; i++) {
        b->slots[i].flags = 0;
        b->slots[i].entry = -1;
        b->slots[i].bitmap = 0;
    }
    *bank = b;
    return 0;
}
RE_HOOK(0x005516DD, ImageBank_Create);

// @ 0x0055187c  ImageBank_Destroy
void __cdecl ImageBank_Destroy(ImageBank **bank)
{
    ImageBank *b = *bank;
    if (!b)
        return;
    for (s32 i = 0; i < b->count; i++) {
        if (b->entries[i].data) {
            g_ibMemory->Free(b->entries[i].data, kSrcFile, 0x10B);
            b->entries[i].data = 0;
        }
    }
    for (s32 i = 0; i < b->slotCount; i++) {
        if (b->slots[i].bitmap)
            g_ibBitmap->Free(&b->slots[i].bitmap);
    }
    g_ibMemory->Free(b, kSrcFile, 0x116);
    *bank = 0;
}
RE_HOOK(0x0055187C, ImageBank_Destroy);

// @ 0x00551992  ImageBank_Insert
// Inserts n empty images of width x height before index at. Returns 0, or -1 when the block cannot grow.
s32 __cdecl ImageBank_Insert(ImageBank **bank, s32 at, s32 n, s32 width, s32 height)
{
    ImageBank *b = *bank;
    if (b->capacity < b->count + n) {
        b = (ImageBank *)g_ibMemory->Realloc(b, BankSize(b->count + kSpareEntries + n, b->slotCount), kSrcFile,
                                             300);
        if (!b)
            return -1;
        b->capacity = b->count + kSpareEntries + n;
        FixPointers(b);
        *bank = b;
    }
    game_memmove(&b->entries[at + n], &b->entries[at], (b->count - at) * sizeof(ImageBankEntry));
    memset(&b->entries[at], 0, n * sizeof(ImageBankEntry));
    b->count += n;
    for (s32 i = 0; i < n; i++) {
        b->entries[at + i].data = 0;
        b->entries[at + i].width = width;
        b->entries[at + i].height = height;
        b->entries[at + i].storage = 0;
    }
    for (s32 i = 0; i < b->slotCount; i++)
        if (at <= b->slots[i].entry)
            b->slots[i].entry += n;
    return 0;
}
RE_HOOK(0x00551992, ImageBank_Insert);

// @ 0x00551b84  ImageBank_Delete
s32 __cdecl ImageBank_Delete(ImageBank **bank, s32 at, s32 n)
{
    ImageBank *b = *bank;
    if (b->count < at + n)
        n = b->count - at;
    if (n > 0) {
        if (b->count - n < b->capacity - 20) {
            // Shrink the block (frees the deleted images' data first).
            for (s32 i = 0; i < n; i++) {
                ImageBankEntry *e = &b->entries[at + i];
                if (e->data) {
                    g_ibMemory->Free(e->data, kSrcFile, 0x163);
                    e->data = 0;
                }
            }
            b = (ImageBank *)g_ibMemory->Realloc(b, BankSize(b->count - n + kSpareEntries, b->slotCount), kSrcFile,
                                                 0x168);
            if (!b)
                return -1;
            b->capacity = b->count - n + kSpareEntries;
            FixPointers(b);
            *bank = b;
        }
        // Quirk: without the shrink, the deleted images' data blocks are not freed (leak).
        game_memmove(&b->entries[at], &b->entries[at + n], (b->count - at - n) * sizeof(ImageBankEntry));
        b->count -= n;
    }
    for (s32 i = 0; i < b->slotCount; i++) {
        ImageBankSlot *s = &b->slots[i];
        if (at <= s->entry) {
            if (s->entry < at + n) {
                s->flags = 0;
                s->entry = -1;
            } else {
                s->entry -= n;
            }
        }
    }
    return 0;
}
RE_HOOK(0x00551B84, ImageBank_Delete);

// @ 0x00551dd8  ImageBank_GetWidth
s32 __cdecl ImageBank_GetWidth(ImageBank *bank, s32 index) { return bank->entries[index].width; }
RE_HOOK(0x00551DD8, ImageBank_GetWidth);

// @ 0x00551df5  ImageBank_GetHeight
s32 __cdecl ImageBank_GetHeight(ImageBank *bank, s32 index) { return bank->entries[index].height; }
RE_HOOK(0x00551DF5, ImageBank_GetHeight);

// @ 0x00551e13  ImageBank_GetCount
s32 __cdecl ImageBank_GetCount(ImageBank *bank) { return bank->count; }
RE_HOOK(0x00551E13, ImageBank_GetCount);

// @ 0x00551e27  ImageBank_Lock
// flags: 1 unpack the image into the bitmap, 2 mark dirty (packed back on eviction), 4 keep.
InsaneBitmap *__cdecl ImageBank_Lock(ImageBank *bank, s32 index, u32 flags)
{
    for (s32 i = 0; i < bank->slotCount; i++)
        bank->slots[i].age++;

    // Already cached?
    for (s32 i = 0; i < bank->slotCount; i++) {
        ImageBankSlot *s = &bank->slots[i];
        if (index != s->entry || s->bitmap == 0)
            continue;
        if ((s->flags & kLockKeep) == 0) {
            if (flags & kLockLoad)
                ImageBank_LoadSlot(s, &bank->entries[index]);
        } else if ((s->flags & kLockDirty) && (flags & kLockKeep) == 0) {
            if (ImageBank_StoreSlot(s, &bank->entries[s->entry], bank->flags) != 0)
                return 0;
            s->flags &= ~kLockDirty;
        }
        s->age = 0;
        s->flags = (flags & (kLockDirty | kLockKeep)) | (s->flags & kLockDirty);
        return s->bitmap;
    }

    // Evict the oldest slot.
    s32 oldest = 0;
    for (s32 i = 1; i < bank->slotCount; i++)
        if (bank->slots[oldest].age < bank->slots[i].age)
            oldest = i;
    ImageBankSlot *s = &bank->slots[oldest];
    if (s->bitmap && (s->flags & kLockDirty) &&
        ImageBank_StoreSlot(s, &bank->entries[s->entry], bank->flags) != 0)
        return 0;

    ImageBankEntry *e = &bank->entries[index];
    if (s->bitmap && (s->bitmap->width != e->width || s->bitmap->height != e->height))
        g_ibBitmap->Free(&s->bitmap);
    if (s->bitmap == 0 && g_ibBitmap->Create(&s->bitmap, e->width, e->height, bank->bitmapType) != 0)
        return 0;
    if (flags & kLockLoad)
        ImageBank_LoadSlot(s, e);
    s->entry = index;
    s->age = 0;
    s->flags = flags & (kLockDirty | kLockKeep);
    return s->bitmap;
}
RE_HOOK(0x00551E27, ImageBank_Lock);

// @ 0x00552204  ImageBank_StoreSlot
// Packs the slot's bitmap into the entry. bankFlags & 1: raw copy; else RLE (the buffer is allocated
// with 100 bytes of slack and shrunk to the packed size).
s32 __cdecl ImageBank_StoreSlot(ImageBankSlot *slot, ImageBankEntry *entry, u32 bankFlags)
{
    s32 bytes = slot->bitmap->pitch * slot->bitmap->height;
    if (entry->data) {
        g_ibMemory->Free(entry->data, kSrcFile, 0x218);
        entry->data = 0;
    }
    if (bankFlags & 1) {
        entry->data = g_ibMemory->Alloc(bytes, kSrcFile, 0x221);
        if (!entry->data)
            return -1;
        Mem_Copy(entry->data, slot->bitmap->bits, bytes);
        entry->dataSize = bytes;
        entry->storage = kStoreRaw;
        return 0;
    }
    entry->data = g_ibMemory->Alloc(bytes + 100, kSrcFile, 0x22D);
    if (!entry->data)
        return -1;
    entry->dataSize = Rle_Encode(entry->data, slot->bitmap->bits, bytes, bytes);
    if (entry->dataSize != 0) {
        entry->storage = kStoreRle;
        entry->data = g_ibMemory->Realloc(entry->data, entry->dataSize, kSrcFile, 0x237);
        if (entry->data)
            return 0;
    }
    return 0; // quirk: a failed encode or shrink still reports success
}
RE_HOOK(0x00552204, ImageBank_StoreSlot);

// @ 0x00552380  ImageBank_LoadSlot
void __cdecl ImageBank_LoadSlot(ImageBankSlot *slot, ImageBankEntry *entry)
{
    s32 bytes = slot->bitmap->pitch * slot->bitmap->height;
    if (entry->storage == kStoreRle) {
        if (entry->data)
            Rle_Decode(slot->bitmap->bits, (const u8 *)entry->data, bytes);
    } else if (entry->storage == kStoreRaw) {
        if (entry->data)
            Mem_Copy(slot->bitmap->bits, entry->data, bytes);
    } else {
        Bitmap_Clear(slot->bitmap, 0);
    }
}
RE_HOOK(0x00552380, ImageBank_LoadSlot);

RE_VAR_DATA(0x00639618, 0x10, void *[4], g_ibModuleTable,
{
    (void*)ImageBank_Register, (void*)ImageBank_Unregister, (void*)ImageBank_Startup, (void*)ImageBank_Shutdown,
});

RE_VAR_DATA(0x00639628, 0x20, void *[8], g_ibTable,
{
    (void*)ImageBank_Create, (void*)ImageBank_Destroy, (void*)ImageBank_Insert, (void*)ImageBank_Delete,
    (void*)ImageBank_GetWidth, (void*)ImageBank_GetHeight, (void*)ImageBank_GetCount, (void*)ImageBank_Lock,
});
