/* Run time functions of the ARM EABI for the Thumb target: integers.

   Copyright (c) 2026 Julio Martinez

   Copying and distribution of this file, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  This file is offered as-is,
   without any warranty. */

typedef unsigned int u32;
typedef unsigned long long u64;

/* Nothing here may use a 64 bit operation that the compiler does by calling
   one of these functions: a shift by a variable. */
union dword {
    u64 all;
    struct { u32 lo, hi; } w;
};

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
/* the compiler has instructions for these; other objects may call them */

int __aeabi_idiv(int a, int b)
{
    return a / b;
}

u32 __aeabi_uidiv(u32 a, u32 b)
{
    return a / b;
}
