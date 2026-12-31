/* lib/thumb-dbl.c against the double arithmetic of the machine this runs on:
   cc -O2 -fno-strict-aliasing -ffp-contract=off thumb-dbl-test.c && ./a.out [millions of rounds]
   With -DLIST it prints a sum over the results instead, to compare a build
   for the target with one for here. */
#include "../lib/thumb-dbl.c"
#undef NAN
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static u64 seed = 88172645463325252ull;
static u64 rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed * 2685821657736338717ull; }
static const u32 exps[] = { 0, 0, 1, 2, 51, 52, 53, 896, 897, 1000, 1022, 1023, 1024, 1025, 1053, 1054, 1055, 1075, 1085, 1086, 1087, 1150, 1151, 2045, 2046, 2047 };
/* any bits; or few ones or zeros, at the edges; or an exponent near the other's */
static u64 number(u64 near)
{
    u64 r = rnd(), m = rnd(); int k = r & 15, s = r >> 8 & 63;
    if (k < 2) return m;
    if (k < 5) m = 0;
    else if (k < 7) m = ~0ull;
    else if (k < 9) m = 1ull << s;
    else if (k < 11) m = ~0ull << s;
    else if (k < 12) m = (1ull << s) - 1;
    if (k & 1 && r >> 20 & 1) m += r >> 40 & 3, m -= r >> 44 & 3;
    m &= HIDDEN - 1;
    r >>= 16;
    if (r & 3) return (r & 4 ? SIGN : 0) | m | (u64)((EXP(near) + (r >> 8) % 120 - 60) & 0x7ff) << 52;
    return (r & 4 ? SIGN : 0) | m | (u64)exps[(r >> 8) % (sizeof exps / sizeof *exps)] << 52;
}
/* Pair 'i' of a class that is rare among those: exponents 'i' % 71 apart, and
   the sum, or product or quotient, is a few half units next to a power of two.
   There the result is moved left by one and the last bit kept decides.
   (libgcc 16.2 adds wrongly at a distance of 33 with unlike signs.) */
