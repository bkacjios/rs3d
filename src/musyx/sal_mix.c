// lib/musyx/sal: the per-voice mixing kernels of the live mixer ("engine 1"), the MMX bus
// initialisation and the final bus -> s16 output conversion (0059ae19-0059ae89, 0059b9c9-0059cdd5).
//
// The kernels are hand-written assembler in the original (register allocation, an unrolled
// body of four output samples, out-of-line loop-wrap fixups); they are ported as assembler, the
// same instructions in the same order, with GAS macros for the repeated blocks. salBusInitMMX
// and salOutFloat are compiler-generated C with an inline asm block, so they are C here (the MMX
// block of salBusInitMMX stays inline MMX).
//
// What a kernel does (salMix builds the parameter block `p`, see SalMixParams in sal.c):
//
//     for each group of 4 output samples (p->numSamples / 4 groups, numSamples is a multiple of 4):
//         for each of the 4 samples:
//             x = interpolate(p->sample, pos)          // 4-tap, 64 phases (MMX, Q0, Q1) or s[pos + 1] (Q2, Q3)
//             pos += step (16.16 in posInt:posFrac, step = stepInt:stepFrac)
//             if (pos >= p->wrapAt) pos -= p->wrapAt - p->wrapTo          // loop / end-of-sample fixup
//             bus_k[i] += x * gain_k                                      // k = R, L, surround, aux
//         gain_k += step_k                                                // ramp, once per group
//     p->posInt / p->posFrac = pos; p->lastOut = x * gain of the last sample, per bus
//
// Kernel   Interpolation   Buses                  Arithmetic
// MMX      4-tap, Q15      R, L, surround, aux    s16 buses, saturating (paddsw)
// Q0       4-tap float     R, L, surround, aux    f32 buses, x87
// Q1       4-tap float     R, L                   f32 buses, x87
// Q2       nearest         R, L, surround, aux    f32 buses, x87
// Q3       nearest         R, L                   f32 buses, x87
//
// Register use (all kernels): esi = p, ebx = posFrac (32-bit fraction), edi = posInt (sample
// index), ebp = group counter, eax = sample pointer / bus pointer, ecx = interpolation phase
// (frac >> 26) and loop test, edx = second bus pointer. The x87 gains live on the FPU stack
// for the whole loop: st(0) = gain R, st(1) = gain L, st(2) = surround, st(3) = aux (as many as the
// kernel has buses). The shift by 26 gives the phase; the carry of `add ebx, stepFrac` feeds
// `adc edi, stepInt`; `sub ecx, wrapAt` sets the sign flag that `jns` tests after the (flag
// neutral) FPU instructions in between.
//
// Original quirks kept:
//  - The 4-tap kernels read s[pos .. pos + 3] without wrapping at wrapAt (streams carry 4 guard
//    samples), the nearest kernels read s[pos + 1].
//  - MMX kernel: the gain registers of a bus are the qwords at +0 and +4 of its 4 x s32 gain
//    group (the second one overlaps the first), so the four samples of a group use the gains
//    of lanes 0, 1, 1, 2 and lane 3 is never read; the step is added to all three loaded lanes.
//  - salOutFloat takes the sign of a saturated LEFT sample from the RIGHT bus.
//  - Q1 and Q3 do not write lastOut[2], lastOut[3] (salMix zeroes them).
#include "re/hook.h"
#include "musyx/sal_mix.h"

#include <stdint.h>

#define g_salBusRight     RE_GLOBAL(0x007C1624, void*)
#define g_salBusLeft      RE_GLOBAL(0x007C1628, void*)
#define g_salBusSurround  RE_ARRAY(0x007C162C, void*)      // [2], double buffered
#define g_salBusAux       RE_ARRAY(0x007C1634, void*)      // [64] ring
#define g_salSurroundToggle RE_GLOBAL(0x007C1738, uint8_t)
#define g_salAuxRingIdx   RE_GLOBAL(0x007C1739, uint8_t)
#define g_salDeclick      RE_ARRAY(0x007C1750, int32_t)    // [4]; s32 in MMX mode
#define g_salClipBits     RE_GLOBAL(0x00641978, int32_t)   // 32767.0f, compared as an integer bit pattern

