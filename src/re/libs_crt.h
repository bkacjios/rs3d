// Parts of the MSVC 5 debug CRT whose behaviour the game can see. Included by src/re/libs.c and by the test
// tests/insane/t_libs.c, which compares them with the original code. Define KEEP first.
#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef __i386__
// 0059e094, 0059e334 (cos, sin): the x87 instruction on the double argument, result left in st(0) with 64 bits of
// mantissa; 0x27f is the control word they run under. Arguments of 2^63 and more are reduced by pi * 2^62 first.
static inline uint16_t re_SetCw(uint16_t cw)
{
    uint16_t old;
    __asm__ volatile("fnstcw %0\n\tfldcw %1" : "=m"(old) : "m"(cw));
    return old;
}
static inline void re_RestoreCw(uint16_t cw) { __asm__ volatile("fldcw %0" : : "m"(cw)); }

#define RE_TRIG(name, op)                                                                                  \
    KEEP long double __cdecl name(double x)                                                                \
    {                                                                                                      \
        static const uint8_t piBig[10] = {0x35, 0xc2, 0x68, 0x21, 0xa2, 0xda, 0x0f, 0xc9, 0x3e, 0x40};     \
        uint16_t cw = re_SetCw(0x27f);                                                                     \
        long double r;                                                                                     \
        __asm__ volatile(op "\n\tfnstsw %%ax\n\tsahf\n\tjnp 2f\n\t"                                        \
                         "fldt %2\n\tfxch %%st(1)\n1:\tfprem1\n\tfnstsw %%ax\n\tsahf\n\tjp 1b\n\t"         \
                         "fstp %%st(1)\n\t" op "\n2:"                                                      \
                         : "=t"(r) : "0"((long double)x), "m"(piBig) : "ax", "cc", "st(7)", "st(6)");      \
        re_RestoreCw(cw);                                                                                  \
        return r;                                                                                          \
    }
RE_TRIG(re_cos, "fcos")
RE_TRIG(re_sin, "fsin")

// 0059e274: precision control stays as the caller has it, rounding to nearest.
KEEP long double __cdecl re_sqrt(double x)
{
    uint16_t cw;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    re_SetCw((cw & 0x300) | 0x7f);
    long double r;
    __asm__ volatile("fsqrt" : "=t"(r) : "0"((long double)x));
    re_RestoreCw(cw);
    return r;
}

// 005a3e10 (_CIacos): argument and result in st(0). atan2(sqrt((1+x)*(1-x)), x); the choice of the case goes by the
// value rounded to double, the calculation uses the register value.
KEEP long double __cdecl re_acosx(long double x)
{
    double d = (double)x;
    uint16_t cw;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    re_SetCw((cw & 0x300) | 0x7f);
    long double r;
    if (d == 1.0)
        r = 0.0L;
    else if (d == -1.0)
        __asm__ volatile("fldpi" : "=t"(r));
    else
        __asm__ volatile("fld1\n\tfadd %%st(1)\n\tfld1\n\tfsub %%st(2)\n\tfmulp\n\tfsqrt\n\tfxch %%st(1)\n\tfpatan"
                         : "=t"(r) : "0"(x) : "st(7)", "st(6)");
    re_RestoreCw(cw);
    return r;
}
#ifdef __ELF__
#define RE_SYM(n) #n
#else
#define RE_SYM(n) "_" #n
#endif
__asm__(".text\n.globl " RE_SYM(re_CIacos) "\n" RE_SYM(re_CIacos) ":\n\tsubl $12, %esp\n\tfstpt (%esp)\n\tcall "
        RE_SYM(re_acosx) "\n\taddl $12, %esp\n\tret\n");

// 0059e3d0: the CRT goes by a table of operand classes: 0 for a zero of either sign, NaN for an infinite y.
KEEP long double __cdecl re_fmod(double x, double y)
{
    if (y - y != 0.0 || x - x != 0.0 || y == 0.0)
        return __builtin_nanl("");
    if (x == 0.0)
        return 0.0L;
    long double r;
    __asm__ volatile("1:\tfprem\n\tfnstsw %%ax\n\tsahf\n\tjp 1b" : "=t"(r) : "0"((long double)x), "u"((long double)y)
                     : "ax", "cc");
    return r;
}

// 0059e160
KEEP long double __cdecl re_fabs(double x)
{
    long double r;
    __asm__("fabs" : "=t"(r) : "0"((long double)x));
    return r;
}

// 0059e600
KEEP long double __cdecl re_ceil(double x)
{
    uint16_t cw = re_SetCw(0x1b3f | 0x40);
    long double r;
    __asm__ volatile("frndint" : "=t"(r) : "0"((long double)x));
    re_RestoreCw(cw);
    return r;
}

#else
// No x87 (ARM): the C library's in double, the widest type there is. The special cases are the CRT's.
KEEP long double __cdecl re_cos(double x) { return __builtin_cos(x); }
KEEP long double __cdecl re_sin(double x) { return __builtin_sin(x); }
KEEP long double __cdecl re_sqrt(double x) { return __builtin_sqrt(x); }
KEEP long double __cdecl re_CIacos(long double x) { return __builtin_acos((double)x); }
KEEP long double __cdecl re_fmod(double x, double y)
{
    if (y - y != 0.0 || x - x != 0.0 || y == 0.0)
        return __builtin_nanl("");
    if (x == 0.0)
        return 0.0L;
    return __builtin_fmod(x, y);
}
KEEP long double __cdecl re_fabs(double x) { return __builtin_fabs(x); }
KEEP long double __cdecl re_ceil(double x) { return __builtin_ceil(x); }
#endif

