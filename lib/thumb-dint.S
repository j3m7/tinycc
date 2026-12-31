/* Run time functions of the ARM EABI for the Thumb target: division of doubles,
   comparisons, and conversions to and from int and float, in whole numbers.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty. */

/* thumb-dbl.c says the same in C, for other machines and as what these are
   tested against (thumb-dint-test.py). r9 isn't used: it can be the base of
   the data. */

    .syntax unified
    .arch armv8-m.main

#define FUNC(name) .align 2; .global name; .type name, %function; name:
#define END(name) .size name, .-name

    .text

/* Division. The numbers' mantissas a and b have 53 bits, and with 1 <= a/b < 2
   (a doubled if need be) what is looked for is q = floor((a/b - 1) * 2^54): two
   bits more than the result has. Half a unit exactly doesn't occur in a
   quotient, so (q + 2) >> 2 is rounded right, whatever is left.

   X = 2^31 / (b / 2^53) comes from 16 bits by a division and one step of
   Newton's. It is never too large, and too small by less than 2^-28 of it:
   2.25 * 2^-30 from the step, 2^-30 from b's lower bits, 2^-31 from rounding.
   Two digits of 27 bits come from it, never too large. The first leaves a
   remainder below 1.6 b, so with the second q is right or too small by one.
   That makes a difference only when it ends in 01, and is looked at then.

   Zero, subnormal numbers, infinity and NaN, on either side, are for C.

   __aeabi_ddiv (thumb-ddiv.S) comes here when it can't use the coprocessor. */
FUNC(__thumb_ddiv_int)
    push {r4-r8, lr}
    ubfx r12, r1, #20, #11
    ubfx lr, r3, #20, #11
    movw r5, #2046
    sub r4, r12, #1
    cmp r4, r5
    bhs 9f
    sub r4, lr, #1
    cmp r4, r5
    bhs 9f
    sub r12, r12, lr
    addw r4, r12, #1021
    movw r5, #2044
    cmp r4, r5                    /* so the result's exponent is 1 to 2045 */
    bhs 9f
    eor r6, r1, r3
    ubfx r1, r1, #0, #20
    ubfx r3, r3, #0, #20
    orr r1, r1, #0x100000
    orr r3, r3, #0x100000
    subs r0, r0, r2               /* a - b */
    sbcs r1, r1, r3
    bhs 1f
    adds r0, r0, r0               /* 2a - b */
    adc r1, r1, r1
    adds r0, r0, r2
    adc r1, r1, r3
    sub r12, r12, #1
1:
    lsl r4, r3, #10
    orr r4, r4, r2, lsr #22
    add r4, r4, #1                /* b's upper 31 bits, rounded up */
    lsr r5, r4, #15
    add r5, r5, #1
    mov r7, #-1
    udiv r5, r7, r5               /* x = 2^16 / b */
    umull r7, r8, r4, r5
    mov lr, #0x8000
    rsbs r7, r7, #0
    sbc r8, lr, r8                /* 2^47 (1 - b x), below 2^33 */
    lsr r7, r7, #2
    orr r7, r7, r8, lsl #30
    lsl r8, r5, #2
    umull lr, r8, r8, r7
    add r4, r8, r5, lsl #15       /* X = x + x (1 - b x) */
    lsl r5, r1, #11
    orr r5, r5, r0, lsr #21
    umull lr, r5, r5, r4
    lsr r5, r5, #4                /* the first digit */
    lsl r1, r1, #27
    orr r1, r1, r0, lsr #5
    lsl r0, r0, #27
    umull r7, r8, r5, r2
    mla r8, r5, r3, r8
    subs r0, r0, r7
    sbc r1, r1, r8                /* what it leaves */
    lsl r7, r1, #10
    orr r7, r7, r0, lsr #22
    umull lr, r7, r7, r4
    lsr r7, r7, #3                /* the second */
    lsl r4, r5, #27
    lsr r5, r5, #5
    adds r4, r4, r7
    adc r5, r5, #0                /* q */
    and lr, r4, #3
    cmp lr, #1
    beq 3f
2:
    adds r4, r4, #2
    adc r5, r5, #0
    lsr r0, r4, #2
    orr r0, r0, r5, lsl #30
    addw r12, r12, #1023
    lsr r1, r5, #2
    add r1, r1, r12, lsl #20      /* (a carry raises the exponent) */
    and r6, r6, #0x80000000
    orr r1, r1, r6
    pop {r4-r8, pc}
3:
    lsl r1, r1, #27
    orr r1, r1, r0, lsr #5
    lsl r0, r0, #27
    umull lr, r8, r7, r2
    mla r8, r7, r3, r8
    subs r0, r0, lr
    sbc r1, r1, r8
    cmp r0, r2
    sbcs r1, r1, r3
    it hs
    addhs r4, r4, #1
    b 2b
