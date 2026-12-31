/* A condition that is cast is still a condition for the compiler. The result of
   !, && and || is an int whatever their operands were cast to (C11 6.5.3.3p5,
   6.5.13p3, 6.5.14p3), and a cast to a pointer stays one. */
#include <stdio.h>

enum e { A, B, C };
typedef __SIZE_TYPE__ word;
#define TYPE(x) _Generic((x), int: "int", unsigned: "unsigned", _Bool: "_Bool", \
    unsigned char: "unsigned char", unsigned short: "unsigned short", \
    unsigned long long: "unsigned long long", char *: "char *", default: "?")

/* how it reads, its type, its sign below 0, wider, shifted, with all bits */
#define P(x) printf("%s: %s %d %lld %d %d %lld %lld\n", #x, TYPE(x), \
    (int)sizeof(x), (long long)(x), (x) - 2 < 0, ((x) - 3) >> 1 < 0, \
    (long long)((x) + m), (long long)~(x))

#define CASTS(c) \
    P(!c(a > b)); P(!!c(a > b)); P(!c(a && b)); P(!c(a || z)); P(!c!a); \
    P(a && c(a > b)); P(z || c(a < b)); P(1 && c(a > b)); P(0 || c(a && b)); \
    P(a && b && c(l > 3)); P(!(a && c(a > b))); P(c(a > b) && a); \
    P((z ? 1 : !c(a > b))); P((a, !c(a > b))); P(!(z ? c(a > b) : c(a < b))); \
    P(({ !c(a > b); })); P(!c(p == q)); P(!c(f > 1.5f))

volatile unsigned a = 1, b = 2;
volatile int z, m = -10;
volatile unsigned long long l = 5;
volatile float f = 2;
char s[2], *volatile p = s, *volatile q = s + 1;

static long long widened(long long x) { return x; }
static unsigned long long wide(void) { return ~!(unsigned)(a > b); }

int main(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        CASTS((unsigned));
        CASTS((_Bool));
        CASTS((enum e));
        CASTS((unsigned char));
        CASTS((unsigned short));
        CASTS((unsigned long long));
        CASTS((unsigned)(_Bool));
        CASTS((char *)(word));
        P((unsigned)(a > b));
        P((unsigned)(a && b));
        P((_Bool)(a && b));
        P(((unsigned)(a > b) ?: z));
        printf("%lld %llx %lld\n", widened(!(unsigned)(a > b) - 2), wide(),
               (long long)(-!(unsigned)(a > b)));
        printf("%d %d\n", (int)(word)((int *)(word)(a > b) + 1),
               (int)(word)((int *)(word)(a && b) + 1));
        a = 3, z = 1, m = 7, l = 2, f = 1, q = s;
    }
    return 0;
}
