// Palette quantizer helpers of the INSANE graphics library (0x51c400..0x51d12d). The funcmap files
// them under FILE/stdfile.c; they belong to the O_graph / image code (see Quantize.c, which calls
// Pal_FindNearestColorFwd).
//
// Colours are 4-byte RGBX entries (r, g, b, unused). The median-cut quantizer keeps its boxes in
// g_palBoxes[256] (0x6b4988, 0x40 bytes each) and g_palBoxCount.

#include <stdbool.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/FILE/file.h"

#define g_palBoxes      RE_ARRAY(0x006B4988, PalBox)   // [256]
#define g_palBoxCount   RE_GLOBAL(0x006B8988, s32)


s32 __cdecl Pal_NearestOrBox(void *pal, s32 first, s32 count, s32 r, s32 g, s32 b); // Quantize.c

// @ 0x0051c400  Pal_FindNearestColorFwd
// Returns whatever Pal_NearestOrBox returns (the callers use it as a palette index).
s32 __cdecl Pal_FindNearestColorFwd(void *pal, s32 first, s32 count, s32 r, s32 g, s32 b)
{
    return Pal_NearestOrBox(pal, first, count, r, g, b);
}
RE_HOOK(0x0051C400, Pal_FindNearestColorFwd);

// @ 0x0051c425  Pal_FindNearestColor
// Linear search of pal[first .. first+count) for the entry closest to (r,g,b) with the weights
// 3 (red), 5 (green), 2 (blue). Returns first + best index (first if count <= 0).
s32 __cdecl Pal_FindNearestColor(u8 *pal, s32 first, s32 count, s32 r, s32 g, s32 b)
{
    s32 bestDist = 10000000;
    s32 best = 0;
    const u8 *p = pal + first * 4;
    for (s32 i = 0; i < count; i++, p += 4) {
        s32 dr = r - p[0], dg = g - p[1], db = b - p[2];
        s32 d = dr * dr * 3 + dg * 5 * dg + db * db * 2;
        if (d < bestDist) {
            best = i;
            bestDist = d;
        }
    }
    return best + first;
}
RE_HOOK(0x0051C425, Pal_FindNearestColor);

// @ 0x0051c4e0  Pal_Histogram
// hist[256] += weight per pixel index. rect {x, y, w, h} selects an area (NULL = whole bitmap);
// clear zeroes hist first. The original's whole-bitmap branch below the rect test is unreachable
// (rect is never NULL after the default is filled in).
void __cdecl Pal_Histogram(PalBitmap *bm, s32 *rect, s32 *hist, s32 weight, s32 clear)
{
    s32 whole[4];
    if (!rect) {
        rect = whole;
        whole[0] = 0;
        whole[1] = 0;
        whole[2] = bm->width;
        whole[3] = bm->height;
    }
    if (clear)
        memset(hist, 0, 0x400);
    const u8 *p = bm->pixels + rect[0] + rect[1] * bm->width;
    for (s32 rows = rect[3]; rows != 0; rows--) {
        for (s32 cols = rect[2]; cols != 0; cols--, p++)
            hist[*p] += weight;
        p += bm->width - rect[2];
    }
}
RE_HOOK(0x0051C4E0, Pal_Histogram);

// @ 0x0051c61d  Pal_MedianCut
// Splits the weighted colours into boxCount boxes (g_palBoxes), orders the boxes by 3r+5g+2b of
// their means (bubble sort) and writes the means to outPal (RGB of each 4-byte entry) and the box
// weights to outWeight; either may be NULL.
void __cdecl Pal_MedianCut(u8 *colors, s32 *hist, s32 count, s32 boxCount, u8 *outPal, s32 *outWeight);

// @ 0x0051cb26  Pal_BoxComputeStats
// Weight, mean (rounded up) and sum of squares about the mean per channel of the colours inside
// box (lo inclusive, hi exclusive). An empty box gets variance -1.0 so it is never split.
void __cdecl Pal_BoxComputeStats(PalBox *box, u8 *colors, s32 count, s32 *hist)
{
    double sum[3] = {0, 0, 0};
    double sumSq[3] = {0, 0, 0};
    for (int c = 0; c < 3; c++)
        box->var[c] = 0;
    box->weight = 0;

    const u8 *col = colors;
    for (s32 i = 0; i < count; i++, col += 4) {
        if (hist[i] == 0)
            continue;
        if (col[0] < box->lo[0] || col[0] >= box->hi[0])
            continue;
        if (col[1] < box->lo[1] || col[1] >= box->hi[1])
            continue;
        if (col[2] < box->lo[2] || col[2] >= box->hi[2])
            continue;
        box->weight += hist[i];
        for (int c = 0; c < 3; c++) {
            sum[c] = (double)col[c] * hist[i] + sum[c];
            sumSq[c] = (double)col[c] * (double)col[c] * hist[i] + sumSq[c];
        }
    }
    if (box->weight != 0) {
        for (int c = 0; c < 3; c++) {
            box->mean[c] = (s32)(((double)box->weight + sum[c] - 1.0) / box->weight);
            box->var[c] = sumSq[c] - (double)box->weight * box->mean[c] * box->mean[c];
        }
    } else {
        for (int c = 0; c < 3; c++) {
            box->var[c] = -1.0;
        }
    }
}
RE_HOOK(0x0051CB26, Pal_BoxComputeStats);

