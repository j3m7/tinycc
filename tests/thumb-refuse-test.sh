#!/bin/sh
# thumb-refuse-test.sh <build directory with thumb-tcc>: C and options that ask for what this target hasn't are errors, not passed over
t=$(cd "${1:?}" && pwd)/thumb-tcc; d=$(mktemp -d); cd "$d" || exit 1; bad=0
no() { echo "$2" > x.c; shift 2; if "$t" "$@" -c x.c -o x.o > log 2>&1 || ! grep -q "$w" log; then echo "WRONG: $* $(cat x.c): $(cat log)"; bad=1; fi; }
while IFS='|' read -r w text opt; do no "$w" "$text" $opt; done <<'L'
naked|__attribute__((naked)) void f(void) {}
__pcs__|__attribute__((__pcs__("aapcs-vfp"))) float f(float x) { return x; }
target|__attribute__((target("arm"))) void f(void) {}
in a register|register int g __asm__("r9");
aligned to 8 at most|int f(void) { _Alignas(16) int x; return (int)&x; }
aligned to 8 at most|struct { _Alignas(16) int x; } g; int f(void) { __typeof__(g) h = g; return h.x; }
can't be clobbered|void f(void) { __asm__("nop" : : : "r11"); }
thread-local|_Thread_local int x; int f(void) { return x; }
unsupported option|int x;|-marm
unsupported option|int x;|-mcpu=cortex-m0
unsupported option|int x;|-mfpu=neon
unsupported option|int x;|-fshort-enums
unsupported float abi|int x;|-mfloat-abi=hard
L
cd /; rm -r "$d"; [ $bad = 0 ] && echo right; exit $bad
