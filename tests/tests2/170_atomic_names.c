/* the macros of <stdatomic.h> with variables of the caller that have usual names */
#include <stdatomic.h> /* first: newlib makes _Atomic() a structure for compilers that it doesn't know */
#include <stdio.h>
static atomic_int c, d;
static int st(int tmp) { atomic_store(&c, tmp); return atomic_load(&c); }
static int ex(int val) { int tmp = atomic_exchange(&c, val); return tmp * 100 + atomic_load(&c); }
static int cs(int tmp) { int val = 51; int r = atomic_compare_exchange_strong(&c, &val, tmp); return r * 1000 + val * 10 + atomic_load(&c); }
static int cw(int val) { int tmp = 9; while (!atomic_compare_exchange_weak(&c, &tmp, val ? 3 : 4)) ; return atomic_load(&c); }
static int pt(void) { atomic_int *ptr = &c; int val = 12; atomic_store(ptr, val + 1); return atomic_load(ptr); }
static int in(int ptr) { atomic_store(&d, 5); atomic_store(&c, ptr + atomic_exchange(&d, atomic_load(&c))); return atomic_load(&c) * 100 + atomic_load(&d); }
int main(void) { printf("%d\n", st(7)); printf("%d\n", ex(51)); printf("%d\n", cs(9)); printf("%d\n", cw(1)); printf("%d\n", pt()); printf("%d\n", in(3)); return 0; }
