/* Run time functions of the ARM EABI for the Thumb target: double, for
   processors whose FPU has float only.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty. */

/* IEEE 754 binary64, rounded to nearest and ties to even, with subnormal
   numbers, infinities and NaNs; no exception flags. A double comes in r0 and
   r1 as an unsigned long long does (RTABI32 4.1.2), so there is no floating
   point in here: it can also be tested on another machine. A float comes in a
   core register too.

   Inside, a number is a sign, an exponent as in the format, and a mantissa
   with its highest one in bit 62: ten bits more than the format has. The
   lowest of them also stands for all that was lost below ("sticky"). */

#ifdef __thumb__
/* thumb-dcp.S and thumb-dint.S have the functions of these names, and call
   these for some numbers */
#define __aeabi_dadd __thumb_dadd
#define __aeabi_dsub __thumb_dsub
#define __aeabi_drsub __thumb_drsub
#define __aeabi_dmul __thumb_dmul
#define __aeabi_ddiv __thumb_ddiv
#endif

typedef unsigned int u32;
typedef unsigned long long u64;

#define SIGN   (1ull << 63)
#define INF    (0x7ffull << 52)
#define NAN    (0xfffull << 51)
#define HIDDEN (1ull << 52)
#define HI(x)  ((u32)((x) >> 32))
#define EXP(x) (HI(x) >> 20 & 0x7ff)

/* the number of zero bits above the highest one; x isn't 0 */
static int zeros(u64 x)
{
    int n = 0;
    u32 w = HI(x);
    if (!w)
        n = 32, w = (u32)x;
#ifdef __thumb__
    {
        int k;
        __asm__("clz %0, %1" : "=r"(k) : "r"(w));
        return n + k;
    }
#else
    while (!(w >> 31))
        w <<= 1, n++;
    return n;
#endif
}

static u64 shift_sticky(u64 m, int n)
{
    if (n > 63)
        return m != 0;
    return m >> n | ((m & ((1ull << n) - 1)) != 0);
}

/* the double from its parts: m has its highest one in bit 62, or is 0 */
static u64 pack(u64 sign, int e, u64 m)
{
    u32 low;
    if (e >= 0x7ff)
        return sign | INF;
    if (e <= 0) {
        m = shift_sticky(m, 1 - e);
        e = 1;
    }
    low = (u32)m & 0x3ff;
    m >>= 10;
    if (low > 0x200 || (low == 0x200 && (u32)m & 1))
        m++;
    /* added, the hidden one raises the exponent by one, and so does a carry */
    return sign | (m + ((u64)(e - 1) << 52));
}

static u64 pack_any(u64 sign, int e, u64 m)
{
    int n;
    if (!m)
        return sign;
    n = zeros(m) - 1;
    if (n < 0)
        return pack(sign, e + 1, m >> 1 | (m & 1));
    return pack(sign, e - n, m << n);
}

/* the exponent and mantissa (highest one in bit 52) of a finite x, not 0 */
static int unpack(u64 x, u64 *m)
{
    int n, e = EXP(x);
    x &= HIDDEN - 1;
    if (e) {
        *m = x | HIDDEN;
        return e;
    }
    n = zeros(x) - 11;
    *m = x << n;
    return 1 - n;
}

static u64 quiet(u64 a, u64 b)
{
    return ((a & ~SIGN) > INF ? a : b) | 1ull << 51;
}

/******************************************************/

u64 __aeabi_dadd(u64 a, u64 b)
{
    u64 ma, mb, sign;
    int ea, eb;

    if ((a & ~SIGN) < (b & ~SIGN))
        ma = a, a = b, b = ma;
    ea = EXP(a), eb = EXP(b);
    if (ea == 0x7ff) {
        if ((a & ~SIGN) > INF)
            return quiet(a, b);
        return b == (a ^ SIGN) ? NAN : a;
    }
    sign = a & SIGN;
    ma = a & (HIDDEN - 1), mb = b & (HIDDEN - 1);
    if (ea)
        ma |= HIDDEN;
    else
        ea = 1;
    if (eb)
        mb |= HIDDEN;
    else
        eb = 1;
    ma <<= 10, mb <<= 10;
    if (ea != eb)
        mb = shift_sticky(mb, ea - eb);
    if (HI(a ^ b) >> 31) {
        ma -= mb;
        if (!ma)
            return a == b ? a : 0;
        return pack_any(sign, ea, ma);
    }
    ma += mb;
    return pack_any(sign, ea, ma);
}

