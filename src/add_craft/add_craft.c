// src/add_craft/add_craft.c (D:\Scoundrel\Code\RoguePC\src\add_craft\add_craft.c, from the assert string).
// The funcmap puts 004d9d7d (Player_GetObjId, kept in src/world/world_water.c) and 004d9d92 here.
#include "re/hook.h"
#include "audio/gsys_decl.h"
#include "platform/base.h"

#include <string.h>

static u32 Rd32(const u8 *p) { u32 v; memcpy(&v, p, 4); return v; }
static u16 Rd16(const u8 *p) { u16 v; memcpy(&v, p, 2); return v; }

// @ 0x004d9d92  loads the resource "koelsch_HMT" (group 1, the hidden craft's model) and validates its table:
// offset 4 holds the byte offset (multiple of 4, within the resource) of a u16 count (at most 0x28) followed by
// that many 0x34 byte records whose words at +4 and +0x28 must be non-zero, multiples of 4 and within the
// resource. Returns `a` when the table is sound, else 0. The buffer is freed again; nothing is kept.
// Quirks kept: the record scan only tests the start offset against the size (a record may reach past the end and
// is read there); a failed allocation hits the assert (data != NULL) and carries on with the NULL buffer.
s32 __cdecl AddCraft_LoadKoelsch(s32 a)
{
#ifdef RE_V10
    return 0;
#else
    s32 result = 0;
    u32 size = gsys_GetResourceLength(1, "koelsch_HMT");
    u8 *data = gsys_malloc(size, 0);
    if (data == 0)
        gsys_AssertFail("data != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\add_craft\\add_craft.c", 0x382);
    int slot = gsys_LoadResource(g_GameThreadId, 0, 1, "koelsch_HMT", 0);
    gsys_GetData(g_GameThreadId, 0, slot, 0, size, data);
    gsys_UnloadResource(g_GameThreadId, slot);
    u32 off = Rd32(data + 4);
    if (off <= size && (off & 3) == 0) {
        u16 count = Rd16(data + off);
        if (count < 0x29) {
            u16 i = 0;
            for (; i < count && off < size; off += 0x34) {
                u32 first = Rd32(data + off + 4);
                if (first == 0 || (first & 3) != 0 || first > size)
                    break;
                u32 second = Rd32(data + off + 0x28);
                if (second == 0 || (second & 3) != 0 || second > size)
                    break;
                i++;
            }
            if (i == count)
                result = a;
        }
    }
    gsys_free(data);
    return result;
#endif
}
RE_HOOK(0x004D9D92, AddCraft_LoadKoelsch);
