/* On an RP2350, from a task that may use its double-precision coprocessor: lib/thumb-dcp.S and lib/thumb-ddiv.S against the functions in software,
   bit for bit, NaN and the sign of zero too. thumb-dcp-test.py does it with a model of the coprocessor; this asks the chip.
   Compiled with our compiler and its library:
     thumb-dcp-test [thousands of random pairs [seed]]
   It ends with a sum over all results, which a build for the PC, with the PC's arithmetic, has to give as well:
     cc -O2 -fno-strict-aliasing -ffp-contract=off thumb-dcp-test.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int u32;
typedef unsigned long long u64;
#define SIGN (1ull << 63)
#define INF (0x7ffull << 52)
#define FRACTION ((1ull << 52) - 1)
#define EXP(x) ((int)((x) >> 52 & 0x7ff))

#ifdef __thumb__
u64 __aeabi_dadd(u64, u64), __aeabi_dsub(u64, u64), __aeabi_drsub(u64, u64), __aeabi_dmul(u64, u64), __aeabi_ddiv(u64, u64);
u64 __thumb_dadd(u64, u64), __thumb_dsub(u64, u64), __thumb_drsub(u64, u64), __thumb_dmul(u64, u64), __thumb_ddiv(u64, u64);
#else /* the machine's arithmetic, with the NaN of the functions in software */
static double D(u64 x) { double d; memcpy(&d, &x, 8); return d; }
static u64 nan_of(u64 a, u64 b, double d)
{
    u64 x;
    if ((a & ~SIGN) > INF || (b & ~SIGN) > INF) return ((a & ~SIGN) > INF ? a : b) | 1ull << 51;
    memcpy(&x, &d, 8);
    return (x & ~SIGN) > INF ? 0xfffull << 51 : x;
}
#define BOTH(name, x, y, c) static u64 __aeabi_##name(u64 a, u64 b) { return nan_of(x, y, c); } \
    static u64 __thumb_##name(u64 a, u64 b) { return __aeabi_##name(a, b); }
#define larger_first(a, b) ((a & ~SIGN) < (b & ~SIGN))
BOTH(dadd, larger_first(a, b) ? b : a, larger_first(a, b) ? a : b, D(a) + D(b))
BOTH(dsub, (b & ~SIGN) > INF ? a : larger_first(a, b) ? b ^ SIGN : a, (b & ~SIGN) > INF ? b : larger_first(a, b) ? a : b ^ SIGN, D(a) - D(b))
BOTH(drsub, (a & ~SIGN) > INF ? b : larger_first(b, a) ? a ^ SIGN : b, (a & ~SIGN) > INF ? a : larger_first(b, a) ? b : a ^ SIGN, D(b) - D(a))
BOTH(dmul, a & ~SIGN, b & ~SIGN, D(a) * D(b))
BOTH(ddiv, a & ~SIGN, b & ~SIGN, D(a) / D(b))
#endif

static u64 seed, sum;
static u32 pairs, wrong;
static u64 rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed; }

static void one(u64 a, u64 b)
{
    static u64 (*const f[])(u64, u64) = { __aeabi_dadd, __aeabi_dsub, __aeabi_drsub, __aeabi_dmul, __aeabi_ddiv };
    static u64 (*const s[])(u64, u64) = { __thumb_dadd, __thumb_dsub, __thumb_drsub, __thumb_dmul, __thumb_ddiv };
    static const char *const name[] = { "+", "-", "reverse -", "*", "/" };
    int i;
    pairs++;
    for (i = 0; i < 5; i++) {
        u64 x = f[i](a, b), y = s[i](a, b);
        if (x != y && wrong++ < 20)
            printf("wrong: %016llx %s %016llx = %016llx, in software %016llx\n", a, name[i], b, x, y);
        sum = (sum ^ x) + (sum << 7) + (sum >> 57);
    }
}
static void both(u64 a, u64 b) { one(a, b); one(b, a); one(a ^ SIGN, b); one(b, a ^ SIGN); }
static void part(const char *what) { printf("%-46s %9u pairs, %u wrong\n", what, pairs, wrong); fflush(stdout); }