9:
    pop {r4-r8, lr}
    b __thumb_ddiv
END(__thumb_ddiv_int)

/******************************************************/
/* Comparisons: 1 or 0, and 0 with a NaN */

/* Z if x, of which these are the halves, is infinity or NaN; then Z if it is infinity */
#define IS_BIG(h)                  \
    lsl r12, h, #1                ;\
    mvns r12, r12, asr #21
#define IS_INF(l, h)               \
    orrs r12, l, h, lsl #12

/* a < b, or a <= b; how: what a and b of the same sign are compared by, 'no' and
   'yes' the conditions after it, and 'zeros' what 0 and -0 give */
#define LESS(name, al, ah, bl, bh, how, yes, no, zeros) \
FUNC(name)                        ;\
    IS_BIG(ah)                    ;\
    beq 5f                        ;\
1:                                ;\
    IS_BIG(bh)                    ;\
    beq 6f                        ;\
2:                                ;\
    orrs r12, ah, bh              ;\
    bmi 3f                        ;\
    how(al, ah, bl, bh)           ;\
    ite yes                       ;\
    mov##yes r0, #1               ;\
    mov##no r0, #0                ;\
    bx lr                         ;\
3:                                ;\
    tst ah, bh                    ;\
    bpl 4f                        ;\
    how(bl, bh, al, ah)           ;\
    ite yes                       ;\
    mov##yes r0, #1               ;\
    mov##no r0, #0                ;\
    bx lr                         ;\
4:                                ;\
    orr r12, al, bl               ;\
    orr r12, r12, ah, lsl #1      ;\
    orrs r12, r12, bh, lsl #1     ;\
    ite eq                        ;\
    moveq r0, zeros               ;\
    lsrne r0, ah, #31             ;\
    bx lr                         ;\
5:                                ;\
    IS_INF(al, ah)                ;\
    beq 1b                        ;\
    mov r0, #0                    ;\
    bx lr                         ;\
6:                                ;\
    IS_INF(bl, bh)                ;\
    beq 2b                        ;\
    mov r0, #0                    ;\
    bx lr                         ;\
END(name)