// @ 0x0051cd7e  Pal_SplitLargestBox
// Finds the box/channel with the largest variance (first one wins ties, strictly greater), copies
// the box to boxes[n] and cuts both at the mean of that channel, then refreshes their stats.
void __cdecl Pal_SplitLargestBox(PalBox *boxes, s32 n, u8 *colors, s32 count, s32 *hist)
{
    s32 bestBox = 0;
    s32 bestChan = 0;
    double bestVar = 0.0;
    for (s32 i = 0; i < n; i++) {
        if (boxes[i].weight == 0)
            continue;
        for (s32 c = 0; c < 3; c++) {
            if (boxes[i].var[c] > bestVar) {
                bestVar = boxes[i].var[c];
                bestBox = i;
                bestChan = c;
            }
        }
    }
    boxes[n] = boxes[bestBox];
    boxes[bestBox].hi[bestChan] = boxes[bestBox].mean[bestChan];
    boxes[n].lo[bestChan] = boxes[bestBox].hi[bestChan];
    Pal_BoxComputeStats(&boxes[bestBox], colors, count, hist);
    Pal_BoxComputeStats(&boxes[n], colors, count, hist);
}
RE_HOOK(0x0051CD7E, Pal_SplitLargestBox);

void __cdecl Pal_MedianCut(u8 *colors, s32 *hist, s32 count, s32 boxCount, u8 *outPal, s32 *outWeight)
{
    for (int c = 0; c < 3; c++) {
        g_palBoxes[0].lo[c] = 0;
        g_palBoxes[0].hi[c] = 0x100;
    }
    Pal_BoxComputeStats(g_palBoxes, colors, count, hist);
    for (g_palBoxCount = 1; g_palBoxCount < boxCount; g_palBoxCount++)
        Pal_SplitLargestBox(g_palBoxes, g_palBoxCount, colors, count, hist);

    bool swapped;
    do {
        swapped = false;
        for (s32 i = 0; i < boxCount - 1; i++) {
            s32 a = g_palBoxes[i].mean[0] * 3 + g_palBoxes[i].mean[1] * 5 + g_palBoxes[i].mean[2] * 2;
            s32 b = g_palBoxes[i + 1].mean[0] * 3 + g_palBoxes[i + 1].mean[1] * 5 + g_palBoxes[i + 1].mean[2] * 2;
            if (a > b) {
                PalBox tmp = g_palBoxes[i];
                g_palBoxes[i] = g_palBoxes[i + 1];
                g_palBoxes[i + 1] = tmp;
                swapped = true;
            }
        }
    } while (swapped);

    for (s32 i = 0; i < boxCount; i++) {
        if (outPal) {
            outPal[i * 4] = (u8)g_palBoxes[i].mean[0];
            outPal[i * 4 + 1] = (u8)g_palBoxes[i].mean[1];
            outPal[i * 4 + 2] = (u8)g_palBoxes[i].mean[2];
        }
        if (outWeight)
            outWeight[i] = g_palBoxes[i].weight;
    }
}
RE_HOOK(0x0051C61D, Pal_MedianCut);

// @ 0x0051c842  Pal_BuildBoxTable
// Median-cuts pal[first .. first+count) (packed 0x00BBGGRR dwords, every colour weighted 10) into
// count boxes and writes one PalBoxRec per box: its inclusive RGB bounds, the index of the first
// palette colour inside it (left untouched when none is) and count. Always returns 0.
s32 __cdecl Pal_BuildBoxTable(PalBoxRec *out, u32 *pal, s32 first, s32 count)
{
    s32 weights[0x400];
    for (s32 i = 0; i < 0x400; i++)
        weights[i] = 10;
    Pal_MedianCut((u8 *)(pal + first), weights, count, count, NULL, NULL);

    for (s32 i = 0; i < count; i++) {
        for (s32 j = 0; j < count; j++) {
            s32 r = pal[j + first] & 0xff;
            s32 g = (pal[j + first] >> 8) & 0xff;
            s32 b = (pal[j + first] >> 16) & 0xff;
            if (r >= g_palBoxes[i].lo[0] && r < g_palBoxes[i].hi[0] &&
                g >= g_palBoxes[i].lo[1] && g < g_palBoxes[i].hi[1] &&
                b >= g_palBoxes[i].lo[2] && b < g_palBoxes[i].hi[2]) {
                out[i].index = (u8)(first + j);
                break;
            }
        }
        out[i].lo[0] = (u8)g_palBoxes[i].lo[0];
        out[i].lo[1] = (u8)g_palBoxes[i].lo[1];
        out[i].lo[2] = (u8)g_palBoxes[i].lo[2];
        out[i].count = (u8)count;
        out[i].hi[0] = (u8)(g_palBoxes[i].hi[0] - 1);
        out[i].hi[1] = (u8)(g_palBoxes[i].hi[1] - 1);
        out[i].hi[2] = (u8)(g_palBoxes[i].hi[2] - 1);
    }
    return 0;
}
RE_HOOK(0x0051C842, Pal_BuildBoxTable);

