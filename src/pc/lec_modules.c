// Lec modules of the PC build: rogue_keyboard (KEYBOARD=rogue) and rogue_memory
// (MEMORY=rogue). 0x004e8920..0x004e8d94 (keyboard), 0x004ea020..0x004ea135 (memory).
// Decompiled from ROGUE SQUADRON.EXE v1.0.
//
// Joystick and mouse modules: lec_mouse_joy.c. Not done: LecMain.
//
// Publish() strips blanks from the name IN PLACE, so the names passed to it must live in
// writable memory: the original strings in the EXE .data are used (never DLL literals).
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/input.h"

#include <string.h>
#include <windows.h>

typedef struct LecHost LecHost;
struct LecHost {
    s32 (__cdecl* Publish)(const char* name, void* table);   // +0
    s32 (__cdecl* Unpublish)(const char* name);              // +4
};

RE_FUNC(0x0059F720, void*, __cdecl, game_malloc, (u32 size));
RE_FUNC(0x005A00F0, void, __cdecl, game_free, (void* p));

// ---- keyboard module ----------------------------------------------------
RE_VAR(0x00657D10, LecHost *, g_KbdModHost);
RE_VAR_DEF(0x00657D10, 0x4, LecHost *, g_KbdModHost);
RE_VAR(0x0065861C, void *, g_KbdModParam);
RE_VAR_DEF(0x0065861C, 0x4, void *, g_KbdModParam);
#define g_KbdRing      RE_ARRAY(0x00657D18, u32)        // 256 pairs {key code, scan code}
RE_VAR(0x00658618, GsysKeyboardState *, g_KbdModSource);
RE_VAR_DEF(0x00658618, 0x4, GsysKeyboardState *, g_KbdModSource);
#define g_KbdKeys      RE_ARRAY(0x00658620, u8)
#define g_KbdRingHead  RE_GLOBAL(0x00658720, s32)
#define g_KbdRingTail  RE_GLOBAL(0x00658724, s32)
#define g_KbdModRefs   RE_GLOBAL(0x00658728, s32)
#define g_KeyboardState RE_GLOBAL(0x00704980, GsysKeyboardState)

// "LECMODULE=rogue_keyboard" / "KEYBOARD=rogue" name strings and their tables in the EXE.
#define KBD_STR_MODULE_A ((const char*)RE_ADDR(0x0060AA74))
#define KBD_STR_IFACE_A  ((const char*)RE_ADDR(0x0060AA90))
#define KBD_STR_IFACE_B  ((const char*)RE_ADDR(0x0060AAA0))
#define KBD_STR_MODULE_B ((const char*)RE_ADDR(0x0060AAB0))
RE_VAR(0x00609EB8, void*[4], g_KbdModModule);
RE_VAR(0x00609EC8, void*[4], g_KbdModTable);