// Equates for the assembler: SAL_MIXPARAMS offsets and the original globals the kernels use.
__asm__(
    ".intel_syntax noprefix\n"
    /* SAL_MIXPARAMS (built on salMix's stack, 0xd0 bytes) */
    ".equ MP_fgain,    0x00\n"                       /* float kernels: f32 gain[4] = R, L, surround, aux */
    ".equ MP_fstep,    0x10\n"                       /* float kernels: f32 gain step per group of 4 samples, same order */
    ".equ MP_gainR,    0x00\n"                       /* MMX kernel: s32 gain[4] per bus (lanes), R */
    ".equ MP_gainL,    0x10\n"                       /* L */
    ".equ MP_gainS,    0x20\n"                       /* surround */
    ".equ MP_gainA,    0x30\n"                       /* aux */
    ".equ MP_stepR,    0x40\n"                       /* MMX kernel: s32 step[4] per bus (per group of 4 samples), same order */
    ".equ MP_stepL,    0x50\n"
    ".equ MP_stepS,    0x60\n"
    ".equ MP_stepA,    0x70\n"
    ".equ MP_sample,   0x80\n"                       /* s16* PCM data */
    ".equ MP_busR,     0x84\n"                       /* bus write pointers, advanced as samples are written */
    ".equ MP_busL,     0x88\n"
    ".equ MP_busS,     0x8c\n"
    ".equ MP_busA,     0x90\n"
    ".equ MP_wrapAt,   0x94\n"                       /* loopStart + loopLength, or end + 8 */
    ".equ MP_wrapTo,   0x98\n"                       /* loopStart, or end */
    ".equ MP_stepInt,  0x9c\n"                       /* pitch >> 16 */
    ".equ MP_stepFrac, 0xa0\n"                       /* pitch << 16 */
    ".equ MP_posInt,   0xa4\n"
    ".equ MP_posFrac,  0xa8\n"
    ".equ MP_count,    0xac\n"                       /* number of samples, multiple of 4 */
    ".equ MP_lastOut,  0xb0\n"                       /* last x * gain per bus: f32[4] (MMX: 4 x s16 per bus, 0xb0 R, 0xb8 L, 0xc0 S, 0xc8 A) */
    /* original globals */
    ".equ G_salMmxOnes,      " RE_ASM_ADDR(0x0064156c) "\n"           /* s16[4] {1,1,1,1} */
    ".equ G_salInterpTabQ15, " RE_ASM_ADDR(0x00641574) "\n"           /* s16[64][4]: 4-tap interpolation kernel, Q15 */
    ".equ G_salInterpTabF,   " RE_ASM_ADDR(0x007bf220) "\n"           /* f32[64][4]: the same * 2^-15 */
    "\n"
    /* ---- macros shared by the kernels ---- */
    /* Entry: save registers (the original also saves ebp, esi, edi a second time), esi = p, ebx = posFrac, */
    /* edi = posInt, ebp = number of samples. */
    ".macro KERNEL_ENTER\n"
    "    push ebp\n"
    "    mov ebp, esp\n"
    "    push ebx\n"
    "    push esi\n"
    "    push edi\n"
    "    push esi\n"
    "    push edi\n"
    "    push ebp\n"
    "    mov esi, dword ptr [ebp+8]\n"
    "    mov ebx, dword ptr [esi+MP_posFrac]\n"
    "    mov edi, dword ptr [esi+MP_posInt]\n"
    "    mov ebp, dword ptr [esi+MP_count]\n"
    ".endm\n"
    ".macro KERNEL_LEAVE\n"
    "    pop ebp\n"
    "    pop edi\n"
    "    pop esi\n"
    "    pop edi\n"
    "    pop esi\n"
    "    pop ebx\n"
    "    pop ebp\n"
    "    ret\n"
    ".endm\n"
    /* After the last group: write the position back and leave. */
    ".macro KERNEL_STORE_POS exit\n"
    "    mov dword ptr [esi+MP_posFrac], ebx\n"
    "    mov dword ptr [esi+MP_posInt], edi\n"
    "    jmp \\exit\n"
    ".endm\n"
    /* Out-of-line loop wrap: pos = (pos - wrapAt) + wrapTo, then back into the unrolled body. */
    ".macro WRAP_STUB wrap, back\n"
    "\\wrap:\n"
    "    mov edi, ecx\n"
    "    add edi, dword ptr [esi+MP_wrapTo]\n"
    "    jmp \\back\n"
    ".endm\n"
    /* Advance the position by the step and test it against wrapAt (sets SF for `jns wrap`). */
    /* 4-tap float sample: x = sum of 4 taps s[pos..pos+3] * table[frac >> 26]; leaves x in st(0). */
    ".macro TAP4_FLOAT wrap, back\n"
    "    mov eax, dword ptr [esi+MP_sample]\n"
    "    mov ecx, ebx\n"
    "    fild word ptr [eax+edi*2]\n"
    "    fild word ptr [eax+edi*2+2]\n"
    "    fild word ptr [eax+edi*2+4]\n"
    "    shr ecx, 26\n"                              /* phase 0..63 */
    "    fild word ptr [eax+edi*2+6]\n"
    "    shl ecx, 4\n"                               /* 4 floats per phase */
    "    add ebx, dword ptr [esi+MP_stepFrac]\n"
    "    fmul dword ptr [ecx+G_salInterpTabF+0xc]\n"
    "    fxch st(1)\n"
    "    fmul dword ptr [ecx+G_salInterpTabF+8]\n"
    "    fxch st(2)\n"
    "    fmul dword ptr [ecx+G_salInterpTabF+4]\n"
    "    fxch st(3)\n"
    "    fmul dword ptr [ecx+G_salInterpTabF]\n"
    "    fxch st(2)\n"
    "    faddp st(1), st\n"
    "    adc edi, dword ptr [esi+MP_stepInt]\n"
    "    mov ecx, edi\n"
    "    sub ecx, dword ptr [esi+MP_wrapAt]\n"
    "    faddp st(1), st\n"
    "    jns \\wrap\n"
    "\\back:\n"
    "    faddp st(1), st\n"
    ".endm\n"
    /* nearest sample: x = s[pos + 1]; leaves x in st(0). */
    ".macro NEAREST_FLOAT wrap, back\n"
    "    mov eax, dword ptr [esi+MP_sample]\n"
    "    fild word ptr [eax+edi*2+2]\n"
    "    add ebx, dword ptr [esi+MP_stepFrac]\n"
    "    adc edi, dword ptr [esi+MP_stepInt]\n"
    "    mov ecx, edi\n"
    "    sub ecx, dword ptr [esi+MP_wrapAt]\n"
    "    jns \\wrap\n"
    "\\back:\n"
    ".endm\n"
    /* Four buses (R, S via eax/edx first, then L, aux): bus += x * gain. st(0) = x, gains in st(4..7). */
    ".macro OUT4\n"
    "    mov eax, dword ptr [esi+MP_busR]\n"
    "    mov edx, dword ptr [esi+MP_busS]\n"
    "    fld st(0)\n"
    "    fld st(0)\n"
    "    fld st(0)\n"
    "    fmul st, st(4)\n"
    "    fxch st(3)\n"
    "    fmul st, st(5)\n"
    "    fxch st(2)\n"
    "    fmul st, st(6)\n"
    "    fxch st(1)\n"
    "    fmul st, st(7)\n"
    "    fxch st(3)\n"
    "    fadd dword ptr [eax]\n"
    "    fxch st(1)\n"
    "    fadd dword ptr [edx]\n"
    "    fxch st(1)\n"
    "    fstp dword ptr [eax]\n"
    "    fstp dword ptr [edx]\n"
    "    add eax, 4\n"
    "    add edx, 4\n"
    "    mov dword ptr [esi+MP_busR], eax\n"
    "    mov dword ptr [esi+MP_busS], edx\n"
    "    mov eax, dword ptr [esi+MP_busL]\n"
    "    mov edx, dword ptr [esi+MP_busA]\n"
    "    fadd dword ptr [eax]\n"
    "    fxch st(1)\n"
    "    fadd dword ptr [edx]\n"
    "    fxch st(1)\n"
    "    fstp dword ptr [eax]\n"
    "    fstp dword ptr [edx]\n"
    "    add eax, 4\n"
    "    add edx, 4\n"
    "    mov dword ptr [esi+MP_busL], eax\n"
    "    mov dword ptr [esi+MP_busA], edx\n"
    ".endm\n"
    /* Last sample of a group: same, but also records x * gain in lastOut, then ramps the four gains. */
    ".macro OUT4_LAST\n"
    "    mov eax, dword ptr [esi+MP_busR]\n"
    "    mov edx, dword ptr [esi+MP_busS]\n"
    "    fld st(0)\n"
    "    fld st(0)\n"
    "    fld st(0)\n"
    "    fmul st, st(4)\n"
    "    fxch st(3)\n"
    "    fmul st, st(5)\n"
    "    fxch st(2)\n"
    "    fmul st, st(6)\n"
    "    fxch st(1)\n"
    "    fmul st, st(7)\n"
    "    fxch st(3)\n"
    "    fst dword ptr [esi+MP_lastOut]\n"
    "    fadd dword ptr [eax]\n"
    "    fxch st(1)\n"
    "    fst dword ptr [esi+MP_lastOut+8]\n"
    "    fadd dword ptr [edx]\n"
    "    fxch st(1)\n"
    "    fstp dword ptr [eax]\n"
    "    fstp dword ptr [edx]\n"
    "    add eax, 4\n"
    "    add edx, 4\n"
    "    mov dword ptr [esi+MP_busR], eax\n"
    "    mov dword ptr [esi+MP_busS], edx\n"
    "    mov eax, dword ptr [esi+MP_busL]\n"
    "    mov edx, dword ptr [esi+MP_busA]\n"
    "    fst dword ptr [esi+MP_lastOut+4]\n"
    "    fadd dword ptr [eax]\n"
    "    fxch st(1)\n"
    "    fst dword ptr [esi+MP_lastOut+12]\n"
    "    fadd dword ptr [edx]\n"
    "    fxch st(1)\n"
    "    fstp dword ptr [eax]\n"
    "    fstp dword ptr [edx]\n"
    "    add eax, 4\n"
    "    add edx, 4\n"
    "    mov dword ptr [esi+MP_busL], eax\n"
    "    mov dword ptr [esi+MP_busA], edx\n"
    "    fadd dword ptr [esi+MP_fstep]\n"
    "    fxch st(1)\n"
    "    fadd dword ptr [esi+MP_fstep+4]\n"
    "    fxch st(2)\n"
    "    fadd dword ptr [esi+MP_fstep+8]\n"
    "    fxch st(3)\n"
    "    fadd dword ptr [esi+MP_fstep+12]\n"
    "    fxch st(3)\n"
    "    fxch st(2)\n"
    "    fxch st(1)\n"
    ".endm\n"
    /* Two buses (R, L): bus += x * gain. st(0) = x, gains in st(2), st(3). */
    ".macro OUT2\n"
    "    mov eax, dword ptr [esi+MP_busR]\n"
    "    mov edx, dword ptr [esi+MP_busL]\n"
    "    fld st(0)\n"
    "    fmul st, st(2)\n"
    "    fxch st(1)\n"
    "    fmul st, st(3)\n"
    "    fxch st(1)\n"
    "    fadd dword ptr [eax]\n"
    "    fxch st(1)\n"
    "    fadd dword ptr [edx]\n"
    "    fxch st(1)\n"
    "    fstp dword ptr [eax]\n"
    "    fstp dword ptr [edx]\n"
    "    add eax, 4\n"
    "    add edx, 4\n"
    "    mov dword ptr [esi+MP_busR], eax\n"
    "    mov dword ptr [esi+MP_busL], edx\n"
    ".endm\n"
    ".macro OUT2_LAST\n"
    "    mov eax, dword ptr [esi+MP_busR]\n"
    "    mov edx, dword ptr [esi+MP_busL]\n"
    "    fld st(0)\n"
    "    fmul st, st(2)\n"
    "    fxch st(1)\n"
    "    fmul st, st(3)\n"
    "    fxch st(1)\n"
    "    fst dword ptr [esi+MP_lastOut]\n"
    "    fadd dword ptr [eax]\n"
    "    fxch st(1)\n"
    "    fst dword ptr [esi+MP_lastOut+4]\n"
    "    fadd dword ptr [edx]\n"
    "    fxch st(1)\n"
    "    fstp dword ptr [eax]\n"
    "    fstp dword ptr [edx]\n"
    "    add eax, 4\n"
    "    add edx, 4\n"
    "    mov dword ptr [esi+MP_busR], eax\n"
    "    mov dword ptr [esi+MP_busL], edx\n"
    "    fadd dword ptr [esi+MP_fstep]\n"
    "    fxch st(1)\n"
    "    fadd dword ptr [esi+MP_fstep+4]\n"
    "    fxch st(1)\n"
    ".endm\n"
    /* MMX: one 4-tap sample (4 s16 taps * Q15 row -> two partial sums, >> 15). */
    ".macro TAP4_MMX mm, wrap, back\n"
    "    mov ecx, ebx\n"
    "    movq \\mm, qword ptr [eax+edi*2]\n"
    "    shr ecx, 26\n"                              /* phase 0..63 */
    "    add ebx, dword ptr [esi+MP_stepFrac]\n"
    "    pmaddwd \\mm, qword ptr [ecx*8+G_salInterpTabQ15]\n"
    "    adc edi, dword ptr [esi+MP_stepInt]\n"
    "    mov ecx, edi\n"
    "    sub ecx, dword ptr [esi+MP_wrapAt]\n"
    "    jns \\wrap\n"
    "\\back:\n"
    "    psrad \\mm, 15\n"
    ".endm\n"
    /* MMX: load the gain lanes of one pair of buses. */
    ".macro MMX_GAIN_LOAD a0, a1, b0, b1\n"
    "    movq mm4, qword ptr [esi+\\a0]\n"
    "    movq mm5, qword ptr [esi+\\a1]\n"
    "    movq mm6, qword ptr [esi+\\b0]\n"
    "    movq mm7, qword ptr [esi+\\b1]\n"
    ".endm\n"
    /* MMX: with mm0 = 4 samples (s16), mm4..mm7 = the gain lanes just loaded: take the high words of the */
    /* gains (Q15), ramp the gains by their steps, scale the samples, record the result in lastOut, add it */
    /* saturating into the two buses. busA/busB are the bus pointer fields, outA/outB the lastOut offsets. */
    ".macro MMX_BUS_PAIR a0, a1, b0, b1, sa0, sa1, sb0, sb1, busA, busB, outA, outB\n"
    "    movq mm1, mm4\n"
    "    movq mm3, mm5\n"
    "    psrad mm1, 16\n"
    "    psrad mm3, 16\n"
    "    packssdw mm1, mm3\n"                        /* gains of bus A, s16 x 4 */
    "    movq mm2, mm6\n"
    "    movq mm3, mm7\n"
    "    psrad mm2, 16\n"
    "    psrad mm3, 16\n"
    "    packssdw mm2, mm3\n"                        /* gains of bus B */
    "    paddd mm4, qword ptr [esi+\\sa0]\n"
    "    paddd mm5, qword ptr [esi+\\sa1]\n"
    "    paddd mm6, qword ptr [esi+\\sb0]\n"
    "    paddd mm7, qword ptr [esi+\\sb1]\n"
    "    movq qword ptr [esi+\\a0], mm4\n"
    "    movq qword ptr [esi+\\a1], mm5\n"
    "    movq qword ptr [esi+\\b0], mm6\n"
    "    movq qword ptr [esi+\\b1], mm7\n"
    "    movq mm4, mm0\n"
    "    movq mm5, mm0\n"
    "    pmullw mm4, mm1\n"
    "    pmulhw mm1, mm0\n"
    "    pmullw mm5, mm2\n"
    "    pmulhw mm2, mm0\n"
    "    mov eax, dword ptr [esi+\\busA]\n"
    "    mov edx, dword ptr [esi+\\busB]\n"
    "    movq mm3, mm4\n"
    "    punpcklwd mm4, mm1\n"
    "    punpckhwd mm3, mm1\n"
    "    psrad mm4, 15\n"
    "    psrad mm3, 15\n"
    "    packssdw mm4, mm3\n"                        /* (x * gain A) >> 15, saturated */
    "    add eax, 8\n"
    "    add edx, 8\n"
    "    movq mm6, mm5\n"
    "    punpcklwd mm5, mm2\n"
    "    punpckhwd mm6, mm2\n"
    "    psrad mm5, 15\n"
    "    psrad mm6, 15\n"
    "    packssdw mm5, mm6\n"                        /* (x * gain B) >> 15, saturated */
    "    movq qword ptr [esi+\\outA], mm4\n"
    "    movq qword ptr [esi+\\outB], mm5\n"
    "    paddsw mm4, qword ptr [eax-8]\n"
    "    paddsw mm5, qword ptr [edx-8]\n"
    "    movq qword ptr [eax-8], mm4\n"
    "    movq qword ptr [edx-8], mm5\n"
    "    mov dword ptr [esi+\\busA], eax\n"
    "    mov dword ptr [esi+\\busB], edx\n"
    ".endm\n"
        ".att_syntax prefix\n");

