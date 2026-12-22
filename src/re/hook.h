// Hook runtime for incremental decompilation of ROGUE SQUADRON.EXE (v1.0 CD).
//
// rogue_re.dll is loaded into the original game process (the patched EXE
// imports it). At DLL attach it overwrites the first 5 bytes of each
// registered original function with `JMP replacement`, so every caller in
// the original code runs our C instead. Everything not yet decompiled stays
// original and is reached by address.
//
// Three tools, all keyed by the original virtual address (image base 0x400000):
//
//   1. Replace an original function:
//
//        int __cdecl HighScores_Load() { ... }
//        RE_HOOK(0x004DBAD0, HighScores_Load);
//
//      The replacement must have the original calling convention and
//      argument layout (see "Calling conventions" below).
//
//   2. Call an original function (not yet decompiled, or hooked: a call to a
//      hooked address lands in our replacement, which is what the game does):
//
//        RE_FUNC(0x0059EBF0, FILE*, __cdecl, crt_fopen, (const char* path, const char* mode));
//        FILE* f = crt_fopen(path, "rb");
//
//   3. Refer to an original global:
//
//        #define g_highScores RE_GLOBAL(0x00647AF2, HighScoreEntry[10])
//        #define g_logFileName RE_ARRAY(0x006DFA8C, char)   // char*
//
// Calling conventions (MSVC 5 vs. MinGW GCC, i386):
//   __cdecl    identical.
//   __stdcall  identical (MinGW decorates names; irrelevant, we bind by address).
//   __fastcall identical: ECX, EDX, rest on stack, callee pops.
//   __thiscall MSVC: `this` in ECX, args on stack, callee pops. GCC supports
//              __thiscall (= __attribute__((thiscall))) on free functions, so
//              write methods as free functions with an explicit first `self`
//              parameter:   int __thiscall Craft_Update(Craft* self, float dt);
//              (Fallback if a compiler lacks it: __fastcall with an unused
//              second `int edx` parameter has the same ABI.)
//   Ghidra often labels MSVC CRT functions __thiscall because of stray ECX
//   use (lock helpers); check the callers' stack cleanup before trusting it.
//   Return values: EAX (EDX:EAX for 64-bit), float/double in ST0 in both.
//   Structs returned by value differ between compilers: avoid; use pointers.
//
// Hooks can be disabled at run time for A/B testing (the original code then
// runs): set RE_DISABLE=name1,name2 or RE_DISABLE=all in the environment.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct re_HookReg {
    uintptr_t original;          // original function address in the game EXE
    void* replacement;           // our function
    const char* name;            // for logs and RE_DISABLE
    struct re_HookReg* next;
} re_HookReg;

// Adds `h` to the hook list (RE_HOOK does this from a constructor at DLL load).
void re_RegisterHook(re_HookReg* h);

// Write all registered JMPs. Called once from DllMain. Returns hook count.
int InstallHooks(void);

// Log to rogue_re.log (in the game's cwd) and OutputDebugString.
void re_Log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

#define RE_CAT2(a, b) a##b
#define RE_CAT(a, b) RE_CAT2(a, b)

// Two ways to bind a function address (CMake option RE_STANDALONE):
//
//   OFF  calls go through the original address in the EXE, where InstallHooks put a JMP to the replacement.
//   ON   every address is a linker symbol `re_fn_0xADDR` (an alias of the replacement), so our code calls our code
//        directly, and the function pointers in the original data name the same symbols (tools/make_image.py).
//        Functions we have no source for (CRT, zlib, libjpeg, imports) are mapped to replacements in src/re/libs.c.
//
// The address must be written as 0x + 8 upper-case digits in RE_HOOK, RE_FUNC and RE_CODE: it is the symbol name.
#ifdef RE_STANDALONE
#if defined(__clang__) && !defined(__i386__)
// clang has no top-level asm with operands: the symbol is an alias of the function, which this file defines before.
#define RE_HOOK_STR(x) #x
#define RE_HOOK(addr, fn) extern __typeof__(fn) re_fn_##addr __attribute__((alias(RE_HOOK_STR(fn))));
#else
#define RE_HOOK(addr, fn) __asm__(".globl re_fn_" #addr "\n.set re_fn_" #addr ", %cc0" :: "i"(fn));
#endif

#define RE_FUNC(addr, ret, cc, name, params) \
    extern ret cc name params __asm__("re_fn_" #addr)
#define RE_CODE(addr)                                        \
    (__extension__({                                         \
        extern char re_code_##addr[] __asm__("re_fn_" #addr);\
        (uintptr_t)re_code_##addr;                           \
    }))

#else

// Register `fn` as the replacement for the original function at `addr`.
// Place at file scope after the function definition.
#define RE_HOOK(addr, fn)                                                                   \
    static re_HookReg RE_CAT(re_hook_, __LINE__) = {(uintptr_t)(addr), (void*)&(fn), #fn, 0}; \
    __attribute__((constructor)) static void RE_CAT(re_hookreg_, __LINE__)(void)            \
    {                                                                                       \
        re_RegisterHook(&RE_CAT(re_hook_, __LINE__));                                       \
    }

// Declare a callable original function.
//   RE_FUNC(0x00587A50, void, __cdecl, Log_Printf, (const char* fmt, ...));
#define RE_FUNC(addr, ret, cc, name, params) \
    static ret(cc* const name) params __attribute__((unused)) = (ret(cc*) params)(addr)

// Address of a hooked function as a number, for callbacks: (void*)RE_CODE(0x004D40E1). Not a constant expression.
#define RE_CODE(addr) ((uintptr_t)(addr))

#endif

// Where the original's data (.rdata, .data and the zeroed variables, 0x5BF000-0x7E0273) is:
//
//   hook build   at its original address, in the game EXE.
//   RE_STANDALONE  in the object re_image, which tools/make_image.py makes from your copy of the EXE at build time.
//                  The linker puts it anywhere. It is one object on purpose: the compiler may assume that two
//                  different objects never overlap, and many of these globals do (a struct and its fields).
//
// Write every such address with one of the macros below. Write the plain number nowhere else.
#ifdef RE_STANDALONE
extern unsigned char re_image[] __asm__("re_image");
#define RE_ADDR(addr) ((uintptr_t)re_image + ((addr) - 0x005BF000))
#else
#define RE_ADDR(addr) (addr)
#endif

// RE_ADDR(0x00704264): address of original data as a number.

// Lvalue of an original global of type `type` at `addr`.
#define RE_GLOBAL(addr, type) (*(type*)RE_ADDR(addr))

// Pointer to an original global array of `type` at `addr` (indexable).
#define RE_ARRAY(addr, type) ((type*)RE_ADDR(addr))

// Lvalue of type `type` at a run-time address (a pointer or the result of RE_ADDR).
#define RE_AT(ptr, type) (*(type*)(ptr))
