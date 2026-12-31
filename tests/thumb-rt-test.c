/* The run time's 64 bit division and shifts, checked against arithmetic that
   doesn't use them. */
#include <stdio.h>
typedef unsigned long long u64;
typedef unsigned u32;

static u32 seed = 1;
static u32 rnd(void)
{
    seed = seed * 1664525u + 1013904223u;
    return seed ^ seed >> 15;
}

/* 0, 1, all ones, one bit, one bit less one, many bits */
static u32 word(void)
{
    u32 r = rnd();
    switch (r >> 8 & 7) {
    case 0: return 0;
    case 1: return 0xffffffff;
    case 2: return 1u << (r & 31);
    case 3: return (1u << (r & 31)) - 1;
    case 4: return -(1u << (r & 31));
    case 5: return rnd() >> (r & 31);
    }
    return rnd();
}

static u64 value(void)
{
    u64 hi = word();
    return hi << 32 | word();
}

int main(void)
{
    int i, n, k, bad = 0;
    for (i = 0; i < 60000; i++) {
        volatile u64 a = value(), b = value();
        u64 q, r, x, y;
        long long sq, sr, sa = a, sb = b;
        if (i == 0) a = sa = 1ull << 63, b = sb = 3;
        if (b) {
            q = a / b, r = a % b;
            if (q * b + r != a || r >= b || (b > 1 && q > a >> 1)) {
                if (bad++ < 9) printf("u %llx / %llx: %llx %llx\n", a, b, q, r);
            }
            if (sb != -1) {
                sq = sa / sb, sr = sa % sb;
                if (sq * sb + sr != sa || (sr && (sr < 0) != (sa < 0))
                    || (sr < 0 ? -(u64)sr : sr) >= (sb < 0 ? -(u64)sb : sb)) {
                    if (bad++ < 9) printf("s %llx / %llx: %llx %llx\n", sa, sb, sq, sr);
                }
            }
        }
        n = rnd() & 63;
        for (x = y = a, sr = a, k = 0; k < n; k++)
            x += x, y >>= 1, sr >>= 1;
        if (a << n != x || a >> n != y || sa >> n != sr) {
            if (bad++ < 9) printf("shift %llx by %d\n", a, n);
        }
    }
    printf("%d wrong\n", bad);
    return bad != 0;
}