// ---------------------------------------------------------------------------------------------
// 0059b9c9  salMixVoiceMMX: the quality-0 kernel on a CPU with MMX. Four s16 buses (R, L, surround, aux).
// Per group of 4 samples: four 4-tap Q15 interpolations (pmaddwd with the table row of the phase,
// >> 15, the two partial sums added and packed to s16), then for each bus pair the gain lanes are
// ramped, applied (pmullw/pmulhw, >> 15) and added saturating into the bus.
__attribute__((naked)) void __cdecl salMixVoiceMMX(void* params)
{
    __asm__(
        ".intel_syntax noprefix\n"
        "    KERNEL_ENTER\n"
        "    shr ebp, 2\n"                           /* groups of 4 samples */
        ".Lmmx_group:\n"
        "    mov eax, dword ptr [esi+MP_sample]\n"
        "    TAP4_MMX mm0, .Lmmx_wrap1, .Lmmx_wrapped1\n"
        "    TAP4_MMX mm1, .Lmmx_wrap2, .Lmmx_wrapped2\n"
        "    packssdw mm0, mm1\n"                    /* (a0 a1 b0 b1): two partial sums per sample */
        "    pmaddwd mm0, qword ptr [G_salMmxOnes]\n" /* (a0 + a1, b0 + b1) = samples 0, 1 */
        "    TAP4_MMX mm2, .Lmmx_wrap3, .Lmmx_wrapped3\n"
        "    TAP4_MMX mm3, .Lmmx_wrap4, .Lmmx_wrapped4\n"
        "    packssdw mm2, mm3\n"
        "    pmaddwd mm2, qword ptr [G_salMmxOnes]\n" /* samples 2, 3 */
        /* bus pair R, L */
        "    MMX_GAIN_LOAD MP_gainR, MP_gainR+4, MP_gainL, MP_gainL+4\n"
        "    packssdw mm0, mm2\n"                    /* the 4 samples as s16 (saturated) */
        "    MMX_BUS_PAIR MP_gainR, MP_gainR+4, MP_gainL, MP_gainL+4, MP_stepR, MP_stepR+4, MP_stepL, MP_stepL+4, MP_busR, MP_busL, MP_lastOut, MP_lastOut+8\n"
        /* bus pair surround, aux */
        "    MMX_GAIN_LOAD MP_gainS, MP_gainS+4, MP_gainA, MP_gainA+4\n"
        "    MMX_BUS_PAIR MP_gainS, MP_gainS+4, MP_gainA, MP_gainA+4, MP_stepS, MP_stepS+4, MP_stepA, MP_stepA+4, MP_busS, MP_busA, MP_lastOut+16, MP_lastOut+24\n"
        "    dec ebp\n"
        "    jne .Lmmx_group\n"
        "    KERNEL_STORE_POS .Lmmx_exit\n"
        "    WRAP_STUB .Lmmx_wrap1, .Lmmx_wrapped1\n"
        "    WRAP_STUB .Lmmx_wrap2, .Lmmx_wrapped2\n"
        "    WRAP_STUB .Lmmx_wrap3, .Lmmx_wrapped3\n"
        "    WRAP_STUB .Lmmx_wrap4, .Lmmx_wrapped4\n"
        ".Lmmx_exit:\n"
        "    emms\n"
        "    KERNEL_LEAVE\n"
        ".att_syntax prefix\n");
}
RE_HOOK(0x0059B9C9, salMixVoiceMMX);