u64 __aeabi_dsub(u64 a, u64 b)
{
    if ((b & ~SIGN) > INF)
        return quiet(a, b);
    return __aeabi_dadd(a, b ^ SIGN);
}

u64 __aeabi_drsub(u64 a, u64 b)
{
    return __aeabi_dsub(b, a);
}

u64 __aeabi_dmul(u64 a, u64 b)
{
    u64 sign = (a ^ b) & SIGN, m, p, lo;
    int e;

    a &= ~SIGN, b &= ~SIGN;
    if (a >= INF || b >= INF) {
        if (a > INF || b > INF)
            return quiet(a, b);
        return a && b ? sign | INF : NAN;
    }
    if (!a || !b)
        return sign;
    e = unpack(a, &a) + unpack(b, &b) - 1022;
    /* 128 bits of product: ones in bits 62 and 63 give one in bit 125 or 126 */
    a <<= 10, b <<= 11;
    lo = (u64)(u32)a * (u32)b;
    m = (u64)HI(a) * (u32)b + HI(lo);
    p = (u64)(u32)a * HI(b) + (u32)m;
    m = (u64)HI(a) * HI(b) + HI(m) + HI(p);
    if ((u32)p | (u32)lo)
        m |= 1;
    return pack_any(sign, e, m);
}

u64 __aeabi_ddiv(u64 a, u64 b)
{
    u64 sign = (a ^ b) & SIGN, q;
    u32 d, t;
    int e, i;

    a &= ~SIGN, b &= ~SIGN;
    if (a >= INF || b >= INF) {
        if (a > INF || b > INF)
            return quiet(a, b);
        return a < INF ? sign : b < INF ? sign | INF : NAN;
    }
    if (!b)
        return a ? sign | INF : NAN;
    if (!a)
        return sign;
    e = unpack(a, &a) - unpack(b, &b) + 1023;
    q = 0;
    if (a >= b)
        a -= b, q = 1;
    /* 15 bits of quotient a turn. Divided by a bit more than b, a digit is
       never too large, and too small by 3 at most; what a << 15 and the
       product lose above bit 63 is the same. */
    d = (u32)(b >> 37) + 1;
    for (i = 0; i < 4; i++) {
        t = (u32)(a >> 22) / d;
        a = (a << 15) - b * t;
        while (a >= b)
            a -= b, t++;
        q = (q << 15) + t;
    }
    return pack_any(sign, e, q << 2 | (a != 0));
}

/******************************************************/
/* Comparisons: 1 or 0, and 0 with a NaN */

#ifndef __thumb__ /* thumb-dint.S */
int __aeabi_dcmpun(u64 a, u64 b)
{
    return (a & ~SIGN) > INF || (b & ~SIGN) > INF;
}

int __aeabi_dcmpeq(u64 a, u64 b)
{
    if (a == b)
        return (a & ~SIGN) <= INF;
    return !((a | b) & ~SIGN);
}

/* a < b, or a <= b with 'or' = 1 */
static int less(u64 a, u64 b, int or)
{
    if (__aeabi_dcmpun(a, b))
        return 0;
    if (!((a | b) & ~SIGN))
        return or;
    if (HI(a) >> 31) {
        if (!(HI(b) >> 31))
            return 1;
        return b < a || (or && a == b);
    }
    if (HI(b) >> 31)
        return 0;
    return a < b || (or && a == b);
}

int __aeabi_dcmplt(u64 a, u64 b) { return less(a, b, 0); }
int __aeabi_dcmple(u64 a, u64 b) { return less(a, b, 1); }
int __aeabi_dcmpgt(u64 a, u64 b) { return less(b, a, 0); }
int __aeabi_dcmpge(u64 a, u64 b) { return less(b, a, 1); }
#endif

/******************************************************/
/* Conversions. One to an integer drops the fraction; what doesn't fit gives
   the nearest there is, and a NaN 0. */