static void close_pair(u32 i, u64 *a, u64 *b)
{
    int d = i % 71, how = i / 71 % 8, e = 200 + rnd() % 1600;
    u64 m = number(0) & (HIDDEN - 1), s = rnd() & SIGN, r = rnd(), x, y;
    int j = (int)(r % 9) - 4;
    if (how < 6) { /* 2^e, or j units from it, and what is taken away or added */
        x = ((u64)e << 52) + (long long)(how & 1 ? j : 0) | s;
        y = (u64)(e - d) << 52 | m | ((how & 2 ? SIGN : 0) ^ s);
        if (how >= 4) /* half a unit and a little: the tie */
            y = ((u64)(e - 53 - (r >> 8 & 1)) << 52) + j | (y & SIGN);
    } else { /* x * y or x / y near a power of two */
        x = (u64)e << 52 | m | s;
        y = how == 6 ? x + j : __aeabi_ddiv((u64)(1023 + (r >> 8) % 71 - 35) << 52, x) + j;
    }
    if (r >> 40 & 1) *a = x, *b = y; else *a = y, *b = x;
}
#ifdef LIST
int main(void)
{
    u64 s[22] = { 0 }, a = 0, b; int i, k;
#define S(x) s[k] = (s[k] ^ (u64)(x)) * 0x100000001b3ull + (s[k] >> 47), k++
    for (i = 0; i < 3000; i++) {
        if (i & 1) close_pair(rnd() >> 40, &a, &b); else a = number(a), b = number(a);
        k = 0;
        S(__aeabi_dadd(a, b)); S(__aeabi_dsub(a, b)); S(__aeabi_drsub(a, b)); S(__aeabi_dmul(a, b)); S(__aeabi_ddiv(a, b));
        S(__aeabi_dcmpeq(a, b)); S(__aeabi_dcmplt(a, b)); S(__aeabi_dcmple(a, b)); S(__aeabi_dcmpgt(a, b) * 2 + __aeabi_dcmpge(a, b)); S(__aeabi_dcmpun(a, b));
        S(__aeabi_d2iz(a)); S(__aeabi_d2uiz(a)); S(__aeabi_d2lz(a)); S(__aeabi_d2ulz(a)); S(__aeabi_d2f(a)); S(__aeabi_f2d(b >> s[0] % 33));
        S(__aeabi_i2d(b >> 11)); S(__aeabi_ui2d(b >> 11)); S(__aeabi_l2d(b)); S(__aeabi_ul2d(b)); S(__aeabi_l2f(b)); S(__aeabi_ul2f(b) + __aeabi_f2lz(b) + __aeabi_f2ulz(b));
    }
    for (i = 0; i < 22; i++) printf("%d %016llx\n", i, s[i]);
    return 0;
}
#else
static double D(u64 x) { double d; memcpy(&d, &x, 8); return d; }
static u64 U(double d) { u64 x; memcpy(&x, &d, 8); return x; }
static float F(u32 x) { float d; memcpy(&d, &x, 4); return d; }
static u32 UF(float d) { u32 x; memcpy(&x, &d, 4); return x; }
static int same(u64 a, u64 b) { return a == b || ((a & ~SIGN) > INF && (b & ~SIGN) > INF); }
static int samef(u32 a, u32 b) { return a == b || (a << 1 > 0xff000000u && b << 1 > 0xff000000u); }
static u64 a, b; static long n;
static void check(const char *op, int ok) { if (!ok) { printf("wrong: %s %016llx %016llx\n", op, a, b); if (++n > 20) exit(1); } }
int main(int argc, char **argv)
{
    long i, rounds = (argc > 1 ? atol(argv[1]) : 20) * 1000000; volatile double x, y; volatile float f; u32 u;
    for (i = 0; i < rounds; i++) {
        if (i & 1) close_pair(i >> 1, &a, &b); else a = number(b), b = number(a);
        x = D(a), y = D(b);
        check("+", same(__aeabi_dadd(a, b), U(x + y))); check("-", same(__aeabi_dsub(a, b), U(x - y))); check("reverse -", same(__aeabi_drsub(a, b), U(y - x)));
        check("*", same(__aeabi_dmul(a, b), U(x * y))); check("/", same(__aeabi_ddiv(a, b), U(x / y)));
        check("==", __aeabi_dcmpeq(a, b) == (x == y)); check("<", __aeabi_dcmplt(a, b) == (x < y)); check("<=", __aeabi_dcmple(a, b) == (x <= y));
        check(">", __aeabi_dcmpgt(a, b) == (x > y)); check(">=", __aeabi_dcmpge(a, b) == (x >= y)); check("unordered", __aeabi_dcmpun(a, b) == (x != x || y != y));
        check("== itself", __aeabi_dcmpeq(a, a) == (x == x)); check("<= itself", __aeabi_dcmple(a, a) == (x == x)); check("- itself", same(__aeabi_dsub(a, a), U(x - x)));
        if (x > -2147483649.0 && x < 2147483648.0) check("int", __aeabi_d2iz(a) == (int)x);
        else check("int, too large", __aeabi_d2iz(a) == (x != x ? 0 : x < 0 ? -2147483647 - 1 : 2147483647));
        if (x > -1 && x < 4294967296.0) check("unsigned", __aeabi_d2uiz(a) == (u32)x);
        else check("unsigned, too large", __aeabi_d2uiz(a) == (x > 0 ? ~0u : 0));
        if (x >= -9223372036854775808.0 && x < 9223372036854775808.0) check("long long", __aeabi_d2lz(a) == (long long)x);
        else check("long long, too large", __aeabi_d2lz(a) == (long long)(x != x ? 0 : x < 0 ? SIGN : SIGN - 1));
        if (x > -1 && x < 18446744073709551616.0) check("unsigned long long", __aeabi_d2ulz(a) == (u64)x);
        else check("unsigned long long, too large", __aeabi_d2ulz(a) == (x > 0 ? ~0ull : 0));
        check("float", samef(__aeabi_d2f(a), UF((float)x)));
        u = b >> (i & 31), f = F(u); check("float to double", same(__aeabi_f2d(u), U(f))); check("int to double", __aeabi_i2d(u) == U((int)u)); check("unsigned to double", __aeabi_ui2d(u) == U(u));
        if (f > -1 && f < 18446744073709551616.0f) check("float to unsigned long long", __aeabi_f2ulz(u) == (u64)f);
        if (f >= -9223372036854775808.0f && f < 9223372036854775808.0f) check("float to long long", __aeabi_f2lz(u) == (long long)f);
        a = b >> (i & 63); check("long long to double", __aeabi_l2d(a) == U((long long)a)); check("unsigned long long to double", __aeabi_ul2d(a) == U(a));
        check("long long to float", __aeabi_l2f(a) == UF((long long)a)); check("unsigned long long to float", __aeabi_ul2f(a) == UF(a));
        a = U(x);
    }
    printf(n ? "%ld wrong\n" : "right\n", n);
    return n != 0;
}
#endif