// ---------------------------------------------------------------------------------------------
// 0059c530  salMixVoiceQ0: float, 4-tap interpolation, four buses (R, L, surround, aux).
__attribute__((naked)) void __cdecl salMixVoiceQ0(void* params)
{
    __asm__(
        ".intel_syntax noprefix\n"
        "    KERNEL_ENTER\n"
        "    fld dword ptr [esi+MP_fgain+12]\n"      /* gains on the x87 stack: aux, surround, L, R (R on top) */
        "    fld dword ptr [esi+MP_fgain+8]\n"
        "    fld dword ptr [esi+MP_fgain+4]\n"
        "    fld dword ptr [esi+MP_fgain]\n"
        "    shr ebp, 2\n"                           /* groups of 4 samples */
        ".Lq0_group:\n"
        "    TAP4_FLOAT .Lq0_wrap1, .Lq0_wrapped1\n"
        "    OUT4\n"
        "    TAP4_FLOAT .Lq0_wrap2, .Lq0_wrapped2\n"
        "    OUT4\n"
        "    TAP4_FLOAT .Lq0_wrap3, .Lq0_wrapped3\n"
        "    OUT4\n"
        "    TAP4_FLOAT .Lq0_wrap4, .Lq0_wrapped4\n"
        "    OUT4_LAST\n"
        "    dec ebp\n"
        "    jne .Lq0_group\n"
        "    KERNEL_STORE_POS .Lq0_exit\n"
        "    WRAP_STUB .Lq0_wrap1, .Lq0_wrapped1\n"
        "    WRAP_STUB .Lq0_wrap2, .Lq0_wrapped2\n"
        "    WRAP_STUB .Lq0_wrap3, .Lq0_wrapped3\n"
        "    WRAP_STUB .Lq0_wrap4, .Lq0_wrapped4\n"
        ".Lq0_exit:\n"
        "    fcompp\n"                               /* pop the four gains */
        "    fcompp\n"
        "    KERNEL_LEAVE\n"
        ".att_syntax prefix\n");
}
RE_HOOK(0x0059C530, salMixVoiceQ0);

