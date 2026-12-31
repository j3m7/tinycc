/* For the functions that use the RP2350's double-precision coprocessor: how
   they find the word that says whether this program may.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty. */

#define FUNC(name) .align 2; .global name; .type name, %function; name:
#define END(name) .size name, .-name

/* The word (thumb-has.S) is not 0 when the coprocessor may be used. WHERE
   stands right before a function, and ADDRESS is its first instructions. */
    .hidden __thumb_dcp_open
#ifdef __FDPIC__
#define WHERE(n) .align 2; where##n: .word __thumb_dcp_open(GOTOFF)
#define ADDRESS(r, n)              \
    ldr r, where##n               ;\
    add r, r9
#else
#define WHERE(n) .align 2; where##n: .word __thumb_dcp_open - . - 12
#define ADDRESS(r, n)              \
    ldr r, where##n               ;\
    add r, pc /* 12 after the word */
#endif
