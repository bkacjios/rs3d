// Addresses in script values where pointers have more than 32 bits: see value.h. Not part of the original.
#include "Libs/insane/source/clami/value.h"

#if UINTPTR_MAX > 0xffffffffu
#include <stdlib.h>
#include "re/hook.h"

enum { AREA_BITS = 28, AREAS = 16 };

// The area of each number, plus 1; 0 = not used. Number 0 is never used: small numbers and NULL are no addresses. The scripts
// run on the game's main thread only.
static uintptr_t s_areas[AREAS];

static int IsFree(int i) { return i > 0 && i < AREAS && s_areas[i] == 0; }

static int NumberOf(uintptr_t area)
{
    int number = 0;
    for (int i = 1; i < AREAS; i++) {
        if (s_areas[i] == area + 1)
            return i;
        if (s_areas[i] == area && IsFree(i + 1))
            number = i + 1;
        else if (s_areas[i] == area + 2 && IsFree(i - 1))
            number = i - 1;
    }
    for (int gap = 1; gap >= 0 && number == 0; gap--)   // first one with free neighbours
        for (int i = AREAS - 2; i > 1; i--)             // 1 and the last one are for neighbours
            if (IsFree(i) && (!gap || (IsFree(i - 1) && IsFree(i + 1))))
                number = i;                             // the lowest: positive values, as the original's addresses were
    if (number == 0) {
        re_Log("scripts use addresses in more areas of memory than there are numbers");
        abort();
    }
    s_areas[number] = area + 1;
    return number;
}

int32_t Clami_ValueOfPointer(const void *p)
{
    const uintptr_t a = (uintptr_t)p;
    if (a == 0)
        return 0;
    return (int32_t)((uint32_t)NumberOf(a >> AREA_BITS) << AREA_BITS | (uint32_t)(a & ((1u << AREA_BITS) - 1)));
}

void *Clami_PointerOfValue(int32_t value)
{
    const uint32_t v = (uint32_t)value, place = v & ((1u << AREA_BITS) - 1);
    const int i = (int)(v >> AREA_BITS);
    uintptr_t area = s_areas[i];
    if (area == 0 && i > 0) {      // calculated from an address in the area below or above: a little past its end or start
        if (place < 1u << (AREA_BITS - 1))
            area = s_areas[i - 1] != 0 ? s_areas[i - 1] + 1 : 0;
        else if (i < AREAS - 1 && s_areas[i + 1] > 1)
            area = s_areas[i + 1] - 1;
    }
    if (area == 0)
        return (void *)(uintptr_t)v;
    return (void *)((area - 1) << AREA_BITS | place);
}
#endif
