/* Run time functions of the ARM EABI for the Thumb target: the division of
   doubles by the RP2350's double-precision coprocessor.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty. */

/* The coprocessor's instructions, and those between them, are the sequence
   "with correct rounding" of the Raspberry Pi Pico SDK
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

/* The coprocessor (thumb-dcp.S) gives a quotient that is rounded right, unless
   a number on either side or the result is subnormal. So the exponents are
   looked at before: with the dividend's in 512 to 1535 and the divisor's in 516
   to 1531 (as in the format) the result's is in 3 to 2042, and no number is
   zero, infinity or NaN. Everything else is divided in whole numbers.

   With the chip's table for 1/Y, for all numbers: 1/Y is less than 2^-28.8 off
   after the two steps, what the quotient's upper half leaves fits into its word,
   and the quotient is off by less than a third of half a unit before the last
   step, which then rounds it right (tests/thumb-ddiv-proof.c). */

    .syntax unified
    .arch armv8-m.main

#include "thumb-dcp.h"

    .text

    WHERE(0)
FUNC(__aeabi_ddiv)
    ADDRESS(r12, 0)
    ldr r12, [r12]
    cmp r12, #0
    beq __thumb_ddiv_int
    eor r12, r1, r1, lsl #1       /* 512 to 1535: the upper two bits differ */
    tst r12, #0x40000000
    beq __thumb_ddiv_int
    lsl r12, r3, #1
    sub r12, r12, #0x40800000     /* 516 */
    cmp r12, #0x7f000000          /* and 1016 more */
    bhs __thumb_ddiv_int
    mcrr p4, #1, r0, r1, c0
    mcrr p4, #1, r2, r3, c1
    mrrc p4, #2, r0, r1, c1       /* about 1/Y, and Y's upper half */
    umull r1, r2, r0, r1
    mvn r2, r2, lsl #2
    smmlar r0, r2, r0, r0
    smmulr r2, r2, r2
    smmlar r0, r2, r0, r0
    sub r12, r0, r0, lsr #31      /* 1/Y, better */
    mrrc p4, #0, r2, r3, c4       /* X's mantissa */
    smmulr r1, r12, r3            /* the quotient's upper half */
    mrrc p4, #1, r2, r3, c5       /* Y's */
    umull r2, r0, r1, r2
    mla r0, r1, r3, r0
    mrrc p4, #4, r2, r3, c4
    sub r0, r2, r0                /* what it leaves */
    smmulr r2, r0, r12
    lsr r3, r1, #4
    adds r0, r2, r1, lsl #28
    adc r1, r3, r2, asr #31       /* the quotient */
    orr r0, r0, r1, lsr #21
    bic r0, r0, r1, lsr #22
    bic r0, r0, #7                /* up to half a unit: does it leave anything? */
    mrrc p4, #7, r2, r3, c5
    umull r3, r12, r0, r2
    mrrc p4, #7, r2, r3, c5
    mla r12, r0, r3, r12
    mla r12, r1, r2, r12
    mrrc p4, #0, r2, r3, c4
    sub r12, r12, r2, lsl #18
    orr r0, r0, r12, lsr #29
    sub r0, r0, #1
    mcrr p4, #4, r0, r1, c0       /* the exponent and the sign too */
    cdp p4, #8, c0, c0, c0, #1
    mrrc p4, #7, r0, r1, c0
    bx lr
END(__aeabi_ddiv)