#define FORTH(al, ah, bl, bh) cmp al, bl; sbcs r12, ah, bh
#define BACK(al, ah, bl, bh) cmp bl, al; sbcs r12, bh, ah
LESS(__aeabi_dcmplt, r0, r1, r2, r3, FORTH, lo, hs, #0)
LESS(__aeabi_dcmple, r0, r1, r2, r3, BACK, hs, lo, #1)
LESS(__aeabi_dcmpgt, r2, r3, r0, r1, FORTH, lo, hs, #0)
LESS(__aeabi_dcmpge, r2, r3, r0, r1, BACK, hs, lo, #1)

FUNC(__aeabi_dcmpeq)
    cmp r0, r2
    it eq
    cmpeq r1, r3
    beq 1f
    orr r12, r0, r2               /* 0 and -0 */
    orr r12, r12, r1, lsl #1
    orrs r12, r12, r3, lsl #1
    ite eq
    moveq r0, #1
    movne r0, #0
    bx lr
1:
    IS_BIG(r1)
    beq 2f
    mov r0, #1
    bx lr
2:
    IS_INF(r0, r1)
    ite eq
    moveq r0, #1
    movne r0, #0
    bx lr
END(__aeabi_dcmpeq)

FUNC(__aeabi_dcmpun)
    IS_BIG(r1)
    bne 1f
    IS_INF(r0, r1)
    bne 3f
1:
    IS_BIG(r3)
    bne 2f
    IS_INF(r2, r3)
    bne 3f
2:
    mov r0, #0
    bx lr
3:
    mov r0, #1
    bx lr
END(__aeabi_dcmpun)

/******************************************************/
/* Conversions */

FUNC(__aeabi_ui2d)
    mov r3, #0
1:
    cmp r0, #0
    beq 2f
    clz r2, r0
    lsl r0, r0, r2                /* the highest one in bit 31; it raises the exponent */
    movw r12, #1023 + 30
    sub r2, r12, r2
    orr r1, r3, r0, lsr #11
    add r1, r1, r2, lsl #20
    lsl r0, r0, #21
    bx lr
2:
    mov r1, #0
    bx lr
END(__aeabi_ui2d)

FUNC(__aeabi_i2d)
    ands r3, r0, #0x80000000
    it mi
    rsbmi r0, r0, #0
    b 1b
END(__aeabi_i2d)

/* The fraction is dropped; what doesn't fit gives the nearest there is, NaN 0 */
FUNC(__aeabi_d2iz)
    ubfx r2, r1, #20, #11
    movw r3, #1023 + 31
    sub r2, r3, r2                /* how far to the right, from bit 31 */
    sub r3, r2, #1
    cmp r3, #31
    bhs 1f
    lsl r3, r1, #11
    orr r3, r3, #0x80000000
    orr r3, r3, r0, lsr #21
    lsr r0, r3, r2
    cmp r1, #0
    it mi
    rsbmi r0, r0, #0
    bx lr
1:
    cmp r2, #0
    bgt 3f                        /* below 1 */
    IS_BIG(r1)
    bne 2f
    IS_INF(r0, r1)
    bne 3f
2:
    mvn r0, #0x80000000
    sub r0, r0, r1, asr #31       /* one more below 0 */
    bx lr
3:
    mov r0, #0
    bx lr
END(__aeabi_d2iz)

FUNC(__aeabi_d2uiz)
    cmp r1, #0
    bmi 3f
    ubfx r2, r1, #20, #11
    movw r3, #1023 + 31
    sub r2, r3, r2
    cmp r2, #32
    bhs 1f
    lsl r3, r1, #11
    orr r3, r3, #0x80000000
    orr r3, r3, r0, lsr #21
    lsr r0, r3, r2
    bx lr
1:
    cmp r2, #0
    bgt 3f
    IS_BIG(r1)
    bne 2f
    IS_INF(r0, r1)
    bne 3f
2:
    mov r0, #-1
    bx lr
3:
    mov r0, #0
    bx lr
END(__aeabi_d2uiz)

FUNC(__aeabi_f2d)
    ubfx r2, r0, #23, #8
    asr r1, r0, #3
    bic r1, r1, #0x70000000
    sub r3, r2, #1
    cmp r3, #254
    bhs 1f
    add r1, r1, #0x38000000       /* 1023 - 127 */
    lsl r0, r0, #29
    bx lr
1:
    lsls r3, r0, #9
    cmp r2, #0
    beq 2f
    orr r1, r1, #0x7f000000       /* infinity or NaN, and that a quiet one */
    orr r1, r1, #0x00f00000
    cmp r3, #0
    it ne
    orrne r1, r1, #0x80000
    lsl r0, r0, #29
    bx lr
2:
    and r1, r0, #0x80000000
    cmp r3, #0
    beq 3f
    clz r2, r3                    /* from bit 31 of the fraction, which is 2^-127 */
    lsl r3, r3, r2
    movw r12, #1023 - 128
    sub r2, r12, r2
    orr r1, r1, r3, lsr #11
    add r1, r1, r2, lsl #20
    lsl r0, r3, #21
    bx lr
3:
    mov r0, #0
    bx lr
END(__aeabi_f2d)

FUNC(__aeabi_d2f)
    bic r2, r1, #0x80000000
    sub r2, r2, #0x38000000
    sub r3, r2, #0x100000
    cmp r3, #0x0fe00000
    bhs 1f                        /* not 2^-126 to 2^128 */
    lsl r2, r2, #3
    orr r2, r2, r0, lsr #29
    lsl r3, r0, #3
    and r1, r1, #0x80000000
    orr r0, r1, r2
    cmp r3, #0x80000000           /* half or more goes up, half exactly to even */
    adc r0, r0, #0
    it eq
    biceq r0, r0, #1
    bx lr
1:
    ubfx r2, r1, #20, #11
    cmp r2, #1024
    bhs 3f
    movw r3, #905
    sub r2, r3, r2                /* how far to the right, from bit 31: 9 or more */
    cmp r2, #32
    bhi 2f
    lsl r3, r1, #11
    orr r3, r3, #0x80000000
    orr r3, r3, r0, lsr #21
    lsls r0, r0, #11
    and r1, r1, #0x80000000
    lsr r0, r3, r2
    orr r0, r0, r1
    rsb r2, r2, #32
    lsl r3, r3, r2
    it ne                         /* (of lsls) */
    orrne r3, r3, #1
    cmp r3, #0x80000000
    adc r0, r0, #0
    it eq
    biceq r0, r0, #1
    bx lr
2:
    and r0, r1, #0x80000000
    bx lr
3:
    IS_BIG(r1)
    bne 4f
    IS_INF(r0, r1)
    beq 4f
    ubfx r2, r1, #0, #19
    lsl r2, r2, #3
    orr r2, r2, r0, lsr #29
    orr r2, r2, #0x7f000000
    orr r2, r2, #0x00c00000
    and r1, r1, #0x80000000
    orr r0, r1, r2
    bx lr
4:
    and r0, r1, #0x80000000
    orr r0, r0, #0x7f000000
    orr r0, r0, #0x00800000
    bx lr
END(__aeabi_d2f)
