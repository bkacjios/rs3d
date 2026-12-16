// RE_DIRECT only: the library functions the game was linked with, under their original addresses. Our code calls them as
// `re_fn_0xADDR` (include/re/hook.h); each symbol jumps to the function that replaces it:
//   - the C library (MSVC 5 debug CRT): the compiler's C library, except where its behaviour is visible in the game.
//     Those are written out below: x87 math, debug heap fill patterns, qsort/bsearch order of equal elements;
//   - zlib 1.0.9 and libjpeg 6b: submodules in third_party/, with the changes INSANE made to them;
//   - DirectX entry points: the import libraries.
// RE_LIB also registers the address, so pointers to these functions in the game's tables are redirected; the original
// code gets no JMP, because the EXE's own start-up code still uses its own CRT.
#ifdef RE_DIRECT

#include "re/hook.h"
#include "insane/insane.h"

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RE_LIB(addr, fn)                                                                                   \
    __asm__(".text\n.p2align 2\n.globl re_fn_" #addr "\nre_fn_" #addr ":\n\tjmp _" #fn "\n");              \
    extern char RE_CAT(re_lib_sym_, __LINE__)[] __asm__("re_fn_" #addr);                                   \
    static re_HookReg RE_CAT(re_lib_, __LINE__) = {(uintptr_t)(addr), RE_CAT(re_lib_sym_, __LINE__), #fn, 0, true}; \
    __attribute__((constructor)) static void RE_CAT(re_libreg_, __LINE__)(void)                            \
    {                                                                                                      \
        re_RegisterHook(&RE_CAT(re_lib_, __LINE__));                                                       \
    }
#define KEEP __attribute__((used))

#include "re/libs_crt.h"

// ---- math ----
RE_LIB(0x0059E094, re_cos)
RE_LIB(0x0059E160, re_fabs)
RE_LIB(0x0059E274, re_sqrt)
RE_LIB(0x0059E334, re_sin)
RE_LIB(0x0059E3D0, re_fmod)
RE_LIB(0x0059E600, re_ceil)
RE_LIB(0x005A3E10, re_CIacos)
RE_LIB(0x0059DCA0, srand)
RE_LIB(0x0059DCB0, rand)

// ---- heap, sorting ----
RE_LIB(0x0059F720, re_malloc)
RE_LIB(0x0059FB70, re_realloc)
RE_LIB(0x005A00F0, re_free)
RE_LIB(0x0059F350, re_qsort)
RE_LIB(0x005A16D0, re_bsearch)

// ---- strings ----
RE_LIB(0x0059E410, memset)
RE_LIB(0x005A1A60, memcpy)
RE_LIB(0x005A2850, memmove)
RE_LIB(0x0059E570, strcmp)
RE_LIB(0x0059EC10, strcpy)
RE_LIB(0x0059EC20, strcat)
RE_LIB(0x0059ED00, strlen)
RE_LIB(0x0059ED80, _strupr)
RE_LIB(0x0059EFB0, _stricmp)
RE_LIB(0x005A4230, _strnicmp)
RE_LIB(0x0059F660, strchr)
RE_LIB(0x0059F080, atol)
RE_LIB(0x0059F180, atoi)
RE_LIB(0x005A17D0, tolower)
RE_LIB(0x005A2B90, toupper)
RE_LIB(0x005A19A0, _isctype)
RE_LIB(0x0059E470, sprintf)
RE_LIB(0x005A2DD0, vsprintf)
RE_LIB(0x005A24A0, sscanf)
RE_LIB(0x005A2560, printf)
RE_LIB(0x005A2600, _splitpath)

// ---- files, process ----
RE_LIB(0x0059EBF0, fopen)
RE_LIB(0x0059E9A0, fclose)
RE_LIB(0x005A14C0, fread)
RE_LIB(0x0059E740, fwrite)
RE_LIB(0x005A1010, ftell)
RE_LIB(0x005A1320, fseek)
RE_LIB(0x005A2FB0, fflush)
RE_LIB(0x005A34D0, fprintf)
RE_LIB(0x005A1E40, _filelength)
RE_LIB(0x005A1DA0, remove)
RE_LIB(0x005A3350, rename)
RE_LIB(0x005A1DF0, _mkdir)
RE_LIB(0x005A3260, _getdrive)
RE_LIB(0x005A32C0, _chdrive)
RE_LIB(0x005A4600, _getcwd)
RE_LIB(0x005A1F40, exit)
RE_LIB(0x005A2D60, clock)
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
RE_LIB(0x0053D0F0, jpeg_CreateDecompress)
RE_LIB(0x0053D26A, jpeg_destroy_decompress)
RE_LIB(0x0053D28C, jpeg_read_header)
RE_LIB(0x0053D7E9, jpeg_finish_decompress)
RE_LIB(0x0053D900, jpeg_SetFileService)
RE_LIB(0x0053D90D, jpeg_stdio_src)
RE_LIB(0x0053DAF0, jpeg_std_error)
RE_LIB(0x0053DDA0, jpeg_SetMemoryService)
RE_LIB(0x0053DE80, jpeg_start_decompress)
RE_LIB(0x0053E10F, jpeg_read_scanlines)

// ---- DirectX ----
RE_LIB(0x005BB08A, DirectSoundCreate@12)
RE_LIB(0x005BB090, DirectSoundEnumerateA@8)
RE_LIB(0x005BB096, DirectDrawEnumerateExA@12)
RE_LIB(0x005BB09C, DirectDrawCreate@12)
RE_LIB(0x005BC438, DirectInputCreateA@16)

#endif
