/* Assembler text in C: names of both sides, operands in odd places. */
#include <stdio.h>
static int bad;
#define IS(n, got, want) do { int g_ = (got); if (g_ != (want)) bad++, printf("%s: %d, not %d\n", n, g_, want); } while (0)

/* words with the distance to a name in another section; a C function that the
   assembler names first is one for Thumb, wherever its address is taken. With
   -mfdpic there is no such distance to the data, and a pointer to a function
   leads to its address. */
#ifdef __FDPIC__
#define TABLES "   .text\n   .align 2\n"
#define CODE_AT(f) *(unsigned *)(f)
#define IN_CODE const
#else
#define TABLES "   .data\n"
#define CODE_AT(f) (unsigned)(f)
#define IN_CODE
#endif
__asm__(TABLES "   .word 0, 0, 0\n   .global reltab, basetab\n"
        "reltab:  .word target - .\n"
        "basetab: .word target - basetab, target - basetab\n"
        "   .text\n   .global tramp, text\n   .type tramp, %function\n"
        "tramp: b target\n"
        "text: .asciz \"hi\"\n   .align 2\n");
extern IN_CODE int reltab[], basetab[]; extern IN_CODE char text[]; int tramp(int);
int target(int x) { return x + 42; }
int (*volatile fp)(int) = target;

/* outputs by pointers, with r0 to r3 taken */
static void four(int *p, short *q, int *r, char *s)
{
    __asm__("mov %0, #1\n mov %1, #2\n mov %2, #3\n mov %3, #4" : "=r"(*p), "=r"(*q), "=r"(*r), "=r"(*s));
}
static void one(int *p)
{
    __asm__("mov %0, #7" : "=r"(*p) : : "r0", "r1", "r2", "r3", "r12", "lr");
}
/* r4 and up come back as they were */
static int keeps(void)
{
    int a, b;
    __asm__("push {r4, r5}\n mov r4, #77\n mov r5, #78" : : : "memory");
    one(&a);
    __asm__("mov r0, r4\n mov r1, r5\n pop {r4, r5}\n mov %0, r0\n mov %1, r1" : "=r"(a), "=r"(b) : : "r0", "r1", "memory");
    return a * 100 + b;
}
static int near_m, far_m[3000]; static const int const_m = 5;
static int in_memory(void)
{
    int r;
    __asm__("mov r3, #6\n str r3, [%1]\n str r3, [%2]\n ldr %0, [%3]" : "=r"(r) : "r"(&near_m), "r"(&far_m[2999]), "r"(&const_m) : "r3", "memory");
    return near_m * 100 + far_m[2999] * 10 + r;
}
static int cond(int a, int b) { int r; __asm__("mov %0, %1" : "=r"(r) : "r"(a < b)); return r; }
static int logic(int a, int b, int c) { int r; __asm__("add %0, %1, %2" : "=r"(r) : "r"(a && b || c), "r"(a || b)); return r; }

int main(void)
{
    unsigned want = CODE_AT(target); int a, c; short b; char d; int (*volatile q)(int) = target;
    IS("name - .", (unsigned)reltab + reltab[0] == want, 1);
    IS("name - table", (unsigned)basetab + basetab[0] == want && (unsigned)basetab + basetab[1] == want, 1);
    IS("by a jump", tramp(1), 43); IS("by a pointer", fp(1) + q(2), 87); IS("text", text[0] + text[2], 'h');
    four(&a, &b, &c, &d); IS("four", a * 1000 + b * 100 + c * 10 + d, 1234); one(&a); IS("one", a, 7); IS("r4", keeps(), 7778); IS("in memory", in_memory(), 665);
    IS("condition", cond(1, 2) * 10 + cond(2, 1), 10); IS("logic", logic(1, 0, 0) * 100 + logic(1, 1, 0) * 10 + logic(0, 0, 1), 121);
    printf(bad ? "%d wrong\n" : "right\n", bad);
    return bad;
}