// ---------------------------------------------------------------------------------------------
// 0059cdd5  salMixVoiceQ1: float, 4-tap interpolation, R and L only.
__attribute__((naked)) void __cdecl salMixVoiceQ1(void* params)
{
    __asm__(
        ".intel_syntax noprefix\n"
        "    KERNEL_ENTER\n"
        "    fld dword ptr [esi+MP_fgain+4]\n"
        "    fld dword ptr [esi+MP_fgain]\n"
        "    shr ebp, 2\n"
        ".Lq1_group:\n"
        "    TAP4_FLOAT .Lq1_wrap1, .Lq1_wrapped1\n"
        "    OUT2\n"
        "    TAP4_FLOAT .Lq1_wrap2, .Lq1_wrapped2\n"
        "    OUT2\n"
        "    TAP4_FLOAT .Lq1_wrap3, .Lq1_wrapped3\n"
        "    OUT2\n"
        "    TAP4_FLOAT .Lq1_wrap4, .Lq1_wrapped4\n"
        "    OUT2_LAST\n"
        "    dec ebp\n"
        "    jne .Lq1_group\n"
        "    KERNEL_STORE_POS .Lq1_exit\n"
        "    WRAP_STUB .Lq1_wrap1, .Lq1_wrapped1\n"
        "    WRAP_STUB .Lq1_wrap2, .Lq1_wrapped2\n"
        "    WRAP_STUB .Lq1_wrap3, .Lq1_wrapped3\n"
        "    WRAP_STUB .Lq1_wrap4, .Lq1_wrapped4\n"
        ".Lq1_exit:\n"
        "    fcompp\n"                               /* pop the two gains */
        "    KERNEL_LEAVE\n"
        ".att_syntax prefix\n");
}
RE_HOOK(0x0059CDD5, salMixVoiceQ1);