u64 __aeabi_ul2d(u64 x) { return pack_any(0, 1023 + 62, x); }

u64 __aeabi_l2d(u64 x)
{
    u64 sign = x & SIGN;
    return pack_any(sign, 1023 + 62, sign ? -x : x);
}

#ifndef __thumb__
u64 __aeabi_ui2d(u32 x)
{
    int n;
    if (!x)
        return 0;
    n = zeros(x) - 11;
    return ((u64)x << n) + ((u64)(1023 + 51 - n) << 52);
}

u64 __aeabi_i2d(int x)
{
    return x < 0 ? __aeabi_ui2d(-(u32)x) | SIGN : __aeabi_ui2d(x);
}
#endif

static u64 to_int(u64 x, u64 max)
{
    int e = EXP(x) - 1023;
    u64 m = (x & (HIDDEN - 1)) | HIDDEN;
    if ((x & ~SIGN) > INF || e < 0)
        return 0;
    if (e > 63)
        return max;
    m = e < 52 ? m >> (52 - e) : m << (e - 52);
    return m > max ? max : m;
}

long long __aeabi_d2lz(u64 x) { return HI(x) >> 31 ? -to_int(x, SIGN) : to_int(x, SIGN - 1); }
u64 __aeabi_d2ulz(u64 x) { return HI(x) >> 31 ? 0 : to_int(x, ~0ull); }
#ifdef __thumb__
u64 __aeabi_f2d(u32 x);
#else
u32 __aeabi_d2uiz(u64 x) { return HI(x) >> 31 ? 0 : to_int(x, ~0u); }
int __aeabi_d2iz(u64 x) { return HI(x) >> 31 ? -(u32)to_int(x, 1u << 31) : to_int(x, ~0u >> 1); }

u64 __aeabi_f2d(u32 x)
{
    u64 sign = (u64)(x & 1u << 31) << 32;
    int n;
    x &= ~0u >> 1;
    if (x >= 0xffu << 23)
        return sign | (u64)x << 29 | INF | (x > 0xffu << 23 ? 1ull << 51 : 0);
    if (x >> 23)
        return sign | (((u64)x << 29) + ((u64)(1023 - 127) << 52));
    if (!x)
        return sign;
    n = zeros(x) - 11; /* below the format's exponents, but not double's */
    return sign | (((u64)x << n) + ((u64)(1023 - 149 + 51 - n) << 52));
}
#endif

/* the float from its parts: m has its highest one in bit 62 */
static u32 pack_float(u32 sign, int e, u64 m)
{
    u32 r, low;
    if (e >= 0xff)
        return sign | 0xffu << 23;
    if (e <= 0) {
        m = shift_sticky(m, 1 - e);
        e = 1;
    }
    low = HI(m) << 25 | ((u32)m != 0); /* 7 bits, and whether there is more */
    r = HI(m) >> 7;
    if (low > 1u << 31 || (low == 1u << 31 && r & 1))
        r++;
    return sign | (r + ((u32)(e - 1) << 23));
}

#ifndef __thumb__
u32 __aeabi_d2f(u64 x)
{
    u32 sign = HI(x) & 1u << 31;
    int e = EXP(x);
    x &= ~SIGN;
    if (x > INF)
        return sign | 0x1ffu << 22 | ((u32)(x >> 29) & 0x3fffff);
    if (!e)
        return sign;
    return pack_float(sign, e - 1023 + 127, ((x & (HIDDEN - 1)) | HIDDEN) << 10);
}
#endif

u32 __aeabi_ul2f(u64 x)
{
    int n;
    if (!x)
        return 0;
    n = zeros(x) - 1;
    if (n < 0)
        return pack_float(0, 127 + 63, x >> 1 | (x & 1));
    return pack_float(0, 127 + 62 - n, x << n);
}

u32 __aeabi_l2f(u64 x)
{
    return HI(x) >> 31 ? __aeabi_ul2f(-x) | 1u << 31 : __aeabi_ul2f(x);
}

u64 __aeabi_f2ulz(u32 x) { return __aeabi_d2ulz(__aeabi_f2d(x)); }
long long __aeabi_f2lz(u32 x) { return __aeabi_d2lz(__aeabi_f2d(x)); }
