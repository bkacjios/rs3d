// RE_STANDALONE only: the library functions the game was linked with, under their original addresses. Our code calls them as
// `re_fn_0xADDR` (src/re/hook.h); each symbol jumps to the function that replaces it:
//   - the C library (MSVC 5 debug CRT): the compiler's C library, except where its behaviour is visible in the game.
//     Those are written out below: x87 math, debug heap fill patterns, qsort/bsearch order of equal elements;
//   - zlib 1.0.9 and libjpeg 6b: submodules in third_party/, with the changes INSANE made to them;
//   - DirectX entry points: the import libraries.
#ifdef RE_STANDALONE

#include "re/hook.h"
#include "Libs/insane/source/insane.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN64
#define LIB_NAME(fn) #fn
#define CRT(fn) fn
#define STDCALL(fn, bytes) fn
#elif defined(_WIN32)
#define LIB_NAME(fn) "_" #fn
#define CRT(fn) fn
#define STDCALL(fn, bytes) fn@bytes
#else
#ifdef __APPLE__
#define LIB_NAME(fn) "_" #fn
#else
#define LIB_NAME(fn) #fn
#endif
#define CRT(fn) re_##fn      // ours, with the behaviour of MSVC's or with Windows paths: src/linux
#define STDCALL(fn, bytes) fn
#endif
#ifdef __arm__
#define RE_LIB2(addr, fn) __asm__(".text\n.p2align 2\n.arm\n.globl re_fn_" #addr "\n.type re_fn_" #addr ", %function\nre_fn_" #addr ":\n\tb " LIB_NAME(fn) "\n");
#elif defined(__aarch64__)
#define RE_LIB2(addr, fn) __asm__(".text\n.p2align 2\n.globl re_fn_" #addr "\nre_fn_" #addr ":\n\tb " LIB_NAME(fn) "\n");
#else
#define RE_LIB2(addr, fn) __asm__(".text\n.p2align 2\n.globl re_fn_" #addr "\nre_fn_" #addr ":\n\tjmp " LIB_NAME(fn) "\n");
#endif
#define RE_LIB(addr, fn) RE_LIB2(addr, fn)
#define KEEP __attribute__((used))
#ifdef RE_64
#define ADDR32(fn) re_##fn   // libs64.c
#else
#define ADDR32(fn) fn
#endif

#include "re/libs_crt.h"

// ---- math ----
RE_LIB(0x0059E094, re_cos)
RE_LIB(0x0059E160, re_fabs)
RE_LIB(0x0059E274, re_sqrt)
RE_LIB(0x0059E334, re_sin)
RE_LIB(0x0059E3D0, re_fmod)
RE_LIB(0x0059E600, re_ceil)
RE_LIB(0x005A3E10, re_CIacos)
RE_LIB(0x0059DCA0, CRT(srand))
RE_LIB(0x0059DCB0, CRT(rand))

// ---- heap, sorting ----
RE_LIB(0x0059F720, re_malloc)
RE_LIB(0x0059FB70, re_realloc)
RE_LIB(0x005A00F0, re_free)
RE_LIB(0x0059F350, re_qsort)
RE_LIB(0x005A16D0, re_bsearch)

// ---- strings ----
RE_LIB(0x0059E410, ADDR32(memset))
RE_LIB(0x005A1A60, ADDR32(memcpy))
RE_LIB(0x005A2850, ADDR32(memmove))
RE_LIB(0x0059E570, ADDR32(strcmp))
RE_LIB(0x0059EC10, ADDR32(strcpy))
RE_LIB(0x0059EC20, ADDR32(strcat))
RE_LIB(0x0059ED00, ADDR32(strlen))
RE_LIB(0x0059ED80, ADDR32(_strupr))
RE_LIB(0x0059EFB0, ADDR32(_stricmp))
RE_LIB(0x005A4230, ADDR32(_strnicmp))
RE_LIB(0x0059F660, ADDR32(strchr))
RE_LIB(0x0059F080, ADDR32(atol))
RE_LIB(0x0059F180, ADDR32(atoi))
RE_LIB(0x005A17D0, tolower)
RE_LIB(0x005A2B90, toupper)
RE_LIB(0x005A19A0, _isctype)
RE_LIB(0x0059E470, sprintf)
RE_LIB(0x005A2DD0, vsprintf)
RE_LIB(0x005A24A0, sscanf)
RE_LIB(0x005A2560, printf)
RE_LIB(0x005A2600, _splitpath)

// ---- files, process ----
RE_LIB(0x0059EBF0, CRT(fopen))
RE_LIB(0x0059E9A0, fclose)
RE_LIB(0x005A14C0, ADDR32(fread))
RE_LIB(0x0059E740, ADDR32(fwrite))
RE_LIB(0x005A1010, ftell)
RE_LIB(0x005A1320, ADDR32(fseek))
RE_LIB(0x005A2FB0, fflush)
RE_LIB(0x005A34D0, fprintf)
RE_LIB(0x005A1E40, _filelength)
RE_LIB(0x005A1DA0, CRT(remove))
RE_LIB(0x005A3350, CRT(rename))
RE_LIB(0x005A1DF0, _mkdir)
RE_LIB(0x005A3260, _getdrive)
RE_LIB(0x005A32C0, _chdrive)
RE_LIB(0x005A4600, _getcwd)
RE_LIB(0x005A1F40, CRT(exit))
RE_LIB(0x005A2D60, CRT(clock))
RE_LIB(0x005A3C30, getenv)
RE_LIB(0x005A3EE0, _putenv)
RE_LIB(0x005A4340, _getch)

// ---- zlib 1.0.9 ----
RE_LIB(0x005211E4, gzopen)
RE_LIB(0x00521A4B, gzread)
RE_LIB(0x00521E08, gzwrite)
RE_LIB(0x00521FB7, gzflush)
RE_LIB(0x00522148, gzseek)
RE_LIB(0x005224A2, gzclose)

// ---- libjpeg 6b ----
#ifdef RE_64
#define JPEG(fn) re_##fn   // libs64.c
#else
#define JPEG(fn) fn
#endif
RE_LIB(0x0053D0F0, JPEG(jpeg_CreateDecompress))
RE_LIB(0x0053D26A, JPEG(jpeg_destroy_decompress))
RE_LIB(0x0053D28C, JPEG(jpeg_read_header))
RE_LIB(0x0053D7E9, JPEG(jpeg_finish_decompress))
RE_LIB(0x0053D900, JPEG(jpeg_SetFileService))
RE_LIB(0x0053D90D, JPEG(jpeg_stdio_src))
RE_LIB(0x0053DAF0, JPEG(jpeg_std_error))
RE_LIB(0x0053DDA0, JPEG(jpeg_SetMemoryService))
RE_LIB(0x0053DE80, JPEG(jpeg_start_decompress))
RE_LIB(0x0053E10F, JPEG(jpeg_read_scanlines))

// ---- DirectX ----
RE_LIB(0x005BB08A, STDCALL(DirectSoundCreate, 12))
RE_LIB(0x005BB090, STDCALL(DirectSoundEnumerateA, 8))
RE_LIB(0x005BB096, STDCALL(DirectDrawEnumerateExA, 12))
RE_LIB(0x005BB09C, STDCALL(DirectDrawCreate, 12))
RE_LIB(0x005BC438, STDCALL(DirectInputCreateA, 16))

#endif