// 0059f350: median-of-nothing quicksort (middle element as pivot) with a selection sort for 8 or fewer elements. Kept
// because the order of equal elements depends on it.
typedef int(__cdecl* re_CompareFn)(const void*, const void*);

static void re_Swap(char* a, char* b, uint32_t width)
{
    if (a != b)
        while (width--) {
            char t = *a;
            *a++ = *b;
            *b++ = t;
        }
}

static void re_ShortSort(char* lo, char* hi, uint32_t width, re_CompareFn comp)
{
    while (hi > lo) {
        char* max = lo;
        for (char* p = lo + width; p <= hi; p += width)
            if (comp(p, max) > 0)
                max = p;
        re_Swap(max, hi, width);
        hi -= width;
    }
}

KEEP void __cdecl re_qsort(void* base, uint32_t num, uint32_t width, re_CompareFn comp)
{
    char *loStack[30], * hiStack[30];
    int sp = 0;
    if (num < 2 || width == 0)
        return;
    char* lo = base;
    char* hi = lo + width * (num - 1);
    for (;;) {
        uint32_t size = (uint32_t)(hi - lo) / width + 1;
        if (size <= 8) {
            re_ShortSort(lo, hi, width, comp);
        } else {
            char* mid = lo + (size / 2) * width;
            re_Swap(mid, lo, width);
            char* l = lo;
            char* h = hi + width;
            for (;;) {
                do
                    l += width;
                while (l <= hi && comp(l, lo) <= 0);
                do
                    h -= width;
                while (h > lo && comp(h, lo) >= 0);
                if (h < l)
                    break;
                re_Swap(l, h, width);
            }
            re_Swap(lo, h, width);
            if (h - 1 - lo >= hi - l) {
                if (lo + width < h) {
                    loStack[sp] = lo;
                    hiStack[sp] = h - width;
                    sp++;
                }
                if (l < hi) {
                    lo = l;
                    continue;
                }
            } else {
                if (l < hi) {
                    loStack[sp] = l;
                    hiStack[sp] = hi;
                    sp++;
                }
                if (lo + width < h) {
                    hi = h - width;
                    continue;
                }
            }
        }
        if (--sp < 0)
            return;
        lo = loStack[sp];
        hi = hiStack[sp];
    }
}

// 005a16d0
KEEP void* __cdecl re_bsearch(const void* key, const void* base, uint32_t num, uint32_t width, re_CompareFn compare)
{
    char* lo = (char*)base;
    char* hi = (char*)base + ((ptrdiff_t)num - 1) * (ptrdiff_t)width;
    // a table that was never filled (0xcd bytes) has no end: in the original the address wraps, and the search is over at once
    if ((uint64_t)num * width > 0x7fffffff)
        return NULL;
    while (lo <= hi) {
        uint32_t half = num >> 1;
        if (half != 0) {
            char* mid = lo + ((num & 1) ? half : half - 1) * width;
            int r = compare(key, mid);
            if (r == 0)
                return mid;
            if (r < 0) {
                hi = mid - width;
                num = (num & 1) ? half : half - 1;
            } else {
                lo = mid + width;
                num = half;
            }
        } else if (num != 0) {
            return compare(key, lo) ? NULL : lo;
        } else {
            break;
        }
    }
    return NULL;
}

// 0059f720, 0059fb70, 005a00f0: the debug heap fills new memory with 0xcd and freed memory with 0xdd, and puts 4 bytes
// of 0xfd behind every block. The game reads uninitialised memory in places, so the patterns are kept. The guard bytes
// are not checked on free (the original reports a damaged block in a message box).
#define RE_GUARD 4
#ifdef __APPLE__
#include <malloc/malloc.h>
#define _msize malloc_size
#elif !defined(_WIN32)
#include <malloc.h>
#define _msize malloc_usable_size   // may be more than was asked for
#endif
KEEP void* __cdecl re_malloc(uint32_t size)
{
    if (size > 0xffffffe0u - 0x24)
        return NULL;
    uint8_t* p = malloc(size + RE_GUARD);
    if (p) {
        memset(p, 0xcd, size);
#ifndef _WIN32
        memset(p + size, 0xcd, _msize(p) - size);
#endif
        memset(p + size, 0xfd, RE_GUARD);
    }
    return p;
}

KEEP void __cdecl re_free(void* p)
{
    if (!p)
        return;
    memset(p, 0xdd, _msize(p));
    free(p);
}

KEEP void* __cdecl re_realloc(void* p, uint32_t size)
{
    if (!p)
        return re_malloc(size);
    if (size == 0) {
        re_free(p);
        return NULL;
    }
    if (size > 0xffffffe0u - 0x24)
        return NULL;
    uint32_t old = (uint32_t)_msize(p);
#ifndef _WIN32
    while (old > RE_GUARD && ((uint8_t*)p)[old - 1] != 0xfd)
        old--;                      // what re_malloc left behind the guard bytes
#endif
    old = old > RE_GUARD ? old - RE_GUARD : 0;
    uint8_t* q = realloc(p, size + RE_GUARD);
    if (q) {
        if (size > old)
            memset(q + old, 0xcd, size - old);
#ifndef _WIN32
        memset(q + size, 0xcd, _msize(q) - size);
#endif
        memset(q + size, 0xfd, RE_GUARD);
    }
    return q;
}
