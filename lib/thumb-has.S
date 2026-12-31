/* Run time functions for the Thumb target: what the processor has that this
   program may use.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty. */

    .syntax unified
    .arch armv8-m.main

#include "thumb-dcp.h"

    .bss
    .align 2
    .global __thumb_dcp_open
    .type __thumb_dcp_open, %object
    .size __thumb_dcp_open, 4
__thumb_dcp_open:
    .space 4

    .text

/* void __thumb_has(unsigned): for the start-up code to say it. Bit 0: the
   RP2350's double-precision coprocessor, with number 4. Without a call it is
   not used. Only programs with a function that asks have this one. */
    WHERE(0)
FUNC(__thumb_has)
    ADDRESS(r1, 0)
    and r0, r0, #1
    str r0, [r1]
    bx lr
END(__thumb_has)
