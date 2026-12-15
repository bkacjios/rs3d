// Lec modules of the PC build: rogue_keyboard (KEYBOARD=rogue) and rogue_memory
// (MEMORY=rogue). 0x004e8920..0x004e8d94 (keyboard), 0x004ea020..0x004ea135 (memory).
// Decompiled from ROGUE SQUADRON.EXE v1.0.
//
// Not done: KbdMod_Update/TranslateKey/GetKeyName/IsKeyDown (key translation tables),
// Mouse/Joy modules, LecMain.
//
// Publish() strips blanks from the name IN PLACE, so the names passed to it must live in
// writable memory: the original strings in the EXE .data are used (never DLL literals).
#include "re/hook.h"
#include "platform/base.h"
#include "platform/input.h"

#include <string.h>

typedef struct LecHost LecHost;
struct LecHost {
    s32 (__cdecl* Publish)(const char* name, void* table);   // +0
    s32 (__cdecl* Unpublish)(const char* name);              // +4
};

RE_FUNC(0x0059F720, void*, __cdecl, game_malloc, (u32 size));
RE_FUNC(0x005A00F0, void, __cdecl, game_free, (void* p));

// ---- keyboard module ----------------------------------------------------
#define g_KbdModHost   RE_GLOBAL(0x00657D10, LecHost*)
#define g_KbdModParam  RE_GLOBAL(0x0065861C, void*)
#define g_KbdRing      RE_ARRAY(0x00657D18, u32)        // 256 pairs {key code, scan code}
#define g_KbdModSource RE_GLOBAL(0x00658618, GsysKeyboardState*)
#define g_KbdKeys      RE_ARRAY(0x00658620, u8)
#define g_KbdRingHead  RE_GLOBAL(0x00658720, s32)
#define g_KbdRingTail  RE_GLOBAL(0x00658724, s32)
#define g_KbdModRefs   RE_GLOBAL(0x00658728, s32)
#define g_KeyboardState RE_GLOBAL(0x00704980, GsysKeyboardState)

// "LECMODULE=rogue_keyboard" / "KEYBOARD=rogue" name strings and their tables in the EXE.
#define KBD_STR_MODULE_A ((const char*)0x0060AA74)
#define KBD_STR_IFACE_A  ((const char*)0x0060AA90)
#define KBD_STR_IFACE_B  ((const char*)0x0060AAA0)
#define KBD_STR_MODULE_B ((const char*)0x0060AAB0)
#define KBD_TABLE_MODULE ((void*)0x00609EB8)
#define KBD_TABLE_IFACE  ((void*)0x00609EC8)

s32 __cdecl KbdMod_Register(LecHost* host, void* param)   // 004e8920
{
    g_KbdModHost = host;
    g_KbdModParam = param;
    host->Publish(KBD_STR_MODULE_A, KBD_TABLE_MODULE);
    g_KbdModHost->Publish(KBD_STR_IFACE_A, KBD_TABLE_IFACE);
    return 0;
}
RE_HOOK(0x004E8920, KbdMod_Register);

s32 __cdecl KbdMod_Configure(s32 tag) { return tag == 0 ? 0 : -1; }   // 004e8961
RE_HOOK(0x004E8961, KbdMod_Configure);

void __cdecl KbdMod_Unregister()   // 004e898b
{
    g_KbdModHost->Unpublish(KBD_STR_IFACE_B);
    g_KbdModHost->Unpublish(KBD_STR_MODULE_B);
}
RE_HOOK(0x004E898B, KbdMod_Unregister);

// 004e8c84: reference counted; the first open binds the game's keyboard state and empties the ring.
s32 __cdecl KbdMod_Open()
{
    s32 before = g_KbdModRefs++;
    if (before == 0) {
        g_KbdModSource = &g_KeyboardState;
        g_KbdRingHead = 0;
        g_KbdRingTail = 0;
        g_KbdRing[0] = 0;
        g_KbdRing[1] = 0;
    }
    return 0;
}
RE_HOOK(0x004E8C84, KbdMod_Open);

void __cdecl KbdMod_Close() { g_KbdModRefs--; }   // 004e8cd9
RE_HOOK(0x004E8CD9, KbdMod_Close);

void __cdecl KbdMod_Startup() { KbdMod_Open(); }   // 004e89b1
RE_HOOK(0x004E89B1, KbdMod_Startup);

void __cdecl KbdMod_Shutdown() { KbdMod_Close(); }   // 004e89bb
RE_HOOK(0x004E89BB, KbdMod_Shutdown);

void __cdecl KbdMod_Flush() { g_KbdRingTail = g_KbdRingHead; }   // 004e8ceb, KEYBOARD[2]
RE_HOOK(0x004E8CEB, KbdMod_Flush);

