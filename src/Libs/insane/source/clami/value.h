// Addresses in script values.
//
// A script value has 32 bits, also when it is an address: scripts keep object pointers and strings in "long" variables and
// arrays, calculate with them, and natives read and write those as s32. Where pointers are larger, a value is made of two
// parts: the upper 4 bits name one of a few areas of 256 MB of the address space, the rest is the place in it (value.c).
// An area gets its number when the first address in it becomes a value, and keeps it. A neighbouring area gets the neighbouring
// number, so that p + n is right across their border. All conversions between values and addresses are these two functions.
#pragma once
#include <stdint.h>

#if UINTPTR_MAX > 0xffffffffu
int32_t Clami_ValueOfPointer(const void *p);
void *Clami_PointerOfValue(int32_t value);   // a number that is no address stays that number
#else
static inline int32_t Clami_ValueOfPointer(const void *p) { return (int32_t)(uintptr_t)p; }
static inline void *Clami_PointerOfValue(int32_t value) { return (void *)value; }
#endif
