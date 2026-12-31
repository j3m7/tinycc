/* Run time functions for the Thumb target that C has no words for.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty. */

    .syntax unified
    .arch armv8-m.main
    .text

#define FUNC(name) .align 2; .global name; .type name, %function; name:
#define END(name) .size name, .-name

/* These return the quotient in r0 and r1, the remainder in r2 and r3. */
#define DIVMOD(name, func)         \
FUNC(name)                        ;\
    push {r4, lr}                 ;\
    sub sp, sp, #16               ;\
    add r4, sp, #8                ;\
    str r4, [sp]                  ;\
    bl func                       ;\
    ldrd r2, r3, [sp, #8]         ;\
    add sp, sp, #16               ;\
    pop {r4, pc}                  ;\
END(name)

DIVMOD(__aeabi_uldivmod, __udivmoddi4)
DIVMOD(__aeabi_ldivmod, __divmoddi4)

/* the quotient in r0, the remainder in r1 */
FUNC(__aeabi_idivmod)
    sdiv r2, r0, r1
    mls r1, r2, r1, r0
    mov r0, r2
    bx lr
END(__aeabi_idivmod)

FUNC(__aeabi_uidivmod)
    udiv r2, r0, r1
    mls r1, r2, r1, r0
    mov r0, r2
    bx lr
END(__aeabi_uidivmod)

/* The caller's sp goes down; it finds everything else by its frame pointer. */
FUNC(alloca)
    rsb r0, r0, #0
    add r0, sp, r0
    bic r0, r0, #7
    mov sp, r0
    bx lr
END(alloca)