// Shared by GetKey (field 0) and GetScanCode (field 1): returns the entry at the tail and,
// when `consume` is set and the entry is non-empty, advances the tail (wraps after 255).
static s32 RingGet(int field, s32 consume)
{
    s32 tail = g_KbdRingTail;
    u32 value = g_KbdRing[tail * 2 + field];
    if (value != 0 && consume != 0)
        g_KbdRingTail = (tail == 0xff) ? 0 : tail + 1;
    return (s32)value;
}

s32 __cdecl KbdMod_GetKey(s32 consume) { return RingGet(0, consume); }   // 004e8cfa, KEYBOARD[0]
RE_HOOK(0x004E8CFA, KbdMod_GetKey);

s32 __cdecl KbdMod_GetScanCode(s32 consume) { return RingGet(1, consume); }   // 004e8d47
RE_HOOK(0x004E8D47, KbdMod_GetScanCode);

// 004e8d94: raw key state by scan code (no range check, as in the original).
u32 __cdecl KbdMod_GetKeyState(s32 scan) { return g_KbdKeys[scan]; }
RE_HOOK(0x004E8D94, KbdMod_GetKeyState);

// ---- memory module ------------------------------------------------------
#define g_MemModHost   RE_GLOBAL(0x0065881C, LecHost*)
#define g_MemModParam  RE_GLOBAL(0x00658820, void*)
#define g_InsaneMemUsed RE_GLOBAL(0x00658824, s32)

#define MEM_STR_MODULE_A ((const char*)0x0060B39C)
#define MEM_STR_IFACE_A  ((const char*)0x0060B3B4)
#define MEM_STR_DEBUG_A  ((const char*)0x0060B3C4)
#define MEM_STR_DEBUG_B  ((const char*)0x0060B3D8)
#define MEM_STR_IFACE_B  ((const char*)0x0060B3EC)
#define MEM_STR_MODULE_B ((const char*)0x0060B3FC)
#define MEM_TABLE_MODULE ((void*)0x0060B370)
#define MEM_TABLE_IFACE  ((void*)0x0060B380)
#define MEM_TABLE_DEBUG  ((void*)0x0060B390)

s32 __cdecl MemMod_Register(LecHost* host, void* param)   // 004ea020
{
    g_MemModHost = host;
    g_MemModParam = param;
    host->Publish(MEM_STR_MODULE_A, MEM_TABLE_MODULE);
    g_MemModHost->Publish(MEM_STR_IFACE_A, MEM_TABLE_IFACE);
    g_MemModHost->Publish(MEM_STR_DEBUG_A, MEM_TABLE_DEBUG);
    g_InsaneMemUsed = 0;
    return 0;
}
RE_HOOK(0x004EA020, MemMod_Register);

void __cdecl MemMod_Unregister()   // 004ea080
{
    g_MemModHost->Unpublish(MEM_STR_DEBUG_B);
    g_MemModHost->Unpublish(MEM_STR_IFACE_B);
    g_MemModHost->Unpublish(MEM_STR_MODULE_B);
}
RE_HOOK(0x004EA080, MemMod_Unregister);

// 004ea0b7: game malloc with a 4 byte size prefix; g_InsaneMemUsed counts size + 4 per block.
void* __cdecl MemMod_Alloc(u32 size)
{
    u32* block = (u32*)game_malloc(size + 4);
    if (!block)
        return 0;
    *block = size;
    g_InsaneMemUsed += size + 4;
    return block + 1;
}
RE_HOOK(0x004EA0B7, MemMod_Alloc);

// 004ea0fc
void __cdecl MemMod_Free(void* p)
{
    u32* block = (u32*)p - 1;
    g_InsaneMemUsed -= *block + 4;
    game_free(block);
}
RE_HOOK(0x004EA0FC, MemMod_Free);

// 004ea135: quirk kept: the old size is read before any NULL check, so realloc(NULL, n)
// faults exactly like the original.
void* __cdecl MemMod_Realloc(void* p, s32 size)
{
    u32* oldBlock = (u32*)p;
    s32 usedWithoutOld = 0;
    if (p) {
        oldBlock = (u32*)p - 1;
        usedWithoutOld = g_InsaneMemUsed - (s32)(*oldBlock + 4);
    }
    s32 oldSize = (s32)*oldBlock;
    s32 copy = size < oldSize ? size : oldSize;
    u32* block = (u32*)game_malloc(size + 4);
    if (!block)
        return 0;
    *block = size;
    memcpy(block + 1, p, copy);
    game_free(oldBlock);
    g_InsaneMemUsed = usedWithoutOld + 4 + size;
    return block + 1;
}
RE_HOOK(0x004EA135, MemMod_Realloc);

