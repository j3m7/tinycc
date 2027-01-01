/* Run time functions of the ARM EABI for the Thumb target: division of 64-bit
   numbers.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty. */

/* The quotient comes back in r0 and r1, the remainder in r2 and r3. A division
   by zero gives 0, and the dividend as the remainder. r9 isn't used: it can be
   the base of the data. */

    .syntax unified
    .arch armv8-m.main
    .text

#define FUNC(name) .align 2; .global name; .type name, %function; name:
#define END(name) .size name, .-name

/* Knuth's algorithm D with two digits of 16 bits: r1:r0 / r2, where r2 has its
   highest bit set and r1 < r2. The digits go to r5 and lr, the remainder to r1.
   Changes r0, r3 and r4.

   A digit from the divisor's upper half alone is never too small, and too large
   by two at most. What is left behind it, r1 * 2^16 + the next 16 bits of the
   dividend - the digit * the divisor's lower half, is negative just when the
   digit is too large; each step back adds the divisor. The product has 32 bits:
   the digit is 2^16 + 1 at most, the half 2^16 - 1. */
#define DIGIT(q, product, next, back, done) \
    udiv q, r1, r3                  ;\
    mls r1, q, r3, r1               ;\
    next                            ;\
    orr r1, r0, r1, lsl #16         ;\
    mul product, q, r4              ;\
    subs r1, r1, product            ;\
    bcs done                        ;\
back:                               ;\
    sub q, q, #1                    ;\
    adds r1, r1, r2                 ;\
    bcc back                        ;\
done:

#define DIGITS(back1, done1, back0, done0) \
    lsr r3, r2, #16                 ;\
    uxth r4, r2                     ;\
    mov lr, r0                      ;\
    DIGIT(r5, r0, lsr r0 COMMA r0 COMMA #16, back1, done1) \
    mov r0, lr                      ;\
    DIGIT(lr, r0, uxth r0 COMMA r0, back0, done0)
#define COMMA ,

FUNC(__aeabi_uldivmod)
.Lunsigned:
    cmp r3, #0
    bne .Llarge
    cmp r2, #0
    beq .Lzero
    cmp r1, #0
    bne .Llong

    udiv r1, r0, r2                 /* 32 bits by 32 */
    mls r2, r1, r2, r0
    mov r0, r1
    mov r1, r3
    bx lr

.Lsmaller:                          /* the quotient is 0 */
.Lzero:
    mov r2, r0
    mov r3, r1
    movs r0, #0
    movs r1, #0
    bx lr

.Llong:                             /* 64 bits by 32 */
    push {r4-r6, lr}
    udiv r12, r1, r2                /* the quotient's upper half */
    mls r1, r12, r2, r1
    clz r6, r2                      /* a shift by 32 gives 0 */
    lsl r2, r2, r6
    lsl r1, r1, r6
    rsb r3, r6, #32
    lsr r3, r0, r3
    orr r1, r1, r3
    lsl r0, r0, r6
    DIGITS(.Lb1, .Ld1, .Lb2, .Ld2)
    add r0, lr, r5, lsl #16
    lsr r2, r1, r6
    movs r3, #0
    mov r1, r12
    pop {r4-r6, pc}

.Llarge:                            /* 64 bits by 64: the quotient has 32 at most */
    cmp r0, r2
    sbcs r12, r1, r3
    bcc .Lsmaller
    push {r0-r7, lr}
    sub sp, sp, #4
    /* Half the dividend by the divisor's highest 32 bits: the quotient, shifted
       back, is right or too large by one. So one less is right or too small by
       one, and the product can't be larger than the dividend. */
    clz r6, r3
    lsl r3, r3, r6
    rsb r7, r6, #32
    lsr r2, r2, r7
    orr r2, r2, r3
    lsr r0, r0, #1
    orr r0, r0, r1, lsl #31
    lsr r1, r1, #1
    DIGITS(.Lb3, .Ld3, .Lb4, .Ld4)
    add r5, lr, r5, lsl #16
    rsb r6, r6, #31
    lsrs r5, r5, r6
    it ne
    subne r5, r5, #1
    ldrd r0, r1, [sp, #4]           /* the dividend */
    ldrd r6, r7, [sp, #12]          /* the divisor */
    umull r3, r4, r5, r6
    mla r4, r5, r7, r4
    subs r2, r0, r3
    sbc r3, r1, r4
    subs r0, r2, r6
    sbcs r1, r3, r7
    bcc 1f
    mov r2, r0
    mov r3, r1
    add r5, r5, #1
1:  mov r0, r5
    movs r1, #0
    add sp, sp, #20
    pop {r4-r7, pc}
END(__aeabi_uldivmod)

/* rounded toward 0; the remainder has the dividend's sign */
FUNC(__aeabi_ldivmod)
    orrs r12, r1, r3
    bpl .Lunsigned
    push {r4, r5, r6, lr}
    mov r4, r1
    eor r5, r1, r3
    cmp r1, #0
    bge 1f
    rsbs r0, r0, #0
    sbc r1, r1, r1, lsl #1          /* -r1 - borrow */
1:  cmp r3, #0
    bge 2f
    rsbs r2, r2, #0
    sbc r3, r3, r3, lsl #1
2:  bl .Lunsigned
    cmp r5, #0
    bge 3f
    rsbs r0, r0, #0
    sbc r1, r1, r1, lsl #1
3:  cmp r4, #0
    bge 4f
    rsbs r2, r2, #0
    sbc r3, r3, r3, lsl #1
4:  pop {r4, r5, r6, pc}
END(__aeabi_ldivmod)