/* mantissas where a rounding turns */
static const u64 ms[] = { 0, 1, 2, 3, FRACTION, FRACTION - 1, 1ull << 51, (1ull << 51) - 1, (1ull << 51) + 1, 1ull << 26, 0x5555555555555ull, 0xaaaaaaaaaaaaaull };
#define M ((int)(sizeof ms / sizeof *ms))
static const int es[] = { 0, 1, 2, 3, 52, 53, 54, 55, 56, 57, 512, 1022, 1023, 1024, 1536, 2044, 2045, 2046, 2047 };
#define E ((int)(sizeof es / sizeof *es))

static u64 number(u64 near)
{
    u64 r = rnd(), m = rnd();
    int k = r & 15, s = r >> 8 & 63, e;
    if (k < 3) m = ms[(r >> 16) % M];
    else if (k < 5) m = 1ull << s;
    else if (k < 7) m = ~0ull << s;
    r >>= 24;
    if (r & 3) e = EXP(near) + (int)((r >> 8) % 120) - 60;
    else e = (r >> 8) & 1 ? es[(r >> 12) % E] : (int)((r >> 12) % 2048);
    return (r & 4 ? SIGN : 0) | (u64)(e & 0x7ff) << 52 | (m & FRACTION);
}

/* mantissas whose quotient lies as near as can be beside half a unit in the last place, or beside a number that a double holds:
   a * 2^n = b * q + d, where q has 54 or 53 bits, is odd, and d is small */
static void hard(u64 *a, u64 *b)
{
    for (;;) {
        u64 r = rnd(), q, x, lo, hi, mid, all, y;
        int half = r & 1, n = 52 + half + (r >> 1 & 1), i, d = r >> 2 & 3 ? 1 + 2 * (int)(r >> 4 & 7) : 1 | (int)(r >> 4 & 0xfffff);
        if (r >> 40 & 1) d = -d;
        q = (rnd() & ((1ull << (52 + half)) - 1)) | 1ull << (52 + half) | 1;
        for (x = q, i = 0; i < 5; i++) x *= 2 - q * x;          /* 1/q, modulo 2^64 */
        all = (1ull << n) - 1;
        y = -(u64)(long long)d * x & all;
        if (y >> 52 != 1) continue;
        lo = (y & 0xffffffff) * (q & 0xffffffff);               /* y * q + d, 128 bits */
        mid = (y >> 32) * (q & 0xffffffff) + (lo >> 32);
        hi = (y >> 32) * (q >> 32) + (mid >> 32);
        mid = (mid & 0xffffffff) + (y & 0xffffffff) * (q >> 32);
        hi += mid >> 32;
        lo = (lo & 0xffffffff) | mid << 32;
        x = lo + (u64)(long long)d;
        hi += d < 0 ? -(x > lo) : x < lo;
        x = hi << (64 - n) | x >> n;
        if (x >> 52 != 1) continue;
        *a = x & FRACTION; *b = y & FRACTION;
        return;
    }
}