s32 __cdecl KbdMod_Register(LecHost* host, void* param)   // 004e8920
{
    g_KbdModHost = host;
    g_KbdModParam = param;
    host->Publish(KBD_STR_MODULE_A, g_KbdModModule);
    g_KbdModHost->Publish(KBD_STR_IFACE_A, g_KbdModTable);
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

// LecModule.Startup: nonzero fails. The original returns what KbdMod_Open left in EAX, 0 (a void here read r0 on ARM).
s32 __cdecl KbdMod_Startup() { return KbdMod_Open(); }   // 004e89b1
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
u8 __cdecl KbdMod_GetKeyState(s32 scan) { return g_KeyboardState.keys[scan]; }
RE_HOOK(0x004E8D94, KbdMod_GetKeyState);

// ---- memory module ------------------------------------------------------
RE_VAR(0x0065881C, LecHost *, g_MemModHost);
RE_VAR_DEF(0x0065881C, 0x4, LecHost *, g_MemModHost);
RE_VAR(0x00658820, void *, g_MemModParam);
RE_VAR_DEF(0x00658820, 0x4, void *, g_MemModParam);
#define g_InsaneMemUsed RE_GLOBAL(0x00658824, s32)

#define MEM_STR_MODULE_A ((const char*)RE_ADDR(0x0060B39C))
#define MEM_STR_IFACE_A  ((const char*)RE_ADDR(0x0060B3B4))
#define MEM_STR_DEBUG_A  ((const char*)RE_ADDR(0x0060B3C4))
#define MEM_STR_DEBUG_B  ((const char*)RE_ADDR(0x0060B3D8))
#define MEM_STR_IFACE_B  ((const char*)RE_ADDR(0x0060B3EC))
#define MEM_STR_MODULE_B ((const char*)RE_ADDR(0x0060B3FC))
RE_VAR(0x0060B370, void*[4], g_MemModModule);
RE_VAR(0x0060B380, void*[4], g_MemModTable);
RE_VAR(0x0060B390, void*[3], g_MemModDebug);

s32 __cdecl MemMod_Register(LecHost* host, void* param)   // 004ea020
{
    g_MemModHost = host;
    g_MemModParam = param;
    host->Publish(MEM_STR_MODULE_A, g_MemModModule);
    g_MemModHost->Publish(MEM_STR_IFACE_A, g_MemModTable);
    g_MemModHost->Publish(MEM_STR_DEBUG_A, g_MemModDebug);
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

// Bytes in front of a block, for its size. With 8-byte pointers a block has to start on 16, as malloc's do.
#define MEM_PREFIX (sizeof(void*) == 4 ? 4u : 16u)
#define MEM_BLOCK(p) ((u32*)((u8*)(p) - MEM_PREFIX))
#define MEM_DATA(block) ((void*)((u8*)(block) + MEM_PREFIX))

// 004ea0b7: game malloc with a 4 byte size prefix; g_InsaneMemUsed counts size + 4 per block.
void* __cdecl MemMod_Alloc(u32 size)
{
    u32* block = (u32*)game_malloc(size + MEM_PREFIX);
    if (!block)
        return 0;
    *block = size;
    g_InsaneMemUsed += size + MEM_PREFIX;
    return MEM_DATA(block);
}
RE_HOOK(0x004EA0B7, MemMod_Alloc);

// 004ea0fc
void __cdecl MemMod_Free(void* p)
{
    u32* block = MEM_BLOCK(p);
    g_InsaneMemUsed -= *block + MEM_PREFIX;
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
        oldBlock = MEM_BLOCK(p);
        usedWithoutOld = g_InsaneMemUsed - (s32)(*oldBlock + MEM_PREFIX);
    }
    s32 oldSize = (s32)*oldBlock;
    s32 copy = size < oldSize ? size : oldSize;
    u32* block = (u32*)game_malloc(size + MEM_PREFIX);
    if (!block)
        return 0;
    *block = size;
    memcpy(MEM_DATA(block), p, copy);
    game_free(oldBlock);
    g_InsaneMemUsed = usedWithoutOld + MEM_PREFIX + size;
    return MEM_DATA(block);
}
RE_HOOK(0x004EA135, MemMod_Realloc);

// ---- game module (LECMODULE=game, GAME=game) -----------------------------
// The shell (front end) talks to the game through the GAME interface table at 0x608da0.
RE_VAR(0x00608D90, void*[4], g_GameModModule);
RE_VAR(0x00608DA0, void*[11], g_GameModTable);
RE_VAR(0x006530B8, LecHost *, g_GameModHost);
RE_VAR_DEF(0x006530B8, 0x4, LecHost *, g_GameModHost);
RE_VAR(0x006530BC, void *, g_GameModParam);
RE_VAR_DEF(0x006530BC, 0x4, void *, g_GameModParam);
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
    host->Publish((const char*)RE_ADDR(0x00608DCC), g_GameModModule);   // LECMODULE=game
    g_GameModHost->Publish((const char*)RE_ADDR(0x00608DDC), g_GameModTable);   // GAME=game
    return 0;
}
RE_HOOK(0x004DC980, GameMod_Register);

void __cdecl GameMod_Unregister()   // 004dc9c1
{
    g_GameModHost->Unpublish((const char*)RE_ADDR(0x00608DE8));
    g_GameModHost->Unpublish((const char*)RE_ADDR(0x00608DF4));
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
#ifdef RE_ENHANCEMENTS
    if (applied)
        RE_GLOBAL(0x00602CCC, u8) = 0;   // g_SettingsClean: every cheat is saved (Cheat_IsSavable)
#endif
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
#ifdef RE_ENHANCEMENTS
    if (removed)
        RE_GLOBAL(0x00602CCC, u8) = 0;
#endif
    u8 slot = Cheat_FindCode(padded);
    if (slot < 0x23)
        g_PasscodeTextsMod[slot * 11] = 0;
    return removed != 0;
}
RE_HOOK(0x004DBE0F, Passcode_Remove);

// ---- keyboard translation / update --------------------------------------
RE_FUNC(0x005A17D0, s32, __cdecl, crt_tolower, (s32 c));
RE_FUNC(0x0059EC10, char*, __cdecl, crt_strcpy, (char* dst, const char* src));

#define KEY_SHIFT_L 0x2a
#define KEY_SHIFT_R 0x36
#define KEY_CTRL    0x1d
#define KEY_ALT     0x38