// ---------------------------------------------------------------------------------------------
// 0059c8fd  salMixVoiceQ2: float, no interpolation (s[pos + 1]), four buses.
__attribute__((naked)) void __cdecl salMixVoiceQ2(void* params)
{
    __asm__(
        ".intel_syntax noprefix\n"
        "    KERNEL_ENTER\n"
        "    fld dword ptr [esi+MP_fgain+12]\n"
        "    fld dword ptr [esi+MP_fgain+8]\n"
        "    fld dword ptr [esi+MP_fgain+4]\n"
        "    fld dword ptr [esi+MP_fgain]\n"
        "    shr ebp, 2\n"
        ".Lq2_group:\n"
        "    NEAREST_FLOAT .Lq2_wrap1, .Lq2_wrapped1\n"
        "    OUT4\n"
        "    NEAREST_FLOAT .Lq2_wrap2, .Lq2_wrapped2\n"
        "    OUT4\n"
        "    NEAREST_FLOAT .Lq2_wrap3, .Lq2_wrapped3\n"
        "    OUT4\n"
        "    NEAREST_FLOAT .Lq2_wrap4, .Lq2_wrapped4\n"
        "    OUT4_LAST\n"
        "    dec ebp\n"
        "    jne .Lq2_group\n"
        "    KERNEL_STORE_POS .Lq2_exit\n"
        "    WRAP_STUB .Lq2_wrap1, .Lq2_wrapped1\n"
        "    WRAP_STUB .Lq2_wrap2, .Lq2_wrapped2\n"
        "    WRAP_STUB .Lq2_wrap3, .Lq2_wrapped3\n"
        "    WRAP_STUB .Lq2_wrap4, .Lq2_wrapped4\n"
        ".Lq2_exit:\n"
        "    fcompp\n"
        "    fcompp\n"
        "    KERNEL_LEAVE\n"
        ".att_syntax prefix\n");
}
RE_HOOK(0x0059C8FD, salMixVoiceQ2);