int main(int argc, char **argv)
{
    long n = (argc > 1 ? atol(argv[1]) : 100) * 1000, i;
    int x, y, d, j, k;
    u64 a = 0, b, r;

    seed = argc > 2 ? strtoull(argv[2], NULL, 0) | 1 : 88172645463325252ull;
    /* zero, subnormal, smallest, largest, infinity, NaN: each with each */
    for (x = 0; x < E; x++) for (y = x; y < E; y++) for (j = 0; j < M; j++) for (k = 0; k < M; k++)
        both((u64)es[x] << 52 | ms[j], (u64)es[y] << 52 | ms[k]);
    part("the edges, each with each");
    /* sums at every distance, up where only the rounding counts and down at the limit */
    for (d = 0; d < 70; d++) for (j = 0; j < M; j++) for (k = 0; k < M; k++) {
        both((u64)1100 << 52 | ms[j], (u64)(1100 - d) << 52 | ms[k]);
        both((u64)(d + 1) << 52 | ms[j], (u64)1 << 52 | ms[k]);
        both((u64)d << 52 | ms[j], ms[k]);
        both((u64)2046 << 52 | ms[j], (u64)(2046 - d) << 52 | ms[k]);
    }
    part("sums at every distance");
    /* products from far below 2^-1022 to it, and past the largest */
    for (d = -60; d < 5; d++) for (j = 0; j < M; j++) for (k = 0; k < M; k++) {
        both((u64)700 << 52 | ms[j], (u64)(1023 - 700 + 1 + d) << 52 | ms[k]);
        both((u64)1500 << 52 | ms[j], (u64)(1023 - 1500 + 2046 + d / 8) << 52 | ms[k]);
    }
    part("products at both ends");
    /* a product within a few units of 2^-1022, on both sides, so that it is rounded up to it or not: a * b with b next to 2^k / a */
    for (i = 0; i < 40000; i++) {
        double q;
        r = rnd();
        a = (u64)(400 + r % 600) << 52 | rnd() & FRACTION;
        b = (u64)1023 << 52 | a & FRACTION;
        memcpy(&q, &b, 8);
        q = 1 / q;                      /* 1/2 to 1 */
        memcpy(&b, &q, 8);
        b += (u64)(1023 + 1 - EXP(a)) << 52;
        both(a, b + (r >> 32) % 9 - 4);
        both(a, b - (1ull << 52) + (r >> 40) % 5 - 2);
    }
    part("products next to the smallest normal number");
    /* sums next to a power of two, and what is left when two nearly the same are subtracted */
    for (i = 0; i < 40000; i++) {
        int e = i & 1 ? 1 + (int)(rnd() % 120) : 100 + (int)(rnd() % 1900), low;
        r = rnd();
        a = ((u64)e << 52) + (r & 7) - 3;
        low = e - 52 - (int)(r >> 8 & 3);
        b = low > 0 ? ((u64)low << 52) + (r >> 16 & 7) - 3 & ~SIGN : rnd() >> 12 + (r >> 20 & 31);
        both(a, b);
        a = (u64)e << 52 | rnd() & FRACTION;
        both(a, a + (1ull << (r >> 32) % 53) - (r >> 40 & 1));
    }
    part("sums next to a power of two, and cancellation");
    /* quotients that are hard to round, those with a small remainder, and exponents where the coprocessor isn't asked any more */
    for (i = 0; i < 40000; i++) {
        static const short at[] = { 1, 2, 511, 512, 513, 515, 516, 517, 1023, 1530, 1531, 1532, 1534, 1535, 1536, 2045, 2046 };
        u64 s = rnd();
        r = rnd();
        hard(&a, &b);
        one((r & SIGN) | (u64)(512 + (r >> 8) % 1024) << 52 | a, (u64)(516 + (r >> 24) % 1016) << 52 | b);
        one((u64)at[(r >> 40) % 17] << 52 | a, (r & SIGN) | (u64)at[(r >> 48) % 17] << 52 | b);
        both((u64)at[s % 17] << 52 | ms[(s >> 8) % M], (u64)at[(s >> 16) % 17] << 52 | ms[(s >> 24) % M]);
        a = (s >> 38 | 1ull << 25) * (r >> 37 | 1ull << 26);    /* without a remainder */
        one((u64)1023 << 52 | (a >> 52 ? a : a << 1) & FRACTION, (u64)1023 << 52 | (r >> 37 | 1ull << 26) << 26 & FRACTION);
    }
    part("quotients: hard to round, at the edges, exact");
    for (i = 0; i < n; i++) {
        a = number(b);
        b = number(a);
        one(a, b);
    }
    part("random");
    printf("%s, sum %016llx\n", wrong ? "WRONG" : "right", sum);
    return wrong != 0;
}
