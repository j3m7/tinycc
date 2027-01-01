/* The division in lib/thumb-ddiv.S is rounded right for all numbers that it
   lets near the coprocessor. X and Y are the mantissas, with 1 at 2^62.

   The better 1/Y comes from the chip's table and the upper 32 bits of Y alone,
   so all those words are gone through, as whole numbers. The rest is bounded,
   for all lower bits of Y and all X at once:
   - what the quotient's upper half leaves must fit into a signed word;
   - with the lower half the quotient must be less than half a unit of the
     result off: 8 of 2^-57, where it is below 1.
   Then the last step is right: it compares the middle of the unit with the true
   value exactly, and a true value in the unit beside is still nearest to the end
   that they share. A quotient of two doubles is never such a middle itself. Of
   the difference it reads bits 61 to 63 as the sign: it is below 2^61, as the
   middle is at most 16 + 8 of 2^-57 from the true value, and Y below 2^63.

   The table is the one of an RP2350 A2, read out, and an A4 has the same (both
   2026-12-31): for each 7 bits after the first the middle's 1/Y, rounded to 8
   bits. Before this is used on a newer chip, its table has to be looked at:
   sdk/tests/dcp-tables.c in SOS does that. Long doubles must have 64 bits.

   gcc -O2 -fopenmp tests/thumb-ddiv-proof.c -lm && ./a.out      (some seconds) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef unsigned u32;
typedef int s32;
typedef unsigned long long u64;
typedef long long s64;
typedef long double R;

#define TWO(n) ((R)(1ull << (n)))

static u32 smmlar(u32 a, u32 b, u32 c)
{
    return ((u64)((s64)(s32)b * (s32)c) + ((u64)a << 32) + 0x80000000u) >> 32;
}

static R larger(R a, R b)
{
    return a > b ? a : b;
}

int main(int argc, char **argv)
{
    u32 table[128];
    R low = 0, high = 0, off = 0, recip = 0;
    long bad = 0;
    s64 i;

    for (i = 0; i < 128; i++)
        table[i] = (u32)floor(256 / (1 + (i + 0.5) / 128) + 0.5) << 23;
    if (argc > 1)                       /* one entry wrong: it must be noticed */
        table[atoi(argv[1]) & 127] -= 1 << 24;
#pragma omp parallel for reduction(min : low) reduction(max : high, off, recip) reduction(+ : bad)
    for (i = 1ll << 31; i < 1ll << 32; i++) {   /* Y / 2^31 is from h to h + 1 */
        u32 h = i, a = table[h >> 24 & 127], k = ~((u32)((u64)a * h >> 32) << 2);
        R e0, e1, d0, d1, r0, r1, g;

        a = smmlar(a, k, a);
        k = smmlar(0, k, k);
        a = smmlar(a, k, a);
        bad += a > 0x80000000u;
        a -= a >> 31;
        /* 2^29 X / Y less round(a (X >> 32) / 2^32), for both ends of X and Y */
        e0 = TWO(60) / h - (R)a / 4;
        e1 = TWO(60) / ((R)h + 1) - (R)a / 4;
        d0 = (e1 < 0 ? 2 * e1 : e1) - 0.5L;
        d1 = (e0 > 0 ? 2 * e0 : e0) + 0.5L + a / TWO(32);
        /* what it leaves: that times Y / 2^33, and what the words cut off */
        r0 = d0 * ((R)h + 1) / 4 - 1;
        r1 = d1 * ((R)h + 1) / 4 + 1.3L;
        bad += r0 < -TWO(31) || r1 >= TWO(31);
        low = r0 < low ? r0 : low;
        high = larger(high, r1);
        /* the lower half, from that and a */
        g = larger(fabsl(1 - (R)a * h / TWO(62)), fabsl(1 - (R)a * ((R)h + 1) / TWO(62)));
        recip = larger(recip, g);
        off = larger(off, larger(-d0, d1) * TWO(28) * g + 1.3L * a / TWO(32) + 0.5L);
    }
    bad += off >= 8;
    printf("1/Y: less than 2^%.2f off; what is left: %.3f to %.3f of 2^31; the quotient: less than %.2f of 8 off; %s\n",
           (double)log2l(recip), (double)(low / TWO(31)), (double)(high / TWO(31)), (double)off, bad ? "NOT right" : "right");
    return bad != 0;
}
