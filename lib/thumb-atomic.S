/* Atomic operations for the Thumb target, on 1, 2 and 4 bytes. The processor
   has none on 8.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty.

   Every order is treated as the strongest one. stdatomic.c makes the other
   operations of compare_exchange.

   This file is assembled twice.

   As it is, for thumb-libtcc1.a: with ldrex and strex. The operations are atomic
   towards interrupts, and towards other cores where the memory has a monitor for
   them. In memory without one strex never stores and the operation never ends:
   on the RP2350 that is all but the chip's own SRAM (its datasheet, 2.1.6).

   With PLAIN_ATOMICS, for thumb-plain-atomics.a, which only -mplain-atomics
   links: with plain loads and stores. They work in any memory and are NOT
   ATOMIC. They are right only where nothing else can write to the variable
   between two instructions of the program: no second thread or core, no
   interrupt or signal handler, no other program with the same memory. Programs
   for SOS are such, and have their data in PSRAM.

   __atomic_is_lock_free() says true for 1, 2 and 4 bytes with both, as neither
   takes a lock. With the plain ones that isn't leave to share the variable. */

    .syntax unified
    .arch armv8-m.main
    .text

#define FUNC(name) .align 2; .global name; .type name, %function; name:
#define END(name) .size name, .-name

/* stores r2 if nobody else has stored meanwhile; r3: 0 if it did */
#ifdef PLAIN_ATOMICS
#define TRY(store, storex) store r2, [r0] ; mov r3, #0
#else
#define TRY(store, storex) storex r3, r2, [r0]
#endif

#define ATOMIC(size, load, store, loadex, storex) \
FUNC(__atomic_load_##size)            ;\
    load r0, [r0]                     ;\
    dmb                               ;\
    bx lr                             ;\
END(__atomic_load_##size)             ;\
FUNC(__atomic_store_##size)           ;\
    dmb                               ;\
    store r1, [r0]                    ;\
    dmb                               ;\
    bx lr                             ;\
END(__atomic_store_##size)            ;\
/* _Bool (void *at, void *expected, new, _Bool weak, int, int) */ \
FUNC(__atomic_compare_exchange_##size);\
    push {r4, lr}                     ;\
    load r4, [r1]                     ;\
    dmb                               ;\
1:  loadex r12, [r0]                  ;\
    cmp r12, r4                       ;\
    bne 2f                            ;\
    TRY(store, storex)                ;\
    cmp r3, #0                        ;\
    bne 1b                            ;\
    dmb                               ;\
    mov r0, #1                        ;\
    pop {r4, pc}                      ;\
2:  clrex                             ;\
    dmb                               ;\
    store r12, [r1]                   ;\
    mov r0, #0                        ;\
    pop {r4, pc}                      ;\
END(__atomic_compare_exchange_##size) ;\
FUNC(__atomic_test_and_set_##size)    ;\
    dmb                               ;\
    mov r2, #1                        ;\
1:  loadex r1, [r0]                   ;\
    TRY(store, storex)                ;\
    cmp r3, #0                        ;\
    bne 1b                            ;\
    dmb                               ;\
    mov r0, r1                        ;\
    bx lr                             ;\
END(__atomic_test_and_set_##size)

#ifdef PLAIN_ATOMICS
ATOMIC(1, ldrb, strb, ldrb, strb)
ATOMIC(2, ldrh, strh, ldrh, strh)
ATOMIC(4, ldr, str, ldr, str)
#else
ATOMIC(1, ldrb, strb, ldrexb, strexb)
ATOMIC(2, ldrh, strh, ldrexh, strexh)
ATOMIC(4, ldr, str, ldrex, strex)
#endif

/* stdatomic.h declares these as functions */
FUNC(atomic_thread_fence)
    dmb
    bx lr
END(atomic_thread_fence)

FUNC(atomic_signal_fence)
    bx lr
END(atomic_signal_fence)

#define FLAG(suffix) \
FUNC(atomic_flag_test_and_set##suffix) ;\
    b.w __atomic_test_and_set_1        ;\
END(atomic_flag_test_and_set##suffix)  ;\
FUNC(atomic_flag_clear##suffix)        ;\
    mov r1, #0                         ;\
    b.w __atomic_store_1               ;\
END(atomic_flag_clear##suffix)

FLAG()
FLAG(_explicit)