// 004e8edb: Windows virtual key + scan code to the game's key code. Printable keys come from
// ToAscii; the rest map to 0x1xx (extended keys), 0x10xx (keypad), 0x13b.. (function keys).
u32 __cdecl KbdMod_TranslateKey(u32 vk, u32 scan)
{
    u32 shift = (u32)g_KbdKeys[KEY_SHIFT_L] | (u32)g_KbdKeys[KEY_SHIFT_R];
    static u8* const toAsciiState = (u8*)RE_ADDR(0x00658518);   // 256 byte key state, only VK_SHIFT is set
    toAsciiState[0x10] = (u8)shift;
#ifdef RE_FIXES
    WORD out = 0;   // for one character ToAscii writes only the low byte: the rest would be stack garbage
#else
    WORD out;
#endif
    s32 n = ToAscii(vk, scan, toAsciiState, &out, 0);
    if (n == 1)
        return (u32)(s32)(s16)out;
    if (n == 2)
        return 0;
    switch (vk) {
    case 0x08: return 0x08;
    case 0x09: return 0x09;
    case 0x0d: return 0x0d;
    case 0x11: return 0x168;
    case 0x1b: return 0x1b;
    case 0x20: return 0x20;
    case 0x21: return 0x149;
    case 0x22: return 0x151;
    case 0x23: return 0x14f;
    case 0x24: return 0x147;
    case 0x25: return 0x14b;
    case 0x26: return 0x148;
    case 0x27: return 0x14d;
    case 0x28: return 0x150;
    case 0x2d: return 0x152;
    case 0x2e: return 0x153;
    case 0x60: case 0x61: case 0x62: case 0x63: case 0x64:
    case 0x65: case 0x66: case 0x67: case 0x68: case 0x69:
        return 0x1030 + (vk - 0x60);
    case 0x6a: return 0x102a;
    case 0x6b: return 0x102b;
    case 0x6d: return 0x102d;
    case 0x6e: return 0x102e;
    case 0x6f: return 0x102f;
    case 0x70: case 0x71: case 0x72: case 0x73: case 0x74:
    case 0x75: case 0x76: case 0x77: case 0x78: case 0x79:   // F1..F10, shifted +0x19
        return 0x13b + (vk - 0x70) + (shift ? 0x19 : 0);
    case 0x7a: return shift ? 0x15e : 0x160;   // F11
    case 0x7b: return shift ? 0x15f : 0x161;   // F12
    case 0x90: return 0x145;
    default: return vk;
    }
}
RE_HOOK(0x004E8EDB, KbdMod_TranslateKey);

// 004e89c5: drains the polled key events into the key table and the key ring. Returns 1 when any
// key event was seen. Alt/Ctrl held adds 0x4000/0x2000 (and lowercases) to the queued key code.
s32 __cdecl KbdMod_Update(void)
{
    s32 changed = 0;
#ifdef RE_ENHANCEMENTS
    // The release of a key held while switching away goes to the other window. Without this, Alt stays down after Alt+Tab
    // and every typed character becomes Alt+character, which the name field ignores.
    if (InputUnfocused())
        memset(g_KbdKeys, 0, 0x100);
#endif
    GsysKeyboardState* src = g_KbdModSource;
    for (s32 i = 0; i < (s32)src->charCount; i++) {
        s32 ch = (s32)src->chars[i].ch;
        u16 scan = src->chars[i].scan;
        u16 keyScan = scan & 0xff;
        if (scan & 0x100)
            keyScan |= 0x80;
        if (scan & 0x200) {
            changed = 1;
            if (g_KbdRingHead + 1 != g_KbdRingTail && g_KbdRingHead - 0xff != g_KbdRingTail) {
                s32 key = (s32)KbdMod_TranslateKey((u32)ch, keyScan);
                if (key != 0 && key != 0x167 && key != 0x165 && key != 0x14) {
                    if (g_KbdKeys[KEY_ALT]) {
                        key = crt_tolower(key);
                        key |= 0x4000;
                    }
                    if (g_KbdKeys[KEY_CTRL]) {
                        key = crt_tolower(key);
                        key |= 0x2000;
                    }
                    s32 at = g_KbdRingHead;
                    g_KbdRingHead++;
                    if (g_KbdRingHead >= 0x100)
                        g_KbdRingHead = 0;
                    g_KbdRing[g_KbdRingHead * 2] = 0;
                    g_KbdRing[g_KbdRingHead * 2 + 1] = 0;
                    g_KbdRing[at * 2] = (u32)key;
                    g_KbdRing[at * 2 + 1] = keyScan;
                }
            }
            if (keyScan < 0x100)
                g_KbdKeys[keyScan] = 0xff;
        } else {
            if (ch == 0x79) {
                s32 at = g_KbdRingHead;
                g_KbdRingHead++;
                if (g_KbdRingHead >= 0x100)
                    g_KbdRingHead = 0;
                g_KbdRing[g_KbdRingHead * 2] = 0;
                g_KbdRing[g_KbdRingHead * 2 + 1] = 0;
                g_KbdRing[at * 2] = KbdMod_TranslateKey((u32)ch, keyScan);
                g_KbdRing[at * 2 + 1] = keyScan;
            }
            if (keyScan < 0x100)
                g_KbdKeys[keyScan] = 0;
        }
    }
    return changed;
}
RE_HOOK(0x004E89C5, KbdMod_Update);