// @ 0x0051ca71  Pal_LookupBoxTable
// Palette index of the first box that contains (r,g,b); 0 when none does.
u8 __cdecl Pal_LookupBoxTable(PalBoxRec *tab, s32 count, u8 r, u8 g, u8 b)
{
    for (; count != 0; count--, tab++) {
        if (r >= tab->lo[0] && r <= tab->hi[0] && g >= tab->lo[1] && g <= tab->hi[1] &&
            b >= tab->lo[2] && b <= tab->hi[2])
            return tab->index;
    }
    return 0;
}
RE_HOOK(0x0051CA71, Pal_LookupBoxTable);

// @ 0x0051cee0  Pal_FindDarkestBrightest
// Indices (relative to first) of the entries with the smallest and largest r+g+b. Quirks kept: the
// brightest search skips entry 0 and takes the last of equals; the darkest takes the last of equals.
// The darkest/brightest outputs may be NULL; they are only written when a candidate is found.
void __cdecl Pal_FindDarkestBrightest(u8 *pal, s32 first, s32 count, s32 *darkest, s32 *brightest)
{
    s32 maxSum = 0;
    s32 minSum = 1000;
    const u8 *p = pal + first * 4;
    for (s32 i = 0; i < count; i++, p += 4) {
        s32 sum = p[0] + p[1] + p[2];
        if (i != 0 && sum >= maxSum) {
            maxSum = sum;
            if (brightest)
                *brightest = i;
        }
        if (sum <= minSum) {
            minSum = sum;
            if (darkest)
                *darkest = i;
        }
    }
}
RE_HOOK(0x0051CEE0, Pal_FindDarkestBrightest);

// @ 0x0051cfb1  Pal_ComputeAutoLevels
// Contrast and brightness (clamped to -100..100) that stretch the palette's min..max channel value
// to 0..255. When max <= min the outputs keep the caller's values (only clamped).
void __cdecl Pal_ComputeAutoLevels(u8 *pal, s32 count, s32 *contrast, s32 *brightness)
{
    s32 maxV = -1;
    s32 minV = 0x100;
    for (s32 i = 0; i < count; i++) {
        for (int c = 0; c < 3; c++) {
            if (pal[i * 4 + c] > maxV)
                maxV = pal[i * 4 + c];
        }
        for (int c = 0; c < 3; c++) {
            if (pal[i * 4 + c] < minV)
                minV = pal[i * 4 + c];
        }
    }
    if (minV < maxV) {
        *contrast = 0x7f80 / (maxV - minV) - 0x80;
        *brightness = (0x80 - minV) * 0xff / (maxV - minV) - 0x80;
    }
    if (*contrast > 100)
        *contrast = 100;
    if (*contrast < -100)
        *contrast = -100;
    if (*brightness > 100)
        *brightness = 100;
    if (*brightness < -100)
        *brightness = -100;
}
RE_HOOK(0x0051CFB1, Pal_ComputeAutoLevels);

// @ 0x0051d12d  Pal_ApplyLevels
// dst = clamp(src * (contrast + 128) / 128 - contrast + brightness, 0, 255) for r, g, b; the
// fourth byte is copied.
void __cdecl Pal_ApplyLevels(u8 *dst, s32 count, s32 contrast, s32 brightness, u8 *src)
{
    for (s32 i = 0; i < count; i++) {
        for (int c = 0; c < 3; c++) {
            s32 v = (src[i * 4 + c] * (contrast + 0x80)) / 128 - contrast + brightness;
            dst[i * 4 + c] = v > 0xff ? 0xff : (v < 0 ? 0 : (u8)v);
        }
        dst[i * 4 + 3] = src[i * 4 + 3];
    }
}
RE_HOOK(0x0051D12D, Pal_ApplyLevels);