// ---------------------------------------------------------------------------------------------
// 0059cbe6  salMixVoiceQ3: float, no interpolation, R and L only.
__attribute__((naked)) void __cdecl salMixVoiceQ3(void* params)
{
    __asm__(
        ".intel_syntax noprefix\n"
        "    KERNEL_ENTER\n"
        "    fld dword ptr [esi+MP_fgain+4]\n"
        "    fld dword ptr [esi+MP_fgain]\n"
        "    shr ebp, 2\n"
        ".Lq3_group:\n"
        "    NEAREST_FLOAT .Lq3_wrap1, .Lq3_wrapped1\n"
        "    OUT2\n"
        "    NEAREST_FLOAT .Lq3_wrap2, .Lq3_wrapped2\n"
        "    OUT2\n"
        "    NEAREST_FLOAT .Lq3_wrap3, .Lq3_wrapped3\n"
        "    OUT2\n"
        "    NEAREST_FLOAT .Lq3_wrap4, .Lq3_wrapped4\n"
        "    OUT2_LAST\n"
        "    dec ebp\n"
        "    jne .Lq3_group\n"
        "    KERNEL_STORE_POS .Lq3_exit\n"
        "    WRAP_STUB .Lq3_wrap1, .Lq3_wrapped1\n"
        "    WRAP_STUB .Lq3_wrap2, .Lq3_wrapped2\n"
        "    WRAP_STUB .Lq3_wrap3, .Lq3_wrapped3\n"
        "    WRAP_STUB .Lq3_wrap4, .Lq3_wrapped4\n"
        ".Lq3_exit:\n"
        "    fcompp\n"
        "    KERNEL_LEAVE\n"
        ".att_syntax prefix\n");
}
RE_HOOK(0x0059CBE6, salMixVoiceQ3);

