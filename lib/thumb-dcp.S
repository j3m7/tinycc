/* Run time functions of the ARM EABI for the Thumb target: the sum, difference
   and product of doubles by the RP2350's double-precision coprocessor.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty. */

/* The coprocessor's instructions for each of the three, in their order, and the
   multiplication between them are those of the Raspberry Pi Pico SDK
   (src/rp2_common/hardware_dcp/include/hardware/dcp_canned.inc.S), which is
   under this licence. A program that is passed on has to have it with it:

   Copyright 2020 (c) 2020 Raspberry Pi (Trading) Ltd.

   Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
   following conditions are met:

   1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
      disclaimer.

   2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
      disclaimer in the documentation and/or other materials provided with the distribution.

   3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products
      derived from this software without specific prior written permission.

   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
   INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
   DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
   SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
   SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
   WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
   THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE. */

/* The coprocessor (RP2350 datasheet, 3.6.2) has two numbers, X and Y, each
   taken apart into sign, exponent and a mantissa with its highest one in bit
   62. It rounds to nearest and ties to even, but takes subnormal numbers for
   zero, and gives zero for them. So its result counts only when the exponent
   shows that this made no difference; all others, zero, infinity and NaN too,
   come from the functions in thumb-dbl.c, with the bits these have. A product
   that isn't subnormal is right: with a factor taken for zero it would be zero
   or NaN. In a sum, a number below 2^-1022 taken for zero is lost in the
   rounding if the result has an exponent (as in the format) of 55 or more:
   then half a unit, also of the next smaller power of two, is 2^-1022 at least.

   A sum or product that goes on in software leaves the coprocessor half way.
   That does no harm, as each begins with writing X and Y.

   Whoever switches between tasks saves the coprocessor's state, also in the
   middle of these. r9 is the base of the data with -mfdpic, and else unused. */

    .syntax unified
    .arch armv8-m.main

#define FUNC(name) .align 2; .global name; .type name, %function; name:
#define END(name) .size name, .-name

    .bss
    .align 2
    .type usable, %object
    .size usable, 4
usable:
    .space 4

    .text

/* The only place that finds the word, for all of this file: WHERE before a
   function, and ADDRESS as its first instructions. */
#ifdef __FDPIC__
#define WHERE(n) .align 2; where##n: .word usable(GOTOFF)
#define ADDRESS(r, n)              \
    ldr r, where##n               ;\
    add r, r9
#else
#define WHERE(n) .align 2; where##n: .word usable - . - 12
#define ADDRESS(r, n)              \
    ldr r, where##n               ;\
    add r, pc /* 12 after the word */
#endif

/* void __thumb_has(unsigned): what the processor has that this program may use,
   for the start-up code to say. Bit 0: this coprocessor, with number 4. Without
   a call it is not used. */
    WHERE(0)
FUNC(__thumb_has)
    ADDRESS(r1, 0)
    and r0, r0, #1
    str r0, [r1]
    bx lr
END(__thumb_has)

/* first and second: the numbers; how: add or subtract; op: what the result is
   read as. The first read leaves the state as it is, for its upper half. */
#define SUM(name, n, soft, first, second, how, op) \
    WHERE(n)                      ;\
FUNC(name)                        ;\
    ADDRESS(r12, n)               ;\
    ldr r12, [r12]                ;\
    cmp r12, #0                   ;\
    beq soft                      ;\
    push {lr}                     ;\
    mcrr p4, #1, first, c0        ;\
    mcrr p4, #1, second, c1       ;\
    cdp p4, #0, c0, c0, c1, #0    ;\
    cdp p4, #1, c0, c0, c1, how   ;\
    cdp p4, #8, c0, c0, c0, #1    ;\
    mrrc2 p4, op, r12, lr, c0     ;\
    ubfx lr, lr, #20, #11         ;\
    sub lr, lr, #55               ;\
    cmp lr, #2047 - 55            ;\
    bhs other##n                  ;\
    mrrc p4, op, r0, r1, c0       ;\
    pop {pc}                      ;\
other##n:                         ;\
    pop {lr}                      ;\
    b soft                        ;\
END(name)

#define A r0, r1
#define B r2, r3
SUM(__aeabi_dadd, 1, __thumb_dadd, A, B, #0, #1)
SUM(__aeabi_dsub, 2, __thumb_dsub, A, B, #1, #3)
SUM(__aeabi_drsub, 3, __thumb_drsub, B, A, #1, #3)

/* The mantissas are multiplied here, and the coprocessor gets the upper half of
   the product, after whether the lower one is 0. */
    WHERE(4)
FUNC(__aeabi_dmul)
    ADDRESS(r12, 4)
    ldr r12, [r12]
    cmp r12, #0
    beq __thumb_dmul
    push {r4-r8, lr}
    mcrr p4, #1, r0, r1, c0
    mcrr p4, #1, r2, r3, c1
    mrrc p4, #0, r4, r5, c4       /* X's mantissa */
    mrrc p4, #0, r6, r7, c5       /* Y's */
    umull r12, r8, r4, r6
    mov lr, #0
    umlal r8, lr, r4, r7          /* less than 2^64, as r5 and r7 are below 2^31 */
    umlal r8, lr, r5, r6
    mcrr p4, #2, r12, r8, c0
    mov r4, #0
    umlal lr, r4, r5, r7
    mcrr p4, #3, lr, r4, c0       /* the exponent and the sign too */
    cdp p4, #8, c0, c0, c0, #1
    mrrc2 p4, #5, r12, lr, c0
    ubfx lr, lr, #20, #11
    sub lr, lr, #1
    cmp lr, #2040                 /* (2046 has no encoding: the largest go the long way) */
    bhs 1f
    mrrc p4, #5, r0, r1, c0
    pop {r4-r8, pc}
1:
    pop {r4-r8, lr}
    b __thumb_dmul
END(__aeabi_dmul)