// 004e8da6: key codes carry modifier bits 0x4000 (Alt) / 0x2000 (Ctrl) that must be held too.
u32 __cdecl KbdMod_IsKeyDown(u32 key)
{
    if ((key & 0x4000) && !g_KbdKeys[KEY_ALT])
        return 0;
    if ((key & 0x2000) && !g_KbdKeys[KEY_CTRL])
        return 0;
    key &= 0xfff;
    switch (key) {
    case 0x164: return g_KbdKeys[0x2a];
    case 0x165: return g_KbdKeys[0x36];
    case 0x166: return g_KbdKeys[0x38];
    case 0x167: return g_KbdKeys[0x38];
    case 0x168: return g_KbdKeys[0x1d];
    case 0x145: return g_KbdKeys[0x45];
    case 0x102a: return g_KbdKeys[0x37];
    case 0x102d: return g_KbdKeys[0x4a];
    default:
        if ((s32)key > 0 && (s32)key < 0x15d)
            return g_KbdKeys[key];
        return 0;
    }
}
RE_HOOK(0x004E8DA6, KbdMod_IsKeyDown);

// 004e933b: looks `scan` up in the EXE's {scan, name} table (0x609ed8, -1 terminated).
u32 __cdecl KbdMod_GetKeyName(s32 scan, char* out)
{
    const u32* t = RE_IMAGE(0x00609ED8, u32);
    for (s32 i = 0; t[i * 2] != 0xffffffff; i++) {
        if ((s32)t[i * 2] == scan) {
            crt_strcpy(out, (const char*)RE_IMAGE_PTR(t[i * 2 + 1]));
            return 1;
        }
    }
    return 0;
}
RE_HOOK(0x004E933B, KbdMod_GetKeyName);

// ---- tables ----
RE_VAR_DATA(0x00609EB8, 0x10, void*[4], g_KbdModModule,
             {KbdMod_Register, KbdMod_Unregister, KbdMod_Startup, KbdMod_Shutdown});

RE_VAR_DATA(0x00609EC8, 0x10, void*[4], g_KbdModTable,
             {KbdMod_GetKey, KbdMod_IsKeyDown, KbdMod_Flush, 0});

RE_VAR_DATA(0x0060B370, 0x10, void*[4], g_MemModModule,
             {MemMod_Register, MemMod_Unregister, 0, 0});

RE_VAR_DATA(0x0060B380, 0x10, void*[4], g_MemModTable,
             {MemMod_Alloc, MemMod_Free, MemMod_Realloc, 0});

RE_VAR_DATA(0x0060B390, 0xc, void*[3], g_MemModDebug,
             {MemMod_Alloc, MemMod_Free, MemMod_Realloc});

RE_FUNC(0x004DCA03, void, __cdecl, GameMod_Shutdown, (void));
RE_VAR_DATA(0x00608D90, 0x10, void*[4], g_GameModModule,
             {GameMod_Register, GameMod_Unregister, GameMod_Startup, GameMod_Shutdown});

RE_FUNC(0x004DCA3A, void, __cdecl, Game_ToggleQuit, (void));
RE_FUNC(0x004DCA88, void, __cdecl, Game_GetSetting, (void));
RE_FUNC(0x004DCF42, void, __cdecl, Game_SetSetting, (void));
RE_FUNC(0x004DD07C, void, __cdecl, ApplicationRun, (void));
RE_FUNC(0x004DD0C4, void, __cdecl, Game_RequestExit, (void));
RE_FUNC(0x004DD0D2, void, __cdecl, Game_SetExplainLine, (void));
RE_VAR_DATA(0x00608DA0, 0x2c, void*[11], g_GameModTable,
             {Game_StartMission, Game_ToggleQuit, Game_Stub2, Game_Stub3, Game_Stub4, Game_Stub5, Game_GetSetting, Game_SetSetting,
             ApplicationRun, Game_RequestExit, Game_SetExplainLine});