// ---------------------------------------------------------------------------------------------
// 0059bca4  salBusInitMMX: start of a tick in MMX mode. The four declick accumulators (s32) are
// clamped to s16 and splatted over 4 lanes; then for every group of 4 frames
//     R[i] = sat16(dc0 - surroundPrev[i])     L[i] = sat16(dc1 + surroundPrev[i])
//     surround[i] = dc2                       aux[i] = dc3
// (surroundPrev is the surround bus of the previous tick, folded in as +S on the left, -S on the right).
__attribute__((target("mmx"))) void __cdecl salBusInitMMX(uint32_t n)
{
    int16_t* aux = (int16_t*)g_salBusAux[g_salAuxRingIdx];
    int16_t* surround = (int16_t*)g_salBusSurround[g_salSurroundToggle];
    int16_t* surroundPrev = (int16_t*)g_salBusSurround[g_salSurroundToggle ^ 1];

    uint64_t dc[4];      // clamped accumulator replicated into 4 s16 lanes: R, L, surround, aux
    for (int b = 0; b < 4; ++b) {
        int32_t v = g_salDeclick[b];
        if (v > 0x7fff) v = 0x7fff;
        else if (v < -0x8000) v = -0x8000;
        dc[b] = (uint64_t)(uint16_t)v * 0x0001000100010001ull;
    }

    void* busR = g_salBusRight;
    void* busL = g_salBusLeft;
    uint32_t groups = n >> 2;
    __asm__ volatile(
        "movq %[dc0], %%mm4\n\t"
        "movq %[dc1], %%mm5\n\t"
        "movq %[dc2], %%mm6\n\t"
        "movq %[dc3], %%mm7\n"
        "1:\n\t"
        "movq (%%esi), %%mm0\n\t"
        "movq %%mm4, %%mm1\n\t"
        "movq %%mm5, %%mm2\n\t"
        "psubsw %%mm0, %%mm1\n\t"       // R = dc0 - surroundPrev
        "addl $8, %%esi\n\t"
        "paddsw %%mm0, %%mm2\n\t"       // L = dc1 + surroundPrev
        "addl $8, %%ebx\n\t"
        "movq %%mm1, -8(%%ebx)\n\t"
        "addl $8, %%edx\n\t"
        "movq %%mm2, -8(%%edx)\n\t"
        "addl $8, %%edi\n\t"
        "movq %%mm6, -8(%%edi)\n\t"     // surround = dc2
        "addl $8, %%eax\n\t"
        "movq %%mm7, -8(%%eax)\n\t"     // aux = dc3
        "loop 1b\n\t"
        "emms"
        : "+S"(surroundPrev), "+D"(surround), "+a"(aux), "+b"(busR), "+d"(busL), "+c"(groups)
        : [dc0] "m"(dc[0]), [dc1] "m"(dc[1]), [dc2] "m"(dc[2]), [dc3] "m"(dc[3])
        : "mm0", "mm1", "mm2", "mm3", "mm4", "mm5", "mm6", "mm7", "memory", "cc");
}
RE_HOOK(0x0059BCA4, salBusInitMMX);

// 0059ae19  salOutMMX: the buses already hold s16 samples; interleave left and right.
void __fastcall salOutMMX(int16_t* out, uint32_t n)
{
    const int16_t* l = (const int16_t*)g_salBusLeft;
    const int16_t* r = (const int16_t*)g_salBusRight;
    for (; n != 0; --n) {
        *out++ = *l++;
        *out++ = *r++;
    }
}
RE_HOOK(0x0059AE19, salOutMMX);

// fld f32 [p]; fistp i16: x87 conversion to s16 (rounds with the current control word, to nearest even by default).
static inline int16_t fistp16(const float* p)
{
    int16_t r;
    __asm__("flds %1\n\tfistps %0" : "=m"(r) : "m"(*p) : "st");
    return r;
}

// 0059ae89  salOutFloat: float buses -> interleaved s16 (left first). A sample whose magnitude
// bits compare above 32767.0f as integers (also inf and NaN) is clamped to 32767 / -32768.
// Original bug: when the LEFT sample is clamped, the sign is taken from the RIGHT sample.
// n == 0 runs 2^32 frames (do-while, `dec ecx; jne`).
void __cdecl salOutFloat(int16_t* out, uint32_t n)
{
    const float* l = (const float*)g_salBusLeft;
    const float* r = (const float*)g_salBusRight;
    do {
        int32_t lbits = *(const int32_t*)l, rbits = *(const int32_t*)r;
        if ((lbits & 0x7fffffff) > g_salClipBits) *out++ = rbits < 0 ? (int16_t)0x8000 : (int16_t)0x7fff;
        else *out++ = fistp16(l);
        if ((rbits & 0x7fffffff) > g_salClipBits) *out++ = rbits < 0 ? (int16_t)0x8000 : (int16_t)0x7fff;
        else *out++ = fistp16(r);
        l++; r++;
    } while (--n);
}
RE_HOOK(0x0059AE89, salOutFloat);
