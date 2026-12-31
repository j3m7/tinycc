/* The type of a bit-field's value where it isn't read at once: after a comma,
   as the operand that a ?: leaves out, with ?:'s middle left out, volatile,
   in sizeof. Narrower than int it is an int in all that is done
   with it (C11 6.3.1.1p2), and has its declared type before. */
#include <stdio.h>

/* its size, and as a number */
#define T(x) printf("%s: %d bytes, ", #x, (int)sizeof(x)), N(x)
#define N(x) (printf("%s:", #x), printf(" %d", (x) - 9 < 0), \
    printf(" %lld", (long long)-(x)), printf(" %lld", (long long)((x) + m)), \
    printf(" %d\n", ((x) - 9) >> 1))

struct G {
    unsigned short us : 9;
    unsigned char uc : 3;
    signed char sc : 4;
    short ss : 11;
    _Bool b : 1;
    unsigned u : 5;
    int i : 6;
} g, *p = &g;
volatile struct G v;
volatile int m = -10, z;
_Bool one = 1;

#define FIELD(f) \
    T((0, g.f)); T((0, v.f)); T((z, p->f)); T(g.f++); T(p->f--); T((z, g.f--)); \
    T((z, ++g.f)); T((z, (g.f = 1))); T(({ v.f; })); T(v.f++); \
    N(1 ? one : (0, g.f)); N(1 ? 1 : (0, g.f)); N(0 ? (0, g.f) : one); \
    N(z ? one : (0, g.f)); N(1 ? one : (0, v.f)); N(1 ? one : g.f--); \
    N(g.f ?: -1); N(v.f ?: -1); N(g.f-- ?: m); N(p->f ? v.f : -1); \
    N(+(0, g.f)); N(~(0, v.f))

int main(void)
{
    int i;
    for (i = 0; i < 3; i++) {
        g.us = v.us = i, g.uc = v.uc = i, g.sc = v.sc = -i, g.ss = v.ss = -i;
        g.b = v.b = i, g.u = v.u = i, g.i = v.i = -i;
        FIELD(us);
        FIELD(uc);
        FIELD(sc);
        FIELD(ss);
        FIELD(b);
        N((0, g.u)); N((0, v.u)); N(g.u--); N(g.u ?: -1); N(v.u ?: -1);
        N(1 ? one : (0, g.u)); N(1 ? one : (0, v.u)); N(({ v.u; }));
        N((0, g.i)); N((0, v.i)); N(g.i++); N(g.i ?: -1);
    }
    return 0;
}