// ---- game module (LECMODULE=game, GAME=game) -----------------------------
// The shell (front end) talks to the game through the GAME interface table at 0x608da0.
#define g_GameModHost  RE_GLOBAL(0x006530B8, LecHost*)
#define g_GameModParam RE_GLOBAL(0x006530BC, void*)
#define g_ShellQuitToggleMod RE_GLOBAL(0x0070352A, u8)
#define g_ShellLeaveMod      RE_GLOBAL(0x00703529, u8)
#define g_ShellExitMod       RE_GLOBAL(0x00703564, u8)
#define g_CurrentPlayerMod   RE_GLOBAL(0x0070396C, s8)
#define g_ExplainEnabled     RE_GLOBAL(0x00608D8C, s32)

RE_FUNC(0x0043B145, void*, __cdecl, Save_GetSlot, (u8 slot));
RE_FUNC(0x0043AEB8, void, __cdecl, Save_LoadSlot, (u8 slot));

s32 __cdecl GameMod_Register(LecHost* host, void* param)   // 004dc980
{
    g_GameModHost = host;
    g_GameModParam = param;
    host->Publish((const char*)0x00608DCC, (void*)0x00608D90);   // LECMODULE=game
    g_GameModHost->Publish((const char*)0x00608DDC, (void*)0x00608DA0);   // GAME=game
    return 0;
}
RE_HOOK(0x004DC980, GameMod_Register);

void __cdecl GameMod_Unregister()   // 004dc9c1
{
    g_GameModHost->Unpublish((const char*)0x00608DE8);
    g_GameModHost->Unpublish((const char*)0x00608DF4);
}
RE_HOOK(0x004DC9C1, GameMod_Unregister);

// 004dc9e7: clears the shell exit flags.
s32 __cdecl GameMod_Startup()
{
    g_ShellLeaveMod = 0;
    g_ShellQuitToggleMod = 0;
    g_ShellExitMod = 0;
    return 0;
}
RE_HOOK(0x004DC9E7, GameMod_Startup);

// 004dca08, GAME[0]: leave the shell to play the selected pilot's game.
s32 __cdecl Game_StartMission()
{
    g_ShellQuitToggleMod = 0;
    g_ShellLeaveMod = 1;
    Save_GetSlot((u8)g_CurrentPlayerMod);
    Save_LoadSlot((u8)g_CurrentPlayerMod);
    return 0;
}
RE_HOOK(0x004DCA08, Game_StartMission);

// GAME[2..5] are stubs returning 0.
s32 __cdecl Game_Stub2() { return 0; }   // 004dca6c
RE_HOOK(0x004DCA6C, Game_Stub2);
s32 __cdecl Game_Stub3() { return 0; }   // 004dca73
RE_HOOK(0x004DCA73, Game_Stub3);
s32 __cdecl Game_Stub4() { return 0; }   // 004dca7a
RE_HOOK(0x004DCA7A, Game_Stub4);
s32 __cdecl Game_Stub5() { return 0; }   // 004dca81
RE_HOOK(0x004DCA81, Game_Stub5);

s32 __cdecl Game_SetExplainEnabled(s32 enabled)   // 004dd46b
{
    g_ExplainEnabled = enabled;
    return 0;
}
RE_HOOK(0x004DD46B, Game_SetExplainEnabled);

// ---- passcode list of the current pilot --------------------------------
RE_FUNC(0x004291E0, s8, __cdecl, Cheat_Apply, (const char* code, s8 mode, u8* outHidden));
RE_FUNC(0x004294EB, u8, __cdecl, Cheat_FindCode, (const char* code));
#define g_PasscodeTextsMod RE_ARRAY(0x00703624, char)   // 35 slots of 11 bytes (ProfileSettings.passcodeText)

// 004dbd78: applies the 10 character code; when it names a known passcode its text (up to the
// first '-', else 10 chars) is remembered for the options screen. Returns whether it applied.
u32 __cdecl Passcode_Add(const char* code)
{
    size_t n = 10;
    u8 hidden = 0;
    s8 applied = Cheat_Apply(code, 0, &hidden);
    u8 slot = Cheat_FindCode(code);
    if (slot < 0x23) {
        const char* dash = strchr(code, '-');
        if (dash)
            n = (size_t)(dash - code);
        strncpy(g_PasscodeTextsMod + slot * 11, code, n);
    }
    return applied != 0;
}
RE_HOOK(0x004DBD78, Passcode_Add);

// 004dbe0f: pads the code with '-' to 10 chars, removes the cheat, clears the stored text.
u32 __cdecl Passcode_Remove(const char* code)
{
    u8 hidden = 0;
    char padded[12];
    size_t len = strlen(code);
    strcpy(padded, code);
    for (; (int)len < 10; len++)
        padded[len] = '-';
    padded[10] = 0;   // the original leaves this byte uninitialised
    s8 removed = Cheat_Apply(padded, 1, &hidden);
    u8 slot = Cheat_FindCode(padded);
    if (slot < 0x23)
        g_PasscodeTextsMod[slot * 11] = 0;
    return removed != 0;
}
RE_HOOK(0x004DBE0F, Passcode_Remove);
