/* Run time functions of the ARM EABI for the Thumb target: integers.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty. */

typedef unsigned int u32;
typedef unsigned long long u64;

/* Nothing here may use a 64 bit operation that the compiler does by calling
   one of these functions: a division, or a shift by a variable. */
union dword {
    u64 all;
    struct { u32 lo, hi; } w;
};

/* the number of zero bits above the highest one; x isn't 0 */
static int zeros(u32 x)
{
    int n;
    __asm__("clz %0, %1" : "=r"(n) : "r"(x));
    return n;
}

/******************************************************/
/* shifts: all counts from 0 to 63, and above that what comes out of it */

u64 __aeabi_llsl(union dword x, int n)
{
    if (n & 32) {
        x.w.hi = x.w.lo << (n & 31);
        x.w.lo = 0;
    } else if (n &= 31) {
        x.w.hi = x.w.hi << n | x.w.lo >> (32 - n);
        x.w.lo <<= n;
    }
    return x.all;
}

u64 __aeabi_llsr(union dword x, int n)
{
    if (n & 32) {
        x.w.lo = x.w.hi >> (n & 31);
        x.w.hi = 0;
    } else if (n &= 31) {
        x.w.lo = x.w.lo >> n | x.w.hi << (32 - n);
        x.w.hi >>= n;
    }
    return x.all;
}

long long __aeabi_lasr(union dword x, int n)
{
    if (n & 32) {
        x.w.lo = (int)x.w.hi >> (n & 31);
        x.w.hi = (int)x.w.hi >> 31;
    } else if (n &= 31) {
        x.w.lo = x.w.lo >> n | x.w.hi << (32 - n);
        x.w.hi = (int)x.w.hi >> n;
    }
    return x.all;
}

/******************************************************/
/* division: Knuth's algorithm D with digits of 16 bits */

/* hi:lo / d, with hi < d, so that the quotient has 32 bits */
static u32 div_64_32(u32 hi, u32 lo, u32 d, u32 *rem)
{
    int s = zeros(d), i;
    u32 d1, d0, q = 0, qd, r, digit;

    if (s) { /* the divisor's highest bit must be set */
        d <<= s;
        hi = hi << s | lo >> (32 - s);
        lo <<= s;
    }
    d1 = d >> 16;
    d0 = d & 0xffff;
    for (i = 0; i < 2; i++) {
        digit = i ? lo & 0xffff : lo >> 16;
        qd = hi / d1;
        r = hi - qd * d1;
        while (qd >> 16 || qd * d0 > (r << 16 | digit)) {
            qd--;
            r += d1;
            if (r >> 16)
                break;
        }
        hi = (hi << 16 | digit) - qd * d; /* modulo 2^32, the rest fits */
        q = q << 16 | qd;
    }
    *rem = hi >> s;
    return q;
}

u64 __udivmoddi4(union dword n, union dword d, u64 *rem)
{
    union dword q, r, x;
    int s;

    if (!d.w.hi) {
        r.w.hi = 0;
        if (!n.w.hi) {
            if (!d.w.lo) { /* as __aeabi_ldiv0 of most libraries */
                *rem = n.all;
                return 0;
            }
            q.w.hi = 0;
            q.w.lo = n.w.lo / d.w.lo;
            r.w.lo = n.w.lo - q.w.lo * d.w.lo;
        } else if (!d.w.lo) {
            *rem = n.all;
            return 0;
        } else {
            q.w.hi = n.w.hi / d.w.lo;
            q.w.lo = div_64_32(n.w.hi - q.w.hi * d.w.lo, n.w.lo, d.w.lo, &r.w.lo);
        }
        *rem = r.all;
        return q.all;
    }
    q.all = 0;
    if (n.all >= d.all) {
        /* the divisor's upper 32 bits are enough to be wrong by one at most */
        s = zeros(d.w.hi);
        x.all = n.all >> 1;
        q.w.lo = div_64_32(x.w.hi, x.w.lo,
                           s ? d.w.hi << s | d.w.lo >> (32 - s) : d.w.hi, &r.w.lo);
        q.w.lo >>= 31 - s;
        if (q.w.lo)
            q.w.lo--;
        n.all -= q.all * d.all;
        if (n.all >= d.all) {
            n.all -= d.all;
            q.w.lo++;
        }
    }
    *rem = n.all;
    return q.all;
}

long long __divmoddi4(long long n, long long d, long long *rem)
{
    union dword a, b;
    u64 q, r;

    a.all = n < 0 ? -(u64)n : n;
    b.all = d < 0 ? -(u64)d : d;
    q = __udivmoddi4(a, b, &r);
    *rem = n < 0 ? -r : r;
    return (n < 0) != (d < 0) ? -q : q;
}

/******************************************************/
/* the compiler has instructions for these; other objects may call them */

int __aeabi_idiv(int a, int b)
{
    return a / b;
}

u32 __aeabi_uidiv(u32 a, u32 b)
{
    return a / b;
}

/******************************************************/
/* memory */

void *memcpy(void *, const void *, __SIZE_TYPE__);
void *memmove(void *, const void *, __SIZE_TYPE__);
void *memset(void *, int, __SIZE_TYPE__);

#define COPY(name, func) \
    void name(void *d, const void *s, __SIZE_TYPE__ n) { func(d, s, n); }
#define SET(name) \
    void name(void *d, __SIZE_TYPE__ n, int c) { memset(d, c, n); }
#define CLEAR(name) \
    void name(void *d, __SIZE_TYPE__ n) { memset(d, 0, n); }

COPY(__aeabi_memcpy, memcpy)
COPY(__aeabi_memcpy4, memcpy)
COPY(__aeabi_memcpy8, memcpy)
COPY(__aeabi_memmove, memmove)
COPY(__aeabi_memmove4, memmove)
COPY(__aeabi_memmove8, memmove)
SET(__aeabi_memset)
SET(__aeabi_memset4)
SET(__aeabi_memset8)
CLEAR(__aeabi_memclr)
CLEAR(__aeabi_memclr4)
CLEAR(__aeabi_memclr8)
