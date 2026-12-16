// insane differential harness: the original EXE is mapped at 0x400000 in a 32-bit Linux process.
// The clami sources (Code.c, Exec.c, Symbol.c) are compiled separately and linked in; their RE_HOOKs
// are collected (re_RegisterHook) and written over the original functions only for the "new" run.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#ifndef __cdecl
#define __cdecl __attribute__((cdecl))
#define __stdcall __attribute__((stdcall))
#define __fastcall __attribute__((fastcall))
#define __thiscall __attribute__((thiscall))
#endif
#define ARENA 0x30000000u
#define ARENA_SZ 0x1000000u
#define GLO 0x5e8000u
#define GHI 0x7e1000u
